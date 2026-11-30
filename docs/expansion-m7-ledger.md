# expansion-m7 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: expansion-m7
- current-phase: done
- working-branch: milestone/7-gpu-uploads
- starting-commit: f41637328ff87e2837e44ff42560bac4abb1f379
- default-branch: refs/remotes/origin/master
- artifacts-dir: docs/

## Phases
| Phase | Status  | Notes |
|------:|---------|-------|
| 1     | complete | GPU uploader and creation helpers; DoD includes both gates; run DoD alone, long timeout |

## Steps
| id | phase | status | files | commit | tokens | tool_uses | wall_s | retries |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 01 | 1 | done | CMakeLists.txt, docs/expansion-m7-01-report.md, include/Sdlx/GPUUploader.h, src/GPUUploader.cpp, test/GPUUploaderTest.cpp | ca36f518697e | 58407 | 16 | 540 | 0 |
| 02 | 1 | done | docs/expansion-m7-02-report.md, src/GPUUploader.cpp, test/GPUUploaderTest.cpp | 7d217ffc6d17 | 63192 | 21 | 752 | 0 |
| 03 | 1 | done | docs/expansion-m7-03-report.md, include/Sdlx/GPUBuffer.h, include/Sdlx/GPUTexture.h, src/GPUBuffer.cpp, src/GPUTexture.cpp, test/GPUCreateWithDataTest.cpp | 22e05a22b684 | 56684 | 31 | 562 | 0 |
| 04 | 1 | done | AGENTS.md, DEVELOPMENT.md, README.md, docs/expansion-m7-04-report.md | e153d64c65f6 | 15647 | 6 | 15 | 0 |

### Phase 1 notes
- Graph: 01 -> 02 -> 03 (serial chain: every building step depends on the previous one, host memory allows one build at a time). 04 (docs, lite, apply block only, no build) has no dependencies and runs in parallel with 01.
- Wave 1: 01 + 04. Wave 2: 02. Wave 3: 03.
- Scopes: 04 is disjoint from 01-03. 02 may touch src/GPUUploader.cpp and include/Sdlx/GPUUploader.h only to fix deviations from the brief's Design found by its fuller tests (reported as deviations).
- Bootstrap: none. Each building step uses its own fresh build dir `~/sb/m7-<id>` via `bash tools/build-and-test.sh ~/sb/m7-<id>`, which reuses the primary checkout's build/_deps sources; acceptance runs the full gate (several minutes) plus test-list and zero-skip checks on that build dir.
- 04's acceptance is md5 of README.md/AGENTS.md/DEVELOPMENT.md (CR stripped) after the apply block, dry-run against f416373-equivalent docs at e347386; any concurrent edit of those files breaks it.
- Test-name contracts: GPUUploaderTest.cpp has 25 named tests (01: 6, 02: +19); GPUCreateWithDataTest.cpp has 12. "The upload is too large" is tested with a texture adopted with a fake large info (error fires before any SDL use).
- Phase DoD (supervisor): re-configure build/ first (new test files); run alone with a long timeout.
<!-- decomposer appends one row per step (id | phase | pending | files | blank...) and a
     "Phase <N> notes" paragraph below the table: dependency graph, couplings, bootstrap
     facts, emergent contracts. step-merge.sh fills status, files, commit, and the cost
     columns tokens | tool_uses | wall_s | retries per step -->

## Revisions
<!-- supervisor appends: phase | failed step | revision note | outcome -->
