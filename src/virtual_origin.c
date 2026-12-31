// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// The origin of a long virtual list. An item is drawn where its place
// along the list less the scroll offset puts it, and both are floats: 4
// million units down, where a float steps by half a unit, their
// difference is as coarse. So past MUI_ORIGIN_FAR a list keeps an origin,
// in a double, near what it shows, and its scroll offset, extent and
// items' rectangles are measured from there. Whatever adds a rectangle
// and its parent's offset, as painting, hit testing and accessibility do,
// needs to know nothing of it. A shorter list's origin is its start.

#include "virtual_origin.h"

#include "context.h"
#include "layout_node.h"
#include "minmax.h"
#include "scroll_store.h"
#include "tree.h"
#include "virtual_store.h"

#include <math.h>

muiVirtualEntry* muiVirtualEntryOf(const muiContext* context, uint32_t slot)
{
    const muiVirtualStore* store = &context->lists;
    for (uint32_t i = 0; i < store->count; i++)
    {
        muiVirtualEntry* entry = &store->entries[i];
        if (entry->node.index1 == slot && muiTreeResolve(&context->tree, entry->node) == slot)
        {
            return entry;
        }
    }
    return nullptr;
}

MUI_NODISCARD static bool IsHorizontal(const muiVirtualEntry* entry)
{
    return entry->list.axis == mui_axisHorizontal;
}

double muiVirtualOrigin(const muiContext* context, uint32_t slot, bool horizontal)
{
    // A node that stopped scrolling dropped its offset, and this with it.
    const muiScrollState* scroll = &context->scrolls[slot - 1];
    if (!(horizontal ? scroll->farX : scroll->farY))
    {
        return 0.0;
    }
    const muiVirtualEntry* entry = muiVirtualEntryOf(context, slot);
    return entry != nullptr && IsHorizontal(entry) == horizontal ? entry->origin : 0.0;
}

float muiVirtualLeast(const muiContext* context, uint32_t slot, bool horizontal)
{
    double origin = muiVirtualOrigin(context, slot, horizontal);
    return origin == 0.0 ? 0.0f : (float)-origin;
}

float muiVirtualWhole(const muiContext* context, uint32_t slot, bool horizontal, float kept)
{
    double origin = muiVirtualOrigin(context, slot, horizontal);
    return origin == 0.0 ? kept : (float)(origin + (double)kept);
}

// Whether a list places a child from its origin: its item, or a node that
// exits where it was. Layout places any other from the list's start.
MUI_NODISCARD static bool IsFromOrigin(const muiLayoutNode* child)
{
    return child->listed || child->popped;
}

muiRect muiVirtualWholeRect(const muiContext* context, uint32_t slot)
{
    const muiLayoutNode* node = &context->layout[slot - 1];
    muiRect rect = node->rect;
    uint32_t parent = muiTreeAt(&context->tree, slot)->links.parent;
    if (parent == 0 || !IsFromOrigin(node))
    {
        return rect;
    }
    const muiScrollState* scroll = &context->scrolls[parent - 1];
    double x = muiVirtualOrigin(context, parent, true);
    double y = muiVirtualOrigin(context, parent, false);
    // From the far edge, items lie the other way.
    if (x != 0.0)
    {
        rect.x = (float)((double)rect.x + (scroll->right ? -x : x));
    }
    if (y != 0.0)
    {
        rect.y = (float)((double)rect.y + (scroll->bottom ? -y : y));
    }
    return rect;
}

void muiVirtualKeepLength(muiContext* context, uint32_t slot, muiVirtualEntry* entry, double length)
{
    muiScrollState* scroll = &context->scrolls[slot - 1];
    bool horizontal = entry != nullptr && IsHorizontal(entry);
    float kept = 0.0f;
    if (entry != nullptr)
    {
        entry->total = length;
        kept = (float)(length - muiVirtualOrigin(context, slot, horizontal));
    }
    scroll->listX = horizontal ? kept : 0.0f;
    scroll->listY = entry != nullptr && !horizontal ? kept : 0.0f;
}

double muiVirtualLimit(const muiContext* context, uint32_t slot, const muiVirtualEntry* entry)
{
    bool horizontal = IsHorizontal(entry);
    const muiLayoutNode* layout = &context->layout[slot - 1];
    const muiEdges* border = &layout->style.border;
    const muiEdges* padding = &context->paddings[slot - 1];
    const muiScrollState* scroll = &context->scrolls[slot - 1];
    if ((layout->style.scrollAxes & (horizontal ? mui_scrollHorizontal : mui_scrollVertical)) == 0)
    {
        return 0.0;
    }
    double box = horizontal
                     ? (double)layout->rect.width - (double)border->start - (double)border->end
                     : (double)layout->rect.height - (double)border->top - (double)border->bottom;
    double around = horizontal ? (double)padding->start + (double)padding->end
                               : (double)padding->top + (double)padding->bottom;
    double reach = (double)(horizontal ? scroll->reachWidth : scroll->reachHeight);
    return muiMaxDouble(muiMaxDouble(reach, entry->length + around) - box, 0.0);
}

// Where the origin of a list lies for an offset: where it is, while the
// offset is neither far past it nor close to it, so that items keep their
// rectangles while the list scrolls; else at a step behind the offset.
static double OriginFor(double offset, double origin)
{
    double from = offset - origin;
    if (from <= MUI_ORIGIN_FAR && (origin == 0.0 || from >= MUI_ORIGIN_STEP / 2.0))
    {
        return origin;
    }
    return muiMaxDouble(floor(offset / MUI_ORIGIN_STEP) - 1.0, 0.0) * MUI_ORIGIN_STEP;
}

