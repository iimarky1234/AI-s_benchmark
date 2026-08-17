#include "common/benchmark_common.h"

#define DEFAULT_N (1 << 19) // 524,288 complex samples
#define PI 3.14159265358979323846

// In-place Bit-Reversal Permutation
static void bit_reverse_permutation(double *real, double *imag, size_t n) {
    size_t j = 0;
    for (size_t i = 0; i < n - 1; i++) {
        if (i < j) {
            double temp_r = real[i];
            double temp_i = imag[i];
            real[i] = real[j];
            imag[i] = imag[j];
            real[j] = temp_r;
            imag[j] = temp_i;
        }
        size_t k = n / 2;
        while (k <= j) {
            j -= k;
            k /= 2;
        }
        j += k;
    }
}

// In-place Radix-2 Cooley-Tukey FFT
void fft_radix2(double *real, double *imag, size_t n) {
    bit_reverse_permutation(real, imag, n);

    // Cooley-Tukey decimation-in-time
    for (size_t len = 2; len <= n; len <<= 1) {
        double angle = -2.0 * PI / (double)len;
        double wlen_r = cos(angle);
        double wlen_i = sin(angle);

        size_t half_len = len >> 1;

        for (size_t i = 0; i < n; i += len) {
            double w_r = 1.0;
            double w_i = 0.0;

            for (size_t j = 0; j < half_len; j++) {
                size_t u_idx = i + j;
                size_t v_idx = i + j + half_len;

                double u_r = real[u_idx];
                double u_i = imag[u_idx];

                // Complex multiplication: (w_r + j*w_i) * (real[v] + j*imag[v])
                double v_r = real[v_idx] * w_r - imag[v_idx] * w_i;
                double v_i = real[v_idx] * w_i + imag[v_idx] * w_r;

                // Butterfly operations
                real[u_idx] = u_r + v_r;
                imag[u_idx] = u_i + v_i;
                real[v_idx] = u_r - v_r;
                imag[v_idx] = u_i - v_i;

                // Update twiddle factor
                double next_w_r = w_r * wlen_r - w_i * wlen_i;
                double next_w_i = w_r * wlen_i + w_i * wlen_r;
                w_r = next_w_r;
                w_i = next_w_i;
            }
        }
    }
}

int main(int argc, char **argv) {
    size_t n = DEFAULT_N;
    if (argc > 1) {
        n = strtoull(argv[1], NULL, 10);
        // Ensure power of 2
        size_t p = 1;
        while (p < n) p <<= 1;
        n = p;
        if (n == 0) n = DEFAULT_N;
    }

    double *real = (double*)benchmark_aligned_alloc(64, n * sizeof(double));
    double *imag = (double*)benchmark_aligned_alloc(64, n * sizeof(double));

    if (!real || !imag) {
        perror("Allocation failed");
        exit(1);
    }

    // Deterministic complex input initialization (multi-tone sine wave)
    double input_energy = 0.0;
    for (size_t i = 0; i < n; i++) {
        real[i] = sin(2.0 * PI * 50.0 * (double)i / (double)n) + 
                  0.5 * cos(2.0 * PI * 120.0 * (double)i / (double)n);
        imag[i] = 0.0;
        input_energy += real[i] * real[i];
    }

    LOG_INFO("====================================================\n");
    LOG_INFO("Benchmark: Fast Fourier Transform (Radix-2 Cooley-Tukey)\n");
    LOG_INFO("Sample Count : %lu complex double pairs (2^%d)\n", (unsigned long)n, (int)(log2((double)n) + 0.5));
    LOG_INFO("Memory Size  : %.2f MB\n", (2.0 * n * sizeof(double)) / (1024.0 * 1024.0));
    LOG_INFO("----------------------------------------------------\n");

#ifdef VERBOSE
    double t0 = benchmark_get_time();
#endif
    fft_radix2(real, imag, n);
#ifdef VERBOSE
    double t1 = benchmark_get_time();
#endif

    DO_NOT_OPTIMIZE(real[0]);
    DO_NOT_OPTIMIZE(imag[0]);
    DO_NOT_OPTIMIZE(real[n - 1]);

    // Validation: Parseval's Theorem Energy Conservation: sum(|x|^2) == (1/N) * sum(|X|^2)
    double output_energy = 0.0;
    for (size_t i = 0; i < n; i++) {
        output_energy += (real[i] * real[i] + imag[i] * imag[i]);
    }
    output_energy /= (double)n;

    double energy_error = fabs(output_energy - input_energy) / input_energy;
    bool valid = (energy_error < 1e-4);

#ifdef VERBOSE
    double total_flops = 5.0 * (double)n * log2((double)n);
    double gflops = (total_flops * 1e-9) / (t1 - t0);

    LOG_INFO("Elapsed Time    : %.6f seconds\n", t1 - t0);
    LOG_INFO("FFT Throughput  : %.3f GFLOPS\n", gflops);
    LOG_INFO("Input Energy    : %.6f\n", input_energy);
    LOG_INFO("Output Energy   : %.6f\n", output_energy);
    LOG_INFO("Energy Error    : %.2e %%\n", energy_error * 100.0);
    LOG_INFO("Parseval Check  : %s\n", valid ? "PASS" : "FAIL");
    LOG_INFO("Verification    : %s\n", valid ? "PASSED" : "FAILED");
    LOG_INFO("====================================================\n");
#endif

    free(real);
    free(imag);
    return valid ? 0 : 1;
}
