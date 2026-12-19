#!/usr/bin/env python3
"""Re-verify the kernel listings exactly as printed in spec.md.

Independent of verify_networks.py (different parser, different evaluation method):
  1. parses every "**n = k** (S = s, D = d)" block of spec.md section 4.2;
  2. checks comparator well-formedness, layer disjointness, S, D (stated, counted and ASAP depth);
  3. proves each network by the 0-1 principle: all 2^n binary inputs, one input at a time;
  4. checks the S/D summary table and the hybrid table of section 4.3 against the listings;
  5. simulates small_sort (two networks + bimerge) for n = 17..32 on random inputs with and
     without duplicates: sorted output, permutation, exact comparison count, cursor consistency;
  6. negative control: deleting any single comparator must break the network.

Usage: python3 verify_spec.py [path/to/spec.md]
"""
import os
import random
import re
import sys


def parse_networks(text):
    nets = {}
    pat = re.compile(r"^\*\*n = (\d+)\*\* \(S = (\d+), D = (\d+)\)\s*\n\s*\n```\n(.*?)\n```", re.M | re.S)
    for m in pat.finditer(text):
        n, s, d = int(m.group(1)), int(m.group(2)), int(m.group(3))
        layers = []
        for line in m.group(4).split("\n"):
            pairs = [(int(a), int(b)) for a, b in re.findall(r"\((\d+),(\d+)\)", line)]
            assert pairs, f"n={n}: empty layer line {line!r}"
            assert re.sub(r"\(\d+,\d+\)", "", line).strip() == "", f"n={n}: junk in layer line {line!r}"
            layers.append(pairs)
        assert n not in nets, f"n={n} listed twice"
        nets[n] = (s, d, layers)
    return nets


def check_structure(n, s, d, layers):
    count = 0
    level = [0] * n  # ASAP depth per wire
    for layer in layers:
        used = set()
        for a, b in layer:
            assert 0 <= a < b < n, f"n={n}: bad comparator ({a},{b})"
            assert a not in used and b not in used, f"n={n}: wire reused inside a layer"
            used.update((a, b))
            level[a] = level[b] = max(level[a], level[b]) + 1
            count += 1
    assert count == s, f"n={n}: stated S={s}, counted {count}"
    assert len(layers) == d, f"n={n}: stated D={d}, {len(layers)} layers listed"
    assert max(level) == d, f"n={n}: stated D={d}, critical path {max(level)}"


def sorts_all_binary(n, comps):
    """0-1 principle, one input at a time. Bit i of m is the value on wire i."""
    for m in range(1 << n):
        x = m
        for a, b in comps:
            # comparator leaves min on wire a, max on wire b: swap iff wire a = 1 and wire b = 0
            if (x >> a) & 1 and not (x >> b) & 1:
                x ^= (1 << a) | (1 << b)
        ones = bin(x).count("1")
        if x != ((1 << ones) - 1) << (n - ones):  # sorted ascending = zeros on low wires
            return False
    return True


def run_network(vals, comps, counter):
    x = list(vals)
    for a, b in comps:
        counter[0] += 1
        if x[b] < x[a]:
            x[a], x[b] = x[b], x[a]
    return x


