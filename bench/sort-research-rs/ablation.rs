use std::time::Instant;

use sort_research_rs::{stable, unstable};
use sort_test_tools::patterns;
use sort_test_tools::Sort;

extern "C" {
    fn laminar_unstable_u64(data: *mut u64, len: usize);
    fn laminar_no_heap_unstable_u64(data: *mut u64, len: usize);
    fn laminar_ablation_strict_u64(data: *mut u64, len: usize);
    fn laminar_ablation_no_runs_u64(data: *mut u64, len: usize);
}

// Standalone pure-Rust implementation of Laminar Sort's lagged-pop outlier-tolerant
// run scanner + Powersort merge stack, delegating every unsorted gap to `ipnsort::sort`.
// This isolates the scanner's value independently of Laminar's quicksort core.
mod ipn_with_laminar_scanner {
    const PREFILTER: usize = 5;
    const TOLERANT_MIN: usize = 8;
    const OUTLIER_DIV: usize = 4;
    const HARD_STOP: usize = 64;
    const FIRST_STRIDE: usize = 64;

    #[derive(Clone, Copy)]
    struct Piece {
        len: usize,
        sorted: bool,
    }

    #[derive(Clone, Copy)]
    struct Run {
        start: usize,
        len: usize,
        sorted: bool,
        pristine: bool,
    }

    #[inline(always)]
    fn breaks(desc: bool, x: u64, y: u64) -> bool {
        if desc { y < x } else { x < y }
    }

    fn scan_chain(a: &mut [u64], i: usize, j: usize, desc: bool) -> (usize, usize) {
        let n = a.len();
        let mut w = j;
        let mut k = j;
        let mut top = j;
        let mut r: usize = 0;
        let mut c: usize = 0;
        let mut prev = a[w - 2];
        let mut tail = a[w - 1];
        while k < n {
            if !breaks(desc, a[k], tail) {
                let x = a[k];
                a[k] = a[w];
                a[w] = x;
                w += 1;
                k += 1;
                r = 0;
                if w > top {
                    top = w;
                    c = 0;
                } else if breaks(desc, prev, x) {
                    c = 0;
                }
                prev = tail;
                tail = x;
                continue;
            }
            let x = a[k];
            let mut evict = !breaks(desc, x, prev);
            if !evict && r != 0 && w - i > 2 {
                w -= 1;
                tail = prev;
                prev = a[w - 2];
                evict = !breaks(desc, x, prev);
            }
            if evict {
                a[w - 1] = x;
                a[k] = tail;
                tail = x;
                r = 0;
            } else {
                r += 1;
            }
            k += 1;
            c += 1;
            if k - w > (w - i) / OUTLIER_DIV || c == HARD_STOP {
                let undo = if r > 1 { r - 1 } else { 0 };
                return ((w + undo).min(k - r), k - r);
            }
        }
        (w, n)
    }

    fn extend(a: &[u64], mut j: usize, desc: bool) -> usize {
        let n = a.len();
        while n - j >= 8 {
            let mut broken = false;
            for t in 0..8 {
                broken |= breaks(desc, a[j + t], a[j + t - 1]);
            }
            if broken {
                break;
            }
            j += 8;
        }
        while j < n && !breaks(desc, a[j], a[j - 1]) {
            j += 1;
        }
        j
    }

    fn probe(a: &mut [u64], p: usize) -> (usize, usize, bool) {
        let n = a.len();
        let mut down = 0u32;
        let mut up = 0u32;
        for t in 0..(PREFILTER - 1) {
            down += (a[p + t + 1] < a[p + t]) as u32;
            up += (a[p + t] < a[p + t + 1]) as u32;
        }
        if down != 0 && up != 0 {
            return (p, p, false);
        }
        let mut desc = down != 0;
        let mut j = p + PREFILTER;
        if !desc {
            j = extend(a, j, false);
            if j < n && !(a[p] < a[j - 1]) {
                desc = true;
                j += 1;
            }
        }
        if desc {
            j = extend(a, j, true);
        }
        if j < n && j - p >= TOLERANT_MIN {
            let (w, end) = scan_chain(a, p, j, desc);
            return (w, end, desc);
        }
        (j, j, desc)
    }

