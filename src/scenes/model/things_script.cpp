#include "scenes/model/things_script.h"

#include "base/log.h"
#include "base/text_lines.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace {

constexpr uint32_t kMostAtOnce = 100'000;

std::string plain(std::string_view word)
{
    std::string name(word);
    std::ranges::replace(name, '_', ' ');
    return name;
}

glm::mat4 world_of(const ThingsScript::Event& e, uint32_t number)
{
    const auto side = static_cast<uint32_t>(std::ceil(std::sqrt(static_cast<float>(e.count))));
    const glm::vec3 beside(static_cast<float>(number % side), 0, -static_cast<float>(number / side));
    return glm::scale(glm::rotate(glm::translate(glm::mat4(1.0f), e.place + beside), glm::radians(e.yaw), glm::vec3(0, 1, 0)), glm::vec3(e.size));
}

std::string name_of(const ThingsScript::Event& e, uint32_t number) { return e.count == 1 ? e.who : std::format("{}.{}", e.who, number); }

}   // namespace

std::string things_read(std::string_view text, ThingsScript& out)
{
    out = {};
    uint32_t line = 0;
    std::string why;
    each_line(text, line, [&](std::string_view rest) {
        const std::string_view first = next_word(rest);
        float numbers[8] = {};
        size_t count = 0;
        if (first.empty()) return true;
        if (first == "run") {
            const std::string_view kind = next_word(rest);
            ThingsScript::Run run;
            if (kind == "rests") run.kind = Kind::Rests;
            else if (kind == "sways") run.kind = Kind::Sways;
            else if (kind == "moves") run.kind = Kind::Moves;
            else return why = "a run rests, sways or moves", false;
            if (!next_numbers(next_word(rest), kMostAtOnce, std::span(numbers, 1), count) || count != 1 || !(numbers[0] >= 1)) return why = "how many places?", false;
            run.count = static_cast<uint32_t>(numbers[0]);
            while (!rest.empty()) if (const std::string_view mesh = next_word(rest); !mesh.empty()) run.meshes.push_back(plain(mesh));
            if (run.meshes.empty()) return why = "of which meshes?", false;
            if (run.meshes[0].starts_with('*')) {
                if (run.meshes.size() > 1 || !next_numbers(run.meshes[0].substr(1), kMostParts, std::span(numbers, 1), count) || count != 1 || !(numbers[0] >= 1)) return why = "of how many parts?", false;
                run.parts = static_cast<uint32_t>(numbers[0]);
                run.meshes.clear();
            }
            out.runs.push_back(std::move(run));
            return true;
        }
        if (first == "room") {
            if (!next_numbers(rest, 1e8f, std::span(numbers, 5), count) || count < 2 || !(std::ranges::min(numbers[0], numbers[1]) >= 1) || numbers[2] < 0 || numbers[3] < 0 || (count > 4 && !(numbers[4] >= 1))) return why = "room for how many vertices and triangles?", false;
            out.room = {.vertices = static_cast<uint32_t>(numbers[0]), .triangles = static_cast<uint32_t>(numbers[1])};
            if (count > 2) out.room->materials = static_cast<uint32_t>(numbers[2]);
            if (count > 3) out.room->textures = static_cast<uint32_t>(numbers[3]);
            if (count > 4) out.room->largest = static_cast<uint32_t>(numbers[4]);
            return true;
        }
        if (first != "at") return why = "a line begins with run, room or at", false;
        if (!next_numbers(next_word(rest), 1e6f, std::span(numbers, 1), count) || count != 1 || numbers[0] < 0) return why = "when?", false;
        ThingsScript::Event e = {.at = numbers[0], .who = std::string(next_word(rest))};
        const std::string_view what = next_word(rest);
        if (e.who.empty()) return why = "who?", false;
        if (what == "goes") {
            e.what = ThingsScript::Event::What::Goes;
        } else if (what == "leaves") {
            e.what = ThingsScript::Event::What::Leaves;
        } else if (what == "arrives") {
            e.what = ThingsScript::Event::What::Arrives;
            e.mesh = std::string(next_word(rest));
            if (e.mesh.empty()) return why = "from which file?", false;
        } else if (what == "comes" || what == "moves") {
            e.what = what == "comes" ? ThingsScript::Event::What::Comes : ThingsScript::Event::What::Moves;
            if (e.what == ThingsScript::Event::What::Comes) e.mesh = plain(next_word(rest));
            if (!next_numbers(rest, 1e5f, numbers, count) || count < 3) return why = "where? x y z, then perhaps an angle, a size, how far it sways, and how many", false;
            e.place = {numbers[0], numbers[1], numbers[2]};
            if (count > 3) e.yaw = numbers[3];
            if (count > 4) e.size = numbers[4];
            if (count > 5) e.sways = numbers[5];
            if (count > 6) e.count = static_cast<uint32_t>(std::clamp(numbers[6], 1.0f, static_cast<float>(kMostAtOnce)));
            if (!(e.size > 0)) return why = "a size above 0", false;
        } else {
            return why = "a thing comes, moves or goes, and a mesh arrives or leaves", false;
        }
        out.events.push_back(std::move(e));
        return true;
    });
    std::ranges::stable_sort(out.events, {}, &ThingsScript::Event::at);
    return why.empty() ? why : std::format("line {}: {}", line, why);
}

