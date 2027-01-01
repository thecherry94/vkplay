#!/usr/bin/env bash
# vkplay in a Fedora container: build, test and see it without installing
# compilers. Needs docker or podman; docs/linux.md says what else.
#
#   scripts/dev.sh check                what this computer has, and what is missing
#   scripts/dev.sh build [debug]        the image (first time only) and the program
#   scripts/dev.sh test [debug]         build, then all tests; what failed is in
#                                       build/linux-release/test-out/suite-*.txt
#   scripts/dev.sh test [debug] -R x    only those with x in their name (words for ctest)
#   scripts/dev.sh show [...]           the night lane in a window, like show.ps1:
#                                       dry, dusk, flight, still, court, court-dusk, town, town-day, land, lake, world, space
#   scripts/dev.sh run [debug] [...]    vkplay itself: run --screenshot out/a.png
#   scripts/dev.sh gpu <command>        any command that draws, such as a measuring script
#   scripts/dev.sh shell [command]      a shell in the container, without the graphics card
#   scripts/dev.sh models               downloads the test models from the internet
#   scripts/dev.sh person               downloads the person for the lane (77 MB) and makes his file
#   scripts/dev.sh people               downloads the people for the town (3 GB), the one for the lane too
#
# The project is /vkplay in the container: give paths relative to its folder.
# Only one of these at a time gets the graphics card; the others wait in line. After
# each, the kernel's log is searched for faults of the graphics driver. After such a fault, or after
# a build that failed, nothing is drawn from this folder until that is settled; it says what to do.
#
# Release builds unless "debug" is said. Environment variables:
#   VKPLAY_ENGINE=podman     which of the two, if both are there
#   VKPLAY_GPU=none          draw on the CPU although there is a GPU
#   VKPLAY_WINDOW=x11        X11 (XWayland) although there is Wayland
#   VKPLAY_OPTIONS="..."     more options for docker run, such as --cpus 6
#   JOBS=6                   compile only so many files at a time (memory runs out)
#   VKPLAY_FRONT=1           before all others in the line for the card (see stand_in_line)
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."

say() { printf '%s\n' "$*"; }
fail() { printf 'dev.sh: %s\n' "$*" >&2; exit 1; }
command=${1:-help}
[ $# -gt 0 ] && shift
case "$command" in
    build | test | show | run | gpu | shell | models | person | people | check) ;;
    help | --help) sed -n '2,/^set /{/^set /d;s/^# \{0,1\}//;p}' "${BASH_SOURCE[0]}"; exit 0 ;;
    *) fail "there is no '$command'. scripts/dev.sh help lists what there is" ;;
esac

# On Windows (Git Bash or WSL) there is neither a graphics driver nor a window
# in the container, and the folder is mounted too slowly to build in.
case "$(uname -sr)" in
    MINGW* | MSYS* | *[Mm]icrosoft*) on_windows=1 ;;
    *) on_windows= ;;
esac
export MSYS_NO_PATHCONV=1   # Git Bash must leave paths inside the container alone

# ---- docker or podman --------------------------------------------------------
engine=${VKPLAY_ENGINE:-}
if [ -z "$engine" ]; then
    if command -v docker > /dev/null; then engine=docker
    elif command -v podman > /dev/null; then engine=podman
    else fail "neither docker nor podman is installed. On Fedora and Nobara: sudo dnf install podman"
    fi
fi
# Fedora's package podman-docker is podman under the name docker.
is_podman=
"$engine" --version | grep -qi podman && is_podman=1
"$engine" info > /dev/null 2>&1 ||
    fail "'$engine info' fails. Is the service running, and may you use it? (sudo systemctl start docker; sudo usermod -aG docker \$USER, then log in again)"

# A new Dockerfile is a new image; the old one stays until somebody removes it.
image=vkplay-dev:$(tr -d '\r' < docker/Dockerfile | sha256sum | cut -c1-12)
need_image() {
    "$engine" image inspect "$image" > /dev/null 2>&1 && return
    say "building the image $image: ten to twenty minutes, only this once"
    "$engine" build ${JOBS:+--build-arg JOBS=$JOBS} -t "$image" -f docker/Dockerfile docker
}

