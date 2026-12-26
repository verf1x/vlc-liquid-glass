# VLC Liquid Glass

[Download for Windows x64](https://github.com/verf1x/vlc-liquid-glass/releases/latest/download/VLC-Liquid-Glass-win64.zip) · [Release notes and checksums](https://github.com/verf1x/vlc-liquid-glass/releases/latest)

Extract the whole ZIP to a writable folder and open `vlc.exe`. To add desktop and Start menu shortcuts on a fresh install, run `.\install.ps1 -Package .` from the extracted folder in PowerShell.

A Windows x64 fork of [VLC 3.0.24](https://github.com/videolan/vlc/tree/3.0.24) with a redesigned Qt interface.

![Floating playback controls over a sunset in Algonquin Park](extras/liquid-glass/demo/sunset.png)

The playback bar floats over the video, slides away during playback and stays visible on pause. Move the pointer across the controls to see the lens follow it. The same effect stretches to fit each row in the menus.

| Playback | Menus |
| --- | --- |
| ![Playback bar in motion](extras/liquid-glass/demo/playback.gif) | ![Moving between menu items](extras/liquid-glass/demo/menus.gif) |

![Detail of the refractive lens over the controls](extras/liquid-glass/demo/lens.gif)

[Full window with aurora](extras/liquid-glass/demo/aurora.png) · [Media menu](extras/liquid-glass/demo/media-menu.png)

## Build for Windows x64

The changes live in VLC’s Qt frontend and Windows launcher. The build reuses the core libraries, codecs and other plugins from a clean VLC 3.0.24 x64 distribution. A VLC skin alone cannot load this interface.

Use a fresh Linux or WSL checkout. The build generates files inside the source tree. Keep the checkout and Qt paths free of spaces.

- Install Bash, Python 3.10+, GNU build utilities and the Qt 5.15 host tools (`moc`, `uic`, `rcc`).
- Use a MinGW-w64 x86_64 cross compiler with `-mcrtdll=msvcrt-os` support. The tested compiler was GCC 16.2.
- Point `QT_WIN64` at Qt 5.15.2 for MinGW 8.1 x64, including private headers. Point `MINGW_RUNTIME` at the matching directory containing `libstdc++-6.dll`, `libgcc_s_seh-1.dll` and `libwinpthread-1.dll`.

```bash
git clone --branch liquid-glass --single-branch https://github.com/verf1x/vlc-liquid-glass.git
cd vlc-liquid-glass
export QT_WIN64="$HOME/Qt/5.15.2/mingw81_64"
export MINGW_RUNTIME="$HOME/Qt/Tools/mingw810_64/bin"
export VLC_WIN64='/mnt/c/Program Files/VideoLAN/VLC'
bash extras/liquid-glass/build.sh /mnt/d/build/vlc-glass
```

Choose an output folder that does not exist yet. To install for the current Windows user, run this from the checkout in PowerShell.

```powershell
.\extras\liquid-glass\install.ps1 -Package D:\build\vlc-glass
```

The installer creates desktop and Start menu shortcuts. It keeps the original VLC installation and file associations intact.

## Credits and licenses

See the [upstream README](README), [VLC authors](AUTHORS) and [license](COPYING). The interface uses [Inter 4.1](https://github.com/rsms/inter), [Lucide 0.468.0](https://github.com/lucide-icons/lucide) and lens effects adapted from [Smooth](https://github.com/verf1x/smooth/tree/a5b6ae9).

The previews combine captured Qt controls with decoded video frames. A scripted pointer drives the animations. The clips were trimmed, cropped and scaled, with a reduced palette for GIF export.

- Sunset and menu previews use [Algonquin Sunset 2560](https://commons.wikimedia.org/wiki/File:Algonquin_Sunset_2560.webm) by Alexander Kondratskiy, [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/).
- Aurora and lens previews use [Aurora Australis as seen from ISS](https://svs.gsfc.nasa.gov/31281/) from NASA Scientific Visualization Studio, Global Science and Technology Inc. and Marit Jentoft-Nilsen.

## Automatic releases

[Windows release](https://github.com/verf1x/vlc-liquid-glass/actions/workflows/windows-release.yml) runs after pushes and merges to `liquid-glass`. It compiles the launcher, cache generator and Qt plugin from the commit. It uses the checksum-pinned [v1.0.1 archive](https://github.com/verf1x/vlc-liquid-glass/releases/tag/v1.0.1) for the VLC 3.0.24 runtime, compiler libraries and licenses. Keep that asset available until the runtime pin is updated.

A Windows runner builds the plugin cache and checks that the player opens a responsive window with the bundled Qt plugin. The publish job increments the patch version and uploads the ZIP and SHA-256 checksum. Superseded commits and previously tagged commits are skipped. To retry a failed build, use **Run workflow** on `liquid-glass`.
