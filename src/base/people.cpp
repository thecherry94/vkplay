#include "base/people.h"


#include "base/share_work.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <optional>

using glm::quat, glm::vec3, glm::vec4;

namespace {

constexpr float kLook = 1.0f / 30;             // seconds between two looks at a recording: people are recorded 30 times a second
constexpr float kStands = 0.20f;               // metres per second: if any part of the sole is slower than this, the foot stands on it
constexpr float kFlat = 0.25f;                 // if all of them are: all of the sole is on the ground
constexpr float kOnGround = 0.15f;             // in lengths of a foot: higher than this is in the air, however slow
constexpr float kFaceFades = 0.3f;             // seconds in which somebody's own face becomes a borrowed one, or the other way round
constexpr float kFits = 0.04f;                 // metres that a joint may jump from one movement to the next
constexpr size_t kMostPeople = 256, kMostWords = 256, kMostStretches = 20'000;
constexpr float kFarthest = 1e4f;
// More than any recording of a person has. Every movement is looked at 30 times a second, and a way every few centimetres.
constexpr float kLongestMovement = 600, kFarthestJoint = 1000, kLongestWay = 1e4f, kFastest = 100;

float smooth(float x) { x = std::clamp(x, 0.0f, 1.0f); return x * x * (3 - 2 * x); }
// Between -half a turn and half a turn.
float turned(float radians) { return std::remainder(radians, 2 * glm::pi<float>()); }
// The same for somebody who is to turn: about half a turn is always one to the left, or a hair's breadth would decide.
float to_turn(float radians) { const float t = turned(radians); return t < -3.0f ? t + 2 * glm::pi<float>() : t; }
quat about_up(float yaw) { return glm::angleAxis(yaw, vec3(0, 1, 0)); }
float yaw_towards(vec3 way) { return std::atan2(-way.x, -way.z); }
Footing sized(Footing f, float by) { return {f.at * by, f.yaw}; }
Footing without_height(Footing f) { return {{f.at.x, 0, f.at.z}, f.yaw}; }

// ---- The text -----------------------------------------------------------------

std::string_view next_word(std::string_view& rest)
{
    rest.remove_prefix(std::min(rest.find_first_not_of(" \t\r,"), rest.size()));
    const std::string_view word = rest.substr(0, rest.find_first_of(" \t\r,"));
    rest.remove_prefix(word.size());
    return word;
}

// All the numbers that are left in the line. False: there is something else, too.
bool numbers(std::string_view rest, std::vector<float>& out)
{
    out.clear();
    for (std::string_view word = next_word(rest); !word.empty(); word = next_word(rest)) {
        float v = 0;
        const char* end = word.data() + word.size();
        const auto [ptr, ec] = std::from_chars(word.data(), end, v);
        if (ec != std::errc() || ptr != end || !(std::abs(v) <= kFarthest) || out.size() >= 3 * kMostWords) return false;
        out.push_back(v);
    }
    return true;
}
bool places(std::string_view rest, size_t least, std::vector<vec3>& out)
{
    std::vector<float> v;
    if (!numbers(rest, v) || v.size() % 3 || v.size() < 3 * least) return false;
    for (size_t i = 0; i < v.size(); i += 3) out.push_back({v[i], v[i + 1], v[i + 2]});
    return true;
}

bool parse_line(std::string_view rest, PeopleLines& out)
{
    const std::string_view kind = next_word(rest);
    if (kind.empty()) return true;
    const auto last_word = [&] { return next_word(rest).empty(); };
    if (kind == "ground") {
        const std::string_view file = next_word(rest);
        std::vector<float> v;
        if (!out.ground.empty() || file.empty() || file.find_first_of(":\\/") != std::string_view::npos || file[0] == '.' || !numbers(rest, v) || v.size() != 3 || !(v[2] >= 0.05f && v[2] <= 2)) return false;
        out.ground = file, out.ground_corner = {v[0], v[1]}, out.ground_square = v[2];
        return true;
    }
    if (kind == "cast") {
        const std::string_view file = next_word(rest);
        // Only below the assets folder, wherever that is.
        if (file.empty() || file.find("..") != std::string_view::npos || file.find_first_of(":\\") != std::string_view::npos || file[0] == '/' || !last_word()) return false;
        out.casts.emplace_back(file);
        return true;
    }
    if (kind == "person") {
        PersonLine p;
        p.name = next_word(rest), p.body = next_word(rest);
        if (p.body.empty() || !last_word() || out.people.size() == kMostPeople) return false;
        out.people.push_back(std::move(p));
        return true;
    }
    if (out.people.empty()) return false;
    PersonLine& p = out.people.back();
    std::vector<float> v;
    if (kind == "gait") {
        p.gait = next_word(rest);
        if (p.gait.empty() || !numbers(rest, v) || v.size() > 1) return false;
        p.speed = v.empty() ? 1.0f : v[0];
        return p.speed >= 0.25f && p.speed <= 4;
    }
    // "dry" or "rain", as an index; -1: neither.
    const auto weather = [&](std::string_view word) { return word == "dry" ? 0 : word == "rain" ? 1 : -1; };
    if (kind == "carries") {
        Load load;
        load.thing = next_word(rest), load.hand = next_word(rest), load.held = next_word(rest);
        const std::string_view when = next_word(rest);
        if (load.held.empty() || !last_word()) return false;
        if (when.empty()) p.carries = load.thing, p.hand = load.hand, p.held = load.held;
        else if (weather(when) < 0) return false;
        else p.only_then[static_cast<size_t>(weather(when))] = std::move(load);
        return true;
    }
    if (kind == "comes") {
        const int when = weather(next_word(rest));
        if (when < 0 || !last_word()) return false;
        p.comes = {when == 0, when == 1};
        return true;
    }
    if (kind == "talks") {
        p.talks = next_word(rest);
        if (p.talks.empty() || !numbers(rest, v) || (!v.empty() && v.size() != 2)) return false;
        if (!v.empty()) p.beside = {v[0], v[1]};
        return true;
    }
    if (kind == "stands") {
        ActLine act;
        for (std::string_view word = next_word(rest); !word.empty() && act.does.size() < kMostWords; word = next_word(rest)) act.does.emplace_back(word);
        p.acts.push_back(act);
        return !act.does.empty() && last_word();
    }
    if (kind == "walks") {
        ActLine act{.kind = ActLine::Kind::Walks};
        if (!places(rest, 1, act.through)) return false;
        p.acts.push_back(act);
        return true;
    }
    if (kind == "drenched") return p.drenched = last_word();
    if (kind == "round") return p.round.empty() && places(rest, 3, p.round);
    if (!numbers(rest, v)) return false;
    if (kind == "turns" && v.size() == 1) p.acts.push_back({.kind = ActLine::Kind::Turns, .yaw = v[0]});
    else if (kind == "tall" && v.size() == 1 && v[0] >= 0.1f && v[0] <= 10) p.tall = v[0];
    else if (kind == "begins" && v.size() == 1 && v[0] >= 0) p.begins = v[0];
    else if (kind == "takes" && v.size() == 1 && v[0] >= 1 && v[0] <= 3600) p.takes = v[0];
    else if ((kind == "tint" || kind == "trousers" || kind == "hair") && v.size() == 3 && std::min({v[0], v[1], v[2]}) >= 0 && std::max({v[0], v[1], v[2]}) <= 10) (kind == "tint" ? p.tint : kind == "hair" ? p.hair : p.trousers) = glm::vec3(v[0], v[1], v[2]);
    else if (kind == "feet" && v.size() == 2 && std::abs(v[0]) <= 2 && std::abs(v[1]) <= 2) p.feet = {v[0], v[1]}, p.rests = true;
    else if (kind == "from" && v.size() == 4) p.from = {v[0], v[1], v[2]}, p.yaw = v[3];
    else return false;
    return true;
}

}   // namespace

bool parse_people(std::string_view text, PeopleLines& out, uint32_t& line)
{
    PeopleLines lines;
    uint32_t person_at = 0;
    // Somebody must do something, and a closed way has no other acts.
    const auto complete = [&] { return lines.people.empty() || lines.people.back().round.empty() != lines.people.back().acts.empty(); };
    for (line = 1; !text.empty(); ++line) {
        const size_t end = std::min(text.find('\n'), text.size());
        std::string_view rest = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        const size_t before = lines.people.size();
        const bool whole = complete();
        if (!parse_line(rest.substr(0, rest.find('#')), lines)) return false;
        if (lines.people.size() == before) continue;
        if (!whole) return line = person_at, false;
        person_at = line;
    }
    if (!complete()) return line = person_at, false;
    line = 0;
    out = std::move(lines);
    return true;
}

PersonLine line_today(PersonLine line, bool rains)
{
    if (Load& load = line.only_then[rains]; !load.thing.empty()) line.carries = std::move(load.thing), line.hand = std::move(load.hand), line.held = std::move(load.held);
    return line;
}

// ---- What a cast can do ----------------------------------------------------------

