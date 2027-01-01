// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// The shape of a layout fixture, as tools/gen_layout_fixtures.py writes
// it: the nodes of one tree in preorder, each with its depth, style, host
// content (a box of a size, or that many such boxes, words, wrapping, or
// words each of its own width, or an image of that size),
// the rectangle Chrome gave it and, for a scroll container, its extent
// (Chrome's scrollWidth and scrollHeight; zero for other nodes).

#ifndef MAUL_UI_TEST_LAYOUT_FIXTURE_H
#define MAUL_UI_TEST_LAYOUT_FIXTURE_H

#include "maul-ui/layout.h"

#include <stdbool.h>
#include <stddef.h>

typedef struct LayoutFixtureNode
{
    uint8_t depth;
    muiLayoutStyle style;
    muiSize content;
    uint32_t words;
    // Each word's width, or NULL for words alike.
    const float* widths;
    bool image;
    muiRect expected;
    muiSize extent;
} LayoutFixtureNode;

typedef struct LayoutFixture
{
    const char* name;
    float availableWidth;
    float availableHeight;
    const LayoutFixtureNode* nodes;
    int count;
} LayoutFixture;

#endif // MAUL_UI_TEST_LAYOUT_FIXTURE_H
