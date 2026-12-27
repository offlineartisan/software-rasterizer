#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include <math/matrix4.h>
#include <renderer.h>
#include <sampler.h>
#include <tiny_obj_loader/tiny_obj_loader.h>

// Simple SHA-256 implementation (standalone, zero external deps).
namespace sha256 {
static constexpr uint32_t K[64] = {
    0x428a2f98u,0x71374491u,0xb5c0fbcfu,0xe9b5dba5u,0x3956c25bu,0x59f111f1u,0x923f82a4u,0xab1c5ed5u,
    0xd807aa98u,0x12835b01u,0x243185beu,0x550c7dc3u,0x72be5d74u,0x80deb1feu,0x9bdc06a7u,0xc19bf174u,
    0xe49b69c1u,0xefbe4786u,0x0fc19dc6u,0x240ca1ccu,0x2de92c6fu,0x4a7484aau,0x5cb0a9dcu,0x76f988dau,
    0x983e5152u,0xa831c66du,0xb00327c8u,0xbf597fc7u,0xc6e00bf3u,0xd5a79147u,0x06ca6351u,0x14292967u,
    0x27b70a85u,0x2e1b2138u,0x4d2c6dfcu,0x53380d13u,0x650a7354u,0x766a0abbu,0x81c2c92eu,0x92722c85u,
    0xa2bfe8a1u,0xa81a664bu,0xc24b8b70u,0xc76c51a3u,0xd192e819u,0xd6990624u,0xf40e3585u,0x106aa070u,
    0x19a4c116u,0x1e376c08u,0x2748774cu,0x34b0bcb5u,0x391c0cb3u,0x4ed8aa4au,0x5b9cca4fu,0x682e6ff3u,
    0x748f82eeu,0x78a5636fu,0x84c87814u,0x8cc70208u,0x90befffau,0xa4506cebu,0xbef9a3f7u,0xc67178f2u
};
static inline uint32_t rotr(uint32_t x, uint32_t n) { return (x >> n) | (x << (32 - n)); }

struct Hasher {
    uint32_t h[8] = {
        0x6a09e667u,0xbb67ae85u,0x3c6ef372u,0xa54ff53au,
        0x510e527fu,0x9b05688cu,0x1f83d9abu,0x5be0cd19u
    };
    uint8_t buf[64];
    size_t len = 0;
    uint64_t total = 0;

    void block(const uint8_t* p) {
        uint32_t w[64];
        for (int i = 0; i < 16; ++i)
            w[i] = (uint32_t(p[4*i]) << 24) | (uint32_t(p[4*i+1]) << 16) | (uint32_t(p[4*i+2]) << 8) | p[4*i+3];
        for (int i = 16; i < 64; ++i) {
            uint32_t s0 = rotr(w[i-15], 7) ^ rotr(w[i-15], 18) ^ (w[i-15] >> 3);
            uint32_t s1 = rotr(w[i-2], 17) ^ rotr(w[i-2], 19) ^ (w[i-2] >> 10);
            w[i] = w[i-16] + s0 + w[i-7] + s1;
        }
        uint32_t a=h[0],b=h[1],c=h[2],d=h[3],e=h[4],f=h[5],g=h[6],hh=h[7];
        for (int i = 0; i < 64; ++i) {
            uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            uint32_t ch = (e & f) ^ ((~e) & g);
            uint32_t t1 = hh + S1 + ch + K[i] + w[i];
            uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            uint32_t t2 = S0 + maj;
            hh=g; g=f; f=e; e=d+t1; d=c; c=b; b=a; a=t1+t2;
        }
        h[0]+=a; h[1]+=b; h[2]+=c; h[3]+=d; h[4]+=e; h[5]+=f; h[6]+=g; h[7]+=hh;
    }

    void update(const void* data, size_t n) {
        const auto* p = static_cast<const uint8_t*>(data);
        total += n;
        while (n > 0) {
            size_t take = std::min(n, 64 - len);
            std::memcpy(buf + len, p, take);
            len += take; p += take; n -= take;
            if (len == 64) { block(buf); len = 0; }
        }
    }

