# RE1.3 platform and graphics candidates

Both candidates use one window owner, the same Sokol GPU code (`sokol_gfx`) and the same two
shaders compiled from one annotated GLSL 450 source. The optional
[proof project](../tools/raylib_exit_probe/CMakeLists.txt) builds independently of the game and
its CMake graph. Production targets and default CMake rules remain unchanged. The
[migration plan](RAYLIB_EXIT_PLAN.md) owns the RE1.4 stack decision.

## Candidate comparison

| Responsibility | A · Sokol (`probe_sokol`) | B · SDL3 platform + Sokol graphics (`probe_sdl`) |
| --- | --- | --- |
| Native window and presentation | `sokol_app` owns the window and callback loop. `sokol_glue` supplies the Metal device and swapchain to `sokol_gfx`. | Static SDL 3.4.22 owns the window and event loop. A small Objective-C adapter creates the `SDL_MetalView`, assigns the default `MTLDevice` to its `CAMetalLayer`, and passes each `CAMetalDrawable` to `sokol_gfx`. |
| macOS floor & loop pacing | **Requires macOS 14.0+**: `sokol_app.h` (`3201beb2`, lines 2829 and 6773) unconditionally uses `CADisplayLink` on macOS Metal with no macOS 13.0 fallback, and locks rendering to vsync (`sokol_app.h:175`). Adopting it requires raising the macOS 13.0 floor and finding a separate path for uncapped benchmarks / `--frames` captures. | **Retains macOS 13.0 floor**: SDL 3.4.22 supports macOS 10.14+ and builds cleanly at `-DCMAKE_OSX_DEPLOYMENT_TARGET=13.0` with zero availability warnings. The application owns the native loop, supporting uncapped benchmarks, hidden capture windows and `--demo --frames`. |
| Linux windowing (upstream audit) | **X11 only**: `sokol_app.h` supports GLX/EGL over Xlib/Xi/Xcursor and contains no Wayland backend, which would drop Proteus's existing native Wayland (Weston) Linux CI lane. | **Wayland and X11**: SDL 3.4.22 supports both native Wayland and X11, matching existing Weston and Xvfb CI coverage (Linux runtime not yet tested in RE1.3). |
| Web (Emscripten 6.0.12) | `sokol_app` creates the WebGL 2 canvas context and drives frames via browser callbacks. No Asyncify required. | Pinned SDL 3.4.22 creates an ES 3.0 / WebGL 2 context; `emscripten_set_main_loop` drives frames while SDL pumps events and swaps. No Asyncify required; no `SDL_GPU` dependency. |
| Why not `SDL_GPU` for Web | N/A | Inspected pinned SDL 3.4.22: `src/gpu/` implements only `d3d12`, `metal` and `vulkan`, and Emscripten CMake configure reports `GPU drivers:` empty. `SDL_GPU` has no WebGL 2 or WebGPU backend in 3.4.22. [SDL GPU docs](https://wiki.libsdl.org/SDL3/CategoryGPU) |
| Input and audio (future RE4) | `sokol_app` events and `sokol_audio` float callback. No gamepad/joystick API (separate library needed for axes, pedals and hotplug). Clipboard/paste, focus and browser audio activation need integration checks. | SDL events, gamepad/joystick/hotplug APIs and SDL audio streams (float PCM callback/stream). Browser user-gesture audio resume and native device removal still need integration checks. |
| Renderer & shader pipeline | Shared `sokol_gfx` + `sokol-shdc` (`metal_macos` natively, `glsl300es` on WebGL 2). Future Windows uses D3D11 (`hlsl5`), Linux uses `SOKOL_GLCORE` (`glsl410`, OpenGL 4.1+ floor — `sokol-shdc` has no `glsl330` target). | Same `sokol_gfx` renderer, shaders and capability fallbacks. SDL must supply a small native surface/device swapchain adapter per desktop backend (Metal on macOS proven here; D3D11/GL on Windows/Linux remain future work). |
| Packaging & licenses | Header-only (`probe_sokol`: 224 KB native; 55 KB gzipped Web). Ship Sokol's zlib/libpng `LICENSE` plus notices for any separate gamepad/input library. | Static `libSDL3.a` (`probe_sdl`: 3.06 MB native, 289 KB gzipped Web with default subsystems; reducible by disabling unused SDL subsystems like GPU/Render/Camera/Dialog/Tray). Ship Sokol and SDL3 zlib/libpng notices. |

### Shared providers proposed for later milestones

- **Shaders.** Annotated Vulkan-style GLSL 450 goes through the pinned host `sokol-shdc` to an
  embedded C header (`probe.glsl.h`, 21,588 bytes raw / 2,912 bytes gzipped for the two proof
  programs) with MSL (`metal_macos`) and GLSL ES 3.00 (`glsl300es`) source, resource slots and
  vertex attribute bindings. The proof compiles shader code for the active backend at runtime.
  The host compiler stays out of runtime packages. Windows HLSL (`hlsl5`), Linux desktop GLSL
  (`glsl410` — note `sokol-shdc` does not target `glsl330`) and converting the game's shader
  suite remain future work.
  [Compiler documentation](https://github.com/floooh/sokol-tools/blob/master/docs/sokol-shdc.md)
- **GPU timing and fallback.** `sokol_gfx` provides CPU-side draw/pass/binding counters
  (`sg_frame_stats`) but has **no** built-in GPU elapsed-time query API. On macOS Metal,
  `sokol_gfx.h` allocates and commits `_sg.mtl.cmd_buffer` internally (lines 18608–18624) and
  exposes `sg_mtl_device()`, `sg_mtl_command_queue()`, and render/compute encoders — not the
  active `MTLCommandBuffer`. Measuring true Metal GPU duration (`GPUEndTime - GPUStartTime`) in
  RE3 will therefore require either a small documented hook on `sokol_gfx`'s committed Metal
  command buffer or explicitly reporting GPU timing unsupported on Metal until wired (never
  reporting CPU time as GPU time). On WebGL 2, `boat_gpu_timer` already reports unsupported.
  On D3D11 (`sg_d3d11_device_context()`) and desktop GL, native backend timestamp/elapsed queries
  remain callable directly. The proof labels its wall-clock measurement `cpu_submit_and_readback_ms`
  explicitly.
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

One instanced draw (`SG_VERTEXSTEP_PER_INSTANCE`, 2 instances) repeats an asymmetric 2×2
four-color texture (Red, Green, Blue, Yellow) across left and right translated quads in a 16×8
offscreen target. Additive blending (`ONE + ONE`) over a `0.25` gray clear produces highlights
of `1.25` in `RGBA16F`, while the explicit `RGBA8` fallback mode clamps at `1.0`. A second pass
samples the offscreen target with nearest filtering, halves RGB, and draws into a 64×32 `RGBA8`
capture target (expected channel values: `159` highlight / `32` background in `RGBA16F`; `128`
highlight / `32` background in `RGBA8`). A third pass presents the 64×32 capture into the
512×256 swapchain drawable inside a centered integer viewport (`scale=8`) with nearest filtering.

Each mode reads back the actual 64×32 capture texture — via a `MTLBlitCommandEncoder` on the
same `sg_mtl_command_queue()` natively or a temporary `GL_READ_FRAMEBUFFER` + `glReadPixels` in
WebGL 2 — normalizes rows to top-left order, checks all 2,048 pixels against the independent
reference pattern (RGB ±1 UNORM code, alpha exact `255`), hashes the RGBA buffer with FNV-1a,
and natively writes `PROBE_CAPTURE_DIR/<host>-{rgba8,hdr}.ppm`. If a device lacks blendable,
renderable, sampleable `RGBA16F`, the probe runs only `RGBA8` and prints `FALLBACK_ONLY`.
This ±1 tolerance covers the proof's UNORM quantization only; RE1.4 owns game capture tolerances.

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
| Web `probe_sokol` | 2.47 s real (2.98 s user) | `.js`: 76,295 B (18,250 B gz); `.wasm`: 92,946 B (36,347 B gz); `.html`: 346 B (252 B gz) — total 169,587 B raw (54,849 B gz) | 0 under `-Wall -Wextra -Wpedantic`. | No Asyncify. Shader header `probe.glsl.h`: 21,588 B (2,912 B gz). |
| Web `probe_sdl` | 9.81 s real (38.16 s user) | `.js`: 206,254 B (48,149 B gz); `.wasm`: 776,583 B (240,386 B gz); `.html`: 344 B (249 B gz) — total 983,181 B raw (288,784 B gz) | 0 in probe sources under `-Wall -Wextra -Wpedantic`; 1 upstream warning in `SDL_gamepad.c:126` (`-Wunused-but-set-global`). | No Asyncify. Default SDL3 subsystems enabled (+234 KiB gzipped over `probe_sokol`; reducible by trimming unused SDL3 subsystems). |

### Runtime results, hashes and visual inspection

Native Metal runs and headless Chrome WebGL 2 runs required execution outside the sandbox
(the macOS sandbox blocked WindowServer/Metal XPC with `device=(null)` and blocked Chrome
DevTools sockets). All four host/backend combinations passed both `RGBA8` and `RGBA16F` modes
with bit-identical RGBA FNV-1a digests:

| Run | Runtime backend & device | `RGBA16F` caps | Drawable / scale | `RGBA8` FNV-1a / wall ms | `RGBA16F` FNV-1a / wall ms | Status |
| --- | --- | --- | --- | --- | --- | --- |
| Native `probe_sokol` (run 1 / repeat) | `Metal`, `Apple M1 Max` | `sample=1 render=1 blend=1` | `512x256` / `8` | `b8c05dc5` (3.909 / 2.012 ms) | `6133b5c5` (1.039 / 0.838 ms) | `RE13 PASS sokol` |
| Native `probe_sdl` (run 1 / repeat) | `Metal`, `Apple M1 Max` | `sample=1 render=1 blend=1` | `512x256` / `8` | `b8c05dc5` (2.279 / 2.067 ms) | `6133b5c5` (1.165 / 1.173 ms) | `RE13 PASS sdl` |
| Web `probe_sokol` (Chrome 158, run 1 / rebuilt) | `WebGL2`, `OpenGL ES 3.0 (WebGL 2.0 (OpenGL ES 3.0 Chromium))`, `ANGLE (Apple, ANGLE Metal Renderer: Apple M1 Max, Unspecified Version)` | `sample=1 render=1 blend=1` | `512x256` / `8` | `b8c05dc5` (15.100 / 2.600 ms) | `6133b5c5` (5.500 / 2.500 ms) | `RE13 PASS sokol` |
| Web `probe_sdl` (Chrome 158, run 1 / rebuilt) | `WebGL2`, `OpenGL ES 3.0 (WebGL 2.0 (OpenGL ES 3.0 Chromium))`, `ANGLE (Apple, ANGLE Metal Renderer: Apple M1 Max, Unspecified Version)` | `sample=1 render=1 blend=1` | `512x256` / `8` | `b8c05dc5` (48.400 / 2.900 ms) | `6133b5c5` (5.000 / 4.600 ms) | `RE13 PASS sdl` |

- **Capture determinism.** Native PPM digests matched identically across `probe_sokol`,
  `probe_sdl`, and repeat runs (`cmp` exit 0 on all four files):
  - `*-rgba8.ppm`: SHA-256 `3beb8c6580c453e5ae021138753403cafd25bd1b88f3413647e4b4628cfa4c03`
    (tile RGB samples `(128,32,32)`, `(32,128,32)`, `(32,32,128)`, `(128,128,32)`).
  - `*-hdr.ppm`: SHA-256 `d84bdd4413fe61558c78af6ab1a21a93262c5a40c5be0ae1b1f0a81ed3f7a7fa`
    (tile RGB samples `(159,32,32)`, `(32,159,32)`, `(32,32,159)`, `(159,159,32)`).
- **Visual inspection.** Converted all four native PPM captures to PNGs and visually inspected
  them alongside the two Chrome WebGL 2 canvas screenshots (`web-sokol.png`, `web-sdl.png`).
  All six images show non-blank, top-left-oriented output (top row Red, Green, Red, Green;
  bottom row Blue, Yellow, Blue, Yellow), crisp nearest-neighbour edges across both instanced
  halves, and visibly brighter `RGBA16F` tiles compared to clamped `RGBA8`.
- **Formatting.** `clang-format --dry-run --Werror` passed on `tools/raylib_exit_probe/*.c` and
  `tools/raylib_exit_probe/probe.h`.

### Open gaps carried into RE1.4

- **Unverified platforms and browsers:** Windows x64 (D3D11 / HLSL5), Linux x64/arm64 (Wayland
  and X11, OpenGL 4.1 `SOKOL_GLCORE`), Firefox, Safari, and physical iOS/Android devices were
  not run in RE1.3 and remain open qualification items.
- **Fallback-only hardware:** Both tested environments supported `RGBA16F` rendering/blending;
  while the `RGBA8` path executed and verified on every run, a `FALLBACK_ONLY` device lacking
  `EXT_color_buffer_float` was not encountered.
- **Non-graphics subsystems:** Interactive keyboard/mouse/touch/gamepad input, focus/resize/DPI
  handling, audio callbacks/SunVox mixing, and converting Proteus's production shaders are out of
  scope for RE1.3 and belong to RE3/RE4.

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
cmake --build "$out/native" --target probe_sokol probe_sdl -j 8
PROBE_CAPTURE_DIR="$out/captures" "$out/native/probe_sokol"
PROBE_CAPTURE_DIR="$out/captures" "$out/native/probe_sdl"
PROBE_CAPTURE_DIR="$out/repeat" "$out/native/probe_sokol"
PROBE_CAPTURE_DIR="$out/repeat" "$out/native/probe_sdl"
for f in sokol-rgba8 sokol-hdr sdl-rgba8 sdl-hdr; do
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
