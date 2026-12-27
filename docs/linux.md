# vkplay on Linux

vkplay builds and runs in a container with Fedora 45. The computer itself needs a
container tool and its graphics driver: no compiler, no Vulkan SDK. The source stays
in your folder, and so does what is built from it (`build/linux-*`).

## From an empty Nobara to the night lane (NVIDIA RTX 3080)

**1. The driver.** `nvidia-smi` lists the card. If not, install the driver with
Nobara's own driver manager first; everything below builds on it.

**2. podman, and the card for containers.** The second part is NVIDIA's
[Container Toolkit](https://docs.nvidia.com/datacenter/cloud-native/container-toolkit/latest/install-guide.html):

    sudo dnf install podman git
    curl -s -L https://nvidia.github.io/libnvidia-container/stable/rpm/nvidia-container-toolkit.repo | sudo tee /etc/yum.repos.d/nvidia-container-toolkit.repo
    sudo dnf install nvidia-container-toolkit
    sudo nvidia-ctk cdi generate --output=/etc/cdi/nvidia.yaml

The last command writes down which files and devices belong to the card. (If `/var/run/cdi/nvidia.yaml` is there already, a
service of the toolkit has done it and will do it again.) **Repeat it after
every update of the driver**: the old description names files that are gone, and then no
container starts with the card. `dev.sh` says so when it happens.

**3. The project.** The image takes ten to twenty minutes, once; the program a few more. The
very first start after that is slow, too: podman copies the image once for your user.

    git clone https://github.com/thecherry94/vkplay.git
    cd vkplay
    scripts/dev.sh check      # what is there and what is missing, in words; makes the image if there is none
    scripts/dev.sh build
    scripts/dev.sh check      # now also asks vkplay itself: it should name the RTX 3080
    scripts/dev.sh show       # the lane in the rain; also: dry, dusk, flight, still, court, court-dusk, town, town-day, land, world

Hold the right mouse button to look, W A S D to walk, Shift runs, Space jumps, C kneels.
F switches between walking and flying, L is a torch, F2 starts a flight again, F11 takes all of the screen and gives it back, Esc closes.

**4. Test models** (Sponza and others, not ours to pass on), if wanted:

    scripts/dev.sh models

The real person for the night lane (77 MB, made in about seven minutes: his coat falls as cloth); without him a simpler figure walks there:

    scripts/dev.sh person

The people of the town, and with them the one in the lane (3 GB, then up to ten minutes); without them only two cats are in its streets:

    scripts/dev.sh people

**5. Claude Code**, in the project's folder, on Nobara itself and not in the container:

    curl -fsSL https://claude.ai/install.sh | bash
    claude

It calls `scripts/dev.sh` like you do, sees the pictures in `out/`, and pushes with your
Git login. Inside the container it would need all of that handed in: your logins, and
the right to start containers, which is as good as root. This way the container holds
nothing but compilers.

Git needs to know you once: `git config --global user.name ...` and `user.email ...`; for
pushing, `sudo dnf install gh && gh auth login`.

## Every day

    scripts/dev.sh build [debug]
    scripts/dev.sh test [debug]                       # all; windows open and close by themselves
    scripts/dev.sh test [debug] -R fog                # those with "fog" in their name
    scripts/dev.sh run --scene model --screenshot out/a.png       # paths inside the project
    scripts/dev.sh run debug --validate --screenshot out/a.png
    scripts/dev.sh gpu cmake -P scripts/measure-rays.cmake        # any command that draws
    scripts/dev.sh shell                              # look around, without the card

- **One program at a time gets the card.** The others wait in line, first come, first served,
  also from another terminal or another agent. Whoever is next waits up to half an hour
  (`VKPLAY_WAIT`, in seconds), so a window left open blocks the tests. With docker the
  program on the card also goes first on the processor.
- **After each run `dev.sh` searches the kernel's log for faults of the driver**
  (`NVRM: Xid`), which is what the Windows event log is on the laptop, and during a run every
  five seconds. A fault ends the run with "THE GRAPHICS DRIVER REPORTED A FAULT": find the
  cause. Until then nothing more is drawn from this folder; `build/driver-fault` says which fault it was, and is to be
  removed once the cause is known. The same goes for a build that failed: it must succeed first.
  If it says that it cannot read the log: `sudo usermod -aG systemd-journal $USER`, and log
  in again.
- **Heat.** If the card had to halve its clock during a run because something on it was too hot, `dev.sh` says so and lets
  it rest for half a minute (`VKPLAY_REST`). Times measured in such a run are too long.
- Without a card everything can be drawn on the processor: `VKPLAY_GPU=none scripts/dev.sh test`.

## If something does not work

| `dev.sh` says, or you see | Do |
|---|---|
| no container starts with the graphics card | `sudo nvidia-ctk cdi generate --output=/etc/cdi/nvidia.yaml` |
| the same, directly after that command | `rpm -q nvidia-container-toolkit`: version 1.20.2 writes descriptions podman cannot start; update |
| the NVIDIA Container Toolkit is missing | step 2 |
| NVIDIA's Vulkan driver did not get into the container | is `/usr/share/vulkan/icd.d/nvidia_icd*.json` there on Nobara? Then describe the card again |
| no window, or an error about Wayland | `VKPLAY_WINDOW=x11 scripts/dev.sh show` |
| the picture stops for a second again and again | the same, or `scripts/dev.sh show lane --present mailbox` |
| the build is killed, or the computer crawls | too little memory for so many compilers: `JOBS=6 scripts/dev.sh build` |
| a run that was killed still has the graphics card | `podman stop vkplay-on-the-card` |
| no upscaling by DLSS | `scripts/dev.sh check` tells whether `libnvidia-ngx` is there; our own denoiser takes over |

**Docker instead of podman** works as well and is taken if both are there
(`VKPLAY_ENGINE=podman` changes that): `sudo systemctl enable --now docker`,
`sudo usermod -aG docker $USER`, log in again. Since version 28 docker reads the same
description of the card; for an older one,
`sudo nvidia-ctk runtime configure --runtime=docker && sudo systemctl restart docker`.
Do not use `--gpus all` by hand: it leaves out the file by which Vulkan finds the driver.

**AMD and Intel** need no toolkit. Mesa's drivers are in the image, `/dev/dri` is handed over.

## What git does not bring along

| What | How to get it |
|---|---|
| Test models | `scripts/dev.sh models` |
| The person in the lane | `scripts/dev.sh person`, on Windows `cmake -P scripts/fetch-person.cmake` after a release build |
| The people of the town | `scripts/dev.sh people`, on Windows `cmake -P scripts/fetch-people.cmake` after a release build |
| DLSS, slangc, the libraries | the first build downloads them, with checksums |
| `docs-private/` | copy it yourself; ours to read, not to publish |
| Compressed textures, compiled shaders | made again; the first start of a scene is slow |
| Work that was not pushed | push it on the laptop before you leave |

## On Nobara with an RTX 3080 (2026-12-23)

Nobara 44, KDE on Wayland, driver 620.70.06, docker 29.10 (podman 5.8 is there, too, but was not used), Container Toolkit
1.20.2. It worked at the first try:

- **Nothing had to be described by hand.** The toolkit's own service (`nvidia-cdi-refresh`) writes `/var/run/cdi/nvidia.yaml` at
  every start of the computer. Its version 1.20.2, which podman stumbles over, is no problem for docker.
- The image took five minutes, the program two (10 of 12 threads, downloads included).
- **DLSS and Ray Reconstruction work**, also with validation, in pictures and in a window. No updater stays behind as it does on Windows.
- **A window on the desktop** (Wayland) opens, grows, takes keys, mouse and the panel, and closes with exit code 0.
  A line about "Glycin running without sandbox" comes from the desktop's libraries and means nothing.
- The lane runs at 99 frames a second at 1920x1080 with Ray Reconstruction (68 on the laptop); all numbers are in
  `docs/superpowers/plans/2026-12-23-handoff.md`.
- **Tests**: of the 657 without a graphics card 655 passed, the last two (`trails_cpu_room`, `trails_cpu_lamps`) were stopped by us. Of the
  831 with one 394 passed and 8 failed narrowly: this card filters textures differently (book, "Motion and history"), and their limits now allow for both.
  With them all 8 pass, and so do the three with downloaded models (`real_*`).
  The other 426, most of them paths, moving things and the night, have not run here as a whole. No fault of the driver.
- Opacity micromaps cost time on this card instead of saving it, 11 to 16 % in Sponza. `fast` leaves them out here by itself (book, "Faster paths").
- NVIDIA's driver keeps no cache of compiled shaders in a container unless it is told where. `dev.sh` tells it (`build/linux-home`), so only
  the first start after a change of shaders is slow: 20 seconds instead of 3.
  It is one file of at most 1 GB, and a full one takes nothing new: after some dozen builds every start was slow again. So `dev.sh` throws it away above 900 MB.

Never tried so far: podman with a real card, and `tools/films/showreel.py`, which needs ffmpeg with `libx264`. Fedora's own ffmpeg lacks it,
so it is not in the image; Nobara's may have it. (`tools/films/films.py` has all it needs.)

## What was tested before that

On the Windows laptop on 2026-12-23, in the container, on the processor (lavapipe, Mesa
26.3.2), 6 of its 22 threads:

- GCC 16.2 builds debug and release without a warning. All shaders compared (26) are the
  same, byte for byte, as those made on Windows.
- A fresh checkout on a Linux file system, where upper and lower case differ, builds from nothing in
  5.5 minutes with 6 threads, downloads included; 29 quick tests of all kinds pass there.
- Of 1488 tests, 452 ran and passed: 314 of the 657 without a graphics card (about 170 of them
  before the wet surfaces came in), and 138 of the 831 with one. **No test showed a wrong
  number or a wrong picture.** Not passed, each for its time limit, which is meant for a graphics card or a
  whole computer:
  - `gpu_accel`, `gpu_accel_moving`: too slow beside other tests; alone they pass (no ray of
    more than 60,000 wrong).
  - `path_cpu_lamps_reference_sphere`, `_panel`: over 180 s in a debug build beside three others.
  - `break_9`, `lane_gpu_flight_*`: large pictures. `realtime_cpu_first`: ended by us.
  - `gpu_dlss`, `gpu_dlss_rr`: skipped, no NVIDIA card.
- Windows open, resize and close on an X11 and on a Wayland screen that nobody sees. The self-test
  leaves out minimising on Wayland, where a program cannot undo it. There every
  fourth picture came 1.4 s late with `--present fifo`; `vkcube` does the same, so it is not
  ours, and `mailbox` has no such pause.
- `dev.sh`: its decisions with pretended computers (`tests/dev_sh_test.sh`); podman 6.2, rootless,
  with a made-up card: the description of the card, files that belong to you, the Wayland
  socket, exit codes, the queue for the card, the end of a run after a fault. Docker's way to
  NVIDIA cards only with stand-ins.

## On the Windows laptop

Nothing changes: `scripts/build.ps1`, the real card, the window, DLSS. The container is
there to see whether Linux still builds and passes. In Git Bash:

    VKPLAY_OPTIONS="--cpus 6 --memory 12g" scripts/dev.sh test debug

It draws on the processor, with Mesa's lavapipe: **containers on Windows have no Vulkan
driver for the NVIDIA card.** What the driver gives to WSL (`C:\Windows\System32\lxss\lib`)
is CUDA, video and NGX, but not `libGLX_nvidia.so`, which is the Vulkan driver on Linux.
The build goes into the docker volume `vkplay-build`, because containers write
to Windows folders slowly. `docker volume rm vkplay-build` starts from nothing.

## VS Code

"Reopen in Container" uses the same image, for editing, building and tests on the
processor; not tried yet. Start the program itself with `scripts/dev.sh` from a terminal
outside. With podman, set `dev.containers.dockerPath` to `podman` and add
`"--userns=keep-id"` to `runArgs` in `.devcontainer/devcontainer.json`.
