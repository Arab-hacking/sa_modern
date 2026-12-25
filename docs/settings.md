# The settings: `sa.ini`

Every setting the game keeps is in one text file, `sa.ini`, in the user folder (#5664, the maintainer's decision of
2026-12-13). The same file and keys on every platform:

| platform | the user folder |
|---|---|
| Windows | `Documents\GTA San Andreas User Files` (or where README's "Windows: the user files" says) |
| Linux | `$GTASA_USER_DIR`, else `$XDG_DATA_HOME/gtasa-pc`, else `~/.local/share/gtasa-pc` |
| macOS | `$GTASA_USER_DIR`, else `~/Library/Application Support/gtasa-pc` |

The saves stay where they were, in the same folder.

## What it replaced

PC kept the menu's settings and the controls in `gta_sa.set`, a binary file (`CMenuManager::SaveSettings` and
`LoadSettings`, `CControllerConfigManager::SaveSettings` and `LoadSettings`), and the builds added their own settings in
the registry (`HKCU\Software\Rockstar North Ltd\GTA:San Andreas`, osw.cpp's `ReadRegistryValue` and
`WriteRegistryString`) or, on Linux and macOS, in `settings.ini` (`[GTA:San Andreas]`).

**The import.** A start that finds no `sa.ini` makes one from those: `gta_sa.set` (if it's there, read with PC's own
checks: a damaged one gives the defaults, as PC's did) and every value of the registry key or of `settings.ini`. After
that only `sa.ini` is read and written: `gta_sa.set`, `settings.ini` and the registry values are left as they were, and
the game no longer writes them. Deleting `sa.ini` imports them again at the next start; deleting all of them starts
from the defaults. The file is written once the game first saves a setting (every start does, early), so `gta_sa
--diagnose` alone doesn't make it.

**What isn't kept any more**: `gta_sa.set`'s version and three check bytes (a text file has no need of them), and the
number of the RenderWare subsystem it was saved on, which PC read and never used. The resolution was a number in the
display's mode list; `sa.ini` keeps its size, which every display and renderer understands (a `gta_sa.set` imported
alone keeps its number as `[Port] ImportedVideoMode` until the first start finds its size).

## Editing it

- Edit it while the game isn't running: the game reads it once, at the start, and writes it whole when a setting
  changes (to `sa.ini.new`, then renamed over `sa.ini`, so a crash or a full disk while writing leaves the old file).
- `key=value`, one a line, under `[Section]` headers; `;` or `#` starts a comment line. Sections and keys are found
  whatever their case. Booleans are `0` or `1`.
- A value the game can't read (not a number, outside the range below, an unknown key name in a binding) is replaced by
  its default, and the game says so on its output (stderr; on Windows, in `sa_modern.log` in the user folder - the
  folder with the saves and the crash reports; `GTASA_PORT_LOG` names another file), for example
  `sa.ini: [Audio] SfxVolume=999 isn't a number from 0 to 64; the default is used`.
- Comments, blank lines, lines that aren't settings and keys the game doesn't know are kept where they are when the
  game writes the file again. A key the game adds goes in its section, in this page's order, with a comment line above
  it.
- A file that isn't text at all (it has a NUL byte) is renamed `sa.ini.bad`, and the game starts from the defaults.

## The keys

### `[Display]`

The menu's places (#5683): Options > Display Setup (the PlayStation 2 style's Display tab) leads to five pages,
**Screen** (Resolution, Monitor, Vertical Sync, Frame Limiter, Frame Pacing, Start-up Window), **Graphics**, **Interface** (Brightness, Subtitles, Menu Style, Language), **HUD** (HUD Mode, Radar Mode,
HUD Aspect, HUD Scale) and **Other** (Discord Presence, Skip Intro, Store Gallery Photos), each with its own
Restore Defaults. Interface's Subtitles leads to the **Subtitles** page (Subtitles, Size, Colour, Background, Opacity).

