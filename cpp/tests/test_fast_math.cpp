// test_fast_math.cpp -- NaN placement in a translation unit built with -ffast-math.
//
// Under -ffinite-math-only the compiler may assume that no NaN exists and fold `x != x` to false.
// laminar::sort recognises float and double NaNs by their bit pattern, so the NaNs of a range
// still end up in front of the numbers (behind them for a descending sort), with every payload
// intact. This file tests bit patterns only: it never asks the compiler whether a value is a NaN.

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <random>
#include <vector>

#include "laminar_sort.hpp"

namespace {

template <class F>
struct Layout {
    using Bits = std::conditional_t<sizeof(F) == 8, std::uint64_t, std::uint32_t>;
    static constexpr int mantissa = sizeof(F) == 8 ? 52 : 23;
    static constexpr Bits sign = Bits{1} << (8 * sizeof(F) - 1);
    static constexpr Bits exponent = static_cast<Bits>(~sign) & static_cast<Bits>(~((Bits{1} << mantissa) - 1));

    static Bits bits(F x) {
        Bits b;
        std::memcpy(&b, &x, sizeof b);
        return b;
    }
    static bool nan(F x) { return static_cast<Bits>(bits(x) & static_cast<Bits>(~sign)) > exponent; }
};

template <class F>
bool check(const char* name) {
    using L = Layout<F>;
    using Bits = typename L::Bits;
    std::mt19937_64 rng(sizeof(F));
    bool ok = true;
    for (const std::size_t n : {0u, 1u, 2u, 17u, 64u, 65u, 1000u, 50000u}) {
        std::vector<F> input(n);
        for (std::size_t i = 0; i < n; ++i) {
            const std::uint64_t r = rng();
            if (r % 5 == 0) {  // a NaN with its own payload, quiet or signalling, either sign
                const Bits payload = static_cast<Bits>(1 + i % ((Bits{1} << (L::mantissa - 1)) - 1));
                const Bits b = L::exponent | payload | ((r >> 8) % 2 ? Bits{1} << (L::mantissa - 1) : 0) |
                               ((r >> 9) % 2 ? L::sign : 0);
                std::memcpy(&input[i], &b, sizeof b);
            } else {
                input[i] = static_cast<F>(static_cast<std::int64_t>(r >> 44) - (std::int64_t{1} << 19)) / F{4};
            }
        }
        std::vector<Bits> before(n);
        for (std::size_t i = 0; i < n; ++i) before[i] = L::bits(input[i]);
        std::sort(before.begin(), before.end());
        std::size_t nans = 0;
        for (const F x : input) nans += L::nan(x);

        for (int variant = 0; variant < 4; ++variant) {
            std::vector<F> v = input;
            const bool descending = variant >= 2;
            switch (variant) {
                case 0: laminar::sort(v.begin(), v.end()); break;
                case 1: laminar::sort_no_heap(v.begin(), v.end(), std::less<F>{}); break;
                case 2: laminar::sort(v.begin(), v.end(), std::greater<>{}); break;
                default: laminar::sort_no_heap(v.begin(), v.end(), std::greater<F>{}); break;
            }
            std::vector<Bits> after(n);
            for (std::size_t i = 0; i < n; ++i) after[i] = L::bits(v[i]);
            std::sort(after.begin(), after.end());
            bool good = after == before;
            const std::size_t first = descending ? 0 : nans, last = descending ? n - nans : n;
            for (std::size_t i = 0; i < n; ++i) good = good && L::nan(v[i]) == (i < first || i >= last);
            for (std::size_t i = first + 1; i < last; ++i)
                good = good && (descending ? v[i] <= v[i - 1] : v[i - 1] <= v[i]);
            if (!good) {
                std::printf("test_fast_math: %s variant %d n=%zu FAILED\n", name, variant, n);
                ok = false;
            }
        }
    }
    return ok;
}

}  // namespace

int main() {
    const bool f32 = check<float>("f32"), f64 = check<double>("f64");
    const bool ok = f32 && f64;
    std::printf(ok ? "test_fast_math: ALL PASSED\n" : "test_fast_math: FAILED\n");
    return ok ? 0 : 1;
}
