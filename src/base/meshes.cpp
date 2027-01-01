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
    if (room.triangles > kMaxCompactTriangles || room.vertices > 3 * kMaxCompactTriangles || room.materials > 1u << 16 || room.textures > TextureTable::kCapacity || room.largest == 0) return "too much room is wanted for meshes that arrive";
    if (room.berths == 0 || room.berths > 16) return "room for meshes has 1 to 16 berths";
    data.room = {.vertices = room.vertices, .attributes = 4 * room.vertices, .indices = 3 * room.triangles, .triangles = room.triangles, .materials = room.materials};
    return {};
}

std::string meshes_room_problem(const TableQuestion& q, uint32_t triangles)
{
    if (compact_answer(q) != TableAnswer::Yes) return {};
    const uint64_t taken = q.table / sizeof(CompactTriangle), left = kMaxCompactTriangles - std::min(taken, kMaxCompactTriangles);
    if (triangles > left) return std::format("room for {} triangles is wanted, but beside those of the scene its table has only {} entries left", triangles, left);
    TableQuestion with = q;
    with.table += triangles * sizeof(CompactTriangle);
    if (compact_answer(with) != TableAnswer::Yes) return std::format("room for {} triangles is wanted, and with that the scene's table of triangles would no longer fit into the memory of this card", triangles);
    return {};
}

struct Meshes::Parts {
    enum class State : uint8_t { Waits, IsRead, OnItsWay, Ready, Refused };
    struct Item {
        Handle handle;
        std::filesystem::path file;
        std::string object;
        uint32_t berth = 0;
        State state = State::Waits;
        bool unwanted = false;                      // unloaded, perhaps before it was there
        bool settled = false;                       // refused, and everything has been given back
        std::string why;
        ArrivedMesh mesh;
        // What it has taken.
        std::optional<uint32_t> first_material, first_texture;      // for all its pieces together
        std::vector<GpuImage> images;
        std::vector<VkSampler> samplers;            // of each of them
        uint32_t wears = 0;                         // so many pictures of the scene's
        struct Piece {
            std::optional<ArrivalRoom> at;
            std::optional<uint32_t> first_structure;
            VkAccelerationStructureKHR structure = VK_NULL_HANDLE;
            // Only until it is ready.
            AccelBlas blas;
            GpuBuffer loose_memory, scratch;
            VkAccelerationStructureKHR loose = VK_NULL_HANDLE;
            VkQueryPool query = VK_NULL_HANDLE;
        };
        std::vector<Piece> pieces;                  // as many as ArrivedMesh::pieces
        // Only until it is ready.
        GpuBuffer staging;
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
    Beside beside;
    std::vector<Table> tables;
    std::vector<Dying> dying;
    Facts facts;
    bool became_ready = false;
    Handle copying;                                 // one after the other, so that all together keep to kCopiedAtOnce

    mutable std::mutex lock;                        // of all that follows
    std::condition_variable wakes, rests, frames;   // frames: another one has begun, so room may have become free
    ComingPlaces numbers{kMostMeshesThatArrive};
    std::map<uint32_t, std::unique_ptr<Item>> items;    // by number
    std::deque<uint32_t> wanted;
    uint32_t busy = 0, stuck = 0;                   // threads that read; of these, so many wait for room
    bool ends = false;
    uint32_t largest = kMostTrianglesInOne;
    struct Berth {
        Room vertices, attributes, indices, triangles, materials, textures, structures;
        bool rests() const { return vertices.rests() || attributes.rests() || indices.rests() || triangles.rests() || materials.rests() || textures.rests() || structures.rests(); }
    };
    std::vector<Berth> berths;
    std::vector<std::pair<SamplerDesc, VkSampler>> samplers;
    std::vector<std::thread> threads;

    explicit Parts(Gpu& g, const Targets& t) : gpu(g), to(t) {}

    // Threads: everything that needs neither a queue nor a frame.
    void work()
    {
        thread_steps_back();                        // the frame comes first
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
            if (!item.why.empty() && !item.unwanted) log_warn("the mesh '{}' does not arrive: {}", path_text(item.file), item.why);
            rests.notify_all();
        }
    }

