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

The last command writes down which files and devices belong to the card. **Repeat it after
every update of the driver**: the old description names files that are gone, and then no
container starts with the card. `dev.sh` says so when it happens.

**3. The project.** The image takes ten to twenty minutes, once; the program a few more.

    git clone https://github.com/thecherry94/vkplay.git
    cd vkplay
    scripts/dev.sh check      # what is there and what is missing, in words
    scripts/dev.sh build
    scripts/dev.sh check      # now also asks vkplay itself: it should name the RTX 3080
    scripts/dev.sh show       # the lane in the rain; also: dry, flight, still, court

Hold the right mouse button to look, W A S D to move, Esc closes.

**4. Test models** (Sponza and others, not ours to pass on), if wanted:

    scripts/dev.sh models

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
    scripts/dev.sh test [debug] [-R name]             # windows open and close by themselves
    scripts/dev.sh run --scene model --screenshot out/a.png       # paths inside the project
    scripts/dev.sh run debug --validate --screenshot out/a.png
    scripts/dev.sh gpu cmake -P scripts/measure-rays.cmake        # any command that draws
    scripts/dev.sh shell                              # look around, without the card

- **One program at a time gets the card.** The next one waits, also from another
  terminal or another agent. A window left open blocks the tests.
- **After each run `dev.sh` searches the kernel's log for faults of the driver**
  (`NVRM: Xid`), which is what the Windows event log is on the laptop. It then stops with
  "THE GRAPHICS DRIVER REPORTED A FAULT": find the cause before running it again.
  If it says that it cannot read the log: `sudo usermod -aG systemd-journal $USER`, and log
  in again.
- Without a card everything can be drawn on the processor: `VKPLAY_GPU=none scripts/dev.sh test`.

## If something does not work

| `dev.sh` says, or you see | Do |
|---|---|
| no container starts with the graphics card | `sudo nvidia-ctk cdi generate --output=/etc/cdi/nvidia.yaml` |
| the same, directly after that command | `rpm -q nvidia-container-toolkit`: version 1.20.2 writes descriptions podman cannot start; update |
| the NVIDIA Container Toolkit is missing | step 2 |
| NVIDIA's Vulkan driver did not get into the container | is `/usr/share/vulkan/icd.d/nvidia_icd*.json` there on Nobara? Then describe the card again |
| no window, or an error about Wayland | `VKPLAY_WINDOW=x11 scripts/dev.sh show` |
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
| DLSS, slangc, the libraries | the first build downloads them, with checksums |
| `docs-private/` | copy it yourself; ours to read, not to publish |
| Compressed textures, compiled shaders | made again; the first start of a scene is slow |
| Work that was not pushed | push it on the laptop before you leave |

## Never tried

Nobody has run this on Nobara or on an RTX 3080. What was tested where is in the
section below; these things could not be tried on the laptop at all:

- NVIDIA's driver in the container, and so everything about speed.
- DLSS and Ray Reconstruction on Linux. They are compiled and linked with NVIDIA's own
  files for Linux, no more. If they do not start, the log says why and ours take over.
- A window on a real desktop. Tried were screens nobody sees.
- Opacity micromaps on this generation of cards. The driver offers them, the hardware does
  not speed them up; `scripts/dev.sh gpu cmake -P scripts/measure-rays.cmake` tells whether
  `fast_micromaps` gains or costs there.

A good first session: `check`, `build`, `test`, then `show`, and write down here and in
`CLAUDE.md` ("Machines") what happened.

## What was tested

RESULTS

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
