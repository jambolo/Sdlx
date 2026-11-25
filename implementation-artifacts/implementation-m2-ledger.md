# implementation-m2 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: implementation-m2
- current-phase: done
- working-branch: milestone/2-lifetime-kernel
- starting-commit: d9b8c14b28a12c16d51039cb79bb7e6d1aa693f4
- default-branch: master
- artifacts-dir: implementation-artifacts

## Phases
| Phase | Status  | Notes |
|------:|---------|-------|
| 1     | complete | SDL behavior tripwire |
| 2     | complete | Kernel |
| 3     | complete | Documentation and final gate |

## Steps
| id | phase | status | files | commit | tokens | tool_uses | wall_s | retries |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| p1-1 | 1 | done | implementation-artifacts/implementation-m2-p1-1-report.md, test/LifetimeTest.cpp | 7698b2f960b3 | 32285 | 7 | 135 | 0 |
| p1-2 | 1 | done | implementation-artifacts/implementation-m2-p1-2-report.md, test/LifetimeTest.cpp | bdb9683600b0 | 38278 | 13 | 151 | 0 |
| p2-1 | 2 | done | CMakeLists.txt, implementation-artifacts/implementation-m2-p2-1-report.md, include/Sdlx/Lifetime.h, src/Lifetime.cpp, test/LifetimeTest.cpp | e994f6588819 | 44312 | 14 | 204 | 0 |
| p2-2 | 2 | done | implementation-artifacts/implementation-m2-p2-2-report.md, include/Sdlx/Lifetime.h, src/Lifetime.cpp, test/LifetimeTest.cpp | 110bec4f50d3 | 40232 | 14 | 168 | 0 |
| p2-3 | 2 | done | implementation-artifacts/implementation-m2-p2-3-report.md, include/Sdlx/Lifetime.h, test/LifetimeTest.cpp | 1735a09d89c0 | 31301 | 11 | 134 | 0 |
| p3-1 | 3 | done | CLAUDE.md, implementation-artifacts/implementation-m2-p3-1-report.md | 68cadc69a7ed | 24970 | 11 | 41 | 0 |
| p3-2 | 3 | done | DEVELOPMENT.md, implementation-artifacts/implementation-m2-p3-2-report.md | db20072b90d7 | 25233 | 10 | 47 | 0 |
<!-- decomposer appends one row per step (id | phase | pending | files | blank...) and a
     "Phase <N> notes" paragraph below the table: dependency graph, couplings, bootstrap
     facts, emergent contracts. step-merge.sh fills status, files, commit, and the cost
     columns tokens | tool_uses | wall_s | retries per step -->

### Phase 1 notes
- graph: p1-1 → p1-2 (strictly sequential; both write test/LifetimeTest.cpp). No parallelism possible: the phase has one file. Split in two so a finding in properties/quit/subsystem (p1-1) surfaces separately from render/window (p1-2) and each worker turn budget stays small.
- p1-1: suites LifetimeSdlBehaviorProperties, LifetimeSdlBehaviorQuit, LifetimeSdlBehaviorSubsystem (P1-P7, Q1-Q3). p1-2: LifetimeSdlBehaviorRender, LifetimeSdlBehaviorWindow incl. DummyDriverParentAtCreation (R1, R2, W1, W2, Q1 window-before-global, W3).
- bootstrap: none for the supervisor. Each worker configures its own fresh build tree C:/Users/John/sb/m2-<step id> (preset ci, FETCHCONTENT_SOURCE_DIR_* from C:/Users/John/Projects/Sdlx/build/_deps; first build compiles SDL3, minutes). Each step's acceptance_cmd reuses that tree (configures only if CMakeCache.txt is missing): do not delete it before step-verify.sh. Never run a worker build and step-verify / the phase DoD at the same time (memory).
- acceptance limits: Windows/MSVC only. GCC-only warnings and Linux behavior surface first in the phase DoD (tools/check-linux.sh). Both steps reject skipped tests (`[  SKIPPED ]` in exe output).
- findings: a worker `status: fail` because SDL contradicts a stated fact (P1-P7, Q1-Q4, R1-R2, W1-W2) is a finding, not a step bug: escalate needs-human, do not revise the assertion. W3 is answered either way.
- emergent contracts for later phases: test/LifetimeTest.cpp anonymous-namespace helpers `struct CleanupRecord { std::string name; std::vector<std::string> *order; int count; std::thread::id thread; }`, `void SDLCALL recordCleanup(void *userdata, void *)`, `bool observe(SDL_PropertiesID props, CleanupRecord *record, char const *name = "test.observed")`; every suite is a fixture whose TearDown calls SDL_Quit and whose cleanup-written state is fixture members. The W3 answer is the one-line `//` comment directly above `TEST_F(LifetimeSdlBehaviorWindow, DummyDriverParentAtCreation)` (also in the p1-2 report `changes`); phase 3 documents that, not the brief's prediction.