vec3 Footing::operator()(vec3 p) const
{
    const float c = std::cos(yaw), s = std::sin(yaw);
    return at + vec3(c * p.x + s * p.z, p.y, c * p.z - s * p.x);
}
Footing Footing::operator*(const Footing& inner) const { return {(*this)(inner.at), yaw + inner.yaw}; }
Footing Footing::inverse() const
{
    const Footing back{{}, -yaw};
    return {back(-at), -yaw};
}

const Movement* Skeleton::movement(std::string_view wanted) const
{
    for (const auto& [name, m] : movements) if (name == wanted) return &m;
    return nullptr;
}

namespace {

// Where joints are and how they are turned, without the size of whoever they belong to.
struct Placed {
    vec3 at = {};
    quat turn = glm::identity<quat>();
    Placed operator*(const NodePose& p) const { return {at + turn * p.translation, turn * p.rotation}; }
};

// All joints of a skeleton during a movement, each seen from the one it hangs on.
void sample(const People& people, uint32_t clip, float time, std::vector<NodePose>& out, const std::vector<bool>* only = nullptr, bool these = true)
{
    for (const AnimationChannel& c : people.moves.clips[clip].channels) {
        const uint32_t joint = people.joint_of[c.pose];
        if (only && (*only)[joint] != these) continue;
        const vec4 v = animation_value(people.moves, c, time);
        switch (c.target) {
        case KeyTarget::Translation: out[joint].translation = v; break;
        case KeyTarget::Rotation: out[joint].rotation = quat(v.w, v.x, v.y, v.z); break;
        case KeyTarget::Scale: break;      // bones have one size
        }
    }
}

Placed placed(const People& people, const Skeleton& s, const std::vector<NodePose>& pose, uint32_t joint)
{
    const uint32_t above = people.moves.nodes[s.first + joint].parent;
    return (above == kNoNode ? Placed{} : placed(people, s, pose, above - s.first)) * pose[joint];
}

// Where the hips are on the ground, and which way they are turned.
Footing hips(const Skeleton& s, const NodePose& root)
{
    const vec3 ahead = root.rotation * glm::inverse(s.rest[0].rotation) * vec3(0, 0, -1);
    return {{root.translation.x, 0, root.translation.z}, yaw_towards(ahead)};
}

// Per joint: whether it hangs on this one, or on one that does.
std::vector<bool> all_on(const People& people, const Skeleton& s, uint32_t joint)
{
    std::vector<bool> joints(s.count);
    for (uint32_t j = joint + 1; j < s.count; ++j) {
        const uint32_t above = people.moves.nodes[s.first + j].parent - s.first;
        joints[j] = above == joint || joints[above];
    }
    return joints;
}

void find_face(const People& people, Skeleton& s)
{
    const auto joint = [&](const char* name) {
        uint32_t j = 0;
        while (j < s.count && people.moves.names[s.first + j] != name) ++j;
        return j;
    };
    const uint32_t head = joint("Head"), upper = joint("LEyeBlinkTop"), lower = joint("LEyeBlinkBottom");
    if (head == s.count || upper == s.count || lower == s.count) return;
    std::vector<bool> face = all_on(people, s, head);
    if (face[upper] && face[lower]) s.face = std::move(face), s.lids = {upper, lower};
}

Movement look_at(const People& people, const Skeleton& s, uint32_t clip)
{
    Movement m{.clip = clip, .length = people.moves.clips[clip].length};
    const int looks = std::max(static_cast<int>(std::lround(m.length / kLook)), 1);
    const float step = m.length / static_cast<float>(looks);
    std::vector<NodePose> pose = s.rest;
    // The sole of a foot, seen from the joints, in the pose the skeleton was made in: heel, ball and tip.
    struct Sole {
        vec3 heel, ball, tip;
        float length;
    };
    std::vector<Sole> soles;
    for (const Leg& leg : s.legs) {
        const Placed ankle = placed(people, s, s.rest, leg.foot), toes = placed(people, s, s.rest, leg.toes);
        const vec3 along = (toes.at - ankle.at) * vec3(1, 0, 1), on_ground(1, 0, 1);
        const auto seen = [](const Placed& p, vec3 at) { return glm::inverse(p.turn) * (at - p.at); };
        soles.push_back({seen(ankle, ankle.at * on_ground - 0.3f * along), seen(ankle, toes.at * on_ground), seen(toes, toes.at * on_ground + 0.4f * along), glm::distance(ankle.at, toes.at)});
    }
    std::vector<std::vector<std::array<vec3, 3>>> feet(s.legs.size());
    std::vector<std::vector<Placed>> ankles(s.legs.size());
    // Only what the feet hang on, and the lids, but for the last pose, which is compared with the first.
    std::vector<bool> above(s.count);
    for (const Leg& leg : s.legs) for (uint32_t j = leg.toes;; j = people.moves.nodes[s.first + j].parent - s.first) {
        above[j] = true;
        if (people.moves.nodes[s.first + j].parent == kNoNode) break;
    }
    if (!s.face.empty()) above[s.lids[0]] = above[s.lids[1]] = true;
    const auto open = [&](const std::vector<NodePose>& p) { return glm::distance(p[s.lids[0]].translation, p[s.lids[1]].translation); };
    for (int i = 0; i <= looks; ++i) {
        sample(people, clip, step * static_cast<float>(i), pose, i == looks ? nullptr : &above);
        m.blinks = m.blinks || (!s.face.empty() && open(pose) < 0.5f * open(s.rest));
        if (i == 0) m.begin = hips(s, pose[0]);
        if (i == looks) m.end = hips(s, pose[0]);
        for (size_t leg = 0; leg < s.legs.size(); ++leg) {
            const Placed ankle = placed(people, s, pose, s.legs[leg].foot), toes = placed(people, s, pose, s.legs[leg].toes);
            const Sole& sole = soles[leg];
            ankles[leg].push_back({ankle.at, ankle.turn * glm::inverse(placed(people, s, s.rest, s.legs[leg].foot).turn)});
            feet[leg].push_back({ankle.at + ankle.turn * sole.heel, ankle.at + ankle.turn * sole.ball, toes.at + toes.turn * sole.tip});
        }
    }
    const vec3 way = m.end.at - m.begin.at;
    std::vector<NodePose> first = s.rest;
    sample(people, clip, 0, first);
    float apart = std::abs(turned(m.end.yaw - m.begin.yaw));
    for (size_t j = 1; j < pose.size(); ++j) apart = std::max(apart, 1 - std::abs(glm::dot(pose[j].rotation, first[j].rotation)));
    m.strides = glm::length(way) > 0.05f && apart < 0.05f;

    // book-begin: stands
    // A foot stands as long as any part of its sole rests on the ground: first the heel, then all of it, in the end the toes.
    for (size_t leg = 0; leg < s.legs.size(); ++leg) {
        const auto speed = [&](int i, bool of_all) {
            float least = 1e9f, most = 0;
            for (size_t k = 0; k < 3; ++k) {
                const vec3 a = feet[leg][static_cast<size_t>(i)][k], b = feet[leg][static_cast<size_t>(i) + 1][k];
                const float v = glm::distance(a, b) / step;
                most = std::max(most, v);
                if (std::min(a.y, b.y) < std::max(kOnGround * soles[leg].length, 0.01f)) least = std::min(least, v);
            }
            return of_all ? std::max(most, least) : least;
        };
        std::vector<Stand> stands;
        for (int i = 0; i < looks;) {
            const auto rests = [&](int n) { return n < looks && speed(n, false) < kStands; };
            if (!rests(i)) { ++i; continue; }
            int end = i, calmest = i;
            std::vector<int> flat;             // when no part of it moves
            for (; rests(end) || (end > i && rests(end + 1)); ++end) {     // it may seem to move for a single look
                if (speed(end, true) < kFlat) flat.push_back(end);
                if (speed(end, true) < speed(calmest, true)) calmest = end;
            }
            const auto calm = static_cast<size_t>(flat.empty() ? calmest : flat[flat.size() / 2]);
            const vec3 at = 0.5f * (ankles[leg][calm].at + ankles[leg][calm + 1].at);
            const float yaw = yaw_towards(ankles[leg][calm].turn * vec3(0, 0, -1));
            stands.push_back({step * static_cast<float>(i), step * static_cast<float>(end), step * (static_cast<float>(calm) + 0.5f), !flat.empty(), {{at.x, 0, at.z}, yaw}});
            i = end;
        }
        m.feet.push_back(std::move(stands));
    }
    // book-end: stands
    return m;
}

}   // namespace

