# Laminar sort — algorithm specification

**Companions:** [theory.md](theory.md) (mathematical model and proofs), [verify_networks.py](../verify/verify_networks.py) and [verify_spec.py](../verify/verify_spec.py) (exhaustive kernel verification), and [`cpp/`](../cpp/) (canonical C++20 implementation, tests, and benchmarks).

This document is normative. Pseudocode uses 0-based indices and half-open ranges `a[lo..hi)`. `less(x, y)` is the user's strict weak order. `lg` is log₂.

---

## 1. Interface and contract

```cpp
namespace laminar {
template <std::random_access_iterator It, class Less = std::less<>>
    requires std::permutable<It>
void sort(It first, It last, Less less = {});

template <std::random_access_iterator It, class Less = std::less<>>
    requires std::permutable<It>
void sort(It first, It last, Less less, uint64_t seed);

// The same two overloads with SCRATCH_DIV = 0: never allocates.
void sort_no_heap(It first, It last, Less less = {} /*, uint64_t seed */);
}
```

- **Result.** `[first, last)` is a permutation of its former content and `!less(a[i+1], a[i])` for all i. The sort is **not stable**.
- **Time.**
  - *Worst case:* $O(n \log n)$ comparisons and moves (at most $32\,n\lg n + O(n)$ comparisons; $14.4\,n\lg n + O(n)$ on the fast path by the potential bound of theory T3.8).
  - *Run adaptivity:* with scratch, $O(n + n\lg r)$ time and comparisons for $r$ maximal weakly monotone runs.
  - *Expected comparisons* (over independent uniform pivot samples): $n\lg n + O(n)$ on random input, and $O(n(1 + \min(H, \lg r)))$ for key entropy $H$ (enabled by two-sided galloping in merge).
  - *Expected time / moves* (over independent uniform pivot samples): $O(n(1 + \min\{\lg r,\, H + H_p\}))$ with scratch, where $H_p$ is the entropy of scanner-piece lengths. The quicksort core separately satisfies $O(n(1 + H))$ expected comparisons and moves. *(The whole-sort entropy bound applies to comparisons only: merging $r$ multi-run binary inputs can still move $\Theta(n \lg r)$ elements even when $H = 1$.)*
  - *Single runs ($n > T_{\text{SMALL}}$):* $n + 3$ comparisons on sorted, all-equal, and strict-prefix-descending inputs; $n + 4$ on a plateau longer than 5 followed by a strict descent, and at most $n + 4$ on general weakly descending inputs starting with such a plateau (an implementation that scans pairs in blocks may add $O(1)$ comparisons per run in the last case only; §11).
