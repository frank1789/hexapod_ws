#!/usr/bin/env bash
# -*- coding: utf-8 -*-
#
# Open Intel's RealSense Viewer, or any other tool of librealsense, out of the
# robot image: nothing is installed on the host.
#
#   scripts/realsense-viewer.sh                          # the viewer, on this desktop
#   scripts/realsense-viewer.sh rs-enumerate-devices -s  # which camera, which firmware
#   scripts/realsense-viewer.sh rs-motion                # the IMU as a moving picture
#
# The image carries the tools already, because the ROS package of librealsense
# ships them. Ubuntu has no package of its own for them, and Intel's repository
# stops several releases short of the one this machine runs.
#
# Only one program can hold the camera. Stop the service that has it first,
#
#   docker compose stop camera
#
# and start it again when the window is closed.
#
# The container this starts is wider than the `camera` service, on purpose and
# for as long as the window is open: it runs as root, without the AppArmor
# profile, with /sys/devices writable. That is what the IMU needs on a kernel
# with the HID sensor drivers — see compose.imu.yaml, which this repeats — and
# a tool for looking at the camera should show the IMU without a udev rule
# having been installed first. It has no network.

set -euo pipefail

readonly IMAGE="hexapod:${HEXAPOD_TAG:-latest}"

if ! docker image inspect "${IMAGE}" >/dev/null 2>&1; then
  echo "realsense-viewer: the image ${IMAGE} is not built: docker compose build" >&2
  exit 1
fi

holder="$(docker ps --filter name=hexapod-camera --format '{{.Names}}')"
if [ -n "${holder}" ]; then
  echo "realsense-viewer: ${holder} holds the camera: docker compose stop camera" >&2
  exit 1
fi

if [ "$#" -eq 0 ]; then
  set -- realsense-viewer
fi

arguments=(
  --rm
  --user 0
  --network none
  --ipc host
  --volume /dev:/dev
  --volume /sys/devices:/sys/devices
  --security-opt apparmor=unconfined
  --device-cgroup-rule "c 81:* rmw"   # /dev/video*
  --device-cgroup-rule "c 189:* rmw"  # /dev/bus/usb/*
  --device-cgroup-rule "c 226:* rmw"  # /dev/dri/*, so the viewer draws on the GPU
)

# The major number of /dev/iio:device* is given out when the IIO core loads.
# Without it there is no IMU to show, and the camera still works.
iio_major="$(awk '$2 == "iio" {print $1}' /proc/devices)"
if [ -n "${iio_major}" ]; then
  arguments+=(--device-cgroup-rule "c ${iio_major}:* rmw")
else
  echo "realsense-viewer: this kernel has no IIO devices, the IMU will not appear" >&2
fi

# A window needs the display of whoever runs this. Under Wayland the X server
# is Xwayland, and its key is a file whose name changes at every login.
if [ -n "${DISPLAY:-}" ]; then
  arguments+=(--env "DISPLAY=${DISPLAY}" --volume /tmp/.X11-unix:/tmp/.X11-unix)
  if [ -n "${XAUTHORITY:-}" ] && [ -f "${XAUTHORITY}" ]; then
    arguments+=(--env XAUTHORITY=/tmp/.Xauthority --volume "${XAUTHORITY}:/tmp/.Xauthority:ro")
  fi
elif [ "$1" = "realsense-viewer" ]; then
  echo "realsense-viewer: DISPLAY is not set; run this from a terminal of the desktop" >&2
  exit 1
fi

if [ -t 0 ] && [ -t 1 ]; then
  arguments+=(--interactive --tty)
fi

exec docker run "${arguments[@]}" "${IMAGE}" "$@"
