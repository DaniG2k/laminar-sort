# Benchmarks

All benchmark results below were collected using paired, interleaved runs (`base` vs `laminar` alternating in the same session) with zero heap allocations on Go and exact output checksum verification on CRuby.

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
