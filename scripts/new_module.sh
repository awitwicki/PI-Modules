#!/bin/bash
# Creates modules/<Name> from templates/module.
#
#   scripts/new_module.sh <Name> [--onnx]
#
# <Name>: CamelCase C++ identifier. It must not be, or be easy to confuse
# with, the name of an existing PixInsight process, script or tool (CPD 7.4).
# --onnx sets ONNX="yes" in module.cfg and enables pi_use_onnx() (see the
# pixinsight-pcl-module skill, references/onnx.md).
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/config.sh"

NEW=""
ONNX_KIT=0
for arg in "$@"; do
    case "$arg" in
        --onnx)    ONNX_KIT=1 ;;
        -h|--help) sed -n '2,9p' "$0"; exit 0 ;;
        -*)        fail "unknown option: $arg" ;;
        *)         NEW="$arg" ;;
    esac
done
[[ "$NEW" =~ ^[A-Z][A-Za-z0-9]*$ ]] || fail "name must match ^[A-Z][A-Za-z0-9]*$"
OLD="TemplateGain"
DEST="$ROOT/modules/$NEW"
[ ! -e "$DEST" ] || fail "$DEST already exists"

lower() { printf '%s' "$1" | tr 'A-Z' 'a-z'; }
OLD_L="$(lower "$OLD")"
NEW_L="$(lower "$NEW")"

mkdir -p "$DEST"
( cd "$ROOT/templates/module" && tar -cf - --exclude build --exclude bin --exclude dist --exclude .DS_Store . ) | ( cd "$DEST" && tar -xf - )
cd "$DEST"
while IFS= read -r f; do
    sed "s/$OLD/$NEW/g; s/$OLD_L/$NEW_L/g" "$f" > "$f.tmp"
    cat "$f.tmp" > "$f"
    rm "$f.tmp"
done < <(find . -type f)
# Files first, then the documentation directory that contains one of them.
while IFS= read -r f; do
    b="$(basename "$f")"
    mv "$f" "$(dirname "$f")/${b//$OLD/$NEW}"
done < <(find . -type f -name "*$OLD*")
mv "doc/tools/$OLD" "doc/tools/$NEW"
# The release date starts today.
sed -i.tmp "s/^\(#define MODULE_RELEASE_YEAR *\).*/\1$(date +%Y)/; s/^\(#define MODULE_RELEASE_MONTH *\).*/\1$(date +%-m)/; s/^\(#define MODULE_RELEASE_DAY *\).*/\1$(date +%-d)/" "src/module/${NEW}Module.cpp"
rm -f "src/module/${NEW}Module.cpp.tmp"
if [ "$ONNX_KIT" = 1 ]; then
    printf '%s\n' '' '# Inference with the ONNX Runtime library bundled with PixInsight (macOS only).' 'ONNX="yes"' 'PLATFORMS="macosx-arm64"' >> module.cfg
    printf '%s\n' '' '# shared/nn: OrtSession (ONNX Runtime C API) and ImageOps.' 'if(BUILD_MODULE)' '  pi_use_onnx()' 'endif()' >> CMakeLists.txt
fi
ok "created modules/$NEW; now run ./build.sh $NEW, then edit module.cfg (TAGLINE, SUMMARY, MENU)"
