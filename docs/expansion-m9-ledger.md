# expansion-m9 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: expansion-m9
- current-phase: done
- working-branch: milestone/9-async-io
- starting-commit: 2b0713db03c710fb571d62bb0efe6eee85537b7d
- default-branch: refs/remotes/origin/master
- artifacts-dir: docs/

## Phases
| Phase | Status  | Notes |
|------:|---------|-------|
| 1     | complete | DoD 10/10 PASS |

## Steps
| id | phase | status | files | commit | tokens | tool_uses | wall_s | retries |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 01 | 1 | done | docs/expansion-m9-01-report.md, test/AsyncIOLifetimeTest.cpp | 7725c4492570 | 30028 | 10 | 513 | 0 |
| 02 | 1 | done | CMakeLists.txt, docs/expansion-m9-02-report.md, include/Sdlx/AsyncIO.h, src/AsyncIO.cpp, test/AsyncIOTest.cpp | 3b0c0b7208be | 56313 | 11 | 592 | 0 |
| 03 | 1 | done | docs/expansion-m9-03-report.md, test/AsyncIOTest.cpp | ca71b8c6b5aa | 48951 | 14 | 540 | 0 |
| 04 | 1 | done | docs/expansion-m9-04-report.md, test/AsyncIOTest.cpp | 9752d00c240a | 54022 | 12 | 569 | 0 |
| 05 | 1 | done | docs/expansion-m9-05-report.md, test/AsyncIOLifetimeTest.cpp | a533f3f48fcd | 47130 | 15 | 586 | 0 |
| 06 | 1 | done | AGENTS.md, DEVELOPMENT.md, README.md, docs/expansion-m9-06-report.md, docs/sdl-exclusions.txt | e775380569ec | 16625 | 6 | 18 | 0 |
<!-- decomposer appends one row per step (id | phase | pending | files | blank...) and a
     "Phase <N> notes" paragraph below the table: dependency graph, couplings, bootstrap
     facts, emergent contracts. step-merge.sh fills status, files, commit, and the cost
     columns tokens | tool_uses | wall_s | retries per step -->

### Phase 1 notes
- Graph: 01 -> 02 -> 03 -> 04 -> 05 (serial chain: every building step runs the full Windows gate, and the host runs out of memory when builds overlap). 06 (docs + exclusions, lite, apply block only, no build) has no dependencies and runs in parallel with 01.
- Wave 1: 01 + 06. Wave 2: 02. Wave 3: 03. Wave 4: 04. Wave 5: 05.
- 01 is the raw-SDL suite AsyncIOLifetimeSdlBehavior (no Sdlx wrapper): it re-checks brief F4-F9, F11 before the implementation. A failing 01 that reports an SDL fact contradiction is a brief defect (needs-amendment / needs-human), not a step revision.
- Scopes: 06 is disjoint from 01-05. 03-05 may touch src/AsyncIO.cpp and include/Sdlx/AsyncIO.h only to fix deviations from the brief's contract exposed by their tests (reported as deviations); the serial chain makes those overlaps safe. test/AsyncIOLifetimeTest.cpp: 01 creates it, 05 extends it; 02-04 do not touch it.
- Bootstrap: none. Each building step uses its own fresh build dir C:/Users/John/sb/m9-<id> via `bash tools/build-and-test.sh C:/Users/John/sb/m9-<id>` (reuses the primary checkout's build/_deps). A revision step must use a new id (new build dir), because the test glob has no CONFIGURE_DEPENDS.
- 02's apply block inserts the two CMakeLists.txt lines (dry-run md5 cb6ee7d036cb0ebcff2ffab6927540b6 against d358a1c). 06's acceptance is the md5 (CR stripped) of docs/sdl-exclusions.txt, README.md, AGENTS.md, DEVELOPMENT.md after its apply block, dry-run against d358a1c; any other edit of those files breaks it. 06 names classes, functions and test suites by the brief's fixed names only.
- The coverage DoD item passes only after 02 (calls all 11 functions; grep in its acceptance) and 06 (deferred line removed) are both merged.
- Contracts: test/AsyncIOTest.cpp fixture `AsyncIOFixture` (dir_, file, writeFile, readFile, static waitFor) and suites AsyncIOQueueTest/AsyncIOTest/AsyncIOLoadFileTest as empty subclasses, from 02, reused by 03/04. test/AsyncIOLifetimeTest.cpp fixture `AsyncIOLifetimeBase` (dir_, file, writeFile) and raw helper waitOutcome, from 01, reused by 05. AsyncIO::release() returns get() (nullptr when empty or stale) — the decomposer's reading of the brief's API comment.
- Workers build only on Windows; the phase DoD's check-linux.sh is the first Linux build. Phase DoD (supervisor): re-configure build/ first (new test files); run alone with a long timeout.

## Revisions
<!-- supervisor appends: phase | failed step | revision note | outcome -->
