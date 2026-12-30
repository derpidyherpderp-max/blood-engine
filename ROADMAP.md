# Blood Engine Roadmap (M0–M7)

Milestone tracking aligned with the Blood Engine Architecture & Implementation Plan (Blood **v0.0.26**).

| Milestone | Status | Summary |
|---|---|---|
| **M0** | **Complete** | Toolchain bootstrap (`v0.0.26`), multi-package workspace migration, `packages/abi` + `packages/abi_gen`, DX12 + Linux verification backends, Windows build scripts, 7-gate `scripts/audit.sh` |
| **M1** | **Complete** | `@derive(std.SoA)` Archetype ECS, hierarchical Scene Tree, Assets, reverse-Z non-stalling DX12 upgrade, Core Studio |
| **M2** | **Complete** | Forward+ & Deferred PBR Render Graph, OpenPBR Material Graph, 2D Engine, Skeletal Animation + IK & Sequencer |
| **M3** | **Complete** | Zero-alloc 3D/2D Physics, `pkg/audio` Studio DSP Mixer, Dual Scripting (Blueprints VM + `pkg/lua` + hot-reload `dylib`) |
| **M4** | **Complete** | Open-World Terrain (erosion, voxels, splines, foliage, World Partition), GPU FX, model-checked NavMesh/AI, Retained UI & InputMap |
| **M5** | **Complete** | `.bpak` compressed VFS, live CPU + GPU + Zero-Alloc Flamegraph Profiler, Multi-Platform Exporter |
| **M6** | **Complete** | Deterministic Multiplayer (`BNET`, prediction, lag comp, audited RFC WAN security, STUN/Relay), model-checked Live Co-Dev & `F1` Quick Start Guide |
| **M7** | **Complete** | Blood Hub (`blood-hub`), 4 playable Genre Starter Kits, `.bext.json` Extension SDK, 8-case Automated Visual Regression CI, Offline Docs Portal & Windows 11 v1.0 bundler |

## Milestone Checklists

### M0 — Toolchain Bootstrap, Workspace Migration & Audit Harness *(Complete)*
- [x] Install SHA-256 verified Blood `0.0.26` and verify `.Blood` package fetching (`math`, `abi`, `image`, `gpu`, `verify`)
- [x] Initialize `blood-engine` git repository, `.gitignore`, `.gitattributes`, `workspace.blood`, `AGENTS.md`, `ROADMAP.md`, `README.md`
- [x] `packages/abi/` (`caps: []`) + `packages/abi_gen/` (`caps: [.Fs, .Stdio]`): `@repr(C) @derive(Copy, abi.C, abi.Hlsl)` shared structs & header generator (`native/blood_engine_abi.h`, `native/shaders_abi.hlsli`)
- [x] `native/`: DX12 + Dear ImGui (docking) Windows 11 backend (`d3d12_backend.cpp`) & paired Linux C++17 Z-buffer software rasterizer verification backend (`linux_backend.cpp`)
- [x] `packages/editor/`: migrate prototype to idiomatic Blood v0.0.26 (0 lint findings, 20/20 tests, 256-seed property tests, `@budget(max_heap_allocs: 0)` proof)
- [x] `build_windows.ps1` & `native/build_native.ps1` reproducible Windows 11 builds
- [x] `scripts/audit.sh` passing all 7 gates (incl. headless PNG render + `x86_64-pc-windows-msvc` LLVM IR 43-shard emit)

### M1 — `@derive(std.SoA)` Archetype ECS, Scene Tree, Reverse-Z DX12 & Core Studio *(Complete)*
- [x] `packages/ecs/`: generational `EntityId`, O(1) sparse-set + `@derive(std.SoA)` tables (7 components), `std.simd.f32x4` kinematics, `pkg/graph` DAG parallel schedule, `@budget(max_heap_allocs: 0)` proofs
- [x] `packages/scene/`: Scene Tree hierarchy, typed `SignalBus`, Prefabs & overrides, Undo/Redo (64-step), tombstone-free PIE `SceneSnapshot`, fixed timestep, `.bscene.json` (`MemFs`-verified)
- [x] `packages/assets/`: FNV-1a-128 GUID `.meta.json` `AssetServer`, 7 procedural meshes, pure-Blood OBJ & GLB v2 loaders, `pkg/image` textures, content-hash hot-reload
- [x] Non-stalling DX12 & Linux PBR backends: 3-frame ring + per-slot fences, `WM_SIZE` resize, 4096-slot free-list SRV heap, reverse-Z Cook-Torrance GGX PBR, `R32_UINT` picking (`PICK_OK center=1 sky=miss`)
- [x] Core dockable Studio UI (Toolbar w/ `Alloc/f` badge, Outliner, Inspector, Content Browser, Console) + 7/7 `scripts/audit.sh` green (51 Windows IR shards)

