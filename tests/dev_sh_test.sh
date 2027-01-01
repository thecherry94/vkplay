#!/usr/bin/env bash
# Does scripts/dev.sh hand over the graphics card and the screen, and say what
# is missing? Nobody has all these computers, so each is a folder with a few
# files in it, and docker and podman are scripts that print what they are asked.
#   tests/dev_sh_test.sh <empty folder>
set -u
repo=$(cd "$(dirname "$0")/.." && pwd)
work=$1/dev_sh_test
rm -rf "$work" && mkdir -p "$work/bin" "$work/run"
failures=0

for tool in docker podman; do
    cat > "$work/bin/$tool" << STUB
#!/bin/sh
case "\$*" in
    --version) echo "$tool version 1" ;;
    *CDISpecDirs*) [ -n "\${OLD_DOCKER:-}" ] && echo '[]' || echo '["/etc/cdi","/var/run/cdi"]' ;;
    *Runtimes*) echo "{\"runc\":{}\${NVIDIA_RUNTIME:+,\"nvidia\":{\}}}" ;;
    run*"cmake --build"*) exit \${BUILD:-0} ;;
    run*nvidia_icd*) exit \${READY:-0} ;;
    ps*) [ -n "\${LEFT_OVER:-}" ] && echo 1234 ;;
    stop*) echo "STOPPED \$*" >> "$work/stopped.log" ;;
    run*) echo "RUN \$*"
        [ -e /proc/self/fd/9 ] && echo "HOLDS THE LOCK"
        [ -n "\${HEATS:-}" ] && echo 2000 > "$work/heat"
        [ -n "\${TURN:-}" ] && echo "\$TURN" >> "$work/turns.log" && sleep 2
        case "\$*" in *show.sh*) [ -n "\${STUMBLES:-}" ] && echo "kernel: NVRM: Xid (PCI:0000:01:00): 109, pid=7" >> "$work/kernel.log" && sleep \${GOES_ON:-0} ;; esac
        exit 0 ;;
