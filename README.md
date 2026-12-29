# Laminar Sort

[![DOI](https://zenodo.org/badge/DOI/10.5281/zenodo.25741864.svg)](https://doi.org/10.5281/zenodo.25741864)

An unstable, $O(n \log n)$ worst-case comparison sorting algorithm designed for modern out-of-order CPUs. It combines branchless small-input sorting networks, recursive median-of-three pivot sampling, branchless cyclic Lomuto partitioning with fat-on-demand equal-element stripping, an introspective heapsort fallback, and an outlier-tolerant natural-run scanner.

The name comes from the central idea: already-ordered stretches ("laminar runs") pass through with minimal work, while genuinely disordered regions ("turbulent gaps") are sorted by a branchless quicksort core.

> **Disclosure on AI assistance:** AI models (across multiple providers) were used extensively in exploring the design space, deriving and checking the mathematical bounds in `docs/theory.md`, prototyping the implementations, writing tests, and running benchmarks. All mathematical claims for the sorting networks are independently machine-verified via exhaustive 0–1 principle scripts in `verify/`, and all benchmark figures come from paired interleaved runs on real Apple Silicon (`darwin/arm64`), AMD Ryzen (`linux/amd64`), and Intel Xeon (`linux/amd64`) hardware.

---

## Repository layout

| Path | Description |
| --- | --- |
| `ruby/lib/laminar_sort.rb` | Annotated pure-Ruby reference implementation (educational walkthrough of the full algorithm, including the outlier-tolerant scanner, Powersort merge stack with pristine-melt, co-rank merge, and quicksort core). |
| `ruby/test/laminar_sort_test.rb` | Minitest suite covering sizes 0–64, structured/adversarial distributions, Musser's killer permutation, floats/`NaN`, and $2^{53}$ boundaries. |
| `go/laminar.go` | Standalone Go package (`github.com/DaniG2k/laminar-sort/go`) implementing the zero-allocation, zero-`unsafe` scalar numeric variant proposed for Go's `slices.Sort`. |
| `go/laminar_test.go` | Exhaustive 0–1 sorting network tests ($n \le 16$), pattern tests, NaN payload & signed-zero preservation, 0-alloc assertions, and fuzz target. |
| `go/laminar_bench_test.go` | Reproducible `testing.B` benchmarks comparing `laminar.Sort` against Go's standard library `slices.Sort`. |
| `cpp/include/laminar_sort.hpp` | Canonical header-only C++20 library (`laminar::sort`, `laminar::sort_no_heap`) implementing the full `docs/spec.md` v2 algorithm: a fast path for trivially copyable elements up to 16 bytes and a generic path for any random-access, permutable range (move-only types, `std::string`, large structs, proxy iterators). |
| `cpp/ffi/` | `extern "C"` entry points (`laminar_sort_u64`, `laminar_sort_f64_no_heap`, callback variants, …) for C callers and benchmark harnesses such as `sort-research-rs`. |
| `cpp/tests/test_laminar.cpp` | C++ test suite for the categories of `docs/spec.md` §10.1: exhaustive kernels, exact comparison counts, McIlroy's adversary, allocation failure, a throw-on-every-comparison exception sweep, inconsistent comparators, and differential fuzzing; plus direct fuzzing of the merge kernels, entropy-adaptivity counts for every merge path, throwing element moves, non-contiguous and proxy iterators, and an ADL-hijacking regression test. |
| `cpp/tests/test_odr_tu.cpp`, `odr_probe.hpp` | A second translation unit built with every `LAMINAR_*` switch changed and linked into the test binary: both configurations must coexist (no ODR violation). |
| `cpp/tests/test_ffi_c99.c` | Smoke test of the C ABI compiled as strict C99 (`-std=c99 -Wall -Wextra -Wpedantic -Werror`). |
| `cpp/tests/test_fast_math.cpp` | `NaN` placement in a translation unit built with `-ffast-math`. |
| `cpp/bench/bench_laminar.cpp` | Fresh-input benchmark against `std::sort` and `std::stable_sort` (ns/element and comparisons/element). |
| `docs/theory.md` | Mathematical analysis: superscalar comparator network cost model, recursive pseudomedian comparison bound ($1.0000\,n\lg n + O(n)$), fat-on-demand multiset entropy bound, outlier-tolerant scanner guarantees, and worst-case $O(n \log n)$ proofs. |
| `docs/spec.md` | Formal algorithm specification and complete sorting network listings ($n = 2..16$). |
| `docs/benchmarks.md` | Paired interleaved benchmark results on `linux/amd64` (Intel Xeon Platinum 8358) and `darwin/arm64` (Apple M5 Pro). |
| `docs/assets/` | Visual walkthrough diagram and synchronized animated comparison against `pdqsort`. |
| `docs/demo/index.html` | Self-contained interactive browser demo comparing Laminar Sort v2, `pdqsort`, and Timsort side by side ([live demo](https://danig2k.github.io/laminar-sort/demo/)). |
| `verify/` | Independent Python scripts proving every sorting network ($n = 2..16$) via the 0–1 principle and cross-checking `docs/spec.md` (with negative controls). |

---

## How it works

![How Laminar Sort works — 4-stage visual walkthrough](docs/assets/laminar_diagram.png)

![Laminar Sort vs pdqsort animated comparison](docs/assets/laminar_visual.gif)

1. **Up-front `NaN` separation (floats):** For floating-point slices under default `<` / `>`, `NaN` values are separated once via bit-pattern detection and raw byte swaps (working even under `-ffast-math`), preserving `NaN` payloads and signed zeros (`-0.0` / `+0.0`).
2. **Branchless sorting networks ($n \le 16$), two-ended merge ($17 \le n \le 32$), and 4-network leaf ($33 \le n \le 64$):** Small scalar inputs use proven-minimal / best-known comparator networks with zero data-dependent branches; cheap $\le 16$-byte comparators extend leaves to $n \le 64$ via four networks and three bidirectional merges.
3. **Lagged-pop outlier-tolerant run scanner:** Scans for weakly ascending or descending runs, peeling isolated *and* clustered outliers into contiguous in-place pockets without rescanning (dropping at most $3K$ elements per $K$ outliers) while using an exponential probe stride so random-input overhead stays $O(n^{1/3})$.
4. **Branchless quicksort core:**
   - **Sublinear recursive median-of-3 pivot sampling:** Scales sample size sublinearly ($\Theta(n^{0.575})$) with 1-word 3-sample packing for $n < 2^{16}$, driving expected comparisons close to $n \lg n$.
   - **2× unrolled cyclic branchless Lomuto partitioning:** Zero unpredictable branches per element.
   - **Equal-key stripping & heapsort fallback:** Strips keys equal to the pivot on ancestor matches or skewed splits (Rules A & C) and falls back to heapsort when a logarithmic bad-split budget is exhausted, guaranteeing $O(n \log n)$ worst-case time ($\le 14.4\,n\lg n + O(n)$ fast-path comparisons).
5. **Multi-chain co-rank merge & two-sided galloping:** Merges discovered runs via a Powersort stack with pristine-melt, block-skip sparse merging for outlier pockets, and $k$-chain co-rank merging (4 chains on ARM64, 2 on x86-64) in only $\min(n_l, n_r) \le \lfloor n/2 \rfloor$ scratch — with two-sided galloping restoring $O(n(1 + \min(H, \lg r)))$ expected comparisons and a zero-heap co-rank fallback (`sort_no_heap`).

---

## Literature & prior art

Laminar Sort is not a single isolated primitive — it synthesizes and adapts well-established ideas from the sorting literature:

- **Sorting networks ($n \le 16$):** Knuth, *TAOCP Vol. 3* (Sec. 5.3.4, including Green's 60-comparator $n = 16$ network); optimality for $n = 9, 10$ by Codish, Cruz-Filipe, Frank & Schneider-Kamp (2014); best-known tables catalogued by Bert Dobbelaere.
- **Recursive median-of-3 / sublinear pivot sampling:** Bentley & McIlroy (*Engineering a Sort Function*, SP&E 1993) and Martínez & Roura (*Optimal Sampling Strategies in Quicksort and Quickselect*, SIAM J. Comput. 2001).
- **Branchless cyclic Lomuto partitioning:** Andrei Alexandrescu (*Lomuto's Comeback*, 2020) and Lukas Bergdoll & Orson Peters' cyclic/gap branchless Lomuto in Rust's `ipnsort` (`slice::sort_unstable`), addressing the same branch-misprediction bottleneck as Edelkamp & Weiß (*BlockQuicksort*, ESA 2016 / ACM JEA 2019).
- **Introspective fallback & pattern-defeating structure:** David Musser (*Introspective Sorting and Selection Algorithms*, SP&E 1997) and Orson Peters (*Pattern-Defeating Quicksort*, 2021).
- **Optimal run merging (Ruby reference / C99 port):** Munro & Wild (*Nearly-Optimal Mergesorts: Fast, Practical Sorting Methods That Optimally Adapt to Existing Runs*, ESA 2018 — Powersort).

---

## Upstream integrations & explorations

- **[`Voultapher/sort-research-rs`](https://github.com/Voultapher/sort-research-rs) PR [#38](https://github.com/Voultapher/sort-research-rs/pull/38) (merged):** Both `cpp_laminar` and `cpp_laminar_no_heap` are included upstream behind `--features cpp_laminar` (commit [`d48cbe3`](https://github.com/Voultapher/sort-research-rs/commit/d48cbe37f0889407917ab66f7c3648c8f0b92ed1)).
- **CRuby PR [#20921](https://github.com/ruby/ruby/pull/20921):** C99 numeric fast path for `Array#sort` and `Enumerable#sort_by` (4.5×–6.0× faster on `Array#sort` across `linux/x86_64` and `darwin/arm64`, 0 regressions across 168 benchmark cases).
- **Go [CL 875762](https://go-review.googlesource.com/c/go/+/875762) / Issue [#84214](https://github.com/golang/go/issues/84214):** Pure-safe, zero-allocation numeric specialization for `slices.Sort` (2.5×–5.7× faster on numeric slices across `linux/amd64` and `darwin/arm64`).

---

## Quick start

### Ruby

```ruby
require_relative "ruby/lib/laminar_sort"

arr = [5, 1, 4, 2, 3]
LaminarSort.sort(arr)                    # => [1, 2, 3, 4, 5] (non-mutating)
LaminarSort.sort!(arr)                   # => [1, 2, 3, 4, 5] (in-place)
LaminarSort.sort_by(%w[pear fig], &:size) # => ["fig", "pear"] (stable for n <= 16)
```

Run Ruby tests and demo:

```sh
make test-ruby
ruby ruby/bin/demo.rb
```

### Go

```go
package main

import (
	"fmt"
	laminar "github.com/DaniG2k/laminar-sort/go"
)

func main() {
	xs := []int{5, 1, 4, 2, 3}
	laminar.Sort(xs)
	fmt.Println(xs) // [1 2 3 4 5]
}
```

Run Go tests (including exhaustive 0–1 sorting network checks and 0-alloc checks) and benchmarks:

```sh
make test-go
make bench-go
```

### C++

```cpp
#include "laminar_sort.hpp"   // -Icpp/include, C++20

std::vector<double> xs = {3.5, -0.0, 1.25, 0.0};
laminar::sort(xs.begin(), xs.end());                       // like std::sort
laminar::sort(xs.begin(), xs.end(), std::greater<>{});     // any strict weak order
laminar::sort_no_heap(xs.begin(), xs.end());               // never allocates
```

Contract in brief (full text in [`docs/spec.md`](docs/spec.md) §1 and §9.2):

- Iterators must be random-access and `std::permutable`; contiguous ranges of trivially copyable elements up to 16 bytes take the fast path, everything else (including proxy-reference iterators) the generic path.
- If the comparator throws or is not a strict weak order, the range is still a permutation of its input. **This guarantee assumes that moving and swapping elements does not throw.** A throwing move never leaks, corrupts memory, or calls `std::terminate` (secondary move exceptions during unwinding are suppressed so the original exception propagates), though it can leave moved-from elements in the range.
- Under `std::less` / `std::greater`, floating-point `NaN`s are placed before all numbers (ascending) or after them (descending), payloads and signed zeros intact; `float`/`double` `NaN`s are recognised by bit pattern, so this also holds under `-ffast-math`.
- The `LAMINAR_*` build switches are part of the instantiated names, so translation units compiled with different switches can be linked together.

Run the C++ tests (`-O3`, and under AddressSanitizer + UBSan) and benchmarks; `CXX` / `CC` select the compilers (default `clang++` / `cc`):

```sh
make test-cpp
make test-cpp-asan
make bench-cpp BENCH_ARGS="--sizes 1000000 --types i64"
```

### Exhaustive sorting-network & spec verification

```sh
make verify
```

---

## Headline SOTA benchmarks (`sort-research-rs`, `u64`, $n = 10^6$)

Laminar Sort (`cpp_laminar` and `cpp_laminar_no_heap`) is merged upstream in [`Voultapher/sort-research-rs`](https://github.com/Voultapher/sort-research-rs) ([PR #38](https://github.com/Voultapher/sort-research-rs/pull/38)). To reproduce directly from upstream:

```sh
git clone https://github.com/Voultapher/sort-research-rs.git
cd sort-research-rs
cargo bench --features cpp_laminar -- cpp_laminar-hot-u64-random-1000000
```

Measured on Apple M5 Pro (`darwin/arm64`, Criterion 15 samples, `ns/element`, lower is better) inside [`Voultapher/sort-research-rs`](https://github.com/Voultapher/sort-research-rs) (passing all FFI-supported functionality and safety tests in `sort_test_tools`; full tables including Go & CRuby in [`docs/benchmarks.md`](docs/benchmarks.md)):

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
| **Geomean (12)** | **1.10** | **1.80** | 3.61 | 2.47 | 1.92 | 5.55 | 2.57 | 6.09 | 7.28 |

On **`linux/amd64`** (AMD Ryzen 5 PRO 6650H, GCC `15.3.0` / `libstdc++`, Rust `1.101.0`, same 12 patterns at `u64`, $n = 10^6$, passing all 272 FFI-supported tests; full per-pattern, ablation, and multi-type/size tables in [`docs/benchmarks.md`](docs/benchmarks.md)):

| Platform (`u64`, $n = 10^6$, 12-pattern geomean) | **Laminar v2** | **Laminar (no-heap)** | `ipnsort` | `driftsort` (Rust std) | `glidesort` | `dmsort` | `crumsort` | `pdqsort` | system `std::sort` |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `darwin/arm64` (Apple M5 Pro, Clang 21) | **1.10** | 1.80 | 3.61 | 2.47 | 1.92 | 5.55 | 2.57 | 6.09 | 7.28 |
| `linux/amd64` (AMD Ryzen 5 PRO 6650H, GCC 15.3) | **1.94** | 2.92 | 4.80 | 4.02 | 2.53 | 7.68 | 3.62 | 7.44 | 21.67 |

### Headline Go benchmarks (`laminar.Sort` vs `slices.Sort`)

Paired interleaved `benchstat` results (`0 B/op`, `0 allocs/op` throughout; full tables in [`docs/benchmarks.md`](docs/benchmarks.md)):

| Benchmark | `linux/amd64` (Xeon 8358) | `darwin/arm64` (Apple M5 Pro) |
| --- | ---: | ---: |
| `SortInt1K_Sorted` | **2.49×** (`1042 ns → 419 ns`, `p=0.002`) | **2.32×** (`576 ns → 248 ns`) |
| `SlicesSortInts` (100K random) | **3.91×** (`7.70 ms → 1.97 ms`, `p=0.002`) | **5.70×** (`4.19 ms → 0.74 ms`) |
| `Int/n=1M/random` | **3.94×** (`93.29 ms → 23.65 ms`, `p=0.002`) | **5.75×** (`52.25 ms → 9.09 ms`) |
| `Float64/n=100K/random` | **4.96×** (`9.43 ms → 1.90 ms`, `p=0.002`) | **6.20×** (`5.09 ms → 0.82 ms`) |
| `Float64/n=100K/random_nan` | **4.97×** (`9.43 ms → 1.90 ms`, `p=0.002`) | **6.21×** (`5.12 ms → 0.83 ms`) |
| `SortString1K` | `~` (`p=0.310`, unchanged) | `1.02×` (unchanged) |

---

## License

MIT — see [`LICENSE`](LICENSE).
