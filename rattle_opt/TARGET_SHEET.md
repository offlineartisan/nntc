# Target Sheet: `richgel999/nntc`

## Repository & Policy
- **Upstream repo:** `richgel999/nntc` (`main` at `8e18640`)
- **License (root):** `Apache-2.0` (`LICENSE`)
- **License (target file `shared/bc_pack.h`):** `Apache-2.0` (per `README.md` line 550)
- **CLA / DCO:** None detected; no `CONTRIBUTING.md`, `AGENTS.md`, `CLAUDE.md`, or `.github/PULL_REQUEST_TEMPLATE*` in repo.
- **AI policy:** None restricting AI contributions found in `README.md`, `CMakeLists.txt`, or `shared/`.
- **Open PRs:** None (`gh pr list --state open` returned empty).
- **Build & compiler flags:**
  - CMake 3.20+, Ninja, C++17, Release (`-O3`), `-Wall -Wextra -ffp-contract=off`
  - CUDA backend: `nvcc 13.5.37` with `-fmad=false` and `-Xcompiler=-Wall;-Xcompiler=-Wextra;-Xcompiler=-ffp-contract=off`
  - Host CPU: AMD Ryzen 9 7900X3D 12-Core Processor (x86-64 Linux)
  - Compilers: GCC 16.2.1, Clang 23.1.5, nvcc 13.5.37
- **Sanitizers:** ASan + UBSan (`-fsanitize=address,undefined -fno-omit-frame-pointer`)
- **Check/test targets:** `nntc_cpu_check` (compiles without `NNTC_CUDA`), `nntc_encode` (CPU + CUDA)

## Primary Target
- **File:** `shared/bc_pack.h:95-176`
- **Symbol:** `bc4_encode_block(const uint8_t v[16], int bits, uint8_t out[8]) -> double`
- **Shipped callers:**
  - `bc_pack_level()` (`shared/bc_pack.h:196-224`)
    - `src/export.cpp:313` (`level0_pack_seed`)
    - `src/export.cpp:412` (`level0_decode`)
    - `src/export.cpp:609` (`export_asset`)
  - Shared with `viewer/main.cpp:314`, `viewer_d3d12/main.cpp:740`, `viewer_vk/main.cpp`, `viewer/bc_check.cpp:87`.
- **Default shipped mode:** `--l0 bc8` sets `bits0[c] = 8` (`src/options.h:83`, `src/main.cpp:1336`). `--l0 palette --bits0 4` uses `bits = 4`. Bits `1..3` use lossless relabelling.
- **Note:** `src/refine_bc.cu:95` includes `shared/bc_pack.h` (host-side; compiled by `nvcc` host compiler with `-ffp-contract=off`). Keep `#if !defined(__CUDA_ARCH__)` guards clean.
- **Contract regime:**
  - Quantization / min-max / endpoint rounding / 3-bit packing: **Regime A** (exact integer over `ℕ`).
  - Palette evaluation, 16×8 nearest-entry argmin, and sequential `double` squared error accumulation: **Regime B** (exact IEEE-754 binary32 / binary64 at `-ffp-contract=off`, 0 ULP bit-identical).

## Rattle Proof Scope (`rattle_opt/`)
- **Crate slug:** `nntc` (`//base:nntc_base`, `//opt:nntc_opt`, `//:nntc_bridge`, `//:libnntc_rattle.so`)
- **Shared dep:** `@rattle_dsp_proofs//dsp_core`
- **Proved kernel pairs:**
  1. `bc4_shift_minmax_base` / `bc4_shift_minmax_opt`: 16-texel bit shift `v[t] >> (8 - bits)` + `kmin`/`kmax` reduction (`u8x16` SIMD `reduce_min`/`reduce_max` via `dsp_core` `min16_u8_fold`/`max16_u8_fold`).
  2. `bc4_select_8way_f32_base` / `bc4_select_8way_f32_opt`: 16×8 exact IEEE-754 `|p[i] - target[t]|` nearest-entry argmin with strict `<` tie-breaking + sequential `f64` squared error accumulation (2× `f32x8` SIMD via `dsp_core` `SimdLanes` + `Canon` + `f32_to_f64`).
  3. `bc4_pack_base` / `bc4_pack_opt`: 16×3-bit BC4 selector packing into 8-byte `u64` (hierarchical packing via `dsp_core` `pack3_16_hierarchical`).
  4. `bc4_ep_round_base`: exact integer endpoint rounding `(k * 255 + (levels >> 1)) / levels` for `bits` in `4..=8`.
  5. `bc4_palette_8_base` / `bc4_palette_8_opt`: 8-entry float32 palette evaluation (`((8 - i) * r0 + (i - 1) * r1) / 7.0f` matching `bc4_palette`).
