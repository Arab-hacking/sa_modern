# 2026-12-24: the Windows game ends and writes no crash report

Reported: a crash with no file in the user folder, presumably x64 Windows and `921fd2d`. Nothing says where.

**Cause**
Not known: there's no report. What can end the game without one, by the code:
- A UV animation from a mod's model (`mesh/`) that RtAnim can't play. The game hangs for ever, and closing it by hand
  leaves no file. First frame's previous frame written as 0, a length of 0 or near it, a broken chain. Seen in the
  harness with the game's code; whether the player's models have one isn't known.
- A damaged heap (Windows doesn't ask the unhandled exception filter), `__fastfail`, a driver's `ExitProcess`.
- A filter that a driver replaced, or a fault in the report itself, which wrote its file only at the end.

**Done**
- `stdkey.c`: a first frame whose previous frame is 0 has none. `rpuvanim.c`: `UVAnimCanPlay` checks a dictionary's
  animation; one that can't be played gets the still one that a missing name gets.
- `crashreport.cpp`: a vectored handler for the heap's exception; the exception's line and the minidump written first;
  the filter set again every second; `hang-*.txt` and `.dmp` after 30 s without a sign from the main thread;
  `running.txt`, from which the next start writes the report of an end nothing saw, with Windows' event log's entries.

**Tested**
- Eleven animations read from a stream as the game reads them, 500 updates each (Linux, the game's code): before, 4
  hang, 3 crash and 1 (a length that isn't a number) runs off; now all play or stand still, and the good ones move as
  before.
- `crashreport.cpp` compiles and links for x64 Windows with clang and MinGW's headers.
- Not run: anything on Windows (no Windows or Wine here), so none of the new report's parts has written a file yet.
  `GTASA_PORT_CRASH_TEST=heap`, `hang` and `end` are for that. Nor compiled with MSVC.

**Next**
- The player's report from the new build, or the event log's entry of the last crash.
