# Laminar sort — mathematical formulation

**Companions:** [spec.md](spec.md) (normative algorithm), [verify_networks.py](../verify/verify_networks.py) (exhaustive kernel verification), and [`cpp/`](../cpp/) (canonical C++20 implementation and benchmarks).

Laminar sort is an unstable, comparison-based, general-purpose sort. It combines three components, each driven by one explicit cost model:

1. **Kernels** — minimal/best-known branchless sorting networks for $n \le 16$ (proven minimal through 12, best known through 16), a two-network + two-chain-merge hybrid for $17 \le n \le 32$, and a 4-network + 3-bimerge leaf for $33 \le n \le 64$ on cheap $\le 16$-byte keys.
2. **Core** — a branchless quicksort (2× unrolled cyclic Lomuto partition) with a provably optimal growing pivot sample, a *fat-on-demand* equal-element rule with an $O(n(1 + H))$ guarantee, and a budgeted heapsort fallback.
3. **Runs** — a near-zero-overhead lagged-pop run scanner that tolerates clustered outliers in place, a Powersort merge stack with lazy unsorted runs, a cost-model rule ("melt"), and a $k$-chain co-rank merge using only $\min(n_l, n_r) \le \lfloor n/2 \rfloor$ scratch with two-sided galloping.

The name: sorted stretches flow through untouched (laminar); only the turbulent part is quicksorted.

---

## 0. Results at a glance

| # | Statement | Kind |
|---|---|---|
| T2.1 | Kernel makespan on a W-wide core: $\max(\lceil 3S/W \rceil, 2D) \le T_W \le \lceil 3S/W \rceil + 2D$ | proved |
| P2.2 | Leaf kernels are dataflow sinks $\Rightarrow$ steady-state cost is primarily throughput-bound (hardware heuristic; register/port pressure can matter on 16-GPR CPUs) | heuristic, confirmed on M5 Pro |
| §2.3 | 21 networks for $n = 2..16$ (minimal through 12, best known through 16, plus 6 depth-oriented variants), all verified exhaustively by the 0-1 principle; 692 single-deletion mutants all rejected | machine-verified |
| T3.1–3.2 | Exact law of the recursive pseudomedian (under independent uniform sampling): $\text{CDF} = g^{\circ h}$, $g(p) = 3p^2 - 2p^3$; tail $P[X \le \delta] \le (3\delta)^{2^h}/3$ | proved |
| T3.4 | Optimal sample size $k^*(n) = \Theta(n^{0.5753})$ in the local excess-cost model, with explicit thresholds | proved in the model |
| T3.6–3.7 | Fat-on-demand quicksort core: expected comparisons $\le 16.1\,nH + 31.1\,n + o(n)$ and expected moves $O(n(1 + H))$ under independent uniform sampling | proved |
| T3.8–3.9 | Core worst case: $\le 6.672\,n\lg n + O(n)$ comparisons (fast path, $\Phi(s) = s\lg s$ potential); recursion depth $\le \lfloor \lg n \rfloor$ | proved |
| T4.1 | Scanner overhead on random input $\le 8.05$ scalar / $\le 8.20$ cheap 8-pair block comparisons per probe over $\lceil n/L_{\text{stride}} \rceil + \lg(L_{\text{stride}}/8) + 1 = O(n^{1/3})$ probes in expectation | proved |
| T4.2 | With scratch, $O(n + n\lg r)$ time and comparisons for $r$ maximal weakly monotone runs | proved |
| T4.4 | **Single-Chain Theorem (lagged-pop scanner):** at most $3K$ outliers dropped ($n + O(K\lg n)$ comparisons, $O(n + K\lg K)$ moves) whenever every prefix has $\le 1/9$ bad elements and every window $\ge 32$ is $< 1/4$ bad | proved |
| T4.5 | Whole-sort entropy adaptivity: with two-sided galloping, $O(n(1 + \min(H, \lg r)))$ expected **comparisons** and $O(n(1 + \min\{\lg r, H + H_p\}))$ expected **time/moves** with scratch | proved |
| T4.6 | $k$-chain merge by co-rank splitting in $\min(n_l, n_r) \le \lfloor n/2 \rfloor$ scratch: latency bound $\lambda/k$ per element | proved + measured |
| T5.1 | Whole algorithm: $O(n \log n)$ worst-case time ($\le 14.4\,n\lg n + O(n)$ fast-path comparisons; $< 32\,n\lg n + O(n)$ general bound), $O(\log n)$ stack, $\le \lfloor n/2 \rfloor$ optional heap scratch | proved |

