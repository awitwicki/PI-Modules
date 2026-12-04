#!/bin/bash
#
# Builds modules (macOS, Apple Silicon).
#
#   ./build.sh <Module>... | --all [--pcl-path=DIR] [--no-module] [--debug] [--clean]
#
# <Module> is a directory name under modules/ (or a path to a module
# directory, e.g. templates/module). For each one: fetches and builds PCL
# once, builds the core, tests and module, runs ctest and checks that
# modules/<Module>/bin/macosx/arm64/<Module>-pxm.dylib loads.
#
# --no-module builds the core and tests only: no PCL needed, takes seconds.
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/scripts/config.sh"

PCL_PATH=""
PI_BIN="${PIXINSIGHT_BIN:-/Applications/PixInsight/bin}"
BUILD_MODULE=1
BUILD_TYPE=Release
CLEAN=0
TARGETS=()
for arg in "$@"; do
    case "$arg" in
        --all)        while IFS= read -r m; do TARGETS+=( "$m" ); done < <(list_modules) ;;
        --pcl-path=*) PCL_PATH="${arg#*=}" ;;
        --no-module)  BUILD_MODULE=0 ;;
        --debug)      BUILD_TYPE=Debug ;;
        --clean)      CLEAN=1 ;;
        -h|--help)    sed -n '2,13p' "$0"; exit 0 ;;
        -*)           fail "unknown option: $arg (see --help)" ;;
        *)            TARGETS+=( "$arg" ) ;;
    esac
done
[ "${#TARGETS[@]}" -gt 0 ] || fail "which module? ./build.sh <$(list_modules | tr '\n' '|' | sed 's/|$//')> or --all"

[ "$(uname -s)" = Darwin ] || fail "build.sh supports macOS only; use build.ps1 on Windows"
for tool in clang++ cmake make git xcrun codesign otool lipo; do
    command -v "$tool" >/dev/null 2>&1 || fail "required tool not found: $tool (Xcode Command Line Tools, CMake)"
done

PCL=""
if [ "$BUILD_MODULE" = 1 ]; then
    [ "$(uname -m)" = arm64 ] || fail "the module target is Apple Silicon only"
    if [ -n "$PCL_PATH" ] || [ -n "${PCLDIR:-}" ]; then
        PCL="$(find_pcl "$PCL_PATH")" || fail "no PCL checkout at '${PCL_PATH:-$PCLDIR}'"
    else
        bash "$ROOT/scripts/fetch_pcl.sh"
        PCL="$(find_pcl)"
    fi
    info "PCL: $PCL"
    bash "$ROOT/scripts/build_pcl.sh" "$PCL"
fi

build_one() {
    load_module "$1"
    info "=== $MODULE_NAME ($MODULE_DIR)"
    local args=( -DCMAKE_BUILD_TYPE="$BUILD_TYPE" )
    if [ "$BUILD_MODULE" = 1 ]; then
        args+=( -DBUILD_MODULE=ON -DPCL_DIR="$PCL" )
        if [ "${ONNX:-}" = yes ]; then
            bash "$ROOT/scripts/fetch_ort_headers.sh" --pixinsight-bin="$PI_BIN"
            args+=( -DPIXINSIGHT_BIN="$PI_BIN" )
        fi
    else
        args+=( -DBUILD_MODULE=OFF )
    fi

    local build_dir="$MODULE_DIR/build"
    [ "$CLEAN" = 0 ] || rm -rf "$build_dir"
    cmake -S "$MODULE_DIR" -B "$build_dir" "${args[@]}"
    cmake --build "$build_dir" -j "$(sysctl -n hw.ncpu)"
    ctest --test-dir "$build_dir" --output-on-failure

    [ "$BUILD_MODULE" = 1 ] || return 0
    local out="$MODULE_DIR/bin/macosx/arm64/$MODULE_NAME-pxm.dylib"
    [ -f "$out" ] || fail "module not found at $out"
    grep -qw arm64 <<<"$(lipo -archs "$out")" || fail "module is not an arm64 binary"
    grep -q InstallPixInsightModule <<<"$(nm -gU "$out")" || fail "module does not export InstallPixInsightModule"

    # Only system libraries (and, for ONNX="yes", the ONNX Runtime library
    # bundled with PixInsight): everything else must be linked statically,
    # because nothing else is on a user's machine.
    local dep
    while read -r dep; do
        case "$dep" in
            /System/Library/*|/usr/lib/*) ;;
            "@executable_path/$MODULE_NAME-pxm.dylib") ;;      # its own install name
            @rpath/libonnxruntime.*.dylib) [ "${ONNX:-}" = yes ] || fail "the module depends on $dep but module.cfg has no ONNX=\"yes\"" ;;
            *) fail "the module depends on $dep (expected only system libraries)" ;;
        esac
    done < <(otool -L "$out" | tail -n +2 | awk '{print $1}')

    # Load check: every symbol must resolve. The host sits where the PixInsight
    # executable sits relative to bin/, so that a module rpath into bin/ works.
    local lc="$build_dir/loadcheck"
    rm -rf "$lc"; mkdir -p "$lc/Host.app/Contents/MacOS"
    [ ! -d "$PI_BIN" ] || ln -s "$PI_BIN" "$lc/bin"
    cat > "$lc/loadcheck.c" <<'LOADCHECK'
#include <dlfcn.h>
#include <stdio.h>
int main( int argc, char** argv )
{
   void* h = argc > 1 ? dlopen( argv[1], RTLD_NOW | RTLD_LOCAL ) : NULL;
   if ( h == NULL ) { fprintf( stderr, "dlopen failed: %s\n", dlerror() ); return 1; }
   return dlsym( h, "InstallPixInsightModule" ) == NULL;
}
LOADCHECK
    cc -o "$lc/Host.app/Contents/MacOS/loadcheck" "$lc/loadcheck.c"
    "$lc/Host.app/Contents/MacOS/loadcheck" "$out" || fail "the module does not load"
    ok "$MODULE_NAME $(module_version): $out ($(du -h "$out" | cut -f1 | tr -d ' '))"
}

for t in "${TARGETS[@]}"; do build_one "$t"; done
if [ "$BUILD_MODULE" = 1 ]; then
    echo "Next: scripts/sign.sh <Module> --xssk-file=/path/outside/repo/key.xssk, then in PixInsight"
    echo "      Process > Modules > Install Modules..., directory modules/<Module>/bin/macosx/arm64"
fi
