# implementation-m15 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: implementation-m15
- current-phase: done
- working-branch: milestone/15-iostream
- starting-commit: 51e0716b9ad613c0369e0fac7cb6fd5803c27ab5
- default-branch: master
- artifacts-dir: implementation-artifacts

## Phases
| Phase | Status  | Notes |
|------:|---------|-------|
| 1     | complete | IOStream and IOStreamInterface |
| 2     | complete | Surface stream overloads; first WSL GCC check |
| 3     | complete | Documentation and final gates |

## Steps
| id | phase | status | files | commit | tokens | tool_uses | wall_s | retries |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1.1 | 1 | done | CMakeLists.txt, implementation-artifacts/implementation-m15-1.1-report.md, include/Sdlx/IOStream.h, src/IOStream.cpp | 9a565f4f4181 | 56508 | 15 | 301 | 0 |
| 1.2 | 1 | done | implementation-artifacts/implementation-m15-1.2-report.md, test/IOStreamTest.cpp, test/IOStreamTestInterface.h | 7ebfdd6a9952 | 59388 | 12 | 421 | 1 |
| 1.3 | 1 | done | implementation-artifacts/implementation-m15-1.3-report.md, test/IOStreamTest.cpp | ed5d035748f0 | 48954 | 13 | 428 | 0 |
| 1.4 | 1 | done | implementation-artifacts/implementation-m15-1.4-report.md, include/Sdlx/IOStream.h, src/IOStream.cpp | 043766f4bf76 | 20708 | 14 | 343 | 0 |
| 2.1 | 2 | done | implementation-artifacts/implementation-m15-2.1-report.md, include/Sdlx/Surface.h, src/Surface.cpp | 16f3af4525ea | 29224 | 23 | 390 | 0 |
| 2.2 | 2 | done | implementation-artifacts/implementation-m15-2.2-report.md, test/SurfaceTest.cpp | 550bb2d368c9 | 32985 | 13 | 289 | 0 |
| 2.3 | 2 | done | implementation-artifacts/implementation-m15-2.3-report.md | 6df8d3e0f62a | 18190 | 5 | 120 | 0 |
| 3.1 | 3 | done | CLAUDE.md, implementation-artifacts/implementation-m15-3.1-report.md | 29e3fa4af458 | 16006 | 6 | 18 | 0 |
| 3.2 | 3 | done | DEVELOPMENT.md, implementation-artifacts/implementation-m15-3.2-report.md | 82c41850f3d6 | 15102 | 6 | 16 | 0 |
| 3.3 | 3 | done | README.md, implementation-artifacts/implementation-m15-3.3-report.md | dd181d3ef513 | 14849 | 6 | 16 | 0 |

