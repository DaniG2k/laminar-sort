# Benchmarks

All benchmark results below were collected using fresh inputs and exact output verification.

---

## 0. Canonical C++20 v2 vs SOTA (`Voultapher/sort-research-rs`)

### `darwin/arm64` — Apple M5 Pro

Measured on Apple M5 Pro (`darwin/arm64`, Apple Clang 21 `-O3 -std=c++20`, Rust `1.100.0`, Criterion 15 samples, `u64`, $n = 1{,}000{,}000$, **ns/element**, lower is better):

| Pattern | **Laminar v2** | **Laminar (no-heap)** | `ipnsort` | `driftsort` (Rust std) | `glidesort` | `dmsort` | `crumsort` | `pdqsort` | libc++ `std::sort` |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `random` | **7.41** | **7.40** | 8.31 | 10.43 | 9.54 | 8.85 | 9.00 | 15.93 | 14.67 |
| `random_z1` | **5.22** | **5.29** | 5.61 | 6.52 | 6.92 | 6.24 | 5.97 | 9.54 | 9.26 |
| `random_d20` | 1.94 | 1.95 | 1.94 | 2.00 | 2.89 | 2.52 | **1.87** | 2.92 | 3.72 |
| `random_p5` | 1.14 | 1.28 | **1.06** | 1.21 | 2.88 | 1.79 | 6.50 | 1.39 | 1.40 |
| `random_s95` | **0.96** | 1.88 | 9.50 | 2.59 | 1.75 | 8.27 | 2.76 | 13.40 | 13.60 |
| `random_s99` | **0.49** | 0.94 | 8.85 | 2.20 | 1.59 | 6.88 | 1.17 | 10.96 | 11.74 |
| `random_m50` | **0.62** | 2.02 | 9.71 | 2.14 | 0.93 | 6.90 | 2.44 | 15.37 | 28.36 |
| `ascending` | **0.10** | **0.10** | 0.23 | 0.24 | 0.24 | 0.70 | **0.10** | 0.51 | 0.68 |
| `descending` | 0.25 | 0.25 | 0.34 | 0.34 | 0.34 | 8.29 | **0.22** | 0.87 | 1.16 |
| `pipe_organ` | **0.75** | 2.17 | 9.84 | 4.08 | 2.03 | 16.89 | 5.60 | 15.59 | 32.77 |
| `saw_ascending` | **2.45** | 7.77 | 9.10 | 8.81 | 3.23 | 9.52 | 11.54 | 16.40 | 16.43 |
| `saws_long` | **2.70** | 7.76 | 8.97 | 8.82 | 3.34 | 9.42 | 11.63 | 16.29 | 16.26 |
| **Geomean (12 patterns)** | **1.10** | **1.80** | 3.61 | 2.47 | 1.92 | 5.55 | 2.57 | 6.09 | 7.28 |

- **Laminar v2** is fastest (within 1.5%) on **9 of 12 patterns**, with a **1.10 ns/element** geometric mean — **1.75×** faster than `glidesort`, **2.25×** faster than `driftsort`, **2.34×** faster than `crumsort`, **3.28×** faster than `ipnsort`, **5.05×** faster than `dmsort`, **5.54×** faster than `pdqsort`, and **6.62×** faster than libc++ `std::sort`.
- Even **Laminar v2 (`sort_no_heap`)** (zero heap allocations) achieves a **1.80 ns/element** geometric mean, ahead of `glidesort`, `driftsort`, `crumsort`, and `ipnsort`.

### `linux/amd64` — AMD Ryzen 5 PRO 6650H

Measured on AMD Ryzen 5 PRO 6650H (`linux/x86_64`, Ubuntu GCC `15.3.0` `-O3 -std=c++20` / `libstdc++`, Rust `1.101.0`, Criterion 15 samples, `u64`, $n = 1{,}000{,}000$, **ns/element**, lower is better; all 272 FFI-supported functionality and safety tests pass):

