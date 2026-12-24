# Third-party code

Library code the game links is built or taken from the library itself, not decompiled. (The matching decompilation's
records of where each library's code and data sit in the original exe are
[gtasa-windows-matching](https://github.com/Almamu/gtasa-windows-matching)'s.)

## Vendored: committed under thirdparty/

The three open-source libraries are compiled from their upstream release's files, committed byte for byte under
`thirdparty/`, as gtasa-android does. Nothing of them is downloaded.

| Library | Folder | In the exe | Compiled with |
|---|---|---|---|
| zlib 1.1.3 | `thirdparty/zlib-1.1.3` | RenderWare's rtpng, 7cfe00-7eb5c0 | VC6 SP5 + Processor Pack, RenderWare's flags (`/O2 /Gy /GX /MT /G5 /Ob2`) |
| libpng 1.0.12 | `thirdparty/libpng-1.0.12` | RenderWare's rtpng, 7cfe00-7eb5c0 | VC6 SP5 + Processor Pack, RenderWare's flags and libpng's configuration |
| IJG libjpeg 6b | `thirdparty/jpeg-6b` | the game's, 5c26b0-5d0240 | cl 13 (the game's), as C++ |

- **Upstream only.** Each folder has the sources the exe has code of, the headers they include and the licence, and
  a `VENDOR.md` with the release's URL and sha256 and what was taken and left out. `.gitattributes` keeps git from
  converting their line endings.
- **Our changes are patches**, in `thirdparty/patches/<folder>/`: headers that go next to the library's files
  (libjpeg's `jconfig.h`, libpng's `pngrwreal.h`) and unified diffs (`*.patch`). libjpeg's are its configuration and
  the game's two changes; libpng's are RenderWare's float to int conversion. zlib has none.
- **Compiled from checked-in copies** (#4817): `thirdparty/prepared/<folder>/` is the folder's `.c` and `.h` files with
  the headers added and the diffs applied, written by `tools/libsource.py` (run as a script; `--check` compares, and
  `verify.yml` runs it). The Windows exes (ide/vs2025's libjpeg, libpng and zlib projects) and the Linux and macOS port
  (`port/linux/tools/thirdparty.py`) compile these files; zlib is compiled from `thirdparty/zlib-1.1.3` as it is. The
  diffs stay as the record of what changed. Don't edit the copies: change a patch and run `tools/libsource.py`.
- **Checking or updating a folder:** download the release from the URL in its `VENDOR.md` and run
  `tools/vendor-thirdparty.py <tarball>`. It tells the release by its sha256, reads the files out of it as data
  (nothing in it is run) and diffs them with the folder; `--update` writes them over it instead, keeping `VENDOR.md`.

## Compiled into every build: stb_truetype and stb_dxt

| Library | Folder | Upstream | Licence |
|---|---|---|---|
| stb_truetype 1.28 | `thirdparty/stb` | nothings/stb `21866938` | public domain (Unlicense) or MIT |
| stb_dxt 1.13 | `thirdparty/stb` | nothings/stb `21866938` | public domain (Unlicense) or MIT |

Two headers. `stb_truetype.h` is compiled into `src/Game/Renderer/MenuFont.cpp` alone: it rasterises the menus' vector
font, the player's own `.ttf` or `.otf`. `stb_dxt.h` is compiled into `src/Game/RwStuff/TxdLoad.cpp` alone: it
compresses the BTX textures to DXT1 and DXT5. `VENDOR.md` has the commit and the files' sha256; they're byte for byte upstream's.

## Headers for the Windows exes' renderers

The headers the Windows exes' OpenGL and Vulkan renderers compile against (`rwmbr.vcxproj` and the backends' projects, #4713), committed
so that a Windows machine with only Visual Studio has them.
Each folder's `VENDOR.md` gives the upstream commit, the files taken (only the ones the build includes) and their
sha256; the files are byte for byte upstream's, with their licence headers.

| Headers | Folder | Upstream | Licence |
|---|---|---|---|
| GL ES 2, EGL, KHR | `thirdparty/khronos` | OpenGL-Registry `6af574a1`, EGL-Registry `aa39a347` | MIT (`gl2.h`, `gl2ext.h`, `khrplatform.h`), Apache-2.0 (`gl2platform.h`, `egl.h`, `eglplatform.h`) |
| Vulkan 1.4.357 | `thirdparty/vulkan-headers-1.4.357` | Vulkan-Headers `v1.4.357` (`e3b1eec0`) | Apache-2.0 OR MIT |

## Libraries for the Windows exes

The libraries the Windows exes (`ide/README.md`, #4835) compile as static-library projects of the solution, for Win32
and x64, in place of the Ogg Vorbis 1.0.1 SDK's 32-bit `vorbisfile.lib` (the game's `vorbisFile.dll`). Each folder's `VENDOR.md` gives the release's URL, sha256 and
what was taken; the files are byte for byte upstream's, and `tools/vendor-thirdparty.py` checks them against the
release's tarball. The Linux port takes its system's libogg and libvorbis instead.

| Library | Folder | Upstream | Licence |
|---|---|---|---|
| libogg 1.3.6 | `thirdparty/libogg-1.3.6` | Xiph's `libogg-1.3.6.tar.gz` (16 June 2025) | BSD-3-Clause |
| libvorbis 1.3.7 | `thirdparty/libvorbis-1.3.7` | Xiph's `libvorbis-1.3.7.tar.gz` (4 July 2020): the decoder and `vorbisfile`, no encoder | BSD-3-Clause |

## Prebuilt, downloaded: the Windows exes' libraries

The Windows exes (`tools/windows.py` and ide/vs2025, x86 and x64) link three libraries dynamically, from their
publishers' Windows builds, listed (URL, sha256, the files taken) in `ide/vs2025/windows-libs.targets`. A build of
the solution (Visual Studio or msbuild) runs that file itself, with MSBuild's `DownloadFile`, `VerifyFileHash` and
`Unzip`, and `tools/windows.py` reads the same list in `tools/windows_libs.py`: either downloads them into
`build/windows-libs/downloads/`, checks each against its sha256 and unpacks what the builds read (headers, import
libraries, DLLs, licences). They're not committed:
they're binaries, and large. Their DLLs go next to `gta_sa.exe`, and the releases ship them with their licences.

| Library | Download | sha256 | Licence | What for |
|---|---|---|---|---|
| D3DX9 (Microsoft.DXSDK.D3DX 9.29.952.8, the June 2010 DirectX SDK's) | https://api.nuget.org/v3-flatcontainer/microsoft.dxsdk.d3dx/9.29.952.8/microsoft.dxsdk.d3dx.9.29.952.8.nupkg (signed by Microsoft) | `ead0906ae8a26c18a7525da7490127a2110f7c58f18293738283e30e97c6ea4b` | Microsoft's (the DLL may be distributed with an application) | RenderWare's D3D9 driver: `D3DXAssembleShader` and six matrix and vector functions; its headers, `d3dx9.lib` and `D3DX9_43.dll` |
| OpenAL Soft 1.25.2 | https://openal-soft.org/openal-binaries/openal-soft-1.25.2-bin.zip (the GitHub release's file) | `67a0c4b800bd860c93c04f38caf8cbe4875f9c84700ac430efc451f70e265434` | LGPL-2.1-or-later (`COPYING`, `LICENSE-pffft`) | the audio device, `port/linux/audio/dsound_openal.cpp`; `soft_oal.dll` kept as `OpenAL32.dll` |
| SDL 2.32.10, development package for Visual C++ (libsdl.org's release) | https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-devel-2.32.10-VC.zip (the GitHub release's file) | `af347939395a58b365846aaea27391e69f9ec9d4dd650d6ac40802159b418a6e` | zlib (`LICENSE.txt`) | the pads: SDL's game controllers, `port/linux/platform/pads_sdl2.cpp` (the ports' too); its headers, `SDL2.lib` and `SDL2.dll`, delay-loaded |
| FFmpeg 8.1.3 and its branch's later fixes (n8.1.3-1018-g945159fc5b), x64 (BtbN's FFmpeg-Builds, LGPL shared, the 2026-11-30 autobuild) | https://github.com/FFmpeg-Builds/FFmpeg-Builds/releases/download/autobuild-2026-11-30-12-45/ffmpeg-n8.1.3-1018-g945159fc5b-win64-lgpl-shared-8.1.zip | `ee25bbe9f737686b2184ff119cada3f3db3371e73d9a5839c63feaee84537d4e` | LGPL-3.0-or-later | the user tracks, `port/linux/audio/usertracks_ffmpeg.cpp`: avformat, avcodec, avutil, swresample |
| FFmpeg 6.0, x86 (sudo-nautilus/FFmpeg-Builds-Win32: BtbN's scripts for 32-bit Windows, LGPL shared, built 2023-05-29) | https://github.com/sudo-nautilus/FFmpeg-Builds-Win32/releases/download/latest/ffmpeg-n6.0-latest-win32-lgpl-shared-6.0.zip | `acb272b24862f938aebcca6c8e51b9739ea619e96cba5da89b831b1e64442552` | LGPL-3.0-or-later | the same, for x86: BtbN publishes no 32-bit Windows build |

BtbN deletes a daily autobuild after about two weeks but keeps each month's last one for longer, so pin only a month's
last (the 2026-12-02 one was gone by 2026-12-22, and only builds with the downloads cached still worked). And the 32-bit repository's `latest` is the only release it still has: a
download that has gone (or changed: the sha256 is checked) stops the build with its URL. Then move the pin to another
build of the same libraries (the user tracks use FFmpeg's API since 5.1) and update `ide/vs2025/windows-libs.targets`
and this table.

Nothing proprietary is used to build any more (2026-12-07): until then `deps/` (the toolchain zip) had VS.NET 2002's C
runtime and `rc.exe`, the Platform SDK, the DirectX 9.0b, QuickTime 6, Windows Media Format 9, Ogg Vorbis and EAX
SDKs, and RenderWare 3.6's SDK headers, which the matching build ([gtasa-windows-matching](https://github.com/Almamu/gtasa-windows-matching))
still uses. The Windows exes take the Windows SDK's DirectX headers and libraries, D3DX's package above, FFmpeg's user
tracks in place of QuickTime and Windows Media, OpenAL Soft in place of DirectSound and EAX (with sa_modern's own
minimal `src/Game/Audio/eax.h`), and RenderWare's headers are sa_modern's own ([renderware-headers.md](renderware-headers.md)).

## Fixes from SilentPatch

Some fixes of PC's own bugs come from SilentPatch for GTA San Andreas, by Adrian Zdanowicz (Silent), used with his permission
(the user, 2026-12-04) and under its MIT licence, kept in `thirdparty/silentpatch/LICENSE` (from
https://github.com/CookiePLMonster/SilentPatch, `LICENSE` on master). SilentPatch patches the released exe at run time;
here a fix is rewritten as plain source, with no hooks or byte patches (until 2026-12-07 under `GTA_FIXES`, so that
the matching builds were unchanged).

- **Each fix is credited where it is:** a `// Fix from SilentPatch (MIT, by Silent): <what>` comment at the code, and
  "from SilentPatch" in its pull request and in its entry on the wiki's
  [Fixes](https://github.com/Almamu/sa_modern/wiki/Fixes) page.
- **Only SilentPatch, only for fixes** (and WidescreenFixesPack, below). The decompiled code comes from the Android
  decompilation and our own reversing alone, and no other fix or patch project, mod or decompilation is a source.

## Widescreen fixes from WidescreenFixesPack

The cutscene borders by the screen's shape with the view that goes with them, the full-screen pause map and the view's
width setting follow GTASA.FusionFix of ThirteenAG's WidescreenFixesPack (the user's request, 2026-12-24;
https://github.com/ThirteenAG/WidescreenFixesPack, `source/GTASA.FusionFix` at `0a74080a`, GPLv3 as this project). It
patches the released exe at run time; here the borders' arithmetic is taken (`CDraw::GetCutsceneFrame`, credited there)
and the rest is written anew on the game's own source, with no hooks or byte patches.
