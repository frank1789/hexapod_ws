#!/usr/bin/env bash
#
# Export the viewer as programs for a computer that has neither ROS nor Docker:
#
#   scripts/export-viewer.sh [directory]     # dist/viewer by default
#
#   hexapod-viewer.x86_64    Linux
#   hexapod-viewer.exe       Windows
#
# Godot runs in a container, at the version and checksum docker/Dockerfile pins, so
# nothing is installed here. The first run downloads 1.4 GB. The web viewer needs none
# of this: it is in the image, and the gateway serves it.

set -euo pipefail

cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/.."

if [ "$(uname -m)" != "x86_64" ]; then
  echo "export-viewer: docker/Dockerfile has Godot on x86-64 only, and this is $(uname -m)" >&2
  exit 1
fi

output="${1:-dist/viewer}"
docker build -f docker/Dockerfile --target viewer-apps --output "type=local,dest=${output}" .
ls -l "${output}"
