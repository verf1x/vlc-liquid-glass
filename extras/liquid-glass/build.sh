#!/usr/bin/env bash
# Build only the Windows shell and Qt interface against a stock VLC 3.0.24 x64 runtime.
set -euo pipefail
V=$(cd "$(dirname "$0")/../.." && pwd)
G="$V/extras/liquid-glass"
Q="$V/modules/gui/qt"
T=$(realpath "${QT_WIN64:?Set QT_WIN64 to the MinGW 64-bit Qt 5.15.2 directory}")
stock=$(realpath "${VLC_WIN64:?Set VLC_WIN64 to a pristine VLC 3.0.24 x64 distribution}")
N=$(realpath -m "${1:?Pass a new output directory}")
test ! -e "$N" || { echo "Output path already exists" >&2; exit 1; }
test -f "$stock/libvlccore.dll" && test -f "$T/bin/Qt5Core.dll" || exit 1
mkdir -p "$N"
cp -r "$stock"/{hrtfs,locale,lua,plugins,skins,libvlc.dll,libvlccore.dll,*.txt} "$N/"
cp "$T"/bin/{Qt5Core,Qt5Gui,Qt5Network,Qt5Svg,Qt5Widgets,Qt5WinExtras}.dll "$N/"
cp "${MINGW_RUNTIME:?Set MINGW_RUNTIME to the Qt compiler runtime directory}"/{libgcc_s_seh-1,libstdc++-6,libwinpthread-1}.dll "$N/"
cp -r "$T"/plugins/{platforms,iconengines,imageformats} "$N/"
cp -r "$G/assets/." "$N/"
cp "$G/win64-config.h" "$V/config.h"
cd "$Q"
CXX=x86_64-w64-mingw32-g++
# Older MinGW toolchains on Ubuntu default to MSVCRT and lack -mcrtdll.
crt=()
if "$CXX" -mcrtdll=msvcrt-os -x c++ -E /dev/null >/dev/null 2>&1; then
    crt=(-mcrtdll=msvcrt-os)
fi
flags=("${crt[@]}" -include "$G/msvcrt.hpp" -O1 -pipe -w -std=gnu++17 -fpermissive -DQT_USE_QSTRINGBUILDER -DQT_NO_CAST_FROM_BYTEARRAY -DQT_NO_DEBUG -DQT_WIDGETS_LIB -DQT_GUI_LIB -DQT_CORE_LIB -D__PLUGIN__ -DMODULE_STRING='"qt"' -DHAVE_CONFIG_H -DUPDATE_CHECK -DENABLE_VLM -DENABLE_SOUT -I. -I$V -I$V/include -I$T/include/QtGui/5.15.2/QtGui -I$T/include/QtCore/5.15.2 -I$T/include -I$T/include/Qt{Core,Widgets,Gui,WinExtras,Network,Svg})
 sed 's/@VERSION_MAJOR@/3/g;s/@VERSION_MINOR@/0/g;s/@VERSION_REVISION@/24/g' "$V/include/vlc/libvlc_version.h.in" > "$V/include/vlc/libvlc_version.h"
 python3 - "$V" <<'PY'
