# 2026-12-25: the start's log went nowhere on Windows, so there was nothing to look at

Asked for: the collisions still do not load; look at what is wrong in the logs. The files sent were a crash report
and its minidump - neither has a `bpc:` line in it.

**Cause.** Neither file has a `bpc:` line in it: they are the crash report of the known exit crash (in the menu,
`RwEngineStop` -> a material destructor), and hold no game output at all. The output itself was unseeable: a
window program's stdout and stderr go nowhere, `GTASA_PORT_LOG` redirected stderr only and only when set, and the
lines that say how the collision files fared - the archives' file counts and the "bpc: N collisions (...)" sum -
are printed to stdout. So the absence of collisions left no trace anywhere a player could send.

**Done**
- WinMain now sends both streams to `sa_modern.log` in the user folder (the saves' and crash reports' folder):
  each start makes it empty, both append to it, unbuffered, so a crash keeps what was said. `GTASA_PORT_LOG`
  still names another file (`PortRenderSetSelect`'s own redirect of stderr to it stays, and now merely reopens
  the same file in append). Started from a console, the output stays on that console instead, unless
  `GTASA_PORT_LOG` is set; a second instance doesn't empty the first's log.
- `docs/settings.md` says where the log is.

**Tested**
Not compiled here: `osw.cpp` is the Windows build's file and this sandbox has no MSVC. The code uses only what the
file already uses (`getenv`, `snprintf`, `CreateFileA`); the Linux build is untouched.

**Not tested**: Windows. With the log in hand the next report can say whether the `.cls` files are out of slots
(the "no room" line), damaged, or of no model here (the "bpc: N collisions" line).

**Next**: run once, send `sa_modern.log` from Documents\GTA San Andreas User Files (or run the exe from a console
with output redirected to a file).
