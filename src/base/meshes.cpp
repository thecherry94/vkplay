#include "base/meshes.h"

#include "base/image.h"
#include "base/log.h"
#include "base/platform.h"
#include "base/upload.h"
#include "base/vk_util.h"

#include <algorithm>
#include <chrono>
#include <deque>
#include <exception>
#include <format>
#include <map>
#include <utility>

namespace {

using Clock = std::chrono::steady_clock;
constexpr VkPipelineStageFlags2 kBuild = VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR, kCopy = VK_PIPELINE_STAGE_2_COPY_BIT;
constexpr VkAccessFlags2 kRead = VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR, kWrite = VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR;
constexpr uint32_t kStructureUnit = 256;            // a structure begins at a multiple of so many bytes: the unit in which their room is counted
constexpr uint32_t kThreads = 2;
// So much is copied in one frame at most. The second queue does not stop the first, but both share the way to the card's memory: 8 MiB at once cost the picture 2.7 ms (RTX 3080).
constexpr VkDeviceSize kCopiedAtOnce = VkDeviceSize{1} << 20;

VkSamplerAddressMode wrapped(SamplerDesc::Wrap wrap)
{
    return wrap == SamplerDesc::Wrap::Clamp ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE : wrap == SamplerDesc::Wrap::Mirror ? VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT : VK_SAMPLER_ADDRESS_MODE_REPEAT;
}

VkAccelerationStructureBuildGeometryInfoKHR build_info(const AccelBlas& blas)
{
    return {
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR,
        .type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR,
        .flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR | VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_COMPACTION_BIT_KHR,
        .mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR,
        .geometryCount = static_cast<uint32_t>(blas.geometries.size()),
        .pGeometries = blas.geometries.data(),
    };
}

bool structure_create(Gpu& gpu, const GpuBuffer& memory, VkDeviceSize offset, VkDeviceSize size, VkAccelerationStructureKHR& out)
{
    const VkAccelerationStructureCreateInfoKHR info = {.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR, .buffer = memory.buffer, .offset = offset, .size = size, .type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR};
    return vkCreateAccelerationStructureKHR(gpu.device, &info, nullptr, &out) == VK_SUCCESS;
}

}   // namespace

std::string meshes_reserve(ModelData& data, const MeshRoom& room)
{
    if (room.vertices == 0 || room.triangles == 0 || room.materials == 0) return "room for meshes needs vertices, triangles and materials";
    if (room.triangles > kMaxCompactTriangles || room.vertices > 3 * kMaxCompactTriangles || room.materials > 1u << 16 || room.textures > TextureTable::kCapacity) return "too much room is wanted for meshes that arrive";
    data.room = {.vertices = room.vertices, .attributes = 4 * room.vertices, .indices = 3 * room.triangles, .triangles = room.triangles, .materials = room.materials};
    return {};
}

struct Meshes::Parts {
    enum class State : uint8_t { Waits, IsRead, OnItsWay, Ready, Refused };
    struct Item {
        Handle handle;
        std::filesystem::path file;
        State state = State::Waits;
        bool unwanted = false;                      // unloaded, perhaps before it was there
        bool settled = false;                       // refused, and everything has been given back
        std::string why;
        ArrivedMesh mesh;
        // What it has taken.
        std::optional<ArrivalRoom> at;
        std::optional<uint32_t> first_texture, first_structure;
        std::vector<GpuImage> images;
        std::vector<VkSampler> samplers;            // of each of them
        VkAccelerationStructureKHR structure = VK_NULL_HANDLE;
        // Only until it is ready.
        AccelBlas blas;
        GpuBuffer staging, loose_memory, scratch;
        VkAccelerationStructureKHR loose = VK_NULL_HANDLE;
        VkQueryPool query = VK_NULL_HANDLE;
        struct Copy {
            VkBuffer to = VK_NULL_HANDLE;           // null: into an image
            VkBufferCopy bytes = {};
            size_t image = 0;
            VkBufferImageCopy rows = {};
            VkDeviceSize size = 0;
        };
        std::vector<Copy> copies;                   // each small enough for one frame
        size_t copied = 0;                          // so many of them are done, or on their way
    };
    struct Table {                                  // for one frame slot still to be told
        Handle mesh;
        uint32_t slot;
    };
    struct Dying {
        std::unique_ptr<Item> item;
        uint64_t frame;
    };

