#!/usr/bin/env python3
"""verify_networks.py -- exhaustive verification of every small-N kernel used by laminar_sort.

For each network (n = 2..16) this script
  1. proves correctness with the 0-1 principle, evaluating ALL 2^n binary inputs at once
     (bit-parallel: wire i is a 2^n-bit integer whose bit x is the value of wire i on input x;
      a comparator (a,b), a<b, is  (lo,hi) = (A & B, A | B));
  2. recomputes the comparator count S and the true critical-path depth D by ASAP levelling
     (independent of the layer grouping written in the table);
  3. evaluates the superscalar cost model of theory.md section 2:
       each comparator = 1 CMP uop + 2 CSEL uops, CMP->CSEL latency 1+1 cycles,
       machine executes at most W uops per cycle; makespan by critical-path-first list
       scheduling, sandwiched by the lower bound max(ceil(3S/W), 2D);
  4. cross-checks with random permutations and duplicate-heavy inputs;
  5. verifies the hybrid kernel for n = 17..32 (two networks + bidirectional merge);
  6. with --emit-cpp prints a C++ include file, with --emit-md prints the markdown tables.

Network source: best-known size-optimal / depth-optimal networks as catalogued by
B. Dobbelaere (SorterHunter list); n<=12 sizes are proven optimal (Harder 2019),
n=16 matches Green's 60-comparator network (Knuth, TAOCP vol. 3, 5.3.4).
Layers are written exactly as scheduled; comparator (a,b) puts min on wire a, max on wire b.
"""
import sys, random