| Pattern | **Laminar v2** | **Laminar (no-heap)** | `ipnsort` | `driftsort` (Rust std) | `glidesort` | `dmsort` | `crumsort` | `pdqsort` | libstdc++ `std::sort` |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `random` | 12.41 | 12.40 | **11.56** | 20.17 | 16.19 | 12.41 | 14.46 | 19.51 | 47.90 |
| `random_z1` | 8.17 | 8.19 | **7.64** | 14.25 | 11.76 | 8.50 | 9.33 | 11.48 | 35.39 |
| `random_d20` | **2.60** | **2.60** | **2.57** | 7.35 | 4.77 | 3.47 | 2.83 | 3.50 | 17.81 |
| `random_p5` | 2.14 | 2.36 | **1.54** | 6.32 | 4.47 | 2.50 | 6.78 | 1.65 | 8.88 |
| `random_s95` | **1.72** | 2.77 | 12.37 | 3.20 | 2.12 | 11.13 | 3.71 | 16.36 | 24.43 |
| `random_s99` | **0.80** | 1.46 | 11.76 | 2.45 | 1.75 | 9.56 | 1.62 | 13.64 | 34.51 |
| `random_m50` | 1.28 | 2.93 | 13.52 | 2.60 | **1.06** | 9.44 | 3.04 | 20.06 | 47.72 |
| `ascending` | 0.24 | 0.26 | 0.26 | 0.29 | 0.29 | 1.12 | **0.20** | 0.51 | 7.04 |
| `descending` | 0.40 | 0.39 | 0.41 | 0.42 | 0.42 | 11.80 | **0.33** | 1.11 | 4.84 |
| `pipe_organ` | **1.39** | 3.23 | 14.17 | 5.67 | 2.64 | 22.12 | 7.64 | 20.03 | 48.51 |
| `saw_ascending` | 4.52 | 12.72 | 12.00 | 9.61 | **3.57** | 12.41 | 14.62 | 20.77 | 24.46 |
| `saws_long` | 4.60 | 12.73 | 11.99 | 9.76 | **3.68** | 12.53 | 14.80 | 20.85 | 24.55 |
| **Geomean (12 patterns)** | **1.94** | 2.92 | 4.80 | 4.02 | 2.53 | 7.68 | 3.62 | 7.44 | 21.67 |

- **Laminar v2** again takes #1 overall with a **1.94 ns/element** geometric mean — **1.30×** faster than `glidesort`, **1.87×** faster than `crumsort`, **2.07×** faster than `driftsort`, **2.47×** faster than `ipnsort`, **3.84×** faster than `pdqsort`, **3.96×** faster than `dmsort`, and **11.17×** faster than libstdc++ `std::sort`.
- **Laminar v2 (`sort_no_heap`)** achieves **2.92 ns/element**, ahead of `crumsort`, `driftsort`, `ipnsort`, `pdqsort`, `dmsort`, and libstdc++ `std::sort`.
- **Honest x86-64 trade-offs:** Under GCC 15 on Zen 3+, LLVM-compiled `ipnsort` is ~7% faster on pure `random` (`11.56` vs `12.41 ns`) and `random_z1`, and `glidesort` (with full-$n$ scratch) edges Laminar's $\le n/2$-scratch merge on `random_m50` and `saw_ascending`/`saws_long`, while Laminar wins substantially across partially sorted, outlier-corrupted, and `pipe_organ` workloads and beats `glidesort` by 1.30×–2.09× on random/few-unique patterns.

### 0.1 Outlier-tolerant scanner ablation & composability (`u64`, $n = 1{,}000{,}000$)

Medians of 9 runs (**ns/element**, lower is better) isolating Laminar v2's lagged-pop outlier-tolerant run scanner — both inside Laminar (`Runs=false` vs `Tolerant=false` vs full v2) and composed as a standalone pure-Rust wrapper in front of stock `ipnsort`:

#### Apple M5 Pro (`darwin/arm64`)

| Pattern | **Laminar v2** | Strict runs only | Scanner off | Laminar no-heap | `ipnsort` | **`ipnsort` + Lam. scanner** | `dmsort` | `driftsort` (std) | `glidesort` |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `random` | 7.43 | **7.30** | 7.66 | 7.94 | 8.96 | 9.13 | 9.61 | 11.29 | 10.76 |
| `random_s95` | **1.15** | 1.36 | 10.18 | 2.61 | 10.77 | 1.51 | 8.18 | 2.75 | 1.87 |
| `random_s99` | 0.48 | **0.46** | 8.28 | 0.92 | 9.27 | 0.60 | 6.64 | 2.28 | 1.66 |
| `swaps_1pct` | **0.95** | 8.25 | 8.26 | 1.66 | 9.21 | 2.28 | 1.46 | 7.67 | 10.14 |
| `overwrites_1pct` | **0.63** | 8.20 | 8.13 | 1.19 | 8.83 | 1.83 | 1.20 | 7.36 | 11.34 |
| `overwrites_5pct` | **1.46** | 8.00 | 7.94 | 2.46 | 9.29 | 3.04 | 1.99 | 8.04 | 9.01 |
| `random_m50` | **0.62** | 0.63 | 7.40 | 1.93 | 9.97 | 3.06 | 7.07 | 2.23 | 0.91 |
| `pipe_organ` | 0.78 | **0.71** | 7.67 | 2.19 | 9.95 | 2.07 | 16.46 | 4.35 | 2.02 |
| `saw_ascending` | 2.02 | **1.97** | 7.83 | 6.46 | 9.25 | 8.45 | 9.17 | 6.73 | 2.45 |
| **Geomean (9)** | **1.15** | 2.35 | 8.12 | 2.39 | 9.48 | **2.61** | 5.00 | 5.04 | 3.77 |

