# Flow Ledger: `richgel999/nntc`

## Step 1: Repo, Baseline & Exploration
- Cloned `https://github.com/richgel999/nntc.git` (`main` at `8e18640`) to `/home/offlineartisan/code/rattle-scratchpad/nntc`.
- Verified `Apache-2.0` license for root and `shared/bc_pack.h`. No AI ban, no DCO/CLA, no open PRs.
- Built baseline `nntc_cpu_check` and `nntc_encode` (CPU + CUDA 13.5.37 with `-fmad=false` and `-ffp-contract=off`) cleanly.
- Verified exhaustively across all `32,640` `(r0 > r1)` pairs and all `k in 0..levels` for `bits in 4..8`:
  - `(k * 255 + (levels >> 1)) / levels == std::lround(k * 255.0 / levels)`: `0` mismatches.
  - `(float)k * (255.0f / levels)` vs `(float)k * 255.0f / (float)levels`: mismatches for `bits = 5, 6, 7` (13, 34, 5) — must use exact LUT or exact divide.
  - `(float)num * (1.0f / 7.0f)` vs `(float)num / 7.0f`: `107,226` mismatches — must use exact `/ 7.0f` (or `constexpr float kDiv7Lut[1786]`).
  - Float32 `(p[a] + p[b]) * 0.5f` midpoint vs exact `fabs`: `958` mismatches (bits 4, 6, 8) due to float32 tie rounding.
  - Exact `fabs(p[i] - target)` in SIMD (`div7` LUT + `min_ps` + `cmplt_ps`): `0` selector diffs and `0` `double err` bit diffs.
- Interleaved 30-round pinned CPU-0 (`taskset -c 0`) prototype benchmark (65,536 blocks, `-O3 -ffp-contract=off`):
  - Default SSE2: `bits=4` 1.26x, `bits=6` 1.25x, `bits=8` (default `--l0 bc8`) 1.49x.
  - AVX2 (`-mavx2`): `bits=4` 1.70x, `bits=6` 1.78x, `bits=8` 2.16x.

## Step 2: Rattle Proofs & FFI Verification
- Scaffolded `rattle_opt/` with crate slug `nntc` depending on `@rattle_dsp_proofs//dsp_core` (`sub32`, `add64`, `mul64`, `f32_to_f64`, `SimdLanes`, `Canon`, `IntSimdLanes`, `BitPackAlgebra`, `FftAlgebra`, `ScheduleAlgebra`).
- All crates `#![targets("x86_64-linux")]`, `#![total]`, `proved = True`, 0 axioms, 0 `unproved`, 0 `proved = False`, 0 `unsafe` code.
- `bazel test @rattle_dsp_proofs//dsp_core:dsp_core_test //base:nntc_base_test //opt:nntc_opt_test`: 3/3 PASSED.
- `bazel build //:nntc_bridge //:libnntc_rattle.so`: PASSED.
- `dup_scan.py --min 2 --extra rattle_opt`: 0 duplicates.
- Codegen check (`objdump -d bazel-bin/libnntc_rattle.so`): 1,084 `ymm`/`xmm` instructions; `ud2` only in cold `_panic`/`_overflow` stubs (0 in hot loops).
- Rattle planted-bug checks:
  - `simd_lt -> simd_le` in `opt/src/lib.rt`: caught by Rattle (`FAILED TO BUILD`).
  - Semantic mask swap `m1 -> m0` in `bs1` (`opt/src/lib.rt`): caught by Rattle (`Checking the theorem of //opt:nntc_opt.tests failed`).
  - Restored and re-verified PASS.
- Direct FFI parity harness (`rattle_opt/harness/test_rattle_ffi.cpp`): PASS, 0 mismatches across 500,000 blocks (bits 4..8) + exhaustive `ep_round` + `r0=2, r1=0, target=1.0` float32 tie-breaking edge case.

## Step 3: Native Backport & Multi-Target Verification
- Pending.

## Step 4: PR Posting & Cleanup
- Pending.