NETWORKS = {
    (2, 1, 1): [
        [(0,1)],
    ],
    (3, 3, 3): [
        [(0,2)],
        [(0,1)],
        [(1,2)],
    ],
    (4, 5, 3): [
        [(0,2), (1,3)],
        [(0,1), (2,3)],
        [(1,2)],
    ],
    (5, 9, 5): [
        [(0,3), (1,4)],
        [(0,2), (1,3)],
        [(0,1), (2,4)],
        [(1,2), (3,4)],
        [(2,3)],
    ],
    (6, 12, 5): [
        [(0,5), (1,3), (2,4)],
        [(1,2), (3,4)],
        [(0,3), (2,5)],
        [(0,1), (2,3), (4,5)],
        [(1,2), (3,4)],
    ],
    (7, 16, 6): [
        [(0,6), (2,3), (4,5)],
        [(0,2), (1,4), (3,6)],
        [(0,1), (2,5), (3,4)],
        [(1,2), (4,6)],
        [(2,3), (4,5)],
        [(1,2), (3,4), (5,6)],
    ],
    (8, 19, 6): [
        [(0,2), (1,3), (4,6), (5,7)],
        [(0,4), (1,5), (2,6), (3,7)],
        [(0,1), (2,3), (4,5), (6,7)],
        [(2,4), (3,5)],
        [(1,4), (3,6)],
        [(1,2), (3,4), (5,6)],
    ],
    (9, 25, 7): [
        [(0,3), (1,7), (2,5), (4,8)],
        [(0,7), (2,4), (3,8), (5,6)],
        [(0,2), (1,3), (4,5), (7,8)],
        [(1,4), (3,6), (5,7)],
        [(0,1), (2,4), (3,5), (6,8)],
        [(2,3), (4,5), (6,7)],
        [(1,2), (3,4), (5,6)],
    ],
    (10, 29, 8): [
        [(0,8), (1,9), (2,7), (3,5), (4,6)],
        [(0,2), (1,4), (5,8), (7,9)],
        [(0,3), (2,4), (5,7), (6,9)],
        [(0,1), (3,6), (8,9)],
        [(1,5), (2,3), (4,8), (6,7)],
        [(1,2), (3,5), (4,6), (7,8)],
        [(2,3), (4,5), (6,7)],
        [(3,4), (5,6)],
    ],
    (10, 31, 7): [
        [(0,1), (2,5), (3,6), (4,7), (8,9)],
        [(0,6), (1,8), (2,4), (3,9), (5,7)],
        [(0,2), (1,3), (4,5), (6,8), (7,9)],
        [(0,1), (2,7), (3,5), (4,6), (8,9)],
        [(1,2), (3,4), (5,6), (7,8)],
        [(1,3), (2,4), (5,7), (6,8)],
        [(2,3), (4,5), (6,7)],
    ],
    (11, 35, 8): [
        [(0,9), (1,6), (2,4), (3,7), (5,8)],
        [(0,1), (3,5), (4,10), (6,9), (7,8)],
        [(1,3), (2,5), (4,7), (8,10)],
        [(0,4), (1,2), (3,7), (5,9), (6,8)],
        [(0,1), (2,6), (4,5), (7,8), (9,10)],
        [(2,4), (3,6), (5,7), (8,9)],
        [(1,2), (3,4), (5,6), (7,8)],
        [(2,3), (4,5), (6,7)],
    ],
    (12, 39, 9): [
        [(0,8), (1,7), (2,6), (3,11), (4,10), (5,9)],
        [(0,1), (2,5), (3,4), (6,9), (7,8), (10,11)],
        [(0,2), (1,6), (5,10), (9,11)],
        [(0,3), (1,2), (4,6), (5,7), (8,11), (9,10)],
        [(1,4), (3,5), (6,8), (7,10)],
        [(1,3), (2,5), (6,9), (8,10)],
        [(2,3), (4,5), (6,7), (8,9)],
        [(4,6), (5,7)],
        [(3,4), (5,6), (7,8)],
    ],
    (12, 40, 8): [
        [(0,8), (1,7), (2,6), (3,11), (4,10), (5,9)],
        [(0,2), (1,4), (3,5), (6,8), (7,10), (9,11)],
        [(0,1), (2,9), (4,7), (5,6), (10,11)],
        [(1,3), (2,7), (4,9), (8,10)],
        [(0,1), (2,3), (4,5), (6,7), (8,9), (10,11)],
        [(1,2), (3,5), (6,8), (9,10)],
        [(2,4), (3,6), (5,8), (7,9)],
        [(1,2), (3,4), (5,6), (7,8), (9,10)],
    ],
    (13, 45, 10): [
        [(0,12), (1,10), (2,9), (3,7), (5,11), (6,8)],
        [(1,6), (2,3), (4,11), (7,9), (8,10)],
        [(0,4), (1,2), (3,6), (7,8), (9,10), (11,12)],
        [(4,6), (5,9), (8,11), (10,12)],
        [(0,5), (3,8), (4,7), (6,11), (9,10)],
        [(0,1), (2,5), (6,9), (7,8), (10,11)],
        [(1,3), (2,4), (5,6), (9,10)],
        [(1,2), (3,4), (5,7), (6,8)],
        [(2,3), (4,5), (6,7), (8,9)],
        [(3,4), (5,6)],
    ],
    (13, 46, 9): [
        [(0,11), (1,7), (2,4), (3,5), (8,9), (10,12)],
        [(0,2), (3,6), (4,12), (5,7), (8,10)],
        [(0,8), (1,3), (2,5), (4,9), (6,11), (7,12)],
        [(0,1), (2,10), (3,8), (4,6), (9,11)],
        [(1,3), (2,4), (5,10), (6,8), (7,9), (11,12)],
        [(1,2), (3,4), (5,8), (6,9), (7,10)],
        [(2,3), (4,7), (5,6), (8,11), (9,10)],
        [(4,5), (6,7), (8,9), (10,11)],
        [(3,4), (5,6), (7,8), (9,10)],
    ],
    (14, 51, 10): [
        [(0,1), (2,3), (4,5), (6,7), (8,9), (10,11), (12,13)],
        [(0,2), (1,3), (4,8), (5,9), (10,12), (11,13)],
        [(0,4), (1,2), (3,7), (5,8), (6,10), (9,13), (11,12)],
        [(0,6), (1,5), (3,9), (4,10), (7,13), (8,12)],
        [(2,10), (3,11), (4,6), (7,9)],
        [(1,3), (2,8), (5,11), (6,7), (10,12)],
        [(1,4), (2,6), (3,5), (7,11), (8,10), (9,12)],
        [(2,4), (3,6), (5,8), (7,10), (9,11)],
        [(3,4), (5,6), (7,8), (9,10)],
        [(6,7)],
    ],
    (14, 52, 9): [
        [(0,1), (2,3), (4,5), (6,7), (8,9), (10,11), (12,13)],
        [(0,2), (1,3), (4,8), (5,9), (10,12), (11,13)],
        [(0,10), (1,6), (2,11), (3,13), (5,8), (7,12)],
        [(1,4), (2,8), (3,6), (5,11), (7,10), (9,12)],
        [(0,1), (3,9), (4,10), (5,7), (6,8), (12,13)],
        [(1,5), (2,4), (3,7), (6,10), (8,12), (9,11)],
        [(1,2), (3,5), (4,6), (7,9), (8,10), (11,12)],
        [(2,3), (4,5), (6,7), (8,9), (10,11)],
        [(3,4), (5,6), (7,8), (9,10)],
    ],
    (15, 56, 10): [
        [(1,2), (3,10), (4,14), (5,8), (6,13), (7,12), (9,11)],
        [(0,14), (1,5), (2,8), (3,7), (6,9), (10,12), (11,13)],
        [(0,7), (1,6), (2,9), (4,10), (5,11), (8,13), (12,14)],
        [(0,6), (2,4), (3,5), (7,11), (8,10), (9,12), (13,14)],
        [(0,3), (1,2), (4,7), (5,9), (6,8), (10,11), (12,13)],
        [(0,1), (2,3), (4,6), (7,9), (10,12), (11,13)],
        [(1,2), (3,5), (8,10), (11,12)],
        [(3,4), (5,6), (7,8), (9,10)],
        [(2,3), (4,5), (6,7), (8,9), (10,11)],
        [(5,6), (7,8)],
    ],
    (15, 57, 9): [
        [(0,6), (1,10), (2,14), (3,9), (4,12), (5,13), (7,11)],
        [(0,7), (2,5), (3,4), (6,11), (8,10), (9,12), (13,14)],
        [(1,13), (2,3), (4,6), (5,9), (7,8), (10,14), (11,12)],
        [(0,3), (1,4), (5,7), (6,13), (8,9), (10,11), (12,14)],
        [(0,2), (1,5), (3,8), (4,6), (7,10), (9,11), (12,13)],
        [(0,1), (2,5), (3,10), (4,8), (6,7), (9,12), (11,13)],
        [(1,2), (3,4), (5,6), (7,9), (8,10), (11,12)],
        [(3,5), (4,6), (7,8), (9,10)],
        [(2,3), (4,5), (6,7), (8,9), (10,11)],
    ],
    (16, 60, 10): [
        [(0,13), (1,12), (2,15), (3,14), (4,8), (5,6), (7,11), (9,10)],
        [(0,5), (1,7), (2,9), (3,4), (6,13), (8,14), (10,15), (11,12)],
        [(0,1), (2,3), (4,5), (6,8), (7,9), (10,11), (12,13), (14,15)],
        [(0,2), (1,3), (4,10), (5,11), (6,7), (8,9), (12,14), (13,15)],
        [(1,2), (3,12), (4,6), (5,7), (8,10), (9,11), (13,14)],
        [(1,4), (2,6), (5,8), (7,10), (9,13), (11,14)],
        [(2,4), (3,6), (9,12), (11,13)],
        [(3,5), (6,8), (7,9), (10,12)],
        [(3,4), (5,6), (7,8), (9,10), (11,12)],
        [(6,7), (8,9)],
    ],
    (16, 61, 9): [
        [(0,5), (1,4), (2,12), (3,13), (6,7), (8,9), (10,15), (11,14)],
        [(0,2), (1,10), (3,6), (4,7), (5,14), (8,11), (9,12), (13,15)],
        [(0,8), (1,3), (2,11), (4,13), (5,9), (6,10), (7,15), (12,14)],
        [(0,1), (2,4), (3,8), (5,6), (7,12), (9,10), (11,13), (14,15)],
        [(1,3), (2,5), (4,8), (6,9), (7,11), (10,13), (12,14)],
        [(1,2), (3,5), (4,11), (6,8), (7,9), (10,12), (13,14)],
        [(2,3), (4,5), (6,7), (8,9), (10,11), (12,13)],
        [(4,6), (5,7), (8,10), (9,11)],
        [(3,4), (5,6), (7,8), (9,10), (11,12)],
    ],
}