- **Space.** $O(\log n)$ stack. At most $\lfloor n/2 \rfloor$ elements of heap scratch, requested lazily and only when two sorted runs must be merged. If the request fails the sort still completes in $O(n \log n)$. With `SCRATCH_DIV = 0` it never allocates on the heap and uses a bounded stack buffer for co-rank merging: 512 elements on the fast path (at most 8 KiB), and on the generic path 16 KiB worth of elements, clamped to between 4 and 512, with no buffer at all for an element larger than 4096 bytes (§8.6).
- **Iterators.** Random-access and `std::permutable`. Contiguous iterators are sorted through raw pointers. Every other iterator, including one whose `reference` is a proxy object, is accessed only through `operator[]`, `std::ranges::iter_move` and `std::ranges::iter_swap`; the comparator is then called with lvalues of the value type and with whatever `operator[]` returns. A range of fewer than two elements is left untouched. A range of $2^{62}$ or more elements is refused with `std::length_error` before any element is touched (the driver's run powers need $n < 2^{62}$).
- **Requirements on `less`.** A strict weak order that does not mutate elements. If it is inconsistent, or if it throws, the array still holds a permutation of the input and no out-of-bounds access occurs (§9.2).
- **Requirements on the element type.** The permutation guarantee assumes that moving and swapping elements does not throw. If a move does throw, nothing is leaked and no memory is corrupted, but the range may be left holding moved-from elements; and if the move throws from inside an unwind guard while a comparator exception is already propagating, `std::terminate` is called (§9.2). A sort whose comparator does not throw never moves elements inside a destructor.
- **Floating-point values.** For arbitrary custom comparators, `NaN` violates strict weak ordering: order is unspecified, but termination, memory safety, and permutation preservation still hold. For native IEEE-754 floating-point sorting under the natural order (`std::less`, `std::greater` and their `std::ranges` counterparts, or dedicated numeric entry points), `NaN` values are separated up front using full-element swaps so `NaN` payloads and signed-zero representations (`-0.0` vs `+0.0`) are preserved. **Placement:** the NaNs come *before* all numbers in an ascending sort and *after* all numbers in a descending one, in unspecified relative order. A binary32 or binary64 NaN is recognised by its bit pattern (all exponent bits set, non-zero mantissa), not by `x != x`, so the separation also works in a translation unit compiled under `-ffast-math`, where the compiler may assume that NaNs do not exist; other floating-point formats fall back to `x != x` and carry that caveat. Bytewise element swaps are used only when the iterator's reference type is exactly `T&`; any other iterator swaps through `std::ranges::iter_swap`.
- **Two code paths.** The *fast path* is taken when the element type is trivially copyable, default-constructible, and trivially move-assignable, at most `FAST_MAX_SIZE` bytes, and the iterators are contiguous. Everything in §§3–8 describes the fast path. All other types take the *generic path* (§9.1), which has the same structure and different primitives.

## 2. Constants

All constants are compile-time.

| name | value | meaning | justification |
|---|---|---|---|
| `NET_MAX` | 16 | largest input sorted by one network | values stay in registers; proven minimal networks through 12, best known through 16 |
| `T_SMALL` | 64 (cheap ≤ 16 B) / 32 (expensive comparator) | subarrays of at most this size go to the kernel | 4-network + 3-bimerge leaf saves ~3.5% on random `i64` with cheap comparators; 32 avoids +3% comparisons when comparators are expensive |
| `BETA` | 2 | cost of one pivot sample relative to partitioning one element | sample thresholds $n_h = 2\beta \cdot 3^h / (\varepsilon_h - \varepsilon_{h+1})$ (theory T3.4); measured flat for $\beta \in \{1, 2, 3\}$ |
| `H_TABLE` | 154, 850, 5178, 33294, 219786, 1468736, 9869574 | largest $n$ using $3^1 \dots 3^7$ samples | $\beta \times (77, 425, 2589, 16647, 109893, 734368, 4934787)$; above the table each threshold is the previous one $\times 27/4$ |
| `BAD_DIV` | 8 | a partition is bad if a child exceeds $n - \lfloor n/8 \rfloor$; Rule C fires if fewer than $\lfloor n/8 \rfloor$ elements are below the pivot | shrink factor $7/8$ gives the potential depth bound of theory T3.8 |
| budget | $\lfloor \lg n \rfloor + 1$ | bad partitions allowed on any root-to-leaf path before heapsort | worst case $\le 6.672\,n\lg n + O(n)$ core comparisons (T3.8) |
| `KAPPA` | 3 | melt-rule cost ratio (merge vs quicksort level) | governs pristine-melt only (§7) |
| `L_MIN_RUN(n)` | $\max(32, \min(2\lfloor\sqrt n\rfloor, 256), \lfloor\sqrt n\rfloor/4)$ (with scratch); $\max(32, \lfloor n/16 \rfloor)$ (`SCRATCH_DIV = 0`) | minimum run length the scanner accepts | break-even for multi-chain merge is ~150–250 elements; in no-heap mode caps runs at $\le 16$ for $O(n\log n)$ in-place co-rank merges |
| `L_STRIDE(n)` | $\max(32, \lfloor\sqrt[3]{n}\rfloor^2)$ | exponential probe-stride ceiling on random data | keeps random-input probe count $\le \lceil n/L_{\text{stride}} \rceil + \lg(L_{\text{stride}}/8) + 1 = O(n^{1/3})$ |
| `PRE` | 5 | prefilter width | random window passes with probability $2/5! = 1/60$ for 8 comparisons |
| `M0` | 8 | strict run length that switches tolerance on | $P[\text{reached on random}] = 2/8! < 5\cdot 10^{-5}$ |
| `OUTLIER_DIV` | 2 | outlier budget: stop when `k - w > (w - i) / 2` | lets single-chain scanning survive clustered noise up to 1/4 local bad density (Single-Chain Theorem) |
| hard stop | 32 | consecutive non-progress steps (`c == 32`) ending a tolerant scan | bounds eviction/reject streaks (theory L4.3) |
| `MERGE_CHAINS` | 4 on ARM64 / ≥31-GPR CPUs, 2 on x86-64; **halved (minimum 1) for elements larger than 8 bytes** | parallel lookahead chains in co-rank merge using `min(nl, nr)` scratch | 4 chains saturate ARM64 (~0.45 ns/elem); 2 chains avoid stack spills on 16-GPR x86-64; a two-word element doubles the live registers per chain (12–15 % faster 16-byte merges on ARM64 with half the chains). With one chain in effect (9–16-byte elements on x86-64) the dense merge is the single galloping chain (§8.2) |
| `SPARSE_RATIO` | 24 (cheap ≤ 8 B) / 8 (larger or expensive) | threshold for block-skip sparse merge | avoids binary-search branch mispredictions on moderately noisy runs while preserving $O(K\lg(n/K))$ comparisons |
| `GALLOP_DENSE` / `GALLOP_SPARSE` | 128 / 32 | consecutive outputs from one side before galloping (dense merges / short side of a sparse merge) | restores whole-sort $O(n(1 + \min(H, \lg r)))$ expected comparisons with <4% overhead; `GALLOP = 0` removes every gallop, including those of the sparse merges (ablation only) |
| `SCRATCH_DIV` | 2 | scratch capacity $\lfloor n/2 \rfloor$; 0 = never allocate on heap | every merge (including 4-chain) needs at most $\min(n_l, n_r) \le \lfloor n/2 \rfloor$ scratch |
| `RUN_STACK` | 66 | capacity of the run stack | powers are in $[1, 63]$ and strictly increasing, plus dummy and slack |
| `FAST_MAX_SIZE` | 16 bytes | largest element on the fast path | register-friendly copies and 2× unrolled cyclic Lomuto |
| PRNG | xorshift64, shifts 13, 7, 17 | pivot sample positions (3 disjoint 21-bit draws per word when $n < 2^{16}$) | deterministic length-derived default seed for reproducibility; optional explicit `seed` overload for true randomized expectation |

**Cheap comparator.** Several constants depend on whether a comparison is *cheap*. By default it is when the comparator is a stateless (empty) class and the element type is arithmetic, an enumeration, or trivially copyable of at most 16 bytes that is neither a pointer nor a `std::basic_string_view`: comparing pointers or views means following them, so they take the kernels for expensive comparators even though they are small. The trait (`laminar::is_cheap_comparator<Less, T>`) can be specialised by the comparator's author in either direction.

**Build switches.** `SCRATCH_DIV`, `MERGE_CHAINS` and the ablation switches (`RUNS`, `TOLERANT`, `GALLOP`) are compile-time. An implementation in which they are macros must make their values part of the entity names it instantiates (the C++ header encodes them in the type `laminar::Config` and in an inline namespace), so that translation units built with different values can be linked into one program without violating the one-definition rule.

## 3. Structure

```
sort(a, n)
 ├─ n ≤ T_SMALL ───────────────► small_sort                              (§4)
 └─ otherwise: driver                                                    (§7)
      ├─ scanner: cuts a[0..n) into pieces, left to right                (§6)
      │     S piece = sorted ascending run (after in-place reversal)
      │     U piece = unsorted window
      ├─ run stack with Powersort powers; logical merges:
      │     U + U  → concatenate (no work)
      │     S + U  → melt S into U, or quicksort U and merge
      │     S + S  → merge_adjacent                                      (§8)
      └─ a remaining U run → quicksort_top                               (§5)
quicksort_top ─► quicksort (pseudomedian pivot, cyclic Lomuto, Rules A and C,
                 budget → heapsort, leaves → small_sort)
```

On input without long runs the scanner emits only U pieces, they concatenate into one run covering the whole array, and the sort is a single `quicksort_top` call: no merge, no allocation.

## 4. Small-sort kernels

### 4.1 Comparator

```
CE(i, j):                        # i < j; afterwards x[i] ≤ x[j]
    c  = less(x[j], x[i])
    lo = c ? x[j] : x[i]
    hi = c ? x[i] : x[j]
    x[i] = lo;  x[j] = hi
```

Both selects must compile to conditional moves (check the assembly: no branch on `c`). The elements `x0 … x(n−1)` live in `n` local scalar variables that the compiler keeps in registers (not a local array copied with `memcpy`, which can stall store-to-load forwarding on x86-64).

```
net_sort(src, dst, n):           # 0 ≤ n ≤ 16; src == dst is allowed
    n == 0: return
    n == 1: dst[0] = src[0]; return
    load src[0..n) into local scalars x0..x(n-1)
    apply the comparators of network n (§4.2), layer by layer, left to right
    store x0..x(n-1) to dst[0..n)
```

Each n has its own straight-line function; `net_sort` dispatches with one `switch`.

### 4.2 Networks for n = 2 … 16

One line per layer. Comparators within a layer touch disjoint positions. Any order of comparators that respects the layer order is equivalent. S = number of comparators, D = number of layers. Every network below was verified on all 2ⁿ binary inputs (0-1 principle) by [verify_networks.py](../verify/verify_networks.py); the listing itself is re-parsed from this file and re-verified by [verify_spec.py](../verify/verify_spec.py).

**n = 2** (S = 1, D = 1)

```
(0,1)
```

**n = 3** (S = 3, D = 3)

```
(0,2)
(0,1)
(1,2)
```

**n = 4** (S = 5, D = 3)

```
(0,2) (1,3)
(0,1) (2,3)
(1,2)
```

**n = 5** (S = 9, D = 5)

```
(0,3) (1,4)
(0,2) (1,3)
(0,1) (2,4)
(1,2) (3,4)
(2,3)
```

**n = 6** (S = 12, D = 5)

```
(0,5) (1,3) (2,4)
(1,2) (3,4)
(0,3) (2,5)
(0,1) (2,3) (4,5)
(1,2) (3,4)
```

**n = 7** (S = 16, D = 6)

```
(0,6) (2,3) (4,5)
(0,2) (1,4) (3,6)
(0,1) (2,5) (3,4)
(1,2) (4,6)
(2,3) (4,5)
(1,2) (3,4) (5,6)
```

**n = 8** (S = 19, D = 6)

```
(0,2) (1,3) (4,6) (5,7)
(0,4) (1,5) (2,6) (3,7)
(0,1) (2,3) (4,5) (6,7)
(2,4) (3,5)
(1,4) (3,6)
(1,2) (3,4) (5,6)
```

**n = 9** (S = 25, D = 7)

```
(0,3) (1,7) (2,5) (4,8)
(0,7) (2,4) (3,8) (5,6)
(0,2) (1,3) (4,5) (7,8)
(1,4) (3,6) (5,7)
(0,1) (2,4) (3,5) (6,8)
(2,3) (4,5) (6,7)
(1,2) (3,4) (5,6)
```

**n = 10** (S = 29, D = 8)

```
(0,8) (1,9) (2,7) (3,5) (4,6)
(0,2) (1,4) (5,8) (7,9)
(0,3) (2,4) (5,7) (6,9)
(0,1) (3,6) (8,9)
(1,5) (2,3) (4,8) (6,7)
(1,2) (3,5) (4,6) (7,8)
(2,3) (4,5) (6,7)
(3,4) (5,6)
```

**n = 11** (S = 35, D = 8)

```
(0,9) (1,6) (2,4) (3,7) (5,8)
(0,1) (3,5) (4,10) (6,9) (7,8)
(1,3) (2,5) (4,7) (8,10)
(0,4) (1,2) (3,7) (5,9) (6,8)
(0,1) (2,6) (4,5) (7,8) (9,10)
(2,4) (3,6) (5,7) (8,9)
(1,2) (3,4) (5,6) (7,8)
(2,3) (4,5) (6,7)
```

**n = 12** (S = 39, D = 9)

```
(0,8) (1,7) (2,6) (3,11) (4,10) (5,9)
(0,1) (2,5) (3,4) (6,9) (7,8) (10,11)
(0,2) (1,6) (5,10) (9,11)
(0,3) (1,2) (4,6) (5,7) (8,11) (9,10)
(1,4) (3,5) (6,8) (7,10)
(1,3) (2,5) (6,9) (8,10)
(2,3) (4,5) (6,7) (8,9)
(4,6) (5,7)
(3,4) (5,6) (7,8)
```

**n = 13** (S = 45, D = 10)

```
(0,12) (1,10) (2,9) (3,7) (5,11) (6,8)
(1,6) (2,3) (4,11) (7,9) (8,10)
(0,4) (1,2) (3,6) (7,8) (9,10) (11,12)
(4,6) (5,9) (8,11) (10,12)
(0,5) (3,8) (4,7) (6,11) (9,10)
(0,1) (2,5) (6,9) (7,8) (10,11)
(1,3) (2,4) (5,6) (9,10)
(1,2) (3,4) (5,7) (6,8)
(2,3) (4,5) (6,7) (8,9)
(3,4) (5,6)
```

**n = 14** (S = 51, D = 10)

```
(0,1) (2,3) (4,5) (6,7) (8,9) (10,11) (12,13)
(0,2) (1,3) (4,8) (5,9) (10,12) (11,13)
(0,4) (1,2) (3,7) (5,8) (6,10) (9,13) (11,12)
(0,6) (1,5) (3,9) (4,10) (7,13) (8,12)
(2,10) (3,11) (4,6) (7,9)
(1,3) (2,8) (5,11) (6,7) (10,12)
(1,4) (2,6) (3,5) (7,11) (8,10) (9,12)
(2,4) (3,6) (5,8) (7,10) (9,11)
(3,4) (5,6) (7,8) (9,10)
(6,7)
```

**n = 15** (S = 56, D = 10)

```
(1,2) (3,10) (4,14) (5,8) (6,13) (7,12) (9,11)
(0,14) (1,5) (2,8) (3,7) (6,9) (10,12) (11,13)
(0,7) (1,6) (2,9) (4,10) (5,11) (8,13) (12,14)
(0,6) (2,4) (3,5) (7,11) (8,10) (9,12) (13,14)
(0,3) (1,2) (4,7) (5,9) (6,8) (10,11) (12,13)
(0,1) (2,3) (4,6) (7,9) (10,12) (11,13)
(1,2) (3,5) (8,10) (11,12)
(3,4) (5,6) (7,8) (9,10)
(2,3) (4,5) (6,7) (8,9) (10,11)
(5,6) (7,8)
```

**n = 16** (S = 60, D = 10)

```
(0,13) (1,12) (2,15) (3,14) (4,8) (5,6) (7,11) (9,10)
(0,5) (1,7) (2,9) (3,4) (6,13) (8,14) (10,15) (11,12)
(0,1) (2,3) (4,5) (6,8) (7,9) (10,11) (12,13) (14,15)
(0,2) (1,3) (4,10) (5,11) (6,7) (8,9) (12,14) (13,15)
(1,2) (3,12) (4,6) (5,7) (8,10) (9,11) (13,14)
(1,4) (2,6) (5,8) (7,10) (9,13) (11,14)
(2,4) (3,6) (9,12) (11,13)
(3,5) (6,8) (7,9) (10,12)
(3,4) (5,6) (7,8) (9,10) (11,12)
(6,7) (8,9)
```

Summary (the "alt" depth-optimal networks are in `verify_networks.py` and are used only by the ablation of §10.5):

| n | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 | 16 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| S | 1 | 3 | 5 | 9 | 12 | 16 | 19 | 25 | 29 | 35 | 39 | 45 | 51 | 56 | 60 |
| D | 1 | 3 | 3 | 5 | 5 | 6 | 6 | 7 | 8 | 8 | 9 | 10 | 10 | 10 | 10 |

### 4.3 Hybrid kernel for 17 ≤ n ≤ 32

```
small_sort(v, n):                # 0 ≤ n ≤ 32
    if n ≤ 16: net_sort(v, v, n); return
    buf: local array of 32 elements
    h = floor(n / 2)
    net_sort(v,     buf,     h)
    net_sort(v + h, buf + h, n - h)
    bimerge(buf, h, n, v)

bimerge(src, h, n, dst):         # src[0..h) and src[h..n) sorted, h = floor(n/2) ≥ 1
    l  = 0;      r  = h          # front cursors
    lr = h - 1;  rr = n - 1      # back cursors
    of = 0;      ob = n - 1      # output cursors
    repeat floor(n / 2) times:
        c  = less(src[r], src[l])                 # front chain: smallest remaining
        dst[of] = c ? src[r] : src[l];   of += 1
        r += c;   l += !c
        c2 = less(src[rr], src[lr])               # back chain: largest remaining
        dst[ob] = c2 ? src[lr] : src[rr];  ob -= 1
        lr -= c2;  rr -= !c2
    if n is odd: dst[of] = (l ≤ lr) ? src[l] : src[r]
```

The two chains are independent and must stay branch-free. Implementations use exclusive (half-open) backward indices (`lr = h`, `rr = n`, `ob = n`, reading `src[lr - 1]` and `src[rr - 1]` and writing `dst[ob - 1]`) so no pointer or index is ever formed before the start of a buffer. All reads are in bounds for any comparator outcome. With a strict weak order the cursors meet (`l == lr` and `r == rr` after the odd element is accounted for); §9.2 makes this check mandatory whenever permutation preservation under inconsistent comparators is required. Each chain has emitted $t$ elements before step $t$, so in exclusive indices $r = h + t - l$ and $rr = n + h - t - lr$: an implementation may keep only `l` and `lr`, and either cursor equality then implies the other.

### 4.4 Extended leaf kernel for 33 ≤ n ≤ 64 (cheap ≤ 16-byte fast path)

When `T_SMALL = 64` (trivially copyable types `≤ 16` bytes with cheap comparators such as arithmetic `<` / `>`):
1. First run a sorted check over the $n - 1$ adjacent pairs, 8 pairs per branch, that stops at the first block containing an inversion; return immediately if there is none. A sorted leaf costs $n - 1$ comparisons, and almost every random one 8 before the kernel starts.
2. Otherwise split `v[0..n)` into four quarters of sizes $q_0, q_1, q_2, q_3 \le 16$, sort each quarter with `net_sort` into a 64-element local buffer `buf`, merge `(q_0, q_1)` and `(q_2, q_3)` into `buf2` using two interleaved `bimerge` passes, and perform one final `bimerge` from `buf2` back into `v` (with the mandatory cursor-consistency check restoring `v` from `buf2` if violated). For expensive comparators, keep `T_SMALL = 32`.

Exact comparison counts (any input): S(n) for n ≤ 16 and S(⌊n/2⌋) + S(⌈n/2⌉) + 2·⌊n/2⌋ for 17 ≤ n ≤ 32:

| n | halves | comparisons | ⌈lg n!⌉ | best known network size |
|---|---|---|---|---|
| 17 | 8 + 9 | 60 | 49 | 71 |
| 18 | 9 + 9 | 68 | 53 | 77 |
| 19 | 9 + 10 | 72 | 57 | 85 |
| 20 | 10 + 10 | 78 | 62 | 91 |
| 21 | 10 + 11 | 84 | 66 | 99 |
| 22 | 11 + 11 | 92 | 70 | 106 |
| 23 | 11 + 12 | 96 | 75 | 114 |
| 24 | 12 + 12 | 102 | 80 | 120 |
| 25 | 12 + 13 | 108 | 84 | 130 |
| 26 | 13 + 13 | 116 | 89 | 138 |
| 27 | 13 + 14 | 122 | 94 | 147 |
| 28 | 14 + 14 | 130 | 98 | 155 |
| 29 | 14 + 15 | 135 | 103 | 164 |
| 30 | 15 + 15 | 142 | 108 | 172 |
| 31 | 15 + 16 | 146 | 113 | 180 |
| 32 | 16 + 16 | 152 | 118 | 185 |

## 5. Quicksort core

### 5.1 PRNG

```
struct Rng { s: u64 }
next():    s ^= s << 13;  s ^= s >> 7;  s ^= s << 17;  return s          # all mod 2^64
below(n):  return high 64 bits of the 128-bit product next() * n          # in [0, n)
```

When $n < 2^{16}$, `pseudomedian` at `h == 1` may extract three independent indices from one 64-bit word using disjoint 21-bit slices: `a = ((x >> 43) * n) >> 21`, `b = (((x >> 22) & ((1<<21)-1)) * n) >> 21`, `c = (((x >> 1) & ((1<<21)-1)) * n) >> 21`.

### 5.2 Pivot selection

```
med3(v, a, b, c) -> index:                       # 0 comparisons if two indices coincide, else 3 (no branch)
    if a == b or a == c: return a
    if b == c: return b
    ab = less(v[a], v[b]);  bc = less(v[b], v[c]);  ac = less(v[a], v[c])
    return (ab == bc) ? b : ((ab == ac) ? c : a)

pseudomedian(v, n, h, rng) -> index:             # h ≥ 1; uses 3^h samples, at most 1.5·(3^h − 1) comparisons
    if h == 1:
        a = rng.below(n);  b = rng.below(n);  c = rng.below(n)      # in this order
        return med3(v, a, b, c)
    a = pseudomedian(v, n, h - 1, rng)
    b = pseudomedian(v, n, h - 1, rng)
    c = pseudomedian(v, n, h - 1, rng)
    return med3(v, a, b, c)

sample_height(n) -> h:
    H_TABLE = [154, 850, 5178, 33294, 219786, 1468736, 9869574]
    h = 1
    for t in H_TABLE:
        if n ≤ t: return h
        h += 1
    t = 9869574                                   # here h == 8
    loop:
        if t > floor((2^64 − 1) / 27): return h
        t = floor(t / 4) * 27
        if n ≤ t: return h
        h += 1
```

Sample positions are independent and may coincide; this is intended (theory T3.1 holds exactly for sampling with replacement).

### 5.3 Partition primitive: cyclic Lomuto

```
partition(v, n, pred) -> k:      # rearranges v[0..n) so that pred holds exactly on v[0..k)
    if n == 0: return 0
    tmp = v[0];  gap = 0;  lt = 0
    for r in 1 .. n-1:
        c = pred(v[r])
        v[gap] = v[lt]
        v[lt]  = v[r]
        gap = r
        lt += c
    c = pred(tmp)
    v[gap] = v[lt]
    v[lt]  = tmp
    lt += c
    return lt
```

The loop body has no data-dependent branch: one predicate, two unconditional stores, one add. For trivially copyable elements of at most 16 bytes, implementations may unroll the loop 2×; to preserve exception safety when the second predicate throws, `gap` MUST be updated to `r` before invoking the second predicate so the unwind guard writes `tmp` into the live hole. Invariant before the iteration for r: `pred` holds on v[0..lt), fails on v[lt..gap), position `gap` is a hole, v[gap+1..n) is unread, and `tmp` holds the missing element. `pred` is evaluated exactly once per element.

### 5.4 Main loop

```
quicksort_top(v, n):
    if n < 2: return
    rng = Rng { s = (n * 0x9E3779B97F4A7C15 mod 2^64) | 1 }
    quicksort(v, n, anc = none, budget = floor(lg n) + 1, rng)

quicksort(v, n, anc, budget, rng):
    loop:
        if n ≤ T_SMALL:  small_sort(v, n);  return
        if budget == 0:  heapsort(v, n);    return
        pi     = pseudomedian(v, n, sample_height(n), rng)
        eighth = floor(n / 8)

        if anc ≠ none and !less(*anc, v[pi]):
            # Rule A: the pivot equals the ancestor pivot, so every element is ≥ it. Strip the equals.
            p  = v[pi]                                   # copy
            eq = partition(v, n, x ↦ !less(p, x))
            if n - eq > n - eighth: budget -= 1          # fewer than n/8 stripped: bad
            v += eq;  n -= eq;  anc = none
            continue

        swap(v[0], v[pi]);  p = v[0]                     # copy of the pivot
        lt = partition(v + 1, n - 1, x ↦ less(x, p))
        swap(v[0], v[lt])                                # pivot is final at v[lt]
        nl = lt
        rv = v + lt + 1;  nr = n - 1 - lt;  ranc = address of v[lt]

        if nl < eighth:
            # Rule C: suspiciously few elements below the pivot. Strip the elements equal to it.
            eq = partition(rv, nr, x ↦ !less(p, x))
            rv += eq;  nr -= eq;  ranc = none

        if max(nl, nr) > n - eighth: budget -= 1         # bad partition

        if nl < nr:                                      # recurse on the smaller side
            quicksort(v, nl, anc, budget, rng)
            v = rv;  n = nr;  anc = ranc
        else:
            quicksort(rv, nr, ranc, budget, rng)
            n = nl                                       # v and anc unchanged
```

Notes.

- `anc` is the address of the nearest pivot on whose right side the current subarray lies, or none. It points outside the subarray at a final element, so it stays valid.
- `budget` is passed by value: a bad partition charges both children and all their descendants.
- The recursion depth is at most ⌊lg n⌋ because the recursive call always receives at most half of the elements; the larger side is handled by the loop.
- With a strict weak order, Rule A always strips at least the pivot itself. With an inconsistent comparator `eq` may be 0; the budget then decreases, so the loop still terminates.

### 5.5 Heapsort fallback

```
heapsort(v, n):
    sift(i, m):
        x = v[i]
        loop:
            c = 2*i + 1
            if c ≥ m: break
            if c + 1 < m and less(v[c], v[c+1]): c += 1
            if !less(x, v[c]): break
            v[i] = v[c];  i = c
        v[i] = x
    for i = floor(n/2) - 1 down to 0: sift(i, n)
    for m = n - 1 down to 1: swap(v[0], v[m]); sift(0, m)
```

## 6. Run scanner

### 6.1 Minimum run length and probe stride

```
min_run(n, no_heap):
    if no_heap: return max(32, floor(n / 16))
    s = floor(sqrt(n))                            # exact integer square root
    return max(32, min(2 * s, 256), floor(s / 4))

max_stride(n):
    c = largest integer with c*c*c ≤ n            # exact integer cube root
    return max(32, c * c)
```

### 6.2 Probe and exponential stride

The scanner holds the array `a`, its length `n`, `Lmin = min_run(n, SCRATCH_DIV == 0)`, `Lstride = max_stride(n)`, `pending_u = 0`, and a persistent `stride` initially `8`.

```
next(i) -> (len, sorted):                         # i < n; returns the piece that starts at i
    if pending_u > 0:
        u = pending_u;  pending_u = 0
        return (u, false)
    dl = 0
    while n - i - dl ≥ Lmin:
        (w, end, desc) = probe(i + dl)
        if w - (i + dl) ≥ Lmin:
            stride = 8
            if dl > 0:
                # Defer the accepted S piece (and its outliers) until after the U prefix of length dl
                queue S piece a[i+dl .. w) (reversed if desc) and pending_u = end - w
                return (dl, false)
            if desc: reverse a[i .. w)
            pending_u = end - w
            return (w - i, true)
        dl += max(stride, end - (i + dl))
        stride = min(2 * stride, Lstride)
        if dl ≥ Lstride:
            return (min(dl, n - i), false)
    return (n - i, false)

probe(p) -> (w, end, desc):
    # 1. prefilter: 8 comparisons, branch-free
    d = 0;  u = 0
    for j in 0 .. PRE-2:
        d += less(a[p+j+1], a[p+j])               # strict descents
        u += less(a[p+j],   a[p+j+1])             # strict ascents
    if d ≠ 0 and u ≠ 0: return (p, p, false)
    desc = (d ≠ 0)

    # 2. strict extension: the maximal weakly monotone run a[p..j)
    j = p + PRE
    if !desc:
        while j < n and !less(a[j], a[j-1]): j += 1
        if j < n and !less(a[p], a[j-1]):         # a[p..j) is a plateau and a[j] < a[j-1]
            desc = true;  j += 1
    if desc:
        while j < n and !less(a[j-1], a[j]): j += 1

    # 3. tolerant extension
    w = j;  end = j
    if j < n and j - p ≥ M0: (w, end) = scan_chain(p, j, desc)
    return (w, end, desc)
```

In the pseudocode the strict extension compares every pair once. An implementation may test several pairs per branch (the C++ fast path with a cheap comparator tests 8), but then the plateau case needs care: when the prefilter saw neither an ascent nor a descent, the block in which the plateau ends must not be compared a second time, or a single weakly descending run that begins with a plateau costs more than $n + 4$. The C++ implementation scans a plateau in blocks of 32 pairs, keeps the 32 outcomes in a bit mask, and takes from it both the position of the first descent and the number of strict descents that follow it in the block, so that a plateau followed by a strict descent costs exactly $n + 4$ comparisons with every comparator (§10.1, test 5).

A descending run is *weakly* descending; reversing it is legitimate because the sort is unstable. A failed probe leaves `a[p..end)` permuted (the chain is compacted to the front), which is harmless inside a U piece. On random input the exponential stride reaches `Lstride ≈ n^(2/3)` in $O(\lg n)$ steps, so total probes are at most $\lceil n/L_{\text{stride}} \rceil + \lg(L_{\text{stride}}/8) + 1 = O(n^{1/3})$.

### 6.3 Tolerant extension (lagged-pop chain scanner)

`follows(x, y)` means `!less(x, y)` for ascending and `!less(y, x)` for descending; `strictly_beyond(x, y)` means `less(y, x)` for ascending and `less(x, y)` for descending.

```
scan_chain(i, j, desc) -> (w, end):               # a[i..j) is a strict run, j - i ≥ 8
    w = j;  k = j;  top = j;  r = 0;  c = 0
    tail = a[w-1];  prev = a[w-2]                 # copies in registers (references on generic path)
    while k < n:
        x = a[k]
        if follows(x, tail):                      # ACCEPT: x extends the chain
            if w ≠ k: swap(a[w], a[k])
            w += 1;  k += 1;  r = 0
            if w > top: top = w;  c = 0           # progress: new longest chain
            elif strictly_beyond(x, tail): c = 0  # progress: strictly beyond previous end
            prev = tail;  tail = x
            continue
        if r > 0 and !follows(x, prev) and w - i > 2:
            # LAGGED POP: from the 2nd consecutive reject, peel one poisoned chain top
            w -= 1;  tail = prev;  prev = a[w-2]
        if follows(x, prev):                      # EVICT: x replaces chain end
            a[k] = tail;  a[w-1] = x;  tail = x;  r = 0
        else:                                     # REJECT: x stays in place
            r += 1
        k += 1;  c += 1
        if (k - w) > (w - i) / 2 or c == 32:
            # Undo any lagged pops performed during this trailing reject streak
            undo = (r > 1) ? (r - 1) : 0
            return (min(w + undo, k - r), k - r)
    return (w, n)                                 # chain a[i..w), outliers a[w..end)
```

Invariants of the `while` loop (each holds at the loop head):

1. `a[i..w)` is a weakly monotone chain in direction `desc`, `w - i >= 2`, `tail == a[w-1]`, `prev == a[w-2]`.
2. `a[w..k)` holds the outliers (including any lagged-popped suffix at `a[w..w+undo)` whose elements are still monotone with `a[i..w)`); `a[k..n)` is untouched input.
3. `a[k-r..k)` is untouched rejected input.
4. `a[i..k)` is a permutation of its original content.

**The guard `w - i > 2` never fails** (theory Lemma 4.7), so an implementation may omit it; the C++ fast path does (the test costs 3 % on inputs with 5 % outliers) and the generic path keeps it. *Proof.* Count the steps since the scan began: $A$ accepts, $P$ pops, and $N$ non-accept steps (evictions and rejects), so that $w = j + A - P$ and $k - w = N + P$. A pop happens only in a step that starts with `r > 0`, that is, after at least one reject of the same reject streak, and the popping step is itself a non-accept step; a streak with $q$ pops therefore contains at least $q + 1$ non-accept steps, and $N \ge P + 1$ as soon as $P \ge 1$. Before the first pop, $w - i \ge j - i \ge 8$. Consider a later pop, with $p \ge 1$ pops already made. The step before it was a reject that passed the stop test, so $w - i \ge 2(k - w)$ at the head of the popping step, and there $k - w = N + P \ge 2p + 1$. Hence $w - i \ge 4p + 2 \ge 6$ whenever a pop is about to be made. ∎

**Critical invariant:** `c` is reset ONLY on genuine chain progress (`w > top` or `strictly_beyond(x, tail)`), never on equal-value accepts at a non-record length; otherwise an ascending run followed by a tied descending run (`…9,9,8,8…`) would fail to terminate early. Every element is read at most once (no rescanning), and the scanner uses at most 8 comparisons per element in the worst case. For speed on the fast path, implementations may accept 4 elements per unrolled iteration and evaluate progress resets lazily on the first non-accept.

## 7. Driver

```
struct Run { start, len, sorted: bool, pristine: bool }
# pristine: a sorted run exactly as delivered by the scanner; no quicksort or merge work is invested in it

sort(a, n):
    if n ≤ T_SMALL: small_sort(a, n); return
    scanner = Scanner(a, n, no_heap = (SCRATCH_DIV == 0))
    scratch = Scratch(max_cap = (SCRATCH_DIV == 0) ? 0 : floor(n / SCRATCH_DIV))
    stack: Run[RUN_STACK];  power: u8[RUN_STACK];  sp = 0
    prev = Run(0, 0, sorted = true, pristine = false)          # dummy, never merged
    idx  = 0
    loop:
        next = Run(n, 0, true, false);  desired = 0
        if idx < n:
            (len, srt) = scanner.next(idx)
            next    = Run(idx, len, srt, pristine = srt)
            x       = prev.start + idx            # twice the midpoint of prev (< 2n)
            y       = 2 * idx + len               # twice the midpoint of next (≤ 2n)
            zx      = u64((u128(x) << 62) / n)    # exact scaled midpoint in [0, 2^63)
            zy      = u64((u128(y) << 62) / n)
            desired = count_leading_zeros_64(zx xor zy)
        while sp > 1 and power[sp-1] ≥ desired:
            prev = merge_runs(stack[sp-1], prev)
            sp -= 1
        stack[sp] = prev;  power[sp] = desired
        if idx ≥ n: break
        sp += 1;  idx += next.len;  prev = next
    if !prev.sorted: quicksort_top(a + prev.start, prev.len)
    release scratch

merge_runs(left, right) -> Run:                   # left ends where right starts
    if left.len == 0:  return right
    if right.len == 0: return left
    m   = left.len + right.len
    out = Run(left.start, m, sorted = false, pristine = false)
    if !left.sorted and !right.sorted: return out               # lazy concatenation
    if scratch.failed:                 return out               # defer everything to the final quicksort
    if left.sorted ≠ right.sorted:
        S = the sorted one of (left, right);  U = the other
        if S.pristine and u128(S.len) * (floor(lg m) + 1) < u128(KAPPA) * m:
            return out                                          # melt
        quicksort_top(a + U.start, U.len)
    out.sorted = merge_adjacent(left.start, right.start, right.start + right.len)
    return out
```

Notes.

- Exact 128-bit midpoint scaling `(u128(x) << 62) / n` avoids the overflow/early-collapse bug of approximate `scale * x` for $n > 1.5\cdot 10^9$ and keeps `desired` strictly in $[1, 63]$ for all $n < 2^{62}$.
- `power[k]` is the Powersort power of the boundary between `stack[k]` and the run after it. Powers on the stack increase strictly from bottom to top, so `sp` never exceeds 65.
- The final iteration has `desired = 0`, which collapses the whole stack into `prev`.
- **Only pristine runs melt.** Keeping demotion restricted to runs delivered directly by the scanner ensures every element is quicksorted at most once per generation (simplifying the entropy bound and bounding write amplification).
- If `merge_adjacent` returns false, the two runs stay in place as one unsorted run, `scratch.failed` is set, and all later work is deferred to the final `quicksort_top`.
- In the **no-heap profile (`SCRATCH_DIV == 0`)**, `Lmin = max(32, floor(n/16))` caps the run count at 16, and `merge_adjacent` merges in place using a bounded stack buffer (§8.6) and recursive co-rank half-split block exchanges ($O(n \log n)$ moves guaranteed with zero heap allocation).

## 8. Merging

### 8.1 Scratch

```
struct Scratch { buf = none, cap = 0, max_cap, failed = false }

get(need) -> buffer or none:
    if need ≤ cap: return buf
    if failed or need > max_cap: failed = true; return none
    want = min(max_cap, max(need, 2 * cap))
    free buf;  buf = allocate(want elements, non-throwing)
    if buf == none: cap = 0; failed = true; return none
    cap = want
    return buf
```

The buffer content is dead between merges, so growing does not copy. `failed` is a latch.

### 8.2 `merge_adjacent`

```
merge_adjacent(lo, mid, hi) -> bool:     # a[lo..mid) and a[mid..hi) sorted and non-empty
    if !less(a[mid], a[mid-1]): return true                    # already in order: 1 comparison
    if less(a[hi-1], a[lo]):                                   # right run entirely below left run
        block_rotate(a[lo..hi), mid - lo, scratch);  return true
    # trim: elements already in their final position (bounded binary search; safe under inconsistent less)
    lo = first p in [lo, mid) with less(a[mid], a[p]), or mid
    hi = first p in [mid, hi) with !less(a[p], a[mid-1]), or hi
    nl = mid - lo;  nr = hi - mid
    if nl == 0 or nr == 0: return true                         # guards against inconsistent comparators
    if SCRATCH_DIV == 0:
        merge_inplace_corank(a + lo, nl, nr);  return true
    if nl ≤ nr / SPARSE_RATIO: return sparse_merge_left(lo, mid, nl, nr)
    if nr ≤ nl / SPARSE_RATIO: return sparse_merge_right(lo, mid, nl, nr)
    if min(nl, nr) ≥ 64: return merge_k_chain(lo, mid, nl, nr) # K = effective chain count (§2); K = 1: one galloping chain
    if nl ≤ nr: return merge_forward(lo, mid, nl, nr)
    else:       return merge_backward(lo, mid, nl, nr)
```

`block_rotate` uses scratch (`min(mid - lo, hi - mid)` if available) to rotate in one copy pass, falling back to a 3-reversal in-place rotate if scratch is unavailable. Each buffered merge first calls `scratch.get(min(nl, nr))` and returns `false` without modifying the array if it yields none.

**Every dense merge of 64 or more gallops, whatever the chain count.** The lookahead merges of §8.4 have no galloping escape, so they are reserved for `min(nl, nr) < 64`, where a one-sided stretch is short by construction. When the effective chain count is 1 (16-byte elements on x86-64, or `MERGE_CHAINS = 1`), `merge_k_chain` degenerates to a single chain over the whole merge, with no co-rank search, and keeps its `GALLOP_DENSE` escape. Routing these merges to the lookahead merge instead would cost $\Theta(n)$ comparisons per Powersort level on low-entropy multi-run input and lose the $O(n(1 + \min(H, \lg r)))$ bound of §1.

### 8.3 Multi-chain co-rank merge in `min(nl, nr)` scratch (`merge_k_chain`)

For `nl ≤ nr` (symmetric mirror for `nr < nl`) and $K \ge 1$ effective chains (`MERGE_CHAINS`, halved for elements above 8 bytes; for $K = 1$ the co-rank loop below is empty and one chain runs over the whole merge):

```
merge_k_chain(a, nl, nr, buf):           # nl ≤ nr; uses only nl ≤ floor(n/2) scratch
    copy a[0..nl) to buf[0..nl)
    R = a + nl;  m = nl + nr
    i[0] = 0;  j[0] = 0;  i[K] = nl;  j[K] = nr
    for p in 1 .. K-1:
        h = p * floor(m / K)
        lo = max(h - nr, i[p-1]);  hi = min(h - j[p-1], nl)
        i[p] = first t in [lo, hi) with less(R[h - t - 1], buf[t]), else hi
        j[p] = h - i[p]
    for p in 0 .. K-1:
        # shift each right partition slice R[j[p]..j[p+1]) to a[i[p+1] + j[p] ..)
        memmove(a + i[p+1] + j[p], R + j[p], j[p+1] - j[p])
    # Run K interleaved lookahead chains: chain p merges buf[i[p]..i[p+1]) with
    # a[i[p+1]+j[p] .. i[p+1]+j[p+1]) into a[i[p]+j[p] .. i[p+1]+j[p+1]).
    # If any chain emits GALLOP_DENSE (128) consecutive elements from one side,
    # gallop that chain using exponential + binary search and block copy.
    # Unwind guard: on comparator exception, copy each chain's unmerged buf slice
    # into its remaining output hole.
```

Safety invariant: after taking $x$ left and $y$ right elements in chain $p$, write position is $i_p + j_p + x + y$ and read position in `a` is $i_{p+1} + j_p + y$. Since $i_p + x \le i_{p+1}$, write $\le$ read always holds, and co-rank cuts are monotone for any comparator.

### 8.4 Lookahead merges (base cases `< 64`)

```
merge_forward(lo, mid, nl, nr):          # nl ≤ nr; left run goes to scratch
    buf = scratch.get(nl);  if none: return false
    copy a[lo..mid) to buf[0..nl)
    l = 0;  r = 0;  out = lo
    if nl > 1 and nr > 1:
        x = buf[0];  y = a[mid]
        while l + 1 < nl and r + 1 < nr:
            xn = buf[l+1];  yn = a[mid+r+1]       # both successors loaded before the compare resolves
            c  = less(y, x)
            a[out] = c ? y : x;  out += 1
            x = c ? x : xn
            y = c ? yn : y
            r += c;  l += !c
    while l ≠ nl and r ≠ nr:
        c = less(a[mid+r], buf[l])
        a[out] = c ? a[mid+r] : buf[l];  out += 1
        r += c;  l += !c
    copy buf[l..nl) to a[out..)
    return true

merge_backward(lo, mid, nl, nr):         # nr < nl; right run goes to scratch
    buf = scratch.get(nr);  if none: return false
    copy a[mid..mid+nr) to buf[0..nr)
    l = nl;  r = nr;  out = mid + nr     # counts of elements remaining; out is one past the next slot
    if nl > 1 and nr > 1:
        x = a[lo+l-1];  y = buf[r-1]
        while l > 1 and r > 1:
            xn = a[lo+l-2];  yn = buf[r-2]
            c  = less(y, x)
            out -= 1;  a[out] = c ? x : y
            x = c ? xn : x
            y = c ? y : yn
            l -= c;  r -= !c
    while l ≠ 0 and r ≠ 0:
        c = less(buf[r-1], a[lo+l-1])
        out -= 1;  a[out] = c ? a[lo+l-1] : buf[r-1]
        l -= c;  r -= !c
    copy buf[0..r) to a[lo..lo+r)
    return true
```

In both loops x and y always equal the current heads `buf[l]`, `a[mid+r]` (forward) or `a[lo+l-1]`, `buf[r-1]` (backward). The write cursor never overtakes the unread part of the in-place run: forward, out = lo + l + r < mid + r while l < nl. All selects must be conditional moves.

### 8.5 Block-skip sparse merges (two-sided galloping)

For `nr <= nl / SPARSE_RATIO` (symmetric forward mirror for `nl <= nr / SPARSE_RATIO`):

```
sparse_merge_right(lo, mid, nl, nr):     # nr ≤ nl / SPARSE_RATIO
    buf = scratch.get(nr);  if none: return false
    copy a[mid..mid+nr) to buf[0..nr)
    l = nl;  s = nr;  short_run = 0
    while s > 0:
        x = buf[s - 1]
        if s ≥ 4 and l ≥ 4:
            blocks = 0
            while l ≥ 4 and less(x, a[lo + l - 4]):
                move a[lo + l - 4 .. lo + l) up by s;  l -= 4
                blocks += 1
                if blocks == 8:
                    # gallop backward in a[lo..lo+l) for first p with !less(x, a[lo+p-1])
                    p = gallop_backward(a + lo, l, x)
                    move a[lo + p .. lo + l) up by s;  l = p;  break
            if blocks < 8 and l ≥ 3:
                c = less(x, a[lo+l-3]) + less(x, a[lo+l-2]) + less(x, a[lo+l-1])
                move a[lo + l - c .. lo + l) up by s;  l -= c
            else:
                while l > 0 and less(x, a[lo + l - 1]):
                    a[lo + l - 1 + s] = a[lo + l - 1];  l -= 1
            short_run = (moved_any ? 0 : short_run + 1)
        else:
            # standard backward gallop / element shift for tail s < 4
            ...
        a[lo + l + s - 1] = x;  s -= 1
        if short_run ≥ GALLOP_SPARSE and l > 0 and s > 0:
            # gallop on the short side to emit a block of short elements ≥ a[lo + l - 1]
            q = gallop_backward_short(buf, s, a[lo + l - 1])
            copy buf[q .. s) to a[lo + l + q .. lo + l + s);  s = q;  short_run = 0
    return true
```

On comparator exception, the unwind guard copies the remaining `buf[0..s)` into `a[lo + l .. lo + l + s)`. Both sides gallop (blocks of 4 → exponential/binary search on the long side, and `GALLOP_SPARSE = 32` on the short side), restoring whole-sort $O(n(1 + \min(H, \lg r)))$ expected comparisons.

The generic path (§9.1) has the same two sides in a simpler form: for each element of the short run, one gallop (exponential, then binary search) over the long run and one block move; and after `GALLOP_SPARSE` short elements in a row that moved nothing of the long run, one gallop over the *short* run for the block of its elements that belong in the same gap, moved at once. Without the second gallop a block of $s$ short elements that falls into one gap costs $s$ comparisons at every Powersort level.

With `GALLOP = 0` none of these searches is made: the long side is passed block by block and element by element (the tail loop included), the short side one element at a time, and the generic path uses its linear merges. The result is the same; only the comparison counts differ.

### 8.6 No-heap co-rank merge (`SCRATCH_DIV == 0`)

When `SCRATCH_DIV == 0`, `merge_inplace_corank(a, nl, nr)` uses a stack buffer of `B` elements: if `min(nl, nr) <= B`, merge directly into the stack buffer; otherwise split the output in half at co-rank $t = \lfloor(nl + nr)/2\rfloor$, exchange the middle blocks `a[i..nl)` and `a[nl..nl+j)` in place, and recurse on both halves. Because `Lmin = max(32, floor(n/16))` caps the run count at 16, total moves stay $O(n \log n)$ with zero heap allocation.

`B` is bounded in bytes as well as in elements. On the fast path `B = 512` (elements are at most 16 bytes: 8 KiB). On the generic path `B = clamp(floor(16384 / sizeof(T)), 4, 512)`, that is 16 KiB of stack, and **`B = 0` when `sizeof(T) > 4096`**: such elements get no stack buffer, and their merges are co-rank splits and block exchanges (by swaps) all the way down to single elements. A fixed 512-element buffer would put 512 · `sizeof(T)` bytes on the stack at every level of the recursion, which overflows it for large element types.

## 9. Generic path, robustness, other languages

### 9.1 Generic path (types that are not trivially copyable or exceed `FAST_MAX_SIZE`)

Same driver, scanner, stack, rules and constants; the primitives change as follows. The canonical implementation is `generic_kernel` in [`cpp/include/laminar_sort.hpp`](../cpp/include/laminar_sort.hpp), covered by the tests of §10.1 with `std::string`, move-only and 64-byte element types and with non-contiguous and proxy iterators.

| component | fast path | generic path |
|---|---|---|
| leaf sort | networks and hybrid, n ≤ 64 (cheap ≤ 16 B) / 32 (expensive) | insertion sort by moves, n ≤ `T_SMALL_GENERIC` = 20 |
| partition | cyclic Lomuto, branch-free | crossing-pointer (Hoare-style) partition by swaps, same contract as §5.3 |
| pivot value `p` | copied | referenced in place: swap the pivot to v[0] and partition v[1..n) (for Rule A: strip count = result + 1) |
| scanner `tail`, `prev` | copies in registers | references to a[w−1], a[w−2]; accept and evict become swaps |
| merges | lookahead, conditional moves | classic branching merge by moves with the `GALLOP_DENSE` escape; sparse merges gallop on both sides (§8.5) |
| scratch | raw copies | uninitialised move-construction, destruction after each merge; if a move constructor throws, the elements already built are destroyed |
| no-heap buffer | 512 elements | 16 KiB, 4 to 512 elements; none above 4096 bytes per element (§8.6) |
| element access | raw pointers, `memcpy` | `operator[]`, `std::ranges::iter_move`, `std::ranges::iter_swap`, `std::ranges::rotate` / `reverse` (behind a proxy reference a rotation is three reversals): proxy references work |

### 9.2 Robustness requirements

1. **Permutation under exceptions** (languages with unwinding, assuming non-throwing element moves/relocation). Every place where an element is held outside the array while the comparator runs must restore it via an unwind guard: `partition` (`tmp` → `v[gap]`, updating `gap = r` before the second predicate in 2× unrolled loops), `heapsort.sift` (`x` → `v[i]`), `small_sort` for $n > 16$ (copy `buf[0..n)` back to `v`), `merge_k_chain` (for each chain, copy its remaining `buf` slice into its hole), lookahead merges (`buf[l..nl)` forward / `buf[0..r)` backward), `sparse_merge` (copy remaining short elements into the hole), and generic insertion sort (`tmp` → hole). Networks for $n \le 16$ work on a local copy and write back only on success. The scanner only swaps between comparator calls.
   *Throwing moves are outside this guarantee.* An unwind guard restores elements by moving them; if a restoration move itself throws while an exception is already propagating, the guard suppresses the secondary exception so the original exception propagates without calling `std::terminate`. On the normal path a guard is *completed explicitly* before its scope ends, never by its destructor, so an element move that throws in a sort whose comparator does not throw propagates as an ordinary exception; the range may then hold moved-from elements, but every object is still destroyed exactly once and scratch is released. The scratch copy of a run is built under its own guard, which destroys the elements already constructed if a later move constructor throws.
2. **Inconsistent comparators.** Every loop in §§4–8 stays in bounds and terminates for arbitrary comparator outcomes. All binary searches are implemented directly with bounded loops (not `std::lower_bound` / `std::upper_bound`, which assume partitioned inputs). `bimerge` MUST check after the loop that its exclusive cursors met (`l == lr` and `r == rr` after the odd element), restoring `v` from `buf[0..n)` if violated.
3. **Allocation failure** is not an error (§8.1).
4. **Floating-point safety.** Native float specializations separate `NaN` values up front with full-element swaps (placement and detection: §1) and never synthesize values via independent `min`/`max` selects that could duplicate `-0.0`/`+0.0`. Under custom comparators containing `NaN`, order is unspecified but memory safety and permutation preservation still hold.

5. **Sizes.** Every size computation is checked: a scratch request whose size in bytes does not fit in `size_t` is a failed allocation (it latches `failed` and is never passed to the allocator), and a range length that is not positive or does not fit the index arithmetic is rejected at the entry point (§1).
6. **Name lookup (C++).** Every call of an internal helper with user-typed arguments is qualified (`detail::select(...)`, …). An unqualified call would be subject to argument-dependent lookup, and a function of the same name in the element type's namespace could be chosen instead, silently or with a compile error.

### 9.3 Other standard libraries

- **C++** (`std::sort`): direct fit; the fast path needs contiguous iterators and a trivially copyable value type.
- **Rust** (`slice::sort_unstable_by`): direct fit. In `core` (no allocator) use `SCRATCH_DIV = 0`; in `std` the default. Requirement 9.2(2) is mandatory.
- **Go** (`slices.SortFunc`, `sort.Sort`): unstable and non-allocating today, so use `SCRATCH_DIV = 0`. Branch-free selects depend on the compiler; verify the generated code of `CE`, `partition` and the merges.
- **Java** (`Arrays.sort` on primitives): direct fit for the fast path. Object arrays require stability and are out of scope.
- **Python** (`list.sort`) and **JavaScript** (`Array.prototype.sort`): both are specified as stable, so laminar sort does not apply as a whole. The kernel selection rule, the pivot sample law and the min-run law carry over to a stable design; the tolerant scanner and weakly-descending-run reversal do not, because they reorder equal elements.

### 9.4 Optional extensions (non-normative; evaluate by ablation)

- **E1, four-chain merge.** When scratch for a whole merge is available, split both runs at the co-rank of the median output position (binary search) and merge each half from both ends: four independent chains, measured 0.41–0.46 ns/element against 0.94–0.99 for the lookahead merge. It lowers κ to about 1.3, so `KAPPA` and ℓ(n) must be re-derived (theory §4.4–4.5).
- **E2, sorted-leaf test.** Before `small_sort` on a leaf produced by a Rule A or Rule C round, test `n − 1` adjacent pairs and return if none is inverted. Targets leaves of equal keys (theory §7, item 1).
- **E3, deeper backtracking** for clustered outliers (theory §7, item 5).

## 10. Verification and benchmark plan

### 10.1 Correctness tests

Reference: `std::sort` on a copy; compare element-wise. Run every test at `-O3` and at `-O1 -fsanitize=address,undefined`.

1. **Kernels.** (a) `python3 verify/verify_networks.py` and `python3 verify/verify_spec.py docs/spec.md` (`make verify`) print `ALL VERIFIED`. (b) In C++: all permutations for n ≤ 9; all inputs over {0, 1, 2} for n ≤ 12; 10⁵ random inputs with and without duplicates for every n ≤ 32. (c) A counting comparator sees exactly the number of comparisons in §4.3 for every n ≤ 32 and every input.
2. **Whole sort, small.** Every n from 0 to 300 × the 24 generators of §10.2 × 3 seeds.
3. **Whole sort, medium and large.** 400 random lengths in [300, 20300) × 24 generators; n ∈ {65536, 100000, 10⁶, 2²⁰ + 1, 3·10⁶ + 1} × 24 generators.
4. **Types and comparators.** u64; u32; f64 without NaN under `std::greater`; a 16-byte `{key, payload}` record with `payload = f(key)` checked after sorting (permutation check); a 64-byte record; `std::string` and a move-only type (generic path); an opaque function-pointer comparator.
5. **Exact comparison counts** (counting comparator, $n > T_{\text{SMALL}}$, i.e. $n \ge 65$ for cheap fast-path comparators and $n \ge 33$ otherwise): sorted, reversed, all-equal and `rev_dups` inputs cost exactly **n + 3** comparisons, and a plateau of more than 5 elements followed by a strict descent exactly **n + 4**, with stateful and with stateless (cheap) comparators. Reference values at n = 10⁶ (prototype, seed 99): rotated n + 47; organ pipe 2.000·n; `sawtooth_8` 4.001·n; `swaps_sqrt` 1.057·n; `swaps_1pct` 2.289·n; random 20.555·n = 1.031·n·lg n. An implementation that follows the pseudocode and the PRNG exactly reproduces these; in any case random input must stay below 1.05·n·lg n for n ≥ 10⁵.
6. **Worst case.** McIlroy's adaptive adversary against (a) `laminar::sort` and (b) `quicksort_top` alone, n = 10², …, 10⁶; then replay the frozen killer input with a plain comparator. Require a sorted result and at most **16·n·lg n** comparisons (bound 15.2; prototype 3.15–3.79 for (b), 0.05–0.16 for (a)). Also the `med3_killer` input (prototype: 11.3·n comparisons at 10⁶).
7. **Fallback path.** Build with the pivot forced to index 0 and call `quicksort_top` on sorted, reversed and organ-pipe inputs: the result is sorted, the instrumented heapsort is entered, and the recursion depth never exceeds ⌊lg n⌋.
8. **Stack bounds.** Instrument recursion depth (≤ ⌊lg n⌋) and run-stack height (≤ 65) over tests 2, 3 and 6.
9. **Scratch.** Repeat tests 2 and 3 with `SCRATCH_DIV = 0` and `SCRATCH_DIV = 64`, and with an allocator that fails the k-th request for k = 1, 2, 3. The peak scratch never exceeds ⌊n/2⌋ elements; random input performs no allocation.
10. **Scanner structure** (n = 10⁶, generator seed 4242, pieces as returned by `next`): `sorted`, `reverse`, `all_equal`: one S piece of n; `organ_pipe`: S 500001, U 1, S 499998; `sawtooth_8`: eight S pieces of 125000; `random`: 100 U pieces of 10000; `swaps_1pct`: S 980181, U 19819; `sorted_tail5`: S 950000 and five U pieces of 10000. For every generator: pieces tile the array, every S piece is sorted, the multiset is unchanged.
11. **Robustness** (§9.2). A comparator that throws at its k-th call, for every k up to the total on inputs of n ≤ 200: the array is a permutation afterwards. A comparator returning random bits, and one returning always true: termination, no sanitizer report, and a permutation when check 9.2(2) is enabled.
12. **Differential fuzzing** against `std::sort` with structured inputs (concatenations of runs, plateaus, outliers) for at least 10⁸ elements in total.

Status: [`cpp/tests/test_laminar.cpp`](../cpp/tests/test_laminar.cpp) implements all twelve categories and runs at `-O3` (`make test-cpp`) and under ASan + UBSan (`make test-cpp-asan`). Beyond the list above it checks: the merge kernels called directly, with a comparator that throws at every comparison in turn and with comparators that are not strict weak orders (§9.2); whole-sort comparison counts on low-entropy multi-run input for every dense and sparse merge path, including one effective chain and the generic path (§8.2, §8.5); element types whose moves throw (§9.2); non-contiguous and proxy iterators (§1); a hostile namespace that defines functions named like the internal helpers (§9.2, item 6); two translation units built with different switches linked into one program (§2); the C ABI of `cpp/ffi` from strict C99; and NaN placement in a translation unit built with `-ffast-math`.

### 10.2 Input generators

`rng` is `std::mt19937_64` seeded per input; values are u64; index i runs over [0, n). Reference code: [cpp/support/generators.hpp](../cpp/support/generators.hpp).

| name | definition |
|---|---|
| `random` | v[i] = rng() |
| `sorted` | v[i] = i |
| `reverse` | v[i] = n − i |
| `all_equal` | v[i] = 42 |
| `organ_pipe` | v[i] = i for i < ⌊n/2⌋, else n − i |
| `sawtooth_8` | v[i] = i mod t, t = max(1, ⌊n/8⌋) |
| `desc_saw_8` | v[i] = t − (i mod t), same t |
| `sawtooth_sqrt` | v[i] = i mod t, t = max(1, 4·⌊√n⌋) |
| `saw_short_16` | v[i] = (i mod 16)·1000003 + (rng() mod 1000) |
| `rotated` | v[i] = (i + ⌊n/3⌋) mod n |
| `sorted_tail5` | sorted, then v[i] = rng() mod n for the last ⌊n/20⌋ positions |
| `sorted_head5` | sorted, then v[i] = rng() mod n for the first ⌊n/20⌋ positions |
| `swaps_1pct` | sorted, then ⌊n/100⌋ swaps of two uniformly random positions |
| `swaps_sqrt` | sorted, then ⌊√n⌋ such swaps |
| `rev_swaps_1pct` | reversed, then ⌊n/100⌋ such swaps |
| `outliers_5pct` | sorted, then ⌊n/20⌋ times: v[rng() mod n] = rng() mod n |
| `few_16`, `few_2` | v[i] = rng() mod 16, rng() mod 2 |
| `few_sqrt` | v[i] = rng() mod max(1, ⌊√n⌋) |
| `zipf_1` | rank drawn from Zipf(s = 1) over n ranks by inverse CDF on the harmonic numbers |
| `rev_dups` | v[i] = ⌊(n − i)/4⌋ |
| `med3_killer` | Musser's median-of-3 killer: v[i] = i; with m = n rounded down to even and k = m/2, for i = 1..k: if i is odd, v[i−1] = i and v[i] = k + i; then, if k + i − 1 < m, v[k+i−1] = 2i |
| `push_middle` | v[i] = i + [i ≥ ⌊n/2⌋] for i < n − 1, v[n−1] = ⌊n/2⌋ |
| `two_interleaved` | v[i] = ⌊i/2⌋ for odd i, n + ⌊i/2⌋ for even i |

The mission's required classes map to: random; sorted; reverse; nearly sorted (`swaps_*`, `outliers_5pct`, `sorted_tail5`, `sorted_head5`, `push_middle`); organ-pipe; sawtooth (`sawtooth_8`, `sawtooth_sqrt`, `saw_short_16`, `desc_saw_8`); few-unique and Zipf (`few_*`, `zipf_1`); all-equal; median-of-3 killer.

### 10.3 Measurement method

1. **Fresh inputs.** One pass sorts D = clamp(4·10⁶/n, 1, 64) *distinct* inputs of the class, copied into one work buffer before the clock starts. Report the minimum and the median over at least 7 passes (3 for n ≥ 10⁷), in ns per element. Re-sorting one fixed input lets the branch predictor memorise it for n up to about 10⁵ and flatters branchy code.
2. **Small arrays.** For n ≤ 4000, sort many distinct arrays laid out back to back (4·10⁶ elements in total).
3. **Comparator modes.** Run everything with `std::less<T>` and with an opaque lambda `[](const T& a, const T& b) { return a < b; }`. libc++ `std::sort` and `pdqsort` select their branch-free partition by comparator type and fall back to branching code for a lambda (38 against 14 ns/element at n = 10⁶); in lambda mode also run `pdqsort_branchless`.
4. **`std::stable_sort` caveat.** With `std::less` on integers libc++ uses a radix sort in some size ranges; use lambda mode when a comparison-sort baseline is wanted.
5. **Counters.** Besides time: comparisons (counting comparator), element moves (instrumented type), peak scratch, and hardware counters for instructions, cycles and branch misses (Instruments or `kperf` on macOS, `perf` on Linux).
6. **Environment.** Pin to a performance core, no other load (the prototype numbers were taken on a shared machine: ± 7 %), report compiler, flags (`-O3 -std=c++20`, no `-march=native` needed on arm64), and standard library version.

### 10.4 Matrix

- **Competitors.** `std::sort`, `std::stable_sort` (libc++; libstdc++ as well if GCC is available), `pdqsort`, `pdqsort_branchless`. Optional cross-language references: Rust `sort_unstable` (ipnsort) and `sort` (driftsort).
- **Sizes.** Small: every n from 2 to 32, then 33, 48, 64, 100, 200, 500, 1000, 4000. Large: 10⁴, 10⁵, 10⁶, 10⁷, and 10⁸ for `random` only.
- **Inputs.** The 24 generators of §10.2.
- **Types.** u64, u32, f64, `{u64 key, u64 payload}`, a 32-byte and a 128-byte record with the key first, `std::pair<int, int>`, `std::string`.

### 10.5 Ablations

Each as a compile-time switch, measured on `random` plus the classes it targets: scanner off; tolerant extension off; `T_SMALL` ∈ {16, 24, 32}; size-optimal against depth-optimal networks; `BETA` ∈ {1, 2, 3, 4}; fixed 9-sample pivot; Rule C off; `KAPPA` ∈ {2, 3, 4}; galloping off; `SCRATCH_DIV` ∈ {0, 2}; `FAST_MAX_SIZE` ∈ {8, 16, 32, 64}; extensions E1–E3. Prototype results for the first seven are in theory.md §§2–4.

### 10.6 Acceptance criteria

| # | criterion | prototype |
|---|---|---|
| A1 | all tests of §10.1 pass, sanitizers clean | partial (see §10.1) |
| A2 | `random` u64, n ≥ 10⁴: at least 1.5× faster than `std::sort` and `pdqsort` with `std::less` | 1.70–2.26× |
| A3 | every n from 8 to 32: at least 3× faster than both | 5.0–7.3× |
| A4 | n ≥ 10⁵: no input class slower than 0.9× the best unstable competitor | minimum 1.29× (measured at 10⁶ and 10⁷) |
| A5 | sorted, reversed, all-equal: at most 0.5 ns/element and exactly n + 3 comparisons | 0.22–0.39 ns |
| A6 | scanner overhead on `random` (scanner on against off) below 1 % | within noise |
| A7 | adversary: at most 16·n·lg n comparisons | 3.8 |
| A8 | lambda mode within 5 % of `std::less` mode for laminar | 7.73 against 7.64 at 10⁶ |

Known exceptions to an "always faster" claim, to be re-measured and either fixed (E2) or documented: `sawtooth_sqrt` at n = 10⁴ (0.72× against pdqsort) and `two_interleaved` at n = 10⁴ in lambda mode (0.80× against libc++); n = 4 with `std::less` (0.67 against 0.46 ns for libc++, which special-cases tiny sizes).

### 10.7 Reproducing the numbers

```sh
make verify           # exhaustive 0-1 verification of the networks; re-verifies the listings of this file
make test-cpp         # -O3: the header's networks against the verified generator, the suite of §10.1,
                      #      the C99 smoke test of the C ABI, NaN placement under -ffast-math
make test-cpp-asan    # the suite of §10.1 under AddressSanitizer + UBSan (reduced sizes)
make bench-cpp BENCH_ARGS="--sizes 1000000 --types i64"
```

`CXX` selects the C++ compiler and `CC` the C compiler of the C99 test (`make test-cpp CXX=g++ CC=gcc`). The benchmark ([`cpp/bench/bench_laminar.cpp`](../cpp/bench/bench_laminar.cpp)) follows §10.3 and compares against `std::sort` and `std::stable_sort`; it prints the number of passes it actually ran (three at most for n ≥ 10⁷).

Switches (`-D`, plain integer literals): `LAMINAR_SCRATCH_DIV`, `LAMINAR_MERGE_CHAINS`, `LAMINAR_RUNS`, `LAMINAR_TOLERANT`, `LAMINAR_GALLOP`. Every other ablation of §10.5 is a policy type derived from `laminar::Config` and passed to `laminar::sort_with`.

The column "prototype" in §10.6 and the reference values of §10.1 (test 5) were recorded with an earlier fast-path-only prototype, which is not part of this repository; current measurements are in [benchmarks.md](benchmarks.md).

## 11. Differences between this specification and the C++ implementation

The pseudocode above is normative for *what* is compared and moved. [`cpp/include/laminar_sort.hpp`](../cpp/include/laminar_sort.hpp) departs from its letter in these places, none of which changes a result or a bound:

1. **Scanner, fast path.** `scan_chain` accepts up to four elements per unrolled iteration and evaluates the progress resets lazily (§6.3), and it omits the guard `w - i > 2`, which never fails (§6.3, theory Lemma 4.7). The generic path follows the pseudocode literally.
2. **Strict extension with a cheap comparator.** Pairs are tested 8 per branch; the one block in which a run of known direction ends is then re-examined pair by pair (8 extra comparisons per probe at most). A run that begins with a plateau is scanned in blocks of 32 with the outcomes kept: the block in which the plateau ends is not re-examined, and the strict descents that directly follow the end are read from the kept outcomes, so a plateau followed by a strict descent costs exactly n + 4 (§6.2). The other pairs of that one block have been compared as well; those that lie after the first tie of a descent are compared once more in the opposite direction, and those beyond the end of the run are compared again by the next probe: at most 31 extra comparisons per probe. Both effects are $O(1)$ per probe, and sorted, all-equal, strictly descending and plateau-then-strictly-descending inputs pay neither.
3. **Effective chain count.** `MERGE_CHAINS` is halved for elements above 8 bytes, and a single chain gallops over the whole merge (§2, §8.2).
4. **No-heap stack buffer.** Bounded in bytes on the generic path (§8.6).
5. **First piece.** The driver does not compute `desired` for the piece at index 0: the run before it is the dummy, and `power[0]` is never read (§7).
