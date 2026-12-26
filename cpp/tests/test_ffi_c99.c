/* test_ffi_c99.c -- the C ABI of laminar_ffi.h, used from strict C99.
 *
 * Compiled with `cc -std=c99 -Wall -Wextra -Wpedantic -Werror` and linked against laminar_ffi.o:
 * the header must be valid C, and the layout of laminar_cmp_result must be the one the C++ side
 * was built with.
 */

/* The header comes first: it must include everything it needs. */
/* clang-format off */
#include "laminar_ffi.h"
/* clang-format on */

#include <stdio.h>

#define COUNT 1000

struct context {
    long calls;
    long panic_at; /* 0: never */
};

static uint64_t next_random(uint64_t* state) {
    *state ^= *state << 13;
    *state ^= *state >> 7;
    *state ^= *state << 17;
    return *state;
}

/* One comparator, one filler and one checker per element type. */
#define DEFINE_HELPERS(suffix, type)                                                                          \
    static laminar_cmp_result compare_##suffix(const type* a, const type* b, uint8_t* raw) {                  \
        struct context* ctx = (struct context*)(void*)raw;                                                    \
        laminar_cmp_result result;                                                                            \
        result.cmp_result = (int8_t)(*a < *b ? -1 : (*b < *a ? 1 : 0));                                       \
        result.is_panic = ++ctx->calls == ctx->panic_at;                                                      \
        return result;                                                                                        \
    }                                                                                                         \
    static void fill_##suffix(type* v, uint64_t seed) {                                                       \
        size_t i;                                                                                             \
        for (i = 0; i < COUNT; ++i) v[i] = (type)(next_random(&seed) % 100000) - (type)50000;                 \
    }                                                                                                         \
    static int ordered_##suffix(const type* v) {                                                              \
        size_t i;                                                                                             \
        for (i = 1; i < COUNT; ++i)                                                                           \
            if (v[i] < v[i - 1]) return 0;                                                                    \
        return 1;                                                                                             \
    }                                                                                                         \
    /* The sum is exact for every type here: the values are small integers. */                                \
    static double sum_##suffix(const type* v) {                                                               \
        double sum = 0;                                                                                       \
        size_t i;                                                                                             \
        for (i = 0; i < COUNT; ++i) sum += (double)v[i];                                                      \
        return sum;                                                                                           \
    }                                                                                                         \
    static int check_##suffix(void) {                                                                         \
        static type v[COUNT];                                                                                 \
        struct context ctx = {0, 0};                                                                          \
        struct context panicking = {0, 500};                                                                  \
        double sum;                                                                                           \
        int ok = 1;                                                                                           \
        fill_##suffix(v, 1);                                                                                  \
        laminar_sort_##suffix(v, COUNT);                                                                      \
        ok = ok && ordered_##suffix(v);                                                                       \
        fill_##suffix(v, 2);                                                                                  \
        laminar_sort_##suffix##_no_heap(v, COUNT);                                                            \
        ok = ok && ordered_##suffix(v);                                                                       \
        fill_##suffix(v, 3);                                                                                  \
        ok = ok && laminar_sort_##suffix##_by(v, COUNT, compare_##suffix, (uint8_t*)&ctx) == 0;               \
        ok = ok && ordered_##suffix(v) && ctx.calls > 0;                                                      \
        fill_##suffix(v, 4);                                                                                  \
        ok = ok && laminar_sort_##suffix##_no_heap_by(v, COUNT, compare_##suffix, (uint8_t*)&ctx) == 0;       \
        ok = ok && ordered_##suffix(v);                                                                       \
        /* A panic is reported, and the array is still a permutation of the input. */                         \
        fill_##suffix(v, 5);                                                                                  \
        sum = sum_##suffix(v);                                                                                \
        ok = ok && laminar_sort_##suffix##_by(v, COUNT, compare_##suffix, (uint8_t*)&panicking) == 1;         \
        ok = ok && panicking.calls == 500 && sum_##suffix(v) == sum;                                          \
        panicking.calls = 0;                                                                                  \
        fill_##suffix(v, 6);                                                                                  \
        sum = sum_##suffix(v);                                                                                \
        ok = ok && laminar_sort_##suffix##_no_heap_by(v, COUNT, compare_##suffix, (uint8_t*)&panicking) == 1; \
        ok = ok && panicking.calls == 500 && sum_##suffix(v) == sum;                                          \
        /* Empty input, with and without a pointer. */                                                        \
        laminar_sort_##suffix(NULL, 0);                                                                       \
        laminar_sort_##suffix##_no_heap(v, 0);                                                                \
        ok = ok && laminar_sort_##suffix##_by(NULL, 0, compare_##suffix, NULL) == 0;                          \
        if (!ok) printf("test_ffi_c99: %s FAILED\n", #suffix);                                                \
        return ok;                                                                                            \
    }