    std::string read(Item& item)
    {
        std::vector<Arrival> arrivals;
        if (std::string why = arrival_read(item.file, {.bake = true, .compress = to.bc, .cache = to.cache, .known = &to.known}, arrivals, largest, item.object); !why.empty()) return why;
        item.pieces.resize(arrivals.size());
        std::vector<TextureData> pictures = std::move(arrivals.front().data.textures);
        const auto materials_count = static_cast<uint32_t>(arrivals.front().data.materials.size());
        // What the scene has already keeps its number there; only the others come along.
        std::vector<TextureData> sizes;                             // materials ask for them
        std::vector<uint32_t> numbers_of;                           // in the table; for those that come along at first only the how manieth they are
        uint32_t count = 0, highest = 0;
        for (const TextureData& t : pictures) {
            sizes.push_back({.width = t.width, .height = t.height});
            numbers_of.push_back(t.there != TextureData::kNotThere ? t.there : count++);
        }
        const std::vector<TextureData> all = std::exchange(pictures, {});
        for (const TextureData& t : all) if (t.there == TextureData::kNotThere) pictures.push_back(t);
        item.wears = static_cast<uint32_t>(all.size()) - count;
        for (const TextureData& t : pictures) {
            if (std::string why = texture_image_problem(t.baked); !why.empty()) return why;
            if (t.baked.format != TextureFormat::Rgba8 && !gpu.bc_textures) return "this GPU cannot read compressed textures";
        }
        if (std::string why = wait_for_room(item, arrivals, pictures, materials_count); !why.empty()) return why;
        arrivals.front().data.textures = std::move(sizes);
        for (size_t i = 0; i < all.size(); ++i) {
            if (all[i].there == TextureData::kNotThere) numbers_of[i] += *item.first_texture;
            highest = std::max(highest, numbers_of[i]);
        }
        const std::vector<GpuMaterial> own_materials = gpu_materials(arrivals.front().data, numbers_of);
        for (size_t i = 0; i < arrivals.size(); ++i) {
            Arrival& a = arrivals[i];
            const std::string problem = scene_data_problem(a.data, a.packed, own_materials, a.rows, highest + 1);
            if (!problem.empty()) return problem;
            arrival_shift(a, *item.pieces[i].at);
        }
        if (std::string why = write(item, arrivals, own_materials, pictures); !why.empty()) return why;
        for (size_t i = 0; i < arrivals.size(); ++i) {
            if (std::string why = describe(item.pieces[i], arrivals[i]); !why.empty()) return why;
            // From here on the card has it.
            Arrival& a = arrivals[i];
            a.packed.words = {}, a.triangles = {}, a.data.vertices = {}, a.data.indices = {}, a.data.textures = {};
            item.mesh.pieces.push_back({.arrival = std::move(a)});
        }
        return {};
    }

    // Something may just be leaving its berth: then it waits, and keeps what it has read. Nobody waits for what will never come.
    std::string wait_for_room(Item& item, const std::vector<Arrival>& arrivals, const std::vector<TextureData>& pictures, uint32_t materials_count)
    {
        std::unique_lock own(lock);
        while (true) {
            std::string why = take_room(item, arrivals, pictures, materials_count);
            if (why.empty() || ends) return why;
            if (item.unwanted) return "nobody wants it any more";
            const bool leaves = berths[item.berth].rests() || std::ranges::any_of(items, [&](const auto& i) { return i.second.get() != &item && i.second->berth == item.berth && i.second->unwanted; });
            if (!leaves) return why;
            ++stuck, rests.notify_all();
            frames.wait_for(own, std::chrono::milliseconds(20));
            --stuck;
        }
    }

