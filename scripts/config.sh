#!/bin/bash
# Sourced by the other scripts. Sets ROOT, the variables of repo.cfg, and
# helpers; load_module adds the variables of one module's module.cfg.
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

info() { printf '\033[0;34m[INFO]\033[0m %s\n' "$1"; }
ok()   { printf '\033[0;32m[OK]\033[0m %s\n' "$1"; }
warn() { printf '\033[0;33m[WARN]\033[0m %s\n' "$1" >&2; }
fail() { printf '\033[0;31m[ERROR]\033[0m %s\n' "$1" >&2; exit 1; }

# Reads KEY="value" lines into shell variables, without evaluating the values.
read_cfg() {
    local line re='^([A-Z_]+)="([^"]*)"'
    [ -f "$1" ] || fail "missing $1"
    # tr: tolerate a CRLF checkout.
    while IFS= read -r line; do
        if [[ "$line" =~ $re ]]; then
            printf -v "${BASH_REMATCH[1]}" '%s' "${BASH_REMATCH[2]}"
        fi
    done < <(tr -d '\r' < "$1")
}
read_cfg "$ROOT/repo.cfg"

# PCL location: $1, then $PCLDIR, then <repo>/PCL.
find_pcl() {
    local p="${1:-${PCLDIR:-$ROOT/PCL}}"
    [ -d "$p/include/pcl" ] || return 1
    (cd "$p" && pwd)
}

# Names of the modules in modules/.
list_modules() {
    local d
    for d in "$ROOT"/modules/*/; do
        [ -f "$d/module.cfg" ] && basename "$d"
    done
}

# load_module <Name | directory>: sets MODULE_DIR and the module's settings
# (repo.cfg, overridden by its module.cfg). A name means modules/<Name>.
load_module() {
    local arg="${1:-}"
    [ -n "$arg" ] || fail "module name expected (one of: $(list_modules | tr '\n' ' '))"
    if [ -d "$arg" ] && [ -f "$arg/module.cfg" ]; then
        MODULE_DIR="$(cd "$arg" && pwd)"
    elif [ -f "$ROOT/modules/$arg/module.cfg" ]; then
        MODULE_DIR="$ROOT/modules/$arg"
    else
        fail "no such module: $arg (expected one of: $(list_modules | tr '\n' ' '))"
    fi
    read_cfg "$ROOT/repo.cfg"
    read_cfg "$MODULE_DIR/module.cfg"
    [ -n "${MODULE_NAME:-}" ] || fail "MODULE_NAME is missing from $MODULE_DIR/module.cfg"
}

# X.Y.Z from the MODULE_VERSION_* defines of the loaded module.
module_version() {
    local src="$MODULE_DIR/src/module/${MODULE_NAME}Module.cpp" v
    v() { sed -n "s/^#define MODULE_VERSION_$1[[:space:]]*\([0-9]*\).*/\1/p" "$src"; }
    v="$(v MAJOR).$(v MINOR).$(v REVISION)"
    [[ "$v" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || fail "cannot read MODULE_VERSION_* from $src"
    printf '%s' "$v"
}

# platform_paths <macosx-arm64|windows-x64>: sets BIN_DIR and MODULE_FILE.
platform_paths() {
    case "$1" in
        macosx-arm64) BIN_DIR="$MODULE_DIR/bin/macosx/arm64"; MODULE_EXT=dylib ;;
        windows-x64)  BIN_DIR="$MODULE_DIR/bin/windows/x64";  MODULE_EXT=dll ;;
        *)            fail "unsupported platform: $1 (macosx-arm64 or windows-x64)" ;;
    esac
    MODULE_FILE="$BIN_DIR/$MODULE_NAME-pxm.$MODULE_EXT"
}
