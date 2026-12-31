// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// The origin of a long virtual list, within the library: the place along
// it that its scroll offset, its extent and its items' rectangles are
// measured from.

#ifndef MAUL_UI_SRC_VIRTUAL_ORIGIN_H
#define MAUL_UI_SRC_VIRTUAL_ORIGIN_H

#include "context.h"
#include "virtual_store.h"

#include <stdbool.h>
#include <stdint.h>

// The offset past which a list's origin leaves its start, and how far
// apart origins lie: whole pixels at every display scale that is a
// multiple of 1/64.
#define MUI_ORIGIN_STEP 262144.0
#define MUI_ORIGIN_FAR  (2.0 * MUI_ORIGIN_STEP)

// The entry of the list at slot; NULL for a node that is no list.
muiVirtualEntry* muiVirtualEntryOf(const muiContext* context, uint32_t slot);

// Where the offsets kept for a node along an axis are measured from: 0
// for all but a long list along its own axis.
double muiVirtualOrigin(const muiContext* context, uint32_t slot, bool horizontal);

// The least offset kept for a node along an axis, the start of what it
// scrolls: the negative of its origin.
float muiVirtualLeast(const muiContext* context, uint32_t slot, bool horizontal);

// A length kept for a node along an axis, from the start of what it
// scrolls rather than from its origin.
float muiVirtualWhole(const muiContext* context, uint32_t slot, bool horizontal, float kept);

// A node's rectangle in its parent's border box: an item's of a long list
// from the list's start, not from its origin.
muiRect muiVirtualWholeRect(const muiContext* context, uint32_t slot);

// Sets the length of the list at slot's items on its scroll state, from
// its origin; 0 for a NULL entry.
void muiVirtualKeepLength(muiContext* context, uint32_t slot, muiVirtualEntry* entry,
                          double length);

// The furthest offset of the list at slot along its axis, from its start.
double muiVirtualLimit(const muiContext* context, uint32_t slot, const muiVirtualEntry* entry);

// Moves the list at slot to an offset from its start, and its origin with
// it when the offset has gone far from it; whether the origin moved. With
// carry the content moved, not the user: a step, a fling or a drag under
// way moves along.
MUI_NODISCARD bool muiVirtualMoveTo(muiContext* context, uint32_t slot, muiVirtualEntry* entry,
                                    double offset, bool carry);

// Puts the origin of the list at slot back at its start.
void muiVirtualEndOrigin(muiContext* context, uint32_t slot, muiVirtualEntry* entry);

#endif // MAUL_UI_SRC_VIRTUAL_ORIGIN_H
