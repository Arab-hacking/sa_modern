# 2026-12-24: x64 Windows ends with 0xC0000409, a stack buffer overrun

Reported: Windows' event log has two ends of `921fd2d`'s x64 exe, 62 and 74 s after their start: 0xC0000409 at
`gta_sa.exe+0x4b9495`. No crash report. The player has models of their own (`mesh/`) and `common.bpc`.

**Cause**
Probably `CVisibilityPlugins::RenderAtomicWithAlpha`. The address is the same both times and near the CRT's start code,
so it's most likely `__report_gsfailure`, which says that some function overran a local array, not which. By the code,
the one array that a model's size can overrun is this: PC keeps the materials' alphas in 152 bytes of stack, with no
test, while a model fades in or out. Whether the player's models have one with more than 152 materials isn't known.

**Done**
- `VisibilityPlugins.cpp`: a model with more than 152 materials gets an array of its size.
- `VehicleModelInfo.cpp`: `gStoredMaterials`, a car's changed materials, had no test either (256 changes). It has room
  for 2048, and the materials after that keep their colours.
- `CustomCarEnvMapPipeline.cpp` (both): the two material chunks' length was the file's, read into a struct on the stack.
- `crashreport.cpp`: the CRT asks `IsProcessorFeaturePresent` before a `__fastfail`; the exe's import of it now writes
  the report first, so the next such end names the function.

**Tested**
- `RenderAtomicWithAlpha`, the game's code built with a stack protector on Linux: before, 153 materials and more end in
  a stack overrun, 152 don't; now 10 to 1000 return and every material has its alpha back.
- `crashreport.cpp` built for x64 Windows with clang and run in a CPU emulator with stubs for the imports: the import is
  replaced, the reporter is woken before the answer, and other features' questions pass through.
- Not run: anything on Windows, and nothing was compiled with MSVC. The car and chunk changes weren't tested with a
  file.

**Next**
- The player's report from the new build. If it's another function, it's now in the backtrace.
