# Target Sheet: `nikolausrauch/software-rasterizer`

- **Upstream repo:** `https://github.com/nikolausrauch/software-rasterizer`
- **Default / PR base branch:** `master` (commit `1637c50`)
- **Direct fork checkout:** `/home/offlineartisan/code/rattle-scratchpad/software-rasterizer`
- **Crate slug:** `software_rasterizer`

## Policy, License & Integration Rules
- **Root license:** `MIT` ([LICENSE](../LICENSE), copyright 2022 iamthegreengoblin)
- **Target file license:** `rasterizer/renderer.h`, `rasterizer/math/utility.h`, `rasterizer/texture.h`, `rasterizer/framebuffer.h` — no separate license header; covered by root MIT license.
- **Copyleft check:** Clean (MIT permissive).
- **AI policy:** None (`CONTRIBUTING*`, `AGENTS.md`, `CLAUDE.md`, `.github/` absent).
- **CLA / DCO:** None detected.
- **Open PRs:** 0 open PRs (scouted).
- **Formatter:** None configured; match existing Allman-brace C++20 style in `rasterizer/renderer.h`.
- **CI:** No `.github/workflows/` present (local-first).

## Build Environment & Shipped Flags
- **Host CPU:** AMD Ryzen 9 7900X3D 12-Core Processor (x86-64 Linux, AVX2 + FMA + AVX-512)
- **Compiler:** GCC 16.2.1 (`g++`)
- **Build system:** CMake 4.5.1 + Ninja 1.13.2
- **Configure command:** `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5`
- **Shipped Release flags (`CMakeLists.txt:30`):** `-W -Wall -Wno-unused-variable -Wno-unused-parameter -O3 -march=native -ffast-math`
- **FP contraction:** Enabled by default on GCC with `-march=native -ffast-math` for native builds; Rattle proof verification operates under strict IEEE-754 (no fast-math / no contraction unless explicit `mul_add`).
- **C++ standard:** C++20 (`cxx_std_20`, `CXX_EXTENSIONS OFF`)
- **Unit tests:** None upstream; standalone headless parity + benchmark harness added in `rattle_opt/harness/`.

## Target & Shipped Callers
- **Target file:** `rasterizer/renderer.h:164-223` (`Renderer::draw_triangle`)
- **Callers:** `Renderer::draw()` -> `Renderer::draw_triangles()` (both indexed and non-indexed overloads) -> `Renderer::draw_triangle()`. Used by `apps/00_triangle` through `apps/12_cel_shading`.
- **Storage layout:** `TextureStorage<T>::operator()(i, j) = m_values[j * m_width + i]` (`rasterizer/texture.h:46`), i.e., **row-major** (`x` contiguous). Upstream loops column-major (`for x` outer, `for y` inner).

## Bottlenecks in `Renderer::draw_triangle`
1. Column-major loop order `(x outer, y inner)` causes strided access to `fb.depth()(x, y)` and `fb.color()(x, y)` / `fb.targets(x, y)`.
2. Calls `barycentric(v0, v1, v2, fragCoord)` per pixel, recomputing triangle edge vectors `v_0`, `v_1`, determinant `D`, and **two float divisions** (`/ D`) for every pixel in the bounding box (including rejected pixels).
3. Computes `1.0f / w` **three times** per passing fragment (`renderer.h:200-202`), and re-multiplies `bc.* * v_*.position.w` instead of reusing the products already computed for `w`.
4. Computes `cross(v1 - v0, v2 - v0)` when `options.culling` is enabled, even though its `.z` component is the exact same determinant `D` needed for barycentric evaluation.
5. Does not early-return on degenerate triangles (`D == 0.0f`).
6. Does not hoist row base pointers for depth/color targets across the inner `x` loop.

## Numerical Contract
- **Contract regime:** `Regime C` (algebraic equivalence over Q/R for hoisted/incremental barycentric coordinates, edge determinant, and perspective-correct weights; bounded rounding delta against upstream `-ffast-math` binary).
- **Rattle proof scope (`rattle_opt/`):** Separate x86-64 Linux Rattle kernels (`#![targets("x86_64-linux")]`, `#![total]`, `proved = True`, 0 axioms, 0 `unsafe`), reusing `@rattle_dsp_proofs//dsp_core`. Proofs cover the Rattle kernels only, NOT the C++ backport.
- **Verification matrix:**
  - Unmodified upstream Release oracle + SHA-256 digests (`sad_toaster` textured, `camera` mesh, `large_triangles` culling on/off, `edge_cases` degenerate/clipped/custom MRT framebuffer without depth).
  - Direct C++ FFI parity against `libsoftware_rasterizer_rattle.so` (`base` and `opt`) at `-ffp-contract=off`.
  - Native C++ backport parity against unmodified upstream (pixel-by-pixel diff + max channel error).
  - ASan + UBSan build on the parity/edge-case test suite.
  - `-fstack-usage` audit comparing baseline vs backport stack frame for `draw_triangle`.
  - Planted-bug checks on both Rattle proofs and native C++ tests.
  - Pinned CPU-0 (`taskset -c 0`) interleaved multi-arm benchmark (>=20 rounds after warmup).
