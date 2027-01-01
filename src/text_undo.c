// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// Undo and redo of an editing block: the last edit's text put back, or on
// again, with the spans it had when it went, and the selection with it.

#include "fpenv.h"
#include "invariant.h"
#include "text_blocks.h"
#include "text_editing.h"
#include "text_entry.h"
#include "text_history.h"
#include "text_service.h"
#include "text_spans.h"

#include <string.h>

// The pieces of spans the edits of a history's one side hold, the next
// edit's last.
typedef struct Side
{
    muiBuffer* pieces;
    uint32_t* count;
} Side;

MUI_NODISCARD static Side SideOf(muiTextEditing* editing, bool done)
{
    return done ? (Side){&editing->styles, &editing->styleCount}
                : (Side){&editing->undoneStyles, &editing->undoneCount};
}

// What a step does to a block's spans: count of them, in the service's
// joined scratch, and taken pieces of the text that goes, in its piece
// scratch.
typedef struct Styles
{
    uint32_t count;
    uint32_t taken;
} Styles;

// Finds the spans of a block once the bytes from start up to end became
// length bytes styled by the last back pieces of from, and makes room for
// the pieces taken in to; false when memory runs out, which keeps the
// history.
MUI_NODISCARD static bool FindStyles(muiTextService* service, const muiTextBlock* block,
                                     uint32_t start, uint32_t end, uint32_t length, Side from,
                                     uint32_t back, Side to, Styles* styles)
{
    uint32_t count = block->spanCount;
    if (count == 0 && back == 0)
    {
        return true;
    }
    if (!muiCopySpans(service, block, back))
    {
        return false;
    }
    MUI_ASSERT(back <= *from.count);
    const muiTextPiece* pieces =
        back != 0 ? (const muiTextPiece*)from.pieces->data + (*from.count - back) : nullptr;
    muiTextSpan* spans = service->spanScratch.data;
    styles->taken = muiTakePieces(spans, count, start, end, service->pieceScratch.data);
    count = muiMoveSpans(spans, count, start, end, length);
    styles->count = muiPutPieces(spans, count, start, start + length, pieces, back,
                                 service->clearedScratch.data, service->joinedScratch.data);
    return muiReserveItems(&service->allocator, to.pieces, (uint64_t)*to.count + styles->taken,
                           *to.count, sizeof(muiTextPiece));
}

// Gives a block the spans FindStyles found, and moves the edit's pieces.
static void PutStyles(muiTextService* service, muiTextBlock* block, muiTextEdit* edit, Side from,
                      Side to, Styles styles)
{
    if (styles.count != 0)
    {
        // The buffers change places, so nothing is left to reserve.
        muiBuffer spans = block->spans;
        block->spans = service->joinedScratch;
        service->joinedScratch = spans;
    }
    block->spanCount = styles.count;
    if (styles.taken != 0)
    {
        memcpy((muiTextPiece*)to.pieces->data + *to.count, service->pieceScratch.data,
               styles.taken * sizeof(muiTextPiece));
    }
    *from.count -= edit->styles;
    *to.count += styles.taken;
    edit->styles = styles.taken;
}

// Undoes or redoes an edit: back to what it removed, or on to what it
// inserted, in the style that text had when it went.
static muiResult Step(muiTextService* service, muiTextBlockId blockId, bool back, bool* changedOut)
{
    if (changedOut != nullptr)
    {
        *changedOut = false;
    }
    muiTextBlock* block = nullptr;
    muiResult result = muiEditBlock(service, blockId, &block);
    muiTextEditing* editing = result == mui_success ? &block->editing : nullptr;
    if (editing == nullptr || (editing->rules.flags & mui_editReadOnly) != 0 ||
        block->compositionLength != 0 ||
        (back ? editing->done == 0 : editing->done == editing->entryCount))
    {
        return result;
    }
    muiTextEdit* edit =
        &((muiTextEdit*)editing->entries.data)[back ? editing->done - 1 : editing->done];
    const char* bytes = muiEditBytes(editing, edit) + (back ? 0 : edit->removed);
    uint32_t end = edit->start + (back ? edit->inserted : edit->removed);
    uint32_t length = back ? edit->removed : edit->inserted;
    Side from = SideOf(editing, back);
    Side to = SideOf(editing, !back);
    Styles styles = {0};
    if (!FindStyles(service, block, edit->start, end, length, from, edit->styles, to, &styles))
    {
        return mui_errorCapacity;
    }
    result = muiReplaceBlockText(service, block, edit->start, end, bytes, length, 0);
    if (result != mui_success)
    {
        return result;
    }
    PutStyles(service, block, edit, from, to, styles);
    editing->done = back ? editing->done - 1 : editing->done + 1;
    // The sides of text a composition replaced met only once it went: redone,
    // their bytes can join into one character around the place kept.
    uint32_t after = (uint32_t)edit->after.caret.offset;
    muiPlaceSelection(block, back ? edit->before : muiCaretAt(muiNextCharacterStart(block, after)));
    editing->preferredX = -1.0f;
    muiEndPress(editing);
    editing->revision = block->revision;
    if (changedOut != nullptr)
    {
        *changedOut = true;
    }
    return mui_success;
}

