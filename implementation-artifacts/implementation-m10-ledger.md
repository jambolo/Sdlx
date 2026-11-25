# implementation-m10 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: implementation-m10
- current-phase: done
- working-branch: milestone/10-retrofit-cursor-glcontext
- starting-commit: 2c6a88e55df293169681cb99e9e1942c4397dd47
- default-branch: master
- artifacts-dir: implementation-artifacts

## Phases
| Phase | Status  | Notes |
|------:|---------|-------|
| 1     | complete | 10/10 DoD items pass |
| 2     | complete | 20/20 DoD items pass |

## Steps
| id | phase | status | files | commit | tokens | tool_uses | wall_s | retries |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1.1 | 1 | done | implementation-artifacts/implementation-m10-1.1-report.md, test/LifetimeTest.cpp | 40f0d222761e | 20066 | 6 | 107 | 0 |
| 1.2 | 1 | done | implementation-artifacts/implementation-m10-1.2-report.md, include/Sdlx/Cursor.h, src/Cursor.cpp, test/CursorTest.cpp | 08e944848fcd | 55852 | 17 | 283 | 0 |
| 1.3 | 1 | done | implementation-artifacts/implementation-m10-1.3-report.md, test/CursorTest.cpp | e5af222f4321 | 30591 | 6 | 202 | 0 |
| 2.1 | 2 | done | implementation-artifacts/implementation-m10-2.1-report.md, test/LifetimeTest.cpp | 94bf2e8c81da | 16491 | 5 | 90 | 0 |
| 2.2 | 2 | done | implementation-artifacts/implementation-m10-2.2-report.md, include/Sdlx/GLContext.h, src/GLContext.cpp, test/GLContextTest.cpp | 6f7d88aec0d7 | 56194 | 18 | 309 | 0 |
| 2.3 | 2 | done | implementation-artifacts/implementation-m10-2.3-report.md, test/GLContextTest.cpp | 4808176541ed | 26160 | 7 | 230 | 0 |
| 2.4 | 2 | done | CLAUDE.md, DEVELOPMENT.md, README.md, implementation-artifacts/implementation-m10-2.4-report.md | 87bac11443db | 18109 | 6 | 20 | 0 |

### Phase 1 notes
- graph: 1.1 -> 1.2 -> 1.3, strictly sequential, one step per wave. Every step compiles and the brief forbids concurrent compiling steps (memory hazard); 1.2 and 1.3 also share the Cursor file set. The tripwires (1.1) go first so a false SDL fact (F2-F5) surfaces before wrapper code relies on it.
- 1.1: appends LifetimeSdlBehaviorWindow.VideoQuitFreesCursors and LifetimeSdlBehaviorWindowInit.CursorCreatedWithoutVideoIsOrphanedByVideoInit to test/LifetimeTest.cpp; zero removed lines vs 2c6a88e; targeted build of Sdlx_LifetimeTest only (the phase DoD's Windows gate covers the rest).
- 1.2: contract C1-C17 in Cursor.h/Cursor.cpp, the getCurrent/getDefault rewrites in SetMakesItCurrent and DestroyingTheCurrentCursorRestoresTheDefault, 3 static_asserts (borrow noexcept, getCurrent/getDefault return Cursor), file-scope helper isListed (anonymous namespace), fixture CursorLifetime + 7 tests (EmptyAfterQuit, OldSessionLeavesTheNewSessionAlone, BorrowDoesNotOwn, BorrowedHandleSetsTheCursor, BorrowedHandleEmptiesAfterQuit, BorrowedHandleAfterOwnerDestroys, GetDefaultAndGetCurrentAreBorrowed). Full gate.
- 1.3: helper expectRejected + fixture CursorLifetimeHold + 10 tests (CreatingHoldsVideo, EveryCreatorHoldsVideo, FailedCreationKeepsTheError, MissingBitmapsTakeNoHold, CursorKeepsVideoAfterItsWindow, AdoptedCursorHoldsVideo, BorrowTakesNoHold, StaleHoldQuitsNothing, ReleaseLetsGoOfTheHold, NothingIsCurrentWithoutVideo). Test step; Cursor.h/.cpp in scope only for contract-conformance fixes a test exposes (recorded as deviations) — the supervisor should diff any such change against brief C1-C17. Full gate.
- helpers are split by step on purpose: an unused internal function fails the build (GCC -Wunused-function, MSVC C4505), so isListed lands with its first user (1.2) and expectRejected with its first user (1.3).
- acceptance thresholds (baseline at 2c6a88e from build/: Total 864, CursorTest 4, CursorWithVideoTest 18, LifetimeSdlBehaviorWindow. 11, LifetimeSdlBehaviorWindowInit. 3, 8 static_asserts in CursorTest.cpp, rule-8 grep 2): 1.1 Window. >= 12, WindowInit. >= 4; 1.2 total >= 873, CursorLifetime. >= 7, >= 11 static_asserts, rule-8 grep 0; 1.3 total >= 883, CursorLifetimeHold. >= 10. 1.2/1.3 check no TEST/TEST_F name of test/CursorTest.cpp at 2c6a88e disappeared (comm; dry-run on HEAD: 0 of 22 missing).
- review points (not machine-checkable): C4 hold before the SDL create call and error preservation across hold.reset(); bitmap guards before any hold; adopt-with-hold destroys the cursor before its hold goes when currentSession() is 0; C7 destroys only when owns(); Clear order (hold last); C17 class docs (kinds, reversed rule removed, ", with the video subsystem initialized" dropped from the thread @warning); C5/C6/C9 @warnings.
- bootstrap: none. Workers build their own trees C:/Users/John/sb/m10-<id> reusing C:/Users/John/Projects/Sdlx/build/_deps sources (first build compiles SDL3, minutes). step-verify of 1.2 and 1.3 each runs a full Windows gate, 1.1 a targeted build: never run a step-verify concurrently with another build.
- no gate step: the supervisor runs the phase 1 DoD (Windows gate in the primary checkout) with dod-run.sh after merging 1.3. No CMakeLists.txt change and no new test file, so the primary build/ needs no re-configure.
- emergent contracts for phase 2: Cursor's shape is the model for GLContext (members cursor_/session_/hold_; private ctor (ptr, session, hold) + noexcept adopt helper in Cursor.cpp; borrow via detail::currentSession(); Clear order hold last). test/CursorTest.cpp suites CursorLifetime and CursorLifetimeHold exist (DOC-C2 in CLAUDE.md refers to Cursor's mechanism). test/LifetimeTest.cpp ends with the two cursor tripwires; phase 2 appends GLFunctionsNeedVideo after them.

