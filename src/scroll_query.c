// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// Scrolling's queries: a node's offset, its extent and its thumb, read
// from what layout measured.

#include "context.h"
#include "fpenv.h"
#include "layout_node.h"
#include "minmax.h"
#include "scroll_store.h"
#include "tree.h"
#include "virtual_origin.h"

#include "maul-ui/scroll.h"

#include <math.h>
#include <string.h>

static uint32_t ResolveRead(const muiContext* context, muiNodeId nodeId, muiResult* statusOut)
{
    if (nodeId.index1 == 0)
    {
        *statusOut = mui_errorInvalid;
        return 0;
    }
    uint32_t slot = muiTreeResolve(&context->tree, nodeId);
    *statusOut = slot != 0 ? mui_success : mui_errorStale;
    return slot;
}

static MUI_NOINLINE muiResult NodeGetScrollThumbWorker(const muiContext* context, muiNodeId nodeId,
                                                       muiAxis axis, float track, float minimum,
                                                       muiScrollThumb* thumbOut)
{
    if (thumbOut != nullptr)
    {
        memset(thumbOut, 0, sizeof *thumbOut);
    }
    if (context == nullptr || thumbOut == nullptr || (uint32_t)axis > mui_axisVertical ||
        !isfinite(track) || track < 0.0f || !isfinite(minimum) || minimum < 0.0f)
    {
        return mui_errorInvalid;
    }
    muiResult status = mui_success;
    uint32_t slot = ResolveRead(context, nodeId, &status);
    if (slot == 0)
    {
        return status;
    }
    const muiLayoutNode* layout = &context->layout[slot - 1];
    const muiScrollState* scroll = &context->scrolls[slot - 1];
    const muiSize size = {layout->rect.width, layout->rect.height};
    bool horizontal = axis == mui_axisHorizontal;
    float limit = muiScrollLimit(&layout->style, size, scroll, horizontal);
    if (limit <= 0.0f)
    {
        *thumbOut = (muiScrollThumb){0.0f, track};
        return mui_success;
    }
    // From the start of what it scrolls.
    float extent = muiVirtualWhole(context, slot, horizontal,
                                   horizontal ? scroll->extentWidth : scroll->extentHeight);
    limit = muiVirtualWhole(context, slot, horizontal, limit);
    float length = muiMin(muiMax(track * (extent - limit) / extent, minimum), track);
    float offset = muiVirtualWhole(context, slot, horizontal, horizontal ? scroll->x : scroll->y);
    // From the track's start, which is the scroll origin's side unless the
    // origin is the far edge of its top or inline start.
    bool far = horizontal ? scroll->right != layout->rtl : scroll->bottom;
    float placed = (track - length) * offset / limit;
    *thumbOut = (muiScrollThumb){far ? track - length - placed : placed, length};
    return mui_success;
}

muiResult muiNode_GetScrollThumb(const muiContext* context, muiNodeId nodeId, muiAxis axis,
                                 float track, float minimum, muiScrollThumb* thumbOut)
{
    uint64_t floatEnv = muiFloatEnvEnter();
    muiResult result = NodeGetScrollThumbWorker(context, nodeId, axis, track, minimum, thumbOut);
    muiFloatEnvLeave(floatEnv);
    return result;
}

static MUI_NOINLINE muiResult NodeGetScrollPositionWorker(const muiContext* context,
                                                          muiNodeId nodeId, double* xOut,
                                                          double* yOut)
{
    if (xOut != nullptr)
    {
        *xOut = 0.0;
    }
    if (yOut != nullptr)
    {
        *yOut = 0.0;
    }
    if (context == nullptr || xOut == nullptr || yOut == nullptr)
    {
        return mui_errorInvalid;
    }
    muiResult status = mui_success;
    uint32_t slot = ResolveRead(context, nodeId, &status);
    if (slot != 0)
    {
        const muiScrollState* scroll = &context->scrolls[slot - 1];
        *xOut = muiVirtualOrigin(context, slot, true) + (double)scroll->x;
        *yOut = muiVirtualOrigin(context, slot, false) + (double)scroll->y;
    }
    return status;
}

muiResult muiNode_GetScrollPosition(const muiContext* context, muiNodeId nodeId, double* xOut,
                                    double* yOut)
{
    uint64_t floatEnv = muiFloatEnvEnter();
    muiResult result = NodeGetScrollPositionWorker(context, nodeId, xOut, yOut);
    muiFloatEnvLeave(floatEnv);
    return result;
}

static MUI_NOINLINE muiResult NodeGetScrollWorker(const muiContext* context, muiNodeId nodeId,
                                                  float* xOut, float* yOut)
{
    double x = 0.0;
    double y = 0.0;
    muiResult status = NodeGetScrollPositionWorker(context, nodeId, xOut != nullptr ? &x : nullptr,
                                                   yOut != nullptr ? &y : nullptr);
    if (xOut != nullptr)
    {
        *xOut = (float)x;
    }
    if (yOut != nullptr)
    {
        *yOut = (float)y;
    }
    return status;
}

muiResult muiNode_GetScroll(const muiContext* context, muiNodeId nodeId, float* xOut, float* yOut)
{
    uint64_t floatEnv = muiFloatEnvEnter();
    muiResult result = NodeGetScrollWorker(context, nodeId, xOut, yOut);
    muiFloatEnvLeave(floatEnv);
    return result;
}

static MUI_NOINLINE muiResult NodeGetScrollExtentWorker(const muiContext* context, muiNodeId nodeId,
                                                        muiSize* extentOut)
{
    if (extentOut != nullptr)
    {
        memset(extentOut, 0, sizeof *extentOut);
    }
    if (context == nullptr || extentOut == nullptr)
    {
        return mui_errorInvalid;
    }
    muiResult status = mui_success;
    uint32_t slot = ResolveRead(context, nodeId, &status);
    if (slot != 0)
    {
        const muiScrollState* scroll = &context->scrolls[slot - 1];
        *extentOut = (muiSize){muiVirtualWhole(context, slot, true, scroll->extentWidth),
                               muiVirtualWhole(context, slot, false, scroll->extentHeight)};
    }
    return status;
}

muiResult muiNode_GetScrollExtent(const muiContext* context, muiNodeId nodeId, muiSize* extentOut)
{
    uint64_t floatEnv = muiFloatEnvEnter();
    muiResult result = NodeGetScrollExtentWorker(context, nodeId, extentOut);
    muiFloatEnvLeave(floatEnv);
    return result;
}
