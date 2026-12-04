#!/bin/bash
# Fetches the PCL commit pinned in repo.cfg into ./PCL (ignored by git). One
# checkout serves every module.
#   scripts/fetch_pcl.sh [DIR]
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/config.sh"

DIR="${1:-$ROOT/PCL}"
if [ -d "$DIR/include/pcl" ]; then
    info "PCL already present at $DIR (delete it to fetch again)"
    exit 0
fi
info "fetching PCL $PCL_SHA into $DIR"
git init -q "$DIR"
git -C "$DIR" config core.autocrlf false
git -C "$DIR" remote add origin "$PCL_REPO"
git -C "$DIR" fetch -q --depth 1 origin "$PCL_SHA"
git -C "$DIR" checkout -q FETCH_HEAD
ok "PCL ready; read its license: $DIR/LICENSE"
