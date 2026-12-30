# Blood Engine v1.0

A unified **3D + 2D game engine, dockable studio, project launcher, and standalone runtime** written in **Blood** (`anomalyco/blood` **v0.0.26**) — Milestones **0–7 complete**.

Blood Engine keeps ECS, scene management, assets, rendering graphs, animation, physics, audio DSP, scripting, open-world terrain, AI, UI, `.bpak` packaging, profiling, multiplayer, Co-Dev, hub launching, starter kits, and editor SDK logic in pure Blood, behind a single generated C/HLSL ABI feeding thin native graphics backends.

## Why Blood v0.0.26

- **First-class Data-Oriented Primitives**: `@derive(std.SoA)`, `std.simd.f32x4`, `f16`, `@align(N)`, and `CachePadded<T>` give contiguous cache-friendly storage across ECS, transforms, physics, foliage, crowd simulation, and particles.
- **Verified Zero-Allocation Hot Paths**: `@budget(max_heap_allocs: 0)` enforces zero heap allocation on per-frame loops, paired with live `std.perf.heap_allocs()` / `heap_bytes()` / `buffer_copies()` telemetry.
- **Single-Owner Value Semantics & Linear Handles**: No RC overhead, scoped `std.mem.Arena` scratch regions, and `linear` GPU/file/socket handles (`std.ReadMap`, `std.os.Fd`) that cannot leak on error paths.
- **Deterministic Effect Injection**: `needs` / `provide` swaps real OS, clock, filesystem, task scheduler, GPU, and network layers for deterministic doubles (`MemFs`, `Clock.Fixed`, `Tasks.Deterministic`, `NetEnv`, `Gpu.Sim`).
- **Single-Source Cross-Language ABI**: `pkg/abi` (`@derive(abi.C, abi.Hlsl)`) emits `native/blood_engine_abi.h` (**24 C structs**, **21 `extern "C"` prototypes**) and `native/shaders_abi.hlsli` (**9 HLSL GPU structs**) directly from Blood `@repr(C)` definitions, verified with `static_assert` parity on both C++17 backends.
- **Built-In Verification & Pure-Blood Ecosystem**: `pkg/verify` 256-seed property tests and formal model checking (AI FSM, Co-Dev LWW CRDT, Soft Locks), plus **17 verified `.Blood` dependencies** locked in `package.lock` (`abi`, `audio`, `audio.sfx`, `color`, `flac`, `gpu`, `graph`, `image`, `lua`, `lz4`, `materials`, `math`, `motion`, `noise`, `shader`, `timeline`, `verify`).

## Architecture Summary (25 Packages, 3 Binaries)

### Binaries & Plugins
- **`blood-hub`** (`packages/hub`): standalone project launcher with `Projects`, `Starter Kits`, and `Installs` tabs, binary auto-discovery, CLI scaffolding (`--list-kits`, `--list-extensions`, `--scaffold`, `--discover`, `--hub-qa`).
- **`blood-editor`** (`packages/editor`): dockable **Blood Studio** editor integrating all subsystems, live overlays (`--profiler-overlay`, `--export-overlay`, `--net-overlay`, `--quick-guide`, `--hub-overlay`, `--extensions-overlay`), starter kit loading (`--starter-kit`), and headless QA suites.
- **`blood-runtime`** (`packages/runtime`): standalone `.bpak` game runner (`open_mmap` zero-copy `mmap_ro`, zero warm-frame allocations) plus pure `wasm32` WebGPU core entrypoint (`blood_runtime.wasm_main`).
- **`blood_plugin_sample`** (`packages/plugin_sample`): hot-reloadable native `cdylib`/`dylib` gameplay plugin (`blood.hot_state_abi.v3`, 32-byte `"BPLG"` CRC32 snapshots).

### All 25 Workspace Packages

| Layer | Packages |
|---|---|
| **ABI & Codegen** | `blood_abi`, `blood_abi_gen` |
| **Core Foundation** | `blood_ecs`, `blood_assets`, `blood_scene`, `blood_render`, `blood_anim` |
| **Gameplay Systems** | `blood_physics`, `blood_audio`, `blood_script`, `blood_plugin_sample`, `blood_world`, `blood_ai`, `blood_ui_game` |
| **Packaging, Profiling & Export** | `blood_pak`, `blood_profiler`, `blood_export`, `blood_runtime` |
| **Multiplayer & Co-Dev** | `blood_net_sec`, `blood_net`, `blood_codev` |
| **Studio, Hub, Kits & SDK** | `blood_editor`, `blood_hub`, `blood_templates`, `blood_sdk` |

### Ecosystem Highlights (M7)
- **5 Project Templates (`blood_templates`)**: **Blank Project** (empty scene, 0 preset entities/HUD) plus 4 Genre Starter Kits (**FPS Arena**, **Third-Person Action**, **2D Platformer**, and **Top-Down RPG**) — deterministically scaffolded from `blood-hub` or loaded directly in Studio via `--starter-kit blank|fps|third_person|platformer_2d|top_down_rpg`.
- **Extension SDK (`blood_sdk`)**: `.bext.json` manifest format with semver validation, **4 built-in extensions**, `.hex`/`.gpl` palette importer, and zero-alloc gizmos bridged via `ExtensionInfo` (64 B) and `HubSdkState` (128 B).
- **Offline Documentation Portal ([`docs/index.html`](docs/index.html))**: single self-contained HTML5 reference with zero external network requests, live full-text search (`/` shortcut), active section highlighting, and one-click copy buttons.