#### AMD Ryzen 5 PRO 6650H (`linux/amd64`)

| Pattern | **Laminar v2** | Strict runs only | Scanner off | Laminar no-heap | `ipnsort` | **`ipnsort` + Lam. scanner** | `dmsort` | `driftsort` (std) | `glidesort` |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `random` | 12.35 | 12.45 | 12.42 | 12.43 | **11.61** | **11.63** | 12.72 | 16.65 | 16.34 |
| `random_s95` | **1.63** | 1.67 | 12.64 | 2.75 | 12.36 | 1.82 | 11.60 | 2.83 | 2.05 |
| `random_s99` | 0.76 | **0.71** | 12.12 | 1.34 | 11.70 | 0.96 | 8.85 | 2.26 | 1.66 |
| `swaps_1pct` | **1.64** | 12.57 | 12.53 | 2.44 | 11.73 | 3.15 | 2.35 | 12.69 | 15.31 |
| `overwrites_1pct` | **1.20** | 12.70 | 12.23 | 1.86 | 11.37 | 2.76 | 2.11 | 12.25 | 16.20 |
| `overwrites_5pct` | **2.85** | 12.97 | 12.88 | 3.83 | 12.39 | 4.00 | 3.03 | 13.25 | 14.95 |
| `random_m50` | 1.30 | 1.30 | 12.31 | 2.89 | 13.37 | 2.53 | 9.32 | 2.48 | **1.02** |
| `pipe_organ` | 1.59 | **1.40** | 12.36 | 3.21 | 14.19 | 2.66 | 22.55 | 5.23 | 3.05 |
| `saw_ascending` | 3.62 | 3.60 | 12.49 | 8.63 | 12.22 | 9.83 | 12.96 | 7.41 | **2.75** |
| **Geomean (9)** | **2.05** | 3.88 | 12.44 | 3.42 | 12.30 | **3.30** | 7.22 | 6.51 | 4.94 |

Key findings (replicated across both ARM64 and x86-64):
- **Scanner ablation:** Turning on strict runs drops Laminar's 9-pattern geomean from **8.12 → 2.35 ns** (M5 Pro) and **12.44 → 3.88 ns** (Ryzen 6650H); turning on lagged-pop outlier tolerance cuts it another **2.04×** to **1.15 ns** (M5 Pro) and **1.89×** to **2.05 ns** (Ryzen 6650H) — **4.5×–13× faster** on `swaps_1pct`, `overwrites_1pct`, and `overwrites_5pct` with zero random-input penalty.
- **vs Drop-Merge Sort (`dmsort`):** Laminar v2 beats `dmsort` on every single pattern on both architectures, including `dmsort`'s home-turf outlier workloads (M5 Pro: `0.63–1.46` vs `1.20–1.99 ns`; Ryzen 6650H: `1.20–2.85` vs `2.11–3.03 ns`).
- **Composable with other sorts:** Dropping the standalone lagged-pop scanner in front of stock Rust `ipnsort` cuts `ipnsort`'s geomean from **9.48 → 2.61 ns (3.63× faster)** on M5 Pro and **12.30 → 3.30 ns (3.73× faster)** on Ryzen 6650H — outperforming `glidesort`, `driftsort`, and `dmsort` on both platforms with <2% overhead on pure random (`+0.2%` on x86-64).

### 0.2 Multi-type & size-scaling matrix (`sort-research-rs`)

8-pattern geometric means (`random`, `random_z1`, `random_d20`, `random_s95`, `ascending`, `descending`, `pipe_organ`, `saw_ascending`), **ns/element**, lower is better (`—` = type unsupported by `crumsort` FFI):

