# The first fight, up to the first flight: implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans (recommended here, see the end) or superpowers:subagent-driven-development to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Philipp flies a fighter of plain shapes among rocks, against three waves of enemies, and says whether it is fun.

**Architecture:** The rules are a library without Vulkan or a window (`src/game`), stepped at 120 Hz with inputs, telling events. The renderer gets a narrow interface (`Stage`) through which a scene spawns, moves, lights and shifts things. A new scene, `space`, connects the two and takes the controls from the program.

**Tech stack:** C++20, Vulkan 1.4, Slang, GLM, Dear ImGui, CTest; new: miniaudio, by `FetchContent`.

**Spec:** [the first fight](../specs/2026-12-28-first-fight-design.md). This plan covers its order of work 0, 1 and 2. Parts 3 (engine pieces as they are to look) and 4 (models) get plans of their own after Philipp's yes in task 15.

## Global constraints

- All rules of `CLAUDE.md`: one program on the card at a time through `card.py` or `dev.sh`; new layouts of data and left-out passes first with `VKPLAY_GPU=none`; no window opened by Claude; push only what is tested.
- `src/game` includes neither Vulkan nor GLFW nor ImGui nor anything from `src/scenes`; of `src/base` only `log.h` and `platform.h`.
- Places and speeds of the game are `double`, metres from the middle of the system. Step: exactly 1/120 s.
- `src/scenes/space` includes from `src/scenes/model` only `stage.h`.
- Existing pictures stay the same bit for bit (`scripts/same-frames.cmake`; on the laptop `scripts/same-pictures.cmake`).
- Worst second of the fight: 16 ms on the RTX 2000 Ada at 1920x1080, 10 ms on the RTX 3080 at 2560x1440, `render_lines=540`. The sim with 40 ships: 0.5 ms of one core per picture.
- Every engine piece: a switch, a price before and after, a deliberate mistake that a test catches (numbers 1010 to 1019, 1025 to 1049: free on 2026-12-28), a chapter in the book in the same task (new folder `docs/book/10-a-game/`, entered in `toc.md`).
- Comments and book as everywhere here: plain words, no pasted code in the book.

## Review focus

What the spec implies and one would easily forget; each is pinned by a test in the task named.

1. The program pauses for a second (window dragged, Alt-Tab): the fight goes on at most 0.1 s and does not jump (task 11).
2. A key is held while the window loses the focus: it counts as released (task 11).
3. The tuning file is saved half written, or has nonsense in it, while somebody flies: the last good numbers stay, and one line in the log says which line is wrong (task 2).
4. Whoever one aims at, or whoever a missile follows, vanishes in the same step: nothing refers to a ship that is gone (task 4).
5. The ship is destroyed, or "again" is pressed, in the very frame of an origin shift: the picture stays whole (task 12).

## Files

```
src/game/CMakeLists.txt            library vkplay_game, links glm only
src/game/sim/world.{h,cpp}         World, Ship, Rock, Shot, Missile, Wreck, Event; world_step
src/game/sim/flight.{h,cpp}        how a ship answers to its inputs
src/game/sim/weapons.{h,cpp}       laser, gun, missiles, flares, shield, hull
src/game/sim/touch.{h,cpp}         collisions: balls against balls
src/game/sim/tuning.{h,cpp}        all numbers, read from assets/game/tuning.txt
src/game/pilots/pilot.{h,cpp}      somebody who sees the world and makes inputs
src/game/fight.{h,cpp}             rocks from a seed, waves, friends, won or lost, recordings
src/game/tests/                    one test program per file above
tools/check_fight.cpp              hundreds of fights by chance
tools/make_space_shapes.cpp        assets/models/space/shapes.gltf: plain ships, rocks, station, pieces
src/scenes/model/stage.{h,cpp}     the renderer as a game sees it
src/scenes/space/space_scene.{h,cpp}, hud.{h,cpp}, tests
src/base/controls.h                what is held and pressed, as plain data
src/base/space_sky.{h,cpp}         sun, stars and planet as surroundings
src/base/effects.{h,cpp}, shaders/effects.slang
src/base/sound.{h,cpp}
```

---

### Task 0: The laptop is green

