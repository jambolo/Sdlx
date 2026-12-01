# expansion — Project Ledger

## Project
- project-name: expansion
- artifacts-dir: docs
- develop-branch: develop
- current-milestone: done

## Milestones
| # | Name | Status  | Branch | Merge commit | Notes |
|--:|------|---------|--------|--------------|-------|
| 1 | Hints, log and error saver | done | milestone/1-hints-log-error | d7a4659 | archive/expansion-m1 |
| 2 | Renderer and Surface state guards | done | milestone/2-render-state-guards | 33399db | archive/expansion-m2 |
| 3 | Texture sprites and atlas | done | milestone/3-texture-sprites | 2f8d425 | archive/expansion-m3 |
| 4 | Filesystem paths and clipboard | done | milestone/4-filesystem-clipboard | e638823 | archive/expansion-m4 |
| 5 | Message and file dialogs | done | milestone/5-dialogs | 494682c | archive/expansion-m5 |
| 6 | GPU shader loading and pipeline builder | done | milestone/6-gpu-shaders-pipelines | 8fede51 | archive/expansion-m6 |
| 7 | GPU uploads | done | milestone/7-gpu-uploads | 94ac465 | archive/expansion-m7 |
| 8 | Storage | done | milestone/8-storage | bee767f | archive/expansion-m8 |
| 9 | Async I/O | done | milestone/9-async-io | cc3ba41 | archive/expansion-m9 |
| 10 | Sensor | done | milestone/10-sensor | 66c846b | archive/expansion-m10 |
| 11 | Haptic | done | milestone/11-haptic | 13d38d7 | archive/expansion-m11 |
| 12 | Camera | done | milestone/12-camera | f92e8e6 | archive/expansion-m12 |
| 13 | Application | done | milestone/13-application | 5fbc40d | archive/expansion-m13 |

## Events
<!-- lead-developer appends: milestone | event (planned / phase N done / evaluated /
     merged / escalated) | detail — for planned and phase N done, detail carries each
     agent invocation's reported tokens, tool uses, and duration -->
