// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// Where the items of estimated lists begin, against a plain array of their
// extents. Two lists share the item storage, so that one that grows moves
// in it, and get items inserted, removed, moved and measured and are set
// anew, in any order. After each step every item's place and extent must be
// the array's sum. Extents are halves, so that both sums are exact.

#include "test_harness.h"

#include "maul-ui/context.h"
#include "maul-ui/layout.h"
#include "maul-ui/node.h"
#include "maul-ui/style.h"
#include "maul-ui/virtual.h"

#include <stdint.h>
#include <string.h>

enum
{
    ITEMS = 400,
    ROWS = 6,
    RUNS = 60,
    STEPS = 80
};

typedef struct List
{
    muiNodeId node;
    muiNodeId rows[ROWS];
    float extents[ITEMS];
    uint32_t count;
    float extent;
    float gap;
} List;

static uint32_t s_random;

static uint32_t Next(uint32_t bound)
{
    s_random ^= s_random << 13;
    s_random ^= s_random >> 17;
    s_random ^= s_random << 5;
    return s_random % bound;
}

static muiNodeId Node(muiContext* context, muiNodeId parent)
{
    muiNodeDef def = muiDefaultNodeDef();
    muiNodeId node = {0, 0};
    CHECK(muiCreateNode(context, &def, &node) == mui_success, "node");
    CHECK(parent.index1 == 0 ||
              muiNode_InsertChild(context, parent, node, (muiNodeId){0, 0}) == mui_success,
          "insert");
    return node;
}

static bool Agrees(const muiContext* context, const List* list)
{
    double place = 0.0;
    for (uint32_t i = 0; i < list->count; i++)
    {
        double offset = 0.0;
        float extent = 0.0f;
        if (muiNode_GetVirtualItemPosition(context, list->node, i, &offset, &extent) !=
                mui_success ||
            offset != place || extent != list->extents[i])
        {
            printf("item %u of %u at %g, not %g\n", i, list->count, offset, place);
            return false;
        }
        place += (double)list->extents[i] + (double)list->gap;
    }
    double offset = 0.0;
    float extent = 0.0f;
    return muiNode_GetVirtualItemPosition(context, list->node, list->count, &offset, &extent) ==
           mui_errorInvalid;
}

// Sets a list anew, every extent the estimate again.
static void Set(muiContext* context, List* list, uint32_t count)
{
    muiVirtualList set = muiDefaultVirtualList();
    set.itemCount = count;
    set.extent = list->extent;
    set.gap = list->gap;
    muiResult result = muiNode_SetVirtualList(context, list->node, &set);
    CHECK(result == mui_success || result == mui_errorCapacity, "set");
    if (result == mui_success)
    {
        list->count = count;
        for (uint32_t i = 0; i < count; i++)
        {
            list->extents[i] = list->extent;
        }
    }
}

static void Insert(muiContext* context, List* list)
{
    uint32_t count = 1 + Next(Next(2) == 0 ? 3 : 60);
    uint32_t index = Next(3) == 0 ? list->count : Next(list->count + 1);
    if (list->count + count > ITEMS)
    {
        return;
    }
    muiResult result = muiNode_InsertVirtualItems(context, list->node, index, count);
    CHECK(result == mui_success || result == mui_errorCapacity, "inserted");
    if (result == mui_success)
    {
        memmove(list->extents + index + count, list->extents + index,
                (list->count - index) * sizeof(float));
        list->count += count;
        for (uint32_t i = index; i < index + count; i++)
        {
            list->extents[i] = list->extent;
        }
    }
}

static void Remove(muiContext* context, List* list)
{
    uint32_t index = Next(list->count);
    uint32_t count = 1 + Next(list->count - index < 40 ? list->count - index : 40);
    CHECK(muiNode_RemoveVirtualItems(context, list->node, index, count) == mui_success, "removed");
    memmove(list->extents + index, list->extents + index + count,
            (list->count - index - count) * sizeof(float));
    list->count -= count;
}

static void Move(muiContext* context, List* list)
{
    uint32_t from = Next(list->count);
    uint32_t to = Next(list->count);
    CHECK(muiNode_MoveVirtualItem(context, list->node, from, to) == mui_success, "moved");
    float moved = list->extents[from];
    memmove(list->extents + from, list->extents + from + 1,
            (list->count - from - 1) * sizeof(float));
    memmove(list->extents + to + 1, list->extents + to, (list->count - to - 1) * sizeof(float));
    list->extents[to] = moved;
}