Measured on the target machine (Apple M5 Pro, clang 21, `-O3`, u64 keys, prototype; full tables in §6): **1.8× faster than libc++ `std::sort` and 1.9× faster than pdqsort on random data at n = 10⁶ (1.7× and 1.8× at 10⁷); 5–7× faster for 8 ≤ n ≤ 32; 2.3× to 23× faster on sorted, reversed, organ-pipe, 8-tooth sawtooth, rotated and nearly-sorted inputs at n = 10⁶; fewer comparisons than both on 23 of 24 input classes at n = 10⁶.** Over the 24 input classes the geometric-mean speedup is 3.4–3.7× against `std::sort` and 2.7–3.1× against pdqsort at n = 10⁴, 10⁶ and 10⁷. At n = 10⁶ and 10⁷ it wins every class by at least 1.29×. At n = 10⁴ it loses two: a 25-tooth sawtooth (0.72× against pdqsort, 0.65× against libc++ with a lambda comparator) and two interleaved ascending sequences (0.80× against libc++ with a lambda comparator, parity with pdqsort); see §7. These are prototype numbers from a shared machine and remain to be reproduced by Stage 2.

### What is new here, and what is not

Not new, used with credit: the 0-1 principle and the catalogued optimal networks (Knuth; Codish et al.; Harder; Dobbelaere's list), the cyclic branchless Lomuto partition (Bergdoll & Peters, ipnsort), the ancestor-pivot equality test and bad-partition budget (Peters, pdqsort), lazy unsorted runs with a Powersort stack (Peters' glidesort; Bergdoll & Peters' driftsort; Munro & Wild), drop-style outlier filtering (Ernerfeldt's drop-merge sort), one-sided binary merging (Hwang & Lin).

New in this document:

- the **throughput-dominance argument** that settles the size-versus-depth question for kernels on out-of-order cores, and the ROB criterion that predicts the kernel threshold (§2);
- the **exact pseudomedian law**, its doubly exponential tail bound, the exponent 0.5753 and the closed threshold formula for the sample size (§3.2);
- **Rule C** (strip equals exactly when the left side is suspiciously small), which unifies duplicate handling with bad-partition detection and admits a short, complete O(n(1 + H)) proof for every input (§3.3);
- the **in-place tolerant scanner**: a Lomuto-style lagged-pop filter that extracts an ascending or descending chain and leaves its outliers as one contiguous block without rescanning, dropping at most $3K$ elements per $K$ outliers (§4.3);
- the **decoupled min-run / probe-stride law** ($L_{\min}(n) = \Theta(\sqrt n)$ with exponential probe-stride ceiling $L_{\text{stride}}(n) = \Theta(n^{2/3})$) and the **pristine-melt rule**, which keeps every element quicksorted at most once per generation (§4.4);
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

[verify_networks.py](../verify/verify_networks.py) evaluates each network on **all 2ⁿ binary inputs** simultaneously (wire i is a 2ⁿ-bit integer; a comparator is `(A & B, A | B)`), which by the 0-1 principle proves it sorts every input under every strict weak order. It also recomputes S and D, checks that each written layer touches every wire at most once, cross-checks with random permutations and duplicate-heavy inputs, and verifies the hybrid kernel on 48,000 random cases. Result: 21 of 21 networks verified. As a negative control, deleting any single comparator from any network (692 mutants) is always detected, which also shows that every comparator is necessary.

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

**Theorem 3.8 (worst case).** For every input and every strict weak order, the core performs at most $6.672\,n\lg n + O(n)$ comparisons on the fast path ($15.56\,n\lg n + O(n)$ by the looser height argument on the generic path) and $O(n \log n)$ moves.