# ---- the graphics card ---------------------------------------------------------
# Fills gpu (nvidia, mesa or none), gpu_options for docker run, and
# gpu_problem: why there is none, in words.
gpu=none gpu_options=() gpu_problem=
host=${VKPLAY_HOST_ROOT:-}   # tests/dev_sh_test.sh pretends to be other computers
nvidia_card() { cat "$host"/sys/bus/pci/devices/*/vendor 2> /dev/null | grep -qi 0x10de; }
# CDI: descriptions of devices that both tools can read; docker since version 28.
takes_cdi() { [ -n "$is_podman" ] || "$engine" info --format '{{json .CDISpecDirs}}' 2> /dev/null | grep -q cdi; }
find_gpu() {
    if [ -n "$on_windows" ]; then
        gpu_problem="containers on Windows get no Vulkan driver for the graphics card (docs/linux.md)"
    elif [ "${VKPLAY_GPU:-}" = none ]; then
        gpu_problem="VKPLAY_GPU=none"
    elif [ -e "$host/proc/driver/nvidia/version" ]; then
        # The driver's files come from the host. Both ways below also bring the
        # Vulkan driver's description; plain "--gpus all" does not.
        if [ -n "$(ls "$host"/etc/cdi/*nvidia* "$host"/var/run/cdi/*nvidia* 2> /dev/null)" ] && takes_cdi; then
            gpu=nvidia gpu_options=(--device nvidia.com/gpu=all)
        elif [ -z "$is_podman" ] && "$engine" info --format '{{json .Runtimes}}' | grep -q nvidia; then
            gpu=nvidia gpu_options=(--runtime=nvidia -e NVIDIA_VISIBLE_DEVICES=all
                -e NVIDIA_DRIVER_CAPABILITIES=graphics,display,compute,utility,ngx)
        elif [ -x "$host/usr/bin/nvidia-ctk" ]; then
            gpu_problem="the NVIDIA Container Toolkit has not described the card yet: sudo nvidia-ctk cdi generate --output=/etc/cdi/nvidia.yaml"
        else
            gpu_problem="the NVIDIA Container Toolkit is missing; docs/linux.md has the three commands that install it"
        fi
    elif compgen -G "$host/dev/dri/renderD*" > /dev/null; then
        gpu=mesa gpu_options=(--device /dev/dri)
        nvidia_card && say "note: there is an NVIDIA card, but its driver is not loaded; using Mesa"
        if [ -n "$is_podman" ]; then
            gpu_options+=(--group-add keep-groups)
        else
            for node in "$host"/dev/dri/renderD*; do gpu_options+=(--group-add "$(stat -c %g "$node")"); done
        fi
    elif nvidia_card; then
        gpu_problem="there is an NVIDIA card, but its driver is not loaded (nvidia-smi should list the card)"
    else
        gpu_problem="no graphics driver: /dev/dri is empty"
    fi
    # Nothing may fall back to drawing on the CPU without saying so.
    if [ "$gpu" = none ]; then gpu_options=(-e VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.x86_64.json)
    else gpu_options+=(-e 'VK_LOADER_DRIVERS_DISABLE=*lvp*')
    fi
}

# ---- the screen ------------------------------------------------------------------
# GLFW tries Wayland first and then X11, whatever it is given here.
screen=none screen_options=()
find_screen() {
    [ -n "$on_windows" ] && return
    if [ -n "${DISPLAY:-}" ] && [ -d "$host/tmp/.X11-unix" ]; then
        screen=X11
        # The X server knows its guests by a cookie that contains the computer's name.
        screen_options+=(-e DISPLAY -v /tmp/.X11-unix:/tmp/.X11-unix:ro --hostname "$(uname -n)")
        if [ -f "${XAUTHORITY:-$HOME/.Xauthority}" ]; then
            screen_options+=(-e XAUTHORITY=/tmp/xauthority -v "${XAUTHORITY:-$HOME/.Xauthority}:/tmp/xauthority:ro")
        fi
    fi
    local socket=${WAYLAND_DISPLAY:-}
    [ -n "$socket" ] && [ "${socket#/}" = "$socket" ] && socket=${XDG_RUNTIME_DIR:-/run/user/$(id -u)}/$socket
    if [ "${VKPLAY_WINDOW:-${1:-}}" != x11 ] && [ -S "$socket" ]; then
        [ "$screen" = X11 ] && screen="Wayland, or X11" || screen=Wayland
        screen_options+=(-e XDG_RUNTIME_DIR=/tmp/run -e WAYLAND_DISPLAY=wayland-0 -v "$socket:/tmp/run/wayland-0")
    fi
}

# ---- the sound -------------------------------------------------------------------
# Only for a window that somebody sits in front of. PipeWire and PulseAudio both listen at this socket.
find_sound() {
    local socket=${XDG_RUNTIME_DIR:-/run/user/$(id -u)}/pulse/native
    [ -z "$on_windows" ] && [ -S "$socket" ] && screen_options+=(-e PULSE_SERVER=unix:/tmp/pulse-native -v "$socket:/tmp/pulse-native")
    return 0
}

# ---- the memory is shared as well ------------------------------------------------------
# Docker lets a container swap as much again as it may take, unless it is told not to. On 2027-01-01 that
# was 6 GB for each of several, all onto the disk that the desktop lives on, until the computer stood still.
# So nothing in here swaps, and whoever says how much it may take (VKPLAY_OPTIONS="--memory 6g") waits
# until there is room for that beside all others. Nobody who wants to play waits, or is held back.
memory_options=()
room_in_memory() {
    memory_options=()
    [ -z "$on_windows" ] && [ "$command" != show ] && [ -r /proc/meminfo ] || return 0
    case "${VKPLAY_OPTIONS:-}" in *--memory-swap*) return 0 ;; esac
    local all said taken free told=
    all=$(awk '/^MemTotal/ { print int($2 / 1048576) }' /proc/meminfo)
    said=$(sed -nE 's/.*(-m|--memory)[ =]([0-9]+)g.*/\2/p' <<< "${VKPLAY_OPTIONS:-}")
    if [ -z "$said" ]; then
        [ "$all" -gt 16 ] && memory_options=(--memory "$((all - 8))g" --memory-swap "$((all - 8))g")
        return 0
    fi
    memory_options=(--memory-swap "${said}g")
    [ -n "$is_podman" ] && return 0
    # One after the other: whoever has found room is in the list of containers a moment later.
    exec 8> "${XDG_RUNTIME_DIR:-/tmp}/vkplay-memory.lock"
    flock 8
    while :; do
        # A container without a limit, such as the game that somebody plays, counts as 6 GB.
        taken=$("$engine" ps -q | xargs -r "$engine" inspect --format '{{.HostConfig.Memory}}' 2> /dev/null | awk '{ sum += $1 > 0 ? $1 / 1073741824 : 6 } END { print int(sum) }' || true)
        free=$(awk '/^MemAvailable/ { print int($2 / 1048576) }' /proc/meminfo)
        [ "$((${taken:=0} + said))" -le "$((all - 15))" ] && [ "$free" -ge "$((said < 8 ? said + 2 : 10))" ] && break
        [ "$taken" -eq 0 ] && [ "$free" -ge 8 ] && break
        [ -n "$told" ] || say "dev.sh: waiting for memory: $said GB wanted, $taken of $all GB promised to others, $free GB free" >&2
        told=1
        sleep 3
    done
    sleep 3 < /dev/null > /dev/null 2>&1 9>&- &
    exec 8>&-
}

