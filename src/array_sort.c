#include "common/benchmark_common.h"

#define DEFAULT_ELEMENTS 2000000ULL
#define INSERTION_SORT_THRESHOLD 16

static inline void swap_u64(uint64_t *a, uint64_t *b) {
    uint64_t tmp = *a;
    *a = *b;
    *b = tmp;
}

// Insertion Sort for small partitions
static void insertion_sort(uint64_t *arr, size_t n) {
    for (size_t i = 1; i < n; i++) {
        uint64_t key = arr[i];
        size_t j = i;
        while (j > 0 && arr[j - 1] > key) {
            arr[j] = arr[j - 1];
            j--;
        }
        arr[j] = key;
    }
}

// Sift-down for Heapsort fallback
static void heap_sift_down(uint64_t *arr, size_t start, size_t count) {
    size_t root = start;
    while (root * 2 + 1 < count) {
        size_t child = root * 2 + 1;
        if (child + 1 < count && arr[child] < arr[child + 1]) {
            child++;
        }
        if (arr[root] < arr[child]) {
            swap_u64(&arr[root], &arr[child]);
            root = child;
        } else {
            return;
        }
    }
}

// Standard Heapsort
static void heapsort_u64(uint64_t *arr, size_t n) {
    if (n <= 1) return;
    for (ssize_t i = (n / 2) - 1; i >= 0; i--) {
        heap_sift_down(arr, (size_t)i, n);
    }
    for (size_t i = n - 1; i > 0; i--) {
        swap_u64(&arr[0], &arr[i]);
        heap_sift_down(arr, 0, i);
    }
}

// Median-of-three pivot selection
static size_t median_of_three(uint64_t *arr, size_t a, size_t b, size_t c) {
    if (arr[a] < arr[b]) {
        if (arr[b] < arr[c]) return b;
        return (arr[a] < arr[c]) ? c : a;
    } else {
        if (arr[a] < arr[c]) return a;
        return (arr[b] < arr[c]) ? c : b;
    }
}

// Introsort (QuickSort + HeapSort + InsertionSort)
static void introsort_impl(uint64_t *arr, size_t n, int max_depth) {
    while (n > INSERTION_SORT_THRESHOLD) {
        if (max_depth == 0) {
            heapsort_u64(arr, n);
            return;
        }
        max_depth--;

        // Median-of-three pivot
        size_t mid = n / 2;
        size_t p_idx = median_of_three(arr, 0, mid, n - 1);
        swap_u64(&arr[p_idx], &arr[n - 1]);
        uint64_t pivot = arr[n - 1];

        // Partition
        size_t i = 0;
        for (size_t j = 0; j < n - 1; j++) {
            if (arr[j] <= pivot) {
                swap_u64(&arr[i], &arr[j]);
                i++;
            }
        }
        swap_u64(&arr[i], &arr[n - 1]);

        // Recurse on smaller half, loop on larger half (tail-call elimination)
        if (i < n - i - 1) {
            introsort_impl(arr, i, max_depth);
            arr += (i + 1);
            n -= (i + 1);
        } else {
            introsort_impl(arr + (i + 1), n - (i + 1), max_depth);
            n = i;
        }
    }
    insertion_sort(arr, n);
}

void introsort(uint64_t *arr, size_t n) {
    if (n <= 1) return;
    int max_depth = 0;
    for (size_t temp = n; temp > 1; temp >>= 1) {
        max_depth++;
    }
    max_depth *= 2; // 2 * floor(log2(n))
    introsort_impl(arr, n, max_depth);
}

int main(int argc, char **argv) {
    size_t num_elements = DEFAULT_ELEMENTS;
    if (argc > 1) {
        num_elements = strtoull(argv[1], NULL, 10);
        if (num_elements == 0) num_elements = DEFAULT_ELEMENTS;
    }

    uint64_t *arr = (uint64_t*)benchmark_aligned_alloc(64, num_elements * sizeof(uint64_t));
    if (!arr) {
        perror("Allocation failed");
        exit(1);
    }

    // Deterministic random generation
    prng_state_t rng;
    prng_seed(&rng, 0x123456789ABCDEF0ULL);
    uint64_t original_xor_sum = 0;
    for (size_t i = 0; i < num_elements; i++) {
        arr[i] = prng_next(&rng);
        original_xor_sum ^= arr[i];
    }

    LOG_INFO("====================================================\n");
    LOG_INFO("Benchmark: Array Sort (Introsort = Quick + Heap + Insertion)\n");
    LOG_INFO("Elements : %lu uint64_t values\n", (unsigned long)num_elements);
    LOG_INFO("Footprint: %.2f MB\n", (num_elements * sizeof(uint64_t)) / (1024.0 * 1024.0));
    LOG_INFO("----------------------------------------------------\n");

#ifdef VERBOSE
    double t0 = benchmark_get_time();
#endif
    introsort(arr, num_elements);
#ifdef VERBOSE
    double t1 = benchmark_get_time();
#endif

    DO_NOT_OPTIMIZE(arr[0]);
    DO_NOT_OPTIMIZE(arr[num_elements / 2]);
    DO_NOT_OPTIMIZE(arr[num_elements - 1]);

    // Validation: Check monotonic ordering and XOR checksum conservation
    bool is_sorted = true;
    uint64_t sorted_xor_sum = arr[0];
    for (size_t i = 1; i < num_elements; i++) {
        sorted_xor_sum ^= arr[i];
        if (arr[i - 1] > arr[i]) {
            is_sorted = false;
            break;
        }
    }

    bool valid = is_sorted && (sorted_xor_sum == original_xor_sum);

#ifdef VERBOSE
    LOG_INFO("Elapsed Time    : %.6f seconds\n", t1 - t0);
    LOG_INFO("Sort Throughput : %.2f MElements/s\n", (num_elements * 1e-6) / (t1 - t0));
    LOG_INFO("Sorted Check    : %s\n", is_sorted ? "PASS" : "FAIL");
    LOG_INFO("Checksum Match  : %s\n", (sorted_xor_sum == original_xor_sum) ? "PASS" : "FAIL");
    LOG_INFO("Verification    : %s\n", valid ? "PASSED" : "FAILED");
    LOG_INFO("====================================================\n");
#endif

    free(arr);
    return valid ? 0 : 1;
}
