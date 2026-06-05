/* Ask glibc for clock_gettime/CLOCK_MONOTONIC under -std=c11. Must come before
 * any system header. */
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 199309L
#endif

/*
 * Test and timing harness for the matmul exercise.
 *
 * Usage:
 *   ./matmul                 run every case, time it, check the answer
 *   ./matmul -i N            same, but do N timed repeats per case
 *   ./matmul <size>          time a single size x size multiply (no check)
 *   ./matmul <size> -i N     ... with N repeats
 *   ./matmul gen             regenerate the reference files
 *
 * Inputs are built from a fixed seed, so the matrices are always the same.
 * The expected answers live in tests/ as a hash plus a checksum, so there's
 * no large data to store and no worked solution in the repo.
 *
 * The matrix entries are small integers, which means the exact product fits
 * in a double no matter what order you sum the terms. So a blocked or
 * vectorised version gives the same answer as the plain triple loop, and the
 * check still passes.
 *
 * Repeats (-i): the matrix is allocated once and multiplied N times. Use this
 * to get a longer, steadier measurement without using any more memory.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <inttypes.h>
#include <math.h>

#include "matmul.h"
#include "timer.h"

/*
 * The test cases. Sizes are square (M = N = K). Memory is 3 * n * n doubles,
 * which is about 24 MB at n = 1024 and 96 MB at n = 2048. The default repeat
 * count is larger for the small sizes, where a single run is too quick to
 * time well; the 2048 case is the heaviest and runs once.
 *
 * Add rows here and run `make gen` (with a working matmul in place) to extend
 * the suite.
 */
typedef struct {
    int      n;            /* matrix dimension */
    uint32_t seed;         /* input seed */
    int      iters;        /* default number of timed repeats */
} TestCase;

static const TestCase CASES[] = {
    {  256, 12345u, 20 },
    {  512, 23456u,  5 },
    { 1024, 34567u,  1 },
    { 2048, 45678u,  1 },
};
static const int NUM_CASES = (int)(sizeof(CASES) / sizeof(CASES[0]));

#define REF_DIR "tests"

