# Blood Engine

A unified **3D + 2D game engine and dockable studio** written in **Blood** (`anomalyco/blood` **v0.0.26**).

Blood Engine keeps game systems, ECS, scene management, assets, physics, audio DSP, scripting, networking, and editor logic in pure Blood, behind a single generated C/HLSL ABI feeding thin native graphics backends.

## Why Blood v0.0.26

- **First-class Data-Oriented Primitives**: `@derive(std.SoA)`, `std.simd`, `f16`, `@align(N)`, and `CachePadded<T>` give contiguous cache-friendly storage for ECS, transforms, physics, and particles without macro boilerplate.
- **Verified Zero-Allocation Hot Paths**: `@budget(max_heap_allocs: 0)` enforces zero heap allocation on per-frame loops, paired with live `std.perf.heap_allocs()` / `heap_bytes()` / `buffer_copies()` telemetry.
- **Single-Owner Value Semantics & Linear Handles**: No RC overhead, 23-byte inline SSO strings, scoped `std.mem.Arena` scratch regions, and `linear` GPU/OS handles that cannot leak on error paths.
- **Deterministic Effect Injection**: `needs` / `provide` swaps real OS, clock, filesystem, task scheduler, GPU, and network layers for deterministic test doubles (`MemFs`, `Clock.Fixed`, `Tasks.Deterministic`, `NetEnv`, `Gpu.Sim`).
- **Single-Source Cross-Language ABI**: `pkg/abi` (`@derive(abi.C, abi.Hlsl)`) emits C11 and HLSL headers directly from Blood `@repr(C)` definitions, eliminating struct-layout drift.
- **Built-In Verification & Pure-Blood Ecosystem**: `pkg/verify` property testing and model checking, plus first-party `.Blood` packages (`math`, `gpu`, `image`, `materials`, `noise`, `audio`, `color`, `motion`, `timeline`, `lua`, `lz4`, `graph`, `abi`).

## Architecture Summary

- **Binaries** (planned across M0–M7): `blood-hub` (launcher), `blood-editor` (dockable studio), `blood-runtime` (standalone game runner).
- **Core Foundation**: `blood_abi`, `blood_ecs`, `blood_scene`, `blood_assets`, `blood_render`.
- **High-Level Systems**: `blood_anim`, `blood_physics`, `blood_audio`, `blood_script`, `blood_world`, `blood_ai`, `blood_ui_game`, `blood_pak`, `blood_export`, `blood_net`, `blood_sdk`, `blood_templates`.
- **Thin Native Last-Mile (C++17, zero game logic)**:
  - **Windows 11 Production Backend**: Native **Direct3D 12 + DXGI 1.6 + HLSL SM 6.0 + Dear ImGui (docking)**.
  - **Linux Verification Backend**: Paired headless/offscreen C++ backend implementing the exact same C ABI and capturing PNG frames via `pkg/image` for automated visual regression.

> **Security note:** Per Blood v0.0.26's security policy, unaudited pre-alpha Blood cryptography/TLS (`std.crypto`, BLAKE3 in `std.hash`, `pkg/tls`, `pkg/jwt`) is not used in engine packages.

## Quick Start

### Prerequisites
- Blood **v0.0.26** (`blood --version` reports `0.0.26`) — installed into `~/.local/blood` on Linux or via Blood's Windows installer (`install.ps1`).
- Clang **16+** (`clang++`).
- **Windows 11 native DX12 builds**: Visual Studio x64 Native Tools (MSVC C++ Build Tools, Windows 10/11 SDK, `lld-link.exe`).
- Git line endings: `git config core.autocrlf false && git config core.eol lf`.

### Linux Verification Workflow
Blood does not cross-link MinGW `.exe` binaries from Linux, so Linux runs full type/effect checks, linting, seeded tests, zero-alloc proofs, ABI/C++ verification, headless PNG visual regression, and Windows LLVM IR emission checks:

```sh
blood check --all-errors
blood lint
blood test --seeds 256 --engine vm
blood test --seeds 256 --release
scripts/audit.sh          # full 7-gate audit once introduced in M0
```

### Windows 11 Direct3D 12 Build (Available After M0 Completion)
From a Visual Studio x64 Native Tools prompt:

```powershell
.\build_windows.ps1
```

See [AGENTS.md](AGENTS.md) for Blood v0.0.26 coding rules and [ROADMAP.md](ROADMAP.md) for milestone status.
