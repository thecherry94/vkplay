// What of a fight is seen and heard: turns the state of the world and the list of what happened (game/sim/world.h) into things that move, lamps, effects and sounds. It never
// writes back.
#pragma once

#include "base/sound.h"
#include "game/life/workshop.h"
#include "game/fight.h"
#include "game/sim/lane.h"
#include "game/story/night.h"
#include "scenes/model/stage.h"
#include "scenes/space/cockpit.h"
#include "scenes/space/shield_spot.h"

#include <deque>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

// Rows of StageWish::runs, in this order.
enum FightRun : uint32_t { kRocksRun, kStationRun, kShipsRun, kPiecesRun, kMissilesRun, kBoatsRun, kPlacesRun, kHaulersRun, kMinersRun, kCatchersRun, kChunksRun, kRingsRun, kLaneBoatsRun, kLaneHaulersRun, kTugsRun, kPanelsRun, kParkedRun, kSpacersRun, kNestBoatsRun, kRemainsRun, kTurretsRun, kReactorsRun, kDishesRun, kPostsRun, kHighwayRun, kWatchRun, kTrafficRun, kMountsRun = kTrafficRun + 11, kMounts2Run, kMounts3Run, kMounts6Run, kCockpitRun, kCockpitPartsRun, kCapitalsRun, kMountedRun, kBigPiecesRun, kWorkshopRun, kHarrierRun, kShrikeRun, kGyrfalconRun, kMouthRun, kShielderRun, kGlassRun, kCabinRun, kBuzzardRun, kLancerRun, kBulwarkRun, kGnatRun };      // from kTrafficRun on one for each kind of craft; the last: parts of weapons with one material, with two and with six; the cockpit, and with four materials what moves in it and the hull around it; at the end who sits behind glass, seen from outside
// An engine that burns: at its nozzle a few points, so hot that they are white, around them a haze, a flame behind it, and the streak that a lens draws through strong lamps. `at`: the middle of the
// nozzle; back: which way it blows; wide: its radius; work: 0 idle, 1 all it has, more in a burst; points: not where the model has a grille of its own.
const char* ship_mesh(ShipKind kind, uint8_t side);
glm::vec3 engine_light(uint8_t side);
// In the ship's own frame: where its engines end, and how wide they are.
struct Engines {
    glm::vec3 at[3];
    int count;
    float wide;
    float apart = 0;            // not 0: each of them is two, so far to both sides of that place
    int engine[3] = {0, 1, 2};  // which of the engines among its parts makes it burn, counted as in parts.txt; kAllEngines: it hangs on all of them
};
constexpr int kAllEngines = -1;
Engines engines_of(ShipKind kind);
// How well that nozzle burns, 0 to 1: as well as its engine works. One that hangs on all of them goes out with the last.
float nozzle_works(const Engines& engines, int nozzle, const ShipParts& parts, const Ship& ship);
struct FightView;
glm::mat4 wreck_matrix(const FightView& view, const Wreck& wreck);       // where it is in this picture; wrecks_shown.cpp
void engine_burns(Effects& effects, const glm::vec3& at, const glm::quat& stands, float wide, float work, const glm::vec3& light, const glm::vec3& eye, const glm::vec3& right, bool points = true, float streak = 1);
std::vector<ThingsScript::Run> fight_runs();
MeshRoom place_room();               // for the bodies of places, which arrive
// Where the renderer puts the station, so that it is seen where the rules feel it. `turned`: cosine and sine.
glm::mat4 station_matrix(const Station& station, const glm::dvec3& origin, const glm::dvec2& turned);

