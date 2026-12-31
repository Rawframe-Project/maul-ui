// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// The larger and the smaller of two floats, as the core has them
// (src/minmax.h): the second of two equal ones, so a zero's sign does not
// depend on the compiler, and a number rather than a NaN.

#ifndef MAUL_UI_RHI_SRC_MINMAX_H
#define MAUL_UI_RHI_SRC_MINMAX_H

static inline float muiRhiMax(float a, float b)
{
    return a > b || b != b ? a : b;
}

static inline float muiRhiMin(float a, float b)
{
    return a < b || b != b ? a : b;
}

#endif // MAUL_UI_RHI_SRC_MINMAX_H
