# 2026-12-27: every push builds, on every branch

**Done**

- `.github/workflows/verify.yml`'s `push:` trigger no longer names `branches: [main]`: a push builds on any branch, so a
  branch with no pull request yet - a fix being worked on, a branch pushed from an agent's session - is built as it is
  pushed instead of waiting for a pull request to ask `gates` for it. The header comment says so, and keeps what the
  push runs are for on main.
- What a push builds is what it built before: the scripts and the data files' bases, the renderers' committed sources,
  Windows x86 and x64, and `linux-port.yml`'s three Linux builds. macOS stays out of pushes (GitHub's macOS runners are
  the scarce ones); a pull request and `release.yml` still build it, and `gates` treats it as advisory, so a push's
  `gates` reports success when everything else passes.
- A push still builds everything, docs-only or not (`changes` answers `build=true` for any non-pull-request event), and
  a run in progress isn't cancelled by a newer push: the newest one waits, GitHub keeping one pending run per
  concurrency group, which is `verify-<ref>` on a push.

**Decided**

- The existing workflow's trigger rather than a second, lighter one: a separate push-only workflow would be the same
  builds spelled twice, and the two would drift. The cost is a full build for every push to every branch.
- Not macOS on push (unchanged), and not cancelling a running push build (unchanged): the reasons the header gives for
  main apply to a branch too - a burst of pushes would otherwise cancel every run before it finished.

**Tested**

- The file parses as YAML, and its `on:` is `push` (all branches), `pull_request` and `workflow_dispatch`, with the
  macOS job's `if` still excluding `push`.
- The build itself is the push: this branch's push runs `verify.yml`, and its `gates` job is the answer. Nothing could
  be built in the sandbox this was written in (no CMake, no SDL2, EGL, Vulkan, OpenAL or FFmpeg headers there), which
  is what the push's build is for.

**Added 09:35, the first push's run**

- The push built and the run came back: Windows x86 and x64 success, the three nix Linux builds and the i386 headless
  one success, macOS skipped as planned, and the two **Ubuntu's packages** Linux builds failed in their `Build` step
  (exit 2). Those two failed the same way on four earlier commits of another branch, which none of this work is in, so
  the failure is theirs and not this change's.
- Their logs can't be downloaded from here (the run's log archive is served from a host this sandbox can't reach), so
  `linux-port.yml`'s `Build` step now prints the log's first twenty `error:`/`fatal error:` lines as `::error::`
  annotations when it fails: annotations come through the workflow's API, so the next run names the cause.

**Next**

- The first push's run on the branch (and the code it carries: the BTX alpha flag and the terrain's four layers, from
  the entries before this one). If a runner reports something the sandbox's syntax-only checks couldn't - a platform
  unit that the new calls pull in, Windows' MSVC warnings - it's that run's log.
