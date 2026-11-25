# implementation-m3 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: implementation-m3
- current-phase: done
- working-branch: milestone/3-memory-callback-helpers
- starting-commit: 033ed12c501b855eb8d2dba76c58e5fd3bddb4fa
- default-branch: master
- artifacts-dir: implementation-artifacts

## Phases
| Phase | Status  | Notes |
|------:|---------|-------|
| 1     | complete | Memory and callback helpers; phase DoD PASS 20/20 at feafa38 (the run outlived a low-memory kill of its background shell; the supervisor never saw the output; the user accepted the result) |

## Steps
| id | phase | status | files | commit | tokens | tool_uses | wall_s | retries |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| p1-1 | 1 | done | CMakeLists.txt, implementation-artifacts/implementation-m3-p1-1-report.md, include/Sdlx/Memory.h, src/Memory.cpp, test/MemoryTest.cpp | 7a92fb8f6966 | 57668 | 34 | 276 | 0 |
| p1-2 | 1 | done | implementation-artifacts/implementation-m3-p1-2-report.md, include/Sdlx/Memory.h, src/Memory.cpp, test/MemoryTest.cpp | 4f1b48c266a5 | 47736 | 16 | 181 | 0 |
| p1-3 | 1 | done | implementation-artifacts/implementation-m3-p1-3-report.md, include/Sdlx/Memory.h, test/MemoryTest.cpp | 8755b55710b2 | 36823 | 8 | 109 | 0 |
| p1-4 | 1 | done | implementation-artifacts/implementation-m3-p1-4-report.md, test/MemoryTest.cpp | 6095af44e631 | 19920 | 5 | 95 | 0 |
| p1-5 | 1 | done | CLAUDE.md, implementation-artifacts/implementation-m3-p1-5-report.md | 097761c8cb38 | 15926 | 5 | 19 | 0 |
| p1-6 | 1 | done | DEVELOPMENT.md, implementation-artifacts/implementation-m3-p1-6-report.md | d055c77ff317 | 18399 | 9 | 35 | 0 |
<!-- decomposer appends one row per step (id | phase | pending | files | blank...) and a
     "Phase <N> notes" paragraph below the table: dependency graph, couplings, bootstrap
     facts, emergent contracts. step-merge.sh fills status, files, commit, and the cost
     columns tokens | tool_uses | wall_s | retries per step -->

### Phase 1 notes
- graph: code chain p1-1 -> p1-2 -> p1-3 -> p1-4 (strictly sequential; all write include/Sdlx/Memory.h, src/Memory.cpp, test/MemoryTest.cpp). Docs p1-5 (CLAUDE.md) and p1-6 (DEVELOPMENT.md) have depends_on [] and disjoint scopes: run them in the first wave alongside p1-1. Wave 1 = {p1-1, p1-5, p1-6}; then p1-2, p1-3, p1-4 one at a time.
- split: p1-1 SdlDeleter/SdlPtr + takeString/takeArray/takeStrings + the two CMakeLists.txt entries (suites MemorySdlPtr, MemoryTake); p1-2 registry + CallbackRegistration (MemoryCallbackRegistry, MemoryCallbackRegistration incl. in-flight, self-unregister, stress, namespace-scope g_staticRegistration); p1-3 OneShotCallback (MemoryOneShotCallback); p1-4 tests only: MemoryCallbackSdl fixture (RunOnMainThread + SDL_AddTimer, TearDown SDL_Quit) and MemoryCallbackDeathTest (plain TEST, threadsafe style); p1-3/p1-4 have src/Memory.cpp (p1-4 also Memory.h) in scope only for bug fixes within the contract (reported as deviations).
- tiers: p1-1..p1-4 standard; p1-5, p1-6 lite (verbatim brief text; acceptance = md5 of the whole file with CR stripped: p1-5 85a06948690fe693df6d3f23baa4d90c / 57 lines; p1-6 e4e0e3b5fed286d48b6abd27e69e6d5d / 330 lines; computed against CLAUDE.md and DEVELOPMENT.md at c1e3072). Any other edit to either file invalidates the md5: revise the step, do not hand-fix.
- bootstrap: none for the supervisor. Each code worker configures its own fresh build tree C:/Users/John/sb/m3-<step id> (preset ci, FETCHCONTENT_SOURCE_DIR_* from C:/Users/John/Projects/Sdlx/build/_deps; first build compiles SDL3, minutes). Each acceptance_cmd reuses that tree (configures only if CMakeCache.txt is missing): do not delete it before step-verify.sh. Never run a worker build and step-verify / the phase DoD at the same time, and never two code builds at once (memory); the doc steps build nothing and may overlap p1-1.
- acceptance limits: Windows/MSVC only. Each code step builds Sdlx_MemoryTest and Sdlx_verify_interface_header_sets, runs ^Memory per process and as one process, rejects SKIPPED, checks every suite so far has tests (p1-4: MemoryCallbackSdl and MemoryCallbackDeathTest >= 2 each), the CMakeLists.txt diff vs 033ed12 is exactly the two entries, the API-name greps, no memory.h include, and no other src/include/test file changed. GCC-only warnings (-Wterminate, -Wpedantic, unused, signed/unsigned) and Linux behavior surface first in the phase DoD (check-linux.sh; never concurrently with build-and-test.sh). CMakeLists.txt changed, so primary build/ and WSL trees re-configure by themselves.
- findings: a worker status fail because SDL contradicts brief facts M2/M4/M5 (recording free, timer thread, SDL_RunOnMainThread synchronous without events), or a death test that does not die / hangs on Windows, is a finding: escalate needs-human, do not revise the assertion.
- emergent contracts: the names in the brief's Required API contract as declared in include/Sdlx/Memory.h (milestones 4+ read them there). Test file: MemorySdlPtr and MemoryTake are fixtures (recording free in SetUp; restore, then SDL_Quit, in TearDown); MemoryCallbackSdl is a fixture; MemoryCallbackRegistry, MemoryCallbackRegistration, MemoryOneShotCallback, MemoryCallbackDeathTest are plain TEST suites (as specified to workers).

## Revisions
<!-- supervisor appends: phase | failed step | revision note | outcome -->
