// test_laminar.cpp -- test suite for laminar_sort.hpp (docs/spec.md §10.1).
//
//   test_laminar              run every section
//   test_laminar NAME...      run only the named sections (see `sections` at the bottom)
//
// Environment: LAMINAR_FUZZ_ELEMENTS overrides the number of elements of the differential fuzz.
// The suite scales itself down when built with AddressSanitizer.

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <climits>
#include <cmath>
#include <compare>
#include <concepts>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <iterator>
#include <limits>
#include <list>
#include <memory>
#include <optional>
#include <random>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "generators.hpp"
#include "laminar_ffi.h"
#include "laminar_sort.hpp"
#include "odr_probe.hpp"

// ---- a namespace that tries to capture the library's internal calls -----------------------------
//
// Every helper of laminar::detail that is called with a user's type has a twin here: the same
// signature, plus a constraint, which makes the twin the better candidate wherever argument-
// dependent lookup can see it. The library must therefore call its helpers by qualified name. A
// twin that is reached records the fact and does nothing useful; `select` returns the wrong
// operand, the silent corruption an unqualified call would cause.
namespace hostile {

using std::size_t;
namespace ld = laminar::detail;

inline bool hijacked = false;

struct V16 {  // fast path
    std::uint64_t key, id;
};
struct V64 {  // generic path
    std::uint64_t key, id;
    std::uint64_t pad[6];
};
struct Less {
    template <class A, class B>
    bool operator()(const A& a, const B& b) const {
        return a.key < b.key;
    }
};

inline V16 select(bool c, const V16& a, const V16& b) {
    hijacked = true;
    return c ? b : a;
}
template <class T>
    requires true
T select(bool c, const T& a, const T& b) {
    hijacked = true;
    return c ? b : a;
}
template <class T>
    requires true
T* base(T* p) noexcept {
    hijacked = true;
    return p;
}
template <class It>
    requires true
It base(const ld::cursor<It>& c) {
    hijacked = true;
    return c.it;
}
template <class V>
    requires true
void swap_elements(const V&, size_t, size_t) {
    hijacked = true;
}
template <class V>
    requires true
decltype(auto) take(const V& v, size_t i) {
    hijacked = true;
    return std::move(v[i]);
}
template <bool Desc, class L, class X, class Y>
    requires true
bool breaks(L&, const X&, const Y&) {
    hijacked = true;
    return false;
}
template <class Pred>
    requires true
size_t partition_point(size_t n, Pred) {
    hijacked = true;
    return n / 2;
}
#define HOSTILE_GALLOP(name)                                                            \
    template <class V, class Z, class L>                                                \
        requires true                                                                   \
    size_t name(const V&, size_t b, size_t, const Z&, L&, size_t = ld::gallop_stride) { \
        hijacked = true;                                                                \
        return b;                                                                       \
    }
HOSTILE_GALLOP(gallop_first_gt)
HOSTILE_GALLOP(gallop_first_ge)
HOSTILE_GALLOP(gallop_suffix_gt)
HOSTILE_GALLOP(gallop_suffix_ge)
#undef HOSTILE_GALLOP
template <class A, class B, class L>
    requires true
size_t corank(const A&, const B&, size_t, size_t lo, size_t, L&) {
    hijacked = true;
    return lo;
}
template <class V, class L>
    requires true
size_t med3(const V&, size_t a, size_t, size_t, L&) {
    hijacked = true;
    return a;
}
template <class V, class L>
    requires true
size_t pseudomedian(const V&, size_t, unsigned, ld::Rng&, L&) {
    hijacked = true;
    return 0;
}
#define HOSTILE_NET(n)              \
    template <class T, class L>     \
        requires true               \
    void net##n(const T*, T*, L&) { \
        hijacked = true;            \
    }
HOSTILE_NET(2)
HOSTILE_NET(3)
HOSTILE_NET(4)
HOSTILE_NET(5)
HOSTILE_NET(6)
HOSTILE_NET(7)
HOSTILE_NET(8)
HOSTILE_NET(9)
HOSTILE_NET(10)
HOSTILE_NET(11)
HOSTILE_NET(12)
HOSTILE_NET(13)
HOSTILE_NET(14)
HOSTILE_NET(15)
HOSTILE_NET(16)
#undef HOSTILE_NET
template <class T, class L>
    requires true
void net_sort(const T*, T*, size_t, L&) {
    hijacked = true;
}
template <class T, class L>
    requires true
void bimerge(const T*, size_t, size_t, T*, L&) {
    hijacked = true;
}
template <class T, class L>
    requires true
void bimerge_pair(ld::Bimerge<T>, ld::Bimerge<T>, L&) {
    hijacked = true;
}
template <size_t LeafMax, class T, class L>
    requires true
void small_sort(T*, size_t, L&) {
    hijacked = true;
}
template <class T, class Pred>
    requires true
size_t partition(T*, size_t, Pred) {
    hijacked = true;
    return 0;
}
template <class T, class L>
    requires true
void heapsort(T*, size_t, L&) {
    hijacked = true;
}
template <class K, class L>
    requires true
void quicksort(typename K::iterator, size_t, std::optional<typename K::iterator>, unsigned, ld::Rng&, L&) {
    hijacked = true;
}
template <class K, class L>
    requires true
void quicksort_top(typename K::iterator, size_t, L&, std::uint64_t) {
    hijacked = true;
}
template <class K, class L>
    requires true
void merge_in_place(typename K::iterator, size_t, size_t, typename K::value_type*, size_t, L&) {
    hijacked = true;
}
template <class K, class L>
    requires true
bool merge_adjacent(typename K::iterator, size_t, size_t, size_t,
                    ld::Scratch<typename K::config, typename K::value_type>&, L&) {
    hijacked = true;
    return true;
}
template <class K, class L>
    requires true
void sort_range(typename K::iterator, size_t, L&, std::uint64_t) {
    hijacked = true;
}
template <class V>
    requires true
size_t separate_nans(const V&, size_t, bool) {
    hijacked = true;
    return 0;
}
template <class Cfg, class V, class L>
    requires true
void sort_values(V, size_t, L&, std::uint64_t) {
    hijacked = true;
}
template <class Cfg, class It, class L>
    requires true
void sort_impl(It, It, L&, std::uint64_t) {
    hijacked = true;
}

// Every other element of a vector of doubles, for an iterator whose namespace is this one.
struct StridedDouble {
    using value_type = double;
    using reference = double&;
    using storage = std::vector<double>;
    static double& at(storage& s, std::ptrdiff_t i) { return s[static_cast<size_t>(2 * i)]; }
};

}  // namespace hostile

// A stateless comparator on pointers that its author declares cheap (the default says it is not).
struct CheapDerefLess {
    static inline std::uint64_t calls = 0;
    bool operator()(const std::uint64_t* a, const std::uint64_t* b) const { return ++calls, *a < *b; }
};
template <>
struct laminar::is_cheap_comparator<CheapDerefLess, const std::uint64_t*> : std::true_type {};