Points 1 to 4 of "Back on the Windows laptop" in [the hand-over plan](2026-12-23-handoff.md). On the way:

- [ ] Build all with MSVC, debug and release; repair; push.
- [ ] `suite.py ... cpu`, then `gpu`. Write failures and their causes into the hand-over plan.
- [ ] `tools/measure/limits.py`: starts `show.ps1` on Windows and `show.sh` elsewhere; `LIMITS` by name of the card, then by scene; `--worst` compares the slowest second (mean of the slowest 60 consecutive entries of `each_ms`) as well. Test `limits_reads`: a made-up JSON of 120 frames at 5 ms with 60 at 9 ms in the middle gives a worst second of 9.0.
- [ ] Measure every scene at 1920x1080, `render_lines=540`; enter the laptop's limits (5 % above). A scene above 16.7 ms goes to the top of the list in the hand-over plan; it does not stop this plan.
- [ ] Commit and push.

### Task 1: A ship that flies

**Files:** `src/game/CMakeLists.txt`, `sim/world.*`, `sim/flight.*`, `tests/test_flight.cpp`; `add_subdirectory(src/game)` before `src/scenes` in the root `CMakeLists.txt`.

**Produces:**
```cpp
constexpr double kStep = 1.0 / 120;
struct ShipInput {                      // what a hand on the controls says; never what is to happen
    glm::vec3 turn = {};                // -1..1: nose up, nose left, roll left
    glm::vec3 thrust = {};              // -1..1: right, up, ahead
    glm::vec3 aim = {0, 0, -1};         // where weapons point, seen from the ship; at most kAimCone from the nose
    bool boost = false, assist_off = false, laser = false, gun = false, missile = false, flare = false;
};
constexpr float kAimCone = 12;          // degrees
enum class ShipKind : uint8_t { Fighter, Heavy };
struct Ship {
    uint32_t id = 0;                    // never given out twice
    ShipKind kind; uint8_t side = 0;
    glm::dvec3 place = {}, speed = {};  // m, m/s
    glm::dquat facing = {1, 0, 0, 0};   // looks along -Z, like the camera
    glm::vec3 spin = {};                // rad/s, in its own frame
    float throttle = 0;                 // 0..1: the speed ahead that the assist keeps
    float shield = 1, hull = 1, heat = 0; // shares
};
struct World { uint64_t step = 0, chance = 1; uint32_t next_id = 1; std::vector<Ship> ships; /* grows in tasks 3 and 4 */ };
struct Command { uint32_t ship = 0; ShipInput input; };
void world_step(World& world, const RockGrid& rocks, const Tuning& tuning, std::span<const Command> commands, std::vector<Event>& events);
```
`RockGrid` (touch.h) is an empty struct until task 3; `Event` stands in `world.h` from now on as task 4 shows it, and nothing makes one yet.
`Tuning` holds the spec's table for now, as constants (task 2 reads them from a file). `chance` is a splitmix64 state: the only source of chance.

- [ ] Write `test_flight` with these cases, watch it fail:
  - full thrust, fighter: 180 m/s (within 1 %) after 1.5 s; heavy: 120 after 3 s; with boost 400 and 220.
  - full turn: 90 degrees (heavy 45) in 1 s, within 5 %, counted after the first 0.3 s.
  - assist on, a quarter turn at full speed: the speed points along the nose within 2 degrees after 2 s.
  - `assist_off`, half a turn, no thrust: `speed` unchanged to 1e-9 relative; released: along the nose within 2 s, no slower than 1 s.
  - no input for 10 minutes: place and facing have not moved, `|facing|` = 1 within 1e-12.
  - the same flight around the origin and around (1e12, 0, 0): places relative to the start differ by less than 1 mm after 60 s.
  - inputs outside -1..1 or NaN count as the nearest valid value, NaN as 0.
  - the same commands twice: the same world, byte for byte.
- [ ] Implement `flight_step(Ship&, const ShipInput&, const ShipNumbers&)`: spin approaches `turn * turning` with a time constant of 0.12 s; with assist the wanted speed is `facing * (sideways, up, throttle * speed)`, approached with at most the acceleration that gives the table's times; without it only thrust acts. No highest speed is forced on somebody who drifts: it is only never exceeded by thrust.
- [ ] Tests pass; chapter `01-a-world-that-steps.md` (why fixed steps, inputs instead of wishes, 64 bits); commit.

