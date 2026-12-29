#!/usr/bin/env bash
# -*- coding: utf-8 -*-
#
# Build the HID sensor drivers of the kernel as modules, for a kernel that was
# built without them. The IMU of a RealSense D455 is a HID sensor hub: without
# these five modules librealsense says "No HID info provided, IMU is disabled"
# and the camera has neither accelerometer nor gyroscope. The kernel of
# Raspberry Pi OS is such a kernel (CONFIG_HID_SENSOR_HUB is not set).
#
#   scripts/build-hid-sensor-modules.sh          # build, install, load
#
# Run it on the machine the camera is plugged into, and again after every
# update of its kernel: the modules are built for the running kernel only, and
# a new kernel starts without them. Then run scripts/configure-machine.sh,
# which finds the IMU and writes what compose.imu.yaml needs.
#
# What it does:
#   - takes the sources of the running kernel's version from the stable tree
#     (the drivers are not in the headers package), into ~/hid-sensor-modules
#   - builds them against the installed headers of the running kernel
#   - installs them under /lib/modules/<kernel>/extra/hid-sensor
#   - loads them now, and at every start (/etc/modules-load.d/hid-sensor.conf)
#
# It needs the headers of the running kernel (linux-headers-rpi-v8 on a Pi 4),
# gcc, make, curl and sudo. It was run on a Raspberry Pi 4 with the kernel
# 6.12.119+rpt-rpi-v8 on 29 December 2026; no other kernel was tried.

set -euo pipefail

KERNEL="$(uname -r)"
readonly KERNEL
readonly HEADERS="/lib/modules/${KERNEL}/build"
readonly WORK="${HID_SENSOR_WORK:-${HOME}/hid-sensor-modules}"
# 6.12.119+rpt-rpi-v8 -> 6.12.119: the tag of the stable tree.
readonly VERSION="${HID_SENSOR_KERNEL_VERSION:-${KERNEL%%[-+]*}}"
readonly SOURCE="https://raw.githubusercontent.com/gregkh/linux/v${VERSION}"

readonly FILES=(
  drivers/hid/hid-sensor-hub.c
  drivers/hid/hid-ids.h
  drivers/iio/common/hid-sensors/hid-sensor-attributes.c
  drivers/iio/common/hid-sensors/hid-sensor-trigger.c
  drivers/iio/common/hid-sensors/hid-sensor-trigger.h
  drivers/iio/accel/hid-sensor-accel-3d.c
  drivers/iio/gyro/hid-sensor-gyro-3d.c
)

fail() {
  echo "build-hid-sensor-modules: $*" >&2
  exit 1
}

if grep -qs '^CONFIG_HID_SENSOR_HUB=[ym]' "${HEADERS}/.config"; then
  echo "build-hid-sensor-modules: the kernel ${KERNEL} has the drivers already"
  exit 0
fi

[[ -d "${HEADERS}" ]] || fail "no headers for the kernel ${KERNEL} in ${HEADERS}: install them first"
for tool in gcc make curl sudo; do
  command -v "${tool}" >/dev/null || fail "${tool} is not installed"
done

mkdir -p "${WORK}"
cd "${WORK}"

for file in "${FILES[@]}"; do
  curl -fsSL -o "$(basename "${file}")" "${SOURCE}/${file}" ||
    fail "could not fetch ${file} of the kernel ${VERSION} from ${SOURCE}"
done

# In the kernel tree the two sensors reach the trigger header by a relative
# path; here every file is in one directory.
sed -i 's#"../common/hid-sensors/hid-sensor-trigger.h"#"hid-sensor-trigger.h"#' \
  hid-sensor-accel-3d.c hid-sensor-gyro-3d.c

cat >Kbuild <<'EOF'
obj-m += hid-sensor-hub.o hid-sensor-iio-common.o hid-sensor-trigger.o
obj-m += hid-sensor-accel-3d.o hid-sensor-gyro-3d.o
hid-sensor-iio-common-y := hid-sensor-attributes.o
EOF

make -C "${HEADERS}" M="${WORK}" modules

readonly TARGET="/lib/modules/${KERNEL}/extra/hid-sensor"
sudo install -d "${TARGET}"
sudo install -m 644 ./*.ko "${TARGET}/"
sudo depmod -a

printf 'hid-sensor-accel-3d\nhid-sensor-gyro-3d\n' |
  sudo tee /etc/modules-load.d/hid-sensor.conf >/dev/null
sudo modprobe hid-sensor-accel-3d
sudo modprobe hid-sensor-gyro-3d

echo "build-hid-sensor-modules: loaded for the kernel ${KERNEL}."
echo "With the camera plugged in, /sys/bus/iio/devices should list accel_3d and gyro_3d:"
cat /sys/bus/iio/devices/iio:device*/name 2>/dev/null || echo "  (none: is the camera plugged in?)"
echo "Now run scripts/configure-machine.sh."
