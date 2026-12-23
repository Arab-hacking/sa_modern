# 2026-12-23: common.bpc's handling, cars, peds and map, and a switch for the game's map

Asked: read common.bpc, for now only `handling.cfg`, `vehicles.ide`, `peds.ide` and the map's IDE and IPL files, and add a
switch for GTA SA's map. No code file of its own for the formats.

**Done**
- `CBpcFolder::OpenArchive` (`Directory.cpp`): one archive by whole paths, with the XOR in `ReadAt`.
- `CFileMgr::OpenCommonFile`: a handle that `ReadLine` and `CloseFile` take, so PC's loaders read it as any file.
- `cHandlingDataMgr::LoadHandlingData` reads the game's file, then the archive's over it.
- `CFileLoader::LoadCommonFiles`: `data/config.dat`'s IDEs before `LoadLevel`'s first IPL (the name lookups and the
  streaming's file list come after them), its IPLs after the game's. Its columns differ from SA's in places: hexadecimal
  vehicle flags, no ped voices, short `weap` lines, a scale in `inst`.
- `SAMap` (sa.ini, Display > Other): off, `LoadScene` leaves out inst, occl, cull, tcyc and auzo, `LoadIpl` loads nothing,
  and roads, trains, entrances, garages, stunt jumps and parked cars don't run.
- 160000 matrices (60000): the archive's map has 100824 instances by its docs, and one tilted takes a matrix for good.
- A clump or a bike whose IFP isn't there no longer crashes.

**Decided**
- The archive's cars and peds go over the game's by id rather than instead of them: scripts and code use SA's ids.
- TXD names no IDE of the game's has share one TXD: the textures are found by name in `textures/`.
- The game's entrances, garages, car generators, jumps and zones stay loaded with its map off, but don't run: scripts look
  them up without a test, and the saves hold them.
- The row's name is in `CText::Get`, as no GXT has it.
- Not read, as not asked for: `lods.info`, `object.dat`, `weapons.ide` and the rest.

**Tested** without the game's files or a real common.bpc.
- A harness on the x86-64 port (null renderer): the 1.0 data files of sa_data_files, and an archive made for it with 26670
  models (ids to 9999999), 402 cars, 100800 instances (90% tilted, 150 scaled), 50 occluders. All of them load, XORed or
  plain, in 0.6 s; with the game's map off only they do; without the archive the counts are the game's alone.
- 60 cut or damaged archives: files that don't unpack are left out, no crash in loading.
- `user_settings` with the new key. Every unit that isn't Windows' own compiles for i386 too.
- `CStreaming::InitImageList` and `CVehicleModelInfo::SetupCommonData` were stubbed there: no pictures or models.

**Next**
- The game itself with the real archives, both ways of the switch, on each renderer. BEFORE and AFTER captures.
- `.cls` collisions, then `lods.info`.
