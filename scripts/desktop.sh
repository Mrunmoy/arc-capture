#!/usr/bin/env bash
set -euo pipefail
fetch() {
  if [[ ! -f $1 ]]; then
    curl -fsSL --retry 3 --proto '=https' "$2" -o "$1.part"
    echo "$3  $1.part" | sha256sum -c -
    mv "$1.part" "$1"
  fi
}

case "$(uname -s)" in
  MINGW*|MSYS*)
    mkdir -p .tools
    cd .tools
    fetch cmake-3.31.6.zip https://files.pythonhosted.org/packages/18/58/909d6d99acb4e0886d0f660cf4e0fb26f586590e370b2e4ce7a10d06b145/cmake-3.31.6-py3-none-win_amd64.whl bbaed969cef3c427f4f17591feb28db4ae595e3a4bbd45cb35522cee14df6a32
    fetch ninja-1.11.1.4.zip https://files.pythonhosted.org/packages/5b/10/9b8fe9ac004847490cc7b54896124c01ce2d87d95dc60aabd0b8591addff/ninja-1.11.1.4-py3-none-win_amd64.whl 4617b3c12ff64b611a7d93fd9e378275512bb36eff8babff7c83f5116b4f8d66
    [[ -x cmake/data/bin/cmake.exe ]] || unzip -qo cmake-3.31.6.zip
    [[ -x ninja-1.11.1.4.data/scripts/ninja.exe ]] || unzip -qo ninja-1.11.1.4.zip
    fetch aqt-3.3.0.exe https://github.com/miurahr/aqtinstall/releases/download/v3.3.0/aqt.exe 4f74d4c95c464d238d7e17ec2d9b7f22a7c333f0f5270a62584e2b47fc765150
    if [[ ! -f Qt/.qt-6.8.3 ]]; then
      ./aqt-3.3.0.exe install-qt windows desktop 6.8.3 win64_mingw -O Qt --archives qtbase qtdeclarative qtsvg qtshadertools icu
      touch Qt/.qt-6.8.3
    fi
    if [[ ! -x Qt/Tools/mingw1310_64/bin/g++.exe ]]; then
      ./aqt-3.3.0.exe install-tool windows desktop tools_mingw1310 qt.tools.win64_mingw1310 -O Qt
    fi
    export PATH="$PWD/cmake/data/bin:$PWD/ninja-1.11.1.4.data/scripts:$PWD/Qt/Tools/mingw1310_64/bin:$PWD/Qt/6.8.3/mingw_64/bin:$PATH"
    export CMAKE_PREFIX_PATH
    CMAKE_PREFIX_PATH=$(cygpath -m "$PWD/Qt/6.8.3/mingw_64")
    export CXX=g++
    cd ..
    ;;
esac

cmake -S . -B build/desktop -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/desktop
ctest --test-dir build/desktop --output-on-failure
if [[ $1 == run ]]; then exec build/desktop/arc-capture; fi
