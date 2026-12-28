# Everything vkplay needs to build and run on Linux, except vkplay itself: the
# source is mounted (scripts/dev.sh), so the image is made once and not again
# when the code changes.
#
# Pinned here: Fedora's release, by the checksum of its image, and the
# validation layers. Pinned in CMake (cmake/LinuxInputs.cmake, CMakeLists.txt):
# the Vulkan headers, slangc and all libraries. Not pinned: the compiler and
# Mesa, which come as this Fedora ships them on the day the image is made.
FROM registry.fedoraproject.org/fedora:45@sha256:278bbb8021a5529d295f10999b12253c788bd9c51552637ce1e66386a9669ca0 AS compiler
RUN dnf -y --setopt=install_weak_deps=False install \
        gcc-c++ cmake ninja-build git-core python3 \
        wayland-devel libxkbcommon-devel \
        libX11-devel libxcb-devel libXrandr-devel libXinerama-devel libXcursor-devel libXi-devel \
    && dnf clean all

# The validation layers judge every test, so they are the same version as in
# the Windows SDK. Khronos publishes only the source; Fedora's package is
# another version, and a new one with every update. Takes a few minutes, once.
FROM compiler AS layers
ARG LAYERS_COMMIT=8f746234a8b4db6e0f1f2c24124b9135d7a4b81f
ARG JOBS=
WORKDIR /layers
RUN git init -q . \
    && git fetch -q --depth 1 https://github.com/KhronosGroup/Vulkan-ValidationLayers.git ${LAYERS_COMMIT} \
    && git checkout -q FETCH_HEAD \
    && CMAKE_BUILD_PARALLEL_LEVEL=${JOBS:-$(nproc)} cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DUPDATE_DEPS=ON -DBUILD_TESTS=OFF -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_INSTALL_LIBDIR=lib64 \
    && cmake --build build -j ${JOBS:-$(nproc)} \
    && DESTDIR=/installed cmake --install build --strip

FROM compiler
# To run it: the loader, Mesa (AMD, Intel, and lavapipe, which draws on the
# CPU), and what GLFW loads when it opens a window. libglvnd: NVIDIA's driver,
# which comes from the host, needs its libraries. Xvfb and Weston: an X11 and a
# Wayland screen that nobody sees, for the tests that open a window. numpy and
# Pillow: for tools/films, which judges anything that moves.
RUN dnf -y --setopt=install_weak_deps=False install \
        vulkan-loader vulkan-tools mesa-vulkan-drivers \
        libglvnd-glx libglvnd-egl mesa-libgbm libdecor \
        xorg-x11-server-Xvfb weston \
        gdb python3-numpy python3-pillow \
    && dnf clean all
COPY --from=layers /installed/ /
# What miniaudio looks for when it opens the loudspeakers. By itself, so that a change here does not fetch all of the above again.
RUN dnf -y --setopt=install_weak_deps=False install pulseaudio-libs alsa-lib && dnf clean all
# Nobody works as root in here. dev.sh and VS Code give this user the number
# of the person outside, so that files in the project stay theirs.
RUN useradd --create-home vkplay && install -d -o vkplay -g vkplay /vkplay /vkplay/build
USER vkplay
WORKDIR /vkplay