muiResult muiUndoText(muiTextService* service, muiTextBlockId blockId, bool* changedOut)
{
    return Step(service, blockId, true, changedOut);
}

static MUI_NOINLINE muiResult TextBlockUndoWorker(muiTextService* service, muiTextBlockId blockId,
                                                  bool* changedOut)
{
    if (muiRefusesBusyText(service))
    {
        return mui_errorBusy;
    }
    if (changedOut != nullptr)
    {
        *changedOut = false;
    }
    muiResult status = muiEnterText(service);
    if (status == mui_success)
    {
        status = muiUndoText(service, blockId, changedOut);
        muiLeaveText(service);
    }
    return status;
}

muiResult muiTextBlock_Undo(muiTextService* service, muiTextBlockId blockId, bool* changedOut)
{
    uint64_t floatEnv = muiFloatEnvEnter();
    muiResult result = TextBlockUndoWorker(service, blockId, changedOut);
    muiFloatEnvLeave(floatEnv);
    return result;
}

muiResult muiRedoText(muiTextService* service, muiTextBlockId blockId, bool* changedOut)
{
    return Step(service, blockId, false, changedOut);
}

static MUI_NOINLINE muiResult TextBlockRedoWorker(muiTextService* service, muiTextBlockId blockId,
                                                  bool* changedOut)
{
    if (muiRefusesBusyText(service))
    {
        return mui_errorBusy;
    }
    if (changedOut != nullptr)
    {
        *changedOut = false;
    }
    muiResult status = muiEnterText(service);
    if (status == mui_success)
    {
        status = muiRedoText(service, blockId, changedOut);
        muiLeaveText(service);
    }
    return status;
}

muiResult muiTextBlock_Redo(muiTextService* service, muiTextBlockId blockId, bool* changedOut)
{
    uint64_t floatEnv = muiFloatEnvEnter();
    muiResult result = TextBlockRedoWorker(service, blockId, changedOut);
    muiFloatEnvLeave(floatEnv);
    return result;
}

static MUI_NOINLINE muiResult TextBlockGetUndoStateWorker(const muiTextService* service,
                                                          muiTextBlockId blockId, bool* undoOut,
                                                          bool* redoOut)
{
    if (undoOut != nullptr)
    {
        *undoOut = false;
    }
    if (redoOut != nullptr)
    {
        *redoOut = false;
    }
    muiTextBlock* block = nullptr;
    muiResult result = undoOut != nullptr && redoOut != nullptr
                           ? muiEditingBlock(service, blockId, &block)
                           : mui_errorInvalid;
    if (result == mui_success)
    {
        bool open = (block->editing.rules.flags & mui_editReadOnly) == 0;
        *undoOut = open && block->editing.done != 0;
        *redoOut = open && block->editing.done != block->editing.entryCount;
    }
    return result;
}

muiResult muiTextBlock_GetUndoState(const muiTextService* service, muiTextBlockId blockId,
                                    bool* undoOut, bool* redoOut)
{
    uint64_t floatEnv = muiFloatEnvEnter();
    muiResult result = TextBlockGetUndoStateWorker(service, blockId, undoOut, redoOut);
    muiFloatEnvLeave(floatEnv);
    return result;
}
