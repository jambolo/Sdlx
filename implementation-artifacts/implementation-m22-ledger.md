# implementation-m22 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: implementation-m22
- current-phase: done
- working-branch: milestone/22-timer
- starting-commit: 21c4d6414cfa43bb2d09fa9f6dd77efcf13c3830
- default-branch: origin/master
- artifacts-dir: implementation-artifacts/

## Phases
| Phase | Status  | Notes |
|------:|---------|-------|
| 1     | complete |       |

## Steps
| id | phase | status | files | commit | tokens | tool_uses | wall_s | retries |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1.1 | 1 | done | CMakeLists.txt, implementation-artifacts/implementation-m22-1.1-report.md, include/Sdlx/Timer.h, src/Timer.cpp | ce2c7614acaa | 32926 | 14 | 552 | 0 |
| 1.2 | 1 | done | implementation-artifacts/implementation-m22-1.2-report.md, test/TimerTest.cpp | 51c3b53343c8 | 36261 | 10 | 461 | 0 |
| 1.3 | 1 | done | CLAUDE.md, DEVELOPMENT.md, README.md, implementation-artifacts/implementation-m22-1.3-report.md | 0ed6d61f3bd4 | 18836 | 9 | 27 | 0 |
<!-- decomposer appends one row per step (id | phase | pending | files | blank...) and a
     "Phase <N> notes" paragraph below the table: dependency graph, couplings, bootstrap
     facts, emergent contracts. step-merge.sh fills status, files, commit, and the cost
     columns tokens | tool_uses | wall_s | retries per step -->

### Phase 1 notes
- graph: wave 1 = 1.1 (Timer class + CMake entries; C++, two full builds) || 1.3 (docs only; builds nothing). wave 2 = 1.2 (test/TimerTest.cpp; needs 1.1; C++, two full builds).
- scopes: CMakeLists.txt only in 1.1. include/Sdlx/Timer.h and src/Timer.cpp: 1.1 creates; 1.2 may fix bugs (public API and member names unchanged), ordered by depends_on. 1.3 (co-parallel with 1.1) records no line numbers, counts or signatures read from Timer.h; it documents the brief's pinned API, so a 1.1/1.2 bug fix cannot stale it.
- memory: only ONE full build at a time. Only 1.1 and 1.2 build, and they are serial; each runs `tools/build-and-test.sh $HOME/sb/m22-<id>` then `tools/check-linux.sh` sequentially inside its acceptance. The supervisor's own step-verify of a C++ step and its phase DoD runs must not overlap a worker's build: verify 1.1 before launching 1.2. Allow a long verify timeout (cold Windows build + WSL build, well over 10 minutes).
- bootstrap: no supervisor bootstrap command; tools/build-and-test.sh configures its own tree in a worktree (reuses the primary checkout's build/_deps sources); tools/SdlCoverage.cmake falls back to the primary checkout's SDL headers in a worktree.
- coverage: after 1.1, `cmake -DHEADERS=SDL_timer.h -P tools/SdlCoverage.cmake` exits 0 (1.1 acceptance checks it).
- contracts: Timer members id_, session_, stopped_, registration_, registrationNS_; tag Timer::Nanoseconds / Timer::NANOSECONDS; public API exactly as the brief's Timer design. 1.1 may change the NANOSECONDS initializer form only if a compiler rejects `NANOSECONDS{}` with the explicit default constructor (name unchanged).
- risk: a TimerTest/TimerLifetime failure on honest SDL behavior contradicting the brief's SDL timer facts is a finding (needs-human), not a step fix; workers are told to report status fail rather than weaken a test. Flaky timing: 1.2 acceptance repeats the Timer tests (`--repeat until-fail:3`).

## Revisions
<!-- supervisor appends: phase | failed step | revision note | outcome -->
