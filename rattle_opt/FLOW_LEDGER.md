# Flow Ledger: `nikolausrauch/software-rasterizer`

## Step 1: Clone, Audit & Baseline
- Repo cloned from `https://github.com/nikolausrauch/software-rasterizer.git` at `master` commit `1637c50`.
- License verified: MIT (`LICENSE`). No AI ban, no CLA/DCO, no `.github/workflows/`.
- Host: AMD Ryzen 9 7900X3D (x86-64 Linux), GCC 16.2.1, CMake 4.5.1, Ninja 1.13.2.
- Shipped baseline builds cleanly with:
  `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 && cmake --build build -j2 --target rasterizer_static`
- Golden oracle digests & baseline timings: pending run.

## Step 2: Rattle Proofs (`rattle_opt/`)
- Pending scaffold implementation (`software_rasterizer_base`, `software_rasterizer_opt`, `libsoftware_rasterizer_rattle.so`).

## Step 3: Native Backport & Verification
- Pending.

## Step 4: PR Posting & Cleanup
- Pending.
