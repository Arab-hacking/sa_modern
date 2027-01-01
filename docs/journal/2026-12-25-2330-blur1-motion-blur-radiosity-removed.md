# Motion Blur and Radiosity removed by request

The picture blur at speed and the bright-sun glare blur are gone.

- `src/Game/Core/Main.cpp`: `RenderEffects` no longer calls
  `TheCamera.RenderMotionBlur()` (nor sets its alpha for the wide screen
  borders). Note `CCamera::RenderMotionBlur` delegates to
  `CMBlur::MotionBlurRender`, which is already a stub in this build, so
  the camera blur drew nothing; the visible blur at speed was SpeedFX.
- `src/Game/Renderer/PostEffects.cpp`: `Render` no longer calls
  `SpeedFX` (the speed streaks, manual/NOS speed included) and no longer
  calls `Radiosity`, neither in the `m_bRadiosity` block (postfx.dat's
  `pe_bRadiosity`) nor in the darkness filter branch. `DarknessFilter`
  itself stays.
- The implementations (`RenderMotionBlur`, `SpeedFX`, `Radiosity`) stay
  compiled but uncalled; script opcodes that set them parse as before.

Verified with `zig c++ -target x86_64-windows-gnu`: Main.cpp and
PostEffects.cpp exit 0.