DEFINE_HELPERS(i32, int32_t)
DEFINE_HELPERS(i64, int64_t)
DEFINE_HELPERS(f32, float)
DEFINE_HELPERS(f64, double)

/* The unsigned types need a filler without negative values. */
#define DEFINE_UNSIGNED(suffix, type)                                                                   \
    static laminar_cmp_result compare_##suffix(const type* a, const type* b, uint8_t* raw) {            \
        struct context* ctx = (struct context*)(void*)raw;                                              \
        laminar_cmp_result result;                                                                      \
        result.cmp_result = (int8_t)(*a < *b ? -1 : (*b < *a ? 1 : 0));                                 \
        result.is_panic = ++ctx->calls == ctx->panic_at;                                                \
        return result;                                                                                  \
    }                                                                                                   \
    static int check_##suffix(void) {                                                                   \
        static type v[COUNT];                                                                           \
        struct context ctx = {0, 0};                                                                    \
        uint64_t seed = 7;                                                                              \
        size_t i;                                                                                       \
        int ok = 1;                                                                                     \
        for (i = 0; i < COUNT; ++i) v[i] = (type)(next_random(&seed) % 100000);                         \
        laminar_sort_##suffix(v, COUNT);                                                                \
        for (i = 1; i < COUNT; ++i) ok = ok && !(v[i] < v[i - 1]);                                      \
        for (i = 0; i < COUNT; ++i) v[i] = (type)(next_random(&seed) % 100000);                         \
        laminar_sort_##suffix##_no_heap(v, COUNT);                                                      \
        for (i = 1; i < COUNT; ++i) ok = ok && !(v[i] < v[i - 1]);                                      \
        for (i = 0; i < COUNT; ++i) v[i] = (type)(next_random(&seed) % 100000);                         \
        ok = ok && laminar_sort_##suffix##_by(v, COUNT, compare_##suffix, (uint8_t*)&ctx) == 0;         \
        for (i = 1; i < COUNT; ++i) ok = ok && !(v[i] < v[i - 1]);                                      \
        for (i = 0; i < COUNT; ++i) v[i] = (type)(next_random(&seed) % 100000);                         \
        ok = ok && laminar_sort_##suffix##_no_heap_by(v, COUNT, compare_##suffix, (uint8_t*)&ctx) == 0; \
        for (i = 1; i < COUNT; ++i) ok = ok && !(v[i] < v[i - 1]);                                      \
        if (!ok) printf("test_ffi_c99: %s FAILED\n", #suffix);                                          \
        return ok;                                                                                      \
    }

DEFINE_UNSIGNED(u32, uint32_t)
DEFINE_UNSIGNED(u64, uint64_t)

int main(void) {
    int ok = 1;
    /* The comparison result is two bytes, as in sort-research-rs. */
    if (sizeof(laminar_cmp_result) != 2) {
        printf("test_ffi_c99: laminar_cmp_result has %lu bytes\n", (unsigned long)sizeof(laminar_cmp_result));
        ok = 0;
    }
    ok = check_i32() && ok;
    ok = check_u32() && ok;
    ok = check_i64() && ok;
    ok = check_u64() && ok;
    ok = check_f32() && ok;
    ok = check_f64() && ok;
    printf(ok ? "test_ffi_c99: ALL PASSED\n" : "test_ffi_c99: FAILED\n");
    return ok ? 0 : 1;
}