std::string skeletons_find(People& people)
{
    const AnimationData& a = people.moves;
    if (a.names.size() != a.nodes.size()) return "its joints have no names";
    std::vector<uint32_t> node_of(a.rest.size(), kNoNode);
    for (uint32_t i = 0; i < a.nodes.size(); ++i) if (a.nodes[i].pose != kNoNode) node_of[a.nodes[i].pose] = i;
    people.joint_of.assign(a.rest.size(), 0);
    people.skeletons.clear();
    for (uint32_t i = 0; i < a.nodes.size();) {
        Skeleton s{.name = a.names[i], .first = i};
        for (++i; i < a.nodes.size() && a.nodes[i].parent != kNoNode; ++i) {}
        s.count = i - s.first;
        for (uint32_t j = 0; j < s.count; ++j) {
            const MovingNode& n = a.nodes[s.first + j];
            if (n.parent != kNoNode && (n.parent < s.first || n.parent >= s.first + j)) return "its joints are out of order";
            if (n.pose != kNoNode) {
                people.joint_of[n.pose] = j;
                s.rest.push_back(a.rest[n.pose]);
                if (n.fixed != glm::mat4(1.0f)) return std::format("its skeleton '{}' hangs on something", s.name);
            } else {
                s.rest.push_back({.translation = n.fixed[3], .rotation = glm::normalize(glm::quat_cast(glm::mat3(n.fixed)))});
            }
            if (!a.names[s.first + j].starts_with("foot_")) continue;
            Leg leg{.foot = j, .toes = j};
            if (n.parent == kNoNode || a.nodes[n.parent].parent == kNoNode) return "a foot hangs on no leg";
            leg.shin = n.parent - s.first, leg.thigh = a.nodes[n.parent].parent - s.first;
            for (uint32_t k = s.first + j + 1; k < a.nodes.size() && leg.toes == j; ++k) if (a.nodes[k].parent == s.first + j) leg.toes = k - s.first;
            if (leg.thigh == 0) return "a leg hangs on nothing";
            s.legs.push_back(leg);
        }
        for (uint32_t j = 0; j < s.count; ++j) s.places.push_back(placed(people, s, s.rest, j).at);
        find_face(people, s);
        if (!s.legs.empty()) people.skeletons.push_back(std::move(s));
    }
    if (people.skeletons.empty()) return "nobody in it has feet";
    for (uint32_t c = 0; c < a.clips.size(); ++c) {
        const AnimationClip& clip = a.clips[c];
        if (clip.channels.empty() || !(clip.length > kLook)) continue;
        if (!(clip.length <= kLongestMovement)) return std::format("the movement '{}' takes {:.0f} s, and more than {:.0f} are not possible", clip.name, clip.length, kLongestMovement);
        for (const AnimationChannel& ch : clip.channels) {
            if (ch.target != KeyTarget::Translation) continue;
            for (uint32_t v = 0; v < (ch.step == KeyStep::Cubic ? 3 : 1) * ch.key_count; ++v) {
                if (!(glm::length(vec3(a.values[ch.first_value + v])) <= kFarthestJoint)) return std::format("the movement '{}' leads more than {:.0f} m away", clip.name, kFarthestJoint);
            }
        }
        const uint32_t node = node_of[clip.channels[0].pose];
        for (Skeleton& s : people.skeletons) {
            const auto ours = [&](const AnimationChannel& ch) { return node_of[ch.pose] >= s.first && node_of[ch.pose] < s.first + s.count; };
            if (node < s.first || node >= s.first + s.count) continue;
            if (!std::all_of(clip.channels.begin(), clip.channels.end(), ours)) return std::format("the movement '{}' moves two skeletons", clip.name);
            s.movements.push_back({clip.name, {.clip = c}});
        }
    }
    for (Skeleton& s : people.skeletons) {
        share_work(static_cast<uint32_t>(s.movements.size()), work_threads(), [&](uint32_t i) { s.movements[i].second = look_at(people, s, s.movements[i].second.clip); });
    }
    return {};
}

// ---- A round, worked out -----------------------------------------------------------

vec4 Way::operator()(float metres) const
{
    if (at.empty()) return {};
    if (closed) metres -= length * std::floor(metres / length);
    const float x = metres / kWayStep, most = static_cast<float>(at.size() - 1);
    if (x <= 0 || x >= most) {         // straight on beyond the ends
        const vec4 end = at[x <= 0 ? 0 : at.size() - 1];
        const float beyond = x <= 0 ? metres : metres - most * kWayStep;
        return {end.x - std::sin(end.w) * beyond, end.y, end.z - std::cos(end.w) * beyond, end.w};
    }
    const auto i = static_cast<size_t>(x);
    const vec4 &a = at[i], &b = at[i + 1];
    vec4 p = glm::mix(a, b, x - static_cast<float>(i));
    p.y = x - static_cast<float>(i) < 0.5f ? a.y : b.y;
    p.w = a.w + turned(b.w - a.w) * (x - static_cast<float>(i));
    return p;
}

namespace {

// book-begin: way
// Through all these points, but around the corners, as people walk: each place is the mean of the corner's
// surroundings, taken twice. Straight parts stay straight, and at its ends a way keeps its direction, because there the surroundings
// are smaller. Where the ground changes its height, it does so in a step, half way.
Way way_through(std::vector<vec3> points, bool closed, float round_by)
{
    Way way{.closed = closed};
    if (closed) points.push_back(points[0]);
    std::vector<vec4> line;            // evenly along the straight pieces; w: unused
    float length = 0;
    for (size_t i = 0; i + 1 < points.size(); ++i) length += glm::length(glm::vec2(points[i + 1].x - points[i].x, points[i + 1].z - points[i].z));
    const int count = std::max(static_cast<int>(std::ceil(length / kWayStep)), 2);
    const float step = length / static_cast<float>(count);
    float before = 0;                  // metres to the beginning of piece i
    size_t i = 0;
    for (int k = 0; k <= count; ++k) {
        const float want = step * static_cast<float>(k);
        const auto piece = [&](size_t n) { return glm::length(glm::vec2(points[n + 1].x - points[n].x, points[n + 1].z - points[n].z)); };
        while (i + 2 < points.size() && before + piece(i) <= want) before += piece(i++);
        const float share = std::clamp((want - before) / std::max(piece(i), 1e-6f), 0.0f, 1.0f);
        const vec3 p = glm::mix(points[i], points[i + 1], share);
        line.push_back({p.x, share < 0.5f ? points[i].y : points[i + 1].y, p.z, 0});
    }
    const int reach = static_cast<int>(std::min(static_cast<float>(count), round_by / step)), last = count;      // points may lie as close together as they like
    for (int round = 0; round < 2; ++round) {
        std::vector<vec4> calm = line;
        for (int k = 0; k <= last; ++k) {
            const int around = closed ? reach : std::min({reach, k, last - k});
            glm::vec2 sum(0);
            for (int n = k - around; n <= k + around; ++n) {
                const vec4& p = line[static_cast<size_t>(closed ? ((n % last) + last) % last : n)];
                sum += glm::vec2(p.x, p.z);
            }
            sum /= static_cast<float>(2 * around + 1);
            calm[static_cast<size_t>(k)].x = sum.x, calm[static_cast<size_t>(k)].z = sum.y;
        }
        line = std::move(calm);
    }
    // Shorter now, and no longer even: once more in equal steps.
    std::vector<float> metres = {0};
    for (size_t k = 1; k < line.size(); ++k) metres.push_back(metres.back() + glm::length(glm::vec2(line[k].x - line[k - 1].x, line[k].z - line[k - 1].z)));
    const int steps = std::max(static_cast<int>(std::lround(metres.back() / kWayStep)), 1);
    way.length = metres.back();
    size_t k = 1;
    for (int n = 0; n <= steps; ++n) {
        const float want = std::min(kWayStep * static_cast<float>(n), way.length);
        while (k + 1 < line.size() && metres[k] < want) ++k;
        const float share = std::clamp((want - metres[k - 1]) / std::max(metres[k] - metres[k - 1], 1e-6f), 0.0f, 1.0f);
        vec4 p = glm::mix(line[k - 1], line[k], share);
        p.y = share < 0.5f ? line[k - 1].y : line[k].y;
        way.at.push_back(p);
    }
    for (size_t n = 0; n < way.at.size(); ++n) {
        const vec4 &a = way.at[n ? n - 1 : 0], &b = way.at[std::min(n + 1, way.at.size() - 1)];
        way.at[n].w = yaw_towards(vec3(b) - vec3(a));
    }
    if (closed && way.at.size() > 2) way.at.front().w = way.at.back().w = yaw_towards(vec3(way.at[1]) - vec3(way.at[way.at.size() - 2]));
    return way;
}
// book-end: way

// The recording's coordinates in the world while a stretch is at `time` of its movement; `root`: the hips there. Without heights.
Footing street(const Person& p, const Skeleton& s, const Stretch& stretch, const NodePose& root, float time)
{
    const Movement& m = s.movements[stretch.movement].second;
    const Footing now = hips(s, root);
    // Its own turn is changed while the feet step about anyway: in the first two thirds, around where the hips were.
    const float more = stretch.turns * smooth(time / (0.7f * m.length));
    const vec3 pivot = (stretch.way == kNoNode ? m.begin : now).at * p.tall;
    const Footing turn = Footing{pivot, more} * Footing{-pivot, 0};
    if (stretch.way == kNoNode) return stretch.place * turn;
    const Footing reel = sized(stretch.place, p.tall);
    const float ahead = -(reel * Footing{now.at * p.tall, 0}).at.z;
    const vec4 at = p.ways[stretch.way](ahead * stretch.stretched);
    return Footing{{at.x, 0, at.z}, at.w} * Footing{{0, 0, ahead}, 0} * reel * turn;
}

// From the coordinates of a movement to those of the one that goes on from it.
Footing link(const Movement& from, const Movement& to)
{
    Footing f = without_height(from.end * to.begin.inverse());
    if (&from == &to && from.strides) f.at.x = 0, f.yaw = 0;       // however often it is repeated
    return f;
}

struct Planner {
    const People& people;
    const Skeleton& s;
    const PersonLine& line;
    Person& out;
    uint32_t mistake;
    Footing hips_at = {};              // where the hips are after all that has been planned, and how they are turned; y: the ground
    std::vector<NodePose> pose = {};
    std::string problem = {};

