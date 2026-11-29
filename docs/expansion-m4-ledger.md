# expansion-m4 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: expansion-m4
- current-phase: done
- working-branch: milestone/4-filesystem-clipboard
- starting-commit: 3053af1343652a2c2add4a9b093df7ee8940244a
- default-branch: master
- artifacts-dir: docs/
- operational notes: chain every building step with `depends_on` so only one build runs at a time (host memory); workers build in a fresh dir per step (`bash tools/build-and-test.sh ~/sb/expansion-m4-<step-id>`; the test glob has no CONFIGURE_DEPENDS); the phase DoD runs alone, after every worker has finished, with `--cwd C:/Users/John/Projects/Sdlx`.

## Phases
| Phase | Status  | Notes |
|------:|---------|-------|
| 1     | complete |       |

## Steps
| id | phase | status | files | commit | tokens | tool_uses | wall_s | retries |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 01 | 1 | done | CMakeLists.txt, docs/expansion-m4-01-report.md, include/Sdlx/Filesystem.h, src/Filesystem.cpp, test/FilesystemTest.cpp | c151d82ac65a | 33019 | 12 | 469 | 0 |
| 02 | 1 | done | CMakeLists.txt, docs/expansion-m4-02-report.md, include/Sdlx/Clipboard.h, src/Clipboard.cpp, test/ClipboardTest.cpp | 04b5c6ba5527 | 36183 | 12 | 492 | 0 |
| 03 | 1 | done | docs/expansion-m4-03-report.md, test/ClipboardLifetimeTest.cpp | f0eda149b5db | 23987 | 7 | 455 | 0 |
| 04 | 1 | done | AGENTS.md, DEVELOPMENT.md, README.md, docs/expansion-m4-04-report.md, docs/sdl-exclusions.txt | 02b4242aff55 | 22765 | 12 | 42 | 0 |
<!-- decomposer appends one row per step (id | phase | pending | files | blank...) and a
     "Phase <N> notes" paragraph below the table: dependency graph, couplings, bootstrap
     facts, emergent contracts. step-merge.sh fills status, files, commit, and the cost
     columns tokens | tool_uses | wall_s | retries per step -->

### Phase 1 notes
- graph: 01 -> 02 -> {03, 04}. 01 and 02 both edit CMakeLists.txt (insert-after apply blocks: Filesystem after EventWatch, Clipboard after AudioStream) and both build, so they are chained. 03 builds; 04 does not build (docs + exclusions only, its acceptance runs `cmake -P tools/SdlCoverage.cmake`, which needs src/Clipboard.cpp and src/Filesystem.cpp, hence depends on 02). 03 and 04 run in parallel; scopes disjoint. Only 01, 02, 03 build, strictly in sequence (host memory).
- build dirs: each building step builds in a fresh `~/sb/expansion-m4-<id>` (Git Bash home) via `bash tools/build-and-test.sh <dir>`; acceptance re-globs an existing dir with `cmake -S . -B <dir>` before the gate so a verify run in the same worktree sees the new test file. No bootstrap command needed in worktrees (the script reuses the primary checkout's `build/_deps/*-src`). The supervisor may delete `~/sb/expansion-m4-*` after the phase.
- couplings: 04 documents the API and test-file names of 01-03 (Filesystem.h, Clipboard.h, test/FilesystemTest.cpp, test/ClipboardTest.cpp, test/ClipboardLifetimeTest.cpp); it records no line numbers or counts.
- contracts: suite names FilesystemTest, FilesystemSdlBehavior (01), ClipboardTest plus a `Clipboard*` fixture suite (02), ClipboardLifetime, ClipboardLifetimeSdlBehavior (03) — all match the DoD regex `^(Filesystem|Clipboard)`. `src/Clipboard.cpp` keeps `ProviderRecord` file-local (no new internal header, PRIVATE_HEADERS unchanged).
- phase DoD runs after all four steps merge; its first item reconfigures primary `build/` so the three new test files are globbed.

## Revisions
<!-- supervisor appends: phase | failed step | revision note | outcome -->
