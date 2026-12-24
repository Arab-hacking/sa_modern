# 2026-12-24: the radar's tiles from .btx, keys for the skin and for cars

Asked for: the map's textures, "radar00-99 and so on", are `.btx` files and should be read; `-` and `+` change the
player's skin; Shift+7 and Shift+8 spawn the car before and after.

**Done**
- Radar.cpp: a tile that `textures/`'s archives have replaces its TXD, on the radar and on the pause menu's map. It has
  a reference while it's asked for, so the texture budget doesn't take it. `CStreaming::Update` finishes the textures in
  the pause menu too: it runs before the test of the pause.
- `CCheat::UpdateModelKeys` (cheat.cpp, from `CGame::Process`). The skin is changed as the scripts' SET_PLAYER_MODEL
  does, but he keeps his motion group, stats and money, and a model without a ped's bones is refused, since CPed's
  frames are found with no test. The cars come by `VehicleCheat`; the last one goes if nobody has used it.
- `CClothes::RebuildPlayer` leaves a player who isn't CJ alone: it would have built CJ's body for another model.
- `CAnimBlendAssociation::FitClump`: a group's animation is a copy made for the group's own model, and its node i was
  used for bone i of any ped. For a ped with other bones, or in another order, the animation went to the wrong bones,
  and with more bones than SA's 32 nodes were read past the array. Passers-by from `common.bpc` had that too. Such a
  clump's nodes are now found by its own bones; SA's peds are as before.

**Tested**
Linux x86_64, the game's code in a harness with RenderWare on the null device, all data made up: 633 checks.
- 100 tiles of 144 found; asked for twice, kept under memory pressure, let go of, the memory back to 0.
- The skin from CJ through peds with fewer, more and reordered bones and with an id of 9999999, and back; a ped with no
  hand and one with no file passed over; what he keeps; animations updated after each; refusals in a vehicle and with the
  controls taken away; one change for one press.
- The next and previous vehicle's choice, and the refusal inside.
- The full build; `ctest`: 7 of 8, `crash_report` fails in this sandbox, as before.

Not run: spawning and removing a real car, the picture on the screen, the game's own or the archives' real files,
Windows and MSVC. The tiles' names and places are assumed to be SA's: no real `radar*.btx` was here.

**Next**
The reporter's word on the start's line `bpc: textures has N of the radar's 144 tiles`, and on whether the tiles are in
their places.