    Gpu& gpu;
    Targets to;
    uint64_t now = 0;                               // the frame
    VkDeviceSize scratch_alignment = 256;
    GpuBuffer structures;
    Room structure_room;                            // only frames ask for it
    Beside beside;
    std::vector<Table> tables;
    std::vector<Dying> dying;
    Facts facts;
    bool became_ready = false;
    Handle copying;                                 // one after the other, so that all together keep to kCopiedAtOnce

    mutable std::mutex lock;                        // of all that follows
    std::condition_variable wakes, rests;
    ComingPlaces numbers{kMostMeshesThatArrive};
    std::map<uint32_t, std::unique_ptr<Item>> items;    // by number
    std::deque<uint32_t> wanted;
    uint32_t busy = 0;
    bool ends = false;
    Room vertices, attributes, indices, triangles, materials, textures;
    std::vector<std::pair<SamplerDesc, VkSampler>> samplers;
    std::vector<std::thread> threads;

    explicit Parts(Gpu& g, const Targets& t) : gpu(g), to(t) {}

    // Threads: everything that needs neither a queue nor a frame.
    void work()
    {
        std::unique_lock own(lock);
        while (true) {
            wakes.wait(own, [&] { return ends || !wanted.empty(); });
            if (ends) return;
            const auto found = items.find(wanted.front());
            wanted.pop_front();
            if (found == items.end() || found->second->state != State::Waits) continue;
            Item& item = *found->second;
            ++busy;
            own.unlock();
            std::string why;
            try {
                why = read(item);
            } catch (const std::exception& e) {     // no memory, above all
                why = e.what();
            }
            own.lock();
            --busy;
            item.why = std::move(why);
            item.state = item.why.empty() ? State::IsRead : State::Refused;
            if (!item.why.empty()) log_warn("the mesh '{}' does not arrive: {}", path_text(item.file), item.why);
            rests.notify_all();
        }
    }