    const Movement* find(std::string_view name)
    {
        const Movement* m = s.movement(name);
        if (!m && problem.empty()) problem = std::format("'{}' has no movement '{}'", s.name, name);
        return m;
    }
    uint32_t number(const Movement* m) const
    {
        for (uint32_t i = 0; i < s.movements.size(); ++i) if (&s.movements[i].second == m) return i;
        return 0;
    }
    const Movement& of(const Stretch& stretch) const { return s.movements[stretch.movement].second; }
    void ends_at(const Stretch& stretch)
    {
        const Movement& m = of(stretch);
        pose = s.rest;
        sample(people, m.clip, m.length, pose);
        hips_at = street(out, s, stretch, pose[0], m.length) * sized(m.end, out.tall);
    }
    double end() const { return out.stretches.empty() ? 0.0 : out.stretches.back().begin + of(out.stretches.back()).length / out.stretches.back().speed; }

    void still(const Movement* m, float turns = 0)
    {
        if (!m) return;
        out.stretches.push_back({.begin = end(), .movement = number(m), .place = hips_at * sized(m->begin, out.tall).inverse(), .turns = turns});
        ends_at(out.stretches.back());
    }
    // The recorded turn that comes closest, by its name; how far it turns depends on what it goes on with.
    const Movement* nearest_turn(float wanted, bool into_walk, const Movement& next, float& recorded)
    {
        const Movement* best = nullptr;
        for (const auto& [name, m] : s.movements) {
            if (!name.starts_with("turn_") || name.ends_with("_to_walk") != into_walk) continue;
            // Half a turn may have been measured the other way round.
            float turn = link(m, next).yaw;
            turn = turned(turn);
            if (std::abs(turn) > 2.9f && (turn > 0) != (name.find("_left_") != std::string::npos)) turn -= std::copysign(2 * glm::pi<float>(), turn);
            if (best && std::abs(turn - wanted) >= std::abs(recorded - wanted)) continue;
            best = &m, recorded = turn;
        }
        if (!best && problem.empty()) problem = std::format("'{}' cannot turn", s.name);
        return best;
    }
    void turn_to(float yaw, const Movement& rest)
    {
        const float wanted = to_turn(yaw - (hips_at.yaw - rest.begin.yaw));
        if (std::abs(wanted) < glm::radians(3.0f) && !out.stretches.empty()) {
            out.stretches.back().turns += wanted;
            ends_at(out.stretches.back());
            return;
        }
        float recorded = 0;
        if (const Movement* m = nearest_turn(wanted, false, rest, recorded)) still(m, wanted - recorded);
    }

    // book-begin: walk
    // Along a way: a turn towards it or a first step, whole strides, a last step. The recording is stretched or squeezed a little,
    // so that the last step ends where the way does.
    void walk(std::vector<vec3> through, vec3 miss)
    {
        const Movement *stride = find(line.gait), *start = find("walk_start"), *stop = find("walk_stop");
        if (!stride || !start || !stop) return;
        const float facing = hips_at.yaw - start->begin.yaw;
        const vec3 first = through[0];
        float turn = to_turn(yaw_towards(first - hips_at.at) - facing);
        std::vector<const Movement*> all;
        std::vector<vec3> points;
        if (std::abs(turn) > glm::radians(35.0f)) {
            float recorded = 0;
            const Movement* m = nearest_turn(turn, true, *stride, recorded);
            if (!m) return;
            // The turn itself takes some steps, so the direction changes a little by turning.
            const Footing from = hips_at;
            for (int i = 0; i < 6; ++i) {
                if (i) out.stretches.pop_back();
                hips_at = from;
                still(m, turn - recorded);
                turn += turned(yaw_towards(first - hips_at.at) - (hips_at.yaw - stride->begin.yaw));
            }
            points.push_back(hips_at.at);
            const float left = glm::distance(first * vec3(1, 0, 1), hips_at.at * vec3(1, 0, 1)), wrong = std::abs(turned(yaw_towards(first - hips_at.at) - (hips_at.yaw - stride->begin.yaw)));
            if (left < 0.3f * line.tall || wrong > 0.1f) problem = std::format("the first point of a way, {:.2f} {:.2f}, is too close: turning towards it already takes some steps", first.x, first.z);
            if (!problem.empty()) return;
        } else {
            all.push_back(start);
            points.push_back(hips_at.at);
            points.push_back(hips_at.at + 0.7f * Footing{{}, facing}(vec3(0, 0, -1)));
        }
        points.insert(points.end(), through.begin(), through.end());
        points.back() -= miss;
        along(points, false, std::move(all), stride, stop);
        hips_at.at.y = through.back().y;
    }
    // book-end: walk

    void along(const std::vector<vec3>& points, bool closed, std::vector<const Movement*> all, const Movement* stride, const Movement* stop)
    {
        // Whoever is faster takes a wider bend.
        const float metres_a_second = glm::length(stride->end.at - stride->begin.at) * out.tall * line.speed / stride->length;
        float metres_long = closed ? glm::distance(points.back(), points[0]) : 0.0f;
        for (size_t i = 1; i < points.size(); ++i) metres_long += glm::distance(points[i - 1], points[i]);
        if (!(metres_a_second <= kFastest)) problem = std::format("'{}' runs {:.0f} m a second", line.gait, metres_a_second);
        else if (!(metres_long <= kLongestWay)) problem = std::format("a way of {:.0f} m is too long", metres_long);
        if (!problem.empty()) return;
        out.ways.push_back(way_through(points, closed, 0.5f + 0.35f * metres_a_second));
        const Way& way = out.ways.back();
        // How far the hips get, in a street that is straight.
        const auto metres = [&](const std::vector<const Movement*>& of_these) {
            Footing place{-of_these[0]->begin.at, 0};
            for (size_t i = 0; i + 1 < of_these.size(); ++i) place = place * link(*of_these[i], *of_these[i + 1]);
            return -(place * of_these.back()->end).at.z;
        };
        const float want = way.length / out.tall, one = glm::length(stride->end.at - stride->begin.at);
        std::vector<const Movement*> without = all;
        if (stop) without.push_back(stop);
        const float fixed = without.empty() ? 0 : metres(without);
        const auto count = std::max(std::lround((want - fixed) / one), without.empty() ? 1l : 0l);
        if (count > static_cast<long>(kMostStretches)) problem = "a way is too long";
        if (!problem.empty()) return;
        all.insert(all.end(), static_cast<size_t>(count), stride);
        if (stop) all.push_back(stop);
        const float stretched = want / metres(all);
        if (!(stretched > 0.7f && stretched < 1.4f)) {
            problem = std::format("a way of {:.1f} m is too short: its steps would be {:.0f} % as long as recorded", way.length, 100 * stretched);
            return;
        }
        Footing place{-all[0]->begin.at, 0};
        for (size_t i = 0; i < all.size(); ++i) {
            if (i) place = place * link(*all[i - 1], *all[i]);
            out.stretches.push_back({.begin = end(), .movement = number(all[i]), .speed = line.speed, .way = static_cast<uint32_t>(out.ways.size() - 1), .place = place, .stretched = stretched});
        }
        ends_at(out.stretches.back());
    }

    // `miss`: how far from its beginning the round ended when it was planned before.
    void acts(vec3 miss)
    {
        out.stretches.clear(), out.ways.clear();
        const Movement* rest = nullptr;       // what they stand like between two acts
        for (const ActLine& act : line.acts) if (act.kind == ActLine::Kind::Stands && !rest) rest = find(act.does[0]);
        if (!rest) rest = find("walk_start");
        if (!rest) return;
        hips_at = Footing{line.from, glm::radians(line.yaw) + rest->begin.yaw};
        size_t last_walk = SIZE_MAX;
        for (size_t i = 0; i < line.acts.size(); ++i) if (line.acts[i].kind == ActLine::Kind::Walks) last_walk = i;
        for (size_t i = 0; i < line.acts.size() && problem.empty(); ++i) {
            const ActLine& act = line.acts[i];
            if (act.kind == ActLine::Kind::Stands) for (const std::string& name : act.does) still(find(name));
            else if (act.kind == ActLine::Kind::Turns) turn_to(glm::radians(act.yaw), *rest);
            else walk(act.through, i == last_walk ? miss : vec3(0));
            if (out.stretches.size() > kMostStretches) problem = "the round is too long";
        }
        if (problem.empty()) turn_to(glm::radians(line.yaw), *rest);
    }

