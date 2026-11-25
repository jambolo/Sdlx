# implementation-m6 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: implementation-m6
- current-phase: done
- working-branch: milestone/6-properties
- starting-commit: 6624aa86a570957a090c4f521966f8256bf82495
- default-branch: master
- artifacts-dir: implementation-artifacts

## Phases
| Phase | Status  | Notes |
|------:|---------|-------|
| 1     | complete | Properties class, Lock, cleanup pointer; SDL_properties.h fully wrapped |
| 2     | complete | Sweep Window/Renderer/Texture/Surface/GPUDevice; documentation; both gates |

## Steps
| id | phase | status | files | commit | tokens | tool_uses | wall_s | retries |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1.1 | 1 | done | CMakeLists.txt, implementation-artifacts/implementation-m6-1.1-report.md, include/Sdlx/Properties.h, src/Properties.cpp, test/PropertiesTest.cpp | df3a1f2382ac | 51752 | 16 | 254 | 0 |
| 1.2 | 1 | done | implementation-artifacts/implementation-m6-1.2-report.md, test/PropertiesTest.cpp | c186eb4c2c66 | 41197 | 9 | 235 | 0 |
| 1.3 | 1 | done | implementation-artifacts/implementation-m6-1.3-report.md, test/PropertiesTest.cpp | e3b842be6e8c | 43535 | 9 | 249 | 0 |
| 2.1 | 2 | done | implementation-artifacts/implementation-m6-2.1-report.md, include/Sdlx/Renderer.h, include/Sdlx/Surface.h, include/Sdlx/Texture.h, test/RendererTest.cpp, test/SurfaceTest.cpp, test/TextureTest.cpp | 4f40c086ca33 | 32478 | 12 | 223 | 0 |
| 2.2 | 2 | done | implementation-artifacts/implementation-m6-2.2-report.md, include/Sdlx/GPUDevice.h, include/Sdlx/Window.h, test/GPUDeviceTest.cpp, test/WindowTest.cpp | e32d84398996 | 42306 | 13 | 421 | 0 |
| 2.3 | 2 | done | CLAUDE.md, DEVELOPMENT.md, README.md, implementation-artifacts/implementation-m6-2.3-report.md | 26eed41a6281 | 22244 | 8 | 38 | 0 |

### Phase 1 notes
- graph: 1.1 -> 1.2 -> 1.3, strictly sequential, one step per wave. All three compile, and the brief forbids concurrent compiling steps (memory hazard). The three steps also share test/PropertiesTest.cpp (and 1.2/1.3 may fix src/Properties.cpp / include/Sdlx/Properties.h), so the overlap is ordered by depends_on, never parallel.
- 1.1: the class (header + source, full contract and Doxygen), the two CMakeLists.txt entries, and test/PropertiesTest.cpp with suites PropertiesTest (ownership) and PropertiesSdlBehavior (SDL tripwires). 1.2: suite PropertiesValues (round trips, P6 conversions, defaults, empty handle / bad names, names(), copyTo, P7 regression). 1.3: suites PropertiesCleanup, PropertiesLock, PropertiesLifetime. All mechanical, standard tier.
- 1.2 and 1.3 carry the header and source in scope only to fix contract non-conformance a test exposes (no public declaration may change; recorded as a deviation). The supervisor should diff those files in 1.2/1.3 commits against the contract; the P7 workaround (getString never calls SDL_GetStringProperty for NUMBER/FLOAT) and the record release before SDL_SetPointerPropertyWithCleanup need a code review, since a double free can pass silently in Release.
- base assertions: 1.2 checks `TEST_F(PropertiesSdlBehavior` in test/PropertiesTest.cpp and `SDL_EnumerateProperties(` in src/Properties.cpp; 1.3 checks `TEST_F(PropertiesValues` in test/PropertiesTest.cpp and `class Lock` in include/Sdlx/Properties.h.
- acceptance thresholds (minimum ctest counts; the steps aim higher): PropertiesTest >= 12, PropertiesSdlBehavior >= 6 (1.1 on); PropertiesValues >= 12 (1.2 on); PropertiesCleanup >= 8, PropertiesLock >= 6, PropertiesLifetime >= 5 (1.3). Each later step re-checks the earlier suites' minimums, so a deleted test there fails. 1.1 also checks the CMakeLists.txt diff vs the starting commit is exactly the two entries at their positions (dry-run: diff is empty at 88978bb, so only the worker's two lines appear). Every step runs the 21-function grep, the full Windows gate in its own tree and Sdlx_PropertiesTest.exe as one process; 1.1 and 1.3 also run the SDL_properties.h coverage check.
- bootstrap: none. Each worker builds its own tree C:/Users/John/sb/m6-<id> with tools/build-and-test.sh, reusing C:/Users/John/Projects/Sdlx/build/_deps sources (each first build compiles SDL3, minutes). Acceptance runs are foreground and must never overlap another build: run step-verify of one step at a time.
- no gate step: the supervisor runs the phase DoD (Windows gate in the primary checkout, coverage, suite checks) with dod-run.sh after merging 1.3; the primary build/ re-runs CMake because CMakeLists.txt changed, which picks up test/PropertiesTest.cpp.
- emergent contracts for phase 2: Sdlx::Properties in include/Sdlx/Properties.h exactly per the brief's API contract (`Properties::borrow(SDL_PropertiesID)`, `get()`, `owns()`, explicit `operator bool`); swept headers add `#include "Properties.h"`. CMakeLists.txt already holds both Properties entries after phase 1.