*Proof (potential bound).* Assign potential $\Phi(s) = s \lg s$ to each active subarray of size $s$. For every good partition of $s \ge 33$, $\lfloor s/8 \rfloor / s \ge 4/39 > 0.1$, so every child has size at most $0.9 s$. By convexity of $s \lg s$, $\Phi(s) - \Phi(l) - \Phi(r) \ge H_2(0.1)\, s \approx 0.468996\, s$. A fast-path partition round costs at most $2.13\, s$ comparisons, so all good rounds and terminal heapsorts (coefficient $\le 2$) are paid by $(2.13 / H_2(0.1))\, n \lg n \approx 4.542\, n \lg n$. Bad rounds independently decrement the budget of $\lfloor \lg n \rfloor + 1$ and cost at most $2.13\, n (\lfloor \lg n \rfloor + 1)$ in total across all levels. Summing gives $C_{\text{core}} \le (4.542 + 2.13)\, n \lg n + O(n) = 6.672\, n \lg n + O(n)$. (On the generic path with leaf limit 20, the round coefficient is at most $2.19$, giving $\le 6.86\, n \lg n + O(n)$ by the same potential, or $2.19 \cdot 6.1909 + 2 \approx 15.56\, n \lg n + O(n)$ by the level-height argument.) ∎

*Measured:* McIlroy's adaptive adversary, run directly against the core, forces 3.2–3.8·n·lg n comparisons for n = 10² … 10⁶ (the fallback engages as designed); run against the whole algorithm it is neutralised by the scanner, which sees the adversary's answers as one ascending run and finishes in n + O(1) comparisons. The classical median-of-3 killer sequence costs 11.3·n comparisons at n = 10⁶ (pdqsort 22.6·n, libc++ 58.8·n).

**Theorem 3.9 (stack).** The core recurses on the smaller side and iterates on the larger, so its recursion depth is at most ⌊lg n⌋. The pivot recursion has depth h ≤ log₃ n. Heapsort and the kernels use O(1) words plus a leaf buffer of at most 64 elements (32 on the standard hybrid path, 64 on the cheap-comparator 4-network leaf).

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

**Theorem 4.1 (overhead on random input).** On a uniformly random permutation, the scalar scanner performs at most 8.05 comparisons per probe in expectation (at most 8.20 with the fast-path cheap-comparator 8-pair block extension, since a failing 8-pair block also incurs scalar rechecking: $8 + (8 + 2.2)/60 \approx 8.17 < 8.20$), over at most $\lceil n/L_{\text{stride}} \rceil + \lg(L_{\text{stride}}/8) + 1 = O(n^{1/3})$ probes in total, and its only poorly predicted branch is taken with probability 1/60 per probe.

*Proof.* With the exponential probe stride doubling from 8 to $L_{\text{stride}} = \max(32, \lfloor\sqrt[3]{n}\rfloor^2)$, at most $\lg(L_{\text{stride}}/8) + 1$ initial probes occur before reaching stride $L_{\text{stride}}$, and at most $\lceil n/L_{\text{stride}} \rceil$ probes occur thereafter. For each unexamined probe, the prefilter always spends 8 comparisons and passes iff the first five elements are monotone (probability $2/5! = 1/60$). Given that, scalar strict extension makes at most $\sum_{j\ge 5} 5!/j! + 1 < 2.2$ further comparisons in expectation (with the cheap-comparator 8-pair block extension, at most 8 additional block comparisons are spent before scalar rechecking, adding at most $8/60 \approx 0.133$). Tolerant mode requires a strict run of length 8 (probability $2/8! < 5\cdot 10^{-5}$), and reaching an accepted chain of length $L_{\min}(n) \ge 32$ on random input has super-polynomially small probability, contributing $o(1)$ to the expectation. Total per probe is therefore $< 8.05$ (scalar) or $< 8.20$ (cheap block extension). ∎

With $L_{\text{stride}} = \Theta(n^{2/3})$ this is $\approx 8.05\,n^{1/3}$ scalar ($\le 8.20\,n^{1/3}$ cheap block) comparisons: under 900 comparisons at $n = 10^6$, against $\approx 2\cdot 10^7$ for the sort. In the worst case (any input) the scanner is still linear: every element is examined by one probe, the strict extension costs one comparison per element, and the tolerant extension $O(1)$ (§4.3). *Measured:* enabling the scanner changes the running time on random input by less than the run-to-run noise at $n = 10^5$, $10^6$ and $10^7$.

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

