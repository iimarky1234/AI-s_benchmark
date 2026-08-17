#include "common/benchmark_common.h"

#define DEFAULT_BUFFER_SIZE (16 * 1024 * 1024) // 16 MB
#define HASH_LOG 14
#define HASH_SIZE (1 << HASH_LOG) // 16384 entries
#define MIN_MATCH 4

static inline uint32_t read32(const void *ptr) {
    uint32_t val;
    memcpy(&val, ptr, sizeof(uint32_t));
    return val;
}

static inline uint32_t hash4(uint32_t val) {
    return (val * 2654435761U) >> (32 - HASH_LOG);
}

// LZ4-style streaming compressor
size_t lz4_compress_block(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_cap) {
    const uint8_t *ip = src;
    const uint8_t *const ip_end = src + src_len;
    const uint8_t *const mflimit = ip_end - 12;
    const uint8_t *anchor = ip;

    uint8_t *op = dst;
    const uint8_t *const op_end = dst + dst_cap;

    const uint8_t *hash_table[HASH_SIZE];
    memset(hash_table, 0, sizeof(hash_table));

    if (src_len < 16) {
        // Too small to compress
        if (op + src_len > op_end) return 0;
        memcpy(op, src, src_len);
        return src_len;
    }

    while (ip < mflimit) {
        uint32_t h = hash4(read32(ip));
        const uint8_t *ref = hash_table[h];
        hash_table[h] = ip;

        // Check for 4-byte match within 64KB distance
        if (ref != NULL && (ip - ref) < 65535 && read32(ref) == read32(ip)) {
            // Found a match
            size_t lit_len = ip - anchor;
            const uint8_t *match_start = ip;

            // Extend match forward
            ip += MIN_MATCH;
            ref += MIN_MATCH;
            while (ip < ip_end && *ip == *ref) {
                ip++;
                ref++;
            }
            size_t match_len = ip - match_start;

            // Encode literal length and match length token
            uint8_t *token = op++;
            if (op >= op_end) return 0;

            uint8_t token_val = 0;
            if (lit_len >= 15) {
                token_val |= (15 << 4);
                size_t l = lit_len - 15;
                while (l >= 255) {
                    if (op >= op_end) return 0;
                    *op++ = 255;
                    l -= 255;
                }
                if (op >= op_end) return 0;
                *op++ = (uint8_t)l;
            } else {
                token_val |= (uint8_t)(lit_len << 4);
            }

            // Copy literals
            if (op + lit_len > op_end) return 0;
            memcpy(op, anchor, lit_len);
            op += lit_len;

            // Write 16-bit match offset
            uint16_t offset = (uint16_t)(match_start - (ref - match_len));
            if (op + 2 > op_end) return 0;
            op[0] = (uint8_t)offset;
            op[1] = (uint8_t)(offset >> 8);
            op += 2;

            // Encode match length
            size_t m = match_len - MIN_MATCH;
            if (m >= 15) {
                token_val |= 15;
                m -= 15;
                while (m >= 255) {
                    if (op >= op_end) return 0;
                    *op++ = 255;
                    m -= 255;
                }
                if (op >= op_end) return 0;
                *op++ = (uint8_t)m;
            } else {
                token_val |= (uint8_t)(m);
            }
            *token = token_val;

            anchor = ip;
        } else {
            ip++;
        }
    }

    // Copy remaining literals
    size_t last_lits = ip_end - anchor;
    if (op + last_lits + 5 > op_end) return 0;

    uint8_t *token = op++;
    if (last_lits >= 15) {
        *token = 15 << 4;
        size_t l = last_lits - 15;
        while (l >= 255) {
            *op++ = 255;
            l -= 255;
        }
        *op++ = (uint8_t)l;
    } else {
        *token = (uint8_t)(last_lits << 4);
    }
    memcpy(op, anchor, last_lits);
    op += last_lits;

    return (size_t)(op - dst);
}