### Task 2: Numbers in a file

**Files:** `sim/tuning.*`, `assets/game/tuning.txt`, `tests/test_tuning.cpp`

**Produces:** `struct ShipNumbers {...}; struct Tuning { ShipNumbers ships[2]; ... };` `std::string tuning_read(std::string_view text, Tuning& out)` (empty: fine; else the reason with the line, `out` untouched); `bool tuning_follow(TuningFile& file, Tuning& out)`: asks once a second whether the file is newer, true if new numbers were taken.

Lines are `fighter.speed 180`, `#` comments. Each number has limits, in one table as in `model_settings.cpp`.

- [ ] Test: the committed file gives the numbers of the spec; an unknown name, a missing number, `nan`, a value beyond its limits and a file cut in the middle of a line are each refused with the number of the line, and the numbers before stay.
- [ ] Implement, pass, commit.

### Task 3: Rocks, and things that touch

**Files:** `sim/touch.*`, `fight.*` (rocks only), `tests/test_touch.cpp`

**Produces:** `struct Rock { glm::dvec3 place; float size; uint32_t shape; glm::quat turned; };` (size: radius of the ball that stands for it, 1 to 200 m); `std::vector<Rock> rocks_scatter(uint64_t seed, uint32_t count = 5000)`; `struct RockGrid`, built once, answers `void rocks_beside(glm::dvec3 from, glm::dvec3 to, float radius, std::vector<uint32_t>& out) const`; `float ray_to_rock(...)` for lasers.
Scatter as the spec's "The place": 20 x 20 x 4 km, 12 clumps of 3 km with 85 % of all rocks; none closer to another than touching; 300 m around the start and 1.5 km around the station's place stay free.

- [ ] Test: the same seed gives the same rocks on both systems (compare a checksum of places rounded to 1 cm; so use the `chance` generator and no `std::` distribution); the shares and gaps above; a ship at 400 m/s straight at a rock of 2 m does not pass through; it is pushed away, loses hull in proportion to the speed at impact (above 20 m/s), and never ends inside; two ships likewise; the grid finds what a search through all finds, for 10,000 random ways.
- [ ] Implement with swept balls (ship: 3 balls along its length). Pass, commit.

### Task 4: Weapons, shield, hull

**Files:** `sim/weapons.*`, `tests/test_weapons.cpp`

**Produces:** `World` gets `shots`, `missiles`, `flares`, `wrecks`; the rocks stay in `RockGrid`, since they never change;
```cpp
struct Event {
    enum class What : uint8_t { Laser, GunShot, MissileAway, HitShield, HitHull, HitRock, ShieldDown, ShieldBack, Explosion, ShipGone, FlareOut } what;
    uint32_t ship = 0, other = 0;           // whose it is; whom it met (0: nobody)
    glm::dvec3 from = {}, at = {}; glm::vec3 normal = {}; float strength = 0;
};
```
and `glm::dvec3 lead_place(const Ship& from, const Ship& to, double shot_speed)`; `uint32_t aimed_at(const World&, const Ship&)`: the enemy nearest to the aim within its cone.

- [ ] Test: the laser hits at once and what lies behind a rock not at all, takes more from shields than from hulls (factor 1.5 against 0.6, in `tuning.txt`), overheats after 4 s of fire and rests until half its heat is gone; a shot of 900 m/s fired at `lead_place` of a target in steady flight hits at 200, 800 and 1500 m; shots carry the speed of their ship; a missile needs 2 s of aim, hits a target that flies on, misses in at least 8 of 10 cases one that turns hard with boost at the
  right moment (0.5 to 1 s before), and follows a flare; the shield comes back after 4 s without a hit, the hull never; a fighter under a skilled laser lasts 4 to 8 s, the player's under two enemies 15 to 25 s; a ship that is gone leaves 4 to 8 wrecks that keep its speed.
- [ ] Test (review focus 4): shooter, target and missile destroyed in the same step, in every order: no index and no id points to nobody, `ShipGone` is told once for each.
- [ ] Implement, pass, chapter `02-rules-that-tell-what-happened.md`, commit.