### M2 — AAA Rendering, OpenPBR Material Graph, 2D Engine, Animation + IK & Sequencer *(Complete)*
- [x] `packages/render/`: Forward+/Deferred Render Graph (`pkg/gpu` `FrameRing`/`LeaseTracker`/`LruIndex`/`Gpu.Sim`), `16×9×24` zero-alloc `ClusterGrid`, 3-cascade texel-snapped CSM + `HemisphereAmbient`, `PostProcessVolume` + `VirtualCameraBrain`, 20 OpenPBR (`pkg/materials`) presets, `MaterialGraph` → HLSL/WGSL + live `pkg/shader` CPU eval, 2D pipeline (`Camera2D`, `Sprite2D`, 4-bit NESW `Tilemap2D`, `Light2D`), procedural OpenPBR & 2D silhouette textures
- [x] `packages/anim/`: 12-joint stylized biped, `idle_breathe`/`hero_wave` clips, 1D/2D blend trees & `AnimStateMachine`, `f64` 2-bone analytic IK + FABRIK IK, Mixamo/Unreal/Unity/Biped retargeting, pure-Blood ASCII FBX 7.x loader, `pkg/motion` + `pkg/timeline` `SequencePlayer`
- [x] DX12 & Linux backends + Studio M2 integration (8 `gfx_*` ABI entry points, 12 C / 7 HLSL structs, 3D Forward+/Deferred/Clusters & 2D showcase rendering, 7/7 `scripts/audit.sh` green, 59 Windows IR shards; dedicated Shader/Sequencer/Tilemap dock panels + DX12 Deferred G-Buffer pass tracked as follow-up polish)

### M3 — Physics, Studio Audio DSP & Dual Scripting *(Complete)*
- [x] `packages/physics/`: `@derive(std.SoA)` + `std.simd.f32x4` 3D/2D rigid-body physics (AVL Dynamic BVH, analytic + SAT + GJK/EPA 3D & 2D narrowphase, Heightfield, warm-started PGS solver, ray/sphere/AABB queries, 2 `@budget(max_heap_allocs: 0)` proofs + 2× 256-seed `pkg/verify` properties)
- [x] `packages/audio/`: `pkg/audio` 4-bus mixer (`Master`/`SFX`/`Music`/`UI`), 32-voice pool, Bus DSP Rack (3-band SVF EQ, SVF/Ladder LPF, `HouseholderFdnReverb`, `GlueCompressor`, 4 presets), 3D/2D spatial attenuation, 5 `audio.sfx` procedural clips, WAV + lossless `pkg/flac` codecs, WASAPI + Linux capture ring, BS.1770-4 LUFS QA (`AUDIO_QA_OK`)
- [x] `packages/script/` & `packages/plugin_sample/`: Blueprints AST + register bytecode VM (`@budget(max_heap_allocs: 0)` & `@budget(max_steps: 500_000)`), sandboxed `pkg/lua` 5.1 host (deterministic seed, zero unaudited crypto), hot-reloadable native Blood `cdylib`/`dylib` (`--state-type` `blood.hot_state_abi.v3`, 32 B `"BPLG"` CRC32 snapshot codec, `PLUGIN_OK`)
- [x] Studio & DX12/Linux M3 upgrades: 14 C / 7 HLSL structs, 17 `extern "C"` entry points, `uv_scale=6.0` terrazzo tiling, DX12 2-pass Deferred G-Buffer MRT & deferred SRV retirement, 12 balanced ImGui dock panels (incl. Shader/Material Graph, Sequencer, Tilemap Painter, Blueprints, Script Editor, Audio Mixer & Bus DSP Rack, Plugins), Linux M3 DSP/Telemetry HUD overlay, 7/7 `scripts/audit.sh` green (93 Windows IR shards)

