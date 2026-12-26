/* laminar_ffi.h -- C ABI for Laminar sort.
 *
 * Entry points for C callers and for foreign-language benchmark harnesses. The naming and the
 * comparator protocol follow the C++ glue of Voultapher/sort-research-rs, so a wrapper there is
 * a handful of forwarding lines.
 *
 * For every element type <t> in { i32, u32, i64, u64, f32, f64 }:
 *
 *   laminar_sort_<t>(data, len)                       ascending, natural order
 *   laminar_sort_<t>_no_heap(data, len)               the same, never allocates
 *   laminar_sort_<t>_by(data, len, cmp_fn, ctx)       order given by a callback
 *   laminar_sort_<t>_no_heap_by(data, len, cmp_fn, ctx)
 *
 * The sort is not stable. `data` may be NULL when `len` is 0.
 *
 * Floating point: the natural-order functions place NaNs before all numbers and keep every NaN
 * payload and the sign of every zero. The *_by functions apply the callback as given.
 *
 * Callbacks: `cmp_fn(a, b, ctx)` reports how *a orders against *b. It may be inconsistent: the
 * array is then left in an unspecified order, but it is always a permutation of the input and
 * no out-of-bounds access happens. Setting `is_panic` aborts the sort at once; the array is
 * again a permutation of the input and the *_by function returns 1. Otherwise it returns 0.
 *
 * No function lets an exception out: a C++ callback that throws is reported like a panic, with
 * status 1. In C++ every declaration is `noexcept` (LAMINAR_NOEXCEPT; nothing in C).
 */

#ifndef LAMINAR_FFI_H_INCLUDED
#define LAMINAR_FFI_H_INCLUDED

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#define LAMINAR_NOEXCEPT noexcept
extern "C" {
#else
#define LAMINAR_NOEXCEPT
#endif

/* Result of a comparison callback; layout-identical to `CompResult` of sort-research-rs. */
typedef struct laminar_cmp_result {
    int8_t cmp_result; /* negative: a < b, zero: equivalent, positive: a > b */
    bool is_panic;     /* true: abort the sort */
} laminar_cmp_result;

typedef laminar_cmp_result (*laminar_cmp_i32)(const int32_t* a, const int32_t* b, uint8_t* ctx);
typedef laminar_cmp_result (*laminar_cmp_u32)(const uint32_t* a, const uint32_t* b, uint8_t* ctx);
typedef laminar_cmp_result (*laminar_cmp_i64)(const int64_t* a, const int64_t* b, uint8_t* ctx);
typedef laminar_cmp_result (*laminar_cmp_u64)(const uint64_t* a, const uint64_t* b, uint8_t* ctx);
typedef laminar_cmp_result (*laminar_cmp_f32)(const float* a, const float* b, uint8_t* ctx);
typedef laminar_cmp_result (*laminar_cmp_f64)(const double* a, const double* b, uint8_t* ctx);

void laminar_sort_i32(int32_t* data, size_t len) LAMINAR_NOEXCEPT;
void laminar_sort_i32_no_heap(int32_t* data, size_t len) LAMINAR_NOEXCEPT;
uint32_t laminar_sort_i32_by(int32_t* data, size_t len, laminar_cmp_i32 cmp_fn, uint8_t* ctx) LAMINAR_NOEXCEPT;
uint32_t laminar_sort_i32_no_heap_by(int32_t* data, size_t len, laminar_cmp_i32 cmp_fn, uint8_t* ctx) LAMINAR_NOEXCEPT;

void laminar_sort_u32(uint32_t* data, size_t len) LAMINAR_NOEXCEPT;
void laminar_sort_u32_no_heap(uint32_t* data, size_t len) LAMINAR_NOEXCEPT;
uint32_t laminar_sort_u32_by(uint32_t* data, size_t len, laminar_cmp_u32 cmp_fn, uint8_t* ctx) LAMINAR_NOEXCEPT;
uint32_t laminar_sort_u32_no_heap_by(uint32_t* data, size_t len, laminar_cmp_u32 cmp_fn, uint8_t* ctx) LAMINAR_NOEXCEPT;

void laminar_sort_i64(int64_t* data, size_t len) LAMINAR_NOEXCEPT;
void laminar_sort_i64_no_heap(int64_t* data, size_t len) LAMINAR_NOEXCEPT;
uint32_t laminar_sort_i64_by(int64_t* data, size_t len, laminar_cmp_i64 cmp_fn, uint8_t* ctx) LAMINAR_NOEXCEPT;
uint32_t laminar_sort_i64_no_heap_by(int64_t* data, size_t len, laminar_cmp_i64 cmp_fn, uint8_t* ctx) LAMINAR_NOEXCEPT;

void laminar_sort_u64(uint64_t* data, size_t len) LAMINAR_NOEXCEPT;
void laminar_sort_u64_no_heap(uint64_t* data, size_t len) LAMINAR_NOEXCEPT;
uint32_t laminar_sort_u64_by(uint64_t* data, size_t len, laminar_cmp_u64 cmp_fn, uint8_t* ctx) LAMINAR_NOEXCEPT;
uint32_t laminar_sort_u64_no_heap_by(uint64_t* data, size_t len, laminar_cmp_u64 cmp_fn, uint8_t* ctx) LAMINAR_NOEXCEPT;

void laminar_sort_f32(float* data, size_t len) LAMINAR_NOEXCEPT;
void laminar_sort_f32_no_heap(float* data, size_t len) LAMINAR_NOEXCEPT;
uint32_t laminar_sort_f32_by(float* data, size_t len, laminar_cmp_f32 cmp_fn, uint8_t* ctx) LAMINAR_NOEXCEPT;
uint32_t laminar_sort_f32_no_heap_by(float* data, size_t len, laminar_cmp_f32 cmp_fn, uint8_t* ctx) LAMINAR_NOEXCEPT;

void laminar_sort_f64(double* data, size_t len) LAMINAR_NOEXCEPT;
void laminar_sort_f64_no_heap(double* data, size_t len) LAMINAR_NOEXCEPT;
uint32_t laminar_sort_f64_by(double* data, size_t len, laminar_cmp_f64 cmp_fn, uint8_t* ctx) LAMINAR_NOEXCEPT;
uint32_t laminar_sort_f64_no_heap_by(double* data, size_t len, laminar_cmp_f64 cmp_fn, uint8_t* ctx) LAMINAR_NOEXCEPT;

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* LAMINAR_FFI_H_INCLUDED */
