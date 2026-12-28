#!/usr/bin/env bash
#
# Does the viewer still work? Every new version of Godot has to pass this, and every
# change of the viewer, the gateway or the protocol between them:
#
#   scripts/check-viewer.sh
#
# It builds the image with the pinned engine beside it, runs the tests of the scripts,
# and then the real window, without a display, against the real gateway with recorded
# messages of every topic. The container has no network, so no robot can be reached or disturbed.

set -euo pipefail

cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/.."

readonly IMAGE="${HEXAPOD_VIEWER_CHECK_IMAGE:-hexapod:viewer-check}"

if [ "$(uname -m)" != "x86_64" ]; then
  echo "check-viewer: docker/Dockerfile has Godot on x86-64 only, and this is $(uname -m)" >&2
  exit 1
fi

docker build -f docker/Dockerfile --target viewer-check -t "${IMAGE}" .
docker run --rm --network none "${IMAGE}"
