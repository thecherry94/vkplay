#include "base/comings.h"

#include "base/accel_plan.h"
#include "base/log.h"
#include "base/roundness.h"
#include "base/vk_util.h"

#include <algorithm>
#include <cstring>
#include <format>
#include <utility>

// book-begin: reserve
std::string comings_reserve(ModelData& data, std::span<const ComingWish> wishes)
{
    std::vector<NodeData> places;
    uint32_t moving = 0;
    for (size_t w = 0; w < wishes.size(); ++w) {
        const ComingWish& wish = wishes[w];
        const auto bad = [&](const char* what) { return std::format("run {}: {}", w, what); };
        if (wish.meshes.empty() || wish.count < wish.meshes.size()) return bad("it needs a place for each of its meshes, and at least one");
        if (wish.count > kMostPlaces || data.nodes.size() + places.size() + wish.count > kMostPlaces) return bad("too many places");
        for (size_t i = 0; i < wish.meshes.size(); ++i) {
            const uint32_t number = wish.meshes[i];
            if (number >= data.meshes.size() || data.meshes[number].primitive_count == 0) return bad("a mesh that does not exist");
            if (std::ranges::count(wish.meshes, number) > 1) return bad("a mesh is named twice");
            const MeshRange& mesh = data.meshes[number];
            if (mesh.primitive_count != data.meshes[wish.meshes[0]].primitive_count) return bad("its meshes have different numbers of parts");
            if (mesh.windy != Windy::No && wish.kind != Kind::Sways) return bad("a mesh that wind bends has to sway");
            for (uint32_t k = 0; k < mesh.primitive_count; ++k) {
                const Primitive& part = data.primitives[mesh.first_primitive + k];
                const MaterialData& m = data.materials[part.material];
                if (m.pane > 0 || m.clear > 0) return bad("glass and water cannot come and go yet");
                if (std::ranges::any_of(data.skinned, [&](const SkinnedPart& s) { return s.primitive == mesh.first_primitive + k; })) return bad("a mesh with joints belongs to one body");
            }
        }
        for (uint32_t i = 0; i < wish.count; ++i) {
            NodeData n = {.mesh = wish.meshes[i % wish.meshes.size()], .name = "reserved", .reserved = static_cast<uint32_t>(w + 1)};
            if (wish.kind == Kind::Sways) n.sways = 1;
            if (wish.kind == Kind::Moves) {
                n.moving = static_cast<uint32_t>(data.animation.nodes.size()) + moving++;
                n.travels = true;
            }
            places.push_back(std::move(n));
        }
    }
    // Only now, when nothing can be refused any more.
    data.nodes.insert(data.nodes.end(), places.begin(), places.end());
    data.animation.nodes.resize(data.animation.nodes.size() + moving);
    if (!data.animation.names.empty()) data.animation.names.resize(data.animation.nodes.size(), "reserved");
    model_moving_last(data);
    return {};
}
// book-end: reserve