    fn merge_power(a: usize, b: usize, n: usize) -> u8 {
        let n128 = n as u128;
        let qa = ((a as u128) << 63) / n128;
        let qb = ((b as u128) << 63) / n128;
        (qa ^ qb).leading_zeros() as u8
    }

    fn merge_two(a: &mut [u64], mid: usize, scratch: &mut Vec<u64>) {
        let n = a.len();
        let nl = mid;
        let nr = n - mid;
        if nl == 0 || nr == 0 || a[mid - 1] <= a[mid] {
            return;
        }
        if a[n - 1] < a[0] {
            a.rotate_left(mid);
            return;
        }
        // Narrow merge bounds via binary search.
        let lo = a[..mid].partition_point(|&x| x <= a[mid]);
        let hi_rel = a[mid..].partition_point(|&x| x < a[mid - 1]);
        let sub = &mut a[lo..mid + hi_rel];
        let m = mid - lo;
        let rlen = hi_rel;
        if m <= rlen {
            scratch.clear();
            scratch.extend_from_slice(&sub[..m]);
            let mut l = 0;
            let mut r = m;
            let mut out = 0;
            let total = sub.len();
            if m * 4 <= rlen {
                // Sparse galloping merge.
                while l < m && r < total {
                    let key = scratch[l];
                    let mut hi = r;
                    let mut stride = 1usize;
                    while hi + stride <= total && sub[hi + stride - 1] < key {
                        hi += stride;
                        stride *= 2;
                    }
                    let end = (hi + stride - 1).min(total);
                    let pos = hi + sub[hi..end].partition_point(|&x| x < key);
                    sub.copy_within(r..pos, out);
                    out += pos - r;
                    r = pos;
                    sub[out] = key;
                    out += 1;
                    l += 1;
                }
            } else {
                while l < m && r < total {
                    if sub[r] < scratch[l] {
                        sub[out] = sub[r];
                        r += 1;
                    } else {
                        sub[out] = scratch[l];
                        l += 1;
                    }
                    out += 1;
                }
            }
            if l < m {
                sub[out..out + (m - l)].copy_from_slice(&scratch[l..m]);
            }
        } else {
            scratch.clear();
            scratch.extend_from_slice(&sub[m..]);
            let mut l = m;
            let mut r = rlen;
            let mut out = sub.len();
            if rlen * 4 <= m {
                while r > 0 && l > 0 {
                    let key = scratch[r - 1];
                    let mut lo = l;
                    let mut stride = 1usize;
                    while lo >= stride && key < sub[lo - stride] {
                        lo -= stride;
                        stride *= 2;
                    }
                    let start = lo.saturating_sub(stride - 1);
                    let pos = start + sub[start..lo].partition_point(|&x| x <= key);
                    let moved = l - pos;
                    out -= moved;
                    sub.copy_within(pos..l, out);
                    l = pos;
                    out -= 1;
                    sub[out] = key;
                    r -= 1;
                }
            } else {
                while r > 0 && l > 0 {
                    out -= 1;
                    if scratch[r - 1] < sub[l - 1] {
                        l -= 1;
                        sub[out] = sub[l];
                    } else {
                        r -= 1;
                        sub[out] = scratch[r];
                    }
                }
            }
            if r > 0 {
                sub[..r].copy_from_slice(&scratch[..r]);
            }
        }
    }