namespace {

using std::size_t;
using u8 = std::uint8_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using i64 = std::int64_t;
using laminar_gen::Generator;
using laminar_gen::Keys;

#if defined(__SANITIZE_ADDRESS__)
constexpr bool sanitized = true;
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
constexpr bool sanitized = true;
#else
constexpr bool sanitized = false;
#endif
#else
constexpr bool sanitized = false;
#endif

// ---- harness ------------------------------------------------------------------------------------

long g_checks = 0;
long g_failures = 0;

#if defined(__GNUC__)
__attribute__((format(printf, 1, 2)))
#endif
void fail(const char* format, ...) {
    if (++g_failures > 25) return;  // the first failures tell the story
    std::va_list args;
    va_start(args, format);
    std::printf("    FAIL: ");
    std::vprintf(format, args);
    std::printf("\n");
    va_end(args);
}

// Evaluates to the condition, so a caller can stop early.
#define CHECK(cond, ...) (++g_checks, (cond) ? true : (fail(__VA_ARGS__), false))

constexpr u64 mix(u64 x) { return laminar::detail::mix_seed(x); }

double lg(size_t n) { return std::log2(static_cast<double>(n)); }

// ---- element types ------------------------------------------------------------------------------

struct Rec16 {  // fast path, ordered by key only
    u64 key, id;
};

struct Wide64 {  // generic path: trivially copyable but larger than 16 bytes
    u64 key, id;
    u64 pad[6];
};

struct MoveOnly {  // generic path: owns memory, cannot be copied
    std::unique_ptr<u64> key;
    u64 id;
};

struct TrivialMoveOnly {  // trivially copyable in the language sense, yet not copyable
    u64 key, id;
    TrivialMoveOnly(u64 k, u64 i) : key(k), id(i) {}
    TrivialMoveOnly(TrivialMoveOnly&&) = default;
    TrivialMoveOnly& operator=(TrivialMoveOnly&&) = default;
    TrivialMoveOnly(const TrivialMoveOnly&) = delete;
    TrivialMoveOnly& operator=(const TrivialMoveOnly&) = delete;
};

static_assert(laminar::detail::fast_path_eligible<u8>);
static_assert(laminar::detail::fast_path_eligible<double>);
static_assert(laminar::detail::fast_path_eligible<Rec16>);
static_assert(!laminar::detail::fast_path_eligible<Wide64>);
static_assert(!laminar::detail::fast_path_eligible<std::string>);
static_assert(!laminar::detail::fast_path_eligible<MoveOnly>);
static_assert(!laminar::detail::fast_path_eligible<TrivialMoveOnly>);

template <class T>
T make_elem(u64 key, u64 id) {
    if constexpr (std::is_arithmetic_v<T> || std::is_same_v<T, std::string>) {
        return laminar_gen::to_key<T>(key);
    } else if constexpr (std::is_same_v<T, Rec16>) {
        return {key, id};
    } else if constexpr (std::is_same_v<T, Wide64>) {
        Wide64 w{key, id, {}};
        for (size_t i = 0; i < 6; ++i) w.pad[i] = mix(id + i);
        return w;
    } else if constexpr (std::is_same_v<T, MoveOnly>) {
        return MoveOnly{std::make_unique<u64>(key), id};
    } else {
        return T(key, id);
    }
}

template <class T>
std::vector<T> build(const Keys& keys) {
    std::vector<T> v;
    v.reserve(keys.size());
    for (size_t i = 0; i < keys.size(); ++i) v.push_back(make_elem<T>(keys[i], i));
    return v;
}

// What the test comparators order by.
template <class T>
    requires std::is_arithmetic_v<T>
T order_key(T x) {
    return x;
}
u64 order_key(const Rec16& r) { return r.key; }
u64 order_key(const Wide64& w) { return w.key; }
u64 order_key(const TrivialMoveOnly& t) { return t.key; }
u64 order_key(const MoveOnly& m) { return *m.key; }
const std::string& order_key(const std::string& s) { return s; }

// A value that pins down the whole element: equal multisets of identities mean a permutation.
template <std::integral T>
u64 identity(T x) {
    return static_cast<u64>(x);
}
template <std::floating_point T>
u64 identity(T x) {
    u64 bits = 0;
    std::memcpy(&bits, &x, sizeof x);
    return bits;
}
u64 identity(const Rec16& r) { return mix(r.key ^ mix(r.id)); }
u64 identity(const TrivialMoveOnly& t) { return mix(t.key ^ mix(t.id)); }
u64 identity(const Wide64& w) {
    u64 h = mix(w.key ^ mix(w.id));
    for (const u64 p : w.pad) h = mix(h ^ p);
    return h;
}
u64 identity(const MoveOnly& m) { return m.key ? mix(*m.key ^ mix(m.id)) : 0xDEADDEADDEADDEADu; }
u64 identity(const std::string& s) { return std::hash<std::string>{}(s); }

template <class Range>
std::vector<u64> identities(const Range& v) {
    std::vector<u64> ids;
    ids.reserve(v.size());
    for (const auto& x : v) ids.push_back(identity(x));
    std::sort(ids.begin(), ids.end());
    return ids;
}

template <class Range, class Less>
bool sorted_by(const Range& v, Less less) {
    for (size_t i = 1; i < v.size(); ++i)
        if (less(v[i], v[i - 1])) return false;
    return true;
}

// ---- comparators --------------------------------------------------------------------------------

struct KeyLess {  // stateless: takes the "cheap comparator" kernels on the fast path
    template <class T>
    bool operator()(const T& a, const T& b) const {
        return order_key(a) < order_key(b);
    }
};

template <class T>
bool key_less_fn(const T& a, const T& b) {  // used through a pointer: the "expensive" kernels
    return order_key(a) < order_key(b);
}

struct StaticCountLess {  // stateless and counting
    static inline u64 count = 0;
    template <class T>
    bool operator()(const T& a, const T& b) const {
        ++count;
        return order_key(a) < order_key(b);
    }
};

struct DerefLess {  // stateless, but it follows pointers: not cheap by default
    static inline u64 calls = 0;
    bool operator()(const u64* a, const u64* b) const { return ++calls, *a < *b; }
};

enum class Grade : u8 { low, mid, high };

// Which comparators get the cheap-comparator kernels (laminar::is_cheap_comparator).
static_assert(laminar::is_cheap_comparator<std::less<>, u64>::value);
static_assert(laminar::is_cheap_comparator<std::greater<double>, double>::value);
static_assert(laminar::is_cheap_comparator<std::less<>, Grade>::value);
static_assert(laminar::is_cheap_comparator<KeyLess, Rec16>::value);
static_assert(laminar::is_cheap_comparator<StaticCountLess, u64>::value);
static_assert(!laminar::is_cheap_comparator<bool (*)(const u64&, const u64&), u64>::value);
static_assert(!laminar::is_cheap_comparator<std::function<bool(u64, u64)>, u64>::value);
static_assert(!laminar::is_cheap_comparator<std::less<>, const char*>::value);
static_assert(!laminar::is_cheap_comparator<DerefLess, const u64*>::value);
static_assert(laminar::is_cheap_comparator<CheapDerefLess, const u64*>::value);
static_assert(!laminar::is_cheap_comparator<std::less<>, std::string_view>::value);
static_assert(!laminar::is_cheap_comparator<std::less<>, std::u16string_view>::value);
static_assert(!laminar::is_cheap_comparator<KeyLess, Wide64>::value);
static_assert(laminar::detail::fast_path_eligible<std::string_view> && laminar::detail::fast_path_eligible<const u64*>);

// The entry points take random-access iterators whose elements can be permuted, and nothing else.
template <class It>
concept laminar_sortable = requires(It it) {
    laminar::sort(it, it);
    laminar::sort_no_heap(it, it);
    laminar::sort_with<laminar::Config>(it, it);
};
static_assert(laminar_sortable<u64*> && laminar_sortable<std::vector<std::string>::iterator>);
static_assert(laminar_sortable<std::deque<int>::iterator> && laminar_sortable<std::vector<int>::reverse_iterator>);
static_assert(laminar_sortable<std::vector<MoveOnly>::iterator>);
static_assert(!laminar_sortable<const u64*> && !laminar_sortable<std::vector<int>::const_iterator>);
static_assert(!laminar_sortable<std::list<int>::iterator>);

// The switches are part of the policy types.
static_assert(
    std::same_as<laminar::Config, laminar::BasicConfig<LAMINAR_SCRATCH_DIV, LAMINAR_MERGE_CHAINS, LAMINAR_RUNS != 0,
                                                       LAMINAR_TOLERANT != 0, LAMINAR_GALLOP != 0>>);
static_assert(laminar::NoHeapConfig::scratch_div == 0 && !std::same_as<laminar::Config, laminar::NoHeapConfig>);

// ---- sorters ------------------------------------------------------------------------------------

struct HeapSort {
    static constexpr const char* name = "sort";
    template <class V, class Less>
    static void run(V& v, Less less) {
        laminar::sort(v.begin(), v.end(), less);
    }
};

struct NoHeapSort {
    static constexpr const char* name = "sort_no_heap";
    template <class V, class Less>
    static void run(V& v, Less less) {
        laminar::sort_no_heap(v.begin(), v.end(), less);
    }
};

template <class Cfg>
struct ConfigSort {
    static constexpr const char* name = "sort_with";
    template <class V, class Less>
    static void run(V& v, Less less) {
        laminar::sort_with<Cfg>(v.begin(), v.end(), less);
    }
};

// Sorts build<T>(keys) and checks that the result is an ordered permutation of the input.
template <class T, class Sorter, class Less>
bool check_sort(const Keys& keys, Less less, const char* what, const char* gen, u64 seed) {
    std::vector<T> v = build<T>(keys);
    const std::vector<u64> before = identities(v);
    Sorter::run(v, less);
    const bool ordered = CHECK(sorted_by(v, less), "%s/%s: not sorted (%s, n=%zu, seed=%llu)", what, Sorter::name, gen,
                               keys.size(), static_cast<unsigned long long>(seed));
    const bool permuted = CHECK(identities(v) == before, "%s/%s: not a permutation (%s, n=%zu, seed=%llu)", what,
                                Sorter::name, gen, keys.size(), static_cast<unsigned long long>(seed));
    return ordered && permuted;
}

template <class T, class Less>
void check_both(const Keys& keys, Less less, const char* what, const char* gen, u64 seed) {
    check_sort<T, HeapSort>(keys, less, what, gen, seed);
    check_sort<T, NoHeapSort>(keys, less, what, gen, seed);
}

template <class F>
void for_each_generator(bool extras, F f) {
    for (const Generator& g : laminar_gen::spec_generators) f(g);
    if (extras)
        for (const Generator& g : laminar_gen::extra_generators) f(g);
}

// =================================================================================================
// 1. Kernels
// =================================================================================================

// S(n): comparisons of the kernel on n elements (spec §4.2, §4.3).
size_t kernel_comparisons(size_t n) {
    static constexpr size_t net[17] = {0, 0, 1, 3, 5, 9, 12, 16, 19, 25, 29, 35, 39, 45, 51, 56, 60};
    return n <= 16 ? net[n] : net[n / 2] + net[n - n / 2] + 2 * (n / 2);
}

void test_kernels() {
    // (a) 0-1 principle: every network on all 2^n binary inputs.
    for (unsigned n = 2; n <= 16; ++n) {
        for (u32 mask = 0; mask < (u32{1} << n); ++mask) {
            std::array<u8, 16> v{};
            for (unsigned i = 0; i < v.size(); ++i) v[i] = static_cast<u8>((mask >> i) & 1u);
            laminar::sort(v.begin(), v.begin() + n);
            const bool ok = std::is_sorted(v.begin(), v.begin() + n) &&
                            std::count(v.begin(), v.begin() + n, 1) == std::popcount(mask);
            if (!CHECK(ok, "network n=%u fails on 0-1 input %#x", n, mask)) break;
        }
    }

    // (b) all permutations, n <= 9, on both paths.
    for (size_t n = 0; n <= 9; ++n) {
        std::array<u32, 9> perm{};
        for (size_t i = 0; i < n; ++i) perm[i] = static_cast<u32>(i);
        bool ok = true;
        do {
            std::array<u32, 9> fast = perm;
            laminar::sort(fast.begin(), fast.begin() + n);
            std::array<Wide64, 9> wide{};
            for (size_t i = 0; i < n; ++i) wide[i].key = wide[i].id = perm[i];
            laminar::sort(wide.begin(), wide.begin() + n, KeyLess{});
            for (size_t i = 0; i < n; ++i) ok &= fast[i] == i && wide[i].key == i && wide[i].id == i;
        } while (ok && std::next_permutation(perm.begin(), perm.begin() + n));
        CHECK(ok, "a permutation of %zu elements is not sorted", n);
    }

    // (c) all inputs over {0, 1, 2}, n <= 12.
    for (size_t n = 0; n <= 12; ++n) {
        size_t total = 1;
        for (size_t i = 0; i < n; ++i) total *= 3;
        bool ok = true;
        for (size_t code = 0; code < total && ok; ++code) {
            std::array<u8, 12> v{};
            std::array<size_t, 3> want{};
            for (size_t i = 0, c = code; i < n; ++i, c /= 3) ++want[v[i] = static_cast<u8>(c % 3)];
            std::array<Wide64, 12> wide{};
            for (size_t i = 0; i < n; ++i) wide[i].key = v[i];
            laminar::sort(v.begin(), v.begin() + n);
            laminar::sort(wide.begin(), wide.begin() + n, KeyLess{});
            std::array<size_t, 3> got{}, got_wide{};
            for (size_t i = 0; i < n; ++i) {
                ++got[v[i]];
                ++got_wide[wide[i].key];
            }
            ok = std::is_sorted(v.begin(), v.begin() + n) && got == want && got_wide == want &&
                 sorted_by(std::span(wide.data(), n), KeyLess{});
        }
        CHECK(ok, "an input over {0,1,2} of %zu elements is not sorted", n);
    }

    // (d) random inputs, with and without duplicates, for every n <= 64; both leaf sizes.
    std::mt19937_64 rng(2024);
    for (size_t n = 0; n <= 64; ++n) {
        const size_t rounds = (n <= 32 ? 100000 : 20000) / (sanitized ? 20 : 1);
        bool ok = true;
        for (size_t round = 0; round < rounds && ok; ++round) {
            std::array<u32, 64> v{}, ref{};
            const u64 range = round % 2 == 0 ? u64{1} << 32 : 1 + n / 3;  // distinct keys, then many ties
            for (size_t i = 0; i < n; ++i) v[i] = ref[i] = static_cast<u32>(rng() % range);
            std::array<u32, 64> expensive = v;
            std::sort(ref.begin(), ref.begin() + n);
            laminar::sort(v.begin(), v.begin() + n);
            laminar::sort(expensive.begin(), expensive.begin() + n, &key_less_fn<u32>);
            ok = v == ref && expensive == ref;
        }
        CHECK(ok, "a random input of %zu elements is not sorted", n);
    }

    // (e) exact comparison counts for every n <= 32, whatever the input and the comparator kind.
    for (size_t n = 0; n <= 32; ++n) {
        const size_t want = kernel_comparisons(n);
        bool ok = true;
        for (size_t round = 0; round < 200 && ok; ++round) {
            std::array<u64, 32> v{};
            for (size_t i = 0; i < n; ++i)
                v[i] = round == 0 ? i : round == 1 ? n - i : round == 2 ? 7 : rng() % (2 * n);
            std::array<u64, 32> w = v;
            u64 count = 0;
            laminar::sort(v.begin(), v.begin() + n, [&count](u64 a, u64 b) { return ++count, a < b; });
            StaticCountLess::count = 0;
            laminar::sort(w.begin(), w.begin() + n, StaticCountLess{});
            ok = count == want && StaticCountLess::count == want && std::is_sorted(v.begin(), v.begin() + n) && v == w;
        }
        CHECK(ok, "the kernel for n=%zu does not use exactly %zu comparisons", n, want);
    }
}

// =================================================================================================
// Arithmetic helpers
// =================================================================================================

void test_arithmetic() {
    using namespace laminar::detail;
    std::mt19937_64 rng(7);

    bool roots = true;
    const auto check_root = [&](size_t n) {
        const size_t s = isqrt(n), c = icbrt(n);
        roots &= s * s <= n && (s + 1 > 0xFFFFFFFFu || (s + 1) * (s + 1) > n);
        roots &= c * c * c <= n && (c + 1 > 2642245 || (c + 1) * (c + 1) * (c + 1) > n);
    };
    for (size_t n = 0; n < 200000; ++n) check_root(n);
    for (int i = 0; i < 200000; ++i) {
        const size_t k = rng() >> (rng() % 64), s = k & 0xFFFFFFFFu, c = k % 2642246;
        for (const size_t n : {k, s * s, s * s - (s != 0), s * s + 1, c * c * c, c * c * c - (c != 0), c * c * c + 1})
            check_root(n);
    }
    check_root(~size_t{0});
    CHECK(roots, "isqrt or icbrt is not exact");

    CHECK(min_run(1000000, false) == 256 && min_run(1000000, true) == 62500 && min_run(100, false) == 32 &&
              min_run(u64{1} << 40, false) == (u64{1} << 18),
          "min_run does not follow spec 6.1");
    CHECK(max_stride(1000000) == 10000 && max_stride(100) == 32, "max_stride does not follow spec 6.1");

    static constexpr u64 table[] = {154, 850, 5178, 33294, 219786, 1468736, 9869574};
    bool heights = sample_height(2) == 1;
    for (unsigned h = 1; h <= 7; ++h)
        heights &= sample_height(table[h - 1]) == h && sample_height(table[h - 1] + 1) == h + 1;
    heights &= sample_height(9869574 / 4 * 27) == 8 && sample_height(9869574 / 4 * 27 + 1) == 9;
    heights &= sample_height(~u64{0}) < 64;
    CHECK(heights, "sample_height does not follow spec 5.2");

#if defined(__SIZEOF_INT128__)
    using wide = laminar::detail::u128;
    bool portable_ok = true, power_ok = true;
    for (int i = 0; i < 400000; ++i) {
        const u64 a = rng() >> (rng() % 64), b = rng() >> (rng() % 64), c = rng() >> (rng() % 64),
                  d = rng() >> (rng() % 64);
        portable_ok &= portable::mul_high(a, b) == static_cast<u64>((static_cast<wide>(a) * b) >> 64);
        portable_ok &= portable::product_less(a, b, c, d) == (static_cast<wide>(a) * b < static_cast<wide>(c) * d);
        portable_ok &= product_less(a, b, c, d) == portable::product_less(a, b, c, d);

        // Node powers: the 64-bit shortcut and the long division against the 128-bit definition.
        const u64 n = 1 + (rng() >> (2 + rng() % 62));  // n < 2^62
        u64 x = rng() % (2 * n), y = rng() % (2 * n);
        if (x == y) continue;
        if (x > y) std::swap(x, y);
        const u64 zx = static_cast<u64>((static_cast<wide>(x) << 62) / n),
                  zy = static_cast<u64>((static_cast<wide>(y) << 62) / n);
        portable_ok &= portable::scaled_midpoint(x, n) == zx;
        const unsigned power = merge_power(x, y, n);
        power_ok &= power == static_cast<unsigned>(std::countl_zero(zx ^ zy)) && power >= 1 && power <= 63;
    }
    CHECK(portable_ok, "the portable 128-bit helpers disagree with __int128");
    CHECK(power_ok, "merge_power disagrees with the exact 128-bit scaled midpoints");
#endif
}

// =================================================================================================
// 2, 3. Whole sort
// =================================================================================================

void test_whole_small() {
    for_each_generator(true, [](const Generator& g) {
        for (size_t n = 0; n <= 300; ++n) {
            for (u64 seed = 1; seed <= 3; ++seed) {
                const Keys keys = laminar_gen::make(g, n, 1000 * seed + n);
                check_both<u64>(keys, std::less<>{}, "u64 std::less", g.name, seed);
                check_both<u64>(keys, &key_less_fn<u64>, "u64 fn-pointer", g.name, seed);
                if (seed == 1) check_both<Wide64>(keys, KeyLess{}, "Wide64", g.name, seed);
            }
        }
    });
}

void test_whole_large() {
    std::vector<size_t> sizes = {1000, 65536, 200000};
    if (!sanitized) sizes.insert(sizes.end(), {1000000, (size_t{1} << 20) + 1});
    std::mt19937_64 rng(99);
    for (int i = 0; i < (sanitized ? 30 : 400); ++i) sizes.push_back(300 + rng() % 20000);

    for_each_generator(true, [&](const Generator& g) {
        for (const size_t n : sizes) {
            const Keys keys = laminar_gen::make(g, n, n);
            check_both<u64>(keys, std::less<>{}, "u64 std::less", g.name, n);
            if (n <= 200000) {
                check_both<u64>(keys, &key_less_fn<u64>, "u64 fn-pointer", g.name, n);
                check_both<Rec16>(keys, KeyLess{}, "Rec16", g.name, n);
            }
            if (n <= 65536) check_both<Wide64>(keys, KeyLess{}, "Wide64", g.name, n);
        }
    });
}

// =================================================================================================
// 4. Types and comparators
// =================================================================================================

template <class T>
void check_type(const char* name, std::span<const size_t> sizes) {
    for_each_generator(true, [&](const Generator& g) {
        for (const size_t n : sizes) {
            const Keys keys = laminar_gen::make(g, n, 31 * n + 5);
            check_both<T>(keys, KeyLess{}, name, g.name, n);
            check_both<T>(keys, &key_less_fn<T>, name, g.name, n);
            u64 calls = 0;  // a closure with state, descending
            check_both<T>(
                keys, [&calls](const T& a, const T& b) { return ++calls, order_key(b) < order_key(a); }, name, g.name,
                n);
        }
    });
}

// NaN payloads, signalling NaNs, both zeros, infinities and subnormals among ordinary values.
template <class F>
std::vector<F> float_soup(size_t n, u64 seed) {
    using Bits = std::conditional_t<sizeof(F) == 8, u64, u32>;
    constexpr int mantissa = sizeof(F) == 8 ? 52 : 23;
    const Bits exponent_all = static_cast<Bits>((Bits{1} << (8 * sizeof(F) - 1 - mantissa)) - 1) << mantissa;
    const Bits sign = Bits{1} << (8 * sizeof(F) - 1);
    std::mt19937_64 rng(seed);
    std::vector<F> v(n);
    for (size_t i = 0; i < n; ++i) {
        const u64 r = rng();
        Bits bits = 0;
        switch (r % 8) {
            case 0: {  // NaN with a unique payload, quiet or signalling, either sign
                const Bits payload = static_cast<Bits>(1 + i % ((Bits{1} << (mantissa - 1)) - 1));
                bits =
                    exponent_all | payload | ((r >> 8) % 2 ? Bits{1} << (mantissa - 1) : 0) | ((r >> 9) % 2 ? sign : 0);
                break;
            }
            case 1: bits = (r >> 8) % 2 ? sign : 0; break;                                          // -0.0 or +0.0
            case 2: bits = exponent_all | ((r >> 8) % 2 ? sign : 0); break;                         // infinities
            case 3: bits = static_cast<Bits>((r >> 8) % 1000) | ((r >> 40) % 2 ? sign : 0); break;  // subnormals
            default: v[i] = static_cast<F>(static_cast<i64>(r >> 40) - (i64{1} << 23)) / F{8}; continue;
        }
        std::memcpy(&v[i], &bits, sizeof bits);
    }
    return v;
}

template <class F>
void check_floats(const char* name) {
    const auto is_nan = [](F x) { return x != x; };
    for (const size_t n : {0, 1, 2, 5, 16, 17, 33, 64, 65, 100, 1000, 20000}) {
        for (u64 seed = 1; seed <= (n <= 100 ? 40u : 3u); ++seed) {
            const std::vector<F> input = float_soup<F>(n, seed * 977 + n);
            const std::vector<u64> before = identities(input);
            const size_t nans = static_cast<size_t>(std::count_if(input.begin(), input.end(), is_nan));

            // Ascending: NaNs first, then the numbers in order; every bit pattern survives.
            for (int variant = 0; variant < 5; ++variant) {
                std::vector<F> v = input;
                switch (variant) {
                    case 0: laminar::sort(v.begin(), v.end()); break;
                    case 1: laminar::sort(v.begin(), v.end(), std::less<F>{}); break;
                    case 2: laminar::sort(v.begin(), v.end(), std::ranges::less{}); break;
                    case 3: laminar::sort_no_heap(v.begin(), v.end()); break;
                    default: laminar::sort(v.begin(), v.end(), std::less<>{}, seed); break;
                }
                bool ok = identities(v) == before;
                for (size_t i = 0; i < n; ++i) ok &= is_nan(v[i]) == (i < nans);
                for (size_t i = nans + 1; i < n; ++i) ok &= !(v[i] < v[i - 1]);
                CHECK(ok, "%s ascending variant %d: n=%zu seed=%llu", name, variant, n,
                      static_cast<unsigned long long>(seed));
            }
            // Descending: the numbers in order, then the NaNs.
            for (int variant = 0; variant < 3; ++variant) {
                std::vector<F> v = input;
                switch (variant) {
                    case 0: laminar::sort(v.begin(), v.end(), std::greater<>{}); break;
                    case 1: laminar::sort(v.begin(), v.end(), std::greater<F>{}); break;
                    default: laminar::sort_no_heap(v.begin(), v.end(), std::ranges::greater{}); break;
                }
                bool ok = identities(v) == before;
                for (size_t i = 0; i < n; ++i) ok &= is_nan(v[i]) == (i >= n - nans);
                for (size_t i = 1; i + nans < n; ++i) ok &= !(v[i] > v[i - 1]);
                CHECK(ok, "%s descending variant %d: n=%zu seed=%llu", name, variant, n,
                      static_cast<unsigned long long>(seed));
            }
            // A custom comparator sees the NaNs: no order is promised, but nothing may be lost.
            std::vector<F> v = input;
            laminar::sort(v.begin(), v.end(), [](F a, F b) { return a < b; });
            std::vector<F> w = input;
            laminar::sort_no_heap(w.begin(), w.end(), &key_less_fn<F>);
            CHECK(identities(v) == before && identities(w) == before, "%s with NaNs under a custom comparator: n=%zu",
                  name, n);
        }
    }
    // Without NaNs the natural orders are plain sorts, zeros of both signs included.
    for (const size_t n : {10, 100, 3000}) {
        std::vector<F> v = float_soup<F>(n, n);
        std::erase_if(v, is_nan);
        const std::vector<u64> before = identities(v);
        std::vector<F> down = v;
        laminar::sort(v.begin(), v.end());
        laminar::sort(down.begin(), down.end(), std::greater<>{});
        CHECK(std::is_sorted(v.begin(), v.end()) && std::is_sorted(down.begin(), down.end(), std::greater<>{}) &&
                  identities(v) == before && identities(down) == before,
              "%s without NaNs: n=%zu", name, n);
    }
}

// Trivially copyable element whose templated operator=(U&) beats implicit operator=(const T&)
// when assigned from a mutable lvalue. Fast-path stores must bind to const T& or rvalues.
struct GreedyAssign {
    u64 key = 0;
    GreedyAssign() = default;
    explicit GreedyAssign(u64 k) : key(k) {}
    GreedyAssign(const GreedyAssign&) = default;
    GreedyAssign& operator=(const GreedyAssign&) = default;
    template <class U>
    GreedyAssign& operator=(U&) noexcept {
        key = ~u64{0};
        return *this;
    }
};
static_assert(laminar::detail::fast_path_eligible<GreedyAssign>);

void test_types() {
    static constexpr size_t sizes[] = {0, 1, 2, 3, 8, 16, 17, 20, 21, 32, 33, 64, 65, 100, 257, 1000, 5000, 40000};
    static constexpr size_t fewer[] = {0, 1, 2, 3, 8, 20, 21, 33, 65, 100, 257, 1000, 6000};
    check_type<i64>("i64", sizes);
    check_type<u32>("u32", sizes);
    check_type<std::uint16_t>("u16", sizes);
    check_type<double>("f64", sizes);
    check_type<float>("f32", sizes);
    check_type<Rec16>("Rec16", sizes);
    check_type<Wide64>("Wide64", fewer);
    check_type<std::string>("std::string", fewer);
    check_type<MoveOnly>("MoveOnly", fewer);
    check_type<TrivialMoveOnly>("TrivialMoveOnly", fewer);

    check_floats<double>("f64");
    check_floats<float>("f32");

    for_each_generator(true, [](const Generator& g) {
        for (const size_t n : {0, 1, 19, 64, 300, 5000}) {
            const Keys keys = laminar_gen::make(g, n, n + 17);
            Keys expected = keys;
            std::sort(expected.begin(), expected.end());

            // Random-access iterators that are not contiguous.
            std::deque<u64> dq(keys.begin(), keys.end());
            laminar::sort(dq.begin(), dq.end());
            std::deque<std::string> ds;
            for (const u64 k : keys) ds.push_back(laminar_gen::to_key<std::string>(k));
            laminar::sort_no_heap(ds.begin(), ds.end());
            Keys reversed = keys;
            laminar::sort(reversed.rbegin(), reversed.rend());
            bool ok = std::equal(dq.begin(), dq.end(), expected.begin()) && std::is_sorted(ds.begin(), ds.end()) &&
                      std::equal(reversed.rbegin(), reversed.rend(), expected.begin());

            // std::greater, and the seeded overloads with several seeds.
            Keys down = keys;
            laminar::sort(down.begin(), down.end(), std::greater<>{});
            ok &= std::equal(down.rbegin(), down.rend(), expected.begin());
            for (const u64 seed : {u64{0}, u64{1}, u64{0xDEADBEEF}, ~u64{0}}) {
                Keys a = keys, b = keys;
                std::vector<std::string> s = build<std::string>(keys);
                laminar::sort(a.begin(), a.end(), std::less<>{}, seed);
                laminar::sort_no_heap(b.begin(), b.end(), std::less<>{}, seed);
                laminar::sort(s.begin(), s.end(), std::less<>{}, seed);
                ok &= a == expected && b == expected && std::is_sorted(s.begin(), s.end());
            }
            CHECK(ok, "iterator / std::greater / seeded variants: %s n=%zu", g.name, n);
        }
    });

    // Views and pointers are small and trivially copyable, but a comparison follows a pointer:
    // they take the kernels for expensive comparators unless the comparator's author says otherwise.
    for_each_generator(false, [](const Generator& g) {
        for (const size_t n : {0, 2, 50, 64, 700, 20000}) {
            const Keys keys = laminar_gen::make(g, n, n + 5);
            const std::vector<std::string> strings = build<std::string>(keys);
            std::vector<std::string_view> views(strings.begin(), strings.end());
            std::vector<std::string_view> views_no_heap = views, views_expected = views;
            std::vector<const u64*> plain(n), cheap(n), expected(n);
            for (size_t i = 0; i < n; ++i) plain[i] = cheap[i] = expected[i] = &keys[i];
            const auto by_key = [](const u64* a, const u64* b) { return *a < *b; };
            std::stable_sort(views_expected.begin(), views_expected.end());
            std::stable_sort(expected.begin(), expected.end(), by_key);

            laminar::sort(views.begin(), views.end());
            laminar::sort_no_heap(views_no_heap.begin(), views_no_heap.end());
            laminar::sort(plain.begin(), plain.end(), DerefLess{});
            laminar::sort(cheap.begin(), cheap.end(), CheapDerefLess{});
            bool ok = views == views_expected && views_no_heap == views_expected;
            for (size_t i = 0; i < n; ++i) ok &= *plain[i] == *expected[i] && *cheap[i] == *expected[i];
            std::sort(plain.begin(), plain.end());
            std::sort(cheap.begin(), cheap.end());
            std::sort(expected.begin(), expected.end());
            CHECK(ok && plain == expected && cheap == expected, "string_view / pointer elements: %s n=%zu", g.name, n);
        }
    });
    {
        // The kernel choice shows in the comparisons of 50 sorted elements: the 64-element leaf of
        // the cheap kernels verifies them with n - 1, the run scanner of the others with n + 3.
        Keys keys(50);
        for (size_t i = 0; i < keys.size(); ++i) keys[i] = i;
        std::vector<const u64*> plain(keys.size()), cheap(keys.size());
        for (size_t i = 0; i < keys.size(); ++i) plain[i] = cheap[i] = &keys[i];
        DerefLess::calls = CheapDerefLess::calls = 0;
        laminar::sort(plain.begin(), plain.end(), DerefLess{});
        laminar::sort(cheap.begin(), cheap.end(), CheapDerefLess{});
        CHECK(DerefLess::calls == keys.size() + 3 && CheapDerefLess::calls == keys.size() - 1,
              "pointer comparators: %llu comparisons by default, %llu when declared cheap",
              static_cast<unsigned long long>(DerefLess::calls),
              static_cast<unsigned long long>(CheapDerefLess::calls));
    }

    // 16-byte records: every unique id is still attached to its key.
    for (const size_t n : {50, 1000, 100000}) {
        const Keys keys = laminar_gen::make(laminar_gen::spec_generators[16], n, n);  // few_16: many ties
        std::vector<Rec16> v = build<Rec16>(keys);
        laminar::sort(v.begin(), v.end(), KeyLess{});
        std::vector<bool> seen(n, false);
        bool ok = sorted_by(v, KeyLess{});
        for (const Rec16& r : v) {
            ok = ok && r.id < n && !seen[r.id] && keys[r.id] == r.key;
            if (ok) seen[r.id] = true;
        }
        CHECK(ok, "Rec16: ids are not a permutation attached to their keys (n=%zu)", n);
    }

    {
        const auto cmp = [](const GreedyAssign& a, const GreedyAssign& b) { return a.key < b.key; };
        const auto check_greedy = [&](const Keys& keys, const char* label) {
            Keys expected = keys;
            std::sort(expected.begin(), expected.end());
            std::vector<GreedyAssign> a(keys.size()), b(keys.size());
            for (size_t i = 0; i < keys.size(); ++i) {
                a[i] = GreedyAssign(keys[i]);
                b[i] = GreedyAssign(keys[i]);
            }
            laminar::sort(a.begin(), a.end(), cmp);
            laminar::sort_no_heap(b.begin(), b.end(), cmp);
            bool ok = true;
            for (size_t i = 0; i < keys.size(); ++i) ok &= a[i].key == expected[i] && b[i].key == expected[i];
            CHECK(ok, "GreedyAssign corrupted values (%s n=%zu)", label, keys.size());
        };
        for (const size_t n : {2, 3, 8, 16, 17, 32, 33, 64, 65, 200, 1000}) {
            for (const size_t gi : {0u, 8u, 15u, 16u})  // uniform, saw_short_16, outliers_5pct, few_16
                check_greedy(laminar_gen::make(laminar_gen::spec_generators[gi], n, n + gi),
                             laminar_gen::spec_generators[gi].name);
        }
        // Interleaved multi-chain and sparse merges (both directions, spanning the full range).
        for (const auto [nl, nr] : std::initializer_list<std::pair<size_t, size_t>>{
                 {300, 300}, {300, 500}, {500, 300}, {12, 400}, {400, 12}}) {
            Keys keys;
            keys.reserve(nl + nr);
            const size_t step_l = std::max<size_t>(1, nr / nl);
            const size_t step_r = std::max<size_t>(1, nl / nr);
            for (size_t i = 0; i < nl; ++i) keys.push_back(i * step_l * 2 + 1);
            for (size_t j = 0; j < nr; ++j) keys.push_back(j * step_r * 2 + 2);
            check_greedy(keys, "two_runs");
        }
    }
}

// =================================================================================================
// 5. Comparison counts of single runs; whole-sort entropy
// =================================================================================================

template <class T, class Sorter>
u64 count_comparisons(const Keys& keys, bool stateless) {
    std::vector<T> v = build<T>(keys);
    u64 count = 0;
    if (stateless) {
        StaticCountLess::count = 0;
        Sorter::run(v, StaticCountLess{});
        count = StaticCountLess::count;
    } else {
        Sorter::run(v, [&count](const T& a, const T& b) { return ++count, order_key(a) < order_key(b); });
    }
    CHECK(sorted_by(v, KeyLess{}), "counting run left the input unsorted (n=%zu)", keys.size());
    return count;
}

void test_run_counts() {
    const auto single = [](const char* gen_name) {
        for (const Generator& g : laminar_gen::spec_generators)
            if (std::string_view(g.name) == gen_name) return g;
        std::abort();
    };
    // Sorted, all-equal, strictly descending and weakly descending (rev_dups) runs cost exactly
    // n + 3 comparisons once n is above the leaf size of the path taken.
    for (const char* name : {"sorted", "all_equal", "reverse", "rev_dups"}) {
        for (const size_t n : {33, 64, 65, 100, 1000, 4097, 100000}) {
            const Keys keys = laminar_gen::make(single(name), n, 1);
            const u64 want = n + 3;
            const u64 expensive = count_comparisons<u64, HeapSort>(keys, false);
            const u64 no_heap = count_comparisons<u64, NoHeapSort>(keys, false);
            const u64 generic = count_comparisons<Wide64, HeapSort>(keys, false);
            CHECK(expensive == want && no_heap == want && generic == want,
                  "%s n=%zu: %llu / %llu / %llu comparisons, want n + 3", name, n,
                  static_cast<unsigned long long>(expensive), static_cast<unsigned long long>(no_heap),
                  static_cast<unsigned long long>(generic));
            // Cheap comparators: the 64-element leaf checks 33..64 in n - 1 comparisons.
            if (std::string_view(name) != "rev_dups" || n > 64) {
                const u64 cheap = count_comparisons<u64, HeapSort>(keys, true);
                const bool leaf_sorted = n <= 64 && std::string_view(name) != "reverse";
                if (n > 64 || leaf_sorted)
                    CHECK(cheap == (n > 64 ? want : n - 1), "%s n=%zu (stateless comparator): %llu comparisons", name,
                          n, static_cast<unsigned long long>(cheap));
            }
        }
    }
    // A plateau longer than the prefilter followed by a strict descent costs exactly one more, the
    // direction test, on every path: the block scan of the cheap comparators replays nothing.
    for (const size_t n : {40, 65, 100, 1000, 4097, 100000}) {
        for (const size_t plateau : {size_t{6}, size_t{7}, size_t{20}, size_t{37}, size_t{100}, n / 2, n - 3}) {
            if (plateau + 3 > n) continue;
            Keys keys(n);
            for (size_t i = 0; i < n; ++i) keys[i] = i < plateau ? n : n - i;
            const u64 want = n + 4;
            const u64 expensive = count_comparisons<u64, HeapSort>(keys, false);
            const u64 no_heap = count_comparisons<Rec16, NoHeapSort>(keys, false);
            const u64 generic = count_comparisons<Wide64, NoHeapSort>(keys, false);
            const u64 generic_stateless = count_comparisons<Wide64, HeapSort>(keys, true);
            CHECK(expensive == want && no_heap == want && generic == want && generic_stateless == want,
                  "plateau-descending n=%zu plateau=%zu: %llu / %llu / %llu / %llu comparisons, want n + 4", n, plateau,
                  static_cast<unsigned long long>(expensive), static_cast<unsigned long long>(no_heap),
                  static_cast<unsigned long long>(generic), static_cast<unsigned long long>(generic_stateless));
            if (n > 64) {  // below, the cheap kernels sort a leaf instead of scanning
                const u64 cheap = count_comparisons<u64, HeapSort>(keys, true);
                const u64 cheap_no_heap = count_comparisons<Rec16, NoHeapSort>(keys, true);
                CHECK(
                    cheap == want && cheap_no_heap == want,
                    "plateau-descending n=%zu plateau=%zu (stateless comparator): %llu / %llu comparisons, want n + 4",
                    n, plateau, static_cast<unsigned long long>(cheap), static_cast<unsigned long long>(cheap_no_heap));
            }
        }
    }
    // The same with ties in the descent: still n + 4 pair by pair. The block scan of the cheap
    // comparators has already compared the pairs of the block in which the plateau ends, and it
    // compares those after the first tie once more, in the other direction: 31 at most (spec §11).
    for (const size_t n : {65, 1000, 4097, 100000}) {
        for (const size_t plateau : {size_t{6}, size_t{33}, size_t{100}, n / 2}) {
            for (const size_t ties : {2, 3, 7}) {
                if (plateau + 3 > n) continue;
                Keys keys(n);
                for (size_t i = 0; i < n; ++i) keys[i] = i < plateau ? n : n - 1 - (i - plateau) / ties;
                const u64 expensive = count_comparisons<u64, HeapSort>(keys, false);
                const u64 generic = count_comparisons<Wide64, NoHeapSort>(keys, true);
                const u64 cheap = count_comparisons<u64, HeapSort>(keys, true);
                CHECK(expensive == n + 4 && generic == n + 4 && cheap >= n + 4 && cheap <= n + 4 + 31,
                      "plateau and weak descent n=%zu plateau=%zu ties=%zu: %llu / %llu / %llu comparisons", n, plateau,
                      ties, static_cast<unsigned long long>(expensive), static_cast<unsigned long long>(generic),
                      static_cast<unsigned long long>(cheap));
            }
        }
    }
    // A plateau that ends in an ascent is one ascending run: n + 3.
    for (const size_t n : {65, 1000, 100000}) {
        for (const size_t plateau : {size_t{6}, size_t{40}, n / 2}) {
            Keys keys(n);
            for (size_t i = 0; i < n; ++i) keys[i] = i < plateau ? 0 : i;
            const u64 expensive = count_comparisons<u64, HeapSort>(keys, false);
            const u64 cheap = count_comparisons<u64, HeapSort>(keys, true);
            const u64 generic = count_comparisons<Wide64, HeapSort>(keys, false);
            CHECK(expensive == n + 3 && cheap == n + 3 && generic == n + 3,
                  "plateau-ascending n=%zu plateau=%zu: %llu / %llu / %llu comparisons, want n + 3", n, plateau,
                  static_cast<unsigned long long>(expensive), static_cast<unsigned long long>(cheap),
                  static_cast<unsigned long long>(generic));
        }
    }
    // Random input stays below 1.05 n lg n (spec §10.1, test 5). A stateless comparator selects
    // the 64-element leaf, which trades about 3% more comparisons for fewer branches (spec §2).
    for (const size_t n : {100000, sanitized ? 200000 : 1000000}) {
        const Keys keys = laminar_gen::make(single("random"), n, 99);
        const double scale = static_cast<double>(n) * lg(n);
        const double expensive = static_cast<double>(count_comparisons<u64, HeapSort>(keys, false)) / scale;
        const double cheap = static_cast<double>(count_comparisons<u64, HeapSort>(keys, true)) / scale;
        const double generic = static_cast<double>(count_comparisons<Wide64, HeapSort>(keys, false)) / scale;
        CHECK(expensive < 1.05 && cheap < 1.08 && generic < 1.12, "random n=%zu: %.4f / %.4f / %.4f n lg n comparisons",
              n, expensive, cheap, generic);
    }
}

// ---- ablation switches --------------------------------------------------------------------------

struct NoGallop : laminar::Config {
    static constexpr bool gallop = false;
};
struct Chains1 : laminar::Config {
    static constexpr size_t merge_chains = 1;
};
struct Chains2 : laminar::Config {
    static constexpr size_t merge_chains = 2;
};
struct Chains3 : laminar::Config {
    static constexpr size_t merge_chains = 3;
};
struct Chains8 : laminar::Config {
    static constexpr size_t merge_chains = 8;
};
struct NoTolerant : laminar::Config {
    static constexpr bool tolerant = false;
};
struct NoRuns : laminar::Config {
    static constexpr bool runs = false;
};
struct Bare : laminar::NoHeapConfig {
    static constexpr bool gallop = false;
    static constexpr bool tolerant = false;
};
struct Bare1 : laminar::NoHeapConfig {
    static constexpr size_t merge_chains = 1;
};

// 16-byte elements halve the chain count, so two chains configured are one in effect: the default
// of x86-64.
static_assert(laminar::detail::fast_kernel<Chains2, Rec16, KeyLess>::chains == 1);
static_assert(laminar::detail::fast_kernel<Chains1, u64, KeyLess>::chains == 1);
static_assert(laminar::detail::fast_kernel<Chains2, u64, KeyLess>::chains == 2);

// Whole-sort entropy adaptivity (theory T4.5): with galloping on both sides the comparisons are
// O(n (1 + H)) however many runs there are, although Powersort still merges lg r levels.
void test_entropy() {
    // r runs of zeros-then-ones, n = r^3: one bit of key entropy.
    for (const size_t r : {16, 32, 64, sanitized ? 40 : 100}) {
        const size_t n = r * r * r;
        const Keys keys = laminar_gen::make(laminar_gen::extra_generators[2], n, 0);
        const double scale = static_cast<double>(n);
        const double expensive = static_cast<double>(count_comparisons<u64, HeapSort>(keys, false)) / scale;
        const double cheap = static_cast<double>(count_comparisons<u64, HeapSort>(keys, true)) / scale;
        const double generic = static_cast<double>(count_comparisons<Wide64, HeapSort>(keys, false)) / scale;
        CHECK(expensive < 2.5 && cheap < 2.5 && generic < 2.5,
              "binary runs r=%zu n=%zu: %.3f / %.3f / %.3f comparisons per element", r, n, expensive, cheap, generic);
    }
    // r runs over four values (H = 2 bits). The count per element must not grow with r; with
    // galloping switched off it does, by about half a comparison per Powersort level.
    double first = 0, last = 0, plain = 0;
    for (const size_t r : {64, 1024, sanitized ? 2048 : 4096}) {
        const size_t len = 256, n = r * len;
        Keys keys(n);
        for (size_t i = 0; i < n; ++i) keys[i] = (i % len) * 4 / len;
        last = static_cast<double>(count_comparisons<u64, HeapSort>(keys, false)) / static_cast<double>(n);
        plain = static_cast<double>(count_comparisons<u64, ConfigSort<NoGallop>>(keys, false)) / static_cast<double>(n);
        if (first == 0) first = last;
        const double generic =
            static_cast<double>(count_comparisons<Wide64, HeapSort>(keys, false)) / static_cast<double>(n);
        CHECK(last < 4.0 && generic < 4.5, "4-valued runs r=%zu: %.3f / %.3f comparisons per element", r, last,
              generic);
    }
    CHECK(last < first + 0.2 && plain > last + 2.0,
          "4-valued runs: %.3f -> %.3f comparisons per element as r grows, %.3f without galloping", first, last, plain);

    // The same on every dense merge path: 16-byte records with their halved chain count, one chain
    // in effect (the x86-64 default for them), and one chain configured.
    const auto flat = [](const char* what, auto per_element) {
        double first = 0, last = 0;
        for (const size_t r : {64, 1024, sanitized ? 2048 : 4096}) {
            const size_t len = 256, n = r * len;
            Keys keys(n);
            for (size_t i = 0; i < n; ++i) keys[i] = (i % len) * 4 / len;
            last = static_cast<double>(per_element(keys)) / static_cast<double>(n);
            if (first == 0) first = last;
        }
        CHECK(last < 4.0 && last < first + 0.2, "4-valued runs, %s: %.3f -> %.3f comparisons per element as r grows",
              what, first, last);
    };
    flat("Rec16", [](const Keys& k) { return count_comparisons<Rec16, HeapSort>(k, false); });
    flat("Rec16, stateless", [](const Keys& k) { return count_comparisons<Rec16, HeapSort>(k, true); });
    flat("Rec16, one chain", [](const Keys& k) { return count_comparisons<Rec16, ConfigSort<Chains2>>(k, false); });
    flat("Rec16, one chain, stateless",
         [](const Keys& k) { return count_comparisons<Rec16, ConfigSort<Chains2>>(k, true); });
    flat("u64, one chain", [](const Keys& k) { return count_comparisons<u64, ConfigSort<Chains1>>(k, false); });
    flat("u64, one chain, stateless",
         [](const Keys& k) { return count_comparisons<u64, ConfigSort<Chains1>>(k, true); });
    flat("u64, one chain, no heap", [](const Keys& k) { return count_comparisons<u64, ConfigSort<Bare1>>(k, false); });

    // Sparse merges: runs of one dominant value and small blocks of others. A block of the short
    // side that falls into one gap of the long side must be passed by a gallop, not one by one, or
    // every Powersort level adds a term linear in the short side.
    for (const bool mirrored : {false, true}) {
        double first[3] = {}, last[3] = {};
        for (const size_t r : {16, 128, sanitized ? 512 : 1024}) {
            const size_t len = 400, n = r * len;
            Keys keys(n);
            for (size_t i = 0; i < n; ++i) {
                const size_t at = i % len;
                keys[i] = mirrored ? (at < 4    ? 0
                                      : at < 22 ? 1
                                      : at < 40 ? 2
                                                : 3)
                                   : (at < 360   ? 0
                                      : at < 378 ? 1
                                      : at < 396 ? 2
                                                 : 3);
            }
            const double scale = static_cast<double>(n);
            last[0] = static_cast<double>(count_comparisons<Wide64, HeapSort>(keys, false)) / scale;
            last[1] = static_cast<double>(count_comparisons<std::string, HeapSort>(keys, false)) / scale;
            last[2] = static_cast<double>(count_comparisons<u64, HeapSort>(keys, false)) / scale;
            if (first[0] == 0) std::copy(last, last + 3, first);
        }
        for (const size_t t : {0, 1, 2})
            CHECK(last[t] < 2.5 && last[t] < first[t] + 0.1,
                  "skewed 4-valued runs (%s%s): %.3f -> %.3f comparisons per element as r grows",
                  t == 0   ? "Wide64"
                  : t == 1 ? "std::string"
                           : "u64",
                  mirrored ? ", mirrored" : "", first[t], last[t]);
    }
}

// =================================================================================================
// 6, 7, 8. Worst case, fallback path, stack bounds
// =================================================================================================

// Instrumented policy. `Tag` gives every use its own counters.
template <int Tag, bool Runs = true, bool PivotFirst = false>
struct Probe : laminar::Config {
    static constexpr bool runs = Runs;
    static constexpr bool pivot_first = PivotFirst;
    static inline size_t depth = 0, max_depth = 0, heapsorts = 0, max_stack = 0;
    struct quicksort_frame {
        quicksort_frame() noexcept { max_depth = std::max(max_depth, ++depth); }
        ~quicksort_frame() { --depth; }
    };
    static void on_heapsort(size_t) noexcept { ++heapsorts; }
    static void on_run_stack(size_t height) noexcept { max_stack = std::max(max_stack, height); }
    static void reset() noexcept { depth = max_depth = heapsorts = max_stack = 0; }
};

// McIlroy, "A Killer Adversary for Quicksort" (1999): decides the order of the keys as late as
// possible, pushing every pivot candidate towards the bottom.
struct Adversary {
    std::vector<u64> value;
    u64 gas, solid = 0, comparisons = 0;
    u32 candidate = 0;

