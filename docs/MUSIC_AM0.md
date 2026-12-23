# AM0: SunVox feasibility and plugin contract

Status: local audio/resource/relocation checks passed; Windows production admission remains open.
Completed: SDK/licence audit, native/browser mixing and lifecycle stress, signed local relocation and draft contract.
Open: actual MSVC/Windows mixer run, production packaging and physical/cross-browser qualification.
Done when: platform admission and resource gates pass, with the v1 contract ready for AM1.
Next: review the implemented AM1 audition; retain Windows checks as a production-admission gate.
Owner: [adaptive music plan](ADAPTIVE_MUSIC_PLAN.md); [draft contract](MUSIC_PLUGIN_V1_PROPOSAL.md).

This document records the AM0 feasibility baseline. Its opt-in setup and production-dependency
conclusions below are historical and superseded by the required pinned dependency described in
[the music guide](MUSIC.md#sunvox-build-dependency). An empty `PROTEUS_SUNVOX_SDK` now fetches
the SDK; it no longer disables SunVox.

## Decision and scope

Continue evaluating SunVox for AM1; do not adopt it in production or start a private XM fork.
The local results demonstrate public note/controller/release control and one shared raylib
mixer, including the actual Emscripten raylib audio implementation. They do not establish a
finished soundtrack, game integration, a complete plugin implementation or full platform fit.
No fixed soundtrack, default, saved preference or production dependency changes in this step.

The first bank format is bounded declarative synth data constructed by the host, rather than
opaque SunVox project imports. This deliberately narrows the editor-to-runtime path: custom
binary graphs/samples require a separately qualified importer later. It does not restrict
composition to built-in tracks: Lua can generate new scores and their mood variations, and a
package can define its own permitted voice parameters. Revisit bank expressiveness after
AM1 listening; do not mistake an engineering oscillator probe for the intended soundtrack.

## Pinned SDK and distribution

Primary sources: [developer SDK/API](https://warmplace.ru/soft/sunvox/sunvox_lib.php),
[SDK readme](https://raw.githubusercontent.com/warmplace/sunvox_dll/master/sunvox_lib/docs/readme.txt)
and the actual 2.1.4d archive headers, source and licence files. The online reference is newer
than parts of the archive; compile against the pinned header, not copied website declarations.

Archive: `https://warmplace.ru/soft/sunvox/sunvox_lib-2.1.4d.zip`.
SHA-256: `abe851de9d65a10e06673bf33257154591a2ff63ad2bb298488a5941cc5f4057`.
The vendor replaced the archive on 2026-12-23; the [music guide](MUSIC.md#sunvox-build-dependency)
has the current checksum and licence.
The archive's SDK root is `sunvox_lib/sunvox_lib`; source libraries are its siblings.
The runtime reports `0x020104`; the suffix is not encoded, so a version check cannot replace
archive verification. [The helper](../tools/music_am0_sdk.py) verifies the archive before extraction.
It does not download anything. Normal builds do not fetch/link SunVox; no SDK binaries are tracked.

The prebuilt SDK's `docs/license/LICENSE.txt` permits commercial use and requires:

```text
Powered by SunVox (modular synth & tracker)
Copyright (c) 2008 - 2026, Alexander Zolotov <nightradio@gmail.com>, WarmPlace.ru
```

It additionally requires the other TXT files in that directory: `libflac.txt`, `sundog.txt`,
`tremor.txt`. Ship the directory intact with prebuilt-dependent artifacts and retain the
credit in product documentation/materials. The browser spike copies it and links the notice.
Source `lib_sunvox/LICENSE` and SunDog are separately MIT; this does not erase the prebuilt
SDK's distribution requirements or auxiliary library notices. No legal interpretation beyond
those explicit distribution terms or upstream approval is claimed.

| Artifact | Finding | Actual verification |
| --- | --- | --- |
| macOS ARM64/x64 dylibs | Separate architectures; ARM64 minimum OS 11.0; system framework/libc++ dependencies | ARM64 C17 compile, offline and Core Audio mixer passed; x64 runtime, universal packaging/signing pending |
| Windows x86/x64 DLLs | Public stdcall C ABI; header uses LoadLibrary/GetProcAddress; SDK includes MSVC sample | Inspected; MSVC and Windows execution not available here |
| Linux shared libraries | x86/x64/ARM/ARM64 supplied | Inspected; runtime not exercised |
| Browser | Separate JS/Wasm engine, stereo float pull API | Emscripten 6.0.12 + Chromium passed in isolated raylib harness |
| Source/static builds | Source and build scripts supplied; static build possible | Not built or required by this spike |

Native header users include dlfcn.h (Unix) or windows.h (Windows) before `sunvox.h` for its
loader helpers. Load from an explicit trusted absolute application path, not the default
working-directory/DLL search. Keep Windows SDK inclusion inside the backend translation unit
so Windows/raylib name collisions do not leak into application code. Future packaging must
copy the correct architecture and notices, sign macOS artifacts and test relocatable launches.

## Native probe

The opt-in [native probe](../tools/music_am0_native.c) builds a Generator -> Filter -> Output
chain using public calls. It sends MIDI60 as SunVox NN49, opens cutoff from 400 to 8000 Hz at
0.5 simulated seconds, sends note-off at one second and checks for a release tail then silence.
Attack is 15.625 ms, release 250 ms, polyphony four. SDK event timestamps derive from rendered
frames. In device mode, SDK rendering runs only in the music stream callback; another callback
runs the game's actual boat engine/water synthesiser, and a public mixed processor captures
96,000 output frames. No game window or private raylib symbols are used. The fixed-length device capture explicitly
rejects output rates other than 48 kHz, rather than mislabelling resampled output.

All graph creation/controller setup happens before streams start. ONE_THREAD is valid only
because the render owner makes all SDK calls while running; a production request queue is
AM2 work. Sampled thread stacks diagnosed an initial probe-only WaitTime stall (raylib's GLFW
clock was uninitialised without a window); the probe now uses a bounded POSIX wait for device
completion. It is a manual device check, not a wall-clock-dependent CTest.

Run from the repository root after downloading the pinned archive explicitly:

```sh
python3 tools/music_am0_sdk.py /path/to/sunvox_lib-2.1.4d.zip build/sunvox-sdk
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug \
  -DPROTEUS_SUNVOX_SDK="$PWD/build/sunvox-sdk/sunvox_lib/sunvox_lib"
cmake --build build --target music_am0_native -j
./build/music_am0_native \
  "$PWD/build/sunvox-sdk/sunvox_lib/sunvox_lib/macos/lib_arm64/sunvox.dylib" \
  build/am0-offline.wav
./build/music_am0_native \
  "$PWD/build/sunvox-sdk/sunvox_lib/sunvox_lib/macos/lib_arm64/sunvox.dylib" \
  build/am0-device.wav --device
```

The probe target supports macOS and Linux x64; use the corresponding SDK library path for
Linux/x64. Windows is intentionally not marked qualified by that target. Disable the optional
probe with `-DPROTEUS_SUNVOX_SDK=`. SDK extraction and WAVs stay under ignored build output.

The [MSVC smoke](../tools/music_am0_msvc.c) is prepared but **not compiled or executed** here.
In an x64 Visual Studio developer shell, with the verified SDK extracted, run:

```bat
cl /std:c17 /I C:\sdk\sunvox_lib\sunvox_lib\headers tools\music_am0_msvc.c /Fe:build\music_am0_msvc.exe user32.lib
build\music_am0_msvc.exe C:\sdk\sunvox_lib\sunvox_lib\windows\lib_x86_64\sunvox.dll
```

It proves only C ABI loading/rendering if it passes. A Windows raylib mixer/relocatable package
run is a further admission check; do not infer either from the supplied DLL or sample project.

## Browser probe

The [build helper](../tools/music_am0_web_build.py) verifies hashes for SDK `sunvox.js`,
`sunvox.wasm` and `sunvox_lib_loader.js`. The SDK runs OFFLINE/FLOAT32, creating no AudioContext.
Its separate Wasm memory renders into preallocated storage, then JS copies PCM into the
Emscripten raylib stream. Raylib alone owns audio output and mixing. An independent raylib
Sound plays at 997 Hz; mixed-output analysis proves its contribution separately from music.

Use an existing Emscripten raylib build from this repository (directory with include/ and
libraylib.a) and the same emcc version as that archive:

```sh
python3 tools/music_am0_web_build.py \
  --sdk build/sunvox-sdk/sunvox_lib/sunvox_lib \
  --raylib build-web/_deps/raylib-build/raylib \
  --emcc /path/to/emsdk/upstream/emscripten/emcc
python3 tools/music_am0_web_check.py --executable /path/to/chromium
python3 tools/music_am0_web_check.py --executable /path/to/chromium --device-rate 44100
```

The check needs Playwright installed in its Python environment. It starts a loopback-only
server, clicks the one-shot probe button and completes by rendered-frame count, with actual
device-rate spectral analysis and a replay-click guard; its 30-second timeout
is a failure deadline. Headless Chromium uses an autoplay override. Physical user activation,
audible listening, Firefox/Safari and main-thread stalls/dropouts remain unverified. The
harness links the actual raylib audio archive, but does not start the full game or exercise
plugin workers. Full game/browser content integration belongs to AM3.

SDK web files add 794,371 uncompressed bytes (699,341 Wasm; 75,371 glue; 19,659 wrapper), about
337,601 bytes gzip in this experiment, before notices and our harness. The PCM copy and
main-thread ScriptProcessor route need sustained-load measurement; AudioWorklet migration is
not implied by this spike. Do not introduce a second audio context to avoid the copy.

## Resource admission probe

The opt-in [budget probe](../tools/music_am0_budget.c) constructs three slots with eight
Generator -> Filter parts each and four held notes per part: 96 simultaneous notes. It renders
480,000 frames (ten simulated seconds) without sleeping or opening a device, reports CPU/wall
cost, verifies finite output, and frees the slots. The target uses -O2 even in Debug.

```sh
cmake --build build --target music_am0_budget -j
/usr/bin/time -l ./build/music_am0_budget \
  "$PWD/build/sunvox-sdk/sunvox_lib/sunvox_lib/macos/lib_arm64/sunvox.dylib" 3
/usr/bin/time -l ./build/music_am0_budget \
  "$PWD/build/sunvox-sdk/sunvox_lib/sunvox_lib/macos/lib_arm64/sunvox.dylib" 0
```

The retained CMake probe on this Mac used 0.267240 CPU seconds for ten seconds of
96-note output (2.672% of rendered duration), peak 0.561714, RMS 0.101112 and no nonfinite
samples. Whole-process maximum RSS was 26,279,936 bytes (25.063 MiB), versus 15,925,248
bytes (15.188 MiB) with the SDK initialised and zero slots. Both are below the 64 MiB target
in this experiment. Repeated runs vary; these are measurements, not timing assertions.

On macOS, time -l measures whole-process maximum RSS; it does not identify engine-owned
allocations or enforce a cap. This candidate-count stress test is evidence for the proposed
limits, not exhaustive worst-case coverage of all waveforms/controller values, browser/Windows
cost, repeated staging or pathological requests. Keep arbitrary engine project files excluded.

## Public controls and package design

Pinned Generator controller indices: volume 0, waveform 1, pan 2, attack 3, release 4,
polyphony 5. Attack/release units are 1/256 second. Allowed waveform mappings are triangle=0,
saw=1, square=2, sine=5. Filter frequency is controller 1, low-pass type is 3 with raw value 0.
Set modulation/LFO/impulse inputs to zero. Keep raw indices within the backend; validate names,
types and ranges at preparation. Raw controller event conversion can quantise 400 to 399 or
8000 to 7999, so use a one-unit tolerance. Note-off preserves releases; cleaning the synth
at every phrase boundary would destroy them.

The [v1 proposal](MUSIC_PLUGIN_V1_PROPOSAL.md) defines exact field names, bounds, semantic controls,
identity, capabilities and fallback, with a [three-file example](examples/music-v1/README.md).
Load-time Lua creates bounded symbolic scores, not PCM. A small declarative JSON bank is a
separate hashed attachment, constructed through allowed SDK nodes after validation. Arbitrary
project/sample decoding is excluded: post-load module inspection cannot bound parser allocations.
The initial 64 MiB/three-slot resource target remains to be measured against worst-case allowed
graphs; it is not an allocator-enforced SunVox limit.

Integration seams to change in later steps:

- `BoatPluginBundle`/native I/O currently acquire manifest and 64 KiB Lua source only; preserve
  source/module limits and add separately owned asset bytes/handles.
- Strict manifest capabilities and descriptor/schema discovery must explicitly add the proposed
  fields. Current manifests correctly reject the example's grants; the proposal is not shipped API.
- Source bundle v2 is text-only; v3 proposes separate small UTF-8 bank attachments, preserving
  ordinary v2 imports. PSTC and worker/staging capacities need explicit version changes.
- Retained revisions share immutable banks; Undo must not create unbounded render slots.
- Core room definitions have a 16 KiB limit and net messages a 1100-byte cap. AM3 sends a tiny
  engine-free presentation reference, not scores/graphs/banks; missing music never blocks a join.

## Evidence — 2026-11-21

macOS 26.6.2, Apple Silicon, AppleClang Debug C17, raylib 6.0:

| Check | Result |
| --- | --- |
| Archive verification/extraction | Passed with the pinned SHA-256 |
| Native controlled offline render | Peak 0.078302 mixed; source 0.095298, effects 0.059529; finite/nonzero |
| Dark/bright/release phases | RMS 0.032969 / 0.053107 / 0.022015; late source peak zero |
| Native Core Audio/raylib capture | 96,000 frames; peak 0.053833, RMS 0.013220; both source streams finite/nonzero; clean exit |
| Chromium 156.0.8078.4, Emscripten 6.0.12 | 96,256 output frames; source peak 0.096436; mix 0.074885; one running context, two closed probe contexts |
| Browser independent effect | 997 Hz source amplitude 0.000021 versus mixed 0.054855 |
| Browser resampling at 44.1 kHz output / 48 kHz source | Passed: 90,112 frames; mixed peak 0.074726 and 997 Hz amplitude 0.053759 |
| Native candidate resource stress | 96 notes / three slots; ten-second render used 0.267240 CPU seconds and 25.063 MiB max process RSS; empty baseline 15.188 MiB |

Offline/device WAVs are engineering captures; no human musical acceptance is recorded. The
native capture verifies mixer output, not a measurement of speakers or physical audio devices.
MSVC, Linux, macOS x64, distribution/signing, cross-browser physical startup and worst-case
resource use remain open. No production backend adoption or remote publication is authorized.

Final local verification: Debug full build passed, including the opt-in native/budget targets.
Full CTest ran all 597 enabled checks in 47.97 seconds: 580 passed inside the sandbox; the
17 local socket/process failures all passed on an unsandboxed rerun in 2.69 seconds. C format,
Python syntax, local documentation links/anchors and the example bank byte count/hash passed.
These checks do not turn the proposed Lua schema into implemented API or qualify Windows.

## Lifecycle and relocation follow-up — 2026-11-21

The next local qualification pass exercises repeated staging, note-off retirement, slot close,
empty reopen and silence checks, rather than only holding one initial bank. The native budget
probe now accepts `3 --cycles 100` after the absolute library path. Across four cycles each
slot covers all 32 combinations: four permitted waveforms, attack 4/500 ms (quantised to
3.90625/500 ms), release 10/2000 ms (11.71875/2000 ms), and cutoff 400/8000 Hz. The maximum
is still three slots, eight parts/slot and four voices/part. All clocks advance by output
frames; the resource stress opens no device and never sleeps.

Native: 100 cycles, 17,414,400 virtual frames; held/release output stayed finite and below
clipping; late output, closed slots and reopened empty slots were silent. Current process RSS
sampled with mach task_info rose from 27,049,984 bytes after initial cleanup to 51,658,752 bytes
(49.266 MiB), then remained exactly at that value throughout the latter 50 cycles. This fits
the 64 MiB candidate target in this run. It establishes an observed plateau, not a formal leak
proof or an allocator-enforced ceiling; RSS includes more than engine-owned allocations.

The separate [browser capacity probe](../tools/music_am0_web_capacity.html) runs through the
same 32 parameter corners for 64 cycles (11,145,216 virtual frames) with held-note, release,
close/reopen and silence checks. Run it with `--capacity` on the existing web checker after
rebuilding the web probe. Chromium 156.0.8078.4 passed. SunVox Wasm linear memory remained
17,039,360 bytes (16.25 MiB) throughout; the final checked virtual rendering took 7,238.2 ms, total 7,265.1 ms.
This is an offline synchronous capacity check, not real-time game-load/dropout qualification.
Wasm memory size is allocator highwater/reserved linear memory, not live-allocation usage;
no growth across this experiment does not prove general leak freedom. The existing 48/44.1 kHz
mixer checks remain separate from this device-free capacity mode.

Local macOS packaging: [the helper](../tools/music_am0_package.py) verifies the SDK binary hash,
copies the probe/library and all licence notices, and ad-hoc signs/verifies both binaries.
The generated package was copied to a path with spaces and launched from an unrelated working
directory; offline and Core Audio/raylib device captures both passed with the prior metrics.
This qualifies isolated ARM64 probe relocation only, not the game's universal/signing/notarised
release pipeline. The helper refuses to overwrite previous evidence.

```sh
python3 tools/music_am0_package.py --sdk build/sunvox-sdk/sunvox_lib/sunvox_lib
./build/music_am0_budget \
  "$PWD/build/sunvox-sdk/sunvox_lib/sunvox_lib/macos/lib_arm64/sunvox.dylib" 3 --cycles 100
python3 tools/music_am0_web_check.py --executable /path/to/chromium --capacity
```

The [Windows helper](../tools/music_am0_windows.ps1) prepares an x64 MSVC C17 ABI probe,
verified SDK extraction, notices and an offline relocation run with spaces, writing logs and
result.json. It explicitly does not qualify raylib Windows mixing or production packaging.
No local MSVC/PowerShell/Wine runner was available and no remote workflow was dispatched.
From the repository in an x64 Visual Studio developer PowerShell:

```powershell
powershell -NoProfile -File tools/music_am0_windows.ps1 `
  -SdkArchive C:\downloads\sunvox_lib-2.1.4d.zip -OutputDirectory build\am0-windows
```

Sequencing adjustment: local AM1 composition/descriptor work can proceed on these bounded
recipes while Windows remains unverified; it neither changes production playback nor adopts
the backend for release. Keep actual MSVC ABI/mixer execution and release packaging as
explicit production-admission gates before AM3/game cutover. This avoids requiring a remote
push/CI run before the musical idea has been auditioned. AM0 is not marked fully complete.

Follow-up verification: Debug full build passed. Full CTest ran all 597 enabled checks in
48.08 seconds: 580 passed in the sandbox, and the 17 socket/process cases all passed in an
unsandboxed rerun (2.66 seconds). Chromium mixing rechecks passed at both 48 and 44.1 kHz;
the final capacity check additionally enforces the proposed memory target and successful
teardown. C formatting, Python syntax and local documentation links/anchors passed. PowerShell
source was reviewed only: no Windows runtime result is implied.
