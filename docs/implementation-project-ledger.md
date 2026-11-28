# implementation — Project Ledger

## Project
- project-name: implementation
- artifacts-dir: implementation-artifacts
- develop-branch: develop
- current-milestone: done

## Milestones
| # | Name | Status  | Branch | Merge commit | Notes |
|--:|------|---------|--------|--------------|-------|
| 1 | Verification tooling | done | milestone/1-verification-tooling | 2d914c5 | archive/implementation-m1; p2-1 1 retry; phase 2 DoD first killed for low memory, re-run after memory freed |
| 2 | Lifetime kernel | done | milestone/2-lifetime-kernel | 586d16f | archive/implementation-m2; no retries; deferred: failed session-property install advances the session without SDL_Quit (GitHub issue #1) |
| 3 | Memory and callback helpers | done | milestone/3-memory-callback-helpers | 1142c8e | archive/implementation-m3; no retries; phase DoD (PASS 20/20) outlived a low-memory kill of its background shell, accepted by the user |
| 4 | Housekeeping and design documentation | done | milestone/4-housekeeping | 60ae1e1 | archive/implementation-m4; no retries; README.md requirements do not yet mention SDL 3.4 (out of scope) |
| 5 | Session and Subsystem | done | milestone/5-library-subsystem | c680fb1 | archive/implementation-m5; adds Sdlx::detail::runPendingPreDestroySteps to the kernel |
| 6 | Properties | done | milestone/6-properties | 7c655f9 | archive/implementation-m6; works around SDL 3.4.20 SDL_CopyProperties double free (cached string_storage), not reported upstream |
| 7 | Retrofit Surface and Palette | done | milestone/7-retrofit-surface | eb3df78 | archive/implementation-m7; also removed raw setPalette overload, converted takes Palette, getImages returns vector<Surface>; Palette has no borrow (by design) |
| 8 | Retrofit Window and Event | done | milestone/8-retrofit-window | 5d23698 | archive/implementation-m8; Window holds video and takes it before create; release() drops the hold (may let video quit); pre-destroy steps registered via kernel getObjectState, no Window API |
| 9 | Retrofit Renderer and Texture | done | milestone/9-retrofit-renderer-texture | 8e0e52d | archive/implementation-m9; also Texture::Lock::surface returns borrowed Surface, raw Texture::setPalette removed; open finding: SDL_Quit with a live software renderer and video never initialized leaves it in SDL's renderer list and a later video quit hangs in SDL_QuitRender (undocumented) |
| 10 | Retrofit Cursor and GLContext | done | milestone/10-retrofit-cursor-glcontext | f2fe94d | archive/implementation-m10; GLContext also got borrow/owns/borrowed getCurrent; borrowed Cursor/GLContext not notified of owner destroy; GLContext outliving its last GL window is never freed (no milestone covers it) |
| 11 | Retrofit helpers and sprites | done | milestone/11-retrofit-helpers-sprites | 7dd25ee | archive/implementation-m11; loaders return [[nodiscard]] Surface; makeColor/makeRect removed; Sprite::draw is bool draw(Surface &); one static_assert line in AnimatedSpriteTest.cpp exceeds 120 columns |
| 12 | Retrofit GPUDevice and GPU resources | done | milestone/12-retrofit-gpu-device | c186aca | archive/implementation-m12; GPUDevice is a copyable Sdlx share holding video; every GPU resource, GPUFence and GPUCommandBuffer keeps a GPUDevice copy (getDevice); Renderer keeps its GPUDevice; GPUCommandBuffer device-keeping pulled forward from M13; GPUDevice.h only forward-declares resources (API break); claimWindow attach-misuse bug fixed (step 1.5); local branch evidence/implementation-m12-1.4 left for the user |
| 13 | Retrofit GPU command buffer, passes and mapping | done | milestone/13-retrofit-gpu-commands | 48f01cb | archive/implementation-m13; GPUCommandBuffer tracks its one open pass via a shared state block and per-pass tokens (SDL embeds one pass of each kind per buffer, and pools buffers); passes are built from GPUCommandBuffer &; blit, swapchain acquisition, generateMipmaps(GPUCommandBuffer &), submit, cancel and destruction end the open pass; swapchain functions fill a borrowed GPUTexture & (owns() added) that empties when the buffer finishes; GPUTransferBuffer::Map tracked (isMapped), wrapper upload/download refuse a mapped buffer; singular wrapper bind overloads; cancel after swapchain acquisition still only documented; known nit: 125-column comment in GPUCopyPass.h |
| 14 | Retrofit GPURenderState | done | milestone/14-retrofit-gpu-render-state | cd1b3a2 | archive/implementation-m14; GPURenderState built from Renderer const & and tracked by a token registry on the renderer's ObjectState; a state destroyed while current is cleared first; Renderer::destroy runs the registry's pre-destroy step (clears current, destroys live states); setGPURenderState refuses another renderer's state; release leaves the state current; states of a renderer SDL destroyed another way are dropped (small leak); new behavior tested only on Windows (DXIL shader; skips on Vulkan); pre-existing: RendererLifetimeHold.CreateWithWindowFailsWithoutVideo fails under SDL_VIDEO_DRIVER=windows |
| 15 | IOStream and stream overloads | done | milestone/15-iostream | 7398277 | archive/implementation-m15; IOStream (move-only owner, file/memory/const memory/owned buffer/dynamic factories, borrow) and IOStreamInterface wrap all 48 SDL_iostream.h functions; 10 Surface stream overloads; every IOStream && overload calls SDL with closeio=false and closes the stream itself (SDL_SaveBMP_IO leaves it open on early failure; user decision); saveFile guards an empty stream (SDL_SaveFile_IO returns true for NULL; user decision); dynamic() and borrow document post-SDL_Quit property loss (user decision); SDL_LoadWAV_IO and SDL_AddGamepadMappingsFromIO deferred to M18/M21; open: SDL_SaveFile_IO also returns true for null data with size>0 (not guarded) |
| 16 | Video completion | done | milestone/16-video-completion | 4ae3446 | archive/implementation-m16; Display (ID value class), Video (static), PixelFormat (value class) added; Window::getDisplay returns Display; Window::getAll/fromID/getGrabbed return borrowed Windows; Surface pixel-conversion/premultiply statics, Renderer drivers/fromWindow/drawDebugTextFormat/Metal/Vulkan, GPUTexture format statics; SDL_video/pixels/surface/render/gpu fully wrapped (EGL/GDK stay excluded); Sdlx guards SDL 3.4.20 mishandled params: negative sizes/pitch in pixel conversion, invalid GPU texture formats (release assert), null debug-text format (crash); dummy-driver screensaver returns false but changes the setting (documented) |
| 17 | Input and events | done | milestone/17-input-events | 56fb667 | archive/implementation-m17; Keyboard (static; scancode/name guards since SDL checks compile out under SDL_DISABLE_INVALID_PARAMS; setScancodeName hands SDL never-freed copies), Window::TextInput (per-window guard count in ObjectState), Mouse (static) plus Window relative mode/warpMouse (refuses empty window), EventWatch, scoped EventFilter (restores the replaced filter only if still current; passes events once its function is gone), eventLoop over std::function with its return rule kept; SDL_keyboard/mouse/events fully wrapped; note: three workers left never-ending poll loops (grep for 'tests passed' on tail-trimmed output), killed by the user |
| 18 | AudioStream | done | milestone/18-audio-stream | cd13d6d | archive/implementation-m18; AudioStream: move-only converter/queue owner (no observation yet; M19 adds it), get/put callbacks on the state block cleared before destroy, putDataNoCopy (raw and std::vector) with one-shot completion, AudioStream::Lock, statics loadWAV (path, IOStream &, IOStream && closing itself per the M15 rule), mix, convertSamples, getFormatName, getSilenceValue; borrow neither owns nor observes (@warning); Sdlx guards SDL 3.4.20 defects: SDL_MixAudio null buffers, mono putPlanarData with 0 channels or null buffer, channel-map setters on an empty stream; 31 of 58 SDL_audio.h functions wrapped, the 27 device functions left for M19 |
| 19 | AudioDevice | done | milestone/19-audio-device | 4580a11 | archive/implementation-m19; AudioDevice: move-only owner of a logical device ID holding audio (no observation: IDs never reused), static open, statics for drivers/devices/formats/channel maps, owner-only postmix callback cleared before close, bind/unbind one stream or a vector (all or nothing); AudioStream::openDevice owns its device and holds audio (getDevice/pauseDevice/resumeDevice/isDevicePaused); AudioStream observed only when audio was up at take time, via new kernel query ObjectState::wasDestroyed() (planner decision: SDL_Quit sweeps surviving streams' properties, so streams made without audio or with auto-cleanup false keep working); SDL_audio.h fully wrapped; revisions 1.7/1.8 fixed GCC -Werror=self-move and a most-vexing parse in AudioDevice.cpp that only check-linux caught; first phase DoD run killed for low memory, re-run after the user freed memory; 1.3 tests keep redundant Subsystem audio holds |
| 20 | Joystick and VirtualJoystick | done | milestone/20-joystick | 8650dd1 | archive/implementation-m20; Joystick: move-only owner of one counted open, observed, holds the joystick subsystem, opened with static Joystick::open(id) (an ID constructor would make Joystick(0) ambiguous), borrow, enumeration/query statics, Joystick::Lock; VirtualJoystick: RAII attach/detach holding an open Joystick for its device (SDL's setters need one), callables keyed in the registry and removed by SDL's Cleanup (and by Sdlx when attach fails), only supplied callback slots installed, release() keeps the callables until SDL detaches; Sdlx guards unchecked negative indexes (SDL's ball getter writes out of bounds) and SDL_SendJoystickEffect/SendJoystickVirtualSensorData args; SDL_joystick.h fully wrapped; finding: SDL 3.4.20 virtual joysticks never copy nballs (SDL_virtualjoystick.c:578-580), so balls read 0 and tests assert that observed behavior (brief fact F9 wrong for balls; not escalated, not reported upstream); gamepad-type virtual devices get player index 0, tests use WHEEL; 1.3/1.4 cost figures lost to the stalled supervisor |
| 21 | Gamepad | done | milestone/21-gamepad | cd11282 | archive/implementation-m21; Gamepad: copyable, each copy reopens by ID and holds its own SDL open, session check, holds the gamepad subsystem, Gamepad::share(raw), borrow/fromID/fromPlayerIndex record the session and hold nothing (like Cursor::borrow), getJoystick returns a borrowed Joystick; every member refuses an empty handle itself (SDL checks compile out under SDL_DISABLE_INVALID_PARAMS), plus null/negative guards in getSensorData, sendEffect and the mapping functions; addMappingsFromFile has char const * / IOStream & / IOStream && overloads; all 73 SDL_gamepad.h functions wrapped (Apple SF Symbols pair returns empty off Apple); tests use raw SDL_AttachVirtualJoystick where getJoystick must read empty (VirtualJoystick keeps its own open), player index 7, a distinct GUID per mapping; verification run one build at a time after concurrent builds ran out of memory |
| 22 | Timer | done | milestone/22-timer | b592730 | archive/implementation-m22; Timer: move-only registration owning a std::function, Timer(interval, fn) for SDL_AddTimer and tagged Timer(Timer::NANOSECONDS, interval, fn) for SDL_AddTimerNS (tag avoids lambda ambiguity, as Surface::COPY_PIXELS), callable registered before the add and kept alive by the registry through a call in progress, session check (empty after SDL_Quit, no SDL call), shared stop flag so ending a timer whose callable returned 0 skips SDL_RemoveTimer ("Timer not found"), move zeroes the source ID; no adopt/release/borrow (a raw ID carries no callable); SDL_timer.h wrapped or excluded; one build at a time, no retries |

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
| 2 | planned | planner: 218605 tokens, 49 tool uses, 946.9 s |
| 2 | phase 1 done | decomposer: 81531 tokens, 12 tool uses, 213.9 s; supervisor: 45651 tokens, 12 tool uses, 461.8 s |
| 2 | phase 2 done | decomposer: 98818 tokens, 16 tool uses, 320.2 s; supervisor: 44887 tokens, 18 tool uses, 690.4 s |
| 2 | phase 3 done | decomposer: 79821 tokens, 20 tool uses, 155.9 s; supervisor: 44254 tokens, 11 tool uses, 156.7 s |
| 2 | evaluated | milestone DoD PASS 8/8; roadmap complete |
| 2 | merged | squash 586d16f on develop; tag archive/implementation-m2 |
| 3 | planned | planner: 178700 tokens, 35 tool uses, 651.8 s |
| 3 | escalated | phase 1 supervisor needs-human: Claude Code killed the background phase-DoD shell for low host memory (WSL not yet running); the DoD itself ran to completion, PASS 20/20 at feafa38; user accepted the result; lead recorded phase 1 complete |
| 3 | phase 1 done | decomposer: 110311 tokens, 20 tool uses, 343.7 s; supervisor: 58849 tokens, 24 tool uses, 826.4 s |
| 3 | evaluated | milestone DoD PASS 4/4; roadmap complete |
| 3 | merged | squash 1142c8e on develop; tag archive/implementation-m3 |
| 4 | planned | planner: 192024 tokens, 64 tool uses, 912.6 s |
| 4 | phase 1 done | decomposer: 73622 tokens, 18 tool uses, 221.4 s; supervisor: 40004 tokens, 9 tool uses, 156.4 s |
| 4 | evaluated | milestone DoD PASS 8/8; roadmap complete |
| 4 | merged | squash 60ae1e1 on develop; tag archive/implementation-m4 |
| 5 | planned | planner: 216794 tokens, 50 tool uses, 749.5 s |
| 5 | phase 1 done | decomposer: 95276 tokens, 16 tool uses, 226.8 s; supervisor: 52631 tokens, 13 tool uses, 672.9 s |
| 5 | phase 2 done | decomposer: 96732 tokens, 22 tool uses, 351.2 s; supervisor: 45928 tokens, 12 tool uses, 524.5 s |
| 5 | evaluated | milestone DoD PASS 6/6; roadmap complete |
| 5 | merged | squash c680fb1 on develop; tag archive/implementation-m5 |
| 6 | planned | planner: 233204 tokens, 46 tool uses, 812.5 s |
| 6 | phase 1 done | decomposer: 102694 tokens, 16 tool uses, 262.9 s; supervisor: 66226 tokens, 22 tool uses, 1171.3 s |
| 6 | phase 2 done | decomposer: 121401 tokens, 25 tool uses, 287.9 s; supervisor: 59668 tokens, 24 tool uses, 1067.8 s |
| 6 | evaluated | milestone DoD PASS 6/6; roadmap complete |
| 6 | merged | squash 7c655f9 on develop; tag archive/implementation-m6 |
| 7 | planned | planner: 273573 tokens, 63 tool uses, 987.4 s |
| 7 | phase 1 done | decomposer: 134106 tokens, 35 tool uses, 425.3 s; supervisor: 68597 tokens, 31 tool uses, 1233.7 s |
| 7 | phase 2 done | decomposer: 141603 tokens, 31 tool uses, 405.5 s; supervisor: 64118 tokens, 28 tool uses, 1234.4 s |
| 7 | evaluated | milestone DoD PASS 5/5; roadmap complete |
| 7 | merged | squash eb3df78 on develop; tag archive/implementation-m7 |
| 8 | planned | planner: 265935 tokens, 74 tool uses, 908.7 s |
| 8 | phase 1 done | decomposer: 123452 tokens, 21 tool uses, 363.3 s; supervisor: 73835 tokens, 23 tool uses, 1255.8 s |
| 8 | phase 2 done | decomposer: 98206 tokens, 23 tool uses, 242.5 s; supervisor: 59029 tokens, 18 tool uses, 506.4 s |
| 8 | evaluated | milestone DoD PASS 5/5; roadmap complete |
| 8 | merged | squash 5d23698 on develop; tag archive/implementation-m8 |
| 9 | planned | planner: 324707 tokens, 68 tool uses, 987.8 s |
| 9 | phase 1 done | decomposer: 144120 tokens, 25 tool uses, 348.1 s; supervisor: 85368 tokens, 25 tool uses, 1265.0 s |
| 9 | phase 2 done | decomposer: 168705 tokens, 27 tool uses, 418.8 s; supervisor: 105713 tokens, 41 tool uses, 1612.8 s; revisions: 2.1 acceptance regex, 2.2 SDL_Quit hang |
| 9 | evaluated | milestone DoD PASS 6/6; roadmap complete |
| 9 | merged | squash 8e0e52d on develop; tag archive/implementation-m9 |
| 10 | planned | planner: 282430 tokens, 58 tool uses, 1039.7 s |
| 10 | phase 1 done | decomposer: 146921 tokens, 26 tool uses, 349.6 s; supervisor: 93262 tokens, 29 tool uses, 951.0 s |
| 10 | phase 2 done | decomposer: 141559 tokens, 27 tool uses, 363.4 s; supervisor: 78182 tokens, 29 tool uses, 1030.1 s |
| 10 | evaluated | milestone DoD PASS 6/6; roadmap complete |
| 10 | merged | squash f2fe94d on develop; tag archive/implementation-m10 |
| 11 | planned | planner: 210266 tokens, 35 tool uses, 620.5 s |
| 11 | phase 1 done | decomposer: 89176 tokens, 15 tool uses, 132.9 s; supervisor: 54256 tokens, 13 tool uses, 459.7 s |
| 11 | phase 2 done | decomposer: 137964 tokens, 43 tool uses, 559.4 s; supervisor: 88988 tokens, 27 tool uses, 815.1 s |
| 11 | evaluated | milestone DoD PASS 6/6; roadmap complete |
| 11 | merged | squash 7dd25ee on develop; tag archive/implementation-m11 |
| 12 | planned | planner: 412086 tokens, 103 tool uses, 1749.2 s |
| 12 | phase 1 done | decomposer: 177061 tokens, 34 tool uses, 498.5 s; supervisor: 95851 tokens, 35 tool uses, 1176.7 s (needs-human: claimWindow bug); supervisor resume: 67188 tokens, 18 tool uses, 499.5 s (fix step 1.5, 1.4 retried) |
| 12 | escalated | step 1.4 failed: claimWindow treated attach() nullptr (nothing replaced) as OOM; user authorized fix via revision |
| 12 | phase 2 done | decomposer: 236308 tokens, 42 tool uses, 867.0 s; supervisor: 133830 tokens, 59 tool uses, 5993.9 s |
| 12 | phase 3 done | decomposer: 175268 tokens, 40 tool uses, 381.7 s; supervisor: n/a (interrupted by session restart); supervisor resume: 83208 tokens, 3 tool uses, 18.7 s |
| 12 | evaluated | milestone DoD PASS 7/7; roadmap complete |
| 12 | merged | squash c186aca on develop; tag archive/implementation-m12 |
| 13 | planned | planner: 392983 tokens, 64 tool uses, 1414.9 s |
| 13 | phase 1 done | decomposer: 245741 tokens, 40 tool uses, 705.1 s; supervisor: 136968 tokens, 50 tool uses, 3029.5 s |
| 13 | phase 2 done | decomposer: 207046 tokens, 35 tool uses, 530.6 s; supervisor: 117803 tokens, 40 tool uses, 3434.3 s |
| 13 | phase 3 done | decomposer: 120721 tokens, 33 tool uses, 280.3 s; supervisor: 65213 tokens, 15 tool uses, 579.8 s |
| 13 | evaluated | milestone DoD PASS 6/6; roadmap complete |
| 13 | merged | squash 48f01cb on develop; tag archive/implementation-m13 |
| 14 | planned | planner: 234496 tokens, 41 tool uses, 845.8 s |
| 14 | phase 1 done | decomposer: 123406 tokens, 17 tool uses, 328.3 s; supervisor: 75169 tokens, 19 tool uses, 1195.7 s |
| 14 | phase 2 done | decomposer: 89318 tokens, 14 tool uses, 114.0 s; supervisor: 57722 tokens, 17 tool uses, 436.9 s |
| 14 | evaluated | milestone DoD PASS 5/5; roadmap complete |
| 14 | merged | squash cd1b3a2 on develop; tag archive/implementation-m14 |
| 15 | escalated | planner needs-human (168297 tokens, 35 tool uses, 236.6 s): SDL_SaveBMP_IO leaves stream open on early failure; properties gone after SDL_Quit; closeio scope. User: Sdlx closes for all && overloads; document+test post-quit; defer LoadWAV_IO/AddGamepadMappingsFromIO to M18/M21 |
| 15 | planned | planner (first run, escalated): 168297 tokens, 35 tool uses, 236.6 s; planner resume: 281129 tokens, 33 tool uses, 775.7 s |
| 15 | phase 1 done | decomposer: 140483 tokens, 21 tool uses, 370.7 s; supervisor: 76155 tokens, 14 tool uses, 822.0 s (needs-human: SDL_SaveFile_IO NULL returns true); supervisor resume: 97962 tokens, 17 tool uses, 1941.7 s (planner amendment, fix step 1.4, 1.2 retried) |
| 15 | escalated | phase 1 supervisor needs-human (76155 tokens, 14 tool uses, 822.0 s): SDL_SaveFile_IO returns true for a NULL stream, failing IOStreamTest.EmptyStreamFormsFail; user: guard the empty stream in IOStream::saveFile (fix step before 1.2) |
| 15 | phase 2 done | decomposer: 129428 tokens, 24 tool uses, 324.8 s; supervisor: 83431 tokens, 26 tool uses, 1303.5 s |
| 15 | phase 3 done | decomposer (needs-amendment: doc DoD greps with leading - patterns): 69283 tokens, 14 tool uses, 74.1 s; planner amendment: 32746 tokens, 7 tool uses, 30.7 s; decomposer: 96647 tokens, 20 tool uses, 193.9 s; supervisor: 65190 tokens, 19 tool uses, 433.9 s |
| 15 | evaluated | milestone DoD PASS 6/6; roadmap complete |
| 15 | merged | squash 7398277 on develop; tag archive/implementation-m15 |
| 16 | planned | planner: 343461 tokens, 86 tool uses, 1200.9 s |
| 16 | phase 1 done | decomposer: 170469 tokens, 32 tool uses, 464.0 s; supervisor: 67593 tokens, 30 tool uses, 1863.9 s |
| 16 | phase 2 done | decomposer: 199778 tokens, 35 tool uses, 664.8 s; supervisor: 97496 tokens, 43 tool uses, 2218.6 s |
| 16 | phase 3 done | decomposer: 103929 tokens, 19 tool uses, 125.0 s; supervisor: 62277 tokens, 20 tool uses, 472.3 s |
| 16 | evaluated | milestone DoD PASS 7/7; roadmap complete |
| 16 | merged | squash 4ae3446 on develop; tag archive/implementation-m16 |
| 17 | planned | planner: 394567 tokens, 88 tool uses, 1479.5 s |
| 17 | phase 1 done | decomposer: 141532 tokens, 24 tool uses, 369.9 s; supervisor: 83425 tokens, 22 tool uses, 1460.7 s |
| 17 | phase 2 done | decomposer: 200408 tokens, 28 tool uses, 519.4 s; supervisor: 72821 tokens, 22 tool uses, 2319.1 s |
| 17 | phase 3 done | decomposer: 88058 tokens, 24 tool uses, 211.5 s; supervisor: 56967 tokens, 15 tool uses, 184.4 s |
| 17 | evaluated | milestone DoD PASS 8/8; roadmap complete |
| 17 | merged | squash 56fb667 on develop; tag archive/implementation-m17 |
| 18 | planned | planner: 345800 tokens, 72 tool uses, 1281.8 s |
| 18 | phase 1 done | decomposer: 144925 tokens, 16 tool uses, 325.7 s; supervisor: 72679 tokens, 34 tool uses, 1506.5 s |
| 18 | phase 2 done | decomposer: 171719 tokens, 24 tool uses, 444.6 s; supervisor: 56300 tokens, 7 tool uses, 353.7 s (handed back early with RESULT failed while the 2.1 worker ran in the background); 2.1 worker reported directly: 64752 tokens, 39 tool uses, 492.2 s; supervisor resume: 85929 tokens, 18 tool uses, 1747.7 s |
| 18 | phase 3 done | decomposer: 91438 tokens, 21 tool uses, 156.6 s; supervisor: 68141 tokens, 20 tool uses, 474.3 s |
| 18 | evaluated | milestone DoD PASS 4/4; roadmap complete |
| 18 | merged | squash cd13d6d on develop; tag archive/implementation-m18 |
| 19 | planned | planner: 168126 tokens, 46 tool uses, 665.8 s |
| 19 | phase 1 done | decomposer: 112081 tokens, 25 tool uses, 354.2 s; supervisor: 69053 tokens, 28 tool uses, 2409.7 s (returned needs-human: phase DoD killed for low memory); supervisor resume: 64660 tokens, 21 tool uses, 1210.7 s (2 revisions, steps 1.7 and 1.8) |
| 19 | evaluated | milestone DoD PASS 6/6; roadmap complete |
| 19 | merged | squash 4580a11 on develop; tag archive/implementation-m19 |
| 20 | planned | planner: 140760 tokens, 40 tool uses, 509.3 s |
| 20 | phase 1 done | decomposer: 104921 tokens, 25 tool uses, 378.5 s; supervisor: 48607 tokens, 9 tool uses, 718.7 s at its last interim report, then killed by the harness watchdog (no progress for 600 s) after merging 1.1 and 1.2; supervisor resume (after the user cleared idle MSBuild nodes): 72281 tokens, 33 tool uses, 1642.0 s (verified 1.3/1.4 from existing worktrees, ran 1.5/1.6, phase DoD 7/7; no revisions) |
| 20 | evaluated | milestone DoD PASS 7/7; roadmap complete |
| 20 | merged | squash 8650dd1 on develop; tag archive/implementation-m20 |
| 20 | note | the stalled m20 supervisor's orphaned 1.5 worker kept running in the background (73106 tokens, 23 tool uses, 3403.7 s) and reported after m20 merged; its duplicate work was discarded, and its build overlapped m21's first verifications |
| 21 | planned | planner: 156461 tokens, 59 tool uses, 589.4 s |
| 21 | phase 1 done | decomposer: 124521 tokens, 33 tool uses, 426.8 s; supervisor: 53302 tokens, 10 tool uses, 713.1 s (returned needs-human: both concurrent wave-1 verifications killed for low memory); supervisor resume (user-approved one build at a time): 63365 tokens, 28 tool uses, 1896.0 s (no retries or revisions; phase DoD 10/10) |
| 21 | evaluated | milestone DoD PASS 6/6; roadmap complete |
| 21 | merged | squash cd11282 on develop; tag archive/implementation-m21 |
| 22 | planned | planner: 116393 tokens, 26 tool uses, 369.4 s |
| 22 | phase 1 done | decomposer: 76979 tokens, 16 tool uses, 200.7 s; supervisor: 68080 tokens, 28 tool uses, 1589.0 s (one build at a time; no retries or revisions; phase DoD 9/9) |
| 22 | evaluated | milestone DoD PASS 5/5; roadmap complete |
| 22 | merged | squash b592730 on develop; tag archive/implementation-m22 |
| project | DoD | automated items PASS 5/5 on develop b592730; manual item "CI is green" (push develop, CI on ubuntu-latest and windows-latest, lint-and-format on a pull request) pending the user |
