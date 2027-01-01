// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// A block's spans under edits: how they move with a replaced range, and
// the pieces of them over a range, taken before an edit takes its text
// out and put back when undo brings that text again. Plain arrays in and
// out, no memory of their own.

#ifndef MAUL_UI_SRC_TEXT_SPANS_H
#define MAUL_UI_SRC_TEXT_SPANS_H

#include "maul-ui/base.h"
#include "maul-ui/text_block.h"

#include <stdint.h>

// A span's part over a range of text: span as it lies from the range's
// start, index the span's place among the block's, and whether the span
// went on before the range and after it. Over a range of no bytes a span
// around it leaves a piece of none, so that its two sides are one span
// again once text between them that is not of it goes.
typedef struct muiTextPiece
{
    muiTextSpan span;
    uint32_t index;
    bool before;
    bool after;
} muiTextPiece;

// Moves count spans for bytes start up to end becoming length bytes,
// dropping those left empty, and returns how many are left.
uint32_t muiMoveSpans(muiTextSpan* spans, uint32_t count, uint32_t start, uint32_t end,
                      uint32_t length);

// Writes the pieces count spans have over the bytes from start up to end,
// in the spans' order, and returns how many: at most count.
uint32_t muiTakePieces(const muiTextSpan* spans, uint32_t count, uint32_t start, uint32_t end,
                       muiTextPiece* pieces);

// The most spans muiPutPieces writes on its way.
MUI_NODISCARD static inline uint32_t muiPutRoom(uint32_t count, uint32_t pieceCount)
{
    return 2 * count + pieceCount;
}

// Styles the bytes from start up to end as pieces say and no other way,
// writing the spans to out, of muiPutRoom's room, and returns how many. A
// piece joins what is left of its span on either side of the range, so
// spans only moved since the pieces were taken are as they were, in the
// same order. Where the spans would pass MUI_MAX_TEXT_SPANS they are
// written as they came. scratch has room for 2 * count spans.
uint32_t muiPutPieces(const muiTextSpan* spans, uint32_t count, uint32_t start, uint32_t end,
                      const muiTextPiece* pieces, uint32_t pieceCount, muiTextSpan* scratch,
                      muiTextSpan* out);

#endif // MAUL_UI_SRC_TEXT_SPANS_H
