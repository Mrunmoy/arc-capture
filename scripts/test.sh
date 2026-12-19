#!/usr/bin/env bash
set -euo pipefail

compiler=${CXX:-clang++}
tidy=clang-tidy
case "$(uname -s)" in
  MINGW*|MSYS*)
    dir=llvm-mingw-20261215-ucrt-x86_64
    if [[ -z ${CXX:-} ]]; then
      if [[ ! -x .tools/$dir/bin/clang++.exe ]]; then
        mkdir -p .tools
        curl -fsSL --retry 3 --proto '=https' \
          "https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/$dir.zip" -o ".tools/$dir.zip"
        echo "3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797  .tools/$dir.zip" | sha256sum -c -
        "$(cygpath -u "$WINDIR")/System32/tar.exe" -xf ".tools/$dir.zip" -C .tools
      fi
      export PATH="$PWD/.tools/$dir/bin:$PATH"
    fi ;;
esac
mkdir -p build

flags=(-std=c++20 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror)
if [[ ${SANITIZE:-0} == 1 ]]; then
  flags+=(-g "-fsanitize=address,undefined" -fno-omit-frame-pointer -fno-sanitize-recover=all)
fi
for src in Software/tests/*.cpp; do
  out="build/$(basename "$src" .cpp)_test"
  "$compiler" "${flags[@]}" "$src" -o "$out"
  "$out"
  echo "$src passed"
if command -v "$tidy" >/dev/null; then
  "$tidy" "$src" -- -std=c++20
elif [[ ${REQUIRE_TIDY:-0} == 1 ]]; then
  echo 'clang-tidy required' >&2
  exit 1
else
  echo 'clang-tidy unavailable. Static analysis skipped.' >&2
fi
done
