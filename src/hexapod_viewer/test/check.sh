#!/usr/bin/env bash
#
# Does the viewer work with this engine and this gateway? Runs the tests of the scripts,
# then the real window, without a display, against a real gateway that hears a recorded
# sample through ROS, and then commands the real bridge and the real gait node through it.
# No servo node is started. scripts/check-viewer.sh runs it in a container that has all of it.
#
#   GODOT=/opt/godot/godot src/hexapod_viewer/test/check.sh

set -euo pipefail

: "${GODOT:?the engine to check the viewer with}"
here="$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")"
readonly PROJECT="${here}/.."
readonly FIXTURES="${PROJECT}/../hexapod_gateway/test/fixtures"
readonly PORT=18090

# A graph and a home of its own: a robot may be running on this machine.
export ROS_DOMAIN_ID=96 ROS_AUTOMATIC_DISCOVERY_RANGE=LOCALHOST
unset ROS_STATIC_PEERS
work="$(mktemp -d)"
export HOME="${work}"
trap 'kill $(jobs -p) 2>/dev/null || true; rm -rf -- "${work}"' EXIT

fail() {
  echo "check: FAILED: $*" >&2
  exit 1
}

# The engine can end with 0 after an error in a script, so what it writes is read too.
run_engine() {
  local limit="$1" log="${work}/engine.log"
  shift
  timeout "${limit}" "${GODOT}" --headless --path "${PROJECT}" "$@" 2>&1 | tee "${log}" ||
    fail "the engine ended with an error"
  ! grep -qE 'SCRIPT ERROR|Parse Error|Failed to load' "${log}" || fail "a script has an error"
}

echo "check: Godot $("${GODOT}" --version)"
# The first import complains about the fonts it is about to import; the second must not.
timeout 180 "${GODOT}" --headless --path "${PROJECT}" --import >/dev/null 2>&1 ||
  fail "the project cannot be imported"
run_engine 180 --import >/dev/null
run_engine 240 --script res://test/run_tests.gd

# Late on purpose: the viewer is there first, finds nobody, and has to try again.
(sleep 8 && exec ros2 run hexapod_gateway hexapod_gateway_node --ros-args \
  -p address:=127.0.0.1 -p port:="${PORT}" -p points_file:="${FIXTURES}/points.pts") &
python3 "${here}/publish_sample.py" --fixtures "${FIXTURES}" --seconds 8 &
sender=$!
run_engine 100 --script res://test/check_gateway.gd -- --server="127.0.0.1:${PORT}"
wait "${sender}" || fail "the sample was not sent"

health="$(curl -fsS "http://127.0.0.1:${PORT}/healthz")" || fail "the gateway is not healthy"
[[ "${health}" == *'"frames_discarded":0,"commands_passed":0'* ]] ||
  fail "the viewer sent something nobody asked for: ${health}"
echo "check: ${health}"

ros2 run hexapod_bridge hexapod_bridge_node --ros-args -p endpoint:=tcp://127.0.0.1:15556 \
  -p joypad_endpoint:="''" -p gait_endpoint:="''" -p gait_settings_endpoint:="''" &
ros2 run hexapod_gait hexapod_gait_node --ros-args \
  --params-file "$(ros2 pkg prefix --share hexapod_gait)/config/gait.yaml" &
run_engine 60 --script res://test/check_commands.gd -- --server="127.0.0.1:${PORT}"

# From an address that may not command. It has to be one of this machine all the same.
if [ -n "${STRANGE_ADDRESS:-}" ]; then
  ros2 run hexapod_gateway hexapod_gateway_node --ros-args \
    -p address:="${STRANGE_ADDRESS}" -p port:="$((PORT + 1))" &
  run_engine 60 --script res://test/check_commands.gd -- --server="${STRANGE_ADDRESS}:$((PORT + 1))" --stranger=yes
else
  echo "check: NOT CHECKED: a viewer whose address may not command, STRANGE_ADDRESS is not set"
fi
echo "check: PASSED"
