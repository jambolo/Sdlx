# expansion-m1 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: expansion-m1
- current-phase: done
- working-branch: milestone/1-hints-log-error
- starting-commit: 8fe1ee7ceabbf7130299bf23fe09cf4f3dfbaf34
- default-branch: master
- artifacts-dir: docs

## Phases
| Phase | Status  | Notes |
|------:|---------|-------|
| 1     | complete |       |

## Steps
| id | phase | status | files | commit | tokens | tool_uses | wall_s | retries |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 01 | 1 | done | CMakeLists.txt, docs/expansion-m1-01-report.md, include/Sdlx/ErrorSaver.h, include/Sdlx/Hints.h, include/Sdlx/Log.h, src/ErrorSaver.cpp, src/Hints.cpp, src/Log.cpp, test/ErrorSaverTest.cpp | a874b3e0e938 | 27201 | 9 | 307 | 0 |
| 02 | 1 | done | docs/expansion-m1-02-report.md, include/Sdlx/Log.h, src/Log.cpp, test/LogTest.cpp | 0e301e60e888 | 53566 | 17 | 609 | 0 |
| 03 | 1 | done | docs/expansion-m1-03-report.md, include/Sdlx/Hints.h, src/Hints.cpp, test/HintsTest.cpp | ba3f0ba06352 | 46766 | 20 | 446 | 0 |
| 04 | 1 | done | docs/expansion-m1-04-report.md, include/Sdlx/Hints.h, src/Hints.cpp, test/HintsTest.cpp | c2d39b87a3ec | 37143 | 13 | 414 | 0 |
| 05 | 1 | done | docs/expansion-m1-05-report.md, docs/sdl-exclusions.txt | aac60b252017 | 14294 | 6 | 14 | 0 |
| 06 | 1 | done | AGENTS.md, DEVELOPMENT.md, README.md, docs/expansion-m1-06-report.md | ecc71ef02c43 | 26750 | 13 | 57 | 0 |

### Phase 1 notes
- Graph: wave A = 01, 05, 06 (parallel; scopes disjoint). Wave B = 02, 03 (both depend on 01; parallel, disjoint). Wave C = 04 (depends on 03; same files as 03, so serialized).
- 01 is the CMake bootstrap: its apply block adds ErrorSaver/Hints/Log entries to PUBLIC_HEADERS and SOURCES and creates placeholder include/Sdlx/{Hints,Log}.h and src/{Hints,Log}.cpp (plus ErrorSaver placeholders the worker replaces). No other step touches CMakeLists.txt. 02 and 03 replace the placeholders; 04 extends 03's files.
- 05 (lite, apply only) and 06 (docs) depend on nothing: their content follows from the brief's fixed API. The coverage DoD item passes only after 02, 03 and 04 merge: the 9 exclusions in 05 were validated with tools/SdlCoverage.cmake on a copy (no entry errors; 17 remaining functions are called by 02 (9 log) and 03/04 (8 hints)).
- Bootstrap: none beyond the worker command. Each code step builds its own tree with `bash tools/build-and-test.sh "$HOME/sb/m1-<id>"` (configure + full build + all tests; reuses the primary checkout's fetched sources). Host memory: prefer one build at a time; wave A has one build (01), wave B has two (02, 03) -- consider running them one after another.
- Step acceptance runs the Windows gate only; the Linux gate (tools/check-linux.sh, GCC -Wpedantic) first runs at the phase DoD.
- Emergent contracts: src/Hints.cpp includes "ErrorSaver.h" (ScopedHint restores under an ErrorSaver); HintCallback is added to Hints.h after ScopedHint. Suite names are fixed by the brief (Hints*, ScopedHint*, HintCallback*, Log*, LogOutput*, ErrorSaver*).

## Revisions
