// bench_laminar.cpp -- fresh-input benchmark of laminar::sort (docs/spec.md §10.3).
//
// Compares laminar::sort and laminar::sort_no_heap with std::sort and std::stable_sort on the 24
// input classes of spec §10.2 plus three structured extras (`garbage_blocks_1pct`: 1% garbage in
// blocks of 100; `runs_100`: 100 sorted runs; `binary_runs`: cbrt(n) runs of zeros then ones).
//
// Method: one pass sorts D distinct inputs of a class laid out back to back -- 4*10^6 elements in
// all for n <= 4000, D = clamp(4*10^6 / n, 1, 64) above (an eighth of that for strings) -- copied
// into the work buffer before the clock starts, so no sorter ever sees an input twice in a row with a warm branch
// predictor. Reported per sorter: the median and the minimum over the passes in ns per element, and the comparisons per
// element counted in one extra, untimed pass with a stateless counting comparator.
//
//   bench_laminar [--sizes 100,10000,1000000] [--types i64,u64,u32,f64,rec16,string]
//                 [--modes less,lambda] [--classes random,sorted,...] [--passes 7] [--no-counts]
//
// Defaults: the small sizes 2..4000 and the large sizes 10^4 and 10^6, i64, both comparator modes,
// every class. `less` passes std::less<T>; `lambda` passes [](const T& a, const T& b) { return a < b; },
// for which libc++ std::sort falls back to its branching partition.

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <limits>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#if defined(__APPLE__)
#include <pthread.h>
#include <sys/qos.h>
#endif

#include "generators.hpp"
#include "laminar_sort.hpp"

