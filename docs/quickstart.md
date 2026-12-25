# Quickstart

How to play sa_modern with the latest fixes: from a release (the easy way) or built from this repository. Each step
links to the detailed docs instead of repeating them.

## What you need

- **Your own copy of *Grand Theft Auto: San Andreas* for PC, version 1.0**: the folder of a Windows install, with
  `models/gta3.img`, `data/gta.dat`, `audio/`, `movies/` and the rest. Nothing of the game is downloaded or included,
  apart from the scripts, data files and texts listed below. The same Windows folder serves every platform: copy it to
  your Linux or Mac machine if needed.
- **Other versions:** everything here is made and checked against the 1.0 files. A Steam install's files have been
  played on (a crash on the Steam version's silent radio tracks is fixed, #5676), but nothing else about the Steam
  version is documented or checked. The release archives' data files are 1.0's, so copying them over a Steam
  install replaces Steam's own.
- **Make a backup of your game folder first.** A release or a build replaces game files: the exe on Windows, and on
  every platform the scripts, the data files, the texts, `models/padbtns.txd` and `stream.ini` (below).

## Play a release (recommended)

Releases are at **<https://github.com/Almamu/sa_modern/releases>**, one per `vX.Y.Z` tag. Take the newest one.

### 1. Pick your download

| Asset | For |
|---|---|
| `gtasa-pc-<version>-windows-x86.zip` | Windows 10 or later, 32-bit or 64-bit: `gta_sa.exe` (Direct3D 9, OpenGL and Vulkan), `gta_sa.pdb`, `gta_sa.symbols.txt` and the DLLs it loads (`D3DX9_43.dll`, OpenAL Soft's `OpenAL32.dll`, FFmpeg's and `SDL2.dll`, their licences in `licences/`) |
| `gtasa-pc-<version>-windows-x64.zip` | the same for 64-bit Windows 10 or later |
| `gtasa-pc-<version>-linux-x86-64.tar.xz` | Linux x86-64: `gta_sa` (OpenGL ES 2 and Vulkan), built on Ubuntu 24.04. It loads its libraries from the system: the archive's `README.txt` lists the packages |
| `gtasa-pc-<version>-linux-i386.tar.xz` | Linux, 32-bit: the same. It needs 32-bit libraries and your GPU's 32-bit driver |
| `gtasa-pc-<version>-linux-aarch64.tar.xz` | Linux arm64. Only built and started on GitHub's arm64 runner; **untested on real hardware** |
| `gtasa-pc-<version>-macos-universal.zip` (or `-macos-arm64.zip`) | macOS 15 or later: `gtasa-pc.app` (Metal). It's universal (Apple Silicon and Intel) when both builds succeeded; v0.2.5 has the arm64 `.app` only, because the Intel build failed |
| `*-debug.tar.xz`, `*-debug.zip` | the debug information (Linux `gta_sa.debug`, macOS dSYM): only needed to debug ([README, "The debug files"](../README.md#releases)) |
| `SHA256SUMS` | every asset's SHA-256 (`sha256sum -c SHA256SUMS --ignore-missing`) |

Every player archive also has the **game files sa_modern builds itself**, at their paths in the game's folder:

- `data/script/main.scm` and `script.img`: the scripts compiled from source, with the script fixes;
- `data/` (the `.dat`, `.ide` and `.ipl` files, `handling.cfg` and the rest), `models/effects.fxp`, `stream.ini` and
  `audio/CONFIG/`: the text data files, with the data fixes;
- `text/american.gxt`, `french.gxt`, `german.gxt`, `italian.gxt` and `spanish.gxt`: the texts, with their fixes and
  new texts;
- `models/padbtns.txd`: the pads' button glyphs.

The release notes list each fix. `data/script/README.txt` and `data/README-data-files.txt` in the archive explain them.

### 2. Install it

**Windows**

1. Back up your game folder, or at least `gta_sa.exe` and the files listed above.
2. Unzip the archive and copy **everything inside its top folder** into your game's folder (the one that holds
   `gta_sa.exe`), replacing the files that are already there.
3. Start `gta_sa.exe` from the game's folder.

**Linux**

1. Back up your game folder.
2. Unpack the archive anywhere: `tar -xJf gtasa-pc-<version>-linux-x86-64.tar.xz`.
3. Copy its `data`, `models`, `audio` and `text` folders and `stream.ini` into your game's folder, over your own
   files.
4. Install the libraries the archive's `README.txt` lists (on Ubuntu 24.04, its `apt install` line; with `:i386`
   after each package for the i386 build). FFmpeg 6 is needed only for the movies and MP3/AAC/WMA user tracks.
   Without it, or with another FFmpeg version, the game still runs without them.
5. Run it: `./gta_sa --data "/path/to/GTA San Andreas"`. You can also set `GTASA_DATA=<folder>` or start it from
   inside that folder. The folder is remembered, so `./gta_sa` alone works after that.

**macOS**

1. Back up your game folder.
2. Unzip the archive. Copy its `data`, `models`, `audio` and `text` folders and `stream.ini` into your game's
   folder, over your own files. Put `gtasa-pc.app` wherever you like (Applications, for example).
3. The app is signed ad hoc and isn't notarised, so start it the first time with right-click, Open (or run
   `xattr -dr com.apple.quarantine gtasa-pc.app`).
