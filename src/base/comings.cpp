#include "base/comings.h"

#include "base/accel_plan.h"
#include "base/log.h"
#include "base/roundness.h"
#include "base/vk_util.h"

#include <algorithm>
#include <cstring>
#include <format>
#include <utility>

namespace {

std::string wish_problem(const ModelData& data, const ComingWish& wish)
{
    if (wish.count == 0 || wish.count > kMostPlaces) return "how many places?";
    if (wish.meshes.empty()) return wish.parts == 0 ? "of which meshes?" : wish.parts > kMostParts ? "a thing with too many parts" : "";
    if (wish.count < wish.meshes.size()) return "it needs a place for each of its meshes";
    const uint32_t first = wish.meshes[0];
    const bool glass = first < data.meshes.size() && data.meshes[first].primitive_count > 0 && data.materials[data.primitives[data.meshes[first].first_primitive].material].pane > 0;
    for (const uint32_t number : wish.meshes) {
        if (number >= data.meshes.size() || data.meshes[number].primitive_count == 0) return "a mesh that does not exist";
        if (std::ranges::count(wish.meshes, number) > 1) return "a mesh is named twice";
        const MeshRange& mesh = data.meshes[number];
        if (mesh.primitive_count != data.meshes[wish.meshes[0]].primitive_count) return "its meshes have different numbers of parts";
        if (mesh.windy != Windy::No && wish.kind != Kind::Sways) return "a mesh that wind bends has to sway";
        for (uint32_t k = mesh.first_primitive; k < mesh.first_primitive + mesh.primitive_count; ++k) {
            const MaterialData& m = data.materials[data.primitives[k].material];
            if (m.clear > 0) return "what bends light cannot come and go yet";
            if ((m.pane > 0) != glass) return "rays look for thin glass apart from all else, so it needs a run of its own";
            if (std::ranges::any_of(data.skinned, [&](const SkinnedPart& s) { return s.primitive == k; })) return "a mesh with joints belongs to one body";
        }
    }
    return {};
}

}   // namespace