    std::string read(Item& item)
    {
        Arrival& a = item.mesh.arrival;
        if (std::string why = arrival_read(item.file, {.bake = true, .compress = to.bc, .cache = to.cache}, a); !why.empty()) return why;
        const ArrivalRoom needs = arrival_needs(a);
        const auto pictures = static_cast<uint32_t>(a.data.textures.size());
        const bool with_triangles = to.triangles.triangles.buffer != VK_NULL_HANDLE;
        for (const TextureData& t : a.data.textures) {
            if (std::string why = texture_image_problem(t.baked); !why.empty()) return why;
            if (t.baked.format != TextureFormat::Rgba8 && !gpu.bc_textures) return "this GPU cannot read compressed textures";
        }
        {
            const std::lock_guard own(lock);
            const auto v = vertices.take(needs.vertices, now), w = attributes.take(needs.attributes, now), i = indices.take(needs.indices, now), t = triangles.take(needs.triangles, now), m = materials.take(needs.materials, now);
            const auto p = pictures > 0 ? textures.take(pictures, now) : std::optional<uint32_t>(0);
            if (!v || !w || !i || !t || !m || !p) {
                if (v) vertices.give_back(*v, now);
                if (w) attributes.give_back(*w, now);
                if (i) indices.give_back(*i, now);
                if (t) triangles.give_back(*t, now);
                if (m) materials.give_back(*m, now);
                if (p && pictures > 0) textures.give_back(*p, now);
                return std::format("no room for its {} vertices, {} triangles, {} materials and {} textures", needs.vertices, needs.triangles, needs.materials, pictures);
            }
            item.at = {.vertices = *v, .attributes = *w, .indices = *i, .triangles = *t, .materials = *m};
            if (pictures > 0) item.first_texture = *p;
            for (const TextureData& texture : a.data.textures) {
                auto known = std::ranges::find(samplers, texture.sampler, &std::pair<SamplerDesc, VkSampler>::first);
                if (known == samplers.end()) {
                    VkSampler sampler = VK_NULL_HANDLE;
                    if (!sampler_create(gpu, sampler, wrapped(texture.sampler.u), wrapped(texture.sampler.v), texture.sampler.nearest)) return "no sampler";
                    known = samplers.insert(samplers.end(), {texture.sampler, sampler});
                }
                item.samplers.push_back(known->second);
            }
        }
        std::vector<uint32_t> numbers_of;
        for (uint32_t i = 0; i < pictures; ++i) numbers_of.push_back(*item.first_texture + i);
        const std::vector<GpuMaterial> own_materials = gpu_materials(a.data, numbers_of);
        const std::string problem = scene_data_problem(a.data, a.packed, own_materials, a.rows, pictures > 0 ? *item.first_texture + pictures : 1);
        if (!problem.empty()) return problem;
        arrival_shift(a, *item.at);

        // Everything one after the other into one piece of memory.
        const size_t positions = size_t{needs.vertices} * kPositionBytes;
        struct Piece {
            const void* from;
            size_t bytes;
            VkBuffer to;
            VkDeviceSize offset;
        };
        std::vector<Piece> pieces = {
            {a.packed.words.data(), positions, to.model.vertices.buffer, VkDeviceSize{item.at->vertices} * kPositionBytes},
            {a.packed.words.data() + size_t{needs.vertices} * kPositionWords, size_t{needs.attributes} * 4, to.model.vertices.buffer, VkDeviceSize{item.at->attributes} * 4},
            {a.data.indices.data(), size_t{needs.indices} * 4, to.model.indices.buffer, VkDeviceSize{item.at->indices} * 4},
            {own_materials.data(), own_materials.size() * sizeof(GpuMaterial), to.model.materials.buffer, VkDeviceSize{item.at->materials} * sizeof(GpuMaterial)},
        };
        if (with_triangles) pieces.push_back({a.triangles.data(), a.triangles.size() * sizeof(CompactTriangle), to.triangles.triangles.buffer, VkDeviceSize{item.at->triangles} * sizeof(CompactTriangle)});
        VkDeviceSize bytes = 0;
        std::vector<VkDeviceSize> starts;
        const auto place = [&](size_t size) {
            starts.push_back(bytes);
            bytes += (size + 15) / 16 * 16;         // no block of a texture is larger
        };
        for (const Piece& p : pieces) place(p.bytes);
        for (const TextureData& t : a.data.textures) place(t.baked.bytes.size());
        if (!buffer_create(gpu, bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, item.staging)) return "no memory to bring it to the card";
        for (size_t i = 0; i < pieces.size(); ++i) {
            if (!buffer_write(gpu, item.staging, pieces[i].from, pieces[i].bytes, starts[i])) return "its data cannot be written";
            for (VkDeviceSize done = 0; done < pieces[i].bytes; done += kCopiedAtOnce) {
                const VkDeviceSize size = std::min<VkDeviceSize>(pieces[i].bytes - done, kCopiedAtOnce);
                item.copies.push_back({.to = pieces[i].to, .bytes = {.srcOffset = starts[i] + done, .dstOffset = pieces[i].offset + done, .size = size}, .size = size});
            }
        }
        for (size_t i = 0; i < a.data.textures.size(); ++i) {
            const TextureImage& image = a.data.textures[i].baked;
            const VkDeviceSize start = starts[pieces.size() + i];
            item.images.emplace_back();
            if (!image_create(gpu, {.extent = {image.levels[0].width, image.levels[0].height}, .format = texture_vk_format(image.format, image.srgb), .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                                    .mip_levels = static_cast<uint32_t>(image.levels.size()), .shared = true}, item.images.back()) ||
                !buffer_write(gpu, item.staging, image.bytes.data(), image.bytes.size(), start)) {
                return "no memory for its textures";
            }
            for (uint32_t level = 0; level < image.levels.size(); ++level) {
                // By whole rows of blocks.
                const TextureLevel& l = image.levels[level];
                const uint32_t edge = block_size(image.format).edge, all = (l.height + edge - 1) / edge;
                const VkDeviceSize row = l.size / all;
                const auto at_once = static_cast<uint32_t>(std::clamp<VkDeviceSize>(kCopiedAtOnce / row, 1, all));
                for (uint32_t done = 0; done < all; done += at_once) {
                    const uint32_t rows = std::min(at_once, all - done), top = done * edge;
                    item.copies.push_back({.image = i,
                                           .rows = {.bufferOffset = start + l.offset + done * row, .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, level, 0, 1}, .imageOffset = {0, static_cast<int32_t>(top), 0},
                                                    .imageExtent = {l.width, std::min(rows * edge, l.height - top), 1}},
                                           .size = rows * row});
                }
            }
        }
        if (std::string why = describe(item); !why.empty()) return why;
        // From here on the card has it.
        a.packed.words = {}, a.triangles = {}, a.data.vertices = {}, a.data.indices = {}, a.data.textures = {};
        return {};
    }

    // Its structure, still loose: room for it and to work in.
    std::string describe(Item& item)
    {
        const AccelInputs inputs = {.vertices = {to.model.vertices.address, to.model.vertices.size}, .indices = {to.model.indices.address, to.model.indices.size}};
        item.blas = accel_describe(item.mesh.arrival.plan, inputs).at(0);
        std::vector<uint32_t> counts;
        for (const VkAccelerationStructureBuildRangeInfoKHR& range : item.blas.ranges) counts.push_back(range.primitiveCount);
        const VkAccelerationStructureBuildGeometryInfoKHR info = build_info(item.blas);
        VkAccelerationStructureBuildSizesInfoKHR size = {.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR};
        vkGetAccelerationStructureBuildSizesKHR(gpu.device, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &info, counts.data(), &size);
        const VkQueryPoolCreateInfo query = {.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO, .queryType = VK_QUERY_TYPE_ACCELERATION_STRUCTURE_COMPACTED_SIZE_KHR, .queryCount = 1};
        const VkBufferUsageFlags address = VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
        if (!buffer_create(gpu, size.accelerationStructureSize, VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR | address, false, item.loose_memory, kStructureUnit) ||
            !buffer_create(gpu, size.buildScratchSize, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | address, false, item.scratch, scratch_alignment) ||
            !structure_create(gpu, item.loose_memory, 0, size.accelerationStructureSize, item.loose) || vkCreateQueryPool(gpu.device, &query, nullptr, &item.query) != VK_SUCCESS) {
            return "no memory for its structure";
        }
        return {};
    }

    // book-begin: meshes-send
    // The second queue: first everything goes to the card, a little in each frame,
    void send(Handle handle)
    {
        Item* item = get(handle);
        if (!item) return;
        const size_t first = item->copied;
        for (VkDeviceSize bytes = 0; item->copied < item->copies.size() && (bytes == 0 || bytes + item->copies[item->copied].size <= kCopiedAtOnce); ++item->copied) bytes += item->copies[item->copied].size;
        const size_t end = item->copied;
        const bool last = end == item->copies.size();
        copying = last ? Handle{} : handle;
        const bool sent = beside_send(gpu, beside, [this, handle, first, end, last](VkCommandBuffer cmd) {
            const Item* own = get(handle);
            if (!own) return;
            if (first == 0) {
                for (const GpuImage& image : own->images) image_barrier(cmd, image.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_NONE, 0, kCopy, VK_ACCESS_2_TRANSFER_WRITE_BIT);
            }
            for (size_t i = first; i < end; ++i) {
                const Item::Copy& c = own->copies[i];
                if (c.to) vkCmdCopyBuffer(cmd, own->staging.buffer, c.to, 1, &c.bytes);
                else vkCmdCopyBufferToImage(cmd, own->staging.buffer, own->images[c.image].image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &c.rows);
            }
            if (last) build(cmd, *own);
        }, [this, handle, last] { last ? compact(handle) : send(handle); });
        if (sent) return;
        copying = {};
        refuse(handle, "it could not be sent to the card");
    }

    // then a loose structure is built,
    void build(VkCommandBuffer cmd, const Item& item)
    {
        for (const GpuImage& image : item.images) {
            image_barrier(cmd, image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, kCopy, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
        }
        memory_barrier(cmd, kCopy, VK_ACCESS_2_TRANSFER_WRITE_BIT, kBuild, VK_ACCESS_2_SHADER_READ_BIT);
        VkAccelerationStructureBuildGeometryInfoKHR info = build_info(item.blas);
        info.dstAccelerationStructure = item.loose;
        info.scratchData.deviceAddress = item.scratch.address;
        const VkAccelerationStructureBuildRangeInfoKHR* ranges = item.blas.ranges.data();
        vkCmdBuildAccelerationStructuresKHR(cmd, 1, &info, &ranges);
        memory_barrier(cmd, kBuild, kWrite, kBuild, kRead);
        vkCmdResetQueryPool(cmd, item.query, 0, 1);
        vkCmdWriteAccelerationStructuresPropertiesKHR(cmd, 1, &item.loose, VK_QUERY_TYPE_ACCELERATION_STRUCTURE_COMPACTED_SIZE_KHR, item.query, 0);
    }
    // book-end: meshes-send

    // and when its size is known, it moves to where it stays.
    void compact(Handle handle)
    {
        Item* item = get(handle);
        if (!item) return;
        VkDeviceSize size = 0;
        if (vkGetQueryPoolResults(gpu.device, item->query, 0, 1, sizeof(size), &size, sizeof(size), VK_QUERY_RESULT_64_BIT) != VK_SUCCESS || size == 0) return refuse(handle, "nobody knows how large its structure is");
        item->first_structure = structure_room.take(static_cast<uint32_t>((size + kStructureUnit - 1) / kStructureUnit), now);
        if (!item->first_structure) return refuse(handle, std::format("no room for its structure of {} KiB", size / 1024));
        if (!structure_create(gpu, structures, VkDeviceSize{*item->first_structure} * kStructureUnit, size, item->structure)) return refuse(handle, "its structure cannot be made");
        const bool sent = beside_send(gpu, beside, [this, handle](VkCommandBuffer cmd) {
            Item* own = get(handle);
            if (!own) return;
            memory_barrier(cmd, kBuild, kWrite, kBuild, kRead | kWrite);
            const VkCopyAccelerationStructureInfoKHR copy = {.sType = VK_STRUCTURE_TYPE_COPY_ACCELERATION_STRUCTURE_INFO_KHR, .src = own->loose, .dst = own->structure, .mode = VK_COPY_ACCELERATION_STRUCTURE_MODE_COMPACT_KHR};
            vkCmdCopyAccelerationStructureKHR(cmd, &copy);
        }, [this, handle] { arrived(handle); });
        if (!sent) refuse(handle, "it could not be sent to the card");
    }

    void arrived(Handle handle)
    {
        Item* item = get(handle);
        if (!item) return;
        const VkAccelerationStructureDeviceAddressInfoKHR info = {.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR, .accelerationStructure = item->structure};
        item->mesh.entry = item->mesh.arrival.plan.instances.at(0);
        item->mesh.entry.accelerationStructureReference = vkGetAccelerationStructureDeviceAddressKHR(gpu.device, &info);
        release_working_memory(*item);
        for (uint32_t slot = 0; slot < kFramesInFlight && !item->images.empty(); ++slot) tables.push_back({handle, slot});
        ++facts.arrived;
        became_ready = true;
        const std::lock_guard own(lock);
        item->state = State::Ready;
    }

    // Of the frame's thread. Null: it is gone, and so nothing of it can be on its way any more.
    Item* get(Handle handle) const
    {
        const std::lock_guard own(lock);
        const auto found = items.find(handle.number);
        return found != items.end() && found->second->handle == handle ? found->second.get() : nullptr;
    }

    void refuse(Handle handle, const std::string& why)
    {
        Item* item = get(handle);
        if (!item) return;
        log_warn("the mesh '{}' does not arrive: {}", path_text(item->file), why);
        const std::lock_guard own(lock);
        item->why = why;
        item->state = State::Refused;
    }

    void release_working_memory(Item& item)
    {
        for (GpuBuffer* buffer : {&item.staging, &item.loose_memory, &item.scratch}) buffer_destroy(gpu, *buffer);
        if (item.loose) vkDestroyAccelerationStructureKHR(gpu.device, std::exchange(item.loose, VK_NULL_HANDLE), nullptr);
        if (item.query) vkDestroyQueryPool(gpu.device, std::exchange(item.query, VK_NULL_HANDLE), nullptr);
        item.copies = {}, item.blas = {};
    }
    void release(Item& item)
    {
        release_working_memory(item);
        if (item.structure) vkDestroyAccelerationStructureKHR(gpu.device, std::exchange(item.structure, VK_NULL_HANDLE), nullptr);
        for (GpuImage& image : item.images) image_destroy(gpu, image);
        item.images.clear();
    }
    // With the lock. Its room rests by itself.
    void give_back(Item& item)
    {
        if (item.at) {
            vertices.give_back(item.at->vertices, now), attributes.give_back(item.at->attributes, now), indices.give_back(item.at->indices, now);
            triangles.give_back(item.at->triangles, now), materials.give_back(item.at->materials, now);
            item.at.reset();
        }
        if (item.first_texture) textures.give_back(*std::exchange(item.first_texture, std::nullopt), now);
        if (item.first_structure) structure_room.give_back(*std::exchange(item.first_structure, std::nullopt), now);
    }
};