// Binds the rows to items in a row from a place on, each of a height of its
// own, for the next layout to measure.
static void Realize(muiContext* context, List* list)
{
    uint32_t first = Next(list->count);
    for (uint32_t i = 0; i < ROWS; i++)
    {
        muiNodeId row = list->rows[i];
        if (first + i >= list->count)
        {
            CHECK(muiNode_UnbindVirtualItem(context, row) == mui_success, "unbound");
            continue;
        }
        float height = 5.0f + (float)Next(90) * 0.5f;
        muiLayoutStyle style = muiDefaultLayoutStyle();
        style.sizing.height = (muiDimension){0.0f, height, mui_dimensionValue};
        CHECK(muiNode_SetLayoutValues(context, row, &style, MUI_PROPERTY_BIT(mui_propertyHeight)) ==
                      mui_success &&
                  muiNode_BindVirtualItem(context, row, first + i) == mui_success,
              "bound");
        list->extents[first + i] = height;
    }
}

static void TestRun(uint32_t run)
{
    s_random = run * 2654435769u + 1;
    muiContextDef def = muiDefaultContextDef();
    // Room for both at half their most: they get in each other's way.
    def.limits.virtualItems = ITEMS;
    muiContext* context = NULL;
    CHECK(muiCreateContext(&def, &context) == mui_success, "context");
    muiNodeId root = Node(context, (muiNodeId){0, 0});
    static List s_lists[2];
    for (int i = 0; i < 2; i++)
    {
        List* list = &s_lists[i];
        list->node = Node(context, root);
        list->extent = 20.0f + (float)i * 7.5f;
        list->gap = Next(2) == 0 ? 0.0f : 1.5f;
        list->count = 0;
        muiLayoutStyle style = muiDefaultLayoutStyle();
        style.scrollAxes = mui_scrollVertical;
        style.sizing.height = (muiDimension){0.0f, 200.0f, mui_dimensionValue};
        CHECK(muiNode_SetLayoutValues(context, list->node, &style,
                                      MUI_PROPERTY_BIT(mui_propertyScrollAxes) |
                                          MUI_PROPERTY_BIT(mui_propertyHeight)) == mui_success,
              "list style");
        Set(context, list, 1 + Next(ITEMS / 3));
        for (int k = 0; k < ROWS; k++)
        {
            list->rows[k] = Node(context, list->node);
        }
    }
    for (int step = 0; step < STEPS && s_failures == 0; step++)
    {
        List* list = &s_lists[Next(2)];
        uint32_t kind = list->count == 0 ? 0 : Next(8);
        switch (kind)
        {
        case 0:
        case 1:
        case 2:
            Insert(context, list);
            break;
        case 3:
            Remove(context, list);
            break;
        case 4:
        case 5:
            Move(context, list);
            break;
        case 6:
            if (Next(4) == 0)
            {
                Set(context, list, Next(ITEMS / 2));
            }
            break;
        default:
            Realize(context, list);
            break;
        }
        const muiLayoutInput input = {.availableWidth = 300.0f, .availableHeight = 400.0f};
        if (kind == 7 || Next(3) == 0)
        {
            CHECK(muiNode_ComputeLayout(context, root, &input) == mui_success, "layout");
            // The rows still bound are measured again: the items they are
            // of have their heights, also after a list was set anew.
            for (int i = 0; i < 2; i++)
            {
                for (int k = 0; k < ROWS; k++)
                {
                    uint32_t item = 0;
                    if (muiNode_GetBoundVirtualItem(context, s_lists[i].rows[k], &item) ==
                            mui_success &&
                        item < s_lists[i].count)
                    {
                        s_lists[i].extents[item] =
                            muiNode_GetRect(context, s_lists[i].rows[k]).height;
                    }
                }
            }
        }
        if (!Agrees(context, &s_lists[0]) || !Agrees(context, &s_lists[1]))
        {
            printf("run %u, step %d, kind %u\n", run, step, kind);
            CHECK(false, "every item where the array has it");
        }
    }
    muiDestroyContext(context);
}

int main(void)
{
    for (uint32_t run = 1; run <= RUNS && s_failures == 0; run++)
    {
        TestRun(run);
    }
    return s_failures == 0 ? 0 : 1;
}
