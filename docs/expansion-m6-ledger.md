# expansion-m6 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: expansion-m6
- current-phase: done
- working-branch: milestone/6-gpu-shaders-pipelines
- starting-commit: 95bda9cab9c0fce7e12ca2496778b51c161311f9
- default-branch: master
- artifacts-dir: docs

## Phases
| Phase | Status  | Notes |
|------:|---------|-------|
| 1     | complete |       |

## Steps
| id | phase | status | files | commit | tokens | tool_uses | wall_s | retries |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 01 | 1 | done | docs/expansion-m6-01-report.md, include/Sdlx/GPUShader.h, test/GPUTestShaders.h | 06da85ccf8e9 | 26418 | 11 | 314 | 0 |
| 02 | 1 | done | CMakeLists.txt, docs/expansion-m6-02-report.md, include/Sdlx/GPUShader.h, src/GPUShader.cpp, src/GPUShaderLoad.h, test/GPUShaderLoadTest.cpp | 1de688c9037a | 49343 | 24 | 534 | 0 |
| 03 | 1 | done | docs/expansion-m6-03-report.md, include/Sdlx/GPUComputePipeline.h, src/GPUComputePipeline.cpp, test/GPUComputePipelineLoadTest.cpp | 60aabca3aeb4 | 51176 | 17 | 539 | 0 |
| 04 | 1 | done | CMakeLists.txt, docs/expansion-m6-04-report.md, include/Sdlx/GPUGraphicsPipelineBuilder.h, src/GPUGraphicsPipelineBuilder.cpp, test/GPUGraphicsPipelineBuilderTest.cpp | 509a9efdbf64 | 56684 | 19 | 567 | 0 |
| 05 | 1 | done | AGENTS.md, DEVELOPMENT.md, README.md, docs/expansion-m6-05-report.md | 62b80f460a6b | 24286 | 16 | 46 | 0 |
<!-- decomposer appends one row per step (id | phase | pending | files | blank...) and a
     "Phase <N> notes" paragraph below the table: dependency graph, couplings, bootstrap
     facts, emergent contracts. step-merge.sh fills status, files, commit, and the cost
     columns tokens | tool_uses | wall_s | retries per step -->

### Phase 1 notes
- graph: wave 1 = {01, 05} in parallel (disjoint scopes; 05 is docs-only and builds nothing). Then 01 -> 02 -> 03 -> 04 strictly sequential. 01 and 02 both edit include/Sdlx/GPUShader.h; 02 and 04 both edit CMakeLists.txt (apply insert-after: src/GPUShaderLoad.h after src/GPURenderStateRegistry.h; GPUGraphicsPipelineBuilder.h/.cpp after GPUGraphicsPipeline.h/.cpp; anchors dry-run OK on the base, distinct lines). 03 needs src/GPUShaderLoad.h from 02; 04 needs GPUShader::load + *Blobs() helpers. 03 -> 04 ordering is also for host memory: 01-04 each run a full build+test; never two builds at once.
- build dirs: building steps use a fresh `~/sb/expansion-m6-<id>` (Git Bash home) via `bash tools/build-and-test.sh <dir>`; acceptance re-globs an existing dir with `cmake -S . -B <dir>` first. Acceptance of 01-04 runs a full build+test: give step-verify a 600000 ms timeout. No bootstrap command in worktrees (the script reuses the primary checkout's `build/_deps/*-src`). The supervisor may delete `~/sb/expansion-m6-*` after the phase.
- 01 runs the Windows SDK dxc (path in the step) and commits xxd byte arrays; if dxc is blocked or fails the worker reports fail -> needs-human per roadmap risk. DXIL validity is first exercised by 02's tests (D3D12 rejects unsigned/invalid DXIL); a 02 failure on DXIL shader creation points back at 01's arrays.
- 05 runs concurrently with 01 and applies an AGENTS.md line-5 replace (anchor "`Clipboard` and `FileDialog` have only static functions)" — the brief's quoted wording is stale; the line now lists Hints, Log, Filesystem, Clipboard, FileDialog). 05 documents the API from the brief's fixed design and records no line numbers or counts, so it is not coupled to the code steps' content.
- couplings/contracts: error texts are fixed byte-exact across 02/03/04/05: "Invalid GPU device", "The device accepts none of the shader formats SPIR-V, DXIL and MSL", "The device accepts none of the given shader formats", "The pipeline has no vertex shader", "The pipeline has no fragment shader", "The vertex shader belongs to another GPU device", "The fragment shader belongs to another GPU device". Suites: GPUShaderLoadTest/GPUShaderLoadWithDeviceTest, GPUComputePipelineLoadTest/GPUComputePipelineLoadWithDeviceTest, GPUGraphicsPipelineBuilderTest/GPUGraphicsPipelineBuilderWithDeviceTest — all match the DoD regex. Step acceptances require zero `[  SKIPPED ]` lines in each new binary (phase DoD item).
- phase DoD runs after all five steps merge; its first item reconfigures primary `build/` so the three new test files are globbed; the DoD takes well over 180 s (two full builds + WSL).

## Revisions
<!-- supervisor appends: phase | failed step | revision note | outcome -->
