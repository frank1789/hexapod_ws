#!/usr/bin/env bash
# -*- coding: utf-8 -*-
#
# Work out which services of compose.yaml this machine should run, and write
# that to .env, where docker compose reads it by itself. Run it once on each
# machine, and again when what is plugged into it changes:
#
#   scripts/configure-machine.sh             # look at the machine and decide
#   scripts/configure-machine.sh robot       # or say it: robot, station, all,
#   scripts/configure-machine.sh camera dashboard   # or name the services
#   docker compose up -d
#
# Compose cannot look at the machine: it has profiles, and it takes the list of
# them from COMPOSE_PROFILES. This script is the looking. What it decides:
#
#   a Raspberry Pi      motion, the legs; and camera, if a RealSense is on USB
#   any other machine   streaming and dashboard; and camera, if a RealSense is
#                       on USB, because a camera plugged in here is published
#                       from here
#
# It also writes the numbers of the groups that own the devices, which differ
# from one distribution to the next and are otherwise the defaults of the Pi
# compose.yaml was written on.
#
# And, where the IMU of a D455 can be read, the two lines compose.imu.yaml needs:
# HEXAPOD_IIO_MAJOR and COMPOSE_FILE. The kernel gives the number out anew when it
# starts, and another one leaves the camera node without its IMU and then without
# any picture: run this again after an update of the kernel. HEXAPOD_WITH_IMU=true
# is still yours to write: it is what switches the IMU on.
#
# Only the lines this script owns are replaced. Anything else in .env stays.

set -euo pipefail

WORKSPACE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
readonly WORKSPACE
readonly ENV_FILE="${WORKSPACE}/.env"
readonly IMAGE_GROUP="1000"
readonly REALSENSE_VENDOR="8086"
# D415, D435, D435i, D455: the depth cameras the image has a driver for.
readonly REALSENSE_PRODUCTS="0ad3 0b07 0b3a 0b5c"
# How the path of an IIO device of the D455 names the camera it sits in.
readonly IMU_IN_PATH="8086:0B5C"
readonly IMU_GROUP="video"
readonly IMU_COMPOSE_FILES="compose.yaml:compose.imu.yaml"

is_raspberry_pi() {
  [ -r /proc/device-tree/model ] && grep -qa "Raspberry Pi" /proc/device-tree/model
}