### Phase 2 notes
- graph: p2-1 → p2-2 → p2-3 (strictly sequential; all write include/Sdlx/Lifetime.h, src/Lifetime.cpp, test/LifetimeTest.cpp). No parallelism possible. Split by component so each worker implements and tests one piece: p2-1 session number + deferred releases + ObjectState + the two CMakeLists.txt entries (suites LifetimeSession*, LifetimeObjectState*); p2-2 SubsystemHold incl. rule-7 namespace-scope hold (LifetimeSubsystemHold*); p2-3 header-only Shared<T> (LifetimeShare*). p2-2/p2-3 may fix kernel bugs in Lifetime.h/.cpp within the contract (reported as deviations).
- bootstrap: none for the supervisor. Each worker configures its own fresh build tree C:/Users/John/sb/m2-<step id> (preset ci, FETCHCONTENT_SOURCE_DIR_* from C:/Users/John/Projects/Sdlx/build/_deps; first build compiles SDL3, minutes). acceptance_cmd reuses that tree (configures only if CMakeCache.txt is missing): do not delete it before step-verify.sh. Never run a worker build and step-verify / the phase DoD at the same time (memory).
- acceptance limits: Windows/MSVC only. Each step builds Sdlx_LifetimeTest and Sdlx_verify_interface_header_sets, runs ^Lifetime tests per process and as one process, rejects SKIPPED, checks no line of test/LifetimeTest.cpp is removed vs 6ea00c5 (phase 1 tests intact), and that the CMakeLists.txt diff vs 6ea00c5 is exactly the two entries. GCC-only warnings, Linux behavior and the full suite surface first in the phase DoD (build-and-test.sh, check-linux.sh); CMakeLists.txt changed, so the primary build/ and WSL trees re-configure by themselves.
- design guidance projected into steps (not contract): deferred list = lock-free intrusive stack of StateHolder nodes (the state property's value); kernel subsystem mutex = leaked std::recursive_mutex; per-flag table = leaked std::array<std::weak_ptr<FlagBlock>, 8>; SubsystemHold holds a std::shared_ptr to an opaque state struct defined in Lifetime.cpp; Shared<T> = intrusive block with atomic count and atomic released flag.
- emergent contracts for later phases: the names in the brief's Required kernel contract, as declared in include/Sdlx/Lifetime.h. Phase 3 documents facts from the merged header/tests.

### Phase 3 notes
- graph: p3-1 (CLAUDE.md) and p3-2 (DEVELOPMENT.md) run in parallel; disjoint scopes, no depends_on. Both tier lite: the doc text is given verbatim and each acceptance is an md5 of the whole file with  stripped (p3-1 f0bf0df2853a7c75804f344529a3e88e / 56 lines; p3-2 8f633a073b73db565f87dbd6a327b05b / 325 lines), computed against CLAUDE.md and DEVELOPMENT.md at 80f3fd8 (unchanged since d9b8c14). Any intervening edit to either file invalidates the md5: revise the step, do not hand-fix.
- facts documented: W3 answer from the comment above TEST_F(LifetimeSdlBehaviorWindow, DummyDriverParentAtCreation) in test/LifetimeTest.cpp (dummy accepts SDL_PROP_WINDOW_CREATE_PARENT_POINTER at creation, child linked and destroyed with its parent; SDL_SetWindowParent fails), not the brief prediction; kernel names as declared in include/Sdlx/Lifetime.h.
- bootstrap: none; no worker builds. No gate step: the phase DoD (build-and-test.sh, then check-linux.sh; never concurrently) is run by the supervisor after both merges. DEVELOPMENT.md already had one >120-column line (Documentation section) before this phase; not touched.
- emergent contracts: none (milestone end).

## Revisions
<!-- supervisor appends: phase | failed step | revision note | outcome -->
