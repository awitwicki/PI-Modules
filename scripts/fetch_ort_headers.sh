#!/bin/bash
# Downloads the ONNX Runtime headers (include/ and LICENSE only) of exactly the
# version bundled with PixInsight into third_party/onnxruntime (ignored by git).
# No ONNX Runtime binary is kept or shipped.
#
#   scripts/fetch_ort_headers.sh [--pixinsight-bin=DIR]
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/config.sh"

PI_BIN="${PIXINSIGHT_BIN:-/Applications/PixInsight/bin}"
for arg in "$@"; do
    case "$arg" in
        --pixinsight-bin=*) PI_BIN="${arg#*=}" ;;
        -h|--help)          sed -n '2,6p' "$0"; exit 0 ;;
        *)                  fail "unknown option: $arg" ;;
    esac
done

LIB="$(ls "$PI_BIN"/libonnxruntime.[0-9]*.dylib 2>/dev/null | head -1 || true)"
[ -n "$LIB" ] || fail "no libonnxruntime.X.Y.Z.dylib in $PI_BIN"
VERSION="$(basename "$LIB" | sed -E 's/^libonnxruntime\.([0-9]+\.[0-9]+\.[0-9]+)\.dylib$/\1/')"
echo "$VERSION" | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+$' || fail "cannot read the version from $LIB"

DEST="$ROOT/third_party/onnxruntime"
if [ -f "$DEST/include/onnxruntime_c_api.h" ] && [ "$(cat "$DEST/VERSION" 2>/dev/null)" = "$VERSION" ]; then
    info "ONNX Runtime $VERSION headers present"
    exit 0
fi

TMP="$(mktemp -d "${TMPDIR:-/tmp}/ort.XXXXXX")"
trap 'rm -rf "$TMP"' EXIT
mkdir "$TMP/x"
NAME="onnxruntime-osx-$(uname -m)-$VERSION"
URL="https://github.com/microsoft/onnxruntime/releases/download/v$VERSION/$NAME.tgz"
info "downloading $URL"
if curl -fL --proto '=https' --tlsv1.2 --retry 2 -o "$TMP/ort.tgz" "$URL"; then
    tar -xzf "$TMP/ort.tgz" -C "$TMP/x"
    SRC="$TMP/x/$NAME"; INCLUDE="$SRC/include"
else
    # Not every version has a GitHub archive (1.25.1 for macOS did not on
    # 2026-12-04): use Microsoft's official NuGet package of the same version.
    URL="https://api.nuget.org/v3-flatcontainer/microsoft.ml.onnxruntime/$VERSION/microsoft.ml.onnxruntime.$VERSION.nupkg"
    info "downloading $URL"
    curl -fL --proto '=https' --tlsv1.2 --retry 2 -o "$TMP/ort.nupkg" "$URL" || fail "download failed: $URL"
    unzip -q "$TMP/ort.nupkg" 'build/native/include/*' LICENSE -d "$TMP/x"
    SRC="$TMP/x"; INCLUDE="$SRC/build/native/include"
fi
[ -f "$INCLUDE/onnxruntime_c_api.h" ] || fail "headers not found in $URL"

rm -rf "$DEST"; mkdir -p "$DEST"
cp -R "$INCLUDE" "$DEST/include"
cp "$SRC/LICENSE" "$DEST/LICENSE"
echo "$URL" > "$DEST/SOURCE"
echo "$VERSION" > "$DEST/VERSION"
ok "ONNX Runtime $VERSION headers in $DEST"
