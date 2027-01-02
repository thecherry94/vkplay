# vkplay — plain-Vulkan playground

Goal (Philipp, 2026-12-21): "a highly efficient performant game engine
capable of reliably rendering bleeding edge graphics that rivals the likes
of Cyberpunk 2077, Crimson Desert", rendering capabilities first. We climb
there from a triangle, one step at a time, in plain Vulkan. Mostly built
by Claude; Philipp steers.

On 2026-12-23 Philipp raised it: "We want a super high quality engine that might surpass the
state-of-the-art at some point", "a complete custom rendering and ultimately game engine [...]
capable of producing photorealistic real time graphics". And on research: "we are digging for
gold here", so the best practices of today, nothing obsolete.

**The ceiling** (Philipp, the same evening): "I want it to be optimized and graphically advanced as possible but if you
go beyond human perception it doesn't help us at all. Why do better than what I and all the other humans can perceive?
Wasted effort and resources." So a part of the picture is finished when nobody can tell it from the truth in a film at
normal size and speed. What is left over goes into speed, or into things that people do notice. Order of work:
1. the same picture in less time, 2. faults that somebody has seen, 3. new things to see (glass, water that runs,
particles, large worlds, people). A number that nobody sees is no reason to build.

## Where we are (2026-12-23)

Steps 0 to 3 are done (tags `step-0-foundation`, `step-1-interactive-core`,
`step-2-real-scenes`, `step-3-first-rays`). On top of them: the reference path
tracer (step 4), path-traced light in real time with lamps, mirrors, fog, bloom
and a night sky (most of step 5), and things that move (the beginning of step 6).
**What it is for** (Philipp, 2026-12-28): a space game like Elite Dangerous, but intense and full of action; the engine stays the main thing, the game is its test. Under way: `docs/superpowers/plans/2026-12-28-first-fight.md`, on the branch `fight`, with its progress beside it.
**Changing the computer:** `python tools/run/switch.py leave "where it stopped"` here, `... arrive <branch>` there.
**Read `docs/superpowers/plans/2026-12-23-handoff.md` first**: it says what is
tested, what is open and in which order to go on.