    pub fn sort(a: &mut [u64]) {
        let n = a.len();
        if n <= 64 {
            ipnsort::sort(a);
            return;
        }
        let cbrt = (n as f64).cbrt() as usize;
        let min_run = (cbrt / 2).max(16);
        let max_stride = (n / 32).max(FIRST_STRIDE);
        let mut stride = FIRST_STRIDE;

        let mut queue = [Piece { len: 0, sorted: false }; 3];
        let mut qhead = 0usize;
        let mut qcount = 0usize;

        let mut stack = [Run { start: 0, len: 0, sorted: false, pristine: false }; 80];
        let mut power = [0u8; 80];
        let mut sp = 0usize;
        let mut idx = 0usize;
        let mut prev = Run { start: 0, len: 0, sorted: true, pristine: false };
        let mut scratch = Vec::new();

        loop {
            let next;
            let desired;
            if idx < n {
                let piece = if qhead < qcount {
                    let p = queue[qhead];
                    qhead += 1;
                    p
                } else {
                    qhead = 0;
                    qcount = 0;
                    let rem = n - idx;
                    let mut skipped = 0usize;
                    let mut found = None;
                    while rem - skipped >= min_run.max(PREFILTER) {
                        let p = idx + skipped;
                        let (chain_end, end, desc) = probe(a, p);
                        if chain_end - p >= min_run {
                            if desc {
                                a[p..chain_end].reverse();
                            }
                            stride = FIRST_STRIDE;
                            if skipped != 0 {
                                queue[qcount] = Piece { len: skipped, sorted: false };
                                qcount += 1;
                            }
                            queue[qcount] = Piece { len: chain_end - p, sorted: true };
                            qcount += 1;
                            if end != chain_end {
                                queue[qcount] = Piece { len: end - chain_end, sorted: false };
                                qcount += 1;
                            }
                            let first = queue[0];
                            qhead = 1;
                            found = Some(first);
                            break;
                        }
                        skipped += stride.max(end - p);
                        stride = (stride * 2).min(max_stride);
                        if skipped >= rem {
                            break;
                        }
                        if skipped >= max_stride {
                            found = Some(Piece { len: skipped, sorted: false });
                            break;
                        }
                    }
                    found.unwrap_or(Piece { len: rem, sorted: false })
                };
                next = Run { start: idx, len: piece.len, sorted: piece.sorted, pristine: piece.sorted };
                desired = merge_power(prev.start + idx, 2 * idx + piece.len, n);
            } else {
                next = Run { start: n, len: 0, sorted: true, pristine: false };
                desired = 0;
            }

            while sp > 1 && power[sp - 1] >= desired {
                let b = stack[sp - 1];
                let mut r = stack[sp - 2];
                sp -= 2;
                let total = r.len + b.len;
                let mut r_sorted = r.sorted;
                let mut b_sorted = b.sorted;
                if !r_sorted && !b_sorted {
                    r.len = total;
                    r.pristine = false;
                } else {
                    if !r_sorted {
                        ipnsort::sort(&mut a[r.start..r.start + r.len]);
                        r_sorted = true;
                    }
                    if !b_sorted {
                        ipnsort::sort(&mut a[b.start..b.start + b.len]);
                        b_sorted = true;
                    }
                    merge_two(&mut a[r.start..r.start + total], r.len, &mut scratch);
                    r.len = total;
                    r.sorted = r_sorted && b_sorted;
                    r.pristine = false;
                }
                stack[sp] = r;
                sp += 1;
            }
            if idx >= n {
                break;
            }
            if sp > 0 && !stack[sp - 1].sorted && !next.sorted {
                stack[sp - 1].len += next.len;
            } else {
                power[sp] = desired;
                stack[sp] = next;
                sp += 1;
            }
            prev = next;
            idx += next.len;
        }
        if sp == 1 && !stack[0].sorted {
            ipnsort::sort(a);
        }
    }
}

fn gen_swaps(n: usize, swap_pct: f64, seed: u64) -> Vec<u64> {
    let mut v: Vec<u64> = (0..n as u64).collect();
    let swaps = ((n as f64) * swap_pct / 100.0) as usize;
    let mut s = seed;
    let mut next = || {
        s = s.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407);
        s ^ (s >> 33)
    };
    for _ in 0..swaps {
        let i = (next() as usize) % n;
        let j = (next() as usize) % n;
        v.swap(i, j);
    }
    v
}

fn gen_overwrites(n: usize, pct: f64, seed: u64) -> Vec<u64> {
    let mut v: Vec<u64> = (0..n as u64).collect();
    let count = ((n as f64) * pct / 100.0) as usize;
    let mut s = seed;
    let mut next = || {
        s = s.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407);
        s ^ (s >> 33)
    };
    for _ in 0..count {
        let i = (next() as usize) % n;
        v[i] = next() % (n as u64);
    }
    v
}

fn to_u64(v: Vec<i32>) -> Vec<u64> {
    v.into_iter()
        .map(|x| ((x as i64 + i32::MAX as i64 + 1) as u64) * (i32::MAX as u64))
        .collect()
}