// Whether the list at slot has children placed from its start: its origin
// then stays there.
MUI_NODISCARD static bool HasOthers(const muiContext* context, uint32_t slot)
{
    const muiTree* tree = &context->tree;
    uint32_t c = muiTreeAt(tree, slot)->links.firstChild;
    while (c != 0 && IsFromOrigin(&context->layout[c - 1]))
    {
        c = muiTreeAt(tree, c)->links.next;
    }
    return c != 0;
}

// The step under way at slot that goes to an offset along an axis; NULL
// for none.
static muiScrollEase* StepTo(muiScrollStore* store, uint32_t slot, bool horizontal, float offset)
{
    for (uint32_t i = 0; i < store->easeCount; i++)
    {
        muiScrollEase* ease = &store->eases[i];
        if (ease->node.index1 == slot && ease->kind == muiScrollEaseStep &&
            (horizontal ? ease->toX : ease->toY) == offset)
        {
            return ease;
        }
    }
    return nullptr;
}

// Moves the origin of the list at slot, and with it all that is measured
// from it: the offset, the motion under way, which goes by carry more, and
// the children placed from it. What was at the list's end, or
// goes there, stays at the end, which the floats of a far origin could not
// name.
static void SetOrigin(muiContext* context, uint32_t slot, muiVirtualEntry* entry, double origin,
                      double carry)
{
    bool horizontal = IsHorizontal(entry);
    const muiLayoutNode* layout = &context->layout[slot - 1];
    const muiEdges* padding = &context->paddings[slot - 1];
    const muiSize size = {layout->rect.width, layout->rect.height};
    muiScrollState* scroll = &context->scrolls[slot - 1];
    double shift = muiVirtualOrigin(context, slot, horizontal) - origin;
    float oldLimit = muiScrollLimit(&layout->style, size, scroll, horizontal);
    entry->origin = origin;
    *(horizontal ? &scroll->farX : &scroll->farY) = origin != 0.0;
    muiVirtualKeepLength(context, slot, entry, entry->total);
    float before = horizontal ? padding->start : padding->top;
    float after = horizontal ? padding->end : padding->bottom;
    float* extent = horizontal ? &scroll->extentWidth : &scroll->extentHeight;
    *extent = muiMax(horizontal ? scroll->reachWidth : scroll->reachHeight,
                     before + (float)(entry->length - origin) + after);
    float limit = muiScrollLimit(&layout->style, size, scroll, horizontal);
    float* offset = horizontal ? &scroll->x : &scroll->y;
    *offset = *offset == oldLimit ? limit : (float)((double)*offset + shift);
    muiScrollEase* last = StepTo(&context->scrolling, slot, horizontal, oldLimit);
    muiScrollCarry(&context->scrolling, slot, horizontal, shift + carry);
    if (last != nullptr)
    {
        *(horizontal ? &last->toX : &last->toY) = (float)((double)limit + carry);
    }
    // From the far edge, a child nearer the origin lies further along.
    bool far = horizontal ? scroll->right : scroll->bottom;
    for (uint32_t c = muiTreeAt(&context->tree, slot)->links.firstChild; c != 0;
         c = muiTreeAt(&context->tree, c)->links.next)
    {
        if (!IsFromOrigin(&context->layout[c - 1]))
        {
            continue;
        }
        muiRect* rect = &context->layout[c - 1].rect;
        float* place = horizontal ? &rect->x : &rect->y;
        *place = (float)((double)*place + (far ? -shift : shift));
    }
    muiTreeMark(&context->tree, slot, mui_stagePaint);
    muiNoteScrolled(context, slot);
}

bool muiVirtualMoveTo(muiContext* context, uint32_t slot, muiVirtualEntry* entry, double offset,
                      bool carry)
{
    bool horizontal = IsHorizontal(entry);
    muiScrollState* scroll = &context->scrolls[slot - 1];
    float* kept = horizontal ? &scroll->x : &scroll->y;
    double origin = muiVirtualOrigin(context, slot, horizontal);
    double by = offset - (origin + (double)*kept);
    double wanted = OriginFor(offset, origin);
    wanted = wanted != 0.0 && HasOthers(context, slot) ? 0.0 : wanted;
    if (wanted != origin)
    {
        SetOrigin(context, slot, entry, wanted, carry ? by : 0.0);
    }
    float moved = (float)(offset - wanted);
    if ((wanted != 0.0 || origin != 0.0 || !carry) &&
        offset == muiVirtualLimit(context, slot, entry))
    {
        // The end as scrolling reads it, whose rounding may be another:
        // short of it, a list at its end could still move.
        const muiLayoutNode* layout = &context->layout[slot - 1];
        const muiSize size = {layout->rect.width, layout->rect.height};
        moved = muiScrollLimit(&layout->style, size, scroll, horizontal);
    }
    if (by != 0.0 && moved != *kept)
    {
        if (carry && wanted == origin)
        {
            muiScrollCarry(&context->scrolling, slot, horizontal, (double)(moved - *kept));
        }
        *kept = moved;
        muiNoteScrolled(context, slot);
    }
    return wanted != origin;
}

void muiVirtualEndOrigin(muiContext* context, uint32_t slot, muiVirtualEntry* entry)
{
    if (muiVirtualOrigin(context, slot, IsHorizontal(entry)) != 0.0)
    {
        SetOrigin(context, slot, entry, 0.0, 0.0);
    }
}