    explicit Adversary(size_t n) : value(n, n), gas(n) {}

    bool less(u32 x, u32 y) {
        ++comparisons;
        if (value[x] == gas && value[y] == gas) value[x == candidate ? x : y] = solid++;
        if (value[x] == gas)
            candidate = x;
        else if (value[y] == gas)
            candidate = y;
        return value[x] < value[y];
    }
};

template <class Cfg>
void attack(const char* what, size_t n) {
    std::vector<u32> items(n);
    for (size_t i = 0; i < n; ++i) items[i] = static_cast<u32>(i);
    Adversary adversary(n);
    Cfg::reset();
    laminar::sort_with<Cfg>(items.begin(), items.end(), [&](u32 a, u32 b) { return adversary.less(a, b); });
    bool ordered = true;
    for (size_t i = 1; i < n; ++i) ordered &= adversary.value[items[i - 1]] <= adversary.value[items[i]];
    const double bound = 16.0 * static_cast<double>(n) * lg(n);
    CHECK(ordered, "%s adversary n=%zu: not sorted", what, n);
    CHECK(static_cast<double>(adversary.comparisons) <= bound, "%s adversary n=%zu: %.2f n lg n comparisons", what, n,
          static_cast<double>(adversary.comparisons) / (static_cast<double>(n) * lg(n)));
    CHECK(Cfg::max_depth <= laminar::detail::floor_lg(n) && Cfg::max_stack <= 65,
          "%s adversary n=%zu: depth %zu, stack %zu", what, n, Cfg::max_depth, Cfg::max_stack);

    // Replay the frozen killer input with a plain comparator.
    Keys killer = adversary.value;
    Keys expected = killer;
    std::sort(expected.begin(), expected.end());
    u64 count = 0;
    Cfg::reset();
    laminar::sort_with<Cfg>(killer.begin(), killer.end(), [&count](u64 a, u64 b) { return ++count, a < b; });
    CHECK(killer == expected && static_cast<double>(count) <= bound && Cfg::max_depth <= laminar::detail::floor_lg(n),
          "%s replay n=%zu: %.2f n lg n comparisons, depth %zu", what, n,
          static_cast<double>(count) / (static_cast<double>(n) * lg(n)), Cfg::max_depth);
}

void test_adversary() {
    using Whole = Probe<0>;
    using QuickOnly = Probe<1, false>;
    using FirstPivot = Probe<2, false, true>;

    for (size_t n = 100; n <= (sanitized ? 100000u : 1000000u); n *= 10) {
        attack<Whole>("sort", n);
        attack<QuickOnly>("quicksort", n);
    }

    // Musser's median-of-3 killer.
    for (size_t n = 1000; n <= (sanitized ? 100000u : 1000000u); n *= 10) {
        const Keys keys = laminar_gen::make(laminar_gen::spec_generators[21], n, 0);
        for (const bool quick_only : {false, true}) {
            Keys v = keys;
            u64 count = 0;
            const auto less = [&count](u64 a, u64 b) { return ++count, a < b; };
            if (quick_only)
                laminar::sort_with<QuickOnly>(v.begin(), v.end(), less);
            else
                laminar::sort(v.begin(), v.end(), less);
            CHECK(std::is_sorted(v.begin(), v.end()) &&
                      static_cast<double>(count) <= 16.0 * static_cast<double>(n) * lg(n),
                  "med3_killer n=%zu quick_only=%d: %.2f n lg n comparisons", n, quick_only,
                  static_cast<double>(count) / (static_cast<double>(n) * lg(n)));
        }
    }

    // Fallback: with the pivot forced to v[0], monotone input exhausts the budget and must be
    // finished by heapsort, on both paths, without exceeding the stack bound.
    for (const char* name : {"sorted", "reverse", "organ_pipe", "all_equal", "random"}) {
        for (const size_t n : {100, 1000, 30000}) {
            for (const Generator& g : laminar_gen::spec_generators) {
                if (std::string_view(g.name) != name) continue;
                const Keys keys = laminar_gen::make(g, n, 5);
                // Monotone input makes every first-element pivot an extreme one.
                const bool presorted = std::string_view(name) == "sorted" || std::string_view(name) == "reverse";
                FirstPivot::reset();
                const bool fast_ok =
                    check_sort<u64, ConfigSort<FirstPivot>>(keys, std::less<>{}, "pivot_first u64", name, n);
                const size_t fast_heapsorts = FirstPivot::heapsorts, fast_depth = FirstPivot::max_depth;
                FirstPivot::reset();
                const bool generic_ok =
                    check_sort<std::string, ConfigSort<FirstPivot>>(keys, std::less<>{}, "pivot_first string", name, n);
                CHECK(fast_ok && generic_ok && (!presorted || (fast_heapsorts > 0 && FirstPivot::heapsorts > 0)) &&
                          fast_depth <= laminar::detail::floor_lg(n) &&
                          FirstPivot::max_depth <= laminar::detail::floor_lg(n),
                      "pivot_first %s n=%zu: heapsorts %zu / %zu, depth %zu / %zu", name, n, fast_heapsorts,
                      FirstPivot::heapsorts, fast_depth, FirstPivot::max_depth);
            }
        }
    }

    // Stack bounds over the generator matrix.
    for_each_generator(true, [](const Generator& g) {
        for (const size_t n : {33, 100, 1000, 20000, 300000}) {
            const Keys keys = laminar_gen::make(g, n, 3 * n);
            Whole::reset();
            check_sort<u64, ConfigSort<Whole>>(keys, std::less<>{}, "probe u64", g.name, n);
            check_sort<u64, ConfigSort<Whole>>(keys, &key_less_fn<u64>, "probe u64 fn-pointer", g.name, n);
            if (n <= 20000) check_sort<std::string, ConfigSort<Whole>>(keys, std::less<>{}, "probe string", g.name, n);
            CHECK(Whole::max_depth <= laminar::detail::floor_lg(n) && Whole::max_stack <= 65,
                  "%s n=%zu: depth %zu, run stack %zu", g.name, n, Whole::max_depth, Whole::max_stack);
        }
    });
}

// =================================================================================================
// 9. Scratch: no-heap profile, allocation failure, peak
// =================================================================================================

// An element of 16 + Pad bytes.
template <size_t Pad>
struct Big {
    u64 key, id;
    u8 pad[Pad];
};

template <int Tag, size_t Div = 2>
struct Alloc : laminar::Config {
    static constexpr size_t scratch_div = Div;
    static inline long calls = 0, fail_at = 0;  // the fail_at-th request fails (0: none)
    static inline size_t peak_bytes = 0, live = 0;
    static void* allocate(size_t bytes, size_t align) noexcept {
        if (++calls == fail_at) return nullptr;
        peak_bytes = std::max(peak_bytes, bytes);
        ++live;
        return laminar::Config::allocate(bytes, align);
    }
    static void deallocate(void* p, size_t align) noexcept {
        --live;
        laminar::Config::deallocate(p, align);
    }
    static void reset(long fail = 0) noexcept {
        calls = 0;
        fail_at = fail;
        peak_bytes = 0;
    }
};

void test_scratch() {
    using Counting = Alloc<0>;
    using Small = Alloc<1, 64>;
    using Never = Alloc<2, 0>;

    for_each_generator(true, [](const Generator& g) {
        for (const size_t n : {70, 1000, 20000, sanitized ? 60000 : 200000}) {
            const Keys keys = laminar_gen::make(g, n, n + 1);

            // Peak scratch is at most floor(n/2) elements, on both paths.
            Counting::reset();
            check_sort<u64, ConfigSort<Counting>>(keys, std::less<>{}, "alloc u64", g.name, n);
            CHECK(Counting::peak_bytes <= n / 2 * sizeof(u64), "%s n=%zu: peak scratch %zu bytes", g.name, n,
                  Counting::peak_bytes);
            if (std::string_view(g.name) == "random")
                CHECK(Counting::calls == 0, "random input allocated scratch (n=%zu)", n);
            if (n <= 20000) {
                Counting::reset();
                check_sort<std::string, ConfigSort<Counting>>(keys, std::less<>{}, "alloc string", g.name, n);
                CHECK(Counting::peak_bytes <= n / 2 * sizeof(std::string), "%s n=%zu: peak string scratch %zu bytes",
                      g.name, n, Counting::peak_bytes);
            }

            // The k-th allocation fails: the sort still completes.
            for (long k = 1; k <= 3; ++k) {
                Counting::reset(k);
                check_sort<u64, ConfigSort<Counting>>(keys, std::less<>{}, "alloc failure u64", g.name, n);
                Counting::reset(k);
                check_sort<Rec16, ConfigSort<Counting>>(keys, &key_less_fn<Rec16>, "alloc failure Rec16", g.name, n);
                if (n <= 20000) {
                    Counting::reset(k);
                    check_sort<MoveOnly, ConfigSort<Counting>>(keys, KeyLess{}, "alloc failure MoveOnly", g.name, n);
                }
            }

            // A small scratch cap, and the no-heap profile, which must never ask.
            Small::reset();
            check_sort<u64, ConfigSort<Small>>(keys, std::less<>{}, "scratch n/64", g.name, n);
            CHECK(Small::peak_bytes <= n / 64 * sizeof(u64), "%s n=%zu: scratch_div 64 peak %zu bytes", g.name, n,
                  Small::peak_bytes);
            Never::reset();
            check_sort<u64, ConfigSort<Never>>(keys, std::less<>{}, "no-heap u64", g.name, n);
            check_sort<Rec16, ConfigSort<Never>>(keys, KeyLess{}, "no-heap Rec16", g.name, n);
            if (n <= 20000)
                check_sort<std::string, ConfigSort<Never>>(keys, std::less<>{}, "no-heap string", g.name, n);
            CHECK(Never::calls == 0, "%s n=%zu: the no-heap profile allocated", g.name, n);
        }
    });
    CHECK(Counting::live == 0 && Small::live == 0, "scratch was leaked");

    // A request whose size in bytes does not fit in size_t fails like any other, latches, and is
    // never passed on to the allocator.
    {
        using Overflow = Alloc<3>;
        Overflow::reset();
        constexpr size_t max = std::numeric_limits<size_t>::max();
        laminar::detail::Scratch<Overflow, Wide64> scratch(max / 2);
        const bool refused = scratch.get(max / 8) == nullptr && scratch.failed();
        CHECK(refused && scratch.get(1) == nullptr && Overflow::calls == 0,
              "a scratch request of SIZE_MAX / 8 elements of 64 bytes reached the allocator (%ld calls)",
              Overflow::calls);
    }

    // The stack buffer of the generic no-heap merges is bounded in bytes: 16 KiB, at least four
    // elements, and none at all for an element above 4 KiB, whose merges are then block exchanges.
    using Less5000 = bool (*)(const Big<5000>&, const Big<5000>&);
    static_assert(laminar::detail::generic_kernel<laminar::NoHeapConfig, Wide64*, KeyLess>::stack_buffer == 256);
    static_assert(laminar::detail::generic_kernel<laminar::NoHeapConfig, std::string*, std::less<>>::stack_buffer ==
                  std::min<size_t>(16384 / sizeof(std::string), 512));
    static_assert(laminar::detail::generic_kernel<laminar::NoHeapConfig, Big<4080>*, KeyLess>::stack_buffer == 4);
    static_assert(laminar::detail::generic_kernel<laminar::NoHeapConfig, Big<5000>*, Less5000>::stack_buffer == 0);
    static_assert(sizeof(Big<4080>) == 4096 && sizeof(Big<5000>) > 4096);
    for (const size_t gi : {0, 4, 5, 9, 16}) {
        for (const size_t n : {2, 30, 300, 1500}) {
            const Keys keys = laminar_gen::make(laminar_gen::spec_generators[gi], n, n + 3);
            const auto check = [&]<size_t Pad>(std::in_place_index_t<Pad>, bool no_heap) {
                std::vector<Big<Pad>> v(n);
                for (size_t i = 0; i < n; ++i) v[i].key = keys[i], v[i].id = i, v[i].pad[Pad - 1] = static_cast<u8>(i);
                const auto less = [](const Big<Pad>& a, const Big<Pad>& b) { return a.key < b.key; };
                no_heap ? laminar::sort_no_heap(v.begin(), v.end(), less) : laminar::sort(v.begin(), v.end(), less);
                u64 ids = 0, want = 0;
                bool ok = true;
                for (size_t i = 0; i < n; ++i) {
                    ids += mix(v[i].id), want += mix(i);
                    ok &= v[i].id < n && keys[v[i].id] == v[i].key && v[i].pad[Pad - 1] == static_cast<u8>(v[i].id);
                    ok &= i == 0 || v[i - 1].key <= v[i].key;
                }
                return ok && ids == want;
            };
            CHECK(check(std::in_place_index<5000>, true) && check(std::in_place_index<4080>, true) &&
                      check(std::in_place_index<5000>, false),
                  "elements of 4 KiB and more: %s n=%zu", laminar_gen::spec_generators[gi].name, n);
        }
    }
}

// =================================================================================================
// 10. Scanner structure
// =================================================================================================

struct PieceLog : laminar::Config {
    struct Entry {
        size_t start, len;
        bool sorted;
    };
    static inline std::vector<Entry> pieces;
    static inline const u64* data = nullptr;
    static inline bool sorted_pieces_ok = true;
    static void on_piece(size_t start, size_t len, bool sorted) noexcept {
        pieces.push_back({start, len, sorted});
        if (sorted && !std::is_sorted(data + start, data + start + len)) sorted_pieces_ok = false;
    }
};

void test_scanner() {
    const size_t n = sanitized ? 100000 : 1000000;
    for_each_generator(true, [&](const Generator& g) {
        Keys v = laminar_gen::make(g, n, 4242);
        const std::vector<u64> before = identities(v);
        PieceLog::pieces.clear();
        PieceLog::data = v.data();
        PieceLog::sorted_pieces_ok = true;
        laminar::sort_with<PieceLog>(v.begin(), v.end());

        // Pieces tile the array, S pieces are sorted when delivered, nothing is lost.
        size_t at = 0;
        bool tiles = true;
        for (const PieceLog::Entry& p : PieceLog::pieces) {
            tiles &= p.start == at && p.len > 0;
            at += p.len;
        }
        CHECK(tiles && at == n && PieceLog::sorted_pieces_ok && std::is_sorted(v.begin(), v.end()) &&
                  identities(v) == before,
              "scanner pieces of %s are inconsistent", g.name);

        const auto shape = [](std::initializer_list<PieceLog::Entry> want) {
            return std::equal(PieceLog::pieces.begin(), PieceLog::pieces.end(), want.begin(), want.end(),
                              [](const PieceLog::Entry& a, const PieceLog::Entry& b) {
                                  return a.len == b.len && a.sorted == b.sorted;
                              });
        };
        const std::string_view name = g.name;
        bool ok = true;
        if (name == "sorted" || name == "reverse" || name == "all_equal" || name == "rev_dups") {
            ok = shape({{0, n, true}});
        } else if (name == "organ_pipe") {
            ok = shape({{0, n / 2 + 1, true}, {0, 1, false}, {0, n - n / 2 - 2, true}});
        } else if (name == "push_middle") {
            ok = shape({{0, n - 1, true}, {0, 1, false}});
        } else if (name == "sawtooth_8" || name == "desc_saw_8") {
            ok = PieceLog::pieces.size() == 8;
            for (const PieceLog::Entry& p : PieceLog::pieces) ok &= p.sorted && p.len == n / 8;
        } else if (name == "rotated") {
            ok = shape({{0, n - n / 3, true}, {0, n / 3, true}});
        } else if (name == "random") {
            for (const PieceLog::Entry& p : PieceLog::pieces) ok &= !p.sorted;
            // One probe per stride once the stride has grown: O(n^(1/3)) probes in all.
            ok &= PieceLog::pieces.size() <= n / laminar::detail::max_stride(n) + 2;
        } else if (name == "runs_100") {
            ok = PieceLog::pieces.size() == 100;
            for (const PieceLog::Entry& p : PieceLog::pieces) ok &= p.sorted && p.len == n / 100;
        }
        CHECK(ok, "scanner structure of %s is not as specified (%zu pieces)", g.name, PieceLog::pieces.size());
    });
}

// =================================================================================================
// 11. Robustness: exceptions and inconsistent comparators
// =================================================================================================

struct Thrown {};

struct StaticThrowLess {  // stateless, so it reaches the cheap-comparator kernels
    static inline long countdown = 0;
    template <class T>
    bool operator()(const T& a, const T& b) const {
        if (--countdown == 0) throw Thrown{};
        return order_key(a) < order_key(b);
    }
};

// Throws from the k-th comparison for every k up to the number the sort needs, and checks that
// the array is a permutation of the input each time.
template <class T, class Sorter>
void exception_sweep(const Keys& keys, const char* what, const char* gen) {
    const std::vector<u64> before = identities(build<T>(keys));
    for (const bool stateless : {false, true}) {
        long countdown = 0;
        const auto arm = [&](long k) { (stateless ? StaticThrowLess::countdown : countdown) = k; };
        const auto remaining = [&] { return stateless ? StaticThrowLess::countdown : countdown; };
        const auto stateful_less = [&countdown](const T& a, const T& b) {
            if (--countdown == 0) throw Thrown{};
            return order_key(a) < order_key(b);
        };
        const auto run = [&](std::vector<T>& v) {
            if (stateless)
                Sorter::run(v, StaticThrowLess{});
            else
                Sorter::run(v, stateful_less);
        };

        std::vector<T> dry = build<T>(keys);
        arm(LONG_MAX);
        run(dry);
        const long total = LONG_MAX - remaining();
        CHECK(sorted_by(dry, KeyLess{}), "%s/%s %s n=%zu: dry run not sorted", what, Sorter::name, gen, keys.size());

        for (long k = 1; k <= total; ++k) {
            std::vector<T> v = build<T>(keys);
            arm(k);
            bool threw = false;
            try {
                run(v);
            } catch (const Thrown&) {
                threw = true;
            }
            const bool ok =
                CHECK(threw && identities(v) == before, "%s/%s %s n=%zu: throwing at comparison %ld of %ld %s", what,
                      Sorter::name, gen, keys.size(), k, total, threw ? "lost elements" : "did not propagate");
            if (!ok) return;
        }
    }
}

template <class T>
void exception_sweep_both(const Keys& keys, const char* what, const char* gen) {
    exception_sweep<T, HeapSort>(keys, what, gen);
    exception_sweep<T, NoHeapSort>(keys, what, gen);
}

// Inputs of at most 200 elements that reach every merge kernel: interleaved runs long enough for
// the multi-chain merge, short runs for the sparse merges, blocks that rotate, runs with outliers.
std::vector<Keys> merge_heavy_inputs() {
    std::mt19937_64 rng(11);
    std::vector<Keys> inputs;
    const auto runs = [&](std::initializer_list<size_t> lengths, u64 range) {
        Keys v;
        for (const size_t len : lengths) {
            Keys run(len);
            for (u64& x : run) x = rng() % range;
            std::sort(run.begin(), run.end());
            v.insert(v.end(), run.begin(), run.end());
        }
        inputs.push_back(std::move(v));
    };
    for (const u64 range : {u64{1000000}, u64{50}, u64{3}}) {
        runs({100, 100}, range);
        runs({72, 128}, range);
        runs({128, 72}, range);
        runs({66, 67, 67}, range);
        runs({50, 50, 50, 50}, range);
        runs({190, 10}, range);
        runs({8, 192}, range);
        runs({40, 160}, range);
        runs({160, 40}, range);
    }
    Keys rotate(200);  // right run entirely below the left one
    for (size_t i = 0; i < 200; ++i) rotate[i] = (i + 80) % 200;
    inputs.push_back(rotate);
    Keys noisy(200);  // one long chain with outliers, then a second run
    for (size_t i = 0; i < 200; ++i) noisy[i] = i % 17 == 9 ? rng() % 400 : (i < 120 ? 2 * i : 2 * (i - 120) + 1);
    inputs.push_back(noisy);
    Keys descending(200);  // two weakly descending runs
    for (size_t i = 0; i < 200; ++i) descending[i] = (i < 90 ? 400 - i : 500 - i) / 3;
    inputs.push_back(descending);
    return inputs;
}

void test_exceptions() {
    // Every length up to 70 on a few classes; then all classes at a handful of lengths up to 200.
    for (size_t n = 0; n <= 70; n += sanitized ? 3 : 1) {
        for (const size_t gi :
             {0, 4, 5, 10, 12, 16}) {  // random, organ_pipe, sawtooth_8, sorted_tail5, swaps_1pct, few_16
            const Generator& g = laminar_gen::spec_generators[gi];
            const Keys keys = laminar_gen::make(g, n, n + 3);
            exception_sweep_both<u64>(keys, "u64", g.name);
            if (n % 4 == 1) {
                exception_sweep_both<Rec16>(keys, "Rec16", g.name);
                exception_sweep_both<std::string>(keys, "std::string", g.name);
                exception_sweep_both<MoveOnly>(keys, "MoveOnly", g.name);
            }
        }
    }
    const auto lengths = sanitized ? std::vector<size_t>{100, 200} : std::vector<size_t>{80, 100, 128, 150, 200};
    for_each_generator(true, [&](const Generator& g) {
        for (const size_t n : lengths) {
            const Keys keys = laminar_gen::make(g, n, n + 7);
            exception_sweep_both<u64>(keys, "u64", g.name);
            exception_sweep_both<Rec16>(keys, "Rec16", g.name);
            if (n == 100 || n == 200) {
                exception_sweep_both<std::string>(keys, "std::string", g.name);
                exception_sweep_both<Wide64>(keys, "Wide64", g.name);
                exception_sweep_both<MoveOnly>(keys, "MoveOnly", g.name);
            }
        }
    });
    // The heapsort fallback, reached by forcing bad pivots on monotone input.
    using FirstPivot = Probe<3, false, true>;
    FirstPivot::reset();
    for (const size_t gi : {1, 2}) {  // sorted, reverse
        const Generator& g = laminar_gen::spec_generators[gi];
        for (const size_t n : {70, 200}) {
            const Keys keys = laminar_gen::make(g, n, n);
            exception_sweep<u64, ConfigSort<FirstPivot>>(keys, "u64 heapsort", g.name);
            exception_sweep<Rec16, ConfigSort<FirstPivot>>(keys, "Rec16 heapsort", g.name);
            exception_sweep<std::string, ConfigSort<FirstPivot>>(keys, "std::string heapsort", g.name);
            exception_sweep<MoveOnly, ConfigSort<FirstPivot>>(keys, "MoveOnly heapsort", g.name);
        }
    }
    CHECK(FirstPivot::heapsorts > 1000, "the exception sweep reached heapsort only %zu times", FirstPivot::heapsorts);

    for (const Keys& keys : merge_heavy_inputs()) {
        exception_sweep_both<u64>(keys, "u64", "merge-heavy");
        exception_sweep_both<Rec16>(keys, "Rec16", "merge-heavy");
        exception_sweep_both<std::string>(keys, "std::string", "merge-heavy");
        exception_sweep_both<MoveOnly>(keys, "MoveOnly", "merge-heavy");
    }
}

struct StaticRandomLess {  // stateless coin flips
    static inline u64 state = 0x2545F4914F6CDD1Du;
    template <class T>
    bool operator()(const T&, const T&) const {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        return (state >> 33) & 1;
    }
};

template <class T>
bool always_true_fn(const T&, const T&) {
    return true;
}

// The sort must terminate, stay in bounds (the sanitizer build checks that) and keep a permutation.
template <class T, class Sorter, class Less>
void check_permutation(const Keys& keys, Less less, const char* what, const char* comparator) {
    std::vector<T> v = build<T>(keys);
    const std::vector<u64> before = identities(v);
    Sorter::run(v, less);
    CHECK(identities(v) == before, "%s/%s under '%s': not a permutation (n=%zu)", what, Sorter::name, comparator,
          keys.size());
}

template <class T>
void inconsistent_comparators(const Keys& keys, const char* what) {
    std::mt19937_64 rng(keys.size() + 1);
    u64 calls = 0;
    const auto both = [&](auto less, const char* comparator) {
        check_permutation<T, HeapSort>(keys, less, what, comparator);
        check_permutation<T, NoHeapSort>(keys, less, what, comparator);
    };
    both([&rng](const T&, const T&) { return (rng() & 1) != 0; }, "random bits");
    both(StaticRandomLess{}, "random bits, stateless");
    both([](const T&, const T&) { return true; }, "always true");
    both(&always_true_fn<T>, "always true, fn-pointer");
    both([](const T&, const T&) { return false; }, "always false");
    both([](const T& a, const T& b) { return !(order_key(b) < order_key(a)); }, "less-or-equal");
    both([&calls](const T& a,
                  const T& b) { return (++calls & 1) ? order_key(a) < order_key(b) : order_key(b) < order_key(a); },
         "alternating direction");
    both([&calls](const T& a, const T& b) { return ++calls % 7 == 0 ? true : order_key(a) < order_key(b); },
         "mostly less");
    both([&rng](const T& a,
                const T& b) { return rng() % 16 == 0 ? !(order_key(a) < order_key(b)) : order_key(a) < order_key(b); },
         "less with 6% lies");
}

void test_inconsistent() {
    std::vector<size_t> sizes;
    for (size_t n = 0; n <= 300; n += n < 70 ? 1 : 23) sizes.push_back(n);
    sizes.insert(sizes.end(), {1000, 4096, 20000});
    if (!sanitized) sizes.push_back(200000);
    for (const size_t gi : {0, 1, 4, 5, 10, 12, 16, 17}) {  // unstructured and structured inputs alike
        const Generator& g = laminar_gen::spec_generators[gi];
        for (const size_t n : sizes) {
            const Keys keys = laminar_gen::make(g, n, n);
            inconsistent_comparators<u64>(keys, "u64");
            if (n <= 20000) {
                inconsistent_comparators<Rec16>(keys, "Rec16");
                inconsistent_comparators<std::string>(keys, "std::string");
                inconsistent_comparators<MoveOnly>(keys, "MoveOnly");
            }
        }
    }
}

// =================================================================================================
// 12. Differential fuzzing with structured inputs
// =================================================================================================

// A concatenation of runs, plateaus, noise and repeats.
Keys structured_input(std::mt19937_64& rng, size_t n) {
    Keys v;
    v.reserve(n);
    const u64 range = rng() % 3 == 0 ? 1 + rng() % 64 : u64{1} << (8 + rng() % 40);
    while (v.size() < n) {
        const size_t len = std::min<size_t>(n - v.size(), 1 + rng() % (size_t{1} << (rng() % 15)));
        u64 x = rng() % range;
        switch (rng() % 9) {
            case 0:  // weakly ascending run
                for (size_t i = 0; i < len; ++i) v.push_back(x += rng() % 4);
                break;
            case 1:  // weakly descending run
                x += 4 * len;
                for (size_t i = 0; i < len; ++i) v.push_back(x -= rng() % 4);
                break;
            case 2:  // plateau
                v.insert(v.end(), len, x);
                break;
            case 3:  // noise
                for (size_t i = 0; i < len; ++i) v.push_back(rng() % range);
                break;
            case 4:  // ascending run with scattered outliers
                for (size_t i = 0; i < len; ++i) v.push_back(rng() % 16 == 0 ? rng() % range : x += rng() % 3);
                break;
            case 5:  // descending run with clustered outliers
                x += 3 * len;
                for (size_t i = 0; i < len; ++i) v.push_back((i / 8) % 9 == 4 ? rng() % range : x -= rng() % 3);
                break;
            case 6:  // short sawtooth
                for (size_t i = 0; i < len; ++i) v.push_back(x + i % (2 + len % 29));
                break;
            case 7:  // few distinct values
                for (size_t i = 0; i < len; ++i) v.push_back(x + rng() % 3);
                break;
            default:  // repeat of an earlier stretch
                for (size_t i = 0, from = v.empty() ? 0 : rng() % v.size(); i < len; ++i)
                    v.push_back(v.empty() ? x : v[from + i % (v.size() - from)]);
                break;
        }
    }
    return v;
}

void test_fuzz() {
    size_t budget = sanitized ? 3000000 : 100000000;
    if (const char* env = std::getenv("LAMINAR_FUZZ_ELEMENTS")) budget = std::strtoull(env, nullptr, 10);
    std::mt19937_64 rng(0xF022);
    size_t done = 0, cases = 0;
    while (done < budget) {
        const size_t n = rng() % (size_t{1} << (1 + rng() % 19));
        const Keys keys = structured_input(rng, n);
        Keys expected = keys;
        std::sort(expected.begin(), expected.end());
        const u64 seed = rng();
        bool ok = true;
        switch (cases % 8) {
            case 0: {
                Keys v = keys;
                laminar::sort(v.begin(), v.end());
                ok = v == expected;
                break;
            }
            case 1: {
                Keys v = keys;
                laminar::sort_no_heap(v.begin(), v.end());
                ok = v == expected;
                break;
            }
            case 2: {
                Keys v = keys;
                laminar::sort(v.begin(), v.end(), &key_less_fn<u64>);
                ok = v == expected;
                break;
            }
            case 3: {
                Keys v = keys;
                laminar::sort(v.begin(), v.end(), std::less<>{}, seed);
                ok = v == expected;
                break;
            }
            case 4: {
                std::vector<i64> v = laminar_gen::convert<i64>(keys), want = v;
                std::sort(want.begin(), want.end(), std::greater<>{});
                laminar::sort(v.begin(), v.end(), std::greater<>{});
                ok = v == want;
                break;
            }
            case 5: {
                std::vector<double> v = laminar_gen::convert<double>(keys), want = v;
                std::sort(want.begin(), want.end());
                laminar::sort(v.begin(), v.end());
                ok = v == want;
                break;
            }
            case 6:
                ok = check_sort<Rec16, HeapSort>(keys, KeyLess{}, "fuzz Rec16", "structured", seed) &&
                     check_sort<Rec16, NoHeapSort>(keys, &key_less_fn<Rec16>, "fuzz Rec16", "structured", seed);
                break;
            default: {
                const Keys head(keys.begin(), keys.begin() + static_cast<std::ptrdiff_t>(std::min<size_t>(n, 20000)));
                ok = check_sort<std::string, HeapSort>(head, std::less<>{}, "fuzz string", "structured", seed) &&
                     check_sort<Wide64, NoHeapSort>(head, KeyLess{}, "fuzz Wide64", "structured", seed);
                break;
            }
        }
        if (!CHECK(ok, "fuzz case %zu (variant %zu, n=%zu) differs from std::sort", cases, cases % 8, n)) break;
        done += n;
        ++cases;
    }
    std::printf("    %zu cases, %zu elements\n", cases, done);
}

// =================================================================================================
// Ablation switches and the C ABI
// =================================================================================================

void test_ablations() {
    for_each_generator(true, [](const Generator& g) {
        for (const size_t n : {0, 40, 300, 5000, sanitized ? 30000 : 150000}) {
            const Keys keys = laminar_gen::make(g, n, n + 2);
            check_sort<u64, ConfigSort<Chains1>>(keys, std::less<>{}, "chains=1", g.name, n);
            check_sort<u64, ConfigSort<Chains2>>(keys, std::less<>{}, "chains=2", g.name, n);
            check_sort<u64, ConfigSort<Chains3>>(keys, std::less<>{}, "chains=3", g.name, n);
            check_sort<u64, ConfigSort<Chains8>>(keys, std::less<>{}, "chains=8", g.name, n);
            check_sort<Rec16, ConfigSort<Chains8>>(keys, KeyLess{}, "chains=8 Rec16", g.name, n);
            check_sort<u64, ConfigSort<NoGallop>>(keys, std::less<>{}, "gallop off", g.name, n);
            check_sort<Rec16, ConfigSort<NoGallop>>(keys, &key_less_fn<Rec16>, "gallop off Rec16", g.name, n);
            check_sort<u64, ConfigSort<NoTolerant>>(keys, std::less<>{}, "tolerant off", g.name, n);
            check_sort<u64, ConfigSort<NoRuns>>(keys, std::less<>{}, "runs off", g.name, n);
            check_sort<u64, ConfigSort<Bare>>(keys, std::less<>{}, "bare no-heap", g.name, n);
            if (n <= 5000) {
                check_sort<std::string, ConfigSort<NoGallop>>(keys, std::less<>{}, "gallop off string", g.name, n);
                check_sort<std::string, ConfigSort<Bare>>(keys, std::less<>{}, "bare no-heap string", g.name, n);
            }
        }
    });
}

struct FfiContext {
    long calls = 0, panic_at = 0;
};

template <class T>
laminar_cmp_result ffi_compare(const T* a, const T* b, std::uint8_t* raw) {
    auto* ctx = reinterpret_cast<FfiContext*>(raw);
    if (++ctx->calls == ctx->panic_at) return {0, true};
    return {static_cast<std::int8_t>(*a < *b ? -1 : (*b < *a ? 1 : 0)), false};
}

template <class T, class Plain, class By>
void check_ffi(const char* name, Plain plain, Plain plain_no_heap, By by, By by_no_heap) {
    for (const size_t gi : {0, 4, 5, 10, 16}) {
        for (const size_t n : {0, 1, 30, 300, 20000}) {
            const std::vector<T> input =
                laminar_gen::convert<T>(laminar_gen::make(laminar_gen::spec_generators[gi], n, n));
            std::vector<T> expected = input;
            std::sort(expected.begin(), expected.end());
            const std::vector<u64> before = identities(input);

            std::vector<T> a = input, b = input, c = input, d = input;
            plain(a.data(), n);
            plain_no_heap(b.data(), n);
            FfiContext ctx;
            auto* raw = reinterpret_cast<std::uint8_t*>(&ctx);
            const std::uint32_t rc = by(c.data(), n, &ffi_compare<T>, raw);
            const long total = ctx.calls;
            const std::uint32_t rd = by_no_heap(d.data(), n, &ffi_compare<T>, raw);
            CHECK(a == expected && b == expected && c == expected && d == expected && rc == 0 && rd == 0,
                  "ffi %s: wrong result (n=%zu)", name, n);

            // A callback that panics midway: status 1 and still a permutation, with and without heap.
            const long total_no_heap = ctx.calls - total;
            for (const bool no_heap : {false, true}) {
                const long calls = no_heap ? total_no_heap : total;
                for (const long at : {long{1}, long{2}, calls / 3, calls / 2, calls - 1, calls}) {
                    if (at < 1 || at > calls) continue;
                    std::vector<T> v = input;
                    FfiContext panicking{0, at};
                    const std::uint32_t status = (no_heap ? by_no_heap : by)(
                        v.data(), n, &ffi_compare<T>, reinterpret_cast<std::uint8_t*>(&panicking));
                    CHECK(status == 1 && panicking.calls == at && identities(v) == before,
                          "ffi %s%s: panic at call %ld of %ld (n=%zu)", name, no_heap ? " (no heap)" : "", at, calls,
                          n);
                }
            }
        }
    }
    plain(nullptr, 0);
    plain_no_heap(nullptr, 0);
    CHECK(by(nullptr, 0, &ffi_compare<T>, nullptr) == 0 && by_no_heap(nullptr, 0, &ffi_compare<T>, nullptr) == 0,
          "ffi %s: empty input", name);
}

void test_ffi() {
    check_ffi<std::int32_t>("i32", &laminar_sort_i32, &laminar_sort_i32_no_heap, &laminar_sort_i32_by,
                            &laminar_sort_i32_no_heap_by);
    check_ffi<u32>("u32", &laminar_sort_u32, &laminar_sort_u32_no_heap, &laminar_sort_u32_by,
                   &laminar_sort_u32_no_heap_by);
    check_ffi<i64>("i64", &laminar_sort_i64, &laminar_sort_i64_no_heap, &laminar_sort_i64_by,
                   &laminar_sort_i64_no_heap_by);
    check_ffi<u64>("u64", &laminar_sort_u64, &laminar_sort_u64_no_heap, &laminar_sort_u64_by,
                   &laminar_sort_u64_no_heap_by);
    check_ffi<float>("f32", &laminar_sort_f32, &laminar_sort_f32_no_heap, &laminar_sort_f32_by,
                     &laminar_sort_f32_no_heap_by);
    check_ffi<double>("f64", &laminar_sort_f64, &laminar_sort_f64_no_heap, &laminar_sort_f64_by,
                      &laminar_sort_f64_no_heap_by);

    // NaNs through the C ABI: first, with payloads and zero signs intact.
    std::vector<double> v = float_soup<double>(5000, 1);
    const std::vector<u64> before = identities(v);
    const auto nans = static_cast<size_t>(std::count_if(v.begin(), v.end(), [](double x) { return x != x; }));
    laminar_sort_f64(v.data(), v.size());
    bool ok = identities(v) == before;
    for (size_t i = 0; i < v.size(); ++i) ok &= (v[i] != v[i]) == (i < nans);
    for (size_t i = nans + 1; i < v.size(); ++i) ok &= !(v[i] < v[i - 1]);
    CHECK(ok, "ffi f64: NaN handling");
}

// =================================================================================================
// Iterators that are not pointers: strided storage, proxy references
// =================================================================================================

// A random-access iterator that reaches element i of `Policy::storage` through Policy::at.
template <class Policy>
class IndexIter {
public:
    using value_type = typename Policy::value_type;
    using difference_type = std::ptrdiff_t;
    using reference = typename Policy::reference;
    using iterator_concept = std::random_access_iterator_tag;
    using iterator_category =
        std::conditional_t<std::is_reference_v<reference>, std::random_access_iterator_tag, std::input_iterator_tag>;