Meshes::Meshes() = default;
Meshes::~Meshes() = default;

bool Meshes::create(Gpu& gpu, const MeshRoom& room, const Targets& to)
{
    parts_ = std::make_unique<Parts>(gpu, to);
    Parts& p = *parts_;
    if (to.table.count + room.textures > TextureTable::kCapacity) {
        log_error("meshes that arrive: the table of textures has {} places, {} are taken and {} more are wanted", TextureTable::kCapacity, to.table.count, room.textures);
        return false;
    }
    VkPhysicalDeviceAccelerationStructurePropertiesKHR limits = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR};
    VkPhysicalDeviceProperties2 properties = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &limits};
    vkGetPhysicalDeviceProperties2(gpu.physical, &properties);
    p.scratch_alignment = std::max(limits.minAccelerationStructureScratchOffsetAlignment, 1u);
    const uint64_t bytes = room.structures > 0 ? room.structures : uint64_t{room.triangles} * 100;
    const auto units = static_cast<uint32_t>(std::min<uint64_t>((bytes + kStructureUnit - 1) / kStructureUnit, UINT32_MAX));
    if (!buffer_create(gpu, VkDeviceSize{units} * kStructureUnit, VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, false, p.structures, kStructureUnit)) return false;
    p.structure_room = Room(0, units);
    p.vertices = Room(to.model.first_free.vertices, room.vertices), p.attributes = Room(to.model.first_free.attributes, 4 * room.vertices);
    p.indices = Room(to.model.first_free.indices, 3 * room.triangles), p.triangles = Room(to.triangles.first_free, room.triangles);
    p.materials = Room(to.model.first_free.materials, room.materials);
    // Their numbers are taken now. Until somebody has one, nobody asks for it.
    p.textures = Room(to.table.count, room.textures);
    to.table.count += room.textures;
    for (uint32_t i = 0; i < kThreads; ++i) p.threads.emplace_back([&p] { p.work(); });
    log_info("room for meshes that arrive: {} vertices, {} triangles, {} materials, {} textures, {:.1f} MiB of structures; {}", room.vertices, room.triangles, room.materials, room.textures,
             static_cast<double>(VkDeviceSize{units} * kStructureUnit) / (1024.0 * 1024.0), gpu.beside ? "a second queue brings them" : "there is one queue only, which brings them between the pictures");
    return true;
}

