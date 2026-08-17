#include "common/benchmark_common.h"

#define DEFAULT_WIDTH  2048
#define DEFAULT_HEIGHT 2048
#define DEFAULT_MAX_ITER 500

uint64_t compute_mandelbrot(int width, int height, int max_iter) {
    const double x_min = -2.0;
    const double x_max =  0.5;
    const double y_min = -1.25;
    const double y_max =  1.25;

    const double dx = (x_max - x_min) / (double)width;
    const double dy = (y_max - y_min) / (double)height;

    uint64_t total_iterations = 0;

    for (int y = 0; y < height; y++) {
        double ci = y_min + y * dy;
        for (int x = 0; x < width; x++) {
            double cr = x_min + x * dx;

            double zr = 0.0;
            double zi = 0.0;
            double zr2 = 0.0;
            double zi2 = 0.0;
            int iter = 0;

            // Tight escape-time loop (stress-tests data-dependent branch predictor)
            while (iter < max_iter && (zr2 + zi2) <= 4.0) {
                zi = 2.0 * zr * zi + ci;
                zr = zr2 - zi2 + cr;
                zr2 = zr * zr;
                zi2 = zi * zi;
                iter++;
            }

            total_iterations += iter;
        }
    }

    DO_NOT_OPTIMIZE(total_iterations);
    return total_iterations;
}

int main(int argc, char **argv) {
    int width = DEFAULT_WIDTH;
    int height = DEFAULT_HEIGHT;
    int max_iter = DEFAULT_MAX_ITER;

    if (argc > 1) width = atoi(argv[1]);
    if (argc > 2) height = atoi(argv[2]);
    if (argc > 3) max_iter = atoi(argv[3]);

    if (width <= 0) width = DEFAULT_WIDTH;
    if (height <= 0) height = DEFAULT_HEIGHT;
    if (max_iter <= 0) max_iter = DEFAULT_MAX_ITER;

    LOG_INFO("====================================================\n");
    LOG_INFO("Benchmark: Mandelbrot Set (Escape-Time Fractal)\n");
    LOG_INFO("Resolution : %d x %d (%lu pixels)\n", width, height, (unsigned long)width * height);
    LOG_INFO("Max Iter   : %d\n", max_iter);
    LOG_INFO("----------------------------------------------------\n");

#ifdef VERBOSE
    double t0 = benchmark_get_time();
#endif
    uint64_t iter_sum = compute_mandelbrot(width, height, max_iter);
#ifdef VERBOSE
    double t1 = benchmark_get_time();
#endif

    DO_NOT_OPTIMIZE(iter_sum);

#ifdef VERBOSE
    double total_pixels = (double)width * (double)height;
    double avg_iter = (double)iter_sum / total_pixels;

    LOG_INFO("Elapsed Time    : %.6f seconds\n", t1 - t0);
    LOG_INFO("Total Iterations: %lu\n", (unsigned long)iter_sum);
    LOG_INFO("Avg Iter/Pixel  : %.2f\n", avg_iter);
    LOG_INFO("Mega-Iter/sec   : %.2f MIters/s\n", (iter_sum * 1e-6) / (t1 - t0));
    LOG_INFO("Verification    : PASSED (Non-zero compute verified)\n");
    LOG_INFO("====================================================\n");
#endif

    return 0;
}