# ---- running something in the container ----------------------------------------------
root=$PWD
name=   # set while a container has the graphics card
[ -n "$on_windows" ] && command -v cygpath > /dev/null && root=$(cygpath -m "$PWD")
in_container() {
    # SELinux keeps containers away from the project, the graphics card and the
    # screen. Switched off for this container alone; nothing is relabelled.
    local options=(--rm --init --security-opt label=disable -v "$root:/vkplay" -w /vkplay)
    [ -t 0 ] && [ -t 1 ] && options+=(-it)
    [ -n "$name" ] && options+=(--name "$name")
    # Whoever has the card goes first on the processor as well: while a program
    # waits for that, the card rests, and so does everybody in the line below.
    # Podman needs a permission for it that not every computer gives.
    [ -n "$name" ] && [ -z "$is_podman" ] && options+=(--cpu-shares 4096)
    if [ -n "$on_windows" ]; then
        options+=(-v vkplay-build:/vkplay/build --user vkplay)
    elif [ -n "$is_podman" ]; then
        options+=(--userns=keep-id --user "$(id -u):$(id -g)")   # files belong to you, not to root
    elif ! "$engine" info --format '{{.SecurityOptions}}' | grep -q rootless; then
        options+=(--user "$(id -u):$(id -g)")  # rootless docker: its root is you already
    fi
    # The drivers' caches of compiled shaders end up in here. NVIDIA's keeps none
    # in a container unless it is told where: 20 seconds at each start instead of 3.
    options+=(-e HOME=/vkplay/build/linux-home -e __GL_SHADER_DISK_CACHE_PATH=/vkplay/build/linux-home)
    room_in_memory
    # shellcheck disable=SC2086  # several words on purpose
    "$engine" run "${options[@]}" ${gpu_options[@]+"${gpu_options[@]}"} ${screen_options[@]+"${screen_options[@]}"} \
        ${VKPLAY_OPTIONS:-} ${memory_options[@]+"${memory_options[@]}"} "$image" "$@" 9>&-   # 9 is the lock below; nothing that stays behind may keep it
}

