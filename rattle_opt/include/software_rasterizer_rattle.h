/* SPDX-License-Identifier: MIT */
#ifndef SOFTWARE_RASTERIZER_RATTLE_H
#define SOFTWARE_RASTERIZER_RATTLE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Preconditions:
 * - All pointers non-NULL when corresponding len > 0.
 * - Output slices must not alias input slices or each other.
 * - u_len == v_len == w_len == px_len (returns -1 on mismatch).
 */
int32_t sr_barycentric2d_row_base(
    float ax, float ay, float e0x, float e0y, float e1x, float e1y, float inv_det,
    const float *px_ptr, size_t px_len, float py,
    float *u_ptr, size_t u_len,
    float *v_ptr, size_t v_len,
    float *w_ptr, size_t w_len);

int32_t sr_barycentric2d_row_opt(
    float ax, float ay, float e0x, float e0y, float e1x, float e1y, float inv_det,
    const float *px_ptr, size_t px_len, float py,
    float *u_ptr, size_t u_len,
    float *v_ptr, size_t v_len,
    float *w_ptr, size_t w_len);

/*
 * Preconditions:
 * - All pointers non-NULL when corresponding len > 0.
 * - Output slices must not alias input slices or each other.
 * - by_len == bz_len == ox_len == oy_len == oz_len == bx_len (returns -1 on mismatch).
 */
int32_t sr_persp_correct_batch_base(
    const float *bx_ptr, size_t bx_len,
    const float *by_ptr, size_t by_len,
    const float *bz_ptr, size_t bz_len,
    float w0, float w1, float w2,
    float *ox_ptr, size_t ox_len,
    float *oy_ptr, size_t oy_len,
    float *oz_ptr, size_t oz_len);

int32_t sr_persp_correct_batch_opt(
    const float *bx_ptr, size_t bx_len,
    const float *by_ptr, size_t by_len,
    const float *bz_ptr, size_t bz_len,
    float w0, float w1, float w2,
    float *ox_ptr, size_t ox_len,
    float *oy_ptr, size_t oy_len,
    float *oz_ptr, size_t oz_len);

#ifdef __cplusplus
}
#endif

#endif /* SOFTWARE_RASTERIZER_RATTLE_H */