### Phase 2 notes
- graph: wave 1 = {2.1, 2.3} in parallel (2.3 is Markdown only and builds nothing; scopes disjoint). Wave 2 = {2.2} (depends_on 2.1). 2.1 and 2.2 both compile and run full gates, so they are chained, never concurrent. 2.3 may also run beside 2.2 if it lags; its scope is disjoint from both.
- 2.1: Surface.h (getProperties, converted), Texture.h (properties constructor, getProperties), Renderer.h (constructor, createTexture, getProperties) + their three tests. Renderer::createTexture and the Texture properties constructor change together here. Each swept test gets a test named `PropertiesOutliveABorrowedHandle` (fixed name, checked by acceptance). The tree compiles after 2.1 alone: Window.h/GPUDevice.h still use raw IDs until 2.2.
- 2.2: Window.h and GPUDevice.h + their tests (static_asserts become `!is_constructible_v<X, SDL_PropertiesID>` + `!is_convertible_v<Sdlx::Properties const &, X>`; GPUDeviceWithDeviceTest gains `CreatesADeviceWithProperties` and `PropertiesOutliveABorrowedHandle`, which skip without a GPU driver). 2.2 is the milestone's first Linux gate run: its acceptance runs the Windows gate in C:/Users/John/sb/m6-2.2, then `bash tools/check-linux.sh` from the worktree (WSL tree keyed by worktree path; first run compiles SDL3 there, minutes), sequentially in the foreground. To let it fix GCC-only (-Wpedantic) errors in phase 1 / step 2.1 code, its scope also lists Properties.h/.cpp, PropertiesTest.cpp and the 2.1 files — edits there only for GCC-only errors, recorded as deviations; the supervisor should review any such edit in the 2.2 diff.
- 2.2 base assertion: `Properties +getProperties\(` in include/Sdlx/Renderer.h and `PropertiesOutliveABorrowedHandle` in test/SurfaceTest.cpp.
- 2.2 GPU test sets SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN false in addition to the brief's six shader booleans (the property defaults to true; the fixture's device uses debugMode false) — additive, not a brief deviation.
- 2.3 (lite): verbatim DOC-R1, DOC-C1, DOC-C2, DOC-D1. Acceptance compares md5 of each whole file with `\r` stripped against the result of applying the blocks to the files at dcc3a2a (computed and dry-run from the step file's own embedded text): README.md 3aa2afe6499b905472fc3fe8ca71be0e, CLAUDE.md 8582b806e3eef3f026f3cc0536801c48, DEVELOPMENT.md a32d00081f12cd78c5979f8a5b637d74, CLAUDE.md 59 lines. These hashes assume README/CLAUDE/DEVELOPMENT are unchanged from dcc3a2a when 2.3 bases (no other phase 2 step touches them). Long-line counts after the edits stay 1 for README.md and DEVELOPMENT.md (checked).
- bootstrap: none. Workers build their own trees C:/Users/John/sb/m6-<id> reusing C:/Users/John/Projects/Sdlx/build/_deps sources. step-verify of 2.1 and 2.2 each runs a full Windows gate (2.2 also the Linux gate): never run either concurrently with another build.
- no gate step: the supervisor runs the phase 2 DoD with dod-run.sh after merging all three; the primary build/ rebuilds widely because the swept headers are included by most tests.
- no src/*.cpp of the swept classes is touched: no source calls the changed functions (checked with grep at dcc3a2a).
<!-- decomposer appends one row per step (id | phase | pending | files | blank...) and a
     "Phase <N> notes" paragraph below the table: dependency graph, couplings, bootstrap
     facts, emergent contracts. step-merge.sh fills status, files, commit, and the cost
     columns tokens | tool_uses | wall_s | retries per step -->

## Revisions
<!-- supervisor appends: phase | failed step | revision note | outcome -->