    std::string hex() {
        uint64_t bits = total * 8;
        uint8_t pad = 0x80;
        update(&pad, 1);
        uint8_t z = 0;
        while (len != 56) update(&z, 1);
        uint8_t be[8];
        for (int i = 0; i < 8; ++i) be[7 - i] = uint8_t((bits >> (i * 8)) & 0xFF);
        update(be, 8);
        char out[65];
        for (int i = 0; i < 8; ++i) std::snprintf(out + 8*i, 9, "%08x", h[i]);
        out[64] = '\0';
        return std::string(out);
    }
};

static std::string hash_bytes(const void* data, size_t n) {
    Hasher hr;
    hr.update(data, n);
    return hr.hex();
}
} // namespace sha256

struct VertexColor {
    Vec3 position;
    Vec3 color;
};

struct VaryingColor {
    Vec4 position;
    Vec3 color;
    VARYING(position, color);
};

struct UniformsMVP {
    Mat4 mvp;
};

struct VertexUV {
    Vec3 position;
    Vec2 uv;
};

struct VaryingUV {
    Vec4 position;
    Vec2 uv;
    VARYING(position, uv);
};

struct UniformsTex {
    Mat4 mvp;
    Sampler<RGBA8> diffuse;
};

static bool load_obj_pos_uv(const std::string& path, BufferIndexed<VertexUV, unsigned int>& out_buf) {
    tinyobj::attrib_t attrib;
    std::vector<tinyobj::shape_t> shapes;
    std::vector<tinyobj::material_t> mats;
    std::string warn, err;
    if (!tinyobj::LoadObj(&attrib, &shapes, &mats, &warn, &err, path.c_str(), nullptr, true)) {
        std::cerr << "LoadObj failed: " << err << "\n";
        return false;
    }
    out_buf.primitive = ePrimitive::TRIANGLES;
    out_buf.vertices.clear();
    out_buf.indices.clear();
    for (const auto& sh : shapes) {
        for (const auto& idx : sh.mesh.indices) {
            VertexUV v{};
            v.position = Vec3(
                attrib.vertices[3 * size_t(idx.vertex_index) + 0],
                attrib.vertices[3 * size_t(idx.vertex_index) + 1],
                attrib.vertices[3 * size_t(idx.vertex_index) + 2]
            );
            if (idx.texcoord_index >= 0) {
                v.uv = Vec2(
                    attrib.texcoords[2 * size_t(idx.texcoord_index) + 0],
                    attrib.texcoords[2 * size_t(idx.texcoord_index) + 1]
                );
            }
            out_buf.indices.push_back(static_cast<unsigned int>(out_buf.vertices.size()));
            out_buf.vertices.push_back(v);
        }
    }
    return true;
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

static Buffer<VertexColor> make_large_tris(int count, uint32_t seed) {
    Buffer<VertexColor> buf;
    buf.primitive = ePrimitive::TRIANGLES;
    buf.vertices.reserve(static_cast<size_t>(count) * 3);
    for (int i = 0; i < count; ++i) {
        float cx = randf(seed, -0.7f, 0.7f);
        float cy = randf(seed, -0.7f, 0.7f);
        float z = randf(seed, -0.6f, 0.6f);
        float r = randf(seed, 0.25f, 0.65f);
        float a0 = randf(seed, 0.0f, 6.2831853f);
        float a1 = a0 + 2.0943951f;
        float a2 = a0 + 4.1887902f;
        Vec3 col(randf(seed, 0.1f, 1.0f), randf(seed, 0.1f, 1.0f), randf(seed, 0.1f, 1.0f));
        // Alternate winding so culling skips ~half when enabled
        if ((i & 1) == 0) {
            buf.vertices.push_back({{cx + r * std::cos(a0), cy + r * std::sin(a0), z}, col});
            buf.vertices.push_back({{cx + r * std::cos(a1), cy + r * std::sin(a1), z + 0.05f}, col * 0.8f});
            buf.vertices.push_back({{cx + r * std::cos(a2), cy + r * std::sin(a2), z - 0.05f}, col * 0.6f});
        } else {
            buf.vertices.push_back({{cx + r * std::cos(a0), cy + r * std::sin(a0), z}, col});
            buf.vertices.push_back({{cx + r * std::cos(a2), cy + r * std::sin(a2), z - 0.05f}, col * 0.6f});
            buf.vertices.push_back({{cx + r * std::cos(a1), cy + r * std::sin(a1), z + 0.05f}, col * 0.8f});
        }
    }
    return buf;
}

static Buffer<VertexColor> make_edge_tris() {
    Buffer<VertexColor> buf;
    buf.primitive = ePrimitive::TRIANGLES;
    // 1. Standard CCW triangle
    buf.vertices.push_back({{-0.6f, -0.6f, 0.2f}, {1.0f, 0.0f, 0.0f}});
    buf.vertices.push_back({{ 0.6f, -0.6f, 0.2f}, {0.0f, 1.0f, 0.0f}});
    buf.vertices.push_back({{ 0.0f,  0.6f, 0.2f}, {0.0f, 0.0f, 1.0f}});
    // 2. CW (back-facing) triangle
    buf.vertices.push_back({{-0.4f, -0.4f, 0.0f}, {1.0f, 1.0f, 0.0f}});
    buf.vertices.push_back({{ 0.0f,  0.8f, 0.0f}, {0.0f, 1.0f, 1.0f}});
    buf.vertices.push_back({{ 0.4f, -0.4f, 0.0f}, {1.0f, 0.0f, 1.0f}});
    // 3. Degenerate collinear triangle (D == 0)
    buf.vertices.push_back({{-0.5f, -0.5f, 0.1f}, {1.0f, 1.0f, 1.0f}});
    buf.vertices.push_back({{ 0.0f,  0.0f, 0.1f}, {1.0f, 1.0f, 1.0f}});
    buf.vertices.push_back({{ 0.5f,  0.5f, 0.1f}, {1.0f, 1.0f, 1.0f}});
    // 4. Degenerate zero-area triangle (coincident vertices)
    buf.vertices.push_back({{0.2f, 0.2f, 0.1f}, {1.0f, 0.5f, 0.0f}});
    buf.vertices.push_back({{0.2f, 0.2f, 0.1f}, {1.0f, 0.5f, 0.0f}});
    buf.vertices.push_back({{0.2f, 0.2f, 0.1f}, {1.0f, 0.5f, 0.0f}});
    // 5. Partially off-screen triangle
    buf.vertices.push_back({{-1.4f, -0.2f, 0.3f}, {0.2f, 0.9f, 0.4f}});
    buf.vertices.push_back({{ 0.2f, -0.2f, 0.3f}, {0.9f, 0.2f, 0.4f}});
    buf.vertices.push_back({{-0.2f,  1.4f, 0.3f}, {0.2f, 0.4f, 0.9f}});
    // 6. Completely off-screen triangle
    buf.vertices.push_back({{2.0f, 2.0f, 0.1f}, {1.0f, 0.0f, 0.0f}});
    buf.vertices.push_back({{3.0f, 2.0f, 0.1f}, {0.0f, 1.0f, 0.0f}});
    buf.vertices.push_back({{2.5f, 3.0f, 0.1f}, {0.0f, 0.0f, 1.0f}});
    // 7. Depth clipped triangle (spans z < -1 and z > 1)
    buf.vertices.push_back({{-0.8f,  0.8f, -1.5f}, {0.9f, 0.9f, 0.1f}});
    buf.vertices.push_back({{ 0.8f, -0.8f,  1.5f}, {0.1f, 0.9f, 0.9f}});
    buf.vertices.push_back({{ 0.8f,  0.8f,  0.0f}, {0.9f, 0.1f, 0.9f}});
    // 8. Thin sliver triangle
    buf.vertices.push_back({{-0.9f, -0.8f, 0.1f}, {0.8f, 0.2f, 0.2f}});
    buf.vertices.push_back({{ 0.9f, -0.8f, 0.1f}, {0.2f, 0.8f, 0.2f}});
    buf.vertices.push_back({{ 0.0f, -0.78f, 0.1f}, {0.2f, 0.2f, 0.8f}});
    return buf;
}

static bool dump_raw(const std::string& path, const void* data, size_t n) {
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    f.write(static_cast<const char*>(data), static_cast<std::streamsize>(n));
    return bool(f);
}

static std::vector<uint8_t> read_raw(const std::string& path) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) return {};
    auto sz = f.tellg();
    std::vector<uint8_t> v(static_cast<size_t>(sz));
    f.seekg(0);
    f.read(reinterpret_cast<char*>(v.data()), sz);
    return v;
}