import sys,pathlib,json
root=pathlib.Path(sys.argv[1])
(root/'include/vlc_about.h').write_text(''.join('static const char psz_'+n+'[] = '+json.dumps((root/f).read_text(),ensure_ascii=False)+';\n' for n,f in [('thanks','THANKS'),('authors','AUTHORS'),('license','COPYING')]))
PY
 for i in ui/*.ui;do (echo '#define Q_(a,b) QString::fromUtf8(_(a))';uic -tr Q_ "$i")|sed 's/Q_("_([\\]"\(.*\)[\\]")"/Q_("\1"/' > "${i%.ui}.h"; done
 grep -oE 'gui/qt/[^ ]+\.moc\.cpp' Makefile.am |cut -c8- |while read f;do moc -D_WIN32 -D_WIN64 -DENABLE_VLM -DUPDATE_CHECK -DHAVE_CONFIG_H -I$V -I$V/include -I. -o "$f" "${f%.moc.cpp}.hpp";done
 python3 "$G/icons.py"
 grep -oE 'gui/qt/[a-zA-Z0-9_./]+\.cpp' Makefile.am|cut -c8-|sort -u > files
cp "$N/libvlccore.dll" .
export CXX
 printf "%q\n" "${flags[@]}" >flags
 cat files | xargs -P"${JOBS:-6}" -n1 bash -c 'o=${1%.cpp}.o; "$CXX" @flags -c "$1" -o "$o" 2>"$1.log" || { echo failed "$1"; head -80 "$1.log" >&2; exit 1; }' _
 "$CXX" "${crt[@]}" -shared -o libqt_plugin.dll $(sed 's/cpp$/o/' files) ./libvlccore.dll -L$T/lib -lQt5Widgets -lQt5Gui -lQt5Core -lQt5Svg -lQt5WinExtras -lQt5Network -lole32 -loleaut32 -lcomctl32 -luuid -lshell32 -lgdi32 -luser32 -lwinmm -ldwmapi -lshlwapi -lws2_32 -ladvapi32 -Wl,-Map,native.map -s
chmod -R u+rwX "$N/plugins"
cp libqt_plugin.dll "$N/plugins/gui/"
cd "$V/bin"
sed -e 's/vlc.ico/liquid-glass.ico/g;s/@VERSION_MAJOR@/3/g;s/@VERSION_MINOR@/0/g;s/@VERSION_REVISION@/24/g;s/@VERSION_EXTRA@/0/g;s/@VERSION@/3.0.24/g;s/@COPYRIGHT_YEARS@/1996-2026/g;s/"VLC media player"/"VLC Liquid Glass"/g' vlc_win32_rc.rc.in >glass.rc
# Layered child windows require a Windows 8+ compatibility declaration.
sed '/<\/application>/i\            <supportedOS Id="{4a2f28e3-53b9-4441-ba9c-d69d4a4a6e38}"/>\n            <supportedOS Id="{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}"/>' ../extras/package/win32/vlc.exe.manifest >glass.manifest
sed -i 's/"vlc.exe.manifest"/"glass.manifest"/' glass.rc
x86_64-w64-mingw32-windres -I"$G/assets" -I../share/icons -I../extras/package/win32 -i glass.rc -o glass.o
# Link the Qt runtime in the host import table. VLC keeps its normal restricted plugin DLL search path.
cat >qt_runtime.cpp <<'CPP'
#include <QApplication>
#include <QSvgRenderer>
extern "C" const QMetaObject *const qtRuntime[] = {&QApplication::staticMetaObject,&QSvgRenderer::staticMetaObject};
CPP
x86_64-w64-mingw32-g++ "${crt[@]}" -include "$G/msvcrt.hpp" -w -O2 -I$T/include -I$T/include/Qt{Core,Widgets,Gui,Svg} -c qt_runtime.cpp
cp "$N/libvlc.dll" .
x86_64-w64-mingw32-gcc "${crt[@]}" -std=gnu11 -I.. -I../include -DHAVE_CONFIG_H -O2 -w -c ../compat/setenv.c
for src in winvlc cachegen; do
  x86_64-w64-mingw32-gcc "${crt[@]}" -std=gnu11 -I.. -I../include -DHAVE_CONFIG_H -O2 -w -c $src.c
  opts=setenv.o; name=vlc-cache-gen
  if [ "$src" = winvlc ]; then opts=-mwindows; name=vlc;fi
  x86_64-w64-mingw32-g++ "${crt[@]}" $opts $src.o glass.o qt_runtime.o ./libvlc.dll -L$T/lib -lQt5Widgets -lQt5Svg -lQt5Gui -lQt5Core -lshell32 -lole32 -luuid -s -o "$N/$name.exe"
done


echo "Run vlc-cache-gen.exe on the new plugins directory under Windows before starting VLC."