To see it: `scripts/show.ps1` (our night lane in the rain, somebody walks through; `dry`
without rain, `dusk` with a sun that sets behind clouds, `flight` with a camera that walks by itself), `scripts/show.ps1 court`
(the dyer's court by day, with a fire and falling leaves; `court-dusk`: the fire is its light),
`scripts/show.ps1 town` (a flight through the quarter around the lane: 219 houses, a square, a long street; `town-day`: by day, a walk along that street),
`scripts/show.ps1 land` (a walk through a meadow in the wind, with woods, hills and a hamlet; made at the first start, which takes half a minute more),
`scripts/show.ps1 world` (three quarters of the town in that land: out of a street into the meadow; made at the first start, about two minutes; 3.1 GiB on the card).

**GPU safety (after two driver resets on 2026-12-22, both very likely
ours):** one program on the GPU at a time, also across agents (`ctest -j1`
for anything that renders); check the Windows log afterwards; never test a
mistake that makes the GPU read wrong addresses, stale structures or
damaged models: check those on the CPU. Bound every loop and the work per
dispatch in shaders.
Every start with DLSS leaves up to ten `nvngx_update.exe` behind, which may hang for
an hour with 27 MB each: before a long series of such runs, and during it, check that
memory is free (on 2026-12-23 they filled it, and a test lost the device).
`python tools/run/card.py --limit 90 -- <program> ...` does all of that for one run: it waits its turn, looks
at the memory, and reads the driver's log afterwards; exit code 99 means stop and look. Whole test suites:
`python tools/run/suite.py build/release cpu -j6`, then `... gpu` (`list` only counts them; without windows: `-E selftest`). Never build in a checkout while a suite runs there: on 2026-12-25 31 tests failed for no other reason.

First session on a computer: copy the notes in `docs/superpowers/memory/` into your own memory; they say how
Philipp likes to work.

## Decisions by Philipp (2026-12-22)

- **DLSS** "as soon as possible and when it makes sense". Before or
  alongside our own denoiser, not after it. It stays optional: other GPUs
  and builds without the SDK must work.
- **NVIDIA's denoiser is the standard** (2026-12-23, after a blind test: "Yes, use NVIDIA's"). `upscaler=3`, Ray Reconstruction, is what the
  picture is tuned for and judged with. Our own denoiser and TAA stay as the fallback, must go on working, and rest otherwise: no work on
  their calm or sharpness until Philipp takes them up again (then as a small network of our own, see the plan).
- **Performance: "60 FPS is the minimum we aim for. More is better."**
  This replaces the older target of 30 path-traced, measured at 1920x1080
  output on the RTX 2000 Ada with upscaling allowed.
  It counts for the NVIDIA GPU only; the Intel GPU must be correct, not fast.
- **Maximum performance in everything**, with code and book still "clear,
  crisp, and readable for human learning". Ideally this becomes "the
  starting point for our own optimized gaming engine for photorealistic
  bleeding edge graphics". How we do it: every optimisation is measured
  before and after on the NVIDIA GPU, keeps the picture (or states the
  difference), stays switchable while it is judged, and is explained in
  the book with its gain. No gain, no code. The slow and simple path
  tracer stays as the reference; fast versions are checked against it.
- **`quality=3` is the standard to look at** (2026-12-24): in a blind test of the walk through the lane at `quality` 1, 2, 3 and 4 Philipp said "All look fine". `show` uses 3, a quarter of the pixels. 4, a ninth, is
  too few: in a second blind test, close up, Philipp said of six clips that one "is a little more blurry", and it was the face at 4. On the vat it was not noticed, and it flickers no more than the others. It stays the way
  out for a card that is too slow. Measurements of a change go on at 1 **and** 3, as `passes.py` does.
- **540 lines are rendered, whatever the screen** (2026-12-27): `--set render_lines=540`, in `show`. At 1920x1080 that is `quality=3`, bit for bit; at 2560x1440 it is 960x540 (0.375 of the height) instead of 1280x720. In a blind test on the phone, films at
  2560x1440 of a face at 1.3 m, the lane at night and the land, from 1280x720, 960x540 and 853x480 above each other in an order of their own, Philipp "couldn't notice any real difference" but for a glint in an eye, which all three had. On a 4K screen it becomes 1280x720, the smallest of NVIDIA's modes.
  **Not in the game in space** (2026-12-30: "like if I was someone who needed glasses but forgot them", "render the game at a higher resolution before upscaling [...] Or adaptive"): a window there draws as many lines as fit into 15 ms (`sharpness.*`; key L, `--set sharpness=0..4`; book, "As sharp as there is time for"), without a window still 540. Judge small far things on his monitor, never on a phone.
- Licensing is no concern for now, it is a side project. (Still do not
  commit other people's models, SDKs or binaries: CMake fetches them.)
- Work with many parallel agents, at full speed; only one program on the
  GPU at a time.
- Look for knowledge on the web freely (articles, papers, GitHub). What
  would be extremely valuable but cannot be reached goes on the list in
  `docs/superpowers/research/wanted.md`; Philipp tries to get it and puts it
  into the git-ignored `docs-private/`.
- Research for step 5: `docs/superpowers/research/2026-12-22-step-5-draft.md`
  (written before these decisions; it assumes 30 fps and no DLSS).

## Two systems

Philipp develops on the Windows laptop and on his PC at home, which runs Nobara
(Fedora-based). His decision of 2026-12-23: "make this a containerized docker project
for a Fedora based OS", because he "will probably switch between" the two. So:

- **Windows** stays native (MSVC, `scripts/build.ps1`), with the real GPU, window and DLSS.
- **Linux** builds and runs in a Fedora container (GCC, `docker/Dockerfile`), started by
  `scripts/dev.sh`, with docker or podman. The source is mounted, never copied in.
  `docs/linux.md` is the manual for Philipp: installation, commands, what is untried.
- On the laptop the container only checks Linux, without a GPU (lavapipe draws on the CPU):
  under WSL2 there is no Vulkan driver of NVIDIA's.

```bash
scripts/dev.sh check                 # what this computer has and what is missing, in words
scripts/dev.sh build [debug]         # the image (once) and the program: build/linux-release, -debug
scripts/dev.sh test [debug] [-R x]   # all tests by tools/run/suite.py, or those named by ctest's words
scripts/dev.sh run [debug] --validate --screenshot out/shot.png    # wherever this file says vkplay.exe
scripts/dev.sh gpu cmake -P scripts/measure-rays.cmake             # any other command that draws
scripts/dev.sh show [court ...]      # the lane in a window (Philipp's, never start it yourself)
scripts/dev.sh shell [command]       # everything that needs no card: ctest -R _on_cpu, book, gdb
```

**On Linux** Claude Code runs on the computer itself, not in the container; the programs run
only in the container. Paths are relative to the project (`/vkplay` in there), pictures go to
the git-ignored `out/`. The rules of "GPU safety" hold by themselves in `dev.sh`: it hands the
card to one program at a time, first come, first served, reads the kernel's log every five seconds and ends the run at the first
fault (`NVRM: Xid`). After such a message stop and find the cause; until then (file `build/driver-fault`), and after a build that failed or is not finished (`build/<preset>/unfinished`: new shaders
beside an old program made the card read wrong addresses on 2026-12-24), it draws nothing from that folder (on Windows `show.ps1` and `card.py` do the same after a failed `build.ps1`). Remove `driver-fault` only when the cause is known; the other goes by itself when a build succeeds. Never start a container with
the card by hand, nor `show.sh` outside of one. It also empties NVIDIA's store of compiled shaders (`build/linux-home/GLCache`) above 900 MB: a full one makes every start 3 to 8 s slower and says nothing. `card.py` and `suite.py` work inside: `scripts/dev.sh gpu python3 tools/run/...`.

**On Windows** `dev.sh` runs in Git Bash, draws on the CPU and builds into the docker volume
`vkplay-build`: `VKPLAY_OPTIONS="--cpus 6 --memory 12g" scripts/dev.sh test debug -R _on_cpu`.

What keeps both alive:

- Operating-system calls and `#ifdef _WIN32` only in `src/base/platform.*`; compiler flags
  and platform defines only in CMake. Standard C++20, no MSVC extensions: include what you
  use (GCC's headers bring less along), no narrowing in braces (`unsigned long` has 64 bits).
- File names and `#include`s match in upper and lower case; paths through
  `std::filesystem`, never with hard-coded backslashes.
- New dependencies must exist for Linux and be fetched by CMake at a
  pinned version, not taken from the machine.
- A new Vulkan SDK on Windows means new numbers in `cmake/LinuxInputs.cmake` (headers,
  slangc) and `docker/Dockerfile` (validation layers). With the same slangc both systems
  get the same shaders, byte for byte.
- New tests must not need a visible window unless that is what they test.
- `show.ps1` and `show.sh` hold the same settings (test `show_scripts_agree`).
- The order in which `f(g(), g())` calls its arguments, and the numbers
  `std::uniform_real_distribution` makes, differ between compilers: committed files come
  from one of them.

## The loop

Build, render to a PNG, look at the PNG. Never ask Philipp "does it look
right?" — check it yourself.

```powershell
scripts/build.ps1                 # debug build (works from any PowerShell)
scripts/build.ps1 -Test           # build + all tests
scripts/build.ps1 -Preset release -Test
build/debug/vkplay.exe --validate --screenshot C:/path/shot.png   # then Read the PNG
build/debug/vkplay.exe --camera 0,1.5,-5,180,-12 --screenshot C:/path/back.png
build/debug/vkplay.exe --selftest # visible window: resize, minimise, restore, close
build/debug/vkplay.exe            # interactive window, Esc closes
build/debug/vkplay.exe --help     # all options and the list of scenes
```

From Git Bash: `powershell -NoProfile -ExecutionPolicy Bypass -File scripts/build.ps1 -Test`.

- `--screenshot` needs no window and no desktop: it renders `--frames`
  frames (default 3) at `--size` (default 1280x720) with a fixed 1/60 s
  time step, and exits.
- `--model <file>` shows a glTF file (implies `--scene model`). Test
  models: `cmake -P scripts/fetch-models.cmake` downloads them into the
  git-ignored `assets/downloaded`. Never commit them or pictures of
  Damaged Helmet and Sponza (licences).
- `--set renderer=1` switches the `model` scene to the reference path
  tracer (`samples`, `bounces`, `seed`); `--environment <file.hdr>` lights
  it with a photograph. Mistakes 20-26 belong to it. About 24 ms per
  sample for Sponza at 1080p on the RTX 2000 Ada.
- `--set name=value` changes a scene setting (repeatable). `--help` lists all of them with limits and what they are at first; a new one is a line in the table of
  `src/scenes/model/model_settings.cpp`, and a slider (`model_panel.cpp`) takes its limits from there. For `model`
  exposure, tonemapper, view (debug views 0-8: 7 sun visibility, 8 rays against raster), culling, sun_*, shadow_rays,
  sky, break (deliberate mistakes 1-10 in `lighting.slang`, 20-26 in
  `pathtrace.slang`, which tests must catch).
- `--set renderer=1` traces paths: samples (default 64 in a screenshot, one
  per frame), bounces, seed, samples_per_frame, clamp, furnace. Limits on the
  work per frame and dispatch: `path_bands` in `pathtracer.cpp`, nowhere else.
- `--set fast=1` traces the same paths faster (`base/fast_paths.h`,
  `pathfast.slang`); 0 is the reference. Parts, each 0/1: `fast_bands`,
  `fast_triangles`, `fast_cones` (slightly biased), `fast_micromaps`,
  `fast_groups` (32 threads instead of 64); and
  `fast_roulette`, which `fast` leaves out (its noise costs more than it
  saves). `fast` also leaves out what does not pay on the card (`fast_worth_it`; the log says
  so): micromaps on NVIDIA before Ada, small groups on all others until somebody measures them there.
  A window starts fast; screenshots, benchmarks and tests are the
  reference unless they ask. 1 sample at 1280x720, laptop, 2026-12-22:
  Sponza 9.0 -> 5.7 ms, dyer's court 11.8 -> 7.2 ms (before lamps were chosen); RTX 3080, 2026-12-23:
  4.9 -> 3.1 and 11.3 -> 7.4 ms. `cmake -P scripts/measure-rays.cmake` measures
  each part on and off in a minute; what was tried and lost is in the book ("Faster paths"). Mistake 240.
- **The rest of the frame** (book, "The rest of the frame"): `fog_trace`, `steam_trace` and `rain_trace` run beside the paths, sent off after them, and one `compute_barrier` follows for all. Frame data comes from uniform
  buffers (`pass_frame_push`). `fast_groups` covers the fog too (mistake 340), `refits` the top level too. Only mirrors send a ray for the guides (`mirror_guides_on_cpu`).
  `python tools/measure/passes.py before=<folder> now=<folder> --view walk court`: time per pass, builds taking turns. Where no barrier stands between passes, a pass's time is what it adds.
  Compute work that sends rays *before* the paths makes these 0.2 ms slower, whatever it writes, unless a wait at the front of the card follows (`front-wait` in `gbuffer.cpp`): so judge a change by the whole frame, never by its own pass.
  So work beside the paths and the fog's rays is nearly free: measure what a pass adds before making it smaller. A second queue was measured and not built: 7 % at best, and each picture 3 to 4 ms later. Ask again on a newer card
  (`docs/superpowers/research/two-queues-probe.patch`).
- `--shader-stats` logs what the driver tells about each compute shader: registers, memory put aside, size.
- `--set name=value@frame` changes it from that frame on, as if somebody used the
  panel (`src/scenes/model/change_tests.cmake`). Without `@`, `--set` is applied before `create()`. `compress_textures`
  (1/0) decides how the model scene is made.
- Without a GPU: `ctest -R "_on_cpu$|^path_cpu_|^path_plan$" -E "_as_on_cpu$"`.
  Each `path_cpu_*` uses all cores it gets: give the container three cores for each of ctest's `-j`, or `path_cpu_lamps_*` run out of time.
  Leave the `-E` out and ctest also starts the GPU renders those tests compare
  with; list with `-N` before running "CPU" tests beside GPU work. `path_on_cpu`
  runs the path tracer's own shader, translated to C++ by slangc.
- `--set renderer=2`: path-traced light in real time, one path per pixel from
  the G-buffer, our denoiser, then any upscaler; with `upscaler=3` Ray
  Reconstruction gets the noisy light and ours rests. `rt_bounces` (surfaces per
  path, 3), `rt_sky_ray` (1), `rt_later_sky` (0), `rt_clamp` (0 = no limit),
  `rt_sum=1` (mean of `samples` frames without a filter, for tests);
  `denoise`, `denoise_steps` (sum of `DenoiseStage`), `denoise_frames`,
  `denoise_passes`, `denoise_difference`, `denoise_old_light`. The faster paths are on unless
  `rt_sum=1` or `fast=0`. Views 9-11 the raw light (diffuse, specular, sun),
  12-14 filtered, 15 frames in the mean, 16 noise left, 17 mirrored distance.
  Mistakes 60-63, 142 (paths), 64-71 (denoiser).
- `lights` (1): every surface aims at a lamp on purpose (`light_list.h`), weighed against finding
  it by chance; `rt_light_candidates` (4) points are looked at first at the visible surface,
  `rt_later_candidates` (1) at later ones; `light_candidates` for `renderer=1`. `light_regions`
  (on with `renderer=2`): close lamps first, from a table per region. Lamps may sway around their
  place (in our scenes within 30 cm, same size); one that travels keeps its right light but gets
  noisier, since the regions are made once. Mistakes 80-83, 109, 140, 141.
- **Hearing and seeing** (Claude has no ears): `python3 -B tools/sound/look.py <any audio or video file>` draws a sound (wave, loudness, spectrogram, tones, its beginning) and writes facts in the units of `make_sounds.cpp`; `compare.py model ours`; `mix.py recipe out.wav`. `python3 -B tools/video/look.py <video or folder of frames>` does it for motion: read `facts.txt` first, then `motion.png` (speed, acceleration, jerk, flicker, sound below), `strips.png` (lines of the picture over time), `sheet.png`; `--at S` for one second closely; `compare.py before after`. Use it before showing anything that moves. What Philipp likes to hear lies in `docs-private/library/incoming/`; only CC0 may be shipped.
- **The game in space** (book, part "A game"): `scripts/show.ps1 space`, `scripts/dev.sh show space --fullscreen`: under way in a star system (`assets/game/system.txt`, `src/game/journey.*`, `sim/system.*`, `sim/drive.*`; J the fast drive, G the next goal; `approach=1` flies by itself to the next place). `arena=1`: three waves of enemies beside the station, what `limits.py` and most tests use. Plan: `docs/superpowers/plans/2026-12-28-solar-system.md`. Planets and moons are drawn by the sky's shader from a list that is said anew in every frame (`Stage::bodies`, `space_bodies.*`, `space_eyes.slang`), their light follows on another thread (`space_live.*`). Mistake 1020. Rules: `src/game` (no Vulkan, steps of 1/120 s, 64 bits; numbers in `assets/game/tuning.txt`, read again while one flies; `check_fight fights=300` after any change). Picture: `src/scenes/space`, which steers the renderer through `src/scenes/model/stage.h` (things, lamps,
  effects, `shift` when the middle of the world moves). `--set bot=1` flies by itself, `seed`, `first_person`, `bursts=2` (explosions to look at), `visit=1..4` (4: before three raiders without pilots, to look at; else it begins at the station, which `tools/space/station.py` builds and `src/game/sim/station.cpp` knows as a field of distances: after a change to one, change the other and run `check_station`; the files of the game: `assets/models/space/things.txt`; ships come from `tools/space`: `fighter.py` ours, `skua.py` and `marabou.py` the raiders', who share `raider.py` and `paint_raiders.py`; checked by `check_ship.py`; after a change to one `python3 tools/space/wrecks.py assets/models/space` tears its wreckage anew and `python3 tools/space/hulls.py assets` measures the shape that shots, shields and rocks meet (`assets/game/hulls`, `src/game/sim/hull.*`; `hulls_load`, without which ships are three balls); no thin glass on ships yet), `loud`, `again=1@N`. `space=1` in the scene `model`: black sky with a planet (`space_sky.*`). `effects.*`: shots, flashes, smoke, patches of a shield where it is hit (`shield_spot.*`; never the whole shield, Philipp's wish), stars, remembered nowhere. `sound.*`: miniaudio opens the device, we mix; sounds are computed by `make_sounds`.
  Corvettes (book, "A ship with others on it"): `capital(kind)`; turrets are ships that ride on them (`Ship::rides`, `assets/game/hulls/mounts.txt`), `pilots/captain.*` steers, `fight_capital` puts one into a fight; `--set capital=1` fights, `2` stands there, `3` breaks up. Models: `tools/space/corvettes.py` (Blender, 4 s, nothing baked; `preview=<mesh>` for looking) with the kit for large things `capital.py` (`Hull`, `Field`: a drawn plate, windows, railings), `tiled.py`, pictures by `paint_hull.py`; afterwards `hulls.py assets only=caracara|goshawk|mounted|frigate`. What the look has to become is in `docs/superpowers/plans/2026-12-30-corvettes-workshop-harbour-look.md`: **few large drawn plates, never a patchwork; space almost black; light from many small lamps.**
  A scene that takes the controls: `Scene::drives`, `drive`, `hud`. Mistakes 1010-1012, 1014, 1015. Tests: `game_*`, `fight_*`, `stage_gpu_*`, `space_*`, `sound`, `effects_on_cpu`, `gpu_drive`.
  Places: `assets/game/system.txt` (`file=`, `looks=`); what is solid of them is `assets/game/places/<file>.hull`. After a change to the mine: `tools/space/mine.py assets/models/space`, `tools/space/hulls.py assets`, then the tests `mine_*` and `space_*`; both stations are built from `tools/space/girders.py`. `visit=5..7` looks at the mine, `begin_at=1` begins there; what moves there is in `mine_shown.*`. The shipyard is the same with `shipyard.py`, `hulls.py assets only=shipyard`, `yard_shown.*`, `visit=8..11`, `begin_at=2`; what stands at a place is said by `file=` (`Station::file`). The raiders' nest: `nest.py` (rock and caves by `stone.py`), `game/nest.*`, `nest_shown.*`, `visit=12..21`, `begin_at=3`, `raiders=1` in `system.txt`; `ambush=0` lets them sleep; `approach=5` with `begin_at=3` flies through its caves; `reactor=0`, `dish=0` burst those. Where everything is stands in `assets/game/places/nest.den` (`sim/den.h`), written by `nest.py`; what of it a visit uses is thrown anew (`nest_thrown`; Philipp: "I don't want players to be like [...] again this mission that is always the same"). A fighter's missiles are better than those of raiders (`missile.fighter_*`, `Missile::fighters`: 7 of 10 hit, theirs one of 10). Turrets, reactor and dish are ships that cannot fly (`flies(kind)`): whoever counts enemies uses `fight_enemies`. `sim/ways.*`: ways through caves, from the measured distances alone, so any new rock has them. Places are loaded while one flies there: `space/place_loader.*` (two berths, `places_wanted`), `things.txt` with `without=<object>` for what comes later out of the same file, `Meshes::load(file, object, berth)`, `Meshes::finish` where a run waits on purpose; pictures that the scene has are shared by their name in the cache (`PictureSettings::known`). `impatient=1` measures it without a window. What lasts in the universe and what does not: `docs/superpowers/specs/2026-12-29-living-universe-design.md`. Tests `space_places`, `stage_gpu_arriving`, `arrival_objects`. What raiders say: `chatter.*` (words, when), `base/voice.*` (gibberish, made at that moment). After a change to the nest: `nest.py`, then `hulls.py assets only=nest only=turret only=reactor only=dish`, one after the other, then the tests `game_ways`, `game_nest`, `space_*`. Tests `game_nest`, `game_ways`, `game_chatter`. Build new places in another checkout than the one from which Philipp starts the game. Raiders on the way: `ambush.*`, `sim/pull.*`, `ambush_shown.cpp`; `ambush=1` sends them on every trip (one in three otherwise), `approach=1` struggles, `approach=2` does nothing; signals beside the way: `signs.*`, `signs=1..3`, `approach=3` flies to one; places behind `Journey::fixed` are there for a while, and `gone` when done with; test `game_ambush`. Life around Kestrel (`src/game/life`, book, "Everybody is on his way"): posts that turn wares into others (`posts.cpp` says how much of what), 200 craft with true orders as a list of events (`life.*`), those within 3.2 km are real ships on rails (`traffic.*`, `on_rails(kind)`, side `kNobodys`), a highway past all stations (`highway.*`), raids on freighters (`raid.*`, `--set raid=5`: in five seconds), radio that only says what is so (`talk.*`). Kestrel's harbour (book, "A hall with air in it"): a drum, `tools/space/harbour.py` (called by `outposts.py`; `harbour_town` turns, `harbour_solid` is only measured), pads on its wall (`Dock::lift`, `up`), `kind=harbour` in `system.txt`, its docks are the port's; its measures stand once more in `docking.cpp` (pad, way in) and `traffic_shown.cpp` (mouth, lamps). Whom H reaches is always marked (`station_before`, `HudFacts::Station`); T chooses ships and stations. A pilot is kept in `saves/pilot.txt` beside `assets` (`src/game/save.*`, a text; only in a window; `save=0` leaves it alone, `save=2` uses `saves/test.txt` in any run; test `game_save`): whatever he owns or has promised from now on belongs into `Saved`, or it is gone the next evening. Money, hold, prices, jobs: `purse.*`; the screen of a station: `desk.*` says rows and buttons, `hud_desk` draws them (`desk_at`: what lies under the pointer; a click chooses, passing over does not), `page=0..4` with `dock=2` looks at one, `page=11` also presses Enter there; test `game_trade`. **How it looks** (book, "Cockpit glass"; Philipp, 2027-01-01, about three drafts, Ice, Ember and Signal: "All three are good. Build all of them and make it easily switchable"): key M, `--set style=0..2`, kept in `saves/settings.txt` (`base/kept_settings.*`). `space/look.*` is the table: colours and letters by their meaning, one column a look; `space/pen.*` and `pen_kit.cpp` the kit (rows, heads, the one button, keys, emblems, meters, dials, rings, marks in the open), which draws each look its own way. **A screen never names a colour or a face of its own**, and a place where the looks differ asks `look().kind`. Measures are pixels at 1440 lines (`px`). `hud.cpp` says what is drawn when in flight, `hud_marks.*` the marks in the world, `hud_parts.*` the instruments for both views, `hud_cockpit.cpp` how they lie in each seat, `hud_station.cpp` the pages of a station (facts: `desk_facts.cpp`, `life/market.*` who wants a ware), `hud_workshop.cpp` the hall, `hud_screens.cpp` cards, radio, talk. Glow and the picture out of focus: `base/ui_light.*` (mistakes 1030 to 1038; `--scene shapes --set display=1 --set glow=0.5 --set backdrop=1`). Ships live as lines of light, out of their own meshes: `space/holo_shown.*` (`HoloSource`, `HudFacts::holo`; `--set holo=1..4` to look at them; mistakes 1026 to 1028); weapons, wares, stations and ships for sale lie in one sheet, `assets/ui/holo.png`: after adding one, or changing its shape, `tools/space/holo_pictures.py` (Blender, 90 s), or the test `space_holo` fails. The drafts and what Elite does: `docs/superpowers/research/ui-2027-01-01`. **Look at a screen without a card, in a second:** `hud_preview <screen> <look> <out.png>` (`hud_samples*.cpp` say what it shows); tests `hud_station`, `hud_workshop`, `hud_flight` read every word in all looks and sizes: none over another, none too small, each click finds what it is on. Descriptions are made from what is so (`life/about.*`), serious, no jokes; they are never saved. The typefaces are fetched (`cmake/Fonts.cmake`). A new thing to do at a station is a page, or a row. Docking: `docking.*`, by hailing a station; `dock=1` asks for a berth, `dock=2` is taken in; `visit=33` power station, 34 farm, 35 to 38 the harbour. A dock's eighth number: how far straight on; then how far it rises first, and which way that is. All stations wear the two pictures of `tools/space/panels.py`. (4096 texels, 30 s; wear and stains have the shapes of scans, never of noise; no outlines in the paint; crates and turf are smaller pictures of their own, `pictured` in `girders.py`; letters: `STROKES`, `text_on`; whatever is added to a station later goes into `with own_dice():`, or everything after it moves. One body has at most 40 materials, and the harbour has 40.) **A window decides things that no run without one sees** (textures by distance above 300 MiB, impatience): before anything is installed `space_window_arrives_on_cpu` has to pass. All bodies around one place share a berth of `place_room`: one vertex too many and none arrives (`outposts.py` checks it). **How bright**: Philipp, 2026-12-30: "far too bright, especially inside"; mean brightness on the screen 0.15 to 0.25, a good part of it below 0.1, as in Elite; measure it, do not judge it by eye. The mean is not enough: whatever shines needs a lamp beside it (`hall-light` in `traffic_shown.cpp`; at most 10 m in radius, `kMostLamps`), pools with dark between them, and a film of the way in, whose mean may not jump. Shadow sides outside: `SpaceBodies::scattered` (`--set scattered=0.13`, less far from stations). Lamps that are only seen take `band` and `glow ...` of `girders.py`, not `light ...`. Nobody leaves straight up. What everybody thinks of the player, hailing, scans, smugglers and the Watch's hunters: `standing.*`, `contact.*` (book, "They know who you are"; keys H, X, 1 to 4; `contact=1` hails, `contact=2` scans whoever is near, `standing=-80@10` brings the Watch; test `game_contact`). Smaller stations: `post` in `system.txt`, models and docks by `outposts.py` (also the craft), a third berth for them (`place_around`). After a change: `outposts.py assets/models/space`, then `hulls.py assets only=<each of them>`, then `game_life`, `space_*`. `visit=22..27` the stations, 28 in the highway, 29 all of it, 30 a gate, 31 a patrol. A ship at a gate is somewhere else (`Flown::in_lane`: still to be seen): ask before you count it; the second half of a gate's docks is where one comes out. Groups in formation: `Life::beats`, `beats_around` in `posts.cpp`; those of the Watch are led by a frigate where everybody passes, and flash blue. Whoever falls out of a lane gets a ring to fly back into (`Journey::node`, `lane_from_node`; dark while raiders are there). A corvette of his own (book, "A corvette of one's own"): `ShipKind::Petrel`, `Purse::corvette/flies/owes`, bought in the hall (`Bay::Ships`), `docking_boards` and `fight_boards` exchange the ships (the number stays), turrets get `GunnerOrders`; it lies at `post Quay` (`kind=quay`, `tools/space/quay.py` in `outposts.gltf`, place `kQuayAt`), at small stations it is moored 500 m before the dock and 350 above; whoever empties `world.ships` keeps those that ride on the player; `--set petrel=1`, `shop=82`; tests `game_petrel`, `space_gpu_petrel|quay|ships`. **Every screen is for people** (Philipp, 2026-12-30: "make sure it is for humans and for readability and clarity"): one purpose per screen, different kinds of things in different places, plain words, letters of 0.024 of the height or more, about six choices, one amber button at the lower right, Esc back one step in the upper left corner (`Scene::goes_back`). A station asks first (`Desk::home`, `kCards`), the hall below the pad as well (`ShopRoom`; `shop=107` its cards, 101 to 106 the triggers); in a room a list at the left that stays, at the right all about the chosen one with percentages against his own; `kShopSlots`: where each part is on the ship, for the marks. What Elite and Freelancer did: `docs/superpowers/research/ui-2026-12-30`. The look that is to come: `docs/superpowers/plans/2026-12-30-a-cleaner-look.md`. The workshop (book, "The hall below the pad"; Philipp's wish: a place of its own as in Elite, never a page of a shop): `src/game/life/workshop.*` (rules, words, bars; a hatch gets something else only while it is closed), `space/hud_workshop.cpp`, `workshop_shown.cpp` (camera for each place, lamps), hall `tools/space/workshop.py`, weapons and the pods below the wings `tools/space/arms.py` (each within the box of the part it replaces; afterwards `test_space`); only at Kestrel; `dock=2 visit=38 shop=0..119` (tens: the place, ones: the row from 1; 100: up again; 110 to 113: ready-made fittings), ready after about 1330 frames; tests `game_workshop`, `space_gpu_workshop`, `space_workshop_selftest` (keys and clicks in a window). After a change to the letters in `girders.py` every file that has some is made anew: mine, nest, shipyard, outposts, workshop, then their hulls. **Fitting** (book, "Room for two wishes"): `life/fitting.*`: an `Outfit` is all that one can choose about a fighter; what it takes of `<ship>.reactor` and `<ship>.carries` and what it does (`Ship::fitted`: turning, recharging, coils) follows from it and from `fit.*` in `tuning.txt`, so **nothing of it is saved**. As built every ship flies as without these rules, to the bit, and the corvette, friends and raiders always do. Above a limit, as an old pilot may be, everything stays his, flies worse, and nothing may be added that takes more. Whatever can be bought has to be able to go out again (`steps_cost`, seven tenths). `--set fitted=00201`: a digit, 0 to 2, for each of hold, racks, coils, tank, nozzles. The screen says limits by `WorkshopSeen::limits`, drawn by `Pen::limit`. A number that one reads there is a whole number, so that it adds up. After a change to any number of it: `game_fitting`, then `check_fight outfits=100 skill=0.8 [flies=0..4]` (a table: each ship as built, with each ready-made fitting, all weapons, the lightest; the same as the tests `fight_fittings_*`). **Guns, raiders, practice** (book, "A purse for raiders"; design: `docs/superpowers/specs/2026-12-30-ships-and-fights-design.md`, of which part 1 is done; Philipp flies each part before the next begins): a ship has up to 6 guns (`Arms::guns`: weapon, size, `fixed` or gimballed, which buttons fire it in each of three sets; key U, `--set set=1..3`, `fixed=1` together with `arms=`), their places in `assets/game/hulls/guns.txt`; all draw on one store (`Ship::store`); a flare blinds gimballed ones (`Ship::dazzled`), fixed ones are drawn a little to where their own shots would meet somebody (`fixed_snap`, `fixed.snaps_*`; brackets turn green). One begins in the Sparrow, half as strong as the `Fighter`, which only friends and the arena fly now. `raiders.*`: who comes, by `danger=` of a place in `system.txt`; attacks on the player are paid from `Fight::purse` (`raider_costs`), so more of them are not more deadly. **How ships are painted** (Philipp, 2026-12-30: "much cleaner and realistic looking"): few large areas of colour, lacquer (roughness 0.2 to 0.3), wear only at edges, detail only in hatches, never noise in the height of a plate. The Sparrow's paint: `paint_sparrow.py`, 20 s, from a bake that `VKPLAY_KEEP=<file>` keeps while `fighter.py` runs (four paints, `paint=0..3`); after a change to the fighter's shape: bake, copy, `paint_sparrow.py`, `wrecks.py`, `hulls.py only=fighter`, `cockpit.py`, `kin.py`. Skua, Marabou and their kin still have the old, dirty paint. The Bulwark (book, "Armour that ends"; `bulwark.py`, two and a half minutes, up to 4 GB; afterwards `hulls.py assets only=bulwark`, `wrecks.py`, `test_space`): a shell of armour that ends behind the shoulders, its engines bare. Gnat and what the Sparrow borrows: `tools/space/kin.py assets/models/space` (7 s; uses the files of fighter, skua and marabou, so run it after a change to one of those), then `hulls.py assets only=gnat`; what is added to them are meshes of their own (`lancer_more`), since all ships of a run have five materials. `--set raiders=1..4` with `arena=1` or `visit=4`. `life/practice.*`: a fight for nothing out of the workshop; the world is set aside and put back (`practises(journey)`: ask that before you save or judge something); `practice=1..6` with `dock=2 visit=38` begins one (after about 1650 frames; no `weapons=1` before that, or the station refuses). After a change to any number: `check_fight practice=0..5 skill=0.8`, and `game_ambush`. Raiders' shields come back slowly, or a weak ship never finishes a fight. **Ships of his own** (book, "The next ship"; plan `2026-12-30-the-climb.md`, second half open: fitting, Buzzard): table `kOwn` in `purse.*`, `Purse::fighter` and `parked` (what he flies stands in the purse itself), `docking_takes`, page `Bay::Ships`, a trial fight in `practice.cpp`; `--set harrier=1 credits=25000`, `check_fight practice=N flies=1`, tests `game_climb`, `game_ability`. Key B: `sim/ability.*`; whoever chooses a target asks `hidden(ship)`. **How ships are made now** (book, "A ship that looks built", "Ships out of flat planes"; Philipp, 2026-12-31: "Every ship needs a unique silhouette", "Adequate weapons for the appropriate ship size", raised plates with dark gaps are "too cartoonish", weapons without arms "are floating", and of what stands there now: "I am loving the direction your art style is taking us"): `tools/space/{shrike,gyrfalcon}.py` (Blender, 90 s each, `-- assets/models/space`; `VKPLAY_SHEET=2048` for drafts). A hull is **one skin** through a few cross-sections (`flowing.py`, a `cage` has both sides), seams, lids and screws are engraved by `plated.py` (`field`, in measures that follow the creases), whatever sits on it is sunk into it (`fittings.py`: `Fitted.sink`, which stops when a rim hangs more than 6 cm over an edge (`laid`) and lets it bend with the hull below that; `louvres`, `slots`, `jets`, `workings`, `lamp`), letters only in `Written` places, a cabin behind real glass (`cabin.py`; mesh `<ship>_glass`, all glass, in `kGlassRun`), about 30 lamps on the hull (written into `assets/game/hulls/lamps.txt`, at most 40), satin middle greys, never near white. The right side is built, the left is its mirror image. Weapons stand on jacks (`jack.py`, `jack` in `mounts.cpp`, meshes `arm_jack_*` and `arm_beam` in gyrfalcon.gltf, for both ships). Afterwards `hulls.py assets only=<it>`, `wrecks.py`, `test_space` (every weapon in every hole, every joint; holes stand once more in `mounts.cpp`, mouths in `guns.txt`). A stuff that is not in `WHAT` is left out without a word. **New ships and stations are drawn first** (Philipp, 2027-01-01: "create artistic illustrations of several variants [...] before creating the actual in-game model. Then we can have discussions based on your drawings"): no model before a drawing has been picked. How: `tools/draw/README.md`, which is the brief for every agent that draws; pictures as the game would show them, designed after `docs/superpowers/research/ships/elite_looks.md` (small and large ships), since the first ones, with ink lines and a loud idea each, were "too stylized and many details are too exaggerated". Then they are built this way, each shown before it goes into the game; put a picture of the goal beside ours first. A false face of more than 50 cm2 stops a build (`triangles_of` in `yard.py`); `VKPLAY_FALSE_FACES=tell` names them and builds anyway, which the old corvettes, giants, three rooms and the fighter still need. `outlines.py` compares shapes. For craft, machines and stations: `tools/space/whole.py` refuses whatever has a part that hangs or is open at a side; each craft in `outposts.py` has dice of its own; engines are `bell`, flat rings `flange` (`girders.py`). `--set shrike=1`, `gyrfalcon=1`, `buzzard=1`, `close=1..4`, `trigger=3` is key B, `photo=<metres> photo_around= photo_up= photo_along= photo_fov=` a camera beside the ship, `visit=4 raiders=5 ends=1..3` looks at their ends; training fights 8, 9 and 10; tests `space_gpu_shrike|gyrfalcon|buzzard|seat_*|cabin_*|ends_of_planes`. The Buzzard (book, "The flying tank"; `buzzard.py`, two minutes): seat at the left, gun at the right, so nothing may take for granted that eyes or guns are in the middle; key B throws splinters (`splinters_fly`, `splinters_shown.cpp`; bursts with volume, never drawn lines). The Harrier (book, "A ship that turns"; new body and room since 2027-01-01; "The exterior is very good"): drums ahead of its shoulders turn with the stick and blow (`drum_of` in `mounts.cpp`, `drums_blow`). After a change to its shape: build, then holes as printed after `BAY` into `mounts.cpp`, mouths as `test_space` prints them into `guns.txt`; `test_space` also counts how much of his own ship the pilot sees at each side (a tenth of 460 looks at least, the others have 70 to 100): what stands high beside the glass helps, a rail before him hides the rest. The Lancer (book, "Every weapon its own door"; `lancer.py`, `lance` in `mounts.cpp`; Philipp about its first bow, two blades that split: "a pistachio that won't open properly. Each weapon hardpoint should get its [own] distinctive compartment slot", "retractable weapon compartments just like in ED": **so nothing of a weapon stands on a hull while it is in**): the lamp of the rules (`Ship::glow`) is the light at the tip of its lance; no room inside, since nobody of ours flies it but for a trial (`--set lancer=1`, from outside only, with the raiders' numbers; `loads_first`: a held trigger loads the lance, then it shoots); `photo_theirs=1` with `photo=` is a camera beside the closest raider (`arena=1 raiders=1 bot=1 seed=3`: it opens at frame 340 to 400). Ships with a run of their own stand in `kLarge` (`fight_shown.cpp`), what burns in their engines is a mesh `<ship>_fire`; **whatever `FightShown` spawns has to go in `begin` as well** (test `space_shown`: the real `FightShown` before a stand-in stage, without a card; it changes ships and counts what is left over). All triangles of the scene, and of what arrives, share one table of 8,388,608: when nothing arrives any more, look there first. **A new ship for sale touches**: `ShipKind`, `flies`, `arms_built`, `kPartShips`, `kKinds`, `kFiles`, `kWreckHulls`, `kOwn`, `practice.cpp`, `tuning.txt` (also `<ship>.reactor` and `.carries`, in the block "Fitting" at its end: as built about six tenths of both; `game_fitting` says which are missing), `parts.txt`, `guns.txt`, `hulls.py`, `wrecks.py`, `CMakeLists.txt` (`space_shapes_fighters`), `things.txt`, and in the scene `mounts.cpp`, `cockpit.cpp`, `fight_shown.*`, `wrecks_shown.cpp`, `steering.cpp`, `workshop_shown.*`, `space_scene.cpp`. **Arrivals** (book, "The first night"): every new ship sets `comes = kFallsOutFor` and says `Event::What::Arrival`; the picture is `arrivals*.cpp` (the giant's storm: `Look::Rift`). **Ends** (book, "A purse for raiders", "How they end"): `sim/wrecks.*`, `wrecks_shown.cpp`; a dead ship leaves `world.ships` at once and is a `Wreck` that is `whole` until its fuse is over; piece places in `assets/game/hulls/wrecks.txt`, written by `tools/space/wrecks.py`; `Ship::cut` by a great beam; `--set ends=1..3` with `visit=4` (`apart=8`: farther away, against black); what tells of the end (currents, glow, lamps) is `shorts` in `wrecks_shown.cpp`; tests `game_wrecks`, `space_gpu_ends*`, `space_gpu_night_*`. To judge the night: `--set night=3 --set save=0` begins five seconds before the storm. **The first night** (book, "The first night"; design part 2, plan `2026-12-30-the-first-night.md`): `src/game/story/night.*`, ten beats, each ends by an event or a clock; `sim/great.*` the beam of a giant (`great.*` in `tuning.txt`); `night_words.*` the radio. It is a world of its own (`aside.*`: `aside_put`, `aside_back`; ask `is_aside` before judging or saving anything). `--set night=1..10` begins with a beat (6: before the black ship); a new pilot in a window begins with it, holds Enter to skip, and wakes up at `post Tarn` (`kind=shabby`: no traffic, no highway) with a debt (`career_begins`); others find it in the practice fights (`kTheNight`). From the boats on he cannot be lost (`Ship::spared`): he ends adrift, and reads what became of all (`night_epilogue`). No violet anywhere (Philipp). `ShipKind::Meridian`, `Stranger` (700 m, `giant(kind)`: nobody steers them, `giants_move` does), `GreatMouth`, `Shielder` (two of them feed the shield before the mouth), `Harrier`: models `tools/space/giants.py` (Blender, a minute, nothing baked) and `harrier.py` (mounts 0 and 2 are its two lasers, 1 the gun (`arms_pair`); ask `mounts_aim`, never `guns[0]`, where weapons look), then `hulls.py assets only=<each>`. The two large hulls are loaded only for the night. Pictures: `night_shown.cpp`. After a change: tests `game_great`, `game_giants`, `game_night` (with nobody at the stick nobody is saved, with a pilot most are), `space_new_pilot_selftest`. What a station flies in cannot be rammed by traffic (`Ship::led`). What is in the hatches (book, "Another way to fly"): `Ship::arms`, `Purse::arms`, `kArmsForSale`, numbers `pulse.`, `lance.`, `scatter.`, `rail.`, `swarm.`, `torpedo.` in `tuning.txt`; `--set arms=212` (laser, gun, missiles), `check_fight arms=2,0,0`, test `game_arms`. Weapons (book, "Weapons out"; key F, `--set weapons=1`): `Ship::armed` 0 in the hull, 1 locked, and only then triggers do anything, for everybody who flies; held in while something else moves the ship (`weapons_held`). Parts that move are meshes of their own in the ship's file (`Ship.add(..., moves=)` in `tools/space`), `space/mounts.*` says where they are, and its hinges stand once more in `check_ship.py`. After any change there run `test_space <fighter.gltf>` (also on a `draft=1`): it moves every part through every position and says what goes through what. `--set close=1..4` looks at them from close by, `trigger=1|2` shoots and lets them turn. Ships are baked in 4 to 5 minutes each; afterwards `wrecks.py`, `hulls.py assets only=fighter only=light only=heavy`. What ships are made of (book, "What a ship is made of"): `assets/game/hulls/parts.txt`, `sim/parts.*`, `Ship::parts`; key N, `--set hurts=1`. The drive: a tap of J is a cruise (`Drive::cruise`), held it is the whole drive (`Journey::holds_drive`: tests that travel set it); around a place everything goes on meanwhile (`passes_by`, `Journey::leaves`). Speed limits around stations: `speed_limit`; fuel: `Purse::fuel`, `fuel_step`, filled on the page Leave, `--set fuel=0.2@20`; the highway is free and faster (`kTubeFast`, for the player only). The cockpit (book, "A place to sit"; key V, `first_person=1`): `tools/space/cockpit.py` (Blender, 4 s, nothing baked) and `paint_cockpit.py` write it, after a change to the fighter too (`fighter_open`); its screens are only glass, `hud_cockpit.cpp` draws on them (`Onto`), and their places stand once more in `cockpit.cpp`; middle mouse button: look around (`LookAround`, `--set look=60 look_up=-20`). **Every ship gets its own room** (book, "A room for each ship"; Philipp, 2026-12-31: unique, as detailed as the hulls, and "capture the ship chassis around you"): `tools/space/rooms.py` is the kit, `cockpit_<ship>.py` the room (5 s), a `Seat` in `cockpit.cpp` its places, all counted from the pilot's eyes, which stand once more in `<ship>.py` (`EYES`, for the pilot seen from outside: mesh `<ship>_cabin`). The hull around him is the ship's own mesh; `test_space` asks that he sees it when he turns his head and that no stowed weapon shows. Ships without a room (`Seat::own` false) borrow the Sparrow's, without their weapons. Bursts (key Ctrl; `sim/burst.*`, `Ship::burst`, `kick`, `burst_to`): thrown ahead at 2000 m/s for 1.5 s, or aside with a hand on A, D or S; three are stored; it brakes by itself before whatever is solid; faster ones by the yard (`Purse::jets`); `--set burst=1..3`. Torn out of fast flight one is flung away with a few thousand m/s (`ambush_falls_out`, `ambush_shakes`, `Drive::out_for`); raiders are shaken and need 6 to 10 s to be there. Power (keys 1 to 4; `sim/power.*`, `Ship::power`, `power_does`): six units, even changes nothing; `--set power=1..4`. Displays: small and without a box (`Pen::shade`) unless it decides a fight; hints only for new pilots or with K (`--set keys=1`). What is not important on the radio is only read (`Said::quiet`). Next: `docs/superpowers/plans/2026-12-29-talking-to-all-of-them.md`. Lanes: `lane A B` in `system.txt`, `sim/lane.*`, `lane_shown.cpp`, `tools/space/gate.py`; `approach=4` rides all three, round and round; test `game_lane`. While a window of Philipp's is open, its program reads `assets/` of this checkout at each start: half-done places show up in it. A benchmark of a trip needs `impatient=1`, or each frame waits for the light that is worked out beside it.
- **Lamps that come and go** (book, same title; `free_lamps.*`, `free_lamps.slang`, `free_cells.slang`, `free_light.slang`, `beams.slang`): a torch, headlights, a spell; at most 512 at a time, `lamp_add`, `lamp_change`, `lamp_remove` in any frame, with a `Handle`. A ball that glows, to all sides or through a cone; no ray can hit it. They are not in `light_list`,
  which is made once. Up to 8 are looked at one by one, more by cells around the camera that the card fills in every frame. Key L or `--set torch=300`; `--lamps <file>` is a script (`lamp_script.h`, `tests/lamps/`); lamps without triangles in a glTF file (`KHR_lights_punctual`, `file_lamps=0` leaves them out). A thing that glows and has such a lamp in it: `body` (`light_first_of_body`), or its light counts twice.
  In all renderers but `renderer=0`. **The lake does not know them yet** (`lake_paths.slang`). A torch costs 0.17 ms, 300 lamps about 0.65. In a window their shaders are made beside the pictures when the first lamp appears. `lamps_apart=1` (off, only with `upscaler=3`): their light on what one sees goes past Ray Reconstruction, 1.9 instead of 4.9 frames late, 0.17 to 0.49 ms, a little coarser
  (`tools/films/late_light.py` measures it). Mistakes 960-966, 968-976. Tests: `free_lamps_on_cpu`, `beams_on_cpu`, `*_free_*`; reference scene `bodies`. No vectors of 2 or 3 numbers as padding in structs that are pushed; run a new one once with `VKPLAY_GPU=none --validate`.
- What `fast` means in real time is `kFastRealtime`: it adds `fast_roulette`, `fast_later_ray` (sun and
  lamp share a ray after a bounce), `fast_visible_ray` (sky and lamp do at the visible surface) and `fast_one_lamp` (later surfaces take their
  one lamp unweighed). `fast_groups` acts there too. RTX 3080, `upscaler=3 quality=1`, 1920x1080: 2.84 ms in the lane, 3.71 in the court. Mistakes 280, 281.
- **What the path shader remembers across rays is its price.** `tools/measure/live.py <spv> <entry> <features>` counts it without a card; the tests `remembered_*` hold it below a
  limit (`live_values`: mistakes 282-284). If one fails, measure before raising it. Data that every ray reads belongs in a uniform buffer. A new layout of shader data runs with
  `VKPLAY_GPU=none` first, on the processor. So does whatever leaves out a pass in some frames: on 2026-12-27 a probe that did was the cause of a driver fault (Xid 13, MMU fault in a shader; probably an address that the pass left out would have written).
- `--set bloom` (share of all light, 0.05), `bloom_width`, `auto_exposure` (0/1),
  `exposure_strength`; `night` (0/1) with `clouds`, `city`, `city_azimuth`, `stars`, `moon`.
  Mistakes 110-119.
- **Tone by area** (book, "Tone by area"): `--set local_tone=0..0.65` (off): sky and meadow, lamp and wall come closer to each other, what is in them keeps its contrast (`local_tone.*`, a local Laplacian filter at a quarter of the size). The number is a limit (0.4 in `show`, by night 0.5, court-dusk 0.2): all of it with a low sun and by night, two fifths
  from 40 degrees up (`local_tone_share`), or a sunny day looks dull; `tone_by_sun=0`: always all of it. How bright the picture is as a whole is decided by the exposure alone: the filter takes its middle from what that has measured (`exposure_eye`), so the exposure looks even with `auto_exposure=0`. 0.08 ms, 0.15 where it was off.
  Mistakes 660-673, 678. Tests: `local_tone_on_cpu`, `surroundings`, `gpu_local_tone`, `lens_gpu_local*`. `camera_on_cpu <light.pfm> --local 0.5 --tonemapper 4 [--sun degrees] [--white 0.4]` develops a saved picture anew, without a card.
- `--set white_balance=0..1` (off; 0.4 is a good value): walls under warm lamps lose their orange; only warm light, by at most one stop, 0.006 ms (`auto_exposure.slang`). Mistakes 674-679.
- Judge lamps by their colour and by whether signs can be read, not only by how bright they are: the numbers of photographs were met once, and the picture was worse. Neutral bleaches bright lamps, GT7 does not.
- `tonemapper=4`: the curve of Gran Turismo 7 (`gt7_tone.slang`, MIT). Neutral, our default, and warm take grey out of dim places and so nearly double their saturation: half of "all in one brown" by night. Judge colours at night with 4 as well. Which is to be the default Philipp says after
  walking around; do not ask before.
- **A time of day** (book, part "The sky"): `--set time_of_day=0..24` (off without it): sun, sky, the land below the horizon and the exposure follow from what air does to sunlight, in all renderers; a photograph (`--environment`) wins over it.
  `day_speed` (times faster than a real day; another speed counts from then on), `latitude`, `day_of_year`, `north`, `haze`. `time=<seconds>` holds clock and clouds; otherwise the reference starts again in every frame. Mistakes 401-406.
  With it `clouds=0..1` (share of the sky; rain brings at least 0.8), `cloud_wind`, `cloud_wind_from`, `cloud_height`: a square map of the sky around the camera, finest at the horizon (`cloud_map.slang`), made anew in 256 frames. It lights the scene
  and covers the sun; pixels that show the sky read it themselves (`environment_seen`), light and puddles take a coarser picture. Shape: `cloud_shape.slang`, light: `cloud_light.slang`; 0.15 ms at `quality=3`. Mistakes 407-409, 544, 750-752, 760-763.
  `test_clouds look <file.ppm> <hour> <share> <yaw> <pitch> <texels>` draws it without a card. After changing the shape: `test_clouds curve` (`kCuts`), then `test_clouds places out/places.bin 6144 128` and `tools/sky/cloud_light.py out/places.bin` for the numbers of the light.
  Their heads eat metres, not a share of the dome (`STEEP`, `relief_at`; mistake 753); `test_clouds shape` counts crumbs and narrow towers. Changing `kCuts` by 0.003 changes which clouds one sees: look at `show land` afterwards. Weak: right overhead they are a little soft, `local_tone` greys their tops in the evening.
- `--set fog` (share of light lost per metre, 0 = off) with `fog_height`, `fog_forward`, `fog_lamps`
  (8 candidates; 0: lamps do not light it), `fog_frames` (32), `fog_passes` (3, and one more where the fog asks the regions: mistake 553). Not in the
  reference. Mistakes 130-136.
- **Fire and sparks** (book, "Fire and sparks"): `--set particles=1`, set from the start: flames, sparks and signs with a loose contact from `particles.txt` beside the model (`particles.*`, `flames.slang`, `sparks.slang`), drawn after the
  upscaler. Flames are also lamps that no ray can hit (`kLightUnseen`). `flames`, `sparks` 0/1; `glow` holds the flicker. 0.09 ms in the whole court, at most 0.2 ms at 2 to 4 m from the vat. Mistakes 420-427, 430-434, 550-552. Tests: `fire_*`, `particles_on_cpu`.
  Our tone mapper turns bright orange into salmon, so a fire's colours are chosen to suit it (`flame_shown`). `tonemapper=3` ("warm" in the panel) does not; it is off until Philipp has walked around with both.
- `--set wind=1`: one gust for rain, steam and sparks (`wind.*`), its strength in `particles.txt`. Mistakes 428, 429. Not the wind of the clouds, `cloud_wind`: a name has one meaning (test `model_settings`); after merging two branches
  look for names that both have invented.
- `--set steam=1`: steam over the places in `steam.txt` beside the model, at most 8
  (`steam.*`). Its light is kept in the world, not in the picture; plumes in the picture get new light in every frame, of the others one (`steam_turns`). Narrower than 2.5 pixels it sleeps, without any pass (`steam_shows`). Within 4 m of the camera it is thinned (`kSteamClose`). Mistakes 151-153, 566, 684, 850.
- `--set rain=0..1`: streaks drawn after the upscaler (`rain.*`), dry under roofs by a height map
  from above (`rain_map.*`). `rings=1` (on with rain): rings on puddles, drawn after the upscaler as well
  (`rings_after.slang`), so that no denoiser smears them; 2 puts them into the surface, 0 leaves them
  out. While they spread, the reference starts again in every frame. Mistakes 200-208. `splashes` (1): droplets
  where drops have just landed, up to 8 m away, drawn with the streaks (`streaks`, 1). Mistakes 217, 218.
  What a streak hides and how strongly it shines are two numbers (`HIDES`, `SHINES` in `rain.slang`): in a film rain is seen before lamps and hardly at all before dark walls. Its light lies in 36 x 12 x 36 cells of 0.7 m around the camera. Mistakes 680-682.
- **Fog in one hall** (book, "Light in the air"): `FogSettings::room`, a cylinder; `Stage::air` says it in every frame (Kestrel's harbour: `hall-haze` in `traffic_shown.cpp`). None outside. In there every free lamp shows: one without a thing that shines hangs in nothing. Mistake 137. Test: `fog_on_cpu`.
- Rain makes wet what it reaches (`wet.slang`; `wet=0..1` alone, also without rain): darker where a material is
  porous, smoother, with stones or drops on it, the same in all renderers, and nothing about it changes with time. What rays
  meet after a bounce gets the mean of it (`rain_on_later`), at a third of the cost. Materials say
  `"extras": {"porosity": 0..1, "grain": metres}` in the glTF file (`tools/model_file.h`); without it
  porosity is guessed. `{"sheltered": 1}`: rain never gets to it, such as a face under a hood. Dry scenes keep their path shaders (`kWetInShader`). The map knows walls and rooms (`rain_rooms.*`): indoors it is dry, and under a
  lintel the lintel counts instead of the roof. Stones in wet asphalt are flat, each with a tilt of its own. Mistakes 210-216, 230, 231. Tests: `wet_*`.
- **Used things** (book, "Used things"; `ages.*`, `aged.slang`): `"extras": {"age": 0..1, "pale": 0..1, "rust": 0..1}` at a glTF material, `"marks"` at a mesh (six numbers each: where it leaves streaks on a wall, at most 32). Faded paint, dirt, a dark foot, streaks below sills, rust
  where water stays; the same in all renderers, before the rain wets it. Without them a scene keeps its bits and its shaders. `--set age=0..1` (1; "wear" in the panel). +0.10 ms in the long street. How high the ground is before a thing is found when the scene is loaded (`ages_find`): after a change to a scene
  read `test_ages look <file.gltf>`, a line for each kind of thing and what it stands on. How old a material is stands in `years` (`tools/night_alley/materials.cpp`, `tools/town/pictures.cpp`); paper, cloth, goods, plants, people, the ground and the whole court stay new. Mistakes 720-730. Tests: `ages_*`,
  `view_rays_used_*`; reference scene `worn`. `films.py --clip front`: a walk along a house front by day.
- **Signs, roads, coats** (2026-12-26): whatever glows with a picture needs one as its paint as well (`shown` in `tools/night_alley/materials.cpp`, `tools/town/pictures.cpp`), or it is blank by day; `--catch blank` in `check_town` and `check_night_alley`. The town's roads are dry at the ends of their pictures, no piece is cut,
  and a row of stones lies where a street meets another ground; `check_town --catch seam`. `"grain"` on a material that is not porous is the size of its largest drops (0: 15 mm; 5 mm on the coats; mistake 870).
- **Small things in the street** (book, same part): notices, prices, flags, boards, bicycles, litter, crates with grip holes (`tools/town`). Whoever changes `people.txt` makes the town anew, then the map of free ground: things keep out of people's ways (`town_is_what_is_written` fails otherwise). In a scene with a street gust and nothing that grows, all that sways follows that gust (`wind_of_scene`, mistake 871).
- In shaders a constant that becomes a number that is read changes the rounding: scale the input by a factor that is 1 for everything else, and ask `same-frames`.
- **Thin glass** (`KHR_materials_transmission` in the glTF file; `glass.slang`, `panes.*`, `pane_sheets.slang`): panes that one looks through and that mirror. The G-buffer shows
  what is behind them; the eye finds them with a ray of its own, light passes them by arithmetic (at most 16 flat pieces at a time). Rays see panes only if
  they ask (`kPanes`); `renderer=0` draws them as plates. 0.24 ms in the lane on the RTX 3080 (`python tools/measure/glass.py`). Mistakes 190-199, 226. Not yet: frosted glass.
- **Solid glass and water** (book, "Water one looks into" and "Glass that bends"; `clear.slang`, `clear_paths.slang`, `guides_clear.slang`): closed bodies that bend and tint light, by `KHR_materials_transmission`, `_volume` and `_ior` in the glTF file (`MaterialData::clear`; only the
  first 1000 materials of a file). Their pixels have a pass of their own that looks through them; other rays do not see them, so no tinted shadow and no bottle in a mirror (`kClearThings`). A pool with waves, a stream, foam and the sun's net of light on its
  ground: `water.txt` beside the model (`water.*`, `water.slang`, `water_light.slang`), and its water needs a material that nothing else has. `waves` (1); `sun_by_chance` (0): the reference finds the sun behind glass by luck only, unbiased and very noisy.
  0.43 to 0.55 ms when the pool fills a third of the picture at `quality=3`, 0.26 to 0.30 for five bottles. **A reference of the court needs `time=`**: else its waves move and it starts again in every frame (the log warns).
  With `rt_sum=1` the images of light start at -10000, so a pixel that nobody writes shows. slangc 2026.23.1 crashes when a struct with arrays is loaded by value in the path loop. Mistakes 500-516. Tests: `clear_*`, `pool_*`, `water_on_cpu`.
- **Large worlds** (book, "A town out of one street"): `--set copies=N` puts the model there N times, sharing meshes and textures; a yardstick, not a town (the lane fits 115 times; mistake 360).
  The town itself (book, "A town of parts"): `assets/models/town`, written by `make_town` (`tools/town/`; `--person` puts the real person into its lane, `scripts/dev.sh person` does both), checked by `check_town` (`--catch <damage>`, `--ray a b`). It names
  the lane's files, so it needs `night_alley` beside it, and `night_alley*` cannot change without making the town anew. Committed files come from GCC. A material named in `particles.txt` must not be used for anything else. `sheltered` in a
  material also means: does not count for the rain map and the lamp regions. In scenes with more than 128 groups of lamps the fog asks the regions too (`by_region` 2; mistakes 460-462).
  `python tools/measure/copies.py` prints what grows: 64 lanes cost 7 % more than one on the RTX 3080 (7.18 ms against 6.68). A share of the frame is true only for the scene it was measured in.
  Above 2^20 placed triangles three things change by themselves: one ray per pixel fills the G-buffer (`view_rays=0/1`; `gbuffer_rays.*`, `traced.slang`, a compute shader; both ways end in `visible_surface.slang`; mistakes 364, 365, 942),
  repeated triangles are kept once (`share_triangles`: 0 never, 1 repeated ones, 2 all, 3 decides, 4 no table at all; on any card there is none if table, scene, 1 GiB for the picture and 1.5 GiB for other programs do not fit into it, `compact_answer`; leaving it out in all large scenes was measured and refused, book, "Lighter triangles"), and of more than 16 panes light asks those that cover most of what the camera sees (`choose_panes`, mistakes 362, 363).
  How a world larger than memory is to be loaded while one walks: `docs/superpowers/specs/2026-12-26-large-worlds-design.md`. What bends has no entry in the table of triangles, its place says `kNoEntries` (book, "Lighter triangles"): whoever reads the table asks for that first, as `compact_surface` does. Mistakes 165, 800-859.
- **Things that come and go** (book, same title; `comings_plan.*` arithmetic, `comings.*` the tables): places are reserved when the scene is loaded, in runs by kind (`Rests`, `Sways`, `Moves`) and for named meshes; an empty place is an ordinary object that no ray sees (`NodeData::reserved`), so numbers never move up.
  `spawn`, `remove`, `move` at any time; the tables change for all of them at once, ten times a second at most; `now` does it in this frame. Whatever is not there is **parked** in the top level: it keeps a structure and has mask 0, so a refit is enough for a few to come (99th percentile in the world 7.04 instead of 7.73 ms; 10,000 parked places cost 0.05 ms in every frame, and the rows of what moves are only sent where they have changed: `changed_runs` in `moving.h`). **For masses it is not**: neighbours stay neighbours in a refitted tree, and 14,000 plants around somebody who walks made the paths twice as dear. So with more than 32 strangers (`kMostStrangers`, things that appear over 2 m from where their place was) the tree is built anew. Building it by a second queue was measured and left: `docs/superpowers/research/spare-top-level-probe.patch`. Never give an entry structure 0 if it may come back: that takes a build. Whatever touches `accel.*` has to pass `gpu_accel*` on the card. **A new table with a row per object has to be written in `Comings::put`; whoever goes
  through all objects when a scene is loaded skips `reserved`.** Glass may come if all of a thing is glass; it takes nothing from light that passes. Not yet: clear bodies, lamps in the list, the rain map. `--things <file>` is a script that stands in for a game (`things_script.h`, `tests/things/`). Mistake 855. Tests: `comings`, `things`, `things_gpu_*` (`_few`, `_masses`: when it is built); `things_gpu_file_*` compare with a scene that has the same things in its file (`tests/things/into_the_file.py`), since two scripts share the mistakes of everybody who comes. Partitioned top levels were measured and stay out: `docs/superpowers/specs/2026-12-26-coming-and-going-design.md`.
- **Meshes that arrive** (book, same title; `room.*`, `arrival.*` arithmetic, `meshes.*`, `beside.*` the card): `meshes_reserve` leaves room behind the scene's tables when it is loaded; `Meshes::load(file)` gives a handle at once, threads read the file, a second queue (`Beside`) copies at most 1 MiB in each frame and builds the structure, and when it is `ready`,
  `Comings::spawn(run, meshes, mesh, ...)` puts it into any run with enough parts (a run only for such meshes: `ComingWish::parts`). Before `unload`, ask `Comings::forget` until it says yes. Meshes over 100,000 triangles are cut into pieces, each takes a place, the handle is for all. A file's numbers count from 0 and are shifted once (`arrival_shift`), so **a new table that names vertices,
  triangles or materials has to be shifted there**. 99th percentile in the world while two arrive each second: 8.6 ms, 8.9 without; the median +0.16 to 0.25. More room than the table of triangles has left (8,388,608 in all, the world leaves 968,094) is refused with a warning, and then no mesh arrives. A second of the scene is about 0.4 s by the clock in a benchmark: whatever waits for threads or a disk has to be spaced by the clock. A card with one queue does the same work within the frames. Not yet: joints, movements, wind that bends, glass, water, lamps in the list, textures by distance. Script: `room`, `arrives`, `leaves` (`things_script.h`). Tests: `arrival`, `comings`, `things_gpu_arrives_*`.
- **Textures by distance** (book, same title): in a window, where all textures would take more than 300 MiB, only the levels are on the card that one can see from here, the finer ones come from the cache's files while one walks (`texture_wishes.*` what is wanted, arithmetic; `texture_stream.*` two threads and at most 4 MiB a frame). `--set stream` 0 never, 1 always (without a window each frame
  waits for what was ordered: the same pictures everywhere), 2 the same without waiting, for measurements, 3 by itself (default; without a window: off). `texture_memory` (512 MiB). A frame never waits for the disk or a lock; late means blurred. Only the first picture of a window waits, 2 s at most (`first_look`). The log says at the end what was late. `--textures <dir>`: another cache; with an empty one, the very first start. A texture's image, its entry
  in the table (one table per frame in flight) and its size in the materials change together: whoever keeps a view of a model's texture somewhere else breaks that. Mistakes 852, 854. Tests: `texture_wishes`, `texture_stream`, `stream_*`. `tools/measure/world.py` prints what the stream says.
- **Opening** (book, "Opening quickly"): the lane with the person shows its first picture after 0.6 s, 64 lanes after 1.1 s on the home PC. `python tools/measure/opening.py before=<folder> now=<folder> --scene lane lanes court --start second shaders first`
  measures it step by step; `opening_times <file> --copies 64` the processor's part, with checksums that must stay the same. While a `PipelineBatch` exists, `*_pipeline_create` only notes down what is wanted: the handles are
  there after `finish`. "made while a picture waits" in the log: `guess_shaders` guessed the wrong ones (tests `opening_guess_*`, mistake 442).
  The first shader of a program is made alone and is a new one at each start (`first-alone` in `pipeline_batch.cpp`): when several threads are the first together, NVIDIA's driver (620.70.06) makes one start in 10 to 50 wrong, with rays that hit nothing for the whole run. Test `gpu_first_pipeline`. `impatient=1` (default in a window): new textures are shown uncompressed first and compressed meanwhile.
- `rt_metal_bounces` (5): so many more surfaces for paths that go from metal to metal; without them metal vessels are black inside (tests `realtime_*metals*`).
- `films.py film <name> --copies N --seeds K` and `films.py noise`: the noise an eye sees, without a truth.
- Mesa's driver for the processor crashes at the second texture read with a non-uniform number in a pixel shader: read in a loop.
  It also crashes with `renderer=1` and `fast=0` in scenes with textures (`yard` is enough; seen 2026-12-26, older than that): a read from address 16, so perhaps a table the scene does not have, read in spite of its condition. `fast=1`, or `fast_triangles`, `fast_cones` or `fast_groups` alone, avoid it. And with
  `renderer=2 denoise=0` it leaves white spots in the lowest five rows. The RTX 3080 shows neither.
- `cmake -DBASE=<checkout before> -P scripts/same-pictures.cmake`: does a change leave other scenes alone, bit for bit?
- `scripts/dev.sh shell python3 -B tools/measure/same_models.py before=build/before now=build/linux-release --damaged 3000`: the same question for the loader: what it makes of every glTF file here and of 3000 damaged ones, and
  each warning and refusal word for word. `build/before` needs `model_sums`. Three to five minutes, most of them for the town and what was downloaded.
- **Open land** (book, "Open land"): `scripts/show.sh land`. Not in Git: `make_land fresh <folder>` (`tools/land/`) writes it if it is not there or older than the program, 410 MB; `show` into `assets/made/land`, the tests into `<build>/land`. The same bytes each time
  (`land_is_made_the_same`), checked by `check_land` (`--catch <damage>`), which also follows every piece of a plant down to the ground. On foot: grass, leaves, twigs and water are `soft`; what sways is a wall, not somebody (`first_mover` in `world_rays.slang`, mistake 549). A look from the processor: `preview_model <land.gltf> <out.png> <pose of poses.txt>`. How fine trees and the ground are depends on where people walk (`from_people`, `kPoses`, `from_ways`), not on the camera; grass and corn follow the camera ("What grows").
  The track is in `track.cpp`, fields in `crops.cpp`, pictures of the ground in `floors.cpp`, painted in order on a `Canvas`. Stones, clods and crops are `soft` as well. It took 1.44 GiB on the card before grass followed the camera, 160 MiB less since; 1.6 are allowed. At most 8,388,608
  triangles may lie in one piece (`compact_triangles.h`), and what the wind or a skin bends is not among them (`kNoEntries`; book, "Lighter triangles"); how many are placed hardly matters. Things placed many times are one node with `EXT_mesh_gpu_instancing`, and our own `_SLOPE` and `_LEAN` (`model_places.*`).
- **A lake** (book, "A lake"): `scripts/show.sh lake`; `make_land lake <folder>` writes it into `assets/made/lake` (`tools/land/lake.cpp`), the ordinary land stays as it is. A pool with `wind speed from fetch` in `water.txt` is a lake (`lake.*`, `wind_waves.*`): a level surface whose waves are maps of slopes. `lake_paths.slang` lights it beside the paths, `lake_after.slang` lays fine waves and glitter over
  the finished picture (no denoiser keeps them), the far shore comes from a panorama. `depths.png` and `shore.png` beside the model are numbers, not colours. With 58 % water at 2560x1440 no dearer than the same valley without. What lies in it or up to 5 cm above it is wet (`shore.slang`), as far as its material has `porosity`. Mistakes 1001-1005. Tests: `wind_waves_on_cpu`, `lake_on_cpu`, `lake_gpu_*` (on `assets/models/pond`), `lake_land_*`.
  Weak: waves 10 to 45 m away have 55 to 75 % of the contrast they should; no river, no reeds, no net of light on the ground. A truth of something that moves: one run per picture with `time=`, since a run with `--record` spreads its samples over thousands of frames.
- **What grows** (book, "What grows follows whoever walks"): grass, corn, lawns and small things stand in squares of 1, 4 and 8 m around the camera, wherever it goes: up to `grow_fine` 45, `grow_middle` 90, `grow_far` 300 metres (`grow` 0/1; 1 where `<model>.growth` lies beside the model, written by `make_land`). `growth_map.*` is the file, `growth.*` says which squares (no Vulkan; the same place
  always gives the same ones), `growing.*` hands them to `comings.*`. Another thread chooses; in a window no frame waits for it. What grows where: `what_grows` in `tools/land/growth.cpp`; the squares of each kind: `tools/land/growing.cpp`. Mistakes 911, 912, 914-919. Tests: `growth`, `growing_gpu_*`, `grows_selftest_*`. `tools/measure/growing.py film|judge`: does one see squares change; `cost land|world`.
  How bright fields are is measured, not chosen: `tools/measure/canopy.py` (no card); after a change to plants measure again and correct `kSheets` in `tools/land/growing.cpp`. Open: the ground at one's feet is one plain colour in mown grass, hay and young maize.
- A frame above 50 ms says in the log where its thread stood (`frame_stamps.*`). Benchmarks write down each frame (`each_ms`, `clock_each_ms`).
- **A world out of several files** (book, "A world out of several files"): `--model <world.txt>`, lines `place <file> x y z [yaw]`, at most 64 within 4 km. The first is the home and stands at 0 0 0: only what moves in it moves, and only its `people.txt`, `steam.txt`, `particles.txt` count. Joined in memory (`world_file.*`), each picture, material and mesh once.
  Never committed: `make_land world <folder>` writes the land with sites for quarters, the roads to them and `walk.txt`, `drive.txt`, `flight.txt`; `make_town --world <lane> <town> <folder> <number>` writes a quarter; `show` does both into `assets/made/world`, the tests into `<build>/world`. How a quarter ends in gravel and grass: `tools/land/world.cpp`, checked by `check_world` (`--catch <damage>`).
  To look at a change without the card: `preview_model <world.txt> ...`. `python tools/measure/world.py now=<folder>`: time, slowest frame and memory on those three ways.
- **Where the town ends** (book, same title): in `show world`, `tools/land/outskirts.cpp` (what stands where) and `yards.cpp` (the things). The land does not know the town's houses: their southern walls are a table, printed by `check_world <town_n.gltf> --backs`. Whoever moves a house at the southern edge runs that and `check_world <world.txt>`
  (`--catch off_wall|in_air|across|open|blocked|...`). To measure a world, make all of it: without `people.txt`, `steam.txt` and `particles.txt` it is empty and too fast.
- **Lamps by day** (book, "Choosing lamps"): real-time paths ask seldom, 1 in 16 at least, for a lamp where all lamps together bring next to nothing beside daylight (`light_noticed`, `asks_for_lamp`), and what is found counts as many times more. `--set rt_seldom_lamps` (1; 0 always, more: seldom at brighter places). By night nothing changes, not a bit. Mistake 851. Tests: `realtime_*_seldom*`.
  Where daylight outshines the brightest lamp 30 times (`kOutshines`), a second path shader without lamps takes what lies under the open sky (`others_business`, by the rain map), today's the rest: 0.3 to 0.7 ms less by day. `--set rt_lamps_by_chance` (1; 0 never, 2 always, for tests). Never while flames burn. In a window
  it is made beside the pictures and used once it is there; the log says which way is taken: **read that line before you believe a measurement of it**. Mistake 853. Tests: `realtime_*_open*`, `change_open_sky_*`.
- **The hamlet in the land** (book, "A hamlet one can walk into"): farms after plans in `tools/land/farm.cpp` (`all_farms`: another farm is one line), houses in `houses.cpp`, `church.cpp`, roads in `road.cpp` (`road(way, width, on_foot)`, before `grounds()`), fences, beds and huts in `around.cpp`; all parts with size and purpose in `home.h`.
  Whatever grows asks `ground_at` what a place is. `hamlet.txt` is a walk into it, `people.txt` two cats, `steam.txt` two chimneys. The land took 1478 MiB, 160 less since grass follows the camera: nothing more goes in without something else going out. +1.1 to 1.3 ms on its road and square, all of it grass where a flat sheet was; every place stays below the walk through the meadow.
  `check_land --catch sown|hangs|no_wall|gate_shut|sunk|overgrown`; it looks at every door as well. Clips for `films.py`: `laths`, `shutters`, `roofs`, `wires`, `slate`. Thin lines before the sky fall into dashes when one walks (a pixel at `quality=3` is 5 cm wide at 25 m): one cable of 4 cm instead of four wires.
  Things that hang are turned over (`kHangs`), so that their axis points down; then `sways` moves their lower end (mistake 861). Water gives soil without a skin its shine back (`skin_of_water`, mistake 860).
- **Wind over land** (book, "Wind over land"): `--set wind=1`, `breeze` (0.8) how hard. `"extras": {"sways": x}` at a node: it leans by its matrix, and what stands in squares, as grass and corn do, trembles that way too (`tremble_at`). `{"windy": 1}` at a mesh says that it is grass, 2 a tree, 3 a conifer:
  trees are bent, once for all their places (`sway.*`, `gust.slang`, `sway.slang`, `bend.slang`), as often as one can notice from where the nearest of them stands (`wind_pace`): in every second frame, from 30 m on in every fourth, from 60 m in every eighth, and beyond 140 m they only lean. So a median says nothing about these passes: `passes.py --mean`.
  `bend_unseen=1` bends all of them as if they stood close by. `blades_bend=1` bends grass blade by blade, as it was until 2026-12-26 (`Windy::Blades`; to be taken out when Philipp has seen the blind film). Swaying instances stand between those that rest and those that move. Leaves of a tree turn on their stalks: each must begin with the
  end of its stalk, then its tip (`leaf_corners`); trunks and boughs follow a gust later (`swing_at`). Where nothing but the wind moves things, the top level is only refitted. Mistakes 530-535, 700-703, 940, 941. Tests: `sway`, `wind_gpu_*`, `wind_cats_*` (with things that have joints). Their structures are built once and then only refitted (`accel_bend_work`).
  The gust of `wind.*` (lane) is another one.
- **Light through leaves, things without a skin** (book, "Light through leaves"): `KHR_materials_diffuse_transmission` and `KHR_materials_specular` with factor 0 in the glTF file (`leaves.slang`, `leaf_side` in `pbr.slang`), in all renderers. Mistakes 536-539. Thin cloth is the same: `thin(material, share)` in `tools/model_file.h`, 0.25 to 0.35 (umbrellas, awnings, washing); the scene checks know which names must have it (`check_cloth`, `--catch lids`, `ghost`).
- **Round things from few triangles** (book, same title; `roundness.*`, `find_rise.*`): on coarse meshes that the sun grazes, its rays start from the smooth surface that the corner normals describe, in all renderers. Only rays to the sun; nothing where the sun stands 30 degrees above the triangle or a corner
  leans by 45. Which meshes are coarse is decided once when a scene is loaded (`is_coarse`: over a quarter of it 0.75 mm higher; a line in the log; `test_roundness look <file.gltf>` prints the heights); a scene without one, and a night without a sun, do not start the pass; `round=0`, set from the start, switches all of it off. In real time surfaces after a bounce stay as they were.
  Corners and normals come from the vertices of this frame, never from the table of triangles. Mistakes 780-785, 21 of the reference on the processor. Tests: `roundness_on_cpu`, `reference_exact_round*`, reference scene `round`, `waiting_gpu_round_*`. Normals that do not belong to the shape, as our people have since their folds, keep small dark
  pieces.
- **The fourth number of the HDR image** says between the G-buffer and the light what kind of surface a pixel shows: ordinary, coarse, a leaf or something bare, glass. Written and read by `surface_mark.slang` alone; ask only where a surface is. Test: `roundness_on_cpu`.
- **Air before far things** (book, "Air before the hills"): always with `time_of_day`, off with `--set air=0` (`air_near.slang`); `haze` is how much; it lies under the same clouds as the sky (`open` in `air_near`). In real time it lies on the way from the eye and on the next one, from a mirror to what it shows. Mistakes 540, 541, 543, 683, 1000. Tests: `air_gpu_*`.
- **Shadows of clouds on the land** (book, "Clouds in the picture of the sky"): `--set cloud_shadows=1` (off; on in `show land`), a map from above, 0.1 ms (`clouds_shade`, `cloud_shade.slang`). Without it the sun is everywhere as bright as for the camera. Mistake 542.
- `scripts/dev.sh gpu cmake -DBASE=build/before -P scripts/same-frames.cmake`: the same question for the whole renderer on the card, Ray Reconstruction, people, open land and settings that change on the way included; 20 short runs, two minutes. Before the
  change: `mkdir build/before; cp -a build/linux-release/{vkplay,shaders,*.so.*} build/before/`. Built from `git archive` instead: unpack with `tar -x -m`, else the files are older than the last objects and nothing is compiled (2026-12-26: a wrong DIFFERENT in `town`). Use it for anything that shall change nothing, above all when code moves.
- With rain: `pane_drops` (1), drops that sit and run on window panes within 3.2 m, drawn after the upscaler (`pane_drops.*`, `pane_water.slang`; mistakes 300-305);
  `drips` (1), strings of drops from edges, found when the scene is loaded (`drips.*`, drawn in the pass "rain"; mistakes 310-314, 440). 0.10 to 0.18 ms and 0.06 to 0.09 ms on the
  RTX 3080 (`python tools/measure/water.py time`). Still water for tests: `streaks=0 splashes=0 drips=0 pane_drops=0`.
- `ModelFile::tangents`: for large parts with a normal map say which way the picture runs, or everybody waits for them when the file opens.
- In shaders `pointer - 5 * unsigned` reads 17 GB further on: count from the beginning of the table.
- In shaders never `%` with a number that may be negative: cards differ, and the tests on the processor do not see it.
- Slang: `S s = {}` leaves members that are not public unset if others are public. Set them one by one.
- `--late` (with `--screenshot`): each frame is sent only when the next one is recorded, and the picture
  must stay the same. Shows memory that two frames in flight share by mistake.
- Animated glTF files move by themselves, rigid things and skins; `animate` is the speed, `time` holds
  the clock for a picture, `animation=N` chooses which one plays. `refits=N`: refits between two builds
  of what bends and of the top level (120). What bends is built with `PREFER_FAST_BUILD`: its refits take a third to half of the time. The lane exists still (`night_alley.gltf`), with wind (`_moving`) and with somebody
  who walks through it every 30 s (`_walker`). Mistakes 100-109 (moving), 160-165 (skins), 170, 171.
- **The real person** in the lane comes from Microsoft's Rocketbox (MIT) and is never committed: `scripts/dev.sh person` (or `cmake -P scripts/fetch-person.cmake`
  after a release build; 77 MB, seven minutes) writes `assets/downloaded/night_alley_person`, and `show` takes him from then on. Run it again after changes to the lane's or the town's files (until then `show` leaves him out and says so) and to
  `tools/night_alley/person_walks.cpp`, `oilskin.cpp`, `tools/person.*` or `tools/cloth*`, and look at him from several sides: a sleeve that had slipped off passed every check. His steps alone:
  `make_night_alley --person <files> <lane> <out> walk=1`, 0.2 s. Tests that need him are disabled where he was not there when CMake ran. Mistakes 320-327.
  His raincoat is cut too large on purpose, since folds are cloth that finds no room (`looser_at` in `oilskin.cpp`); it falls with `fine=0.011`, is drawn with `step=0.0165`, and the difference goes into the normal map. `falls=5` lets it fall for 5 s only, for trying things.
  Look at him over all 30 s: a hood that slipped showed only after 20. Mistakes 631-635. Tests: `cloth`, `oilskin`.
