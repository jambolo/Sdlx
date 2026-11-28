# implementation-m19 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: implementation-m19
- current-phase: done
- working-branch: milestone/19-audio-device
- starting-commit: 8c980a826fafe7040b4806e0b1c7a2c38f77aad4
- default-branch: master
- artifacts-dir: implementation-artifacts

## Phases
| Phase | Status  | Notes |
|------:|---------|-------|
| 1     | complete |       |

## Steps
| id | phase | status | files | commit | tokens | tool_uses | wall_s | retries |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1.1 | 1 | done | implementation-artifacts/implementation-m19-1.1-report.md, include/Sdlx/Lifetime.h, src/Lifetime.cpp, test/LifetimeTest.cpp | fdb7668e68d6 | 42191 | 29 | 694 | 0 |
| 1.2 | 1 | done | CMakeLists.txt, implementation-artifacts/implementation-m19-1.2-report.md, include/Sdlx/AudioDevice.h, src/AudioDevice.cpp | 90163b38b628 | 55476 | 15 | 539 | 0 |
| 1.3 | 1 | done | implementation-artifacts/implementation-m19-1.3-report.md, test/AudioDeviceTest.cpp | 1b131c6dfb2a | 67059 | 28 | 736 | 0 |
| 1.4 | 1 | done | implementation-artifacts/implementation-m19-1.4-report.md, include/Sdlx/AudioStream.h, src/AudioStream.cpp, test/AudioStreamDeviceTest.cpp | d1b71f95e2e5 | 46292 | 25 | 521 | 0 |
| 1.5 | 1 | done | implementation-artifacts/implementation-m19-1.5-report.md, include/Sdlx/AudioStream.h, src/AudioStream.cpp, test/AudioStreamDeviceTest.cpp | 83e027a148ea | 59528 | 29 | 493 | 0 |
| 1.6 | 1 | done | CLAUDE.md, DEVELOPMENT.md, README.md, implementation-artifacts/implementation-m19-1.6-report.md | fbb5e0757546 | 28712 | 23 | 60 | 0 |
| 1.7 | 1 | done | implementation-artifacts/implementation-m19-1.7-report.md, src/AudioDevice.cpp, src/AudioStream.cpp | ae774f6fd60a | 16528 | 8 | 19 | 0 |
| 1.8 | 1 | done | implementation-artifacts/implementation-m19-1.8-report.md, src/AudioDevice.cpp | e74de66a1592 | 18861 | 11 | 362 | 0 |
<!-- decomposer appends one row per step (id | phase | pending | files | blank...) and a
     "Phase <N> notes" paragraph below the table: dependency graph, couplings, bootstrap
     facts, emergent contracts. step-merge.sh fills status, files, commit, and the cost
     columns tokens | tool_uses | wall_s | retries per step -->

### Phase 1 notes
- graph: wave 1 = 1.1 (kernel wasDestroyed + LifetimeTest) || 1.2 (AudioDevice class + CMakeLists). wave 2 = 1.3 (AudioDeviceTest; needs 1.2) || 1.4 (AudioStream observation + new test/AudioStreamDeviceTest.cpp; needs 1.1). wave 3 = 1.5 (AudioStream device members; needs 1.4 and 1.2; completes SDL_audio.h coverage). wave 4 = 1.6 (docs; needs 1.3 and 1.5).
- scopes: 1.3 may fix defects in include/Sdlx/AudioDevice.h / src/AudioDevice.cpp (runs after 1.2; no co-parallel step touches them). 1.4 and 1.5 both edit AudioStream.h/.cpp and test/AudioStreamDeviceTest.cpp, ordered by depends_on. 1.3 and 1.4 scopes are disjoint.
- test/AudioStreamTest.cpp must stay byte-identical to starting commit 8c980a8 (checked by 1.4/1.5 acceptance). New audio-initializing AudioStream tests live in test/AudioStreamDeviceTest.cpp (exe Sdlx_AudioStreamDeviceTest) with TEST_F fixture class AudioStreamLifetime; the existing TEST(AudioStreamLifetime, ...) tests in AudioStreamTest.cpp are a separate exe, so there is no gtest TEST/TEST_F suite clash.
- bootstrap: no supervisor bootstrap command; each worker creates its own build tree with `bash tools/build-and-test.sh "$HOME/sb/m19-<id>"` (reuses the primary checkout's build/_deps sources); acceptance commands rebuild that tree and run all tests.
- coupling: 1.3's tests use only pre-existing AudioStream API plus raw SDL calls, so they stay valid after 1.4/1.5 change AudioStream.
- contracts: AudioStream.h must not include AudioDevice.h. AudioStream gains members state_ (std::shared_ptr<detail::ObjectState>) and hold_ (detail::SubsystemHold). The AudioStream callback trampoline builds its borrowed AudioStream without a properties lookup.
- risk: if 1.1's LifetimeSdlBehaviorAudio.StreamPropertiesDestroyedBeforeGlobalAtQuit (or another LifetimeSdlBehaviorAudio test) fails on honest SDL behavior, that is a brief finding (needs-human / amendment), not a step fix.
- revision 1 (phase DoD FAIL "Linux build and all tests in WSL"): GCC -Werror=self-move rejects init-captures named like the moved-from parameter (`[callback = std::move(callback)]`) in src/AudioDevice.cpp (step 1.2) and src/AudioStream.cpp (step 1.4/1.5). Added 1.7 (lite, depends_on 1.2 and 1.6; sole step, no parallel siblings): renames both captures to `fn`, no behavior change. Acceptance is grep + LF-normalized md5 only; the supervisor reruns the phase DoD (bash tools/check-linux.sh) after merge. src/EventFilter.cpp:39 and src/EventWatch.cpp:26 use the same `[function = std::move(function)]` pattern (pre-existing, outside this phase's scope); if the Linux build next fails there, that needs a further revision step.
- revision 2 (phase DoD FAIL "Linux build and all tests in WSL" persists after 1.7): GCC reports `src/AudioDevice.cpp:214:10: error: 'fn' was not declared in this scope`. Root cause: most vexing parse of `PostmixRegistration registration(PostmixRegistration::Function(<lambda>))` in AudioDevice::setPostmixCallback, not the capture name. 1.7 stays done (its rename is harmless and kept). Added 1.8 (standard, depends_on 1.7; sole step, no parallel siblings): builds the Function as a named object first, then fixes any further Linux-only compile errors in src/*.cpp / include/Sdlx/*.h with behavior-neutral changes only (no tests, CMake, tools, flags, pragmas). Its acceptance runs `bash tools/check-linux.sh` then `bash tools/build-and-test.sh "$HOME/sb/m19-1.8"` (both must exit 0; together well over 10 minutes on a cold build tree — allow a long verify timeout). files_in_scope lists every src/*.cpp and include/Sdlx/*.h explicitly (scope check is literal); the real diff should be far smaller.

## Revisions
<!-- supervisor appends: phase | failed step | revision note | outcome -->
