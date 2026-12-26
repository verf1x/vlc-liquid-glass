#!/usr/bin/env bash
set -euo pipefail
root=$(pwd)
deps=$(mktemp -d)
cd "$deps"
fetch() {
    curl -fsSL --retry 4 --retry-all-errors --max-time 240 "$1" -o "$2"
    echo "$3  $2" | sha256sum -c -
}
qt=https://download.qt.io/online/qtsdkrepository/windows_x86/desktop/qt5_5152/qt.qt5.5152.win64_mingw81
while read -r module digest; do
    fetch "$qt/5.15.2-0-202011130602${module}-Windows-Windows_10-Mingw-Windows-Windows_10-X86_64.7z" "$module.7z" "$digest"
    7z x -y "$module.7z" > /dev/null
done <<'QT'
qtbase fc3c3b1e6ef10973fb0fc3dc0a8859f2db6abd43d328f0f60ac24d49fc18aab9
qtsvg e6ac54f83b27452e9b39d71f0970b2d68a3e58921a15fd9bca1e146b996b7a96
qtwinextras 770264b1f6cb98771c0ca19706071f4b0d668e99e3fd4874a1a07d4c5893a588
QT
# Frozen VLC 3.0.24 core, non-Qt plugins, compiler runtime and license texts.
# The build replaces the launcher, cache generator, interface and theme.
fetch https://github.com/verf1x/vlc-liquid-glass/releases/download/v1.0.1/VLC-Liquid-Glass-win64.zip runtime.zip c0386734968b506edf05f12c2ffa6c3e874c8ff3a9b413065c45cf46d89ab482
unzip -q runtime.zip -d runtime
export QT_WIN64="$deps/5.15.2/mingw81_64" VLC_WIN64="$deps/runtime" MINGW_RUNTIME="$deps/runtime"
cd "$root"
export QT_SELECT=qt5
JOBS="${JOBS:-$(nproc)}" bash extras/liquid-glass/build.sh "$root/package"
cp -r "$VLC_WIN64/licenses" extras/liquid-glass/install.ps1 package/
cd package
rm -f plugins/plugins.dat
zip -qr -1 ../player.zip .
