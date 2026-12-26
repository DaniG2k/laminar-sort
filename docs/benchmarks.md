# Benchmarks

All benchmark results below were collected using fresh inputs and exact output verification.

---

## 0. Canonical C++20 v2 vs SOTA (`Voultapher/sort-research-rs`)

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

### 0.1 Outlier-tolerant scanner ablation & composability (`u64`, $n = 1{,}000{,}000$)

Medians of 9 runs (Apple M5 Pro, **ns/element**, lower is better) isolating Laminar v2's lagged-pop outlier-tolerant run scanner — both inside Laminar (`Runs=false` vs `Tolerant=false` vs full v2) and composed as a standalone pure-Rust wrapper in front of stock `ipnsort`:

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

Key findings:
- **Scanner ablation:** Turning on strict runs drops Laminar's 9-pattern geomean from **8.12 → 2.35 ns**; turning on lagged-pop outlier tolerance cuts it another **2.04×** to **1.15 ns** (**5.5×–13× faster** on `swaps_1pct`, `overwrites_1pct`, and `overwrites_5pct`) with no random-input penalty.
- **vs Drop-Merge Sort (`dmsort`):** Laminar v2 beats `dmsort` on every single pattern, including `dmsort`'s home-turf outlier workloads (`swaps_1pct`: **0.95 vs 1.46 ns**, `overwrites_1pct`: **0.63 vs 1.20 ns**, `overwrites_5pct`: **1.46 vs 1.99 ns**).
- **Composable with other sorts:** Dropping the standalone lagged-pop scanner in front of stock Rust `ipnsort` cuts `ipnsort`'s geomean from **9.48 → 2.61 ns (3.63× faster)** — outperforming `glidesort`, `driftsort`, and `dmsort` with <2% overhead on pure random.

### 0.2 Multi-type & size-scaling matrix (`sort-research-rs`, Apple M5 Pro)

8-pattern geometric means (`random`, `random_z1`, `random_d20`, `random_s95`, `ascending`, `descending`, `pipe_organ`, `saw_ascending`), **ns/element**, lower is better (`—` = type unsupported by `crumsort` FFI):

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

*\*On `FFIString`, `sort-research-rs`'s C++ `FFIStringCpp::operator<` carries higher per-comparison FFI overhead than Rust's native `Ord` (all C++ sorts — Laminar `70.9 ns`, `pdqsort` `65.9 ns`, libc++ `67.1 ns` — are ~2× slower than Rust sorts on `random` `FFIString`); Laminar v2 still beats both C++ baselines by ~1.9×–2.1× on geomean and beats `ipnsort` overall.*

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
