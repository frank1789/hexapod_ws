#!/usr/bin/env bash
# -*- coding: utf-8 -*-
#
# Is the Godot of docker/Dockerfile still the latest stable release? The rule of this
# project is that it always is. Needs the network and python3, nothing else:
#
#   scripts/check-godot-release.sh
#
#   0  the pinned version is the latest stable one, or newer
#   1  there is a newer stable release: both versions are named
#   2  the pinned version cannot be read
#   3  GitHub did not answer, or not with a list of releases: nothing was checked
#
# GitHub's "latest" is not used: a fix for an older series, 3.6 or 4.7, can carry that
# mark. The highest number wins, and pre-releases do not count.
#
# HEXAPOD_GODOT_RELEASES_URL replaces the address, for a test.

set -euo pipefail

WORKSPACE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
readonly WORKSPACE
readonly DOCKERFILE="${WORKSPACE}/docker/Dockerfile"
readonly RELEASES_URL="${HEXAPOD_GODOT_RELEASES_URL:-https://api.github.com/repos/godotengine/godot/releases?per_page=100}"

pinned="$(sed -nE 's/^ARG GODOT_VERSION=([0-9]+(\.[0-9]+)+)$/\1/p' "${DOCKERFILE}")"
if [ "$(wc -w <<<"${pinned}")" -ne 1 ]; then
  echo "check-godot-release: no single 'ARG GODOT_VERSION=<number>' in ${DOCKERFILE}" >&2
  exit 2
fi

if ! releases="$(curl -fsSL --max-time 20 -H 'Accept: application/vnd.github+json' "${RELEASES_URL}")"; then
  echo "check-godot-release: NOT CHECKED, no answer from ${RELEASES_URL} (pinned: ${pinned})" >&2
  exit 3
fi

if ! latest="$(python3 -Ic '
import json, re, sys
tags = [r["tag_name"] for r in json.load(sys.stdin) if not r["prerelease"] and not r["draft"]]
stable = [m.group(1) for m in (re.fullmatch(r"(\d+(?:\.\d+)+)-stable", t) for t in tags) if m]
print(max(stable, key=lambda v: [int(n) for n in v.split(".")]))
' <<<"${releases}" 2>/dev/null)"; then
  echo "check-godot-release: NOT CHECKED, no stable release in the answer of ${RELEASES_URL}" >&2
  exit 3
fi

if [ "$(printf '%s\n' "${pinned}" "${latest}" | sort -V | tail -n 1)" = "${pinned}" ]; then
  echo "check-godot-release: Godot ${pinned} is the latest stable release (${latest} on GitHub)"
  exit 0
fi

cat >&2 <<EOF
check-godot-release: Godot ${latest} is out, docker/Dockerfile still has ${pinned}
  1. change GODOT_VERSION and its two checksums there; they are in
     https://github.com/godotengine/godot/releases/download/${latest}-stable/SHA512-SUMS.txt
     (the linux.x86_64.zip and the export_templates.tpz)
  2. scripts/check-viewer.sh
  3. docker compose build, and scripts/export-viewer.sh for the programs
EOF
exit 1