esac
STUB
done
printf '#!/bin/sh\n[ "$1" = -n ] && echo home || echo "Linux 6.18.0"\n' > "$work/bin/uname"
printf '#!/bin/sh\ncat "%s"\n' "$work/kernel.log" > "$work/bin/journalctl"
echo 1000 > "$work/heat"
printf '#!/bin/sh\ncat "%s"\n' "$work/heat" > "$work/bin/nvidia-smi"
echo "kernel: NVRM: Xid (PCI:0000:01:00): 13, an old one" > "$work/kernel.log"
chmod +x "$work"/bin/*
python3 -c 'import socket, sys; socket.socket(socket.AF_UNIX).bind(sys.argv[1])' "$work/run/wayland-0"

computer() { host=$work/$1; mkdir -p "$host/tmp/.X11-unix"; }
nvidia_card() { mkdir -p "$host/sys/bus/pci/devices/1" && echo 0x10de > "$host/sys/bus/pci/devices/1/vendor"; }
nvidia_driver() {
    nvidia_card && mkdir -p "$host/proc/driver/nvidia"
    echo "NVRM version: NVIDIA UNIX Open Kernel Module for x86_64  595.58.03  Release Build" > "$host/proc/driver/nvidia/version"
}
toolkit() { mkdir -p "$host/etc/cdi" && : > "$host/etc/cdi/nvidia.yaml"; }

# expect <what> <words that must appear | !words that must not>... -- <environment> <arguments of dev.sh>
expect() {
    local what=$1 words=() said word
    shift
    while [ "$1" != -- ]; do words+=("$1"); shift; done
    shift
    said=$(env -u DISPLAY -u WAYLAND_DISPLAY -u XAUTHORITY -u VKPLAY_OPTIONS -u VKPLAY_GPU HOME="$work" PATH="$work/bin:$PATH" \
        VKPLAY_HOST_ROOT="$host" XDG_RUNTIME_DIR="$work/run" "$@" 2>&1)
    for word in "${words[@]}"; do
        if [ "${word#!}" != "$word" ]; then [[ $said != *"${word#!}"* ]]; else [[ $said == *"$word"* ]]; fi && continue
        echo "FAIL $what: '$word'"; echo "$said" | sed 's/^/    /'
        failures=$((failures + 1))
    done
}
dev=$repo/scripts/dev.sh
wayland="WAYLAND_DISPLAY=wayland-0"

computer home; nvidia_driver; toolkit
expect "podman, NVIDIA, Wayland" "--device nvidia.com/gpu=all" "--userns=keep-id" "wayland-0:/tmp/run/wayland-0" "scripts/show.sh court" \
    "VK_LOADER_DRIVERS_DISABLE=*lvp*" "!.X11-unix" "!--runtime" -- VKPLAY_ENGINE=podman $wayland "$dev" show court
expect "docker, NVIDIA, both screens" "--device nvidia.com/gpu=all" "--user $(id -u):$(id -g)" "/tmp/.X11-unix" "wayland-0" "--hostname home" \
    -- VKPLAY_ENGINE=docker $wayland DISPLAY=:0 "$dev" show
expect "X11 on request" "/tmp/.X11-unix" "!wayland-0" -- VKPLAY_ENGINE=docker $wayland DISPLAY=:0 VKPLAY_WINDOW=x11 "$dev" show
expect "some tests: one at a time, X11 only" "--parallel 1 -R x" "!wayland-0" "!xvfb" -- VKPLAY_ENGINE=podman $wayland DISPLAY=:0 "$dev" test -R x
expect "all tests: both halves" "suite.py build/linux-debug cpu" "suite.py build/linux-debug gpu" -- VKPLAY_ENGINE=podman DISPLAY=:0 "$dev" test debug
expect "tests without X11" "XWayland" "!suite.py" -- VKPLAY_ENGINE=podman $wayland "$dev" test
expect "without a screen" "no screen" "!show.sh" -- VKPLAY_ENGINE=podman "$dev" show
expect "old docker with the runtime" "--runtime=nvidia" "graphics,display,compute,utility,ngx" "!nvidia.com/gpu" \
    -- VKPLAY_ENGINE=docker OLD_DOCKER=1 NVIDIA_RUNTIME=1 $wayland "$dev" show
expect "check" "595.58.03" "Wayland" "--list-gpus" -- VKPLAY_ENGINE=podman $wayland "$dev" check
expect "the CPU on request" "lvp_icd" "!nvidia.com" "xvfb-run" -- VKPLAY_ENGINE=podman VKPLAY_GPU=none "$dev" test

expect "a card that got too hot rests" "rests for 0.1 s" -- VKPLAY_ENGINE=podman HEATS=1 VKPLAY_REST=0.1 $wayland "$dev" gpu true
expect "and the next one is not blamed for it" "RUN" "!rests" -- VKPLAY_ENGINE=podman $wayland "$dev" gpu true
echo "Unable to determine the device handle" > "$work/heat"
expect "a card that does not tell" "RUN" "!rests" "!integer" -- VKPLAY_ENGINE=podman $wayland "$dev" gpu true
# What NVIDIA's driver has compiled lies in one file of up to 1 GB. A full one takes no more.
shaders=$host/build/linux-home/GLCache/a/b; mkdir -p "$shaders"; truncate -s 700M "$shaders/c.bin"
expect "room for more shaders" "RUN" "!compiled shaders" -- VKPLAY_ENGINE=podman $wayland "$dev" gpu true
[ -e "$shaders/c.bin" ] || { echo "FAIL compiled shaders thrown away for nothing"; failures=$((failures + 1)); }
truncate -s 1000M "$shaders/c.bin"
expect "no room for more shaders" "RUN" "compiled shaders" -- VKPLAY_ENGINE=podman $wayland "$dev" gpu true
[ ! -e "$shaders/c.bin" ] || { echo "FAIL the full store of shaders is still there"; failures=$((failures + 1)); }
expect "a run without a fault" "!FAULT" "!an old one" "!waiting" "!HOLDS" -- VKPLAY_ENGINE=podman $wayland "$dev" show
expect "a run after which the driver complains" "FAULT" "Xid (PCI:0000:01:00): 109" "!an old one" \
    -- VKPLAY_ENGINE=podman STUMBLES=1 $wayland "$dev" show
expect "nothing is drawn after a fault" "driver-fault" "!RUN" -- VKPLAY_ENGINE=podman $wayland "$dev" gpu true
grep -q "): 109" "$host/build/driver-fault" || { echo "FAIL the note does not say which fault"; failures=$((failures + 1)); }
rm -f "$host/build/driver-fault"
expect "until somebody has found the cause" "RUN" -- VKPLAY_ENGINE=podman $wayland "$dev" gpu true
expect "a long run is stopped at the first fault" "FAULT" -- VKPLAY_ENGINE=podman STUMBLES=1 GOES_ON=2 VKPLAY_WATCH=0.3 $wayland "$dev" show
grep -q "stop -t 2 vkplay-on-the-card" "$work/stopped.log" 2> /dev/null || { echo "FAIL the long run went on"; failures=$((failures + 1)); }
rm -f "$host/build/driver-fault"
# Killed while its run is on the card; the fault after that belongs to somebody else.
: > "$work/stopped.log"
env PATH="$work/bin:$PATH" HOME="$work" VKPLAY_HOST_ROOT="$host" XDG_RUNTIME_DIR="$work/run" VKPLAY_ENGINE=podman VKPLAY_WATCH=0.3 TURN=killed WAYLAND_DISPLAY=wayland-0 \
    "$dev" gpu true > /dev/null 2>&1 &
killed=$!
sleep 1.5; kill -9 $killed; wait $killed 2> /dev/null; sleep 0.6
echo "kernel: NVRM: Xid (PCI:0000:01:00): 31, pid=8" >> "$work/kernel.log"
sleep 1.5
[ ! -s "$work/stopped.log" ] || { echo "FAIL a killed dev.sh still watches: $(cat "$work/stopped.log")"; failures=$((failures + 1)); }
rm -f "$work/turns.log"
expect "a killed run still has the card" "podman stop vkplay-on-the-card" "!show.sh" -- VKPLAY_ENGINE=podman LEFT_OVER=1 $wayland "$dev" show
flock "$work/run/vkplay-gpu.lock" sleep 3 &
sleep 0.5
expect "the card is taken" "Waiting" "show.sh" -- VKPLAY_ENGINE=podman $wayland "$dev" show
# Three stand in line behind somebody, 2 seconds each, and nobody waits longer than 4 for the one before. So the
# last gets the card only if its patience is not used up by the whole line.
flock "$work/run/vkplay-gpu.lock" sleep 2 &
mkdir -p "$work/run/vkplay-gpu.line" && : > "$work/run/vkplay-gpu.line/1.999999999"    # was killed while it waited
for turn in first second third; do
    sleep 0.4
    expect "in line: $turn" "Waiting" "RUN" -- VKPLAY_ENGINE=podman VKPLAY_WAIT=4 TURN=$turn $wayland "$dev" gpu true &
done
wait
[ "$(uniq "$work/turns.log" 2> /dev/null | tr '\n' ' ')" = "first second third " ] || { echo "FAIL the order of the line: $(cat "$work/turns.log")"; failures=$((failures + 1)); }
[ -z "$(ls "$work/run/vkplay-gpu.line")" ] || { echo "FAIL tickets are left over"; failures=$((failures + 1)); }
expect "the card brings the processor along" "--cpu-shares 4096" -- VKPLAY_ENGINE=docker $wayland "$dev" gpu true
expect "podman may not promise that" "!--cpu-shares" -- VKPLAY_ENGINE=podman $wayland "$dev" gpu true
expect "a shell does not get the card" "!nvidia.com" "lvp_icd" -- VKPLAY_ENGINE=podman $wayland "$dev" shell ls
# Docker adds as much swap as memory unless it is told not to; that froze the computer once.
expect "nothing swaps" "--memory 4g --memory-swap 4g" -- VKPLAY_ENGINE=docker VKPLAY_OPTIONS="--memory 4g" "$dev" shell ls
expect "nothing swaps without a limit of its own" "--memory-swap" -- VKPLAY_ENGINE=docker "$dev" shell ls
expect "whoever plays has no limit" "!--memory" "show.sh" -- VKPLAY_ENGINE=docker $wayland "$dev" show
expect "description out of date" "nvidia-ctk cdi generate" "!show.sh" -- VKPLAY_ENGINE=podman READY=126 $wayland "$dev" show
expect "no Vulkan driver inside" "nvidia_icd" "!show.sh" -- VKPLAY_ENGINE=podman READY=10 $wayland "$dev" show

expect "not built" "dev.sh build" "!show.sh" -- VKPLAY_ENGINE=podman READY=11 $wayland "$dev" show
expect "check before the first build" "not built yet" "no Vulkan device" "!--list-gpus" -- VKPLAY_ENGINE=podman READY=11 $wayland "$dev" check

expect "a build that fails" "!RUN" -- VKPLAY_ENGINE=podman BUILD=1 "$dev" build debug
expect "nothing is drawn with half of it" "dev.sh build debug" "!RUN" -- VKPLAY_ENGINE=podman $wayland "$dev" run debug
expect "not by another command either" "linux-debug failed" "!RUN" -- VKPLAY_ENGINE=podman $wayland "$dev" gpu build/linux-debug/some_test
expect "the other build is whole" "RUN" -- VKPLAY_ENGINE=podman $wayland "$dev" run
expect "tests do not begin after it" "!ctest" -- VKPLAY_ENGINE=podman BUILD=1 DISPLAY=:0 "$dev" test debug -R x
expect "until it is built" "!failed" -- VKPLAY_ENGINE=podman "$dev" build debug
expect "then it is drawn again" "RUN" -- VKPLAY_ENGINE=podman $wayland "$dev" run debug

computer no_toolkit; nvidia_driver; mkdir -p "$host/usr/bin" && printf '#!/bin/sh\n' > "$host/usr/bin/nvidia-ctk" && chmod +x "$host/usr/bin/nvidia-ctk"
expect "toolkit there, card not described" "nvidia-ctk cdi generate" "!show.sh" -- VKPLAY_ENGINE=podman $wayland "$dev" show
rm "$host/usr/bin/nvidia-ctk"
expect "no toolkit" "Container Toolkit is missing" "!show.sh" -- VKPLAY_ENGINE=podman $wayland "$dev" show
expect "no toolkit: tests do not fall back in silence" "VKPLAY_GPU=none" "!ctest" -- VKPLAY_ENGINE=podman DISPLAY=:0 "$dev" test

computer no_driver; nvidia_card
expect "NVIDIA card without its driver" "driver is not loaded" "!show.sh" -- VKPLAY_ENGINE=podman $wayland "$dev" show

computer amd; mkdir -p "$host/dev/dri"; : > "$host/dev/dri/renderD128"
expect "AMD or Intel, podman" "--device /dev/dri" "keep-groups" "!nvidia" -- VKPLAY_ENGINE=podman $wayland "$dev" show
expect "AMD or Intel, docker" "--device /dev/dri" "--group-add $(id -g)" "!nvidia" -- VKPLAY_ENGINE=docker $wayland "$dev" show

computer nothing
expect "no graphics card" "/dev/dri is empty" -- VKPLAY_ENGINE=podman $wayland "$dev" show

[ $failures = 0 ] && echo "dev.sh: all computers understood"
exit $((failures > 0))
