# Heat Haze removed by request

The shimmering hot-air distortion (over asphalt in sunny weather, around
the player) is gone.

- `src/Game/Renderer/PostEffects.cpp`: `Render` no longer calls
  `HeatHazeFX` for any of its triggers (the script switch, the weather's
  `HeatHaze`, an FX marker's `m_foundHeatHazeInfo`, or being underwater).
- `src/Game/Effects/fxEmitter.cpp`: a heat haze emitter draws nothing in
  the heat haze pass (`RenderHeatHaze` is no longer called; the emitters
  are dedicated to the effect, so no particle pass changes).

The implementations stay compiled but uncalled. Verified with
`zig c++ -target x86_64-windows-gnu`: both files exit 0.