    IndexIter() = default;
    IndexIter(typename Policy::storage* s, difference_type i) : s_(s), i_(i) {}

    reference operator*() const { return Policy::at(*s_, i_); }
    reference operator[](difference_type n) const { return Policy::at(*s_, i_ + n); }
    IndexIter& operator++() { return ++i_, *this; }
    IndexIter& operator--() { return --i_, *this; }
    IndexIter operator++(int) { return {s_, i_++}; }
    IndexIter operator--(int) { return {s_, i_--}; }
    IndexIter& operator+=(difference_type n) { return i_ += n, *this; }
    IndexIter& operator-=(difference_type n) { return i_ -= n, *this; }
    friend IndexIter operator+(IndexIter a, difference_type n) { return a += n; }
    friend IndexIter operator+(difference_type n, IndexIter a) { return a += n; }
    friend IndexIter operator-(IndexIter a, difference_type n) { return a -= n; }
    friend difference_type operator-(const IndexIter& a, const IndexIter& b) { return a.i_ - b.i_; }
    friend bool operator==(const IndexIter& a, const IndexIter& b) { return a.i_ == b.i_; }
    friend std::strong_ordering operator<=>(const IndexIter& a, const IndexIter& b) { return a.i_ <=> b.i_; }

private:
    typename Policy::storage* s_ = nullptr;
    difference_type i_ = 0;
};

// Every other element of a vector: real references, but neighbours are not adjacent in memory.
template <class T>
struct Strided {
    using value_type = T;
    using reference = T&;
    using storage = std::vector<T>;
    static T& at(storage& s, std::ptrdiff_t i) { return s[static_cast<size_t>(2 * i)]; }
};

// Values stored with all bits inverted: there is no T to refer to, so the reference is a proxy.
template <class T>
struct Inverted {
    using Bits = std::conditional_t<sizeof(T) == 8, u64, u32>;
    using value_type = T;
    using storage = std::vector<Bits>;
    class reference {
    public:
        explicit reference(Bits* slot) : slot_(slot) {}
        reference(const reference&) = default;
        operator T() const { return std::bit_cast<T>(static_cast<Bits>(~*slot_)); }
        const reference& operator=(T value) const {
            *slot_ = static_cast<Bits>(~std::bit_cast<Bits>(value));
            return *this;
        }
        const reference& operator=(const reference& other) const {
            *slot_ = *other.slot_;
            return *this;
        }