/* xorshift32 PRNG: small, fast, and gives the same inputs every run. */
static uint32_t xorshift32(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

/* Small integer entries in [-4, 4]. */
static void fill_random(double *m, size_t count, uint32_t *state)
{
    for (size_t i = 0; i < count; i++)
        m[i] = (double)((int)(xorshift32(state) % 9) - 4);
}

/*
 * Fingerprint the result. The hash is what we actually compare; the checksum
 * is just a readable number to print when something goes wrong.
 */
static uint64_t hash_result(const double *C, size_t count, double *checksum_out)
{
    uint64_t h   = 1469598103934665603ULL; /* FNV-1a offset basis */
    double   sum = 0.0;
    for (size_t i = 0; i < count; i++) {
        sum += C[i];
        uint64_t u = (uint64_t)(int64_t)llround(C[i]);
        for (int b = 0; b < 8; b++) {
            h ^= (u >> (b * 8)) & 0xffu;
            h *= 1099511628211ULL;          /* FNV-1a prime */
        }
    }
    *checksum_out = sum;
    return h;
}

static void ref_path(char *buf, size_t buflen, int n)
{
    snprintf(buf, buflen, "%s/ref_%d.txt", REF_DIR, n);
}

static int read_ref(int n, uint64_t *hash_out, double *checksum_out)
{
    char path[256];
    ref_path(path, sizeof(path), n);
    FILE *f = fopen(path, "r");
    if (!f) return 0;

    int got_hash = 0, got_sum = 0;
    char key[64];
    while (fscanf(f, "%63s", key) == 1) {
        if (strcmp(key, "hash") == 0)
            got_hash = (fscanf(f, "%" SCNx64, hash_out) == 1);
        else if (strcmp(key, "checksum") == 0)
            got_sum = (fscanf(f, "%lf", checksum_out) == 1);
        else if (fscanf(f, "%*s") < 0)   /* skip values of keys we don't use */
            break;
    }
    fclose(f);
    return got_hash && got_sum;
}

static int write_ref(int n, uint32_t seed, uint64_t hash, double checksum)
{
    char path[256];
    ref_path(path, sizeof(path), n);
    FILE *f = fopen(path, "w");
    if (!f) {
        fprintf(stderr, "cannot write %s (does the %s/ directory exist?)\n",
                path, REF_DIR);
        return 0;
    }
    fprintf(f, "n %d\n", n);
    fprintf(f, "seed 0x%08X\n", seed);
    fprintf(f, "checksum %.0f\n", checksum);
    fprintf(f, "hash 0x%016" PRIx64 "\n", hash);
    fclose(f);
    return 1;
}

/*
 * Build the inputs once, multiply `iters` times, and report the time per
 * multiply. C is re-zeroed before each repeat, and that zeroing is not timed.
 * Returns 0 on success, -1 if the matrices don't fit in memory.
 */
static int run_case(int n, uint32_t seed, int iters,
                    double *time_per_iter, uint64_t *hash_out, double *checksum_out)
{
    size_t  count = (size_t)n * (size_t)n;
    double *A = malloc(count * sizeof(double));
    double *B = malloc(count * sizeof(double));
    double *C = malloc(count * sizeof(double));
    if (!A || !B || !C) {
        free(A); free(B); free(C);
        return -1;
    }

    uint32_t state = seed;
    fill_random(A, count, &state);
    fill_random(B, count, &state);

    double total = 0.0;
    for (int it = 0; it < iters; it++) {
        memset(C, 0, count * sizeof(double));
        double t0 = wall_time();
        matmul(A, B, C, n, n, n);
        total += wall_time() - t0;
    }

    *time_per_iter = total / iters;
    *hash_out = hash_result(C, count, checksum_out);

    free(A); free(B); free(C);
    return 0;
}

static double gflops_of(int n, double seconds)
{
    if (seconds <= 0.0) return 0.0;
    return (2.0 * n * n * (double)n) / seconds / 1e9;
}

/* Run every case and check it. iters_override <= 0 means use each case's
 * built-in repeat count. */
static int mode_run(int iters_override)
{
    printf("  %6s  %6s  %12s  %12s  %s\n",
           "size", "iters", "time (s)", "GFLOP/s", "result");
    printf("  %6s  %6s  %12s  %12s  %s\n",
           "----", "-----", "--------", "-------", "------");

    int failures = 0, missing = 0;
    for (int c = 0; c < NUM_CASES; c++) {
        int      n     = CASES[c].n;
        int      iters = iters_override > 0 ? iters_override : CASES[c].iters;
        uint32_t seed  = CASES[c].seed;

        double   secs, checksum;
        uint64_t hash;
        if (run_case(n, seed, iters, &secs, &hash, &checksum) != 0) {
            fprintf(stderr, "out of memory for n = %d\n", n);
            return 2;
        }

        uint64_t ref_hash; double ref_sum;
        const char *result;
        if (!read_ref(n, &ref_hash, &ref_sum)) {
            result = "no ref";
            missing++;
        } else if (hash == ref_hash) {
            result = "PASS";
        } else {
            result = "FAIL";
            failures++;
        }

        printf("  %6d  %6d  %12.4f  %12.2f  %s\n",
               n, iters, secs, gflops_of(n, secs), result);
        if (strcmp(result, "FAIL") == 0)
            printf("          expected checksum %.0f, got %.0f\n",
                   ref_sum, checksum);
    }

    putchar('\n');
    if (missing)
        printf("%d case(s) had no reference file, so the answer wasn't checked.\n",
               missing);
    if (failures) {
        printf("%d case(s) FAILED: the result doesn't match the reference.\n",
               failures);
        return 1;
    }
    if (!missing)
        printf("All cases passed.\n");
    return 0;
}

static int mode_gen(void)
{
    printf("Writing reference files to %s/\n", REF_DIR);
    for (int c = 0; c < NUM_CASES; c++) {
        int      n    = CASES[c].n;
        uint32_t seed = CASES[c].seed;

        double   secs, checksum;
        uint64_t hash;
        if (run_case(n, seed, 1, &secs, &hash, &checksum) != 0) {
            fprintf(stderr, "out of memory for n = %d\n", n);
            return 2;
        }
        if (!write_ref(n, seed, hash, checksum))
            return 2;
        printf("  n = %-5d checksum = %-12.0f hash = 0x%016" PRIx64 "\n",
               n, checksum, hash);
    }
    return 0;
}

static int mode_bench(int n, int iters)
{
    if (n <= 0) {
        fprintf(stderr, "size must be a positive integer\n");
        return 2;
    }
    if (iters <= 0) iters = 1;

    double   secs, checksum;
    uint64_t hash;
    printf("Timing %d repeat(s) of a %d x %d multiply (no check).\n",
           iters, n, n);
    if (run_case(n, 987654321u, iters, &secs, &hash, &checksum) != 0) {
        fprintf(stderr, "out of memory for n = %d\n", n);
        return 2;
    }
    printf("  %.4f s per multiply, %.2f GFLOP/s\n", secs, gflops_of(n, secs));
    return 0;
}

int main(int argc, char **argv)
{
    int do_gen = 0;
    int size   = 0;     /* >0 selects single-size bench mode */
    int iters  = 0;     /* 0 means "use the defaults" */

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "gen") == 0) {
            do_gen = 1;
        } else if ((strcmp(argv[i], "-i") == 0 ||
                    strcmp(argv[i], "--iters") == 0) && i + 1 < argc) {
            iters = atoi(argv[++i]);
        } else {
            size = atoi(argv[i]);   /* a bare number is a one-off size */
        }
    }

    if (do_gen)  return mode_gen();
    if (size > 0) return mode_bench(size, iters);
    return mode_run(iters);
}
