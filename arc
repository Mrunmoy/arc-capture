#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
case "${1:-}" in
  check) flags=(--dry-run --Werror) ;;
  format) flags=(-i) ;;
  *) echo 'Usage: arc {check|format}' >&2; exit 2 ;;
esac
formatter=$(bash scripts/formatter.sh)
"$formatter" --version
if [[ $1 == check ]]; then
  bash -n arc
  bash -n scripts/formatter.sh
  git -c core.whitespace=cr-at-eol diff --check "$(git hash-object -t tree /dev/null)" -- .
  printf 'int main() {}\n' | "$formatter" --style=file --dry-run --Werror
fi
git ls-files -z --cached --others --exclude-standard -- '*.cpp' '*.h' '*.hpp' '*.cc' '*.cxx' '*.c' '*.hh' '*.hxx' '*.mm' |
  while IFS= read -r -d '' file; do
    if [[ -f $file ]]; then "$formatter" --style=file "${flags[@]}" -- "$file"; fi
  done
