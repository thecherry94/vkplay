#include "scenes/space/place_loader.h"

#include <algorithm>

using Far = PlaceDoor::Far;

PlaceBody place_body(const Place& place)
{
    if (place.file == "rubble" || !place.held) return {};
    if (place.raiders) return {"models/space/" + place.file + ".gltf", {"nest", "nest_lit", "nest_dark"}};
    if (place.file == "kestrel") return {"models/space/station/station.gltf", {"station"}};
    return {"models/space/" + place.file + ".gltf", {place.file}};
}

PlaceBody place_around(const System& system, size_t place)
{
    PlaceBody out;
    for (const SmallStation& p : system.posts) if (p.near == place) {
        out.file = "models/space/outposts.gltf", out.objects.push_back(p.file);
        if (p.kind == "harbour") out.objects.push_back(p.file + "_town");       // what turns in it
    }
    return out;
}

// book-begin: wanted
std::vector<size_t> places_wanted(const Journey& j)
{
    std::vector<size_t> out;
    std::vector<std::string> files;
    const auto wants = [&](std::optional<size_t> place) {
        if (!place || *place >= j.system.places.size() || j.system.places[*place].gone) return;
        const std::string file = place_body(j.system.places[*place]).file;
        if (file.empty() || out.size() >= kPlacesThere || std::ranges::find(files, file) != files.end()) return;
        out.push_back(*place), files.push_back(file);
    };
    const bool goes = j.drive.state == Drive::State::On || j.ride.track;
    wants(j.here);                                          // what stands there cannot go
    if (const auto near = journey_wants(j)) wants(near);
    if (j.ride.track) wants(j.ride.track->to);
    if (goes) wants(j.drive.goal);
    if (goes) wants(j.main_goal);
    wants(j.last_station);
    wants(j.drive.goal);                                    // room is left: perhaps he sets out in a moment
    return out;
}
// book-end: wanted

// book-begin: loader
void PlaceLoader::step(const PlaceDoor& door, std::span<const PlaceBody> wanted)
{
    const auto is_wanted = [&](const Berth& b) { return std::ranges::any_of(wanted, [&](const PlaceBody& w) { return w.file == b.body.file; }); };
    for (Berth& b : berths_) {
        if (b.body.file.empty()) continue;
        if (b.leaves) {
            std::erase_if(b.meshes, [&](Handle mesh) { return door.leaves(mesh); });
            if (b.meshes.empty()) b = {}, ++facts_.went;
        } else if (b.far == Far::Comes) {
            // Ready is a place when all of it is; if one part never comes, none of it helps.
            size_t ready = 0;
            for (const Handle mesh : b.meshes) {
                const Far far = mesh ? door.how_far(mesh) : Far::Never;
                if (far == Far::Never) b.far = Far::Never;
                ready += far == Far::Ready;
            }
            if (b.far == Far::Comes && ready == b.meshes.size()) b.far = Far::Ready, ++facts_.came;
        }
    }
    for (const PlaceBody& w : wanted) {
        if (w.file.empty() || std::ranges::any_of(berths_, [&](const Berth& b) { return b.body.file == w.file; })) continue;      // there, or on its way in or out
        const auto free = std::ranges::find_if(berths_, [](const Berth& b) { return b.body.file.empty(); });
        if (free == berths_.end()) {
            // Somebody has to go first, and one at a time is enough.
            const auto goes = std::ranges::find_if(berths_, [&](const Berth& b) { return !is_wanted(b); });
            if (goes != berths_.end() && std::ranges::none_of(berths_, &Berth::leaves)) goes->leaves = true;
            continue;
        }
        free->body = w;
        for (const std::string& object : w.objects) free->meshes.push_back(door.arrives(w.file, object, static_cast<uint32_t>(free - berths_.begin())));
    }
}
// book-end: loader

Far PlaceLoader::how_far(const PlaceBody& body) const
{
    if (body.file.empty()) return Far::Ready;
    for (const Berth& b : berths_) if (b.body.file == body.file && !b.leaves) return b.far;
    return Far::Comes;
}

Handle PlaceLoader::mesh(const PlaceBody& body, std::string_view object) const
{
    for (const Berth& b : berths_)
        if (b.body.file == body.file && !b.leaves && b.far == Far::Ready)
            for (size_t i = 0; i < b.body.objects.size(); ++i) if (b.body.objects[i] == object) return b.meshes[i];
    return {};
}