# ---- the graphics card is shared ------------------------------------------------------
# What a driver writes into the kernel's log when a program made the card stumble.
# NVIDIA: https://docs.nvidia.com/deploy/xid-errors
kernel_log() { journalctl --dmesg --boot --quiet --no-pager 2> /dev/null | grep . || dmesg 2> /dev/null; }
faults() { kernel_log | grep -E 'NVRM: Xid|NVRM: .*fallen off|amdgpu.*(timeout|GPU reset)|GPU HANG' || true; }

# How long the card has halved its clock since the computer was started, because something on it was too hot
# (microseconds). On the RTX 3080 that happens while the chip itself has a harmless 73 degrees: its memory gets
# hotter, and Linux is not told how hot.
heat() { nvidia-smi --query-gpu=clocks_event_reasons_counters.hw_thermal_slowdown --format=csv,noheader,nounits 2> /dev/null | grep -xE '[0-9]+' | head -n 1 || true; }

# First come, first served. With the lock alone, a dozen programs waited, each
# gave up after ten minutes and began anew behind the others, some for an hour.
# A ticket is an empty file, named after the time and the process that waits.
# Whoever wants to play goes before everybody: what has the card then is ended, and has to begin again, unless it has said VKPLAY_KEEPS=1. On 2027-01-01 Philipp waited for somebody's pictures.
# VKPLAY_FRONT=1 goes before all others: for the one run that a decision waits for, and only if whoever divides the work says so.
line=${XDG_RUNTIME_DIR:-/tmp}/vkplay-gpu.line
ticket=
stand_in_line() {
    local first told=
    mkdir -p "$line"
    local first_of_all=${VKPLAY_FRONT:-}
    [ "$command" = show ] && first_of_all=1
    ticket=$line/${first_of_all:+0}$(date +%s%N).$$
    : > "$ticket"
    while [ -e "$ticket" ] && first=$(LC_ALL=C ls "$line" | head -n 1) && [ "$line/$first" != "$ticket" ]; do
        [ -d "/proc/${first##*.}" ] || { rm -f "$line/$first"; continue; }   # killed while it waited
        [ -n "$told" ] || say "dev.sh: waiting for the graphics card, $(($(ls "$line" | wc -l) - 1)) others in line"
        told=1
        sleep 1
    done
}

