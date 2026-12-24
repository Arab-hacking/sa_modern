# 2026-12-25: widescreen fixes after ThirteenAG's WidescreenFixesPack

Asked for: the fixes of https://github.com/ThirteenAG/WidescreenFixesPack in the game's own code.

**What was there already** (#5554 and after): the world's height kept and its width with the screen, square sprites, the
sky's width, the menus, loading screens and mouse in a 4:3 box, the movies' shape, HUD Aspect and HUD Scale, smooth
gradients. GTASA.FusionFix was compared part by part; what follows is what it does and the game didn't.

**Done**
- **Cutscenes.** Hor+ kept 4:3's height under PC's tall borders and showed what's beside the shot too. Now the view is
  the window PC's borders leave on a 4:3 screen (0.717 of the height, 1.86 to 1), fitted to the screen: at 16:9 thin
  borders at the top and bottom, at 21:9 and wider at the sides. `CDraw::GetCutsceneFrame` has the borders and the
  view, `CDraw::GetViewScale` is applied where the field of view is: the camera, the culling planes, the sprites and
  occluders, the near plane's collision test, the sky. A 4:3 or 5:4 screen is as before.
- **`CutsceneBorders`**: none, top and bottom, sides, both. The help box is as far down as the top one is high.
- **The pause map fills the screen** (`FullscreenMap`): `CMenuManager::GetMapWindow` is the map's window in the menus'
  640 x 448, past 0 and 640 on a wide screen. The cursor, dragging, the tiles' streaming and the edges take it. A map
  zoomed out to less than the window stays in its middle. The strip below keeps Back and the keys' help.
- **`FovScale`**: the view's width in play, 50 to 200 percent, 150 degrees across at most. The third-person and
  two-player aims take it, so shots still go where the crosshair is.
- **HUD Aspect is Widescreen by default**, as FusionFix has it. A sa.ini that has `HudAspect=0` keeps it.

**Tested**
Linux x86_64, the game's code in a harness with RenderWare on the null device, at 1024x768, 1280x1024, 1280x720,
1920x1080, 1680x1050, 2560x1080, 3440x1440 and 3840x1080: the camera's view and the borders drawn against FusionFix's
own formulas; the sprites' size and the aim against the projection; the map moved to its corner with the arrows, zoomed
out, and the cursor following the mouse. 321 checks with the defaults, and again with each `CutsceneBorders`, `FovScale`
50, 130 and 200, and `FullscreenMap=0`: 0 failed. The full build; `ctest`: 7 of 8, `crash_report` fails in this sandbox,
as before.

Not run: the picture on a screen, a real cutscene, Windows and MSVC.

**Left out**
- Sliding borders, a HUD scaled to 0.8 by default (HUD Scale does it), menus on a 16:9 area, the sharper radar disc.
- The minigames' panels (pool, wheel of fortune) at the screen's edges: they stay in the 4:3 box.
- What isn't widescreen: frame limiter fixes, pads, SMAA, the console's gamma, the transparent menu.

**Next**
The reporter's word on cutscenes, the map and the HUD on his screen.
