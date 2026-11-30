# expansion-m11 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: expansion-m11
- current-phase: done
- working-branch: milestone/11-haptic
- starting-commit: 19178ac35958d377094060a9bcac87aa1840136d
- default-branch: master
- artifacts-dir: docs/

## Phases
| Phase | Status  | Notes |
|------:|---------|-------|
| 1     | complete |       |

## Steps
| id | phase | status | files | commit | tokens | tool_uses | wall_s | retries |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 01 | 1 | done | CMakeLists.txt, docs/expansion-m11-01-report.md, src/HapticState.h, test/HapticStateTest.cpp | 94d9d4976075 | 26758 | 8 | 340 | 0 |
| 02 | 1 | done | CMakeLists.txt, docs/expansion-m11-02-report.md, include/Sdlx/Haptic.h, src/Haptic.cpp | fc53aa4985dd | 65427 | 12 | 431 | 0 |
| 03 | 1 | done | CMakeLists.txt, docs/expansion-m11-03-report.md, src/HapticEffect.cpp | b2318637dddf | 21752 | 7 | 328 | 0 |
| 04 | 1 | done | docs/expansion-m11-04-report.md, test/HapticTest.cpp | 4e9a0f9c9a91 | 32975 | 10 | 392 | 0 |
| 05 | 1 | done | docs/expansion-m11-05-report.md, test/HapticEffectTest.cpp | 668ceb19a207 | 21457 | 9 | 344 | 0 |
| 06 | 1 | done | AGENTS.md, DEVELOPMENT.md, README.md, docs/expansion-m11-06-report.md, docs/sdl-exclusions.txt | 75a4e4321497 | 27675 | 11 | 66 | 0 |
<!-- decomposer appends one row per step (id | phase | pending | files | blank...) and a
     "Phase <N> notes" paragraph below the table: dependency graph, couplings, bootstrap
     facts, emergent contracts. step-merge.sh fills status, files, commit, and the cost
     columns tokens | tool_uses | wall_s | retries per step -->

### Phase 1 notes
- Graph: 01 -> 02 -> 03 -> 04 -> 05 (serial chain: each runs the full Windows gate; the host runs out of memory when builds overlap). 06 (docs + exclusions, no build) has no dependencies and runs in parallel with 01.
- Wave 1: 01 + 06. Wave 2: 02. Wave 3: 03. Wave 4: 04. Wave 5: 05.
- Scopes: CMakeLists.txt is touched by 01 (PRIVATE_HEADERS: src/HapticState.h), 02 (PUBLIC_HEADERS: include/Sdlx/Haptic.h; SOURCES: src/Haptic.cpp) and 03 (SOURCES: src/HapticEffect.cpp), each through its apply block, serially (safe). Apply anchors: 01 after `src/GPUShaderLoad.h`, 02 after `include/Sdlx/GPUUploader.h` and before `src/Hints.cpp`, 03 before `src/Hints.cpp` (each dry-run against e1bc429; independent lines, so order of application does not matter). 06 is disjoint from 01-05.
- Split rationale: 02 writes the whole public header (both classes declared and documented) plus Haptic's implementation; HapticEffect's out-of-line members are undefined until 03 (nothing calls them before 03, so 02 links). 04 and 05 must not modify library files; a deviation found by their tests is reported (fail) and becomes a revision of 02/03.
- Bootstrap: none. Each building step uses its own fresh build dir C:/Users/John/sb/m11-<id> via `bash tools/build-and-test.sh C:/Users/John/sb/m11-<id>` (reuses the primary checkout's build/_deps). A revision step must use a new id (new build dir), because the test glob has no CONFIGURE_DEPENDS.
- Coverage: the SdlCoverage DoD item passes only after 02 (26 functions, grep in its acceptance), 03 (6 functions incl. SDL_DestroyHapticEffect again) and 06 (deferred line removed) are merged.
- Acceptance counts: 01 expects 5 HapticState tests, 04 expects 18 tests across HapticTest/HapticLifetime/HapticLifetimeSdlBehavior, 05 expects 6 HapticEffectTest tests (counted with ctest -N).
- Contracts: test fixtures init SDL_INIT_HAPTIC (skip on failure) and SDL_Quit in TearDown; virtual joysticks use SDL_JOYSTICK_TYPE_UNKNOWN. HapticEffect reads Haptic's private state_ and owns_ via `friend class HapticEffect;`.
- Untestable headless paths (open success, effect creation, close destroying effects): reviewed by reading in 02/03, not exercised.
- Workers build only on Windows; the phase DoD's check-linux.sh is the first Linux build. Phase DoD (supervisor): re-configure build/ first (new test files); run alone with a long timeout.

## Revisions
<!-- supervisor appends: phase | failed step | revision note | outcome -->
1 | 06 | README Haptic bullet was inserted inside the Sensors bullet (between its first and continuation lines) and one DEVELOPMENT.md line exceeded 120 columns; supervisor corrected both in the worker commit before merge | corrected in flight, merged
