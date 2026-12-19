# Laminar sort — algorithm specification

**Audience:** the Stage 2 systems programmer. **Companions:** [theory.md](theory.md) (why every choice is what it is, with proofs), [verify_networks.py](verify_networks.py) and [verify_spec.py](verify_spec.py) (kernel verification), [prototype/](prototype/) (a C++20 prototype of the fast path that passes the test plan of §10.1 under ASan and UBSan).

This document is normative. The prototype is not: where the two disagree, this document wins, and §11 lists the known differences. Pseudocode uses 0-based indices and half-open ranges `a[lo..hi)`. `less(x, y)` is the user's strict weak order. `lg` is log₂.

---

## 1. Interface and contract

```cpp
namespace laminar {
template <class It, class Less = std::less<>>
void sort(It first, It last, Less less = {});
}
```

- **Result.** `[first, last)` is a permutation of its former content and `!less(a[i+1], a[i])` for all i. The sort is **not stable**.
- **Time.** O(n log n) comparisons and moves in the worst case (at most 32·n·lg n + O(n) comparisons); n·lg n + O(n) expected on random input; O(n(1 + H)) expected for key entropy H; O(n + n·lg r) for r monotone runs; n + 3 comparisons on sorted, reversed and all-equal inputs.
- **Space.** O(log n) stack. At most ⌊n/2⌋ elements of heap scratch, requested lazily and only when two sorted runs must be merged. If the request fails the sort still completes in O(n log n). With `SCRATCH_DIV = 0` it never allocates.
- **Requirements on `less`.** A strict weak order. If it is not, or if it throws, the array must still hold a permutation of the input and no out-of-bounds access may occur (§9.2).
- **Two code paths.** The *fast path* is taken when the element type is trivially copyable and at most `FAST_MAX_SIZE` bytes, and the iterators are contiguous. Everything in §§3–8 describes the fast path. All other types take the *generic path* (§9.1), which has the same structure and different primitives.

## 2. Constants

All constants are compile-time. "Measured" refers to the prototype on Apple M5 Pro, u64 keys.

| name | value | meaning | justification |
|---|---|---|---|
| `NET_MAX` | 16 | largest input sorted by one network | values stay in registers; size-optimal networks are known and verified up to 16 |
| `T_SMALL` | 32 | subarrays of at most this size go to the kernel | reorder-window criterion R/(3W) ≈ 25–32 (theory §2.4); measured 7.64 ns/element at n = 10⁶ against 7.92 for 24 and 8.43 for 16 |
| `BETA` | 2 | cost of one pivot sample relative to partitioning one element | sample thresholds n_h = 2β·3ʰ/(ε_h − ε_{h+1}) (theory T3.4); measured flat for β ∈ {1, 2, 3}, 4 % worse for 4 |
| `H_TABLE` | 154, 850, 5178, 33294, 219786, 1468736, 9869574 | largest n using 3¹ … 3⁷ samples | β × (77, 425, 2589, 16647, 109893, 734368, 4934787); above the table each threshold is the previous one × 27/4 |
| `BAD_DIV` | 8 | a partition is bad if a child exceeds n − ⌊n/8⌋; Rule C fires if fewer than ⌊n/8⌋ elements are below the pivot | the shrink factor 7/8 gives the depth bound of theory T3.8; P[bad] ≤ 8.6 % with 3 samples, 1.1 % with 9 |
| budget | ⌊lg n⌋ + 1 | bad partitions allowed on any root-to-leaf path before heapsort | worst case ≤ 15.2·n·lg n (T3.8); P[exhausted] ≤ n^−0.26 per element (P3.7) |
| `KAPPA` | 3 | cost of one merge level relative to one quicksort level | measured 2.6; sets the min-run exponent 1 − 1/κ and the melt rule (theory §4.4) |
| `L_MIN` | 32 | lower bound of the minimum run length | = `T_SMALL`: a shorter run is cheaper to sort in a kernel |
| ℓ(n) | max(`L_MIN`, ⌊∛n⌋²) | minimum run length the scanner accepts | n^(1 − 1/κ) with κ = 3 |
| `PRE` | 5 | prefilter width | a random window passes with probability 2/5! = 1/60 for 8 comparisons (width 4: 1/12; width 6: 1/360 for 10) |
| `M0` | 8 | strict run length that switches tolerance on | P[reached on random input] = 2/8! < 5·10⁻⁵ |
| `CREJ` | 8 | consecutive untouched rejects that trigger a backtrack | a tooth boundary or a foreign run is recognised after 8 elements |
| `TBACK` | 8 | most chain elements one backtrack may drop | ≤ `CREJ`, so a backtrack never drops more than it has evidence for |
| `ANCHORS` | 3 | reject-streak elements tried as continuation anchor | tolerates two stray elements at the start of the streak |
| `OUTLIER_DIV` | 4 | outliers allowed per chain element (1 : 4) | bounds a failed scan to 1.25·ℓ + 10 elements; keeps binary data out of tolerant mode |
| hard stop | 4·`CREJ` = 32 | consecutive non-accepts that end a tolerant scan | bounds eviction sequences (theory L4.3) |
| `GALLOP_RATIO` | 8 | one-sided merge when one run is at least 8× shorter | at ratio ρ the one-sided merge needs (2·lg ρ + 2)/(ρ + 1) comparisons per element: 0.89 at ρ = 8 and falling |
| `SCRATCH_DIV` | 2 | scratch capacity ⌊n/2⌋; 0 = never allocate | a merge copies only the shorter run |
| `RUN_STACK` | 66 | capacity of the run stack | powers are < 64 and strictly increasing, plus one dummy and one slack entry |
| `FAST_MAX_SIZE` | 16 bytes | largest element on the fast path | tested with 8-byte keys and 16-byte key + payload records; to be re-tuned in Stage 2 (§10.5) |
| PRNG | xorshift64, shifts 13, 7, 17 | pivot sample positions | 3 instructions; seeded from the length, so runs are reproducible |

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

