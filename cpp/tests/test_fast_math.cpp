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

    static Bits bits(const F& x) {
        Bits b;
        std::memcpy(&b, &x, sizeof b);
        return b;
    }
    static F from_bits(Bits b) {
        F x;
        std::memcpy(&x, &b, sizeof x);
        return x;
    }
    static bool nan(const F& x) { return static_cast<Bits>(bits(x) & static_cast<Bits>(~sign)) > exponent; }
    // Under -ffast-math (-fno-signed-zeros), compilers may fold compare-exchange selects into
    // min/max instructions that treat -0.0 and +0.0 as interchangeable. Canonicalize finite zero
    // sign bits while still checking every NaN sign bit/payload and every non-zero finite bit.
    static Bits canonical_bits(const F& x) {
        const Bits b = bits(x);
        return b == sign ? Bits{0} : b;
    }
};

template <class F>
bool verify_result(const std::vector<F>& input, const std::vector<F>& v, bool descending, bool check_nan_order) {
    using L = Layout<F>;
    using Bits = typename L::Bits;
    const std::size_t n = input.size();
    std::vector<Bits> before(n), after(n);
    std::size_t nans = 0;
    for (std::size_t i = 0; i < n; ++i) {
        before[i] = L::canonical_bits(input[i]);
        after[i] = L::canonical_bits(v[i]);
        nans += L::nan(input[i]);
    }
    std::sort(before.begin(), before.end());
    std::sort(after.begin(), after.end());
    if (after != before) return false;
    const std::size_t first = (check_nan_order && !descending) ? nans : 0;
    const std::size_t last = (check_nan_order && descending) ? n - nans : n;
    if (check_nan_order) {
        for (std::size_t i = 0; i < n; ++i)
            if (L::nan(v[i]) != (i < first || i >= last)) return false;
    }
    for (std::size_t i = first + 1; i < last; ++i)
        if (!(descending ? v[i] <= v[i - 1] : v[i - 1] <= v[i])) return false;
    return true;
}

template <class F>
bool check(const char* name) {
    using L = Layout<F>;
    using Bits = typename L::Bits;
    std::mt19937_64 rng(sizeof(F));
    bool ok = true;
    const F neg_zero = L::from_bits(L::sign);
    const F pos_zero = L::from_bits(Bits{0});

    for (const std::size_t n : {0u, 1u, 2u, 17u, 64u, 65u, 1000u, 50000u}) {
        std::vector<F> input(n);
        for (std::size_t i = 0; i < n; ++i) {
            const std::uint64_t r = rng();
            if (r % 7 == 0) {  // a NaN with its own payload, quiet or signalling, either sign
                const Bits payload = static_cast<Bits>(1 + i % ((Bits{1} << (L::mantissa - 1)) - 1));
                const Bits b = L::exponent | payload | ((r >> 8) % 2 ? Bits{1} << (L::mantissa - 1) : 0) |
                               ((r >> 9) % 2 ? L::sign : 0);
                input[i] = L::from_bits(b);
            } else if (r % 7 == 1) {
                input[i] = (r >> 8) % 2 ? neg_zero : pos_zero;
            } else {
                input[i] = static_cast<F>(static_cast<std::int64_t>(r >> 44) - (std::int64_t{1} << 19)) / F{4};
            }
        }

        for (int variant = 0; variant < 4; ++variant) {
            std::vector<F> v = input;
            const bool descending = variant >= 2;
            switch (variant) {
                case 0: laminar::sort(v.begin(), v.end()); break;
                case 1: laminar::sort_no_heap(v.begin(), v.end(), std::less<F>{}); break;
                case 2: laminar::sort(v.begin(), v.end(), std::greater<>{}); break;
                default: laminar::sort_no_heap(v.begin(), v.end(), std::greater<F>{}); break;
            }
            if (!verify_result(input, v, descending, true)) {
                std::printf("test_fast_math: %s variant %d n=%zu FAILED\n", name, variant, n);
                ok = false;
            }
        }
    }

    // Two and four sorted runs with interleaved ranges and explicit -0.0 / +0.0 (plus optional NaNs)
    // to exercise interleaved multi-chain floating-point merges under -ffast-math.
    for (const std::size_t run_len : {128u, 1024u}) {
        for (const int runs : {2, 4}) {
            std::vector<F> with_nans, finite_only;
            for (int r = 0; r < runs; ++r) {
                std::vector<F> run(run_len);
                for (std::size_t i = 0; i < run_len; ++i) {
                    const std::uint64_t x = rng();
                    if (i % 5 == 0)
                        run[i] = (x & 1) ? neg_zero : pos_zero;
                    else
                        run[i] = static_cast<F>(static_cast<std::int64_t>(i) - static_cast<std::int64_t>(run_len / 2)) +
                                 static_cast<F>(r) / F{8};
                }
                std::sort(run.begin(), run.end());
                finite_only.insert(finite_only.end(), run.begin(), run.end());
                // Inject a few payloaded NaNs into the NaN copy so natural-order separation + merge both run.
                for (std::size_t j = 0; j < 4; ++j) {
                    const Bits payload = static_cast<Bits>(1 + r * 16 + j);
                    run[j * 17 % run_len] = L::from_bits(L::exponent | payload | (j & 1 ? L::sign : Bits{0}));
                }
                with_nans.insert(with_nans.end(), run.begin(), run.end());
            }

            // Natural-order merges (ascending & descending, heap & no-heap) with NaNs and +/-0.0.
            for (int variant = 0; variant < 4; ++variant) {
                std::vector<F> v = with_nans;
                const bool descending = variant >= 2;
                switch (variant) {
                    case 0: laminar::sort(v.begin(), v.end()); break;
                    case 1: laminar::sort_no_heap(v.begin(), v.end(), std::less<F>{}); break;
                    case 2: laminar::sort(v.begin(), v.end(), std::greater<>{}); break;
                    default: laminar::sort_no_heap(v.begin(), v.end(), std::greater<F>{}); break;
                }
                if (!verify_result(with_nans, v, descending, true)) {
                    std::printf("test_fast_math: %s merge variant %d runs=%d len=%zu FAILED\n", name, variant, runs,
                                run_len);
                    ok = false;
                }
            }

            // Custom comparators (non-natural order, NaN-free) over both small and merged inputs,
            // checking that signed-zero bit counts and sort order survive -ffast-math.
            const auto custom_lt = [](F a, F b) { return a < b; };
            const auto custom_gt = [](F a, F b) { return a > b; };
            for (int variant = 0; variant < 4; ++variant) {
                std::vector<F> v = finite_only;
                const bool descending = variant >= 2;
                switch (variant) {
                    case 0: laminar::sort(v.begin(), v.end(), custom_lt); break;
                    case 1: laminar::sort_no_heap(v.begin(), v.end(), custom_lt); break;
                    case 2: laminar::sort(v.begin(), v.end(), custom_gt); break;
                    default: laminar::sort_no_heap(v.begin(), v.end(), custom_gt); break;
                }
                if (!verify_result(finite_only, v, descending, false)) {
                    std::printf("test_fast_math: %s custom-cmp variant %d runs=%d len=%zu FAILED\n", name, variant,
                                runs, run_len);
                    ok = false;
                }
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
