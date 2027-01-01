#!/bin/sh
# The viewer with a Gaussian splat around the robot:
#
#   ./hexapod-viewer-splat.sh room.ply
#
# It stands beside hexapod-viewer.x86_64, and needs Vulkan and a graphics card of its own.
set -eu

if [ "$#" -ne 1 ]; then
  echo "usage: $0 <file.ply>" >&2
  exit 2
fi

# The program counts a path from its own directory, and not from this one.
case "$1" in
  /*) splat="$1" ;;
  *) splat="$(pwd)/$1" ;;
esac
here="$(dirname "$(readlink -f "$0")")"
exec "${here}/hexapod-viewer.x86_64" --rendering-method forward_plus -- "--splat=${splat}"
