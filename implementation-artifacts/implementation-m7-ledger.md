# implementation-m7 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: implementation-m7
- current-phase: done
- working-branch: milestone/7-retrofit-surface
- starting-commit: 7e3817ca7cf2e246f870297ca1fb0504e4a759c7
- default-branch: master
- artifacts-dir: implementation-artifacts

## Phases
| Phase | Status  | Notes |
|------:|---------|-------|
| 1     | complete | Surface handle forms (owner/share/borrow, session check), Palette check, SDL surface tripwires |
| 2     | complete | Surface::Lock share, alternate images, palette params, COPY_PIXELS constructor; docs; both gates |

## Steps
| id | phase | status | files | commit | tokens | tool_uses | wall_s | retries |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1.1 | 1 | done | implementation-artifacts/implementation-m7-1.1-report.md, test/LifetimeTest.cpp | 76714708e6b8 | 21627 | 6 | 95 | 0 |
| 1.2 | 1 | done | implementation-artifacts/implementation-m7-1.2-report.md, include/Sdlx/Palette.h, src/Palette.cpp, test/PaletteTest.cpp | 8100014387cc | 30596 | 14 | 270 | 0 |
| 1.3 | 1 | done | implementation-artifacts/implementation-m7-1.3-report.md, include/Sdlx/Surface.h, src/Surface.cpp, test/SurfaceTest.cpp | 9da0a7eb1a15 | 56015 | 19 | 265 | 0 |
| 1.4 | 1 | done | implementation-artifacts/implementation-m7-1.4-report.md, test/SurfaceTest.cpp | f7bf89f8fc79 | 25064 | 8 | 194 | 0 |
| 2.1 | 2 | done | CLAUDE.md, DEVELOPMENT.md, README.md, implementation-artifacts/implementation-m7-2.1-report.md | 89cd206506ab | 20113 | 7 | 28 | 0 |
| 2.2 | 2 | done | implementation-artifacts/implementation-m7-2.2-report.md, include/Sdlx/Surface.h, src/Surface.cpp, test/SurfaceTest.cpp | afe2aa3aa387 | 56850 | 27 | 218 | 0 |
| 2.3 | 2 | done | implementation-artifacts/implementation-m7-2.3-report.md, include/Sdlx/Surface.h, src/Surface.cpp, test/SurfaceTest.cpp | f71fc7c81296 | 33929 | 15 | 286 | 0 |
| 2.4 | 2 | done | implementation-artifacts/implementation-m7-2.4-report.md, include/Sdlx/Surface.h, src/Surface.cpp, test/SurfaceTest.cpp | 94de9d094193 | 35963 | 23 | 241 | 0 |

### Phase 1 notes
- graph: 1.1 -> 1.2 -> 1.3 -> 1.4, strictly sequential, one step per wave. Every step compiles and the brief forbids concurrent compiling steps (memory hazard), so no parallelism; 1.3 and 1.4 also share the Surface file set. The chain order puts the SDL tripwires (1.1) first, so a false SDL fact (S2-S5) surfaces before any wrapper code relies on it.
- 1.1: fixtures LifetimeSdlBehaviorSurface (>= 5 tests) and LifetimeSdlBehaviorSurfaceWindow (>= 3) appended to test/LifetimeTest.cpp; targeted build of Sdlx_LifetimeTest only (nothing else is affected). 1.2: Palette rule-8 get() routing + the verbatim doc paragraph (md5 of the anchor line + 4 following lines, `\r` stripped: 4b65ccd7d8f01de3360891f53f5548fe, dry-run against a simulated insertion) + PaletteLifetime (>= 3); full gate. 1.3: Surface B1-B17 core + static_asserts + SurfaceLifetime share/borrow tests (>= 4); full gate. 1.4: remaining SurfaceLifetime tests (cumulative >= 12) + SurfaceLifetimeWindow (>= 1); may fix Surface.h/.cpp only for contract non-conformance a test exposes (public declarations unchanged; recorded as a deviation) — the supervisor should diff any 1.4 change to those two files against brief B1-B17.
- review points (not machine-checkable): B17 class/@warning documentation in 1.3; the drop-after-quit path (stale owner still calls SDL_DestroySurface on the stored pointer) in the destructor, reset, release and assignments; B9 copy of a borrowed handle never increments.
- acceptance thresholds: every full-gate step checks `Total Tests` >= 733 + cumulative minimums (1.2: 744, 1.3: 748, 1.4: 757), SurfaceTest >= 78 and PaletteTest >= 27 where relevant, and zero removed lines in test/LifetimeTest.cpp / test/PaletteTest.cpp / test/SurfaceTest.cpp vs the starting commit (phase 1 only appends tests). 1.3 also greps that no non-comment line of Surface.h passes surface_ to an SDL call (`SDL_xxx(...surface_` and `(surface_,` / `, surface_,` / `, surface_)` forms): both checks count 51 and 50 hits at the starting commit, 0 after a conforming change.
- base assertions: 1.2 `TEST_F(LifetimeSdlBehaviorSurfaceWindow` in test/LifetimeTest.cpp; 1.3 `There is no borrow` in include/Sdlx/Palette.h and `TEST_F(PaletteLifetime` in test/PaletteTest.cpp; 1.4 `getObjectState` in src/Surface.cpp and `TEST_F(SurfaceLifetime` in test/SurfaceTest.cpp.
- bootstrap: none. Workers build their own trees C:/Users/John/sb/m7-<id> reusing C:/Users/John/Projects/Sdlx/build/_deps sources (first build compiles SDL3, minutes). step-verify of 1.2-1.4 each runs a full Windows gate: never run a step-verify concurrently with another build.
- no gate step: the supervisor runs the phase 1 DoD (Windows gate in the primary checkout) with dod-run.sh after merging 1.4. No CMakeLists.txt change, so the primary build/ needs no re-configure; no new test file.
- emergent contracts for phase 2: Surface members surface_, session_, state_ and the private borrowed constructor `Surface(SDL_Surface *surface, std::shared_ptr<detail::ObjectState> state) noexcept` exist; Surface::Lock is still nested inside class Surface with `SDL_Surface *surface_` (phase 2 moves it out); getImages still returns std::vector<SDL_Surface *>; setPalette(SDL_Palette *), addAlternateImage(SDL_Surface *) and converted(..., SDL_Palette *, ...) still exist. Phase 2 test rewrites will remove lines from test/SurfaceTest.cpp, so its steps must not carry the zero-removed-lines check.

