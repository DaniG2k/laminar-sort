// test_odr_tu.cpp -- the second translation unit of the ODR test (see odr_probe.hpp).
//
// Built with -DLAMINAR_SCRATCH_DIV=4 -DLAMINAR_MERGE_CHAINS=1 -DLAMINAR_RUNS=0 -DLAMINAR_TOLERANT=0
// -DLAMINAR_GALLOP=0 and linked into test_laminar, whose own translation unit uses the defaults.

#include "laminar_sort.hpp"
#include "odr_probe.hpp"

static_assert(laminar::Config::scratch_div == 4 && laminar::Config::merge_chains == 1);
static_assert(!laminar::Config::runs && !laminar::Config::tolerant && !laminar::Config::gallop);
static_assert(laminar::NoHeapConfig::scratch_div == 0 && !laminar::NoHeapConfig::runs);

namespace odr_probe {

Switches other_switches() {
    using laminar::Config;
    return {Config::scratch_div, Config::merge_chains, Config::runs, Config::tolerant, Config::gallop};
}

void other_sort(std::uint64_t* first, std::uint64_t* last) { laminar::sort(first, last, &counting_less); }

void other_sort_no_heap(std::uint64_t* first, std::uint64_t* last) {
    laminar::sort_no_heap(first, last, &counting_less);
}

}  // namespace odr_probe
