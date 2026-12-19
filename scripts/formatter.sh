#!/usr/bin/env bash
set -euo pipefail

# The wheels contain standalone binaries. Python is not needed.
case "$(uname -s)-$(uname -m)" in
  MINGW*-x86_64|MSYS*-x86_64) target=win_amd64 ;;
  Linux-x86_64) target=manylinux_2_27_x86_64.manylinux_2_28_x86_64 ;;
  Linux-aarch64) target=manylinux_2_27_aarch64.manylinux_2_28_aarch64 ;;
  Darwin-x86_64) target=macosx_10_9_x86_64 ;;
  Darwin-arm64) target=macosx_11_0_arm64 ;;
  *) echo "No formatter for $(uname -sm)" >&2; exit 1 ;;
esac
read -r digest url < <(awk -v t="-$target.whl" 'index($2,t) {print;exit}' scripts/formatter.lock)
dir=".tools/$(basename "$url" .whl)"
exe=clang-format
if [[ $target == win_* ]]; then exe=clang-format.exe; fi
if [[ ! -x $dir/$exe ]]; then
  mkdir -p "$dir"
  tmp=$(mktemp -d "$dir/tmp.XXXXXXXX")
  trap 'rm -f "$tmp/download.zip" "$tmp/$exe"; rmdir "$tmp"' EXIT
  curl -fsSL --retry 3 --proto '=https' "$url" -o "$tmp/download.zip"
  if command -v sha256sum >/dev/null; then
    hash=$(sha256sum "$tmp/download.zip")
  else
    hash=$(shasum -a 256 "$tmp/download.zip")
  fi
  [[ ${hash%% *} == "$digest" ]] || { echo "Formatter checksum mismatch" >&2; exit 1; }
  if [[ $target == win_* ]]; then
    "$(cygpath -u "$WINDIR")/System32/tar.exe" -xOf "$tmp/download.zip" "clang_format/data/bin/$exe" > "$tmp/$exe"
  else
    unzip -p "$tmp/download.zip" "clang_format/data/bin/$exe" > "$tmp/$exe"
  fi
  chmod +x "$tmp/$exe"
  mv "$tmp/$exe" "$dir/$exe"
fi
printf '%s\n' "$dir/$exe"
