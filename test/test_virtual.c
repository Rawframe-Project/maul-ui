// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// Virtualization: windows from offsets, fixed and estimated extents,
// measured items, placing across and along lists, the content extent, the
// table's contract, and the work a scrolled list costs.

#include "test_harness.h"

#include "maul-ui/context.h"
#include "maul-ui/exit.h"
#include "maul-ui/interaction.h"
#include "maul-ui/layout.h"
#include "maul-ui/node.h"
#include "maul-ui/scroll.h"
#include "maul-ui/style.h"
#include "maul-ui/virtual.h"

#include <math.h>
#include <stddef.h>

static const muiNodeId s_nullNode = {0, 0};

static muiNodeId Node(muiContext* context, muiNodeId parent)
{
    muiNodeDef def = muiDefaultNodeDef();
    muiNodeId node = s_nullNode;
    CHECK(muiCreateNode(context, &def, &node) == mui_success, "node");
    if (parent.index1 != 0)
    {
        CHECK(muiNode_InsertChild(context, parent, node, s_nullNode) == mui_success, "insert");
    }
    return node;
}

// Sets a node's width and height; a negative one stays automatic.
static void Size(muiContext* context, muiNodeId node, float width, float height)
{
    muiLayoutStyle style = muiDefaultLayoutStyle();
    muiPropertyMask mask = MUI_PROPERTY_BIT(mui_propertyShrink);
    style.item.shrink = 0.0f;
    if (width >= 0.0f)
    {
        style.sizing.width = (muiDimension){0.0f, width, mui_dimensionValue};
        mask |= MUI_PROPERTY_BIT(mui_propertyWidth);
    }
    if (height >= 0.0f)
    {
        style.sizing.height = (muiDimension){0.0f, height, mui_dimensionValue};
        mask |= MUI_PROPERTY_BIT(mui_propertyHeight);
    }
    CHECK(muiNode_SetLayoutValues(context, node, &style, mask) == mui_success, "size");
}

// Makes a node scroll along an axis, its children in a column or a row,
// with padding all round and a direction.
static void Scrolls(muiContext* context, muiNodeId node, bool horizontal, float padding,
                    muiInlineDirection direction)
{
    muiLayoutStyle style = muiDefaultLayoutStyle();
    style.scrollAxes = horizontal ? mui_scrollHorizontal : mui_scrollVertical;
    style.container.direction = horizontal ? mui_flexRow : mui_flexColumn;
    style.padding = (muiEdges){padding, padding, padding, padding};
    style.textDirection = direction;
    CHECK(muiNode_SetLayoutValues(context, node, &style,
                                  MUI_PROPERTY_BIT(mui_propertyScrollAxes) |
                                      MUI_PROPERTY_BIT(mui_propertyFlexDirection) |
                                      MUI_PROPERTY_BIT(mui_propertyPaddingStart) |
                                      MUI_PROPERTY_BIT(mui_propertyPaddingEnd) |
                                      MUI_PROPERTY_BIT(mui_propertyPaddingTop) |
                                      MUI_PROPERTY_BIT(mui_propertyPaddingBottom) |
                                      MUI_PROPERTY_BIT(mui_propertyTextDirection)) == mui_success,
          "scrolls");
}

static void Layout(muiContext* context, muiNodeId root)
{
    const muiLayoutInput input = {400.0f, 300.0f, NULL, NULL, 0, NULL, {0, 0, 0, 0}};
    CHECK(muiNode_ComputeLayout(context, root, &input) == mui_success, "layout");
}

// How many windows changed since last asked.
static int Windows(muiContext* context)
{
    int count = 0;
    muiNotification record = {0};
    while (muiContext_TakeNotification(context, &record) == mui_success)
    {
        count += record.kind == mui_notificationWindowChanged;
    }
    return count;
}

static bool WindowIs(const muiContext* context, muiNodeId list, uint32_t first, uint32_t end)
{
    uint32_t a = 0;
    uint32_t b = 0;
    return muiNode_GetVirtualWindow(context, list, &a, &b) == mui_success && a == first && b == end;
}

static float ExtentOf(const muiContext* context, muiNodeId node, bool horizontal)
{
    muiSize extent = {0};
    CHECK(muiNode_GetScrollExtent(context, node, &extent) == mui_success, "extent");
    return horizontal ? extent.width : extent.height;
}

// A root of 400 by 300 and a list in it, 200 by 100, vertical unless
// horizontal, with padding.
typedef struct Scene
{
    muiContext* context;
    muiNodeId root;
    muiNodeId list;
} Scene;

static void MakeScene(Scene* scene, bool horizontal, float padding, muiInlineDirection direction,
                      const muiVirtualList* list)
{
    muiContextDef def = muiDefaultContextDef();
    *scene = (Scene){0};
    CHECK(muiCreateContext(&def, &scene->context) == mui_success, "context");
    muiContext* context = scene->context;
    scene->root = Node(context, s_nullNode);
    Size(context, scene->root, 400.0f, 300.0f);
    scene->list = Node(context, scene->root);
    Size(context, scene->list, 200.0f, 100.0f);
    Scrolls(context, scene->list, horizontal, padding, direction);
    CHECK(muiNode_SetVirtualList(context, scene->list, list) == mui_success, "list");
}

static muiVirtualList ListOf(uint32_t count, float extent, bool fixed, float gap, float overscan)
{
    muiVirtualList list = muiDefaultVirtualList();
    list.itemCount = count;
    list.extent = extent;
    list.fixed = fixed;
    list.gap = gap;
    list.overscan = overscan;
    return list;
}

// Realizes items first to end as children of the list, each sized as
// given (negative for automatic).
static void Realize(const Scene* scene, uint32_t first, uint32_t end, float width, float height,
                    muiNodeId* out)
{
    for (uint32_t i = first; i < end; i++)
    {
        muiNodeId item = Node(scene->context, scene->list);
        Size(scene->context, item, width, height);
        CHECK(muiNode_BindVirtualItem(scene->context, item, i) == mui_success, "bind");
        out[i - first] = item;
    }
}

static void TestEstimated(void)
{
    Scene scene;
    muiVirtualList list = ListOf(1000, 40.0f, false, 0.0f, 0.0f);
    MakeScene(&scene, false, 0.0f, mui_inlineInherit, &list);
    muiContext* context = scene.context;
    uint32_t first = 0;
    uint32_t end = 0;
    CHECK(muiNode_GetVirtualWindow(context, scene.list, &first, &end) == mui_empty,
          "no window before layout");
    Layout(context, scene.root);
    CHECK(WindowIs(context, scene.list, 0, 3) && Windows(context) == 1 &&
              ExtentOf(context, scene.list, false) == 40000.0f,
          "three items, all of them in the extent");
    // Realized at 50 each: measured, placed one after another.
    muiNodeId items[3];
    Realize(&scene, 0, 3, -1.0f, 50.0f, items);
    Layout(context, scene.root);
    CHECK(muiNode_GetRect(context, items[0]).y == 0.0f &&
              muiNode_GetRect(context, items[1]).y == 50.0f &&
              muiNode_GetRect(context, items[2]).y == 100.0f &&
              muiNode_GetRect(context, items[1]).width == 200.0f,
          "measured and placed, across the list");
    CHECK(ExtentOf(context, scene.list, false) == 40030.0f && WindowIs(context, scene.list, 0, 3) &&
              Windows(context) == 0,
          "the extent follows; the window stays");
    float offset = 0.0f;
    float extent = 0.0f;
    CHECK(muiNode_GetVirtualItem(context, scene.list, 5, &offset, &extent) == mui_success &&
              offset == 230.0f && extent == 40.0f,
          "an item after them, estimated");
    // Scrolled to 500: items from 3 on start at 150 + 40 per item.
    CHECK(muiNode_SetScroll(context, scene.list, 0.0f, 500.0f) == mui_success, "scrolled");
    Layout(context, scene.root);
    CHECK(WindowIs(context, scene.list, 11, 15) && Windows(context) == 1, "the window moves");
    // Far down, beyond anything realized.
    CHECK(muiNode_SetScroll(context, scene.list, 0.0f, 39900.0f) == mui_success, "the end");
    Layout(context, scene.root);
    CHECK(WindowIs(context, scene.list, 996, 1000), "the last items");
    muiDestroyContext(context);
}

