# ==============================================================================
# Makefile for 7-Benchmark Microarchitectural Suite
#
# Compiler Optimization: Level 0 (-O0)
# Supports:
#   - make all      : Builds both silent and verbose variants
#   - make silent   : Builds silent benchmarking binaries (../bin/silent/)
#   - make verbose  : Builds verbose validation binaries (../bin/verbose/)
#   - make clean    : Removes all built binaries
#
# Cross-compilation for ARM:
#   make CC=aarch64-linux-gnu-gcc ARCH_DIR=arm all
# ==============================================================================

CC ?= gcc
OPT_LEVEL ?= -O0
CFLAGS ?= $(OPT_LEVEL) -std=c11 -Wall -Wextra -D_POSIX_C_SOURCE=200809L -D_GNU_SOURCE
LDFLAGS ?= -lm

# Destination directories
BIN_BASE ?= ../bin
SILENT_DIR := $(BIN_BASE)/silent
VERBOSE_DIR := $(BIN_BASE)/verbose

# Benchmark source files
SRCS := prime_sieve.c matrix_multiply.c mandelbrot.c array_sort.c sha256.c lz4_compress.c fft.c
BENCHMARKS := $(SRCS:.c=)

# Target binary lists
SILENT_BINS := $(addprefix $(SILENT_DIR)/, $(BENCHMARKS))
VERBOSE_BINS := $(addprefix $(VERBOSE_DIR)/, $(BENCHMARKS))

.PHONY: all silent verbose clean dirs

all: dirs silent verbose

dirs:
	@mkdir -p $(SILENT_DIR) $(VERBOSE_DIR)

silent: dirs $(SILENT_BINS)

verbose: dirs $(VERBOSE_BINS)

# Rule for building silent (benchmarking) binaries
$(SILENT_DIR)/%: %.c common/benchmark_common.h
	@echo "  [CC -O0 (Silent)]  $@"
	@$(CC) $(CFLAGS) $< $(LDFLAGS) -o $@

# Rule for building verbose (result logging) binaries
$(VERBOSE_DIR)/%: %.c common/benchmark_common.h
	@echo "  [CC -O0 (Verbose)] $@"
	@$(CC) $(CFLAGS) -DVERBOSE $< $(LDFLAGS) -o $@

clean:
	@echo "  [CLEAN] Removing benchmark binaries..."
	@rm -rf $(SILENT_DIR) $(VERBOSE_DIR)
	@echo "  [CLEAN] Done."
