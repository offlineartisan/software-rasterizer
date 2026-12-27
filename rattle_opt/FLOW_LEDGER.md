# Flow Ledger: `nikolausrauch/software-rasterizer`

## Step 1: Clone, Audit & Baseline
- Repo cloned from `https://github.com/nikolausrauch/software-rasterizer.git` at `master` commit `1637c50`.
- License verified: MIT (`LICENSE`). No AI ban, no CLA/DCO, no `.github/workflows/`.
- Host: AMD Ryzen 9 7900X3D (x86-64 Linux), GCC 16.2.1, CMake 4.5.1, Ninja 1.13.2.
- Shipped Release flags: `-W -Wall -Wno-unused-variable -Wno-unused-parameter -O3 -march=native -ffast-math`
- Build command: `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 && cmake --build build -j2 --target rasterizer_static`

### Frozen Upstream Golden Oracle Digests (1280x720, unmodified `1637c50`)
- `large_cull_on`: color `19a1beec58dbda35d8fbae3f00d886189b0c66c167186939fc2d7d746b80cbad`, depth `8e8e6433fbbc5e179c1944964c8356bb149fc252bab83f551b3ed9cd2ce3f66d`
- `large_cull_off`: color `df0e4850e85ca1916f12ee6b220c1ef35d543d432c5bcea8fbb317f01fecdc63`, depth `64030c590544a189a56559e7d49b20439a2bd425350b69519c8a988fb39296ec`
- `med2000_cull_on`: color `63b95b8ee5891b8e7f447af9f6bccad019e6f521b58f675de8bc82d512995bec`, depth `d3541fa9175fdf847f48ab116f9a90ce255da5aa6f0971ca0bbeff6a249ca938`
- `sad_toaster_tex`: color `20a4fe255b5713a6b26c02534065b5bca947594e0adf0628bdd6c37b88d98517`, depth `28501998a10a6bf9e780f4456b7d91e1bf9f233e6e32b6ca88c351028b2c5ab6`
- `edge_cases_cull_off`: color `81ac0b22c8de2177182b2585107b0273aab3de4b89286dbaaddbbcfd48e37ea1`, depth `f481199ab0ba11c23226c9800eac34b1819a10e301195f150037947182e8073e`
- `color_only_mrt`: rgbaf `f156db550f1f1c665fe7ac50d4a6e38f47b7a98d43de47a74d4b0ff65898d9be`
- `persp_interp`: color `650c56ae0fe7da785c5dd3cab476bbb2a7c143408e575fe0a892478e9af22e76`, depth `e1078bbb85763683311880c6469ea6eb33fc57fc1710889306806a9a36acdde1`

## Step 2: Portable Rattle Proofs (`rattle_opt/`)
- Crates: `//base:software_rasterizer_base`, `//opt:software_rasterizer_opt`, `//:software_rasterizer_bridge`, `//:libsoftware_rasterizer_rattle.so`.
- All proved crates: `#![targets("x86_64-linux")]`, `#![total]`, `proved = True`, **0 axioms**, **0 `unsafe` blocks** (bridge exports use Rust-2024 `#[unsafe(no_mangle)]` attribute only).
- `@rattle_dsp_proofs//dsp_core` reused directly: `add32`, `sub32`, `mul32`, `div32`, `load_f32x8`, `store_f32x8`, `cross_q_z`, `tri_barycentric_unity_q`, `idx2d_lt`, `idx2d_eq`, `Canon`, `SimdLanes`.
- `dup_scan.py --min 2 --extra rattle_opt`: **0 duplicates**.
- `bazel test --jobs=2 --nocache_test_results //base/... //opt/...`: **2/2 PASSED**.
- `objdump -d bazel-bin/libsoftware_rasterizer_rattle.so`: **251 `%ymm` instructions**, **0 `ud2` in kernels** (only 2 in `_overflow` / `_panic` stubs).
- Direct C++ FFI parity (`-fno-fast-math -ffp-contract=off`): `checks=1480`, `bary_base_vs_opt_bit_diffs=0`, `persp_base_vs_opt_bit_diffs=0`, `max_bary_vs_upstream=4.768372e-07`, `max_persp_vs_upstream=5.960464e-08`.
- Planted-bug checks:
  - Sign flip (`-` to `+`) in `barycentric2d_hoisted_f32x8`: rejected by Rattle proof checker.
  - Operand swap (`ve1y` to `ve0y`) in `barycentric2d_hoisted_f32x8`: rejected by Rattle proof checker.