bool Comings::create(Gpu& gpu, const ModelData& data, const ComingTargets& to, std::span<const uint32_t> first, std::span<const AgedThing> things)
{
    uint32_t entry = 0, reserved_entry = 0, reserved_row = 0, place = 0, rows = 0, hands = 0;
    std::vector<uint32_t> draw_of(data.instances.size(), UINT32_MAX);
    for (uint32_t i = 0; i < to.model.draws.size(); ++i) draw_of[to.model.draws[i].instance] = i;
    const uint32_t first_sway = to.moving.first_instance - to.moving.swaying;
    // In the tables what rests stands before what sways, and that before what moves. But runs have the numbers of the wishes.
    uint32_t wishes = 0;
    for (const NodeData& node : data.nodes) wishes = std::max(wishes, node.reserved);
    runs_.resize(wishes), patterns_.resize(wishes), hands_before_.resize(wishes), sway_before_.resize(wishes);
    for (; entry < data.nodes.size(); ++entry) {
        const NodeData& node = data.nodes[entry];
        if (!node.reserved) continue;
        const uint32_t parts = data.meshes[node.mesh].primitive_count;
        ComingRun run = {.kind = node.moving != kNoNode ? Kind::Moves : node.sways > 0 ? Kind::Sways : Kind::Rests, .parts = parts, .first_place = place, .first_entry = entry, .first_row = node.first_instance};
        while (entry + run.count < data.nodes.size() && data.nodes[entry + run.count].reserved == node.reserved) ++run.count;
        std::vector<Pattern> patterns;
        for (uint32_t i = 0; i < run.count; ++i) {
            const NodeData& n = data.nodes[entry + i];
            if (i > 0 && n.mesh == run.meshes[0]) break;
            run.meshes.push_back(n.mesh);
            Pattern p = {.entry = to.accel.reserved.at(reserved_entry + i)};
            for (uint32_t k = 0; k < parts; ++k) {
                const uint32_t row = n.first_instance + k;
                const Primitive& part = data.primitives[data.instances[row].primitive];
                p.rows.push_back(to.model.reserved.at(reserved_row + i * parts + k));
                if (!first.empty()) p.first.push_back(first[row]);
                if (!things.empty()) p.things.push_back(things[row]);
                p.draws.push_back(to.model.draws.at(draw_of[row]));
                p.min.push_back(part.min), p.max.push_back(part.max);
                p.rises.push_back(rise_of(data, data.instances[row].primitive));
                if (run.kind == Kind::Sways && row - first_sway < to.skinning.starts.size()) p.ways.push_back(to.skinning.starts[row - first_sway]);
            }
            if (run.kind == Kind::Sways) {
                const auto own = std::ranges::find(to.model.sway.places, entry + i, &SwayPlace::listed);
                if (own == to.model.sway.places.end()) return false;
                p.sway = *own;
            }
            patterns.push_back(std::move(p));
        }
        run.places = ComingPlaces(run.count);
        const size_t wish = node.reserved - 1;
        hands_before_[wish] = hands;
        if (run.kind == Kind::Moves) hands += run.count;
        if (run.kind == Kind::Sways) sway_before_[wish] = static_cast<uint32_t>(std::ranges::find(to.model.sway.places, entry, &SwayPlace::listed) - to.model.sway.places.begin());
        log_info("room for {} things that {}, of {} kinds", run.count, run.kind == Kind::Rests ? "stay where they are" : run.kind == Kind::Sways ? "sway" : "move", run.meshes.size());
        place += run.count, rows += run.count * parts;
        reserved_entry += run.count, reserved_row += run.count * parts;
        entry += run.count - 1;                             // the loop goes on behind it
        runs_[wish] = std::move(run);
        patterns_[wish] = std::move(patterns);
    }
    if (runs_.empty()) return true;
    draw_of_ = std::move(draw_of);
    where_.assign(place, glm::mat4(1.0f));
    const VkDeviceSize most = VkDeviceSize{rows} * (sizeof(GpuInstance) + 2 * sizeof(uint32_t) + sizeof(AgedThing)) + VkDeviceSize{place} * sizeof(SwayPlace);
    for (GpuBuffer& staging : staging_) if (!buffer_create(gpu, most, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, staging)) return false;
    instances_.to = to.model.instances.buffer, triangles_.to = to.triangles.first.buffer, things_.to = to.ages.things.buffer, places_.to = to.sway.places.buffer, ways_.to = to.skinning.first_way.buffer;
    return true;
}

void Comings::destroy(Gpu& gpu)
{
    if (facts_.changes > 0) log_info("{} things came and {} went, in {} frames; at most {} at once; {} top levels were built anew because too many had come from afar", facts_.came, facts_.went, facts_.changes, facts_.most_at_once, facts_.builds);
    for (GpuBuffer& staging : staging_) buffer_destroy(gpu, staging);
    *this = {};
}

void Comings::refuse(const std::string& why)
{
    if (!std::exchange(refused_, true)) log_warn("a thing could not come: {}. Others that follow are not named", why);
}

Handle Comings::spawn(uint32_t run, uint32_t mesh, const glm::mat4& world, float sways, bool now)
{
    if (run >= runs_.size()) return refuse("there is no such run"), Handle{};
    ComingRun& r = runs_[run];
    const auto kind = std::ranges::find(r.meshes, mesh);
    if (kind == r.meshes.end()) return refuse("its run was not reserved for this mesh"), Handle{};
    if (!accel_usable(world)) return refuse("it is flat, or beyond all sensible numbers"), Handle{};
    if (r.kind == Kind::Sways && !(sways > 0 && sways <= kMostSway && glm::length(world[3]) < 1e6f)) return refuse("it gives way impossibly far"), Handle{};
    const Handle handle = r.places.take(frame_);
    if (!handle) return refuse(std::format("all {} places of its run are taken", r.count)), Handle{};
    changes_.want(r.first_place + handle.number, {.there = true, .mesh = static_cast<uint32_t>(kind - r.meshes.begin()), .world = world, .sways = sways}, now);
    return handle;
}