Exact counts for one run ($n > T_{\text{SMALL}}$): a sorted, an all-equal, and a strict-prefix-descending input each cost exactly **$n + 3$ comparisons** (8 in the prefilter, $n - 5$ in the extension); a plateau longer than 5 elements followed by a strict descent costs exactly **$n + 4$ comparisons** (on the cheap-comparator fast path, a plateau followed by a descent containing ties may examine up to 31 extra pairs in the block that ends the plateau, i.e. at most $n + 35$; see [spec.md §11](spec.md)). pdqsort and libc++ need $2n$ to $3n$ comparisons on the same inputs.

### 4.3 Tolerant chains: lagged-pop outlier extraction in place

After a strict run `a[i..j)` of length $\ge 8$, the scan maintains a write cursor `w` (chain `a[i..w)`), a read cursor `k` (outliers `a[w..k)`), record chain end `top`, reject streak `r`, and non-progress counter `c`. For each element `x = a[k]`:

- **Accept** if `follows(x, tail)`: swap `a[w]` and `a[k]`, increment `w` and `k`, reset `r = 0`, and reset `c = 0` *only* on genuine progress (`w > top` or `strictly_beyond(x, tail)`).
- **Lagged pop:** otherwise, if `r > 0` and `!follows(x, prev)` (and `w - i > 2`, a guard that never fails: Lemma 4.7), pop one poisoned chain top (`w -= 1; tail = prev; prev = a[w-2]`).
- **Evict** if `follows(x, prev)`: replace `a[w-1]` with `x` (sending old `tail` to `a[k]`), reset `r = 0`.
- **Reject** otherwise: leave `x` untouched and increment `r`.

The scan stops when `(k - w) > (w - i) / 2` (outlier budget) or `c == 32` (hard stop), undoing the `max(r - 1, 0)` lagged pops from the trailing reject streak and returning `(min(w + undo, k - r), k - r)`. Unlike greedy multi-anchor backtracking, lagged popping peels arbitrarily deep clusters of mistakenly accepted large outliers one step per reject without rescanning and cannot be fooled by a stray outlier inside a reject window.

**Drop bound (potential).** Fix any non-decreasing subsequence of the input as *good* and call the remaining elements *bad*. Let $\beta$ count the chain elements above the last good element read (all bad, sitting on top of the chain) and define $\Phi = 3\cdot\#\text{bad} - \#\text{dropped}$. Every step preserves $\Phi \ge g$, where $g = 0$ if $\beta = 0$, $2\beta$ if $r = 0$, and $2\beta - 1$ if $r > 0$. Therefore the scanner drops at most $3$ elements per bad element.

**Lemma 4.3 (canonical runs).** Every element costs at most 8 comparisons in a tolerant scan. An opposite-direction canonical run triggers at most one strict accept and at most 31 length records, contributing at most a constant $c_0 \le 2112$ outliers (largest observed empirically: 240). Theorem 4.2 and $O(n \log n)$ worst-case time follow directly.

**Lemma 4.7 (the pop guard is redundant).** Whenever the scan is about to make a lagged pop, $w - i \ge 6$. In particular the chain keeps at least two elements, `prev = a[w-2]` stays inside it, and the guard `w - i > 2` can be omitted.

*Proof.* Count the steps since the scan began: $A$ accepts, $P$ pops, and $N$ non-accept steps (evictions and rejects). Then $w = j + A - P$ and $k = j + A + N$, so $k - w = N + P$. A pop is made only in a step that starts with $r > 0$, hence after at least one reject of the same reject streak, and the popping step is itself a non-accept step. A streak that contains $q \ge 1$ pops therefore contains at least $q + 1$ non-accept steps, and summing over the streaks, $N \ge P + 1$ as soon as $P \ge 1$. Before the first pop no element has left the chain, so $w - i \ge j - i \ge 8$. Now consider a pop made after $p \ge 1$ earlier ones. The step before it was a reject, and the scan did not stop there, so at the head of the popping step $k - w \le \lfloor (w - i)/2 \rfloor$, that is $w - i \ge 2(k - w)$; and $k - w = N + P \ge 2p + 1$. Hence $w - i \ge 4p + 2 \ge 6$. ∎