// book-begin: reserve
std::string comings_reserve(ModelData& data, std::span<const ComingWish> wishes)
{
    std::vector<NodeData> places;
    std::vector<uint32_t> stand_ins;        // meshes that hold places for those that arrive: so many parts each
    uint32_t moving = 0;
    for (size_t w = 0; w < wishes.size(); ++w) {
        ComingWish wish = wishes[w];
        std::string problem = wish_problem(data, wish);
        if (problem.empty() && data.nodes.size() + places.size() + wish.count > kMostPlaces) problem = "too many places";
        if (!problem.empty()) return std::format("run {}: {}", w, problem);
        if (wish.meshes.empty()) {
            wish.meshes = {static_cast<uint32_t>(data.meshes.size() + stand_ins.size())};
            stand_ins.push_back(wish.parts);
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
    if (!stand_ins.empty()) {
        // One triangle for all of them, a millimetre large. No ray will ever find it.
        const Primitive one = {.first_index = static_cast<uint32_t>(data.indices.size()), .index_count = 3, .first_vertex = static_cast<uint32_t>(data.vertices.size()), .vertex_count = 3,
                               .material = static_cast<uint32_t>(data.materials.size()), .min = glm::vec3(0), .max = glm::vec3(0.001f, 0.001f, 0)};
        for (const glm::vec3 at : {glm::vec3(0), glm::vec3(0.001f, 0, 0), glm::vec3(0, 0.001f, 0)}) data.vertices.push_back({.position = at, .u = 0, .normal = {0, 0, 1}, .v = 0, .tangent = {1, 0, 0, 1}});
        for (uint32_t i = 0; i < 3; ++i) data.indices.push_back(i);
        data.materials.push_back({});
        data.materials.back().name = "reserved";
        for (const uint32_t parts : stand_ins) {
            data.meshes.push_back({static_cast<uint32_t>(data.primitives.size()), parts});
            data.primitives.insert(data.primitives.end(), parts, one);
        }
    }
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
    stands_.assign(place, {});
    const VkDeviceSize most = VkDeviceSize{rows} * (sizeof(GpuInstance) + 2 * sizeof(uint32_t) + sizeof(AgedThing)) + VkDeviceSize{place} * sizeof(SwayPlace);
    for (GpuBuffer& staging : staging_) if (!buffer_create(gpu, most, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, staging)) return false;
    instances_.to = to.model.instances.buffer, triangles_.to = to.triangles.first.buffer, things_.to = to.ages.things.buffer, places_.to = to.sway.places.buffer, ways_.to = to.skinning.first_way.buffer;
    return true;
}

MeshShape Comings::shape_of(uint32_t mesh) const
{
    MeshShape shape;
    for (size_t run = 0; run < runs_.size(); ++run) {
        const auto kind = std::ranges::find(runs_[run].meshes, mesh);
        if (kind == runs_[run].meshes.end()) continue;
        const Pattern& p = patterns_[run][static_cast<size_t>(kind - runs_[run].meshes.begin())];
        for (size_t i = 0; i < p.rows.size(); ++i) {
            shape.parts.push_back({p.rows[i].first_index, p.draws[i].index_count, p.rows[i].first_vertex, p.draws[i].double_sided});
            shape.min = glm::min(shape.min, p.min[i]), shape.max = glm::max(shape.max, p.max[i]);
        }
        break;
    }
    return shape;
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
    if (!valid(r, world, sways)) return {};
    const Handle handle = r.places.take(frame_);
    if (!handle) return refuse(std::format("all {} places of its run are taken", r.count)), Handle{};
    changes_.want(r.first_place + handle.number, {.there = true, .mesh = static_cast<uint32_t>(kind - r.meshes.begin()), .world = world, .sways = sways}, now);
    return handle;
}

Handle Comings::spawn(uint32_t run, const Meshes& meshes, Handle mesh, const glm::mat4& world, float sways, bool now)
{
    if (run >= runs_.size()) return refuse("there is no such run"), Handle{};
    const ArrivedMesh* arrived = meshes.find(mesh);
    if (!arrived) return refuse("its mesh has not arrived"), Handle{};
    ComingRun& r = runs_[run];
    if (arrived->parts() > r.parts) return refuse(std::format("its mesh has {} parts, and its run has room for {}", arrived->parts(), r.parts)), Handle{};
    if (!valid(r, world, sways)) return {};
    Arrived& own = arrived_[mesh.number];
    if (own.mesh != mesh) own = {.mesh = mesh};             // the last one with this number has been forgotten
    own.patterns.resize(runs_.size());
    std::vector<Pattern>& patterns = own.patterns[run];
    for (size_t i = patterns.size(); i < arrived->pieces.size(); ++i) patterns.push_back(pattern_from(arrived->pieces[i], run, sways));

    // A place for each of its pieces, or for none. Whoever has the first one has them all.
    std::vector<Handle> all;
    for (size_t i = 0; i < patterns.size(); ++i) {
        const Handle handle = r.places.take(frame_);
        if (!handle) {
            for (const Handle& h : all) r.places.leave(h), r.places.emptied(h.number, frame_);
            return refuse(std::format("of the {} places of its run too few are free for its {} pieces", r.count, patterns.size())), Handle{};
        }
        all.push_back(handle);
    }
    for (uint32_t i = 0; i < all.size(); ++i) {
        const uint32_t place = r.first_place + all[i].number;
        changes_.want(place, {.there = true, .mesh = kArrived | i << kPieceShift | mesh.number, .world = world, .sways = sways}, now);
        wears_[place] = mesh.number;
        ++own.stand;
    }
    if (all.size() > 1) companions_[r.first_place + all[0].number].assign(all.begin() + 1, all.end());
    return all[0];
}

// What is the same for all that stand in this run comes from the scene's own pattern.
Comings::Pattern Comings::pattern_from(const ArrivedPiece& piece, uint32_t run, float sways) const
{
    const Pattern& like = patterns_[run].front();
    const Arrival& a = piece.arrival;
    Pattern p = {.rows = a.rows, .draws = a.draws, .rises = a.rises, .entry = piece.entry, .sway = like.sway};
    for (GpuInstance& row : p.rows) row.material_flags |= like.rows.front().material_flags & (kInstanceMoves << 24);
    p.entry.mask = like.entry.mask;
    for (const Primitive& part : a.data.primitives) p.min.push_back(part.min), p.max.push_back(part.max);
    if (!like.first.empty()) p.first = a.first_triangle;
    p.things.resize(like.things.empty() ? 0 : p.rows.size());
    p.ways.assign(like.ways.empty() ? 0 : p.rows.size(), kNoWay);
    p.sway.parts = static_cast<uint32_t>(p.rows.size()), p.sway.ripples = sway_ripples(a.data, a.data.meshes.front(), sways);
    return p;
}

bool Comings::forget(Handle mesh)
{
    const auto own = arrived_.find(mesh.number);
    if (own == arrived_.end() || own->second.mesh != mesh) return true;     // nothing of it ever stood here
    if (own->second.stand > 0) return false;
    arrived_.erase(own);
    return true;
}

bool Comings::valid(const ComingRun& run, const glm::mat4& world, float sways)
{
    if (!accel_usable(world)) return refuse("it is flat, or beyond all sensible numbers"), false;
    if (run.kind == Kind::Sways && !(sways > 0 && sways <= kMostSway && glm::length(world[3]) < 1e6f)) return refuse("it gives way impossibly far"), false;
    return true;
}

bool Comings::remove(uint32_t run, Handle handle, bool now)
{
    if (run >= runs_.size() || !runs_[run].places.leave(handle)) return false;
    const uint32_t place = runs_[run].first_place + handle.number;
    changes_.want(place, {}, now);
    hands_.erase(place);
    if (const auto others = companions_.find(place); others != companions_.end()) {
        const std::vector<Handle> all = std::move(others->second);
        companions_.erase(others);
        for (const Handle& other : all) remove(run, other, now);
    }
    return true;
}

bool Comings::move(uint32_t run, Handle handle, const glm::mat4& world)
{
    if (run >= runs_.size() || runs_[run].kind != Kind::Moves || !runs_[run].places.has(handle) || !accel_usable(world)) return false;
    const uint32_t place = runs_[run].first_place + handle.number;
    hands_.insert_or_assign(place, world);
    if (const auto others = companions_.find(place); others != companions_.end()) for (const Handle& other : others->second) hands_.insert_or_assign(runs_[run].first_place + other.number, world);
    return true;
}

// book-begin: shift
void Comings::shift(glm::vec3 by, MovingScene& moving, uint32_t mistake)
{
    const auto on = [&](glm::mat4& world) { world[3] += glm::vec4(by, 0); };
    changes_.shift(by);
    for (auto& [place, world] : hands_) on(world);
    for (ComingChange& stands : stands_) on(stands.world);          // also those who have gone: their boxes are still in the tree, and would stretch it
    for (size_t i = 0; i < moving.by_hand.size(); ++i) {
        on(moving.by_hand[i].world);
        // Where it was a frame ago. How far it has come is the difference.
        if (moving.first_by_hand + i < moving.worlds.size() && mistake != kBreakShiftMoves) on(moving.worlds[moving.first_by_hand + i]);
    }
    shifted_ = mistake != kBreakRestStays;
    ++facts_.shifts;
}
// book-end: shift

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

const Comings::Pattern& Comings::pattern_of(const ComingRun& run, const ComingChange& change) const
{
    const auto number = static_cast<size_t>(&run - runs_.data());
    return change.there && (change.mesh & kArrived) != 0 ? arrived_.at(change.mesh & kNumber).patterns[number][(change.mesh & ~kArrived) >> kPieceShift] : patterns_[number][change.there ? change.mesh : 0];
}

// book-begin: put
// One place becomes something else, in every table that has a row for it.
void Comings::put(const ComingRun& run, uint32_t place, const ComingChange& change, const ComingTargets& to)
{
    const uint32_t number = place - run.first_place, entry = run.first_entry + number, row = run.first_row + number * run.parts;
    const uint32_t objects = to.accel.objects, moving = static_cast<uint32_t>(to.accel.moving.size());
    const Pattern& p = pattern_of(run, change);
    VkAccelerationStructureInstanceKHR listed = p.entry;
    listed.instanceCustomIndex = row & 0xffffffu;
    // Whoever goes stays in the tree where he was, and no ray sees him; then a refit is enough for him to go and for the next one to come. But not with the structure he had, which
    // may be thrown away with its mesh: with that of the scene's own pattern.
    ComingChange& stands = stands_[place];
    const bool stranger = change.there && comes_as_stranger(stands.world, change.world);
    if (change.there) stands = change;
    else stands.there = false, listed.mask = 0;
    accel_place(listed, stands.world);
    const bool mirrored = is_mirrored(change.world);
    const glm::mat4 rows = glm::transpose(change.world);
    if (run.kind == Kind::Moves) {
        // Whatever moves is written anew in every frame from these lists.
        MovingScene::ByHand& hand = to.moving.by_hand[hands_before_[static_cast<size_t>(&run - runs_.data())] + number];
        hand = {.world = stands.world, .there = change.there, .fresh = true};
        listed.mask = p.entry.mask;                         // accel_place_moving parks him
        to.accel.moving[entry - (objects - moving)] = listed;
    } else {
        rows_now_.push_back({entry, listed, stranger});
    }
    for (uint32_t k = 0; k < run.parts; ++k) {
        ModelDraw& draw = to.model.draws[draw_of_[row + k]];
        if (change.there && k >= p.rows.size()) {           // a mesh that has arrived may have fewer parts than its place
            draw = {.instance = row + k, .hidden = true};
            continue;
        }
        draw.hidden = !change.there;
        if (!change.there) continue;                        // nobody comes here any more, so nobody reads the rest
        GpuInstance object = p.rows[k];
        for (int r = 0; r < 3; ++r) object.world[r] = rows[r];
        // What of the flags depends on the place and the size.
        object.material_flags = (object.material_flags & ~(kInstanceMirrored << 24 | kCoarseMesh)) | (mirrored ? kInstanceMirrored << 24 : 0u) | (rise_shows(p.rises[k], change.world) ? kCoarseMesh : 0u);
        const ModelDraw& like = p.draws[k];
        draw = {.first_index = like.first_index, .index_count = like.index_count, .instance = row + k, .material = like.material, .masked = like.masked, .double_sided = like.double_sided, .mirrored = mirrored, .pane = like.pane};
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
        if (!change.there) {
            run->places.emptied(place - run->first_place, frame);
            if (const auto worn = wears_.find(place); worn != wears_.end()) --arrived_.at(worn->second).stand, wears_.erase(worn);
        }
        ++(change.there ? facts_.came : facts_.went);
    }
    // book-begin: shifted-rows
    // All rows of whatever rests, once. Everything has moved alike, so nobody is a stranger to the tree, and a refit is enough.
    if (std::exchange(shifted_, false)) {
        for (const ComingRun& run : runs_) {
            for (uint32_t place = run.first_place; run.kind != Kind::Moves && place < run.first_place + run.count; ++place) {
                if (!changes.contains(place)) put(run, place, ComingChange(stands_[place]), to);
            }
        }
    }
    // book-end: shifted-rows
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
