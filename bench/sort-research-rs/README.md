# Reproducing the `Voultapher/sort-research-rs` Benchmarks & Ablation Study

This directory provides a self-contained kit to reproduce all `sort-research-rs` results reported in [`docs/benchmarks.md`](../../docs/benchmarks.md) against pinned commit `09d4de4d9d840a28d6b36456dc2b9a54838ffdcc` of [`Voultapher/sort-research-rs`](https://github.com/Voultapher/sort-research-rs).

## Prerequisites

- A C++20 compiler (`clang++` or `g++`)
- Rust (`rustc` + `cargo`, tested on Rust `1.100+` with `RUSTC_BOOTSTRAP=1`)
- Python 3 (for patching the local checkout)

## Running

```bash
chmod +x bench/sort-research-rs/reproduce.sh

# Run everything (functionality/safety tests + ablation study + multi-type/size matrix):
./bench/sort-research-rs/reproduce.sh

# Or run individual stages:
./bench/sort-research-rs/reproduce.sh ./.work-sort-research-rs --test-only
./bench/sort-research-rs/reproduce.sh ./.work-sort-research-rs --ablation
./bench/sort-research-rs/reproduce.sh ./.work-sort-research-rs --multi
```

## What is measured

1. **Functionality & safety tests (`--test-only`):** Runs `sort-research-rs`'s test suite (including `self_cmp`, `deterministic`, `basic`, `panic`, and `random_d*`) on both `laminar::sort` (`cpp_laminar_unstable`) and `laminar::sort_no_heap` (`cpp_laminar_no_heap_unstable`).
2. **Scanner ablation & composability (`--ablation`, [`ablation.rs`](ablation.rs)):** Isolates Laminar v2's lagged-pop outlier-tolerant run scanner (`Runs=false` vs `Tolerant=false` vs full v2) and composes a standalone pure-Rust port of the scanner in front of stock `ipnsort`, compared head-to-head with `dmsort`, `driftsort` (Rust `std`), and `glidesort` at `n = 1,000,000` (`u64`).
3. **Multi-type & size-scaling SOTA matrix (`--multi`, [`multi_type_size.rs`](multi_type_size.rs)):** Benchmarks `i32` (`1M`), `f128` (`100K`), `FFIString` (`100K`), `FFIOneKibiByte` (`10K`), and `u64` across `n = 100, 1K, 10K, 100K` against `ipnsort`, `driftsort`, `glidesort`, `dmsort`, `crumsort`, `pdqsort`, and system C++ `std::sort`.
