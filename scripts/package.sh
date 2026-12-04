#!/bin/bash
# Builds an update package (bin/ + doc/ layout) from a built, signed module.
#
#   scripts/package.sh <Module> [--platform=macosx-arm64|windows-x64] [--allow-unsigned]
#
# Without --platform, every platform of the module that has a built binary is
# packaged. On Windows run it from Git Bash. Writes
# modules/<Module>/dist/<Module>-<version>-<platform>.tar.gz and its .sha1.
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/config.sh"

PLATFORM=""
ALLOW_UNSIGNED=0
NAME=""
for arg in "$@"; do
    case "$arg" in
        --platform=*)     PLATFORM="${arg#*=}" ;;
        --allow-unsigned) ALLOW_UNSIGNED=1 ;;
        -h|--help)        sed -n '2,8p' "$0"; exit 0 ;;
        -*)               fail "unknown option: $arg" ;;
        *)                NAME="$arg" ;;
    esac
done
load_module "$NAME"
VERSION="$(module_version)"
DOC="$MODULE_DIR/doc/tools/$MODULE_NAME"
PCL="$(find_pcl)" || fail "PCL not found; its LICENSE has to be shipped (set PCLDIR)"
[ -f "$DOC/$MODULE_NAME.html" ] || fail "documentation not found: $DOC/$MODULE_NAME.html"

package_one() {
    platform_paths "$1"
    local xsgn="$BIN_DIR/$MODULE_NAME-pxm.xsgn"
    [ -f "$xsgn" ] || [ "$ALLOW_UNSIGNED" = 1 ] || fail "not signed: run scripts/sign.sh $MODULE_NAME (or --allow-unsigned to test the layout)"
    # A signature older than the binary belongs to a previous build.
    if [ -f "$xsgn" ] && [ "$MODULE_FILE" -nt "$xsgn" ]; then
        fail "$xsgn is older than the module: sign again"
    fi
    local name="$MODULE_NAME-$VERSION-$1"
    [ -f "$xsgn" ] || name="$name-unsigned"
    local stage
    stage="$(mktemp -d "${TMPDIR:-/tmp}/pi-package.XXXXXX")"
    mkdir -p "$stage/bin" "$stage/doc/tools" "$MODULE_DIR/dist"
    cp "$MODULE_FILE" "$stage/bin/"
    if [ -f "$xsgn" ]; then cp "$xsgn" "$stage/bin/"; fi
    cp -R "$DOC" "$stage/doc/tools/$MODULE_NAME"
    # The PCL license requires its notice to accompany binaries.
    cp "$PCL/LICENSE" "$stage/doc/tools/$MODULE_NAME/PCL-LICENSE.txt"
    find "$stage" -name .DS_Store -delete
    # Quarantine attributes would make Gatekeeper reject the module on users' Macs.
    if command -v xattr >/dev/null 2>&1; then xattr -cr "$stage"; fi
    chmod -R a+rX "$stage"
    # Owner ids are fixed so that no local user information ends up in the archive.
    local owner
    if tar --version | grep -qi 'GNU tar'; then
        owner=( --owner=0 --group=0 --numeric-owner )
    else
        owner=( --uid 0 --gid 0 --uname root --gname wheel )
    fi
    local archive="$MODULE_DIR/dist/$name.tar.gz"
    ( cd "$stage" && COPYFILE_DISABLE=1 tar "${owner[@]}" -cf - bin doc | gzip -n -9 > "$archive" )
    rm -rf "$stage"
    shasum -a 1 "$archive" | cut -d' ' -f1 > "$archive.sha1"
    ok "$archive"
    tar -tzf "$archive" | sed 's/^/  /'
}

DONE=0
for p in ${PLATFORM:-$PLATFORMS}; do
    platform_paths "$p"
    if [ -f "$MODULE_FILE" ]; then
        package_one "$p"; DONE=1
    elif [ -n "$PLATFORM" ]; then
        fail "module not found: $MODULE_FILE"
    else
        warn "no $p binary in $BIN_DIR: not packaged"
    fi
done
[ "$DONE" = 1 ] || fail "nothing to package (run ./build.sh $MODULE_NAME)"