    private:
        Bits* slot_;
    };
    static reference at(storage& s, std::ptrdiff_t i) { return reference(&s[static_cast<size_t>(i)]); }
};

static_assert(std::random_access_iterator<IndexIter<Strided<u64>>> && std::permutable<IndexIter<Strided<u64>>>);
static_assert(!std::contiguous_iterator<IndexIter<Strided<u64>>>);
static_assert(std::random_access_iterator<IndexIter<Inverted<u64>>> && std::permutable<IndexIter<Inverted<u64>>>);
static_assert(!std::is_reference_v<std::iter_reference_t<IndexIter<Inverted<double>>>>);
static_assert(laminar_sortable<IndexIter<Strided<std::string>>> && laminar_sortable<IndexIter<Inverted<float>>>);

// =================================================================================================
// Argument-dependent lookup: the library's helpers cannot be replaced from a user's namespace
// =================================================================================================

void test_adl() {
    hostile::hijacked = false;
    std::mt19937_64 rng(5);
    const auto fn_less = +[](const hostile::V16& a, const hostile::V16& b) { return a.key < b.key; };

    // Interleaved runs: run r holds the keys congruent to r, so every merge alternates sides.
    for (const size_t run : {500, 700, 4000}) {
        for (const size_t runs : {2, 3, 8}) {
            const size_t n = run * runs;
            std::vector<hostile::V16> fast(n);
            std::vector<hostile::V64> wide(n);
            for (size_t r = 0; r < runs; ++r) {
                for (size_t i = 0; i < run; ++i) {
                    fast[r * run + i] = {i * runs + r, r * run + i};
                    wide[r * run + i] = {i * runs + r, r * run + i, {}};
                }
            }
            std::vector<hostile::V16> fast_no_heap = fast, fast_fn = fast;
            std::vector<hostile::V64> wide_no_heap = wide;
            std::deque<hostile::V64> deque(wide.begin(), wide.end());
            laminar::sort(fast.begin(), fast.end(), hostile::Less{});
            laminar::sort_no_heap(fast_no_heap.begin(), fast_no_heap.end(), hostile::Less{});
            laminar::sort(fast_fn.begin(), fast_fn.end(), fn_less, 11);
            laminar::sort(wide.begin(), wide.end(), hostile::Less{});
            laminar::sort_no_heap(wide_no_heap.begin(), wide_no_heap.end(), hostile::Less{});
            laminar::sort(deque.begin(), deque.end(), hostile::Less{});
            bool ok = true;
            for (size_t i = 0; i < n; ++i) {
                ok &= fast[i].key == i && fast_no_heap[i].key == i && fast_fn[i].key == i && wide[i].key == i &&
                      wide_no_heap[i].key == i && deque[i].key == i;
                ok &= fast[i].id == (i % runs) * run + i / runs && wide[i].id == fast[i].id;
            }
            CHECK(ok, "hostile namespace: %zu interleaved runs of %zu are not sorted", runs, run);
        }
    }

    // Unstructured input with many ties: quicksort, the leaf kernels, and the heapsort fallback.
    using FirstPivot = Probe<4, false, true>;
    for (const size_t n : {40, 64, 3000, 50000}) {
        std::vector<hostile::V16> fast(n);
        std::vector<hostile::V64> wide(n);
        for (size_t i = 0; i < n; ++i) {
            fast[i] = {rng() % (1 + n / 4), i};
            wide[i] = {fast[i].key, i, {}};
        }
        std::vector<hostile::V16> forced = fast;
        std::sort(forced.begin(), forced.end(), hostile::Less{});  // presorted: every first pivot is bad
        std::vector<hostile::V64> forced_wide(n);
        for (size_t i = 0; i < n; ++i) forced_wide[i] = {forced[i].key, forced[i].id, {}};
        u64 ids = 0, want = 0;
        laminar::sort(fast.begin(), fast.end(), hostile::Less{});
        laminar::sort(wide.begin(), wide.end(), hostile::Less{});
        laminar::sort_with<FirstPivot>(forced.begin(), forced.end(), hostile::Less{});
        laminar::sort_with<FirstPivot>(forced_wide.begin(), forced_wide.end(), hostile::Less{});
        bool ok = true;
        for (size_t i = 0; i < n; ++i) {
            ids += mix(fast[i].id) + mix(wide[i].id) + mix(forced[i].id) + mix(forced_wide[i].id);
            want += 4 * mix(i);
            if (i != 0)
                ok &= fast[i - 1].key <= fast[i].key && wide[i - 1].key <= wide[i].key &&
                      forced[i - 1].key <= forced[i].key && forced_wide[i - 1].key <= forced_wide[i].key;
        }
        CHECK(ok && ids == want, "hostile namespace: random input of %zu elements is not sorted", n);
    }

    // An iterator whose template argument lives in the hostile namespace, over doubles with NaNs.
    std::vector<double> store(2000);
    for (size_t i = 0; i < store.size(); ++i)
        store[i] = i % 7 == 3 ? std::numeric_limits<double>::quiet_NaN() : static_cast<double>(rng() % 500);
    const IndexIter<hostile::StridedDouble> first(&store, 0), last(&store, 1000);
    laminar::sort(first, last);
    bool ok = true;
    size_t numbers = 0;
    for (size_t i = 0; i < 1000; ++i) {
        const double x = store[2 * i];
        if (x == x) {
            ok &= numbers == 0 || store[2 * i - 2] <= x;
            ++numbers;
        } else {
            ok &= numbers == 0;
        }
    }
    CHECK(ok, "hostile namespace: strided doubles are not sorted");

    CHECK(!hostile::hijacked, "a function of the hostile namespace was called in place of a laminar::detail helper");
}

// ---- sorting through such iterators --------------------------------------------------------------

// NaNs, zeros of both signs and payloads behind iterators with exact and with proxy references.
template <class F>
void check_float_iterators(const char* name) {
    using Bits = typename Inverted<F>::Bits;
    const auto is_nan = [](F x) { return x != x; };
    for (const size_t n : {0, 1, 2, 17, 65, 1000, 20000}) {
        const std::vector<F> input = float_soup<F>(n, 31 * n + 1);
        const std::vector<u64> before = identities(input);
        const size_t nans = static_cast<size_t>(std::count_if(input.begin(), input.end(), is_nan));
        for (const bool descending : {false, true}) {
            std::vector<F> strided(2 * n, F{-7});
            std::vector<Bits> inverted(n);
            for (size_t i = 0; i < n; ++i) {
                strided[2 * i] = input[i];
                inverted[i] = static_cast<Bits>(~std::bit_cast<Bits>(input[i]));
            }
            const auto diff = static_cast<std::ptrdiff_t>(n);
            const IndexIter<Strided<F>> sf(&strided, 0);
            const IndexIter<Inverted<F>> pf(&inverted, 0);
            if (descending) {
                laminar::sort(sf, sf + diff, std::greater<>{});
                laminar::sort_no_heap(pf, pf + diff, std::greater<F>{});
            } else {
                laminar::sort_no_heap(sf, sf + diff);
                laminar::sort(pf, pf + diff);
            }
            std::vector<F> from_strided(n), from_proxy(n);
            bool ok = true;
            for (size_t i = 0; i < n; ++i) {
                from_strided[i] = strided[2 * i];
                from_proxy[i] = std::bit_cast<F>(static_cast<Bits>(~inverted[i]));
                ok &= strided[2 * i + 1] == F{-7};
            }
            for (const std::vector<F>* v : {&from_strided, &from_proxy}) {
                ok &= identities(*v) == before;
                const size_t lo = descending ? 0 : nans, hi = descending ? n - nans : n;
                for (size_t i = 0; i < n; ++i) ok &= is_nan((*v)[i]) == (i < lo || i >= hi);
                for (size_t i = lo + 1; i < hi; ++i)
                    ok &= descending ? !((*v)[i] > (*v)[i - 1]) : !((*v)[i] < (*v)[i - 1]);
            }
            CHECK(ok, "%s behind strided and proxy iterators: n=%zu descending=%d", name, n, descending);
        }
    }
}

void test_iterators() {
    constexpr u64 sentinel = 0x5E5E5E5E5E5E5E5Eu;
    for_each_generator(true, [&](const Generator& g) {
        for (const size_t n : {0, 1, 2, 19, 21, 64, 300, 5000}) {
            const Keys keys = laminar_gen::make(g, n, n + 23);
            const auto diff = static_cast<std::ptrdiff_t>(n);
            Keys expected = keys;
            std::sort(expected.begin(), expected.end());
            bool ok = true;

            // Real references to every other element: the elements in between must not move.
            const auto strided = [&](auto sorter) {
                Keys store(2 * n, sentinel);
                for (size_t i = 0; i < n; ++i) store[2 * i] = keys[i];
                const IndexIter<Strided<u64>> first(&store, 0);
                sorter(first, first + diff);
                bool good = true;
                for (size_t i = 0; i < n; ++i) good &= store[2 * i] == expected[i] && store[2 * i + 1] == sentinel;
                return good;
            };
            ok &= strided([](auto first, auto last) { laminar::sort(first, last); });
            ok &= strided([](auto first, auto last) { laminar::sort_no_heap(first, last, KeyLess{}); });
            ok &= strided([](auto first, auto last) { laminar::sort(first, last, &key_less_fn<u64>, 7); });

            std::vector<std::string> strings(2 * n, "sentinel");
            std::vector<std::string> expected_strings(n);
            for (size_t i = 0; i < n; ++i) {
                strings[2 * i] = laminar_gen::to_key<std::string>(keys[i]);
                expected_strings[i] = strings[2 * i];
            }
            std::sort(expected_strings.begin(), expected_strings.end());
            const IndexIter<Strided<std::string>> sf(&strings, 0);
            laminar::sort_no_heap(sf, sf + diff);
            for (size_t i = 0; i < n; ++i) {
                ok &= strings[2 * i + 1] == "sentinel" && strings[2 * i] == expected_strings[i];
            }

            // Proxy references: every read and write goes through the proxy.
            const auto inverted = [&](auto sorter, bool descending) {
                Keys store(n);
                for (size_t i = 0; i < n; ++i) store[i] = ~keys[i];
                const IndexIter<Inverted<u64>> first(&store, 0);
                sorter(first, first + diff);
                bool good = true;
                for (size_t i = 0; i < n; ++i) good &= store[i] == ~expected[descending ? n - 1 - i : i];
                return good;
            };
            ok &= inverted([](auto first, auto last) { laminar::sort(first, last); }, false);
            ok &= inverted([](auto first, auto last) { laminar::sort_no_heap(first, last); }, false);
            ok &= inverted([](auto first, auto last) { laminar::sort(first, last, std::less<u64>{}, 3); }, false);
            ok &= inverted(
                [](auto first, auto last) { laminar::sort(first, last, [](u64 a, u64 b) { return a < b; }); }, false);
            ok &= inverted([](auto first, auto last) { laminar::sort(first, last, std::greater<>{}); }, true);
            ok &= inverted([](auto first, auto last) { laminar::sort_with<NoGallop>(first, last); }, false);
            CHECK(ok, "strided / proxy iterators: %s n=%zu", g.name, n);
        }
    });

    check_float_iterators<double>("f64");
    check_float_iterators<float>("f32");

    // A comparator that throws or lies, through proxies: still a permutation.
    for (const size_t gi : {0, 4, 5, 16}) {
        for (const size_t n : {30, 100, 200}) {
            const Keys keys = laminar_gen::make(laminar_gen::spec_generators[gi], n, n + 9);
            std::mt19937_64 rng(n + gi);
            Keys want(n);
            for (size_t i = 0; i < n; ++i) want[i] = ~keys[i];
            std::sort(want.begin(), want.end());
            long countdown = LONG_MAX;
            const auto less = [&countdown](u64 a, u64 b) {
                if (--countdown == 0) throw Thrown{};
                return a < b;
            };
            const auto run = [&](long k, bool no_heap) {
                Keys store(n);
                for (size_t i = 0; i < n; ++i) store[i] = ~keys[i];
                const IndexIter<Inverted<u64>> first(&store, 0);
                countdown = k;
                bool threw = false;
                try {
                    if (no_heap)
                        laminar::sort_no_heap(first, first + static_cast<std::ptrdiff_t>(n), less);
                    else
                        laminar::sort(first, first + static_cast<std::ptrdiff_t>(n), less);
                } catch (const Thrown&) {
                    threw = true;
                }
                std::sort(store.begin(), store.end());
                return std::pair(threw, store == want);
            };
            for (const bool no_heap : {false, true}) {
                run(LONG_MAX, no_heap);
                const long total = LONG_MAX - countdown;
                bool ok = true;
                for (long k = 1; k <= total && ok; ++k) ok = run(k, no_heap) == std::pair(true, true);
                CHECK(ok, "proxy iterator: a throwing comparator lost elements (n=%zu, no_heap=%d)", n, no_heap);
            }
            Keys store(n);
            for (size_t i = 0; i < n; ++i) store[i] = ~keys[i];
            const IndexIter<Inverted<u64>> first(&store, 0);
            laminar::sort(first, first + static_cast<std::ptrdiff_t>(n), [&rng](u64, u64) { return (rng() & 1) != 0; });
            laminar::sort_no_heap(first, first + static_cast<std::ptrdiff_t>(n), [](u64, u64) { return true; });
            std::sort(store.begin(), store.end());
            CHECK(store == want, "proxy iterator: an inconsistent comparator lost elements (n=%zu)", n);
        }
    }

    // Lengths: a reversed range is empty, and a range that the index type cannot hold is refused
    // before any element is touched.
    Keys store = {~u64{3}, ~u64{1}, ~u64{2}};
    const IndexIter<Inverted<u64>> first(&store, 0);
    laminar::sort(first + 3, first);
    laminar::sort_no_heap(first + 2, first + 1);
    CHECK(store == Keys({~u64{3}, ~u64{1}, ~u64{2}}), "a reversed range was touched");
    if constexpr (std::numeric_limits<std::ptrdiff_t>::digits > laminar::detail::length_bits) {
        const auto too_long = static_cast<std::ptrdiff_t>(std::int64_t{1} << laminar::detail::length_bits);
        int thrown = 0;
        try {
            laminar::sort(first, first + too_long);
        } catch (const std::length_error&) {
            ++thrown;
        }
        try {
            laminar::sort_no_heap(first, first + too_long, std::greater<>{}, 5);
        } catch (const std::length_error&) {
            ++thrown;
        }
        CHECK(thrown == 2, "a range of 2^62 elements was not refused");
    }
}

// =================================================================================================
// Element moves that throw (spec §9.2: outside the guarantee, but never a leak or a terminate)
// =================================================================================================

// Counts its live objects. One chosen move (or every move from that point on when `persistent` is
// true), a construction or an assignment, throws.
struct Fragile {
    static inline long live = 0, countdown = 0;
    static inline bool on_construction = true, persistent = false;
    u64 key;

