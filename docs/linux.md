# vkplay on Linux

vkplay builds and runs in a container with Fedora 45. The computer itself needs
only a container tool and its graphics driver: no compiler, no Vulkan SDK. The
source stays in your folder, and so does what is built from it (`build/linux-*`).

## At home on Nobara (NVIDIA RTX 3080)

**Once.** Nobara brings NVIDIA's driver (`nvidia-smi` should list the card).
Missing are a container tool and the part that hands the card to containers, the
[NVIDIA Container Toolkit](https://docs.nvidia.com/datacenter/cloud-native/container-toolkit/latest/install-guide.html):

    sudo dnf install podman git

    curl -s -L https://nvidia.github.io/libnvidia-container/stable/rpm/nvidia-container-toolkit.repo | sudo tee /etc/yum.repos.d/nvidia-container-toolkit.repo
    sudo dnf install nvidia-container-toolkit
    sudo nvidia-ctk cdi generate --output=/etc/cdi/nvidia.yaml

The last command writes down which files and devices belong to the card. **Repeat it
after every update of the driver**; until then the old description names files that
are gone, and no container starts with the card. (The toolkit has a service that
does this by itself, into `/var/run/cdi`. If `nvidia-ctk cdi list` shows
`nvidia.com/gpu=all` before the last command, leave that command out for good.)
Version 1.20.2 of the toolkit writes descriptions that podman cannot start; 1.20.3 is fine.

**Then:**

    git clone https://github.com/thecherry94/vkplay.git && cd vkplay
    scripts/dev.sh check        # says what is there and what is missing, in words
    scripts/dev.sh build        # the image (about ten minutes, once), then the program
    scripts/dev.sh show         # the night lane in a window; dry, flight, still, court
    scripts/dev.sh test         # all tests, one at a time; windows open and close

`scripts/dev.sh` without anything lists the rest: `shell`, `run`, `models`, and `debug`
for debug builds.

**Docker instead of podman** works as well, and is taken if both are there
(`VKPLAY_ENGINE=podman` changes that). It needs its service and your membership:
`sudo systemctl enable --now docker`, `sudo usermod -aG docker $USER`, then log in
again. Since version 28 it reads the same description of the card. For an older one:
`sudo nvidia-ctk runtime configure --runtime=docker && sudo systemctl restart docker`.

**AMD and Intel** need no toolkit: Mesa's drivers are in the image, and the card
is handed over as `/dev/dri`.

## What git does not bring along

| What | How to get it |
|---|---|
| Test models (Sponza and others) | `scripts/dev.sh models` |
| DLSS, the libraries, slangc | downloaded by the first build, with checksums |
| `docs-private/` | copy it yourself; it is ours to read, not to publish |
| Compressed textures, compiled shaders | made again; the first start of a scene is slow |
| Work that was not pushed | push it on the laptop before you leave |

## On the Windows laptop

Nothing changes: `scripts/build.ps1` and Visual Studio's compiler, with the real
graphics card, the window and DLSS. The container is there to see whether Linux
still builds and passes, before you are at home. From Git Bash:

    VKPLAY_OPTIONS="--cpus 6 --memory 12g" scripts/dev.sh test debug

It draws on the processor, with Mesa's lavapipe: **containers on Windows have no
Vulkan driver for the NVIDIA card.** What NVIDIA hands to WSL (`C:\Windows\System32\lxss\lib`)
is CUDA, video and NGX, but not `libGLX_nvidia.so`, which is the Vulkan driver on
Linux. So speed, DLSS and the look on a screen can only be judged at home or in the
native build. The build goes into a docker volume, `vkplay-build`, because the
Windows folder is slow to write to from a container. `docker volume rm vkplay-build`
starts from nothing.

## VS Code

"Reopen in Container" uses the same image (`.devcontainer/devcontainer.json`), for
editing, building and the tests that need no card. Start the program itself with
`scripts/dev.sh show` from a terminal outside. With podman, set `dev.containers.dockerPath`
to `podman` and add `"--userns=keep-id"` to `runArgs`.