### Task 5: Pilots, waves, and hundreds of fights

**Files:** `pilots/pilot.*`, `fight.*`, `tools/check_fight.cpp`, tests `fight_*` in `tools/CMakeLists.txt`

**Produces:**
```cpp
struct Pilot { uint32_t ship; float skill; /* 0..1 */ enum class Aim : uint8_t { Position, Attack, BreakOff, Help, Dodge } aim; uint32_t whom; double until; };
ShipInput pilot_fly(Pilot& pilot, const World& world, const RockGrid& rocks, const Tuning& tuning, uint64_t& chance);
struct Fight { World world; Tuning tuning; RockGrid grid; std::vector<Pilot> pilots; uint32_t player; int wave; enum class State : uint8_t { Runs, Won, Lost } state; };
Fight fight_begin(uint64_t seed, const Tuning& tuning, bool player_is_a_pilot, glm::dvec3 middle = {});
void fight_step(Fight& fight, const ShipInput& player, std::vector<Event>& events);
bool fight_record(std::ostream&, ...); bool fight_replay(std::istream&, ...);    // seed, tuning, then one ShipInput per step
```
Waves of 2, 3 and 4 enemies, the last with one heavy; 2 friends; the next wave 6 s after the last enemy of the one before is gone. It arrives 2.5 to 3.5 km away, within 25 degrees of where the player looks. At most 2 enemies attack the player at a time. Beyond 30 km from the middle for 20 s: lost.

- [ ] Write `check_fight [fights=100] [seed=1] [skill=0.5] [ships=N] [trace=N]`, which prints and fails on: a ship inside a rock, anything not finite, a fight longer than 10 minutes, an enemy that has not shot for 60 s though it lives, more than 2 attackers of the player. It prints the share of fights won, the median length, the seconds until the first shot of each wave and the longest time without any action within 3 km.
- [ ] Tests: `fight_by_chance` (100 fights with 3 seeds: 40 to 60 % won at skill 0.5, median length 3 to 5 minutes, first shot of a wave after at most 20 s, never 30 s without action); `fight_repeats` (record, replay: the same world, byte for byte); `fight_is_cheap` (40 ships, release: a step below 0.25 ms on average, two steps to a picture at 60).
- [ ] Implement; tune `tuning.txt` until they pass; run `fights=2000` once and repair what it finds, each with a test of its own. Chapter `03-pilots.md` with the numbers of the runs. Commit, push.

### Task 6: The program hands over the controls

**Files:** `src/base/controls.h`, `scene.h`, `app.cpp`, `camera.*`, `headless.cpp`; tests in `test_camera.cpp` and `src/scenes/shapes`

**Produces:**
```cpp
struct Controls {                       // of one frame
    std::bitset<128> held, pressed;     // by letter and by the names below; pressed: since the last frame
    enum Key : uint8_t { Space = 32, Shift = 1, Ctrl, Tab, Enter, Up, Down, Left, Right };
    bool buttons[3] = {}; float wheel = 0;
    glm::vec2 pointer = {};             // from the middle, y up; 1 is half the height of the picture
};
struct SceneView { glm::mat4 view; glm::vec3 position; float fov_y = 60; glm::vec3 shifted = {}; bool cut = false; };
// in Scene:
virtual bool drives() const { return false; }
virtual SceneView drive(const Controls&, float dt) { return {}; }   // before draw; dt as SceneFrame::dt
virtual void hud(glm::vec2 size) {}                                 // ImGui lines over the picture, also while F1 hides the panel
```
`shifted`: everything has moved by this much since the last frame, and so has what is remembered: `record_frame` adds it to `app.previous.position` and rebuilds `app.previous.view` for it. While a scene drives, fly camera, walker, `--camera` and `--flight` rest, the pointer is hidden, F1, F11 and Esc go on working.

- [ ] Test on the processor: a view upside down and rolled by 90 degrees through `motion_camera` and `view_rays` gives the same directions as the matrix; `previous` after a shift: the motion vector of a point at rest, shifted along, is the one without a shift, within 1e-4 pixels, at 10 random poses.
- [ ] Implement. Without a window `Controls` is empty.
- [ ] `same-frames` or `same-pictures`: nothing has changed. Commit.