static void compare_rgba8(const std::string& name, const std::vector<uint8_t>& ref, const RGBA8* got, size_t pixels) {
    if (ref.size() != pixels * 4) {
        std::cout << "PARITY " << name << ": MISSING_REF\n";
        return;
    }
    const uint8_t* gp = reinterpret_cast<const uint8_t*>(got);
    size_t diff_bytes = 0, diff_pixels = 0;
    int max_abs = 0;
    for (size_t i = 0; i < pixels; ++i) {
        bool pdiff = false;
        for (int c = 0; c < 4; ++c) {
            int d = std::abs(int(ref[4*i + c]) - int(gp[4*i + c]));
            if (d > 0) {
                ++diff_bytes;
                pdiff = true;
                max_abs = std::max(max_abs, d);
            }
        }
        if (pdiff) ++diff_pixels;
    }
    std::cout << "PARITY " << name << ": diff_pixels=" << diff_pixels
              << "/" << pixels << " diff_bytes=" << diff_bytes
              << " max_channel_diff=" << max_abs << "\n";
}

static void compare_f32(const std::string& name, const std::vector<uint8_t>& ref, const float* got, size_t count) {
    if (ref.size() != count * sizeof(float)) {
        std::cout << "PARITY " << name << ": MISSING_REF\n";
        return;
    }
    const float* rp = reinterpret_cast<const float*>(ref.data());
    size_t diff_count = 0;
    float max_abs = 0.0f;
    for (size_t i = 0; i < count; ++i) {
        uint32_t a, b;
        std::memcpy(&a, &rp[i], 4);
        std::memcpy(&b, &got[i], 4);
        if (a != b) {
            ++diff_count;
            max_abs = std::max(max_abs, std::fabs(rp[i] - got[i]));
        }
    }
    std::cout << "PARITY " << name << ": diff_elems=" << diff_count
              << "/" << count << " max_abs_diff=" << std::scientific << max_abs
              << std::defaultfloat << "\n";
}