### Phase 2 notes
- graph: wave 1 = 2.1 (compiles) + 2.4 (docs, builds nothing; the gate rule allows a non-compiling step beside a compiling one); then 2.2 (depends_on 2.1, only to serialize builds); then 2.3 (depends_on 2.2, same file set). Scopes: 2.1 {test/LifetimeTest.cpp}, 2.4 {README.md, CLAUDE.md, DEVELOPMENT.md}, 2.2/2.3 {GLContext.h, GLContext.cpp, GLContextTest.cpp} — 2.1 and 2.4 disjoint; 2.2 and 2.3 never run together.
- 2.1: appends LifetimeSdlBehaviorWindowInit.GLFunctionsNeedVideo; zero removed lines vs 2c6a88e; targeted build of Sdlx_LifetimeTest only.
- 2.2: contract G1-G17, the five raw-pointer rewrites, 3 static_asserts, fixture GLContextLifetimeHold + 4 tests (EmptyWindowTakesNoHold, FailedContextLetsGoOfTheHold, NothingIsCurrentWithoutVideo, NullHandlesMakeNoSdlCall). Full gate + SDL_VIDEO_DRIVER=windows run (GLContextWithContextTest.* + GLContextLifetimeHold.* must run, none skipped).
- 2.3: fixture GLContextLifetime + 9 tests (EmptyAfterQuit, OldSessionLeavesTheNewSessionAlone, ContextHoldsVideo, WindowDestroyedFirst, BorrowDoesNotOwn, BorrowedHandleEmptiesAfterQuit, GetCurrentIsBorrowed, GetCurrentWindowIsBorrowed, StaleHoldQuitsNothing). Test step; GLContext.h/.cpp in scope only for contract-conformance fixes (deviations) — diff any such change against brief G1-G17. Full gate + windows run: GLContextLifetime* skipped 0, ran >= 13 (9 + 4; the phase DoD needs 12+).
- 2.4 (lite): the step file itself carries blocks R1/C1/C2/D1 between `    >>> X` / `    <<< X` marker lines; its script extracts them from implementation-artifacts/implementation-m10-2.4.md in the worktree and splices with gawk BINMODE=3 (CRLF kept). Acceptance = LF-normalized line counts (139 61 533), md5s computed from a scratch replica of HEAD (README fe3a4426..., CLAUDE 07bc4210..., DEVELOPMENT 7b9fa3fa...) and the >120-column count 2. The md5s are valid only while nothing else changes these three files; no other phase-2 step touches them. Dry-run of the exact script against a CRLF replica reproduced all values.
- environment: the windows-driver runs (2.2, 2.3 acceptance and the phase DoD) need an interactive desktop session; hidden windows, ~1 s per GL test. GL lifetime tests skip in the plain Windows gate (no EGL) and run in WSL (check-linux.sh, phase DoD only) — a GCC-only failure surfaces there and goes back as a revision of 2.2 or 2.3.
- acceptance thresholds (build/ at HEAD 806b0c1: Total 883, GLContextTest 3, GLContextWithVideoTest 2, GLContextWithContextTest 11, LifetimeSdlBehaviorWindowInit. 4, 8 static_asserts in GLContextTest.cpp, rule-8 context_ grep 1): 2.1 WindowInit. >= 5; 2.2 total >= 888, GLContextLifetimeHold. >= 4, >= 11 static_asserts, combined cursor|context rule-8 grep 0; 2.3 total >= 897, GLContextLifetime. >= 9.
- bootstrap: none. Workers build their own trees C:/Users/John/sb/m10-<id> reusing C:/Users/John/Projects/Sdlx/build/_deps sources. step-verify of 2.2 and 2.3 runs a full Windows gate, 2.1 a targeted build; never run a step-verify concurrently with another build (2.4's step-verify builds nothing and may run any time).
- no gate step: the supervisor runs the phase 2 DoD (Windows gate, Linux gate, windows-driver runs, in sequence, foreground) with dod-run.sh after merging all four.
<!-- decomposer appends one row per step (id | phase | pending | files | blank...) and a
     "Phase <N> notes" paragraph below the table: dependency graph, couplings, bootstrap
     facts, emergent contracts. step-merge.sh fills status, files, commit, and the cost
     columns tokens | tool_uses | wall_s | retries per step -->

## Revisions
<!-- supervisor appends: phase | failed step | revision note | outcome -->