struct Ambush;
struct Den;
struct Docking;
struct Nest;
struct Place;
struct Sign;
struct System;
struct Traffic;
struct FightView {
    const World& before;            // one step before `now`
    const World& now;
    const Station* station;         // nullptr: there is none
    double part;                    // the picture is this share of a step after `before`
    glm::dvec3 origin;              // the middle that the picture counts from
    uint32_t player;                // his ship
    bool first_person;              // then it is not seen
    bool photo;                     // somebody takes a picture of his ship: no light from where the camera is
    float dt;                       // seconds since the last picture
    float shot_lasts;               // GunNumbers::left
    float scatter_lasts = 1, rail_lasts = 1, bow_lasts = 1, bow_charge = 1, lance_charge = 1;     // the same of the guns that the yard sells; LaserNumbers::charge
    glm::dvec3 eye;
    glm::vec3 right = {1, 0, 0};    // of the picture: along it runs the streak that a lens makes of a strong lamp
    const Hulls& hulls;             // the shapes of ships: a shield lies on them
    float fast = 0;                 // 0 to 1: in fast flight
    float loads = 0;                // 0 to 1: how far the drive is loaded
    const Ambush* ambush = nullptr; // whether somebody hunts the player in fast flight, or holds him
    const std::vector<Sign>* signs = nullptr;       // beside the way, and the places they name
    const std::vector<Place>* places = nullptr;
    const System* system = nullptr;                 // for its lanes
    const Ride* ride = nullptr;
    const Nest* nest = nullptr;                     // how far one is with the raiders at home,
    const Den* den = nullptr;                       // and where everything is there
    const Traffic* traffic = nullptr;               // around the large station
    const Docking* docking = nullptr;               // the player's, at a station
    const Track* node = nullptr;                    // the ring by which one gets back into a lane out of which one has fallen; its first one
    bool node_dark = false;                         // raiders hold it
    const CockpitState* cockpit = nullptr;          // in first person
    const Workshop* workshop = nullptr;             // work is done on his ship, in a hall
    const Night* night = nullptr;                   // long ago: two giants (night_shown.cpp),
    GreatNumbers great;                             // and the numbers of a beam
    bool petrel_lies = false;                       // at the quay: the player's corvette, or the one that is for sale
};

// The light of an explosion at its brightest. size: Event::strength, twice the length of the ship that is gone.
FreeLamp explosion_lamp(const glm::vec3& at, float size);

// A thing that goes where somebody goes, and what he was when it came: a ship may become another one and keep its number.
struct Follower {
    Handle is;
    uint8_t kind = 0;
};
using Followers = std::map<uint32_t, Follower>;