fn bench_median<F: FnMut(&mut [u64])>(base: &[u64], reps: usize, mut f: F) -> f64 {
    let mut buf = base.to_vec();
    // Warmup
    f(&mut buf);
    assert!(buf.windows(2).all(|w| w[0] <= w[1]), "sort output not sorted!");
    let mut times = Vec::with_capacity(reps);
    for _ in 0..reps {
        buf.copy_from_slice(base);
        let t0 = Instant::now();
        f(&mut buf);
        times.push(t0.elapsed().as_nanos() as f64 / (base.len() as f64));
    }
    times.sort_by(|a, b| a.partial_cmp(b).unwrap());
    times[reps / 2]
}

fn main() {
    let n = 1_000_000usize;
    let reps = 9usize;
    let datasets: Vec<(&str, Vec<u64>)> = vec![
        ("random", to_u64(patterns::random(n))),
        ("random_s95", to_u64(patterns::random_sorted(n, 95.0))),
        ("random_s99", to_u64(patterns::random_sorted(n, 99.0))),
        ("swaps_1pct", gen_swaps(n, 1.0, 0x1234_5678)),
        ("overwrites_1pct", gen_overwrites(n, 1.0, 0x2345_6789)),
        ("overwrites_5pct", gen_overwrites(n, 5.0, 0x3456_789a)),
        ("random_m50", to_u64(patterns::random_merge(n, 50.0))),
        ("pipe_organ", to_u64(patterns::pipe_organ(n))),
        ("saw_ascending", to_u64(patterns::saw_ascending(n, 10))),
    ];

    println!("| Pattern | Laminar v2 | Strict runs only | Scanner off | Laminar no-heap | ipnsort | ipnsort + Lam. scanner | dmsort | driftsort (std) | glidesort |");
    println!("|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|");

    let mut prod = [1.0f64; 9];
    let mut cnt = 0usize;

    for (name, data) in &datasets {
        let t_full = bench_median(data, reps, |s| unsafe { laminar_unstable_u64(s.as_mut_ptr(), s.len()) });
        let t_strict = bench_median(data, reps, |s| unsafe { laminar_ablation_strict_u64(s.as_mut_ptr(), s.len()) });
        let t_noruns = bench_median(data, reps, |s| unsafe { laminar_ablation_no_runs_u64(s.as_mut_ptr(), s.len()) });
        let t_noheap = bench_median(data, reps, |s| unsafe { laminar_no_heap_unstable_u64(s.as_mut_ptr(), s.len()) });
        let t_ipn = bench_median(data, reps, |s| unstable::rust_ipnsort::SortImpl::sort(s));
        let t_ipn_lam = bench_median(data, reps, |s| ipn_with_laminar_scanner::sort(s));
        let t_dm = bench_median(data, reps, |s| unstable::rust_dmsort::SortImpl::sort(s));
        let t_drift = bench_median(data, reps, |s| stable::rust_std::SortImpl::sort(s));
        let t_glide = bench_median(data, reps, |s| stable::rust_glidesort::SortImpl::sort(s));

        let vals = [t_full, t_strict, t_noruns, t_noheap, t_ipn, t_ipn_lam, t_dm, t_drift, t_glide];
        for (i, &v) in vals.iter().enumerate() {
            prod[i] *= v;
        }
        cnt += 1;

        println!(
            "| `{}` | {:.2} | {:.2} | {:.2} | {:.2} | {:.2} | {:.2} | {:.2} | {:.2} | {:.2} |",
            name, t_full, t_strict, t_noruns, t_noheap, t_ipn, t_ipn_lam, t_dm, t_drift, t_glide
        );
    }

    let gm: Vec<f64> = prod.iter().map(|p| p.powf(1.0 / (cnt as f64))).collect();
    println!(
        "| **Geomean ({})** | **{:.2}** | {:.2} | {:.2} | {:.2} | {:.2} | **{:.2}** | {:.2} | {:.2} | {:.2} |",
        cnt, gm[0], gm[1], gm[2], gm[3], gm[4], gm[5], gm[6], gm[7], gm[8]
    );
}