    std::string plan();
    std::string fits();
    void prints();
};

// Nobody may jump from one pose into another.
std::string Planner::fits()
{
    std::vector<NodePose> a, b;
    std::vector<std::pair<uint32_t, uint32_t>> known;
    for (size_t i = 0; i < out.stretches.size(); ++i) {
        const uint32_t from = out.stretches[i].movement, to = out.stretches[(i + 1) % out.stretches.size()].movement;
        if (std::ranges::find(known, std::pair(from, to)) != known.end()) continue;
        known.push_back({from, to});
        const auto &[name_a, ma] = s.movements[from];
        const auto &[name_b, mb] = s.movements[to];
        a = b = s.rest;
        sample(people, ma.clip, ma.length, a);
        sample(people, mb.clip, 0, b);
        const Footing back_a = ma.end.inverse(), back_b = mb.begin.inverse();
        for (uint32_t j = 0; j < s.count; ++j) {
            if (!out.borrows.empty() && out.borrows[j]) continue;
            const float apart = glm::distance(back_a(placed(people, s, a, j).at), back_b(placed(people, s, b, j).at));
            if (apart > kFits) return std::format("'{}' does not go on from '{}': '{}' would jump by {:.0f} cm", name_b, name_a, people.moves.names[s.first + j], 100 * apart);
        }
    }
    return {};
}

// book-begin: prints
// Goes through the round and writes down where each foot stands: where the recording has it at the moment it is flat on the ground,
// laid into the bent street at that moment.
void Planner::prints()
{
    const size_t count = out.stretches.size();
    out.prints.assign(s.legs.size(), {});
    for (Stretch& stretch : out.stretches) stretch.prints.assign(s.legs.size(), 0), stretch.places.assign(s.legs.size(), {});
    for (size_t leg = 0; leg < s.legs.size(); ++leg) {
        std::vector<Print>& all = out.prints[leg];
        // So far behind and before the ankle nothing should hang over a kerb.
        const float sole = glm::length((s.places[s.legs[leg].toes] - s.places[s.legs[leg].foot]) * vec3(1, 0, 1)) * out.tall, heel = std::max(0.42f * sole, 0.02f), toes = std::max(1.02f * sole, 0.03f);
        const auto stands = [&](size_t i) -> const std::vector<Stand>& { return of(out.stretches[i % count]).feet[leg]; };
        // Whether a foot is already down when stretch i begins, and has been since the one before.
        const auto goes_on = [&](size_t i) {
            const std::vector<Stand>&now = stands(i), &past = stands(i + count - 1);
            return !now.empty() && now[0].from <= 0 && !past.empty() && past.back().to >= of(out.stretches[(i + count - 1) % count]).length - 1e-4f;
        };
        bool flat = false;                 // whether the last print is from a moment in which the sole was flat
        for (size_t i = 0; i < count; ++i) {
            Stretch& stretch = out.stretches[i];
            const Movement& m = of(stretch);
            for (size_t k = 0; k < stands(i).size(); ++k) {
                const Stand& stand = stands(i)[k];
                const double to = stretch.begin + stand.to / stretch.speed;
                const bool on = k == 0 && i > 0 && goes_on(i);
                if (on) all.back().to = to;
                if (k == 0) stretch.prints[leg] = static_cast<uint32_t>(on ? all.size() - 1 : all.size());
                if (on && (flat || !stand.flat)) continue;
                pose = s.rest;
                sample(people, m.clip, stand.calm, pose);
                Print print{stretch.begin + stand.from / stretch.speed, to, street(out, s, stretch, pose[0], stand.calm) * sized(stand.place, out.tall)};
                if (stretch.way != kNoNode) {
                    // The nearest place where the whole foot is on one side of every kerb.
                    const Way& way = out.ways[stretch.way];
                    const float ankle = -(sized(stretch.place, out.tall)(stand.place.at * out.tall)).z * stretch.stretched;
                    const auto clear = [&](float by) { return way(ankle + by - heel).y == way(ankle + by + toes).y; };
                    float by = 0;
                    for (int n = 1; n <= 12 && !clear(by) && mistake != kBreakKerbs; ++n) by = 0.01f * static_cast<float>((n + 1) / 2 * (n % 2 ? 1 : -1) * 2);
                    print.place.at += by * Footing{{}, way(ankle).w}(vec3(0, 0, -1));
                    print.place.at.y = mistake == kBreakKerbs ? way(0).y : way(ankle + by).y;
                    print.way = stretch.way, print.ahead = ankle + by;
                }
                flat = stand.flat;
                if (on) all.back().place = print.place, all.back().way = print.way, all.back().ahead = print.ahead;
                else all.push_back(print);
            }
            if (stands(i).empty()) stretch.prints[leg] = static_cast<uint32_t>(all.size());
        }
        if (all.empty()) {
            // Crossed legs of somebody who sits: a foot that never touches the ground stays where it is all the same.
            for (Stretch& stretch : out.stretches) {
                pose = s.rest;
                sample(people, of(stretch).clip, 0, pose);
                const Placed foot = placed(people, s, pose, s.legs[leg].foot);
                const Footing there{{foot.at.x, 0, foot.at.z}, yaw_towards(foot.turn * glm::inverse(placed(people, s, s.rest, s.legs[leg].foot).turn) * vec3(0, 0, -1))};
                if (all.empty()) all.assign(3, {-1e9, 1e9, street(out, s, stretch, pose[0], 0) * sized(there, out.tall)});
                stretch.prints[leg] = 1, stretch.places[leg] = {there, there};
            }
            continue;
        }
        // The round before and the one after.
        // Somebody who never lifts it.
        if (goes_on(0) && all.size() == 1) all[0].from = -1e9, all[0].to = 1e9;
        const bool closes = goes_on(0) && all.size() > 1;       // the last print is the first one of the next round
        if (closes && !flat) all.back().place = all.front().place;
        if (closes) all.front().place = all.back().place, all.front().from = all.back().from - out.length, all.back().to = all.front().to + out.length;
        Print past = closes ? all[all.size() - 2] : all.back(), next = closes ? all[1] : all.front();
        past.from -= out.length, past.to -= out.length, next.from += out.length, next.to += out.length;
        all.insert(all.begin(), past);
        all.push_back(next);
        for (Stretch& stretch : out.stretches) ++stretch.prints[leg];

        // Each stretch must also know where the recording has these prints, in its own coordinates. A foot that stands through several
        // stretches was measured in one of them, the first in which its sole is flat; the others get its place from there, or a foot that is
        // about to roll would jump. That also says where a foot comes from in the beginning, and where it goes to in the end.
        const auto places = [&](size_t i) -> std::vector<Footing>& { return out.stretches[i % count].places[leg]; };
        const auto on = [&](size_t i) { return link(of(out.stretches[i % count]), of(out.stretches[(i + 1) % count])); };
        std::vector<bool> first(count), last(count);       // whether the places of its first and last stand are right already
        bool measured = false;
        for (size_t i = 0; i < count; ++i) {
            places(i).push_back({});
            for (const Stand& stand : stands(i)) places(i).push_back(stand.place);
            places(i).push_back({});
            if (stands(i).empty()) continue;
            const bool was = i > 0 && goes_on(i) && measured;
            first[i] = !was && stands(i).front().flat;
            last[i] = stands(i).size() == 1 ? first[i] : stands(i).back().flat;
            measured = stands(i).size() == 1 ? was || first[i] : last[i];
        }
        if (closes && flat) first[0] = false, last[0] = last[0] && stands(0).size() > 1;
        for (size_t twice = 0; twice < 2 * count; ++twice) {
            const size_t i = twice % count, next_one = (i + 1) % count;
            if (!goes_on(next_one) || !last[i] || first[next_one]) continue;
            places(next_one)[1] = without_height(on(i).inverse() * places(i)[places(i).size() - 2]), first[next_one] = true;
            if (stands(next_one).size() == 1) last[next_one] = true;
        }
        for (size_t twice = 2 * count; twice-- > 0;) {
            const size_t i = twice % count, next_one = (i + 1) % count;
            if (!goes_on(next_one) || last[i] || !first[next_one]) continue;
            places(i)[places(i).size() - 2] = without_height(on(i) * places(next_one)[1]), last[i] = true;
            if (stands(i).size() == 1) first[i] = true;
        }
        for (size_t twice = 0; twice < 2 * count; ++twice) {
            const size_t i = twice % count, past_one = (i + count - 1) % count;
            places(i).front() = without_height(on(past_one).inverse() * places(past_one)[places(past_one).size() - (goes_on(i) ? 3 : 2)]);
        }
        for (size_t twice = 2 * count; twice-- > 0;) {
            const size_t i = twice % count;
            places(i).back() = without_height(on(i) * places(i + 1)[goes_on((i + 1) % count) ? 2 : 1]);
        }
    }
    if (!line.rests || mistake == kBreakHangingFeet) return;
    // On a high stool. The recordings were made on a chair, with the feet on the floor before it.
    for (size_t leg = 0; leg < s.legs.size(); ++leg) {
        const float side = s.places[s.legs[leg].foot].x * out.tall;
        Footing there{line.from, glm::radians(line.yaw)};
        there.at = there(vec3(side, line.feet.y, -line.feet.x));
        for (Print& print : out.prints[leg]) print.place = there;
    }
}
// book-end: prints

std::string Planner::plan()
{
    if (!line.round.empty()) {
        const Movement* stride = find(line.gait);
        if (stride && !stride->strides) problem = std::format("'{}' cannot be repeated for ever", line.gait);
        if (problem.empty()) along(line.round, true, {}, stride, nullptr);
    } else {
        vec3 miss(0);
        for (int i = 0; i < 24 && problem.empty(); ++i) {
            acts(miss);
            const vec3 off = (hips_at.at - line.from) * vec3(1, 0, 1);
            if (glm::length(off) < 0.001f || mistake == kBreakOpenRounds) break;
            miss += (i < 4 ? 1.0f : 0.5f) * off;       // carefully, if it does not come closer quickly: a short way also changes its direction
        }
        const float off = glm::distance(hips_at.at, line.from);
        if (problem.empty() && off > 0.01f && mistake != kBreakOpenRounds) problem = std::format("the round ends {:.2f} m from where it began", off);
    }
    if (problem.empty()) problem = fits();
    if (!problem.empty()) return problem;
    out.length = end();
    if (line.takes > 0) {
        const double haste = out.length / static_cast<double>(line.takes);
        if (!(haste > 0.75 && haste < 1.35)) return std::format("the round takes {:.0f} s, which is too far from {:.0f}", out.length, line.takes);
        for (Stretch& stretch : out.stretches) stretch.begin /= haste, stretch.speed *= static_cast<float>(haste);
        out.length = static_cast<double>(line.takes);
    }
    prints();
    return problem;
}

// book-begin: reach
// Two bones, so that the foot arrives at `goal`: hip, knee and ankle are the corners of a triangle of which all sides are known. The
// knee keeps pointing where it did. In a leg that is nearly straight it would jump by centimetres for a millimetre at the foot. So the
// last three hundredths are never used up: the leg gets a little longer instead, by a centimetre or two, which nobody sees.
void reach(NodePose& thigh, NodePose& shin, NodePose& foot, const Placed& above, vec3 goal, quat sole, float size)
{
    const Placed a = {above.at + above.turn * (thigh.translation * size), above.turn * thigh.rotation};
    const Placed b = {a.at + a.turn * (shin.translation * size), a.turn * shin.rotation}, c = {b.at + b.turn * (foot.translation * size), {}};
    float upper = glm::distance(a.at, b.at), lower = glm::distance(b.at, c.at);
    constexpr float kFree = 0.97f, kLeft = 1 - kFree;
    const float span = std::max(glm::distance(a.at, goal), std::abs(upper - lower) + 0.001f), used = span / (upper + lower);
    const float longer = used <= kFree ? 1.0f : used / (kFree + kLeft * (1 - std::exp((kFree - used) / kLeft)));
    upper *= longer, lower *= longer;
    const vec3 along = glm::normalize(c.at - a.at), knee = (b.at - a.at) - along * glm::dot(b.at - a.at, along);
    const vec3 bend = glm::length(knee) > 1e-4f ? knee : above.turn * vec3(0, 0, -1);
    // Turned with the leg: a foot that is lifted high past the hip must not turn the knee round.
    const vec3 to = glm::normalize(goal - a.at), turned_bend = quat(along, to) * bend, out = glm::normalize(turned_bend - to * glm::dot(turned_bend, to));
    const float cosine = std::clamp((upper * upper + span * span - lower * lower) / (2 * upper * span), -1.0f, 1.0f);
    const vec3 middle = a.at + upper * (cosine * to + std::sqrt(1 - cosine * cosine) * out);
    // Each bone turns with the plane in which the leg bends, or the trousers would twist.
    const auto frame = [](vec3 bone, vec3 normal) {
        const vec3 x = glm::normalize(bone), y = glm::normalize(glm::cross(normal, x));
        return glm::quat_cast(glm::mat3(x, y, glm::cross(x, y)));
    };
    const vec3 plane = glm::cross(along, bend), plane_now = glm::cross(to, out);
    const quat upper_now = frame(middle - a.at, plane_now) * glm::inverse(frame(b.at - a.at, plane)) * a.turn;
    const quat lower_now = frame(goal - middle, plane_now) * glm::inverse(frame(c.at - b.at, plane)) * b.turn;
    thigh.rotation = glm::normalize(glm::inverse(above.turn) * upper_now);
    shin.rotation = glm::normalize(glm::inverse(upper_now) * lower_now);
    foot.rotation = glm::normalize(glm::inverse(lower_now) * sole);
    shin.translation *= longer, foot.translation *= longer;
}
// book-end: reach

// How high the ground is under the hips, and how much the body leans back for it, in radians. Two legs carry a body upright, and the lower foot
// counts most, or it could not reach the ground. On four a kerb is half as high as the legs are long: there the upper foot of a pair counts a little
// more, or it could not be lifted any more. And the front goes up first.
std::pair<float, float> under(const Skeleton& s, const std::vector<float>& grounds)
{
    struct Pair {
        float sum = 0, lowest = 1e9f, highest = -1e9f, at = 0, feet = 0;
        float low() const { return glm::mix(sum / feet, lowest, 0.7f); }
        float high() const { return glm::mix(sum / feet, highest, 0.45f); }
    } front, back;
    const float hips = s.places[0].z;
    for (size_t i = 0; i < grounds.size(); ++i) {
        const float at = s.places[s.legs[i].foot].z;
        Pair& pair = s.legs.size() > 2 && at < hips ? front : back;
        pair.sum += grounds[i], pair.lowest = std::min(pair.lowest, grounds[i]), pair.highest = std::max(pair.highest, grounds[i]), pair.at += at, pair.feet += 1;
    }
    if (front.feet == 0 || back.feet == 0) return {(front.feet ? front : back).low(), 0.0f};
    front.at /= front.feet, back.at /= back.feet;
    const float slope = (front.high() - back.high()) / (back.at - front.at);
    return {back.high() + slope * (back.at - hips), std::atan(slope)};
}

}   // namespace