class FightShown {
public:
    std::function<Handle(std::string_view object)> body;        // of the place that stands there: its meshes, which have arrived (place_loader.h)
    void begin(Stage& stage, Sounds& sounds, const Fight& fight, const glm::dvec3& origin);      // also for another round: whatever is there of the last one goes
    void comes(Stage& stage, const RockGrid& things, const glm::dvec3& origin);        // rocks and a station, at once
    void goes(Stage& stage);
    void happened(Stage& stage, Sounds& sounds, const std::vector<Event>& events, const FightView& view);
    void show(Stage& stage, Sounds& sounds, const FightView& view);
    void torn_out(Stage& stage, const FightView& view, const glm::vec3& at, const glm::vec3& ahead);       // ambush_shown.cpp
    float hurt = 0;                 // 1 when something hits the player, fading; and when something bursts close by
    float shakes = 0;               // to be taken by whoever holds the camera

private:
    struct LaneThing {
        uint32_t run = 0;
        Handle is;
    };
    struct Beam {
        uint32_t ship;
        uint8_t side;
        glm::dvec3 at, was;         // where it ends, after this step and after the one before: the ship is shown in between, so the beam is as well
        bool hits;
        Gun kind = Gun::Beam;
        uint8_t mount = 0;          // which of its guns
    };
    struct RailTrail { glm::dvec3 from, to; float left; };
    std::vector<RailTrail> rails_;                  // where bolts of a rail gun have been, for a third of a second
    std::map<uint32_t, Handle> howls_;          // Lancers who are about to shoot
    bool lance_shot_ = false;                   // one has, in this round: the log says so once
    std::map<uint32_t, Handle> loads_;          // lances that take their power, and their sound
    struct Struck {                 // a shield that glows where it was hit
        uint32_t ship;
        EffectPatch spot;           // in the ship's own frame
        glm::vec3 at;               // its middle, there
        float light, left;          // left: 1 when it is hit, 0 when nothing of it is seen any more
        float since = 0;            // seconds since the first hit here
    };
    struct Burst {                  // a light that goes out
        glm::dvec3 at;
        glm::vec3 light;
        float left, life, radius;
        float glare = 1;            // 0: too weak for the lens to show rays
    };
    struct Ember {
        glm::dvec3 at, speed;
        float left, wait;
    };
    struct Late {                   // what bursts a little after the rest
        glm::dvec3 at, speed;
        float in, size;
    };
    struct Comes { float since = 0, length = 18; bool stands = false; glm::dvec3 way = {}, stood = {}; };       // the way it came, and where it stood then: its wake stays there
    std::map<uint32_t, Comes> arrivals_;            // whoever falls out of fast flight just now
    float tear_was_ = 1e9f;                         // seconds of the giant's tear, in the last picture
    void arrives(uint32_t ship, float length);                                                                  // arrivals_shown.cpp
    void arrivals_show(Stage& stage, Sounds& sounds, const FightView& v, std::vector<FreeLamp>& wanted);
    void tear_shows(Stage& stage, Sounds& sounds, const FightView& v, const glm::mat4& it, float stern, float since, std::vector<FreeLamp>& wanted);
    struct Ending {                 // a wreck that still hangs together
        float since = 0, wait = 0;
        glm::vec3 place = {};       // where it burns, -1 to 1
        uint32_t run = 0;
        Handle ship, sits;          // the dark ship itself, and who sits behind its glass
        struct Short { glm::vec3 from = {}, to = {}; float left = 0, waits = 0.1f; };
        std::array<Short, 3> shorts = {Short{.waits = 0.12f}, {.waits = 0.35f}, {.waits = 0.8f}};      // currents that jump over the hull
    };
    void shorts(Stage& stage, const FightView& v, const Wreck& w, Ending& e, const glm::mat4& at, std::vector<FreeLamp>& wanted);
    std::map<uint32_t, Ending> endings_;
    std::map<uint32_t, std::vector<glm::vec3>> rims_;           // the edges of what a great beam has cut, by group
    void wrecks_show(Stage& stage, const FightView& v, std::vector<FreeLamp>& wanted);       // wrecks_shown.cpp
    void cuts_show(Stage& stage, const FightView& v, std::vector<FreeLamp>& wanted);
    void big_pieces_show(Stage& stage, const FightView& v, std::vector<FreeLamp>& wanted);
    void explode(Stage& stage, const glm::dvec3& at, const glm::dvec3& speed, float size, const FightView& view);
    void pops(Stage& stage, const glm::dvec3& at, const glm::dvec3& speed, float size, const FightView& view);
    void sparks(Stage& stage, const glm::dvec3& at, const glm::dvec3& speed, glm::vec3 light, int count, float fast, const FightView& view);
    void shield_hit(const Event& event, const Ship& ship, const FightView& view, float radius, float light);
    void lamps(Stage& stage, const FightView& view, std::vector<FreeLamp> wanted);
    glm::vec3 any_way();

