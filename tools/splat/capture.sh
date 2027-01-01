#!/usr/bin/env bash
#
# Record the depth camera of the robot for a splat, from the station:
#
#   tools/splat/capture.sh <new folder> [the options of capture_recording.py]
#
# The camera has to run and to stand still. This reads topics inside the dashboard container, which
# has ROS and is on the graph of the robot, and brings the recording here. It starts and
# changes nothing, and leaves nothing in the container. HEXAPOD_CAPTURE_CONTAINER names another one.

set -euo pipefail

readonly CONTAINER="${HEXAPOD_CAPTURE_CONTAINER:-hexapod-dashboard}"
here="$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")"

if [ $# -lt 1 ] || [[ "$1" == -* ]]; then
  echo "usage: $0 <new folder> [--pictures N] [--timeout S] [--camera /d455] [--without-gravity]" >&2
  exit 2
fi
readonly OUT="$1"
shift
if [ -e "${OUT}" ]; then
  echo "capture: ${OUT} is there already" >&2
  exit 1
fi

inside="$(docker exec "${CONTAINER}" mktemp -d)"
trap 'docker exec "${CONTAINER}" rm -rf -- "${inside}"' EXIT
tar -C "${here}" -cf - camera_recording.py capture_recording.py |
  docker exec -i "${CONTAINER}" tar -C "${inside}" -xf -
# The names of ROS come from the setup files, and the words in single quotes are for the other shell.
# shellcheck disable=SC2016
docker exec "${CONTAINER}" bash -c \
  'source "/opt/ros/${ROS_DISTRO}/setup.bash" && source /opt/hexapod/setup.bash && cd "$0" &&
   exec nice -n 19 python3 capture_recording.py recording "$@"' "${inside}" "$@"
mkdir -p -- "${OUT}"
docker exec "${CONTAINER}" tar -C "${inside}/recording" -cf - . | tar -C "${OUT}" -xf -
echo "capture: ${OUT}"