### Phase 2 notes
- graph: wave 1 = {2.1, 2.2} in parallel (2.1 builds nothing: docs only, disjoint scope; 2.2 compiles). Then 2.2 -> 2.3 -> 2.4, strictly sequential (same Surface file set; compiling steps never run concurrently). 2.1 has no dependency and no coupling to the code steps (its text names APIs, not line numbers or signatures).
- 2.1: lite. A bash script in the step extracts the blocks DOC-R1/C1/D1/D2 byte-exact from the step file itself (marker lines `    <<<NAME` / `    NAME>>>`) and applies them by anchor-prefix, keeping CRLF. Acceptance = md5 of each file with `\r` stripped + CLAUDE.md line count 60; dry-run against HEAD 4235f0c copies gave README 608543d6ec0bd2573e63b0dcfe886e89, CLAUDE cdb53c9d95f3c586b3f448b3be067aaf, DEVELOPMENT 2a1d47fc6190d9409d8f7db0c0f42b5e, and the DoD 120-column count stays 2. The script is not idempotent (a second run double-inserts); the step says to `git checkout --` the three files before a re-run.
- 2.2: B19 addAlternateImage(Surface const &), B20 getImages() -> std::vector<Surface> via detail::takeArray, B21 (setPalette(SDL_Palette *) removed, converted takes Palette const &), rewrites SurfaceTest.Palette / AlternateImages / ConvertedWithAPaletteMapsToIt / NewSurfacesAreEmptyWithoutASurface, adds >= 4 SurfaceLifetime alternate-image tests. 2.3: B18 Lock out of the class holding `Surface surface_`, noexcept ctor, + static_assert is_nothrow_constructible + >= 6 SurfaceLifetime Lock tests. 2.4: B22 CopyPixels/COPY_PIXELS + copying ctor, >= 6 SurfaceTest + >= 1 SurfaceLifetime tests + static_assert !is_constructible<Surface, int, int, SDL_PixelFormat, void const *, int>.
- acceptance thresholds (baseline after phase 1, read from build/: Total 765, SurfaceTest 78, SurfaceLifetime 20, SurfaceLifetimeWindow 1, PaletteLifetime 3, ^LifetimeSdlBehaviorSurface 8): 2.2 total >= 769, SurfaceLifetime >= 24; 2.3 total >= 775, SurfaceLifetime >= 30; 2.4 total >= 782, SurfaceTest >= 84, SurfaceLifetime >= 31. Instead of the phase-1 zero-removed-lines check, every code step checks that no TEST/TEST_F name of SurfaceTest/SurfaceLifetime/SurfaceLifetimeWindow present at 4235f0c has disappeared (comm against `git show 4235f0c:test/SurfaceTest.cpp`; dry-run on HEAD: 0).
- review points (not machine-checkable): 2.2 getImages element 0 must be a copy of *this (never Surface::share of a borrowed surface: window-surface hazard S4); the four rewritten tests keep their assertions' intent. 2.3 the Lock reaches the surface only through its own `surface_` copy; docs replace the "must keep its SDL_Surface" warning. 2.4 the `const_cast` comment and that the caller's memory is not referenced after construction.
- Linux gate: no step runs tools/check-linux.sh (the first GCC -Wpedantic build of this milestone); the supervisor runs it in the phase DoD after merging 2.4, foreground, after the Windows gate. A GCC-only failure is a revision of the step that introduced the code (all code is in Surface.h/Surface.cpp/SurfaceTest.cpp).
- bootstrap: none. Workers build their own trees C:/Users/John/sb/m7-<id> reusing C:/Users/John/Projects/Sdlx/build/_deps sources. step-verify of 2.2-2.4 each runs a full Windows gate: never run a step-verify concurrently with another build (2.1's step-verify builds nothing and may overlap).
- no gate step; no CMakeLists.txt change, no new test file, so the primary build/ needs no re-configure.
- emergent contracts for later milestones: `class Surface::Lock` defined after Surface with member `Surface surface_`; `Surface::COPY_PIXELS` tag; `std::vector<Surface> getImages() const noexcept`; `addAlternateImage(Surface const &)` refuses borrowed images; Surface.h has no `SDL_Palette *`.
<!-- decomposer appends one row per step (id | phase | pending | files | blank...) and a
     "Phase <N> notes" paragraph below the table: dependency graph, couplings, bootstrap
     facts, emergent contracts. step-merge.sh fills status, files, commit, and the cost
     columns tokens | tool_uses | wall_s | retries per step -->

## Revisions
<!-- supervisor appends: phase | failed step | revision note | outcome -->
