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
# Ends with 0 when all is well, 1 when a socket is open too far or a profile was
# refused, 2 when there is nothing to check.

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
address="$(ip -4 -o addr show dev "${interface}" | awk '{sub("/.*", "", $4); print $4; exit}')"
if [ -z "${address}" ]; then
  echo "check-ros-link: ${interface} has no IPv4 address" >&2
  exit 1
fi

# The ports of a domain start at 7400 + 250 x domain, 250 of them.
domain="$(value_of ROS_DOMAIN_ID)"
first=$((7400 + 250 * ${domain:-0}))
sockets="$(ss -H -lun | awk -v first="${first}" '
  { n = split($4, part, ":"); if (part[n] >= first && part[n] < first + 250) print $4 }')"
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