### M4 — Open-World Terrain, GPU FX, NavMesh/AI & Retained UI *(Complete)*
- [x] `packages/world/`: `49×49` heightmap + 4-layer biome splatmap (`pkg/noise`), deterministic hydraulic & thermal erosion, 32-step Undo/Redo, Surface Nets 3D SDF cave arch & CSG, Catmull-Rom road carving, `@derive(std.SoA)` wind-sway foliage, `std.tasks` async World Partition (`Tasks.Deterministic`), `std.simd.f32x4` Blood FX particles (2 `@budget(max_heap_allocs: 0)` proofs + 2× 256-seed properties)
- [x] `packages/ai/`: heightfield NavMesh baker (`pkg/graph` `CsrDiGraph.astar_u64` + 2D LOS string-pulling smoothing + debug lines), `@derive(std.SoA)` pairwise RVO crowd avoidance, zero-alloc Behavior Tree, 8-state AI FSM formally model-checked & liveness-proved via `pkg/verify` (`8` states, `26` edges, `0` deadlocks, `fair: 0`)
- [x] `packages/ui_game/`: anchor/flex Retained Game UI (`.bui.json`), pure-Blood 95-glyph 128×64 ASCII bitmap font atlas, rebindable `InputMap` with conflict detection (`2` `@budget(max_heap_allocs: 0)` proofs + 2× 256-seed properties)
- [x] Studio & DX12/Linux M4 upgrades: 18 C / 9 HLSL structs, 18 `extern "C"` entry points (`gfx_submit_world_overlays`), HLSL `cs_5_0` compute particle shader, reverse-Z line & additive billboard PSOs, DX12 `PendingWorldUiEdits` write-back + 5-brush `Splat (4)`, 17 balanced ImGui dock panels (incl. Terrain & World, Blood FX, AI & NavMesh, UI Designer, Input Map), Linux M4 overlays & HUD, 7/7 `scripts/audit.sh` green (`100` Windows IR shards)

### M5 — `.bpak` VFS, Live Flamegraph Profiler & Multi-Platform Exporter *(Complete)*
- [x] `packages/pak/`: `.bpak` compressed VFS (`BPAK\0`, `pkg/lz4`, `std.compress.zstd`, Store fallback, IEEE CRC32 TOC & payloads, deterministic sorting, linear `std.ReadMap` zero-copy `mmap_ro`, `PakVfs` overlay, `@budget(max_heap_allocs: 0)` + 3× 256-seed properties)
- [x] `packages/export/` & `packages/runtime/`: 4-target exporter (Windows 11 x64 DX12, Linux x64, macOS arm64, WebAssembly/WebGPU w/ escaped HTML/Plist/JS/shell launchers) + standalone `blood-runtime` (`open_mmap` `RUNTIME_PAK_OK`) + 3-target LLVM IR matrix (`Win11` 103 / `macOS` 50 / `Wasm32` 41 shards)
- [x] `packages/profiler/` & Studio M5 upgrades: 20 C / 9 HLSL structs, 19 `extern "C"` entry points (`gfx_submit_m5_state`), live 120-frame CPU + DX12 `ID3D12QueryHeap` GPU + `std.perf` zero-alloc flamegraph profiler & Chrome Trace JSON, `PendingM5UiEdits` write-back, 19 balanced ImGui panels (`+Profiler & Flamegraph`, `Export & .bpak Inspector`), M4 daytime sky gradient + `512×512` splat road polish, 7/7 `scripts/audit.sh` green