### Phase 1 notes
- graph (superseded by revision 1 below: 1.1 -> 1.4 -> 1.2 -> 1.3): strict chain 1.1 -> 1.2 -> 1.3, one step per wave. All three compile (GATE RULE: never two compiling steps in one wave; build-and-test.sh foreground only, never concurrent); 1.2 and 1.3 both edit test/IOStreamTest.cpp. Base checks: 1.2 greps `virtual ~IOStreamInterface() = 0;` in include/Sdlx/IOStream.h and `IOStream::fromBuffer` in src/IOStream.cpp; 1.3 greps `^TEST(IOStreamTest, EmptyStreamFormsFail)` in test/IOStreamTest.cpp and `class RecordingInterface final` in test/IOStreamTestInterface.h.
- split: 1.1 = contract I + I6 (library + the two CMakeLists.txt entries; no tests; runs the full gate so the 1016 existing tests and header self-containment are proven). 1.2 = T0 helper + T1 preamble (9 static_asserts, TempFile, callVprintf) + the 32 T2 tests (creates test/IOStreamTest.cpp; its fresh tree is configured after the file exists, so the glob picks it up). 1.3 = T3 (7) + T4 (8) appended. Three compiling steps rather than two: 47 tests plus the helper is too much for one worker turn budget. Each fresh tree (C:/Users/John/sb/m15-1.1, m15-1.2, m15-1.3) compiles SDL3 (minutes).
- library behavior is first exercised by 1.2/1.3: a failure there caused by library code (or SDL disagreeing with facts S6-S12) is a finding; the worker reports fail with evidence and never changes src/include or weakens a test. The fix goes back as a revision step owning include/Sdlx/IOStream.h + src/IOStream.cpp, sequenced before the pending test step.
- acceptance per step: literal greps of contract signatures (1.1: 24 literal greps, 14+14 typed read/write line regexes, rule-8 and closeio-true negative greps, CMake entry positions via grep -A1, `git diff --numstat 51e0716 -- CMakeLists.txt` = `2 0`, coverage exit 0), full Windows gate in the step tree, ctest -N name lists (1.2: 32 names; 1.3: 15 names + `^IOStream` = 47), ctest totals (>= 1016 / 1048 / 1063), awk skip counters (1.2 ran 32; 1.3 new ran 15, whole ran 47; skipped 0), one-process `--gtest_brief=1`. Workers told not to run clang-format (static_assert count = 9). Every acceptance prints `ACCEPTANCE PASS` as its only stdout on success.
- calibrated at decomposition (HEAD f2e6abc, 1016 tests): IOStream files absent; closeio-true grep 0 on src + include/Sdlx; CMakeLists.txt numstat vs 51e0716 empty; `grep -A1 GPUTransferBuffer.h` currently yields Library.h (IOStream.h after 1.1); Git Bash grep matches `$` before CR in CRLF files (Library entries count 2); typed read/write regexes dry-run on sample lines; no existing ctest name starts with IOStream; all three step files parse with lib.sh (scope, acceptance_cmd, acceptance_expect).
- expected after phase 1: test/IOStreamTest.cpp TEST count 47; ctest total 1063 (1016 + 47); SDL_iostream.h coverage 48/48.
- bootstrap: none.
- emergent contracts for phase 2: IOStream API exactly as brief contract I (Surface && forms move into a local IOStream and call close()); test/IOStreamTestInterface.h (namespace IOStreamTestSupport: StreamLog, RecordingInterface, makeRecording) is included by test/SurfaceTest.cpp in phase 2. GCC-only warnings in phase 1 files surface first in phase 2's Linux gate (fix step owning those files).
- revision 1 (after 1.2 failed on EmptyStreamFormsFail; brief amended at ef2a6d8): new LIBRARY fix step 1.4 (depends_on [1.1]; owns src/IOStream.cpp + include/Sdlx/IOStream.h + its report) adds the saveFile(IOStream &dst) guard `if (dst.get() == nullptr) { SDL_InvalidParamError("dst"); return false; }` before SDL_SaveFile_IO (literal exactly once in src/IOStream.cpp) and the header doc lines "Fails for an empty dst, which Sdlx checks itself, because `SDL_SaveFile_IO` returns true for a null stream (SDL 3.4.20)."; acceptance = literal greps (dst literal count 1, guard body, doc lines, 14/14 typed, raw-member 0, closeio-true 0, coverage) + full gate in C:/Users/John/sb/m15-1.4 (>= 1016 tests). 1.2 retried in place (same id; previous version in git history at ef2a6d8): depends_on [1.4], base check adds `grep -qF 'SDL_InvalidParamError("dst")' src/IOStream.cpp`, library summary notes the guard; tests and acceptance unchanged. New graph: strict chain 1.1 (done) -> 1.4 -> 1.2 -> 1.3, one compiling step per wave. Step 1.1 untouched.

