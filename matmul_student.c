#include "matmul.h"

/*
 * Implement C = A * B here. See matmul.h for the array layout:
 *
 *     A: M x K   A[(size_t)i * K + k]
 *     B: K x N   B[(size_t)k * N + j]
 *     C: M x N   C[(size_t)i * N + j]   (already zeroed)
 *
 * Get the plain triple loop working first, then start making it faster:
 * change the loop order, block the loops so the data stays in cache, give the
 * compiler an inner loop it can vectorise, and try the optimisation flags
 * mentioned in the README.
 *
 * Build and run with:  make run
 */
void matmul(const double *A, const double *B, double *C,
            int M, int N, int K)
{
    /* Your code goes here. */
    (void)A; (void)B; (void)C;
    (void)M; (void)N; (void)K;
}
