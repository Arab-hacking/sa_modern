# 2026-12-23: a crash while walking about: a model's vertices larger than the render queue

Reported: x64 Windows, `028cfe0`, OpenGL, frame 1386, near 2356 -1303: a write past a memory block in `memcpy`
from `RenderQueue::QueueDataAligned`, `RQVertexBuffer::Update`, a building's first draw.

**Cause**
The queue is Android's 1 MB, and the dump's size is 1067440 bytes (r8), copied to the queue's start: the write stops at
the first page after its 1 MB. `PrepareFor` flushed the queue when a command didn't fit and never asked whether it fits
in the empty one. The game's own models all do, a mod's (`mesh/`) doesn't. From about 64 bytes under 1 MB up, a smaller
one wrote over what's after the queue too.

**Done**
- `RenderQueue::Grow`: after the flush, a command that still doesn't fit gets a queue larger by its size, which stays.
  Said on stderr. Every vertex and index buffer goes through `PrepareFor`, for all three backends; textures that don't
  fit already went by pointer.

**Tested**
- `render_queue_test` (ctest, Linux): `RenderQueue.cpp` and `RQBuffer.cpp` as they are on two threads, with updates and
  client-side draws of 0 to 20 MB, the crash's size among them, every byte checked. AddressSanitizer, UBSan and
  ThreadSanitizer say nothing. The code before crashes in it, by the report's calls.
- Not run: the game itself, a Windows build, a GPU.
