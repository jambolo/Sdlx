# implementation-m5 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: implementation-m5
- current-phase: done
- working-branch: milestone/5-library-subsystem
- starting-commit: 150e6a42b6e4cf69edfb777a7dd6190121f2383c
- default-branch: master
- artifacts-dir: implementation-artifacts

## Phases
| Phase | Status  | Notes |
|------:|---------|-------|
| 1     | complete | Kernel runPendingPreDestroySteps and Subsystem |
| 2     | complete | Library and documentation; both gates |

## Steps
| id | phase | status | files | commit | tokens | tool_uses | wall_s | retries |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1.1 | 1 | done | implementation-artifacts/implementation-m5-1.1-report.md, include/Sdlx/Lifetime.h, src/Lifetime.cpp, test/LifetimeTest.cpp | a4ae8095883b | 37406 | 16 | 193 | 0 |
| 1.2 | 1 | done | CMakeLists.txt, implementation-artifacts/implementation-m5-1.2-report.md, include/Sdlx/Subsystem.h, src/Subsystem.cpp, test/SubsystemTest.cpp | 939fd0b5fafb | 34048 | 15 | 223 | 0 |
| 2.1 | 2 | done | CMakeLists.txt, implementation-artifacts/implementation-m5-2.1-report.md, include/Sdlx/Library.h, src/Library.cpp, test/LibraryTest.cpp | 7b0de4b8ff97 | 36981 | 13 | 302 | 0 |
| 2.2 | 2 | done | CLAUDE.md, DEVELOPMENT.md, README.md, implementation-artifacts/implementation-m5-2.2-report.md | f5c3002008e7 | 29662 | 10 | 64 | 0 |

### Phase 1 notes
- graph: 1.1 (kernel runPendingPreDestroySteps + LifetimePendingPreDestroy tests) -> 1.2 (Subsystem class, tests, two CMakeLists.txt entries). Sequential, one step per wave: both compile, and the brief forbids concurrent compiling steps (memory hazard). 1.2 does not use the kernel change functionally; the dependency exists only to serialize builds. 1.2's first action asserts `void runPendingPreDestroySteps() noexcept` in include/Sdlx/Lifetime.h.
- both `mechanical`, `standard` tier. No gate step: the phase DoD (Windows gate) is run by the supervisor with dod-run.sh in the primary checkout; the primary `build/` re-runs CMake on that build because CMakeLists.txt changed, which picks up test/SubsystemTest.cpp.
- bootstrap: none. Each worker builds its own tree at C:/Users/John/sb/m5-<id> (1.1 -> m5-1.1, 1.2 -> m5-1.2) with tools/build-and-test.sh, reusing C:/Users/John/Projects/Sdlx/build/_deps sources; the acceptance commands run the full gate in that tree (incremental on re-verification). Acceptance runs must stay foreground and never overlap another build.
- acceptance thresholds: 1.1 requires >= 6 `LifetimePendingPreDestroy.*` tests (8 specified) and >= 69 `^Lifetime` tests (63 at the start), plus zero removed lines in test/LifetimeTest.cpp vs the starting commit. 1.2 checks the CMakeLists.txt diff vs the starting commit is exactly the two added entries at their positions (dry-run against the current file: matches).
- registry design pinned in 1.1 (beyond the brief's suggestion): registration prunes expired entries AND earlier entries of the same block (owner_before equivalence), so a live block cycling add/runPreDestroySteps cannot grow the registry; a failed registration (bad_alloc) removes the just-added step and returns 0. Private member `registered_` (guarded by `mutex_`) on ObjectState.
- emergent contracts for phase 2: `Sdlx::detail::runPendingPreDestroySteps()` declared in include/Sdlx/Lifetime.h; `Sdlx::Subsystem` in include/Sdlx/Subsystem.h with `static SDL_InitFlags wasInit(SDL_InitFlags) noexcept`. CMakeLists.txt already holds the Subsystem entries after phase 1; phase 2 adds only the Library entries.

### Phase 2 notes
- graph: 2.1 (Library class, LibraryTest.cpp with 4 suites, two CMakeLists.txt entries) and 2.2 (verbatim docs: README.md, CLAUDE.md, DEVELOPMENT.md) run in PARALLEL, one wave. Scopes are disjoint. Only 2.1 compiles; 2.2 builds nothing (brief allows a non-building step beside a compiling one). Neither has depends_on: phase 1 is merged; 2.1 uses runPendingPreDestroySteps (include/Sdlx/Lifetime.h) and Sdlx::Subsystem (include/Sdlx/Subsystem.h) from the base.
- 2.1: mechanical, standard. Acceptance runs, in the foreground and in order: static greps (the phase DoD's 8-function count, deleted copy/move, runOnMainThread signature), CMakeLists.txt diff vs the starting commit = exactly the four Library/Subsystem entries, the full Windows gate in C:/Users/John/sb/m5-2.1, the four Library suites exist, Sdlx_LibraryTest.exe as one process, the SDL_init.h coverage check, then tools/check-linux.sh from the worktree (WSL tree keyed by worktree path; a first run compiles SDL3 there, minutes). Running the Linux gate inside the step catches GCC -Wpedantic failures before the supervisor's phase DoD. step-verify re-runs it all (incremental). Never run step-verify of 2.1 concurrently with any other build.
- 2.2: mechanical, lite. Acceptance = MD5 of the three files with CR stripped, computed by applying the brief's DOC-R1/R2/C1/C2/D1/D2 blocks to the files at 8fd6c02 (dry-run: all five blocks reconstructed from the step file match the brief; the result satisfies every doc item of the phase DoD, CLAUDE.md 58 lines, DEVELOPMENT.md one line >120). The MD5s hold only while README.md, CLAUDE.md, DEVELOPMENT.md are unchanged from 8fd6c02 at the step's base; nothing else in this phase touches them.
- coupling: the docs name Library/Subsystem behavior but record no line numbers, counts or signatures from 2.1's files; no content coupling.
- bootstrap: none. No gate step: the supervisor runs the phase DoD (both gates, coverage) with dod-run.sh in the primary checkout after merging both; the primary build/ re-runs CMake because CMakeLists.txt changed, which picks up test/LibraryTest.cpp.
- emergent contracts: Sdlx::Library in include/Sdlx/Library.h exactly as the brief's API contract; its destructor runs runPendingPreDestroySteps, then SDL_Quit, then runDeferredReleases.
<!-- decomposer appends one row per step (id | phase | pending | files | blank...) and a
     "Phase <N> notes" paragraph below the table: dependency graph, couplings, bootstrap
     facts, emergent contracts. step-merge.sh fills status, files, commit, and the cost
     columns tokens | tool_uses | wall_s | retries per step -->

## Revisions
<!-- supervisor appends: phase | failed step | revision note | outcome -->