| key | meaning | values | default | was |
|---|---|---|---|---|
| `Renderer` | the renderer, the device selection's choice | `d3d9`, `opengl`, `vulkan` (Windows); `gles2`, `vulkan` (Linux); `metal` (macOS) | the first the build has | registry/settings.ini `Renderer` |
| `Display` | Screen's Monitor (#5683): the display (adapter) the game opens on, from the next start | `0` the first, `1` the second... | `0` | registry `Adapter` (Windows), settings.ini `Display` |
| `Resolution` | Screen's Resolution: the screen's mode | `<width>x<height>x<depth>`, one the display has, e.g. `1920x1080x32` | the desktop's size | gta_sa.set's mode number; settings.ini `VideoMode` |
| `SkipDeviceWindow` | Screen's Start-up Window (Show or Skip), and the device selection window's "Don't ask again" box (Windows and Linux; macOS has no window): the start takes the saved `Display`, `Resolution` and `Renderer` without the window. It comes back, with the box still checked, after a crash (the renderer didn't finish starting, or a new crash report), when what was saved isn't there (the display, the mode, the renderer, or the renderer didn't start), and when Shift or a pad's Back (Select) is held as the game starts (Shift: Windows, and Linux on X11/XWayland; on SDL's Wayland driver only the pad) | `0` show the window, `1` skip it | `0` | new |
| `FrameLimit` | Screen's Frame Limiter | `25`, `30`, `60`, `90`, `120`, `140`, `300`, `0` (none) | `30` | gta_sa.set's on/off (on is 30) and the registry's `FrameLimit` |
| `VerticalSync` | Screen's Vertical Sync | `1` waits for the refresh (no tearing), `0` doesn't | `1` | registry/settings.ini `AllowTearing` (its opposite: `1` was off) |
| `FramePacing` | Screen's Frame Pacing (#5683): a frame starts once the last one is shown (Vulkan's present wait) | `0`, `1` | `0` | `FramePacing` |
| `Brightness` | Interface's Brightness | `0` to `384` | `256` | gta_sa.set |
| `DrawDistance` | Graphics' Draw Distance: each model's own draw range is times this (#5729: PC's slider stopped at 1.8; past it the slider goes on in steps of 0.2, and the near sector scan reaches 300 m × the value / 1.8) | `0.925` to `4.0` | `1.2` | gta_sa.set |
| `DrawDistanceToFog` | (no row) #5729: the map (trees, rocks, props, buildings, LODs, and detailed models in place of their LODs) is drawn out towards the far clip, where the time cycle's fog is whole, each thing as far as it's still 4 pixels on screen through the fog (16 for a detailed model in place of its LOD), so it appears hidden in the fog instead of popping in; how far out that reach is follows `DrawDistance` (1.8 is the whole far clip, less is proportionally less, so the slider still shortens the view); the map's streamed IPLs load as much further out; the fog and the far clip stay PC's | `1` on, `0` PC's: each model's own range × `DrawDistance` | `1` | new |
| `FixAlphaEdges` | (no row) #5749: the soft, partly see-through edges of textures with alpha (plants, bushes, grilles, glass) are drawn after the rest of the scene (the vehicles and the sorted see-through things included), so they blend with what's really behind them instead of hiding it: the blue outline round the cactus in Cut Throat Business's last cutscene, and a car behind the bushes outside Denise's house. Everything in interiors; on the main map what's within 40 m of the camera. With multisampling (Antialiasing 2 and up) on Vulkan, OpenGL and Metal those edges use alpha to coverage, so overlapping leaves show each other in any order; Direct3D 9 and no multisampling draw them blended in two steps. Fading things, and the whole frame while a mirror or reflective floor is in view, are drawn as PC drew them | `1` on, `0` PC's | `1` | new |
| `VisualFXQuality` | Graphics' Visual FX Quality | `0` low, `1` medium, `2` high, `3` very high | `2` | gta_sa.set |
| `Antialiasing` | Graphics' Anti Aliasing's multisampling: the row's entries Off, FXAA, MSAA 2X, 4X, 8X and 4X + FXAA set it and `FXAA` (#5683); a level with no entry shows as the one below it | `1` none, `2` to `4` (PC's), `8`, `16` (as far as the card has them) | `1` | gta_sa.set |
| `FXAA` | Graphics' Anti Aliasing's FXAA (its FXAA entries) | `0`, `1` | `0` | `FXAA` |
| `SmoothGradients` | Graphics' Smooth Gradients | `1` on, `0` PC's 8-bit frame | `1` | `SmoothGradients` |
| `MenuStyle` | Interface's Menu Style (#5680) | `1` the PlayStation 2's menu (tabs), `0` PC's menu | `1` | registry/settings.ini `MenuStyle` |
| `MipMapping` | Graphics' Mip Mapping | `0`, `1` | `1` | gta_sa.set |
| `Subtitles` | Subtitles' Subtitles (the cutscenes' subtitles) | `0`, `1` | `0` | gta_sa.set |
| `HUD` | HUD's HUD Mode | `0`, `1` | `1` | gta_sa.set |
| `RadarMode` | HUD's Radar Mode | `0` map and blips, `1` blips only, `2` off | `0` | gta_sa.set |
| `Widescreen` | PC's Widescreen row: kept, not used (the game is always widescreen, #5554) | `0`, `1` | `0` | gta_sa.set |
| `HudAspect` | HUD's HUD Aspect: where the HUD is on a screen wider than 4:3 (at 4:3 both are the same). The menus, the loading screens, the crosshairs and the scripts' 2D (minigames' screens among them) stay in the 4:3 box either way | `0` 4:3: in a 4:3 box in the middle (#5554); `1` Widescreen: each element at the screen's own edge (the radar at the left, the money and weapon at the right), at its 4:3 shape | `1` (since 2026-12-25; a `0` already there stays) | new |
| `HudScale` | HUD's HUD Scale: the HUD's and the in-game text's size (the help box, the mission text and subtitles, the timers), each element scaled around the corner or edge it's placed from; not the menus (start-up and pause, both styles), the crosshairs, the scripts' 2D or the loading screens | `50` to `150` (percent; the row steps by 10) | `100` | new |
| `CutsceneBorders` | The cutscenes' black borders on a screen wider than 4:3. The view is the one the cutscenes are made for either way; without the borders a little more is seen around it | `0` none, `1` at the top and bottom only, `2` at the sides only, `3` both, where the screen's shape needs them (16:9: top and bottom; 21:9 and wider: the sides) | `3` | new |
| `FullscreenMap` | Whether the pause menu's map fills the screen, down to the strip with Back and the keys | `1`, or `0` PC's map in a frame | `1` | new |
| `FovScale` | How wide the view is in play, in percent (of the half angle's tangent; 150 degrees across at most), scopes too; not in cutscenes. `120` sees a fifth more to each side | `50` to `200` | `100` | new |
| `SubtitleSize` | Subtitles' Size: the subtitles' size, apart from HUD Scale, from the bottom's middle; the text wraps to the screen and keeps clear of the radar. The subtitles are the brief messages: the speech in cutscenes and in play and the mission text alike (one channel in PC's code) | `50` to `200` (percent; the row steps by 10) | `100` | new |
| `SubtitleColour` | Subtitles' Colour: the subtitles' text (highlighted words keep their colours; the black shadow stays) | `0` white (PC's), `1` yellow, `2` cyan, `3` green, `4` orange, `5` pink | `0` | new |
| `SubtitleBackground` | Subtitles' Background: a box behind the subtitles | `0` none (PC's), `1` black, `2` grey, `3` dark blue | `0` | new |
| `SubtitleOpacity` | Subtitles' Opacity: the background box's | `25`, `50`, `75`, `100` (percent) | `75` | new |

### `[Audio]`

| key | meaning | values | default | was |
|---|---|---|---|---|
| `SfxVolume` | SFX volume | `0` to `64` | `64` | gta_sa.set |
| `RadioVolume` | Radio volume | `0` to `64` | `64` | gta_sa.set |
| `RadioStation` | the station the radio is tuned to | `0` police, `1` Playback FM, `2` K-Rose, `3` K-DST, `4` Bounce FM, `5` SF-UR, `6` Radio Los Santos, `7` Radio X, `8` CSR 103.9, `9` K-Jah West, `10` Master Sounds 98.3, `11` WCTR, `12` User Track Player, `13` off | random (PC's) | gta_sa.set |
| `RadioAutoTune` | Radio Auto-Tune | `0`, `1` | `1` | gta_sa.set |
| `RadioEQ` | Radio EQ | `0`, `1` | `1` | gta_sa.set |
| `UserTrackAutoScan` | User Track Options' Automatic Media Scan | `0`, `1` | `0` | gta_sa.set |
| `UserTrackPlayMode` | User Track Options' Play Mode | `0` radio, `1` random, `2` sequential | `0` | gta_sa.set |
| `LastUserTrack` | the user track played last (the game's own) | a number | `0` | gta_sa.set |

### `[Controls]`

| key | meaning | values | default | was |
|---|---|---|---|---|
| `ControlMethod` | Controller Setup's Configuration | `0` mouse and keyboard, `1` joypad | `0` | gta_sa.set |
| `MouseSensitivity` | Mouse Settings' Mouse Sensitivity | above `0`, up to `0.005` | `0.000625` | gta_sa.set |
| `InvertMouse` | Mouse Settings' Invert Mouse Vertically, as the menu shows it | `0`, `1` | `1` | gta_sa.set (its opposite) |
| `SteerWithMouse` | Steer With Mouse | `0`, `1` | `0` | gta_sa.set |
| `FlyWithMouse` | Fly With Mouse | `0`, `1` | `1` | gta_sa.set |
| `MouseSmoothing` | milliseconds the mouse's movement is spread over (no menu row) | `0` (none) to `50` | `0` | `MouseSmoothing` |
| `InvertPadLeftX`, `InvertPadLeftY`, `InvertPadRightX`, `InvertPadRightY`, `InvertPadLeftAxis`, `InvertPadRightAxis` | Joypad Settings' inversions | `0`, `1` | `0` | gta_sa.set |
| `Vibration` | Controller Setup's Vibration | `0`, `1` | `1` | `Vibration` |

### `[Bindings]`

One line an action, named as the game names it (`e_ControllerAction`: `PED_FIREWEAPON`, `GO_FORWARD`,
`VEHICLE_ENTER_EXIT`...; every one of the 59 is written, the debug ones included). Its controls are listed in the
order the menu shows them, separated by commas, each one as:

- `Key:<key>` and `Key2:<key>`: the two keyboard keys an action can have (PC's `KEYBOARD` and `OPTIONAL_EXTRA_KEY`); a
  key alone, without `Key:`, is the first free one of the two;
- `Mouse:<button>`: `Left`, `Middle`, `Right`, `WheelUp`, `WheelDown`, `X1`, `X2`;
- `Pad:<button>`: a game controller's button, as an Xbox pad names them: `B`, `A`, `X`, `Y`, `LT`, `RT`, `LB`, `RB`,
  `Back`, `LS`, `RS`, `Start`, `DpadUp`, `DpadRight`, `DpadDown`, `DpadLeft` (SDL's pads give the game's `JOY1` to
  `JOY16` in that order); or `1` to `16` for another joypad's button numbers.

Keys: `A` to `Z`, `0` to `9`, the other characters as they are (`Space` and `Comma` by name), `Esc`, `F1` to `F12`,
`Ins`, `Del`, `Home`, `End`, `PgUp`, `PgDn`, `Up`, `Down`, `Left`, `Right`, `Num0` to `Num9`, `Num/`, `Num*`, `Num-`,
`Num+`, `Num.`, `NumEnter`, `NumLock`, `ScrollLock`, `Pause`, `Backspace`, `Tab`, `CapsLock`, `Enter`, `LShift`,
`RShift`, `Shift`, `LCtrl`, `RCtrl`, `LAlt`, `RAlt`, `LWin`, `RWin`, `Menu`; `#<code>` for any other code the game
keeps (a lower-case letter, a Latin-1 character such as `#233`). Nothing after the `=` unbinds the action. A line that
can't be read (an unknown name, a device given twice) keeps the action's default controls, and a missing line too.

```ini
[Bindings]
PED_FIREWEAPON=Key:Num0, Key2:LCtrl, Mouse:Left, Pad:RB
VEHICLE_ENTER_EXIT=Key2:F, Key:Enter, Pad:Y
PED_JUMPING=Space
```

### `[Game]`

| key | meaning | values | default | was |
|---|---|---|---|---|
| `Language` | Interface's Language: the game's language | `English`, `French`, `German`, `Italian`, `Spanish` (or `0` to `4`) | the system's, if its text is there | gta_sa.set |
| `SkipIntro` | Other's Skip Intro (#5683): skips the logos, the intro movie and the title at the start | `0`, `1` | `1` (since #5683; a `0` already there stays) | `SkipIntro` |
| `SAMap` | Other's GTA SA Map: whether the game's own map is loaded, from the next start on. `0` leaves out its buildings, occluders, cull zones, time cycle boxes and audio zones, its binary IPLs and its roads (so no traffic or passers-by), and stops its entrances, garages, stunt jumps, parked cars and trains; `common.bpc`'s map ([quickstart.md](quickstart.md#cars-peds-and-a-map-from-commonbpc)) stays | `0`, `1` | `1` | new |
| `RadarMapSize` | How many metres wide the map picture made of the archives' radar tiles is ([quickstart.md](quickstart.md#models-and-textures-in-bpc-archives)): set it if the streets on the radar don't lie under the player | `1000` to `40000`; `0`: 500 m a tile, 6000 m at least | `0` | new |
| `SavePhotosToGallery` | Other's Store Gallery Photos | `0`, `1` | `1` | gta_sa.set |
| `DiscordPresence` | Other's Discord Presence | `0`, `1` | `1` | `DiscordPresence` |
| `StreamingMemoryMB` | no menu row (#5708): the megabytes of the world's models (IMG data, as the game counts it) kept loaded before the least used go. PC's 50 MB filled within about 20 s of moving, and models still in view were let go and read again. stream.ini's `memory` line, which PC overwrote, counts where it asks for more (its `vehicles` line no longer does: `StreamingVehicleModels`) | `50` (PC's) to `1024` (`512` on the 32-bit builds: the x86 Windows exe and the i386 port) | `512` | new |
| `StreamingVehicleModels` | no menu row (#5778): how many vehicle models stay loaded before the least used one goes (`desiredNumVehiclesLoaded`). The game wants 39 to 70 at once (the zone's car groups, the gangs', the car generators in range and what's in the world); at PC's 22, a parked car's or boat's model could go while its car generator waited for it, and two such generators in range took each other's model every few frames. A vehicle model asked for in the last second is no longer let go for another at the limit, at any value. stream.ini's `vehicles` line no longer counts (above 23 it turned PC's limit off, and the game hung at 50 loaded vehicle models). 100 models are about 22 MB of the `StreamingMemoryMB` budget; every vehicle model is 45 MB | `22` (PC's) to `2000` (the game has 212 vehicle models; more is for added ones) | `100` | new |
| `ShowMissingAssets` | no menu row (#5711, #5712): what's drawn for a file the streaming gave up on (missing, corrupt, cut short, or too big for its buffer). `1` draws a black and magenta checker for each texture of a TXD it gave up on, and a box with the word MISSING, the size of the model's collision bounds, for a building or object model (peds and vehicles have none: they aren't drawn). A model of `common.bpc`'s has no box either: its IDE files name models that no archive has, and only the output says so. A texture a model names that its TXD doesn't have, which 1.0 has a few of, stays untextured as on PC | `0` (PC's: nothing), `1` | `1` | new |
| `StreamingBufferKB` | no menu row (#5712): the least size, in kilobytes, of the buffer the world's models are read into (half for each of the two reads in flight). It is never smaller than the largest file in the images, which PC's size was (2.59 MB with 1.0's data), so it can only make the buffer bigger | `0` (PC's) to `65536` | `0` | new |
| `StreamingBudgetMs` | no menu row (#5706): the milliseconds a frame may go on loading the world's models (both streaming channels, as many batches as finish, waiting for a read in flight while time is left) before it moves on. PC loaded one channel's batch a frame, so streaming ran at the frame rate and pop-in grew at low frame rates | `0` (PC's one batch a frame) to `50` | `3` | new |
| `SkyStreaming` | no menu row (#5704): whether models on screen are still asked for while flying high (in a vehicle more than 50 m over the ground and 10 m over the buildings). PC asked for none there, so trees and props, which have no LOD, stayed blank until the plane came down; `1` asks for those in the sectors ahead and close by (PC's priority sectors), not the rest of the wide view | `0` (PC's), `1` | `1` | new |
| `StreamingLookAheadMs` | no menu row (#5721): how far ahead in time, at the camera's current speed, models are asked for: the models in view of where the camera will be are streamed in too. PC asked for a model only once its entity was on screen within 300 m and within 50 m of its draw range, so flying or driving fast it came a fraction of a second before it was drawn | `0` (PC's) to `5000` | `2000` | new |
| `StreamingBigBuildingsInView` | no menu row (#5721): whether every big building and LOD on screen is asked for. PC asked only for those ahead (within 0.7 rad of the camera's heading) or within 283 m, so a distant one off to the side stayed blank until the camera turned to it | `0` (PC's), `1` | `1` | new |
| `StreamingKeepCurrentIpls` | no menu row (#5710): whether the map's sections (IPLs: buildings, props, trees) around a fast vehicle are kept loaded as well as those ahead of it. PC kept only those around a point 80 time steps of speed ahead (capped at 40 m going east or north), so above about 120 m/s going west or south the section the player was still in was dropped and loaded again, synchronously with the LOADCOL message, every frame for 7 to 12 frames at each section's edge | `0` (PC's), `1` | `1` | new |
| `StreamingPrefetch` | no menu row (#5705, improvement 9; the Linux and macOS ports only, the Windows exes ignore it): how many of the requested files nearest after each batch on the disk are hinted to the OS (`posix_fadvise` WILLNEED, macOS' `F_RDADVISE`) as the batch starts, so a slow disk reads them while it would otherwise wait for the next frame's batch. It changes nothing on an SSD or with the files in the OS's cache (mmap1's measurements on #5705); on a hard disk it about halves the entities drawn blank | `0` (PC's: nothing is read before it's asked for) to `64` | `8` | new |

### `[Port]`

What the game keeps for itself between starts, not settings:

| key | meaning |
|---|---|
| `RendererNote` | what the last start's renderer said (why it didn't start), shown under the device selection's lists |
| `RendererStarting` | the renderer a start is opening; still there at the next start, it stopped the game (#5601) |
| `CrashReportShown` | the newest crash report the player was told about |
| `ImportedVideoMode` | an imported `gta_sa.set`'s mode number, until the first start finds its size |

A setting a later build adds through the registry names (osw.cpp's `ReadRegistryValue`, the ports' `PortSettingsGet*`)
that this list doesn't name yet goes in `[Port]` under its registry name, and is imported from the registry or
`settings.ini` the same way.

## Where it is in the code

`src/Game/Core/UserSettings.cpp` (the file, the keys, the controls' text, `gta_sa.set`'s reader and the import, with no
game header: `port/linux/tests/user_settings.cpp` tests it, `ctest -R user_settings`); `CMenuManager::SaveSettings`
and `LoadSettings` (Frontend_PC.cpp) for the menu's settings; `WriteBindingsToUserSettings`,
`ReadBindingsFromUserSettings` and `LoadSavedControls` (ControllerConfig.cpp) for the controls; osw.cpp's
`ReadRegistryValue`, `WriteRegistryString`, `WriteRegistryDword` and `LegacySettingsRead` (the registry, read for the
import only) on Windows, and `port/linux/platform/settings.cpp` (`PortSettingsGet*`/`Set*`, `settings.ini` for the
import) on Linux and macOS.