### Task 7: The renderer as a game sees it

**Files:** `src/scenes/model/stage.h`, `stage.cpp`, `model_scene.cpp`, `things_tests.cmake`

**Produces:**
```cpp
struct StageWish {
    std::filesystem::path model;                    // everything that may appear, and what stands there from the start
    std::vector<ThingsScript::Run> runs;            // places, as in things_script.h
    bool only_patterns = false;                     // the objects of the file name the meshes and are not there themselves
    std::vector<std::pair<std::string, float>> settings;
};
class Stage {                                       // owns the renderer; a scene owns it, and hands create, resize, draw, ui, set, destroy on to scene()
public:
    explicit Stage(StageWish wish);
    Scene& scene();
    uint32_t mesh(std::string_view name) const;     // UINT32_MAX: there is none
    Handle spawn(uint32_t run, uint32_t mesh, const glm::mat4& world, bool now = false);
    bool move(uint32_t run, Handle, const glm::mat4& world);
    bool remove(uint32_t run, Handle, bool now = false);
    FreeLamps& lamps();
    void shift(glm::vec3 by);                       // task 8
};
```
`make_model_scene` returns the scene of a `Stage` with an empty wish, so there is one renderer and not two.

- [ ] Test `stage_as_script`: a tiny scene (test only) that does through `Stage` what `tests/things/<one that comes, moves and goes>` says gives the same picture as that script, bit for bit, with `VKPLAY_GPU=none`.
- [ ] Implement: the class stays in `model_scene.cpp`, `Stage` is a friend with a pointer. `things_`, `lamp_script_` and the torch go on beside it.
- [ ] `same-frames`; tests `things_*`, `*_free_*`; commit, push.

### Task 8: The shift of the origin

**Files:** `stage.cpp`, `comings.*`, `moving.*`, `accel.*` only if needed; tests in `test_comings.cpp`, `stage_tests.cmake`

What `Stage::shift(by)` moves, all between two frames: the places of `Comings` (`where_`, `hands_`, the rows of what rests, the entries of the top level), `MovingScene::worlds` and `by_hand` (so that the way since the last frame stays right), `FreeLamps::lamps[].place`. Fixed parts of the model may not exist in a scene that shifts: without `only_patterns` `Stage` refuses with a sentence; so no list of lamps, no rain map and no regions have to move.
The rows go the way all changes of `Comings` go, in one frame; the top level is built anew in it.

- [ ] Processor first (`VKPLAY_GPU=none --validate`), then the card.
- [ ] Tests: `stage_shift_nothing_seen`: 40 frames with a thing that rests, one that moves and one lamp, camera travelling, `upscaler=1`, a shift of (2048, 0, -1024) in frame 20: every picture is that of a run without a shift, at most 1 step of 255 apart; mistakes 1010 (the frame before is not shifted), 1011 (lamps are not), 1012 (what rests is not) are each caught. `shift_far_away` (processor): a `Fight` around (1e12, 0, 0) with places on 1/1024 m gives bit for bit the matrices of the one around 0.
- [ ] Shadow rays beyond 4 km (`leaving_offset`, `kFarthestCopy`): a box on a plate at 40 km from the origin, seen through a narrow field of view: no speckles, and no lit gap wider than 5 cm (mistake 1013: the offset of today, if it has to be changed).
- [ ] Measure with 5,000 resting things and 60 moving ones: a frame with a shift costs at most 1 ms more than its neighbours. If more: spread the rows over the frames before, into the other slot's tables, and only switch in the frame itself.
- [ ] Chapter `04-a-middle-that-travels.md`; commit, push.

### Task 9: Plain shapes

**Files:** `tools/make_space_shapes.cpp`, `assets/models/space/shapes.gltf` (committed), test `space_shapes_are_what_is_written`

One object for each, side by side, used with `only_patterns`; also the station comes by `Comings`, as something that rests. Names: `fighter`, `fighter_enemy`, `heavy_enemy`, `rock_0` to `rock_19`, `station`, `piece_0` to `piece_7`, `missile`. Wedges and boxes, 18 and 35 m long, blue for one's own side, orange for the other; rocks: balls of 1 m radius with bumps from the `chance` generator, 1,280 triangles each; the station: a ring of 1.2 km with a hub, windows that glow; an engine nozzle that glows on each ship. At most 1 MB in all.