**Theorem 4.4 (Single-Chain Theorem).** Let $K = n - \text{LNDS}(a)$ where $\text{LNDS}(a)$ is the length of the longest non-decreasing (or non-increasing) subsequence. Assume:
1. the first 8 elements are clean and not all equal;
2. every prefix of length $m \ge 8$ has at most $m/9$ bad elements;
3. every window of length $\ge 32$ consecutive elements is strictly less than $1/4$ bad.

Then the lagged-pop scanner returns a single S chain and at most $3K$ outliers, and the whole sort performs $n + O(1 + K\lg n)$ comparisons and $O(n + K\lg K)$ moves (with adequate scratch).

*Proof.* By the drop bound, on any prefix of length $m \ge 8$ at most $3(m/9) = m/3$ elements are dropped, which is at most half the chain length $2m/3$, so the budget never trips. Suppose for contradiction that $c = 32$ trips. Since the last chain-length record (`w > top`), accepts $\le$ pops, so that window has length at most its drops $\le 3b + 2\beta_0$. Extending back to the last good element that was accepted or evicted another adds $\le 4b' - 2\beta_0$ (all good elements in between were rejected). Their union has length at most $4$ times its bad count, contradicting (3). Thus the scan completes in one chain; sorting at most $3K$ outliers takes $O(K\lg K)$ and sparse merging takes $O(K\lg(n/K) + K)$ comparisons and $O(n)$ moves. ∎

### 4.4 The min-run law and the melt rule

With the $k$-chain co-rank merge of §4.5, practical break-even run length is ~150–250 elements rather than $n^{2/3}$, so the scanner accepts runs of length $\ge L_{\min}(n) = \max(32, \min(2\lfloor\sqrt n\rfloor, 256), \lfloor\sqrt n\rfloor/4)$ while keeping the exponential probe-stride ceiling at $L_{\text{stride}}(n) = \max(32, \lfloor\sqrt[3]{n}\rfloor^2)$ so random-input scanner overhead remains $O(n^{1/3})$.

**Melt rule.** When a pristine sorted run of length $s$ meets an unsorted run of length $u$ ($m = s + u$), it is melted into $U$ iff $s\cdot(\lfloor\lg m\rfloor + 1) < \kappa\cdot m$ (with $\kappa = 3$).

**Pristine-only melting.** Note that the potential argument of Theorem 4.2(c) preserves $O(n \log n)$ worst-case time even if non-pristine runs could melt, because melting raises potential by at most $c(\kappa + \lg e)m$. We nevertheless restrict melting to pristine scanner runs because it enforces the cleaner invariant that **every element is quicksorted at most once per generation**, directly simplifying the entropy proof (Theorem 4.5) and bounding repeated write amplification.

### 4.5 Merge kernels, two-sided galloping, and whole-sort entropy

The textbook branchless merge step is `c = less(*r, *l); *out++ = c ? *r : *l; r += c; l += !c`. The next loads depend on the updated cursors: a loop-carried chain compare → add → load of latency $\lambda \approx 6\text{–}7$ cycles.

**Theorem 4.6 ($k$-chain merge in $\min(n_l, n_r)$ scratch).** Let $L$ and $R$ be sorted with $n_l \le n_r$, $m = n_l + n_r$. Copy $L$ to scratch `buf[0..n_l)` (requiring only $n_l \le \lfloor n/2 \rfloor$ scratch). Find $k - 1$ monotone co-rank cuts $(i_p, j_p)$ for targets $h_p = p\lfloor m/k\rfloor$ via binary search in $O(k \lg n_l)$ comparisons. Shift each right segment $R[j_p..j_{p+1})$ in place to `a[i_{p+1} + j_p ..)` with `memmove`. Then run $k$ interleaved lookahead chains, chain $p$ merging `buf[i_p..i_{p+1})` with its shifted $R$ slice into `a[i_p + j_p .. i_{p+1} + j_{p+1})`. After taking $x$ left and $y$ right elements, write position $i_p + j_p + x + y \le i_{p+1} + j_p + y$ (read position) because $i_p + x \le i_{p+1}$, so the $k$ chains never overwrite unread data and operate independently, reducing latency to $\lambda / k$ per element ($k = 4$ on ARM64, $k = 2$ on 16-GPR x86-64). ∎

