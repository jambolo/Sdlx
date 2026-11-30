# expansion-m12 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: expansion-m12
- current-phase: done
- working-branch: milestone/12-camera
- starting-commit: 2f24586ff831c8b2583410bc76ef6860ee1bafbb
- default-branch: master
- artifacts-dir: docs/

## Phases
| Phase | Status  | Notes |
|------:|---------|-------|
| 1     | complete |       |

## Steps
| id | phase | status | files | commit | tokens | tool_uses | wall_s | retries |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 01 | 1 | done | CMakeLists.txt, docs/expansion-m12-01-report.md, include/Sdlx/Camera.h, src/Camera.cpp, src/Lifetime.cpp, src/Lifetime.h | 32acf500d454 | 57228 | 16 | 405 | 0 |
| 02 | 1 | done | docs/expansion-m12-02-report.md, test/CameraTest.cpp | 8c38f6e4fc8c | 44359 | 19 | 839 | 0 |
| 03 | 1 | done | docs/expansion-m12-03-report.md, test/CameraLifetimeTest.cpp | 9b50a9e7fd9d | 53421 | 32 | 1011 | 0 |
| 04 | 1 | done | AGENTS.md, DEVELOPMENT.md, README.md, docs/expansion-m12-04-report.md, docs/sdl-exclusions.txt | 652f94aa6d19 | 15954 | 6 | 15 | 0 |

### Phase 1 notes
- Graph: 01 -> 02 -> 03 (serial chain: each runs the full Windows gate; the host runs out of memory when builds overlap; 03 depends on 02 only for build serialization, it needs 01's code). 04 (docs + exclusions, apply-only, no build, tier lite) has no dependencies and runs in parallel with 01.
- Wave 1: 01 + 04. Wave 2: 02. Wave 3: 03.
- Scopes are pairwise disjoint. CMakeLists.txt (PUBLIC_HEADERS after include/Sdlx/AudioStream.h, SOURCES after src/AudioStream.cpp) and the kernel endObservation (src/Lifetime.h before the runPendingPreDestroySteps doc comment, src/Lifetime.cpp before its definition) are written verbatim by 01's apply block; dry-run CHECKED 4 operations at e16722e. 04's apply dry-run CHECKED 6 operations at e16722e; its acceptance is the md5 of the four doc files (LF-normalized) from that dry run, so a later change to those files before 04 runs invalidates it (revise 04).
- Bootstrap: none. Each building step uses its own fresh build dir C:/Users/John/sb/em12-<id> via `bash tools/build-and-test.sh C:/Users/John/sb/em12-<id>` (reuses the primary checkout's build/_deps). A revision step must use a new id (new build dir), because the test glob has no CONFIGURE_DEPENDS.
- Test names are pinned in 02 (CameraTest 12 + CameraFrameTest 5 = 17) and 03 (CameraLifetime 5 + CameraLifetimeSdlBehavior 10 = 15); acceptance counts them with ctest -N and checks the non-device tests PASS (7 in 02, 8 in 03) by running the test exe with a gtest filter. Device-gated tests always skip with the dummy driver (brief fact 7).
- 02 and 03 must not modify library files; a library defect or SDL contradiction found by their tests is reported (fail) and becomes a revision of 01.
- Coverage: the SdlCoverage DoD item counts SDL_camera.h as wrapped only after 01 (all 15 functions referenced in src/Camera.cpp, checked in its acceptance) and 04 (deferred line removed) are merged.
- Contracts: test fixtures force `SDL_HINT_CAMERA_DRIVER`="dummy" at SDL_HINT_OVERRIDE before every camera init and skip unless the current driver is dummy; TearDown SDL_Quit.
- Workers build only on Windows; the phase DoD's check-linux.sh is the first Linux (GCC) build. Phase DoD (supervisor): re-configure build/ first (new test files); run gates alone with a long timeout.

## Revisions
<!-- supervisor appends: phase | failed step | revision note | outcome -->