- [ ] Write it with `tools/model_file.h` and `mesh_builder.h`; made with GCC, twice, the same bytes; look at each by `preview_model`; commit.

### Task 10: Space around it

**Files:** `src/base/space_sky.*`, `surroundings.*`, `model_settings.cpp`; test `space_sky`, `space_gpu_sky`

**Produces:** `struct SpaceSky { glm::vec3 to_sun, to_planet; float planet_degrees = 60, sun = ..., stars = 1; bool operator==...; }; bool environment_build_space(const SpaceSky&, EnvironmentData& out);` and settings `space` (0/1), `planet_degrees`. A third kind beside day and night in `Surroundings`; it wins over both, a photograph wins over it. First version: black, stars as in `night_sky`, a planet of one colour lit from the sun's side with a thin bright rim. The sun itself is the sun of the scene, not part of the picture.

- [ ] Test: light from the planet's side on a plate that faces it is what a disc of that size and brightness gives, within 2 %; none on one that faces away but that of the stars; the dark side is dark; the sun behind the planet gives no direct light (mistake 1014).
- [ ] Implement, look at pictures, price (it is a picture: expected 0), `same-pictures`; commit.

### Task 11: The scene, flying only

**Files:** `src/scenes/space/*`, `scenes.cpp`, `scripts/show.ps1` and `show.sh` (word `space`), test `space_gpu_square`

`SpaceScene` owns `Stage` and `Fight`. `drive()`: turns `Controls` into a `ShipInput`, steps the fight by whole steps for the time that has passed (at most 0.1 s of it), and mixes the last two states for the picture. Keys as in the spec: pointer turns and aims, W S throttle, A D sideways, Shift boost, Space assist off, wheel rolls, left button laser, right button gun, middle or R missile, C flare, T next target, V camera, Enter again.
The camera behind the ship: 9 m above and 32 m behind, turning after it with 0.15 s; from the nose with V. The origin: a whole-metre place, moved to the ship once that is 2 km away, by `Stage::shift` and `SceneView::shifted`. Options: `--fight <recording>` replays, `--record-fight <file>` writes, `--set bot=1` lets a pilot fly the player's ship.

- [ ] Test `controls` (processor): pointer at rest in the middle: no turn; dead zone of 3 %; the turn grows with the distance and is full at 0.6; aim is clamped to 12 degrees. After 1 s without a frame, 12 steps are made, not 120 (review focus 1). When the window loses the focus, `held` is empty in the next frame (review focus 2).
- [ ] Test `space_gpu_square`: a bot flies a square of 3 km a side around the station, without a window, 600 frames, validation clean; positions of the station in the picture found with the scene's own camera maths, before and after each shift.
- [ ] Look at the film. Commit, push.

### Task 12: Effects

**Files:** `src/base/effects.*`, `shaders/effects.slang`, `stage.h` (`Effects& effects()`), tests `effects_on_cpu`, `space_gpu_effects`

**Produces:**
```cpp
struct EffectBirth {
    enum class Look : uint8_t { Dot, Streak, Beam, Flash, Glow, Smoke, Shield } look;
    glm::vec3 place, speed, towards; glm::vec3 light; float size, grows, life; };
constexpr uint32_t kMostEffects = 4096;
void effect_add(Effects&, const EffectBirth&, double clock);   // when full, the one that ends soonest goes
void effects_shift(Effects&, glm::vec3 by);
```
Nothing about an effect is remembered on the card: where it is and how bright follows from its birth and the clock, worked out on the processor and written anew in every frame (64 bytes each), drawn as quads after the upscaler, hidden by depth as sparks are. So the shift is arithmetic, and later looks change the shader only. What is bright brings a `FreeLamp` for at least three frames, faded out; at most 200 of them, the brightest at the eye.

