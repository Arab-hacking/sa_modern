# 2026-12-22: the Windows builds' FFmpeg pin was gone

**Done**
- `ide/vs2025/windows-libs.targets`: x64's FFmpeg moved from BtbN's 2026-12-02 autobuild, now a 404, to the 2026-11-30
  one, of the same 8.1 branch (the same DLL names). docs/third-party.md, ide/README.md and `tools/windows_libs.py` say so.

**Learned**
- Both Windows jobs of a fork failed in "The exe" after 55 s: `windows_libs.py`'s five tries at the URL, before
  anything was compiled (x86 too: every library is fetched for either arch).
- The main repository's builds don't show it: their cache still has the download. They would fail when it goes.
- BtbN deletes the daily autobuilds after about two weeks, and keeps each month's last one: pin only those.