    // With the lock. Everything or nothing.
    std::string take_room(Item& item, const std::vector<Arrival>& arrivals, const std::vector<TextureData>& pictures, uint32_t materials_count)
    {
        Berth& b = berths[item.berth];
        const auto nothing = [&](std::string why) {
            for (Item::Piece& piece : item.pieces) if (piece.at) b.vertices.put_back(piece.at->vertices), b.attributes.put_back(piece.at->attributes), b.indices.put_back(piece.at->indices), b.triangles.put_back(piece.at->triangles), piece.at.reset();
            if (item.first_material) b.materials.put_back(*std::exchange(item.first_material, std::nullopt));
            if (item.first_texture) b.textures.put_back(*std::exchange(item.first_texture, std::nullopt));
            return why;
        };
        item.first_material = b.materials.take(materials_count, now);
        if (!pictures.empty()) item.first_texture = b.textures.take(static_cast<uint32_t>(pictures.size()), now);
        if (!item.first_material || (!pictures.empty() && !item.first_texture)) return nothing(std::format("no room for its {} materials and {} textures", materials_count, pictures.size()));
        for (size_t i = 0; i < arrivals.size(); ++i) {
            const ArrivalRoom needs = arrival_needs(arrivals[i]);
            const auto v = b.vertices.take(needs.vertices, now), w = b.attributes.take(needs.attributes, now), n = b.indices.take(needs.indices, now), t = b.triangles.take(needs.triangles, now);
            if (!v || !w || !n || !t) {
                if (v) b.vertices.put_back(*v);
                if (w) b.attributes.put_back(*w);
                if (n) b.indices.put_back(*n);
                if (t) b.triangles.put_back(*t);
                return nothing(std::format("no room for {} vertices and {} triangles of it", needs.vertices, needs.triangles));
            }
            item.pieces[i].at = {.vertices = *v, .attributes = *w, .indices = *n, .triangles = *t, .materials = *item.first_material};
        }
        item.samplers.clear();
        for (const TextureData& texture : pictures) {
            auto known = std::ranges::find(samplers, texture.sampler, &std::pair<SamplerDesc, VkSampler>::first);
            if (known == samplers.end()) {
                VkSampler sampler = VK_NULL_HANDLE;
                if (!sampler_create(gpu, sampler, wrapped(texture.sampler.u), wrapped(texture.sampler.v), texture.sampler.nearest)) return nothing("no sampler");
                known = samplers.insert(samplers.end(), {texture.sampler, sampler});
            }
            item.samplers.push_back(known->second);
        }
        return {};
    }

    // Everything one after the other into one piece of memory, and what goes where.
    std::string write(Item& item, const std::vector<Arrival>& arrivals, const std::vector<GpuMaterial>& own_materials, const std::vector<TextureData>& pictures)
    {
        struct Part {
            const void* from;
            size_t bytes;
            VkBuffer to;
            VkDeviceSize offset;
        };
        std::vector<Part> parts = {{own_materials.data(), own_materials.size() * sizeof(GpuMaterial), to.model.materials.buffer, VkDeviceSize{*item.first_material} * sizeof(GpuMaterial)}};
        for (size_t i = 0; i < arrivals.size(); ++i) {
            const Arrival& a = arrivals[i];
            const ArrivalRoom needs = arrival_needs(a), &at = *item.pieces[i].at;
            parts.push_back({a.packed.words.data(), size_t{needs.vertices} * kPositionBytes, to.model.vertices.buffer, VkDeviceSize{at.vertices} * kPositionBytes});
            parts.push_back({a.packed.words.data() + size_t{needs.vertices} * kPositionWords, size_t{needs.attributes} * 4, to.model.vertices.buffer, VkDeviceSize{at.attributes} * 4});
            parts.push_back({a.data.indices.data(), size_t{needs.indices} * 4, to.model.indices.buffer, VkDeviceSize{at.indices} * 4});
            if (to.triangles.triangles.buffer) parts.push_back({a.triangles.data(), a.triangles.size() * sizeof(CompactTriangle), to.triangles.triangles.buffer, VkDeviceSize{at.triangles} * sizeof(CompactTriangle)});
        }
        VkDeviceSize bytes = 0;
        std::vector<VkDeviceSize> starts;
        const auto place = [&](size_t size) {
            starts.push_back(bytes);
            bytes += (size + 15) / 16 * 16;         // no block of a texture is larger
        };
        for (const Part& p : parts) place(p.bytes);
        for (const TextureData& t : pictures) place(t.baked.bytes.size());
        if (!buffer_create(gpu, bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, item.staging)) return "no memory to bring it to the card";
        for (size_t i = 0; i < parts.size(); ++i) {
            if (!buffer_write(gpu, item.staging, parts[i].from, parts[i].bytes, starts[i])) return "its data cannot be written";
            for (VkDeviceSize done = 0; done < parts[i].bytes; done += kCopiedAtOnce) {
                const VkDeviceSize size = std::min<VkDeviceSize>(parts[i].bytes - done, kCopiedAtOnce);
                item.copies.push_back({.to = parts[i].to, .bytes = {.srcOffset = starts[i] + done, .dstOffset = parts[i].offset + done, .size = size}, .size = size});
            }
        }
        for (size_t i = 0; i < pictures.size(); ++i) {
            const TextureImage& image = pictures[i].baked;
            const VkDeviceSize start = starts[parts.size() + i];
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
        return {};
    }

    // A structure, still loose: room for it and to work in.
    std::string describe(Item::Piece& piece, const Arrival& arrival)
    {
        const AccelInputs inputs = {.vertices = {to.model.vertices.address, to.model.vertices.size}, .indices = {to.model.indices.address, to.model.indices.size}};
        piece.blas = accel_describe(arrival.plan, inputs).at(0);
        std::vector<uint32_t> counts;
        for (const VkAccelerationStructureBuildRangeInfoKHR& range : piece.blas.ranges) counts.push_back(range.primitiveCount);
        const VkAccelerationStructureBuildGeometryInfoKHR info = build_info(piece.blas);
        VkAccelerationStructureBuildSizesInfoKHR size = {.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR};
        vkGetAccelerationStructureBuildSizesKHR(gpu.device, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &info, counts.data(), &size);
        const VkQueryPoolCreateInfo query = {.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO, .queryType = VK_QUERY_TYPE_ACCELERATION_STRUCTURE_COMPACTED_SIZE_KHR, .queryCount = 1};
        const VkBufferUsageFlags address = VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
        if (!buffer_create(gpu, size.accelerationStructureSize, VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR | address, false, piece.loose_memory, kStructureUnit) ||
            !buffer_create(gpu, size.buildScratchSize, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | address, false, piece.scratch, scratch_alignment) ||
            !structure_create(gpu, piece.loose_memory, 0, size.accelerationStructureSize, piece.loose) || vkCreateQueryPool(gpu.device, &query, nullptr, &piece.query) != VK_SUCCESS) {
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
            if (last) build(cmd, *own, 0);
        }, [this, handle, last] { last ? compact(handle, 0) : send(handle); });
        if (sent) return;
        copying = {};
        refuse(handle, "it could not be sent to the card");
    }