**Theorem 4.5 (whole-sort entropy adaptivity).** Let $H$ be key entropy, $H_p$ the entropy of scanner-piece lengths, and $r$ the canonical run count. Under independent uniform pivot sampling with two-sided galloping (`GALLOP_DENSE = 128` in multi-chain merges, `GALLOP_SPARSE = 32` in sparse merges):
1. *Comparisons:* $\mathbb{E}[C] = O(n(1 + \min(H, \lg r)))$.
2. *Time and moves (with scratch):* $\mathbb{E}[T] = O(n(1 + \min\{\lg r,\, H + H_p\}))$.

*Proof sketch.* (1) In any merge, equal values of key $v$ form one contiguous block per side. With two-sided galloping, emitting a block of length $g$ costs $\varphi(g) = \min(2g, c_0 + 2\lg(1 + g))$ comparisons, which is concave. At Powersort depth $d$ there are at most $2^d$ merges; by Jensen's inequality, value $v$ costs at most $\min(2n_v, 2^{d+1}\varphi(n_v / 2^{d+1}))$ at depth $d$. Summing over depths yields $O(n_v) + 2n_v\lg(n/n_v)$, and summing over all values $v$ gives $2nH + O(n)$ merge comparisons (plus $o(n)$ per-merge setup over $O(\sqrt n)$ merges). Quicksorted U pieces are disjoint per generation, so by conditional entropy $\sum_i |U_i| H(U_i) \le nH$ and Theorem 3.6 gives $O(n(1 + H))$ core comparisons. Combining with Theorem 4.2 gives $O(n(1 + \min(H, \lg r)))$. (2) Physical merges still move $\Theta(M)$ elements where $M \le n(H_p + O(1))$ by Powersort, giving $O(n(1 + H + H_p))$ together with $O(n(1 + \lg r))$. *(Counterexample showing whole-sort time cannot be $O(n(1+H))$ without changing the merge architecture: $n = r^3$ with $r$ runs of $r^2/2$ zeros followed by $r^2/2$ ones has $H = 1$ yet moves $\Theta(n\lg r)$ elements across Powersort merges.)* ∎

---

## 5. The whole algorithm

**Theorem 5.1.** For every input of length $n < 2^{62}$ and every strict weak order, laminar sort
(i) terminates with a sorted permutation of the input;
(ii) performs $O(n \log n)$ comparisons and moves — at most $14.4\,n\lg n + O(n)$ comparisons on the fast path by the potential bound of Theorem 3.8 (and strictly fewer than $32\,n\lg n + O(n)$ by the looser height bound);
(iii) uses $O(\log n)$ stack: at most $\lfloor\lg n\rfloor$ core frames, $\log_3 n$ pivot frames, a 66-entry run stack, and at most a 64-element leaf buffer (plus up to a 16 KiB / 512-element local buffer in the no-heap profile);
(iv) uses at most $\lfloor n/2 \rfloor$ elements of heap scratch, requested lazily and only when two sorted runs must be physically merged; if the request fails, (i)–(iii) still hold.

*Proof.* (i) Every primitive permutes its range: networks and partitions exchange or cyclically move elements, the tolerant scan only swaps, and merges are permutations by construction. Sortedness: an S piece is a verified chain; a physical merge of two sorted runs is sorted; a U run is never declared sorted except by the core, whose correctness is that of quicksort with a correct partition, kernels and heapsort. (ii) The scan examines each element $O(1)$ times. With $L_{\min}(n) = \Theta(\sqrt n)$ there are $O(\sqrt n)$ accepted S pieces (and unconditionally at most $n/32$ pieces since $L_{\min} \ge 32$), so the Powersort merge tree has physical merge volume at most $M \le n\lg n + O(n)$ (and $\le \frac{1}{2}n\lg n + O(n)$ asymptotically for $L_{\min} = \Theta(\sqrt n)$), plus $O(\sqrt n \lg n)$ trimming comparisons. Before the first scratch failure every element is quicksorted at most once (pristine-melt rule); after it, at most once more in the final call. By Theorem 3.8 each fast-path quicksort generation costs at most $6.672\,n\lg n + O(n)$ comparisons ($6.86\,n\lg n + O(n)$ generic), so two generations plus merges give at most $(2 \cdot 6.672 + 1)\,n\lg n + O(n) \approx 14.344\,n\lg n + O(n) < 14.4\,n\lg n + O(n)$ (and $< 32\,n\lg n + O(n)$ under the coarser height bound). (iii) Theorem 3.9; using exact 128-bit scaled midpoints $\lfloor 2^{62} x / n \rfloor$, node powers stay strictly in $[1, 63]$ for all $n < 2^{62}$, so the Powersort stack never exceeds 65 live entries (capacity 66). (iv) Every buffered merge (including the $k$-chain co-rank merge of Theorem 4.6) copies only the shorter trimmed run, requiring at most $\min(n_l, n_r) \le \lfloor n/2 \rfloor$ elements of scratch. ∎