# A build that failed leaves new shaders beside an old program. If both share a struct that has just grown,
# the shaders read addresses from the wrong place. That was the fault of 2026-12-24: somebody had not seen
# that the build had failed. So `build` leaves a mark until it has succeeded, and a fault leaves one until
# somebody has found its cause. Both belong to this folder alone; other checkouts go on.
built=${host:+$host/}build
fault_note=$built/driver-fault
may_draw() {
    local one
    [ ! -e "$fault_note" ] || fail "the graphics driver reported a fault in a run from this folder: $fault_note. Find the cause; then remove that file"
    for one in linux-release linux-debug; do
        if [ -e "$built/$one/unfinished" ] && { [ "$one" = "$preset" ] || [[ "$*" == *"$one"* ]]; }; then
            fail "the last build of $one failed or is not finished, so shaders and program may not belong together. Build again: scripts/dev.sh build ${one#linux-}"
        fi
    done
}

# NVIDIA's driver keeps what it has compiled in one file of at most 1 GB. After some dozen builds that is full, and the driver
# neither throws old shaders away nor keeps new ones: every start compiles all of them anew, for 3 to 8 seconds, and nothing says
# so. Then the file goes. Only while the card is ours, for no program of this folder has it open.
room_for_shaders() {
    local store=$built/linux-home/GLCache size
    [ -d "$store" ] || return 0
    size=$(du --apparent-size -sm "$store" | cut -f1)
    [ "${size:-0}" -gt 900 ] || return 0
    say "dev.sh: the driver's store of compiled shaders is full ($size MB) and is thrown away; the next start takes some seconds longer"
    rm -rf "$store"
}

# Runs a command that draws: alone, and with a look into that log afterwards.
on_card() {
    if [ "$gpu" = none ]; then in_container "$@"; return; fi
    may_draw "$@"
    stand_in_line
    exec 9> "${XDG_RUNTIME_DIR:-/tmp}/vkplay-gpu.lock"
    local who=${XDG_RUNTIME_DIR:-/tmp}/vkplay-gpu.who
    if ! flock --nonblock 9; then
        # Whoever wants to play goes before all that runs in the background. It begins anew later.
        if { [ "$command" = show ] || [ -n "${VKPLAY_FRONT:-}" ]; } && [ "$(head -n 1 "$who" 2> /dev/null)" = yields ]; then
            say "dev.sh: a job in the background has the graphics card. It gives way now; a few seconds"
            "$engine" stop -t 2 vkplay-on-the-card > /dev/null 2>&1 || true
        else
            say "dev.sh: another run of vkplay has the graphics card, perhaps without a window: $(tail -n 1 "$who" 2> /dev/null | cut -c1-90). Waiting up to half an hour"
        fi
        flock --timeout "${VKPLAY_WAIT:-1800}" 9 || { rm -f "$ticket"; fail "the graphics card is still taken (a window left open? see: $engine ps)"; }
    fi
    rm -f "$ticket"
    local gives_way=yields
    if [ "$command" = show ] || [ -n "${VKPLAY_KEEPS:-}" ]; then gives_way=; fi
    printf '%s\n%s\n' "$gives_way" "$*" > "$who"
    may_draw "$@"       # once more: waiting may have taken half an hour
    room_for_shaders
    local before hot code=0
    [ -n "$(kernel_log | head -n 1)" ] ||
        say "dev.sh: the kernel's log cannot be read, so faults of the driver stay unseen (sudo usermod -aG systemd-journal \$USER, then log in again)"
    before=$(faults | wc -l)
    # The lock of a run that was killed is free, but its container may still be drawing.
    hot=$(heat)
    name=vkplay-on-the-card
    [ -z "$("$engine" ps --quiet --filter "name=^$name\$")" ] ||
        fail "a run that was killed still has the graphics card. End it: $engine stop $name"
    # A long run must not go on after a fault: look every few seconds, and end it.
    # If this script is killed, the watching ends too; it would stop the next one's run.
    while sleep "${VKPLAY_WATCH:-5}" && [ -d "/proc/$$" ]; do
        [ "$(faults | wc -l)" -gt "$before" ] || continue
        "$engine" stop -t 2 "$name" > /dev/null 2>&1 || true
        break
    done 9>&- > /dev/null 2>&1 &
    local watcher=$!
    in_container "$@" || code=$?
    kill "$watcher" 2> /dev/null || true
    name=
    local hotter
    hotter=$(heat)
    if [ "${hotter:-0}" -gt "${hot:-0}" ] && [ -z "${VKPLAY_YIELDS:-}" ]; then      # whoever is next in line waits as well: the card is still ours
        say "dev.sh: the card was too hot for a moment and has slowed itself down; it rests for ${VKPLAY_REST:-30} s (times of this run may be too long)"
        sleep "${VKPLAY_REST:-30}" 9>&-
    fi
    if [ "$(faults | wc -l)" -gt "$before" ]; then
        mkdir -p "$built"
        faults | tail -n "+$((before + 1))" | tee "$fault_note" >&2
        fail "THE GRAPHICS DRIVER REPORTED A FAULT (above; numbers: https://docs.nvidia.com/deploy/xid-errors). Nothing more is drawn from this folder before the cause is found and $fault_note removed"
    fi
    return $code
}