    // then a loose structure is built for the first piece,
    void build(VkCommandBuffer cmd, const Item& item, size_t number)
    {
        const Item::Piece& piece = item.pieces[number];
        if (number == 0) {
            for (const GpuImage& image : item.images) {
                image_barrier(cmd, image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, kCopy, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
            }
            memory_barrier(cmd, kCopy, VK_ACCESS_2_TRANSFER_WRITE_BIT, kBuild, VK_ACCESS_2_SHADER_READ_BIT);
        }
        VkAccelerationStructureBuildGeometryInfoKHR info = build_info(piece.blas);
        info.dstAccelerationStructure = piece.loose;
        info.scratchData.deviceAddress = piece.scratch.address;
        const VkAccelerationStructureBuildRangeInfoKHR* ranges = piece.blas.ranges.data();
        vkCmdBuildAccelerationStructuresKHR(cmd, 1, &info, &ranges);
        memory_barrier(cmd, kBuild, kWrite, kBuild, kRead);
        vkCmdResetQueryPool(cmd, piece.query, 0, 1);
        vkCmdWriteAccelerationStructuresPropertiesKHR(cmd, 1, &piece.loose, VK_QUERY_TYPE_ACCELERATION_STRUCTURE_COMPACTED_SIZE_KHR, piece.query, 0);
    }

    // and when its size is known, it moves to where it stays. In the same frame the next piece is built.
    void compact(Handle handle, size_t number)
    {
        Item* item = get(handle);
        if (!item || item->state != State::OnItsWay) return;        // refused because of another piece
        Item::Piece& piece = item->pieces[number];
        VkDeviceSize size = 0;
        if (vkGetQueryPoolResults(gpu.device, piece.query, 0, 1, sizeof(size), &size, sizeof(size), VK_QUERY_RESULT_64_BIT) != VK_SUCCESS || size == 0) return refuse(handle, "nobody knows how large its structure is");
        {
            const std::lock_guard own(lock);        // a thread may be asking whether anything rests there
            piece.first_structure = berths[item->berth].structures.take(static_cast<uint32_t>((size + kStructureUnit - 1) / kStructureUnit), now);
        }
        if (!piece.first_structure) return refuse(handle, std::format("no room for a structure of {} KiB", size / 1024));
        if (!structure_create(gpu, structures, VkDeviceSize{*piece.first_structure} * kStructureUnit, size, piece.structure)) return refuse(handle, "its structure cannot be made");
        const size_t next = number + 1;
        const bool more = next < item->pieces.size();
        const bool sent = beside_send(gpu, beside, [this, handle, number, next, more](VkCommandBuffer cmd) {
            const Item* own = get(handle);
            if (!own) return;
            memory_barrier(cmd, kBuild, kWrite, kBuild, kRead | kWrite);
            const VkCopyAccelerationStructureInfoKHR copy = {.sType = VK_STRUCTURE_TYPE_COPY_ACCELERATION_STRUCTURE_INFO_KHR, .src = own->pieces[number].loose, .dst = own->pieces[number].structure, .mode = VK_COPY_ACCELERATION_STRUCTURE_MODE_COMPACT_KHR};
            vkCmdCopyAccelerationStructureKHR(cmd, &copy);
            if (more) build(cmd, *own, next);
        }, [this, handle, next, more] { more ? compact(handle, next) : arrived(handle); });
        if (!sent) refuse(handle, "it could not be sent to the card");
    }
    // book-end: meshes-send

    void arrived(Handle handle)
    {
        Item* item = get(handle);
        if (!item || item->state != State::OnItsWay) return;
        for (size_t i = 0; i < item->pieces.size(); ++i) {
            const VkAccelerationStructureDeviceAddressInfoKHR info = {.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR, .accelerationStructure = item->pieces[i].structure};
            ArrivedPiece& piece = item->mesh.pieces[i];
            piece.entry = piece.arrival.plan.instances.at(0);
            piece.entry.accelerationStructureReference = vkGetAccelerationStructureDeviceAddressKHR(gpu.device, &info);
        }
        release_working_memory(*item);
        for (uint32_t slot = 0; slot < kFramesInFlight && !item->images.empty(); ++slot) tables.push_back({handle, slot});
        ++facts.arrived;
        became_ready = true;
        log_info("arrived: {}{}, {} pieces, {} pictures of its own and {} that were here", path_text(item->file.filename()), item->object.empty() ? "" : " (" + item->object + ")", item->pieces.size(), item->images.size(), item->wears);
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
        buffer_destroy(gpu, item.staging);
        for (Item::Piece& piece : item.pieces) {
            for (GpuBuffer* buffer : {&piece.loose_memory, &piece.scratch}) buffer_destroy(gpu, *buffer);
            if (piece.loose) vkDestroyAccelerationStructureKHR(gpu.device, std::exchange(piece.loose, VK_NULL_HANDLE), nullptr);
            if (piece.query) vkDestroyQueryPool(gpu.device, std::exchange(piece.query, VK_NULL_HANDLE), nullptr);
            piece.blas = {};
        }
        item.copies = {};
    }
    void release(Item& item)
    {
        release_working_memory(item);
        for (Item::Piece& piece : item.pieces) if (piece.structure) vkDestroyAccelerationStructureKHR(gpu.device, std::exchange(piece.structure, VK_NULL_HANDLE), nullptr);
        for (GpuImage& image : item.images) image_destroy(gpu, image);
        item.images.clear();
    }
    // With the lock. Its room rests by itself.
    void give_back(Item& item)
    {
        Berth& b = berths[item.berth];
        for (Item::Piece& piece : item.pieces) {
            if (piece.at) {
                b.vertices.give_back(piece.at->vertices, now), b.attributes.give_back(piece.at->attributes, now), b.indices.give_back(piece.at->indices, now), b.triangles.give_back(piece.at->triangles, now);
                piece.at.reset();
            }
            if (piece.first_structure) b.structures.give_back(*std::exchange(piece.first_structure, std::nullopt), now);
        }
        if (item.first_material) b.materials.give_back(*std::exchange(item.first_material, std::nullopt), now);
        if (item.first_texture) b.textures.give_back(*std::exchange(item.first_texture, std::nullopt), now);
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
    p.largest = room.largest;
    // Each berth gets its share of everything. The textures' numbers are taken now; until somebody has one, nobody asks for it.
    const uint32_t n = room.berths;
    const auto share = [n](uint32_t first, uint32_t count, uint32_t i) { return Room(first + count / n * i, count / n); };
    for (uint32_t i = 0; i < n; ++i) {
        p.berths.push_back({.vertices = share(to.model.first_free.vertices, room.vertices, i), .attributes = share(to.model.first_free.attributes, 4 * room.vertices, i), .indices = share(to.model.first_free.indices, 3 * room.triangles, i),
                            .triangles = share(to.triangles.first_free, room.triangles, i), .materials = share(to.model.first_free.materials, room.materials, i), .textures = share(to.table.count, room.textures, i), .structures = share(0, units, i)});
    }
    to.table.count += room.textures;
    for (uint32_t i = 0; i < kThreads; ++i) p.threads.emplace_back([&p] { p.work(); });
    log_info("room for meshes that arrive: {} vertices, {} triangles, {} materials, {} textures, {:.1f} MiB of structures, {}; {}", room.vertices, room.triangles, room.materials, room.textures,
             static_cast<double>(VkDeviceSize{units} * kStructureUnit) / (1024.0 * 1024.0), n == 1 ? "all in one" : std::format("in {} berths", n), gpu.beside ? "a second queue brings them" : "there is one queue only, which brings them between the pictures");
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
    p.wakes.notify_all(), p.frames.notify_all();
    for (std::thread& thread : p.threads) thread.join();
    beside_destroy(gpu, p.beside);
    if (p.facts.arrived + p.facts.refused > 0) log_info("{} meshes arrived, {} did not, {} have gone; no frame has worked for it longer than {:.2f} ms", p.facts.arrived, p.facts.refused, p.facts.gone, p.facts.longest_ms);
    for (auto& [number, item] : p.items) p.release(*item);
    for (Parts::Dying& d : p.dying) p.release(*d.item);
    for (const auto& [desc, sampler] : p.samplers) vkDestroySampler(gpu.device, sampler, nullptr);
    buffer_destroy(gpu, p.structures);
    parts_.reset();
}

Handle Meshes::load(const std::filesystem::path& file, std::string_view object, uint32_t berth)
{
    if (!parts_) return {};
    Parts& p = *parts_;
    Handle handle;
    {
        const std::lock_guard own(p.lock);
        handle = p.numbers.take(p.now);
        if (!handle) return {};
        auto item = std::make_unique<Parts::Item>();
        item->handle = handle, item->file = file, item->object = object, item->berth = std::min(berth, static_cast<uint32_t>(p.berths.size()) - 1);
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

MeshShape shape_of(const ArrivedMesh& mesh)
{
    MeshShape shape;
    for (const ArrivedPiece& piece : mesh.pieces) {
        const Arrival& a = piece.arrival;
        for (size_t i = 0; i < a.rows.size() && i < a.draws.size(); ++i) shape.parts.push_back({a.rows[i].first_index, a.draws[i].index_count, a.rows[i].first_vertex, a.draws[i].double_sided});
        for (const Primitive& part : a.data.primitives) shape.min = glm::min(shape.min, part.min), shape.max = glm::max(shape.max, part.max);
    }
    return shape;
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
    p.frames.notify_all();
    if (next) p.send(next);
    p.facts.longest_ms = std::max(p.facts.longest_ms, std::chrono::duration<double, std::milli>(Clock::now() - start).count());
    return p.became_ready;
}
// book-end: meshes-frame

void Meshes::wait_for_threads()
{
    if (!parts_) return;
    std::unique_lock own(parts_->lock);
    parts_->rests.wait(own, [&] { return parts_->wanted.empty() && parts_->busy == parts_->stuck; });
}

bool Meshes::finish(Gpu& gpu)
{
    if (!parts_) return true;
    Parts& p = *parts_;
    while (true) {
        if (!beside_finish(gpu, p.beside)) return false;
        wait_for_threads();
        Handle next;
        {
            const std::lock_guard own(p.lock);
            for (auto& [number, item] : p.items) {
                if (item->state != Parts::State::IsRead || item->unwanted) continue;
                next = item->handle, item->state = Parts::State::OnItsWay;
                break;
            }
        }
        if (!next) return true;
        p.send(next);
    }
}

const Meshes::Facts& Meshes::facts() const
{
    static const Facts none;
    return parts_ ? parts_->facts : none;
}
