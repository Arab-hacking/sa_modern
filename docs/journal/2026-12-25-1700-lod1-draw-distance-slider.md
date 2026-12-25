# date: 2026-12-25 17:00: Draw Distance did nothing; the fog reach now follows the slider

Asked for: the Draw Distance setting changed nothing - lowered fully, the view stayed as at the most.

Cause: #5729's draw-to-fog. With `DrawDistanceToFog=1` (the default, sa.ini `[Display]`) `SetupDrawDistances` set
`ms_fFogDrawDist` to the whole far clip, and `GetMapEntityDrawDistance` draws every map entity out to the fog
distance - computed from its on-screen pixel size through the fog, independent of the slider. So the slider's
range (`lodDist`, the model's own × `ms_lodDistScale`) was always overridden by the larger fog distance: at 0.925
everything still drew to the far clip, exactly as at 4.0. The slider itself was fine - menu, ini `DrawDistance`,
`m_PrefsLOD`, `CRenderer::SetLodDistanceScale` all wired - it just had nothing left to rule.

Done: `SetupDrawDistances` scales the fog reach by the setting: far clip × min(scale / 1.8, 1.0). PC's most (1.8)
is the whole far clip (#5729's behaviour kept), less draws proportionally less of it (the least, 0.925, just over
half), past 1.8 there is no further to draw to - the same cap the near sector scan already used. The IPL streaming
reach (`max(scan, ms_fFogDrawDist)` clamped to the far clip) follows the same value, so lowering the slider also
stops loading the map out to the far clip. `DrawDistanceToFog=0` is untouched (PC's: each model's own range ×
the setting), as is the per-model `lodDist` path. Docs updated (`docs/settings.md`, the ini comment).

Tested: full Linux build OK; `ctest` 7 of 8 (`crash_report` fails in the sandbox, known). Formula checks
(0.925 → 51% of the far clip, 1.2 → 67%, 1.8 and 4.0 → whole, off → 0): 5 checks, 0 failed. Not tested on the
user's Windows/BR data.

Next: user rebuilds, lowers Draw Distance fully and confirms the view shortens; if anything still draws to the
far clip at the least setting, it is not a map entity (vehicles/peds use their own ranges).
