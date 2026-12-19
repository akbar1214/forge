#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef void (*Kernel)(const uint8_t *, uint32_t *, size_t, uint8_t);
#define DECL(arm) \
    void arm##_threshold32(const uint8_t *, uint32_t *, size_t, uint8_t); \
    void arm##_wide_threshold32(const uint8_t *, uint32_t *, size_t, uint8_t);
DECL(llvm)
DECL(main)
DECL(patch)
static const Kernel fn[2][4] = {
    {patch_threshold32, llvm_threshold32, main_threshold32, llvm_threshold32},
    {patch_wide_threshold32, llvm_wide_threshold32, main_wide_threshold32, llvm_wide_threshold32},
};
static uint32_t seed = 0xad39a798;
static uint8_t next_byte(void) {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return (uint8_t)seed;
}
static uint32_t oracle(const uint8_t *src, uint8_t t) {
    uint32_t m = 0;
    for (unsigned i = 0; i < 32; ++i)
        m |= (uint32_t)(src[i] > t) << i;
    return m;
}
static void check(void) {
    uint8_t input[32*129+8];
    uint32_t output[129+2];
    const uint32_t sentinel = UINT32_C(0x7aeabee5);
    for (unsigned i = 0; i < sizeof(input); ++i)
        input[i] = next_byte();
    const uint8_t thresholds[] = {0,1,63,127,128,254,255};
    for (int k = 0; k < 2; ++k) {
        for (int arm = 0; arm < 3; ++arm) {
            for (unsigned skew = 0; skew <= 5; skew += 5) {
                for (size_t n = 0; n <= 129; ++n) {
                    for (size_t ti = 0; ti < sizeof(thresholds); ++ti) {
                        const uint8_t t = thresholds[ti];
                        for (size_t j = 0; j < sizeof(output)/sizeof(output[0]); ++j)
                            output[j] = sentinel;
                        fn[k][arm](input + skew, output + 1, n, t);
                        for (size_t j = 0; j < n; ++j)
                            if (output[j+1] != oracle(input + skew + 32*j, t))
                                abort();
                        if (output[0] != sentinel || output[n+1] != sentinel)
                            abort();
                    }
                }
            }
            for (unsigned i = 0; i < 32; ++i) {
                uint8_t lane[32] = {0};
                lane[i] = 255;
                fn[k][arm](lane, output, 1, 127);
                if (output[0] != (UINT32_C(1) << i))
                    abort();
            }
        }
    }
    puts("# PASS: scalar mask, each single lane, random inputs, offsets, canaries and zero length");
}
static uint64_t now(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t))
        abort();
    return UINT64_C(1000000000) * (uint64_t)t.tv_sec + (uint64_t)t.tv_nsec;
}
int main(void) {
    check();
    const size_t count = 262144;
    uint8_t *input = malloc(32*count);
    uint32_t *output = malloc(sizeof(*output)*count);
    if (!input || !output)
        abort();
    for (size_t j = 0; j < 32*count; ++j)
        input[j] = next_byte();
    static const size_t sizes[] = {1,8,64,256,1024,8192,65536,262144};
    static const int order[4][4] = {{0,2,3,1},{1,3,2,0},{2,1,0,3},{3,0,1,2}};
    static const char *name[] = {"forge_patch","llvm","forge_main","llvm_AA"};
    puts("kernel,tiles,pixels,round,position,backend,ns_per_call,checksum");
    for (int k = 0; k < 2; ++k) {
        for (size_t i = 0; i < sizeof(sizes)/sizeof(sizes[0]); ++i) {
            size_t n = sizes[i];
            size_t reps = 1048576 / n;
            for (int round = 0; round < 20; ++round) {
                for (int pos = 0; pos < 4; ++pos) {
                    const int arm = order[round%4][pos];
                    Kernel run = fn[k][arm];
                    for (unsigned j = 0; j < 4; ++j)
                        run(input, output, n, 128);
                    uint64_t start = now();
                    for (size_t j = 0; j < reps; ++j)
                        run(input, output, n, 128);
                    uint64_t elapsed = now() - start;
                    uint32_t checksum = 0;
                    for (size_t j = 0; j < n; ++j)
                        checksum ^= output[j];
                    printf("%s,%zu,%zu,%d,%d,%s,%.4f,%u\n", k?"wide":"two", n, 32*n, round, pos,
                           name[arm], (double)elapsed / (double)reps, checksum);
                }
            }
        }
    }
    free(output);
    free(input);
}