Both selects must compile to conditional moves (check the assembly: no branch on `c`). `x` is a local array of `NET_MAX` elements that the compiler keeps in registers.

```
net_sort(src, dst, n):           # 0 ≤ n ≤ 16; src == dst is allowed
    n == 0: return
    n == 1: dst[0] = src[0]; return
    copy src[0..n) to local x[0..n)
    apply the comparators of network n (§4.2), layer by layer, left to right
    copy x[0..n) to dst[0..n)
```

Each n has its own straight-line function; `net_sort` dispatches with one `switch`.

### 4.2 Networks for n = 2 … 16

One line per layer. Comparators within a layer touch disjoint positions. Any order of comparators that respects the layer order is equivalent. S = number of comparators, D = number of layers. Every network below was verified on all 2ⁿ binary inputs (0-1 principle) by [verify_networks.py](verify_networks.py); the listing itself is re-parsed from this file and re-verified by [verify_spec.py](verify_spec.py).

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

The two chains are independent and must stay branch-free. All reads are in bounds for any comparator outcome: in iteration i the front cursors satisfy l ≤ i ≤ h − 1 and r ≤ h + i ≤ n − 1, the back cursors lr ≥ h − 1 − i ≥ 0 and rr ≥ n − 1 − i ≥ h. With a strict weak order the cursors meet (`l == lr + 1` and `r == rr + 1` after the odd element is accounted for); §9.2 uses this as a consistency check.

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
below(n):  return high 64 bits of the 128-bit product next() * n          # uniform in [0, n)
```

### 5.2 Pivot selection

```
med3(v, a, b, c) -> index:                       # 3 comparisons, no branch
    ab = less(v[a], v[b]);  bc = less(v[b], v[c]);  ac = less(v[a], v[c])
    return (ab == bc) ? b : ((ab == ac) ? c : a)

pseudomedian(v, n, h, rng) -> index:             # h ≥ 1; uses 3^h samples, 1.5·(3^h − 1) comparisons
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

The loop body has no data-dependent branch: one predicate, two unconditional stores, one add. Invariant before the iteration for r: `pred` holds on v[0..lt), fails on v[lt..gap), position `gap` is a hole, v[gap+1..n) is unread, and `tmp` holds the missing element. `pred` is evaluated exactly once per element.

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

### 6.1 Minimum run length

```
min_run(n):
    c = largest integer with c*c*c ≤ n            # integer binary search on [1, 2^21]
    return max(L_MIN, c * c)
```

### 6.2 Probe

The scanner holds the array `a`, its length `n`, `L = min_run(n)` and one state variable `pending_u = 0`.

