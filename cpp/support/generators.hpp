// generators.hpp -- input generators shared by the test suite and the benchmark harness.
//
// The 24 classes of docs/spec.md §10.2, in the order of that table, followed by three structured
// extras. Every generator fills a vector of u64 keys from a per-input seed; to_key<T>() maps a key
// to another element type without changing the order structure.

#ifndef LAMINAR_SUPPORT_GENERATORS_HPP_INCLUDED
#define LAMINAR_SUPPORT_GENERATORS_HPP_INCLUDED

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <random>
#include <span>
#include <string>
#include <type_traits>
#include <vector>

namespace laminar_gen {

using u64 = std::uint64_t;
using Keys = std::vector<u64>;
using Rng = std::mt19937_64;

inline std::size_t isqrt(std::size_t n) {
    auto s = static_cast<std::size_t>(std::sqrt(static_cast<double>(n)));
    while (s * s > n) --s;
    while ((s + 1) * (s + 1) <= n) ++s;
    return s;
}

inline std::size_t icbrt(std::size_t n) {
    auto c = static_cast<std::size_t>(std::cbrt(static_cast<double>(n)));
    while (c * c * c > n) --c;
    while ((c + 1) * (c + 1) * (c + 1) <= n) ++c;
    return c;
}

namespace detail {

inline void iota(Keys& v) {
    for (std::size_t i = 0; i < v.size(); ++i) v[i] = i;
}

inline void reversed(Keys& v) {
    for (std::size_t i = 0; i < v.size(); ++i) v[i] = v.size() - i;
}

inline void random_swaps(Keys& v, std::size_t count, Rng& rng) {
    for (std::size_t s = 0; s < count; ++s) std::swap(v[rng() % v.size()], v[rng() % v.size()]);
}

}  // namespace detail

inline void random(Keys& v, Rng& rng) {
    for (u64& x : v) x = rng();
}

inline void sorted(Keys& v, Rng&) { detail::iota(v); }

inline void reverse(Keys& v, Rng&) { detail::reversed(v); }

inline void all_equal(Keys& v, Rng&) { std::fill(v.begin(), v.end(), u64{42}); }

inline void organ_pipe(Keys& v, Rng&) {
    const std::size_t n = v.size();
    for (std::size_t i = 0; i < n; ++i) v[i] = i < n / 2 ? i : n - i;
}

inline void sawtooth_8(Keys& v, Rng&) {
    const std::size_t t = std::max<std::size_t>(1, v.size() / 8);
    for (std::size_t i = 0; i < v.size(); ++i) v[i] = i % t;
}

inline void desc_saw_8(Keys& v, Rng&) {
    const std::size_t t = std::max<std::size_t>(1, v.size() / 8);
    for (std::size_t i = 0; i < v.size(); ++i) v[i] = t - i % t;
}

inline void sawtooth_sqrt(Keys& v, Rng&) {
    const std::size_t t = std::max<std::size_t>(1, 4 * isqrt(v.size()));
    for (std::size_t i = 0; i < v.size(); ++i) v[i] = i % t;
}

inline void saw_short_16(Keys& v, Rng& rng) {
    for (std::size_t i = 0; i < v.size(); ++i) v[i] = (i % 16) * 1000003 + rng() % 1000;
}

inline void rotated(Keys& v, Rng&) {
    const std::size_t n = v.size();
    for (std::size_t i = 0; i < n; ++i) v[i] = (i + n / 3) % n;
}

inline void sorted_tail5(Keys& v, Rng& rng) {
    const std::size_t n = v.size();
    detail::iota(v);
    for (std::size_t i = n - n / 20; i < n; ++i) v[i] = rng() % n;
}

inline void sorted_head5(Keys& v, Rng& rng) {
    const std::size_t n = v.size();
    detail::iota(v);
    for (std::size_t i = 0; i < n / 20; ++i) v[i] = rng() % n;
}

inline void swaps_1pct(Keys& v, Rng& rng) {
    detail::iota(v);
    detail::random_swaps(v, v.size() / 100, rng);
}

inline void swaps_sqrt(Keys& v, Rng& rng) {
    detail::iota(v);
    if (!v.empty()) detail::random_swaps(v, isqrt(v.size()), rng);
}

inline void rev_swaps_1pct(Keys& v, Rng& rng) {
    detail::reversed(v);
    detail::random_swaps(v, v.size() / 100, rng);
}

inline void outliers_5pct(Keys& v, Rng& rng) {
    const std::size_t n = v.size();
    detail::iota(v);
    for (std::size_t s = 0; s < n / 20; ++s) v[rng() % n] = rng() % n;
}

inline void few_16(Keys& v, Rng& rng) {
    for (u64& x : v) x = rng() % 16;
}

inline void few_2(Keys& v, Rng& rng) {
    for (u64& x : v) x = rng() % 2;
}

inline void few_sqrt(Keys& v, Rng& rng) {
    const u64 k = std::max<std::size_t>(1, isqrt(v.size()));
    for (u64& x : v) x = rng() % k;
}

// Ranks from Zipf(s = 1) over n ranks, by inverse CDF on the harmonic numbers.
inline void zipf_1(Keys& v, Rng& rng) {
    const std::size_t n = v.size();
    std::vector<double> harmonic(n);
    double sum = 0;
    for (std::size_t k = 0; k < n; ++k) harmonic[k] = sum += 1.0 / static_cast<double>(k + 1);
    std::uniform_real_distribution<double> uniform(0.0, sum);
    for (u64& x : v) {
        const auto it = std::lower_bound(harmonic.begin(), harmonic.end(), uniform(rng));
        x = static_cast<u64>(std::min<std::ptrdiff_t>(it - harmonic.begin(), static_cast<std::ptrdiff_t>(n) - 1));
    }
}

inline void rev_dups(Keys& v, Rng&) {
    for (std::size_t i = 0; i < v.size(); ++i) v[i] = (v.size() - i) / 4;
}

// Musser's median-of-3 killer.
inline void med3_killer(Keys& v, Rng&) {
    detail::iota(v);
    const std::size_t m = v.size() & ~std::size_t{1}, k = m / 2;
    for (std::size_t i = 1; i <= k; ++i) {
        if (i % 2 == 1) {
            v[i - 1] = i;
            v[i] = k + i;
        }
        if (k + i - 1 < m) v[k + i - 1] = 2 * i;
    }
}

inline void push_middle(Keys& v, Rng&) {
    const std::size_t n = v.size();
    if (n == 0) return;
    for (std::size_t i = 0; i + 1 < n; ++i) v[i] = i + (i >= n / 2);
    v[n - 1] = n / 2;
}

inline void two_interleaved(Keys& v, Rng&) {
    const std::size_t n = v.size();
    for (std::size_t i = 0; i < n; ++i) v[i] = i % 2 == 1 ? i / 2 : n + i / 2;
}

// Sorted, with 1 % of the elements overwritten by garbage in blocks of 100.
inline void garbage_blocks_1pct(Keys& v, Rng& rng) {
    const std::size_t n = v.size(), block = std::min<std::size_t>(100, n);
    detail::iota(v);
    for (std::size_t b = 0; b < n / 100 / 100; ++b) {
        const std::size_t at = rng() % (n - block + 1);
        for (std::size_t i = at; i < at + block; ++i) v[i] = rng() % n;
    }
}

// 100 sorted runs of random keys.
inline void runs_100(Keys& v, Rng& rng) {
    const std::size_t n = v.size(), len = std::max<std::size_t>(1, n / 100);
    random(v, rng);
    for (std::size_t at = 0; at < n; at += len) {
        std::sort(v.begin() + static_cast<std::ptrdiff_t>(at),
                  v.begin() + static_cast<std::ptrdiff_t>(std::min(n, at + len)));
    }
}

// r = floor(cbrt(n)) runs, each one half zeros followed by one half ones: key entropy 1 bit, yet
// r runs. Shows that comparisons, unlike moves, are O(n) when the merges gallop on both sides.
inline void binary_runs(Keys& v, Rng&) {
    const std::size_t n = v.size(), len = std::max<std::size_t>(2, n / std::max<std::size_t>(1, icbrt(n)));
    for (std::size_t i = 0; i < n; ++i) v[i] = i % len >= len / 2;
}

struct Generator {
    const char* name;
    void (*fill)(Keys&, Rng&);
};

// The 24 generators of spec §10.2.
inline constexpr Generator spec_generators[] = {
    {"random", random},
    {"sorted", sorted},
    {"reverse", reverse},
    {"all_equal", all_equal},
    {"organ_pipe", organ_pipe},
    {"sawtooth_8", sawtooth_8},
    {"desc_saw_8", desc_saw_8},
    {"sawtooth_sqrt", sawtooth_sqrt},
    {"saw_short_16", saw_short_16},
    {"rotated", rotated},
    {"sorted_tail5", sorted_tail5},
    {"sorted_head5", sorted_head5},
    {"swaps_1pct", swaps_1pct},
    {"swaps_sqrt", swaps_sqrt},
    {"rev_swaps_1pct", rev_swaps_1pct},
    {"outliers_5pct", outliers_5pct},
    {"few_16", few_16},
    {"few_2", few_2},
    {"few_sqrt", few_sqrt},
    {"zipf_1", zipf_1},
    {"rev_dups", rev_dups},
    {"med3_killer", med3_killer},
    {"push_middle", push_middle},
    {"two_interleaved", two_interleaved},
};

inline constexpr Generator extra_generators[] = {
    {"garbage_blocks_1pct", garbage_blocks_1pct},
    {"runs_100", runs_100},
    {"binary_runs", binary_runs},
};

inline Keys make(const Generator& g, std::size_t n, u64 seed) {
    Keys v(n);
    Rng rng(seed);
    g.fill(v, rng);
    return v;
}

// Monotone (non-strictly) maps of a u64 key to other element types.
template <class T>
T to_key(u64 x) {
    if constexpr (std::is_same_v<T, std::string>) {
        char buf[32];
        std::snprintf(buf, sizeof buf, "key-%020llu", static_cast<unsigned long long>(x));  // too long for SSO
        return buf;
    } else if constexpr (std::is_signed_v<T> && std::is_integral_v<T>) {
        // Flipping the top bit preserves the order and makes the lower half of the range negative.
        using U = std::make_unsigned_t<T>;
        return static_cast<T>(static_cast<U>(static_cast<U>(x) ^ static_cast<U>(U{1} << (8 * sizeof(T) - 1))));
    } else {
        return static_cast<T>(x);
    }
}

template <class T>
std::vector<T> convert(std::span<const u64> keys) {
    std::vector<T> out;
    out.reserve(keys.size());
    for (const u64 x : keys) out.push_back(to_key<T>(x));
    return out;
}

}  // namespace laminar_gen

#endif  // LAMINAR_SUPPORT_GENERATORS_HPP_INCLUDED
