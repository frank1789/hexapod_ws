#!/usr/bin/env bash
#
# Does the viewer still work? Every new version of Godot has to pass this, and every
# change of the viewer, the gateway or the protocol between them:
#
#   scripts/check-viewer.sh
#
# It builds the image with the pinned engine beside it, runs the tests of the scripts,
# and then the real window, without a display, against the real gateway with recorded
# messages of every topic, and with commands for the real bridge and gait node, without
# servos. The network of the container is its own and leads nowhere, so no robot can be
# reached or disturbed. Its address is one of those that may not command, from RFC 5737.

set -euo pipefail

cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/.."

readonly IMAGE="${HEXAPOD_VIEWER_CHECK_IMAGE:-hexapod:viewer-check}"

if [ "$(uname -m)" != "x86_64" ]; then
  echo "check-viewer: docker/Dockerfile has Godot on x86-64 only, and this is $(uname -m)" >&2
  exit 1
fi

docker build -f docker/Dockerfile --target viewer-check -t "${IMAGE}" .

readonly NETWORK="hexapod-viewer-check-$$"
readonly STRANGE_ADDRESS=203.0.113.2
docker network create --internal --subnet 203.0.113.0/29 "${NETWORK}" >/dev/null
trap 'docker network rm "${NETWORK}" >/dev/null' EXIT
docker run --rm --network "${NETWORK}" --ip "${STRANGE_ADDRESS}" -e STRANGE_ADDRESS="${STRANGE_ADDRESS}" "${IMAGE}"
