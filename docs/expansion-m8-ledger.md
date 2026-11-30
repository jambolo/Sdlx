# expansion-m8 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: expansion-m8
- current-phase: done
- working-branch: milestone/8-storage
- starting-commit: ed9e9b3f919a50f772ef17eb57eb67a504ffd35a
- default-branch: master
- artifacts-dir: docs

## Phases
| Phase | Status  | Notes |
|------:|---------|-------|
| 1     | complete |       |

## Steps
| id | phase | status | files | commit | tokens | tool_uses | wall_s | retries |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 01 | 1 | done | CMakeLists.txt, docs/expansion-m8-01-report.md, include/Sdlx/Storage.h, src/Storage.cpp, test/StorageTest.cpp | 9585072f60b5 | 61766 | 20 | 576 | 0 |
| 02 | 1 | done | docs/expansion-m8-02-report.md, test/StorageTest.cpp | 08195656391d | 42455 | 14 | 540 | 0 |
| 03 | 1 | done | docs/expansion-m8-03-report.md, test/StorageTest.cpp | b0328fd51912 | 44529 | 10 | 362 | 0 |
| 04 | 1 | done | docs/expansion-m8-04-report.md, test/StorageTest.cpp, test/StorageTestInterface.h | cd7207ffc1a7 | 42912 | 13 | 542 | 0 |
| 05 | 1 | done | docs/expansion-m8-05-report.md, test/StorageLifetimeTest.cpp | 007cdba761d2 | 29233 | 8 | 491 | 0 |
| 06 | 1 | done | AGENTS.md, DEVELOPMENT.md, README.md, docs/expansion-m8-06-report.md, docs/sdl-exclusions.txt | b97c8571610e | 16676 | 7 | 19 | 0 |

### Phase 1 notes
- Graph: 01 -> 02 -> 03 -> 04 -> 05 (serial chain: every building step depends on the previous one; the host allows one build at a time). 06 (docs + exclusions, lite, apply block only, no build) has no dependencies and runs in parallel with 01.
- Wave 1: 01 + 06. Wave 2: 02. Wave 3: 03. Wave 4: 04. Wave 5: 05.
- Scopes: 06 is disjoint from 01-05. 02-05 may touch src/Storage.cpp and include/Sdlx/Storage.h only to fix deviations from the brief's API/checks exposed by their tests (reported as deviations); the serial chain makes those overlaps safe.
- Bootstrap: none. Each building step uses its own fresh build dir C:/Users/John/sb/m8-<id> via `bash tools/build-and-test.sh C:/Users/John/sb/m8-<id>` (reuses the primary checkout's build/_deps); acceptance runs the full Windows gate (several minutes) plus ctest -N test-name presence and zero-skip checks. A revision step must use a new id (new build dir), because the test glob has no CONFIGURE_DEPENDS.
- 06's acceptance is the md5 (CR stripped) of docs/sdl-exclusions.txt, README.md, AGENTS.md, DEVELOPMENT.md after its apply block, dry-run against fa9d697; any other edit of those files breaks it. 06 names test files/suites by the brief's fixed names (StorageTest, StorageInterfaceTest, StorageLifetime, StorageLifetimeSdlBehavior, test/StorageTestInterface.h), not volatile facts.
- The coverage DoD item passes only after 01 (calls all 17 functions; checked by grep in its acceptance) and 06 (deferred line removed) are both merged.
- Contracts: test/StorageTest.cpp fixture `StorageTest` (dir_, path(), writeText) from 01, reused by 02/03; test/StorageTestInterface.h (namespace StorageTestSupport: StorageLog, MemoryStorage, DefaultStorage) from 04, used by 05. validatePath is a file-local function in src/Storage.cpp's anonymous namespace (the brief's "private helper"). readFile(vector) compares the size only against std::vector<Uint8>().max_size() (<= SIZE_MAX), to avoid GCC -Wtype-limits on Linux.
- Workers build only on Windows; the phase DoD's check-linux.sh is the first Linux build. Phase DoD (supervisor): re-configure build/ first (new test files); run alone with a long timeout.

## Revisions
