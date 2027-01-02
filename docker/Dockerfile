# syntax=docker/dockerfile:1
#
# Runtime image for hexapod_ws on a Raspberry Pi 4 Model B or a Raspberry Pi 5.
#
# The builder compiles the workspace, viewer-build exports the Godot viewer, and
# the runtime image carries only what is needed to run them. The compiler,
# vcpkg, the sources, the object files, Godot and its templates stay behind, so
# the image that ships to the robot is a fraction of the size.
#
#   docker build -f docker/Dockerfile -t hexapod:latest .
#   scripts/export-viewer.sh        # the viewer as a Linux and a Windows program
#   scripts/check-viewer.sh         # does the viewer work with this Godot?
#   docker buildx build --platform linux/arm64 -f docker/Dockerfile -t hexapod:latest .
#
# Every version-specific value is an ARG: upgrading ROS is one line here or one
# line in compose.yaml, and nothing below hard-codes a distribution.

ARG ROS_DISTRO=jazzy

# ----------------------------------------------------------------- build stage
FROM ros:${ROS_DISTRO}-ros-base AS builder

ARG ROS_DISTRO
ARG VCPKG_REF=2026.07.29

# vcpkg owns fmt, ZeroMQ, cppzmq, Eigen and nlohmann-json — see vcpkg.json at
# the root of the workspace. It builds them from source, which on arm64 is the
# only option anyway; paid once here and cached in this layer, it costs nothing
# on a rebuild that only touches the robot's own sources.
ENV VCPKG_ROOT=/opt/vcpkg \
    VCPKG_INSTALLED=/opt/vcpkg_installed \
    VCPKG_DISABLE_METRICS=1 \
    VCPKG_FORCE_SYSTEM_BINARIES=1 \
    DEBIAN_FRONTEND=noninteractive

SHELL ["/bin/bash", "-o", "pipefail", "-c"]

