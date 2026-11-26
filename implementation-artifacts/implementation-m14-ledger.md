# implementation-m14 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: implementation-m14
- current-phase: done
- working-branch: milestone/14-retrofit-gpu-render-state
- starting-commit: 949a50bb14d12c9e37fefa99532fa1c97262a53f
- default-branch: master
- artifacts-dir: implementation-artifacts

## Phases
| Phase | Status  | Notes |
|------:|---------|-------|
| 1     | done    |       |
| 2     | done    |       |

## Steps
| id | phase | status | files | commit | tokens | tool_uses | wall_s | retries |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1.1 | 1 | done | implementation-artifacts/implementation-m14-1.1-report.md, include/Sdlx/GPURenderState.h, include/Sdlx/Renderer.h, src/GPURenderState.cpp, src/Renderer.cpp, test/GPURenderStateTest.cpp | ff18d2bdabc8 | 44475 | 20 | 288 | 0 |
| 1.2 | 1 | done | implementation-artifacts/implementation-m14-1.2-report.md, test/GPURenderStateTest.cpp | ec3d6d2e1d07 | 42474 | 12 | 334 | 0 |
| 2.1 | 2 | done | CLAUDE.md, DEVELOPMENT.md, README.md, implementation-artifacts/implementation-m14-2.1-report.md | 669d1a124079 | 17380 | 7 | 22 | 0 |
| 2.2 | 2 | done | implementation-artifacts/implementation-m14-2.2-report.md | 6e6df526a1cd | 15617 | 6 | 116 | 0 |

### Phase 1 notes
- graph: strict chain 1.1 -> 1.2, one step per wave. Both compile (GATE RULE: never two compiling steps in one wave; build-and-test.sh foreground only, never concurrent) and both edit test/GPURenderStateTest.cpp, so nothing runs in parallel. 1.2 first action greps `struct GPURenderStateRegistry` in include/Sdlx/GPURenderState.h and `bool Renderer::setGPURenderState(GPURenderState const &state)` in src/Renderer.cpp.
- split: 1.1 = contracts G0-G6 + R1-R4 + T0 (the constructor/reset signature change lands with every call site: Renderer.h createGPURenderState and the three test rewrites), so the tree builds after the step. 1.2 = T1 fixture GPURenderStateLifetime + the 15 T2 tests (test file only). 1.1 behavior is first exercised by 1.2: a 1.2 failure caused by library code is a finding (worker reports fail); the fix goes back as a revision step owning the library files, never as a weakened test.
- acceptance per step: contract greps, full Windows gate in its own tree (C:/Users/John/sb/m14-1.1, m14-1.2; fresh trees compile SDL3, minutes), ctest -N name counts, skipped 0 checks (1.1: whole exe ran 15; 1.2: lifetime ran 15 and whole exe ran 30), one-process runs of GPURenderStateTest headless and with SDL_VIDEO_DRIVER=windows, RendererTest and TextureTest headless. Workers are told not to run clang-format (static_assert line-count check = 7).
- calibrated at decomposition on the current tree (HEAD 992ea5d, 1001 tests): every positive grep is absent now; negative greps: raw-ctor/reset regex matches 3 in GPURenderState.h (-> 0), rule-8 regex `SDL_[A-Za-z]+(state_[,)]` matches 2 (-> 0), old test call sites regex matches 4 (-> 0); none of the negative patterns matches the intended new code (dry-run on sample lines). Removed-tests comm = 0, static_asserts 7, `"(windows|offscreen)"|SDL_VIDEO_DRIVER` in the test file 0 (SDL_HINT_VIDEO_DRIVER does not match).
- coverage: the lifetime tests need DXIL (Direct3D 12) and run only on Windows headless; WSL proves compilation/headers only (phase 2 gate). GCC-only warnings surface in phase 2; a fix there is a phase 2 step owning the phase 1 files.
- expected counts after phase 1: test/GPURenderStateTest.cpp TEST/TEST_F 30; ctest total 1016 (1001 + 15).
- bootstrap: none.
- emergent contracts for phase 2 (docs): detail::GPURenderStateRegistry (renderer, live, current, lastToken, stepId) attached to the renderer ObjectState; detail::findGPURenderStateRegistry; GPURenderState(Renderer const &, info), GPURenderState(Renderer const &, SDL_GPURenderState *), reset(Renderer const &, SDL_GPURenderState *); Renderer::setGPURenderState out of line, refuses with `The GPU render state belongs to another renderer`; Renderer::destroy runs its block pre-destroy steps before SDL_DestroyRenderer; release runs none.