- **People in the streets** (book, "A street full of people"): `--set people=1` (off) puts those of `people.txt` beside the model into it: 70 people by day, 60 by rain, and two cats in the town (`people.*`, `people_join.cpp`; the format stands in `people.h`). All they do
  follows from the clock; each foot keeps to prints that are worked out when the scene is loaded. About 0.5 ms in the long street at `quality=3`, 0.02 where nobody is, some 330 MiB. Whoever cannot be noticed is not bent (`unwatched.*`: out of the picture, its
  puddles and its sun shadows, and over 20 m away); `bend_unseen=1` bends all, as the reference does. Mistakes 560-563, 567. The people are Rocketbox's again and never committed:
  `scripts/dev.sh people` (3 GB, also makes the lane's person; whoever has the older cast sees fewer people and one line that says so) writes `assets/downloaded/people` and `town_person`; without them only our own cats (`assets/models/cat`, by `make_cat`) are there. The town's `people.txt` is written by `tools/people/street.py` (`plan`: who begins when; `cast`: who has which body, no face twice in sight), **never by hand**. After a change: write, plan, `check_people ... ground=`, `check_people ... pairs=`, cast,
  `check_people <scene> seconds=500` (sliding soles, jumps, walls, each other; also `rain=1`, `from=x,y,z`, `standing=N`), then `dev.sh people` again, since `town_person` holds a copy. The engine finds joints by name (`foot_...`, `hand_left`, `arm_...`); materials ending in
  ` clothes` or ` fur` take the tint, ` clothes wet` is for `drenched`. Mistakes 480-484. Mistakes 900-904. Tests: `people*`, `trails_gpu_cats_*`, `cat_is_what_is_written`.
- **People go round whoever stands in their way** (book, "Somebody in the way"): `--set make_way=1` (off, on in `show` where there are people): they notice the camera of somebody on foot, swing out, wait, step aside or back, and catch up (`going_round.*`: the header says what happens when). Where there is room says `free_ground.png` beside
  the model (`free_ground.*`); after a change to what stands on the ground: `check_people <town.gltf> ground=<free_ground.png>` (test `people_town_dry` notices). Mistakes 905-909. Tests: `going_round`, `people_town_standing*`, `people_gpu_way*`.
- **Small round mirrors** (book, "Looking through mirrors"; `spread.slang`): `--set shine_spread=1` (off; on in `show`), only with `renderer=2`: what is smooth, bent both ways and as small as a few pixels, such as an eye, counts as rougher by as much as its normal turns within a pixel that is *shown*. Without it lamps flash in eyes
  (Philipp saw it: "his left pupil flickered"). Flat things and pipes keep their bits. The turning comes from the corner normals, not from normal maps. Tests: `spread_on_cpu`, `shine_gpu_*`, scene `reference/eyes`.
- **Faces** (book, "Faces that live"): whoever walks was recorded with a still face and borrows that of `idle_neutral_05`, each at another moment (`Loan` in `people.h`); which recordings blink is found out when the cast is loaded. `--set glances=1` (off): within 4 m and in front of somebody
  the eyes come to the camera for 1 to 1.8 s, the head 0.2 s later (`glances.*`). That follows from the clock and the way of the camera, and rests while the clock stands. Joints are found by the library's names (`Head`, `LEye`, `LEyeBlinkTop`). `check_people <scene> only_faces=1` counts lids that meet and walks
  around everybody. Mistakes 620-625. Tests: `glances`, `people_faces_*`, `people_gpu_glance*`. Films of people at 1.5 m: `python3 tools/films/faces.py film <name> [A B C D] [-- setting=value]` (Linux, outside the container; `blind` mixes them up). `tools/people/cycles_face.py` puts the same heads into Blender:
  what would a better eye or skin bring? Ask that before building it. **Hair** does not mirror: `tools/people/hair.*` finds it in the photograph of a head and gives it a `bare` material; who wears a painted cap stands in the list in `tools/people/main.cpp`. Women hold umbrellas with a bent wrist (`hold_beside`);
  `check_people <scene> seconds=500 only_held=1` measures how close somebody's umbrella comes to them. After changes in `tools/people` make the people anew (`scripts/dev.sh people`). Mistakes 626-629.
  **Clothes** (book, "Clothes with folds"): `make_people` gives them folds in the shape, from the heights of their relief (`tools/people/relief.*`, `folds.*`); normals and pictures stay. After adding a body look for WARNING in its output; whose legs are bare stands in the list in `main.cpp`.
  `make_people <rocketbox> none folds=all|<body>` only checks. Mistakes 636-640. Tests: `people_folds*` (those over all movements take 3 to 4 minutes each). `kBareInShader`: things that mirror nothing but no leaves (hair in a street), a cheaper shader than that for leaves; mistake 630, reference scene `bare`.
- `--set moving_shadows=1` (`renderer=2`, off): shadows of things that leave their place (over 0.5 m) are kept apart from the light that is
  remembered for long (`moving_shadows.*`), so they are 3 to 4 frames late instead of 10 to 11, with every upscaler. +0.37 ms on the RTX 3080. `moving_frames` (8),
  `moving_passes` (3), `moving_softness`; view 18 shows what is left of the light. It stays off: Philipp could not tell the two films apart. Mistakes 220-225. Tests: `moving_shadows_*`, `trails_gpu_shadow_*`.
- `trails_gpu_*` ask whether things that move leave trails; `cmake -P scripts/measure-moving.cmake`
  (`-DSKINS=1`) measures what movement costs: 0.06 ms for 20 things, 0.10 ms for one figure, 0.37 ms for 50.
- `realtime_on_cpu --noise N` measures noise, flicker and swim without a GPU or a reference, `--film <folder>` keeps both films for
  `tools/films/noise.py` (how much of the noise an eye sees, and where; test `film_on_cpu`, mistakes 290-294),
  `--paths N` tells what perfect light would bring. Look at the court **and** the lane: a saving
  that was harmless in one doubled the swimming in the other.
- `rt_mirrors` (1): smooth surfaces (roughness up to 0.1, `mirrors.slang`) are looked
  through, so the filter works on the light of what is seen in them; `rt_mirror_blur`
  (16) is the number of looks aside for their softness, each the mean of the area it stands for (mistakes 177, 178). Off with `rt_sum=1` and with Ray
  Reconstruction, whose picture they made worse.
- Its shaders also run without a GPU: `realtime_on_cpu` (options at the top of
  its source; `ctest -R "^realtime_cpu_|^denoiser_on_cpu$"`). Judge the filter
  with `--fov 11`: small pictures of a wide view have unrelated normals from
  pixel to pixel. Time per pass: `cmake -P scripts/measure-realtime.cmake`;
  pictures beside the reference: `scripts/realtime-pictures.cmake`.
- `--set upscaler=N`: 0 none, 1 our own TAA with `scale` (render size,
  0.25-1), 2 DLSS with `quality` 0-4 (DLAA, quality, balanced, performance,
  ultra performance); without DLSS our own takes over and the log says why.
  `render_lines=N` (0): so many lines instead of what `quality` says, for 2 and 3, at least a third of the output's (`upscaler_set_up`). NVIDIA names no such sizes, but its library takes them; if a later one refuses, the next larger mode takes over with a warning. Of `quality` and `render_lines` the later one counts.
  3 DLSS Ray Reconstruction: denoises and enlarges in one, for `renderer=1` with
  one fresh path per pixel and frame. `reflections` (2): what it is told of mirrors: 0 nothing, 1 how far away
  things are, 2 depth and motion of the image in smooth mirrors, motion vectors for mirrored light elsewhere (mistakes 250, 251). Measured 2026-12-22, dyer's court, 1920x1080 output, `fast=1`:
  quality=1 15.2 ms, quality=3 9.2 ms; with `fast_roulette=1` as well 12.9 to
  13.6 and 8.0 to 8.4 ms. Only 1.5 ms are left at quality=1.
  `mip_bias` is added on top. Mistakes 40-48 belong to motion and TAA.
- `--benchmark <file.json>` renders without a window and reports GPU time
  per pass (release build!). Compare with
  `cmake -DBASELINE=benchmarks/<x>.json -DRESULT=<file> -P scripts/benchmark-compare.cmake`.
  Baseline: Sponza 1920x1080, 1.25 ms on the RTX 2000 Ada, shadow rays included.
- Each test runs in `build/<preset>/test-out/runs/<name>`.
- **Every scene has a limit in milliseconds** (Philipp, 2026-12-26: 60 frames a second at least, 100 as the goal on the RTX 3080, whose monitor has 2560x1440): `scripts/dev.sh gpu python3 -B tools/measure/limits.py` before a push, about a minute. Above it: first a saving, then the push. After a saving write the new time into it; limits only go down.
  Measured on 2026-12-27 with `render_lines=540`: lane 6.4 ms, town 7.2, town by day 6.9, land 7.5, world 7.0 at 2560x1440. The evening before, `quality=3`: 10.0 to 11.3 ms there, 5.8 to 7.1 at 1920x1080. Ray Reconstruction takes 0.23 ms + 0.28 for each million pixels of the output + 3.6 for each million that are rendered (within 7 % at both sizes and `quality` 1 and 3): **the rendered pixels cost, the output hardly does.** What a feature costs is told at both sizes.
- `--pace <n>` measures how evenly frames reach a real window, `--trace
  <file>` records the controls. GPU time alone says nothing about that.
  The number that counts for Philipp is his own screen (2560x1440, 170 Hz, variable refresh): `scripts/dev.sh show town --fullscreen --pace 600`. It needs the desktop unlocked, so it is his to start. Never write a time that belongs to one screen into the frame loop: ask for its refresh rate (`pictures_in_line`).
- `--scene <name>` picks the scene; the default is the first in
  `src/scenes/scenes.cpp` (currently `shapes`).
- `--camera x,y,z,yaw,pitch` places the camera (metres, degrees). Look at
  a scene from several sides before calling it right. The UI panel shows
  the current pose in the same form, so Philipp can hand over a view.
- `--path <rule>` moves the camera by the same amount every frame of a
  screenshot or benchmark (`orbit:0.3,4`, `move:x,y,z`, `turn:1`, or a jump:
  `cut:7,x,y,z,yaw,pitch`); see `src/base/camera_path.h`.
- `--flight <file>` flies the camera through poses: lines `seconds x y z yaw pitch`, `#`
  comments, the first at 0. In a window it repeats until keys or the mouse take over; F2
  starts it again. `--record` saves the last frames of a run: judge anything that
  moves by such films, not by one picture.
- `tools/films/films.py` films clips of the dyer's court (or `--scene lane`) and compares them with
  the reference frame by frame. `truth` makes that: 60 pictures a clip, 13 minutes on an RTX 3080, goes on where it was
  stopped; `--again` whenever materials or a scene change. `judge` prints `swim` (patches that change from frame to frame, on the screen) and
  `seen` (all wrong changes within a second as an eye sees them that follows the wall, 1 = just visible). **Trust `seen`** when the camera moves:
  there swim measures mostly errors that stick to the wall. Measure before and after any change to sampling or denoising; differences of a few
  per cent need several seeds. Test `eye_on_cpu`, mistakes 270-277. Its unit is that of a laboratory. Philipp's own limit lies between 11.5 and 15.8 (blind test in the passage of the court, 2026-12-23: the truth and Ray Reconstruction
  "looked fine", all with our own denoiser "completely weird with random colored blinking lights" on the glazed tiles); a difference of 6.9 between two films was not noticed.
