// laminar_ffi.cpp -- C ABI for Laminar sort; see laminar_ffi.h.

#include "laminar_ffi.h"

#include <cstddef>
#include <cstdint>

#include "laminar_sort.hpp"

namespace {

template <class T>
using cmp_fn_t = laminar_cmp_result (*)(const T*, const T*, std::uint8_t*);

// Thrown out of the sort when a callback reports a panic. The sort is exception-safe, so the
// array is a permutation of the input when this reaches the C boundary. An exception thrown by
// the callback itself is caught there as well.
struct comparison_panic {};

template <class T>
struct callback_less {
    cmp_fn_t<T> cmp_fn;
    std::uint8_t* ctx;

    bool operator()(const T& a, const T& b) const {
        const laminar_cmp_result r = cmp_fn(&a, &b, ctx);
        if (r.is_panic) throw comparison_panic{};
        return r.cmp_result < 0;
    }
};

template <class Cfg, class T>
std::uint32_t sort_by(T* data, std::size_t len, cmp_fn_t<T> cmp_fn, std::uint8_t* ctx) noexcept {
    try {
        laminar::sort_with<Cfg>(data, data + len, callback_less<T>{cmp_fn, ctx});
    } catch (...) {
        return 1;
    }
    return 0;
}

}  // namespace

#define LAMINAR_FFI_DEFINE(suffix, type)                                                                           \
    void laminar_sort_##suffix(type* data, size_t len) LAMINAR_NOEXCEPT { laminar::sort(data, data + len); }       \
    void laminar_sort_##suffix##_no_heap(type* data, size_t len) LAMINAR_NOEXCEPT {                                \
        laminar::sort_no_heap(data, data + len);                                                                   \
    }                                                                                                              \
    uint32_t laminar_sort_##suffix##_by(type* data, size_t len, laminar_cmp_##suffix cmp_fn, uint8_t* ctx)         \
        LAMINAR_NOEXCEPT {                                                                                         \
        return sort_by<laminar::Config>(data, len, cmp_fn, ctx);                                                   \
    }                                                                                                              \
    uint32_t laminar_sort_##suffix##_no_heap_by(type* data, size_t len, laminar_cmp_##suffix cmp_fn, uint8_t* ctx) \
        LAMINAR_NOEXCEPT {                                                                                         \
        return sort_by<laminar::NoHeapConfig>(data, len, cmp_fn, ctx);                                             \
    }

extern "C" {

LAMINAR_FFI_DEFINE(i32, int32_t)
LAMINAR_FFI_DEFINE(u32, uint32_t)
LAMINAR_FFI_DEFINE(i64, int64_t)
LAMINAR_FFI_DEFINE(u64, uint64_t)
LAMINAR_FFI_DEFINE(f32, float)
LAMINAR_FFI_DEFINE(f64, double)

}  // extern "C"
