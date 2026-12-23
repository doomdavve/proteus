# RE1.3 platform and graphics candidates

The proof project `tools/raylib_exit_probe` (removed 2026-12-23, last in commit `1bf8cf6b`) compared three isolated
candidates on the same test scene independently of the game and its CMake graph: **A · Sokol**
(`probe_sokol`: `sokol_app` + `sokol_gfx`), **B · SDL3 + Sokol** (`probe_sdl`: SDL 3.4.22 windowing
+ `sokol_gfx`), and **C · SDL3 + SDL_GPU** (`probe_sdl_gpu`: SDL 3.4.22 windowing + `SDL_GPU` on
native macOS Metal, added in RE1.3b). Production targets and default CMake rules remain unchanged.
The [migration plan](RAYLIB_EXIT_PLAN.md) owns the RE1.4 stack decision.

## Candidate comparison

| Responsibility | A · Sokol (`probe_sokol`) | B · SDL3 platform + Sokol graphics (`probe_sdl`) | C · SDL3 platform + `SDL_GPU` (`probe_sdl_gpu`) |
| --- | --- | --- | --- |
| Native window and presentation | `sokol_app` owns the window and callback loop. `sokol_glue` supplies the Metal device and swapchain to `sokol_gfx`. | Static SDL 3.4.22 owns the window and event loop. A small Objective-C adapter creates the `SDL_MetalView`, assigns the default `MTLDevice` to its `CAMetalLayer`, and passes each `CAMetalDrawable` to `sokol_gfx`. | Static SDL 3.4.22 owns window, swapchain and Metal device via `SDL_CreateGPUDevice` + `SDL_ClaimWindowForGPUDevice`. Pure C17 host (`host_sdl_gpu.c`, zero Objective-C or backend readback glue; cross-backend `SDL_DownloadFromGPUTexture`). |
| macOS floor & loop pacing | **Requires macOS 14.0+**: `sokol_app.h` (`3201beb2`, lines 2829 and 6773) unconditionally uses `CADisplayLink` on macOS Metal with no macOS 13.0 fallback, and locks rendering to vsync (`sokol_app.h:175`). Adopting it requires raising the macOS 13.0 floor and finding a separate path for uncapped benchmarks / `--frames` captures. | **Retains macOS 13.0 floor**: SDL 3.4.22 supports macOS 10.14+ and builds cleanly at `-DCMAKE_OSX_DEPLOYMENT_TARGET=13.0` with zero availability warnings. The application owns the native loop, supporting uncapped benchmarks, hidden capture windows and `--demo --frames`. | **Retains macOS 13.0 floor**: SDL 3.4.22 Metal backend supports macOS 10.14+ and builds cleanly at `-DCMAKE_OSX_DEPLOYMENT_TARGET=13.0` with zero warnings. Application owns the native loop and `SDL_GPU_PRESENTMODE_IMMEDIATE` is supported on macOS (`present_immediate=1`) alongside `VSYNC`, supporting uncapped benchmarks and `--demo --frames`. |
| Linux & Windows (upstream audit) | **X11 only** on Linux (`sokol_app.h` has no Wayland backend, dropping native Weston CI). Windows uses D3D11 (`hlsl5`), Linux uses `SOKOL_GLCORE` (`glsl410`, OpenGL 4.1+ floor). | **Wayland and X11** on Linux via SDL 3.4.22. Still requires a small native swapchain adapter per desktop backend (D3D11 on Windows, OpenGL 4.1 on Linux; not yet tested in RE1.3). | **Wayland and X11** on Linux via SDL 3.4.22. First-class native backends: Metal (macOS), D3D12 (Windows 10+, FL 11_0), Vulkan 1.0+ (Linux/Windows) with no per-OS swapchain adapter code (Windows/Linux runtime not yet tested in RE1.3). |
| Web (Emscripten 6.0.12) | `sokol_app` creates the WebGL 2 canvas context and drives frames via browser callbacks. No Asyncify required. | Pinned SDL 3.4.22 creates an ES 3.0 / WebGL 2 context; `emscripten_set_main_loop` drives frames while SDL pumps events and swaps. No Asyncify required; no `SDL_GPU` dependency. | **Optional / WebGPU-only (not proven):** Pinned SDL 3.4.22 `src/gpu/` implements only `d3d12`, `metal` and `vulkan`; Emscripten configure reports `GPU drivers:` empty. Upstream SDL3 `main` has experimental WebGPU work not present in 3.4.22 and not built/tested here. Adopting `SDL_GPU` treats Web as optional / future WebGPU-only (no WebGL 2). [SDL GPU docs](https://wiki.libsdl.org/SDL3/CategoryGPU) |
| Input and audio (future RE4) | `sokol_app` events and `sokol_audio` float callback. No gamepad/joystick API (separate library needed for axes, pedals and hotplug). Clipboard/paste, focus and browser audio activation need integration checks. | SDL events, gamepad/joystick/hotplug APIs and SDL audio streams (float PCM callback/stream). Browser user-gesture audio resume and native device removal still need integration checks. | Same SDL3 events, gamepad/joystick/hotplug (`SDL_JOYSTICK=ON`) and SDL audio streams (`SDL_AUDIO=ON`). Native device removal and interactive input still need RE4 integration checks. |
| Renderer & shader pipeline | Shared `sokol_gfx` + `sokol-shdc` (`metal_macos` natively, `glsl300es` on WebGL 2; `hlsl5` / `glsl410` later). | Same `sokol_gfx` renderer, shaders and capability fallbacks as A. | `SDL_GPU` accepts per-backend shaders with strict per-stage binding spaces: MSL/metallib (Metal), SPIR-V (Vulkan), DXIL/DXBC (D3D12). Proof embeds MSL source (`SDL_GPU_SHADERFORMAT_MSL`); multi-OS production needs offline `SDL_shadercross` or `dxc`/`glslang`+`spirv-cross` (see below). |
| Packaging & licenses | Header-only (`probe_sokol`: 224 KB native; 55 KB gzipped Web). Ship Sokol's zlib/libpng `LICENSE` plus notices for any separate gamepad/input library. | Static `libSDL3.a` (`probe_sdl`: 3.06 MB native, 289 KB gzipped Web with default subsystems). Ship Sokol and SDL3 zlib/libpng notices. | Static `libSDL3.a` only (`probe_sdl_gpu`: 2.97 MB native untrimmed; **2.47 MB native trimmed** with unused subsystems disabled). Single dependency notice (SDL3 zlib/libpng) for platform + GPU. |

### Shared providers and backend notes for later milestones

- **Shaders (Sokol route, A/B).** Annotated Vulkan-style GLSL 450 goes through the pinned host
  `sokol-shdc` to an embedded C header (`probe.glsl.h`, 21,588 bytes raw / 2,912 bytes gzipped for
  the two proof programs) with MSL (`metal_macos`) and GLSL ES 3.00 (`glsl300es`) source, resource
  slots and vertex attribute bindings. The host compiler stays out of runtime packages. Windows
  HLSL (`hlsl5`), Linux desktop GLSL (`glsl410` — `sokol-shdc` has no `glsl330` target) and
  converting the game's shader suite remain future work.
  [Compiler documentation](https://github.com/floooh/sokol-tools/blob/master/docs/sokol-shdc.md)
- **Shaders (`SDL_GPU` route, C).** `SDL_GPU` enforces explicit per-stage resource slots
  (`SDL_gpu.h:2711–2760`: SPIR-V sets 0–3, DXIL/DXBC spaces 0–3, MSL texture/sampler/buffer indices
  from 0 with vertex buffers at `[[buffer(14+slot)]]`) and requires exact sampler/storage/uniform
  counts in `SDL_GPUShaderCreateInfo`. `sokol-shdc` cannot target `SDL_GPU` directly because its
  binding model differs.
  - *Local toolchain check (2026-12-03):* `xcrun metal` fails on this host because Xcode's optional
    `MetalToolchain` component is not installed (`xcodebuild -downloadComponent MetalToolchain`),
    and `metallib`, `glslangValidator`, `glslc`, `spirv-cross`, `dxc` and `shadercross` are not
    preinstalled. Passing embedded MSL text (`probe_sdl_gpu.metal`, 839 B -> `probe_sdl_gpu_msl.h`,
    5,166 B) via `SDL_GPU_SHADERFORMAT_MSL` compiles cleanly at runtime via Metal's built-in
    `newLibraryWithSource:` with zero extra toolchain components.
  - *Multi-OS offline pipeline plan for RE3+:*
    1. **Recommended: offline `SDL_shadercross` CLI** (wraps DXC + SPIRV-Cross) run at shader-authoring
       or host-build time from one HLSL (or SPIR-V) source to emit SPIR-V (Linux Vulkan), DXIL/DXBC
       (Windows D3D12), MSL (macOS Metal), and JSON reflection matching `SDL_GPUShaderCreateInfo`
       counts. Keeps runtime binaries free of shader compilers; adds WGSL output if WebGPU is later
       enabled. Requires pinning `SDL_shadercross` (and its SPIRV-Cross/DXC build/binary) in RE3.
    2. **Alternative: direct `glslangValidator`/`dxc` + `spirv-cross` offline script** generating
       SPIR-V/DXIL/MSL with manual binding-map checks. Avoids `SDL_shadercross` packaging at the
       cost of maintaining custom reflection and slot validation.
- **GPU timing and fallback.**
  - *Sokol (`sokol_gfx`, A/B):* provides CPU-side draw/pass/binding counters (`sg_frame_stats`) but
    has **no** built-in GPU elapsed-time query API. On macOS Metal, `sokol_gfx.h` allocates and
    commits `_sg.mtl.cmd_buffer` internally (lines 18608–18624) and does not expose the active
    `MTLCommandBuffer`, so Metal GPU duration (`GPUEndTime - GPUStartTime`) requires either a small
    hook or reporting GPU timing unsupported on Metal. D3D11 (`sg_d3d11_device_context()`) and
    desktop GL allow native backend queries directly; WebGL 2 already reports unsupported.
  - *`SDL_GPU` (C):* inspected `include/SDL3/SDL_gpu.h` and `src/gpu/metal/SDL_gpu_metal.m` in
    pinned SDL 3.4.22. `SDL_GPU` has **no** GPU timestamp or elapsed-time query API and **no**
    native handle escape hatches (`SDL_GPUDevice`, `SDL_GPUCommandBuffer`, and `SDL_GPUFence` are
    opaque; `METAL_INTERNAL_Submit` commits `metalCommandBuffer->handle` at lines 4105–4106 and
    clears it to `nil`). Without patching SDL3 (or an upstream SDL3 query extension), GPU
    elapsed-time timing on `SDL_GPU` (Metal, D3D12, Vulkan) is **unsupported** and `boat_gpu_timer`
    must report unsupported rather than CPU time. External GPU captures (Xcode Metal GPU Frame
    Capture, RenderDoc) remain supported via `SDL_PushGPUDebugGroup` and object name properties.
  - All proofs label their wall-clock measurement `cpu_submit_and_readback_ms` explicitly.
- **Images.** Standalone `stb_image` 2.30 and `stb_image_write` 1.16 (MIT option) for asset
  decode and PNG export. Candidate inputs are the
  [raylib 6.0 external headers](https://github.com/raysan5/raylib/tree/dbc56a87da87d973a9c5baa4e7438a9d20121d28/src/external)
  pinned below; they can be copied independently in RE2 while keeping CPU captures display-free.
- **Fonts.** Read the shipped BMFont text metrics in project code and decode the two PNG atlases
  with `stb_image`, preserving integer metrics, glyph fallback and nearest sampling. Define a
  built-in fallback for places currently using raylib's default font. `m5x7` is CC0 and `m3x6`
  requires attribution; retain Daniel Linssen's credits.
  [Font assets and generator](../assets/fonts/README.md)
- **World/atlas compression.** Extend the bounded project [boat_inflate](../src/scenery/boat_inflate.c)
  decoder to the audited raw-DEFLATE readers if byte-compatibility tests pass, and use `sdefl`
  (MIT option) in bake tools and fixtures. Retain existing pack formats and test malformed input.
- **Sound.** Keep the pinned SunVox 2.1.4d SDK/runtime, required credit and license TXT files.
  Feed its stereo 48 kHz PCM and sound effects into the chosen audio device while retaining
  `--no-audio`. RE4 retires legacy XM playback. Audio callbacks and input are outside this RE1.3
  graphics proof. [SDK pin](../cmake/SunVox.cmake) · [Music](MUSIC.md)

## Pins and checksums

Verified on 2026-12-03 (`shasum -a 256` against local cached archives/binary in `build/re13/deps/`):

| Input | Revision or SHA-256 |
| --- | --- |
| [Sokol](https://github.com/floooh/sokol/tree/3201beb2134c43bc9d1b4f65fe98d1174c3bc17a) | `3201beb2134c43bc9d1b4f65fe98d1174c3bc17a`, archive SHA-256 `a2219c5993998a95236d2e03735e9321c6d8657cadfe212b86489511ccd305e2` (zlib/libpng) |
| [SDL release-3.4.22](https://github.com/libsdl-org/SDL/tree/4efb4a0d95e8187a77f2574d197e6843e483c5bf) | `4efb4a0d95e8187a77f2574d197e6843e483c5bf`, archive SHA-256 `712c9ca459f1becf42fd141c5544f0ddb88050187430716049ea0c5d2cfb375e` (zlib/libpng) |
| [sokol-tools-bin](https://github.com/floooh/sokol-tools-bin/tree/4f5b2796806875dcf0a5a5dfa9f9dab462726a5e) | `4f5b2796806875dcf0a5a5dfa9f9dab462726a5e`, macOS arm64 `sokol-shdc` SHA-256 `54b98765886f4abd3bb86ffcf8c75c5073073a7fb009e7f693fb2f4d9ce3baa6` (host build tool only) |
| `stb_image.h` (candidate) | `594c2fe35d49488b4382dbfaec8f98366defca819d916ac95becf3e75f4200b3` |
| `stb_image_write.h` (candidate) | `cbd5f0ad7a9cf4468affb36354a1d2338034f2c12473cf1a8e32053cb6914a05` |
| `sdefl.h` (candidate) | `a239c851da08bd9ca4613a298ba6596a67109984c60976246eadef5ad9907a08` |
| BMFont atlas/metrics and `boat_inflate` | Repository snapshot `f6cfee5d3537b5b3dde3308139583aa946569e4e` |
| SunVox SDK archive | SHA-256 `abe851de9d65a10e06673bf33257154591a2ff63ad2bb298488a9541cc5f4057` |

## What the proof measures

One instanced draw (`SG_VERTEXSTEP_PER_INSTANCE` / `SDL_GPU_VERTEXINPUTRATE_INSTANCE`, 2 instances)
repeats an asymmetric 2×2 four-color texture (Red, Green, Blue, Yellow) across left and right
translated quads in a 16×8 offscreen target. Additive blending (`ONE + ONE`) over a `0.25` gray
clear produces highlights of `1.25` in `RGBA16F`, while the explicit `RGBA8` fallback mode clamps
at `1.0`. A second pass samples the offscreen target with nearest filtering, halves RGB, and draws
into a 64×32 `RGBA8` capture target (expected channel values: `159` highlight / `32` background in
`RGBA16F`; `128` highlight / `32` background in `RGBA8`). A third pass presents the 64×32 capture
into the 512×256 swapchain drawable inside a centered integer viewport (`scale=8`) with nearest
filtering.

Each mode reads back the actual 64×32 capture texture — via a `MTLBlitCommandEncoder` on
`sg_mtl_command_queue()` (native Sokol), `SDL_DownloadFromGPUTexture` + fence wait (`probe_sdl_gpu`),
or a temporary `GL_READ_FRAMEBUFFER` + `glReadPixels` (WebGL 2) — normalizes rows to top-left
order, checks all 2,048 pixels against the independent reference pattern (RGB ±1 UNORM code, alpha
exact `255`), hashes the RGBA buffer with FNV-1a, and natively writes
`PROBE_CAPTURE_DIR/<host>-{rgba8,hdr}.ppm`. If a device lacks blendable, renderable, sampleable
`RGBA16F`, the probe runs only `RGBA8` and prints `FALLBACK_ONLY`. This ±1 tolerance covers the
proof's UNORM quantization only; RE1.4 owns game capture tolerances.

## Measured evidence — 2026-12-03

Hardware and toolchains: MacBookPro18,2, Apple M1 Max (10 CPU cores, 24 GPU cores), 64 GB RAM,
macOS 26.6.2 (25G83), Apple Clang 21.0.0 (`Release`, `-DCMAKE_OSX_DEPLOYMENT_TARGET=13.0`),
Emscripten 6.0.12 (`5488e0871d46d19a3209988190fa6a653126256f`, `Release`, no Asyncify), and
Google Chrome 158.0.8127.107 (`--headless=new` over local `127.0.0.1` HTTP via CDP).

### Build time, size, warnings and linked dependencies

| Target & route | Build time (`-j 8`) | Output sizes | Warnings | Linked libs / notes |
| --- | --- | --- | --- | --- |
| Native `probe_sokol` | 1.72 s real (1.78 s user) | Binary: 224,120 B (219 KiB); `minos 13.0` | 0 in probe sources under `-Wall -Wextra -Wpedantic` (`sokol` as `SYSTEM`). Without `SYSTEM`, `sokol_app.h:2829` emits `-Wunguarded-availability-new` on macOS 14.0 `CADisplayLink`. | 11 system libs/frameworks: `Cocoa`, `QuartzCore`, `Metal`, `IOKit`, `CoreVideo`, `AppKit`, `CoreFoundation`, `CoreGraphics`, `Foundation`, `libSystem.B`, `libobjc.A`. |
| Native `probe_sdl` | 7.07 s real (33.93 s user) | Binary: 3,064,536 B (2.92 MiB); `libSDL3.a`: 4,695,384 B; `minos 13.0` | 0 across SDL3 and probe sources under `-Wall -Wextra -Wpedantic`. | 21 system libs/frameworks: the 11 above plus `CoreAudio`, `AudioToolbox`, `AVFoundation`, `CoreMedia`, `Carbon`, `CoreServices`, `ForceFeedback`, `GameController`, `CoreHaptics` (weak), `UniformTypeIdentifiers` (weak). Default SDL3 subsystems enabled. |
| Native `probe_sdl_gpu` (default SDL3) | Built alongside `probe_sokol` / `probe_sdl` in `build/re13/native` | Binary: 2,969,872 B (2.83 MiB); `libSDL3.a`: 4,695,384 B; `minos 13.0` | 0 across SDL3 and probe sources under `-Wall -Wextra -Wpedantic`. | Pure C17 host (`host_sdl_gpu.c`, no Objective-C). Same 21 macOS system libs/frameworks via `SDL3::SDL3-static`. |
| Native `probe_sdl_gpu` (trimmed SDL3) | 6.21 s real (29.86 s user) | Binary: **2,470,176 B (2.36 MiB)**; `libSDL3.a`: 4,001,616 B; `minos 13.0` | 0 across SDL3 and probe sources under `-Wall -Wextra -Wpedantic`. | Trimmed options: `SDL_RENDER=OFF`, `SDL_CAMERA=OFF`, `SDL_DIALOG=OFF`, `SDL_TRAY=OFF`, `SDL_HAPTIC=OFF`, `SDL_SENSOR=OFF`; kept `SDL_GPU=ON`, `SDL_VIDEO=ON`, `SDL_AUDIO=ON`, `SDL_JOYSTICK=ON` (gamepad is part of `SDL_JOYSTICK` in SDL3). Saves 499,696 B (~17%) vs untrimmed `probe_sdl_gpu` and 594,360 B (~19%) vs `probe_sdl`. |
| Web `probe_sokol` | 2.47 s real (2.98 s user) | `.js`: 76,295 B (18,250 B gz); `.wasm`: 92,946 B (36,347 B gz); `.html`: 346 B (252 B gz) — total 169,587 B raw (54,849 B gz) | 0 under `-Wall -Wextra -Wpedantic`. | No Asyncify. Shader header `probe.glsl.h`: 21,588 B (2,912 B gz). |
| Web `probe_sdl` | 9.81 s real (38.16 s user) | `.js`: 206,254 B (48,149 B gz); `.wasm`: 776,583 B (240,386 B gz); `.html`: 344 B (249 B gz) — total 983,181 B raw (288,784 B gz) | 0 in probe sources under `-Wall -Wextra -Wpedantic`; 1 upstream warning in `SDL_gamepad.c:126` (`-Wunused-but-set-global`). | No Asyncify. Default SDL3 subsystems enabled (+234 KiB gzipped over `probe_sokol`; reducible by trimming unused SDL3 subsystems). |

### Runtime results, hashes and visual inspection

Native Metal runs and headless Chrome WebGL 2 runs required execution outside the sandbox
(the macOS sandbox blocked WindowServer/Metal XPC with `device=(null)` / `Failed to create Metal
device` and blocked Chrome DevTools sockets). All five tested host/backend combinations passed
both `RGBA8` and `RGBA16F` modes with bit-identical RGBA FNV-1a digests:

| Run | Runtime backend & device | `RGBA16F` caps | Drawable / scale | `RGBA8` FNV-1a / wall ms | `RGBA16F` FNV-1a / wall ms | Status |
| --- | --- | --- | --- | --- | --- | --- |
| Native `probe_sokol` (run 1 / repeat) | `Metal`, `Apple M1 Max` | `sample=1 render=1 blend=1` | `512x256` / `8` | `b8c05dc5` (3.909 / 2.012 ms) | `6133b5c5` (1.039 / 0.838 ms) | `RE13 PASS sokol` |
| Native `probe_sdl` (run 1 / repeat) | `Metal`, `Apple M1 Max` | `sample=1 render=1 blend=1` | `512x256` / `8` | `b8c05dc5` (2.279 / 2.067 ms) | `6133b5c5` (1.165 / 1.173 ms) | `RE13 PASS sdl` |
| Native `probe_sdl_gpu` (trimmed, run 1 / repeat) | `SDL_GPU/metal`, `Apple M1 Max` (`present_immediate=1`) | `sample=1 render=1 combined=1` | `512x256` / `8` | `b8c05dc5` (3.041 / 3.043 ms) | `6133b5c5` (1.272 / 4.867 ms) | `RE13 PASS sdl_gpu` |
| Web `probe_sokol` (Chrome 158, run 1 / rebuilt) | `WebGL2`, `OpenGL ES 3.0 (WebGL 2.0 (OpenGL ES 3.0 Chromium))`, `ANGLE (Apple, ANGLE Metal Renderer: Apple M1 Max, Unspecified Version)` | `sample=1 render=1 blend=1` | `512x256` / `8` | `b8c05dc5` (15.100 / 2.600 ms) | `6133b5c5` (5.500 / 2.500 ms) | `RE13 PASS sokol` |
| Web `probe_sdl` (Chrome 158, run 1 / rebuilt) | `WebGL2`, `OpenGL ES 3.0 (WebGL 2.0 (OpenGL ES 3.0 Chromium))`, `ANGLE (Apple, ANGLE Metal Renderer: Apple M1 Max, Unspecified Version)` | `sample=1 render=1 blend=1` | `512x256` / `8` | `b8c05dc5` (48.400 / 2.900 ms) | `6133b5c5` (5.000 / 4.600 ms) | `RE13 PASS sdl` |

- **Capture determinism.** Native PPM digests matched identically across `probe_sokol`,
  `probe_sdl`, `probe_sdl_gpu`, and repeat runs (`cmp` exit 0 across all six files):
  - `*-rgba8.ppm`: SHA-256 `3beb8c6580c453e5ae021138753403cafd25bd1b88f3413647e4b4628cfa4c03`
    (tile RGB samples `(128,32,32)`, `(32,128,32)`, `(32,32,128)`, `(128,128,32)`).
  - `*-hdr.ppm`: SHA-256 `d84bdd4413fe61558c78af6ab1a21a93262c5a40c5be0ae1b1f0a81ed3f7a7fa`
    (tile RGB samples `(159,32,32)`, `(32,159,32)`, `(32,32,159)`, `(159,159,32)`).
- **Visual inspection.** Converted all six native PPM captures (`sokol`, `sdl`, `sdl_gpu` ×
  `rgba8`/`hdr`) to PNGs and visually inspected them alongside the two Chrome WebGL 2 canvas
  screenshots (`web-sokol.png`, `web-sdl.png`). All eight images show non-blank, top-left-oriented
  output (top row Red, Green, Red, Green; bottom row Blue, Yellow, Blue, Yellow), crisp
  nearest-neighbour edges across both instanced halves, and visibly brighter `RGBA16F` tiles
  compared to clamped `RGBA8`.
- **Formatting.** `clang-format --dry-run --Werror` passed on `tools/raylib_exit_probe/*.c` and
  `tools/raylib_exit_probe/probe.h`.

### Open gaps carried into RE1.4

- **Unverified platforms and browsers:** Windows x64 (`D3D12`/`DXIL` for `SDL_GPU`, or
  `D3D11`/`HLSL5` for Sokol), Linux x64/arm64 (Wayland and X11; Vulkan 1.0 for `SDL_GPU`, or
  OpenGL 4.1 `SOKOL_GLCORE` for Sokol), Firefox, Safari, and physical iOS/Android devices were
  not run in RE1.3 and remain open qualification items.
- **Web under `SDL_GPU`:** Pinned SDL 3.4.22 has no WebGL 2 or WebGPU driver. Upstream SDL3 `main`
  experimental WebGPU work is not in 3.4.22 and has not been built or tested here; choosing
  `SDL_GPU` treats Web as optional / future WebGPU-only unless a separate temporary browser path is
  explicitly retained.
- **Fallback-only hardware:** All tested environments supported `RGBA16F` rendering/blending;
  while the `RGBA8` path executed and verified on every run, a `FALLBACK_ONLY` device lacking
  `RGBA16F` color-target support was not encountered.
- **Non-graphics subsystems and shader cross-compilation:** Interactive keyboard/mouse/touch/gamepad
  input, focus/resize/DPI handling, audio callbacks/SunVox mixing, offline multi-OS `SDL_GPU`
  shader compilation (`SDL_shadercross` vs `dxc`/`glslang`+`spirv-cross`), and converting
  Proteus's production shaders are out of scope for RE1.3 and belong to RE3/RE4.

## Reproduce

From the repository root on Apple Silicon with Xcode and CMake installed (for offline reuse of
pinned archives, pass `-DFETCHCONTENT_SOURCE_DIR_SOKOL` and `-DFETCHCONTENT_SOURCE_DIR_SDL3`):

```sh
out="$PWD/build/re13"
src=tools/raylib_exit_probe
mkdir -p "$out/captures" "$out/repeat"
curl -fL https://raw.githubusercontent.com/floooh/sokol-tools-bin/4f5b2796806875dcf0a5a5dfa9f9dab462726a5e/bin/osx_arm64/sokol-shdc -o "$out/sokol-shdc"
chmod +x "$out/sokol-shdc"
cmake -S "$src" -B "$out/native" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0 -DSOKOL_SHDC="$out/sokol-shdc"
cmake --build "$out/native" --target probe_sokol probe_sdl probe_sdl_gpu -j 8
PROBE_CAPTURE_DIR="$out/captures" "$out/native/probe_sokol"
PROBE_CAPTURE_DIR="$out/captures" "$out/native/probe_sdl"
PROBE_CAPTURE_DIR="$out/repeat" "$out/native/probe_sokol"
PROBE_CAPTURE_DIR="$out/repeat" "$out/native/probe_sdl"
for f in sokol-rgba8 sokol-hdr sdl-rgba8 sdl-hdr; do
  cmp "$out/captures/$f.ppm" "$out/repeat/$f.ppm"
done
```

For the trimmed standalone `probe_sdl_gpu` native Metal proof (no Sokol or `sokol-shdc` required):

```sh
cmake -S "$src" -B "$out/native-sdl-gpu" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0 -DPROBE_ENABLE_SOKOL=OFF \
  -DFETCHCONTENT_SOURCE_DIR_SDL3="$out/deps/SDL-4efb4a0d95e8187a77f2574d197e6843e483c5bf" \
  -DSDL_RENDER=OFF -DSDL_CAMERA=OFF -DSDL_DIALOG=OFF -DSDL_TRAY=OFF \
  -DSDL_HAPTIC=OFF -DSDL_SENSOR=OFF -DSDL_GPU=ON -DSDL_VIDEO=ON \
  -DSDL_AUDIO=ON -DSDL_JOYSTICK=ON
cmake --build "$out/native-sdl-gpu" --target probe_sdl_gpu -j 8
PROBE_CAPTURE_DIR="$out/captures" "$out/native-sdl-gpu/probe_sdl_gpu"
PROBE_CAPTURE_DIR="$out/repeat" "$out/native-sdl-gpu/probe_sdl_gpu"
for f in sdl_gpu-rgba8 sdl_gpu-hdr; do
  cmp "$out/captures/$f.ppm" "$out/repeat/$f.ppm"
done
```

With Emscripten 6.0.12 active (`source ../emsdk/emsdk_env.sh`), reusing the fetched sources:

```sh
emcmake cmake -S "$src" -B "$out/web" -DCMAKE_BUILD_TYPE=Release \
  -DSOKOL_SHDC="$out/sokol-shdc" \
  -DFETCHCONTENT_SOURCE_DIR_SOKOL="$out/native/_deps/sokol-src" \
  -DFETCHCONTENT_SOURCE_DIR_SDL3="$out/native/_deps/sdl3-src"
cmake --build "$out/web" --target probe_sokol probe_sdl -j 8
python3 -m http.server 8765 --bind 127.0.0.1 --directory "$out/web"
```

Open `/probe_sokol.html` and `/probe_sdl.html` on that local server. Each page logs its backend,
device, `RGBA16F` capability bits, capture hashes and `RE13 PASS` / `FALLBACK_ONLY` status.
[SDL Metal view](https://wiki.libsdl.org/SDL3/SDL_Metal_CreateView) ·
[SDL Emscripten port](https://github.com/libsdl-org/SDL/blob/4efb4a0d95e8187a77f2574d197e6843e483c5bf/docs/README-emscripten.md)
