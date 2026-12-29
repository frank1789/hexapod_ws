#!/usr/bin/env bash
# -*- coding: utf-8 -*-
#
# Test configure-machine.sh and check-ros-link.sh where a mistake cuts the robot
# off or opens it: no cable, a machine that names itself, a node that cannot hear.
#
#   scripts/test-ros-link.sh
#
# It works on copies in a temporary directory, with an ip, an ss and a docker that
# say what each case needs. No container, no .env of this workspace and no network
# is touched. Ends with 1 when a case fails.

set -euo pipefail

SCRIPTS="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
readonly SCRIPTS
WORK="$(mktemp -d)"
readonly WORK
trap 'rm -rf -- "${WORK}"' EXIT

mkdir -p "${WORK}/scripts" "${WORK}/bin"
cp "${SCRIPTS}/configure-machine.sh" "${SCRIPTS}/check-ros-link.sh" "${WORK}/scripts/"

# What the fakes answer: FAKE_ROUTE to `ip route get`, FAKE_ADDRESS to `ip addr show`,
# FAKE_SOCKETS to `ss`. An empty route is an error, as it is for the real one.
cat >"${WORK}/bin/ip" <<'FAKE'
#!/bin/sh
case "$*" in
  *"route get"*) [ -n "${FAKE_ROUTE}" ] || exit 2; echo "${FAKE_ROUTE}" ;;
  *"addr show"*) [ -z "${FAKE_ADDRESS}" ] || echo "2: x    inet ${FAKE_ADDRESS} scope global x" ;;
esac
FAKE
cat >"${WORK}/bin/ss" <<'FAKE'
#!/bin/sh
printf '%s\n' "${FAKE_SOCKETS}"
FAKE
printf '#!/bin/sh\nexit 0\n' >"${WORK}/bin/docker"
chmod +x "${WORK}/bin/"*

failures=0

# case_of <name> <script> <exit code> <text the output must hold> <.env before>
#         [<line .env must hold> [<text it must not hold>]]
# Without the last two the file has to be as it was.
case_of() {
  local name="$1" script="$2" code="$3" text="$4" before="$5" after="${6:-}" gone="${7:-}" output got=0 verdict="ok"
  printf '%s\n' "${before}" >"${WORK}/.env"
  output="$(PATH="${WORK}/bin:${PATH}" "${WORK}/scripts/${script}" 2>&1)" || got=$?
  [ "${got}" -eq "${code}" ] || verdict="exit ${got}, not ${code}"
  [[ "${output}" == *"${text}"* ]] || verdict="${verdict}; does not say '${text}'"
  if [ -z "${after}" ]; then
    [ "$(cat "${WORK}/.env")" = "${before}" ] || verdict="${verdict}; .env was changed"
  else
    grep -qxF "${after}" "${WORK}/.env" || verdict="${verdict}; .env lacks '${after}'"
  fi
  if [ -n "${gone}" ] && grep -qF "${gone}" "${WORK}/.env"; then verdict="${verdict}; .env still has '${gone}'"; fi
  echo "${name}: ${verdict}"
  if [ "${verdict}" != "ok" ]; then
    failures=$((failures + 1))
    grep -E "^(configure-machine|check-ros-link|  )" <<<"${output}" | sed 's/^/    | /' || true
  fi
}

socket() { echo "UNCONN 0 0 $1 0.0.0.0:* users:((\"$2\",pid=$3,fd=9))"; }

readonly PEER="HEXAPOD_ROS_PEERS=192.168.1.41"
readonly SET_UP="${PEER}
HEXAPOD_ROS_INTERFACE=eth0
COMPOSE_FILE=compose.yaml:compose.peers.yaml"
export FAKE_ROUTE FAKE_ADDRESS FAKE_SOCKETS=""

echo "-- configure-machine.sh"
FAKE_ADDRESS="192.168.1.63/24"
FAKE_ROUTE="192.168.1.41 dev eth0 src 192.168.1.63 uid 1000"
case_of "a peer on the cable" configure-machine.sh 0 "over eth0" "${PEER}" "HEXAPOD_ROS_INTERFACE=eth0"
case_of "the peer was removed" configure-machine.sh 0 "wrote" "OWN=1
HEXAPOD_ROS_INTERFACE=eth0
COMPOSE_FILE=compose.yaml:compose.peers.yaml" "OWN=1" "eth0"
FAKE_ROUTE=""
case_of "no route, the cable is out" configure-machine.sh 1 "cable" "${SET_UP}"
FAKE_ROUTE="192.168.1.41 via 10.0.0.1 dev wlan0 src 10.0.0.7 uid 1000"
case_of "a route through a router" configure-machine.sh 1 "cable" "${SET_UP}"
case_of "the same, asked for" configure-machine.sh 0 "every interface" "${PEER}
HEXAPOD_ROS_INTERFACE=any
COMPOSE_FILE=compose.yaml:compose.peers.yaml" "HEXAPOD_ROS_INTERFACE=any" "compose.peers.yaml"
FAKE_ROUTE="local 192.168.1.41 dev lo src 192.168.1.41 uid 1000" FAKE_ADDRESS="127.0.0.1/8"
case_of "the machine names itself" configure-machine.sh 1 "this machine itself" "${PEER}"
FAKE_ROUTE="100.90.151.119 dev tailscale0 src 100.84.59.27 uid 1000" FAKE_ADDRESS="100.84.59.27/32"
case_of "an address of Tailscale" configure-machine.sh 1 "tailscale0" "HEXAPOD_ROS_PEERS=100.90.151.119"
case_of "two peers" configure-machine.sh 1 "one IPv4 address" "HEXAPOD_ROS_PEERS=192.168.1.41;192.168.1.42"

echo "-- check-ros-link.sh"
FAKE_ADDRESS="192.168.1.63/24"
hears="$(socket 192.168.1.63:7410 gateway 10; socket 127.0.0.1:7410 gateway 10)"
FAKE_SOCKETS="${hears}"
case_of "all is well" check-ros-link.sh 0 "all on eth0" "${SET_UP}"
FAKE_SOCKETS="$(socket 127.0.0.1:7410 gateway 10)"
case_of "nothing on the interface" check-ros-link.sh 1 "gateway" "${SET_UP}"
FAKE_SOCKETS="${hears}
$(socket 127.0.0.1:7412 gait 11)"
case_of "one process of two is deaf" check-ros-link.sh 1 "gait" "${SET_UP}"
FAKE_SOCKETS="UNCONN 0 0 127.0.0.1:7410 0.0.0.0:*"
case_of "deaf, and its owner is not shown" check-ros-link.sh 1 "docker compose restart" "${SET_UP}"
FAKE_SOCKETS="${hears}
$(socket 0.0.0.0:7400 gait 11)"
case_of "open to every interface" check-ros-link.sh 1 "0.0.0.0:7400" "${SET_UP}"
FAKE_ADDRESS="127.0.0.1/8" FAKE_SOCKETS="$(socket 127.0.0.1:7410 gateway 10)"
case_of "the interface is the loopback" check-ros-link.sh 1 "is the loopback" "HEXAPOD_ROS_INTERFACE=lo"

echo "test-ros-link: ${failures} failed"
[ "${failures}" -eq 0 ]