void Meshes::destroy(Gpu& gpu)
{
    if (!parts_) return;
    Parts& p = *parts_;
    {
        const std::lock_guard own(p.lock);
        p.ends = true;
    }
    p.wakes.notify_all();
    for (std::thread& thread : p.threads) thread.join();
    beside_destroy(gpu, p.beside);
    if (p.facts.arrived + p.facts.refused > 0) log_info("{} meshes arrived, {} did not, {} have gone; no frame has worked for it longer than {:.2f} ms", p.facts.arrived, p.facts.refused, p.facts.gone, p.facts.longest_ms);
    for (auto& [number, item] : p.items) p.release(*item);
    for (Parts::Dying& d : p.dying) p.release(*d.item);
    for (const auto& [desc, sampler] : p.samplers) vkDestroySampler(gpu.device, sampler, nullptr);
    buffer_destroy(gpu, p.structures);
    parts_.reset();
}

Handle Meshes::load(const std::filesystem::path& file)
{
    if (!parts_) return {};
    Parts& p = *parts_;
    Handle handle;
    {
        const std::lock_guard own(p.lock);
        handle = p.numbers.take(p.now);
        if (!handle) return {};
        auto item = std::make_unique<Parts::Item>();
        item->handle = handle, item->file = file;
        p.items[handle.number] = std::move(item);
        p.wanted.push_back(handle.number);
    }
    p.wakes.notify_one();
    return handle;
}

