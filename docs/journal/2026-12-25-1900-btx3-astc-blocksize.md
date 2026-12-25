# date: 2026-12-25 19:00: still white - BR labels its ASTC 6x6 whatever the blocks are

Asked for: still white after the BC/ETC2/PVRTC decoders; compare with how the reVC branch
(Arab-hacking/reVC `arena/6f1a76d4-revc`, whose BTX reading works) reads BTX, and find the difference.

Cause: the ASTC block size. BR writes glInternalFormat 0x93B4 (ASTC 6x6) in its KTX headers regardless of the
blocks actually stored (4x4 in the packs) - reVC's reader notes this and determines the block size from the
first level's stored size instead of the label. Ours trusted the label: the computed level size disagreed with
the stored one, the level was refused as cut short, and the material stayed untextured (white). That, not the
missing BC/ETC2/PVRTC schemes, was the white ground all along; those archives simply lose the first-wins race
in the user's pack.

Done, following reVC's reader where the formats overlap:
- ASTC block size comes from the first level's stored size when the label's disagrees (declared size kept when
  it matches); radar edge sampling inherits the corrected size.
- Alpha is read from the decoded pixels, not the BTX flag: all-opaque needs no blending, denied alpha still draws.
- Plain RGBA5551 and RGB565_REV accepted (BR has both); plain RGB8 also recognised by internal format.
- Level acceptance tolerates what BR actually writes: a stored size at least the computed one for compressed
  levels, and unpadded rows for plain ones.
- NPOT resampling deliberately not ported: reVC needed it for its D3D9 build (the SA reader rejects NPOT there
  under POW2 device caps); this port's GL build does not set those caps, so NPOT textures load as-is.
- EAC multiplier 0 kept as the plain formula (flat alpha): ANGLE's ETC2A8 path does the same; the 1/8 special
  case is for standalone R11 EAC textures, which reVC's reader applies to ETC2A8 too.

Tested: harness 3084 checks, 0 failed - the previous BC/ETC/PVRTC vectors plus raw 5551/565_REV, unpadded
RGB8, and synthetic BTX headers (0x93B4-labelled 4x4 data detected as 4x4; truthfully labelled 6x6 kept 6x6;
BtxDecode succeeds on both). Full Linux build OK; `ctest` 7 of 8 (`crash_report` sandbox failure, known). Not
tested on the user's Windows/BR data.

Next: user rebuilds and checks the white patches. If anything is still white, the log lines now name the
texture and (for format refusals) the numeric enums; `it's cut short` on a texture that loads in reVC would
point at a level-size quirk not covered here.
