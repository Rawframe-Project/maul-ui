// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// The comparison harnesses' shared driver (compare.h).

#include "compare.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

enum
{
    WARM_UP = 20,
    RUNS = 5,
    COUNTED = 10
};

static double Seconds(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (double)now.tv_sec + (double)now.tv_nsec * 1e-9;
}

__attribute__((noinline)) void Measured(const CompareCase* comparison, void* state, int first,
                                        int count)
{
    for (int i = first; i < first + count; ++i)
    {
        comparison->step(state, i);
    }
    // Keeps the call from being folded into its caller's loop.
    __asm__ volatile("" ::: "memory");
}

// The warm-up, outside Measured so that callgrind does not count it.
static void WarmUp(const CompareCase* comparison, void* state)
{
    for (int i = 0; i < WARM_UP; ++i)
    {
        comparison->step(state, i);
    }
}

static int Run(const CompareCase* comparison, bool timing)
{
    void* state = comparison->make();
    if (state == NULL)
    {
        printf("%s refused\n", comparison->name);
        return 1;
    }
    WarmUp(comparison, state);
    if (!timing)
    {
        Measured(comparison, state, WARM_UP, COUNTED);
        printf("%s steps %d\n", comparison->name, COUNTED);
        comparison->destroy(state);
        return 0;
    }
    // As many steps a run as take about 0.2 s, at least 10.
    int count = 10;
    double start = Seconds();
    Measured(comparison, state, WARM_UP, count);
    double once = (Seconds() - start) / count;
    if (once > 0.0 && 0.2 / once > count)
    {
        count = (int)(0.2 / once);
    }
    double best = 1e30;
    int first = WARM_UP + 10;
    for (int run = 0; run < RUNS; ++run)
    {
        start = Seconds();
        Measured(comparison, state, first, count);
        double elapsed = Seconds() - start;
        best = elapsed < best ? elapsed : best;
        first += count;
    }
    printf("%s us %.3f\n", comparison->name, best / count * 1e6);
    comparison->destroy(state);
    return 0;
}

int CompareMain(int argc, char** argv, const CompareCase* cases, int count, bool (*check)(void))
{
    if (argc >= 2 && strcmp(argv[1], "list") == 0)
    {
        for (int i = 0; i < count; ++i)
        {
            printf("%s\n", cases[i].name);
        }
        return 0;
    }
    if (argc >= 2 && strcmp(argv[1], "check") == 0)
    {
        return check() ? 0 : 1;
    }
    if (argc < 3 || (strcmp(argv[1], "time") != 0 && strcmp(argv[1], "count") != 0))
    {
        fprintf(stderr, "usage: %s list | check | time <case> | count <case>\n", argv[0]);
        return 2;
    }
    for (int i = 0; i < count; ++i)
    {
        if (strcmp(cases[i].name, argv[2]) == 0)
        {
            return Run(&cases[i], strcmp(argv[1], "time") == 0);
        }
    }
    fprintf(stderr, "no case %s\n", argv[2]);
    return 2;
}
