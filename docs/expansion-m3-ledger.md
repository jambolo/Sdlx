# expansion-m3 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: expansion-m3
- current-phase: done
- working-branch: milestone/3-texture-sprites
- starting-commit: bbef6c365d034535033b817a589642fceffe6bcf
- default-branch: origin/master
- artifacts-dir: docs

## Phases
| Phase | Status  | Notes |
|------:|---------|-------|
| 1     | complete | single decomposed phase; chain every building step with depends_on; run the DoD alone with --cwd C:/Users/John/Projects/Sdlx |

## Steps
| id | phase | status | files | commit | tokens | tool_uses | wall_s | retries |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 01 | 1 | done | docs/expansion-m3-01-report.md, include/Sdlx/Sdlx.h, include/Sdlx/Sprite.h, src/Sdlx.cpp, src/Sprite.cpp, test/AnimatedSpriteTest.cpp, test/SdlxTest.cpp | c7f6874897d1 | 55035 | 21 | 499 | 0 |
| 02 | 1 | done | CMakeLists.txt, docs/expansion-m3-02-report.md, include/Sdlx/TextureAtlas.h, src/TextureAtlas.cpp, test/TextureAtlasTest.cpp | e208cb3e505e | 37042 | 12 | 483 | 0 |
| 03 | 1 | done | docs/expansion-m3-03-report.md, include/Sdlx/Sprite.h, src/Sprite.cpp, test/SpriteTest.cpp | 48fcfad4a692 | 54224 | 19 | 417 | 0 |
| 04 | 1 | done | docs/expansion-m3-04-report.md, include/Sdlx/Sprite.h, src/Sprite.cpp, test/AnimatedSpriteTest.cpp | ce27ed9a288a | 60471 | 22 | 577 | 0 |
| 05 | 1 | done | AGENTS.md, DEVELOPMENT.md, README.md, docs/expansion-m3-05-report.md | cec65f58fa20 | 33037 | 8 | 56 | 0 |

### Phase 1 notes
- Graph: wave A = 01 and 05 (parallel; disjoint scopes; 05 is Markdown only and runs no build). Wave B = 02 (depends on 01). Wave C = 03 (depends on 02). Wave D = 04 (depends on 03). 01 -> 02 -> 03 -> 04 is a chain: every one builds (one build at a time, host memory); 03 needs 02's TextureAtlas.h; 03 and 04 both edit Sprite.h/Sprite.cpp; 02 is disjoint from 01 but chained for the build limit only.
- 01 deletes the old sprites, leaving placeholder include/Sdlx/Sprite.h (`#pragma once` + comment) and src/Sprite.cpp (`#include "Sprite.h"`), still listed in PUBLIC_HEADERS/SOURCES; 03 replaces both entirely. 01 deletes test/AnimatedSpriteTest.cpp; 04 recreates it.
- 02 edits CMakeLists.txt through its apply block (TextureAtlas.h after include/Sdlx/Texture.h; src/TextureAtlas.cpp after src/Texture.cpp); dry-run checked against bbef6c3-era CMakeLists.txt (lines=465).
- Each building step uses its own fresh build tree outside the worktree: `bash tools/build-and-test.sh "$HOME/sb/m3-<id>"` (configure + full build + header-set verification + all tests; reuses the primary checkout's fetched sources). No bootstrap command beyond that. Step acceptance runs the Windows gate only; the Linux gate (tools/check-linux.sh) first runs at the phase DoD. Because test/CMakeLists.txt globs without CONFIGURE_DEPENDS, run `cmake build` before the DoD if new suites are missing from ctest in the primary build/.
- Suite placement (emergent contract): LoadTextureTest, LoadTextureColorKeyedTest in test/SdlxTest.cpp; TextureAtlasTest in test/TextureAtlasTest.cpp; SpriteTest, SpriteLifetime, SpriteLifetimeSdlBehavior in test/SpriteTest.cpp; SpriteAnimationTest, AnimatedSpriteTest, SpriteLifetimeAnimated in test/AnimatedSpriteTest.cpp (animation lifetime suite lives there so 04 never touches SpriteTest.cpp).
- Decomposer-filled details beyond the brief (projected into steps): 04 setAnimation(nullptr) clears the base with setTexture(Texture{}) keeping position/scale/rotation/flip/color; frameAt hardens inputs (NaN/negative -> 0; LOOP/PING_PONG t > cycle -> fmod; LOOP t == D -> 0); seekFrame sets time to the frame's forward-pass start then frame_ = frameAt(time_) (a zero-duration frame resolves to the next shown frame).
- 05 documents from the brief's design, not the code; if 01-04 record deviations that change a documented fact, re-check AGENTS.md's "Texture sprites" bullet before the DoD.
- Style examples AGENTS.md will cite (05) must exist in code: `SDL_FPoint const pivot` in src/Sprite.cpp (03), `time_` and `PING_PONG` (04), `position_` (03) in include/Sdlx/Sprite.h; `BLACK` exists in test/GPURenderPassTest.cpp regardless of 01.
<!-- decomposer appends one row per step (id | phase | pending | files | blank...) and a
     "Phase <N> notes" paragraph below the table: dependency graph, couplings, bootstrap
     facts, emergent contracts. step-merge.sh fills status, files, commit, and the cost
     columns tokens | tool_uses | wall_s | retries per step -->

## Revisions
<!-- supervisor appends: phase | failed step | revision note | outcome -->
