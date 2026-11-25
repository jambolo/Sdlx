# implementation-m9 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: implementation-m9
- current-phase: done
- working-branch: milestone/9-retrofit-renderer-texture
- starting-commit: 8c9844519a06d8c62cde9047c24c54598619793b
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
| 1.1 | 1 | done | implementation-artifacts/implementation-m9-1.1-report.md, test/LifetimeTest.cpp | ee62b5cf14bf | 25410 | 6 | 119 | 0 |
| 1.2 | 1 | done | implementation-artifacts/implementation-m9-1.2-report.md, include/Sdlx/Renderer.h, src/Renderer.cpp, test/RendererTest.cpp | fd24a128175c | 66518 | 20 | 285 | 0 |
| 1.3 | 1 | done | implementation-artifacts/implementation-m9-1.3-report.md, test/RendererTest.cpp | c9b796f352ab | 27703 | 8 | 201 | 0 |
| 1.4 | 1 | done | implementation-artifacts/implementation-m9-1.4-report.md, test/RendererTest.cpp | 78327845fcbe | 29296 | 9 | 235 | 0 |
| 2.1 | 2 | done | implementation-artifacts/implementation-m9-2.1-report.md, include/Sdlx/Renderer.h, include/Sdlx/Texture.h, src/Texture.cpp, test/PaletteTest.cpp, test/RendererTest.cpp, test/TextureTest.cpp | f990842de40f | 63788 | 31 | 325 | 0 |
| 2.2 | 2 | done | implementation-artifacts/implementation-m9-2.2-report.md, test/TextureTest.cpp | aca1d70ab201 | 106153 | 42 | 777 | 1 |
| 2.3 | 2 | done | CLAUDE.md, DEVELOPMENT.md, README.md, implementation-artifacts/implementation-m9-2.3-report.md | aa012fe272f8 | 20831 | 8 | 22 | 0 |

### Phase 1 notes
- graph: 1.1 -> 1.2 -> 1.3 -> 1.4, strictly sequential, one step per wave. Every step compiles and the brief forbids concurrent compiling steps (memory hazard); 1.2-1.4 also share the Renderer file set. The tripwires (1.1) go first so a false SDL fact (S1, S5, S7, S8, S9) surfaces before wrapper code relies on it.
- 1.1: appends 6 tripwires to test/LifetimeTest.cpp (LifetimeSdlBehaviorRender: SoftwareRendererAddsNoSurfaceReference, RenderTargetAndTextureRendererAddNoReference; LifetimeSdlBehaviorWindow: HalfDestroyedRendererFailsUntilDestroyFreesIt, VideoQuitDestroysSoftwareRenderer; LifetimeSdlBehaviorWindowInit: CreateWindowAndRendererInitializesVideoUnbalanced, SoftwareRendererNeedsNoVideo); zero removed lines vs 8c98445; targeted build of Sdlx_LifetimeTest only.
- 1.2: R1-R13, R15-R17, R19 (createTexture passes get() to the raw Texture constructors; getTarget stays SDL_Texture * until phase 2), the five getWindow rewrites in test/RendererTest.cpp, `static_assert(noexcept(Renderer::borrow(nullptr)));`, fixture RendererLifetime (helpers expectFreed/expectHalfDestroyed/child-window maker) + 8 tests (WindowDestroyedFirst, ReleaseFreesTheLeftover, MoveAssignmentFreesTheLeftover, DestructorFreesTheLeftover, ChildCascade, RendererDestroyedFirst, DeadRendererFailsLikeEmpty, BorrowObservesWithoutOwning). Full gate.
- 1.3: 9 more RendererLifetime tests (BorrowedHandleEmptiesWhenOwnerDestroys, BorrowedHandleEmptiesWithWindow, BorrowOfHalfDestroyedIsEmpty, GetWindowIsBorrowed, AdoptingHalfDestroyedFreesIt, SoftwareRendererDiesWithVideo, EmptyAfterQuit, SoftwareRendererHoldsItsSurface, SurfaceShareFollowsTheSurfaceKind). Test step. Full gate.
- 1.4: fixture RendererLifetimeHold + 8 tests (WindowRendererHoldsVideo, SoftwareRendererTakesNoHold, CreateWithWindowIsBalanced, CreateWithWindowFailsWithoutVideo, CreateWithWindowFailureKeepsTheError, AdoptedWindowRendererHoldsVideo, StaleHoldQuitsNothing, BorrowTakesNoHold). Test step. Full gate.
- 1.3 and 1.4 have Renderer.h/Renderer.cpp in scope only for contract-conformance fixes a test exposes (recorded as deviations): the supervisor should diff any such change against brief R1-R19.
- acceptance thresholds (baseline at 8c98445 from build/: Total 820, RendererTest 3, RendererWithSurfaceTest 24, RendererWithWindowTest 4, LifetimeSdlBehaviorRender 2, LifetimeSdlBehaviorWindow. 9, LifetimeSdlBehaviorWindowInit 1): 1.1 Render >= 4, Window. >= 11, WindowInit >= 3; 1.2 total >= 834, RendererLifetime >= 8; 1.3 total >= 843, RendererLifetime >= 17; 1.4 total >= 851, RendererLifetimeHold >= 8. 1.2-1.4 check that no TEST/TEST_F name of test/RendererTest.cpp at 8c98445 disappeared (comm; dry-run on HEAD: 0 of 31 missing), >= 12 static_asserts (11 at start), and the DoD rule-8 grep count 0 (60 at start).
- review points (not machine-checkable): 1.2 R15 error preservation across the hold's release (no exception may escape); R5 destroys an adopted renderer before its local hold goes on failure; R12 Leftover comment and order (destroy call, then surface_, hold_ last); R19 docs (kinds, removed reversed rule and surface @warning, release @warning).
- bootstrap: none. Workers build their own trees C:/Users/John/sb/m9-<id> reusing C:/Users/John/Projects/Sdlx/build/_deps sources (first build compiles SDL3, minutes). step-verify of 1.2-1.4 each runs a full Windows gate and 1.1 a targeted build: never run a step-verify concurrently with another build.
- no gate step: the supervisor runs the phase 1 DoD (Windows gate in the primary checkout) with dod-run.sh after merging 1.4. No CMakeLists.txt change and no new test file, so the primary build/ needs no re-configure.
- emergent contracts for phase 2: `[[nodiscard]] static Renderer borrow(SDL_Renderer *) noexcept` (empty for nullptr, no SDL call; never holds video or the surface) is what Texture::getRenderer returns; Renderer members renderer_, state_, hold_, surface_, owner_; createTexture x3 currently `Texture(get(), ...)` (phase 2 switches to `Texture(*this, ...)`); `SDL_Texture *getTarget() const` still raw (phase 2 R18); RendererTest.cpp has fixtures RendererLifetime (Subsystem video_) and RendererLifetimeHold, and the CreatesAndDrawsTextures/RenderTarget raw assertions are untouched for phase 2.