# Which variant the algorithm uses for each n (size-optimal, min depth among size-optimal).
CHOSEN = {2: (2, 1, 1), 3: (3, 3, 3), 4: (4, 5, 3), 5: (5, 9, 5), 6: (6, 12, 5), 7: (7, 16, 6),
          8: (8, 19, 6), 9: (9, 25, 7), 10: (10, 29, 8), 11: (11, 35, 8), 12: (12, 39, 9),
          13: (13, 45, 10), 14: (14, 51, 10), 15: (15, 56, 10), 16: (16, 60, 10)}


def flat(layers):
    return [ce for layer in layers for ce in layer]


def zero_one_verify(n, ces):
    """Exhaustive 0-1 principle check over all 2^n inputs, bit-parallel."""
    N = 1 << n
    full = (1 << N) - 1
    wires = []
    for i in range(n):
        # bit x of wires[i] == bit i of x
        period = 1 << i
        block = ((1 << period) - 1) << period          # 0..0 1..1  (2*period bits)
        v = 0
        reps = N // (2 * period)
        # build by doubling
        v = block
        width = 2 * period
        while width < N:
            v |= v << width
            width *= 2
        wires.append(v & full)
    for a, b in ces:
        assert 0 <= a < b < n, (a, b)
        A, B = wires[a], wires[b]
        wires[a], wires[b] = A & B, A | B
    for i in range(n - 1):
        if wires[i] & ~wires[i + 1] & full:
            return False
    return True