- [ ] Tests: life, size and place at given times; 5,000 births leave the 4,096 that last longest; hidden behind a rock; a shift in the middle of a life changes nothing in the picture (mistake 1015); destroyed and "again" in the frame of a shift: no effect, lamp or thing of the old fight is left, the picture is whole (review focus 5).
- [ ] Every `Event` gets its first, plain effect in `space_scene.cpp`, in one table. Price with 1,000 on the screen: below 0.3 ms on the laptop.
- [ ] Lamps far away: a flash 1.5 km off beside a rock: is its light on the rock calm (compare with the reference of that frame)? If not, the cells of `free_cells.slang` grow with distance, with a test in `free_lamps_on_cpu`; existing scenes keep their bits.
- [ ] Chapter `05-effects-without-memory.md`; commit, push.

### Task 13: What one reads

**Files:** `src/scenes/space/hud.*`, `ui.*` (a frame of ImGui without the panel), test `space_hud`

As the spec's HUD: aim, mark for leading (`lead_place`), own shield and hull, speed, heat, missiles, target with distance, marks at the edge for everybody within 8 km, wave, "won" or "lost" with the key for "again", the warning beyond 30 km. `struct HudFacts`, filled by the scene; `hud_draw(const HudFacts&, ImDrawList&, glm::vec2 size)` only draws. In sizes of the picture's height, readable at 1080 and 1440 lines.

- [ ] Test on the processor: `edge_mark(view_proj, place, size)`: in front: at its place; to the side and behind: on the edge, on the right side of it, also with the ship rolled by 180 degrees. Picture check of colours at three places.
- [ ] Look at a screenshot in the middle of a bot's fight. Commit.

### Task 14: Sound

**Files:** `src/base/sound.*`, root `CMakeLists.txt`, `tools/make_sounds.cpp`, `assets/sounds/*.wav` (committed, 16 bit mono, together at most 2 MB), `scripts/dev.sh`, tests `sound`, `sounds_are_what_is_written`

**Produces:** `bool sound_open(Sounds&, const std::filesystem::path& folder)` (false: no device, everything below does nothing); `void sound_play(Sounds&, std::string_view name, glm::vec3 place, float loud)`; `Handle sound_loop(...)`, `sound_change(Handle, place, loud, pitch)`, `sound_stop(Handle)`; `void sound_ears(Sounds&, const glm::mat4& view, glm::vec3 speed)`. miniaudio: read the header of the version that is pinned, by commit.

Sounds: laser, gun, missile away, hit on shield, hit on hull, explosion near and far, engine (loop), boost, warning, aim found. Computed by the tool. A window opens the device, runs without one do not, `--set sound=0` neither.

- [ ] Claude cannot hear: each sound is looked at as a spectrogram beside that of a freely licensed recording of the like (length, attack, where the energy lies), and Philipp judges by ear (they asked on 2026-12-28 whether spectrograms could be painted and turned into sound: possible, but the phase has to be guessed and it blurs; calculated sounds first).
- [ ] Test without a device, mixing into memory: silence when nothing plays; a sound on the left is louder on the left; 64 at once do not clip (limiter); one that ends frees its place; a missing file is one line in the log.
- [ ] `dev.sh show`: hands the PipeWire/PulseAudio socket of whoever is logged in to the container if there is one, nothing else.
- [ ] Chapter; commit, push.

### Task 15: Philipp flies

- [ ] `show space` holds the settings of the other scenes; `show_scripts_agree`. `check_fight fights=300` once more. All tests on processor and card, without windows. `tests/fights/one.fight`: a bot's recorded fight; `limits.py space` with it, limits entered; `ships=40` stays above 60 frames a second.
- [ ] A film of a bot's fight, 40 s, to Philipp's phone, so that they know what to expect.
- [ ] Push; say how to start it on the laptop and how to fly, on one screen of the phone. Ask one thing only: **do you want another round?** And if not, what gets in the way.
- [ ] Tune with them in `tuning.txt` while they fly. Write what they said into the design. Only after their yes: plans for the engine pieces as they are to look, and for the models.

## Order, and who does it

Tasks 1 to 5 (rules, no card) and 6 to 10 (engine) touch no common file but the root `CMakeLists.txt`: after task 0 they go side by side, one line of work each, the card belongs to the second. 11 needs 5, 8 and 9; 12 to 14 follow it one by one, 14 may go beside 12. That is the cheapest way that uses the machine: one agent for 1 to 5, the session itself for the rest, one fresh review of the whole before task 15.
