# Laminar sort — mathematical formulation

**Status:** research deliverable of the Sorting team (Stage 1). Companion: [spec.md](spec.md) (normative algorithm), [verify_networks.py](verify_networks.py) (exhaustive kernel verification), [prototype/](prototype/) (non-normative C++20 prototype used to validate every claim marked *measured*).

Laminar sort is an unstable, comparison-based, general-purpose sort. It combines three components, each driven by one explicit cost model:

1. **Kernels** — size-optimal branchless sorting networks for n ≤ 16 and a two-network + two-chain-merge hybrid for 17 ≤ n ≤ 32.
2. **Core** — a branchless quicksort (cyclic Lomuto partition) with a provably optimal growing pivot sample, a *fat-on-demand* equal-element rule with an O(n(1 + H)) guarantee, and a budgeted heapsort fallback.
3. **Runs** — a near-zero-overhead run scanner that tolerates outliers in place, a Powersort merge stack with lazy unsorted runs, and a cost-model rule ("melt") that decides when a run is not worth merging.

The name: sorted stretches flow through untouched (laminar); only the turbulent part is quicksorted.

---

## 0. Results at a glance

| # | Statement | Kind |
|---|---|---|
| T2.1 | Kernel makespan on a W-wide core: max(⌈3S/W⌉, 2D) ≤ T_W ≤ ⌈3S/W⌉ + 2D | proved |
| P2.2 | Leaf kernels are dataflow sinks ⇒ steady-state cost is µops/W ⇒ **comparator count, not depth, is the objective** | proved in the model, confirmed by measurement |
| §2.3 | 21 networks for n = 2..16 (size-optimal and depth-optimal variants), all verified exhaustively by the 0-1 principle; 692 single-deletion mutants all rejected | machine-verified |
| T3.1–3.2 | Exact law of the recursive pseudomedian: CDF = g∘ʰ, g(p) = 3p² − 2p³; tail P[X ≤ δ] ≤ (3δ)^(2^h)/3 | proved |
| T3.4 | Optimal sample size k*(n) = Θ(n^0.5753) for the pseudomedian (Θ(√n) for a true median), with explicit thresholds | proved in the model |
| T3.6–3.7 | Fat-on-demand quicksort: expected comparisons ≤ 16.1·n·H + 31.1·n + o(n) for **every** input (H = entropy of key multiplicities) | proved |
| T3.8–3.9 | Core: ≤ 15.2·n·lg n + O(n) comparisons worst case; recursion depth ≤ ⌊lg n⌋ | proved |
| T4.1 | Scanner overhead on random input ≤ 8.05 comparisons and ≈ 0.05 mispredictions per probe, i.e. ≤ 8.05·⌈n/ℓ⌉ = O(n^(1/3)) in total | proved |
| T4.2 | O(n + n·lg r) time for inputs with r maximal weakly monotone runs | proved |
| T4.4 | n + O(K·lg n) comparisons for a sorted sequence with K well-separated outliers (optimal) | proved |
| L4.5 | Minimum exploitable run length ℓ(n) = n^(1 − 1/κ), κ = merge/partition cost ratio; melt rule | derived, measured κ |
| T4.6 | k-chain merge by co-rank splitting: latency bound λ/k per element; 4 chains measured 3.6–3.9× faster than the classic branchless loop | proved + measured |
| T5.1 | Whole algorithm: O(n log n) worst-case time, O(log n) stack, ≤ n/2 optional heap scratch | proved |

Measured on the target machine (Apple M5 Pro, clang 21, `-O3`, u64 keys, prototype; full tables in §6): **1.8× faster than libc++ `std::sort` and 1.9× faster than pdqsort on random data at n = 10⁶ (1.7× and 1.8× at 10⁷); 5–7× faster for 8 ≤ n ≤ 32; 2.3× to 23× faster on sorted, reversed, organ-pipe, 8-tooth sawtooth, rotated and nearly-sorted inputs at n = 10⁶; fewer comparisons than both on 23 of 24 input classes at n = 10⁶.** Over the 24 input classes the geometric-mean speedup is 3.4–3.7× against `std::sort` and 2.7–3.1× against pdqsort at n = 10⁴, 10⁶ and 10⁷. At n = 10⁶ and 10⁷ it wins every class by at least 1.29×. At n = 10⁴ it loses two: a 25-tooth sawtooth (0.72× against pdqsort, 0.65× against libc++ with a lambda comparator) and two interleaved ascending sequences (0.80× against libc++ with a lambda comparator, parity with pdqsort); see §7. These are prototype numbers from a shared machine and remain to be reproduced by Stage 2.

### What is new here, and what is not

Not new, used with credit: the 0-1 principle and the catalogued optimal networks (Knuth; Codish et al.; Harder; Dobbelaere's list), the cyclic branchless Lomuto partition (Bergdoll & Peters, ipnsort), the ancestor-pivot equality test and bad-partition budget (Peters, pdqsort), lazy unsorted runs with a Powersort stack (Peters' glidesort; Bergdoll & Peters' driftsort; Munro & Wild), drop-style outlier filtering (Ernerfeldt's drop-merge sort), one-sided binary merging (Hwang & Lin).

New in this document:

- the **throughput-dominance argument** that settles the size-versus-depth question for kernels on out-of-order cores, and the ROB criterion that predicts the kernel threshold (§2);
- the **exact pseudomedian law**, its doubly exponential tail bound, the exponent 0.5753 and the closed threshold formula for the sample size (§3.2);
- **Rule C** (strip equals exactly when the left side is suspiciously small), which unifies duplicate handling with bad-partition detection and admits a short, complete O(n(1 + H)) proof for every input (§3.3);
- the **in-place tolerant scanner**: a Lomuto-style filter that extracts an ascending or descending chain and leaves its outliers as one contiguous block, with eviction and bounded backtracking (§4.3);
- the **min-run law** ℓ = n^(1 − 1/κ) and the **pristine-melt rule**, including the observation that unrestricted demotion breaks the O(n log n) bound (§4.4);
- the **latency-chain analysis of merging** and the co-rank k-chain merge (§4.5);
- three measured **negative results** (§3.1): a single-store bidirectional partition, a two-chain Lomuto, and depth-optimal kernels do not beat the simpler choices on this hardware.

---

## 1. Model and notation

n is the input length, lg = log₂. The comparator `less` is a strict weak order. For a multiset with value multiplicities n_v, H = Σ_v (n_v/n)·lg(n/n_v). r is the number of maximal weakly monotone runs (§4.2). "Random input" means a uniformly random permutation of distinct keys.

### 1.1 Cost model

The requested three-term model is

  C = c_cmp·#cmp + c_mis·#mis + c_cache·#miss.  (1)

On an out-of-order core this needs one refinement, because branch-free code is not executed serially. For a block of branch-free code with U µops whose longest loop-carried dependency chain has latency Λ, on a core sustaining W µops per cycle with reorder window R,

  T_block = max(U/W, Λ_eff) + c_mis·#mis + c_cache·#miss,  (2)

where Λ_eff = Λ if the chain outlives the window (W·Λ > R) and is otherwise absorbed by overlap with neighbouring independent work. Every design decision below is an instance of (2): kernels are throughput-bound (§2), partition passes are store-throughput-bound (§3.1), classic merges are latency-bound (§4.5).

### 1.2 Parameters

Measured on the target by `sysctl`: L1d = 128 KiB, L2 = 16 MiB, cache line = 128 bytes. *Assumed* (to be re-measured by Stage 2; nothing below depends on their exact values except where stated): W ≈ 8 sustained µops/cycle, R ≈ 600 entries, branch-miss penalty ≈ 13 cycles, L1 load-to-use 3–4 cycles, 1 cycle ≈ 0.22 ns.

Calibration from the prototype (u64 keys, ns per element):

| primitive | cost | regime |
|---|---|---|
| network kernel, n ≤ 16 | 0.6–0.8 total | throughput-bound |
| hybrid kernel, 17 ≤ n ≤ 32 | 1.1–1.3 total | throughput-bound |
| cyclic Lomuto pass | 0.28 (L1) – 0.36 (L2 and beyond) per pass | ≈ 1.2–1.6 cycles, store-bound |
| branchless merge, 1 chain | 1.58–1.68 per pass | ≈ 7.5 cycles, latency-bound |
| merge with lookahead | 0.93–0.99 | latency-bound, shorter chain |
| merge, 2 chains / 4 chains | 0.79–0.86 / 0.41–0.46 | chains overlap |
| whole sort, random, n = 10⁶ | 7.64 = 0.38 per lg-level | — |

In the units of (1): c_cmp ≈ 0.3 ns. c_mis is calibrated by the same library on the same data in two modes: libc++ `std::sort` takes 13.8 ns/element with `std::less` (branchless partition) and 38 ns/element with an opaque lambda (branchy partition) at n = 10⁶, a difference of ≈ 24 ns for ≈ 22 comparisons of which about half mispredict, so **c_mis ≈ 2.2 ns ≈ 7·c_cmp**. Sequential passes are prefetched, so c_cache only matters for random probes (pivot samples) and for the number of passes over data larger than the cache.

---

## 2. Pillar 1 — small-N kernels

### 2.1 Comparators on a superscalar core

A comparator (a, b) is `c = less(x_b, x_a); (x_a, x_b) = (c ? x_b : x_a, c ? x_a : x_b)`. For register-sized keys this is one compare and two conditional selects: **u = 3 µops, latency ℓ_CE = 2 cycles**, no branch. A network with S comparators and depth D is a DAG of 3S µops whose longest path has 2D cycles.

**Theorem 2.1 (makespan sandwich).** On a core that executes at most W µops per cycle, the minimum time T_W to evaluate the network satisfies

  max(⌈3S/W⌉, 2D) ≤ T_W ≤ ⌈3S/W⌉ + 2D.