```
next(i) -> (len, sorted):                         # i < n; returns the piece that starts at i
    if pending_u > 0:
        u = pending_u;  pending_u = 0
        return (u, false)
    rem = n - i
    if rem < L: return (rem, false)

    # 1. prefilter: 8 comparisons, branch-free
    d = 0;  u = 0
    for j in 0 .. PRE-2:
        d += less(a[i+j+1], a[i+j])               # strict descents
        u += less(a[i+j],   a[i+j+1])             # strict ascents
    if d ≠ 0 and u ≠ 0: return fail(i, i)
    desc = (d ≠ 0)

    # 2. strict extension: the maximal weakly monotone run a[i..j)
    j = i + PRE
    if !desc:
        while j < n and !less(a[j], a[j-1]): j += 1
        if j < n and !less(a[i], a[j-1]):         # a[i..j) is a plateau and a[j] < a[j-1]
            desc = true;  j += 1
    if desc:
        while j < n and !less(a[j-1], a[j]): j += 1

    # 3. tolerant extension
    w = j;  end = j
    if j < n and j - i ≥ M0: (w, end) = tolerant(i, j, desc)

    # 4. verdict: the chain is a[i..w), its outliers a[w..end)
    if w - i < L: return fail(i, end)
    if desc: reverse a[i..w)
    pending_u = end - w
    return (w - i, true)

fail(i, scanned_end):
    return (max(L, scanned_end - i), false)       # rem ≥ L holds here
```

A descending run is *weakly* descending; reversing it is legitimate because the sort is unstable. A failed probe leaves a[i..scanned_end) permuted (the chain is compacted to the front), which is harmless for a U piece.

### 6.3 Tolerant extension

`follows(x, y)` means "x may come directly after y in the chain": `!less(x, y)` for an ascending chain, `!less(y, x)` for a descending one.

```
tolerant(i, j, desc) -> (w, end):
    w = j;  k = j;  cons = 0;  streak = j;  broke = false
    tail = a[w-1];  prev = a[w-2]                 # copies, kept in registers
    while k < n:
        x = a[k]
        if follows(x, tail):                      # ACCEPT: x extends the chain
            if w ≠ k: a[k] = a[w];  a[w] = x      # the outlier at w moves to k
            w += 1;  k += 1
            prev = tail;  tail = x
            cons = 0;  streak = k
            continue
        if follows(x, prev):                      # EVICT: x replaces the chain end
            a[k] = tail;  a[w-1] = x
            tail = x
            k += 1;  streak = k
        else:                                     # REJECT: x stays where it is
            k += 1
        cons += 1
        if OUTLIER_DIV * (k - w) > (w - i): broke = true; break      # outlier budget
        if cons ≥ 4 * CREJ:                 broke = true; break      # hard stop
        if k - streak ≥ CREJ:                                        # CREJ untouched rejects in a row
            t = backtrack_depth(i, w, streak, k, desc)
            if t == 0: broke = true; break
            w -= t                                # the top t chain elements join the outlier block
            tail = a[w-1];  prev = a[w-2]
            k = streak;  cons = 0                 # rescan the rejected elements
    end = broke ? streak : n
    return (w, end)

backtrack_depth(i, w, streak, k, desc) -> t:      # 0 = no backtrack
    for an in 0 .. ANCHORS-1:
        r1 = a[streak + an]
        t = 0
        for c in 2 .. TBACK while c + 2 ≤ w - i:
            if follows(r1, a[w-1-c]): t = c; break
        if t ≠ 0:
            g = r1;  acc = 1                      # greedy chain through the rejected elements
            for q in streak+an+1 .. k-1:
                if follows(a[q], g): g = a[q]; acc += 1
            strict = desc ? less(g, r1) : less(r1, g)
            if acc + 2 + an ≥ CREJ and strict: return t
    return 0
```

Invariants of the `while` loop (each holds at the loop head):

1. a[i..w) is a weakly monotone chain in direction `desc`, w − i ≥ 2, `tail == a[w-1]`, `prev == a[w-2]`.
2. a[w..k) holds the outliers; a[k..n) is untouched input.
3. i + 2 ≤ w ≤ streak ≤ k ≤ n, and a[streak..k) are input elements that were rejected and never moved.
4. a[i..k) is a permutation of its original content.

Consequences used by the driver: on return a[i..w) is sorted in direction `desc`, a[w..end) is the outlier block, and a[end..n) is exactly the original input (so the next probe starts on untouched data).

Termination: an accept or an evict strictly increases `streak`; a backtrack strictly decreases `w` and leaves `streak` unchanged; `w` is bounded below by i + 2. This holds for any comparator outcome.

## 7. Driver