// Items measured smaller than their estimate shorten the extent at the
// layout that measures them, as larger ones lengthen it.
static void TestShrunk(void)
{
    Scene scene;
    muiVirtualList list = ListOf(5, 40.0f, false, 0.0f, 0.0f);
    MakeScene(&scene, false, 0.0f, mui_inlineInherit, &list);
    muiContext* context = scene.context;
    Layout(context, scene.root);
    CHECK(ExtentOf(context, scene.list, false) == 200.0f, "five estimated");
    muiNodeId items[3];
    Realize(&scene, 0, 3, -1.0f, 20.0f, items);
    Layout(context, scene.root);
    CHECK(muiNode_GetRect(context, items[2]).y == 40.0f &&
              ExtentOf(context, scene.list, false) == 140.0f,
          "three measured at 20: shorter at once");
    Layout(context, scene.root);
    CHECK(ExtentOf(context, scene.list, false) == 140.0f, "and after");
    muiDestroyContext(context);
}

// An item estimated far above what it measures: the change, 10 - 1e30,
// rounds to -1e30 in the sums, which then lose the item; the item after
// it still begins where it ends.
static void TestMeasuredFarBelow(void)
{
    Scene scene;
    muiVirtualList list = ListOf(3, 1e30f, false, 0.0f, 0.0f);
    MakeScene(&scene, false, 0.0f, mui_inlineInherit, &list);
    muiContext* context = scene.context;
    Layout(context, scene.root);
    muiNodeId items[1];
    Realize(&scene, 0, 1, -1.0f, 10.0f, items);
    Layout(context, scene.root);
    float offset = -1.0f;
    float extent = -1.0f;
    CHECK(muiNode_GetVirtualItem(context, scene.list, 0, &offset, &extent) == mui_success &&
              offset == 0.0f && extent == 10.0f,
          "the measured item");
    CHECK(muiNode_GetVirtualItem(context, scene.list, 1, &offset, &extent) == mui_success &&
              offset == 10.0f && extent == 1e30f,
          "the next begins where it ends");
    CHECK(muiNode_GetVirtualItem(context, scene.list, 2, &offset, &extent) == mui_success &&
              offset == 1e30f,
          "and the one after that");
    muiDestroyContext(context);
}

// Four items estimated at 1e30, then item 2 measured at 10 and items 0
// and 1 at 0. Each measure keeps its own item's place, but a sum above
// them, which item 3's offset reads, lost item 2's 10 to rounding.
static void TestMeasuredFarBelowAbove(void)
{
    Scene scene;
    muiVirtualList list = ListOf(4, 1e30f, false, 0.0f, 0.0f);
    MakeScene(&scene, false, 0.0f, mui_inlineInherit, &list);
    muiContext* context = scene.context;
    Layout(context, scene.root);
    // Bound in this order, they are measured in this order.
    const uint32_t indexes[3] = {2, 0, 1};
    const float heights[3] = {10.0f, 0.0f, 0.0f};
    for (uint32_t i = 0; i < 3; i++)
    {
        muiNodeId item = Node(context, scene.list);
        Size(context, item, -1.0f, heights[i]);
        CHECK(muiNode_BindVirtualItem(context, item, indexes[i]) == mui_success, "bind");
    }
    Layout(context, scene.root);
    float offset = -1.0f;
    float extent = -1.0f;
    CHECK(muiNode_GetVirtualItem(context, scene.list, 2, &offset, &extent) == mui_success &&
              offset == 0.0f && extent == 10.0f,
          "item 2 after two empty items");
    CHECK(muiNode_GetVirtualItem(context, scene.list, 3, &offset, &extent) == mui_success &&
              offset == 10.0f && extent == 1e30f,
          "item 3 where item 2 ends");
    muiDestroyContext(context);
}

// A list's extent is its items' length, not where its bound nodes were
// placed before: one bound to the last of ten items and popped by its
// exit, which keeps the rectangle it had through layout, then rebound
// after the list is cut to three, leaves the extent at the viewport,
// layout after layout.
static void TestRebound(void)
{
    Scene scene;
    muiVirtualList list = ListOf(10, 20.0f, true, 0.0f, 0.0f);
    MakeScene(&scene, false, 0.0f, mui_inlineInherit, &list);
    muiContext* context = scene.context;
    muiNodeId item[1];
    Realize(&scene, 9, 10, -1.0f, 20.0f, item);
    Layout(context, scene.root);
    CHECK(muiNode_GetRect(context, item[0]).y == 180.0f &&
              ExtentOf(context, scene.list, false) == 200.0f,
          "the last of ten");
    muiInteractionStyle pop = muiDefaultInteractionStyle();
    pop.exitLayout = mui_exitPop;
    CHECK(muiNode_SetInteractionValues(context, item[0], &pop,
                                       MUI_PROPERTY_BIT(mui_propertyExitLayout)) == mui_success &&
              muiNode_BeginExit(context, item[0]) == mui_success,
          "popped");
    list.itemCount = 3;
    CHECK(muiNode_SetVirtualList(context, scene.list, &list) == mui_success &&
              muiNode_BindVirtualItem(context, item[0], 2) == mui_success,
          "cut to three, rebound");
    Layout(context, scene.root);
    CHECK(muiNode_GetRect(context, item[0]).y == 40.0f &&
              ExtentOf(context, scene.list, false) == 100.0f,
          "the viewport");
    Layout(context, scene.root);
    CHECK(ExtentOf(context, scene.list, false) == 100.0f, "and after");
    muiDestroyContext(context);
}

