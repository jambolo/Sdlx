# implementation-m1 — Ledger

Single source of truth for execution state. Sections are owned by different agents —
the planner seeds Plan + Phases; the decomposer fills Steps per phase; the supervisor
updates Steps and appends Revisions.

## Plan
- plan-name: implementation-m1
- current-phase: done
- working-branch: milestone/1-verification-tooling
- starting-commit: 83a73fdbeba6700f15fa50c531b4711b14b2957e
- default-branch: master
- artifacts-dir: implementation-artifacts

## Phases
| Phase | Status  | Notes |
|------:|---------|-------|
| 1     | done    | Line endings and coverage accounting |
| 2     | done    | Gate scripts and procedures |

## Steps
| id | phase | status | files | commit | tokens | tool_uses | wall_s | retries |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| p1-1 | 1 | done | .gitattributes, implementation-artifacts/implementation-m1-p1-1-report.md | ffac8d22ec2d | 12964 | 4 | 15 | 0 |
| p1-2 | 1 | done | docs/sdl-exclusions.txt, implementation-artifacts/implementation-m1-p1-2-report.md | 10de39337cb4 | 18585 | 7 | 25 | 0 |
| p1-3 | 1 | done | implementation-artifacts/implementation-m1-p1-3-report.md, tools/SdlCoverage.cmake | 25d6dacff0f4 | 31453 | 9 | 125 | 0 |
| p2-1 | 2 | done | implementation-artifacts/implementation-m1-p2-1-report.md, tools/build-and-test.sh | d05daaef521b | 41329 | 13 | 88 | 1 |
| p2-2 | 2 | done | implementation-artifacts/implementation-m1-p2-2-report.md, tools/check-linux.sh | 0f1104df1628 | 17931 | 4 | 26 | 0 |
| p2-3 | 2 | done | DEVELOPMENT.md, implementation-artifacts/implementation-m1-p2-3-report.md | 7ef1ef2de177 | 22650 | 11 | 180 | 0 |
<!-- decomposer appends one row per step (id | phase | pending | files | blank...) and a
     "Phase <N> notes" paragraph below the table: dependency graph, couplings, bootstrap
     facts, emergent contracts. step-merge.sh fills status, files, commit, and the cost
     columns tokens | tool_uses | wall_s | retries per step -->

### Phase 1 notes
- graph: wave 1 = p1-1, p1-2 (parallel, disjoint scopes); wave 2 = p1-3 (depends_on p1-2).
- p1-1 (lite): `.gitattributes` = `*.sh text eol=lf`. Must be on the working branch before any `*.sh` (phase 2).
- p1-2 (lite): `docs/sdl-exclusions.txt` verbatim seed, 66 entries (19 excluded headers, 14 excluded functions,
  24 deferred headers, 9 deferred functions incl. patterns `SDL_EGL_*`, `SDL_GDK*`). Acceptance = entry count,
  no `;[]`, md5 of the first three fields of every entry (`dffc3d6fae8f475f8a910bce1fe8ce45`).
- p1-3: `tools/SdlCoverage.cmake`. Acceptance embeds the whole phase-1 coverage DoD plus malformed-exclusions
  checks against a temp copy of the script (temp root, `-DSDL_INCLUDE_DIR` from the primary checkout).
- coupling: p1-3's exact baseline numbers depend on p1-2's exact entries. Decomposer dry-ran the brief's rules
  with awk against the seed and `build/_deps/sdl3-src/include/SDL3` + `src/` + `include/Sdlx/`: got
  `total 1271 365 279 268 359` and every brief row, so the numbers are consistent.
- bootstrap: none. Worker worktrees have no `build/`; the coverage script falls back to the primary checkout's
  `build/_deps/sdl3-src/include/SDL3` via `git rev-parse --git-common-dir` (needs the primary `build/_deps`).
- phase DoD runs in seconds; no gate step.
- emergent contract for phase 2 (DEVELOPMENT.md): `cmake [-DSDL_INCLUDE_DIR=...] [-DHEADERS=<list|all>] -P
  tools/SdlCoverage.cmake`; heading line begins `header`; states wrapped/excluded/deferred/missing; exit 1 with
  `<n> SDL functions missing` only when HEADERS is given and something is missing.

### Phase 2 notes
- graph: one wave = p2-1, p2-2, p2-3 (all depends_on [], pairwise disjoint scopes). No gate step.
- p2-1: `tools/build-and-test.sh`. Acceptance puts logging stubs for `cmake`, `ctest`, `uname` first on PATH and checks
  13 scenarios (fresh/configured-CRLF/partial cache, SDLX_DEPS_DIR set/empty/incomplete, relative dir, primary
  `build/` gets no FETCHCONTENT options, build/test failure status, Linux preset, unsupported OS). It reads (never
  writes) the primary `build/CMakeCache.txt`. No real build in the step: the phase DoD is the first real run.
- p2-2: `tools/check-linux.sh`. Emergent internal interface: `bash tools/check-linux.sh --in-wsl <wsl checkout root>`
  is the inside-WSL half (key = `<basename>-<md5 of printf '%s' root, 8 chars>`, `~/sdlx-wsl/{build/<key>,deps}`).
  Acceptance uses real wsl.exe (NoSuchDistro message, plus a hand-off into real WSL Ubuntu with a temp copy of the
  script and a stub build-and-test.sh exiting 7) and runs the inner mode under Git Bash with a temp HOME.
- coupling p2-1/p2-2: p2-2 relies only on the brief's build-and-test contract (`bash <root>/tools/build-and-test.sh
  <dir>`, SDLX_DEPS_DIR set/empty/unset). First real end-to-end exercise of both = phase DoD items 1 and 4.
- p2-3: DEVELOPMENT.md, add-only (acceptance: zero deleted lines vs develop, added lines <=120 cols, File structure
  gets `tools/` and `docs/sdl-exclusions.txt` lines, no Doxygen warnings other than the 2 pre-existing
  `unable to resolve reference` ones that an isolated DEVELOPMENT.md run shows). Documents p2-1/p2-2 from the brief
  spec, not from their code; the docs mention `~/sdlx-wsl/build/<checkout name>-<hash>`.
- bootstrap: none. Steps need the primary `build/_deps/*-src` (read-only) and `doxygen`, `wsl.exe` on PATH.
- decomposer dry-ran p2-1 and p2-2 acceptances against reference implementations in a throwaway worktree (all lines
  matched) and p2-3's checks against the current DEVELOPMENT.md; the throwaway worktree and WSL dirs were removed.
- phase DoD: ~15-30 min (item 1 reconfigures primary `build/` with preset ci and rebuilds with warnings as errors;
  fresh-worktree item builds SDL3 into `$HOME/sb/m1-dod`; check-linux first run downloads deps into WSL
  `~/sdlx-wsl`). Run `dod-run.sh` in the background; item order matters (cache check after item 1, WSL deps check
  after check-linux).

## Revisions
<!-- supervisor appends: phase | failed step | revision note | outcome -->
| 2 | p2-1 | worker made 2 commits: action 4 said to commit before acceptance (static line reads index mode, which staging already sets) | corrected in flight: action 4 now says do not commit until the report is written, one commit; retry |