# curl, zip, unzip and tar are vcpkg's own requirements; the rest is what the
# workspace needs to compile. liblua5.3-dev carries lua.h, which the reference
# Lua fallback needs and the interpreter package does not; LuaJIT, which CMake
# prefers, comes from vcpkg.
#
# CMake comes from Kitware rather than Ubuntu, and it is what makes
# VCPKG_FORCE_SYSTEM_BINARIES above workable. vcpkg's port scripts call
# string(JSON ... STRING_ENCODE), which arrived in CMake 3.31; this image's base
# carries 3.28, and against it vcpkg fails on the first port before compiling a
# line:
#
#   CMake Error at scripts/cmake/z_vcpkg_spdx.cmake:15 (string):
#     string sub-command JSON got an invalid mode 'STRING_ENCODE'
#
# Kitware publishes noble packages for arm64 as well as amd64, so this works
# whether the image is built on the Pi or cross-built on a workstation. The same
# block is in .devcontainer/Dockerfile.ros2; keep the two in step.
RUN apt-get update \
    && apt-get install -y --no-install-recommends ca-certificates curl \
    && curl -fsSL https://apt.kitware.com/keys/kitware-archive-latest.asc \
        -o /usr/share/keyrings/kitware-archive-keyring.asc \
    && echo "deb [signed-by=/usr/share/keyrings/kitware-archive-keyring.asc] https://apt.kitware.com/ubuntu/ $(. /etc/os-release && echo "${VERSION_CODENAME}") main" \
        > /etc/apt/sources.list.d/kitware.list \
    && apt-get update \
    && apt-get install -y --no-install-recommends \
        ca-certificates \
        curl \
        gnupg \
        lsb-release \
    && curl -fsSL https://apt.kitware.com/keys/kitware-archive-latest.asc | gpg --dearmor -o /usr/share/keyrings/kitware-archive-keyring.gpg \
    && echo "deb [signed-by=/usr/share/keyrings/kitware-archive-keyring.gpg] https://apt.kitware.com/ubuntu/ $(lsb_release -cs) main" | tee /etc/apt/sources.list.d/kitware.list >/dev/null \
    && apt-get update \
    && apt-get install -y --no-install-recommends \
        build-essential \
        cmake \
        git \
        libi2c-dev \
        liblua5.3-dev \
        lua5.3 \
        ninja-build \
        pkg-config \
        python3-pip \
        tar \
        unzip \
        zip \
    && cmake --version \
    && rm -rf /var/lib/apt/lists/*

RUN git clone --depth 1 --branch "${VCPKG_REF}" https://github.com/microsoft/vcpkg.git "${VCPKG_ROOT}" \
    && "${VCPKG_ROOT}/bootstrap-vcpkg.sh" -disableMetrics

# Only the manifest and its configuration are copied first, so editing a source
# file does not throw away the hours of third-party compilation cached in this
# layer.
#
# vcpkg-configuration.json pins the port versions to a baseline commit of the
# microsoft/vcpkg git registry, which vcpkg fetches into its own cache. The
# clone above tracks master and supplies only the tool, so an image built today
# and one built next month install the same dependency versions. A
# builtin-baseline would express the same intent and cannot be used here: it is
# read out of the shallow clone, which stops containing the commit the moment
# master moves.
WORKDIR /ws
COPY vcpkg.json vcpkg-configuration.json /ws/

# The triplet follows the architecture of the machine doing the build, which is
# what makes the same Dockerfile work on arm64 and on an x86 workstation.
RUN VCPKG_TRIPLET="$(uname -m | sed 's/aarch64/arm64-linux/; s/x86_64/x64-linux/')" \
    && echo "${VCPKG_TRIPLET}" > /opt/vcpkg_triplet \
    && "${VCPKG_ROOT}/vcpkg" install \
        --x-manifest-root=/ws \
        --x-install-root="${VCPKG_INSTALLED}" \
        --triplet "${VCPKG_TRIPLET}" \
        --clean-after-build

# The message with the place of one lens of the camera to the other, which the
# depth preview reads. The runtime stage gets it with realsense2-camera. Down
# here, so that adding it does not resolve the vcpkg manifest again.
RUN apt-get update \
    && apt-get install -y --no-install-recommends "ros-${ROS_DISTRO}-realsense2-camera-msgs" \
    && rm -rf /var/lib/apt/lists/*

# The viewer is no ROS package, and leaving it out keeps an edit of it from
# compiling the workspace again.
COPY --exclude=hexapod_viewer src /ws/src

# VCPKG_MANIFEST_MODE is off on purpose: the manifest was already resolved
# above, once, for the whole workspace. Left on, every colcon package would try
# to resolve it again for itself.
#
# clang-tidy is not run here. It runs in the dev container, where it is part of
# the compilation; a release image should not fail to build over a lint finding.
#
# How many packages at once, and how many files of each. The robot software may
# run on the machine that builds, and one file of it takes 1.3 GB to compile:
# left to itself colcon takes every core, and that has stalled the camera. A
# machine with nothing else to do can ask for more, see doc/docker.md. Declared
# here and not above, or changing them would compile the libraries again.
ARG COLCON_WORKERS=1
ARG MAKE_JOBS=2
RUN VCPKG_TRIPLET="$(cat /opt/vcpkg_triplet)" \
    && source "/opt/ros/${ROS_DISTRO}/setup.bash" \
    && MAKEFLAGS="-j${MAKE_JOBS}" colcon build \
        --parallel-workers "${COLCON_WORKERS}" \
        --merge-install \
        --cmake-args \
            -DCMAKE_BUILD_TYPE=Release \
            -DHEXAPOD_ENABLE_CLANG_TIDY=OFF \
            -DCMAKE_TOOLCHAIN_FILE="${VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake" \
            -DVCPKG_MANIFEST_MODE=OFF \
            -DVCPKG_INSTALLED_DIR="${VCPKG_INSTALLED}" \
            -DVCPKG_TARGET_TRIPLET="${VCPKG_TRIPLET}"

# ---------------------------------------------------------------- Godot stage
# The engine, and of its export templates the three this project uses. Both are
# the files of the official release, checked against its SHA512-SUMS.txt. The
# archive of the templates holds every platform and is 1.3 GB, so it is deleted
# in the layer that downloads it.
#
# Always the latest stable version: scripts/check-godot-release.sh says when
# there is a newer one, and what to do then. This is the only place that names it.
#
# On x86-64 only: a Pi would spend its time on a viewer that the station serves.
FROM ros:${ROS_DISTRO}-ros-base AS godot

ARG GODOT_VERSION=4.8
ARG GODOT_ENGINE_SHA512=3b56f9fe8f0ea24c9af9ed820d6f7897664aef4aa0fba5fa8cfc2ed6022782bba1a7a1ca69b940e680b0e942b3e154c651db1609c9eb9c96f31f2fad8352193b
ARG GODOT_TEMPLATES_SHA512=1a9f118018565249d83751c9278940b08c1c00bf5c02951a55741a122cefed497fe7178832ec3818b3887f7adab03b0e4f07b0526080325292d2a08679f7e307
ENV DEBIAN_FRONTEND=noninteractive

SHELL ["/bin/bash", "-o", "pipefail", "-c"]

RUN mkdir -p /opt/godot \
    && if [ "$(uname -m)" = x86_64 ]; then \
        release="https://github.com/godotengine/godot/releases/download/${GODOT_VERSION}-stable" \
        && engine="Godot_v${GODOT_VERSION}-stable_linux.x86_64" \
        && templates="/root/.local/share/godot/export_templates/${GODOT_VERSION}.stable" \
        && apt-get update \
        && apt-get install -y --no-install-recommends ca-certificates curl unzip \
        && rm -rf /var/lib/apt/lists/* \
        && curl -fsSL --retry 3 -o /tmp/engine.zip "${release}/${engine}.zip" \
        && echo "${GODOT_ENGINE_SHA512}  /tmp/engine.zip" | sha512sum -c - \
        && unzip -q /tmp/engine.zip "${engine}" -d /tmp \
        && install -m 0755 "/tmp/${engine}" /opt/godot/godot \
        && curl -fsSL --retry 3 -o /tmp/templates.tpz "${release}/Godot_v${GODOT_VERSION}-stable_export_templates.tpz" \
        && echo "${GODOT_TEMPLATES_SHA512}  /tmp/templates.tpz" | sha512sum -c - \
        && mkdir -p "${templates}" \
        && unzip -q -j /tmp/templates.tpz \
            templates/version.txt \
            templates/web_nothreads_release.zip \
            templates/linux_release.x86_64 \
            templates/windows_release_x86_64.exe \
            -d "${templates}" \
        && rm -f /tmp/engine.zip "/tmp/${engine}" /tmp/templates.tpz; \
    fi

# --------------------------------------------------------- viewer build stage
# One project, three exports. The web one is compressed here, once, and the
# gateway sends the compressed copy to every browser that takes it.
FROM godot AS viewer-build

COPY src/hexapod_viewer /viewer
WORKDIR /viewer

# An export that failed may still end with 0, so the files are looked for too.
#
# The first import opens the theme before it has imported the fonts the theme
# names, and complains; they are in the exports all the same. So its words are
# dropped, and a second import, where everything is there, must have none.
#
# The names of the files of an export stand in it as plain text: the web page has
# nothing of the plugin for splats, and the programs have it with its licence. All
# three have the points of the room.
RUN mkdir -p /out/web /out/linux /out/windows \
    && if [ ! -x /opt/godot/godot ]; then \
        echo "no Godot on $(uname -m): the image will have no web viewer"; \
    else \
        { /opt/godot/godot --headless --import >/dev/null 2>&1 || true; } \
        && /opt/godot/godot --headless --import 2>&1 | tee /tmp/import.log \
        && ! grep -E 'ERROR|Failed' /tmp/import.log \
        && /opt/godot/godot --headless --export-release Web /out/web/index.html \
        && /opt/godot/godot --headless --export-release Linux /out/linux/hexapod-viewer.x86_64 \
        && /opt/godot/godot --headless --export-release Windows /out/windows/hexapod-viewer.exe \
        && test -s /out/web/index.wasm -a -s /out/web/index.pck \
        && test -s /out/linux/hexapod-viewer.x86_64 -a -s /out/windows/hexapod-viewer.exe \
        && ! grep -aoE 'addons/gdgs|splat_[a-z]+\.gd' /out/web/index.pck \
        && grep -aqF points.gdshader /out/web/index.pck \
        && grep -aqF points.gdshader /out/linux/hexapod-viewer.x86_64 \
        && grep -aqF points.gdshader /out/windows/hexapod-viewer.exe \
        && grep -aqF addons/gdgs/LICENSE /out/linux/hexapod-viewer.x86_64 \
        && grep -aqF addons/gdgs/LICENSE /out/windows/hexapod-viewer.exe \
        && gzip -9 -k /out/web/*.wasm /out/web/*.js /out/web/*.pck /out/web/*.html \
        && ls -l /out/*; \
    fi

# The two programs alone, for `docker build --output`: scripts/export-viewer.sh.
FROM scratch AS viewer-apps
COPY --from=viewer-build /out/linux /out/windows /

# --------------------------------------------------------------- runtime stage
FROM ros:${ROS_DISTRO}-ros-base AS runtime

ARG ROS_DISTRO
ARG MEDIAMTX_VERSION=1.20.0
ENV ROS_DISTRO=${ROS_DISTRO} \
    DEBIAN_FRONTEND=noninteractive

SHELL ["/bin/bash", "-o", "pipefail", "-c"]

# Runtime libraries only, no -dev packages. vcpkg links fmt, ZeroMQ and the rest
# statically, so they need nothing here; Lua and I2C come from the distribution
# and do.
#
# i2c-tools is kept deliberately: when a joint does not move, the first question
# is whether the boards answer, and answering it inside the container beats
# guessing from outside it.
#
# ffmpeg is the RTSP streaming path: hexapod_stream_node pipes raw frames into
# it. The node itself is C++ and needs nothing here; numpy and OpenCV, which the
# Python script it replaced asked for, are no longer named.
RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        curl \
        ffmpeg \
        i2c-tools \
        libi2c0 \
        liblua5.3-0 \
        ros-${ROS_DISTRO}-compressed-image-transport \
        ros-${ROS_DISTRO}-image-transport \
        ros-${ROS_DISTRO}-joy \
        ros-${ROS_DISTRO}-robot-state-publisher \
        ros-${ROS_DISTRO}-realsense2-camera \
        ros-${ROS_DISTRO}-realsense2-description \
    && rm -rf /var/lib/apt/lists/*

# MediaMTX is the RTSP server. It ships as one static binary with no packaging
# in any distribution, so it is fetched by pinned version rather than installed;
# the architecture suffix follows the build machine, the way the vcpkg triplet
# does in the builder stage.
RUN MEDIAMTX_ARCH="$(uname -m | sed 's/aarch64/arm64/; s/x86_64/amd64/')" \
    && curl -fsSL -o /tmp/mediamtx.tar.gz \
        "https://github.com/bluenviron/mediamtx/releases/download/v${MEDIAMTX_VERSION}/mediamtx_v${MEDIAMTX_VERSION}_linux_${MEDIAMTX_ARCH}.tar.gz" \
    && tar -xzf /tmp/mediamtx.tar.gz -C /usr/local/bin mediamtx \
    && chmod 0755 /usr/local/bin/mediamtx \
    && rm -f /tmp/mediamtx.tar.gz \
    && mediamtx --version

COPY --from=builder /ws/install /opt/hexapod
# Empty on arm64; the gateway then says so to a browser.
COPY --from=viewer-build /out/web /opt/hexapod-viewer/web
COPY --chmod=0755 docker/entrypoint.sh /usr/local/bin/entrypoint.sh
COPY --chmod=0755 docker/hexapod-stream.sh /usr/local/bin/hexapod-stream

# The container runs as a normal user in the i2c, input, and video groups. Root
# would work, but a process that can reach every device on the bus is not what
# should be listening on a network port.
ARG USERNAME=hexapod
ARG USER_UID=1000
ARG USER_GID=1000
RUN if getent passwd ${USER_UID} >/dev/null; then \
        userdel -r "$(getent passwd ${USER_UID} | cut -d: -f1)" 2>/dev/null || true; \
    fi \
    && groupadd --gid ${USER_GID} ${USERNAME} \
    && useradd --uid ${USER_UID} --gid ${USER_GID} --create-home --shell /bin/bash ${USERNAME} \
    && groupadd -f i2c \
    && groupadd -f input \
    && groupadd -f video \
    && usermod -aG i2c,input,video ${USERNAME}

USER ${USERNAME}
WORKDIR /opt/hexapod

# The ZeroMQ endpoints of the bridge, the gateway of the viewer, and the three
# ways the camera streams leave the container. Publishing any of them is
# compose's business.
EXPOSE 5556 5557 5558 5559 8090 8554 8888 8889

ENTRYPOINT ["/usr/local/bin/entrypoint.sh"]
CMD ["ros2", "launch", "hexapod_bridge", "hexapod.launch.py"]

# --------------------------------------------------------- viewer check stage
# The runtime image with the engine and the project: scripts/check-viewer.sh runs
# the viewer against the gateway of the image. Never part of what is shipped.
FROM runtime AS viewer-check
COPY --from=godot /opt/godot /opt/godot
COPY --chown=hexapod:hexapod src/hexapod_viewer /home/hexapod/src/hexapod_viewer
COPY src/hexapod_gateway/test/fixtures /home/hexapod/src/hexapod_gateway/test/fixtures
# The tests hold the model of the viewer against the URDF.
COPY src/hexapod_description/urdf /home/hexapod/src/hexapod_description/urdf
# And what turns its body against the lengths of the legs.
COPY src/hexapod_model/config /home/hexapod/src/hexapod_model/config
ENV GODOT=/opt/godot/godot
CMD ["/home/hexapod/src/hexapod_viewer/test/check.sh"]

# ------------------------------------------------------------------ the image
# Last, so that a build that names no target makes the runtime image.
FROM runtime