static void TestFixed(void)
{
    Scene scene;
    muiVirtualList list = ListOf(100000, 20.0f, true, 0.0f, 0.0f);
    MakeScene(&scene, false, 0.0f, mui_inlineInherit, &list);
    muiContext* context = scene.context;
    Layout(context, scene.root);
    CHECK(ExtentOf(context, scene.list, false) == 2000000.0f && WindowIs(context, scene.list, 0, 6),
          "a hundred thousand rows");
    CHECK(muiNode_SetScroll(context, scene.list, 0.0f, 1000000.0f) == mui_success, "halfway");
    Layout(context, scene.root);
    CHECK(WindowIs(context, scene.list, 50000, 50006), "the window there");
    // A realized row of another height is placed but not measured.
    muiNodeId row[1];
    Realize(&scene, 50000, 50001, -1.0f, 35.0f, row);
    Layout(context, scene.root);
    float offset = 0.0f;
    float extent = 0.0f;
    // Its rectangle is from an origin near what is shown, a multiple of
    // 262,144.
    float x = 0.0f;
    float y = 0.0f;
    CHECK(muiNode_GetRect(context, row[0]).y == 1000000.0f - 2.0f * 262144.0f &&
              muiNode_MapToRoot(context, row[0], 0.0f, 0.0f, &x, &y) == mui_success && y == 0.0f &&
              muiNode_GetVirtualItem(context, scene.list, 50001, &offset, &extent) == mui_success &&
              offset == 1000020.0f && extent == 20.0f,
          "fixed stays fixed");
    muiDestroyContext(context);
}

static void TestGapAndOverscan(void)
{
    Scene scene;
    muiVirtualList list = ListOf(100, 40.0f, false, 10.0f, 30.0f);
    MakeScene(&scene, false, 10.0f, mui_inlineInherit, &list);
    muiContext* context = scene.context;
    Layout(context, scene.root);
    // The viewport from -10 to 90 in the items' space, widened to 120.
    CHECK(WindowIs(context, scene.list, 0, 3) && ExtentOf(context, scene.list, false) == 5010.0f,
          "items at 0, 50 and 100; 100 lengths and 99 gaps between paddings");
    muiNodeId items[3];
    Realize(&scene, 0, 3, -1.0f, -1.0f, items);
    Layout(context, scene.root);
    // Measured as 0 at once: items at 0, 10 and 20, inside the padding.
    CHECK(muiNode_GetRect(context, items[1]).y == 20.0f &&
              muiNode_GetRect(context, items[1]).x == 10.0f &&
              muiNode_GetRect(context, items[1]).width == 180.0f &&
              muiNode_GetRect(context, items[1]).height == 0.0f,
          "inside the padding, empty items measured as 0");
    CHECK(muiNode_SetScroll(context, scene.list, 0.0f, 300.0f) == mui_success, "scrolled");
    Layout(context, scene.root);
    // Items 0 to 2 are 0 long now: 0, 10, 20; then 30 + 50 per item; the
    // viewport from 290, widened to 260 and 420.
    CHECK(WindowIs(context, scene.list, 7, 11), "the window over measured and estimated items");
    muiDestroyContext(context);
}

static void TestHorizontal(void)
{
    Scene scene;
    muiVirtualList list = ListOf(10, 60.0f, true, 0.0f, 0.0f);
    list.axis = mui_axisHorizontal;
    MakeScene(&scene, true, 0.0f, mui_inlineInherit, &list);
    muiContext* context = scene.context;
    Layout(context, scene.root);
    muiNodeId items[4];
    Realize(&scene, 0, 4, 60.0f, -1.0f, items);
    Layout(context, scene.root);
    CHECK(WindowIs(context, scene.list, 0, 4) && ExtentOf(context, scene.list, true) == 600.0f &&
              muiNode_GetRect(context, items[1]).x == 60.0f &&
              muiNode_GetRect(context, items[1]).height == 100.0f,
          "left to right, stretched down");
    muiDestroyContext(context);
    MakeScene(&scene, true, 0.0f, mui_inlineRightToLeft, &list);
    context = scene.context;
    Layout(context, scene.root);
    Realize(&scene, 0, 4, 60.0f, -1.0f, items);
    Layout(context, scene.root);
    CHECK(muiNode_GetRect(context, items[0]).x == 140.0f &&
              muiNode_GetRect(context, items[1]).x == 80.0f,
          "right to left from the right");
    muiDestroyContext(context);
    // A reversed column places its items from its bottom, its origin.
    list = ListOf(10, 30.0f, true, 0.0f, 0.0f);
    MakeScene(&scene, false, 0.0f, mui_inlineInherit, &list);
    context = scene.context;
    muiLayoutStyle style = muiDefaultLayoutStyle();
    style.container.direction = mui_flexColumnReverse;
    CHECK(muiNode_SetLayoutValues(context, scene.list, &style,
                                  MUI_PROPERTY_BIT(mui_propertyFlexDirection)) == mui_success,
          "reversed");
    Layout(context, scene.root);
    Realize(&scene, 0, 2, -1.0f, 30.0f, items);
    Layout(context, scene.root);
    CHECK(muiNode_GetRect(context, items[0]).y == 70.0f &&
              muiNode_GetRect(context, items[1]).y == 40.0f,
          "a reversed column from the bottom");
    muiDestroyContext(context);
}

static void TestBinding(void)
{
    Scene scene;
    muiVirtualList list = ListOf(10, 40.0f, false, 0.0f, 0.0f);
    MakeScene(&scene, false, 0.0f, mui_inlineInherit, &list);
    muiContext* context = scene.context;
    muiNodeId item = Node(context, scene.list);
    Size(context, item, -1.0f, 30.0f);
    muiNodeId flow = Node(context, scene.list);
    Size(context, flow, -1.0f, 30.0f);
    uint64_t misuse = muiContext_GetMisuse(context);
    CHECK(muiNode_BindVirtualItem(context, item, 10) == mui_errorInvalid &&
              muiNode_BindVirtualItem(context, scene.root, 0) == mui_errorInvalid &&
              muiNode_BindVirtualItem(context, s_nullNode, 0) == mui_errorInvalid &&
              muiNode_BindVirtualItem(NULL, item, 0) == mui_errorInvalid &&
              muiNode_UnbindVirtualItem(NULL, item) == mui_errorInvalid &&
              muiNode_UnbindVirtualItem(context, s_nullNode) == mui_errorInvalid &&
              muiContext_GetMisuse(context) == misuse + 4,
          "refused");
    CHECK(muiNode_BindVirtualItem(context, item, 4) == mui_success, "bound");
    Layout(context, scene.root);
    CHECK(muiNode_GetRect(context, item).y == 160.0f && muiNode_GetRect(context, flow).y == 0.0f,
          "out of the flow, at its offset");
    CHECK(muiNode_UnbindVirtualItem(context, item) == mui_success &&
              muiNode_UnbindVirtualItem(context, item) == mui_success,
          "unbound, twice");
    Layout(context, scene.root);
    CHECK(muiNode_GetRect(context, item).y == 0.0f && muiNode_GetRect(context, flow).y == 30.0f,
          "back in the flow");
    // A node reusing a destroyed one's slot is not bound.
    CHECK(muiNode_BindVirtualItem(context, item, 2) == mui_success &&
              muiDestroyNode(context, item) == mui_success,
          "destroyed bound");
    muiNodeId fresh = Node(context, scene.list);
    Size(context, fresh, -1.0f, 30.0f);
    Layout(context, scene.root);
    CHECK(fresh.index1 == item.index1 && muiNode_GetRect(context, fresh).y == 30.0f,
          "a new node in the flow");
    muiDestroyContext(context);
}

