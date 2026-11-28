# implementation-m20 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: implementation-m20
- current-phase: done
- working-branch: milestone/20-joystick
- starting-commit: 0a45c088b43abffd1254180eb3962a7a887ae007
- default-branch: master
- artifacts-dir: implementation-artifacts

## Phases
| Phase | Status  | Notes |
|------:|---------|-------|
| 1     | complete | SDL 3.4.20 never copies desc.nballs for virtual joysticks (SDL_virtualjoystick.c:578-580): getNumBalls() is 0, no ball is readable; tests 1.3 and 1.5 assert the observed behavior, contradicting brief F9 for balls |

## Steps
| id | phase | status | files | commit | tokens | tool_uses | wall_s | retries |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1.1 | 1 | done | CMakeLists.txt, implementation-artifacts/implementation-m20-1.1-report.md, include/Sdlx/Joystick.h, src/Joystick.cpp | 8867b6950c78 | 68432 | 20 | 516 | 0 |
| 1.2 | 1 | done | implementation-artifacts/implementation-m20-1.2-report.md, test/JoystickTest.cpp | b3f4e99ed1ad | 30874 | 9 | 415 | 0 |
| 1.3 | 1 | done | implementation-artifacts/implementation-m20-1.3-report.md, test/JoystickTest.cpp | 81e4673e9bc8 | n/a | n/a | n/a | 0 |
| 1.4 | 1 | done | CMakeLists.txt, implementation-artifacts/implementation-m20-1.4-report.md, include/Sdlx/VirtualJoystick.h, src/VirtualJoystick.cpp | 8c5b6b989454 | n/a | n/a | n/a | 0 |
| 1.5 | 1 | done | implementation-artifacts/implementation-m20-1.5-report.md, test/VirtualJoystickTest.cpp | 673523948ed0 | 71539 | 23 | 920 | 0 |
| 1.6 | 1 | done | CLAUDE.md, DEVELOPMENT.md, README.md, implementation-artifacts/implementation-m20-1.6-report.md | 86abb0a753c5 | 20066 | 7 | 36 | 0 |
<!-- decomposer appends one row per step (id | phase | pending | files | blank...) and a
     "Phase <N> notes" paragraph below the table: dependency graph, couplings, bootstrap
     facts, emergent contracts. step-merge.sh fills status, files, commit, and the cost
     columns tokens | tool_uses | wall_s | retries per step -->

### Phase 1 notes
- graph: wave 1 = 1.1 (Joystick class + CMake entries) || 1.2 (test/JoystickTest.cpp with suite JoystickLifetimeSdlBehavior only, raw SDL + <Sdlx/Lifetime.h>; no Joystick dependency). wave 2 = 1.3 (JoystickTest + JoystickLifetime suites appended; needs 1.1, 1.2) || 1.4 (VirtualJoystick class + CMake entries; needs 1.1). 1.5 (test/VirtualJoystickTest.cpp; needs 1.4) may run alongside 1.3. last = 1.6 (docs; needs 1.3, 1.5).
- scopes: CMakeLists.txt is touched by 1.1 then 1.4 (ordered by depends_on). Joystick.h/.cpp: 1.1 creates, 1.3 may fix (no co-parallel step touches them; 1.4 and 1.5 must not). VirtualJoystick.h/.cpp: 1.4 creates, 1.5 may fix. test/JoystickTest.cpp: 1.2 creates, 1.3 appends and must keep the JoystickLifetimeSdlBehavior suite.
- memory: each C++ step's acceptance runs a full cold Windows build (build dir $HOME/sb/m20-<id>) plus bash tools/check-linux.sh; the machine has been killed for low memory under concurrent full builds. Consider launching at most two C++ workers at once (waves of two are the maximum this graph produces). Verification runs are long (well over 10 minutes on a cold tree): allow a long verify timeout.
- bootstrap: no supervisor bootstrap command; each worker configures its own build tree via tools/build-and-test.sh (reuses the primary checkout's build/_deps sources).
- coverage: after 1.1 only the 8 virtual-joystick functions are missing from tools/SdlCoverage.cmake for SDL_joystick.h (1.1 acceptance checks this); after 1.4 none.
- contracts: VirtualJoystick holds a Joystick (never SDL_Joystick*), members id_, joystick_, hold_; Joystick members joystick_, owns_, state_, hold_; public API exactly as the brief's Design section (Gamepad in the next milestone uses Joystick::borrow and getProperties).
- risk: a JoystickLifetimeSdlBehavior (1.2) or any test failing on honest SDL behavior that contradicts brief facts F1-F18 is a finding (needs-human / amendment), not a step fix.

## Revisions
<!-- supervisor appends: phase | failed step | revision note | outcome -->
- finding (1.3, 1.5): brief F9 holds for axis, button and hat; for balls SDL 3.4.20 opens a virtual joystick with nballs 0, so setBall succeeds but no ball value can be read back. Tests assert the observed behavior; worker reports for 1.3 carry status fail for that reason only; verified and merged.
