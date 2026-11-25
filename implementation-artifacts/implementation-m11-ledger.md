# implementation-m11 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: implementation-m11
- current-phase: done
- working-branch: milestone/11-retrofit-helpers-sprites
- starting-commit: 0bc4345f2ada74e69a0590e43fc4ea00601290fd
- default-branch: master
- artifacts-dir: implementation-artifacts

## Phases
| Phase | Status  | Notes |
|------:|---------|-------|
| 1     | complete | step 1.1 merged; DoD 12/12 |
| 2     | complete | steps 2.1, 2.2, 2.3 merged; DoD 22/22 |

## Steps
| id | phase | status | files | commit | tokens | tool_uses | wall_s | retries |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1.1 | 1 | done | implementation-artifacts/implementation-m11-1.1-report.md, include/Sdlx/Sdlx.h, src/Sdlx.cpp, test/SdlxTest.cpp | 5fa302a874cb | 44501 | 20 | 254 | 0 |
| 2.1 | 2 | done | implementation-artifacts/implementation-m11-2.1-report.md, include/Sdlx/Sprite.h, src/Sprite.cpp, test/AnimatedSpriteTest.cpp, test/SdlxTest.cpp | 9271beb9c8d1 | 52312 | 19 | 269 | 0 |
| 2.2 | 2 | done | implementation-artifacts/implementation-m11-2.2-report.md, test/SdlxTest.cpp | 350506e5d350 | 29813 | 8 | 208 | 0 |
| 2.3 | 2 | done | CLAUDE.md, DEVELOPMENT.md, README.md, implementation-artifacts/implementation-m11-2.3-report.md | 256fc0dd4243 | 20761 | 9 | 33 | 0 |

### Phase 1 notes
- graph: a single step, 1.1, one wave. It cannot be split: changing the loaders' return type breaks the `SurfacePtr image(Sdlx::load...)` call sites in test/SdlxTest.cpp (SurfacePtr takes SDL_Surface *), and removing makeColor/makeRect breaks the HelpersTest tests, so library and test edits must land together for the tree to build; all three files are also compile-coupled and the brief forbids concurrent compiling steps.
- 1.1: contract H1-H5 in include/Sdlx/Sdlx.h + src/Sdlx.cpp; test/SdlxTest.cpp: Helpers section deleted (banner, both pragma blocks, 2 HelpersTest tests), loader results rewritten to Sdlx::Surface, both MissingFileReturnsNull rewritten (SDL_ClearError, EXPECT_FALSE/EXPECT_EQ nullptr/EXPECT_STRNE ""), LoadSurfaceTest.ReturnsAnOwner and LoadColorKeyedSurfaceTest.ReturnsAnOwner added, two file-scope static_asserts after the anonymous namespace, includes <Sdlx/Surface.h> and <type_traits>. Expected counts after: 25 `^TEST` lines in SdlxTest.cpp (25 - 2 + 2), ctest total 897. Acceptance runs the full Windows gate in C:/Users/John/sb/m11-1.1 and checks the Sprite::draw-to-end region of test/SdlxTest.cpp is byte-identical (CR-stripped) to 0bc4345.
- header comment of loadColorKeyedSurface (brief H3) is ~155 columns as one line; the step tells the worker to wrap it onto two //! lines (120-column style). Acceptance greps only the loadSurface comment verbatim.
- bootstrap: none. The worker builds its own tree C:/Users/John/sb/m11-1.1 reusing C:/Users/John/Projects/Sdlx/build/_deps sources (first build compiles SDL3, minutes). step-verify of 1.1 runs a full Windows gate: never run it concurrently with another build.
- no gate step: the supervisor runs the phase 1 DoD (Windows gate in the primary checkout) with dod-run.sh after merging 1.1. No CMakeLists.txt change and no new test file, so the primary build/ needs no re-configure.
- emergent contracts for phase 2: Sdlx.h includes "Surface.h" (Sprite.h gets it transitively but must still include it itself, S1); loaders are `[[nodiscard]] Surface`; test/SdlxTest.cpp already includes <Sdlx/Surface.h> and <type_traits> and has no Helpers section; SurfacePtr, newSurface, fill, at, TempFile, savePalettedBmp remain in the anonymous namespace (still used); the Sprite::draw and eventLoop sections are unchanged from 0bc4345.

### Phase 2 notes
- graph: wave 1 = {2.1, 2.3} in parallel (disjoint scopes; 2.3 builds nothing, so it may run beside the compiling 2.1 per the brief's GATE RULE); wave 2 = {2.2} (depends_on 2.1: same file test/SdlxTest.cpp and it compiles, so it must not run beside 2.1). 2.3 is independent of 2.1/2.2 content.
- 2.1 (standard): contract S1-S12 in Sprite.h/Sprite.cpp + both test rewrites in one step (the API change breaks test/AnimatedSpriteTest.cpp and the Sprite::draw section of test/SdlxTest.cpp at once; tree does not build in between). Acceptance: greps for the contract + 6 static_asserts, 31 `^TEST` in AnimatedSpriteTest.cpp, >=125 EXPECT/ASSERT lines there, Sprite::draw section keeps 33 `EXPECT_EQ(at(` and 11 `EXPECT_TRUE(x.draw(dst|other))`, the part of SdlxTest.cpp up to the Sprite::draw banner identical (CR-stripped) to 288cf6e67eebc8b15b14a747eca5198a35052998 and the eventLoop-to-end part identical to 0bc4345, then the full Windows gate in C:/Users/John/sb/m11-2.1 (step-verify re-runs it: incremental, but a build — never beside another build).
- 2.2 (standard): new `/* Sprite lifetimes */` section between Sprite::draw and eventLoop with fixture SpriteLifetime (TearDown SDL_Quit) and the 11 brief-named TEST_Fs (brief asks >= 10; the brief lists 11). Acceptance: names present, section order, no tests removed vs 0bc4345, eventLoop-to-end identical to 0bc4345, full Windows gate in C:/Users/John/sb/m11-2.2 (fresh tree: compiles SDL3, minutes), ctest SpriteLifetime >= 11, total >= 908 (897 + 11). Phase DoD needs >= 907.
- 2.3 (lite): applies DOC-R1..R4, DOC-C1, DOC-C2, DOC-D1 via a Perl script embedded verbatim in the step (CRLF-preserving; dry-run on copies of the current files produced exactly the brief's md5s 57e337.../7f455c.../83a273... and line counts 138 60 534, 2 lines >120 columns). The worker writes the script to C:/Users/John/sb/m11-2.3-docs.pl (outside the worktree). The md5 DoD item stays valid only because 2.1/2.2 never touch the three docs.
- bootstrap: none. Workers build their own trees under C:/Users/John/sb/ reusing C:/Users/John/Projects/Sdlx/build/_deps sources. No CMakeLists.txt change and no new test file, so the primary build/ needs no re-configure before the phase DoD.
- couplings: CLAUDE.md DOC-C1 (step 2.3) describes the 2.1 behavior (draw(Surface &) returning bool, shared_ptr group); text is fixed by the brief, so no ordering needed. Phase DoD includes the Linux gate (GCC-only warnings surface only there; a failure revises 2.1 or 2.2).
- emergent contracts: none for later phases (phase 2 is the last).
<!-- decomposer appends one row per step (id | phase | pending | files | blank...) and a
     "Phase <N> notes" paragraph below the table: dependency graph, couplings, bootstrap
     facts, emergent contracts. step-merge.sh fills status, files, commit, and the cost
     columns tokens | tool_uses | wall_s | retries per step -->

## Revisions
<!-- supervisor appends: phase | failed step | revision note | outcome -->
