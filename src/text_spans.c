// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// Spans under edits. Undo gives text back in the style it had: what an
// edit takes out is kept as pieces, and putting them back first clears
// the range, as text brought back inside a span would grow it, and then
// joins each piece to what its span left on either side.

#include "text_spans.h"

#include "invariant.h"

#include <string.h>

// Where a position goes when the bytes from start up to end become
// length bytes: before, it stays; after, it moves by the change; inside,
// to the new text's end for a span's start and to the range's start for
// its end.
static uint32_t Moved(uint32_t at, uint32_t start, uint32_t end, uint32_t length, bool isStart)
{
    if (at < end && at > start)
    {
        return isStart ? start + length : start;
    }
    if (isStart ? at >= end : at > start)
    {
        return at - (end - start) + length;
    }
    return at;
}

static uint32_t End(const muiTextSpan* span)
{
    return (uint32_t)(span->start + span->length);
}

static muiTextSpan Over(const muiTextSpan* span, uint32_t start, uint32_t end)
{
    muiTextSpan over = *span;
    over.start = start;
    over.length = end - start;
    return over;
}

uint32_t muiMoveSpans(muiTextSpan* spans, uint32_t count, uint32_t start, uint32_t end,
                      uint32_t length)
{
    uint32_t kept = 0;
    for (uint32_t i = 0; i < count; i++)
    {
        uint32_t first = Moved((uint32_t)spans[i].start, start, end, length, true);
        uint32_t last = Moved(End(&spans[i]), start, end, length, false);
        if (last > first)
        {
            spans[kept++] = Over(&spans[i], first, last);
        }
    }
    return kept;
}

uint32_t muiTakePieces(const muiTextSpan* spans, uint32_t count, uint32_t start, uint32_t end,
                       muiTextPiece* pieces)
{
    uint32_t taken = 0;
    for (uint32_t i = 0; start < end && i < count; i++)
    {
        uint32_t first = (uint32_t)spans[i].start;
        uint32_t last = End(&spans[i]);
        if (first < end && last > start)
        {
            bool before = first < start;
            bool after = last > end;
            pieces[taken++] = (muiTextPiece){
                .span = Over(&spans[i], before ? 0 : first - start, (after ? end : last) - start),
                .index = i,
                .before = before,
                .after = after,
            };
        }
    }
    return taken;
}

MUI_NODISCARD static bool IsSameDimension(muiDimension a, muiDimension b)
{
    return a.scale == b.scale && a.offset == b.offset;
}

MUI_NODISCARD static bool IsSameColor(const muiColor* a, const muiColor* b)
{
    return a->r == b->r && a->g == b->g && a->b == b->b && a->a == b->a;
}

// Whether two spans style text alike: the same properties to the same
// values, those a span may set.
MUI_NODISCARD static bool IsSameStyle(const muiTextSpan* a, const muiTextSpan* b)
{
    const muiTextStyle* x = &a->style;
    const muiTextStyle* y = &b->style;
    muiPropertyMask mask = a->mask;
    return mask == b->mask &&
           ((mask & MUI_PROPERTY_BIT(mui_propertyTextColor)) == 0 ||
            IsSameColor(&x->color, &y->color)) &&
           ((mask & MUI_PROPERTY_BIT(mui_propertyTextDecoration)) == 0 ||
            x->decoration == y->decoration) &&
           ((mask & MUI_PROPERTY_BIT(mui_propertyTextDecorationColor)) == 0 ||
            IsSameColor(&x->decorationColor, &y->decorationColor)) &&
           ((mask & MUI_PROPERTY_BIT(mui_propertyFont)) == 0 || x->font == y->font) &&
           ((mask & MUI_PROPERTY_BIT(mui_propertyFontSize)) == 0 ||
            IsSameDimension(x->size, y->size)) &&
           ((mask & MUI_PROPERTY_BIT(mui_propertyFontWeight)) == 0 || x->weight == y->weight) &&
           ((mask & MUI_PROPERTY_BIT(mui_propertyFontSlant)) == 0 || x->slant == y->slant) &&
           ((mask & MUI_PROPERTY_BIT(mui_propertyTextBaselineShift)) == 0 ||
            IsSameDimension(x->baselineShift, y->baselineShift));
}

