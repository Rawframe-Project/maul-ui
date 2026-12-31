// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// fmaxf and fminf for the solver's and the line breaker's inner loops,
// where GCC calls the C library for each. A NaN, which lengths that overflow
// can give, loses to a number as it does there; of two zeros the second
// is taken, where a C library's choice of sign is its own.

#ifndef MAUL_UI_SRC_MINMAX_H
#define MAUL_UI_SRC_MINMAX_H

static inline float muiMax(float a, float b)
{
    return a > b || b != b ? a : b;
}

static inline float muiMin(float a, float b)
{
    return a < b || b != b ? a : b;
}

#endif // MAUL_UI_SRC_MINMAX_H
