# 2026-12-22: models and textures from BPC archives (mesh/, textures/)

**Done**
- `CBpcFolder` (`Core/Directory.*`): the `.bpc` archives of a folder as one directory, by file name. They're ZIPs;
  zlib 1.1.3 unpacks them.
- `mesh/`'s `.mod` models are one more stream image, "MESH" (`MESH_IMAGE_NAME`), whose sectors both CD stream readers get
  from `CBpcFolder::ReadSectors`, so requests, channels, budget and retries are the streaming's own. `RegisterMeshFiles`
  runs before the other images' directories, as the first image with a name gives it. `DecryptModel` undoes the TEA.
- `.btx` (`TxdLoad.cpp`'s end): `BtxDecode` turns ASTC or plain KTX into the native texture chunk of a TXD (DXT1, DXT5 or
  8888, all levels), so D3D9, OpenGL and Vulkan read it as they read a TXD's.
- `CTxdStore`'s archive textures: found by name, shared by all models, first the `.tmb` preview or grey, then the picture
  from two threads. Counted in the streaming's budget, up to half of it.
- `rpmatfx.c`: material effects 7 to 10. 10, the "generic" material, gives the texture and colour; the rest is skipped.
- Fixes of reads past a buffer that these models met: frame names over 23 characters, `RwTextureStreamRead`'s strings
  and struct, `GetNameAndDamage` on short names. A ped with no skin or bones is refused.

**Decided**
- A model from `mesh/` takes the archives' textures before its TXD's; the game's own models the other way round. A TXD
  no image has loads empty when there are texture archives.
- A vehicle with no collision (theirs is in `.cls`) gets one made from its size; the game crashed on it without.
- The archives' order is written in `ArchiveRank`, as `common.bpc`, which lists them, isn't read yet.

**Tested** without the game's files or a real archive: files made from the format's description.
- ASTC: the 14 block sizes against ARM's astcenc, the same to the bit; 17,000 valid random blocks against it and
  texture2ddecoder. HDR blocks with several partitions are refused on purpose.
- The x86-64 port linked to a scratch harness with the null renderer: 14 models through `CStreaming` (encrypted, plain,
  big, damaged, a vehicle, a special model, each effect, a TXD whose parent comes late), unloaded and loaded again: no
  memory left counted. ThreadSanitizer: no report.
- Damaged files: 6,866 textures under AddressSanitizer, 1,500 archives, and materials 7, 9 and 10 in 6,000 models.

**Next**
- Real archives, in the game, on D3D9, OpenGL and Vulkan. BEFORE and AFTER captures.
- `.cls`, `.ani`, then `common.bpc` (its IDE and IPL files, and the archives' order).
- Effect 2 (environment map) in a damaged DFF can still crash the SDK's own reader.
