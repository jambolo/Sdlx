# implementation-m8 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: implementation-m8
- current-phase: done
- working-branch: milestone/8-retrofit-window
- starting-commit: 69c420f50b6fe7c8b0572660aa90e152265e897e
- default-branch: master
- artifacts-dir: implementation-artifacts

## Phases
| Phase | Status  | Notes |
|------:|---------|-------|
| 1     | complete |       |
| 2     | complete |       |

## Steps
| id | phase | status | files | commit | tokens | tool_uses | wall_s | retries |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1.1 | 1 | done | implementation-artifacts/implementation-m8-1.1-report.md, test/LifetimeTest.cpp | e24b88ebe7c0 | 23886 | 6 | 110 | 0 |
| 1.2 | 1 | done | implementation-artifacts/implementation-m8-1.2-report.md, include/Sdlx/Window.h, src/Window.cpp, test/WindowTest.cpp | 5b13d5251668 | 58906 | 21 | 290 | 0 |
| 1.3 | 1 | done | implementation-artifacts/implementation-m8-1.3-report.md, include/Sdlx/Window.h, src/Window.cpp, test/WindowTest.cpp | 6cfb929273fd | 39751 | 20 | 263 | 0 |
| 1.4 | 1 | done | implementation-artifacts/implementation-m8-1.4-report.md, test/WindowTest.cpp | 212744b0b668 | 26433 | 8 | 195 | 0 |
| 2.1 | 2 | done | implementation-artifacts/implementation-m8-2.1-report.md, include/Sdlx/Event.h, test/EventTest.cpp | a6d35ea84367 | 27232 | 12 | 193 | 0 |
| 2.2 | 2 | done | CLAUDE.md, DEVELOPMENT.md, README.md, implementation-artifacts/implementation-m8-2.2-report.md | 7d1e87678f5c | 18321 | 7 | 30 | 0 |

### Phase 1 notes
- graph: 1.1 -> 1.2 -> 1.3 -> 1.4, strictly sequential, one step per wave. Every step compiles and the brief forbids concurrent compiling steps (memory hazard); 1.2-1.4 also share the Window file set. The tripwires (1.1) go first so a false SDL fact (W3, W5, W7, W9) surfaces before any wrapper code relies on it.
- 1.1: appends 4 TEST_F(LifetimeSdlBehaviorWindow) tests (WindowSurfaceReplacedAtNextGetAfterResize, DestroyWindowSurfaceKillsSurfaceBlock, GrandchildrenDestroyedDeepestFirst, GetWindowFromEvent) and fixture LifetimeSdlBehaviorWindowInit (CreateWindowInitializesVideoUnbalanced) to test/LifetimeTest.cpp; zero removed lines vs 69c420f; targeted build of Sdlx_LifetimeTest only. The grandchild test reuses fixture members windowRecord/childRecord/rendererRecord (names "P"/"C"/"G") so no local record can dangle into TearDown's SDL_Quit.
- 1.2: W1-W15, W16 without pre-destroy steps (private `void destroy() noexcept` in src/Window.cpp: owner -> SDL_DestroyWindow(get()) then clear; others clear with no SDL call), full W17 docs (already describing pre-destroy steps), rewrites of WindowTest.AccessorsFailWithoutAWindow and WindowWithVideoTest.Surface, `static_assert(noexcept(Window::borrow(nullptr)));`, fixture WindowLifetime + 7 tests (ChildCascade, DeadOwnerFailsLikeEmpty, BorrowObservesWithoutOwning, BorrowedHandleEmptiesWhenOwnerDestroys, BorrowedHandleEmptiesAfterQuit, GetParentIsBorrowed, OwnerAfterQuitIsEmpty). Full gate.
- 1.3: W16 steps 1-2 (descendant pass via detail::takeArray(SDL_GetWindows) + SDL_GetWindowParent walk, deepest first, SDL_HasProperty(STATE_PROPERTY) guard, bad_alloc caught; then own steps) + 13 WindowLifetime tests (4 pre-destroy paths, DescendantStepsRunFirst, DestroyingAChildRunsItsSubtreeOnly, ReleaseKeepsStepsUnrun, SurfaceIsBorrowed, SurfaceEmptiesWhenReplacedAfterResize, SurfaceEmptiesOnDestroySurface, SurfaceEmptiesWithWindow, ChildSurfaceEmptiesWithParent, SurfaceEmptiesAfterQuit). Full gate.
- 1.4: fixture WindowLifetimeHold + 9 tests (W4/W5/W6 hold behavior, stale hold, Library runs steps). Test step; Window.h/Window.cpp in scope only for contract-conformance fixes a test exposes (recorded as a deviation) — the supervisor should diff any 1.4 change to them against brief W1-W17. Full gate.
- acceptance thresholds (baseline at 69c420f from build/: Total 783, WindowTest 3, WindowWithVideoTest 18, LifetimeSdlBehaviorWindow 5, ^Lifetime 79): 1.1 LifetimeSdlBehaviorWindow >= 9, LifetimeSdlBehaviorWindowInit >= 1; 1.2 total >= 795, WindowLifetime >= 7; 1.3 total >= 808, WindowLifetime >= 20; 1.4 total >= 817, WindowLifetimeHold >= 9. 1.2-1.4 check that no TEST/TEST_F name of test/WindowTest.cpp present at 69c420f disappeared (comm; dry-run on HEAD: 0 of 21 names missing) and the DoD rule-8 grep count is 0; 1.2 checks >= 10 static_asserts (9 at the start).
- review points (not machine-checkable): 1.2 W4 error preservation across the hold's release after a failed create (no exception may escape); W5 destroys the adopted window before its local hold goes on failure; W17 docs (class doc kinds, removed "Destroy or release" warnings, release @warning); W11 reset keeps the same owned window. 1.3 the descendant pass never installs a block on a window without one; destroy re-checks get() after the steps.
- bootstrap: none. Workers build their own trees C:/Users/John/sb/m8-<id> reusing C:/Users/John/Projects/Sdlx/build/_deps sources (first build compiles SDL3, minutes). step-verify of 1.2-1.4 each runs a full Windows gate and 1.1 a targeted build: never run a step-verify concurrently with another build.
- no gate step: the supervisor runs the phase 1 DoD (Windows gate in the primary checkout) with dod-run.sh after merging 1.4. No CMakeLists.txt change and no new test file, so the primary build/ needs no re-configure.
- emergent contracts for phase 2: `[[nodiscard]] static Window borrow(SDL_Window *) noexcept` (empty for nullptr, no SDL call, never initializes video) is what Event::getWindow returns; Window.h never includes Event.h; Window members window_, state_, hold_ and private `void destroy() noexcept` in src/Window.cpp.