```
struct Run { start, len, sorted: bool, pristine: bool }
# pristine: a sorted run exactly as delivered by the scanner; no quicksort or merge work is invested in it

sort(a, n):
    if n ≤ T_SMALL: small_sort(a, n); return
    scanner = Scanner(a, n, L = min_run(n))
    scratch = Scratch(max_cap = (SCRATCH_DIV == 0) ? 0 : floor(n / SCRATCH_DIV))
    scale   = ceil(2^62 / n)                      # 64-bit; requires n < 2^62
    stack: Run[RUN_STACK];  power: u8[RUN_STACK];  sp = 0
    prev = Run(0, 0, sorted = true, pristine = false)          # dummy, never merged
    idx  = 0
    loop:
        next = Run(n, 0, true, false);  desired = 0
        if idx < n:
            (len, srt) = scanner.next(idx)
            next    = Run(idx, len, srt, pristine = srt)
            x       = prev.start + idx            # twice the midpoint of prev
            y       = 2 * idx + len               # twice the midpoint of next
            desired = count_leading_zeros_64((scale * x) xor (scale * y))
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
        if S.pristine and S.len * (floor(lg m) + 1) < KAPPA * m:
            return out                                          # melt
        quicksort_top(a + U.start, U.len)
    out.sorted = merge_adjacent(left.start, right.start, right.start + right.len)
    return out
```

Notes.

- `scale * x` does not overflow: x < 2n and scale ≤ 2^62/n + 1.
- `power[k]` is the Powersort power of the boundary between `stack[k]` and the run after it. Powers on the stack increase strictly from bottom to top, so `sp` never exceeds 65.
- The final iteration has `desired = 0`, which collapses the whole stack into `prev`.
- **Only pristine runs melt.** Demoting a run that already absorbed quicksort work can make the total cost super-linearithmic (theory §4.4). With this rule every element is quicksorted at most once before the first scratch failure and at most once after it.
- If `merge_adjacent` returns false, the two runs stay in place as one unsorted run, `scratch.failed` is set, and all later work is deferred to the final `quicksort_top`.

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
        rotate a[lo..hi) so that a[mid..hi) comes first;  return true
    # trim: elements already in their final position
    lo = first p in [lo, mid) with less(a[mid], a[p])          # binary search; exists
    hi = first p in [mid, hi) with !less(a[p], a[mid-1]), or hi if there is none    # binary search
    nl = mid - lo;  nr = hi - mid                              # both ≥ 1
    if nl * GALLOP_RATIO ≤ nr: return gallop_left(lo, mid, nl, nr)
    if nr * GALLOP_RATIO ≤ nl: return gallop_right(lo, mid, nl, nr)
    if nl ≤ nr: return merge_forward(lo, mid, nl, nr)
    else:       return merge_backward(lo, mid, nl, nr)
```

Each of the four routines first calls `scratch.get(min(nl, nr))` and returns false, without having modified the array, if it yields none.

### 8.3 Lookahead merges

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

### 8.4 One-sided merges

```
gallop_left(lo, mid, nl, nr):            # nl * 8 ≤ nr; R[t] denotes a[mid + t]
    buf = scratch.get(nl);  if none: return false
    copy a[lo..mid) to buf[0..nl)
    r = 0                                # right elements already emitted
    for li in 0 .. nl-1:
        x = buf[li]
        # q = first index in [r, nr] with q == nr or !less(R[q], x)
        base = r;  step = 1
        while base + step ≤ nr and less(R[base+step-1], x): base += step;  step *= 2
        len = (base + step - 1 ≤ nr) ? step - 1 : nr - base
        q = base + (first t in [0, len] with t == len or !less(R[base+t], x))       # binary search
        move a[mid+r .. mid+q) to a[lo+li+r ..)             # overlapping block move to the left
        a[lo+li+q] = x
        r = q
    return true                          # a[mid+r .. mid+nr) is already in place

gallop_right(lo, mid, nl, nr):           # nr * 8 ≤ nl; Lf[t] denotes a[lo + t]
    buf = scratch.get(nr);  if none: return false
    copy a[mid..mid+nr) to buf[0..nr)
    l = nl                               # left elements not yet emitted: Lf[0..l)
    for ri = nr-1 down to 0:
        x = buf[ri]
        # p = first index in [0, l] with p == l or less(x, Lf[p])
        top = l;  step = 1
        while top ≥ step and less(x, Lf[top-step]): top -= step;  step *= 2
        len = (top ≥ step) ? step - 1 : top
        p = (top - len) + (first t in [0, len] with t == len or less(x, Lf[top-len+t]))   # binary search
        move a[lo+p .. lo+l) to a[lo+p+ri+1 ..)             # overlapping block move to the right
        a[lo+p+ri] = x
        l = p
    return true