### Phase 2 notes
- graph: strict chain 2.1 -> 2.2 -> 2.3, one step per wave. All three compile (GATE RULE: never two compiling steps in one wave; build-and-test.sh and check-linux.sh foreground only, never concurrent). Base checks: 2.2 greps `static Surface loadBMP(IOStream &&src);` in include/Sdlx/Surface.h and `bool Surface::saveBMP(IOStream &&dst) const` in src/Surface.cpp; 2.3 greps `TEST(SurfaceStreamSdlBehavior, SaveBMPIOLeavesTheStreamOpenWhenTheSurfaceIsInvalid)` in test/SurfaceTest.cpp and the saveBMP && definition.
- split: 2.1 = contract S library (verbatim one-line declarations, D3 && definitions, `#include "IOStream.h"` first local include) + full Windows gate in C:/Users/John/sb/m15-2.1 (>= 1063 tests). 2.2 = T5 (7) + T6 (1) appended to test/SurfaceTest.cpp + includes `<Sdlx/IOStream.h>` and `"IOStreamTestInterface.h"`; full Windows gate in m15-2.2 (>= 1071), ctest -N 8 names, SurfaceStream* skipped 0/failed 0/ran 8, deletions vs aa08b22 = 0, GTEST_SKIP count 4, both executables one-process. 2.3 = Linux GCC gate-and-fix step owning all seven milestone C++ files (the caller's "fix step owning the failing file" pre-planned so a GCC-only warning costs no revision cycle): runs check-linux.sh from its worktree (fresh WSL tree keyed by the worktree path; first run compiles SDL3 in WSL, may need reruns after the 600 s timeout), fixes only GCC compile diagnostics in scope (no pragmas, no flag/CMake changes, no assertion changes), reports a WSL runtime test failure as a finding. If no fix is needed its commit holds only the report.
- 2.3 acceptance: static guards (pragma count 0, GTEST_SKIP total 4, TEST counts 47 125, Surface overloads 6 4, phase-1 key declarations, 14/14 typed, dst literal 1, raw-member 0, closeio-true 0, iostream coverage), then check-linux.sh, then WSL counts in the worktree's tree (key computed exactly as check-linux.sh does: basename-md5_8 of /mnt/<drive><path>; formula dry-run reproduces Sdlx-b7bddcd4 for the primary): Sdlx_IOStreamTest ran 47, SurfaceStream* ran 8, skipped 0, plus one-process run. Windows gate (tree m15-2.3) runs only if include/src/test differ from the commit that added implementation-m15-2.2-report.md (`git log -n1 --format=%H -- <report>`), i.e. only if 2.3 changed C++ code; 2.2 already proved that content on Windows.
- calibrated at decomposition (HEAD aa08b22, 1063 tests): SDL_surface.h coverage has 8 missing (expected 3 after 2.1); `grep -m1 '^#include "' Surface.h` = `#include "Lifetime.h"`; existing-test comm check = 0; GTEST_SKIP in IOStreamTest.cpp 0, SurfaceTest.cpp 4, IOStreamTestInterface.h 0; pragma count in the seven files 0; WSL awk counter works through wsl.exe; the primary WSL tree (Sdlx-b7bddcd4) has NO Sdlx_IOStreamTest yet (phase 1 never ran check-linux), so the phase DoD's WSL one-process item needs the supervisor's own check-linux.sh run on the primary after merging (DoD order already does that). All three step files parse with lib.sh step_block; acceptance scripts pass `bash -n`. Workers told not to run clang-format.
- expected after phase 2: SurfaceTest.cpp TEST count 125; ctest total 1071; SDL_surface.h missing = ConvertPixels, ConvertPixelsAndColorspace, PremultiplyAlpha only.
- bootstrap: none.
- emergent contracts for phase 3: Surface stream API exactly as brief contract S; DOC-C2 text describes it. If 2.3 changed C++ files, phase 3's "only the milestone's files changed" DoD still holds (all seven are milestone files).

### Phase 3 notes
- graph: 3.1 (CLAUDE.md: DOC-C1 + DOC-C2), 3.2 (DEVELOPMENT.md: DOC-D1), 3.3 (README.md: DOC-R1) all run in parallel in one wave; depends_on [] each; scopes pairwise disjoint. None builds anything (GATE RULE unaffected). No gate step: the supervisor's phase DoD run (build-and-test.sh, then check-linux.sh, then the WSL one-process item, foreground, one after the other) covers both gates.
- tier lite, route mechanical: each step carries its DOC text as tagged lines (`|C1O|`, `|C1N|`, `|C2|`, `|D1|`, `|R1|`) inside its own actions block, and a one-line perl command reads the tagged lines from the step file in the worktree (implementation-artifacts/implementation-m15-<id>.md) and applies them in raw mode with CRLF, dying with no write if a tag count or anchor count is not exactly 1. The worker never retypes the text.
- acceptance per step: `echo <LF-normalised line count> <LF-normalised md5> <CR count>` = CLAUDE.md `61 bc000a22e7a889f3131978af484f976f 61`, DEVELOPMENT.md `558 efd5733f2c731b50a281bb347175972f 558`, README.md `152 5bce7a77d084cf5368e34f644e5b56fc 152`.
- calibrated at decomposition (HEAD ad19afb, brief amended for `-e`): DOC blocks re-extracted from the current brief with an independent script reproduce the same md5s; the phase DoD's "Documentation updated" (with -e), line counts (152 61 558), >120-column count (2) and "Header is listed and documented" items pass on the edited copies. Each step's perl command, pulled from its actions via lib.sh step_block, was run on copies of the current docs with both LF and CRLF copies of the step file: all three acceptances pass; a second run dies without changing the file. Git Bash `grep -c '\r$'` reports 0 on CRLF files, so CR counts use `tr -cd '\r' | wc -c`.
- bootstrap: none.
- emergent contracts: none (final phase).

<!-- decomposer appends one row per step (id | phase | pending | files | blank...) and a
     "Phase <N> notes" paragraph below the table: dependency graph, couplings, bootstrap
     facts, emergent contracts. step-merge.sh fills status, files, commit, and the cost
     columns tokens | tool_uses | wall_s | retries per step -->

## Revisions
<!-- supervisor appends: phase | failed step | revision note | outcome -->
| 1 | 1.2 | worker fail (31/32 pass): EmptyStreamFormsFail expects saveFile(empty IOStream, ...) false, but SDL 3.4.20 SDL_SaveFile_IO(NULL) sets "Parameter 'src' is invalid" yet returns true (success initialised true, goto done; io.c 1332-1373). Not a worker defect; library or brief decision needed. Worktree ../worktrees/implementation-m15-1.2 and branch wt/implementation-m15-1.2 kept for inspection. | escalated needs-human, nothing merged |
| 1 | 1.2 | amendment (human-approved option a, strengthening): brief S13 now records that SDL_SaveFile_IO returns TRUE (error set) for a NULL dst and for NULL data with size > 0, and that SDL_SaveBMP_IO/SDL_SavePNG_IO return false for a NULL dst; contract I2 saveFile(IOStream &dst) guards `if (dst.get() == nullptr) { SDL_InvalidParamError("dst"); return false; }` before SDL_SaveFile_IO (&& form inherits it); D9, the && doc note, T2.32 note and DOC-C2 updated; new DoD item `grep -c 'SDL_InvalidParamError("dst")' src/IOStream.cpp` = 1 in project DoD and roadmap phase 1. Step 1.1 merged without the guard: a library revision step owning src/IOStream.cpp + include/Sdlx/IOStream.h must precede 1.2; pending 1.2/1.3 go through the decomposer's revision. | brief amended |
| 3 | phase 3 decomposition | amendment (strengthening, check made satisfiable): "# Documentation updated" item in brief project DoD and roadmap phase 3 DoD had three `grep -qF '- ...'` patterns starting with `-`, which GNU grep parses as options (`unknown option`, exit 2) even on correct docs; inserted `-e` before each of the three patterns (pattern texts unchanged). No other DoD grep pattern starts with `-`. | brief amended |
