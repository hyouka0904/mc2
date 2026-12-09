#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# CI: apt-get install with the downloaded packages kept in a folder that
# actions/cache saves, so a run downloads only what changed. The Ubuntu
# mirror sometimes serves at a few hundred kB/s, and the e2e packages are
# 155 MB: that alone took up to ten minutes per job.
#
#   scripts/ci_apt_install.sh <archive folder> <package>...
set -euo pipefail

archives=$1
shift
mkdir -p "$archives/partial"
sudo apt-get update
sudo apt-get install -y --no-install-recommends -o Dir::Cache::Archives="$archives" "$@"
# apt leaves a lock file only root can read; actions/cache runs as the user
sudo rm -rf "$archives/lock" "$archives/partial"
sudo chown -R "$(id -u):$(id -g)" "$archives"
du -sh "$archives"
