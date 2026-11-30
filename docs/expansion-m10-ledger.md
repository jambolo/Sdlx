# expansion-m10 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: expansion-m10
- current-phase: done
- working-branch: milestone/10-sensor
- starting-commit: c1eb50d9b21699c82c4ce65d5e544256b45fd4fa
- default-branch: refs/remotes/origin/master
- artifacts-dir: docs/

## Phases
| Phase | Status  | Notes |
|------:|---------|-------|
| 1     | complete |       |

## Steps
| id | phase | status | files | commit | tokens | tool_uses | wall_s | retries |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 01 | 1 | done | CMakeLists.txt, docs/expansion-m10-01-report.md, include/Sdlx/Sensor.h, src/Sensor.cpp | 722408b7e009 | 44171 | 14 | 376 | 0 |
| 02 | 1 | done | docs/expansion-m10-02-report.md, test/SensorTest.cpp | f4e42616eb61 | 23444 | 7 | 504 | 0 |
| 03 | 1 | done | docs/expansion-m10-03-report.md, test/SensorTest.cpp | 34a4c663b05a | 24980 | 7 | 332 | 0 |
| 04 | 1 | done | AGENTS.md, DEVELOPMENT.md, README.md, docs/expansion-m10-04-report.md, docs/sdl-exclusions.txt | d3e91e2e8ae0 | 15891 | 6 | 18 | 0 |
<!-- decomposer appends one row per step (id | phase | pending | files | blank...) and a
     "Phase <N> notes" paragraph below the table: dependency graph, couplings, bootstrap
     facts, emergent contracts. step-merge.sh fills status, files, commit, and the cost
     columns tokens | tool_uses | wall_s | retries per step -->

### Phase 1 notes
- Graph: 01 -> 02 -> 03 (serial chain: each runs the full Windows gate; the host runs out of memory when builds overlap). 04 (docs + exclusions, lite, apply block only, no build) has no dependencies and runs in parallel with 01.
- Wave 1: 01 + 04. Wave 2: 02. Wave 3: 03.
- Scopes: 04 is disjoint from 01-03. test/SensorTest.cpp: 02 creates it, 03 extends it (serial, safe). 02 and 03 must not modify include/Sdlx/Sensor.h or src/Sensor.cpp; a deviation found by their tests is reported (fail) and becomes a revision of the implementation.
- Bootstrap: none. Each building step uses its own fresh build dir C:/Users/John/sb/m10-<id> via `bash tools/build-and-test.sh C:/Users/John/sb/m10-<id>` (reuses the primary checkout's build/_deps). A revision step must use a new id (new build dir), because the test glob has no CONFIGURE_DEPENDS.
- 01's apply block inserts the two CMakeLists.txt lines (dry-run md5 c1492d8bcdfb7ce7485b07c0100fbc37 against df74717). 04's acceptance is the md5 (CR stripped) of docs/sdl-exclusions.txt, README.md, AGENTS.md, DEVELOPMENT.md after its apply block, dry-run against df74717; any other edit of those files breaks it.
- The coverage DoD item passes only after 01 (calls all 14 functions; grep in its acceptance) and 04 (deferred line removed) are both merged.
- Contracts: test/SensorTest.cpp anonymous-namespace fixture `SensorFixture` (SetUp SDL_InitSubSystem(SDL_INIT_SENSOR) or skip; TearDown SDL_Quit; static firstSensor() -> 0 when none) from 02; suites SensorTest (02), SensorLifetime and SensorLifetimeSdlBehavior (03) derive from it.
- Real-sensor tests skip on this host (likely no sensor) and in WSL (dummy driver); they are reviewed, not exercised.
- Workers build only on Windows; the phase DoD's check-linux.sh is the first Linux build. Phase DoD (supervisor): re-configure build/ first (new test file); run alone with a long timeout.

## Revisions
<!-- supervisor appends: phase | failed step | revision note | outcome -->
