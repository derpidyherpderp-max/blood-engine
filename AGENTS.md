# Blood Engine — Agent & Contributor Guide (Blood v0.0.26)

This repository is a multi-package Blood v0.0.26 workspace (`workspace.blood` + `packages/*`).

## Before Writing Code
- Consult offline documentation first — **never guess signatures**:
  - `blood guide` / `blood guide packages` / `blood guide ffi` / `blood guide std` / `blood guide list`
  - `blood map --sig 'pkg.*'` and `blood show --docs <sym>`
- Keep `package.lock` at the **workspace root** (`blood pkg lock` from repo root after adding/updating `.Blood` deps).
- Line endings are LF (`.gitattributes`); `*.bat` and `*.ps1` use CRLF. Keep `core.autocrlf false` and `core.eol lf`.

## Blood v0.0.26 Rules
1. **Explicit namespaces & visibility**: Start every `.blood` file with `namespace <pkg>.<mod>`. Mark every top-level declaration and struct field explicitly `pub` or `priv` (no bare `fn` -> zero `unwired_export`).
2. **Forbidden syntax / idioms**:
   - No `/* */` block comments — use `//` and `///`.
   - No `let mut` — locals are mutable by default.
   - No `as` casts — use typed conversions (`.to_f32()`, `.to_u32()`, `.to_u64()`).
   - No `.copy()`.
   - No redundant `std.` prefixes where `@prelude` applies (`Vec`, `Option`, `Result`, `Map`, `Set`).
3. **Zero silent clones on hot paths**: Use `get_view`, `view_of()`, `for x in mut xs`, `Vec.append_move`, `std.mem.replace`, `: view str` slices, and `std.bytes.Bytes.clear()`.
4. **Zero-allocation hot paths**: Keep per-frame simulation, culling, extraction, physics, and audio DSP loops allocation-free, verified with `@budget(max_heap_allocs: 0)` test wrappers.
5. **Explicit errors & linear handles**: Name failure types in `fails { ... }`; avoid silent catch-alls. Consume `linear` GPU/OS handles on every exit path via `defer`/`move`.
6. **Reuse first-party `.Blood` packages**: Prefer `math`, `abi`, `gpu`, `image`, `materials`, `noise`, `audio`, `color`, `motion`, `timeline`, `lua`, `lz4`, `graph`, `pool`, `cache`, and `verify`.
   - `abi.Hlsl` emits SM 6.x `StructuredBuffer` / scalar-packed layout (not 16-byte `cbuffer` packing; pass `-fvk-use-scalar-layout` for SPIR-V).
   - Never pull unaudited pre-alpha Blood crypto/TLS (`std.crypto`, BLAKE3 in `std.hash`, `pkg/tls`, `pkg/jwt`).
7. **FFI & Native Backends**: All C++/HLSL interop structs come from `@repr(C) @derive(Copy, abi.C, abi.Hlsl)` in `packages/abi/` with `static_assert` size/offset checks on the C++ side. No game logic in native backends.

## Verification
Run the full milestone gate before signing off:
- `scripts/audit.sh` (covers `blood check --all-errors`, `blood lint`, `blood test --seeds 256` on VM & release, `@budget(max_heap_allocs: 0)` proofs, ABI header regen + strict C++ compile, headless visual regression PNG checks, and `x86_64-pc-windows-msvc` IR emission).