### Phase 2 notes
- graph: wave 1 = {2.1, 2.3} in parallel (disjoint scopes; 2.3 builds nothing, so it may run beside the compiling 2.1 under the GATE RULE); wave 2 = {2.2} (depends_on 2.1). 2.1 and 2.2 both compile and share test/TextureTest.cpp + the Texture/Renderer files: strictly sequential, never two builds at once.
- 2.1: the whole API change in one step (T1-T16, L0-L7, R14, R18 + Texture/Lock docs) plus the rewrites of existing tests in TextureTest.cpp (6 constructor sites via `Sdlx::Renderer::borrow(renderer_)`, getRenderer/surface assertions, 3 new static_asserts -> >= 17), RendererTest.cpp (CreatesAndDrawsTextures, RenderTarget) and PaletteTest.cpp (two tests, Sdlx::Renderer instead of raw). It cannot be split: removing the raw-renderer constructors breaks all three test executables at once. Full Windows gate. Thresholds: total >= 851 (baseline after phase 1, primary build/), ^Texture >= 29, ^Palette >= 30, ^Renderer >= 56; no TEST name lost vs 8c98445 in the three files (dry-run on HEAD: 0); combined rule-8 grep 0 (22 at HEAD, all texture_).
- 2.2: test step; TextureLifetime (10 tests, no video, member `Surface target_{8, 8, ...}`) + TextureLifetimeWindow (3 tests, dummy video, makeChild helper) appended to test/TextureTest.cpp. Texture/Renderer files in scope only for contract-conformance fixes (recorded as deviations: supervisor diffs them against brief T1-T16/L1-L7/R14/R18). Thresholds: total >= 864, TextureLifetime. >= 10, TextureLifetimeWindow. >= 3. Full Windows gate.
- 2.3: lite; applies DOC-R1, DOC-C1, DOC-C2, DOC-D1 with a script that extracts the blocks from the step file itself (marker lines) and rewrites the three files with CRLF. Acceptance = LF-normalized md5 + line count of each file (dry-run against HEAD in a scratch replica: README.md 135 93e65aa9..., CLAUDE.md 61 b5984c1a..., DEVELOPMENT.md 531 040c9942..., 2 long lines) — so the base files must equal HEAD at decomposition (nothing else in phase 2 touches them).
- review points (not machine-checkable): 2.1 Texture.h/Lock docs (L7: removed reversed rule and "The Texture must keep its SDL_Texture..." line; residual @warnings); T4 destroys an adopted texture whose renderer state cannot be found; L1 sets texture_ only on success; Renderer::getTarget doc.
- Linux gate: no step runs tools/check-linux.sh; the supervisor's phase DoD runs it after the Windows gate (one at a time). A GCC-only warning there is a revision of the step that introduced the code (2.1 for library/rewrite code, 2.2 for TextureLifetime*).
- bootstrap: none. Workers build their own trees C:/Users/John/sb/m9-<id> reusing C:/Users/John/Projects/Sdlx/build/_deps. No CMakeLists.txt change and no new test file, so the primary build/ needs no re-configure.
<!-- decomposer appends one row per step (id | phase | pending | files | blank...) and a
     "Phase <N> notes" paragraph below the table: dependency graph, couplings, bootstrap
     facts, emergent contracts. step-merge.sh fills status, files, commit, and the cost
     columns tokens | tool_uses | wall_s | retries per step -->

## Revisions
<!-- supervisor appends: phase | failed step | revision note | outcome -->
| 2 | 2.1 | acceptance regex `Texture\(get\(\)` on Renderer.h also matches existing `SDL_RenderTexture(get(), ...)` in drawTexture, so honest work cannot satisfy it | corrected in flight: pattern now `(^|[^r])Texture\(get\(\)`; the worker run was otherwise complete (full gate passed with only that alternative removed), so it is verified as is, not rebuilt by a second worker | corrected; step-verify PASS (full gate), merged as f990842. The worker report records status: fail from the original acceptance defect |
| 2 | 2.2 | worker hung: TextureLifetime.EmptyAfterQuit does SDL_Quit with a live software renderer while video was never initialized; SDL leaves the renderer in SDL_renderers (magic gone, DestroyRenderer returns early) and the next SDL_VideoQuit in the process (TextureLifetimeWindow TearDown) spins in SDL_QuitRender. Step spec defect, SDL behavior, no wrapper fault | corrected in flight: EmptyAfterQuit initializes dummy video first (as RendererLifetime.EmptyAfterQuit does through its fixture); retry 1 | retry passed step-verify (full gate), merged |
