# implementation — Project Ledger

## Project
- project-name: implementation
- artifacts-dir: implementation-artifacts
- develop-branch: develop
- current-milestone: 2

## Milestones
| # | Name | Status  | Branch | Merge commit | Notes |
|--:|------|---------|--------|--------------|-------|
| 1 | Verification tooling | done | milestone/1-verification-tooling | 2d914c5 | archive/implementation-m1; p2-1 1 retry; phase 2 DoD first killed for low memory, re-run after memory freed |
| 2 | Lifetime kernel | pending |  |  |  |
| 3 | Memory and callback helpers | pending |  |  |  |
| 4 | Housekeeping and design documentation | pending |  |  |  |
| 5 | Library and Subsystem | pending |  |  |  |
| 6 | Properties | pending |  |  |  |
| 7 | Retrofit Surface and Palette | pending |  |  |  |
| 8 | Retrofit Window and Event | pending |  |  |  |
| 9 | Retrofit Renderer and Texture | pending |  |  |  |
| 10 | Retrofit Cursor and GLContext | pending |  |  |  |
| 11 | Retrofit helpers and sprites | pending |  |  |  |
| 12 | Retrofit GPUDevice and GPU resources | pending |  |  |  |
| 13 | Retrofit GPU command buffer, passes and mapping | pending |  |  |  |
| 14 | Retrofit GPURenderState | pending |  |  |  |
| 15 | IOStream and stream overloads | pending |  |  |  |
| 16 | Video completion | pending |  |  |  |
| 17 | Input and events | pending |  |  |  |
| 18 | AudioStream | pending |  |  |  |
| 19 | AudioDevice | pending |  |  |  |
| 20 | Joystick and VirtualJoystick | pending |  |  |  |
| 21 | Gamepad | pending |  |  |  |
| 22 | Timer | pending |  |  |  |

## Events
<!-- lead-developer appends: milestone | event (planned / phase N done / evaluated /
     merged / escalated) | detail — for planned and phase N done, detail carries each
     agent invocation's reported tokens, tool uses, and duration -->
| 1 | planned | planner: 150403 tokens, 34 tool uses, 701.9 s |
| 1 | phase 1 done | decomposer: 74486 tokens, 18 tool uses, 223.0 s; supervisor: 44211 tokens, 15 tool uses, 262.7 s |
| 1 | escalated | phase 2 supervisor needs-human: phase DoD killed by the harness for low memory; human freed memory; lead re-ran phase 2 DoD: PASS 20/20 |
| 1 | phase 2 done | decomposer: 113077 tokens, 30 tool uses, 463.7 s; supervisor: 54464 tokens, 24 tool uses, 259.9 s; supervisor (resume to completion): 32687 tokens, 3 tool uses, 16.2 s |
| 1 | evaluated | milestone DoD PASS 11/11; roadmap complete |
| 1 | merged | squash 2d914c5 on develop; tag archive/implementation-m1 |
