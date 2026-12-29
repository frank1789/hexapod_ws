#!/usr/bin/env bash
# -*- coding: utf-8 -*-
#
# Check that ROS on this machine speaks over the wired interface and the loopback
# only, as docker/fastdds-peers.xml asks. Run it on both machines, with the
# containers up, after a change to that file or an update of Fast DDS:
#
#   scripts/check-ros-link.sh
#
# Fast DDS does not stop at a profile it cannot read: it logs an error and opens
# itself to every interface and to multicast, and the topics still arrive. This
# looks at the sockets instead. It only reads.
#
# It also finds a node that is deaf: Fast DDS looks for the interface once, when the
# node starts, and one that had no address yet leaves it the loopback alone.
#
# Ends with 0 when all is well, 1 when a socket is open too far, a process has none on
# the interface or a profile was refused, 2 when there is nothing to check.

set -euo pipefail

WORKSPACE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
readonly WORKSPACE

value_of() {
  sed -n "s/^$1=//p" "${WORKSPACE}/.env" 2>/dev/null | tail -n 1
}

interface="$(value_of HEXAPOD_ROS_INTERFACE)"
if [ -z "${interface}" ]; then
  echo "check-ros-link: no HEXAPOD_ROS_INTERFACE in .env: this machine is alone" >&2
  exit 2
fi
if [ "${interface}" = "any" ]; then
  echo "check-ros-link: HEXAPOD_ROS_INTERFACE=any: ROS is on every interface, as asked" >&2
  exit 2
fi
if [ "${interface}" = "lo" ]; then
  echo "check-ros-link: HEXAPOD_ROS_INTERFACE=lo is the loopback, which leads to no other machine" >&2
  exit 1
fi
address="$(ip -4 -o addr show dev "${interface}" | awk '{sub("/.*", "", $4); print $4; exit}')"
if [ -z "${address}" ]; then
  echo "check-ros-link: ${interface} has no IPv4 address" >&2
  exit 1
fi

# The ports of a domain start at 7400 + 250 x domain, 250 of them.
domain="$(value_of ROS_DOMAIN_ID)"
first=$((7400 + 250 * ${domain:-0}))
# One line a socket: its address and its process, or a dash when ss may not tell.
owned="$(ss -H -lunp | awk -v first="${first}" '
  { n = split($4, part, ":"); if (part[n] < first || part[n] >= first + 250) next
    owner = "-"
    if (match($0, /\(\("[^"]*",pid=[0-9]+/)) {
      owner = substr($0, RSTART + 3, RLENGTH - 3); sub(/",pid=/, ":", owner); gsub(/ /, "_", owner) }
    print $4, owner }')"
sockets="$(cut -d' ' -f1 <<<"${owned}")"
if [ -z "${sockets}" ]; then
  echo "check-ros-link: no ROS socket on the ports from ${first}: are the containers up?" >&2
  exit 2
fi

failed=0
astray="$(grep -vE "^(127\.0\.0\.1|${address//./\\.}):" <<<"${sockets}" | sort -u || true)"
if [ -n "${astray}" ]; then
  echo "check-ros-link: ROS is open beyond ${interface} (${address}):" >&2
  while read -r socket; do echo "  ${socket}" >&2; done <<<"${astray}"
  failed=1
fi

deaf="$(awk -v address="${address}" '
  { heard[$2] += (index($1, address ":") == 1) }
  END { for (owner in heard) if (!heard[owner]) print owner }' <<<"${owned}" | sort)"
if [ -n "${deaf}" ]; then
  echo "check-ros-link: not on ${interface} (${address}), so cut off from the other machine:" >&2
  while read -r owner; do echo "  ${owner/#-/a process ss does not name}" >&2; done <<<"${deaf}"
  echo "  Most likely it had no address yet when they started. Now it has: docker compose restart" >&2
  failed=1
fi

for name in $(docker ps --filter name=^hexapod- --format '{{.Names}}'); do
  if docker logs "${name}" 2>&1 | grep -q "XMLPARSER.*Error"; then
    echo "check-ros-link: ${name} refused the profile: docker logs ${name} | grep XMLPARSER" >&2
    failed=1
  fi
done

if [ "${failed}" -eq 0 ]; then
  echo "check-ros-link: $(wc -l <<<"${sockets}") sockets, all on ${interface} (${address}) and the loopback"
fi
exit "${failed}"
