#!/bin/bash
# Makes a complete release of one module from one Mac, without a Windows
# machine:
#
#   1. takes the unsigned modules that CI built for the current commit
#      (artifacts <Module>-module-<platform>-<sha>, downloaded by hand from
#      the run's page on GitHub: Actions -> the build run -> Artifacts);
#   2. signs them with the developer key, asking for its password once;
#   3. packages them (scripts/package.sh);
#   4. publishes them into site/ and signs updates.xri (scripts/site.py publish).
#
#   scripts/release.sh <Module> --xssk-file=PATH [--notes=FILE]
#                      [--modules-dir=DIR] [--local] [--pixinsight=PATH]
#
# --notes        HTML fragment with the release notes, shown by PixInsight
# --modules-dir  where the artifacts were downloaded (default ~/Downloads);
#                each may be the .zip GitHub serves or the unpacked folder
# --local        use the binaries already in modules/<Module>/bin instead of
#                CI artifacts (a module with only the platform built here)
#
# Requirements: HEAD pushed and built by CI, no uncommitted changes in the
# module (the package takes the documentation page from the working tree);
# PixInsight closed. Nothing is committed or pushed: the script prints the
# remaining steps.
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/config.sh"

NOTES=""
MODULES_DIR="$HOME/Downloads"
XSSK="${XSSK_FILE:-}"
PI="/Applications/PixInsight/PixInsight.app/Contents/MacOS/PixInsight"
LOCAL=0
NAME=""
for arg in "$@"; do
    case "$arg" in
        --notes=*)       NOTES="${arg#*=}" ;;
        --modules-dir=*) MODULES_DIR="${arg#*=}" ;;
        --xssk-file=*)   XSSK="${arg#*=}" ;;
        --pixinsight=*)  PI="${arg#*=}" ;;
        --local)         LOCAL=1 ;;
        -h|--help)       sed -n '2,25p' "$0"; exit 0 ;;
        -*)              fail "unknown option: $arg" ;;
        *)               NAME="$arg" ;;
    esac
done
load_module "$NAME"
[ "$(uname -s)" = Darwin ] || fail "run this script on macOS"
[ -n "$XSSK" ] && [ -f "$XSSK" ] || fail "signing key not found; pass --xssk-file=PATH (keep it outside the repository)"
[ -x "$PI" ]   || fail "PixInsight executable not found: $PI"
[ -t 0 ]       || fail "the password must be typed interactively; run this script from a terminal"
[ -z "$NOTES" ] || [ -f "$NOTES" ] || fail "notes file not found: $NOTES"

cd "$ROOT"
SHA="$(git rev-parse HEAD)"
git diff --quiet HEAD -- "$MODULE_DIR" cmake shared repo.cfg || fail "uncommitted changes in the module or the shared build files; commit and push them first"
VERSION="$(module_version)"

if [ "$LOCAL" = 0 ]; then
    [ -d "$MODULES_DIR" ] || fail "modules directory not found: $MODULES_DIR"
    for p in $PLATFORMS; do
        platform_paths "$p"
        file="$(basename "$MODULE_FILE")"
        artifact="$MODULE_NAME-module-$p-$SHA"
        mkdir -p "$BIN_DIR"
        rm -f "$MODULE_FILE" "$BIN_DIR/$MODULE_NAME-pxm.xsgn"
        # The artifact holds the file under its platform folders
        # (macosx/arm64/..., windows/x64/...): upload-artifact keeps the path
        # below the common parent of its patterns. Accept any depth.
        if [ -f "$MODULES_DIR/$artifact.zip" ]; then
            info "unzipping $artifact.zip"
            unzip -o -q -j "$MODULES_DIR/$artifact.zip" "$file" "*/$file" -d "$BIN_DIR" 2>/dev/null || true
            [ -f "$MODULE_FILE" ] || fail "$artifact.zip does not contain $file"
        elif [ -d "$MODULES_DIR/$artifact" ]; then
            found="$(find "$MODULES_DIR/$artifact" -type f -name "$file" | head -n 1)"
            [ -n "$found" ] || fail "$artifact/ does not contain $file"
            info "taking ${found#"$MODULES_DIR"/}"
            cp "$found" "$BIN_DIR/"
        else
            fail "$artifact(.zip) not found in $MODULES_DIR; download it from the build run of commit $SHA (Actions -> run -> Artifacts)"
        fi
        # Browser downloads are quarantined; Gatekeeper would then refuse to
        # load the module, here and (from a package) for every user.
        xattr -c "$MODULE_FILE"
    done
fi

# The package ships the LICENSE of the pinned PCL. A machine that only signs
# CI builds has no checkout yet: fetch the sources (nothing is compiled).
find_pcl >/dev/null || bash scripts/fetch_pcl.sh
find_pcl >/dev/null || fail "PCL not found after fetching; set PCLDIR to a checkout of $PCL_SHA"

read -r -s -p "Password for $(basename "$XSSK"): " PI_XSSK_PASSWORD; echo
[ -n "$PI_XSSK_PASSWORD" ] || fail "empty password"
export PI_XSSK_PASSWORD

bash scripts/sign.sh "$MODULE_NAME" --xssk-file="$XSSK" --pixinsight="$PI"
rm -f "$MODULE_DIR/dist/$MODULE_NAME"-*.tar.gz "$MODULE_DIR/dist/$MODULE_NAME"-*.tar.gz.sha1
bash scripts/package.sh "$MODULE_NAME"
ARGS=( publish "$MODULE_NAME" "--xssk-file=$XSSK" "--pixinsight=$PI" )
[ -z "$NOTES" ] || ARGS+=( "--notes=$NOTES" )
python3 scripts/site.py "${ARGS[@]}"
unset PI_XSSK_PASSWORD

cat <<END

$MODULE_NAME $VERSION is in site/. To publish:

  git status site/                 # review: updates.xri, catalog.json, packages
  git add site/ && git commit -m "Release $MODULE_NAME $VERSION" && git push
  git tag $MODULE_NAME-v$VERSION $SHA && git push origin $MODULE_NAME-v$VERSION

GitHub Pages deploys site/ after the push (workflow "pages").
END
