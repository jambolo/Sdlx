# implementation-m21 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: implementation-m21
- current-phase: done
- working-branch: milestone/21-gamepad
- starting-commit: a94f3bdbce7467cacf9255ded60d0b1b9f3332b5
- default-branch: master
- artifacts-dir: implementation-artifacts

## Phases
| Phase | Status  | Notes |
|------:|---------|-------|
| 1     | complete |       |

## Steps
| id | phase | status | files | commit | tokens | tool_uses | wall_s | retries |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1.1 | 1 | done | CMakeLists.txt, implementation-artifacts/implementation-m21-1.1-report.md, include/Sdlx/Gamepad.h, src/Gamepad.cpp | 890f9ab89806 | n/a | n/a | n/a | 0 |
| 1.2 | 1 | done | implementation-artifacts/implementation-m21-1.2-report.md, test/GamepadTest.cpp | 46d88bc98c4b | n/a | n/a | n/a | 0 |
| 1.3 | 1 | done | implementation-artifacts/implementation-m21-1.3-report.md, test/GamepadTest.cpp | fa8dde76d947 | 67529 | 19 | 505 | 0 |
| 1.4 | 1 | done | implementation-artifacts/implementation-m21-1.4-report.md, test/GamepadTest.cpp | 26aead06facd | 79110 | 19 | 530 | 0 |
| 1.5 | 1 | done | CLAUDE.md, DEVELOPMENT.md, README.md, implementation-artifacts/implementation-m21-1.5-report.md | 7432266a0329 | 21758 | 7 | 42 | 0 |
<!-- decomposer appends one row per step (id | phase | pending | files | blank...) and a
     "Phase <N> notes" paragraph below the table: dependency graph, couplings, bootstrap
     facts, emergent contracts. step-merge.sh fills status, files, commit, and the cost
     columns tokens | tool_uses | wall_s | retries per step -->

### Phase 1 notes
- graph: wave 1 = 1.1 (Gamepad class + CMake entries) || 1.2 (test/GamepadTest.cpp with suite GamepadLifetimeSdlBehavior only, raw SDL; no Gamepad dependency). wave 2 = 1.3 (GamepadTest handle tests + GamepadLifetime suite appended; needs 1.1, 1.2) || 1.5 (docs; needs 1.1; not C++, builds nothing). wave 3 = 1.4 (GamepadTest member/static/mapping tests appended; needs 1.3).
- scopes: CMakeLists.txt only in 1.1. include/Sdlx/Gamepad.h and src/Gamepad.cpp: 1.1 creates; 1.3 then 1.4 may fix bugs (public API unchanged), ordered by depends_on. 1.5 (co-parallel with 1.3) only reads Gamepad.h and records no line numbers or counts, so a 1.3/1.4 bug fix cannot stale it (public API changes are forbidden there). test/GamepadTest.cpp: 1.2 creates (helper attachVirtualGamepad in the anonymous namespace), 1.3 appends (fixtures GamepadTest, GamepadLifetime, #include <Sdlx/Gamepad.h>), 1.4 appends; each keeps earlier suites.
- memory: at most two C++ steps at once (brief); this graph never runs more than two C++ steps together (1.5 builds nothing). Each C++ step's acceptance runs a full cold Windows build (build dir $HOME/sb/m21-<id>) plus bash tools/check-linux.sh: allow a long verify timeout (well over 10 minutes cold).
- bootstrap: no supervisor bootstrap command; each worker configures its own build tree via tools/build-and-test.sh (reuses the primary checkout's build/_deps sources). tools/SdlCoverage.cmake falls back to the primary checkout's SDL headers in a worktree.
- coverage: after 1.1, cmake -DHEADERS=SDL_gamepad.h -P tools/SdlCoverage.cmake exits 0 (1.1 acceptance checks it and SDL_joystick.h).
- contracts: Gamepad members gamepad_, session_, owns_, hold_ (session check, no observation); public API exactly as the brief's Design section. 1.5's apply block edits the CLAUDE.md class list (line 5).
- test caveats projected into steps: VirtualJoystick keeps its own Joystick reference, so getJoystick-reads-empty tests use raw SDL_AttachVirtualJoystick; the player-index test uses setPlayerIndex(7), not the auto-assigned 0 (real controllers on the host); SDL_AddGamepadMappingsFromIO counts only new mappings, so each test mapping uses a distinct GUID (03000000efbe0000adde0000NN000000); setMapping's mapping string is "*,<name>,..." (leading GUID field ignored).
- risk: a GamepadLifetimeSdlBehavior (1.2) or behavior test (1.3, 1.4) failing on honest SDL behavior that contradicts brief facts F1-F21 is a finding (needs-human / amendment), not a step fix; workers are told to report status fail with the observation rather than weaken a test.

## Revisions
<!-- supervisor appends: phase | failed step | revision note | outcome -->
