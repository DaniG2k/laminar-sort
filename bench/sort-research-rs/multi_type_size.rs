use std::time::Instant;

use sort_research_rs::{stable, unstable};
use sort_test_tools::ffi_types::{FFIOneKibiByte, FFIString, F128};
use sort_test_tools::patterns;
use sort_test_tools::Sort;

fn shift_i32_to_u32(val: i32) -> u32 {
    (val as i64 + (i32::MAX as i64 + 1)) as u32
}

fn to_u64(v: Vec<i32>) -> Vec<u64> {
    v.into_iter()
        .map(|x| (shift_i32_to_u32(x) as u64) * (i32::MAX as u64))
        .collect()
}

fn to_f128(v: Vec<i32>) -> Vec<F128> {
    v.into_iter().map(F128::new).collect()
}

fn to_string(v: Vec<i32>) -> Vec<FFIString> {
    v.into_iter()
        .map(|x| FFIString::new(format!("{:010}", shift_i32_to_u32(x))))
        .collect()
}

fn to_1k(v: Vec<i32>) -> Vec<FFIOneKibiByte> {
    v.into_iter().map(FFIOneKibiByte::new).collect()
}

fn bench_sort_maybe<T: Ord + Clone, S: Sort>(base: &[T], reps: usize, inner: usize, allow_unsupported: bool) -> Option<f64> {
    let mut buf = base.to_vec();
    S::sort(&mut buf);
    if !buf.windows(2).all(|w| w[0] <= w[1]) {
        if allow_unsupported {
            return None;
        }
        panic!("unsorted for {}", S::name());
    }

    let mut times = Vec::with_capacity(reps);
    for _ in 0..reps {
        let mut total_ns = 0u128;
        for _ in 0..inner {
            buf.clone_from_slice(base);
            let t0 = Instant::now();
            S::sort(&mut buf);
            total_ns += t0.elapsed().as_nanos();
        }
        times.push((total_ns as f64) / ((base.len() * inner) as f64));
    }
    times.sort_by(|a, b| a.partial_cmp(b).unwrap());
    Some(times[reps / 2])
}

fn fmt_opt(v: Option<f64>) -> String {
    match v {
        Some(x) => format!("{:.2}", x),
        None => "—".to_string(),
    }
}

fn run_matrix<T: Ord + Clone>(
    label: &str,
    n: usize,
    reps: usize,
    inner: usize,
    convert: fn(Vec<i32>) -> Vec<T>,
    patterns_list: &[(&str, Vec<i32>)],
) {
    let sys_std_label = if cfg!(target_os = "macos") {
        "libc++ std::sort"
    } else {
        "libstdc++ std::sort"
    };
    println!("\n### {} (n = {})", label, n);
    println!("| Pattern | Laminar v2 | Laminar no-heap | ipnsort | driftsort (std) | glidesort | dmsort | crumsort | pdqsort | {} |", sys_std_label);
    println!("|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|");

    let mut prod = [1.0f64; 9];
    let mut cnt = [0usize; 9];

    for (pname, raw) in patterns_list {
        let base = convert(raw.clone());
        let vals = [
            bench_sort_maybe::<T, unstable::cpp_laminar::SortImpl>(&base, reps, inner, false),
            bench_sort_maybe::<T, unstable::cpp_laminar_no_heap::SortImpl>(&base, reps, inner, false),
            bench_sort_maybe::<T, unstable::rust_ipnsort::SortImpl>(&base, reps, inner, false),
            bench_sort_maybe::<T, stable::rust_std::SortImpl>(&base, reps, inner, false),
            bench_sort_maybe::<T, stable::rust_glidesort::SortImpl>(&base, reps, inner, false),
            bench_sort_maybe::<T, unstable::rust_dmsort::SortImpl>(&base, reps, inner, false),
            bench_sort_maybe::<T, unstable::c_crumsort::SortImpl>(&base, reps, inner, true),
            bench_sort_maybe::<T, unstable::cpp_pdqsort::SortImpl>(&base, reps, inner, true),
            bench_sort_maybe::<T, unstable::cpp_std_sys::SortImpl>(&base, reps, inner, true),
        ];
        for (i, v) in vals.iter().enumerate() {
            if let Some(x) = v {
                prod[i] *= x;
                cnt[i] += 1;
            }
        }

        println!(
            "| `{}` | {} | {} | {} | {} | {} | {} | {} | {} | {} |",
            pname,
            fmt_opt(vals[0]), fmt_opt(vals[1]), fmt_opt(vals[2]),
            fmt_opt(vals[3]), fmt_opt(vals[4]), fmt_opt(vals[5]),
            fmt_opt(vals[6]), fmt_opt(vals[7]), fmt_opt(vals[8]),
        );
    }

    let gm: Vec<Option<f64>> = (0..9)
        .map(|i| if cnt[i] == patterns_list.len() { Some(prod[i].powf(1.0 / (cnt[i] as f64))) } else { None })
        .collect();
    println!(
        "| **Geomean ({})** | **{}** | {} | {} | {} | {} | {} | {} | {} | {} |",
        patterns_list.len(),
        fmt_opt(gm[0]), fmt_opt(gm[1]), fmt_opt(gm[2]),
        fmt_opt(gm[3]), fmt_opt(gm[4]), fmt_opt(gm[5]),
        fmt_opt(gm[6]), fmt_opt(gm[7]), fmt_opt(gm[8]),
    );
}

fn core_patterns(n: usize) -> Vec<(&'static str, Vec<i32>)> {
    vec![
        ("random", patterns::random(n)),
        ("random_z1", patterns::random_zipf(n, 1.0)),
        ("random_d20", patterns::random_uniform(n, 0..20)),
        ("random_s95", patterns::random_sorted(n, 95.0)),
        ("ascending", patterns::ascending(n)),
        ("descending", patterns::descending(n)),
        ("pipe_organ", patterns::pipe_organ(n)),
        ("saw_ascending", patterns::saw_ascending(n, 10)),
    ]
}

fn main() {
    patterns::use_random_seed_each_time();
    // 1. Multi-type benchmarks
    run_matrix("i32", 1_000_000, 7, 1, |v| v, &core_patterns(1_000_000));
    run_matrix("f128 (16 B, expensive cmp)", 100_000, 7, 1, to_f128, &core_patterns(100_000));
    run_matrix("FFIString (heap-backed string, generic path)", 100_000, 5, 1, to_string, &core_patterns(100_000));
    run_matrix("FFIOneKibiByte (1 KiB struct, generic path)", 10_000, 5, 1, to_1k, &core_patterns(10_000));

    // 2. Size scaling on u64 (n = 100, 1_000, 10_000, 100_000)
    run_matrix("u64 size scaling", 100, 9, 200, to_u64, &core_patterns(100));
    run_matrix("u64 size scaling", 1_000, 9, 30, to_u64, &core_patterns(1_000));
    run_matrix("u64 size scaling", 10_000, 9, 5, to_u64, &core_patterns(10_000));
    run_matrix("u64 size scaling", 100_000, 7, 1, to_u64, &core_patterns(100_000));
}