static void TestEdges(void)
{
    // Four items: measuring the first updates the tree's root.
    Scene scene;
    muiVirtualList list = ListOf(4, 40.0f, false, 0.0f, 0.0f);
    MakeScene(&scene, false, 0.0f, mui_inlineInherit, &list);
    muiContext* context = scene.context;
    Layout(context, scene.root);
    muiNodeId items[3];
    Realize(&scene, 0, 1, -1.0f, 50.0f, items);
    Layout(context, scene.root);
    CHECK(ExtentOf(context, scene.list, false) == 170.0f, "four items, one of 50");
    // Set anew smaller: the extent shrinks; an item past the count is
    // left alone, nothing read or written past the list.
    CHECK(muiNode_BindVirtualItem(context, items[0], 3) == mui_success, "item 3");
    list.itemCount = 2;
    CHECK(muiNode_SetVirtualList(context, scene.list, &list) == mui_success, "two");
    muiNodeId other = Node(context, scene.root);
    muiVirtualList others = ListOf(10, 40.0f, false, 0.0f, 0.0f);
    CHECK(muiNode_SetVirtualList(context, other, &others) == mui_success, "another list after");
    Layout(context, scene.root);
    float offset = 0.0f;
    float extent = 0.0f;
    CHECK(ExtentOf(context, scene.list, false) == 100.0f &&
              muiNode_GetRect(context, items[0]).y == 0.0f &&
              muiNode_GetVirtualItem(context, other, 1, &offset, &extent) == mui_success &&
              extent == 40.0f && offset == 40.0f,
          "shrunk, the stale item where layout put it, the other list untouched");
    // Cleared: back to its own content.
    CHECK(muiNode_ClearVirtualList(context, scene.list) == mui_success, "cleared");
    Layout(context, scene.root);
    CHECK(ExtentOf(context, scene.list, false) == 100.0f, "the padding box");
    // No items: an empty window, still reported.
    list.itemCount = 0;
    (void)Windows(context);
    CHECK(muiNode_SetVirtualList(context, scene.list, &list) == mui_success, "empty");
    Layout(context, scene.root);
    CHECK(Windows(context) >= 1 && WindowIs(context, scene.list, 0, 0), "reported empty");
    muiDestroyContext(context);
}

static void TestFixedEdges(void)
{
    // Fixed with a gap and overscan: 20 long, 5 between, 30 beyond.
    Scene scene;
    muiVirtualList list = ListOf(100, 20.0f, true, 5.0f, 30.0f);
    MakeScene(&scene, false, 0.0f, mui_inlineInherit, &list);
    muiContext* context = scene.context;
    Layout(context, scene.root);
    float offset = 0.0f;
    float extent = 0.0f;
    CHECK(WindowIs(context, scene.list, 0, 6) && ExtentOf(context, scene.list, false) == 2495.0f &&
              muiNode_GetVirtualItem(context, scene.list, 4, &offset, &extent) == mui_success &&
              offset == 100.0f,
          "places of 25");
    // An overscan beyond everything: the whole list.
    list.overscan = 1e30f;
    CHECK(muiNode_SetVirtualList(context, scene.list, &list) == mui_success, "huge overscan");
    Layout(context, scene.root);
    CHECK(WindowIs(context, scene.list, 0, 100), "every item");
    muiDestroyContext(context);
}

// The most items a list has: one more is refused, and the last of as many
// keeps its binding, an index plus 1 below the mark of a removed item.
static void TestMostItems(void)
{
    Scene scene;
    muiVirtualList list = ListOf(MUI_MAX_VIRTUAL_ITEMS, 20.0f, true, 0.0f, 0.0f);
    MakeScene(&scene, false, 0.0f, mui_inlineInherit, &list);
    muiContext* context = scene.context;
    muiNodeId child = Node(context, scene.list);
    uint32_t index = 0;
    CHECK(muiNode_BindVirtualItem(context, child, MUI_MAX_VIRTUAL_ITEMS - 1) == mui_success &&
              muiNode_GetBoundVirtualItem(context, child, &index) == mui_success &&
              index == MUI_MAX_VIRTUAL_ITEMS - 1,
          "the last item keeps its binding");
    uint64_t misuse = muiContext_GetMisuse(context);
    CHECK(muiNode_InsertVirtualItems(context, scene.list, 0, 1) == mui_errorLimit &&
              muiContext_GetMisuse(context) == misuse + 1,
          "one more inserted, counted");
    list.itemCount = UINT32_MAX;
    CHECK(muiNode_SetVirtualList(context, scene.list, &list) == mui_errorLimit &&
              muiContext_GetMisuse(context) == misuse + 2,
          "one more set, counted");
    muiDestroyContext(context);
}

static void TestLargeEstimated(void)
{
    // 1024 items, a power of two: the tree's full depth.
    Scene scene;
    muiVirtualList list = ListOf(1024, 40.0f, false, 0.0f, 0.0f);
    MakeScene(&scene, false, 0.0f, mui_inlineInherit, &list);
    muiContext* context = scene.context;
    Layout(context, scene.root);
    CHECK(muiNode_SetScroll(context, scene.list, 0.0f, 40860.0f) == mui_success, "the end");
    Layout(context, scene.root);
    CHECK(WindowIs(context, scene.list, 1021, 1024), "the last items");
    // Scrolled far from the items realized, then laid out anew: the offset
    // holds, though the children reach no further than the top.
    muiNodeId rows[3];
    Realize(&scene, 0, 3, -1.0f, 40.0f, rows);
    Layout(context, scene.root);
    CHECK(muiNode_SetScroll(context, scene.list, 0.0f, 20000.0f) == mui_success, "the middle");
    Size(context, scene.list, 210.0f, 100.0f);
    Layout(context, scene.root);
    float x = 0.0f;
    float y = 0.0f;
    CHECK(muiNode_GetScroll(context, scene.list, &x, &y) == mui_success && y == 20000.0f &&
              WindowIs(context, scene.list, 500, 503),
          "not clamped to what exists");
    muiDestroyContext(context);
}

static void TestStorageBack(void)
{
    muiContextDef def = muiDefaultContextDef();
    def.limits.virtualItems = 100;
    muiContext* context = NULL;
    CHECK(muiCreateContext(&def, &context) == mui_success, "context");
    muiNodeId a = Node(context, s_nullNode);
    muiNodeId b = Node(context, s_nullNode);
    muiVirtualList list = ListOf(60, 40.0f, false, 0.0f, 0.0f);
    CHECK(muiNode_SetVirtualList(context, a, &list) == mui_success &&
              muiDestroyNode(context, a) == mui_success &&
              muiNode_SetVirtualList(context, b, &list) == mui_success,
          "a destroyed list's items taken back, its entry not needed");
    muiDestroyContext(context);
}

