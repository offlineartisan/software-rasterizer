// SPDX-License-Identifier: MIT
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <vector>

#include "software_rasterizer_rattle.h"
#include <math/utility.h>

static bool bit_eq(float a, float b) {
    uint32_t ua, ub;
    std::memcpy(&ua, &a, 4);
    std::memcpy(&ub, &b, 4);
    return ua == ub;
}

static uint32_t xorshift32(uint32_t& s) {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
}

static float randf(uint32_t& s, float lo, float hi) {
    return lo + (hi - lo) * (static_cast<float>(xorshift32(s) & 0xFFFFFFu) / static_cast<float>(0x1000000u));
}

int main() {
    // Test several sizes including non-multiples of 8 (tail handling) and 0.
    const size_t sizes[] = {0, 1, 7, 8, 9, 15, 16, 17, 63, 64, 1280};
    uint32_t rng = 0xDEADBEEFu;
    size_t total_checks = 0;
    size_t bary_bit_diffs = 0;
    size_t persp_bit_diffs = 0;
    float max_bary_upstream_diff = 0.0f;
    float max_persp_upstream_diff = 0.0f;

    for (size_t n : sizes) {
        float ax = randf(rng, 10.0f, 300.0f), ay = randf(rng, 10.0f, 300.0f);
        float bx = randf(rng, 400.0f, 900.0f), by = randf(rng, 10.0f, 300.0f);
        float cx = randf(rng, 200.0f, 600.0f), cy = randf(rng, 400.0f, 700.0f);
        float e0x = bx - ax, e0y = by - ay;
        float e1x = cx - ax, e1y = cy - ay;
        float det = e0x * e1y - e1x * e0y;
        float inv_det = 1.0f / det;
        float py = 250.5f;

        std::vector<float> px(n);
        for (size_t i = 0; i < n; ++i) px[i] = float(i) + 0.5f;

        std::vector<float> bu(n), bv(n), bw(n), ou(n), ov(n), ow(n);
        int32_t rc0 = sr_barycentric2d_row_base(
            ax, ay, e0x, e0y, e1x, e1y, inv_det,
            px.data(), n, py,
            bu.data(), n, bv.data(), n, bw.data(), n);
        int32_t rc1 = sr_barycentric2d_row_opt(
            ax, ay, e0x, e0y, e1x, e1y, inv_det,
            px.data(), n, py,
            ou.data(), n, ov.data(), n, ow.data(), n);
        if (rc0 != 0 || rc1 != 0) {
            std::cerr << "bary FFI returned error rc0=" << rc0 << " rc1=" << rc1 << "\n";
            return 1;
        }
        for (size_t i = 0; i < n; ++i) {
            if (!bit_eq(bu[i], ou[i]) || !bit_eq(bv[i], ov[i]) || !bit_eq(bw[i], ow[i])) {
                ++bary_bit_diffs;
            }
            Vec3 ref = barycentric(Vec2(ax, ay), Vec2(bx, by), Vec2(cx, cy), Vec2(px[i], py));
            max_bary_upstream_diff = std::max(max_bary_upstream_diff, std::fabs(ou[i] - ref.x));
            max_bary_upstream_diff = std::max(max_bary_upstream_diff, std::fabs(ov[i] - ref.y));
            max_bary_upstream_diff = std::max(max_bary_upstream_diff, std::fabs(ow[i] - ref.z));
            ++total_checks;
        }

        // Perspective correction parity
        float w0 = 0.25f, w1 = 0.5f, w2 = 0.8f;
        std::vector<float> pbx(n), pby(n), pbz(n);
        for (size_t i = 0; i < n; ++i) {
            float v = randf(rng, 0.01f, 0.45f);
            float w = randf(rng, 0.01f, 0.45f);
            pbx[i] = 1.0f - v - w;
            pby[i] = v;
            pbz[i] = w;
        }
        std::vector<float> bpx(n), bpy(n), bpz(n), opx(n), opy(n), opz(n);
        rc0 = sr_persp_correct_batch_base(
            pbx.data(), n, pby.data(), n, pbz.data(), n, w0, w1, w2,
            bpx.data(), n, bpy.data(), n, bpz.data(), n);
        rc1 = sr_persp_correct_batch_opt(
            pbx.data(), n, pby.data(), n, pbz.data(), n, w0, w1, w2,
            opx.data(), n, opy.data(), n, opz.data(), n);
        if (rc0 != 0 || rc1 != 0) {
            std::cerr << "persp FFI returned error rc0=" << rc0 << " rc1=" << rc1 << "\n";
            return 1;
        }
        for (size_t i = 0; i < n; ++i) {
            if (!bit_eq(bpx[i], opx[i]) || !bit_eq(bpy[i], opy[i]) || !bit_eq(bpz[i], opz[i])) {
                ++persp_bit_diffs;
            }
            float w = pbx[i] * w0 + pby[i] * w1 + pbz[i] * w2;
            float rx = 1.0f / w * pbx[i] * w0;
            float ry = 1.0f / w * pby[i] * w1;
            float rz = 1.0f / w * pbz[i] * w2;
            max_persp_upstream_diff = std::max(max_persp_upstream_diff, std::fabs(opx[i] - rx));
            max_persp_upstream_diff = std::max(max_persp_upstream_diff, std::fabs(opy[i] - ry));
            max_persp_upstream_diff = std::max(max_persp_upstream_diff, std::fabs(opz[i] - rz));
        }
    }

    std::cout << "FFI_PARITY checks=" << total_checks
              << " bary_base_vs_opt_bit_diffs=" << bary_bit_diffs
              << " persp_base_vs_opt_bit_diffs=" << persp_bit_diffs
              << " max_bary_vs_upstream=" << std::scientific << max_bary_upstream_diff
              << " max_persp_vs_upstream=" << max_persp_upstream_diff
              << "\n";

    // Mismatched length guard check
    float dummy[2] = {0.0f, 0.0f};
    if (sr_barycentric2d_row_opt(0, 0, 1, 0, 0, 1, 1, dummy, 2, 0, dummy, 1, dummy, 2, dummy, 2) != -1) {
        std::cerr << "Expected -1 on mismatched length!\n";
        return 1;
    }
    if (sr_persp_correct_batch_opt(dummy, 2, dummy, 1, dummy, 2, 1, 1, 1, dummy, 2, dummy, 2, dummy, 2) != -1) {
        std::cerr << "Expected -1 on mismatched length!\n";
        return 1;
    }
    return (bary_bit_diffs == 0 && persp_bit_diffs == 0) ? 0 : 1;
}
