# 2026-12-27: the log of a white-model run: the textures it names are missing from the archives

## Done
- Read the user's `sa_modern.log`. Decoding is fine: about 5,600 BTX textures unpacked, and no "can't use", "didn't take
  the texture" or "didn't take the preview" lines. Every white case in the log is a lookup that found no name.
- `CTxdStore::FindArchiveTexture`: a missing name is printed once (per lowercase name, with a count of names so far),
  not the first 25 lookups. The 25 cap had hidden the rest.

## Learned
- The log holds 16 distinct missing names. Among them: gras07Si (8 lookups), vaz2106_eng, head_diff_000_a_whi,
  T_asphalt_d_Alb, T_lnd_AsphaltLine_B_BC, T_grl_brd_trmA_BC, T_pav_slabs_red-512, sm_cactus_leaf, veg_leaf,
  LODoldpaintedyello, LODblock2_high and others. None of them is in the repository.
- `RwTextureRead` calls the find callback once, when the model is read, and binds the result. A name that's not found
  then (and the TXD that has it not yet loaded) leaves its material untextured for good.
- 1.0's data names some textures its TXDs lack, and PC draws those untextured (2026-12-16-1421-shard1). So some misses
  may be how the data is, not a bug. The log can't yet say which.

## Not verified
- Whether these names exist in the user's `textures/*.bpc` or in the game's TXDs, and whether they arrive later.

## Next
- The user's next log, with the names listed in full, and the models they belong to, to tell the data's misses from
  lookups made before the TXD was loaded.
