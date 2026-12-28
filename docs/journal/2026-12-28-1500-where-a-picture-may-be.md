# Where a picture may be, and why a folder can come out empty

Two ways a texture's file can be somewhere this port never looked, and one way it could be thrown away without a word.
Both are silent failures: the model loads, its material asks for a name, and the game shows an untextured surface with
nothing on the console to say which step gave up.

## Ours: a loose `textures/<name>.btx` file beside the archives

The viewer's `BpcFolder::findTexture` looks a name up twice — once as it is, once with `.btx` appended — and its folder
is scanned for `.bpc` names, so the archives are its first answer. A pack laid out as loose files (`textures/t_lnd_x.btx`)
is the same set of pictures, and this port asked only the archives: `ReadLooseBytes` is the second place now, tried when
no archive kind of the name decodes, and `FindArchiveTexture` accepts a name that only a loose file has. The path is
tried with both separators (`textures/…` and `textures\…`): Windows takes either, and the port's own paths are written
with the backslash. `IsArchiveTexture` and `GetArchiveTextureEdges` — what the microtexturer and the terrain's reader
ask — see the loose files too.

## Ours: an archive entry that comes without its extension

`Contents::AddArchive` kept only entries ending with the kind's extension (`.btx`, `.mod`), so an archive whose entries
are plain names (`t_lnd_x`) had **every one of them** passed over, the folder came out with no textures at all, and each
lookup failed on its own. An entry with no dot at all is the archive's own kind now, and keeps its name as it is.

## Our three lines for a folder that gives nothing

- `bpc: the folder textures isn't there, so it has no .bpc archives`
- `bpc: textures has no .bpc archives`
- `bpc: textures\\br_common.bpc gave no files of kind .btx (its entries look like "…")`

and, for a name, `btx: no texture named <name> in the archives or in textures\*.btx`.

## Verified

- Not built here: this sandbox can't compile the port's units (no 32-bit libstdc++, no CMake). The first real check is
  the user's build; the change is reviewed by reading only.
- Nothing run: there is no `.bpc`/`.btx` data in this checkout.

## Next

- A run's first 12 `btx:` lines and any `bpc:` line above say which of the three it was, and the next commit follows
  from that rather than from a guess.