### Thin Native Last-Mile (C++17, zero game logic)
- **Windows 11 Production Backend**: Native **Direct3D 12 + DXGI 1.6 + HLSL SM 6.0 + Dear ImGui (docking)** with 3-frame non-stalling ring, bindless SRV heap, reverse-Z PBR, 2-pass Deferred MRT, Forward+ sky shader, GPU query profiler, and ImGui panel write-back.
- **Linux Verification Backend**: Paired headless/offscreen C++17 Z-buffer software rasterizer implementing the exact same C ABI and capturing `1280×720` PNG frames for automated visual regression.

> **Security note:** Per Blood v0.0.26's security policy, unaudited pre-alpha Blood cryptography/TLS (`std.crypto`, BLAKE3 in `std.hash`, `pkg/tls`, `pkg/jwt`) is **not** used in engine packages. WAN security lives exclusively in capability-free `blood_net_sec` (`deps: []`), verified against official FIPS 180-4 SHA-256, RFC 4231 HMAC-SHA256, RFC 8439 ChaCha20, and RFC 5389/5769 STUN test vectors.

## Quick Start

### Prerequisites
- Blood **v0.0.26** (`blood --version` reports `0.0.26`) — installed into `~/.local/blood` on Linux or via Blood's Windows installer (`install.ps1`).
- Clang **16+** (`clang` / `clang++`) and Python 3.
- **Windows 11 native DX12 builds**: Visual Studio x64 Native Tools Command Prompt (MSVC C++ Build Tools, Windows 10/11 SDK, `lld-link.exe`) plus Dear ImGui `docking` branch in `native\imgui`.
- Git line endings: `git config core.autocrlf false && git config core.eol lf` (`*.ps1` and `*.bat` use CRLF per `.gitattributes`).

### Windows 11 Native DX12 Build & Portable ZIP
From a Visual Studio x64 Native Tools Command Prompt:

```powershell
git clone -b docking https://github.com/ocornut/imgui.git native\imgui
.\build_windows.ps1                 # builds ABI headers, d3d12_backend.lib, 3 .exe binaries, plugin .dll + stages dist\
.\build_windows.ps1 -PackageZip     # also creates dist\blood-engine-win64-v1.0.0.zip
```

Optional output directory override: `.\build_windows.ps1 -PackageZip -OutDir <dir>`. The staged bundle includes `blood-hub.exe`, `blood-editor.exe`, `blood-runtime.exe`, `blood_plugin_sample.dll` + `blood_plugin_sample.dll.state-abi.json`, `docs\index.html`, `README.md`, and `ROADMAP.md`.

### Linux Verification, 7-Gate Audit & 8-Case Visual Regression
Blood does not cross-link MinGW `.exe` binaries from Linux, so Linux runs full static checks, seeded tests, zero-alloc proofs, ABI/C++ compilation, headless PNG regression, and 3-target LLVM IR emission (`x86_64-pc-windows-msvc`, `aarch64-apple-darwin`, `wasm32-unknown-unknown`):

```sh
export PATH="$HOME/.local/blood:$PATH"
blood check --all-errors
blood lint
blood test --seeds 256 --engine vm --skip-tag native
blood test --seeds 256 --release --skip-tag vm
./scripts/audit.sh              # 7-gate full engine & 3-target IR audit
./scripts/visual_regression.sh  # 9-case 1280x720 headless PNG visual regression suite
```

## Milestone Status (M0–M7 Complete)

| Milestone | Status | Highlights |
|---|---|---|
| **M0** | Complete | Blood `v0.0.26` bootstrap, `blood_abi` + `blood_abi_gen`, DX12/Linux backends, 7-gate `scripts/audit.sh` |
| **M1** | Complete | SoA+SIMD ECS (`blood_ecs`), Scene Tree/Undo/PIE (`blood_scene`), GUID/OBJ/GLB (`blood_assets`), reverse-Z DX12 |
| **M2** | Complete | Forward+/Deferred PBR, OpenPBR graph, 2D engine (`blood_render`), Skeleton/IK/FBX/Sequencer (`blood_anim`) |
| **M3** | Complete | SoA+SIMD 3D/2D physics, 4-bus DSP mixer/FLAC/LUFS, Blueprints VM + Lua 5.1 + hot-reload `cdylib`/`dylib` |
| **M4** | Complete | Terrain erosion/voxels/roads/foliage/Partition/FX, proved AI NavMesh/Crowd/BT/FSM, `.bui.json` UI & `InputMap` |
| **M5** | Complete | `.bpak` LZ4/Zstd/CRC32/`mmap_ro` VFS, 120F flamegraph profiler + Chrome Trace, 4-target exporter, `blood-runtime` |
| **M6** | Complete | RFC-verified `blood_net_sec`, `BNET`/STUN/Relay/Prediction/LagComp (`blood_net`), proved LWW Co-Dev CRDT (`blood_codev`) |
| **M7** | Complete | `blood-hub`, 4 Starter Kits (`blood_templates`), `.bext.json` SDK (`blood_sdk`), `docs/index.html`, 8-case visual regression |

See [AGENTS.md](AGENTS.md) for Blood v0.0.26 coding rules, [ROADMAP.md](ROADMAP.md) for detailed checklists, and [`docs/index.html`](docs/index.html) for the full offline reference portal.
