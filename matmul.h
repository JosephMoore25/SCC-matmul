#ifndef MATMUL_H
#define MATMUL_H

#include <stddef.h>

/*
 * Matrix multiply:  C = A * B,  single core.
 *
 * Implement this in matmul_student.c. It's the only function you need to
 * write.
 *
 * The matrices are stored row-major in plain double arrays:
 *
 *     A is M x K,  element (i,k) is  A[(size_t)i * K + k]
 *     B is K x N,  element (k,j) is  B[(size_t)k * N + j]
 *     C is M x N,  element (i,j) is  C[(size_t)i * N + j]
 *
 * C is set to zero before the call, so you can write to it or add into it.
 * Write your answer into C; don't allocate a new array. Keep it single
 * threaded - the goal is to get one core running fast.
 */
void matmul(const double *A, const double *B, double *C,
            int M, int N, int K);

#endif