    explicit Fragile(u64 k) : key(k) { ++live; }
    Fragile(Fragile&& other) : key(other.key) {
        if (on_construction && (countdown <= 0 ? persistent : --countdown == 0)) throw Thrown{};
        ++live;
    }
    Fragile& operator=(Fragile&& other) {
        if (!on_construction && (countdown <= 0 ? persistent : --countdown == 0)) throw Thrown{};
        key = other.key;
        return *this;
    }
    ~Fragile() { --live; }
};

void test_moves() {
    const auto less = [](const Fragile& a, const Fragile& b) { return a.key < b.key; };
    std::vector<Keys> inputs = merge_heavy_inputs();
    inputs.push_back(laminar_gen::make(laminar_gen::spec_generators[0], 200, 1));   // random
    inputs.push_back(laminar_gen::make(laminar_gen::spec_generators[16], 300, 2));  // few_16
    const long step = sanitized ? 13 : 1;
    for (const Keys& keys : inputs) {
        const long n = static_cast<long>(keys.size());
        const auto build = [&] {
            std::vector<Fragile> v;
            v.reserve(keys.size());
            for (const u64 k : keys) v.emplace_back(k);
            return v;
        };
        for (const bool no_heap : {false, true}) {
            for (const bool on_construction : {true, false}) {
                for (const bool persistent : {false, true}) {
                    Fragile::on_construction = on_construction;
                    Fragile::persistent = persistent;
                    const auto run = [&](std::vector<Fragile>& v, long k) {
                        Fragile::countdown = k;
                        bool threw = false;
                        try {
                            if (no_heap)
                                laminar::sort_no_heap(v.begin(), v.end(), less);
                            else
                                laminar::sort(v.begin(), v.end(), less);
                        } catch (const Thrown&) {
                            threw = true;
                        }
                        const long left = Fragile::countdown;
                        Fragile::countdown = LONG_MAX;
                        return std::pair(threw, left);
                    };
                    long total = 0;
                    {
                        std::vector<Fragile> v = build();
                        const auto [threw, left] = run(v, LONG_MAX);
                        total = LONG_MAX - left;
                        CHECK(!threw && sorted_by(v, less) && Fragile::live == n, "Fragile: dry run (n=%ld)", n);
                    }
                    bool ok = Fragile::live == 0;
                    const long stride = persistent ? std::max<long>(step, 7) : step;
                    for (long k = 1; k <= total && ok; k += stride) {
                        std::vector<Fragile> v = build();
                        const bool threw = run(v, k).first;
                        // Reaching this line at all means the exception did not escape from a destructor.
                        ok = threw && Fragile::live == n;
                    }
                    CHECK(ok && Fragile::live == 0,
                          "Fragile: a %sthrowing move %s leaked or lost objects (n=%ld, no_heap=%d, %ld moves)",
                          persistent ? "persistently " : "", on_construction ? "constructor" : "assignment", n, no_heap,
                          total);
                }
            }
        }
    }
    Fragile::persistent = false;
}

// =================================================================================================
// The merge kernels, called directly
// =================================================================================================

// A multiset fingerprint that does not need a sort.
struct Fingerprint {
    u64 sum = 0, mixed = 0;
    size_t count = 0;
    bool operator==(const Fingerprint&) const = default;
};

template <class Range>
Fingerprint fingerprint(const Range& v) {
    Fingerprint f;
    for (const auto& x : v) {
        const u64 h = mix(identity(x));
        f.sum += h;
        f.mixed ^= mix(h);
        ++f.count;
    }
    return f;
}

struct TwoRuns {
    Keys keys;
    size_t nl;
};

// Raw, uninitialised storage for the generic kernels.
template <class T>
struct RawBuffer {
    explicit RawBuffer(size_t n)
        : data(static_cast<T*>(::operator new(std::max<size_t>(n, 1) * sizeof(T), std::align_val_t(alignof(T))))) {}
    RawBuffer(const RawBuffer&) = delete;
    RawBuffer& operator=(const RawBuffer&) = delete;
    ~RawBuffer() { ::operator delete(data, std::align_val_t(alignof(T))); }
    T* data;
};

template <class T, bool Gallop, size_t Chains, size_t Ratio = 8>
struct FastMerge {
    template <class Less>
    void operator()(T* a, size_t nl, size_t nr, Less& less) const {
        std::vector<T> buf(std::min(nl, nr));
        laminar::detail::fast_merges<T, Less, Gallop, Chains, Ratio>::merge(a, nl, nr, buf.data(), less);
    }
};

template <class T, class Cfg>
struct GenericMerge {
    template <class Less>
    void operator()(T* a, size_t nl, size_t nr, Less& less) const {
        const RawBuffer<T> buf(std::min(nl, nr));
        laminar::detail::generic_kernel<Cfg, T*, Less>::merge(a, nl, nr, buf.data, less);
    }
};

// The no-heap recursion with a buffer of Cap elements, on either kernel.
template <class T, size_t Cap, bool Fast>
struct InPlaceMerge {
    template <class Less>
    void operator()(T* a, size_t nl, size_t nr, Less& less) const {
        const RawBuffer<T> buf(Cap);
        if constexpr (Fast) {
            using K = laminar::detail::fast_kernel<laminar::NoHeapConfig, T, Less>;
            laminar::detail::merge_in_place<K>(a, nl, nr, buf.data, Cap, less);
        } else {
            using K = laminar::detail::generic_kernel<laminar::NoHeapConfig, T*, Less>;
            laminar::detail::merge_in_place<K>(a, nl, nr, Cap == 0 ? nullptr : buf.data, Cap, less);
        }
    }
};

// Pairs of runs that reach every branch of the merges: stretches of 128 and more outputs from
// one side (the galloping escapes of the dense merges), ties, sparse shapes, blocks of a short
// run that fall into one gap of the long one, and runs that do not overlap at all.
std::vector<TwoRuns> kernel_inputs() {
    std::mt19937_64 rng(77);
    std::vector<TwoRuns> inputs;
    const auto block = [&](Keys& v, size_t count, u64 lo, u64 width) {
        for (size_t i = 0; i < count; ++i) v.push_back(lo + rng() % width);
    };
    const auto add = [&](Keys left, Keys right) {
        std::sort(left.begin(), left.end());
        std::sort(right.begin(), right.end());
        const size_t nl = left.size();
        left.insert(left.end(), right.begin(), right.end());
        inputs.push_back({std::move(left), nl});
    };
    for (const auto& [nl, nr] : {std::pair<size_t, size_t>{300, 300}, {300, 420}, {420, 300}, {150, 800}, {800, 150}}) {
        Keys l, r;
        block(l, nl / 2, 0, 100), block(l, nl - nl / 2, 2000, 100);
        block(r, nr / 2, 1000, 100), block(r, nr - nr / 2, 3000, 100);
        add(l, r);  // four long stretches, alternating sides
        l.clear(), r.clear();
        block(l, nl, 0, 100000), block(r, nr, 0, 100000);
        add(l, r);  // interleaved at random
        l.clear(), r.clear();
        block(l, nl, 0, 3), block(r, nr, 0, 3);
        add(l, r);  // three keys: long stretches of ties
        l.clear(), r.clear();
        block(l, nl, 5000, 100), block(r, nr, 0, 100);
        add(l, r);  // the right run lies entirely below the left one
        l.clear(), r.clear();
        block(l, nl - 1, 0, 100), l.push_back(9000), block(r, nr, 200, 100);
        add(l, r);  // one element of the left run above everything
    }
    for (const auto& [ns, nlong] :
         {std::pair<size_t, size_t>{8, 600}, {40, 700}, {3, 500}, {1, 300}, {70, 900}, {2, 64}}) {
        for (const bool short_first : {true, false}) {
            const auto add_shape = [&](Keys shorter, Keys longer) {
                short_first ? add(shorter, longer) : add(longer, shorter);
            };
            Keys s, l;
            block(s, ns, 0, 1000), block(l, nlong, 0, 1000);
            add_shape(s, l);  // spread out
            s.assign(ns, 500), l.clear();
            block(l, nlong / 2, 0, 500), block(l, nlong - nlong / 2, 501, 500);
            add_shape(s, l);  // the whole short run in one gap
            s.assign(ns, 0), l.clear();
            block(l, nlong, 0, 4);
            add_shape(s, l);  // ties with the head of the long run
            s.assign(ns, 2000);
            add_shape(s, l);  // the short run above everything
        }
    }
    return inputs;
}

// One kernel on one input: an honest comparator, one that throws at every comparison in turn, and
// comparators that are not strict weak orders. The array must stay a permutation every time.
template <class T, class Merge>
void kernel_sweep(const char* what, const TwoRuns& in, Merge merge, long step) {
    const size_t n = in.keys.size(), nl = in.nl, nr = n - nl;
    long countdown = LONG_MAX;
    const auto less = [&countdown](const T& a, const T& b) {
        if (--countdown == 0) throw Thrown{};
        return order_key(a) < order_key(b);
    };
    std::vector<T> v = build<T>(in.keys);
    const Fingerprint before = fingerprint(v);
    merge(v.data(), nl, nr, less);
    const long total = LONG_MAX - countdown;
    if (!CHECK(sorted_by(v, KeyLess{}) && fingerprint(v) == before, "%s: merge of %zu + %zu is wrong", what, nl, nr))
        return;

    for (long k = 1; k <= total; k += step) {
        v = build<T>(in.keys);
        countdown = k;
        bool threw = false;
        try {
            merge(v.data(), nl, nr, less);
        } catch (const Thrown&) {
            threw = true;
        }
        if (!CHECK(threw && fingerprint(v) == before, "%s: %zu + %zu, throwing at comparison %ld of %ld %s", what, nl,
                   nr, k, total, threw ? "lost elements" : "did not propagate"))
            return;
    }

    std::mt19937_64 rng(n + nl);
    u64 calls = 0;
    const auto lie = [&](auto liar, const char* name) {
        v = build<T>(in.keys);
        merge(v.data(), nl, nr, liar);
        CHECK(fingerprint(v) == before, "%s: %zu + %zu under '%s' is not a permutation", what, nl, nr, name);
    };
    lie([&rng](const T&, const T&) { return (rng() & 1) != 0; }, "random bits");
    lie([](const T&, const T&) { return true; }, "always true");
    lie([](const T&, const T&) { return false; }, "always false");
    lie([](const T& a, const T& b) { return !(order_key(b) < order_key(a)); }, "less-or-equal");
    lie([](const T& a, const T& b) { return order_key(b) < order_key(a); }, "greater");
    lie([&calls](const T& a, const T& b) { return (++calls & 1) ? order_key(a) < order_key(b) : true; },
        "every other answer true");
    lie([&rng](const T& a,
               const T& b) { return rng() % 16 == 0 ? !(order_key(a) < order_key(b)) : order_key(a) < order_key(b); },
        "less with 6% lies");
    lie([&rng](const T&, const T&) { return rng() % 200 != 0; }, "true with rare lies");
    lie([&rng](const T&, const T&) { return rng() % 200 == 0; }, "false with rare lies");
}

// Comparisons of one merge of `left` then `right`, which must both be sorted.
template <class T, class Merge>
u64 merge_comparisons(Merge merge, const Keys& left, const Keys& right) {
    Keys keys = left;
    keys.insert(keys.end(), right.begin(), right.end());
    std::vector<T> v = build<T>(keys);
    u64 count = 0;
    const auto less = [&count](const T& a, const T& b) { return ++count, order_key(a) < order_key(b); };
    merge(v.data(), left.size(), right.size(), less);
    CHECK(sorted_by(v, KeyLess{}), "a counted merge of %zu + %zu is not sorted", left.size(), right.size());
    return count;
}

struct GenericNoGallop : laminar::Config {
    static constexpr bool gallop = false;
};

void test_merge_kernels() {
    const std::vector<TwoRuns> inputs = kernel_inputs();
    const long step = sanitized ? 5 : 1;
    for (const TwoRuns& in : inputs) {
        // Dense and sparse merges of the fast path: one, two and four chains, with and without
        // galloping, and both sparse ratios.
        kernel_sweep<u64>("fast u64, 1 chain", in, FastMerge<u64, true, 1>{}, step);
        kernel_sweep<u64>("fast u64, 2 chains", in, FastMerge<u64, true, 2>{}, step);
        kernel_sweep<u64>("fast u64, 4 chains", in, FastMerge<u64, true, 4, 24>{}, step);
        kernel_sweep<u64>("fast u64, 3 chains, no gallop", in, FastMerge<u64, false, 3>{}, step);
        kernel_sweep<u64>("fast u64, 1 chain, no gallop", in, FastMerge<u64, false, 1, 24>{}, step);
        kernel_sweep<Rec16>("fast Rec16, 1 chain", in, FastMerge<Rec16, true, 1>{}, step);
        kernel_sweep<Rec16>("fast Rec16, 2 chains", in, FastMerge<Rec16, true, 2>{}, step);
        // The merges of the generic path.
        kernel_sweep<Wide64>("generic Wide64", in, GenericMerge<Wide64, laminar::Config>{}, step);
        kernel_sweep<Wide64>("generic Wide64, no gallop", in, GenericMerge<Wide64, GenericNoGallop>{}, step);
        kernel_sweep<std::string>("generic string", in, GenericMerge<std::string, laminar::Config>{}, 3 * step);
        kernel_sweep<MoveOnly>("generic MoveOnly", in, GenericMerge<MoveOnly, laminar::Config>{}, 3 * step);
        // The no-heap recursion: buffers that force several levels of co-rank splits, and none.
        kernel_sweep<u64>("in place u64, 8", in, InPlaceMerge<u64, 8, true>{}, step);
        kernel_sweep<u64>("in place u64, 100", in, InPlaceMerge<u64, 100, true>{}, step);
        kernel_sweep<Rec16>("in place Rec16, 20", in, InPlaceMerge<Rec16, 20, true>{}, step);
        kernel_sweep<Wide64>("in place Wide64, 16", in, InPlaceMerge<Wide64, 16, false>{}, step);
        kernel_sweep<std::string>("in place string, 4", in, InPlaceMerge<std::string, 4, false>{}, 3 * step);
        kernel_sweep<MoveOnly>("in place MoveOnly, 0", in, InPlaceMerge<MoveOnly, 0, false>{}, 3 * step);
    }

    // A single chain gallops through a dense merge (the default for 9..16-byte elements on x86).
    static_assert(laminar::detail::fast_kernel<laminar::Config, u64, KeyLess>::chains == LAMINAR_MERGE_CHAINS);
    static_assert(laminar::detail::fast_kernel<laminar::Config, Rec16, KeyLess>::chains ==
                  (LAMINAR_MERGE_CHAINS >= 2 ? LAMINAR_MERGE_CHAINS / 2 : 1));
    {
        Keys left(1000), right(1000);
        for (size_t i = 0; i < 1000; ++i) left[i] = i < 500 ? 0 : 2, right[i] = i < 500 ? 1 : 3;
        const u64 one = merge_comparisons<Rec16>(FastMerge<Rec16, true, 1>{}, left, right);
        const u64 two = merge_comparisons<Rec16>(FastMerge<Rec16, true, 2>{}, left, right);
        const u64 plain = merge_comparisons<Rec16>(FastMerge<Rec16, false, 1>{}, left, right);
        const u64 generic = merge_comparisons<Wide64>(GenericMerge<Wide64, laminar::Config>{}, left, right);
        CHECK(one < 700 && two < 900 && generic < 700 && plain >= 1500,
              "dense merge of blocks: %llu / %llu / %llu comparisons with galloping, %llu without",
              static_cast<unsigned long long>(one), static_cast<unsigned long long>(two),
              static_cast<unsigned long long>(generic), static_cast<unsigned long long>(plain));
    }

    // LAMINAR_GALLOP = 0 takes every search out of the sparse merges as well: the long side is
    // then passed block by block or element by element, and the short side one by one.
    const auto ull = [](u64 x) { return static_cast<unsigned long long>(x); };
    Keys ramp(4000);
    for (size_t i = 0; i < ramp.size(); ++i) ramp[i] = 10 + i;
    for (const bool short_first : {true, false}) {
        const auto counts = [&](const Keys& shorter, const Keys& longer, auto merge) {
            return short_first ? merge_comparisons<u64>(merge, shorter, longer)
                               : merge_comparisons<u64>(merge, longer, shorter);
        };
        const auto wide_counts = [&](const Keys& shorter, const Keys& longer, auto merge) {
            return short_first ? merge_comparisons<Wide64>(merge, shorter, longer)
                               : merge_comparisons<Wide64>(merge, longer, shorter);
        };
        // (a) eight short elements beyond the far end of the long run: a gallop over the long side.
        const Keys beyond(8, short_first ? 1000000 : 0);
        const u64 a_on = counts(beyond, ramp, FastMerge<u64, true, 4>{});
        const u64 a_off = counts(beyond, ramp, FastMerge<u64, false, 4>{});
        const u64 a_wide_on = wide_counts(beyond, ramp, GenericMerge<Wide64, laminar::Config>{});
        const u64 a_wide_off = wide_counts(beyond, ramp, GenericMerge<Wide64, GenericNoGallop>{});
        // (b) two of them: the tail loop of the sparse merge.
        const Keys two(2, short_first ? 1000000 : 0);
        const u64 b_on = counts(two, ramp, FastMerge<u64, true, 4>{});
        const u64 b_off = counts(two, ramp, FastMerge<u64, false, 4>{});
        // (c) 400 equal short elements on the near side of the long run: a gallop over the short side.
        const Keys many(400, short_first ? 0 : 1000000);
        const u64 c_on = counts(many, ramp, FastMerge<u64, true, 4>{});
        const u64 c_off = counts(many, ramp, FastMerge<u64, false, 4>{});
        const u64 c_wide_on = wide_counts(many, ramp, GenericMerge<Wide64, laminar::Config>{});
        const u64 c_wide_off = wide_counts(many, ramp, GenericMerge<Wide64, GenericNoGallop>{});
        CHECK(a_on < 150 && a_off >= 1000 && a_wide_on < 150 && a_wide_off >= 4000,
              "gallop switch, long side (short run %s): %llu / %llu fast, %llu / %llu generic",
              short_first ? "first" : "last", ull(a_on), ull(a_off), ull(a_wide_on), ull(a_wide_off));
        CHECK(b_on < 60 && b_off >= 4000, "gallop switch, tail (short run %s): %llu / %llu",
              short_first ? "first" : "last", ull(b_on), ull(b_off));
        CHECK(c_on < 200 && c_off >= 400 && c_wide_on < 100 && c_wide_off >= 400,
              "gallop switch, short side (short run %s): %llu / %llu fast, %llu / %llu generic",
              short_first ? "first" : "last", ull(c_on), ull(c_off), ull(c_wide_on), ull(c_wide_off));
    }
}

// =================================================================================================
// Translation units built with different switches (see odr_probe.hpp)
// =================================================================================================

void test_odr() {
    const odr_probe::Switches other = odr_probe::other_switches();
    CHECK(other.scratch_div == 4 && other.merge_chains == 1 && !other.runs && !other.tolerant && !other.gallop,
          "the second translation unit was not built with its own switches");
    for (const size_t n : {100, 5000, 200000}) {
        Keys here(n);
        for (size_t i = 0; i < n; ++i) here[i] = i;
        Keys there = here, here_no_heap = here, there_no_heap = here;
        const Keys sorted = here;
        const auto counted = [](auto sort) {
            odr_probe::comparisons = 0;
            sort();
            return odr_probe::comparisons;
        };
        // The same iterator and comparator types on both sides of the translation unit border.
        const u64 mine = counted([&] { laminar::sort(here.data(), here.data() + n, &odr_probe::counting_less); });
        const u64 theirs = counted([&] { odr_probe::other_sort(there.data(), there.data() + n); });
        const u64 mine_no_heap = counted(
            [&] { laminar::sort_no_heap(here_no_heap.data(), here_no_heap.data() + n, &odr_probe::counting_less); });
        const u64 theirs_no_heap =
            counted([&] { odr_probe::other_sort_no_heap(there_no_heap.data(), there_no_heap.data() + n); });
        // This unit scans runs: n + 3 comparisons. The other one has no scanner and must quicksort.
        CHECK(here == sorted && there == sorted && here_no_heap == sorted && there_no_heap == sorted && mine == n + 3 &&
                  mine_no_heap == n + 3 && theirs > 2 * n && theirs_no_heap > 2 * n,
              "two sets of switches in one program, n=%zu: %llu / %llu comparisons here, %llu / %llu there", n,
              static_cast<unsigned long long>(mine), static_cast<unsigned long long>(mine_no_heap),
              static_cast<unsigned long long>(theirs), static_cast<unsigned long long>(theirs_no_heap));
    }
}

void test_self_cmp() {
    // Comparators must never receive the same element address on both sides (matches the
    // `self_cmp` safety invariant in Voultapher/sort-research-rs).
    std::mt19937_64 rng(20261226);
    const auto check_type = [&](auto tag) {
        using T = decltype(tag);
        for (const size_t n : {2, 3, 5, 16, 32, 64, 128, 500, 5000}) {
            std::vector<Keys> inputs;
            Keys v(n);
            for (size_t i = 0; i < n; ++i) v[i] = rng();
            inputs.push_back(v);
            for (size_t i = 0; i < n; ++i) v[i] = n - i;
            inputs.push_back(v);
            for (size_t i = 0; i < n; ++i) v[i] = rng() % 5;
            inputs.push_back(v);
            for (size_t i = 0; i < n; ++i) v[i] = (i * 100 < n * 95) ? i : rng();
            inputs.push_back(v);
            for (const Keys& in : inputs) {
                for (const bool no_heap : {false, true}) {
                    std::vector<T> data = build<T>(in);
                    bool saw_self = false;
                    const auto less = [&](const T& a, const T& b) {
                        if (std::addressof(a) == std::addressof(b)) saw_self = true;
                        return order_key(a) < order_key(b);
                    };
                    if (no_heap)
                        laminar::sort_no_heap(data.begin(), data.end(), less);
                    else
                        laminar::sort(data.begin(), data.end(), less);
                    CHECK(!saw_self && sorted_by(data, KeyLess{}), "self_cmp failed for n=%zu (no_heap=%d)", n,
                          int{no_heap});
                }
            }
        }
    };
    check_type(u64{});
    check_type(Wide64{});
    check_type(MoveOnly{});
}

// ---- main ---------------------------------------------------------------------------------------

struct Section {
    const char* name;
    void (*run)();
};

constexpr Section sections[] = {
    {"kernels", test_kernels},
    {"arithmetic", test_arithmetic},
    {"whole_small", test_whole_small},
    {"whole_large", test_whole_large},
    {"types", test_types},
    {"run_counts", test_run_counts},
    {"entropy", test_entropy},
    {"adversary", test_adversary},
    {"scratch", test_scratch},
    {"scanner", test_scanner},
    {"exceptions", test_exceptions},
    {"inconsistent", test_inconsistent},
    {"ablations", test_ablations},
    {"adl", test_adl},
    {"iterators", test_iterators},
    {"moves", test_moves},
    {"merge_kernels", test_merge_kernels},
    {"odr", test_odr},
    {"ffi", test_ffi},
    {"self_cmp", test_self_cmp},
    {"fuzz", test_fuzz},
};

}  // namespace

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    std::printf("laminar sort test suite%s\n", sanitized ? " (sanitizer build, reduced sizes)" : "");
    for (const Section& section : sections) {
        const bool selected = argc == 1 || std::any_of(argv + 1, argv + argc, [&](const char* arg) {
                                  return std::string_view(arg) == section.name;
                              });
        if (!selected) continue;
        const long checks = g_checks, failures = g_failures;
        const auto start = std::chrono::steady_clock::now();
        section.run();
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        std::printf("  %-13s %s  %9ld checks  %6.1f s\n", section.name, g_failures == failures ? "ok  " : "FAIL",
                    g_checks - checks, seconds);
    }
    if (g_failures != 0) {
        std::printf("FAILED: %ld of %ld checks\n", g_failures, g_checks);
        return 1;
    }
    std::printf("ALL PASSED: %ld checks\n", g_checks);
    return 0;
}