static void TestSetAnew(void)
{
    // Ten items, then one: the extent shrinks with nothing else changed;
    // ten again, then cleared: the padding box.
    Scene scene;
    muiVirtualList list = ListOf(10, 40.0f, false, 0.0f, 0.0f);
    MakeScene(&scene, false, 0.0f, mui_inlineInherit, &list);
    muiContext* context = scene.context;
    muiNodeId item[1];
    Realize(&scene, 0, 1, -1.0f, 40.0f, item);
    Layout(context, scene.root);
    CHECK(ExtentOf(context, scene.list, false) == 400.0f, "ten");
    list.itemCount = 1;
    CHECK(muiNode_SetVirtualList(context, scene.list, &list) == mui_success, "one");
    Layout(context, scene.root);
    CHECK(ExtentOf(context, scene.list, false) == 100.0f, "the padding box");
    list.itemCount = 10;
    CHECK(muiNode_SetVirtualList(context, scene.list, &list) == mui_success, "ten again");
    Layout(context, scene.root);
    CHECK(ExtentOf(context, scene.list, false) == 400.0f &&
              muiNode_ClearVirtualList(context, scene.list) == mui_success,
          "cleared");
    Layout(context, scene.root);
    CHECK(ExtentOf(context, scene.list, false) == 100.0f, "the padding box again");
    muiDestroyContext(context);
}

static void TestOtherRoot(void)
{
    // A list in another tree is neither placed nor windowed by this one's
    // layout.
    Scene scene;
    muiVirtualList list = ListOf(10, 40.0f, false, 0.0f, 0.0f);
    MakeScene(&scene, false, 0.0f, mui_inlineInherit, &list);
    muiContext* context = scene.context;
    CHECK(muiNode_Detach(context, scene.list) == mui_success, "its own tree");
    muiNodeId item = Node(context, scene.list);
    Size(context, item, -1.0f, 40.0f);
    CHECK(muiNode_BindVirtualItem(context, item, 2) == mui_success, "item 2");
    Layout(context, scene.root);
    uint32_t first = 0;
    uint32_t end = 0;
    CHECK(muiNode_GetVirtualWindow(context, scene.list, &first, &end) == mui_empty &&
              muiNode_GetRect(context, item).y == 0.0f,
          "untouched");
    Layout(context, scene.list);
    CHECK(WindowIs(context, scene.list, 0, 3) && muiNode_GetRect(context, item).y == 80.0f,
          "by its own");
    muiDestroyContext(context);
}

static float ScrollY(const muiContext* context, muiNodeId node)
{
    float x = 0.0f;
    float y = 0.0f;
    CHECK(muiNode_GetScroll(context, node, &x, &y) == mui_success, "scroll");
    return y;
}

static bool ItemIs(const muiContext* context, muiNodeId node, uint32_t index)
{
    uint32_t got = 0;
    return muiNode_GetBoundVirtualItem(context, node, &got) == mui_success && got == index;
}

static void TestEdits(void)
{
    // A thousand items of 40 scrolled to 400; items 10 to 12 realized.
    Scene scene;
    muiVirtualList list = ListOf(1000, 40.0f, false, 0.0f, 0.0f);
    MakeScene(&scene, false, 0.0f, mui_inlineInherit, &list);
    muiContext* context = scene.context;
    Layout(context, scene.root);
    CHECK(muiNode_SetScroll(context, scene.list, 0.0f, 400.0f) == mui_success, "scrolled");
    muiNodeId items[3];
    Realize(&scene, 10, 13, -1.0f, 40.0f, items);
    Layout(context, scene.root);
    CHECK(WindowIs(context, scene.list, 10, 13) && muiNode_GetRect(context, items[0]).y == 400.0f,
          "shown");
    // Two inserted above: the offset follows, the items with it.
    CHECK(muiNode_InsertVirtualItems(context, scene.list, 0, 2) == mui_success &&
              ScrollY(context, scene.list) == 480.0f && ItemIs(context, items[0], 12) &&
              ItemIs(context, items[2], 14),
          "inserted above");
    Layout(context, scene.root);
    CHECK(muiNode_GetRect(context, items[0]).y == 480.0f && WindowIs(context, scene.list, 12, 15),
          "the same view");
    // Below: nothing moves.
    CHECK(muiNode_InsertVirtualItems(context, scene.list, 100, 5) == mui_success &&
              ScrollY(context, scene.list) == 480.0f && ItemIs(context, items[0], 12),
          "inserted below");
    // Removed above: back.
    CHECK(muiNode_RemoveVirtualItems(context, scene.list, 0, 2) == mui_success &&
              ScrollY(context, scene.list) == 400.0f && ItemIs(context, items[0], 10),
          "removed above");
    // Removed across the viewport's start: back to where they began.
    CHECK(muiNode_RemoveVirtualItems(context, scene.list, 9, 2) == mui_success &&
              ScrollY(context, scene.list) == 360.0f && ItemIs(context, items[1], 9) &&
              ItemIs(context, items[2], 10),
          "removed across");
    uint32_t index = 0;
    CHECK(muiNode_GetBoundVirtualItem(context, items[0], &index) == mui_empty,
          "its node placed nowhere");
    CHECK(muiNode_InsertVirtualItems(context, scene.list, 900, 2) == mui_success &&
              muiNode_GetBoundVirtualItem(context, items[0], &index) == mui_empty &&
              muiNode_RemoveVirtualItems(context, scene.list, 900, 2) == mui_success,
          "still nowhere after an insertion");
    Layout(context, scene.root);
    CHECK(muiNode_GetRect(context, items[1]).y == 360.0f, "the next item there");
    // Moved from above to below, and back.
    CHECK(muiNode_MoveVirtualItem(context, scene.list, 0, 500) == mui_success &&
              ScrollY(context, scene.list) == 320.0f && ItemIs(context, items[1], 8),
          "moved out from above");
    CHECK(muiNode_MoveVirtualItem(context, scene.list, 500, 0) == mui_success &&
              ScrollY(context, scene.list) == 360.0f && ItemIs(context, items[1], 9),
          "moved back above");
    // A bound item moved: its node follows.
    CHECK(muiNode_MoveVirtualItem(context, scene.list, 9, 20) == mui_success &&
              ItemIs(context, items[1], 20) && ItemIs(context, items[2], 9) &&
              ScrollY(context, scene.list) == 360.0f,
          "moved below, its node with it");
    CHECK(muiNode_MoveVirtualItem(context, scene.list, 3, 3) == mui_success, "nowhere");
    muiDestroyContext(context);
}

// A child of the list bound to no item is passed over by every edit, and
// stays bound to none.
static void TestEditsPassUnboundChildren(void)
{
    Scene scene;
    muiVirtualList list = ListOf(100, 40.0f, false, 0.0f, 0.0f);
    MakeScene(&scene, false, 0.0f, mui_inlineInherit, &list);
    muiContext* context = scene.context;
    muiNodeId unbound = Node(context, scene.list);
    muiNodeId items[2];
    Realize(&scene, 0, 2, -1.0f, 40.0f, items);
    uint32_t index = 0;
    CHECK(muiNode_InsertVirtualItems(context, scene.list, 0, 1) == mui_success &&
              ItemIs(context, items[0], 1) &&
              muiNode_GetBoundVirtualItem(context, unbound, &index) == mui_empty,
          "inserted");
    CHECK(muiNode_RemoveVirtualItems(context, scene.list, 0, 1) == mui_success &&
              ItemIs(context, items[0], 0) &&
              muiNode_GetBoundVirtualItem(context, unbound, &index) == mui_empty,
          "removed");
    CHECK(muiNode_MoveVirtualItem(context, scene.list, 0, 1) == mui_success &&
              ItemIs(context, items[0], 1) && ItemIs(context, items[1], 0) &&
              muiNode_GetBoundVirtualItem(context, unbound, &index) == mui_empty,
          "moved");
    muiDestroyContext(context);
}

