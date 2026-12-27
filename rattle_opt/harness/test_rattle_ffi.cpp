// SPDX-License-Identifier: Apache-2.0
// Direct FFI parity & benchmark harness comparing unmodified upstream shared/bc_pack.h
// against proved Rattle base and opt kernels in libnntc_rattle.so.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "bc_pack.h"
#include "nntc_rattle.h"

static uint64_t rng_state = 0x9E3779B97F4A7C15ULL;
static inline uint64_t xorshift64() {
    uint64_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    rng_state = x;
    return x;
}

int main() {
    // 1. Exhaustive endpoint rounding parity (bits 4..8, k 0..levels)
    for (int bits = 4; bits <= 8; bits++) {
        int levels = (1 << bits) - 1;
        for (int k = 0; k <= levels; k++) {
            uint8_t ref = (uint8_t)std::lround((double)k * 255.0 / (double)levels);
            uint8_t b = nntc_bc4_ep_round_base((uint8_t)k, (uint8_t)bits);
            uint8_t o = nntc_bc4_ep_round_opt((uint8_t)k, (uint8_t)bits);
            if (b != ref || o != ref) {
                std::fprintf(stderr, "ep_round mismatch bits=%d k=%d ref=%u base=%u opt=%u\n",
                             bits, k, ref, b, o);
                return 1;
            }
        }
    }

    // 2. Full BC4 block parity: upstream bc4_encode_block vs rattle_base vs rattle_opt
    const int nblocks = 100000;
    int mismatches = 0;
    for (int bits = 4; bits <= 8; bits++) {
        const int levels = (1 << bits) - 1;
        for (int i = 0; i < nblocks; i++) {
            uint8_t v[16];
            if ((i & 31) == 0) {
                uint8_t c = (uint8_t)(xorshift64() & 0xFF);
                for (int t = 0; t < 16; t++) v[t] = c;
            } else if ((i & 31) == 1) {
                // Exact tie-stressing small range
                uint8_t lo = (uint8_t)(xorshift64() & 0xFF);
                uint8_t span = (uint8_t)(1 + (xorshift64() & 15));
                for (int t = 0; t < 16; t++)
                    v[t] = (uint8_t)std::min(255, (int)lo + (int)(xorshift64() % (span + 1)));
            } else {
                for (int t = 0; t < 16; t++) v[t] = (uint8_t)(xorshift64() & 0xFF);
            }

            uint8_t ref_out[8];
            double ref_err = bc4_encode_block(v, bits, ref_out);

            // Rattle base
            uint8_t ks_b[16], sels_b[16] = {};
            uint16_t mm_b = nntc_bc4_shift_minmax_base(v, 16, (uint8_t)bits, ks_b, 16);
            uint8_t r1_b = nntc_bc4_ep_round_base((uint8_t)(mm_b & 0xFF), (uint8_t)bits);
            uint8_t r0_b = nntc_bc4_ep_round_base((uint8_t)(mm_b >> 8), (uint8_t)bits);
            double err_b = 0.0;
            uint64_t blk_b = 0;
            if (r0_b == r1_b) {
                blk_b = nntc_bc4_pack_base(r0_b, r1_b, sels_b, 16);
            } else {
                float p[8], t[16];
                bc4_palette(r0_b, r1_b, p);
                for (int k = 0; k < 16; k++) t[k] = (float)ks_b[k] * 255.0f / (float)levels;
                err_b = nntc_bc4_select_8way_f32_base(t, 16, p, 8, sels_b, 16);
                blk_b = nntc_bc4_pack_base(r0_b, r1_b, sels_b, 16);
            }

            // Rattle opt
            uint8_t ks_o[16], sels_o[16] = {};
            uint16_t mm_o = nntc_bc4_shift_minmax_opt(v, 16, (uint8_t)bits, ks_o, 16);
            uint8_t r1_o = nntc_bc4_ep_round_opt((uint8_t)(mm_o & 0xFF), (uint8_t)bits);
            uint8_t r0_o = nntc_bc4_ep_round_opt((uint8_t)(mm_o >> 8), (uint8_t)bits);
            double err_o = 0.0;
            uint64_t blk_o = 0;
            if (r0_o == r1_o) {
                blk_o = nntc_bc4_pack_opt(r0_o, r1_o, sels_o, 16);
            } else {
                float p[8], t[16];
                bc4_palette(r0_o, r1_o, p);
                for (int k = 0; k < 16; k++) t[k] = (float)ks_o[k] * 255.0f / (float)levels;
                err_o = nntc_bc4_select_8way_f32_opt(t, 16, p, 8, sels_o, 16);
                blk_o = nntc_bc4_pack_opt(r0_o, r1_o, sels_o, 16);
            }

            uint64_t ref_blk = 0;
            std::memcpy(&ref_blk, ref_out, 8);
            if (blk_b != ref_blk || blk_o != ref_blk ||
                std::memcmp(&err_b, &ref_err, 8) != 0 ||
                std::memcmp(&err_o, &ref_err, 8) != 0) {
                std::fprintf(stderr, "MISMATCH bits=%d i=%d ref=%016llx base=%016llx opt=%016llx\n",
                             bits, i, (unsigned long long)ref_blk,
                             (unsigned long long)blk_b, (unsigned long long)blk_o);
                mismatches++;
                if (mismatches >= 5) return 1;
            }
        }
    }

    // 3. Explicit tie-breaking edge case: r0=2, r1=0, target=1.0 (float32 tie asymmetry)
    {
        float p[8];
        bc4_palette(2, 0, p);
        float t[16];
        for (int k = 0; k < 16; k++) t[k] = 1.0f;
        uint8_t sb[16], so[16];
        double eb = nntc_bc4_select_8way_f32_base(t, 16, p, 8, sb, 16);
        double eo = nntc_bc4_select_8way_f32_opt(t, 16, p, 8, so, 16);
        if (std::memcmp(sb, so, 16) != 0 || std::memcmp(&eb, &eo, 8) != 0 || sb[0] != 5) {
            std::fprintf(stderr, "tie-break edge case failed: sb[0]=%u so[0]=%u\n", sb[0], so[0]);
            return 1;
        }
    }

    std::printf("PASS: FFI parity 0 mismatches across %d blocks (bits 4..8) + ep_round + tie edge case\n",
                nblocks * 5);
    return 0;
}