# Says in words why drawing would fail, before it fails in riddles. One container
# answers all of it, because each start costs time.
renew="sudo nvidia-ctk cdi generate --output=/etc/cdi/nvidia.yaml"
ready_to_draw() {
    local code=0
    in_container sh -c '[ "$1" != nvidia ] || ls /etc/vulkan/icd.d/nvidia_icd* /usr/share/vulkan/icd.d/nvidia_icd* 2> /dev/null | grep -q . || exit 10
        [ -x "$2" ] || exit 11' sh "$gpu" "build/$preset/vkplay" || code=$?
    case $code in
        0) ;;
        10) fail "NVIDIA's Vulkan driver (nvidia_icd*.json) did not get into the container. Describe the card again: $renew" ;;
        11) [ "$command" = check ] || fail "vkplay is not built yet: scripts/dev.sh build"
            return 1 ;;
        *) [ "$gpu" = nvidia ] && fail "no container starts with the graphics card (message above). After an update of NVIDIA's driver its description is out of date: $renew"
            fail "the container does not start (message above)" ;;
    esac
}

# Takes "debug" or "release" off the front of the arguments.
preset=linux-release
take_preset() {
    case "${1:-}" in
        debug | release) preset=linux-$1; return 0 ;;
        *) return 1 ;;
    esac
}
build() {
    need_image
    mkdir -p build "$built/$preset"
    : > "$built/$preset/unfinished"
    in_container sh -c "mkdir -p \$HOME && cmake --preset $preset && cmake --build --preset $preset ${JOBS:+--parallel $JOBS}" || return
    rm -f "$built/$preset/unfinished"
}

# In a function, because bash reads a file while it runs it: whoever edits or
# pulls this script during a long test run must not change what comes next.
main() {
case "$command" in
build)
    take_preset "$@" && shift
    build
    ;;
