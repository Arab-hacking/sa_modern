# 2026-12-26: a preview the card doesn't take no longer leaves the model white

## Done
- `CTxdStore::FindArchiveTexture` (`src/Game/RwStuff/TxdStore.cpp`): when `TextureFromChunk` returns NULL for a
  preview, it now makes the grey stand-in instead of returning NULL. The full picture is still queued, so it replaces the
  stand-in when it decodes.

## Learned
- NULL from `FindArchiveTexture` is untextured (white) and isn't cached, so a bad preview made the model white on
  every call, and its full picture was never asked for.
- Checked again: the D3D formats match. A plain 888 header is D3DFMT 22, which `rwRASTERFORMAT888` maps to in
  `_rwRasterConvTable`; 8888 maps to 21; a compressed native echoes its own D3DFMT (d3d9texdic.c:472, 495). The mip
  bit reaches `RwRasterCreate` for plain rasters too.

## Not verified
- Whether this is the cause of the white models in the user's build: no log of `btx:` messages has been seen yet.
  The message now says "a grey stand-in", so a log shows which path a texture took.

## Next
- Read the `btx:` lines from the game's `sa_modern.log` on a white model.