### Phase 2 notes
- graph: 2.1 and 2.2 run in parallel in one wave (both depends_on []); scopes disjoint. 2.1 compiles (full Windows gate in C:/Users/John/sb/m8-2.1); 2.2 builds nothing (brief GATE RULE allows a doc step beside a compiling step). 2.2's step-verify builds nothing and may run anytime; 2.1's step-verify runs a full Windows gate: no other build at the same time.
- 2.1: Event.h gains `#include "Window.h"` and inline `Window getWindow() const { return Window::borrow(SDL_GetWindowFromEvent(&event_)); }` (src/Event.cpp NOT in scope: inline definition); EventTest.NoWindow rewritten (EXPECT_FALSE + SDL_WasInit(VIDEO)==0u); fixture EventWindow + 3 tests (WindowEventGivesBorrowedWindow, KeyEventGivesItsWindow, ZeroWindowIdGivesEmptyWindow). Acceptance: greps of the phase DoD, no TEST name of test/EventTest.cpp at 69c420f lost, static_assert count not reduced, full gate, total >= 820 (817 after phase 1), EventWindow >= 3, Sdlx_EventTest as one process.
- 2.2: lite. Applies DOC-R1/C1/D1 by a script embedded in the step file (between `    APPLY-BEGIN`/`    APPLY-END`) that extracts the blocks byte-exact from implementation-m8-brief.md, checks anchors, writes CRLF; refuses a second run. Acceptance dry-run against copies of the current files: md5 of README lines 25-27 / CLAUDE line 39 / DEVELOPMENT lines 52-56 equal the brief blocks' md5s; line counts README 128->131, CLAUDE 60->61, DEVELOPMENT 527->529; >120-column lines in DEVELOPMENT+README stay 2. Couples to the brief text: an amendment of DOC-R1/C1/D1 requires re-computing those md5s (revise 2.2).
- Linux gate: not run by any step (a fresh worktree path means a fresh WSL build tree compiling SDL3, which risks the 10-minute tool timeout); the supervisor runs it in the phase DoD after merging both steps. A GCC-only warning there is a revision of 2.1.
- bootstrap: none. No CMakeLists.txt change, no new test file: the primary build/ needs no re-configure.
- no gate step.
<!-- decomposer appends one row per step (id | phase | pending | files | blank...) and a
     "Phase <N> notes" paragraph below the table: dependency graph, couplings, bootstrap
     facts, emergent contracts. step-merge.sh fills status, files, commit, and the cost
     columns tokens | tool_uses | wall_s | retries per step -->

## Revisions
<!-- supervisor appends: phase | failed step | revision note | outcome -->
