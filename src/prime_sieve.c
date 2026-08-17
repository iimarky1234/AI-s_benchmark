#include "common/benchmark_common.h"

// Compute primes up to LIMIT
#define DEFAULT_LIMIT 30000000ULL
#define EXPECTED_PRIMES_30M 1857859ULL

uint64_t run_prime_sieve(uint64_t limit) {
    if (limit < 2) return 0;
    if (limit == 2) return 1;

    // Odd-only representation: index k corresponds to number 2*k + 3
    uint64_t num_odds = (limit - 1) / 2;
    uint8_t *is_composite = (uint8_t*)calloc(num_odds, sizeof(uint8_t));
    if (!is_composite) {
        perror("calloc failed");
        exit(1);
    }

    uint64_t sqrt_limit = (uint64_t)sqrt((double)limit);

    for (uint64_t i = 3; i <= sqrt_limit; i += 2) {
        uint64_t idx = (i - 3) / 2;
        if (!is_composite[idx]) {
            // Mark odd multiples starting from i*i
            uint64_t start = (i * i - 3) / 2;
            uint64_t step = i; // in odd-index steps, +2*i in values corresponds to +i in indices
            for (uint64_t j = start; j < num_odds; j += step) {
                is_composite[j] = 1;
            }
        }
    }

    // Count primes: 2 is the only even prime, then count unmarked odds
    uint64_t prime_count = 1;
    for (uint64_t k = 0; k < num_odds; k++) {
        if (!is_composite[k]) {
            prime_count++;
        }
    }

    DO_NOT_OPTIMIZE(is_composite[0]);
    DO_NOT_OPTIMIZE(prime_count);

    free(is_composite);
    return prime_count;
}

int main(int argc, char **argv) {
    uint64_t limit = DEFAULT_LIMIT;
    if (argc > 1) {
        limit = strtoull(argv[1], NULL, 10);
    }

    LOG_INFO("====================================================\n");
    LOG_INFO("Benchmark: Prime Sieve (Sieve of Eratosthenes)\n");
    LOG_INFO("Upper Limit: %lu\n", (unsigned long)limit);
    LOG_INFO("----------------------------------------------------\n");

#ifdef VERBOSE
    double t0 = benchmark_get_time();
#endif
    uint64_t count = run_prime_sieve(limit);
#ifdef VERBOSE
    double t1 = benchmark_get_time();
#endif

    DO_NOT_OPTIMIZE(count);

#ifdef VERBOSE
    LOG_INFO("Prime Count : %lu\n", (unsigned long)count);
    LOG_INFO("Elapsed Time: %.6f seconds\n", t1 - t0);

    if (limit == DEFAULT_LIMIT) {
        if (count == EXPECTED_PRIMES_30M) {
            LOG_INFO("Verification: PASSED (%lu primes match expected)\n", (unsigned long)count);
        } else {
            LOG_INFO("Verification: FAILED (Expected %lu, got %lu)\n", 
                     (unsigned long)EXPECTED_PRIMES_30M, (unsigned long)count);
            return 1;
        }
    } else {
        LOG_INFO("Verification: SKIPPED (Custom limit)\n");
    }
    LOG_INFO("====================================================\n");
#endif

    return 0;
}