#### Apple M5 Pro (`darwin/arm64`, Apple Clang 21 / `libc++`)

| Type & Size | **Laminar v2** | Laminar no-heap | `ipnsort` | `driftsort` (std) | `glidesort` | `dmsort` | `crumsort` | `pdqsort` | libc++ `std::sort` |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `i32` ($n = 1{,}000{,}000$) | **0.87** | 1.18 | 2.72 | 2.08 | 1.68 | 5.31 | 1.87 | 5.26 | 6.13 |
| `f128` (16 B, expensive cmp, $n = 100{,}000$) | **2.56** | 3.06 | 4.18 | 4.05 | 3.05 | 6.84 | — | 10.14 | 11.41 |
| `FFIString` (heap string, generic path, $n = 100{,}000$)* | 13.17 | 15.15 | 16.83 | 13.00 | **10.73** | 26.12 | — | 24.65 | 27.13 |
| `FFIOneKibiByte` (1 KiB struct, generic path, $n = 10{,}000$) | **40.11** | 73.35 | 52.17 | 56.45 | 48.58 | 69.99 | — | 68.37 | 69.83 |
| `u64` ($n = 100$) | 1.35 | **1.31** | **1.31** | 1.56 | 1.52 | 2.89 | 1.36 | 1.87 | 2.22 |
| `u64` ($n = 1{,}000$) | 1.10 | 1.07 | 1.74 | 1.69 | 1.74 | 3.26 | **1.03** | 2.50 | 3.10 |
| `u64` ($n = 10{,}000$) | **0.91** | 1.03 | 2.01 | 1.76 | 1.37 | 3.73 | 1.03 | 2.72 | 3.54 |
| `u64` ($n = 100{,}000$) | **0.98** | 1.32 | 2.52 | 2.00 | 1.44 | 4.64 | 1.43 | 4.70 | 5.38 |
| `u64` ($n = 1{,}000{,}000$, 12 patterns) | **1.10** | 1.80 | 3.61 | 2.47 | 1.92 | 5.55 | 2.57 | 6.09 | 7.28 |

#### AMD Ryzen 5 PRO 6650H (`linux/amd64`, GCC `15.3.0` / `libstdc++`)

| Type & Size | **Laminar v2** | Laminar no-heap | `ipnsort` | `driftsort` (std) | `glidesort` | `dmsort` | `crumsort` | `pdqsort` | libstdc++ `std::sort` |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `i32` ($n = 1{,}000{,}000$) | **1.80** | 2.20 | 3.63 | 2.86 | 2.19 | 7.86 | 2.61 | 6.31 | 19.08 |
| `f128` (16 B, expensive cmp, $n = 100{,}000$) | **6.50** | 6.97 | 10.80 | 10.60 | 7.54 | 16.13 | — | 26.81 | 53.27 |
| `FFIString` (heap string, generic path, $n = 100{,}000$)* | 22.65 | 23.88 | 32.12 | 22.20 | **19.69** | 46.73 | — | 47.89 | 107.58 |
| `FFIOneKibiByte` (1 KiB struct, generic path, $n = 10{,}000$) | 100.77 | 134.50 | **82.29** | 137.75 | 121.41 | 139.99 | — | 120.23 | 232.32 |
| `u64` ($n = 100$) | 2.72 | 2.68 | **2.11** | 2.66 | 2.58 | 4.55 | 2.56 | 2.60 | 2.42 |
| `u64` ($n = 1{,}000$) | 1.83 | 1.82 | 2.44 | 2.31 | 2.49 | 4.56 | **1.71** | 3.07 | 4.87 |
| `u64` ($n = 10{,}000$) | **1.69** | 1.85 | 2.81 | 2.53 | 2.17 | 5.43 | **1.68** | 4.45 | 13.81 |
| `u64` ($n = 100{,}000$) | **1.80** | 2.17 | 3.34 | 2.66 | 2.01 | 7.11 | 2.38 | 5.80 | 19.34 |
| `u64` ($n = 1{,}000{,}000$, 12 patterns) | **1.94** | 2.92 | 4.80 | 4.02 | 2.53 | 7.68 | 3.62 | 7.44 | 21.67 |

*\*On `FFIString`, `sort-research-rs`'s C++ `FFIStringCpp::operator<` carries higher per-comparison FFI overhead than Rust's native `Ord` (all C++ sorts are slower than Rust sorts on `random` `FFIString`); Laminar v2 still beats both C++ baselines by 1.9×–4.7× on geomean and beats `ipnsort` overall on both ARM64 and x86-64.*