static void TestAnchoring(void)
{
    // Items above the viewport measured larger move it on; a list set
    // anew keeps its first shown item where it was.
    Scene scene;
    muiVirtualList list = ListOf(1000, 40.0f, false, 0.0f, 0.0f);
    MakeScene(&scene, false, 0.0f, mui_inlineInherit, &list);
    muiContext* context = scene.context;
    Layout(context, scene.root);
    CHECK(muiNode_SetScroll(context, scene.list, 0.0f, 410.0f) == mui_success, "scrolled");
    muiNodeId above[1];
    Realize(&scene, 5, 6, -1.0f, 60.0f, above);
    muiNodeId shown[1];
    Realize(&scene, 10, 11, -1.0f, 40.0f, shown);
    Layout(context, scene.root);
    CHECK(ScrollY(context, scene.list) == 430.0f && muiNode_GetRect(context, shown[0]).y == 420.0f,
          "20 more above: moved by 20");
    // Set anew, as after a reload; the shown item's node bound to its new
    // index, 700: it stays 10 above the viewport's start.
    list.itemCount = 2000;
    CHECK(muiNode_SetVirtualList(context, scene.list, &list) == mui_success &&
              muiNode_BindVirtualItem(context, shown[0], 700) == mui_success &&
              muiNode_UnbindVirtualItem(context, above[0]) == mui_success,
          "reloaded");
    Layout(context, scene.root);
    CHECK(ScrollY(context, scene.list) == 28010.0f &&
              muiNode_GetRect(context, shown[0]).y == 28000.0f,
          "where it was");
    // Set anew with its node bound nowhere: the offset stays.
    CHECK(muiNode_SetVirtualList(context, scene.list, &list) == mui_success &&
              muiNode_UnbindVirtualItem(context, shown[0]) == mui_success,
          "again");
    Layout(context, scene.root);
    CHECK(ScrollY(context, scene.list) == 28010.0f, "kept");
    muiDestroyContext(context);
}

static void TestEditContract(void)
{
    muiContextDef def = muiDefaultContextDef();
    def.limits.virtualItems = 20;
    muiContext* context = NULL;
    CHECK(muiCreateContext(&def, &context) == mui_success, "context");
    muiNodeId a = Node(context, s_nullNode);
    muiNodeId b = Node(context, s_nullNode);
    muiVirtualList list = ListOf(10, 40.0f, false, 0.0f, 0.0f);
    CHECK(muiNode_SetVirtualList(context, a, &list) == mui_success, "ten");
    uint64_t misuse = muiContext_GetMisuse(context);
    CHECK(muiNode_InsertVirtualItems(context, a, 11, 1) == mui_errorInvalid &&
              muiNode_InsertVirtualItems(context, a, 0, 0) == mui_errorInvalid &&
              muiNode_InsertVirtualItems(context, a, 0, MUI_MAX_VIRTUAL_ITEMS - 9u) ==
                  mui_errorLimit &&
              muiNode_RemoveVirtualItems(context, a, 10, 1) == mui_errorInvalid &&
              muiNode_RemoveVirtualItems(context, a, 5, 0) == mui_errorInvalid &&
              muiNode_RemoveVirtualItems(context, a, 5, 6) == mui_errorInvalid &&
              muiNode_MoveVirtualItem(context, a, 10, 0) == mui_errorInvalid &&
              muiNode_MoveVirtualItem(context, a, 0, 10) == mui_errorInvalid &&
              muiContext_GetMisuse(context) == misuse + 8,
          "refused");
    CHECK(muiNode_InsertVirtualItems(context, b, 0, 1) == mui_empty &&
              muiNode_RemoveVirtualItems(context, b, 0, 1) == mui_empty &&
              muiNode_MoveVirtualItem(context, b, 0, 1) == mui_empty &&
              muiNode_InsertVirtualItems(NULL, a, 0, 1) == mui_errorInvalid &&
              muiNode_RemoveVirtualItems(NULL, a, 0, 1) == mui_errorInvalid &&
              muiNode_MoveVirtualItem(NULL, a, 0, 1) == mui_errorInvalid,
          "not a list");
    // Grown in place, then moved past another list, then out of room.
    CHECK(muiNode_InsertVirtualItems(context, a, 10, 5) == mui_success, "fifteen in place");
    list.itemCount = 3;
    CHECK(muiNode_SetVirtualList(context, b, &list) == mui_success, "three after");
    CHECK(muiNode_InsertVirtualItems(context, a, 0, 3) == mui_errorCapacity, "no room");
    CHECK(muiNode_RemoveVirtualItems(context, a, 0, 13) == mui_success &&
              muiNode_InsertVirtualItems(context, a, 2, 1) == mui_success,
          "two, then three");
    float offset = 0.0f;
    float extent = 0.0f;
    CHECK(muiNode_GetVirtualItem(context, a, 2, &offset, &extent) == mui_success &&
              offset == 80.0f && extent == 40.0f,
          "estimated");
    uint32_t index = 0;
    CHECK(muiNode_GetBoundVirtualItem(context, a, NULL) == mui_errorInvalid &&
              muiNode_GetBoundVirtualItem(NULL, a, &index) == mui_errorInvalid &&
              muiNode_GetBoundVirtualItem(context, s_nullNode, &index) == mui_errorInvalid &&
              muiNode_GetBoundVirtualItem(context, a, &index) == mui_empty,
          "items read");
    muiDestroyContext(context);
}

static void TestEditEdges(void)
{
    Scene scene;
    muiVirtualList list = ListOf(1000, 40.0f, false, 0.0f, 0.0f);
    MakeScene(&scene, false, 0.0f, mui_inlineInherit, &list);
    muiContext* context = scene.context;
    Layout(context, scene.root);
    CHECK(muiNode_SetScroll(context, scene.list, 0.0f, 400.0f) == mui_success, "scrolled");
    muiNodeId items[3];
    Realize(&scene, 10, 13, -1.0f, 40.0f, items);
    Layout(context, scene.root);
    Layout(context, scene.root);
    CHECK(!muiNode_IsUpdatePending(context, scene.root), "settled");
    CHECK(muiNode_InsertVirtualItems(context, scene.list, 900, 1) == mui_success &&
              muiNode_IsUpdatePending(context, scene.root),
          "an edit asks for a layout");
    Layout(context, scene.root);
    // Inserted at the item shown first: no shift, the new items shown, the
    // item and its node after them.
    CHECK(muiNode_InsertVirtualItems(context, scene.list, 10, 2) == mui_success &&
              ScrollY(context, scene.list) == 400.0f && ItemIs(context, items[0], 12),
          "inserted at the viewport's start");
    // Not below 0: an item moved out from above an offset of 20.
    CHECK(muiNode_SetScroll(context, scene.list, 0.0f, 20.0f) == mui_success &&
              muiNode_MoveVirtualItem(context, scene.list, 0, 500) == mui_success &&
              ScrollY(context, scene.list) == 0.0f,
          "not below 0");
    muiDestroyContext(context);
    // Room taken back from a destroyed list for an insertion.
    muiContextDef def = muiDefaultContextDef();
    def.limits.virtualItems = 30;
    CHECK(muiCreateContext(&def, &context) == mui_success, "context");
    muiNodeId a = Node(context, s_nullNode);
    muiNodeId b = Node(context, s_nullNode);
    muiNodeId c = Node(context, s_nullNode);
    list.itemCount = 10;
    CHECK(muiNode_SetVirtualList(context, a, &list) == mui_success &&
              muiNode_SetVirtualList(context, b, &list) == mui_success,
          "a and b");
    list.itemCount = 5;
    CHECK(muiNode_SetVirtualList(context, c, &list) == mui_success &&
              muiDestroyNode(context, b) == mui_success &&
              muiNode_InsertVirtualItems(context, a, 10, 10) == mui_success,
          "a grows into b's room");
    muiDestroyContext(context);
}

