// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// The comparison harnesses' shared driver. A case is one library doing
// one piece of work, a step, again and again; the driver times it on the
// host clock (the best of five runs, after a warm-up) or, under
// callgrind, runs it inside Measured() so that
// `--toggle-collect=Measured` counts only the steps' instructions.
//
//     compare_layout list
//     compare_layout time <case>
//     valgrind --tool=callgrind --toggle-collect=Measured compare_layout count <case>
//     compare_layout check
//
// A step takes its index, so that steps that change something change it
// back and forth: an even index puts one value, an odd one the other.

#ifndef MAUL_UI_COMPARE_H
#define MAUL_UI_COMPARE_H

#include <stdbool.h>

typedef struct CompareCase
{
    const char* name;
    // Makes the case's state, or returns NULL when the library refuses
    // the setup.
    void* (*make)(void);
    void (*step)(void* state, int index);
    void (*destroy)(void* state);
} CompareCase;

// Runs the steps first to first + count - 1; out of line, so that
// callgrind can toggle on it by name.
void Measured(const CompareCase* comparison, void* state, int first, int count);

// The program's main: list, time or count a case, or run check, which
// returns whether the libraries agree on the work's results.
int CompareMain(int argc, char** argv, const CompareCase* cases, int count, bool (*check)(void));

#endif // MAUL_UI_COMPARE_H
