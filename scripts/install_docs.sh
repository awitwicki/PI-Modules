#!/bin/bash
# Development only, never part of a product: copies a module's documentation
# page into <PixInsight>/doc/tools so that Browse Documentation works for a
# module installed by hand. Users get the page through the signed package
# (CPD 4.1, 4.3: products never write to the installation or use sudo).
#
#   scripts/install_docs.sh <Module> [--pixinsight-dir=DIR]
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/config.sh"

PIDIR="/Applications/PixInsight"
NAME=""
for arg in "$@"; do
    case "$arg" in
        --pixinsight-dir=*) PIDIR="${arg#*=}" ;;
        -h|--help)          sed -n '2,7p' "$0"; exit 0 ;;
        -*)                 fail "unknown option: $arg" ;;
        *)                  NAME="$arg" ;;
    esac
done
load_module "$NAME"
SRC="$MODULE_DIR/doc/tools/$MODULE_NAME"
DST="$PIDIR/doc/tools/$MODULE_NAME"
[ -f "$SRC/$MODULE_NAME.html" ] || fail "documentation page not found: $SRC/$MODULE_NAME.html"
[ -d "$PIDIR/doc/tools" ]       || fail "PixInsight documentation tree not found: $PIDIR/doc/tools (--pixinsight-dir=DIR)"

SUDO=""
if [ ! -w "$PIDIR/doc/tools" ] || { [ -d "$DST" ] && [ ! -w "$DST" ]; }; then
    info "$PIDIR/doc/tools is not writable by you; copying with sudo"
    SUDO="sudo"
fi
$SUDO rm -rf "$DST"
$SUDO cp -R "$SRC" "$DST"
$SUDO chmod -R a+rX "$DST"
cmp -s "$SRC/$MODULE_NAME.html" "$DST/$MODULE_NAME.html" || fail "installed page differs from the repository copy"
ok "installed $DST/$MODULE_NAME.html"
