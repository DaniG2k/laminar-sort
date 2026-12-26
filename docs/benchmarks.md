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

---

## Reproducing locally (Go)

```sh
cd go
go test -bench=. -benchmem -count=6
```