*In-place profile (`SCRATCH_DIV = 0`).* With heap scratch disabled, the scanner raises $L_{\min} = \max(32, \lfloor n/16 \rfloor)$ so at most 16 runs are accepted, and merges use recursive co-rank half-split block exchanges backed by a small stack buffer (512 elements on the fast path; up to 16 KiB, 4–512 elements, or 0 above 4096 B on the generic path), guaranteeing $O(n \log n)$ moves and zero heap allocations.

*Stability.* The algorithm is not stable (the partition, the reversal of weakly descending runs and the tolerant scan all reorder equal elements). A stable variant would replace the core by a stable partition into scratch and restrict descending runs to strict ones; that is a different algorithm (driftsort's territory) and out of scope.

---

## 6. Comparison with `std::sort`, `std::stable_sort` and pdqsort

### 6.1 Properties

| | libc++ `std::sort` | pdqsort | driftsort (stable) | laminar sort |
|---|---|---|---|---|
| kernel for small n | insertion sort < 24; networks ≤ 5 | insertion sort < 24 | networks + bidirectional merge | size-optimal networks ≤ 16, hybrid ≤ 32, 4-network leaf ≤ 64 (cheap keys) |
| partition | bitset block Hoare | offset block Hoare | stable, into scratch | cyclic Lomuto |
| branchless for custom comparators | no (needs `std::less`-like) | no (explicit `pdqsort_branchless`) | yes | yes, for trivially copyable ≤ 16-byte types |
| pivot sample | 3, then 9 | 3, then 9 | ≈ n^0.53 pseudomedian | optimal: Θ(n^0.575), Theorem 3.4 |
| random input comparisons | ≈ 1.11·n·lg n | ≈ 1.11·n·lg n | — | 1.03·n·lg n at 10⁶, → n·lg n + O(n) |
| equal keys | ancestor test | ancestor test, O(n·k) claimed | ancestor test | Rules A + C, O(n(1 + H)) proved |
| presortedness | partial insertion sort per node | partial insertion sort per node | runs ≥ √n, Powersort | weak runs ≥ Θ(√n) (probe stride Θ(n^(2/3))) **plus lagged-pop outlier-tolerant chains**, Powersort, pristine-melt |
| sorted / reversed | 2n / 3n comparisons | 2n / 3n | n | n + 3 |
| O(1) runs (organ pipe, sawtooth) | Θ(n log n) | Θ(n log n) | O(n) | O(n) |
| K outliers in sorted data | Θ(n log n) | Θ(n log n) | Θ(n log n) once runs < √n | n + O(K lg n) |
| worst case | O(n log n) | O(n log n) | O(n log n) | O(n log n), Theorem 5.1 |
| extra memory | O(log n) | O(log n) | ≥ n/2 always | O(log n); ≤ n/2 lazily, only for run merges |

### 6.2 Measured, prototype (preliminary)

Apple M5 Pro, Apple clang 21, `-O3`, u64 keys, ns per element (lower is better). Each timing is the minimum over passes of the time to sort a batch of *distinct* inputs; other processes were running on the machine, so differences below ≈ 10 % are not significant. Stage 2 must reproduce these numbers with the plan in [spec.md §10](spec.md). The raw outputs of those prototype runs are not part of this repository; current measurements of the canonical implementation are in [benchmarks.md](benchmarks.md). The input generators are defined in [spec.md §10.2](spec.md).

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