def small_sort(v, flat, counter):
    """spec.md section 4.3, transcribed."""
    n = len(v)
    if n <= 16:
        return run_network(v, flat.get(n, []), counter) if n >= 2 else list(v)
    h = n // 2
    src = run_network(v[:h], flat[h], counter) + run_network(v[h:], flat[n - h], counter)
    dst = [None] * n
    l, r, lr, rr, of, ob = 0, h, h - 1, n - 1, 0, n - 1
    for i in range(n // 2):
        assert l <= i and r <= h + i <= n - 1 and lr >= h - 1 - i >= 0 and rr >= n - 1 - i >= h, "cursor bounds"
        counter[0] += 1
        c = src[r] < src[l]
        dst[of] = src[r] if c else src[l]
        of += 1
        r += c
        l += not c
        counter[0] += 1
        c2 = src[rr] < src[lr]
        dst[ob] = src[lr] if c2 else src[rr]
        ob -= 1
        lr -= c2
        rr -= not c2
    l2, r2 = l, r
    if n & 1:
        if l <= lr:
            dst[of] = src[l]
            l2 += 1
        else:
            dst[of] = src[r]
            r2 += 1
    assert l2 == lr + 1 and r2 == rr + 1, "bimerge cursor consistency (spec 9.2)"
    return dst


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "spec.md")
    text = open(path, encoding="utf-8").read()
    nets = parse_networks(text)
    assert sorted(nets) == list(range(2, 17)), f"expected listings for n = 2..16, found {sorted(nets)}"

    flat = {}
    print(" n    S    D   structure   0-1 (all 2^n)   single-deletion mutants rejected")
    total_mutants = 0
    for n in range(2, 17):
        s, d, layers = nets[n]
        check_structure(n, s, d, layers)
        comps = [c for layer in layers for c in layer]
        flat[n] = comps
        assert sorts_all_binary(n, comps), f"n={n}: NOT a sorting network"
        rejected = 0
        for k in range(len(comps)):  # negative control: the checker must reject every mutant
            if not sorts_all_binary(n, comps[:k] + comps[k + 1:]):
                rejected += 1
        assert rejected == len(comps), f"n={n}: a comparator is redundant"
        total_mutants += rejected
        print(f"{n:2d}  {s:3d}  {d:3d}   OK          OK              {rejected}/{len(comps)}")

    # summary table of section 4.2
    rows = dict(re.findall(r"^\| (S|D) \|(.*)\|\s*$", text, re.M))
    s_row = [int(v) for v in rows["S"].split("|")]
    d_row = [int(v) for v in rows["D"].split("|")]
    assert s_row == [nets[n][0] for n in range(2, 17)], "summary table: S row differs from listings"
    assert d_row == [nets[n][1] for n in range(2, 17)], "summary table: D row differs from listings"
    print("summary table S/D rows match the listings")

    # hybrid table of section 4.3
    S = {n: nets[n][0] for n in nets}
    hyb = {int(a): (int(b), int(c), int(d)) for a, b, c, d in
           re.findall(r"^\| (\d+) \| (\d+) \+ (\d+) \| (\d+) \| \d+ \| \d+ \|\s*$", text, re.M)}
    assert sorted(hyb) == list(range(17, 33)), "hybrid table must list n = 17..32"
    rng = random.Random(20261218)
    for n in range(17, 33):
        h1, h2, cmp_stated = hyb[n]
        assert (h1, h2) == (n // 2, n - n // 2), f"hybrid n={n}: halves"
        expect = S[h1] + S[h2] + 2 * (n // 2)
        assert cmp_stated == expect, f"hybrid n={n}: table says {cmp_stated}, formula gives {expect}"
        for trial in range(4000):
            kind = trial % 4
            if kind == 0:
                v = rng.sample(range(10 * n), n)
            elif kind == 1:
                v = [rng.randrange(3) for _ in range(n)]
            elif kind == 2:
                v = [rng.randrange(n) for _ in range(n)]
            else:
                v = sorted(rng.randrange(n) for _ in range(n))
                if trial % 8 == 3:
                    v.reverse()
            counter = [0]
            out = small_sort(v, flat, counter)
            assert out == sorted(v), f"hybrid n={n}: wrong output for {v}"
            assert counter[0] == expect, f"hybrid n={n}: {counter[0]} comparisons, expected {expect}"
    print("hybrid kernel n = 17..32: sorted, exact comparison counts, cursor bounds and consistency OK")

    # small_sort on n = 0..16 with general values (redundant with 0-1, cheap)
    for n in range(0, 17):
        for _ in range(2000):
            v = [rng.randrange(max(1, n)) for _ in range(n)]
            counter = [0]
            assert small_sort(v, flat, counter) == sorted(v)
            assert counter[0] == (S[n] if n >= 2 else 0)
    print(f"negative control: {total_mutants} single-comparator deletions, all rejected")
    print("ALL VERIFIED (spec.md listings)")


if __name__ == "__main__":
    main()
