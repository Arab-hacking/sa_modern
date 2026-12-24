# date: 2026-12-24 20:00 UTC; fps1: the magenta MISSING box on common.bpc's map, and frame rate drops

Reported: the frame rate drops, and now and then a huge magenta box with the word MISSING stands on `common.bpc`'s map
(screenshot: a wall of it beside a road).

**Cause** (found by reading; there are no game files here, so nothing was measured in the game):

- The box is `ShowMissingAssets`' stand-in. `common.bpc`'s IDE files name models that no archive has. Which model the
  screenshot's is isn't known; the output's "gave up on" lines name it.
- A model with no collision gets `CEntity::Add`'s made-up one, 100 m wide. The box took that size. So did the screen and
  occlusion tests: anything without a collision within 50 m of the camera was drawn, behind it too, and nothing of it
  was hidden by an occluder. `common.bpc`'s map has many such models.
- Each frame `LoadCollision` and `EnsureCollisionIsInMemory` went through all 33792 collision slots (255 on PC).
- With the texture budget full, `RemoveUnusedArchiveTextures` sorted all the archives' textures for each file that came
  in.
- `ms_colModelCache` kept 50 models' triangle planes; with more in use each test worked them out again.
- A visible model that was given up on and has no stand-in kept `m_loadingPriority` on.

**Done:**

- `HasStandIn`: none for `common.bpc`'s models. A stand-in for another model without a collision is the default size.
- `GiveCommonModelsGameFiles`: a model of `common.bpc` that has no file, but has the name of one of the game's, takes
  the game's file and TXD. The start prints `bpc: common.bpc's models: ...` with both counts.
- `CEntity::GetDrawnBounds`: for a model with the made-up collision, the bounds of its loaded mesh, for
  `GetIsOnScreen`, `IsEntityOccluded` and the alpha edges. The world's lists keep the old ones.
- `LoadObjectInstance`: the made-up bounds no longer make an instance "underwater".
- `ColStore.cpp`: the scans stop at the highest slot that was used. `EnsureCollisionIsInMemory` skips given-up files.
- `RemoveUnusedArchiveTextures`: once a frame, to a sixteenth below the limit. New textures: 2 MB a frame, was 4.
- `COL_MODEL_CACHE_SIZE` 512 (PC 50); RenderWare's arena 16 MB (PC 4), unmeasured.

**Tested** on Linux x86_64 (null renderer), a harness with the game's own code and made-up data:

| | before | after |
|---|---|---|
| two scans of the collision slots, 336 in use | 57 us | 1 us |
| 20 calls over the texture limit in a frame, 4000 textures | 909 us | 44 us |
| planes of 120 models of 500 triangles, a round | 3783 us | 1 us |

It also checks the drawn bounds (turned, scaled, no mesh yet, a real collision), that an entity still leaves all the
world's lists, and the shared files. The port builds; ctest 7 of 8 (`crash_report` fails in this sandbox as before).
Not built with MSVC, not run on Windows or with the game's files.

**Next:** the user's numbers. `common.bpc`'s map still has no LODs (`lods.info` isn't read), and both maps are drawn
with `SAMap=1`.