static uint32_t movement_number(const Skeleton& s, std::string_view name)
{
    for (uint32_t i = 0; i < s.movements.size(); ++i) if (s.movements[i].first == name) return i;
    return kNoNode;
}

namespace {

NodePose between(const NodePose& a, const NodePose& b, float share)
{
    if (share == 1) return b;
    return {glm::mix(a.translation, b.translation, share), glm::slerp(a.rotation, b.rotation, share), a.scale};
}

// Whoever walks beside somebody and talks looks at them now and then: for some seconds out of ten, and nobody at the same moment as others.
// Radians to the left. Nobody looks over the shoulder: at somebody straight behind them not at all, which also lets the look change sides without a jump.
float looks_aside(const Loan& loan, double time, float heading)
{
    constexpr double kEach = 10.7;
    constexpr float kMost = 0.75f;
    const float in = static_cast<float>(std::fmod(std::max(time, 0.0) + 1.7 * loan.ahead, kEach));
    return kMost * std::sin(yaw_towards(vec3(loan.beside.x, 0, loan.beside.y)) - heading) * smooth(in / 0.7f) * smooth((5.5f - in) / 0.9f);
}

// How much of a borrowed face shows, 0 to 1, `now` seconds into a stretch: none in a recording that has a living face of its own.
float lent(const Skeleton& s, const Person& p, size_t stretch, float now)
{
    const auto still = [&](size_t i) { return !s.movements[p.stretches[i % p.stretches.size()].movement].second.blinks; };
    if (!still(stretch)) return 0;
    const float left = s.movements[p.stretches[stretch].movement].second.length - now;
    return std::min(still(stretch + p.stretches.size() - 1) ? 1.0f : smooth(now / kFaceFades), still(stretch + 1) ? 1.0f : smooth(left / kFaceFades));
}

}   // namespace

