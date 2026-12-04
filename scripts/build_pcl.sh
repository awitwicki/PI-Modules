#!/bin/bash
# Builds PCL's static libraries (macOS arm64) with PCL's own makefiles. They
# hard-code Xcode.app's SDK path, so patched copies (makefile-arm64.local) use
# the SDK reported by xcrun. Libraries already present are skipped.
#   scripts/build_pcl.sh [PCL_DIR]
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/config.sh"

PCLDIR="$(find_pcl "${1:-}")" || fail "PCL not found; run scripts/fetch_pcl.sh"
export PCLDIR
export PCLINCDIR="$PCLDIR/include"
export PCLSRCDIR="$PCLDIR/src"
export PCLLIBDIR64="$PCLDIR/lib/macosx/arm64"
export PCLLIBDIR="$PCLLIBDIR64"
export PCLBINDIR64="$PCLDIR/bin"
export PCLBINDIR="$PCLBINDIR64"
mkdir -p "$PCLLIBDIR64" "$PCLBINDIR64"

SDK="$(xcrun --show-sdk-path)"
XCODE_SDK="/Applications/Xcode.app/Contents/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk"

build() { # <library name> <makefile directory>
    if [ -f "$PCLLIBDIR64/lib$1-pxi.a" ]; then
        info "lib$1-pxi.a present"
        return
    fi
    info "building lib$1-pxi.a"
    sed "s#${XCODE_SDK}#${SDK}#g" "$2/makefile-arm64" > "$2/makefile-arm64.local"
    mkdir -p "$2/arm64/Release"
    ( cd "$2" && make -s -j "$(sysctl -n hw.ncpu)" -f makefile-arm64.local )
}

for lib in lcms lz4 RFC6234 zlib zstd; do
    build "$lib" "$PCLSRCDIR/3rdparty/$lib/macosx/g++"
done
build PCL "$PCLSRCDIR/pcl/macosx/g++"
ok "PCL libraries in $PCLLIBDIR64"