| 1 | planned | planner: 153579 tokens, 37 tool uses, 576 s; d180864 |
| 1 | escalated | supervisor phase 1: Phase 1 DoD killed by host low-memory after all 6 steps merged (Linux item failed on a mangled root path); owner chose re-run |
| 1 | phase 1 done | decomposer: 112993 tokens, 27 tool uses, 382 s; supervisor: 88798 tokens, 24 tool uses, 2227 s + resume 48788 tokens, 7 tool uses, 254 s; 6 steps, 0 retries; Phase 1 DoD 8/8 |
| 1 | evaluated | Milestone 1 DoD PASS 6/6 |
| 1 | merged | d7a4659 on develop; archive/expansion-m1 |
| 2 | planned | planner: 141559 tokens, 30 tool uses, 484 s; c4a90d8; finding: SDL keeps a viewport/clip/scale per render target (plan said switching resets them), brief follows SDL |
| 2 | escalated | supervisor phase 1: Phase 1 DoD killed by host low-memory after all 4 steps merged; owner chose re-run |
| 2 | phase 1 done | decomposer: 100300 tokens, 22 tool uses, 284 s; supervisor: 74788 tokens, 24 tool uses, 2900 s + resume 46529 tokens, 4 tool uses, 171 s; 4 steps, 1 retry (step 01 test assertion corrected); Phase 1 DoD 7/7 |
| 2 | evaluated | Milestone 2 DoD PASS 4/4 |
| 2 | merged | 33399db on develop; archive/expansion-m2 |
| 3 | planned | planner: 149454 tokens, 35 tool uses, 608 s; 71415ef |
| 3 | phase 1 done | decomposer: 127203 tokens, 28 tool uses, 449 s; supervisor: 72343 tokens, 44 tool uses, 3069 s; 5 steps, 0 retries; Phase 1 DoD 14/14 |
| 3 | evaluated | Milestone 3 DoD PASS 7/7 |
| 3 | merged | 2f8d425 on develop; archive/expansion-m3 |
| 4 | planned | planner: 132192 tokens, 34 tool uses, 426 s; b4780e3 |
| 4 | escalated | supervisor phase 1: Phase 1 DoD killed by host low-memory after all 4 steps merged (workers had finished); owner chose re-run via supervisor |
| 4 | phase 1 done | decomposer: 100147 tokens, 18 tool uses, 308 s; supervisor: 59606 tokens, 18 tool uses, 2114 s + resume 48598 tokens, 7 tool uses, 196 s; 4 steps, 0 retries; Phase 1 DoD 9/9 |
| 4 | evaluated | Milestone 4 DoD PASS 6/6 |
| 4 | merged | e638823 on develop; archive/expansion-m4 |
| 5 | planned | planner: 157861 tokens, 44 tool uses, 632 s; 2911f51 |
| 5 | phase 1 done | decomposer: 114756 tokens, 27 tool uses, 290 s; supervisor: 78347 tokens, 31 tool uses, 1792 s; 3 steps, 0 retries; Phase 1 DoD 11/11 |
| 5 | evaluated | Milestone 5 DoD PASS 6/6 |
| 5 | merged | 494682c on develop; archive/expansion-m5 |
| 6 | planned | planner: 137528 tokens, 23 tool uses, 482 s; db51179; SPIR-V path untested (no SPIR-V compiler on host or WSL) |
| 6 | phase 1 done | decomposer: 122280 tokens, 34 tool uses, 422 s; supervisor: 93690 tokens, 48 tool uses, 2961 s; 5 steps, 0 retries; Phase 1 DoD 10/10 |
| 6 | evaluated | Milestone 6 DoD PASS 4/4 |
| 6 | merged | 8fede51 on develop; archive/expansion-m6 |
| 7 | planned | planner: 148620 tokens, 33 tool uses, 543 s; e347386; owner approved the GPUUploader raw destination-pointer exception (@warning) |
| 7 | escalated | supervisor phase 1: Phase 1 DoD killed by host low-memory after all 4 steps merged; owner chose re-run via supervisor |
| 7 | phase 1 done | decomposer: 120322 tokens, 23 tool uses, 355 s; supervisor: 64689 tokens, 19 tool uses, 2614 s + resume 68004 tokens, 16 tool uses, 463 s; 4 steps, 0 retries (step 02 fixed a Uint32 wrap in queueTexture); Phase 1 DoD 11/11 |
| 7 | evaluated | Milestone 7 DoD PASS 4/4 |
| 7 | merged | 94ac465 on develop; archive/expansion-m7 |
| 8 | planned | planner: 136729 tokens, 28 tool uses, 351 s; fa9d697 |
| 8 | escalated | supervisor phase 1: Phase 1 DoD killed by host low-memory after all 6 steps merged; owner chose re-run via supervisor (idle MSBuild nodes left running) |
| 8 | phase 1 done | decomposer: 145914 tokens, 35 tool uses, 517 s; supervisor: 111264 tokens, 32 tool uses, 3604 s + resume 55647 tokens, 5 tool uses, 209 s; 6 steps, 0 retries; Phase 1 DoD 10/10 |
| 8 | evaluated | Milestone 8 DoD PASS 6/6 |
| 8 | merged | bee767f on develop; archive/expansion-m8 |
| 9 | planned | planner: 153608 tokens, 38 tool uses, 511 s; d358a1c |
| 9 | escalated | supervisor phase 1: Phase 1 DoD reported killed by host low-memory after all 6 steps merged (its log later showed a complete pass, possibly a duplicate run); owner chose re-run via supervisor |
| 9 | phase 1 done | decomposer: 146702 tokens, 32 tool uses, 471 s; supervisor: 79742 tokens, 34 tool uses, 3909 s + resume 58363 tokens, 6 tool uses, 246 s; 6 steps, 0 retries; Phase 1 DoD 10/10 |
| 9 | evaluated | Milestone 9 DoD PASS 6/6 |
| 9 | merged | cc3ba41 on develop; archive/expansion-m9 |
| 10 | planned | planner: 135317 tokens, 29 tool uses, 352 s; df74717 |
| 10 | phase 1 done | decomposer: 111569 tokens, 23 tool uses, 265 s; supervisor: 78060 tokens, 36 tool uses, 2234 s; 4 steps, 0 retries; Phase 1 DoD 10/10; real-sensor tests skip on this host (no sensor) |
| 10 | evaluated | Milestone 10 DoD PASS 6/6 |
| 10 | merged | 66c846b on develop; archive/expansion-m10 |
| 11 | planned | planner: 153514 tokens, 33 tool uses, 487 s; e1bc429; SDL_OpenHapticFromMouse index/ID bug and Windows SDL_Quit joystick-before-haptic order documented, not worked around |
| 11 | escalated | supervisor phase 1: Phase 1 DoD reported killed by host low-memory after all 6 steps merged (its log later showed a complete pass); owner chose re-run via supervisor |
| 11 | phase 1 done | decomposer: 129880 tokens, 38 tool uses, 405 s; supervisor: 89892 tokens, 36 tool uses, 2991 s + resume 66337 tokens, 10 tool uses, 249 s; 6 steps, 1 revision (step 06 docs placement corrected by supervisor); Phase 1 DoD 10/10 |
| 11 | evaluated | Milestone 11 DoD PASS 6/6 |
| 11 | merged | 13d38d7 on develop; archive/expansion-m11 |
| 12 | planned | planner: 155789 tokens, 36 tool uses, 467 s; e16722e; dummy camera driver reports no devices, so device tests skip on both hosts |
| 12 | phase 1 done | decomposer: 130405 tokens, 30 tool uses, 324 s; supervisor: 87291 tokens, 45 tool uses, 3248 s; 4 steps, 0 retries; Phase 1 DoD 10/10 |
| 12 | evaluated | Milestone 12 DoD PASS 6/6 |
| 12 | merged | f92e8e6 on develop; archive/expansion-m12 |
| 13 | planned | planner: 148705 tokens, 37 tool uses, 522 s; 040e59d |
| 13 | phase 1 done | decomposer: 139258 tokens, 32 tool uses, 428 s; supervisor: 90570 tokens, 30 tool uses, 2676 s; 4 steps, 0 retries; Phase 1 DoD 12/12; ApplicationMain.h passes header-set verification |
| 13 | evaluated | Milestone 13 DoD PASS 6/6 |
| 13 | merged | 5fbc40d on develop; archive/expansion-m13 |
| project | evaluated | Project DoD PASS 8/8 on a5bfcdc; manual item "CI is green" skipped by owner (not checked, nothing pushed) |
| project | complete | all 13 milestones merged into develop |
| project | history rewritten | after completion, develop was reset to dfbeceb (owner's examples work) and the expansion rebased onto feature/expansion as 4871609..25fdd39: messages shifted one milestone off their contents, m7+m10, m8+m11 and m9+m12 combined, m13 dropped, ledger left at m12 in-progress, archive tags lost; owner chose to keep those commits as they are |
| project | recovered | m1-m12 content on feature/expansion verified against the original develop (82bb23b, now tag archive/expansion-develop, which keeps the Merge commit SHAs above reachable); archive/expansion-m1..m13 and archive/implementation-m1..m22 re-tagged from the reflog |
| 13 | restored | 5fbc40d re-applied on feature/expansion as 590d0b8, docs conflicts resolved to the owner's high-level docs; Milestone 13 DoD PASS 6/6 |
| project | evaluated | Project DoD PASS 8/8 on 590d0b8; manual item "CI is green" not checked (nothing pushed) |