static void TestAnchorEdges(void)
{
    // Items 9 to 11 bound, 9 ending where the viewport starts.
    Scene scene;
    muiVirtualList list = ListOf(1000, 40.0f, false, 0.0f, 0.0f);
    MakeScene(&scene, false, 0.0f, mui_inlineInherit, &list);
    muiContext* context = scene.context;
    Layout(context, scene.root);
    CHECK(muiNode_SetScroll(context, scene.list, 0.0f, 400.0f) == mui_success, "scrolled");
    muiNodeId items[3];
    Realize(&scene, 9, 12, -1.0f, 40.0f, items);
    Layout(context, scene.root);
    // Reloaded, the three bound far apart: item 10 was shown first.
    list.itemCount = 2000;
    CHECK(muiNode_SetVirtualList(context, scene.list, &list) == mui_success &&
              muiNode_BindVirtualItem(context, items[0], 100) == mui_success &&
              muiNode_BindVirtualItem(context, items[1], 700) == mui_success &&
              muiNode_BindVirtualItem(context, items[2], 1500) == mui_success,
          "reloaded");
    Layout(context, scene.root);
    CHECK(ScrollY(context, scene.list) == 28000.0f, "item 10's node, now 700, where it was");
    // Once only: scrolled away, it stays away.
    CHECK(muiNode_SetScroll(context, scene.list, 0.0f, 1000.0f) == mui_success, "away");
    Layout(context, scene.root);
    CHECK(ScrollY(context, scene.list) == 1000.0f, "not pulled back");
    // Its node bound past the new count: no anchor; layout clamps.
    CHECK(muiNode_SetScroll(context, scene.list, 0.0f, 28000.0f) == mui_success, "back");
    Layout(context, scene.root);
    list.itemCount = 100;
    CHECK(muiNode_SetVirtualList(context, scene.list, &list) == mui_success, "fewer");
    Layout(context, scene.root);
    Layout(context, scene.root);
    CHECK(ScrollY(context, scene.list) == 3900.0f, "clamped to the end");
    muiDestroyContext(context);
    // Set anew before any layout: nothing to keep.
    MakeScene(&scene, false, 0.0f, mui_inlineInherit, &list);
    context = scene.context;
    muiNodeId node = Node(context, scene.list);
    CHECK(muiNode_BindVirtualItem(context, node, 5) == mui_success &&
              muiNode_SetVirtualList(context, scene.list, &list) == mui_success &&
              muiNode_BindVirtualItem(context, node, 50) == mui_success,
          "set anew unshown");
    Layout(context, scene.root);
    CHECK(ScrollY(context, scene.list) == 0.0f, "no anchor");
    muiDestroyContext(context);
}

static void TestContract(void)
{
    muiContextDef def = muiDefaultContextDef();
    CHECK(def.limits.virtualLists == 8 && def.limits.virtualItems == 16384, "the defaults");
    def.limits.virtualLists = 2;
    def.limits.virtualItems = 100;
    muiContext* context = NULL;
    CHECK(muiCreateContext(&def, &context) == mui_success, "context");
    muiNodeId a = Node(context, s_nullNode);
    muiNodeId b = Node(context, s_nullNode);
    muiNodeId c = Node(context, s_nullNode);
    muiVirtualList list = muiDefaultVirtualList();
    CHECK(list.itemCount == 0 && list.axis == mui_axisVertical && list.extent == 40.0f &&
              !list.fixed && list.gap == 0.0f && list.overscan == 200.0f,
          "default");
    uint64_t misuse = muiContext_GetMisuse(context);
    muiVirtualList bad = list;
    bad.extent = 0.0f;
    CHECK(muiNode_SetVirtualList(context, a, &bad) == mui_errorInvalid, "no extent");
    bad.extent = NAN;
    CHECK(muiNode_SetVirtualList(context, a, &bad) == mui_errorInvalid, "a NaN");
    bad = list;
    bad.gap = -1.0f;
    CHECK(muiNode_SetVirtualList(context, a, &bad) == mui_errorInvalid, "a gap");
    bad = list;
    bad.overscan = INFINITY;
    CHECK(muiNode_SetVirtualList(context, a, &bad) == mui_errorInvalid, "an overscan");
    bad = list;
    bad.axis = mui_axisVertical + 1;
    CHECK(muiNode_SetVirtualList(context, a, &bad) == mui_errorInvalid, "an axis");
    CHECK(muiNode_SetVirtualList(context, a, NULL) == mui_errorInvalid &&
              muiNode_SetVirtualList(context, s_nullNode, &list) == mui_errorInvalid &&
              muiNode_SetVirtualList(NULL, a, &list) == mui_errorInvalid &&
              muiContext_GetMisuse(context) == misuse + 7,
          "counted");
    // Items: 60 and 50 do not fit 100 together; fixed lists take none.
    list.itemCount = 60;
    CHECK(muiNode_SetVirtualList(context, a, &list) == mui_success, "60");
    list.itemCount = 50;
    CHECK(muiNode_SetVirtualList(context, b, &list) == mui_errorCapacity, "50 more");
    list.itemCount = 40;
    CHECK(muiNode_SetVirtualList(context, b, &list) == mui_success, "40 more");
    muiVirtualList fixed = ListOf(1000000, 10.0f, true, 0.0f, 0.0f);
    CHECK(muiNode_SetVirtualList(context, c, &fixed) == mui_errorCapacity, "lists full");
    CHECK(muiNode_ClearVirtualList(context, a) == mui_success &&
              muiNode_SetVirtualList(context, c, &fixed) == mui_success,
          "fixed takes no items");
    list.itemCount = 60;
    CHECK(muiNode_ClearVirtualList(context, c) == mui_success &&
              muiNode_SetVirtualList(context, a, &list) == mui_success,
          "the room a cleared list left");
    // Set anew larger: it moves where it fits.
    list.itemCount = 50;
    CHECK(muiNode_SetVirtualList(context, b, &list) == mui_errorCapacity, "b cannot grow");
    list.itemCount = 30;
    CHECK(muiNode_SetVirtualList(context, b, &list) == mui_success, "b shrinks");
    // A destroyed list's room and entry are taken back.
    CHECK(muiDestroyNode(context, a) == mui_success, "a destroyed");
    list.itemCount = 70;
    CHECK(muiNode_SetVirtualList(context, c, &list) == mui_errorCapacity,
          "70 does not fit around b");
    list.itemCount = 60;
    CHECK(muiNode_SetVirtualList(context, c, &list) == mui_success, "c takes a's room");
    float offset = 0.0f;
    float extent = 0.0f;
    uint32_t first = 0;
    uint32_t end = 0;
    CHECK(muiNode_GetVirtualItem(context, c, 60, &offset, &extent) == mui_errorInvalid &&
              muiNode_GetVirtualItem(context, c, 59, &offset, &extent) == mui_success &&
              offset == 2360.0f &&
              muiNode_GetVirtualItem(context, a, 0, &offset, &extent) == mui_errorStale,
          "items read");
    CHECK(muiNode_GetVirtualWindow(context, b, &first, NULL) == mui_errorInvalid &&
              muiNode_GetVirtualWindow(NULL, b, &first, &end) == mui_errorInvalid &&
              muiNode_GetVirtualWindow(context, s_nullNode, &first, &end) == mui_errorInvalid &&
              muiNode_ClearVirtualList(NULL, b) == mui_errorInvalid &&
              muiNode_ClearVirtualList(context, s_nullNode) == mui_errorInvalid &&
              muiNode_ClearVirtualList(context, a) == mui_errorStale,
          "contract");
    muiNodeId none = Node(context, s_nullNode);
    CHECK(muiNode_GetVirtualWindow(context, none, &first, &end) == mui_empty &&
              muiNode_ClearVirtualList(context, none) == mui_success,
          "not a list");
    muiDestroyContext(context);
}