const ArrivedMesh* Meshes::find(Handle mesh) const
{
    if (!parts_) return nullptr;
    const std::lock_guard own(parts_->lock);
    const auto found = parts_->items.find(mesh.number);
    return found != parts_->items.end() && found->second->handle == mesh && found->second->state == Parts::State::Ready && !found->second->unwanted ? &found->second->mesh : nullptr;
}

bool Meshes::ready(Handle mesh) const { return find(mesh) != nullptr; }

std::string Meshes::refused(Handle mesh) const
{
    if (!parts_) return "nobody has reserved room for meshes";
    const std::lock_guard own(parts_->lock);
    const auto found = parts_->items.find(mesh.number);
    if (found == parts_->items.end() || found->second->handle != mesh || found->second->unwanted) return "it is not there any more";
    return found->second->state == Parts::State::Refused ? found->second->why : std::string();
}

bool Meshes::unload(Handle mesh)
{
    if (!parts_) return false;
    const std::lock_guard own(parts_->lock);
    const auto found = parts_->items.find(mesh.number);
    if (found == parts_->items.end() || found->second->handle != mesh || found->second->unwanted) return false;
    found->second->unwanted = true;                 // the next frame that finds it at rest takes it away
    return true;
}

// book-begin: meshes-frame
bool Meshes::frame(Gpu& gpu, VkCommandBuffer cmd, uint32_t slot, uint64_t frame)
{
    if (!parts_) return false;
    Parts& p = *parts_;
    const Clock::time_point start = Clock::now();
    p.became_ready = false;
    beside_poll(gpu, p.beside, cmd, frame);
    // Each frame in flight has a table of textures of its own. Whoever is ready is in this one's before anything of him is drawn.
    std::erase_if(p.tables, [&](const Parts::Table& t) {
        if (t.slot != slot) return false;
        if (const Parts::Item* item = p.get(t.mesh)) {
            for (uint32_t i = 0; i < item->images.size(); ++i) texture_table_set(gpu, p.to.table, slot, *item->first_texture + i, item->images[i].view, item->samplers[i]);
        }
        return true;
    });
    std::erase_if(p.dying, [&](Parts::Dying& d) {
        if (frame < d.frame + kPlaceRests) return false;
        p.release(*d.item);
        return true;
    });
    Handle next;
    if (std::unique_lock own(p.lock, std::try_to_lock); own.owns_lock()) {      // a thread has it just now: then in the next frame
        p.now = frame;
        for (auto it = p.items.begin(); it != p.items.end();) {
            Parts::Item& item = *it->second;
            const bool rests = item.state == Parts::State::IsRead || item.state == Parts::State::Ready || item.state == Parts::State::Refused;
            if (item.state == Parts::State::Refused && !std::exchange(item.settled, true)) {
                p.release(item);                    // what it had taken before it turned out that it cannot come; nothing of it is on its way
                p.give_back(item);
                ++p.facts.refused;
            }
            if (rests && item.unwanted) {
                p.give_back(item);
                p.numbers.leave(item.handle), p.numbers.emptied(item.handle.number, frame);
                p.facts.gone += item.state == Parts::State::Ready;
                p.dying.push_back({std::move(it->second), frame});
                it = p.items.erase(it);
                continue;
            }
            if (!next && !p.copying && item.state == Parts::State::IsRead) next = item.handle, item.state = Parts::State::OnItsWay;
            ++it;
        }
    }
    if (next) p.send(next);
    p.facts.longest_ms = std::max(p.facts.longest_ms, std::chrono::duration<double, std::milli>(Clock::now() - start).count());
    return p.became_ready;
}
// book-end: meshes-frame

void Meshes::wait_for_threads()
{
    if (!parts_) return;
    std::unique_lock own(parts_->lock);
    parts_->rests.wait(own, [&] { return parts_->wanted.empty() && parts_->busy == 0; });
}

const Meshes::Facts& Meshes::facts() const
{
    static const Facts none;
    return parts_ ? parts_->facts : none;
}