```

Both produce a permutation for any comparator outcome, because q ∈ [r, nr] and p ∈ [0, l] by construction.

## 9. Generic path, robustness, other languages

### 9.1 Generic path (types that are not trivially copyable or exceed `FAST_MAX_SIZE`)

Same driver, scanner, stack, rules and constants; the primitives change as follows. This path was **not prototyped**; Stage 2 validates it with the tests of §10.1.

| component | fast path | generic path |
|---|---|---|
| leaf sort | networks and hybrid, n ≤ 32 | insertion sort by moves, n ≤ `T_SMALL_GENERIC` = 20 |
| partition | cyclic Lomuto, branch-free | crossing-pointer (Hoare-style) partition by swaps, same contract as §5.3 |
| pivot value `p` | copied | referenced in place: swap the pivot to v[0] and partition v[1..n) (for Rule A: strip count = result + 1) |
| scanner `tail`, `prev` | copies in registers | references to a[w−1], a[w−2]; accept and evict become swaps |
| merges | lookahead, conditional moves | classic branching merge by moves; the one-sided merges unchanged |
| scratch | raw copies | uninitialised move-construction, destruction after each merge |

### 9.2 Robustness requirements

1. **Permutation under exceptions** (languages with unwinding). The only places where an element is held outside the array while the comparator runs are: `partition` (`tmp`; on unwind store it to `v[gap]`), `heapsort.sift` (`x`; store it to `v[i]`), `small_sort` for n > 16 (the array is intact until `bimerge` starts; if `bimerge` unwinds, copy `buf[0..n)` back to `v`), and the merges (on unwind copy the unmerged part of the scratch run into the hole: `buf[l..nl)` to `a[out..)` forward, `buf[0..r)` to the hole ending at `out` backward; in the one-sided merges the not yet placed scratch elements go into the hole between the moved and unmoved blocks). Networks for n ≤ 16 work on a local copy and write back only on success. The scanner only swaps between comparator calls.
2. **Inconsistent comparators.** Every loop in §§4–8 stays in bounds and terminates for arbitrary comparator outcomes (the notes in each section say why). The one place where a permutation is not automatic is `bimerge`. Implementations that must guarantee a permutation (Rust, Java, Go, JavaScript; C++ hardened mode) check after the loop that the cursors met — with l′ = l + 1 if the odd element was taken from the left and r′ = r + 1 if from the right, require l′ == lr + 1 and r′ == rr + 1 — and otherwise copy `buf[0..n)` back to `v` and report the violation in the language's usual way. The prototype does not contain this check.
3. **Allocation failure** is not an error (§8.1).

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

1. **Kernels.** (a) `python3 verify_networks.py` and `python3 verify_spec.py` print `ALL VERIFIED`. (b) In C++: all permutations for n ≤ 9; all inputs over {0, 1, 2} for n ≤ 12; 10⁵ random inputs with and without duplicates for every n ≤ 32. (c) A counting comparator sees exactly the number of comparisons in §4.3 for every n ≤ 32 and every input.
2. **Whole sort, small.** Every n from 0 to 300 × the 24 generators of §10.2 × 3 seeds.
3. **Whole sort, medium and large.** 400 random lengths in [300, 20300) × 24 generators; n ∈ {65536, 100000, 10⁶, 2²⁰ + 1, 3·10⁶ + 1} × 24 generators.
4. **Types and comparators.** u64; u32; f64 without NaN under `std::greater`; a 16-byte `{key, payload}` record with `payload = f(key)` checked after sorting (permutation check); a 64-byte record; `std::string` and a move-only type (generic path); an opaque function-pointer comparator.
5. **Exact comparison counts** (counting comparator, n > 32): sorted, reversed, all-equal and `rev_dups` inputs cost exactly **n + 3** comparisons. Reference values at n = 10⁶ (prototype, seed 99): rotated n + 47; organ pipe 2.000·n; `sawtooth_8` 4.001·n; `swaps_sqrt` 1.057·n; `swaps_1pct` 2.289·n; random 20.555·n = 1.031·n·lg n. An implementation that follows the pseudocode and the PRNG exactly reproduces these; in any case random input must stay below 1.05·n·lg n for n ≥ 10⁵.
6. **Worst case.** McIlroy's adaptive adversary against (a) `laminar::sort` and (b) `quicksort_top` alone, n = 10², …, 10⁶; then replay the frozen killer input with a plain comparator. Require a sorted result and at most **16·n·lg n** comparisons (bound 15.2; prototype 3.15–3.79 for (b), 0.05–0.16 for (a)). Also the `med3_killer` input (prototype: 11.3·n comparisons at 10⁶).
7. **Fallback path.** Build with the pivot forced to index 0 and call `quicksort_top` on sorted, reversed and organ-pipe inputs: the result is sorted, the instrumented heapsort is entered, and the recursion depth never exceeds ⌊lg n⌋.
8. **Stack bounds.** Instrument recursion depth (≤ ⌊lg n⌋) and run-stack height (≤ 65) over tests 2, 3 and 6.
9. **Scratch.** Repeat tests 2 and 3 with `SCRATCH_DIV = 0` and `SCRATCH_DIV = 64`, and with an allocator that fails the k-th request for k = 1, 2, 3. The peak scratch never exceeds ⌊n/2⌋ elements; random input performs no allocation.
10. **Scanner structure** (n = 10⁶, generator seed 4242, pieces as returned by `next`): `sorted`, `reverse`, `all_equal`: one S piece of n; `organ_pipe`: S 500001, U 1, S 499998; `sawtooth_8`: eight S pieces of 125000; `random`: 100 U pieces of 10000; `swaps_1pct`: S 980181, U 19819; `sorted_tail5`: S 950000 and five U pieces of 10000. For every generator: pieces tile the array, every S piece is sorted, the multiset is unchanged.
11. **Robustness** (§9.2). A comparator that throws at its k-th call, for every k up to the total on inputs of n ≤ 200: the array is a permutation afterwards. A comparator returning random bits, and one returning always true: termination, no sanitizer report, and a permutation when check 9.2(2) is enabled.
12. **Differential fuzzing** against `std::sort` with structured inputs (concatenations of runs, plateaus, outliers) for at least 10⁸ elements in total.

Prototype status: tests 2, 3, 5, 6, the u64, f64 and 16-byte-record cases of 4, the `SCRATCH_DIV` variants of 9 and the structure checks of 10 pass (31405 cases, 0 failures, ASan + UBSan). Tests 1(b), 1(c), 7, 8, 11, 12 and the remaining types are for Stage 2.

### 10.2 Input generators

`rng` is `std::mt19937_64` seeded per input; values are u64; index i runs over [0, n). Reference code: [prototype/gen.hpp](prototype/gen.hpp).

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

### 10.7 Reproducing the prototype numbers

```sh
cd sorting
python3 verify_networks.py                      # exhaustive 0-1 verification, schedule table
python3 verify_spec.py                          # re-verifies the listings of this file
python3 verify_networks.py --emit-cpp > prototype/laminar_networks.inc

