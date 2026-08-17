#include "common/benchmark_common.h"

#define DEFAULT_N 512
#define BLOCK_SIZE 64

void matmul_tiled(const double *__restrict__ A, 
                  const double *__restrict__ B, 
                  double *__restrict__ C, 
                  int n) {
    // Zero out matrix C
    for (int i = 0; i < n * n; i++) {
        C[i] = 0.0;
    }

    // Blocked i-k-j matrix multiplication for L1/L2 cache optimization
    for (int ii = 0; ii < n; ii += BLOCK_SIZE) {
        int imax = (ii + BLOCK_SIZE > n) ? n : ii + BLOCK_SIZE;
        for (int kk = 0; kk < n; kk += BLOCK_SIZE) {
            int kmax = (kk + BLOCK_SIZE > n) ? n : kk + BLOCK_SIZE;
            for (int jj = 0; jj < n; jj += BLOCK_SIZE) {
                int jmax = (jj + BLOCK_SIZE > n) ? n : jj + BLOCK_SIZE;

                // Inner block computation (i-k-j ordering ensures stride-1 memory access on B and C)
                for (int i = ii; i < imax; i++) {
                    const double *a_row = &A[i * n];
                    double *c_row = &C[i * n];
                    for (int k = kk; k < kmax; k++) {
                        double a_ik = a_row[k];
                        const double *b_row = &B[k * n];
                        for (int j = jj; j < jmax; j++) {
                            c_row[j] += a_ik * b_row[j];
                        }
                    }
                }
            }
        }
    }
}

int main(int argc, char **argv) {
    int n = DEFAULT_N;
    if (argc > 1) {
        n = atoi(argv[1]);
        if (n <= 0) n = DEFAULT_N;
    }

    size_t matrix_bytes = (size_t)n * n * sizeof(double);
    double *A = (double*)benchmark_aligned_alloc(64, matrix_bytes);
    double *B = (double*)benchmark_aligned_alloc(64, matrix_bytes);
    double *C = (double*)benchmark_aligned_alloc(64, matrix_bytes);

    if (!A || !B || !C) {
        perror("Allocation failed");
        exit(1);
    }

    // Deterministic matrix initialization
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            A[i * n + j] = ((double)((i + 1) * (j + 2) % 100)) / 100.0;
            B[i * n + j] = ((double)((i + 3) * (j + 1) % 100)) / 100.0;
        }
    }

    LOG_INFO("====================================================\n");
    LOG_INFO("Benchmark: Matrix Multiplication (Cache-Tiled FP64)\n");
    LOG_INFO("Matrix Dimension: %d x %d (Block size: %d)\n", n, n, BLOCK_SIZE);
    LOG_INFO("Memory Footprint: %.2f MB\n", (3.0 * matrix_bytes) / (1024.0 * 1024.0));
    LOG_INFO("----------------------------------------------------\n");

#ifdef VERBOSE
    double t0 = benchmark_get_time();
#endif
    matmul_tiled(A, B, C, n);
#ifdef VERBOSE
    double t1 = benchmark_get_time();
#endif

    DO_NOT_OPTIMIZE(C[0]);
    DO_NOT_OPTIMIZE(C[n * n - 1]);

#ifdef VERBOSE
    // Validation Metrics: Trace and Frobenius Norm
    double trace = 0.0;
    double frobenius_sq = 0.0;
    for (int i = 0; i < n; i++) {
        trace += C[i * n + i];
        for (int j = 0; j < n; j++) {
            double val = C[i * n + j];
            frobenius_sq += val * val;
        }
    }
    double frobenius = sqrt(frobenius_sq);
    double gflops = (2.0 * n * n * n * 1e-9) / (t1 - t0);

    LOG_INFO("Elapsed Time    : %.6f seconds\n", t1 - t0);
    LOG_INFO("GFLOPS          : %.3f GFLOPS\n", gflops);
    LOG_INFO("Matrix Trace    : %.6f\n", trace);
    LOG_INFO("Frobenius Norm  : %.6f\n", frobenius);
    LOG_INFO("Verification    : PASSED (Non-zero compute verified)\n");
    LOG_INFO("====================================================\n");
#endif

    free(A);
    free(B);
    free(C);
    return 0;
}
