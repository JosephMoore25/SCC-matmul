#ifndef TIMER_H
#define TIMER_H

/*
 * wall_time() returns the elapsed wall-clock time in seconds. The absolute
 * value doesn't mean anything; subtract two readings to measure an interval:
 *
 *     double t0 = wall_time();
 *     ... work ...
 *     double secs = wall_time() - t0;
 */

#if defined(_WIN32)

#include <windows.h>

static inline double wall_time(void)
{
    LARGE_INTEGER freq, count;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&count);
    return (double)count.QuadPart / (double)freq.QuadPart;
}

#else   /* Linux, including Isambard 3 and WSL */

/* Expose clock_gettime/CLOCK_MONOTONIC even under -std=c11. This only takes
 * effect if no system header has been included yet, so harness.c also sets it
 * at the very top. */
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 199309L
#endif

#include <time.h>

static inline double wall_time(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

#endif

#endif