### Phase 2 notes
- graph: one wave, 2.1 and 2.2 in parallel (depends_on [] both; scopes disjoint: 2.1 = CLAUDE.md, DEVELOPMENT.md, README.md + its report; 2.2 = its report only). GATE RULE holds: 2.1 builds nothing (Markdown only); 2.2 is the only build in the wave (check-linux.sh, foreground). The supervisor's own phase DoD (build-and-test.sh then check-linux.sh, one after the other, foreground) runs after both merge.
- 2.1 (mechanical, lite): applies DOC-C1, DOC-D1, DOC-R1 with a perl script embedded verbatim in the step (reads the Old/New blocks from implementation-artifacts/implementation-m14-brief.md in the worktree, replaces each Old text in place exactly once — DOC-C1 is an in-place substring replacement inside the single CLAUDE.md line, not a whole-line replacement — writes CRLF). Dry-run at decomposition on a copy of the current docs (HEAD a4c2c2c; 146/60/553 lines, all CRLF): result LF md5s README 447a32419559016bdc12a9c9aac6c1e4 (148), CLAUDE 74bd92942b10070323f06285c84f094c (60), DEVELOPMENT ea4b55fbf9293ceec96224dab600f86f (554); CR counts 148/60/554; >120-col lines in DEVELOPMENT+README 2; every phase-DoD doc grep passes; second run dies on "DOC-C1: Old text found 0 times" (by design).
- 2.2 (mechanical, gate step, opt-in): phase 1 never ran the Linux gate, so the first GCC build (-Wall -Wextra -Wpedantic as errors, header self-containment) and the first offscreen Vulkan one-process run of Sdlx_GPURenderStateTest are the phase's highest risks; 2.2 runs both on its own worktree's WSL tree (/home/john/sdlx-wsl/build/implementation-m14-2.2-<md5-8 of /mnt/c/Users/John/Projects/worktrees/implementation-m14-2.2>) while 2.1 runs, and reports gate-item rows + verdict. Acceptance checks only the report structure (dry-run on sample rows: `2 1`), so an honest FAIL passes the step. A FAIL is a finding: the supervisor sends a revision note naming the failing file(s); the decomposer adds a fix step owning them (phase 1 files allowed by the roadmap's phase 2 scope), never edits completed steps. The DXIL fixtures skip under Vulkan by design; only exit 0 of the whole process is required. The supervisor's DoD WSL run uses the primary tree Sdlx-b7bddcd4 (key re-confirmed) and must follow its own check-linux.sh run.
- long runs: a fresh WSL tree compiles SDL3 and can exceed the Bash tool's 600 s cap; rerun the identical foreground command (incremental). Same for the supervisor's check-linux.sh on the primary tree.
- DoD pre-checks on the current tree (HEAD a4c2c2c): only-milestone-files 0, VERSION 0.1.0 count 1.
- bootstrap: none. No emergent contracts (final phase).
<!-- decomposer appends one row per step (id | phase | pending | files | blank...) and a
     "Phase <N> notes" paragraph below the table: dependency graph, couplings, bootstrap
     facts, emergent contracts. step-merge.sh fills status, files, commit, and the cost
     columns tokens | tool_uses | wall_s | retries per step -->

## Revisions
<!-- supervisor appends: phase | failed step | revision note | outcome -->
