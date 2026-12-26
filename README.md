<div align="center">

# VLC Liquid Glass

A Windows x64 fork of [VLC 3.0.24](https://github.com/videolan/vlc/tree/3.0.24) with a frosted glass interface built in Qt.

**[Download for Windows x64](https://github.com/verf1x/vlc-liquid-glass/releases/latest/download/VLC-Liquid-Glass-win64.zip)** · [Release notes and SHA-256](https://github.com/verf1x/vlc-liquid-glass/releases/latest) · [Build status](https://github.com/verf1x/vlc-liquid-glass/actions/workflows/windows-release.yml)

![VLC Liquid Glass paused on a Canadian sunset, with a white cone in the header and floating playback controls](extras/liquid-glass/demo/canada.png)

</div>

## Watch

The header sits above the picture. Drag the cone, a menu label or the empty space to move the window. Click a label to open its menu. Press **F11** to give the video the whole screen.

| Playback | Video menu |
| --- | --- |
| ![The playback bar slides away and returns over the lake](extras/liquid-glass/demo/playing.gif) | ![The glass lens follows the pointer down the Video menu](extras/liquid-glass/demo/menus.gif) |
| Move the pointer to the bottom edge to bring back the controls. Pause to keep them visible. | The lens expands to the width of each menu row. |

## Controls

Hover over the speaker to change the volume. Move across the playback buttons to see the lens follow the pointer.

<p align="center">
  <img src="extras/liquid-glass/demo/lens-compact.gif" width="584" alt="The lens moves between the playback buttons">
</p>

| Volume slider | Video settings |
| --- | --- |
| [![Volume slider over the Swiss Alps](extras/liquid-glass/demo/volume.png)](extras/liquid-glass/demo/volume.png) | [![Video menu above an Alpine glacier](extras/liquid-glass/demo/alpine.png)](extras/liquid-glass/demo/alpine.png) |

## Install

1. Download the [Windows ZIP](https://github.com/verf1x/vlc-liquid-glass/releases/latest/download/VLC-Liquid-Glass-win64.zip) and extract the entire folder somewhere writable.
2. Run `vlc.exe` for portable use. For desktop and Start menu shortcuts on a fresh install, open PowerShell in that folder and run `.\install.ps1 -Package .`.

The build is unsigned. The installer leaves existing VLC installations and file associations alone.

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

## Automatic releases

[Windows release](https://github.com/verf1x/vlc-liquid-glass/actions/workflows/windows-release.yml) runs after pushes and merges to `liquid-glass`. It compiles the launcher, cache generator and Qt plugin from the commit. It uses the checksum-pinned [v1.0.1 archive](https://github.com/verf1x/vlc-liquid-glass/releases/tag/v1.0.1) for the VLC 3.0.24 runtime, compiler libraries and licenses. Keep that asset available until the runtime pin is updated.

A Windows runner builds the plugin cache and checks that the player opens a responsive window with the bundled Qt plugin. The publish job increments the patch version and uploads the ZIP and SHA-256 checksum. Superseded commits and previously tagged commits are skipped. To retry a failed build, use **Run workflow** on `liquid-glass`.

## Credits and licenses

See the [upstream README](README), [VLC authors](AUTHORS) and [license](COPYING). The interface uses [Inter 4.1](https://github.com/rsms/inter), [Lucide 0.468.0](https://github.com/lucide-icons/lucide) and lens effects adapted from [Smooth](https://github.com/verf1x/smooth/tree/a5b6ae9).

### Preview footage

Screenshots and GIFs were captured in the [Windows v1.0.2 build](https://github.com/verf1x/vlc-liquid-glass/releases/tag/v1.0.2) with a scripted pointer. The GIFs use cropped or scaled recordings with a reduced palette. The playback lens clip loops forward and backward.

- **Lake and sunset** — [Winter Canadian sunset over woody mountains](https://commons.wikimedia.org/wiki/File:Winter_Canadian_sunset_over_woody_mountains.webm) by David Zhang. The sunset screenshot and playback GIFs are shared under [CC BY-SA 2.0](https://creativecommons.org/licenses/by-sa/2.0/).
- **Alpine peaks** — [Timelapse of Swiss mountains](https://commons.wikimedia.org/wiki/File:Timelapse_of_Swiss_mountains.webm) by jendall, [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/). The menu and volume previews show the video with the player controls.