// Writes the spans with the bytes from start up to end cleared of them,
// one around the range as its two sides, and returns how many.
static uint32_t Clear(const muiTextSpan* spans, uint32_t count, uint32_t start, uint32_t end,
                      muiTextSpan* out)
{
    uint32_t written = 0;
    for (uint32_t i = 0; i < count; i++)
    {
        uint32_t first = (uint32_t)spans[i].start;
        uint32_t last = End(&spans[i]);
        if (start == end || first >= end || last <= start)
        {
            out[written++] = spans[i];
            continue;
        }
        if (first < start)
        {
            out[written++] = Over(&spans[i], first, start);
        }
        if (last > end)
        {
            out[written++] = Over(&spans[i], end, last);
        }
    }
    return written;
}

// The spans being put together: those still to take, from next up to
// count, one joined already left empty, and those written.
typedef struct Joining
{
    muiTextSpan* spans;
    uint32_t next;
    uint32_t count;
    muiTextSpan* out;
    uint32_t written;
} Joining;

// The first span still to take that ends at a place, or starts at it, and
// styles text as like does; count for none.
static uint32_t Find(const Joining* joining, const muiTextSpan* like, uint32_t at, bool ends)
{
    uint32_t i = joining->next;
    while (i < joining->count &&
           (joining->spans[i].length == 0 ||
            (ends ? End(&joining->spans[i]) : (uint32_t)joining->spans[i].start) != at ||
            !IsSameStyle(&joining->spans[i], like)))
    {
        i++;
    }
    return i;
}

// Whether no span still to take lies between two in the order.
MUI_NODISCARD static bool AreNext(const Joining* joining, uint32_t a, uint32_t b)
{
    uint32_t i = (a < b ? a : b) + 1;
    uint32_t last = a < b ? b : a;
    while (i < last && joining->spans[i].length == 0)
    {
        i++;
    }
    return i == last;
}

static void WriteNext(Joining* joining)
{
    const muiTextSpan* span = &joining->spans[joining->next++];
    if (span->length != 0)
    {
        joining->out[joining->written++] = *span;
    }
}

// Writes a piece over the range from start up to end, joined to the span
// that ends where the range starts, the one that starts where it ends, or
// both, where its own went on and nothing lies between them in the order:
// joined over a span between, one of them would win over it, or no longer.
static void WritePiece(Joining* joining, const muiTextPiece* piece, uint32_t start, uint32_t end)
{
    while (joining->next < joining->count && joining->written < piece->index)
    {
        WriteNext(joining);
    }
    uint32_t count = joining->count;
    uint32_t left = piece->before ? Find(joining, &piece->span, start, true) : count;
    uint32_t right = piece->after ? Find(joining, &piece->span, end, false) : count;
    if (left != count && right != count && !AreNext(joining, left, right))
    {
        right = count;
    }
    uint32_t first = start + (uint32_t)piece->span.start;
    uint32_t last = start + End(&piece->span);
    const muiTextSpan* like = &piece->span;
    if (right != count)
    {
        last = End(&joining->spans[right]);
        joining->spans[right].length = 0;
        like = &joining->spans[right];
    }
    if (left != count)
    {
        first = (uint32_t)joining->spans[left].start;
        joining->spans[left].length = 0;
        like = &joining->spans[left];
    }
    // It takes the place of the span it joins.
    uint32_t place = left != count ? left : right;
    while (place != count && joining->next < place)
    {
        WriteNext(joining);
    }
    joining->out[joining->written++] = Over(like, first, last);
}

uint32_t muiPutPieces(const muiTextSpan* spans, uint32_t count, uint32_t start, uint32_t end,
                      const muiTextPiece* pieces, uint32_t pieceCount, muiTextSpan* scratch,
                      muiTextSpan* out)
{
    Joining joining = {
        .spans = scratch,
        .count = Clear(spans, count, start, end, scratch),
        .out = out,
    };
    for (uint32_t i = 0; i < pieceCount; i++)
    {
        WritePiece(&joining, &pieces[i], start, end);
    }
    while (joining.next < joining.count)
    {
        WriteNext(&joining);
    }
    MUI_ASSERT(joining.written <= muiPutRoom(count, pieceCount));
    if (joining.written > MUI_MAX_TEXT_SPANS)
    {
        memcpy(out, spans, count * sizeof *spans);
        return count;
    }
    return joining.written;
}