4. Started from the Finder, it asks for the game's folder once and remembers it. From Terminal:
   `gtasa-pc.app/Contents/MacOS/gtasa-pc --data "/path/to/GTA San Andreas"`.

### 3. First start

- **The device selection window** (Windows and Linux) picks the display, the resolution and the renderer: Direct3D
  9 (PC's), OpenGL or Vulkan on Windows; OpenGL ES 2 or Vulkan on Linux. macOS has no window and always uses Metal.
  "Don't ask again" skips the window at later starts. To see it again, hold Shift (or a pad's Back) while the game
  starts, or set Options > Display Setup > Screen > Start-up Window back to Show.
- **The settings** are kept in one text file, `sa.ini`, in the **user folder**, together with the saves, the
  gallery and `User Tracks/`:

  | Platform | User folder |
  |---|---|
  | Windows | `Documents\GTA San Andreas User Files`. If that can't be written, `%LOCALAPPDATA%\GTA San Andreas User Files`, then the game's `data` folder |
  | Linux | `~/.local/share/gtasa-pc` (`$XDG_DATA_HOME/gtasa-pc`; `GTASA_USER_DIR` picks another) |
  | macOS | `~/Library/Application Support/gtasa-pc` (`GTASA_USER_DIR` picks another) |

  **Your settings and saves are kept.** The first start without a `sa.ini` creates it from PC's `gta_sa.set` and
  the settings earlier builds kept (the registry on Windows, `settings.ini` on Linux and macOS), and leaves those
  files where they are. PC's saves load as they are. Edit `sa.ini` only while the game isn't running.
- **Settings worth knowing.** [docs/settings.md](settings.md) lists every key. Most are in Options > Display Setup:

  | What | Where | `sa.ini` key |
  |---|---|---|
  | Renderer | the device selection window | `Renderer` |
  | Anti-aliasing: MSAA 2x/4x/8x, FXAA | Graphics, Anti Aliasing | `Antialiasing`, `FXAA` |
  | Smooth Gradients: fewer colour bands in the sky, fog and dark scenes (on by default; off is PC's own picture) | Graphics | `SmoothGradients` |
  | Draw distance (the slider goes past PC's 1.8, up to 4.0) | Graphics, Draw Distance | `DrawDistance` |
  | The map drawn out into the fog instead of popping in (on by default) | no menu row | `DrawDistanceToFog` |
  | Plant, grille and glass edges blended with what's behind them (on by default) | no menu row | `FixAlphaEdges` |
  | Frame limit, Vertical Sync, Frame Pacing | Screen | `FrameLimit`, `VerticalSync`, `FramePacing` |
  | The PlayStation 2's menu (tabs, the default) or PC's | Interface, Menu Style | `MenuStyle` |
  | HUD Mode, Radar Mode, HUD Aspect (4:3 box or screen edges), HUD Scale; subtitle size, colour and background | HUD; Interface, Subtitles | `HUD`, `RadarMode`, `HudAspect`, `HudScale`, `Subtitle*` |
  | Widescreen: the cutscenes' borders, the pause map over the whole screen, a wider or narrower view | no menu rows | `CutsceneBorders`, `FullscreenMap`, `FovScale` |
  | Streaming: how much of the world is kept loaded, and how much it loads per frame and ahead of the camera | no menu rows | `StreamingMemoryMB`, `StreamingBudgetMs`, `StreamingLookAheadMs`, `SkyStreaming` and the other `Streaming*` keys |

  A setting docs/settings.md lists may be newer than your release (`DrawDistanceToFog`, `FixAlphaEdges` and the
  streaming keys came after v0.2.5). The page as of a release's tag lists what that release has. A key the game
  doesn't know is kept in the file and ignored.
- **If the renderer won't start**: on Windows, the next start falls back to Direct3D 9 and says why. On Linux, a
  black window or a "renderer could not start" message is almost always a missing 32-bit graphics driver (i386
  build), and `./gta_sa --diagnose` prints a report. The [README](../README.md#building) ("Windows: troubleshooting")
  and [docs/linux-port.md](linux-port.md#troubleshooting) have the details.

### 4. Crashes and bugs

- **When the game crashes**, it writes `crash-<date>-<time>.txt` in the user folder (on Windows also a
  `crash-<date>-<time>.dmp`), and the next start says where. If the Linux or Windows build hangs, it writes a
  `hang-*.txt` report there instead ([docs/linux-port.md](linux-port.md#if-the-game-hangs); on Windows after 30
  seconds). A Windows game that ends without a report gets one from the next start. Open a
  [Crash report](https://github.com/Almamu/sa_modern/issues/new?template=crash_report.md) issue, attach the file(s)
  and say what you were doing. The reports have nothing personal in them. On Windows, keep `gta_sa.pdb` next
  to `gta_sa.exe` so that the report names the game's functions.
- **Any other bug**: [open an issue](https://github.com/Almamu/sa_modern/issues/new/choose) with what happened,
  what you expected, your platform and renderer, and a save or a screenshot if it helps. Check first whether it's
  one of PC's own bugs the [wiki's Known issues](https://github.com/Almamu/sa_modern/wiki/Known-issues) lists.

### Your own font in the menus

Make a folder `fonts/` in the game's folder and put a TrueType or OpenType font in it (`.ttf` or `.otf`). The main and
pause menus, their settings, statistics, briefs and map, and the save and load screens are drawn with it from
the next start. The HUD, subtitles, area and vehicle names, help boxes and the scripts' shop menus keep the game's
fonts. Without a font, or with a file that can't be read, the menus keep theirs too (the start's output says why).

- With several fonts, `menu.ttf` or `menu.otf` is taken, else the first by name.
- The game's texts are not Unicode. The five languages it came with work as they are. A **translation** that put its
  letters in place of others in `fonts.txd` (the Russian ones do) also needs `fonts/codepage.txt`, or its letters come
  out wrong. It has either the line `cp1251`, for a text in Windows-1251, or a line for each letter, the text's code
  and the Unicode letter in hexadecimal (`80 0411`; `#` starts a comment).
- Use a font from a source you trust: its tables' places are checked, not everything in them.

### Models and textures in BPC archives

The game reads `.bpc` archives (ZIP files) from two folders in its own folder. Both are optional.

- `mesh/*.bpc`: models, `.mod`. One with the name of a model in the game's `.ide` files is used in place of the one in
  `gta3.img`. A model no `.ide` file names isn't used, unless a script asks for it as a special character. The archives'
  animations (`.ani`) aren't read yet.
- `mesh/*.bpc`: collisions, `.cls`, many models' in one file, by the models' names. They're read as the converter
  `cls2col.py` converts them: a `CLST` is a `COL3` from its counts on (a 120-byte header, the centre and radius
  before the box), a `CLSF` is a `COLL` from byte 72 (the box, the centre and the radius first). They're used for
  the models that come from `mesh/` or `common.bpc`, in place of the game's own; the first one of a name that has
  something in it counts.
  All are read at the start and stay in memory. A record with nothing in it, or one whose shapes can't be read, is left
  out, and the model keeps the collision it has (the game's own, or the one made from its mesh). `procobj.cls` and
  `levelxre*.cls` are left out. A vehicle with none, there or in its own file, gets a simple one: a box with spheres of
  its size.
- `textures/*.bpc` and `*.astc.bpc`: textures, `.btx` (ASTC, or plain pixels). A model from `mesh/` looks for its
  textures there first, then in its TXD; the game's own models use them only for a texture their TXD hasn't. With a
  `.bpc.tmb` file beside the archive, its small previews are shown until the texture is ready.
- The radar and the pause menu's map: `radar00.btx` and so on. Up to 63 of them replace the game's `radar00.txd` to
  `radar143.txd`, each on its own. From 64 on they're another map's picture: the game finds how many tiles a line has
  and which way they're counted by comparing the tiles' edges, and draws only them. A tile is taken as 500 m wide; if
  the streets on the radar don't lie under the player, set the whole picture's width in metres with `RadarMapSize` in
  sa.ini's `[Game]`. The start's output has the count, the order found and the width.
- A name's case and the folders inside an archive don't matter. When several archives have a name, `BugFix` comes
  first, then the hotfix, revert and event archives, then the others by name, then the `br_*` base ones.
- The start's output has lines that begin with `bpc:`: how many files were found, how many of the game's models they
  replace, how many collisions were read (and are empty, damaged or of no model), and any archive or file that is
  damaged.

### Flying (F10)

F10 turns flying on for the player, and off again. He goes through walls, the ground, water and cars, and so does the
camera. Bullets and cars pass through him.

| What | The key, as the controls have it | By default |
|---|---|---|
| fly, where the camera looks | the movement keys | W, A, S, D |
| up, down | jump, crouch | left Shift, C |
| faster (100 m/s, not 20), slower (5 m/s) | sprint, walk | Space, left Alt |

- In a vehicle, F10 takes him out of it first. He can't start in a cutscene, while a mission has taken the
  controls away, or from a vehicle a mission keeps him in.
- He can't fight, get into a vehicle or use an entrance while flying. Fly out of a building only through its door: turn
  flying off and walk.
- Turned off in the air, he falls, and that fall doesn't hurt him. Turned off under the map, he's put on the ground
  above.

### The map's marker teleports

On the pause menu's map, placing the marker (the right mouse button or T, at the crosshair) closes the menu and takes the
player there, with the vehicle he's in, on the highest ground at that place or on the water. The marker goes when he
arrives.

- Where there's nothing to stand on he stays where he was, and the marker stays on the map.
- In a cutscene, a train or an entrance, or when he's dead or arrested, it's the game's own marker only: the key puts it
  on the map and takes it off.
- The whole map is shown from the start, with no squares over the places he hasn't been to, and there's no legend.

### Changing the skin, spawning cars

| Keys | What |
|---|---|
| `-`, `+` (the `=` key; the number pad's too) | the player's skin: the ped model before, after |
| Shift+7, Shift+8 | a car in front of the player: the vehicle model before, after |

- The models are those of the game's `.ide` files and `common.bpc`'s, by id. The id is shown on the screen, the
  `.ide`'s one. A model that has no file or not a ped's bones is passed over.
- The first skin is CJ, in his own clothes. The player keeps his weapons, money and way of moving. A save made with
  another skin loads as CJ.
- The next car takes the last one's place, unless the player has been in it or somebody drives it. Trains are left out.
- Not in a vehicle, in a cutscene or while a mission has taken the controls away. Cars are spawned outside only.
- Left Shift is also the jump key: use the right one, and he stays where he is.

### Cars, peds and a map from common.bpc

With a `common.bpc` in its folder (one ZIP file, XORed with a fixed key, or plain) the game also reads these text files
from it, and nothing else yet:

- `data/handling.cfg`: over the game's. A name the game has gets the archive's numbers, a new one is added. Cranes' lines
  (`&`) are left out.
- `data/vehicles.ide`, `data/peds.ide` and the `IDE` and `IPL` files under `data/maps/`, those that the archive's
  `data/config.dat` lists, in its order. They're read after the game's: a car or a ped with the id of one of the game's
  replaces it. Any other model replaces the game's only if both the id and the name are the same. If only the id is,
  both stay: the archive's map shows the archive's model, and the game's map, scripts and pickups keep the game's.
- A line of `data/config.dat` with a `#` before it is ignored: its file isn't read. Its `CDIMAGE` lines count too, for
  the archives of `mesh/`: the first one listed that has a model or a collision gives it, one with a `#` isn't opened,
  and one the list doesn't name comes after the others.
- From an IPL file only `inst` (with a scale, if the line has one) and `occl`.
- `data/lods.info`: a model's LODs, `<model id>,<LOD's id>` with more LODs after it, if there are any. Each building of
  that model gets them at its own place, seen further off than it is. A LOD whose draw distance isn't greater than the
  one's before it isn't used, nor is one that no `IDE` file has. A line with a `#` before it is ignored here too.
- Its peds have no voices: one with the id of a ped of the game's keeps that one's, another is silent.

Its models, textures and collisions come from `mesh/` and `textures/`, above. A model that no `.cls` file has a
collision for can be walked through, and the start's output names the first of those.

**The game's own map** can be switched off: Display > Other > GTA SA Map, or `SAMap=0` in sa.ini's `[Game]`. It counts
from the next start. With both maps on they stand in the same place. With the game's off, its roads' traffic and
passers-by, trains, entrances, garages, stunt jumps and parked cars stop too; its zone names, radar picture, water and
missions stay.

## Build it yourself

To get changes that are newer than the latest release. The README's [Building](../README.md#building) section has
the details. Here are the commands CI uses.

### 1. Get the source

```sh
git clone https://github.com/Almamu/sa_modern      # Windows: git clone -c core.longpaths=true https://github.com/Almamu/sa_modern
cd sa_modern
git submodule update --init thirdparty/gtasamf      # the built-in modding framework: every build needs it
```

The other submodules (`scm/sources`, `scm/compiler`, `datafiles/sources`) are only for the game files
([step 3](#3-the-game-files)). Nothing else is downloaded by hand. There's no `deps/` folder or toolchain zip, and no
old SDK: RenderWare's headers, zlib, libpng, libjpeg, libogg, libvorbis, GLAD (the OpenGL loader, #5726) and the
Vulkan headers are all in `thirdparty/` or `src/`.

### 2. The game

**Linux, in the nix shell** (it fetches the compiler and libraries; nothing to install but nix):

```sh
# i386 (32-bit)
env -u PKG_CONFIG_PATH nix-shell nix/linux-port-shell.nix --run \
  'cmake -S port/linux -B build/linux -DCMAKE_BUILD_TYPE=RelWithDebInfo && cmake --build build/linux -j"$(nproc)"'
# x86-64
env -u PKG_CONFIG_PATH nix-shell nix/linux-port-shell.nix --arg x64 true --run \
  'cmake -S port/linux -B build/linux64 -DCMAKE_BUILD_TYPE=RelWithDebInfo -DGTASA_PORT_ARCH=x86_64 && cmake --build build/linux64 -j"$(nproc)"'
```

**Linux, with Debian or Ubuntu packages** (Fedora's and Arch's are in
[docs/linux-port.md](linux-port.md#dependencies)). For x86-64:

```sh
sudo apt install g++ clang cmake pkg-config libsdl2-dev libgles2 libegl1 libgl1-mesa-dri libopenal-dev \
  libvorbis-dev libogg-dev libavcodec-dev libavformat-dev libswscale-dev libvulkan-dev mesa-vulkan-drivers
export CC=clang CXX=clang++
cmake -S port/linux -B build/linux64 -DCMAKE_BUILD_TYPE=RelWithDebInfo -DGTASA_PORT_ARCH=x86_64 \
  -DGTASA_PORT_WINDOW=sdl2 -DGTASA_PORT_RENDERER=gles2 -DGTASA_PORT_VULKAN=on \
  -DGTASA_PORT_AUDIO=openal -DGTASA_PORT_USERTRACKS=ffmpeg -DGTASA_PORT_MOVIES=ffmpeg
cmake --build build/linux64 -j"$(nproc)"
```

For i386: `sudo dpkg --add-architecture i386 && sudo apt update`, `gcc-multilib g++-multilib` in place of `g++`,
`:i386` after every library package, `export PKG_CONFIG_LIBDIR=/usr/lib/i386-linux-gnu/pkgconfig:/usr/share/pkgconfig`,
and leave out `-DGTASA_PORT_ARCH` (i386 is the default).

- The `-DGTASA_PORT_*` options are the ones CI and the releases pass. Leave them out and each is `auto`: the
  configure step says which window, renderer, audio, user tracks and movies it found, and falls back to a null one
  without it. Passing them makes a missing library an error instead.
- CMake 3.16 or later and Python 3 are needed too (the configure step runs `tools/thirdparty.py`). clang is the
  compiler (gcc isn't supported). The GL ES and EGL packages are the drivers the game loads at run time.
  The build itself doesn't link GL (GLAD loads it, #5745).
- The Vulkan renderer's shaders are a committed SPIR-V table (`port/windows/renderer/vk_spirv_table.cpp`), so no
  Vulkan SDK, glslc or shaderc is needed to build. Run `tools/vkspirv.py` only after changing the shader builders
  (`nix-shell nix/ci-shell.nix --run 'python3 tools/vkspirv.py'`, [ide/README.md](../ide/README.md)).
- 64-bit or 32-bit: x86-64 needs no 32-bit libraries or drivers, which distributions are dropping. i386 is the
  port's original target.
- Run it: `build/linux64/gta_sa --data "/path/to/GTA San Andreas"` (or `build/linux/gta_sa` for i386).

**macOS** (Xcode's command line tools and Homebrew), from [docs/macos-port.md](macos-port.md#building):

```sh
brew install cmake pkgconf sdl2 openal-soft ffmpeg libvorbis libogg shaderc spirv-cross
cmake -S port/linux -B build/macos -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_OSX_ARCHITECTURES=arm64   # or x86_64
cmake --build build/macos -j"$(sysctl -n hw.ncpu)"
build/macos/gtasa-pc.app/Contents/MacOS/gtasa-pc --data "/path/to/GTA San Andreas"
```

Homebrew's libraries are the build machine's architecture only, so build on an Apple Silicon Mac for arm64 and on an
Intel Mac for x86_64. The universal `.app` is the two joined (`port/macos/tools/make-universal.py`).

**Windows** (Visual Studio 2019 or later with "Desktop development with C++" and a Windows 10/11 SDK), as CI and the
releases build it:

```bat
python tools\windows.py --arch x64
```

Use `--arch x86` for the 32-bit exe. The output is `build\windows-<arch>\`: `gta_sa.exe`, `gta_sa.pdb`,
`gta_sa.symbols.txt` and the DLLs. It finds Visual Studio by itself and downloads the prebuilt libraries (D3DX9,
OpenAL Soft, FFmpeg, SDL2) into `build\windows-libs\`, checking each one's sha256. You can also open
`ide\vs2025\gtasa.sln` in Visual Studio, pick Normal and Win32 or x64, and build. The output then goes to
`build\ide\vs2025\<platform>\`. [ide/README.md](../ide/README.md) has the details. Copy the exe and the DLLs into
your game's folder.

### 3. The game files

The scripts, data files, texts and pad glyphs are built from their sources too (on Linux or macOS: a C++17 compiler,
bash, git and Python 3). Set `GAME` to your game's folder (backed up first), then:

```sh
git submodule update --init scm/sources scm/compiler datafiles/sources
python3 tools/build-scm.py                         # build/scm/main.scm and build/scm/script.img
python3 tools/data-files.py --stage "$GAME"        # the data files, stream.ini, audio/CONFIG and text/*.gxt
cp build/scm/main.scm build/scm/script.img "$GAME/data/script/"
cp -r assets/. "$GAME/"                            # models/padbtns.txd
```

`data-files.py --stage` copies the fixed data files to their paths and compiles the five `.gxt` texts with
`tools/gxt.py`. For the texts alone, run `python3 tools/gxt.py build datafiles/sources/text <dir>`. The
[README's scripts and data files sections](../README.md#the-scripts-mainscm-and-scriptimg) explain the sources and
how to check them against 1.0.

## Things to keep in mind

- **Back up the game folder** before you copy anything into it. Keep your own `gta_sa.exe`, scripts and data files
  so you can go back.
- **Don't mix files from different releases or builds.** The exe and its DLLs (and `gta_sa.pdb`, for crash reports)
  belong together. Take the scripts, data files and texts from the same release or commit. A save remembers where
  each running script is in `main.scm`, so a script fix that moves code can make older saves misbehave.
- **Your settings aren't overwritten.** `sa.ini` is created once, from your old `gta_sa.set` and the earlier
  builds' settings, which stay where they are. Deleting `sa.ini` imports them again at the next start.
- **The data folder on Linux and macOS** is `--data <folder>`, else `$GTASA_DATA`, else the folder the game was
  started in, else the one remembered from the last start. The Windows exe always uses the folder it's in.
- **32-bit builds and memory**: the x86 Windows exe and the i386 Linux build cap `StreamingMemoryMB` at 512 (the
  64-bit builds go to 1024). `tools/windows.py` links the x86 exe large-address-aware, so it gets 4 GB on 64-bit
  Windows. If a 32-bit build runs out of memory with large draw distances and streaming budgets, lower
  `StreamingMemoryMB` or `DrawDistance`, or use a 64-bit build.
- **Test runs** (scripted or headless) must not touch your own files: point `GTASA_USER_DIR` (or `HOME` and the
  `XDG_*` folders) at a scratch folder ([CONTRIBUTING.md](../CONTRIBUTING.md#rules)).