def depth_of(n, ces):
    t = [0] * n
    for a, b in ces:
        t[a] = t[b] = max(t[a], t[b]) + 1
    return max(t)


def layers_are_valid(n, layers):
    """each written layer touches every wire at most once"""
    for layer in layers:
        seen = set()
        for a, b in layer:
            if a in seen or b in seen:
                return False
            seen.add(a); seen.add(b)
    return True


def makespan(n, ces, W):
    """uop-level list schedule: CE j = cmp_j ; (cselLo_j, cselHi_j). At most W uops per cycle."""
    if W is None:
        return 2 * depth_of(n, ces)
    m = len(ces)
    # predecessor CE on each input wire
    last = [-1] * n
    pred = []
    for j, (a, b) in enumerate(ces):
        pred.append((last[a], last[b]))
        last[a] = last[b] = j
    succ = [[] for _ in range(m)]
    for j, (pa, pb) in enumerate(pred):
        for p in (pa, pb):
            if p >= 0:
                succ[p].append(j)
    # height (in CEs) to the sink, for priority
    h = [1] * m
    for j in range(m - 1, -1, -1):
        for s in succ[j]:
            h[j] = max(h[j], 1 + h[s])
    cmp_done = [None] * m      # cycle at whose END the cmp result is available
    sel_done = [None] * m      # cycle at whose END both csels are available
    sel_left = [2] * m
    t = 0
    remaining = 3 * m
    while remaining:
        t += 1
        budget = W
        ready = []
        for j in range(m):
            if cmp_done[j] is None:
                pa, pb = pred[j]
                ok = all(p < 0 or (sel_done[p] is not None and sel_done[p] < t) for p in (pa, pb))
                if ok:
                    ready.append((-(2 * h[j]), 0, j))
            elif sel_left[j] > 0 and cmp_done[j] < t:
                for _ in range(sel_left[j]):
                    ready.append((-(2 * h[j] - 1), 1, j))
        ready.sort()
        for _, kind, j in ready[:budget]:
            if kind == 0:
                cmp_done[j] = t
            else:
                sel_left[j] -= 1
                if sel_left[j] == 0:
                    sel_done[j] = t
            remaining -= 1
    return t


def apply_network(ces, v, less=lambda x, y: x < y):
    for a, b in ces:
        if less(v[b], v[a]):
            v[a], v[b] = v[b], v[a]