// Simple LZ4 Decompressor for Validation
size_t lz4_decompress_block(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_cap) {
    const uint8_t *ip = src;
    const uint8_t *const ip_end = src + src_len;
    uint8_t *op = dst;
    const uint8_t *const op_end = dst + dst_cap;

    while (ip < ip_end) {
        uint8_t token = *ip++;
        size_t lit_len = token >> 4;

        if (lit_len == 15) {
            uint8_t s;
            do {
                if (ip >= ip_end) return 0;
                s = *ip++;
                lit_len += s;
            } while (s == 255);
        }

        if (op + lit_len > op_end || ip + lit_len > ip_end) return 0;
        memcpy(op, ip, lit_len);
        op += lit_len;
        ip += lit_len;

        if (ip >= ip_end) break; // Reached end of block

        // Read offset
        if (ip + 2 > ip_end) return 0;
        uint16_t offset = (uint16_t)ip[0] | ((uint16_t)ip[1] << 8);
        ip += 2;
        if (offset == 0) return 0;

        size_t match_len = (token & 0x0F) + MIN_MATCH;
        if ((token & 0x0F) == 15) {
            uint8_t s;
            do {
                if (ip >= ip_end) return 0;
                s = *ip++;
                match_len += s;
            } while (s == 255);
        }

        if (op + match_len > op_end) return 0;
        const uint8_t *ref = op - offset;
        if (ref < dst) return 0;

        for (size_t i = 0; i < match_len; i++) {
            *op++ = *ref++;
        }
    }

    return (size_t)(op - dst);
}

int main(int argc, char **argv) {
    size_t data_size = DEFAULT_BUFFER_SIZE;
    if (argc > 1) {
        data_size = strtoull(argv[1], NULL, 10);
        if (data_size == 0) data_size = DEFAULT_BUFFER_SIZE;
    }

    uint8_t *input_data = (uint8_t*)malloc(data_size);
    size_t max_comp_size = data_size + (data_size / 8) + 65536;
    uint8_t *comp_data = (uint8_t*)malloc(max_comp_size);
    uint8_t *decomp_data = (uint8_t*)malloc(data_size);

    if (!input_data || !comp_data || !decomp_data) {
        perror("Allocation failed");
        exit(1);
    }

    // Generate semi-compressible synthetic data with patterns
    prng_state_t rng;
    prng_seed(&rng, 0xCAFEBABE12345678ULL);
    for (size_t i = 0; i < data_size; ) {
        uint32_t pattern = (uint32_t)prng_next(&rng);
        size_t run_len = 16 + (prng_next(&rng) % 64);
        for (size_t j = 0; j < run_len && i < data_size; j++, i++) {
            input_data[i] = (uint8_t)((pattern >> ((j % 4) * 8)) & 0xFF);
        }
    }

    LOG_INFO("====================================================\n");
    LOG_INFO("Benchmark: LZ4 Stream Compression (Hash-Table Match)\n");
    LOG_INFO("Input Size    : %.2f MB (%lu bytes)\n", (double)data_size / (1024.0 * 1024.0), (unsigned long)data_size);
    LOG_INFO("----------------------------------------------------\n");

#ifdef VERBOSE
    double t0 = benchmark_get_time();
#endif
    size_t comp_size = lz4_compress_block(input_data, data_size, comp_data, max_comp_size);
#ifdef VERBOSE
    double t1 = benchmark_get_time();
#endif

    DO_NOT_OPTIMIZE(comp_data[0]);
    DO_NOT_OPTIMIZE(comp_size);

    // Validation: Decompress and compare
    size_t decomp_size = lz4_decompress_block(comp_data, comp_size, decomp_data, data_size);
    bool valid = (decomp_size == data_size) && (memcmp(input_data, decomp_data, data_size) == 0);

#ifdef VERBOSE
    double speed_mbs = ((double)data_size / (1024.0 * 1024.0)) / (t1 - t0);
    double comp_ratio = (double)comp_size / (double)data_size * 100.0;

    LOG_INFO("Elapsed Time    : %.6f seconds\n", t1 - t0);
    LOG_INFO("Compressed Size : %.2f MB (%lu bytes)\n", (double)comp_size / (1024.0 * 1024.0), (unsigned long)comp_size);
    LOG_INFO("Compress Ratio  : %.2f %%\n", comp_ratio);
    LOG_INFO("Compression Rate: %.2f MB/s\n", speed_mbs);
    LOG_INFO("Roundtrip Match : %s\n", valid ? "MATCH" : "MISMATCH");
    LOG_INFO("Verification    : %s\n", valid ? "PASSED" : "FAILED");
    LOG_INFO("====================================================\n");
#endif

    free(input_data);
    free(comp_data);
    free(decomp_data);
    return valid ? 0 : 1;
}