---

## 1. Go (`laminar.Sort` vs Go stdlib `slices.Sort`)

### `linux/amd64` — Intel Xeon Platinum 8358 @ 2.60 GHz (`benchstat`, 6 samples each, `0 allocs/op`)

Standard library `pkg: sort` benchmarks:

```text
                       │     base     │               laminar               │
                       │    sec/op    │    sec/op       vs base             │
SortInt1K_Sorted-8       1042.0n ±13%    419.2n ±11%   -59.76% (p=0.002 n=6)
SlicesSortInts-8          7.698m ± 0%    1.968m ± 1%   -74.43% (p=0.002 n=6)
SortString1K-8            67.47u ±12%    64.11u ±17%         ~ (p=0.310 n=6)
SortInt64K-8              2.203m ± 1%    1.292m ± 1%   -41.35% (p=0.002 n=6)
geomean                   185.8u         90.93u        -51.07%
```

Selected cases from the 60-case distribution suite (`n = 10..1,000,000`):

```text
Int/n=10/random          111.20n       30.51n       -72.56% (p=0.002 n=6)
Int/n=10/sorted           20.48n       14.91n       -27.20% (p=0.002 n=6)
Int/n=16/random          261.15n       65.98n       -74.73% (p=0.002 n=6)
Int/n=16/sorted           33.49n       16.71n       -50.09% (p=0.002 n=6)
Int/n=1000/sorted       1013.0n       339.1n        -66.53% (p=0.002 n=6)
Int/n=1000/sorted_tail5  33.216u        2.209u      -93.35% (p=0.002 n=6)
Int/n=100000/rotated    1150.3u       104.7u        -90.90% (p=0.002 n=6)
Int/n=1000000/random     93.29m        23.65m       -74.64% (p=0.002 n=6)
Float64/n=100000/random   9.428m        1.900m      -79.85% (p=0.002 n=6)
Float64/n=100000/nan      9.427m        1.896m      -79.88% (p=0.002 n=6)
geomean (all 60 cases)   49.26u        18.50u       -62.46%
```

Summary across all 60 cases on `linux/amd64`:
- All 45 `[]int` cases improved at `p=0.002` (**3.05×** geomean, range `1.08×..15.04×`).
- All 6 `[]float64` cases improved at `p=0.002` (**4.18×** geomean, range `2.66×..4.97×`).
- 8 of 9 `[]string` cases were statistically unchanged (`stdlib_xor`: `+1.18%`, `p=0.009`).

### `darwin/arm64` — Apple M5 Pro (medians of 6 interleaved samples, `0 allocs/op`)

| Benchmark | `slices.Sort` | `laminar.Sort` | Speedup |
| --- | ---: | ---: | ---: |
| `SortInt1K_Sorted` | 576.25 ns | 248.0 ns | **2.32×** (−56.96%) |
| `SlicesSortInts` | 4.193 ms | 0.735 ms | **5.70×** (−82.46%) |
| `SortInt64K` | 925.4 µs | 479.6 µs | **1.93×** (−48.18%) |
| `SortString1K` | 27.97 µs | 27.31 µs | **1.02×** (−2.37%) |
| `Int/n=1M/random` | 52.25 ms | 9.09 ms | **5.75×** (−82.61%) |
| `Float64/n=100K/random` | 5.089 ms | 0.821 ms | **6.20×** (−83.88%) |
| `Float64/n=100K/nan` | 5.123 ms | 0.826 ms | **6.21×** (−83.89%) |

All 45 `[]int` cases (**3.20×** geomean) and all 6 `[]float64` cases (**5.02×** geomean) improved; 60-case geomean **2.81×**.

### `darwin/arm64` — v2 upgrade (Go tip toolchain, 56 `slices.Sort` cases, medians of 5, `0 allocs/op`)

Upgrading `go/laminar.go` and Go CL `875762` to v2 (lagged-pop outlier-tolerant scanner, `33..64` merge leaf, 1-word 3-sample packing, 512-element stack-buffer multi-chain co-rank + block-skip sparse + two-sided galloping merge) lifts the 56-case geometric mean over Go stdlib `slices.Sort` from **3.40×** (v1 / patchset 7) to **4.18×** (v2):

