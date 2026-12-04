#!/bin/bash
# Looks for things that must not be committed: keys, signatures, passwords,
# home-directory paths, e-mail addresses, build output. Checks the files git
# would commit (tracked + untracked, minus ignored). Run before every commit.
#   scripts/check_hygiene.sh
set -uo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/config.sh"
cd "$ROOT"
BAD=0
report() { BAD=1; printf '\033[0;31m%s\033[0m\n' "$1"; printf '%s\n' "$2" | cut -c1-200 | sed 's/^/    /'; }

FILES="$(git ls-files -co --exclude-standard)"
hits="$(printf '%s\n' "$FILES" | grep -E '\.(xssk|xsgn|pem|p12|key|onnx|mov|dylib|dll|a|lib)$|[Pp]assw|(^|/)\.env|(^|/)(build|bin|dist|PCL|third_party)/|\.DS_Store' || true)"
[ -z "$hits" ] || report "files that should not be committed:" "$hits"

# Packages are published only through site/.
hits="$(printf '%s\n' "$FILES" | grep -E '\.tar\.gz$' | grep -Ev '^site/[^/]+\.tar\.gz$' || true)"
[ -z "$hits" ] || report "packages outside site/:" "$hits"

TEXT="$(printf '%s\n' "$FILES" | grep -Ev '\.(png|jpg|gif|mp4|tar\.gz|svg)$|^site/updates\.xri$' || true)"
scan() { # <title> <regex> [exclude regex]
    local out
    out="$(printf '%s\n' "$TEXT" | tr '\n' '\0' | xargs -0 grep -nEI -- "$2" 2>/dev/null | grep -Ev -- "${3:-^$}" || true)"
    [ -z "$out" ] || report "$1" "$out"
}
scan "home-directory paths:" '/Users/[A-Za-z0-9._-]+|/home/[a-z][a-z0-9._-]+/|C:\\Users\\[A-Za-z0-9._-]+' 'check_hygiene\.sh'
scan "e-mail addresses:" '[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[a-z]{2,}' 'noreply@|@example\.|git@github\.com|info@pixinsight\.com|check_hygiene\.sh'
scan "possible secrets:" '(xssk-password|password|passwd|secret|token|api[_-]?key)[[:space:]]*[=:][[:space:]]*["'"'"'][^"'"'"'$]{4,}' 'check_hygiene\.sh|"--xssk-password=" \+ password'

if [ "$BAD" = 0 ]; then ok "nothing suspicious in $(printf '%s\n' "$FILES" | wc -l | tr -d ' ') files"; else exit 1; fi
