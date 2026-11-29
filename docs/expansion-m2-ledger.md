# expansion-m2 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: expansion-m2
- current-phase: done
- working-branch: milestone/2-render-state-guards
- starting-commit: 7ce3e50d31d963b7be32873be93243026a96e204
- default-branch: master
- artifacts-dir: docs/

## Phases
| Phase | Status  | Notes |
|------:|---------|-------|
| 1     | complete |       |

## Steps
| id | phase | status | files | commit | tokens | tool_uses | wall_s | retries |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 01 | 1 | done | docs/expansion-m2-01-report.md, include/Sdlx/Surface.h, src/Surface.cpp, test/SurfaceClipGuardTest.cpp | 8559899e8e6c | 36940 | 24 | 300 | 1 |
| 02 | 1 | done | docs/expansion-m2-02-report.md, include/Sdlx/Renderer.h, src/Renderer.cpp | 578d1f49fc07 | 52377 | 15 | 656 | 0 |
| 03 | 1 | done | docs/expansion-m2-03-report.md, test/RendererGuardTest.cpp | f142bca901c7 | 87780 | 27 | 720 | 0 |
| 04 | 1 | done | AGENTS.md, DEVELOPMENT.md, README.md, docs/expansion-m2-04-report.md | 654e3ac34940 | 22553 | 9 | 43 | 0 |

### Phase 1 notes
- Graph: wave A = 01 and 04 (parallel; disjoint scopes; 04 is Markdown only and runs no build). Wave B = 02 (depends on 01). Wave C = 03 (depends on 02). 01 -> 02 -> 03 is a chain only because every one of them builds and builds must never overlap (host memory); 02 does not use 01's code beyond reading Surface::ClipGuard as the pattern.
- 03 lists include/Sdlx/Renderer.h and src/Renderer.cpp in scope so it can fix guard defects its tests expose (recorded as deviations); 02 has no tests of its own, only the full gate (compile, header verification, existing tests).
- Each building step uses its own build tree outside the worktree: `bash tools/build-and-test.sh "$HOME/sb/x2-<id>"` (configure + full build + all tests; reuses the primary checkout's fetched sources). No bootstrap command beyond that.
- Step acceptance runs the Windows gate only; the Linux gate (tools/check-linux.sh, GCC -Wpedantic) first runs at the phase DoD.
- 04's documentation is written from the brief's fixed design, not from the code; if 02/03 change a documented fact (deviations), re-check AGENTS.md's state-guards bullet.
- Emergent contracts: suite names RendererGuardTest, RendererGuardSdlBehavior, RendererGuardLifetime (test/RendererGuardTest.cpp) and SurfaceClipGuard*, SurfaceClipGuardLifetime* (test/SurfaceClipGuardTest.cpp). src/Renderer.cpp and src/Surface.cpp include "ErrorSaver.h". Guards are declared inside Renderer under `//! @name State guards` and defined as `class Renderer::<X>Guard` after Renderer; `class Surface::ClipGuard` is defined after `class Surface::Lock`.

<!-- decomposer appends one row per step (id | phase | pending | files | blank...) and a
     "Phase <N> notes" paragraph below the table: dependency graph, couplings, bootstrap
     facts, emergent contracts. step-merge.sh fills status, files, commit, and the cost
     columns tokens | tool_uses | wall_s | retries per step -->

## Revisions
<!-- supervisor appends: phase | failed step | revision note | outcome -->
| 1 | 01 | in-flight correction: step asserted clip w == 0 or h == 0 for a rect outside the surface; SDL 3.4.20 SDL_GetRectIntersection yields a negative w or h; assertion relaxed to w <= 0 or h <= 0 in step text | retry |
