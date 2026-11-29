# expansion-m5 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: expansion-m5
- current-phase: done
- working-branch: milestone/5-dialogs
- starting-commit: 56c957a4947b0cb0db101a0a889b0abc6fbd1c5b
- default-branch: master
- artifacts-dir: docs

## Phases
| Phase | Status  | Notes |
|------:|---------|-------|
| 1     | complete |       |

## Steps
| id | phase | status | files | commit | tokens | tool_uses | wall_s | retries |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 01 | 1 | done | CMakeLists.txt, docs/expansion-m5-01-report.md, include/Sdlx/MessageDialog.h, src/MessageDialog.cpp, test/MessageDialogTest.cpp | 3d360375ab81 | 38960 | 14 | 506 | 0 |
| 02 | 1 | done | CMakeLists.txt, docs/expansion-m5-02-report.md, include/Sdlx/FileDialog.h, src/FileDialog.cpp, test/FileDialogTest.cpp | e48a498538d8 | 48884 | 14 | 637 | 0 |
| 03 | 1 | done | AGENTS.md, DEVELOPMENT.md, README.md, docs/expansion-m5-03-report.md, docs/sdl-exclusions.txt | 53d093c75704 | 22137 | 7 | 46 | 0 |
<!-- decomposer appends one row per step (id | phase | pending | files | blank...) and a
     "Phase <N> notes" paragraph below the table: dependency graph, couplings, bootstrap
     facts, emergent contracts. step-merge.sh fills status, files, commit, and the cost
     columns tokens | tool_uses | wall_s | retries per step -->

### Phase 1 notes
- graph: 01 -> 02 -> 03, fully sequential. 01 and 02 both edit CMakeLists.txt (apply insert-after: MessageDialog after Memory, FileDialog after EventWatch; anchors dry-run OK on the base) and both run a full build (host memory: one build at a time). 03 does not build (docs + exclusions only); its acceptance runs `cmake -P tools/SdlCoverage.cmake`, which needs src/MessageDialog.cpp and src/FileDialog.cpp, hence depends on 01 and 02. No two steps are ever ready at once.
- build dirs: building steps use a fresh `~/sb/expansion-m5-<id>` (Git Bash home) via `bash tools/build-and-test.sh <dir>`; acceptance re-globs an existing dir with `cmake -S . -B <dir>` first. Acceptance of 01 and 02 runs a full build+test: give step-verify a 600000 ms timeout. No bootstrap command in worktrees (the script reuses the primary checkout's `build/_deps/*-src`). `~/sb/m5-*` dirs from an older plan exist; this plan's dirs are `expansion-m5-*`. The supervisor may delete `~/sb/expansion-m5-*` after the phase.
- UI hazard review (supervisor, before merging 01 and 02): read the new test files for any path that reaches SDL_ShowMessageBox/SDL_ShowSimpleMessageBox with Sdlx-accepted arguments, or a file-dialog SDL call with valid arguments outside `#ifdef _WIN32` + SDL_HINT_FILE_DIALOG_DRIVER, or an empty pattern passed to SDL. A hung build/test run in 01 most likely means a real message box opened.
- couplings: 03 documents the API and test-file names of 01 and 02; it records no line numbers or counts.
- contracts: suites MessageDialogTest (+ MessageDialog* fixture) in test/MessageDialogTest.cpp; FileDialogTest, FileDialogSdlBehavior (+ FileDialog* fixture) in test/FileDialogTest.cpp — all match DoD regex `^(MessageDialog|FileDialog)`. `Request` stays file-local in src/FileDialog.cpp (no new internal header; PRIVATE_HEADERS unchanged). Doxygen is not part of the gates; the supervisor may spot-check `//!` completeness.
- phase DoD runs after all three steps merge; its first item reconfigures primary `build/` so the two new test files are globbed.

## Revisions
<!-- supervisor appends: phase | failed step | revision note | outcome -->