namespace {

using std::size_t;
using u64 = std::uint64_t;
using laminar_gen::Generator;

// ---- element types ------------------------------------------------------------------------------

struct Rec16 {  // 16-byte record ordered by its key
    u64 key, id;
    friend bool operator<(const Rec16& a, const Rec16& b) { return a.key < b.key; }
};

template <class T>
T make_element(u64 key, u64 id) {
    if constexpr (std::is_same_v<T, Rec16>) {
        return {key, id};
    } else {
        return laminar_gen::to_key<T>(key);
    }
}

// ---- sorters ------------------------------------------------------------------------------------

struct Laminar {
    static constexpr const char* name = "laminar::sort";
    template <class T, class Less>
    static void run(T* first, T* last, Less less) {
        laminar::sort(first, last, less);
    }
};

struct LaminarNoHeap {
    static constexpr const char* name = "sort_no_heap";
    template <class T, class Less>
    static void run(T* first, T* last, Less less) {
        laminar::sort_no_heap(first, last, less);
    }
};

struct StdSort {
    static constexpr const char* name = "std::sort";
    template <class T, class Less>
    static void run(T* first, T* last, Less less) {
        std::sort(first, last, less);
    }
};

struct StdStableSort {
    static constexpr const char* name = "std::stable_sort";
    template <class T, class Less>
    static void run(T* first, T* last, Less less) {
        std::stable_sort(first, last, less);
    }
};

struct CountingLess {
    static inline u64 count = 0;
    template <class T>
    bool operator()(const T& a, const T& b) const {
        ++count;
        return a < b;
    }
};

// ---- measurement --------------------------------------------------------------------------------

struct Options {
    std::vector<size_t> sizes = {2, 4, 8, 16, 24, 32, 48, 64, 100, 200, 500, 1000, 4000, 10000, 1000000};
    std::vector<std::string> types = {"i64"};
    std::vector<std::string> modes = {"less", "lambda"};
    std::vector<std::string> classes;  // empty: all
    size_t passes = 7;
    bool counts = true;
};

struct Result {
    double median = 0, minimum = 0, comparisons = 0;
};

// Elements sorted per pass: 4*10^6, or 5*10^5 for types that are expensive to copy.
template <class T>
constexpr size_t element_budget = std::is_trivially_copyable_v<T> ? 4000000 : 500000;

template <class T>
constexpr size_t inputs_per_pass(size_t n) {
    const size_t fit = std::max<size_t>(1, element_budget<T> / n);
    return n <= 4000 ? fit : std::min<size_t>(fit, 64);
}

// `count` distinct inputs of one class, back to back, drawn from one generator stream.
template <class T>
std::vector<T> make_inputs(const Generator& g, size_t n, size_t count) {
    std::vector<T> inputs;
    inputs.reserve(n * count);
    laminar_gen::Rng rng(0x9E3779B97F4A7C15u ^ n);
    laminar_gen::Keys keys;
    for (size_t c = 0; c < count; ++c) {
        keys.assign(n, 0);
        g.fill(keys, rng);
        for (const u64 key : keys) inputs.push_back(make_element<T>(key, inputs.size()));
    }
    return inputs;
}

template <class Sorter, class T, class Less>
void sort_all(std::vector<T>& work, size_t n, Less less) {
    for (T *first = work.data(), *end = first + work.size(); first != end; first += n)
        Sorter::run(first, first + n, less);
}

// The passes actually run: the largest sizes are capped at three.
size_t effective_passes(size_t n, const Options& options) {
    return n >= 10000000 ? std::min<size_t>(options.passes, 3) : options.passes;
}

template <class Sorter, class T, class Less>
Result measure(const std::vector<T>& inputs, std::vector<T>& work, size_t n, const Options& options, Less less) {
    using clock = std::chrono::steady_clock;
    const size_t passes = effective_passes(n, options);
    std::vector<double> times;
    for (size_t pass = 0; pass < passes; ++pass) {
        std::copy(inputs.begin(), inputs.end(), work.begin());
        const auto start = clock::now();
        sort_all<Sorter>(work, n, less);
        const std::chrono::duration<double, std::nano> elapsed = clock::now() - start;
        times.push_back(elapsed.count() / static_cast<double>(inputs.size()));
    }
    for (size_t first = 0; first < work.size(); first += n) {
        if (!std::is_sorted(work.begin() + static_cast<std::ptrdiff_t>(first),
                            work.begin() + static_cast<std::ptrdiff_t>(first + n), less)) {
            std::fprintf(stderr, "%s left an input of %zu elements unsorted\n", Sorter::name, n);
            std::exit(1);
        }
    }
    std::sort(times.begin(), times.end());
    Result result{times[times.size() / 2], times.front(), 0};
    if (options.counts) {
        std::copy(inputs.begin(), inputs.end(), work.begin());
        CountingLess::count = 0;
        sort_all<Sorter>(work, n, CountingLess{});
        result.comparisons = static_cast<double>(CountingLess::count) / static_cast<double>(inputs.size());
    }
    return result;
}

bool selected(const std::vector<std::string>& names, std::string_view name) {
    return names.empty() || std::find(names.begin(), names.end(), name) != names.end();
}

void print_cell(const Result& r, bool counts) {
    std::printf("  %8.3f %8.3f", r.median, r.minimum);
    if (counts) std::printf(" %7.3f", r.comparisons);
}

template <class T, class Less>
void bench_table(const char* type, const char* mode, size_t n, const Options& options, Less less) {
    const size_t count = inputs_per_pass<T>(n);
    std::printf("\n## %s, %s, n = %zu  (%zu fresh inputs per pass, %zu passes)\n", type, mode, n, count,
                effective_passes(n, options));
    std::printf("%-20s", "");
    for (const char* name : {Laminar::name, LaminarNoHeap::name, StdSort::name, StdStableSort::name})
        std::printf("  %*s", options.counts ? 25 : 17, name);
    std::printf("  %9s\n%-20s", "std::sort", "class");
    for (int i = 0; i < 4; ++i) std::printf(options.counts ? "  %8s %8s %7s" : "  %8s %8s", "median", "min", "cmp/n");
    std::printf("  %9s\n", "/ laminar");

    std::vector<T> work(n * count);
    const auto bench_class = [&](const Generator& g) {
        if (!selected(options.classes, g.name)) return;
        const std::vector<T> inputs = make_inputs<T>(g, n, count);
        const Result results[] = {
            measure<Laminar>(inputs, work, n, options, less),
            measure<LaminarNoHeap>(inputs, work, n, options, less),
            measure<StdSort>(inputs, work, n, options, less),
            measure<StdStableSort>(inputs, work, n, options, less),
        };
        std::printf("%-20s", g.name);
        for (const Result& r : results) print_cell(r, options.counts);
        std::printf("  %8.2fx\n", results[2].median / results[0].median);
        std::fflush(stdout);
    };
    for (const Generator& g : laminar_gen::spec_generators) bench_class(g);
    for (const Generator& g : laminar_gen::extra_generators) bench_class(g);
}

template <class T>
void bench_type(const char* type, const Options& options) {
    if (!selected(options.types, type)) return;
    for (const std::string& mode : options.modes) {
        for (const size_t n : options.sizes) {
            if (mode == "less")
                bench_table<T>(type, "std::less", n, options, std::less<T>{});
            else
                bench_table<T>(type, "lambda", n, options, [](const T& a, const T& b) { return a < b; });
        }
    }
}

// ---- command line -------------------------------------------------------------------------------

std::vector<std::string> split(std::string_view list) {
    std::vector<std::string> parts;
    while (!list.empty()) {
        const size_t comma = std::min(list.find(','), list.size());
        if (comma != 0) parts.emplace_back(list.substr(0, comma));
        list.remove_prefix(std::min(comma + 1, list.size()));
    }
    return parts;
}

[[noreturn]] void usage(const char* complaint) {
    if (complaint != nullptr) std::fprintf(stderr, "bench_laminar: %s\n", complaint);
    std::fprintf(stderr,
                 "usage: bench_laminar [--sizes N,N,...] [--types i64,u64,u32,f64,rec16,string] [--modes less,lambda]\n"
                 "                     [--classes NAME,...] [--passes N] [--no-counts]\n");
    std::exit(complaint == nullptr ? 0 : 2);
}

// A decimal integer in [1, max], or a usage error: no sign, no trailing characters, no overflow.
size_t parse_count(const std::string& text, unsigned long long max, const char* complaint) {
    char* end = nullptr;
    errno = 0;
    const unsigned long long n = std::strtoull(text.c_str(), &end, 10);
    const bool digits = !text.empty() && text.find_first_not_of("0123456789") == std::string::npos;
    if (!digits || *end != '\0' || errno == ERANGE || n < 1 || n > max) usage(complaint);
    return static_cast<size_t>(n);
}

Options parse(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        const auto value = [&]() -> std::string_view {
            if (i + 1 >= argc) usage("missing value for the last option");
            return argv[++i];
        };
        if (arg == "--sizes") {
            options.sizes.clear();
            // 2^32 elements at most, and never more than size_t can count.
            constexpr unsigned long long max_size =
                std::min<unsigned long long>(1ull << 32, std::numeric_limits<size_t>::max());
            for (const std::string& s : split(value()))
                options.sizes.push_back(parse_count(s, max_size, "sizes must be integers between 1 and 2^32"));
            if (options.sizes.empty()) usage("sizes must be integers between 1 and 2^32");
        } else if (arg == "--types") {
            options.types = split(value());
        } else if (arg == "--modes") {
            options.modes = split(value());
            for (const std::string& mode : options.modes)
                if (mode != "less" && mode != "lambda") usage("modes are 'less' and 'lambda'");
        } else if (arg == "--classes") {
            options.classes = split(value());
        } else if (arg == "--passes") {
            options.passes = parse_count(std::string(value()), 1000000, "passes must be an integer between 1 and 10^6");
        } else if (arg == "--no-counts") {
            options.counts = false;
        } else if (arg == "--help" || arg == "-h") {
            usage(nullptr);
        } else {
            usage("unknown option");
        }
    }
    return options;
}

}  // namespace

int main(int argc, char** argv) {
    const Options options = parse(argc, argv);
#if defined(__APPLE__)
    pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);  // ask for a performance core
#endif
    std::printf("laminar sort benchmark -- ns per element (median and minimum over the passes)%s\n",
                options.counts ? ", comparisons per element" : "");
#if defined(__VERSION__)
    std::printf("compiler: %s", __VERSION__);
#endif
#if defined(_LIBCPP_VERSION)
    std::printf(", libc++ %d", _LIBCPP_VERSION);
#elif defined(__GLIBCXX__)
    std::printf(", libstdc++ %d", __GLIBCXX__);
#endif
    std::printf("\n");

    bench_type<std::int64_t>("i64", options);
    bench_type<std::uint64_t>("u64", options);
    bench_type<std::uint32_t>("u32", options);
    bench_type<double>("f64", options);
    bench_type<Rec16>("rec16", options);
    bench_type<std::string>("string", options);
    return 0;
}
