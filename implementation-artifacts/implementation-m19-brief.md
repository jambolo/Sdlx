# implementation-m19 — Brief

## Goal
Wrap SDL audio devices and finish `SDL_audio.h` in Sdlx (C++17 RAII wrapper library over SDL3): new class `AudioDevice` (move-only owner of a logical device ID that holds the audio subsystem), device members on `AudioStream` (`openDevice`, read-only device ID, pause/resume through the stream), and observation of `AudioStream` so it reads as empty once SDL destroys the stream at audio quit. Done when `cmake -DHEADERS=SDL_audio.h -P tools/SdlCoverage.cmake` reports nothing missing and both platform gates pass.

## Context

### Repository and commands
- repo root: `C:\Users\John\Projects\Sdlx` (Windows 11, Git Bash). WSL Ubuntu sees it at `/mnt/c/Users/John/Projects/Sdlx`.
- working branch: `milestone/19-audio-device`. Facts below were read at commit `8c980a826fafe7040b4806e0b1c7a2c38f77aad4`; line numbers shift with edits — re-locate with `grep -n` before editing.
- namespace `Sdlx`; kernel and helpers in `Sdlx::detail`. Public headers `include/Sdlx/<Class>.h`, sources `src/<Class>.cpp`, tests `test/<Class>Test.cpp`. Sources include headers by bare name (`#include "AudioStream.h"`); tests include `<Sdlx/AudioStream.h>`.
- a new header must be added to the `PUBLIC_HEADERS` list and a new source to the `SOURCES` list in `CMakeLists.txt` (`include/Sdlx/AudioStream.h` and `src/AudioStream.cpp` are already listed there; add `AudioDevice` entries in alphabetical position next to them). Every `test/*.cpp` is globbed automatically into executable `Sdlx_<filename>`; no CMake edit for tests.
- tests use GoogleTest with `gtest_discover_tests`: each ctest test is named `Suite.TestName` and ctest runs each in its own process. Running the executable directly runs all tests in one process, so every test that initializes SDL must leave SDL quit (fixture `TearDown` calling `SDL_Quit()`).
- gate (Windows, from repo root): `bash tools/build-and-test.sh` — configures with CI settings if needed (warnings as errors: MSVC `/W4`, GCC `-Wall -Wextra -Wpedantic`), builds Release, builds `Sdlx_verify_interface_header_sets` (every public header must compile on its own, so a header includes everything it uses), runs all tests with `--no-tests=error`. Exit 0 = pass.
- gate (Linux): `bash tools/check-linux.sh` — same inside WSL Ubuntu, headless (preset `ci-linux`). Exit 0 = pass.
- worker build tree: a worktree has no build tree. Create one with `bash tools/build-and-test.sh <short absolute build dir outside the worktree>`, e.g. `bash tools/build-and-test.sh ~/sb/m19-<step-id>` (long paths break the SDL3_image clone on Windows; the script reuses the primary checkout's `build/_deps/*-src`, never downloads).
- single test: `ctest --test-dir <build dir> -C Release -R '^Suite\.TestName$' --output-on-failure`, or `<build dir>/test/Release/Sdlx_<File>.exe --gtest_filter=Suite.TestName`.
- coverage: `cmake -DHEADERS=SDL_audio.h -P tools/SdlCoverage.cmake` counts an SDL function as wrapped when it is called anywhere in `src/` or `include/Sdlx/`. At `8c980a8` it reports 31 wrapped, 27 missing (listed under "Functions to wrap").
- SDL source (pinned `release-3.4.20`) is at `build/_deps/sdl3-src/` (read only; never edit anything under `build/`). SDL line numbers below were read in that tree.
- clang-format (optional, not a gate) is at `C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\Llvm\x64\bin\clang-format.exe` (Microsoft style, 120 columns, `.clang-format`). Apply it only to `src/`, `include/`, `test/` files, never to `implementation-artifacts/`.

### Style
- Doxygen `//!` comments on every declaration, with `@param` for every parameter and `@return` for non-void; zero Doxygen warnings. Callback docs name the thread the callback runs on.
- types PascalCase; functions camelCase; member variables camelCase with `_` suffix (`stream_`); file-scope variables `g_` prefix; class/function-scope statics `s_` prefix; `constexpr` constants, macros, enum values UPPER_SNAKE_CASE.
- naming: drop `SDL_` and the entity noun, camelCase (`SDL_PauseAudioDevice` → `AudioDevice::pause`).
- errors: no exceptions. A failed constructor/factory leaves an empty object; functions return SDL's `bool`/sentinel; reason in `SDL_GetError`. Mark noexcept as the existing audio code does.
- returned memory: `std::string` for strings, `std::vector` for short lists, `SdlPtr<T>` for large buffers; never a raw pointer the caller frees.
- plain SDL structs (`SDL_AudioSpec`) are used as is. No wrapper stores a raw pointer to another wrapped object. Raw SDL handles appear only in adopting constructors, `borrow`, `get()`, `release()`, `reset()`.
- `@warning` only for residual rules: raw handles from `get()`/`release()`, memory SDL keeps by pointer, multi-threaded use, destruction that bypasses Sdlx.
- Sdlx makes every check that SDL makes only with `CHECK_PARAM` itself, before the SDL call, with SDL's exact message (an SDL built with `SDL_DISABLE_INVALID_PARAMS` compiles `CHECK_PARAM` out). `SDL_InvalidParamError("x")` sets `Parameter 'x' is invalid`.
- standard owner members: `explicit` adopting constructor from the raw handle, `get()`, `owns()`, `release()`, `reset()`, `swap()` + friend `swap`, `explicit operator bool`, `static X borrow(raw)`, move constructor/assignment `noexcept`, copy deleted, no implicit conversion to the raw handle.

### Lifetime kernel (`include/Sdlx/Lifetime.h`, `src/Lifetime.cpp`, namespace `Sdlx::detail`)
- `std::uint64_t currentSession()`; `bool isCurrentSession(std::uint64_t)` (no SDL call; reads atomic `g_session`). The session advances in the cleanup of `SESSION_PROPERTY` on SDL's global properties; `SDL_Quit`'s `SDL_QuitProperties` destroys the global properties FIRST, then sweeps every other properties set (`build/_deps/sdl3-src/src/SDL_properties.c:111-135`). So any other cleanup run by that sweep sees the session already advanced; cleanups run by an object's own destroy (or by a subsystem quit, which `SDL_Quit` runs before `SDL_QuitProperties`) see the session still current.
- `class ObjectState`: one per SDL object, shared via `std::shared_ptr`. `alive()` = properties not destroyed AND `isCurrentSession(session())`. `attach/attached/detach(void const *key, std::shared_ptr<void>)`; pre-destroy steps. Private: `std::atomic<bool> alive_{true}`, `std::uint64_t session_`, static cleanup `releaseHolder(void *, void *value)` which does `holder->state->alive_.store(false)` and pushes the holder onto the deferred-release stack (no SDL call, no delete — kernel rule).
- `std::shared_ptr<ObjectState> getObjectState(SDL_PropertiesID props)`: get-or-create under `SDL_LockProperties`; nullptr on failure (kernel rule: if the property cannot be installed, the wrapper's creation fails and leaves it empty).
- `void runDeferredReleases()`: deletes holders handed over by cleanups (tests call it after `SDL_Quit` before checking that callables were released).
- `class SubsystemHold`: `explicit SubsystemHold(SDL_InitFlags)` makes Sdlx's single shared `SDL_InitSubSystem` per flag; copyable; subsystem quits when the last hold goes; a hold from before `SDL_Quit` is stale: `flags()` returns 0, `operator bool` false, and it quits nothing. `reset()`, `swap()`.
- kernel rules: a cleanup callback does atomic writes and plain C++ only (no SDL call; inside `SDL_Quit`'s final sweep anything that creates properties, incl. `SDL_Log`/`SDL_SetHint`, never returns); observation is installed only where something other than the owner can destroy the object; every member function reaches SDL through `get()`; SDL calls that crash on `nullptr` get a guard.
- `test/LifetimeTest.cpp` uses `TEST_F` fixtures; existing suites include `LifetimeObjectState`, `LifetimeSdlBehaviorProperties`, `LifetimeSdlBehaviorQuit`, `LifetimeSdlBehaviorWindow`. `LifetimeSdlBehavior*` suites assert the SDL behavior the design relies on; fixtures call `SDL_Quit()` in `TearDown`.

### Helpers (`include/Sdlx/Memory.h`)
- `SdlPtr<T>`: `std::unique_ptr` with `SDL_free` deleter.
- `detail::takeString(char *)`, `detail::takeArray(T *items, Count const &count)` → `std::vector<T>` (copies and frees SDL memory; count taken by reference so `takeArray(SDL_GetAudioPlaybackDevices(&count), count)` is correct whatever the argument evaluation order).
- `detail::CallbackRegistration<R(Args...)>`: move-only registration of a `std::function<R(Args...)>` in a process-wide registry; `userdata()` is the key given to SDL; `static R SDLCALL trampoline(void *userdata, Args...) noexcept` looks the key up and calls the callable (a call that finds no key does nothing / returns `R{}`); `unregister()` removes the key without waiting, a call in progress keeps its own reference. The key is stable across moves. A callable that throws terminates the program.
- `detail::OneShotCallback`: used by `AudioStream::putDataNoCopy` (unchanged by this milestone).

### Current `AudioStream` (Milestone 18; `include/Sdlx/AudioStream.h`, `src/AudioStream.cpp`, `test/AudioStreamTest.cpp`)
- move-only owner of `SDL_AudioStream *`. Members: `stream_`, `owns_`, `mutable std::shared_ptr<LockState> locks_` (LockState = `{SDL_AudioStream *stream; int count;}` shared with every `Lock`; the owner ends its Locks — unlocks and nulls `stream` — before destroying). `get()` is inline `return stream_;`; `operator bool` is `get() != nullptr`.
- constructors: `explicit AudioStream(SDL_AudioStream * = nullptr)` (adopt, no SDL call), `AudioStream(SDL_AudioSpec const *src, SDL_AudioSpec const *dst)`; `static AudioStream borrow(SDL_AudioStream *)` (neither owns nor observes, today).
- callbacks: `using Callback = std::function<void(AudioStream &stream, int additionalAmount, int totalAmount)>`; `setGetCallback`, `setPutCallback` store a registration attached to the stream's `ObjectState` (`detail::getObjectState(SDL_GetAudioStreamProperties(s))`, keys `&g_callbackKeys[0]` / `[1]` in `src/AudioStream.cpp`); the callback receives a borrowed `AudioStream`. The owner clears both callbacks in SDL (which waits for a call in progress under the stream lock) before `SDL_DestroyAudioStream`. Callbacks set before `SDL_Quit` stop at `SDL_Quit` (properties swept); a stream whose properties existed before `SDL_Quit` cannot get new callbacks (its properties ID is stale).
- other members: formats, gain, frequency ratio, channel maps, `putData`, `putPlanarData`, `putDataNoCopy`, `getData`, `getAvailable`, `getQueued`, `flush`, `clear`, `getProperties`, `lock()`, statics `loadWAV`, `mix`, `convertSamples`, `getFormatName`, `getSilenceValue`. An empty stream fails each call with SDL's `Parameter 'stream' is invalid`.
- existing tests that must keep passing unchanged (do not weaken or delete): all of `test/AudioStreamTest.cpp`, notably `AudioStreamLifetime.StreamSurvivesQuit` (a stream created with no subsystem initialized keeps working after `SDL_Quit` and its owner still destroys it), `AudioStreamLifetime.CallbacksEndAtQuit`, `AudioStreamLifetime.CompletionRunsWhenDestroyedAfterQuit`, `AudioStreamTest.CreatesWithoutAudio` (creating a stream must not initialize audio), `AudioStreamTest.BorrowNeverDestroys`. Top-of-file comment says the file runs with no subsystem; new device tests that initialize audio must quit SDL in `TearDown` (or go in a new test file, e.g. `test/AudioStreamDeviceTest.cpp`).

### SDL facts (SDL 3.4.20; paths under `build/_deps/sdl3-src/src/`)
- `audio/SDL_audio.c:185-202` `OnAudioStreamCreated`: a stream joins SDL's `existing_streams` list only if audio is initialized when it is created. A stream created with audio uninitialized is never destroyed by SDL.
- `audio/SDL_audio.c:1117-1164` `SDL_QuitAudio`: destroys each listed stream if `stream->simplified` (made by `SDL_OpenAudioDeviceStream`) or its boolean property `SDL_PROP_AUDIOSTREAM_AUTO_CLEANUP_BOOLEAN` (default true) is true; otherwise unlinks it and leaves it alive. Then destroys every device. `SDL_Quit` runs subsystem quits (incl. audio) before `SDL_QuitProperties`; then the final sweep destroys the properties of every stream that still exists (the stream stays allocated, its `props` ID goes stale).
- `audio/SDL_audiocvt.c:1514-1539` `SDL_DestroyAudioStream`: destroys the stream's properties first; then, if `simplified` and still bound, `SDL_CloseAudioDevice(bound device)` (closes the device); else unbinds. `SDL_DestroyAudioStream(nullptr)` is a no-op.
- `audio/SDL_audio.c:357-367` device instance IDs come from a static counter outside `current_audio` that is never reset, so IDs are never reused, even across audio restarts or `SDL_Quit`. Bit 1 set = physical, clear = logical; bit 0 set = playback. `SDL_IsAudioDevicePhysical`/`SDL_IsAudioDevicePlayback` only test bits. Defaults: `SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK` = `0xFFFFFFFF`, `SDL_AUDIO_DEVICE_DEFAULT_RECORDING` = `0xFFFFFFFE`.
- `audio/SDL_audio.c:412-461` `ObtainLogicalAudioDevice`: fails with `Audio subsystem is not initialized` when audio is down, `Invalid audio device instance ID` for a stale/unknown ID. It takes the physical device's lock.
- `audio/SDL_audio.c:1894` `SDL_OpenAudioDevice(devid, spec)`: fails with `Audio subsystem is not initialized` (it does NOT initialize audio). Accepts a physical ID, a default ID, or a logical ID (makes another logical device on the same physical device). Returns a new logical ID each call; any number may be open on one physical device. A logical device opened this way starts unpaused.
- `audio/SDL_audio.c:1725-1740` `SDL_CloseAudioDevice`: destroys the logical device (unbinds its streams without destroying them); closes the physical device when its last logical device goes. Closing an `SDL_OpenAudioDeviceStream` device directly leaves the stream alive but unbound ("orphaned").
- `audio/SDL_audio.c:1965-1996` pause/resume/paused act on logical IDs only. `:1998-2023` gain: `SDL_GetAudioDeviceGain` returns -1.0f on failure; `SDL_SetAudioDeviceGain` has `CHECK_PARAM(gain < 0.0f)` → `Parameter 'gain' is invalid`.
- `audio/SDL_audio.c:2025-2048` `SDL_SetAudioPostmixCallback(devid, cb, userdata)`: per logical device; takes the device lock. The device thread holds that lock while it calls the postmix (`SDL_PlaybackAudioThreadIterate`, `:1188`, locks `device->lock` at its start), so setting `nullptr` returns only after a call in progress finished. There is no cleanup callback: the callable must stay alive until the postmix is cleared or the device closed. Postmix runs for every unpaused logical device on each device iteration, with or without bound streams. Signature `void (SDLCALL *)(void *userdata, const SDL_AudioSpec *spec, float *buffer, int buflen)`; spec format is always `SDL_AUDIO_F32`.
- `audio/SDL_audio.c:2050-2141` `SDL_BindAudioStreams(devid, streams, n)`: n==0 → true; `CHECK_PARAM(n < 0)` → `Parameter 'num_streams' is invalid`; `CHECK_PARAM(!streams)` → `Parameter 'streams' is invalid`; `CHECK_PARAM(SDL_IsAudioDevicePhysical(devid))` → `Audio streams are bound to device ids from SDL_OpenAudioDevice, not raw physical devices`. Non-CHECK_PARAM failures: `Cannot change stream bindings on device opened with SDL_OpenAudioDeviceStream`, `Stream #%d is NULL`, `Stream #%d is already bound to a device`, `Cannot change binding on a stream created with SDL_OpenAudioDeviceStream`. All or nothing. `SDL_BindAudioStream` = `SDL_BindAudioStreams(devid, &stream, 1)`. `SDL_UnbindAudioStreams(streams, n)` returns void; ignores n<=0/null and streams of `SDL_OpenAudioDeviceStream` devices.
- `audio/SDL_audio.c:2222-2240` `SDL_GetAudioStreamDevice`: `CHECK_PARAM(!stream)` → `Parameter 'stream' is invalid`; unbound → returns 0 with `Audio stream not bound to an audio device`. `SDL_PauseAudioStreamDevice`, `SDL_ResumeAudioStreamDevice`, `SDL_AudioStreamDevicePaused` call `SDL_GetAudioStreamDevice` then the device function.
- `audio/SDL_audio.c:2242-2300` `SDL_OpenAudioDeviceStream(devid, spec, callback, userdata)`: opens a logical device, sets it paused, creates a stream (playback: src=spec, dst=device spec; recording: src=device spec, dst=spec; null spec = device spec), binds it, marks both `simplified`, and sets `callback` as the stream's GET callback for playback or PUT callback for recording.
- `audio/SDL_audio.c:1592` `SDL_GetAudioDeviceName` returns `const char *` that SDL owns (freed when the device goes or audio quits) — copy it. `:1634` `SDL_GetAudioDeviceFormat(devid, spec, sample_frames)` `CHECK_PARAM(!spec)` → `Parameter 'spec' is invalid`; works on physical, default and logical IDs. `:1654` `SDL_GetAudioDeviceChannelMap(devid, &count)` returns an `SDL_free` array, or NULL with count = channels when the device uses the default order (not an error). `:1498` `SDL_GetAudioPlaybackDevices`/`RecordingDevices(&count)` return an `SDL_free` array of physical IDs (NULL with an error when audio is down). `SDL_GetNumAudioDrivers`, `SDL_GetAudioDriver(index)`, `SDL_GetCurrentAudioDriver` return static strings (NULL when out of range / not initialized); return them as `char const *` like `Video::getDriverName`/`getCurrentDriver`.
- drivers: `dummy` and `disk` are compiled on Windows and on the headless Linux preset, and are demand-only (used only when named by `SDL_HINT_AUDIO_DRIVER` or the `SDL_AUDIO_DRIVER` environment variable, which beats the hint). `dummy` has one default playback and one default recording physical device; recording returns silence; `SDL_HINT_AUDIO_DUMMY_TIMESCALE` (float string) scales its per-buffer delay. `disk` writes playback to the file named by `SDL_HINT_AUDIO_DISK_OUTPUT_FILE` (default `sdlaudio.raw` in the cwd) in the device's format, starting when the physical device opens and writing silence whenever no unpaused logical device has data; it reads recording from `SDL_HINT_AUDIO_DISK_INPUT_FILE`; `SDL_HINT_AUDIO_DISK_TIMESCALE` scales its delay. The file closes when the physical device closes (last logical device closed). With a single bound stream whose format equals the device format, logical gain 1 and no postmix, data is copied byte for byte.
- hints are reset by `SDL_Quit`; set the driver hint before each audio initialization. Without the hint, a test on Windows would open real hardware — every test that initializes audio sets `SDL_HINT_AUDIO_DRIVER` first.

## Constraints

### Kernel addition (`Lifetime.h` / `Lifetime.cpp`)
- add `bool ObjectState::wasDestroyed() const noexcept`: true once the object's properties were destroyed while the block's session was still current (SDL destroyed the object, or its owner did); false while they exist and when they were destroyed only by `SDL_Quit`'s final properties sweep (the object itself may still exist). Implementation: a new `std::atomic<bool> destroyed_{false}`; in `releaseHolder`, `if (isCurrentSession(holder->state->session_)) holder->state->destroyed_.store(true);` before `alive_.store(false)`. No SDL call in the cleanup. `alive()` semantics are unchanged; no other kernel behavior changes.

### `AudioStream` observation (deliverable 3)
- an `AudioStream` (owner or borrowed) holds `std::shared_ptr<detail::ObjectState> state_` when `SDL_WasInit(SDL_INIT_AUDIO) != 0` at the moment it takes the stream (creating constructor — checked AFTER `SDL_CreateAudioStream`; adopting constructor; `borrow`; `openDevice`). Otherwise it installs nothing and creates no properties (kernel rule 4: a stream created without audio can only be destroyed by its owner), preserving `AudioStreamTest.CreatesWithoutAudio` and `AudioStreamLifetime.StreamSurvivesQuit`.
- if `getObjectState` fails, an owner destroys the stream and is empty (a borrowed handle is empty).
- `get()` returns `nullptr` when `state_ && state_->wasDestroyed()`, else `stream_`. So: empty after audio quit destroyed it (by the last hold going or inside `SDL_Quit`), empty after any destroy by another owner (borrowed handles); still valid after `SDL_Quit` if it survived (created without audio, or `SDL_PROP_AUDIOSTREAM_AUTO_CLEANUP_BOOLEAN` false).
- every member reaches SDL through `get()`. A destroy/reset/release of an owner whose stream SDL destroyed makes no SDL call. A `Lock` whose stream SDL destroyed ends without calling `SDL_UnlockAudioStream` (the LockState must be able to tell, e.g. by holding the state block).
- the borrowed `AudioStream` passed to get/put callbacks may be built without a properties lookup (the stream is alive and locked for the call); `borrow(raw)` itself observes per the rule above. Update the `borrow` doc (it no longer "neither owns nor observes" when audio is up) and the class `@note`.
- moves, `swap`, `release`, `reset` carry `state_` (and `hold_`, below).

### `AudioStream` device members (deliverable 2)
- `[[nodiscard]] static AudioStream openDevice(SDL_AudioDeviceID device, SDL_AudioSpec const *spec = nullptr, Callback callback = {}) noexcept`: takes `detail::SubsystemHold(SDL_INIT_AUDIO)` FIRST (empty result if it fails), calls `SDL_OpenAudioDeviceStream(device, spec, nullptr, nullptr)`, installs observation, then if `callback` is non-empty sets it as the get callback (playback device, `SDL_IsAudioDevicePlayback(getDevice())`) or put callback (recording) through the existing callback machinery — safe because the device starts paused. Any failure destroys the stream (which closes its device) and returns empty. The stream keeps the hold (member `detail::SubsystemHold hold_`) for its lifetime, so audio can then quit only via `SDL_Quit`; the owner destroys the stream BEFORE dropping the hold. `release()` drops the hold (releasing the last audio hold quits audio, which destroys the released stream — document as `Window::release` does).
- `SDL_AudioDeviceID getDevice() const noexcept` (wraps `SDL_GetAudioStreamDevice`; read-only: the device ID of a bound stream, 0 if unbound or empty), `bool pauseDevice() noexcept`, `bool resumeDevice() noexcept`, `bool isDevicePaused() const noexcept`. Empty stream → fail with `Parameter 'stream' is invalid` before any SDL call.
- document with `@warning` that closing an `openDevice` stream's device directly (raw `SDL_CloseAudioDevice` or an `AudioDevice` adopting `getDevice()`) orphans the stream.
- `AudioStream.h` must not include `AudioDevice.h` (`AudioDevice.h` includes `AudioStream.h`).

### `AudioDevice` (deliverable 1) — new `include/Sdlx/AudioDevice.h`, `src/AudioDevice.cpp`, `test/AudioDeviceTest.cpp`
- move-only owner of a logical `SDL_AudioDeviceID`. Members: `SDL_AudioDeviceID id_ = 0`, `bool owns_ = false`, `detail::SubsystemHold hold_`, `detail::CallbackRegistration<void(SDL_AudioSpec const *, float *, int)> postmix_` (or equivalent adapter).
- `[[nodiscard]] static AudioDevice open(SDL_AudioDeviceID device = SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, SDL_AudioSpec const *spec = nullptr) noexcept`: takes the audio hold first, then `SDL_OpenAudioDevice`; empty on failure.
- `explicit AudioDevice(SDL_AudioDeviceID device = 0) noexcept` adopts a logical ID: nonzero → take an audio hold; if the hold fails, `SDL_CloseAudioDevice(device)` (ownership was transferred) and stay empty (same pattern as `Cursor(SDL_Cursor *)` in `src/Cursor.cpp`).
- `[[nodiscard]] static AudioDevice borrow(SDL_AudioDeviceID device) noexcept`: neither closes nor holds audio; SDL rejects stale IDs (IDs are never reused), so no observation.
- `get()`: owner → `hold_ ? id_ : 0` (reads 0 after `SDL_Quit`, when the hold is stale); borrowed → `id_`. `operator bool` = `get() != 0`. `owns()`.
- destroy (destructor, `reset`, move-assign): if owner and `get() != 0`: clear the postmix in SDL if one is set (`SDL_SetAudioPostmixCallback(id, nullptr, nullptr)`, which waits for a call in progress), `SDL_CloseAudioDevice(id)`; then unregister the postmix callable; then drop the hold. After `SDL_Quit`: no SDL call, callable unregistered. Never call SDL on ID 0.
- `release()`: clears the postmix in SDL (if set) before unregistering it, drops the hold, returns the ID (0 if empty). `reset(SDL_AudioDeviceID = 0)`, `swap`.
- members on the held logical device: `bool pause()`, `bool resume()`, `bool isPaused() const`, `float getGain() const` (-1.0f on failure), `bool setGain(float gain)` (refuse `gain < 0.0f` first with `Parameter 'gain' is invalid`), `bool getFormat(SDL_AudioSpec &spec, int *sampleFrames = nullptr) const`, `std::vector<int> getChannelMap() const` (empty = default order or failure), `std::string getName() const` (empty on failure), `bool isPlayback() const`.
- `using PostmixCallback = std::function<void(SDL_AudioSpec const &spec, float *buffer, int buflen)>`; `bool setPostmixCallback(PostmixCallback callback) noexcept`: empty callable clears. Order: register new → `SDL_SetAudioPostmixCallback` with the new key (on failure unregister the new and keep the old) → only then unregister the old (SDL has returned, so no call into the old is in progress). Refused (returns false with an `SDL_SetError` message) on an empty or borrowed `AudioDevice` — only an owner can keep the callable alive. Doc: runs on the device's audio thread with the device lock held; buffer is F32 interleaved; a callable that throws terminates the program.
- binding: `bool bind(AudioStream &stream) noexcept`; `bool bind(std::vector<std::reference_wrapper<AudioStream>> const &streams) noexcept` (all or nothing; an empty vector returns true). Before the SDL call, refuse a physical device ID with SDL's message `Audio streams are bound to device ids from SDL_OpenAudioDevice, not raw physical devices` (SDL checks it only with CHECK_PARAM). An empty `AudioDevice` (ID 0, a logical-bit value) needs no Sdlx check: SDL's unconditional `ObtainLogicalAudioDevice` fails it with `Invalid audio device instance ID`. An empty `AudioStream` in the list is passed as nullptr and fails with SDL's unconditional `Stream #%d is NULL`. `static void unbind(AudioStream &stream) noexcept`; `static void unbind(std::vector<std::reference_wrapper<AudioStream>> const &streams) noexcept`.
- statics (any physical, default or logical ID; require audio initialized — they take no hold; document that): `static std::vector<SDL_AudioDeviceID> getPlaybackDevices()`, `getRecordingDevices()`, `static std::string getName(SDL_AudioDeviceID)`, `static bool getFormat(SDL_AudioDeviceID, SDL_AudioSpec &spec, int *sampleFrames = nullptr)`, `static std::vector<int> getChannelMap(SDL_AudioDeviceID)`, `static bool isPhysical(SDL_AudioDeviceID)`, `static bool isPlayback(SDL_AudioDeviceID)`, `static int getNumDrivers()`, `static char const *getDriverName(int index)`, `static char const *getCurrentDriver()`. All `noexcept`.
- header includes `AudioStream.h`, `Lifetime.h`, `Memory.h`, `<SDL3/SDL.h>`, `<functional>`, `<string>`, `<vector>` — whatever it uses; must compile on its own.

### Functions to wrap (all 27 must be called from `src/` or `include/Sdlx/`; none goes to `docs/sdl-exclusions.txt`)
| SDL function | Sdlx |
|---|---|
| `SDL_GetNumAudioDrivers` | `AudioDevice::getNumDrivers` |
| `SDL_GetAudioDriver` | `AudioDevice::getDriverName` |
| `SDL_GetCurrentAudioDriver` | `AudioDevice::getCurrentDriver` |
| `SDL_GetAudioPlaybackDevices` | `AudioDevice::getPlaybackDevices` |
| `SDL_GetAudioRecordingDevices` | `AudioDevice::getRecordingDevices` |
| `SDL_GetAudioDeviceName` | `AudioDevice::getName` (static and member) |
| `SDL_GetAudioDeviceFormat` | `AudioDevice::getFormat` (static and member) |
| `SDL_GetAudioDeviceChannelMap` | `AudioDevice::getChannelMap` (static and member) |
| `SDL_IsAudioDevicePhysical` | `AudioDevice::isPhysical` |
| `SDL_IsAudioDevicePlayback` | `AudioDevice::isPlayback` (static and member) |
| `SDL_OpenAudioDevice` | `AudioDevice::open` |
| `SDL_CloseAudioDevice` | `AudioDevice` destroy |
| `SDL_PauseAudioDevice`, `SDL_ResumeAudioDevice`, `SDL_AudioDevicePaused` | `AudioDevice::pause`, `resume`, `isPaused` |
| `SDL_GetAudioDeviceGain`, `SDL_SetAudioDeviceGain` | `AudioDevice::getGain`, `setGain` |
| `SDL_SetAudioPostmixCallback` | `AudioDevice::setPostmixCallback` |
| `SDL_BindAudioStream`, `SDL_BindAudioStreams` | `AudioDevice::bind` (both overloads) |
| `SDL_UnbindAudioStream`, `SDL_UnbindAudioStreams` | `AudioDevice::unbind` (both overloads) |
| `SDL_OpenAudioDeviceStream` | `AudioStream::openDevice` |
| `SDL_GetAudioStreamDevice` | `AudioStream::getDevice` |
| `SDL_PauseAudioStreamDevice`, `SDL_ResumeAudioStreamDevice`, `SDL_AudioStreamDevicePaused` | `AudioStream::pauseDevice`, `resumeDevice`, `isDevicePaused` |

### Tests
- headless: every test that initializes audio sets `SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy")` (or `"disk"` plus `SDL_HINT_AUDIO_DISK_OUTPUT_FILE` = a unique file under `std::filesystem::temp_directory_path()`, removed at the end) before initializing, and quits SDL in `TearDown`. Initialize audio through `Sdlx::Subsystem(SDL_INIT_AUDIO)` (`include/Sdlx/Subsystem.h`), a `detail::SubsystemHold`, or a wrapper's own hold. Never real hardware, never UI. Waiting on the audio thread: poll with a deadline (5 s) and `SDL_Delay`/`std::this_thread::sleep_for`, never an unbounded wait; set `SDL_HINT_AUDIO_DUMMY_TIMESCALE`/`SDL_HINT_AUDIO_DISK_TIMESCALE` only if it helps and keep output files small.
- coverage per class: creation, failure (audio down → `Audio subsystem is not initialized`; stale ID → `Invalid audio device instance ID`), the empty object, moves, `release`/`reset`/`borrow`, every member and static. AudioDevice tests may query stream-side state with raw SDL calls (`SDL_GetAudioStreamDevice(stream.get())`) so they do not depend on the new `AudioStream` members.
- the disk byte-exact test opens a `disk` playback device, reads its format with `getFormat`, makes a stream whose src and dst are that format, puts a known sample sequence that contains no silence-valued sample, binds, resumes, waits until `getQueued()` is 0, closes the device (closes the file), then asserts the file contains the exact byte sequence contiguously (the driver may have written silence before and after it).
- required tests (exact names; GoogleTest suite.name; more tests are welcome). Each asserts what its name says:
  - `test/LifetimeTest.cpp`: `LifetimeObjectState.WasDestroyedDistinguishesTheQuitSweep` (explicit `SDL_DestroyProperties` → `wasDestroyed()` true; a block whose properties only `SDL_Quit` swept → `alive()` false and `wasDestroyed()` false). New fixture `LifetimeSdlBehaviorAudio` (dummy driver; `TearDown` → `SDL_Quit`): `AudioQuitDestroysStreamsCreatedWithAudio`, `StreamCreatedWithoutAudioSurvivesAudioQuit`, `AutoCleanupFalseKeepsStreamThroughQuit`, `StreamPropertiesDestroyedBeforeGlobalAtQuit` (a stream created with audio: its properties' cleanup runs before the global properties' cleanup during `SDL_Quit`), `DeviceIdsAreNeverReused` (across an audio restart; the old ID fails with `Invalid audio device instance ID`), `ClosingDeviceUnbindsStreams` (stream alive, `SDL_GetAudioStreamDevice` → 0), `DestroyingDeviceStreamClosesDevice`.
  - `AudioStreamLifetime.EmptyAfterAudioQuits`, `AudioStreamLifetime.EmptyAfterQuitWithAudio`, `AudioStreamLifetime.AutoCleanupFalseSurvivesQuit`, `AudioStreamLifetime.CreatedBeforeAudioSurvivesAudioQuit`, `AudioStreamLifetime.DeviceStreamHoldsAudio`, `AudioStreamLifetime.DestroyingDeviceStreamClosesItsDevice`, `AudioStreamLifetime.BorrowEmptyAfterOwnerDestroys`.
  - `AudioDeviceLifetime.EmptyAfterQuit` (empty, no close call, callable released), `AudioDeviceLifetime.HoldsAudio`, `AudioDeviceLifetime.ClosingUnbindsWithoutDestroyingStreams`, `AudioDeviceLifetime.DestroyingStreamUnbindsIt`, `AudioDeviceLifetime.PostmixClearedBeforeCallableReleased` (postmix observed running on a non-test thread; after clearing or closing, a `std::weak_ptr` to state captured by the callable is expired).
  - `AudioDeviceDiskTest.PlaybackWritesExactBytes`.

### Documentation (same milestone)
- `README.md` Status list: add an `AudioDevice` item (devices, enumeration, pause/resume/gain, postmix callback, binding) and update the `AudioStream` item (no longer "with no audio device needed" only: `openDevice`, empty after audio quit).
- `CLAUDE.md`: add `AudioDevice` to the RAII class list in the first paragraph; replace the `AudioStream` "Things that aren't obvious" bullet's statements this milestone reverses ("SDL does destroy the streams created while audio is initialized when audio quits, so destroy such an AudioStream first"; "`AudioStream::borrow` neither owns nor observes") with the new observation rule; add one bullet for `AudioDevice` (hold, session via stale hold, no observation because IDs are never reused, postmix cleared before its callable goes, owner-only postmix, `openDevice` owns its device, statics need audio up); mention `ObjectState::wasDestroyed` in the lifetime kernel bullet.
- `DEVELOPMENT.md`: one line for `AudioDevice` in the Architecture class list (next to the `AudioStream` line); optionally one sentence in Testing on the `dummy`/`disk` audio drivers. Nothing about progress.

### Global
- C++17, no extensions; no warnings (CI uses warnings as errors); every public header compiles on its own.
- no existing test is weakened or deleted; a test whose subject's API changed is rewritten to the new API.
- do not change `project(... VERSION ...)` in `CMakeLists.txt`, `CMakePresets.json`, CI workflows, or anything under `build/`. Nothing is pushed. No `sudo`.
- an SDL behavior that contradicts this brief is a finding: stop and report it (`needs-human` / amendment note) with evidence, do not work around it.

## Assumptions
- SDL stays pinned at `release-3.4.20`; the line numbers above match `build/_deps/sdl3-src/`.
- the `dummy` and `disk` audio drivers are compiled into SDL on both Windows and the WSL `ci-linux` build.
- WSL Ubuntu (`check-linux.sh`) has its dependency cache from earlier milestones.
- the session advances before any non-global properties cleanup in `SDL_Quit` (asserted today by `LifetimeSdlBehaviorQuit` / `LifetimeSdlBehaviorWindow.QuitRunsWindowCleanupBeforeGlobalPropertiesCleanup`; re-asserted for streams by `LifetimeSdlBehaviorAudio.StreamPropertiesDestroyedBeforeGlobalAtQuit`).

## Out of scope
- audio hints other than the driver/disk/timescale hints used by tests; SDL_mixer; joystick, gamepad, timer (later milestones).
- changes to other wrappers beyond the `ObjectState::wasDestroyed` kernel addition.
- an `AudioDevice` wrapper for physical devices (physical IDs are plain `SDL_AudioDeviceID` values used with statics).
- clang-format, clang-tidy, Doxygen runs as gates (still project rules: keep code formatted-compatible and Doxygen-clean).

## Definition of Done (project)
```dod
# Windows build and all tests
cmd: bash tools/build-and-test.sh
expect: exit 0
# Linux build and all tests in WSL
cmd: bash tools/check-linux.sh
expect: exit 0
# SDL_audio.h is fully wrapped
cmd: cmake -DHEADERS=SDL_audio.h -P tools/SdlCoverage.cmake
expect: exit 0
# AudioDevice tests exist and pass
cmd: ctest --test-dir build -C Release -R '^AudioDevice' --no-tests=error
expect: exit 0
# AudioStream lifetime tests exist and pass
cmd: ctest --test-dir build -C Release -R '^AudioStreamLifetime' --no-tests=error
expect: exit 0
# Required tests all exist
cmd: ctest --test-dir build -C Release -N -R '^(LifetimeObjectState\.WasDestroyedDistinguishesTheQuitSweep|LifetimeSdlBehaviorAudio\.(AudioQuitDestroysStreamsCreatedWithAudio|StreamCreatedWithoutAudioSurvivesAudioQuit|AutoCleanupFalseKeepsStreamThroughQuit|StreamPropertiesDestroyedBeforeGlobalAtQuit|DeviceIdsAreNeverReused|ClosingDeviceUnbindsStreams|DestroyingDeviceStreamClosesDevice)|AudioStreamLifetime\.(EmptyAfterAudioQuits|EmptyAfterQuitWithAudio|AutoCleanupFalseSurvivesQuit|CreatedBeforeAudioSurvivesAudioQuit|DeviceStreamHoldsAudio|DestroyingDeviceStreamClosesItsDevice|BorrowEmptyAfterOwnerDestroys)|AudioDeviceLifetime\.(EmptyAfterQuit|HoldsAudio|ClosingUnbindsWithoutDestroyingStreams|DestroyingStreamUnbindsIt|PostmixClearedBeforeCallableReleased)|AudioDeviceDiskTest\.PlaybackWritesExactBytes)$' | grep -cE 'Test +#[0-9]+:'
expect: 21
# Required tests pass
cmd: ctest --test-dir build -C Release -R '^(LifetimeObjectState\.WasDestroyedDistinguishesTheQuitSweep|LifetimeSdlBehaviorAudio\..*|AudioStreamLifetime\..*|AudioDeviceLifetime\..*|AudioDeviceDiskTest\..*)$' --no-tests=error
expect: exit 0
# Header is listed and documented
cmd: grep -q 'AudioDevice\.h' CMakeLists.txt && grep -q 'AudioDevice' README.md && grep -q 'AudioDevice' CLAUDE.md && grep -q 'AudioDevice' DEVELOPMENT.md
expect: exit 0
# No audio exclusions were added
cmd: grep -c 'Audio' docs/sdl-exclusions.txt || true
expect: 0
# The version is unchanged
cmd: grep -c 'VERSION 0.1.0' CMakeLists.txt
expect: 1
```