namespace {

// The moment of a round, and what is played then.
struct Playing {
    double t = 0;                      // seconds since the round began
    const Stretch* stretch = nullptr;
    float now = 0;                     // seconds of its movement
};
Playing playing(const Skeleton& s, const Person& p, double time)
{
    double t = std::fmod(std::isfinite(time) ? time + p.begins : 0.0, p.length);
    if (t < 0) t += p.length;
    const auto after = std::upper_bound(p.stretches.begin(), p.stretches.end(), t, [](double x, const Stretch& y) { return x < y.begin; });
    const Stretch& stretch = *(after == p.stretches.begin() ? after : after - 1);
    return {t, &stretch, std::clamp(static_cast<float>(t - stretch.begin) * stretch.speed, 0.0f, s.movements[stretch.movement].second.length)};
}
// Metres along its way that the hips of a stretch are; `root`: as the movement has them now.
float metres_along(const Person& p, const Skeleton& s, const Stretch& stretch, const NodePose& root)
{
    return -(sized(stretch.place, p.tall) * Footing{hips(s, root).at * p.tall, 0}).at.z * stretch.stretched;
}
// The prints between which a foot is: the one it stands on or has left, and the next.
size_t last_print(const Person& p, const Stretch& stretch, size_t leg, double t)
{
    const std::vector<Print>& prints = p.prints[leg];
    const uint32_t own = stretch.prints[leg];
    size_t i = own > 0 ? own - 1 : 0;
    while (i + 2 < prints.size() && prints[i + 1].from <= t) ++i;
    return i;
}
// Whoever steps aside on the spot: how much of it the hips have done, or one of the feet, and how high that is lifted.
struct Stepped {
    float share = 1, lift = 0;
};
Stepped stepped(const Detour& d, const Skeleton& s, size_t leg)
{
    if (d.stepped >= 1) return {};
    if (leg >= s.legs.size()) return {smooth(d.stepped)};
    // The foot on that side goes first.
    const auto legs = static_cast<float>(s.legs.size());
    const vec3 foot = s.places[s.legs[leg].foot];
    float turn = foot.x * d.aside > 0 ? 0.0f : legs / 2;
    if (legs > 2) turn += foot.z < s.places[0].z ? 0.0f : 1.0f;
    const float strides = std::ceil(std::abs(d.aside) / kSideStride), done = d.stepped * strides, whole = std::floor(done);
    const float own = std::clamp((done - whole) * legs - turn, 0.0f, 1.0f);
    return {(whole + smooth(own)) / strides, 0.07f * std::sin(3.14159f * own)};
}
// Something beside the way, `ahead` metres along it, goes where the detour takes it, and turns with it. leg: whose print it is; none: the hips.
Footing beside(const Person& p, const Skeleton& s, const Going* going, uint32_t way, float ahead, Footing place, size_t leg = SIZE_MAX)
{
    if (!going || going->detours.empty() || way == kNoNode) return place;
    const Way& line = p.ways[way];
    const auto at_place = [&](float metres) {
        float aside = 0;
        for (const Detour& d : going->detours) aside += stepped(d, s, leg).share * detour_at({d}, way, metres, line);
        return aside;
    };
    const float aside = at_place(ahead);
    constexpr float kLook = 0.1f;
    const float slope = (at_place(ahead + kLook) - at_place(ahead - kLook)) / (2 * kLook);
    if (aside == 0 && slope == 0) return place;
    const vec4 at = line(ahead);
    const vec3 here(at.x, 0, at.z), right = Footing{{}, at.w}(vec3(1, 0, 0));
    const float height = place.at.y;
    const auto moved = [&](float by) { return Footing{here + by * right, -std::atan(slope)} * Footing{-here, 0} * place; };
    const Footing there = moved(aside);
    // On a step to the side, over a kerb, a foot goes from the old height to the new one bit by bit.
    float from = height, to = height, share = 1;
    if (going->ground) {
        float before = 0, after = 0;
        for (const Detour& d : going->detours) {
            const float whole = detour_at({d}, way, ahead, line);
            after += whole, before += d.stepped < 1 ? 0.0f : whole;
            if (d.stepped < 1) share = stepped(d, s, leg).share;
        }
        // On the way itself a print knows the ground better than the map does.
        const auto ground = [&](float by) { return std::abs(by) < 0.01f ? height : free_ground_height(*going->ground, moved(by).at, height); };
        to = ground(after), from = share < 1 ? ground(before) : to;
    }
    return {{there.at.x, glm::mix(from, to, share), there.at.z}, there.yaw};
}

}   // namespace

float detour_at(const std::vector<Detour>& detours, uint32_t way, float ahead, const Way& line)
{
    float aside = 0;
    for (const Detour& d : detours) {
        if (d.way != way) continue;
        float from = ahead - d.middle;
        if (line.closed) from = std::remainder(from, line.length);
        if (from < 0 && d.before <= 0) {
            aside += d.aside;
            continue;
        }
        const float out = std::abs(from) - d.flat;
        aside += d.aside * smooth(1 - out / (from < 0 ? d.before : d.after));
    }
    return aside;
}

// The hips alone. Their keys stand first, so the other joints are not looked at.
static NodePose root_at(const People& people, const Skeleton& s, uint32_t clip, float time)
{
    NodePose root = s.rest[0];
    bool moved = false, turned = false;
    for (const AnimationChannel& c : people.moves.clips[clip].channels) {
        if (moved && turned) break;
        if (people.joint_of[c.pose] != 0) continue;
        const vec4 v = animation_value(people.moves, c, time);
        if (c.target == KeyTarget::Translation) root.translation = v, moved = true;
        if (c.target == KeyTarget::Rotation) root.rotation = quat(v.w, v.x, v.y, v.z), turned = true;
    }
    return root;
}

OnWay person_on_way(const People& people, const Person& p, double time)
{
    const Skeleton& s = people.skeletons[p.skeleton];
    const Playing at = playing(s, p, time);
    OnWay on{.way = at.stretch->way};
    const NodePose root = root_at(people, s, s.movements[at.stretch->movement].second.clip, at.now);
    on.at = without_height(street(p, s, *at.stretch, root, at.now)).at;
    if (on.way == kNoNode) return on;
    on.ahead = on.decided = metres_along(p, s, *at.stretch, root);
    const Way& line = p.ways[on.way];
    for (size_t leg = 0; leg < s.legs.size(); ++leg) {
        const size_t i = last_print(p, *at.stretch, leg, at.t);
        const bool stands = at.t <= p.prints[leg][i].to;
        const Print& print = p.prints[leg][stands ? i : i + 1];
        on.both_feet = on.both_feet && (stands || s.legs.size() > 2);      // on three legs one stands as well
        if (print.way != on.way) continue;
        const float further = line.closed ? std::remainder(print.ahead - on.ahead, line.length) : print.ahead - on.ahead;
        on.decided = std::max(on.decided, on.ahead + further);
    }
    return on;
}