test)
    take_preset "$@" && shift
    build
    find_gpu
    [ "$gpu" = none ] && [ "${VKPLAY_GPU:-}" != none ] && [ -z "$on_windows" ] &&
        fail "$gpu_problem. To test without a graphics card: VKPLAY_GPU=none scripts/dev.sh test"
    if [ "$gpu" = none ]; then
        # Drawing on the CPU, into a window on a screen that nobody sees.
        in_container xvfb-run -a -s "-screen 0 1920x1080x24" ctest --preset "$preset" "$@"
    else
        # Self-tests minimise their window, which Wayland does not let them undo.
        find_screen x11
        [ "$screen" = none ] && fail "the self-tests need a window, and there is no X11 or XWayland screen (DISPLAY)"
        ready_to_draw
        if [ $# -gt 0 ]; then
            on_card ctest --preset "$preset" --parallel 1 "$@"   # one program on the card at a time
        else
            # Everything: first what needs no card, side by side; then the rest, one by one.
            local code=0
            in_container python3 -B tools/run/suite.py "build/$preset" cpu -j "${JOBS:-6}" || code=1
            on_card python3 -B tools/run/suite.py "build/$preset" gpu || code=1
            return $code
        fi
    fi
    ;;
show)
    find_gpu
    find_screen
    find_sound
    [ "$gpu" = none ] && fail "$gpu_problem"
    [ "$screen" = none ] && fail "no screen: neither WAYLAND_DISPLAY nor DISPLAY leads to one. Start this from the desktop, not over ssh"
    need_image
    ready_to_draw
    on_card scripts/show.sh "$@"
    ;;
run | gpu)
    if [ "$command" = run ]; then
        take_preset "$@" && shift
        set -- "build/$preset/vkplay" "$@"
    fi
    [ $# -gt 0 ] || fail "gpu needs a command"
    find_gpu
    find_screen
    [ "$gpu" = none ] && say "dev.sh: drawing on the CPU: $gpu_problem"
    need_image
    ready_to_draw
    on_card "$@"
    ;;
shell)
    need_image
    gpu_options=(-e VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.x86_64.json)
    [ $# -gt 0 ] || set -- bash
    in_container "$@"
    ;;
models)
    need_image
    in_container cmake -P scripts/fetch-models.cmake
    ;;
person)
    need_image
    [ -x build/linux-release/make_night_alley ] || [ -n "$on_windows" ] || fail "vkplay is not built yet: scripts/dev.sh build"
    in_container cmake -P scripts/fetch-person.cmake
    ;;
people)
    need_image
    [ -x build/linux-release/make_people ] || [ -n "$on_windows" ] || fail "vkplay is not built yet: scripts/dev.sh build"
    in_container cmake -P scripts/fetch-people.cmake
    ;;
check)
    say "container tool    $("$engine" --version)"
    find_gpu
    find_screen
    if [ -e "$host/proc/driver/nvidia/version" ]; then
        say "NVIDIA driver     $(sed -n 's/^NVRM.*  \([0-9][0-9.]*\)  .*/\1/p' "$host/proc/driver/nvidia/version")"
    fi
    if [ "$gpu" = none ]; then say "graphics card     NOT USABLE: $gpu_problem"; else say "graphics card     $gpu, handed over with ${gpu_options[*]}"; fi
    if [ "$screen" = none ]; then say "screen            NONE: no window can open"; else say "screen            $screen"; fi
    need_image
    say "image             $image"
    local built=1
    ready_to_draw || built=
    if [ "$gpu" = nvidia ]; then
        say "Vulkan driver     NVIDIA's is in the container"
        in_container sh -c 'ldconfig -p | grep -q libnvidia-ngx.so' &&
            say "DLSS              the driver's part (libnvidia-ngx) is in the container" ||
            say "DLSS              the driver's part (libnvidia-ngx) is MISSING; our own upscaler will take over"
    fi
    if [ "$gpu" != none ]; then
        [ -n "$(kernel_log | head -n 1)" ] && say "kernel's log      readable; faults of the graphics driver since the start: $(faults | wc -l)" ||
            say "kernel's log      NOT readable: sudo usermod -aG systemd-journal \$USER, then log in again"
    fi
    if [ -n "$built" ]; then
        in_container "build/$preset/vkplay" --list-gpus || fail "vkplay finds no graphics card it can use (above)"
    else
        say "vkplay            not built yet (scripts/dev.sh build); Vulkan itself says:"
        in_container vulkaninfo --summary 2> /dev/null | grep -E "deviceName|apiVersion|driverInfo" || say "no Vulkan device"
    fi
    ;;
esac
}
main "$@"; exit