int main(int argc, char** argv) {
    std::string mode = (argc > 1) ? argv[1] : "bench";
    std::string dump_dir = (argc > 2) ? argv[2] : "";
    int rounds = (argc > 3) ? std::atoi(argv[3]) : 25;
    int warmup = 5;

    const unsigned int W = 1280, H = 720;
    const size_t pixels = size_t(W) * size_t(H);

    // Program for vertex-colored triangles (rasterizer-bound)
    Program<VertexColor, VaryingColor, UniformsMVP> prog_col;
    prog_col.onVertex([](const UniformsMVP& u, const VertexColor& in, VaryingColor& out) {
        out.position = u.mvp * Vec4(in.position, 1.0f);
        out.color = in.color;
    });
    prog_col.onFragment([](const UniformsMVP&, const VaryingColor& in, Vec4& out) {
        out = Vec4(in.color, 1.0f);
    });
    prog_col.uniforms().mvp = Mat4::identity();

    // Custom MRT framebuffer WITHOUT depth (tests has_depth == false & custom targets branch)
    using ColorOnlyFB = Framebuffer<RGBAF>;
    Program<VertexColor, VaryingColor, UniformsMVP, ColorOnlyFB> prog_mrt;
    prog_mrt.onVertex([](const UniformsMVP& u, const VertexColor& in, VaryingColor& out) {
        out.position = u.mvp * Vec4(in.position, 1.0f);
        out.color = in.color;
    });
    prog_mrt.onFragment([](const UniformsMVP&, const VaryingColor& in, std::tuple<RGBAF&> out) {
        std::get<0>(out) = RGBAF(in.color, 1.0f);
    });
    prog_mrt.uniforms().mvp = Mat4::identity();

    // Textured program (matches apps/06_model/demo_model.cpp shader)
    Program<VertexUV, VaryingUV, UniformsTex> prog_tex;
    prog_tex.onVertex([](const UniformsTex& u, const VertexUV& in, VaryingUV& out) {
        out.position = u.mvp * Vec4(in.position, 1.0f);
        out.uv = in.uv;
    });
    prog_tex.onFragment([](const UniformsTex& u, const VaryingUV& in, Vec4& out) {
        out = texture(u.diffuse, in.uv) / 255.0f;
    });
    Texture<RGBA8> checker(256, 256);
    for (int y = 0; y < 256; ++y) {
        for (int x = 0; x < 256; ++x) {
            bool c = ((x >> 4) ^ (y >> 4)) & 1;
            checker(x, y) = c ? RGBA8(230, 190, 120, 255) : RGBA8(40, 80, 140, 255);
        }
    }
    prog_tex.uniforms().diffuse = checker;
    prog_tex.uniforms().diffuse.filter = eFilter::LINEAR;

    auto large_tris = make_large_tris(200, 0x12345678u);
    auto med_tris = make_large_tris(2000, 0xCAFEBABEu);
    auto edge_tris = make_edge_tris();

    BufferIndexed<VertexUV, unsigned int> toaster;
    bool have_toaster = load_obj_pos_uv("apps/06_model/assets/sad_toaster/sad_toaster.obj", toaster);
    Mat4 toaster_mvp = Mat4::perspective(radians(45.0f), float(W) / float(H), 1.0f, 7.0f)
                     * Mat4::translation(-Vec3{0.0f, 0.0f, 3.5f})
                     * Mat4::translation(Vec3{0.0f, -0.75f, 0.0f})
                     * Mat4::rotationY(-radians(25.0f));

    auto run_scene = [&](const std::string& name, auto&& fn, Renderer& r, bool is_color_only, ColorOnlyFB* cfb) {
        if (mode == "dump" || mode == "compare") {
            fn();
            const std::string col_path = dump_dir + "/" + name + ".rgba8";
            const std::string dep_path = dump_dir + "/" + name + ".depth";
            if (is_color_only && cfb) {
                const auto* ptr = cfb->target<0>().ptr();
                size_t bytes = pixels * sizeof(RGBAF);
                std::cout << "SHA256 " << name << "_rgbaf=" << sha256::hash_bytes(ptr, bytes) << "\n";
                if (mode == "dump") {
                    dump_raw(col_path, ptr, bytes);
                } else {
                    auto ref = read_raw(col_path);
                    compare_f32(name + "_rgbaf", ref, reinterpret_cast<const float*>(ptr), pixels * 4);
                }
            } else {
                const auto* cptr = r.framebuffer().color().ptr();
                const auto* dptr = r.framebuffer().depth().ptr();
                std::cout << "SHA256 " << name << "_color=" << sha256::hash_bytes(cptr, pixels * 4)
                          << " depth=" << sha256::hash_bytes(dptr, pixels * sizeof(float)) << "\n";
                if (mode == "dump") {
                    dump_raw(col_path, cptr, pixels * 4);
                    dump_raw(dep_path, dptr, pixels * sizeof(float));
                } else {
                    compare_rgba8(name + "_color", read_raw(col_path), cptr, pixels);
                    compare_f32(name + "_depth", read_raw(dep_path), dptr, pixels);
                }
            }
            return;
        }
        for (int i = 0; i < warmup; ++i) fn();
        std::vector<double> ms;
        ms.reserve(rounds);
        for (int i = 0; i < rounds; ++i) {
            auto t0 = std::chrono::steady_clock::now();
            fn();
            auto t1 = std::chrono::steady_clock::now();
            ms.push_back(std::chrono::duration<double, std::milli>(t1 - t0).count());
        }
        std::sort(ms.begin(), ms.end());
        double med = ms[ms.size() / 2];
        double minv = ms.front();
        double sum = 0.0;
        for (double x : ms) sum += x;
        double mean = sum / ms.size();
        // Checksum sink prevents dead code elimination
        volatile uint8_t sink = is_color_only && cfb
            ? static_cast<uint8_t>(cfb->target<0>()(W / 2, H / 2).x * 255.0f)
            : r.framebuffer().color()(W / 2, H / 2).x;
        (void)sink;
        std::cout << std::fixed << std::setprecision(4)
                  << "BENCH " << name << " median_ms=" << med
                  << " min_ms=" << minv << " mean_ms=" << mean
                  << " rounds=" << rounds << "\n";
    };

    Renderer r(W, H);
    ColorOnlyFB cfb(W, H);

    // 1. Large triangles (culling ON)
    run_scene("large_cull_on", [&]() {
        r.options().culling = true;
        r.framebuffer().clear(RGBA8(0, 0, 0, 255));
        r.draw(prog_col, large_tris);
    }, r, false, nullptr);

    // 2. Large triangles (culling OFF)
    run_scene("large_cull_off", [&]() {
        r.options().culling = false;
        r.framebuffer().clear(RGBA8(0, 0, 0, 255));
        r.draw(prog_col, large_tris);
    }, r, false, nullptr);

    // 3. 2000 overlapping medium triangles (culling ON)
    run_scene("med2000_cull_on", [&]() {
        r.options().culling = true;
        r.framebuffer().clear(RGBA8(0, 0, 0, 255));
        r.draw(prog_col, med_tris);
    }, r, false, nullptr);

    // 4. Real model sad_toaster textured (culling ON, demo_model.cpp shader)
    if (have_toaster) {
        prog_tex.uniforms().mvp = toaster_mvp;
        run_scene("sad_toaster_tex", [&]() {
            r.options().culling = true;
            r.framebuffer().clear(RGBA8(0, 0, 0, 255));
            r.draw(prog_tex, toaster);
        }, r, false, nullptr);
    }

    // 5. Edge cases (degenerate, CW, clipped, off-screen, sliver) with culling OFF
    run_scene("edge_cases_cull_off", [&]() {
        r.options().culling = false;
        r.framebuffer().clear(RGBA8(0, 0, 0, 255));
        r.draw(prog_col, edge_tris);
    }, r, false, nullptr);

    // 6. Custom color-only MRT framebuffer (no depth target)
    run_scene("color_only_mrt", [&]() {
        Renderer::Options opts{{0, 0, float(W), float(H)}, false, false};
        cfb.target<0>().fill(RGBAF(0, 0, 0, 0));
        r.draw(prog_mrt, edge_tris, cfb, opts);
    }, r, true, &cfb);

    // 7. Perspective triangle with varying w (depth/perspective correction stress test)
    Buffer<VertexColor> persp;
    persp.primitive = ePrimitive::TRIANGLES;
    persp.vertices = {
        {{-1.2f, -1.0f, 0.2f}, {1.0f, 0.0f, 0.0f}},
        {{ 1.2f, -0.8f, 1.8f}, {0.0f, 1.0f, 0.0f}},
        {{ 0.0f,  1.2f, 0.6f}, {0.0f, 0.0f, 1.0f}},
    };
    UniformsMVP u_persp;
    u_persp.mvp = Mat4::perspective(radians(60.0f), float(W) / float(H), 0.5f, 10.0f)
                * Mat4::translation(Vec3{0.0f, 0.0f, -2.5f});
    prog_col.uniforms().mvp = u_persp.mvp;
    run_scene("persp_interp", [&]() {
        r.options().culling = true;
        r.framebuffer().clear(RGBA8(0, 0, 0, 255));
        r.draw(prog_col, persp);
    }, r, false, nullptr);
    prog_col.uniforms().mvp = Mat4::identity();

    return 0;
}