void person_poses(const People& people, const Person& p, const std::vector<MovingNode>& nodes, double clock, std::vector<NodePose>& poses, const Going* going)
{
    std::vector<NodePose> pose;
    const Skeleton& s = people.skeletons[p.skeleton];
    const double time = clock;         // of arms and faces that follow the clock, also of whoever waits
    const Playing at_now = playing(s, p, clock - (going ? going->late : 0));
    const double t = at_now.t;
    const Stretch& stretch = *at_now.stretch;
    const Movement& m = s.movements[stretch.movement].second;
    const float now = at_now.now;
    pose = s.rest;
    sample(people, m.clip, now, pose, p.borrows.empty() ? nullptr : &p.borrows, false);
    // book-begin: loans
    for (const Loan& loan : p.loans) {
        const Movement& other = s.movements[loan.movement].second;
        const float share = loan.face ? lent(s, p, static_cast<size_t>(&stretch - p.stretches.data()), now) : 1.0f;
        if (share == 0) continue;
        std::vector<NodePose> theirs = pose;
        sample(people, other.clip, static_cast<float>(std::fmod(std::max(time, 0.0) + loan.ahead, static_cast<double>(other.length))), theirs, &loan.joints, true);
        for (uint32_t j = 0; j < s.count; ++j) if (loan.joints[j]) pose[j] = between(pose[j], theirs[j], share);
        if (loan.beside == glm::vec2(0)) continue;
        // Half of it in the neck and half in the head, around the vertical.
        const float half = 0.5f * looks_aside(loan, time, street(p, s, stretch, pose[0], now).yaw + hips(s, pose[0]).yaw);
        for (uint32_t j = 0; j < s.count; ++j) {
            const std::string& name = people.moves.names[s.first + j];
            if (name != "Neck" && name != "Head") continue;
            const quat above = placed(people, s, pose, people.moves.nodes[s.first + j].parent - s.first).turn;
            pose[j].rotation = glm::normalize(glm::inverse(above) * about_up(half) * above * pose[j].rotation);
        }
    }
    // book-end: loans
    if (going && going->still > 0) if (const uint32_t waits = movement_number(s, kFaceMovement); waits != kNoNode) {
        // Whoever waits lets the arms hang and looks about, while the legs stay as they are, in the middle of a step.
        std::vector<NodePose> theirs = pose;
        const Movement& other = s.movements[waits].second;
        uint32_t neck = 0;
        while (neck < s.count && people.moves.names[s.first + neck] != "Neck") ++neck;
        if (neck < s.count) {
            const std::vector<bool> above = all_on(people, s, neck);
            sample(people, other.clip, static_cast<float>(std::fmod(std::max(time, 0.0) + 3.0 * p.number, static_cast<double>(other.length))), theirs, &above, true);
            // Between two hands that are turned by nearly half a circle there are two ways. Which one: always the one to how that recording begins, or a hand would flick over.
            std::vector<NodePose> at_first = pose;
            sample(people, other.clip, 0, at_first, &above, true);
            for (uint32_t j = 0; j < s.count; ++j) {
                if (!above[j] || (!p.borrows.empty() && p.borrows[j])) continue;
                const quat walks = pose[j].rotation, first = glm::dot(walks, at_first[j].rotation) < 0 ? -at_first[j].rotation : at_first[j].rotation;
                const quat then = glm::dot(first, theirs[j].rotation) < 0 ? -theirs[j].rotation : theirs[j].rotation;
                pose[j].translation = glm::mix(pose[j].translation, theirs[j].translation, going->still);
                pose[j].rotation = glm::normalize(glm::mix(walks, then, going->still));      // unlike slerp, mix takes the way it is told
            }
        }
    }
    Footing at = without_height(street(p, s, stretch, pose[0], now));
    if (stretch.way != kNoNode) at = without_height(beside(p, s, going, stretch.way, metres_along(p, s, stretch, pose[0]), at));

    // book-begin: feet
    // Where each foot is to go: as the recording has it, seen from the print it stands on. On its way from one print to the next it
    // leaves the one bit by bit and comes closer to the other.
    struct Goal {
        vec3 ankle;
        quat sole;
    };
    std::vector<Goal> goals;
    std::vector<float> grounds;        // under each foot
    for (size_t leg = 0; leg < s.legs.size(); ++leg) {
        const std::vector<Print>& prints = p.prints[leg];
        const uint32_t own = stretch.prints[leg];
        const size_t i = last_print(p, stretch, leg, t);
        const auto seen = [&](size_t print) { return stretch.places[leg][std::min(print + 1 - own, stretch.places[leg].size() - 1)]; };     // where the recording has it
        Print from = prints[i], to = prints[i + 1];
        from.place = beside(p, s, going, from.way, from.ahead, from.place, leg), to.place = beside(p, s, going, to.way, to.ahead, to.place, leg);
        float lift = 0;
        if (going) for (const Detour& d : going->detours) lift = std::max(lift, stepped(d, s, leg).lift * p.tall);
        const Placed foot = placed(people, s, pose, s.legs[leg].foot);
        const auto laid = [&](const Footing& frame) { return frame(foot.at * p.tall); };
        const Footing a = from.place * sized(seen(i), p.tall).inverse();
        if (t <= from.to || p.mistake == kBreakNoPrints) {
            goals.push_back({laid(a) + vec3(0, lift, 0), about_up(a.yaw) * foot.turn});
            grounds.push_back(a.at.y);
        } else {
            const Footing b = to.place * sized(seen(i + 1), p.tall).inverse();
            const float way = static_cast<float>((t - from.to) / std::max(to.from - from.to, 1e-6)), share = smooth(way);
            vec3 ankle = glm::mix(laid(a), laid(b), share);
            // Up a kerb early, down it late; but not so late that a cat's foot is higher than its hips, which go down meanwhile.
            const float step = b.at.y - a.at.y, height = a.at.y + step * smooth(step > 0 ? way * 1.7f : (way - 0.2f) * 1.4f);
            ankle.y = height + foot.at.y * p.tall + lift;
            goals.push_back({ankle, about_up(a.yaw + turned(b.yaw - a.yaw) * share) * foot.turn});
            grounds.push_back(a.at.y + step * share);
        }
    }
    // book-end: feet

    const auto [ground, lean] = under(s, grounds);
    pose[0].translation = at(pose[0].translation * p.tall) + vec3(0, ground, 0);
    pose[0].rotation = about_up(at.yaw) * glm::angleAxis(lean, vec3(1, 0, 0)) * pose[0].rotation;
    if (p.mistake != kBreakNoPrints) {
        for (size_t leg = 0; leg < s.legs.size(); ++leg) {
            const Leg& l = s.legs[leg];
            const uint32_t hip = people.moves.nodes[s.first + l.thigh].parent - s.first;
            Placed above = placed(people, s, pose, hip);
            above.at = pose[0].translation + (above.at - pose[0].translation) * p.tall;
            reach(pose[l.thigh], pose[l.shin], pose[l.foot], above, goals[leg].ankle, goals[leg].sole, p.tall);
        }
    }
    pose[0].scale = glm::vec3(p.tall);
    for (uint32_t j = 0; j < s.count; ++j) if (const uint32_t to = nodes[p.first_node + j].pose; to != kNoNode) poses[to] = pose[j];
}

std::string not_learnt(const Skeleton& s, const PersonLine& line)
{
    const auto unknown = [&](const std::string& name) { return !name.empty() && movement_number(s, name) == kNoNode; };
    const bool walks = !line.round.empty() || std::ranges::any_of(line.acts, [](const ActLine& a) { return a.kind == ActLine::Kind::Walks; });
    if (walks && unknown(line.gait)) return line.gait;
    for (const std::string* name : {&line.held, &line.talks}) if (unknown(*name)) return *name;
    for (const ActLine& act : line.acts) for (const std::string& name : act.does) if (unknown(name)) return name;
    return {};
}

std::string person_plan(const People& people, const PersonLine& line, uint32_t skeleton, Person& out, uint32_t mistake)
{
    if (skeleton >= people.skeletons.size()) return "there is no such skeleton";
    const Skeleton& s = people.skeletons[skeleton];
    out.name = line.name, out.skeleton = skeleton, out.tall = line.tall, out.begins = line.begins, out.rests = line.rests, out.mistake = mistake;
    out.loans.clear(), out.borrows.clear();
    const auto joint = [&](uint32_t n) -> const std::string& { return people.moves.names[s.first + n]; };
    if (!line.talks.empty()) {
        // Head and arms hang on the neck.
        uint32_t neck = 0;
        while (neck < s.count && joint(neck) != "Neck") ++neck;
        const uint32_t talks = movement_number(s, line.talks);
        if (neck == s.count) return std::format("'{}' has no joint 'Neck'", s.name);
        if (talks == kNoNode) return std::format("'{}' has no movement '{}'", s.name, line.talks);
        out.borrows = all_on(people, s, neck);
        out.borrows[neck] = true;
        out.loans.push_back({.movement = talks, .joints = out.borrows, .ahead = line.begins, .beside = mistake == kBreakTalksToNobody ? glm::vec2(0) : line.beside});
    }
    if (!line.held.empty() && mistake != kBreakArmNotBorrowed) {
        // The arm from which the hand hangs, up to the joint called 'arm_...', and everything on it.
        uint32_t hand = 0;
        while (hand < s.count && joint(hand) != line.hand) ++hand;
        if (hand == s.count) return std::format("'{}' has no joint '{}'", s.name, line.hand);
        const auto above = [&](uint32_t n) { return people.moves.nodes[s.first + n].parent - s.first; };
        uint32_t arm = hand;
        while (arm != 0 && !joint(arm).starts_with("arm_")) arm = above(arm);
        if (arm == 0) return std::format("'{}' hangs on no joint called 'arm_...'", line.hand);
        std::vector<bool> joints = all_on(people, s, arm);
        joints[arm] = true;
        const uint32_t held = movement_number(s, line.held);
        if (held == kNoNode) return std::format("'{}' has no movement '{}'", s.name, line.held);
        out.borrows.resize(s.count);
        for (uint32_t j = 0; j < s.count; ++j) out.borrows[j] = out.borrows[j] || joints[j];
        out.loans.push_back({.movement = held, .joints = std::move(joints), .ahead = line.begins});
    }
    Planner planner{people, s, line, out, mistake};
    std::string problem = planner.plan();
    // A face for whoever has none of their own at some time.
    const uint32_t faces = movement_number(s, kFaceMovement);
    const bool still = std::ranges::any_of(out.stretches, [&](const Stretch& stretch) { return !s.movements[stretch.movement].second.blinks; });
    if (!s.face.empty() && still && faces != kNoNode && mistake != kBreakStillFaces) {
        // Everybody at another moment of it: with this number the moments of any number of people lie well apart.
        const double share = std::fmod(0.6180339887 * out.number, 1.0);
        out.loans.push_back({.movement = faces, .joints = s.face, .ahead = mistake == kBreakOneClock ? 0 : share * s.movements[faces].second.length, .face = true});
    }
    return problem;
}

void people_poses(const People& people, const std::vector<MovingNode>& nodes, double time, std::vector<NodePose>& poses, std::span<const Going> goings)
{
    for (size_t n = 0; n < people.persons.size(); ++n) person_poses(people, people.persons[n], nodes, time, poses, n < goings.size() ? &goings[n] : nullptr);
}