bool Comings::remove(uint32_t run, Handle handle, bool now)
{
    if (run >= runs_.size() || !runs_[run].places.leave(handle)) return false;
    changes_.want(runs_[run].first_place + handle.number, {}, now);
    hands_.erase(runs_[run].first_place + handle.number);
    return true;
}

bool Comings::move(uint32_t run, Handle handle, const glm::mat4& world)
{
    if (run >= runs_.size() || runs_[run].kind != Kind::Moves || !runs_[run].places.has(handle) || !accel_usable(world)) return false;
    hands_.insert_or_assign(runs_[run].first_place + handle.number, world);
    return true;
}

ComingRun* Comings::run_of(uint32_t place)
{
    for (ComingRun& run : runs_) if (place - run.first_place < run.count) return &run;
    return nullptr;
}

void Comings::write(Rows& rows, VkDeviceSize offset, const void* from, VkDeviceSize size)
{
    if (!rows.copies.empty() && rows.copies.back().dstOffset + rows.copies.back().size == offset && rows.copies.back().srcOffset + rows.copies.back().size == bytes_.size()) rows.copies.back().size += size;
    else rows.copies.push_back({bytes_.size(), offset, size});
    const auto* bytes = static_cast<const uint8_t*>(from);
    bytes_.insert(bytes_.end(), bytes, bytes + size);
}

// book-begin: put
// One place becomes something else, in every table that has a row for it.
void Comings::put(const ComingRun& run, uint32_t place, const ComingChange& change, const ComingTargets& to)
{
    const uint32_t number = place - run.first_place, entry = run.first_entry + number, row = run.first_row + number * run.parts;
    const uint32_t objects = to.accel.objects, moving = static_cast<uint32_t>(to.accel.moving.size());
    const Pattern& p = patterns_[static_cast<size_t>(&run - runs_.data())][change.mesh];
    VkAccelerationStructureInstanceKHR listed = p.entry;
    listed.instanceCustomIndex = row & 0xffffffu;
    // Whoever goes stays in the tree where he was, and no ray sees him; then a refit is enough for him to go and for the next one to come.
    const bool stranger = change.there && comes_as_stranger(where_[place], change.world);
    if (change.there) where_[place] = change.world;
    else listed.mask = 0;
    accel_place(listed, where_[place]);
    const bool mirrored = is_mirrored(change.world);
    const glm::mat4 rows = glm::transpose(change.world);
    if (run.kind == Kind::Moves) {
        // Whatever moves is written anew in every frame from these lists.
        MovingScene::ByHand& hand = to.moving.by_hand[hands_before_[static_cast<size_t>(&run - runs_.data())] + number];
        hand = {.world = where_[place], .there = change.there, .fresh = true};
        listed.mask = p.entry.mask;                         // accel_place_moving parks him
        to.accel.moving[entry - (objects - moving)] = listed;
    } else {
        rows_now_.push_back({entry, listed, stranger});
    }
    for (uint32_t k = 0; k < run.parts; ++k) {
        ModelDraw& draw = to.model.draws[draw_of_[row + k]];
        draw.hidden = !change.there;
        if (!change.there) continue;                        // nobody comes here any more, so nobody reads the rest
        GpuInstance object = p.rows[k];
        for (int r = 0; r < 3; ++r) object.world[r] = rows[r];
        // What of the flags depends on the place and the size.
        object.material_flags = (object.material_flags & ~(kInstanceMirrored << 24 | kCoarseMesh)) | (mirrored ? kInstanceMirrored << 24 : 0u) | (rise_shows(p.rises[k], change.world) ? kCoarseMesh : 0u);
        const ModelDraw& like = p.draws[k];
        draw = {.first_index = like.first_index, .index_count = like.index_count, .instance = row + k, .material = like.material, .masked = like.masked, .double_sided = like.double_sided, .mirrored = mirrored};
        world_box(change.world, p.min[k], p.max[k], draw.min, draw.max);
        if (run.kind == Kind::Moves) {
            const uint32_t part = row + k - to.moving.first_instance;
            to.moving.instances[part] = object;
            to.moving.parts[part].min = p.min[k], to.moving.parts[part].max = p.max[k];
        } else {
            write(instances_, VkDeviceSize{row + k} * sizeof(GpuInstance), &object, sizeof(object));
        }
        if (!p.first.empty()) write(triangles_, VkDeviceSize{row + k} * sizeof(uint32_t), &p.first[k], sizeof(uint32_t));
        if (!p.things.empty()) write(things_, VkDeviceSize{row + k} * sizeof(AgedThing), &p.things[k], sizeof(AgedThing));
        if (run.kind == Kind::Sways) {
            const glm::vec3 reach(sway_reach(change.sways, draw.max.y - draw.min.y));       // room for where the wind takes it
            draw.min -= reach, draw.max += reach;
            const uint32_t swaying = row + k - (to.moving.first_instance - to.moving.swaying);
            if (!p.ways.empty()) {
                write(ways_, VkDeviceSize{swaying} * sizeof(uint32_t), &p.ways[k], sizeof(uint32_t));
                to.skinning.starts[swaying] = p.ways[k];
            }
        }
    }
    if (run.kind == Kind::Sways && change.there) {
        SwayPlace sway = p.sway;
        const uint32_t own = sway_before_[static_cast<size_t>(&run - runs_.data())] + number;
        sway.place = {change.world[3].x, change.world[3].z}, sway.sways = change.sways, sway.up = glm::vec3(change.world[1]);
        sway.instance = row, sway.listed = entry;
        write(places_, VkDeviceSize{own} * sizeof(SwayPlace), &sway, sizeof(sway));
        to.sway.calm = 0;                                   // even if there is no wind just now: it has to lean once
    }
}
// book-end: put