## Step 3: Native Backport & Verification (`perf/row-major-draw-triangle`, commit `e397068`)
- Target: `rasterizer/renderer.h` (`Renderer::draw_triangle`), +65 / -19 lines (46 net lines).
- Changes: reuse `D` for culling, early-return on `D == 0.0f` and empty bbox, swap to row-major `(y outer, x inner)`, hoist `y` edge terms and row base pointers (with Debug `assert`s), unnormalized edge reject without incremental drift, early depth test before perspective weights, single `inv_w = 1.0f / (pw0 + pw1 + pw2)` reusing `pw0/pw1/pw2`.
- Built targets: `rasterizer_static`, `00_triangle`, `06_model` clean.
- Release parity vs unmodified upstream oracle (921,600 pixels):
  - `edge_cases_cull_off`: 0 diff pixels (`max_channel_diff=0`), max depth diff `5.96e-08`
  - `persp_interp`: 5 diff pixels (`max_channel_diff=1`), max depth diff `1.19e-07`
  - `large_cull_off`: 5 diff pixels (`max_channel_diff=1`), max depth diff `1.19e-07`
  - `med2000_cull_on`: 16 diff pixels (`max_channel_diff=1`), max depth diff `8.94e-08`
  - `sad_toaster_tex`: 37 diff pixels (`max_channel_diff=1`), max depth diff `1.19e-07`
  - `large_cull_on`: 3 diff pixels (`max_channel_diff=143`, 1 edge-boundary flip)
  - `color_only_mrt`: max abs diff `1.79e-07` (3,686,400 floats)
- Debug ASan + UBSan (`-fno-fast-math -ffp-contract=off`): 0 errors across all 7 scenes (including after adding Debug `assert`s).
- `-fstack-usage`: `draw_tri_opt` 56 B static vs 48 B (`VaryingColor`); 256 B bounded vs 160 B (`VaryingUV`).
- Native planted-bug checks (all caught):
  - Flip `D < 0.0f` -> `D > 0.0f`: 871,709 / 394,225 diff pixels (`large_cull_on` / `persp_interp`)
  - Flip `ev` sign (`-` -> `+`): 834,333 / 463,034 diff pixels
  - Flip depth test (`>` -> `<`): 811,176 / 394,225 diff pixels
  - Wrong `pw2` weight (`bc_z` -> `bc_y`): 799,823 / 391,895 diff pixels
- Same-process per-round interleaved CPU-0 benchmark (`taskset -c 0`, 25 rounds, 3 warmup, `draw()`-only, GCC 16.2.1 `-O3 -march=native -ffast-math`):
  - `large_cull_on`: 198.645 ms -> 109.244 ms (**1.82x**, paired median 1.82x)
  - `large_cull_off`: 430.448 ms -> 212.418 ms (**2.03x**, paired median 1.95x)
  - `camera_tex`: 33.141 ms -> 22.875 ms (**1.45x**, paired median 1.47x)
  - `sad_toaster_tex`: 19.798 ms -> 17.245 ms (**1.15x**, paired median 1.12x)

## Cleanroom `dsp_core` Proof Candidates (MIT)
- `tri_det2d_f32` / `bary2d_hoisted_f32` / `persp_bc_hoisted_f32` scalar + AVX2 `f32x8` kernels and ℚ edge-stepping identities (`edge_ev_step_{x,y}_q`, `edge_ew_step_{x,y}_q`).
