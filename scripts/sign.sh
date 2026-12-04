#!/bin/bash
# Signs a module with your PixInsight developer key. Close PixInsight first.
#
#   scripts/sign.sh <Module> --xssk-file=PATH [--platform=macosx-arm64|windows-x64]
#                   [--pixinsight=PATH]
#
# Without --platform, every built binary of the module is signed (a Mac can
# sign the Windows DLL too), with one password prompt. The key stays outside
# the repository (or set XSSK_FILE). The password is read from the terminal
# and never stored; PixInsight only accepts it as a command line option, so
# sign on a machine you trust.
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/config.sh"

XSSK="${XSSK_FILE:-}"
PLATFORM=""
PI="/Applications/PixInsight/PixInsight.app/Contents/MacOS/PixInsight"
NAME=""
for arg in "$@"; do
    case "$arg" in
        --xssk-file=*)  XSSK="${arg#*=}" ;;
        --platform=*)   PLATFORM="${arg#*=}" ;;
        --pixinsight=*) PI="${arg#*=}" ;;
        -h|--help)      sed -n '2,12p' "$0"; exit 0 ;;
        -*)             fail "unknown option: $arg" ;;
        *)              NAME="$arg" ;;
    esac
done
load_module "$NAME"
[ -n "$XSSK" ] && [ -f "$XSSK" ] || fail "signing key not found; pass --xssk-file=PATH"
[ -x "$PI" ] || fail "PixInsight executable not found: $PI"

FILES=()
for p in ${PLATFORM:-$PLATFORMS}; do
    platform_paths "$p"
    if [ -f "$MODULE_FILE" ]; then
        FILES+=( "$MODULE_FILE" )
    elif [ -n "$PLATFORM" ]; then
        fail "module not found: $MODULE_FILE"
    fi
done
[ "${#FILES[@]}" -gt 0 ] || fail "no built module in $MODULE_DIR/bin (run ./build.sh $MODULE_NAME)"

# release.sh passes the password it already asked for.
if [ -z "${PI_XSSK_PASSWORD:-}" ]; then
    [ -t 0 ] || fail "run from a terminal: the password is typed interactively"
    read -r -s -p "Password for $(basename "$XSSK"): " PI_XSSK_PASSWORD; echo
fi
for f in "${FILES[@]}"; do
    xsgn="${f%.*}.xsgn"
    rm -f "$xsgn"
    # PixInsight's exit code is unreliable: judge by the file.
    "$PI" --sign-module-file="$f" --xssk-file="$XSSK" --xssk-password="$PI_XSSK_PASSWORD" --no-splash || true
    [ -f "$xsgn" ] || { unset PI_XSSK_PASSWORD; fail "signing did not produce $xsgn (wrong password, or PixInsight still running?)"; }
    ok "signature: $xsgn"
done
unset PI_XSSK_PASSWORD