cd prototype
clang++ -std=c++20 -O1 -g -fsanitize=address,undefined test.cpp -o test_asan && ./test_asan
clang++ -std=c++20 -O3 test.cpp -o test && ./test counts
# pdqsort.h: github.com/orlp/pdqsort (zlib licence), not vendored here
clang++ -std=c++20 -O3 -I<dir with pdqsort.h> bench.cpp -o bench
./bench small
./bench less   10000 1000000 10000000
./bench lambda 10000 1000000
clang++ -std=c++20 -O3 -I<dir with pdqsort.h> count.cpp -o count && ./count 1000000
```

Prototype switches (`-D`): `LAMINAR_T_SMALL`, `LAMINAR_BETA_NUM`, `LAMINAR_KAPPA`, `LAMINAR_SCRATCH_DIV`, `LAMINAR_RUNS`, `LAMINAR_TOLERANT`, `LAMINAR_PARTITION` (1 = the rejected single-store partition). Recorded outputs: [prototype/results/](prototype/results/).

## 11. Differences between this specification and the prototype

1. The prototype implements the fast path only (`static_assert` on trivially copyable types, raw pointers).
2. No unwind guards and no `bimerge` consistency check (§9.2).
3. `pseudomedian` passes the three `below(n)` draws as function arguments; the order of §5.2 is what clang produces.
4. The prototype keeps the experimental single-store partition behind `LAMINAR_PARTITION = 1`; it is not part of this specification.