def bidirectional_merge(src, h, less=lambda x, y: x < y):
    """spec.md 'bimerge': src[0:h] and src[h:n] sorted -> returns merged list. Branch-free form."""
    n = len(src)
    dst = [None] * n
    l, r = 0, h
    lr, rr = h - 1, n - 1
    of, ob = 0, n - 1
    for _ in range(n // 2):
        c = less(src[r], src[l])
        dst[of] = src[r] if c else src[l]
        of += 1; r += c; l += (not c)
        c = less(src[rr], src[lr])
        dst[ob] = src[lr] if c else src[rr]
        ob -= 1; lr -= c; rr -= (not c)
    if n & 1:
        dst[of] = src[l] if l <= lr else src[r]
    return dst


def hybrid_sort(v):
    n = len(v)
    h = n // 2
    a, b = v[:h], v[h:]
    apply_network(flat(NETWORKS[CHOSEN[h]]), a)
    apply_network(flat(NETWORKS[CHOSEN[n - h]]), b)
    return bidirectional_merge(a + b, h)


def main():
    ok = True
    rows = []
    for key in sorted(NETWORKS):
        n, S, D = key
        layers = NETWORKS[key]
        ces = flat(layers)
        good = zero_one_verify(n, ces)
        s_ok = len(ces) == S
        d_ok = depth_of(n, ces) == D and len(layers) == D and layers_are_valid(n, layers)
        # randomized cross-check (permutations + few-unique)
        rnd = random.Random(1234 + n)
        r_ok = True
        for _ in range(2000):
            v = [rnd.randrange(n if rnd.random() < .5 else 3) for _ in range(n)]
            if rnd.random() < .5:
                v = list(range(n)); rnd.shuffle(v)
            w = v[:]
            apply_network(ces, w)
            r_ok &= (w == sorted(v))
        ms = {W: makespan(n, ces, W) for W in (4, 6, 8, 10)}
        lb = {W: max(-(-3 * S // W), 2 * D) for W in (4, 6, 8, 10)}
        rows.append((n, S, D, good, s_ok, d_ok, r_ok, ms, lb, key == CHOSEN[n]))
        ok &= good and s_ok and d_ok and r_ok
    # hybrid 17..32
    rnd = random.Random(99)
    hyb_ok = True
    for n in range(17, 33):
        for _ in range(3000):
            mode = rnd.random()
            if mode < .4:
                v = list(range(n)); rnd.shuffle(v)
            elif mode < .7:
                v = [rnd.randrange(4) for _ in range(n)]
            elif mode < .8:
                v = list(range(n))[::-1]
            else:
                v = [rnd.randrange(1000) for _ in range(n)]
            hyb_ok &= (hybrid_sort(v[:]) == sorted(v))
    ok &= hyb_ok

    if "--emit-cpp" in sys.argv:
        emit_cpp()
        return 0 if ok else 1
    if "--emit-md" in sys.argv:
        emit_md(rows)
        return 0 if ok else 1

    print(" n   S   D  0-1  size depth rand | T(W=4) T(6) T(8) T(10) T(inf) | lower bounds 4/6/8/10 | chosen")
    for n, S, D, good, s_ok, d_ok, r_ok, ms, lb, ch in rows:
        print(f"{n:2d} {S:3d} {D:3d}  {'OK ' if good else 'BAD'}  {'OK ' if s_ok else 'BAD'}  {'OK ' if d_ok else 'BAD'}  "
              f"{'OK ' if r_ok else 'BAD'} | {ms[4]:5d} {ms[6]:5d} {ms[8]:4d} {ms[10]:5d} {2*D:6d} | "
              f"{lb[4]:3d}/{lb[6]:3d}/{lb[8]:3d}/{lb[10]:3d} | {'*' if ch else ''}")
    print("hybrid kernel n=17..32 (2 networks + bidirectional merge):", "OK" if hyb_ok else "BAD")
    print("ALL VERIFIED" if ok else "FAILURE")
    return 0 if ok else 1


def emit_cpp():
    print("// GENERATED by verify_networks.py --emit-cpp ; every network exhaustively verified (0-1 principle).")
    print("// CE(a,b): after the call x##a <= x##b.  Layers are separated by blank comments.")
    for n in range(2, 17):
        key = CHOSEN[n]
        layers = NETWORKS[key]
        print(f"#define LAMINAR_NET_{n}(CE) \\")
        lines = []
        for layer in layers:
            lines.append("    " + " ".join(f"CE({a},{b})" for a, b in layer))
        print(" \\\n".join(lines))
        print()


def emit_md(rows):
    print("| n | comparators S | depth D | 2D (W=inf) | T_4 | T_6 | T_8 | T_10 | LB_8 = max(ceil(3S/8), 2D) | used |")
    print("|---|---|---|---|---|---|---|---|---|---|")
    for n, S, D, good, s_ok, d_ok, r_ok, ms, lb, ch in rows:
        print(f"| {n} | {S} | {D} | {2*D} | {ms[4]} | {ms[6]} | {ms[8]} | {ms[10]} | {lb[8]} | {'yes' if ch else 'alt'} |")
    print()
    for n in range(2, 17):
        key = CHOSEN[n]
        print(f"**n = {n}** (S = {key[1]}, D = {key[2]})")
        print("```")
        for layer in NETWORKS[key]:
            print(" ".join(f"({a},{b})" for a, b in layer))
        print("```")


if __name__ == "__main__":
    sys.exit(main())