- **Before building against a fault, film how the picture would look without it**, beside today's. If nobody can tell them apart, do not build it.
- **On foot** (book, "On foot"): `--on-foot` (in `show`) walks instead of flying; `--walk <file>`, written like a flight, is a script for somebody who walks; `--path walk:right,forward[,turn]` or `run:` holds keys. The card answers 490 rays a frame, two frames late (`world_rays.*`, 0.014 ms, none
  while one flies or takes pictures); `walker.*` is arithmetic without Vulkan. `check_walk <scene> [minutes= seed= people=1 walk=<file> break=N]` sends walkers through a scene by chance: after a change to `walker.cpp` seeds 1 to 3 with `minutes=120` in lane, court and town, since every serious fault
  was found there and none by the tests of shapes. `"extras": {"soft": 1}` in a glTF material: one walks through it; without a word that is so for whatever has holes. Panes are walls, water is not. Mistakes 580-589. Tests: `walker`, `walk_*`, `world_rays_gpu_*`, `on_foot_gpu_*`, `keys_selftest`.
- `--ui` draws the UI panel in a screenshot too (off by default, so image
  tests see the scene alone).
- `--assets <dir>` overrides the assets folder (default: `assets` beside
  the executable, then the source tree's).
- Exit codes: `0` ok, `1` runtime failure, `2` bad command line,
  `3` validation errors were reported. Treat `3` as a failed run. A mistake found while a frame is recorded ends with `1`: that frame is not sent.
- **`--validate-shaders`** also finds missing barriers between compute passes; `--validate` never sees them (nor does either of them in buffers behind addresses). Use it whenever a barrier changes.
  Tests `waiting_gpu_*`, mistake 341.
- Validation (Debug builds, or `--validate`) includes synchronisation
  validation. `--inject-error validation|sync|many` commits a deliberate offence
  to prove the chain still ends in exit code 3; two tests rely on it.
- `--inject-error memory` lets every buffer and image fail in frames 3 to 5; a frame
  that cannot be drawn is black, the run goes on and ends with exit code 1.
  `break=49`: NVIDIA's upscaler refuses. `--inject-error resize`: the window changes its size at every page before the first picture.
- Each run writes `vkplay.log` into the working directory. Validation
  messages are prefixed `vulkan:`.
- One kind of validation error is logged but not counted: synchronisation inside
  NVIDIA's library, on its own images (`validation_is_vendors_own`).
- Set `DISABLE_VULKAN_OBS_CAPTURE=1` to silence the OBS layer's loader
  warnings (the tests do this).
- A fresh machine: `scripts/setup-toolchain.ps1` (needs UAC, Visual Studio closed).
- Interactive controls: hold the right mouse button to look, W A S D move, F switches between walking and flying. On foot Shift runs, Space jumps, C kneels;
  flying E / Q go up and down, Shift 4x, mouse wheel changes speed. L is a torch. F1 hides the
  panel, F2 starts a flight again, F11 (`--fullscreen` at the start) takes all of the screen, on Wayland always the fastest one, Esc closes. Never start the interactive mode yourself: it does
  not end by itself.

## Two halves

`src/base` is the foundation and the engine in embryo. It owns the window,
the GPU context, the swapchain, synchronisation, the camera, the UI,
screenshots and the self-test, plus the reusable GPU helpers (buffers,
images and textures, meshes, pipelines). It knows nothing about any scene.
`src/scenes` is the project side: one folder per scene, each with its own
code, shaders and tests. `src/main.cpp` looks the scene up by name and
hands it to `app_run`.

A scene implements `Scene` (`src/base/scene.h`):

- `create(gpu, init)`: pipelines and resources; `init` has the target
  format and the assets folder.
- `resize(gpu, extent)`: after `create` and on every size change, GPU idle.
  The place for a depth buffer.
- `draw(frame)`: each frame it gets a command buffer, the display image as
  a colour attachment (layout `COLOR_ATTACHMENT_OPTIMAL`, contents
  undefined; it must fill all of it), the camera matrices, `dt`, and the
  frame slot (per-frame GPU data must exist once per slot).
- `ui()`: its own ImGui widgets inside the base's panel; `set()`: the same
  settings by name.
- `answers_rays()`, `answers(slot)` and `SceneFrame::rays`: questions of the program about the scene, at most 512 rays a frame, answered when the frame is done.
- Time its passes with `gpu_timer_begin/end(frame.timers, ...)`.
- `start_pose()`: where the camera starts (asked after `create`).
- `destroy(gpu)`.

The foundation does the barriers around `draw`, draws the UI over the
result, blits the image to the window and reads it back for screenshots.

Adding a scene `foo`:

1. `src/scenes/foo/` with `foo_scene.{h,cpp}` (a `make_foo_scene()`
   factory), its `.slang` shaders, an image check, and a `CMakeLists.txt`
   modelled on `src/scenes/shapes/CMakeLists.txt`.
2. `add_subdirectory(foo)` in `src/scenes/CMakeLists.txt`.
3. One entry in `src/scenes/scenes.cpp`.

Anything two scenes need goes into `src/base`, not from one scene into
another. A capability enters `src/base` when a scene first needs it, as a
small module (plain structs, free functions); no structure ahead of need.

## Conventions

- Right-handed world, +Y up, metres. Yaw 0 looks along -Z; positive yaw
  turns left, positive pitch looks up; degrees. (glTF's conventions.)
- Depth is reversed: near plane = 1, infinitely far = 0, no far plane,
  near 0.1 m, `D32_SFLOAT`, clear 0, compare `GREATER_OR_EQUAL`.
- The projection matrix carries Vulkan's Y flip; viewports have positive
  height.
- Meshes are counter-clockwise seen from outside; pipelines cull back
  faces with `FRONT_FACE_COUNTER_CLOCKWISE`. Texture coordinate (0, 0) is
  the image's top-left corner.
- Shading normals go through `seen_normal` (`pbr.slang`), once per way to a surface. After changing it remake
  the references `bumps`, `relief`, `sheet` and all film truths.
- Shaders read vertices, objects and materials only through the functions of
  `scene_data.slang`; normal maps through `normal_from_map` (z is not stored).
- Colour textures are BC7 sRGB (small ones stay `R8G8B8A8_SRGB`) with a full mip chain; shaders
  compute in linear light; the display image encodes on write.
- GLM matrices are copied to shaders unchanged: `slangc` runs with
  `-matrix-layout-column-major`, shaders write `mul(M, v)`.
- Motion vectors: previous minus current position in render pixels, y down,
  without jitter, from camera-relative positions. Passes before the upscaler
  work at render size with a jittered projection; use `view.ahead`, not
  `view.forward`, as the viewing direction. Jitter restarts after a cut.
- History alternates per frame, not per frame slot.
- Scenes light in HDR (`kHdrFormat`) and end with `tonemap_draw`.
- Materials, instances, vertices are read through buffer addresses;
  textures come from one table by number, 0 = white / none.
- The model scene rasterizes a G-buffer (`gbuffer.*`, read only through
  `load_surface`), lights it in a compute shader, then tone-maps. A hit's
  custom index + geometry index is the `GpuInstance` that was hit.
- The material maths is `shaders/pbr.slang`, tested by `gpu_pbr`; change it
  only together with that test (reference, reciprocity, furnace).
- Uniform structs shared between C++ and Slang contain only `float4` and
  `float4x4` members, so no padding rules are involved.
- A SPIR-V capability the shader compiler introduces must be enabled as a
  device feature in `gpu.cpp`; validation names it.
- Do not name anything `near` or `far`: `windows.h` defines them as macros.

## Rules

- Vulkan 1.4 is the floor: dynamic rendering and synchronization2 only. No
  render passes, framebuffers or fallbacks for older drivers.
- Plain Vulkan C API through `volk`. No vk-bootstrap, no vulkan.hpp, no
  engine frameworks. Our own helpers stay small and readable.
- C++20, MSVC, CMake + Ninja. Third-party code via `FetchContent` at pinned
  versions (see `CMakeLists.txt`). `volk`'s tag follows the installed SDK.
- Includes are written from `src/`: `"base/gpu.h"`, `"scenes/scenes.h"`.
- Shaders are Slang, next to the scene that uses them, compiled by `slangc`
  at build time to `<exe dir>/shaders/<name>.spv` (file names must be unique
  across scenes); entry points keep their names. Load with `shader_load`.
- A deliberate mistake must be seen to change the picture before its test counts, and a repair needs two
  tests: that it repairs, and that it leaves alone what was not broken.
- Test first: add the failing test (CTest entry, unit test or image check),
  watch it fail, then implement.
- Image checks assert colours at world points and find the pixels with the
  renderer's own camera maths (see `src/scenes/shapes/check_shapes.cpp`).
  When a check fails, look at the PNG before changing code: the test may
  be the one that is wrong. A new shading feature needs an object in the
  test scene (`tools/make_test_model.cpp`) that shows it; break the feature
  on purpose once and see the test fail.
- Limits of what files may ask for: 1024 levels of nodes, 16384 pixels a side, movements of 600 s, joints 1000 m away, ways of 10 km, 100 m/s. More is refused with a sentence.
- Files from outside (models, images) are untrusted: check ranges before
  reading, never let an exception leave a thread, use `path_text` and
  `read_file` from `platform.h` instead of `path.string()`.
- Third-party interfaces that change between releases (Dear ImGui's
  backends above all): read the header of the pinned version before
  writing against it.
- Nothing may wait for keyboard input; every run Claude starts must end by
  itself.
- Commit locally as each step works. The remote is
  `origin` = https://github.com/thecherry94/vkplay (public). Philipp gave standing
  permission on 2026-12-22 to push "when it warrants it. Like when finishing
  a larger task or module": tested work, never half-finished states, and
  nothing the rules on models, pictures and licences keep out.

## The book

Philipp wants a book that teaches every technique, generated later from
`docs/book`. The sources are written while the code is written:

- One folder per roadmap step, one Markdown chapter per technique, listed
  in `docs/book/toc.md`. Format and rules: `docs/book/README.md`.
- Fixed sections: Why, The idea, The details, In our code, Checking it,
  What went wrong, Further reading.
- Chapters never paste code. They refer to it: `{{code: path#region}}`
  (between `// book-begin: region` and `// book-end: region` in the
  source), `{{file: path}}`, `{{figure: figures/x.png}}`. The test
  `book_references` fails when a reference does not resolve; moving code
  means moving its markers in the same commit.
- Figures are screenshots made by the program; the chapter gives the
  command. What no screenshot can show is a diagram,
  `{{diagram: diagrams/x.svg}}`: calculated, not sketched, in the one
  visual language `docs/book/README.md` describes
  (`tools/book/make_diagrams.py`).
- Write the chapter in the same task as the code. Put real mistakes into
  *What went wrong* in the same commit as the fix, with the numbers seen.
- `scripts/book.ps1 -Open` builds the readable book into `build/book`
  (`tools/book/build_book.py`, Python only); broken references stop it.
  New figures and diagrams get a caption in `docs/book/captions.md`.
- Check every number a chapter states against a measurement or a
  calculation before committing it.

## Layout

| Path | What |
|------|------|
| `src/main.cpp` | Parse options, pick the scene, call `app_run` |
| `src/base/app.*` | Window, main loop, camera input, screenshot mode |
| `src/base/presenter.*` | Per-frame command buffers and sync; acquire → record → blit → present |
| `src/base/headless.*` | The frame loop without a window (screenshots, benchmarks) |
| `src/base/gpu_timers.*`, `benchmark.*` | GPU time per pass; statistics and JSON |
| `src/base/swapchain.*` | Create / recreate / destroy the swapchain |
| `src/base/display_image.*` | The offscreen image scenes draw into (`R8G8B8A8_SRGB`, plus an UNORM view for the UI), pixel read-back |
| `src/base/scene.h` | The `Scene` interface, `SceneInit`, `SceneFrame` |
| `src/base/camera.*` | Pose, view and projection matrices, pose as text, fly controller (pure maths) |
| `src/base/gpu.*` | Instance, validation, GPU selection, device, queue, VMA allocator, `gpu_run_commands` |
| `src/base/pipeline.*` | `graphics_pipeline_create` from a short description |
| `src/base/buffer.*` | GPU buffers, staging upload, uniform writes |
| `src/base/image.*` | Images (depth buffers), textures with mip chain, the sampler |
| `src/base/mesh.h`, `mesh_data.cpp`, `mesh_gpu.cpp` | Vertex layout, generators (cube, sphere, plane), upload and draw |
| `src/base/model_data.*`, `gltf_*` | glTF file → plain CPU data (cgltf). `model_data.cpp` has the order of the steps, `gltf_loader.h` says which file does which |
| `src/base/tangents.*`, `load_warnings.*` | MikkTSpace and averaged tangents; one warning per kind and file |
| `src/base/vertex_pack.*` | Vertices as the GPU gets them, positions first |
| `src/base/texture_bake.*`, `texture_cache.*`, `texture_image.*` | Mip levels by meaning, BC4/5/7, KTX2 files in `build/texture-cache` (may be deleted any time). Raise `kBakeVersion` in `gltf_pictures.cpp` when the same picture leads to other bytes |
| `src/base/meshes.*`, `arrival.*`, `room.*`, `beside.*` | Meshes that arrive while the scene runs; work for the second queue |
| `src/base/comings*` | Things that come and go while the scene runs: places, handles, one change for everybody |
| `src/base/texture_wishes.*`, `texture_stream*` | Textures that get finer and coarser while one walks |
| `src/base/upload.*`, `upload_plan.*`, `share_work.h` | The staging ring and its checks; work spread over all cores |
| `src/base/model.*`, `texture_table.*` | That data on the GPU; the one table of all textures |
| `src/base/pipeline_batch.*`, `texture_finisher.*`, `blocks/bc4.*` | Pipelines made side by side; textures compressed while the scene is already shown; BC4 and BC5 |
| `src/base/accel.*`, `accel_plan.*` | Acceleration structures; their CPU-side checks |
| `src/base/gbuffer.*` | The G-buffer |
| `src/base/pathtracer.*` | The reference path tracer: sum of samples, limits per frame and dispatch |
| `src/base/path_scene.h` | `PathScene` and `PathLight`: what every pass that sends rays is told |
| `src/base/realtime_paths.*`, `material_split.slang` | Real-time paths: the noisy images (documented in the header, Ray Reconstruction reads them too), limits, putting the picture together |
| `src/base/denoiser.*` | Our denoiser; tested on a calculated world in `tests/denoiser` |
| `src/base/text_lines.*` | The small text files beside a model, line by line: words and numbers within limits |
| `src/base/layouts.*` | Descriptor sets and pipeline layouts in one line, the entries of push descriptors, the scene for rays among them |
| `src/base/compute_images.*` | Binding images to a compute pass, the barrier between two passes (`memory_barrier` between any stages: `vk_util.h`) |
| `src/base/fast_paths.*`, `compact_triangles.*`, `opacity.*` | Faster ways to trace paths, for any path tracer: the switches and how to use them (`fast_paths.h`), triangles in one piece, opacity micromaps |
| `src/base/environment.*`, `sky_seen.slang` | Light from the surroundings: photograph or computed sky, with sampling tables; the sky as eyes see it, finer than for light |
| `src/base/motion.*`, `taa.*`, `tests/test_taa*` | Motion vectors and jitter; our temporal anti-aliasing with upscaling |
| `src/base/camera_path.*` | The scripted camera (`--path`) |
| `src/base/walker.*`, `world_rays.*`, `world_ray.h` | Somebody on foot, pure arithmetic; what it asks the card about the scene. `tools/check_walk.cpp`, `felt_scene.*`: the same on the processor |
| `src/base/frustum.*` | Skipping objects out of view |
| `src/base/dlss_rr.*`, `ngx.*`, `guides.*` | DLSS Ray Reconstruction (optional, `VKPLAY_DLSS_RR`); what it shares with DLSS; the pictures that guide it |
| `src/base/upscaler.*`, `dlss.*` | The interface of all upscalers; NVIDIA DLSS (optional, `VKPLAY_DLSS`; notes: `docs/superpowers/research/dlss-notes.md`) |
| `src/base/tonemap.*`, `compute.*` | HDR → display; compute pipelines |
| `src/base/shaders/` | Slang modules shared by scenes (`pbr`, `pbr_sample`, `random`, `sky`, `environment`, `scene_data`, `gbuffer`, `raytrace`, `path_surface`, `sun_ray`), `pathtrace` and `tonemap` |
| `src/base/reference/` | Path tracer on the CPU (double precision, no shared code with the shaders), scenes with exact answers, comparison by standard errors, of the worst region and of how all are spread; program `reference` (its mistake 270 is not that of the films) |
| `src/base/pfm.*`, `hdr_readback.*` | Pictures in linear light: files, and out of the GPU |
| `tests/references/` | Its committed pictures; made by `scripts/make-references.cmake` |
| `src/base/light_list.*`, `lights.slang` | Everything that glows, tables to choose from it, regions |
| `src/base/bloom.*`, `auto_exposure.*`, `night_sky.*` | The glow of a lens, an eye that adapts, a calculated night |
| `src/base/local_tone.*`, `gt7_tone.slang` | Tone by area: a sky and a meadow in one picture; a curve for the last step |
| `src/base/air.*`, `day_sky.*`, `clouds.*`, `tools/sky/` | What air does to sunlight; the sky of an hour with sun, moon and land; clouds; the programs its numbers come from |
| `src/base/fog.*`, `fog_medium.slang`, `fog_lamps.slang` | Fog lit by sun, sky and lamps |
| `src/base/animation.*`, `moving.*` | Keyframes; moving things in the acceleration structure and the buffers. Moving instances come last, bent ones at the very end |
| `src/base/people.*`, `people_join.cpp` | Who walks through a scene: a text file, recorded movements, footprints; their bodies become part of the model |
| `src/base/skin.*`, `skinning.*`, `skin.slang` | Skins: data, arithmetic and checks; the pass that bends the vertices in place. `accel_bend` refits their structures |
| `src/base/glances.*` | Faces that look at whoever comes close |
| `src/base/unwatched.*` | Who need not be bent in this frame, because nobody could notice |
| `src/base/moving_shadows.*` | Shadows of moving things apart from the rest: their share of the light, calm by its own short memory, laid over the finished picture |
| `src/base/panes.*`, `glass.slang`, `pane_sheets.slang` | Thin glass: where panes are on the screen and in the world, what they mirror and let through |
| `src/base/water.*`, `water.slang`, `water_light.slang`, `clear*.slang`, `guides_clear.slang` | A pool one looks into, and solid glass: waves, foam, the sun's pattern; the pass for their pixels; what Ray Reconstruction is told of them |
| `src/base/model_copies.*`, `src/scenes/model/gbuffer_rays.*`, `traced.slang`, `visible_surface.slang` | One model many times; the G-buffer by view rays; what both ways to a visible surface share |
| `src/base/steam.*`, `air_light.slang` | Steam; the light it shares with the fog |
| `src/base/particles.*`, `flames.slang`, `sparks.slang`, `wind.*` | Fire, sparks and failing signs over the finished picture, and as lamps; gusts |
| `src/base/sway.*`, `gust.slang`, `bend.slang` | Wind over land: things that lean by their matrix, shared meshes that are bent |
| `src/base/model_places.*` | A node that places its mesh many times |
| `src/base/world_file.*`, `tools/land/world.cpp`, `tools/check_world.cpp` | Several models as one world; the sites, roads and rims for quarters of the town in the land; a check of where the town ends |
| `src/base/rain.*`, `rain_map.*`, `rain_rings.slang` | Rain, where it falls, rings on puddles, splashes |
| `src/base/pane_drops.*`, `pane_water.slang`, `drips.*` | Rain on window panes; water that drips from edges |
| `src/base/rain_rooms.*` | Which squares under a roof a gust can reach; used once, by `rain_map_build` |
| `src/base/ages.*`, `ages_data.h`, `aged.slang` | What age does to surfaces: the ground along the foot of things, marks in a grid, the look |
| `src/base/roundness.*`, `roundness.slang`, `find_rise.*`, `surface_mark.slang` | Round things from few triangles: how far the smooth surface lies above, which meshes need it, the pass that notes it for the light; what the marks of the G-buffer mean |
| `src/base/shaders/wet.slang` | What rain makes of a surface; where it is wet comes from `rain_map.*` (height, distance to the edge of a roof, distance to a kerb) |
| `tools/run/`, `tools/films/showreel.py` | One program on the card at a time, all tests in two commands; the film of our scenes |
| `src/base/ui.*` | Dear ImGui: setup, the base panel, drawing over the scene |
| `src/base/assets.*` | Finding the assets folder and files in it |
| `src/base/shader.*`, `vk_util.*` | `shader_load`; `image_barrier`, `set_viewport_scissor` |
| `src/base/selftest.*` | The `--selftest` script |
| `src/base/options.*`, `log.*`, `image_io.*`, `platform.*` | Command line, logging, PNG/JPEG reading and PNG writing, executable directory |
| `src/base/tests/` | Unit tests, and GPU tests of the material and tone-map shaders |
| `src/scenes/scenes.*` | The list of scenes by name; the first is the default |
| `src/scenes/shapes/` | Step 1: textured cube and sphere on a checkered ground; `check_shapes.cpp`, `check_ui.cpp` |
| `src/scenes/model/` | Step 2: any glTF file with sun and computed sky; `check_model.cpp`. Begin with `draw` in `model_scene.cpp`: the story of a frame, on one page |
| `src/scenes/model/opening.*` | From the file to the first picture: what is made on other threads meanwhile, and lives until then |
| `src/scenes/model/surroundings.*` | What lights the scene from outside: photograph, computed day or night, the sky of an hour |
| `src/scenes/model/this_frame.h` | What is found out once in a frame and handed on as `const`: which kind of picture, the scene for rays, the light |
| `src/scenes/model/air_effects.*` | Fog, steam, rain, fire: which of them there are, when they show, what one needs to know of another |
| `src/scenes/model/enlarging.*` | Render size, jitter, motion, and the three upscalers: from a small picture to one of the full size |
| `src/scenes/model/raster.*`, `lighting.*`, `model_frame.h` | Drawing the G-buffer triangle by triangle (`gbuffer_rays.*`: by rays); lighting it without paths; the data of a frame that both read |
| `src/scenes/model/model_settings.*`, `model_panel.*` | Everything one can choose, a table with a line for each name; the sliders. `settings_recorded.txt`: what each name makes of odd values |
| `src/scenes/triangle/` | Step 0: one triangle; `check_triangle.cpp` |
| `assets/` | Textures (later models). `uv_grid.png` is written by `tools/make_uv_grid` |
| `benchmarks/` | Committed benchmark baselines |
| `tools/` | Small programs that produce committed files; `model_stats` (counts, load time, tangents of glTF files) |
| `assets/models/showcase/` | "The dyer's court", our own scene for pictures we may publish: `poses.txt`, `SOURCES.md`. Written by `tools/make_showcase.cpp`, checked by `check_showcase` |
| `assets/models/town/` | The quarter of a town around that lane: `poses.txt`, `flight.txt`, `walk.txt`, `SOURCES.md`; 30 MB with its figures is the limit, and 29.4 are used. `g_round_within` (`tools/mesh_builder.h`): how far from round a turned thing may be |
| `tools/land/`, `tools/check_land.cpp` | The open land: written where it is wanted, never committed |
| `assets/models/night_alley/` | "The umbrella mender's lane", our night scene: `poses.txt`, `flight.txt`, `SOURCES.md`. Written by `make_night_alley` (`tools/night_alley/`), checked by `check_night_alley`. The four files `night_alley*.gltf/.bin` belong together |
| `tools/person.*`, `cloth.*`, `cloth_joints.*` | People from FBX files, of which nothing is believed; cloth that falls while a scene is made; joints that move a skin the way it fell |
| `tools/films/` | Films against the reference, see above; `eye.py` how well an eye sees what, `follow.py` the camera taken out |
| `tools/people/`, `tools/cat/`, `check_people.cpp` | The cast from Rocketbox's files; a cat of our own with calculated movements; follows everybody and finds sliding, jumps and collisions |
| `tools/preview_model.cpp`, `ray_scene.*` | A picture of any glTF file on the CPU, for building scenes; not a reference |
| `tests/` | `run_expect.cmake` (exit code + output), `book_check.cmake`, `build_env_test.ps1` |
| `cmake/Shaders.cmake` | `vkplay_compile_shaders` |
| `cmake/Dlss.cmake` | Downloads the DLSS files (63 MB, and 48 MB for Ray Reconstruction, once, into `build/`) |
| `docs/book/` | The book's sources |
| `docs/superpowers/specs`, `plans` | Design and plan per roadmap step |

## Known gaps (not yet fixed)

From the step-0 review:

- The self-test asserts frame count and phase only, not that the swapchain
  size actually changed or that a minimised window was seen.
- `--gpu 2000` is read as an index, so it does not match the RTX 2000 by name.
- Some Vulkan results are unchecked (`vkAllocateCommandBuffers` in
  `gpu_run_commands`, begin/end command buffer).
- The swapchain falls back silently to a non-sRGB format if no sRGB one is offered.
- No `glfwSetErrorCallback`; a bad
  screenshot path is only noticed after rendering.

From step 1:

- Real keys and a real mouse are tested on Linux only, on a virtual screen (`keys_selftest`, not part of runs with `-E selftest`; F11 too); F1 and the wheel not at all. Fullscreen on Wayland and Windows was never tried.
- `texture_create` does not ask whether the format can be blitted with
  filtering (true for 8-bit sRGB on desktop GPUs; not for compressed formats).
- Nothing checks that per-frame uniform data exists once per frame slot
  (`SceneFrame::slot`): validation cannot see mapped-memory writes, and
  screenshots do not move the camera.
- `mesh_sphere`'s texture U runs right to left seen from outside (the
  cube's runs left to right); no unit test pins the U direction. Decide
  before a real texture goes on a sphere.
- The panel's frame time is wrong for its first reading and after
  un-minimising. Vulkan failures inside the UI backend are logged but do
  not fail the run.

From step 2:

- No test notices a wrong barrier on the HDR image between frames, or per-
  frame data shared between slots; validation does not see either.
- glTF, each with one warning per kind and file: vertex colours that vary
  within a primitive are ignored (constant ones go into a copy of the
  material); textures of one material that need different coordinates or
  transforms: the first wins, the others are left out; specular,
  clearcoat, sheen and the like are named but not drawn (transmission is, as thin glass);
  unlit is a black surface that glows. A file that calls such an extension
  required is refused. Indices stored sparsely are refused.
- Zero-area triangles are kept and counted (`ModelData::zero_area_triangles`,
  logged); `model_stats` shows such numbers for any file.
- Command-line paths outside the system code page do not work on Windows
  (names inside glTF files do).
- Blended materials are drawn opaque. Morph targets, more than four joints per vertex and blending of
  animations are missing; a damaged part of an animation is left out with a warning.
- Without `time_of_day` the surroundings are a formula (`sky.slang`) and are not blocked by
  anything: interiors are too bright until step 4.
- Objects hidden behind others are still drawn in small scenes (large ones use view rays instead of occlusion culling).

From the people (step 6): somebody out of the picture and over 20 m away stands still in a shop window's mirror image; nobody reacts to anybody but the camera; a painted head is a smooth ball against the light; 14 bodies for 21 people.

From motion and TAA (step 5):

- Mirror images of moving things are late with our TAA and with DLSS, which get depth and motion of the mirror itself. Ray Reconstruction
  gets those of the image; its lamps are 13 to 17 % too dark at 640x360, and leaves in front of lamps get a thin outline in puddles while one walks.
- Soft-shadow noise is the same in every frame, so TAA does not average it.

From the real-time paths (step 5):

- With our own denoiser the light of a moving lamp lags behind. Reservoirs were measured and not built: even
  perfect lamp light would hardly calm the picture (`docs/superpowers/research/restir-plan.md`).
  Lost light: 2-3 % with three surfaces per path.
- Fog: surfaces are lit as if the air were clear, light is scattered once, mirrors show none.
- Early roulette (a path lives on with twice its share of light, `LONGER_LIFE`) costs about 1 % swim.
  Once its share would save another 0.3 to 0.7 ms and cost 2 to 5 %.
- The mirror image of the sun is calculated for its centre; a sun of a size
  is not blurred by it. Hollow mirrors are followed as if they were flat.
- What a mirror shows in a second mirror, and rough metal, still get the old way: filtered
  on the surface itself.
- Under water: shade is 8 to 16 % too dark (paths are one surface shorter), and nothing throws light up at the walls.
- Our denoiser washes out dark joints between bricks. Ray Reconstruction (9.2 ms,
  ours 6.0 ms, both 960x540 to 1920x1080) and the reference keep them.
- The court is 4 % too dark on average with `renderer=2` (tests allow 5 %); how
  much of it is the three surfaces per path has not been taken apart.
- The G-buffer's 8 bits change the light of a surface by up to 1.25 %.

From step 3:

- Lamps, the sky, surfaces after a bounce and what one sees through solid glass or mirrored in water still take coarse meshes for what their triangles are; nobody has seen it.
- Soft shadows are grainy with few rays (denoising: step 5).
- Masked parts read the finest texture level along rays, the rasterizer a
  filtered one: leaf edges differ slightly.
- Solid parts are drawn depth first (`depth_first`), which saves a quarter of
  the G-buffer pass in Sponza. Do not sort by nearest box: it made things worse.
- Intel's first structure build after a driver update takes up to 40 s.

## Machines

**Home PC** (since 2026-12-23): Nobara 44, KDE on Wayland, NVIDIA RTX 3080 (10 GB; Ampere: opacity micromaps
work but are not accelerated, they cost time), 12 threads, 32 GB. Everything works, DLSS and the window included; what ran
there and what did not is in `docs/linux.md`. Heavy work on the processor: leave the desktop a core
(`VKPLAY_OPTIONS="--cpuset-cpus 1-5,7-11"`, `JOBS=10`).

**Windows laptop** (everything until 2026-12-23 was built and tested here):

Windows 11, NVIDIA RTX 2000 Ada Laptop GPU (8 GB, hardware ray tracing),
Intel Arc integrated GPU as second device. The discrete GPU is picked by
default; `--gpu <index|name>` overrides, `--list-gpus` shows both.
RenderDoc is installed for frame inspection.

## Roadmap

| Step | What | Status |
|------|------|--------|
| 0 | Toolchain, self-checking loop, triangle | done (tag `step-0-foundation`) |
| 1 | Interactive core: meshes, depth, fly camera, textures, Dear ImGui | done (tag `step-1-interactive-core`) |
| 2 | Real scenes, rasterized: glTF, physically based materials, one table of all textures, HDR rendering with tone mapping; GPU timers and a benchmark mode; screenshots without a window | done (tag `step-2-real-scenes`) |
| 3 | Ray tracing bring-up: G-buffer, acceleration structures, ray-traced shadows, checked against the rasterizer | done (tag `step-3-first-rays`) |
| 4 | Reference path tracer: slow but correct, the ground truth all real-time work is measured against | done but for the Intel GPU |
| 5 | Real-time path-traced lighting: motion vectors, reservoir resampling (ReSTIR) for lights and bounce light, denoising, temporal upscaling | most of it works: lamps, mirrors, denoising, upscaling, DLSS and Ray Reconstruction |
| 6 | Dynamic worlds: skinned animation, moving objects, per-frame acceleration structure updates, many lights, transparency, particles | begun: rigid things, lamps and skins move; fire and sparks; people in the streets |
| 7 | Scale: GPU-driven culling, meshlets and levels of detail, streaming, large open scenes | begun: a town of 219 houses with people, at about 6 ms a frame; open land with two thousand million triangles |
| 8 | Environment: sky and time of day, volumetric fog and clouds, water | begun: night sky, fog, a time of day, clouds |
| 9 | Characters and camera: skin, hair, depth of field, motion blur, bloom, HDR output | |
| beside the steps | Linux, in a Fedora container (see "Two systems") | works, also with DLSS and a window on the home PC |
| later | The rest of a game engine: gameplay, physics, audio, editor | |

From step 2 on, performance is checked the way images are: frame-time
numbers for a fixed scene, size and camera, and a regression fails. `max_at` in the JSON is the frame of the slowest reading; a single slow one some seconds after
the start is the heat of the RTX 3080 (see `dev.sh`, `heat`), not the code. So are pauses of 200 to 450 ms later on, spent in the driver with "0.0 at work" in the log: ask `clocks_event_reasons_counters.hw_thermal_slowdown` before looking for them in the code. Under load that card brakes itself from 1950 to 1665 MHz.
Target on this laptop GPU: 1080p output with at least 60 frames per second,
also with path-traced light (upscaling allowed). `src/base` is the
engine in embryo: a capability enters it when a scene first needs it.

Each step gets its own short design in `docs/superpowers/specs` before it
is built.