| Benchmark | Go stdlib `slices.Sort` | Laminar v1 (ps7) | **Laminar v2** | v2 vs stdlib | v2 vs v1 |
| --- | ---: | ---: | ---: | ---: | ---: |
| `Int/n=16/random` | 137.1 ns | 32.2 ns | **26.7 ns** | **5.14×** | 1.21× |
| `Int/n=64/random` | 992.2 ns | 273.4 ns | **256.7 ns** | **3.87×** | 1.07× |
| `Int/n=100K/random` | 4.25 ms | 866.8 µs | **858.4 µs** | **4.95×** | 1.01× |
| `Int/n=100K/swaps_1pct` | 695.5 µs | 228.9 µs | **127.0 µs** | **5.48×** | **1.80×** |
| `Int/n=100K/overwrites_1pct` | 1.22 ms | 183.7 µs | **87.4 µs** | **13.92×** | **2.10×** |
| `Int/n=100K/overwrites_5pct` | 1.45 ms | 539.9 µs | **219.1 µs** | **6.60×** | **2.46×** |
| `Int/n=100K/outlier_bursts` | 1.27 ms | 910.7 µs | **99.7 µs** | **12.71×** | **9.13×** |
| `Int/n=100K/pipe_organ` | 867.8 µs | 188.9 µs | **149.1 µs** | **5.82×** | **1.27×** |
| `Int/n=100K/saw_ascending` | 1.69 ms | 456.6 µs | **380.2 µs** | **4.44×** | **1.20×** |
| `Int/n=1M/random` | 49.40 ms | 9.93 ms | **9.81 ms** | **5.04×** | 1.01× |
| `Int/n=1M/swaps_1pct` | 8.30 ms | 2.45 ms | **1.78 ms** | **4.66×** | **1.38×** |
| `Float64/n=100K/random` | 5.06 ms | 979.7 µs | **987.7 µs** | **5.12×** | 0.99× |
| `Float64/n=100K/swaps_1pct` | 968.2 µs | 262.7 µs | **155.9 µs** | **6.21×** | **1.68×** |
| `Float64/n=100K/overwrites_5pct` | 1.87 ms | 601.7 µs | **259.1 µs** | **7.23×** | **2.32×** |
| **Geomean (56 cases)** | 1.00× | 3.40× | **4.18×** | **4.18×** | **1.23×** |

### Binary size trade-off (Go)

Minimal `main` packages calling `slices.Sort`:
- `[]int`: `+13,840 B` `.text` (`darwin/arm64`), `+15,936 B` (`darwin/amd64`)
- `[]float64`: `+12,720 B` `.text` (`darwin/arm64`), `+15,776 B` (`darwin/amd64`)
- `[]string` / defined types: `+64 B` `.text`, **0 Laminar symbols linked**

---

## 2. CRuby C99 Port (PR [#20921](https://github.com/ruby/ruby/pull/20921))

168-case benchmark suite comparing CRuby `master` vs Laminar Sort across `Array#sort`, `Array#sort!`, and `Enumerable#sort_by`:

| Platform | `Array#sort` geomean | `Enumerable#sort_by` geomean | Faster / Within ±5% / Slower |
| --- | ---: | ---: | --- |
| `darwin/arm64` (Apple M5 Pro) | **6.05×** (up to **28.1×** 1%-swapped Floats, **16.1×** random Floats, **9.04×** random ints) | **1.41×** | **139 / 29 / 0** |
| `linux/x86_64` (Intel Xeon 8358) | **4.48×** (up to **33.4×** sorted Floats, **8.77×** random Floats, **4.15×** random ints) | **1.30×** | **130 / 38 / 0** |

Upgrading PR `#20921`'s C99 `internal/sort.h` to v2 adds a further **1.06×–3.79×** speedup on `Array#sort` (at $n = 1{,}000{,}000$ on Apple M5 Pro: `overwrites_5pct` `6.92 → 1.82 ns` **3.79×**, `swaps_1pct` `2.35 → 1.17 ns` **2.01×**, `pipe_organ` `1.82 → 0.95 ns` **1.92×**, `sorted` `0.42 → 0.29 ns` **1.45×**, `random_s95` `1.64 → 1.16 ns` **1.42×**, `saw_ascending` `3.81 → 2.69 ns` **1.42×**, `random` `8.23 → 7.78 ns` **1.06×**) while cutting peak scratch memory in half ($\le n/2$).

---

## Reproducing locally (Go)

```sh
cd go
go test -bench=. -benchmem -count=6
```
