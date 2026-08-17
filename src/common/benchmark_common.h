#ifndef BENCHMARK_COMMON_H
#define BENCHMARK_COMMON_H

#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <time.h>
#include <math.h>

#define UNUSED(x) (void)(x)

// --- Anti-Optimization Barrier (Prevents dead-code elimination at any opt level) ---
#if defined(__GNUC__) || defined(__clang__)
    #define DO_NOT_OPTIMIZE(var) __asm__ volatile("" : : "g"(var) : "memory")
    #define MEMORY_BARRIER() __asm__ volatile("" : : : "memory")
#else
    static volatile void* __benchmark_sink_ptr;
    #define DO_NOT_OPTIMIZE(var) do { __benchmark_sink_ptr = (void*)(uintptr_t)(var); } while(0)
    #define MEMORY_BARRIER() do { } while(0)
#endif

// --- High Resolution Monotonic Clock (Seconds) ---
static inline double benchmark_get_time(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

// --- Deterministic 64-bit PRNG (xoshiro256+) ---
static inline uint64_t rotl64(const uint64_t x, int k) {
    return (x << k) | (x >> (64 - k));
}

typedef struct {
    uint64_t s[4];
} prng_state_t;

static inline void prng_seed(prng_state_t *rng, uint64_t seed) {
    // SplitMix64 initialization
    for (int i = 0; i < 4; i++) {
        uint64_t z = (seed += 0x9e3779b97f4a7c15ULL);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        rng->s[i] = z ^ (z >> 31);
    }
}

static inline uint64_t prng_next(prng_state_t *rng) {
    const uint64_t result = rng->s[0] + rng->s[3];
    const uint64_t t = rng->s[1] << 17;
    rng->s[2] ^= rng->s[0];
    rng->s[3] ^= rng->s[1];
    rng->s[1] ^= rng->s[2];
    rng->s[0] ^= rng->s[3];
    rng->s[2] ^= t;
    rng->s[3] = rotl64(rng->s[3], 45);
    return result;
}

// --- Aligned Memory Allocation Helper ---
static inline void* benchmark_aligned_alloc(size_t alignment, size_t size) {
    void* ptr = NULL;
    if (posix_memalign(&ptr, alignment, size) != 0) {
        return malloc(size);
    }
    return ptr;
}

// --- Logging Macros ---
#ifdef VERBOSE
    #define LOG_INFO(fmt, ...) printf(fmt, ##__VA_ARGS__)
    #define LOG_RESULT(fmt, ...) printf(fmt, ##__VA_ARGS__)
#else
    #define LOG_INFO(fmt, ...) do { } while(0)
    #define LOG_RESULT(fmt, ...) do { } while(0)
#endif

#endif // BENCHMARK_COMMON_H