bool things_wishes(const ThingsScript& script, const ModelData& data, std::vector<ComingWish>& out, std::map<std::string, uint32_t>& meshes)
{
    for (const ThingsScript::Run& run : script.runs) {
        ComingWish wish = {.kind = run.kind, .count = run.count, .parts = run.parts};
        for (const std::string& name : run.meshes) {
            const auto node = std::ranges::find(data.nodes, name, &NodeData::name);
            if (node == data.nodes.end()) {
                log_error("things: there is no object '{}' in this scene", name);
                return false;
            }
            wish.meshes.push_back(node->mesh);
            meshes[name] = node->mesh;
        }
        out.push_back(std::move(wish));
    }
    return true;
}

void ThingsPlayer::start(ThingsScript script, std::map<std::string, uint32_t> meshes, std::filesystem::path folder)
{
    script_ = std::move(script);
    folder_ = std::move(folder);
    meshes_ = std::move(meshes);
}

bool ThingsPlayer::come(Comings& comings, const Meshes& arriving, const ThingsScript::Event& e)
{
    const auto arrives = arriving_.find(e.mesh);
    const ArrivedMesh* own = arrives != arriving_.end() ? arriving.find(arrives->second) : nullptr;
    if (arrives != arriving_.end() && !own) return !arriving.refused(arrives->second).empty();      // the log has said why it never comes
    const auto mesh = meshes_.find(e.mesh);
    // By the script's own lines, whose numbers the runs have.
    const auto run = std::ranges::find_if(script_.runs, [&](const ThingsScript::Run& r) {
        const auto line = static_cast<size_t>(&r - script_.runs.data());
        const bool fits = own ? r.parts >= own->parts() : mesh != meshes_.end() && std::ranges::count(r.meshes, e.mesh) > 0;
        return fits && line < comings.runs().size() && comings.runs()[line].places.taken() < r.count;
    });
    if (run == script_.runs.end()) {
        if (!own && mesh == meshes_.end()) log_warn("things: '{}' shall come, but there is no '{}' in a run, and none has arrived by then", e.who, e.mesh);
        else log_warn("things: no room for '{}', a '{}'", e.who, e.mesh);
        return true;
    }
    const auto number = static_cast<uint32_t>(run - script_.runs.begin());
    for (uint32_t i = 0; i < e.count; ++i) {
        const glm::mat4 world = world_of(e, i);
        const Handle handle = own ? comings.spawn(number, arriving, arrives->second, world, e.sways) : comings.spawn(number, mesh->second, world, e.sways);
        things_[name_of(e, i)] = {.run = number, .handle = handle, .from = world, .to = world};
    }
    return true;
}

void ThingsPlayer::step(Comings& comings, Meshes& arriving, double seconds)
{
    using What = ThingsScript::Event::What;
    std::erase_if(waiting_, [&](const ThingsScript::Event& e) { return come(comings, arriving, e); });
    for (; next_ < script_.events.size() && script_.events[next_].at <= seconds; ++next_) {
        const ThingsScript::Event& e = script_.events[next_];
        if (e.what == What::Comes) {
            if (!come(comings, arriving, e)) waiting_.push_back(e);
            continue;
        }
        if (e.what == What::Arrives) {
            arriving_[e.who] = arriving.load(folder_ / e.mesh);
            continue;
        }
        if (e.what == What::Leaves) {
            if (arriving_.contains(e.who)) leaving_.push_back(e.who);
            continue;
        }
        if (e.what == What::Goes) std::erase_if(waiting_, [&](const ThingsScript::Event& w) { return w.who == e.who; });
        // One name, or all that begin with it and a dot.
        for (auto it = things_.lower_bound(e.who); it != things_.end() && it->first.starts_with(e.who);) {
            Thing& thing = it->second;
            const bool meant = it->first == e.who || it->first[e.who.size()] == '.';
            if (!meant) {
                ++it;
            } else if (e.what == What::Goes) {
                comings.remove(thing.run, thing.handle);
                it = things_.erase(it);
            } else {
                // Until its next line, or one second long.
                const auto later = std::find_if(script_.events.begin() + static_cast<ptrdiff_t>(next_) + 1, script_.events.end(), [&](const ThingsScript::Event& o) { return o.what == What::Moves && o.who == e.who; });
                thing.from = thing.to, thing.to = world_of(e, 0);
                thing.leaves = e.at, thing.arrives = later == script_.events.end() ? e.at + 1 : later->at;
                ++it;
            }
        }
    }
    std::erase_if(leaving_, [&](const std::string& name) {
        const bool wanted = std::ranges::count(waiting_, name, &ThingsScript::Event::mesh) > 0;
        if (wanted || !comings.forget(arriving_.at(name))) return false;
        arriving.unload(arriving_.at(name));
        arriving_.erase(name);
        return true;
    });
    for (auto& [name, thing] : things_) {
        if (seconds < thing.leaves || thing.arrives <= thing.leaves) continue;
        const auto way = static_cast<float>(std::min((seconds - thing.leaves) / (thing.arrives - thing.leaves), 1.0));
        // At its end it is exactly there, and whoever rests on the way does not tremble.
        comings.move(thing.run, thing.handle, way >= 1 || thing.from == thing.to ? thing.to : thing.from * (1 - way) + thing.to * way);
        if (way >= 1) thing.arrives = thing.leaves;         // it rests from here on
    }
}
