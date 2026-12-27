// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Precondition: 4 <= bits <= 8, k < (1u << bits).
uint8_t nntc_bc4_ep_round_base(uint8_t k, uint8_t bits);
uint8_t nntc_bc4_ep_round_opt(uint8_t k, uint8_t bits);

// Precondition: 4 <= bits <= 8, v_len >= 16, ks_len >= 16, non-aliasing.
// Returns kmin | (kmax << 8).
uint16_t nntc_bc4_shift_minmax_base(const uint8_t* v_ptr, size_t v_len, uint8_t bits,
                                    uint8_t* ks_ptr, size_t ks_len);
uint16_t nntc_bc4_shift_minmax_opt(const uint8_t* v_ptr, size_t v_len, uint8_t bits,
                                   uint8_t* ks_ptr, size_t ks_len);

// Precondition: sels_len >= 16.
uint64_t nntc_bc4_pack_base(uint8_t r0, uint8_t r1, const uint8_t* sels_ptr, size_t sels_len);
uint64_t nntc_bc4_pack_opt(uint8_t r0, uint8_t r1, const uint8_t* sels_ptr, size_t sels_len);

// Precondition: targets_len >= 16, pal_len >= 8, sels_len >= 16, non-aliasing.
// Returns exact sequential IEEE-754 binary64 squared error sum over t = 0..15.
double nntc_bc4_select_8way_f32_base(const float* targets_ptr, size_t targets_len,
                                     const float* pal_ptr, size_t pal_len,
                                     uint8_t* sels_ptr, size_t sels_len);
double nntc_bc4_select_8way_f32_opt(const float* targets_ptr, size_t targets_len,
                                    const float* pal_ptr, size_t pal_len,
                                    uint8_t* sels_ptr, size_t sels_len);

#ifdef __cplusplus
}
#endif
