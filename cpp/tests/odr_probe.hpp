// odr_probe.hpp -- shared by the two translation units of the ODR test.
//
// test_laminar.cpp includes laminar_sort.hpp with the default LAMINAR_* switches, test_odr_tu.cpp
// with others (see the Makefile). Both then call laminar::sort and laminar::sort_no_heap with the
// same iterator and comparator types. The switches are part of the names of what each of them
// instantiates, so the linker must keep both sets of functions apart.

#ifndef LAMINAR_TESTS_ODR_PROBE_HPP_INCLUDED
#define LAMINAR_TESTS_ODR_PROBE_HPP_INCLUDED

#include <cstddef>
#include <cstdint>

namespace odr_probe {

inline std::uint64_t comparisons = 0;

inline bool counting_less(const std::uint64_t& a, const std::uint64_t& b) {
    ++comparisons;
    return a < b;
}

struct Switches {
    std::size_t scratch_div, merge_chains;
    bool runs, tolerant, gallop;
};

// Defined in test_odr_tu.cpp, with the switches that translation unit was built with.
Switches other_switches();
void other_sort(std::uint64_t* first, std::uint64_t* last);
void other_sort_no_heap(std::uint64_t* first, std::uint64_t* last);

}  // namespace odr_probe

#endif  // LAMINAR_TESTS_ODR_PROBE_HPP_INCLUDED
