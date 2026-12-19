#!/usr/bin/env bash
set -euo pipefail
fetch() {
  if [[ ! -f $1 ]]; then
    curl -fsSL --retry 3 --proto '=https' "$2" -o "$1.part" || return 1
    echo "$3  $1.part" | sha256sum -c - || return 1
    mv "$1.part" "$1"
  fi
}

case "$(uname -s)" in
  MINGW*|MSYS*)
    mkdir -p .tools
    cd .tools
    archive="$(cygpath -u "$WINDIR")/System32/tar.exe"
    fetch cmake-3.31.6.zip https://files.pythonhosted.org/packages/18/58/909d6d99acb4e0886d0f660cf4e0fb26f586590e370b2e4ce7a10d06b145/cmake-3.31.6-py3-none-win_amd64.whl bbaed969cef3c427f4f17591feb28db4ae595e3a4bbd45cb35522cee14df6a32
    fetch ninja-1.11.1.4.zip https://files.pythonhosted.org/packages/5b/10/9b8fe9ac004847490cc7b54896124c01ce2d87d95dc60aabd0b8591addff/ninja-1.11.1.4-py3-none-win_amd64.whl 4617b3c12ff64b611a7d93fd9e378275512bb36eff8babff7c83f5116b4f8d66
    [[ -x cmake/data/bin/cmake.exe ]] || "$archive" -xf cmake-3.31.6.zip
    [[ -x ninja-1.11.1.4.data/scripts/ninja.exe ]] || "$archive" -xf ninja-1.11.1.4.zip
    fetch aqt-3.3.0.exe https://github.com/miurahr/aqtinstall/releases/download/v3.3.0/aqt.exe 4f74d4c95c464d238d7e17ec2d9b7f22a7c333f0f5270a62584e2b47fc765150
    if [[ ! -f Qt/.qt-6.8.3 ]]; then
      ./aqt-3.3.0.exe install-qt windows desktop 6.8.3 win64_mingw -O Qt --archives qtbase qtdeclarative qtsvg qtshadertools icu
      touch Qt/.qt-6.8.3
    fi
    if [[ ! -x Qt/Tools/mingw1310_64/bin/g++.exe ]]; then
      ./aqt-3.3.0.exe install-tool windows desktop tools_mingw1310 qt.tools.win64_mingw1310 -O Qt
    fi
    fetch colmap-4.2.1.zip https://github.com/colmap/colmap/releases/download/4.2.1/colmap-x64-windows-nocuda.zip c493d88cb4a43f21afba42cb55bf786e5434a0420e73db0ba1454c5d8b3686ae
    mkdir -p colmap colmap-gpu
    [[ -x colmap/bin/colmap.exe ]] || "$archive" -xf colmap-4.2.1.zip -C colmap
    export ARC_COLMAP ARC_GPU
    ARC_COLMAP=$(cygpath -m "$PWD/colmap/bin/colmap.exe")
    if command -v nvidia-smi >/dev/null && nvidia-smi -L | grep -q 'GPU '; then
      if fetch colmap-gpu.zip https://github.com/colmap/colmap/releases/download/4.2.1/colmap-x64-windows-cuda.zip e9c5cbd84c2ea986d2e970a2473fc2d2e6b34a2cdcf5d3df2765c319a63af881; then
        [[ -x colmap-gpu/bin/colmap.exe ]] || "$archive" -xf colmap-gpu.zip -C colmap-gpu
        ARC_GPU=$(cygpath -m "$PWD/colmap-gpu/bin/colmap.exe")
      fi
    fi
    export PATH="$PWD/cmake/data/bin:$PWD/ninja-1.11.1.4.data/scripts:$PWD/Qt/Tools/mingw1310_64/bin:$PWD/Qt/6.8.3/mingw_64/bin:$PATH"
    export CMAKE_PREFIX_PATH
    CMAKE_PREFIX_PATH=$(cygpath -m "$PWD/Qt/6.8.3/mingw_64")
    export CXX=g++
    cd ..
    ;;
esac

cmake -S . -B build/studio -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/studio
ctest --test-dir build/studio --output-on-failure
if [[ $1 == run ]]; then
  shift
  if [[ $(uname -s) == Darwin ]]; then
    exec build/studio/arc-capture.app/Contents/MacOS/arc-capture "$@"
  fi
  exec build/studio/arc-capture "$@"
fi