// TestWork's labels: the item each shows, by node slot, and the
// measurements asked; a label is 30 wide and 24 or 36 high by its item.
enum
{
    WORK_ROWS = 1000,
    WORK_POOL = 64,
    WORK_NODES = 1 + 1 + 2 * WORK_POOL + 1,
};

static uint32_t s_workItem[WORK_NODES + 1];
static int s_workMeasured;

static muiSize MeasureWork(void* user, muiNodeId nodeId, uint64_t hostKey, muiMeasureAxis width,
                           muiMeasureAxis height)
{
    (void)user;
    (void)hostKey;
    (void)width;
    (void)height;
    s_workMeasured++;
    return (muiSize){30.0f, s_workItem[nodeId.index1] % 2 == 0 ? 24.0f : 36.0f};
}

typedef struct WorkScene
{
    Scene scene;
    muiNodeId bound[WORK_POOL];
    uint32_t boundCount;
    muiNodeId pool[WORK_POOL];
    uint32_t poolCount;
} WorkScene;

// A row: a row of a label, made once and bound again from the pool.
static muiNodeId WorkRow(muiContext* context)
{
    muiNodeId row = Node(context, s_nullNode);
    muiNodeId label = Node(context, row);
    muiLayoutStyle style = muiDefaultLayoutStyle();
    style.content = mui_contentHost;
    CHECK(muiNode_SetLayoutValues(context, label, &style, MUI_PROPERTY_BIT(mui_propertyContent)) ==
              mui_success,
          "a label");
    return row;
}

// Rows out of the window back to the pool, then a row bound for each item
// in it without one; returns how many were bound.
static int RealizeWork(WorkScene* work)
{
    muiContext* context = work->scene.context;
    uint32_t first = 0;
    uint32_t end = 0;
    CHECK(muiNode_GetVirtualWindow(context, work->scene.list, &first, &end) == mui_success,
          "window");
    bool shown[WORK_POOL] = {0};
    for (uint32_t i = 0; i < work->boundCount;)
    {
        uint32_t index = 0;
        muiNodeId row = work->bound[i];
        if (muiNode_GetBoundVirtualItem(context, row, &index) == mui_success && index >= first &&
            index < end)
        {
            shown[index - first] = true;
            i++;
            continue;
        }
        CHECK(muiNode_UnbindVirtualItem(context, row) == mui_success &&
                  muiNode_Detach(context, row) == mui_success,
              "unbind");
        work->pool[work->poolCount++] = row;
        work->bound[i] = work->bound[--work->boundCount];
    }
    int bound = 0;
    for (uint32_t index = first; index < end && work->boundCount < WORK_POOL; index++)
    {
        if (shown[index - first])
        {
            continue;
        }
        muiNodeId row = work->poolCount != 0 ? work->pool[--work->poolCount] : WorkRow(context);
        muiNodeId label = muiNode_GetFirstChild(context, row);
        CHECK(muiNode_InsertChild(context, work->scene.list, row, s_nullNode) == mui_success &&
                  muiNode_BindVirtualItem(context, row, index) == mui_success &&
                  muiNode_MarkContentChanged(context, label) == mui_success,
              "bind");
        s_workItem[label.index1] = index;
        work->bound[work->boundCount++] = row;
        bound++;
    }
    return bound;
}

// A frame: layout, and when the window changed the rows realized and
// laid out again; returns how many labels it bound.
static int WorkFrame(WorkScene* work)
{
    muiContext* context = work->scene.context;
    const muiLayoutInput input = {400.0f, 300.0f, MeasureWork, NULL, 0, NULL, {0, 0, 0, 0}};
    CHECK(muiNode_ComputeLayout(context, work->scene.root, &input) == mui_success, "layout");
    if (Windows(context) == 0)
    {
        return 0;
    }
    int bound = RealizeWork(work);
    CHECK(muiNode_ComputeLayout(context, work->scene.root, &input) == mui_success, "layout again");
    (void)Windows(context);
    return bound;
}

static void TestWork(void)
{
    WorkScene work = {0};
    const muiVirtualList list = ListOf(WORK_ROWS, 28.0f, false, 0.0f, 0.0f);
    MakeScene(&work.scene, false, 0.0f, mui_inlineInherit, &list);
    (void)WorkFrame(&work);
    // Scrolled by 97 a frame: each label bound is measured once, and each
    // bound row and its label sized twice (asked, then laid out), the
    // list once; nothing else is.
    const int frames = 30;
    int bound = 0;
    s_workMeasured = 0;
    muiWorkCounts before = muiContext_GetWorkCounts(work.scene.context);
    for (int frame = 1; frame <= frames; frame++)
    {
        CHECK(muiNode_SetScroll(work.scene.context, work.scene.list, 0.0f, (float)frame * 97.0f) ==
                  mui_success,
              "scroll");
        bound += WorkFrame(&work);
    }
    uint64_t sized = muiContext_GetWorkCounts(work.scene.context).sizeCount - before.sizeCount;
    CHECK(bound > frames && s_workMeasured == bound, "each bound label measured once");
    CHECK(sized == 4 * (uint64_t)bound + (uint64_t)frames, "rows sized twice, the list once");
    muiDestroyContext(work.scene.context);
}

int main(void)
{
    TestEstimated();
    TestShrunk();
    TestMeasuredFarBelow();
    TestMeasuredFarBelowAbove();
    TestRebound();
    TestFixed();
    TestGapAndOverscan();
    TestHorizontal();
    TestBinding();
    TestEdges();
    TestFixedEdges();
    TestMostItems();
    TestLargeEstimated();
    TestStorageBack();
    TestSetAnew();
    TestOtherRoot();
    TestEdits();
    TestEditsPassUnboundChildren();
    TestAnchoring();
    TestEditContract();
    TestEditEdges();
    TestAnchorEdges();
    TestContract();
    TestWork();
    return s_failures == 0 ? 0 : 1;
}