    std::array<Handle, 2> giants_ = {};         // the Meridian, and the black one
    std::map<uint32_t, LaneThing> on_giant_;    // its mouth and the generators of its shield
    std::array<Handle, 10> boats_out_ = {};
    std::array<float, 10> burns_ = {};          // seconds until the next puff, for each place that burns
    float great_runs_ = 0;                      // 0 to 1, round and round: how far its power has come
    GreatBeam::State great_was_ = GreatBeam::State::Rests;
    void night_show(Stage& stage, Sounds& sounds, const FightView& v, std::vector<FreeLamp>& wanted);        // night_shown.cpp
    Followers glass_, cabins_;             // the panes of those that one can look into, and who sits behind them
    Followers large_ones_[8], fires_;           // Harriers, Shrikes, Gyrfalcons, Buzzards, Lancers, Bulwarks and Gnats, and what burns in their engines until the last of them has gone out
    void bow_shows(Stage& stage, Sounds& sounds, const FightView& v, uint32_t id, const glm::mat4& at, const glm::vec3& mouth, std::vector<FreeLamp>& wanted);
    void bow_shell_shows(Stage& stage, const FightView& v, const Shot& s, const glm::vec3& at, float age, std::vector<FreeLamp>& wanted);
    std::map<uint32_t, float> bow_loads_;                   // by ship: how far its gun had loaded in the last picture
    float bow_smoke_ = 0;
    Followers watch_;          // ships of the Watch that hunt the player
    Followers ships_, turrets_, reactors_, dishes_, pieces_, missiles_, capitals_, on_capitals_, big_pieces_;
    struct Mounted {                // the weapons of a ship that is close enough
        std::vector<std::pair<uint32_t, Handle>> parts;         // the run, and which
        std::vector<const char*> meshes;        // what each of them is: another weapon has others
        glm::vec3 aim = {0, 0, -1}; // where its lasers look: they need a moment
        float kick = 0, flash = 0;  // of its guns
        float shut = 0;             // the plates before the bow of a Shrike
        glm::vec3 lance = {0, 2.9f, -4.0f}, lance_looks = {0, 0, -1};       // of a Lancer: its tip, and where it looks, in the frame of the ship
        glm::vec3 spin = {}, pulls = {};        // of a Harrier: how it turned a moment ago, and how hard its drums push now (drum_of in mounts.h)
        bool pair = false;          // two guns that shoot together
        int barrel = 0;             // which of them has just fired
    };
    std::map<uint32_t, Mounted> mounted_;
    void mounts_show(Stage& stage, Sounds& sounds, const FightView& v, uint32_t ship, const glm::mat4& at, std::vector<FreeLamp>& wanted);
    void drums_blow(Stage& stage, const FightView& v, const Ship& ship, const glm::mat4& at, const glm::vec3& pulls);
    void mounts_go(Stage& stage, uint32_t ship);
    Handle hall_, arms_;                // of the workshop, and the robots around the ship
    bool arms_wide_ = false;
    Handle lies_;                       // the corvette at the quay
    void workshop_shows(Stage& stage, const FightView& v, const glm::mat4& ship, std::vector<FreeLamp>& wanted);     // workshop_shown.cpp
    void rocks_come(Stage& stage, const glm::dvec3& origin);
    std::vector<Handle> rocks_;
    std::vector<Rock> rocks_wait_;                          // of another round: they need the places of the last ones, and those rest for some frames
    int rocks_gone_ = 1000;                                 // so many frames ago the last ones went
    Handle station_;                    // or whatever else stands there
    uint32_t station_run_ = kStationRun, boats_run_ = kBoatsRun;
    std::vector<Handle> hunters_;       // raiders beside the ship, while it is in fast flight
    void ambush_shows(Stage& stage, const FightView& v, const glm::mat4& ship, std::vector<FreeLamp>& wanted);     // ambush_shown.cpp
    void hunters_go(Stage& stage);
    Handle hulk_;                       // the wreck one has come to, and what drifts around it
    std::vector<Handle> derelict_;
    void signs_show(Stage& stage, const FightView& v, std::vector<FreeLamp>& wanted);     // signs_shown.cpp
    void signs_go(Stage& stage);
    std::map<int, LaneThing> lane_things_;      // rings and ships of the lanes, by numbers of their own
    std::set<int> lane_now_;            // those of this picture
    Ride ride_;                         // the last one, and for a while after its end
    double ride_since_ = 0;             // seconds of it, at this picture
    void lanes_show(Stage& stage, const FightView& v, const glm::vec3& ours, std::vector<FreeLamp>& wanted);     // lane_shown.cpp
    void lanes_drop(Stage& stage);
    bool air_ = false;                          // in this picture there is a hall with air in it
    std::map<uint32_t, float> ripples_;         // of the harbour's curtain: who has flown through, and seconds since
    std::map<uint32_t, glm::vec3> ripple_at_;
    std::map<uint32_t, float> before_mouth_;    // metres before it, in the last picture
    void docking_shows(Stage& stage, const FightView& v);
    void harbour_shows(Stage& stage, const FightView& v, const Station& harbour, std::vector<FreeLamp>& wanted);
    std::vector<Handle> posts_, highway_;       // the smaller stations around a large one, and the rings of its highway
    Handle town_;                               // what turns in the harbour
    std::map<uint32_t, LaneThing> craft_;          // whoever is under way there, by the numbers of life/life.h
    void posts_come(Stage& stage, const RockGrid& things, const glm::dvec3& origin);     // traffic_shown.cpp
    void posts_go(Stage& stage);
    void cockpit_show(Stage& stage, const FightView& v, const glm::mat4& ship, std::vector<FreeLamp>& wanted);
    void cockpit_go(Stage& stage);
    std::array<Handle, 4> cockpit_ = {};             // itself, stick, throttle, the hull around it if that is a borrowed one
    const Seat* seat_ = nullptr;                    // whose they are
    void traffic_show(Stage& stage, const FightView& v, std::vector<FreeLamp>& wanted);
    std::vector<Handle> miners_, catchers_, chunks_;        // of the mine: its ships that cut, those that catch, and the pieces between them
    void yard_lives(Stage& stage, const FightView& v, const glm::mat4& yard, std::vector<FreeLamp>& wanted);       // yard_shown.cpp
    void nest_lives(Stage& stage, Sounds& sounds, const FightView& v, const glm::mat4& nest, std::vector<FreeLamp>& wanted);       // nest_shown.cpp
    std::vector<Handle> parked_, walkers_, nest_boats_;      // of the nest: who stands on its decks, and who floats about
    Handle lights_, core_dead_, music_;
    std::string lit_;                   // which of the two sets of lights it is
    glm::mat4 core_was_ = glm::mat4(1); // where the reactor hangs, or has hung
    std::vector<Handle> panels_;        // of the shipyard: what its tugs carry
    std::vector<Handle> boats_;         // shuttles on their way to the station and back; they are only to be looked at
    void station_lives(Stage& stage, const FightView& v, const glm::mat4& station, std::vector<FreeLamp>& wanted);
    void mine_lives(Stage& stage, const FightView& v, const glm::mat4& mine, std::vector<FreeLamp>& wanted);       // mine_shown.cpp
    void teams_work(Stage& stage, const FightView& v, const glm::mat4& mine, std::vector<FreeLamp>& wanted);
    std::vector<Handle> lamps_;
    std::vector<Beam> beams_;
    std::vector<Struck> struck_;
    std::vector<Burst> bursts_;
    std::vector<Late> late_;
    struct Flak { glm::dvec3 at, speed; float in; };
    std::vector<Flak> flak_;                                // splinters of a Buzzard that are about to burst
    void splinters_go(Stage& stage, const Ship& ship, const FightView& v);                  // splinters_shown.cpp
    void flak_shows(Stage& stage, const FightView& v);
    std::vector<Ember> embers_;
    struct Trail {
        struct Point {
            glm::dvec3 at;
            glm::quat facing;
            double when;
            float work;
        };
        std::deque<Point> at;           // the newest first
        float wait = 0;
    };
    std::map<uint32_t, Trail> trails_;
    std::map<uint32_t, float> misfires_;                    // of ships whose engine coughs: how it ran in the last picture
    double trail_time_ = 0;
    std::map<uint32_t, float> smoke_;   // of whoever trails some: seconds until the next puff
    std::map<std::pair<uint32_t, uint32_t>, float> part_smoke_;     // the same for its parts
    std::map<uint32_t, Handle> engines_;
    std::map<uint32_t, float> guns_;    // seconds until the sound of a gun is heard again
    std::map<uint32_t, Handle> hums_;   // of lasers
    Handle boost_;
    uint64_t chance_ = 77;              // for looks alone
};