### M6 — Deterministic Multiplayer & Live Concurrent Co-Dev *(Complete)*
- [x] `packages/net_sec/` (`caps: []`): audited pure-Blood FIPS 180-4 SHA-256, RFC 4231 HMAC-SHA256 (TC 1/2/3/4/6/7), RFC 8439 ChaCha20 (§2.3.2 & §2.4.2), constant-time EtM, expiring `AuthToken`, 64-bit `ReplayWindow`, RFC 5389/5769 STUN codec (`2` `@budget(max_heap_allocs: 0)` proofs, `2×` 256-seed properties, `0` unaudited crypto)
- [x] `packages/net/` (`caps: [.Net, .Clock]`): `BNET` framing (`pkg/lz4`, CRC32, ChaCha20+HMAC, `AckTracker`, Karn RTT/RTO), `UdpTransport`, `StunServer`, `NatPunchSession`, `UdpRelayServer`, delta `ReplicationServer` + spatial culling, `SnapshotBuffer`, `RpcRouter`, `PredictedEntityController`, 120-frame `LagCompensator`, deterministic `std.sim.NetEnv` WAN loss/partition/heal sim (`12/12` release, `8` `@budget(max_heap_allocs: 0)` attrs, `2×` 256-seed properties)
- [x] `packages/codev/` (`caps: []`): Lamport LWW `CoDevDoc`, `SoftLockTable`, `CoDevSession` (valley collaborator frustums, 3D pins, team chat), `MultiClientPie`; formal `pkg/verify` proofs (`CoDevLwwModel`: `308` states / `504` edges `Proof.Proved`; `SoftLockModel`: `5` states / `14` edges `fair=0` `Proof.Proved` + non-vacuity check); `2` `@budget(max_heap_allocs: 0)` proofs + `2×` 256-seed properties
- [x] Studio, DX12 & Linux M6 upgrades + M5 polish: `22` C / `9` HLSL structs, `20` `extern "C"` prototypes (`gfx_submit_m6_state`), `PendingM6UiEdits` write-back, Outliner collaborator lock tags, **21 balanced ImGui panels** (`+Net & Co-Dev Lab`, `Quick Start Guide (F1)`), DX12 Forward+ 3-stop daytime sky + `kQueriesPerFrame = 4u`, Linux `V0.6 | M6` HUD modes `5`/`6` + `10000.0f` profiler threshold + sub-ms sparkline scaling, crowd agent 0 `ts[0]=0.23`, `--net-overlay` / `--quick-guide` / `--net-qa` (`NET_QA_OK`), `7/7` `scripts/audit.sh` green (VM `180/180` + `32/32` 256-seed, Release `213/213` + `35/35` 256-seed, **36 `@budget` attrs** [`35` zero-alloc + `1` `max_steps: 500_000`], 3-target IR `109`/`50`/`41` shards)

### M7 — Blood Hub, Starter Kits, Extension SDK, Visual Regression CI & Docs Portal *(Complete — v1.0)*
- [x] `packages/sdk/` (`caps: []`): `.bext.json` manifests, semver checks, 4 built-in extensions (`Grid & Snap Gizmo`, `LOD & Tri Budget`, `Palette Importer`, `Camera Bookmarks`), `.hex`/`.gpl` importer, zero-alloc gizmos (`54` lines) & ABI infos (`11/11` VM/Release, `2` `@budget(max_heap_allocs: 0)`, `2×` 256-seed properties)
- [x] `packages/templates/` (`caps: [.Fs]`): 4 playable Genre Starter Kits (`FPS Arena`, `Third-Person Action`, `2D Platformer`, `Top-Down RPG`) with Retained `.bui.json` HUDs, conflict-free `InputMap`s, Lua/Blueprint scripts, and safe 6-file `scaffold_project` (`8/8` VM, `10/10` Release incl. `MemFs`, `2` `@budget(max_heap_allocs: 0)`, `2×` 256-seed properties)
- [x] `packages/hub/` (`entry: "blood_hub.main"`): standalone pure-Blood `blood-hub` launcher CLI (`--list-kits`, `--list-extensions`, `--scaffold`, `--discover`, `--hub-qa`: `HUB_QA_OK kits=4 scaffolded=24 extensions=4 installs=1 projects=4`, `46` Windows x64 LLVM IR shards)
- [x] Studio, Native DX12/Linux, CI & Docs: `24` C / `9` HLSL structs, `21` `extern "C"` prototypes (`gfx_submit_m7_state`), `23/23` balanced DX12 ImGui windows (`+Extensions SDK`, `+Blood Hub Launcher`, `PendingM7UiEdits`), Linux `V1.0 | M7` HUD modes `7`/`8` + Starter Kit top pills, offline `docs/index.html` (`79.6 KB`, `0` external fetches), upgraded `build_windows.ps1` (`blood-editor.exe`, `blood-hub.exe`, `blood-runtime.exe`, `blood_plugin_sample.dll`, `-PackageZip`), 8-case `scripts/visual_regression.sh` (`VISUAL_REGRESSION_OK cases=8/8`), and `7/7` `scripts/audit.sh` across all **25 packages** (`17` `.Blood` deps, `0` lint errors/warnings, VM `211/211` + `37/37` 256-seed, Release `247/247` + `40/40` 256-seed, **41 `@budget` attrs** [`40` zero-alloc + `1` `max_steps: 500_000`], 4-binary IR `111`/`46`/`50`/`41` shards)