*Proof.* Lower bounds: 3S µops at W per cycle; a path of 2D unit-latency µops. Upper bound (Graham's list-scheduling argument): run any greedy schedule that never idles a slot while a µop is ready. Call a cycle *full* if W µops execute, otherwise *partial*. There are at most ⌊3S/W⌋ full cycles. In a partial cycle every ready µop executes, so the longest remaining dependency path shortens by one; there are at most 2D partial cycles. ∎

**Proposition 2.2 (throughput dominance).** In a quicksort, the outputs of a leaf kernel are only stored; no later µop of the sort depends on them. Therefore, if W·(ℓ_load + 2D + ℓ_store) ≤ R, consecutive leaf kernels overlap completely in the reorder window and the steady-state cost of a leaf of size n is (3S + 2n)/W cycles, independent of D.

*Proof.* The program's critical path runs through control flow and partition cursors, never through leaf data. A kernel occupies the window for at most ℓ_load + 2D + ℓ_store cycles after its last µop is renamed; during that time the front end inserts at most W·(ℓ_load + 2D + ℓ_store) further µops. If this does not exceed R, the window never fills because of the kernel, so rename proceeds at full width and the kernel costs exactly its µops. ∎

For n = 16: W·(4 + 20 + 1) = 200 ≪ R. **Consequence: choose the network with the fewest comparators; break ties by depth.** Depth-optimal networks that spend extra comparators are strictly worse in steady state and — by the table below — not better even in isolation at W ≤ 8.

### 2.2 Exact tables

S = comparators, D = critical-path depth (recomputed by ASAP levelling), T_W = makespan in cycles from a critical-path-first µop schedule (an upper bound on the optimum; equal to the lower bound max(⌈3S/W⌉, 2D) wherever the two columns agree). "used" marks the variant in the specification; "alt" is the depth-optimal alternative.

| n | S | D | 2D (W = ∞) | T₄ | T₆ | T₈ | T₁₀ | lower bound at W = 8 | used |
|---|---|---|---|---|---|---|---|---|---|
| 2 | 1 | 1 | 2 | 2 | 2 | 2 | 2 | 2 | yes |
| 3 | 3 | 3 | 6 | 6 | 6 | 6 | 6 | 6 | yes |
| 4 | 5 | 3 | 6 | 6 | 6 | 6 | 6 | 6 | yes |
| 5 | 9 | 5 | 10 | 10 | 10 | 10 | 10 | 10 | yes |
| 6 | 12 | 5 | 10 | 11 | 10 | 10 | 10 | 10 | yes |
| 7 | 16 | 6 | 12 | 14 | 12 | 12 | 12 | 12 | yes |
| 8 | 19 | 6 | 12 | 15 | 13 | 12 | 12 | 12 | yes |
| 9 | 25 | 7 | 14 | 19 | 15 | 14 | 14 | 14 | yes |
| 10 | 29 | 8 | 16 | 23 | 17 | 16 | 16 | 16 | yes |
| 10 | 31 | 7 | 14 | 24 | 18 | 16 | 14 | 14 | alt |
| 11 | 35 | 8 | 16 | 27 | 19 | 18 | 16 | 16 | yes |
| 12 | 39 | 9 | 18 | 30 | 21 | 19 | 19 | 18 | yes |
| 12 | 40 | 8 | 16 | 30 | 21 | 18 | 17 | 16 | alt |
| 13 | 45 | 10 | 20 | 34 | 24 | 21 | 20 | 20 | yes |
| 13 | 46 | 9 | 18 | 35 | 24 | 20 | 19 | 18 | alt |
| 14 | 51 | 10 | 20 | 39 | 27 | 22 | 21 | 20 | yes |
| 14 | 52 | 9 | 18 | 39 | 27 | 22 | 20 | 20 | alt |
| 15 | 56 | 10 | 20 | 42 | 29 | 23 | 22 | 21 | yes |
| 15 | 57 | 9 | 18 | 43 | 29 | 23 | 20 | 22 | alt |
| 16 | 60 | 10 | 20 | 45 | 31 | 24 | 23 | 23 | yes |
| 16 | 61 | 9 | 18 | 46 | 31 | 24 | 21 | 23 | alt |

Reading the table: at W ≤ 8 the size-optimal and depth-optimal variants have the same isolated makespan within one cycle (the latter only wins at W ≥ 10 and only in isolation), while costing 1–2 more comparators forever. The comparator lists are in [spec.md §4.2](spec.md).

Optimality status. Sizes are proven minimal for n ≤ 12 (n ≤ 8 Floyd–Knuth, n = 9, 10 Codish et al. 2014, n = 11, 12 Harder 2019); for 13 ≤ n ≤ 16 they are the best known (n = 16 is Green's network). The minimal depths for n = 2..16 are 1, 3, 3, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 9, 9 (Bundala & Závodný 2014). For n ≤ 9 and n = 11 the chosen network attains both optima simultaneously; for n = 10 and n = 12..16 no network attaining both is known, and the "alt" rows are the smallest known networks of minimal depth.

Against the alternatives (comparisons for one leaf):

| n | network S | ⌈lg n!⌉ | insertion sort, average | insertion sort mispredictions |
|---|---|---|---|---|
| 8 | 19 | 16 | 19.3 | ≈ 8 |
| 12 | 39 | 29 | 41.9 | ≈ 12 |
| 16 | 60 | 45 | 72.6 | ≈ 16 |

A network is oblivious, so it performs **zero** data-dependent branches; by (1) with c_mis ≈ 7·c_cmp, insertion sort at n = 16 costs about 72.6 + 7·16 ≈ 185 comparison-equivalents against 60.

### 2.3 Verification

[verify_networks.py](verify_networks.py) evaluates each network on **all 2ⁿ binary inputs** simultaneously (wire i is a 2ⁿ-bit integer; a comparator is `(A & B, A | B)`), which by the 0-1 principle proves it sorts every input under every strict weak order. It also recomputes S and D, checks that each written layer touches every wire at most once, cross-checks with random permutations and duplicate-heavy inputs, and verifies the hybrid kernel on 48,000 random cases. Result: 21 of 21 networks verified. As a negative control, deleting any single comparator from any network (692 mutants) is always detected, which also shows that every comparator is necessary.

### 2.4 Hybrid schedule for 17 ≤ n ≤ 32

Pure networks stop paying off above 16 inputs: the values no longer fit in registers, and the best known networks need far more comparisons than an adaptive merge. The kernel for 17 ≤ n ≤ 32 sorts the halves ⌊n/2⌋ and ⌈n/2⌉ with networks, reading from the array and writing into a 32-element stack buffer, then merges back with a **bidirectional branchless merge**: one chain takes the smallest ⌊n/2⌋ elements from the fronts, an independent chain takes the largest ⌊n/2⌋ from the backs.

| n | halves | hybrid comparisons | ⌈lg n!⌉ | best known network size |
|---|---|---|---|---|
| 17 | 8 + 9 | 60 | 49 | 71 |
| 20 | 10 + 10 | 78 | 62 | 91 |
| 24 | 12 + 12 | 102 | 80 | 120 |
| 28 | 14 + 14 | 130 | 98 | 155 |
| 32 | 16 + 16 | 152 | 118 | 185 |

(All sixteen rows are in [spec.md §4.3](spec.md).) The hybrid uses 12–19 % fewer comparisons than the best known oblivious network at every size, and its comparison count is exact, not an average: the merge always performs 2·⌊n/2⌋ comparisons.

**Where to stop (ROB criterion).** A merge step is a loop-carried chain load → compare → select of latency λ ≈ 6 cycles. The bidirectional merge of m elements has two chains of ⌊m/2⌋ steps, so it stays in the window for about 3m cycles. By Proposition 2.2 it is absorbed while W·3m ≤ R, that is **m ≤ R/(3W) ≈ 25–32** for R ≈ 600–770 and W = 8. Above that, leaves become latency-bound and another partition level is cheaper. *Measured:* the kernel threshold T_SMALL = 32 gives 7.64 ns/element at n = 10⁶ against 7.92 for 24 and 8.43 for 16, so the specification uses 32, the largest size the two-network scheme supports.

*Measured kernel speed* (fresh random arrays sorted back to back, ns per element): n = 8: 0.60; n = 16: 0.74; n = 24: 1.16; n = 32: 1.25 — against 4.3–6.4 for libc++ `std::sort` and 4.3–6.9 for pdqsort (§6).

---

## 3. Pillar 2 — partitioning and pivots

### 3.1 The partition pass

The core uses the cyclic branchless Lomuto partition: one forward scan, a hole that travels with the read cursor, and a write cursor advanced by the comparison result. Per element: 2 loads, 1 compare, 2 stores, 1 add. Its only loop-carried dependency is the 1-cycle add on the write cursor, so by (2) it is bound by store throughput (two stores per element), which predicts ≈ 1 element per cycle in L1. It performs exactly one predicate evaluation and two moves per element, no data-dependent branch, and needs no offset buffer or block bookkeeping.

*Measured* (ns per element per pass, random u64, median pivot):

| variant | n = 8·10³ (L1) | n = 2·10⁵ (L2) | n = 8·10⁶ |
|---|---|---|---|
| **cyclic Lomuto** | **0.276** | **0.361** | **0.368** |
| cyclic Lomuto, two elements per chain step | 0.323 | 0.357 | 0.365 |
| BlockQuicksort / pdqsort scheme (offset buffers, B = 64) | 0.354 | 0.413 | 0.427 |
| single-store bidirectional "gap" partition, B = 64 / 128 | 0.417 / 0.385 | 0.430 / 0.400 | 0.441 / 0.407 |
| two-chain bidirectional Lomuto + block swap | 0.302 | 0.396 | 0.408 |

Three conclusions, two of them negative:

1. Cyclic Lomuto is 13–22 % faster per pass than the BlockQuicksort scheme that pdqsort uses (timed here with my own implementation of that scheme, not pdqsort's code). This is the partition improvement the specification adopts. Its cost is that it destroys existing order in the "≥" side; presortedness is therefore handled before the core (§4), not inside it.
2. **Negative.** A partition that stores each element exactly once (stash 2B elements, write every element to whichever end it belongs, read from the side whose gap is smaller) is correct, in-place and uses half the stores, but is 10–50 % slower here: the store address depends on a conditional select, and the per-block side choice costs more than the saved store.
3. **Negative.** Running two independent Lomuto chains from both ends does not help, which confirms that the bound is store throughput, not the dependency chain.

Since the per-pass cost is at the hardware bound, the remaining lever is the **number of passes**: pivot quality (§3.2) and equal keys (§3.3).

Cache behaviour. A pass is two forward streams. Data larger than the cache is scanned once per level for lg(n·w/M) levels (w = element size, M = cache size); the trailing write cursor re-touches about half of the lines, so the top levels pay ≈ 1.5 line transfers per line. This is the measured step from 0.28 to 0.36 ns.

### 3.2 Pivot selection: the recursive pseudomedian

The pivot is the *pseudomedian of k = 3ʰ samples*: h = 0 is one uniformly random element; level h is the median of three independent level-(h − 1) pseudomedians. The median of three is computed without branches from three comparisons (index selection by two conditional selects). Sampling positions are independent and uniform on the subarray, so the statements below hold **for every input**, in expectation over the algorithm's own randomness.

Let X_h ∈ [0, 1] be the relative rank of the pivot and g(p) = 3p² − 2p³.

**Theorem 3.1 (exact law).** For distinct keys in a subarray of size s and every j, P[rank(pivot) ≤ j] = g∘ʰ(j/s) (g iterated h times).

*Proof.* h = 0: uniform. Step: the median of three independent values with common CDF F is ≤ t exactly when at least two are, which has probability 3F²(1 − F) + F³ = g(F). ∎

**Theorem 3.2 (tail bound).** For δ ≤ 1/3, P[X_h ≤ δ] ≤ (3δ)^(2^h)/3, and symmetrically for the upper tail.

*Proof.* g(p) ≤ 3p², so 3·g(p) ≤ (3p)². By induction 3·g∘ʰ(δ) ≤ (3δ)^(2^h). ∎

So the probability that a partition is more lopsided than 1 : 7 is at most (2/3)(3/8)^(2^h): 9.4 % for median-of-3, 1.3 % for the ninther, 2.6·10⁻⁴ for 27 samples, 1.0·10⁻⁷ for 81. The exact values from Theorem 3.1 are 8.6 %, 1.1 %, 1.7·10⁻⁴ and 4.5·10⁻⁸.

*Remark (duplicates).* For arbitrary keys the same computation bounds the pivot's *value*: if U is a set of elements closed upwards in the key order, the median of three is in U exactly when at least two of the three are, so P[pivot ∈ U] = g∘ʰ(|U|/s). This is the form used in §3.3.

**Theorem 3.3 (variance).** Var X₀ = 1/12, Var X₁ = 1/20, Var X₂ = 41/1540, Var X₃ = 40145207/3080806300 ≈ 0.013031, and Var X_{h+1}/Var X_h → 4/9. Hence Var X_h = Θ(k^(−log₃(9/4))) = Θ(k^(−0.7381)).

*Proof.* The exact values are polynomial integrals of (x − ½)² against the density (g∘ʰ)′. For the limit, g(½) = ½ and g′(½) = 3/2: one level stretches the CDF by 3/2 around the median, so deviations of the pivot contract by 2/3 and variances by 4/9 once the law is concentrated. ∎

A true median of k samples has variance 1/(4(k + 2)): the pseudomedian extracts k^0.738 "effective" samples from k.

**Entropy loss.** If a partition splits at relative rank X, the two subproblems have total ideal cost a·n·lg n − a·n·H₂(X), where H₂ is the binary entropy. A quicksort whose pivot law is X therefore costs a·n·lg n / E[H₂(X)] to leading order (Roura's continuous master theorem). Define the loss ε_h = 1 − E[H₂(X_h)].

| h | k = 3ʰ | Var X_h | leading coefficient 1/E[H₂] | ε_h | P[X < 1/8] | P[¼ ≤ X ≤ ¾] |
|---|---|---|---|---|---|---|
| 0 | 1 | 0.083333 | 1.3863 | 0.27865 | 1.25·10⁻¹ | 0.5000 |
| 1 | 3 | 0.050000 | 1.1883 | 0.15843 | 4.30·10⁻² | 0.6875 |
| 2 | 9 | 0.026623 | 1.0880 | 0.08091 | 5.38·10⁻³ | 0.8688 |
| 3 | 27 | 0.013031 | 1.0401 | 0.03859 | 8.65·10⁻⁵ | 0.9753 |
| 4 | 81 | 0.006072 | 1.0181 | 0.01774 | 2.25·10⁻⁸ | 0.9991 |
| 5 | 243 | 0.002759 | 1.0081 | 0.00801 | 1.5·10⁻¹⁵ | 1.0000 |
| 6 | 729 | 0.001239 | 1.0036 | 0.00358 | 6.9·10⁻³⁰ | 1.0000 |
| 7 | 2187 | 0.000553 | 1.0016 | 0.00160 | — | 1.0000 |

The rows h = 1 and h = 2 reproduce the classical 1.188·n·lg n (median of 3) and 1.088·n·lg n (ninther). For large h, ε_h ≈ 0.467·(4/9)ʰ.

**Theorem 3.4 (optimal sample size).** Let a be the cost of partitioning one element and b the cost of one sample (1.5 comparisons, one random access, one PRNG step), β = b/a. The excess cost of one node of size n over the ideal a·n·lg n is

  J_n(h) = a·n·ε_h + b·3ʰ.

J_n(h + 1) < J_n(h) exactly when n > n_h := 2β·3ʰ/(ε_h − ε_{h+1}). The thresholds are increasing, so the optimal height is h*(n) = #{j ≥ 0 : n > n_j}, with

  n₀, n₁, … = β·(17, 77, 425, 2589, 16647, 109893, 734368, 4934787, …), n_{h+1}/n_h → 27/4.

Consequently h*(n) = log_{27/4} n + O(1) and **k*(n) = Θ(n^(log 3 / log 6.75)) = Θ(n^0.5753)**; explicitly k* ≈ (0.345·n/β)^0.5753. With this choice the total excess over all levels is O(n), so the core performs **n·lg n + O(n)** comparisons on random input — leading constant 1, against 1.188 and 1.088 for fixed samples of 3 and 9.

*Proof.* The recurrence T(n) = a·n + b·k + E[T(Xn) + T((1 − X)n)] with the ansatz T(m) = a·m·lg m + R(m) gives R(n) = J_n(h) + E[R(Xn) + R((1 − X)n)], where J_n(h) = a·n·ε_h + b·3ʰ. The threshold is the solution of J_n(h + 1) = J_n(h). Asymptotically ε_h − ε_{h+1} ≈ (5/9)·0.467·(4/9)ʰ, so n_h ∝ (27/4)ʰ. Let α = log₃(3)/log₃(27/4) ≈ 0.5753; with h = h*(m) at every node of size m, J_m(h*(m)) ≤ A·m^α for a constant A. By concavity of t ↦ t^α on (0, 1), μ_α := inf_{h≥1} E[X_h^α + (1 − X_h)^α] > 1 (in fact μ_α ≥ E[X₁^α + (1 − X₁)^α] > 1.27). Choosing D ≥ A/(μ_α − 1) and C large enough to cover the base cases m ≤ T_SMALL, induction gives R(m) ≤ C·m − D·m^α: indeed, A·m^α + E[C·m − D·(X^α + (1 − X)^α)m^α] ≤ C·m − D·m^α − (D(μ_α − 1) − A)m^α ≤ C·m − D·m^α. Adding Rule C (which fires on distinct keys with doubly-exponentially decaying probability g∘ʰ(1/8) and therefore contributes at most O(n) comparisons in total) and the budget fallback (Proposition 3.7, O(n^0.74·lg n)) preserves the leading term: **E[C(n)] = 1.000·n·lg n + O(n)** (numerically +0.60·n for T_SMALL = 32, β = 2, approaching lg(n!) = n·lg n − 1.44·n to within an additive ~2.04·n), strictly beating median-of-3 ((12/7)·ln 2 ≈ 1.1883·n·lg n) and Tukey's ninther ((12600/8027)·ln 2 ≈ 1.0880·n·lg n) by Θ(n·lg n). ∎

*The same optimisation for a true median of k:* ε ≈ 0.7213/(k + 2) gives k* = (0.72·n/β′)^(1/2), the Θ(√n) rule of Martínez and Roura. The pseudomedian needs a larger sample (exponent 0.575 against 0.5) but each sample costs 1.5 branch-free comparisons and no data movement, whereas an exact median costs more comparisons, mispredicts, or must move the sample.

*Choice of β.* b ≈ 1.5 comparisons + PRNG + one uncached load ≈ 2a, so β = 2: use 3 samples for n ≤ 154, 9 for n ≤ 850, 27 for n ≤ 5178, 81 for n ≤ 33294, 243 for n ≤ 219786, 729 for n ≤ 1468736, 2187 for n ≤ 9869574, then one more level per factor 27/4. *Measured:* β ∈ {1, 2, 3} are within noise of each other (7.58–7.79 ns at n = 10⁶) and β = 4 is 4 % slower, as expected from a flat optimum. For comparison: pdqsort and libc++ use 3 samples below 128 and 9 above, for every n. Rust's ipnsort and driftsort use, to my reading of their source, a recursive pseudomedian with one more level per factor 8 in n (k ≈ n^0.53); that heuristic is within one level of the optimum derived here for 10² ≤ n ≤ 10⁹, which this theorem explains, and it under-samples beyond.

*Measured comparisons on random input:* 20.55·n at n = 10⁶ = 1.031·n·lg n, against 22.14·n for pdqsort and 22.10·n for libc++ (lg n! = 18.49·n).

### 3.3 Equal keys: fat partitioning on demand

A node of size s with pivot value u partitions as `[< u] u [≥ u]`. Two rules decide when to spend a second pass that strips the elements equal to u.

- **Rule A (ancestor equality, from pdqsort).** If the pivot is not greater than the pivot of the nearest ancestor on whose right side this subarray lies, every element equals or exceeds u; partition once by `!(u < x)` into `[= u][> u]` and continue with the right part only.
- **Rule C (strip on imbalance, new).** Otherwise partition by `x < u`. If fewer than ⌊s/8⌋ elements are smaller than u, immediately partition the right side by `!(u < x)`; the elements equal to u are final.

A partition is then called *bad* if the largest remaining subproblem exceeds s − ⌊s/8⌋; bad partitions consume the fallback budget (§3.4). Rule C costs nothing on balanced partitions. On distinct keys it wastes one pass with probability P[X_h < 1/8] (4.3 % at h = 1, 0.5 % at h = 2), under 1 % of total work; in exchange a heavy value is removed the first time it produces an imbalance instead of waiting to be drawn a second time, and a truly bad pivot is told apart from a heavy one before the budget is charged.

**Lemma 3.5 (central pivots shrink everything).** Let lt, eq, gt be the numbers of elements of S less than, equal to and greater than the pivot value. If lt ≤ 3s/4 and gt ≤ 3s/4, then after the round every element is either final or in a subarray of size at most 7s/8.

*Proof.* If Rule A fires, the equal elements are final and the remainder has size gt ≤ 3s/4. Otherwise, if lt < ⌊s/8⌋ Rule C fires: the equal elements are final, the left part has size lt < s/8 and the right part gt ≤ 3s/4. If lt ≥ ⌊s/8⌋, the left part has size lt ≤ 3s/4 and the right part s − 1 − lt ≤ s − 1 − ⌊s/8⌋ ≤ 7s/8. ∎

**Theorem 3.6 (entropy adaptivity).** For every input with multiplicities n_v, the core without budget performs at most

  16.1·n·H + 31.1·n

comparisons in expectation.

*Proof.* Call a round *central* if its pivot value satisfies lt ≤ 3s/4 and gt ≤ 3s/4. The elements x with more than 3s/4 elements below them form an upward-closed set of fewer than s/4 elements, so by the remark after Theorem 3.2 the pivot falls in it with probability at most g∘ʰ(¼) ≤ g(¼) = 5/32; symmetrically for the lower side. Hence every round on more than 32 elements is central with probability π ≥ 1 − 2·(5/32) = 0.6875, whatever happened before, because each round draws fresh samples.

Fix a value v with m = n_v copies. Both partition predicates treat equal elements alike, so at every moment all copies of v that are not yet final lie in one subarray; copies become final by being a pivot, by being stripped, or by reaching a kernel. Order the copies x₁, …, x_m by the time they become final. When x_i becomes final the copies x_i, …, x_m are still in its subarray, whose size is therefore at least m − i + 1. By Lemma 3.5 the subarray containing x_i shrinks by a factor 7/8 in every central round in which x_i does not become final, so x_i takes part in at most log_{8/7}(n/(m − i + 1)) + 1 central rounds. Summing over i and using m! ≥ (m/e)^m,

  Σ_i [log_{8/7}(n/i) + 1] ≤ m·log_{8/7}(n/m) + m·(log_{8/7} e + 1).

Summing over v gives at most n·(H/lg(8/7) + 8.49) = n·(5.19·H + 8.49) central (element, round) incidences on every sample path. Let N(x) be the number of rounds containing x and K(x) the number of central ones. The process (central rounds among the first t) − π·t is a submartingale and N(x) ≤ n is a stopping time, so E[N(x)] ≤ E[K(x)]/π. A round on a subarray of size s ≥ 33 costs at most 1 + 1.5(k − 1) + 2(s − 1) ≤ 2.13·s comparisons, and kernels cost at most 4.75 comparisons per element (152 for 32 elements). Total: (2.13/0.6875)·n·(5.19·H + 8.49) + 4.75·n ≤ 16.1·n·H + 31.1·n. ∎

Since lg(n!/Π n_v!) ≥ n·H − O(n) comparisons are necessary, the bound is optimal up to the constant. The constants in the theorem are deliberately crude; *measured* comparisons at n = 10⁶: 5.20·n for 16 equiprobable values (H = 4; pdqsort 6.06·n, libc++ 6.87·n) and 14.7·n for Zipf(1) keys (pdqsort 15.2·n).

**Proposition 3.7 (the budget costs o(n) in expectation).** With the budget of §3.4 the expected number of comparisons is at most that of Theorem 3.6 plus O(n^0.74·lg n).

*Proof.* Couple the budgeted and unbudgeted processes on the same samples: the budgeted one performs a subset of the partition rounds, plus heapsorts. A round is bad only if lt > s − ⌊s/8⌋ or gt > s − ⌊s/8⌋ (if neither holds, the case analysis of Lemma 3.5 gives children of at most s − ⌊s/8⌋ elements), which by the upward-closed-set argument has probability at most p = 2·g(1/8) = 11/128 ≈ 0.0859 for every subarray. Fix an element. Its path contains at most G = ⌊log_{8/7}((n − 7)/26)⌋ + 1 ≤ 5.1909·lg n good rounds (§3.4), so its budget B = ⌊lg n⌋ + 1 is exhausted only if at least B of the first B + G rounds are bad: a binomial tail with B/(B + G) ≥ 1/(1 + 1/lg(8/7)) ≈ 0.1615 > p, bounded by Chernoff's inequality by exp(−(B + G)·D(0.1615 ‖ 0.08594)) ≤ n^(−0.264) ≤ n^(−0.26). (The exact binomial tail is below 9.0·10⁻⁴ for every n ≥ 100.) An element whose budget is exhausted pays at most 2·lg n heapsort comparisons. ∎

With a deterministic PRNG seed the expectation statements are heuristic; the next two theorems are unconditional.

### 3.4 Worst case and stack depth

Every top-level call of the core on m elements receives a budget of ⌊lg m⌋ + 1. A bad partition decrements the budget passed to both children. A node that is reached with budget 0 and more than T_SMALL elements is sorted by heapsort.

**Theorem 3.8 (worst case).** For every input and every strict weak order, the core performs at most 15.2·n·lg n + O(n) comparisons and O(n log n) moves.

*Proof.* Along any root-to-leaf path each partition round either leaves all subproblems with at most s − ⌊s/8⌋ ≤ (7s + 7)/8 elements (good) or decrements the budget (bad). A good round maps s − 7 to at most (7/8)(s − 7), so there are at most ⌊log_{8/7}((n − 7)/26)⌋ + 1 < 5.1909·lg n good rounds above the kernel threshold (including the final good round that crosses ≤ 32), and at most ⌊lg n⌋ + 1 bad rounds before the node is handed to heapsort; the recursion tree has height at most 6.1909·lg n + 1. The nodes of one level are disjoint, and on the fast path a round costs at most 2.08·s ≤ 2.13·s comparisons, so one level costs at most 2.13·n. Heapsort runs on disjoint subarrays and costs at most 2·m·lg m each, kernels at most 4.75·n in total. Sum: 2.13·n·(6.1909·lg n + 1) + 2·n·lg n + 4.75·n ≤ 15.19·n·lg n + O(n) < 15.2·n·lg n + O(n). (On the generic path with leaf limit 20 and crossing-pointer partition, rounds at 21 ≤ s ≤ 32 cost up to 2.19·s, raising the bound slightly to 15.25·n·lg n + O(n).) ∎

*Measured:* McIlroy's adaptive adversary, run directly against the core, forces 3.2–3.8·n·lg n comparisons for n = 10² … 10⁶ (the fallback engages as designed); run against the whole algorithm it is neutralised by the scanner, which sees the adversary's answers as one ascending run and finishes in n + O(1) comparisons. The classical median-of-3 killer sequence costs 11.3·n comparisons at n = 10⁶ (pdqsort 22.6·n, libc++ 58.8·n).

**Theorem 3.9 (stack).** The core recurses on the smaller side and iterates on the larger, so its recursion depth is at most ⌊lg n⌋. The pivot recursion has depth h ≤ log₃ n. Heapsort and the kernels use O(1) words plus a 32-element buffer.

*Expected mispredictions.* The core's data-dependent branches are per node, not per element: loop exits, Rule A and C tests, the smaller-side choice and the kernel dispatch. With leaves of average size ≈ 24 there are ≈ n/24 leaves and as many internal nodes, hence about n/8 mispredictions in total at ≈ 3 per node (a model estimate, not a counter measurement), against ≈ 0.5·n·lg n for a branchy quicksort. In the units of (1) this is the difference between c_mis·n/8 and c_mis·n·lg n/2, a factor 4·lg n.

---

## 4. Pillar 3 — runs and presortedness

### 4.1 The scanner

The driver cuts the input into *pieces*, left to right. A piece is either **S** (sorted ascending, after an in-place reversal if it was descending) or **U** (unsorted). With ℓ = ℓ(n) the minimum run length (§4.4), a probe at position i does the following.

1. **Prefilter.** Compare the four adjacent pairs of a[i..i+5) in both directions (8 comparisons, branch-free), giving d = number of strict descents and u = number of strict ascents. If d > 0 and u > 0, fail.
2. **Strict extension.** Extend the maximal weakly monotone run from i, with the direction fixed by the first strict inequality (an all-equal prefix followed by a descent continues as a descending run).
3. **Tolerant extension** (§4.3), if the strict run has at least 8 elements and did not reach the end.
4. If the resulting chain has at least ℓ elements it becomes an S piece, followed by a U piece holding its outliers; otherwise the probe fails.

A failed probe emits a U piece of length max(ℓ, elements examined) and the next probe starts after it. Adjacent U pieces are concatenated lazily on the merge stack, so on unstructured input the whole array becomes one U piece and is passed to the core in one call, without a merge and without scratch memory.

Descending runs are *weakly* descending: the sort is unstable, so reversing a non-increasing run is legitimate. This makes descending inputs with duplicates linear, which strictly descending detection (pdqsort, ipnsort, driftsort) cannot do.

**Theorem 4.1 (overhead on random input).** On a uniformly random permutation the scanner performs at most 8.05 comparisons per probe in expectation, hence at most 8.05·⌈n/ℓ⌉ in total, and its only poorly predicted branch is taken with probability 1/60 per probe.

*Proof.* A failed or successful probe consumes at least ℓ elements, so there are at most ⌈n/ℓ⌉ probes. Let E be the event that no probe's tolerant scan reaches streak − i ≥ ℓ (or succeeds with w − i ≥ ℓ). Reaching streak − i ≥ ℓ requires a monotone subsequence of length at least ⌈0.8ℓ⌉ ≥ 26 inside at most ℓ + 8 consecutive random elements, so P[Eᶜ] ≤ (n/ℓ)·2·C(ℓ + 8, ⌈0.8ℓ⌉)/⌈0.8ℓ⌉! (below 10⁻¹⁹ at ℓ = 32 and exp(−Ω(n^(2/3)·ln n)) asymptotically). On E, every probe stops strictly before i + ℓ and fails with step ℓ, so the next probe starts on elements that no earlier probe has examined, whose relative order is still uniformly random; on Eᶜ the deterministic O(n) scanner bound contributes O(n)·P[Eᶜ] = o(1) to the total expectation. For an unexamined probe, the prefilter always spends 8 comparisons and passes iff the first five elements are monotone, probability 2/5! = 1/60. Given that, the strict extension makes at most Σ_{j≥5} 5!/j! + 1 < 2.2 further comparisons in expectation (the run reaches length j with conditional probability 5!/j!, plus one plateau test). Tolerant mode needs a strict run of length 8, probability 2/8! < 5·10⁻⁵. While the chain is shorter than 32 the outlier budget allows fewer than 8 outliers, so no backtrack can trigger and at most 40 elements are examined at 2 comparisons each; a chain of 32 requires a monotone subsequence of length 32 among at most 40 consecutive random elements, probability at most 2·C(40, 32)/32! < 10⁻²⁷. Total per probe: 8 + 2.2/60 + 80·5·10⁻⁵ + o(1) < 8.05. ∎

With ℓ = n^(2/3) this is 8.05·n^(1/3): about 800 comparisons at n = 10⁶, against 2·10⁷ for the sort. In the worst case (any input) the scanner is still linear: every element is examined by one probe, the strict extension costs one comparison per element, and the tolerant extension O(1) (§4.3). *Measured:* enabling the scanner changes the running time on random input by less than the run-to-run noise at n = 10⁵, 10⁶ and 10⁷.

### 4.2 Run adaptivity

Define the *canonical decomposition* of the input greedily from the left into maximal weakly monotone runs (direction by first strict inequality), and let r be their number.

The pieces are merged by a Powersort stack (Munro & Wild 2018): each boundary between consecutive pieces gets a power computed from the positions of the two pieces' midpoints, and the stack is collapsed while its top has power at least the new one. The merge of two stack entries is *logical*:

- U + U: concatenate (no work).
- S + U: if the S run is *pristine* (exactly as delivered by the scanner) and too small (§4.4), **melt** it into the U run; otherwise quicksort the U run and merge.
- S + S: physical merge (§4.5).

At the end a remaining U run is quicksorted.

**Theorem 4.2.** With scratch for min(left, right) elements available, the algorithm runs in O(n + n·lg r) time and comparisons. In particular it is linear for every input with O(1) runs: sorted, reversed, all-equal, organ-pipe, rotated, and sawtooth inputs with O(1) teeth.

*Proof.*
*(a) Probes.* The strict extension from any position i inside a canonical run R reaches at least the end of R, because the suffix of R from i is weakly monotone and the extension is maximal. If the prefilter fails, R ends within the five examined elements. In every case the span consumed by a probe, other than the last, contains the end of the canonical run it started in. Spans are disjoint, so there are at most r probes and at most p ≤ 2r pieces.

*(b) Unsorted mass.* A failed probe has a chain shorter than ℓ and, by the outlier budget, fewer than ℓ/4 + 10 outliers, so its U window has at most max(ℓ, 1.25·ℓ + 10) ≤ 2ℓ elements. By Lemma 4.3 the outlier blocks of successful tolerant scans contain at most 2c₀·r elements in total, and a single block at most c₀·r. Hence the total length of base U windows is at most min(n, 2r·(ℓ + c₀)).

*(c) Accounting.* Give a U run of length x the potential Φ(x) = c·x·lg x, where c·x·lg x bounds the cost of the core on x elements (Theorem 3.8). Concatenation: Φ(x + y) − Φ(x) − Φ(y) = c·(x + y)·H₂(x/(x + y)) ≤ c·(x + y). Melting a sorted run of length s into a U run of length u, m = s + u, under the rule s·(⌊lg m⌋ + 1) < κ·m: Φ(m) − Φ(u) = c·[s·lg m + u·lg(1 + s/u)] ≤ c·[κ·m + s·lg e] ≤ c·(κ + 1.45)·m. A physical merge costs at most m − 1 comparisons plus O(lg m) for trimming, and the quicksort it may trigger is paid by the potential. So every stack merge of total length m costs O(m) amortised, and all quicksorts together cost Σ Φ(base windows) plus those merge charges.

*(d) Sum.* Powersort's merge cost is at most n·(H_p + 2) ≤ n·(lg(2r + 1) + 2), where H_p is the entropy of the piece lengths. The failed-probe windows have initial potential at most c·min(n, 2rℓ)·lg(2ℓ). With ℓ ≤ n^(2/3) + 32: if r ≤ n^(1/6) this is O(n^(5/6)·lg n) = o(n); otherwise lg n < 6·lg r and it is O(n·lg r). The outlier blocks have initial potential at most c·2c₀·r·lg(c₀·r) = O(n·lg r) for r ≥ 2 and none for r = 1. The scan itself is O(n). ∎

The bound is optimal: there are at least r^(n − r) permutations with at most r runs, so Ω(n·lg r) comparisons are necessary for r ≤ n/2.

Exact counts for one run (asserted by the test plan): a sorted, a reversed and an all-equal input of length n ≥ 33 each cost exactly **n + 3 comparisons** (8 in the prefilter, n − 5 in the extension), with 0, ⌊n/2⌋ and 0 swaps. pdqsort and libc++ need 2n to 3n comparisons on the same inputs.

### 4.3 Tolerant chains: outliers extracted in place

After a strict run a[i..j), the scan continues with a write cursor w (the chain is a[i..w)) and a read cursor k (the outlier block is a[w..k)). "y follows x" means !less(y, x) for ascending and !less(x, y) for descending chains. For each next element x:

- **accept** if x follows the chain's last element: swap a[w] ↔ a[k], advance both. The outlier that sat at w moves to k; the outlier block stays contiguous and only rotates.
- **evict** if x does not follow the last element but follows the one before it: x replaces the last element, which becomes an outlier. This is the right decision for an isolated too-large value.
- **reject** otherwise: x stays where it is and joins the outlier block.

This is a Lomuto partition with a data-dependent predicate: the chain is extracted and compacted **in place, with no buffer**, and each accepted element is moved at most once. The scan ends when

- the outliers exceed a quarter of the chain (budget), or
- 8 consecutive untouched rejects occur and **backtracking** fails, or
- 32 consecutive non-accepts occur.

Backtracking handles a block of too-large values that were accepted before the truth could be known: if one of the first three rejected elements follows the chain element c ≤ 8 positions below the top, and the 8 rejected elements contain a chain of at least 6 elements from that anchor with at least one strict step, the top c chain elements are dropped into the outlier block (they are adjacent to it, so this moves nothing) and scanning resumes at the first rejected element. When the scan ends, the trailing untouched rejects are *not* part of this probe: they were never moved, so the next probe starts exactly at a true run boundary.

**Lemma 4.3.** There is an absolute constant c₀, depending only on the scanner constants, such that a tolerant scan whose span meets q canonical runs leaves at most c₀·q outliers. Each canonical run is met by the spans of at most two probes. Every element costs O(1) comparisons in a tolerant scan.

*Proof.* Let R be a canonical run and B the block of its elements inside the span. Outliers arise in three ways: an element is rejected and never accepted later; a chain end is evicted; a successful backtrack drops at most 8 chain elements.

*R has the scan's direction (or is a plateau).* If an element of B is accepted or evicts, it becomes the chain end, the next element of B follows it and is accepted, and so on to the end of B. So the non-accepted elements of B are a prefix of rejects followed by at most one eviction. Eight rejects in a row trigger a backtrack: if it fails, the scan ends before them; if it succeeds, the anchor is accepted and the rest of B with it. Hence R contributes at most 8 rejects, one eviction and one backtrack.

*R has the opposite direction.* Elements of B weakly move the wrong way. An element of B can be accepted only as the first of B or as a tie with the chain end; after such a tie the last two chain elements are equal and no later element of B can evict. So the evictions inside B are consecutive non-accepts, fewer than 32 by the hard stop; and once an element of B is rejected, all later ones are rejected or are ties. Eight consecutive rejects that all lie in R cannot pass the backtrack test, which demands a strict step in the scan's direction, so the scan ends there. A successful backtrack whose 8-element window starts in R therefore finds R ending inside that window; since the windows of successive backtracks start at strictly increasing positions (the anchor is always accepted after a backtrack), at most 8 of them start in R and at most 7 more overlap its beginning. Each restarts at most one block of fewer than 32 evictions and 8 rejects.

Counting crudely, c₀ ≤ 16·(32 + 8 + 8) < 800; the same-direction case alone gives 17. For the second claim, a span that starts in R contains the end of R, and spans are disjoint, so at most one further span, starting earlier, can reach into R. For the third, a step costs at most 2 comparisons and a backtrack attempt at most 45; a failed attempt ends the scan and a successful one is followed by an accept at a new position. ∎

The constant c₀ only enters lower-order terms. For the inputs that motivate the scanner it is tiny: an organ pipe leaves 1 outlier, a sawtooth none (measured).

**Theorem 4.4 (outliers).** Let n ≥ 64 and let the input be weakly ascending (or weakly descending) except for K ≤ n/9 elements with arbitrary values, such that the first 8 elements are clean and not all equal (so the strict extension commits to the true direction before reaching the first outlier), and any two outliers are at least 5 positions apart. Then the algorithm performs n + O(K·lg n) comparisons and O(n + K·lg K) moves. This is linear for K = O(n/lg n) and optimal in general.

*Proof.* Let c_j be the last clean element before an outlier x and c_{j+1} the next. If x follows c_j it is accepted; then c_{j+1} either follows x (x stays, legitimately) or follows c_j and evicts x. If x does not follow c_j but follows c_{j−1}, it evicts c_j and the chain continues through c_{j+1}. Otherwise x is rejected and c_{j+1} is accepted. In each case at most one element per outlier leaves the chain and no two non-accepts are adjacent, so no backtrack or hard stop occurs; after the o-th outlier the chain has at least 4o + 4 elements, which satisfies the budget. The scan therefore reaches the end and returns one S piece of n − K′ elements and one U piece of K′ ≤ K elements, using at most n + 2K + 8 comparisons; n − K′ ≥ 8n/9 ≥ ℓ(n), and the melt rule keeps a run of that size. The core sorts the U piece in O(K·lg K). The final merge is one-sided (§4.5): Σ over outliers of 2·lg(gap) + O(1) ≤ K·(2·lg(n/K) + O(1)) comparisons by concavity, and each element moves at most once. Lower bound: lg(C(n, K)·K!) = Ω(K·lg n). ∎

*Measured* at n = 10⁶: a sorted array with 1 % random swaps costs 1.75 ns and 2.29 comparisons per element (pdqsort 4.9 ns and 16.0 comparisons, libc++ 5.3 ns); the same with √n swaps 0.67 ns and 1.06 comparisons; reversed with 1 % swaps 1.8 ns (pdqsort 11.1). The scanner returns exactly one S and one U piece in all three cases. Random-value overwrites at 5 % density, which violate the spacing hypothesis, give 11 S pieces and 5.6 ns against 11.9. At n = 10⁷ the 1 % swap input (2·10⁵ displaced elements, enough for clusters to appear) splits into 8 chains and costs 3.9 ns against 5.7 for pdqsort; see §7.

### 4.4 The min-run law and the melt rule

Let κ be the cost of moving one element through one merge level divided by the cost of moving it through one quicksort level (including its share of kernels). Sorting n elements that consist of r equal runs costs κ·lg r per element by merging and lg n by ignoring the runs.

**Law 4.5.** Merging pays iff r < n^(1/κ), i.e. iff the runs are longer than **ℓ(n) = n^(1 − 1/κ)**.

*Measured:* a merge level costs ≈ 1.0 ns per element (lookahead merge, §4.5) and a quicksort level 7.64/19.9 ≈ 0.38 ns, so κ ≈ 2.6. The specification takes κ = 3, ℓ(n) = max(32, ⌊n^(1/3)⌋²). Validation: for 250 runs of 4000 at n = 10⁶ (r above n^(1/3) = 100), an earlier build with ℓ = √n merged them and took ≈ 8.7 ns/element, more than quicksorting random data (7.64); with κ = 3 the scanner declines those runs and the same input takes 4.8 (pdqsort 6.7, libc++ 7.5). A faster merge lowers κ and extends the range: with the 4-chain merge of §4.5 (κ ≈ 1.3) runs as short as n^(1/4) would pay.

**Melt rule.** When a sorted run of length s meets an unsorted run of length u (m = s + u), the alternatives are: quicksort u and merge, cost ≈ u·lg u + κ·m; or demote s and quicksort everything later, cost ≈ m·lg m. The difference is s·lg m + u·lg(1 + s/u) − κ·m ≈ s·(lg m + 1.44) − κ·m, so the run is demoted iff

  s·(⌊lg m⌋ + 1) < κ·m.

At n = 10⁶ a sorted stretch must be about 15 % of the merge to be kept. This is what makes the scanner safe: an accidental run inside random data is absorbed instead of forcing a κ·m merge.

**Only pristine runs may melt.** If a run that already absorbed quicksort work could be demoted, its elements would be quicksorted again; nesting this at sizes growing by the factor (lg m + 1)/κ gives inputs on which total work is Θ(n·lg² n/lg lg n). Restricting demotion to runs that come straight from the scanner (cost so far: O(s) comparisons) guarantees that **every element is quicksorted at most once**, which is what Theorem 5.1 needs. For the same reason, after the first failed scratch allocation the driver stops quicksorting for merges and defers everything to one final quicksort.

### 4.5 Merge kernels as dependency chains

The textbook branchless merge step is `c = less(*r, *l); *out++ = c ? *r : *l; r += c; l += !c`. The next loads depend on the updated cursors: a loop-carried chain compare → add → load of latency λ ≈ 6–7 cycles. By (2) the loop is latency-bound at λ cycles per element although it has only ≈ 7 µops.

*Measured* (ns per output element, two sorted random u64 runs of equal length):

| merge loop | n = 4·10³ | n = 2·10⁵ | n = 4·10⁶ |
|---|---|---|---|
| classic branchless, 1 chain | 1.58 | 1.66 | 1.67 |
| **lookahead** (heads in registers, both successors loaded before the compare resolves) | 0.94 | 0.97 | 0.99 |
| 2 chains (front + back) | 0.79 | 0.84 | 0.85 |
| **4 chains** (co-rank split, each half front + back) | **0.41** | **0.45** | **0.46** |

The classic loop runs at 1.6 ns ≈ 7 cycles per element, as the model predicts. A branchy merge compiled from `if`/`else` source was if-converted by the compiler and timed identically.

*Lookahead.* Keep the two head values in registers and load both successors at the start of the iteration. The value needed two iterations ahead is then available after compare + add + load of the *previous* iteration, so the recurrence is t_{i+1} ≥ t_{i−1} + 7: about 3.5 cycles per element instead of 7 (measured: 4.2). This variant works in place with scratch for the shorter run and is the specification's default.

**Theorem 4.6 (k-chain merge).** Let L and R be sorted, m = |L| + |R|. For any 0 ≤ t ≤ m there are i + j = t with L[0..i) ∪ R[0..j) equal to the t smallest elements, found by binary search in O(lg m) comparisons (co-ranking). Splitting at t = m/2 gives two independent merges; running each from both ends gives four dependency chains for min(i, j, |L| − i, |R| − j) steps (with each remaining half finishing with two chains), so on balanced co-ranks (i ≈ j ≈ m/4) the latency bound drops to λ/4 per element and the merge becomes throughput-bound at ≈ U/W. In general k chains cost max(λ/k, U/W) per element, saturating at k* = ⌈λ·W/U⌉ ≈ 6.

*Proof.* The co-rank exists because merging is monotone, and i ↦ (R[t − i − 1] < L[i]) is monotone, which gives the binary search. The four chains read disjoint index ranges and write disjoint output ranges, so they share no dependency. ∎

The 4-chain merge needs both inputs outside the output range (scratch for the whole merge), so it is specified as an optional extension. The kernel's 17..32 merge is the 2-chain version of the same idea.

*One-sided merging.* When one run is at least 8 times shorter than the other, the merge switches to the Hwang–Lin scheme: for each element of the short run, exponential then binary search in the long run and one `memmove` of the block passed over. Cost: at most s·(2·lg(m/s) + O(1)) comparisons for a short side of s elements, and each element is moved once at copy speed. Before any merge, three shortcuts apply: already ordered (1 comparison, 0 moves), fully reversed order (rotation), and trimming both ends by binary search. *Measured:* a sorted array with a random 5 % tail takes 1.3 ns/element at n = 10⁶ (pdqsort 12.3, libc++ 12.3, libc++ `stable_sort` 6.4).

---

## 5. The whole algorithm

**Theorem 5.1.** For every input of length n and every strict weak order, laminar sort
(i) terminates with a sorted permutation of the input;
(ii) performs O(n log n) comparisons and moves — at most (2·15.2 + 1)·n·lg n + O(n) < 32·n·lg n + O(n) comparisons;
(iii) uses O(log n) stack: at most ⌊lg n⌋ core frames, log₃ n pivot frames, a 66-entry run stack and a 32-element kernel buffer;
(iv) uses at most ⌊n/2⌋ elements of heap scratch, requested lazily and only when two sorted runs must be physically merged; if the request fails, (i)–(iii) still hold.

*Proof.* (i) Every primitive permutes its range: networks and partitions exchange or cyclically move elements, the tolerant scan only swaps, merges are permutations by construction. Sortedness: an S piece is a verified chain; a physical merge of two sorted runs is sorted; a U run is never declared sorted except by the core, whose correctness is that of quicksort with a correct partition, kernels and heapsort. (ii) The scan examines each element O(1) times. The stack performs a Powersort merge tree of height at most ⌈lg n⌉ + 1 whose physical merges cost at most the merged length, plus at most 2·lg n trimming comparisons per merge over at most n/16 merges (at most (1/8)·n·lg n in total, since every S piece has length ≥ 32 and alternates with at most one outlier piece). Before the first scratch failure every element is quicksorted at most once (pristine-melt rule); after it, at most once more in the final call. Each quicksort call costs at most 15.2·m·lg m (15.25·m·lg m on the generic path, Theorem 3.8) on disjoint ranges per generation; summing gives at most (2·15.25 + 1.125)·n·lg n + O(n) < 32·n·lg n + O(n) comparisons. (iii) Theorem 3.9; the Powersort stack never holds more than ⌈lg n⌉ + 2 entries (using exact 128-bit scaled midpoints ⌊2⁶²·x/n⌋ so node powers remain in [1, 63] for all n < 2⁶³). (iv) A merge copies the shorter trimmed run only (or the whole trimmed merge when it fits within the same ⌊n/2⌋ scratch cap for four-chain merging). ∎

*In-place profile.* With scratch capacity 0 the algorithm never allocates: single-run inputs and merges resolvable by the ordered or rotation shortcut remain linear, everything else is handled by the core in O(n log n). This is the profile for languages whose unstable sort must not allocate.

*Stability.* The algorithm is not stable (the partition, the reversal of weakly descending runs and the tolerant scan all reorder equal elements). A stable variant would replace the core by a stable partition into scratch and restrict descending runs to strict ones; that is a different algorithm (driftsort's territory) and out of scope.

---

## 6. Comparison with `std::sort`, `std::stable_sort` and pdqsort

### 6.1 Properties

| | libc++ `std::sort` | pdqsort | driftsort (stable) | laminar sort |
|---|---|---|---|---|
| kernel for small n | insertion sort < 24; networks ≤ 5 | insertion sort < 24 | networks + bidirectional merge | size-optimal networks ≤ 16, hybrid ≤ 32 |
| partition | bitset block Hoare | offset block Hoare | stable, into scratch | cyclic Lomuto |
| branchless for custom comparators | no (needs `std::less`-like) | no (explicit `pdqsort_branchless`) | yes | yes, for trivially copyable ≤ 16-byte types |
| pivot sample | 3, then 9 | 3, then 9 | ≈ n^0.53 pseudomedian | optimal: Θ(n^0.575), Theorem 3.4 |
| random input comparisons | ≈ 1.11·n·lg n | ≈ 1.11·n·lg n | — | 1.03·n·lg n at 10⁶, → n·lg n + O(n) |
| equal keys | ancestor test | ancestor test, O(n·k) claimed | ancestor test | Rules A + C, O(n(1 + H)) proved |
| presortedness | partial insertion sort per node | partial insertion sort per node | runs ≥ √n, Powersort | weak runs ≥ n^(2/3) **plus outlier-tolerant chains**, Powersort, melt rule |
| sorted / reversed | 2n / 3n comparisons | 2n / 3n | n | n + 3 |
| O(1) runs (organ pipe, sawtooth) | Θ(n log n) | Θ(n log n) | O(n) | O(n) |
| K outliers in sorted data | Θ(n log n) | Θ(n log n) | Θ(n log n) once runs < √n | n + O(K lg n) |
| worst case | O(n log n) | O(n log n) | O(n log n) | O(n log n), Theorem 5.1 |
| extra memory | O(log n) | O(log n) | ≥ n/2 always | O(log n); ≤ n/2 lazily, only for run merges |

### 6.2 Measured, prototype (preliminary)

Apple M5 Pro, Apple clang 21, `-O3`, u64 keys, ns per element (lower is better). Each timing is the minimum over passes of the time to sort a batch of *distinct* inputs; other processes were running on the machine, so differences below ≈ 10 % are not significant. Stage 2 must reproduce these numbers with the plan in [spec.md §10](spec.md). Raw outputs are in [prototype/results/](prototype/results/). The input generators are defined in [spec.md §10.2](spec.md).

`std::less<u64>` comparator (all three libraries run their branchless paths):

| input | n = 10⁴: laminar | std::sort | pdqsort | n = 10⁶: laminar | std::sort | stable_sort | pdqsort | vs std | vs pdq | n = 10⁷: laminar | std::sort | pdqsort |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| random | 5.25 | 11.10 | 11.85 | **7.64** | 13.76 | 14.67 | 14.80 | 1.80× | 1.94× | 8.89 | 15.10 | 16.38 |
| sorted | 0.23 | 0.66 | 0.48 | **0.22** | 0.65 | 4.99 | 0.55 | 2.95× | 2.50× | 0.22 | 0.66 | 0.55 |
| reverse | 0.34 | 1.10 | 0.84 | **0.38** | 1.09 | 5.94 | 0.89 | 2.87× | 2.34× | 0.39 | 1.10 | 0.89 |
| all_equal | 0.23 | 0.65 | 0.66 | **0.22** | 0.65 | 3.46 | 0.65 | 2.95× | 2.95× | 0.22 | 0.65 | 0.66 |
| organ_pipe | 1.39 | 14.61 | 6.55 | **1.38** | 31.34 | 6.82 | 14.94 | 22.71× | 10.83× | 1.40 | 38.97 | 16.84 |
| sawtooth_8 | 3.32 | 7.27 | 5.92 | **3.33** | 15.37 | 8.88 | 13.75 | 4.62× | 4.13× | 3.44 | 17.98 | 15.50 |
| sawtooth_sqrt | 4.66 | 5.05 | 3.37 | **4.76** | 7.54 | 12.73 | 6.66 | 1.58× | 1.40× | 5.26 | 8.02 | 7.01 |
| saw_short_16 | 5.24 | 11.04 | 11.90 | **5.64** | 8.71 | 14.46 | 8.17 | 1.54× | 1.45× | 5.33 | 7.69 | 7.30 |
| rotated | 0.47 | 7.95 | 4.53 | **0.50** | 9.34 | 5.47 | 6.61 | 18.68× | 13.22× | 0.50 | 11.27 | 7.47 |
| sorted_tail5 | 1.08 | 9.10 | 8.93 | **1.31** | 12.30 | 6.37 | 12.31 | 9.39× | 9.40× | 1.35 | 13.93 | 13.83 |
| sorted_head5 | 1.22 | 9.09 | 8.93 | **1.39** | 13.31 | 6.83 | 12.18 | 9.58× | 8.76× | 1.38 | 13.87 | 13.82 |
| swaps_1pct | 1.07 | 3.17 | 2.99 | **1.75** | 5.33 | 14.91 | 4.89 | 3.05× | 2.79× | 3.92 | 6.04 | 5.70 |
| swaps_sqrt | 1.12 | 3.15 | 2.94 | **0.67** | 3.23 | 13.53 | 3.10 | 4.82× | 4.63× | 0.78 | 3.55 | 3.35 |
| outliers_5pct | 1.85 | 9.23 | 9.07 | **5.57** | 11.94 | 14.24 | 11.93 | 2.14× | 2.14× | 8.74 | 13.55 | 13.32 |
| rev_swaps_1pct | 1.17 | 7.96 | 7.37 | **1.82** | 11.30 | 14.17 | 11.10 | 6.21× | 6.10× | 4.08 | 12.58 | 12.26 |
| few_16 | 1.74 | 3.46 | 2.80 | **1.73** | 3.21 | 5.45 | 2.64 | 1.86× | 1.53× | 1.74 | 3.00 | 2.59 |
| few_2 | 0.89 | 3.29 | 1.37 | **0.76** | 3.40 | 5.25 | 1.43 | 4.47× | 1.88× | 0.74 | 3.55 | 0.96 |
| few_sqrt | 2.89 | 5.30 | 4.46 | **3.84** | 5.97 | 12.45 | 5.54 | 1.55× | 1.44× | 4.48 | 6.50 | 6.23 |
| zipf_1 | 4.04 | 8.03 | 8.17 | **5.30** | 9.05 | 13.85 | 9.07 | 1.71× | 1.71× | 5.98 | 9.51 | 9.86 |
| rev_dups | 0.36 | 1.78 | 1.28 | **0.38** | 1.56 | 8.13 | 1.10 | 4.11× | 2.89× | 0.39 | 1.56 | 1.14 |
| med3_killer | 3.52 | 21.40 | 4.73 | **4.79** | 38.84 | 8.75 | 9.54 | 8.11× | 1.99× | 5.43 | 49.77 | 10.67 |
| push_middle | 0.27 | 0.77 | 1.22 | **0.27** | 0.76 | 4.98 | 1.23 | 2.81× | 4.56× | 0.28 | 0.77 | 1.21 |
| two_interleaved | 4.87 | 5.47 | 4.79 | **7.46** | 10.35 | 9.66 | 11.02 | 1.39× | 1.48× | 8.63 | 11.16 | 11.99 |
| desc_saw_8 | 3.49 | 7.08 | 5.92 | **3.48** | 14.98 | 9.83 | 13.58 | 4.30× | 3.90× | 3.64 | 17.28 | 15.46 |

Small arrays, random u64, fresh arrays sorted back to back:

| n | laminar | std::sort | stable_sort | pdqsort | laminar (lambda) | std::sort (lambda) | pdqsort_branchless (lambda) |
|---|---|---|---|---|---|---|---|
| 4 | **0.67** | 0.46 | 2.87 | 3.23 | **0.65** | 2.48 | 3.12 |
| 8 | **0.61** | 4.34 | 4.01 | 4.28 | **0.60** | 4.06 | 4.31 |
| 12 | **0.69** | 4.90 | 4.75 | 4.95 | **0.69** | 4.75 | 4.91 |
| 16 | **0.74** | 5.31 | 5.21 | 5.41 | **0.74** | 5.22 | 5.35 |
| 20 | **1.12** | 5.63 | 5.60 | 5.77 | **1.11** | 5.59 | 5.74 |
| 24 | **1.16** | 6.00 | 5.96 | 6.53 | **1.16** | 7.07 | 6.45 |
| 32 | **1.25** | 6.38 | 6.59 | 6.88 | **1.25** | 7.71 | 6.80 |
| 33 | **3.40** | 6.43 | 6.68 | 6.94 | **3.21** | 7.82 | 6.86 |
| 48 | **3.08** | 7.04 | 7.83 | 7.59 | **2.86** | 8.98 | 7.53 |
| 64 | **3.06** | 7.41 | 8.99 | 8.05 | **2.91** | 9.86 | 7.95 |
| 100 | **3.43** | 8.11 | 11.49 | 8.48 | **3.31** | 11.22 | 8.45 |
| 200 | **3.56** | 8.67 | 11.45 | 9.21 | **3.47** | 13.40 | 9.13 |
| 500 | **3.97** | 9.33 | 16.67 | 9.89 | **3.96** | 16.23 | 9.88 |
| 1000 | **4.27** | 9.70 | 15.73 | 10.48 | **4.31** | 18.34 | 10.35 |
| 4000 | **4.93** | 10.56 | 3.80 | 11.32 | **4.96** | 22.55 | 11.33 |

Opaque lambda comparator (`[](const u64& a, const u64& b){ return a < b; }`). Here libc++ `std::sort` falls back to branchy partitioning; the pdqsort column is `pdqsort_branchless`, its strongest configuration:

| input | n = 10⁴: laminar | std::sort | pdqsort_branchless | n = 10⁶: laminar | std::sort | stable_sort | pdqsort_branchless | vs std | vs pdq |
|---|---|---|---|---|---|---|---|---|---|
| random | 5.65 | 26.76 | 12.59 | **7.73** | 37.95 | 32.91 | 14.76 | 4.91× | 1.91× |
| sorted | 0.24 | 0.48 | 0.45 | **0.22** | 0.44 | 10.50 | 0.54 | 2.00× | 2.45× |
| reverse | 0.36 | 0.62 | 0.86 | **0.37** | 0.60 | 21.05 | 0.89 | 1.62× | 2.41× |
| all_equal | 0.23 | 0.44 | 0.44 | **0.22** | 0.44 | 3.80 | 0.44 | 2.00× | 2.00× |
| organ_pipe | 1.40 | 11.94 | 6.51 | **1.37** | 28.14 | 17.01 | 14.85 | 20.54× | 10.84× |
| sawtooth_8 | 3.30 | 5.20 | 6.33 | **3.30** | 13.41 | 14.49 | 13.77 | 4.06× | 4.17× |
| sawtooth_sqrt | 4.91 | 3.20 | 3.47 | **4.78** | 9.86 | 20.37 | 6.54 | 2.06× | 1.37× |
| saw_short_16 | 5.56 | 23.19 | 12.42 | **5.65** | 26.56 | 31.23 | 7.99 | 4.70× | 1.41× |
| rotated | 0.50 | 5.31 | 4.78 | **0.50** | 6.69 | 10.92 | 6.50 | 13.38× | 13.00× |
| sorted_tail5 | 1.13 | 9.12 | 9.39 | **1.30** | 12.91 | 12.58 | 12.24 | 9.93× | 9.42× |
| sorted_head5 | 1.27 | 8.75 | 8.79 | **1.31** | 12.97 | 12.84 | 12.20 | 9.90× | 9.31× |
| swaps_1pct | 1.16 | 2.99 | 2.99 | **1.76** | 5.18 | 23.60 | 4.79 | 2.94× | 2.72× |
| swaps_sqrt | 1.19 | 3.00 | 2.94 | **0.76** | 3.00 | 20.16 | 3.12 | 3.95× | 4.11× |
| outliers_5pct | 1.85 | 9.58 | 8.93 | **5.67** | 13.29 | 24.84 | 11.81 | 2.34× | 2.08× |
| rev_swaps_1pct | 1.26 | 7.00 | 7.30 | **1.90** | 10.80 | 33.28 | 11.04 | 5.68× | 5.81× |
| few_16 | 1.73 | 8.74 | 2.61 | **1.75** | 8.16 | 27.79 | 2.44 | 4.66× | 1.39× |
| few_2 | 0.89 | 3.19 | 1.25 | **0.75** | 2.95 | 17.30 | 1.24 | 3.93× | 1.65× |
| few_sqrt | 2.86 | 14.53 | 4.30 | **3.84** | 20.46 | 32.59 | 5.36 | 5.33× | 1.40× |
| zipf_1 | 4.09 | 19.23 | 8.09 | **5.30** | 26.30 | 32.00 | 8.94 | 4.96× | 1.69× |
| rev_dups | 0.36 | 1.02 | 1.31 | **0.37** | 0.86 | 20.07 | 1.09 | 2.32× | 2.95× |
| med3_killer | 3.53 | 20.98 | 4.71 | **4.81** | 36.58 | 15.97 | 9.52 | 7.60× | 1.98× |
| push_middle | 0.27 | 0.55 | 1.23 | **0.27** | 0.55 | 10.49 | 1.18 | 2.04× | 4.37× |
| two_interleaved | 4.95 | 3.94 | 4.77 | **7.51** | 10.54 | 18.50 | 11.03 | 1.40× | 1.47× |
| desc_saw_8 | 3.43 | 5.19 | 5.93 | **3.45** | 13.32 | 24.49 | 13.54 | 3.86× | 3.92× |

Comparisons per element at n = 10⁶:

| input | n = 10⁶: laminar | pdqsort | std::sort | stable_sort | n = 10⁴: laminar | pdqsort | std::sort |
|---|---|---|---|---|---|---|---|
| random | **20.55** | 22.14 | 22.10 | 29.91 | 13.89 | 15.06 | 15.13 |
| sorted | **1.00** | 2.00 | 2.00 | 7.98 | 1.00 | 2.00 | 2.00 |
| reverse | **1.00** | 3.00 | 3.00 | 37.02 | 1.00 | 3.00 | 3.00 |
| all_equal | **1.00** | 2.00 | 2.00 | 7.98 | 1.00 | 2.00 | 2.00 |
| organ_pipe | **2.00** | 31.86 | 53.74 | 23.00 | 2.01 | 19.82 | 31.62 |
| sawtooth_8 | **4.00** | 30.41 | 29.41 | 9.48 | 4.04 | 17.99 | 17.26 |
| sawtooth_sqrt | **13.73** | 16.73 | 17.15 | 12.61 | 13.51 | 10.79 | 10.81 |
| saw_short_16 | **15.68** | 16.98 | 16.95 | 28.80 | 13.88 | 14.86 | 14.89 |
| rotated | **1.00** | 21.07 | 25.71 | 8.54 | 1.00 | 14.15 | 17.93 |
| sorted_tail5 | **2.13** | 22.37 | 23.33 | 9.15 | 1.77 | 13.99 | 14.98 |
| sorted_head5 | **2.12** | 22.68 | 23.62 | 9.83 | 2.15 | 14.12 | 14.80 |
| swaps_1pct | **2.29** | 16.04 | 15.63 | 14.88 | 1.37 | 9.47 | 9.09 |
| swaps_sqrt | **1.06** | 12.73 | 12.22 | 12.85 | 1.37 | 9.47 | 9.09 |
| outliers_5pct | **7.06** | 22.07 | 22.85 | 16.05 | 2.25 | 15.00 | 15.24 |
| rev_swaps_1pct | **2.35** | 22.69 | 23.71 | 42.98 | 1.37 | 13.81 | 13.99 |
| few_16 | **5.20** | 6.06 | 6.87 | 28.59 | 5.72 | 5.54 | 7.69 |
| few_2 | **3.00** | 2.50 | 2.50 | 18.98 | 2.53 | 2.49 | 2.49 |
| few_sqrt | **11.29** | 11.70 | 11.71 | 29.86 | 8.22 | 8.21 | 8.19 |
| zipf_1 | **14.66** | 15.17 | 15.16 | 29.81 | 11.08 | 11.00 | 10.99 |
| rev_dups | **1.00** | 4.15 | 4.15 | 36.32 | 1.00 | 4.54 | 4.53 |
| med3_killer | **11.28** | 22.62 | 58.77 | 13.92 | 8.16 | 14.92 | 39.96 |
| push_middle | **1.00** | 4.50 | 2.50 | 7.98 | 1.00 | 4.50 | 2.50 |
| two_interleaved | **20.53** | 20.86 | 21.42 | 19.10 | 13.96 | 14.19 | 14.29 |
| desc_saw_8 | **4.00** | 29.71 | 29.04 | 38.52 | 4.04 | 17.93 | 17.29 |

At n = 10⁴ laminar has the fewest comparisons on 19 of the 24 classes; it is behind on the 25-tooth sawtooth (13.5 against 10.8) and within 3 % on four duplicate-heavy classes.

Two caveats that the benchmark plan turns into rules. First, libc++ `std::stable_sort` on integer keys with `std::less` switches to radix sort in some size ranges (visible in the small-array table as 3.8 ns at n = 4000 after 15.7 ns at n = 1000); it is not a comparison sort there. Second, repeatedly sorting one fixed input of up to about 10⁵ elements lets the branch predictor memorise it and makes branchy sorts look faster than they are; all timings above use fresh inputs.

---

## 7. Limitations and open problems

1. **Runs just below ℓ(n), and small all-equal leaves.** On a sawtooth with 25 teeth of 400 values at n = 10⁴ (ℓ = 441) pdqsort is 1.4× faster (3.4 against 4.7 ns; 10.8 against 13.5 comparisons per element). Two effects add up: the scanner walks each tooth for one comparison per element and then declines it, and the quicksort ends in 25-element leaves of equal keys, which an oblivious network sorts with 4.75 comparisons per element where insertion sort needs one. At n = 10⁶ the same generator is a 1.4× win. A cheap remedy to evaluate in Stage 2 is an n-comparison "already sorted" test in front of the kernel when the leaf comes from a Rule A or Rule C round.
2. **Presortedness inside the core.** Cyclic Lomuto scrambles the "≥" side, and the scanner runs once at the top. Inputs that are unsorted globally but become sorted after one partition (two interleaved ascending sequences) get no adaptivity: 4.9 ns against 4.8 for pdqsort and 3.9 for libc++ in lambda mode at n = 10⁴; at n = 10⁶ laminar leads by 1.4×.
3. **Expected-case statements assume independent uniform sample positions.** The specification uses a deterministic xorshift generator seeded by the length for reproducibility. Theorems 3.8, 3.9, 4.2, 4.4 and 5.1 do not depend on randomness.
4. **κ depends on the merge.** The 4-chain merge would bring κ near 1.3 and ℓ near n^(1/4), at the price of scratch for the whole merge. This is the most valuable follow-up.
5. **Clustered outliers.** Blocks of more than 8 consecutive too-large values, or local outlier densities above the 1 : 4 budget, split the chain; each split costs one extra run, i.e. O(n·lg(1 + splits)) instead of O(n). Measured: 1 % random swaps give one chain at n = 10⁶ (1.75 ns) but 8 chains at n = 10⁷ (3.9 ns; still 1.5× ahead of pdqsort). Raising the backtrack depth trades scan time on hopeless inputs for fewer splits and has not been explored.
6. **Constants in Theorems 3.6 and 3.8 are loose** by design (factor ≈ 4 against measurements); tightening them is routine but long.
7. **The prototype covers the fast path only** (trivially copyable elements). The generic path in the specification is the same skeleton with insertion sort and move semantics and has not been measured.
8. **Micro-architectural parameters** W, R and the branch penalty are assumed, not measured; the conclusions they support (kernel objective, T_SMALL, merge chains) are each backed by a direct timing.

---

## References

- D. E. Knuth, *The Art of Computer Programming*, vol. 3, §5.3.4 (networks, 0-1 principle, Green's 16-input network).
- M. Codish, L. Cruz-Filipe, M. Frank, P. Schneider-Kamp, "Twenty-five comparators is optimal when sorting nine inputs (and twenty-nine for ten)", 2014.
- J. Harder, "An answer to the Bose–Nelson sorting problem for 11 and 12 channels", 2019.
- D. Bundala, J. Závodný, "Optimal sorting networks", 2014 (depth for n ≤ 16).
- B. Dobbelaere, "Smallest and fastest sorting networks for a given number of inputs" (network list used here).
- R. L. Graham, "Bounds on multiprocessing timing anomalies", 1969 (list scheduling bound).
- C. Martínez, S. Roura, "Optimal sampling strategies in quicksort and quickselect", 2001.
- S. Roura, "Improved master theorems for divide-and-conquer recurrences", 2001.
- S. Wild, "Quicksort is optimal for many equal keys", 2018 (entropy bound for fat-pivot quicksort).
- S. Edelkamp, A. Weiß, "BlockQuicksort", 2016.
- O. Peters, "Pattern-defeating quicksort", 2021; glidesort, 2023.
- L. Bergdoll, O. Peters, ipnsort and driftsort (Rust standard library), 2023–2024.
- J. I. Munro, S. Wild, "Nearly-optimal mergesorts: fast, practical sorting methods that optimally adapt to existing runs", 2018 (Powersort).
- F. K. Hwang, S. Lin, "A simple algorithm for merging two disjoint linearly ordered sets", 1972.
- E. Ernerfeldt, drop-merge sort, 2017.
- M. D. McIlroy, "A killer adversary for quicksort", 1999; D. R. Musser, "Introspective sorting and selection algorithms", 1997.
