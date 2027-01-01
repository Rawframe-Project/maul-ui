// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// An editing block's undo history: the edits made, with the bytes each
// removed and inserted and the spans over those not in the text, a run of
// typing joined word by word and a run of deletions one way joined whole.

#ifndef MAUL_UI_SRC_TEXT_HISTORY_H
#define MAUL_UI_SRC_TEXT_HISTORY_H

#include "allocator.h"
#include "text_block.h"
#include "text_spans.h"

#include "maul-ui/text.h"

#include <stdbool.h>

// What made an edit, as muiTextEdit's kind: the first three may join the
// edit before them of their kind.
enum
{
    MUI_EDIT_TYPING = 1,
    MUI_EDIT_BACKWARD = 2,
    MUI_EDIT_FORWARD = 3,
    MUI_EDIT_OTHER = 4
};

// Records an edit, its removed and inserted bytes and the pieces
// muiTakeStyles found, after those not undone and joining the last where
// it continues it, the oldest dropped past the limit; false when memory
// runs out, which keeps the history.
MUI_NODISCARD bool muiRecordEdit(const muiAllocator* allocator, muiTextEditing* editing,
                                 const muiTextEdit* edit, const char* removed, const char* inserted,
                                 const muiTextPiece* pieces);

// Finds the pieces of spans an edit about to be made takes out, those of
// the run of deletions it continues with them, into the service's piece
// scratch, sets edit->styles to how many, and makes room for them in the
// history; false when memory runs out, which keeps the history. Where a
// composition shows, the edit's offsets are in the text without it.
MUI_NODISCARD bool muiTakeStyles(muiTextService* service, muiTextBlock* block, muiTextEdit* edit);

// Reserves what recording an edit that removes and inserts so many bytes
// takes, so that muiRecordEdit then cannot fail; false when memory runs
// out, which keeps the history.
MUI_NODISCARD bool muiReserveEdit(const muiAllocator* allocator, muiTextEditing* editing,
                                  uint32_t removed, uint32_t inserted);

// Copies a block's spans to the service's span scratch, and makes room in
// its cleared, joined and piece scratch for putting pieceCount pieces back
// into them and taking theirs; false when memory runs out.
MUI_NODISCARD bool muiCopySpans(muiTextService* service, const muiTextBlock* block,
                                uint32_t pieceCount);

// Empties a history, its memory kept.
void muiClearHistory(muiTextEditing* editing);

// The bytes an edit removed, followed by those it inserted.
const char* muiEditBytes(const muiTextEditing* editing, const muiTextEdit* edit);

#endif // MAUL_UI_SRC_TEXT_HISTORY_H