has_realsense() {
  local device vendor product
  for device in /sys/bus/usb/devices/*; do
    [ -r "${device}/idVendor" ] || continue
    vendor="$(cat "${device}/idVendor")"
    product="$(cat "${device}/idProduct")"
    if [ "${vendor}" = "${REALSENSE_VENDOR}" ] && [[ " ${REALSENSE_PRODUCTS} " == *" ${product} "* ]]; then
      return 0
    fi
  done
  return 1
}

# Says of the IMU of the camera: none, closed or open. Closed is one the kernel
# shows and the container could not use, because the rules of
# docker/99-hexapod-realsense-imu.rules were not applied to it. That is asked of
# the devices and not of /etc: a rule that is installed may not have run yet.
imu_state() {
  local device state="none"
  for device in /sys/bus/iio/devices/iio:device*; do
    [[ "$(readlink -f "${device}")" == *"${IMU_IN_PATH}"* ]] || continue
    if [ "$(stat -c %G "/dev/$(basename "${device}")" 2>/dev/null)" != "${IMU_GROUP}" ]; then
      echo "closed"
      return
    fi
    state="open"
  done
  echo "${state}"
}

iio_major() {
  awk '$2 == "iio" {print $1}' /proc/devices
}

# The value a variable has in .env, or nothing.
value_of() {
  [ -f "${ENV_FILE}" ] || return 0
  sed -n "s/^$1=//p" "${ENV_FILE}" | tail -n 1
}

# Prints the number of a group. A machine with no such group has no such
# device either, and gets the group the image's user is in already, which adds
# nothing. Leaving the variable out instead would bring back the default of
# compose.yaml, the number of that group on a Pi, and that number may be
# another group's here: 994 is i2c there and input on Ubuntu, and compose
# refuses a file whose group_add names one group twice.
group_id() {
  local number
  number="$(getent group "$1" | cut -d: -f3)"
  echo "${number:-${IMAGE_GROUP}}"
}

# Replaces the line that sets a variable, or adds it; removes it when the
# value is empty, so that the default of compose.yaml applies again.
set_variable() {
  local name="$1" value="$2" kept
  kept="$(mktemp)"
  if [ -f "${ENV_FILE}" ]; then
    grep -v "^${name}=" "${ENV_FILE}" >"${kept}" || true
  fi
  if [ -n "${value}" ]; then
    echo "${name}=${value}" >>"${kept}"
  fi
  cat "${kept}" >"${ENV_FILE}"
  rm -f -- "${kept}"
}

decide() {
  local profiles=()
  if is_raspberry_pi; then
    profiles+=(motion)
  else
    profiles+=(streaming dashboard)
  fi
  if has_realsense; then
    profiles+=(camera)
  fi
  echo "${profiles[*]}"
}

if [ "$#" -eq 0 ]; then
  chosen="$(decide)"
  reason="found by looking at this machine"
else
  chosen="$*"
  reason="as asked"
fi

for profile in ${chosen}; do
  case "${profile}" in
    robot | station | all | motion | camera | streaming | dashboard) ;;
    *)
      echo "configure-machine: '${profile}' is not a profile of compose.yaml" >&2
      echo "  robot, station, all, or any of: motion camera streaming dashboard" >&2
      exit 2
      ;;
  esac
done
chosen="${chosen// all/ robot station}"
chosen="${chosen/#all/robot station}"

set_variable COMPOSE_PROFILES "${chosen// /,}"
set_variable HEXAPOD_I2C_GID "$(group_id i2c)"
set_variable HEXAPOD_INPUT_GID "$(group_id input)"
set_variable HEXAPOD_VIDEO_GID "$(group_id video)"

compose_files="$(value_of COMPOSE_FILE)"
imu="$(imu_state)"
if [ "${imu}" = "open" ]; then
  set_variable HEXAPOD_IIO_MAJOR "$(iio_major)"
  if [ -z "${compose_files}" ]; then
    set_variable COMPOSE_FILE "${IMU_COMPOSE_FILES}"
  elif [[ ":${compose_files}:" != *":compose.imu.yaml:"* ]]; then
    echo "configure-machine: COMPOSE_FILE is yours and stays; the IMU needs compose.imu.yaml in it" >&2
  fi
elif [ "${compose_files}" = "${IMU_COMPOSE_FILES}" ]; then
  set_variable COMPOSE_FILE ""
  set_variable HEXAPOD_IIO_MAJOR ""
fi

if is_raspberry_pi; then
  machine="a Raspberry Pi"
else
  machine="not a Raspberry Pi ($(uname -m))"
fi
if has_realsense; then
  camera="a RealSense is on USB"
else
  camera="no RealSense on USB"
fi

echo "configure-machine: ${machine}, ${camera}"
case "${imu}" in
  open) echo "configure-machine: its IMU can be read; HEXAPOD_WITH_IMU=true in .env switches it on" ;;
  closed)
    echo "configure-machine: its IMU cannot be read by the group ${IMU_GROUP}: install" >&2
    echo "  docker/99-hexapod-realsense-imu.rules as it says, and run this again" >&2
    ;;
esac
if [ "${imu}" != "open" ] && [ "$(value_of HEXAPOD_WITH_IMU)" = "true" ]; then
  echo "configure-machine: HEXAPOD_WITH_IMU=true, and there is no IMU to read: the camera" >&2
  echo "  will send no picture at all until that line is gone or the IMU is there" >&2
fi
echo "configure-machine: profiles ${chosen// /, } (${reason})"
echo "configure-machine: wrote ${ENV_FILE}:"
sed 's/^/  /' "${ENV_FILE}"
echo "configure-machine: now 'docker compose up -d' starts:"
(cd "${WORKSPACE}" && docker compose config --services | sed 's/^/  /')