// book-begin: comings-record
bool Comings::record(Gpu& gpu, VkCommandBuffer cmd, uint32_t slot, uint64_t frame, double seconds, const ComingTargets& to, uint32_t mistake)
{
    frame_ = frame;
    rows_now_ = {};
    const std::map<uint32_t, ComingChange> changes = changes_.take(seconds);
    bytes_.clear();
    for (Rows* rows : {&instances_, &triangles_, &things_, &places_, &ways_}) rows->copies.clear();
    for (const auto& [place, change] : changes) {
        ComingRun* run = run_of(place);
        if (!run) continue;
        put(*run, place, change, to);
        if (!change.there) run->places.emptied(place - run->first_place, frame);
        ++(change.there ? facts_.came : facts_.went);
    }
    // Somebody who is moved by hand is so in every frame, as soon as he is there.
    std::erase_if(hands_, [&](const auto& hand) {
        const ComingRun* run = run_of(hand.first);
        MovingScene::ByHand& own = to.moving.by_hand[hands_before_[static_cast<size_t>(run - runs_.data())] + hand.first - run->first_place];
        if (own.there) own.world = hand.second;
        return own.there;
    });
    if (!changes.empty()) {
        ++facts_.changes;
        facts_.most_at_once = std::max(facts_.most_at_once, static_cast<uint32_t>(changes.size()));
        if (changes_.in_a_row() == 60 && !std::exchange(dear_, true)) log_info("something insists on changing the scene in every frame, and does not wait for others");
    }
    if (!bytes_.empty()) {
        if (!buffer_write(gpu, staging_[slot], bytes_.data(), bytes_.size())) return false;
        // There is one of each of these tables. The frame before keeps its numbers until its last ray is done.
        memory_barrier(cmd, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
        for (const Rows* rows : {&instances_, &triangles_, &things_, &places_, &ways_}) {
            if (!rows->copies.empty() && rows->to) vkCmdCopyBuffer(cmd, staging_[slot].buffer, rows->to, static_cast<uint32_t>(rows->copies.size()), rows->copies.data());
        }
        memory_barrier(cmd, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT);
    }
    // There are two lists of entries. This frame's gets what has changed now, and what changed in the frame before, when it was the turn of the other.
    std::vector<AccelRow> all = std::exchange(rows_later_, rows_now_);
    if (mistake == kBreakOneList) all.clear();
    all.insert(all.end(), rows_now_.begin(), rows_now_.end());
    std::ranges::stable_sort(all, {}, &AccelRow::entry);
    std::vector<AccelRow> last;                             // of two words about the same place the later one
    for (const AccelRow& row : all) {
        if (!last.empty() && last.back().entry == row.entry) last.back() = {row.entry, row.row, row.stranger || last.back().stranger};
        else last.push_back(row);
    }
    const bool put = accel_put(gpu, to.accel, cmd, slot, last, kMostStrangers);
    facts_.builds = to.accel.built_for_strangers;
    return put && !changes.empty();
}
// book-end: comings-record
