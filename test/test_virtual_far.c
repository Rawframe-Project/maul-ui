// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// Lists so long that a float cannot name every place in them: 800,000
// rows of 21.3 units end 17 million units down, where floats lie 2 apart.
// Every row stands where the list's own sums put it, small scrolls move
// it, and going to a row, to either end or along a scrollbar lands there,
// down, up from the bottom, across and from the right.

#include "test_harness.h"

#include "maul-ui/access.h"
#include "maul-ui/context.h"
#include "maul-ui/draw.h"
#include "maul-ui/event.h"
#include "maul-ui/focus.h"
#include "maul-ui/interaction.h"
#include "maul-ui/layout.h"
#include "maul-ui/node.h"
#include "maul-ui/pointer.h"
#include "maul-ui/scroll.h"
#include "maul-ui/style.h"
#include "maul-ui/virtual.h"
#include "maul-ui/visual.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

enum
{
    COUNT = 800000,
    ROWS = 64
};

#define EXTENT 21.3f
#define PORT   600.0f

// How far a row may stand from its exact place: half the step of floats
// below 2^20 for the row's place and for the offset, and what adding the
// two may round.
#define NEAR 0.07

static const muiNodeId s_nullNode = {0, 0};

// Which way a list goes, and from which edge.
typedef struct Way
{
    muiAxis axis;
    muiFlexDirection direction;
    muiInlineDirection text;
    bool far;
    const char* name;
} Way;

static const Way s_ways[] = {
    {mui_axisVertical, mui_flexColumn, mui_inlineInherit, false, "down"},
    {mui_axisVertical, mui_flexColumnReverse, mui_inlineInherit, true, "up from the bottom"},
    {mui_axisHorizontal, mui_flexRow, mui_inlineInherit, false, "across"},
    {mui_axisHorizontal, mui_flexRow, mui_inlineRightToLeft, true, "across from the right"},
};

typedef struct Scene
{
    muiContext* context;
    const Way* way;
    muiNodeId root;
    muiNodeId list;
    muiNodeId rows[ROWS];
    uint64_t timeNs;
} Scene;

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

static bool Down(const Scene* scene)
{
    return scene->way->axis == mui_axisVertical;
}

static void Compute(Scene* scene)
{
    const muiLayoutInput input = {PORT, PORT, NULL, NULL, scene->timeNs, NULL, {0, 0, 0, 0}};
    CHECK(muiNode_ComputeLayout(scene->context, scene->root, &input) == mui_success, "layout");
}

static double Offset(const Scene* scene)
{
    double x = 0.0;
    double y = 0.0;
    CHECK(muiNode_GetScrollPosition(scene->context, scene->list, &x, &y) == mui_success, "read");
    return Down(scene) ? y : x;
}

// Lays out twice from the same state: the second changes nothing. While a
// step is under way whose origin the first moved, it may round otherwise,
// by a unit where End or Home crosses the whole list in a few frames.
static void Settle(Scene* scene)
{
    Compute(scene);
    double before = Offset(scene);
    muiRect rects[ROWS];
    for (int i = 0; i < ROWS; i++)
    {
        rects[i] = muiNode_GetRect(scene->context, scene->rows[i]);
    }
    Compute(scene);
    bool moving = muiNode_IsUpdatePending(scene->context, scene->root);
    CHECK(fabs(Offset(scene) - before) <= (moving ? 1.0 : 0.0),
          "one layout is enough for the offset");
    for (int i = 0; i < ROWS; i++)
    {
        muiRect rect = muiNode_GetRect(scene->context, scene->rows[i]);
        CHECK(memcmp(&rect, &rects[i], sizeof rect) == 0, "and for a row");
    }
}

// Lays out, binds a row to every item of the window, and lays out again.
static void Layout(Scene* scene)
{
    Settle(scene);
    uint32_t first = 0;
    uint32_t end = 0;
    CHECK(muiNode_GetVirtualWindow(scene->context, scene->list, &first, &end) == mui_success &&
              end - first <= ROWS,
          "a window the rows cover");
    for (uint32_t i = first; i < end; i++)
    {
        CHECK(muiNode_BindVirtualItem(scene->context, scene->rows[i % ROWS], i) == mui_success,
              "bind");
    }
    Settle(scene);
}

static void MakeScene(Scene* scene, const Way* way, const muiVirtualList* list)
{
    *scene = (Scene){.way = way};
    muiContextDef def = muiDefaultContextDef();
    def.limits.virtualItems = list->fixed ? 0 : COUNT + 1000;
    CHECK(muiCreateContext(&def, &scene->context) == mui_success, "context");
    muiContext* context = scene->context;
    scene->root = Node(context, s_nullNode);
    scene->list = Node(context, scene->root);
    muiLayoutStyle style = muiDefaultLayoutStyle();
    style.scrollAxes = way->axis == mui_axisVertical ? mui_scrollVertical : mui_scrollHorizontal;
    style.container.direction = way->direction;
    style.textDirection = way->text;
    style.item.shrink = 0.0f;
    style.sizing.width = (muiDimension){0.0f, PORT, mui_dimensionValue};
    style.sizing.height = (muiDimension){0.0f, PORT, mui_dimensionValue};
    CHECK(muiNode_SetLayoutValues(context, scene->list, &style,
                                  MUI_PROPERTY_BIT(mui_propertyScrollAxes) |
                                      MUI_PROPERTY_BIT(mui_propertyFlexDirection) |
                                      MUI_PROPERTY_BIT(mui_propertyTextDirection) |
                                      MUI_PROPERTY_BIT(mui_propertyShrink) |
                                      MUI_PROPERTY_BIT(mui_propertyWidth) |
                                      MUI_PROPERTY_BIT(mui_propertyHeight)) == mui_success,
          "list style");
    CHECK(muiNode_SetVirtualList(context, scene->list, list) == mui_success, "list");
    muiVisualStyle look = muiDefaultVisualStyle();
    look.background = (muiColor){1.0f, 0.0f, 0.0f, 1.0f};
    muiLayoutStyle row = muiDefaultLayoutStyle();
    row.sizing.width = (muiDimension){0.0f, EXTENT, mui_dimensionValue};
    row.sizing.height = (muiDimension){0.0f, EXTENT, mui_dimensionValue};
    for (int i = 0; i < ROWS; i++)
    {
        scene->rows[i] = Node(context, scene->list);
        CHECK(muiNode_SetVisualValues(context, scene->rows[i], &look,
                                      MUI_PROPERTY_BIT(mui_propertyBackground)) == mui_success,
              "look");
        CHECK(muiNode_SetLayoutValues(context, scene->rows[i], &row,
                                      way->axis == mui_axisVertical
                                          ? MUI_PROPERTY_BIT(mui_propertyHeight)
                                          : MUI_PROPERTY_BIT(mui_propertyWidth)) == mui_success,
              "row style");
        CHECK(muiNode_BindVirtualItem(context, scene->rows[i], (uint32_t)i) == mui_success, "bind");
    }
    Layout(scene);
}

static muiVirtualList Fixed(muiAxis axis)
{
    muiVirtualList list = muiDefaultVirtualList();
    list.itemCount = COUNT;
    list.axis = axis;
    list.extent = EXTENT;
    list.fixed = true;
    return list;
}

static void GoTo(Scene* scene, double offset)
{
    CHECK(muiNode_SetScrollPosition(scene->context, scene->list, Down(scene) ? 0.0 : offset,
                                    Down(scene) ? offset : 0.0) == mui_success,
          "scroll");
}

static double PlaceOf(const Scene* scene, uint32_t item)
{
    double offset = 0.0;
    float extent = 0.0f;
    CHECK(muiNode_GetVirtualItemPosition(scene->context, scene->list, item, &offset, &extent) ==
              mui_success,
          "item");
    return offset;
}

// How far the row of an item stands on the surface from where the list's
// sums and its offset put it; more than any allowed for one not bound.
static double OffBy(const Scene* scene, uint32_t item)
{
    muiNodeId row = scene->rows[item % ROWS];
    uint32_t bound = 0;
    float x = 0.0f;
    float y = 0.0f;
    if (muiNode_GetBoundVirtualItem(scene->context, row, &bound) != mui_success || bound != item ||
        muiNode_MapToRoot(scene->context, row, 0.0f, 0.0f, &x, &y) != mui_success)
    {
        return 1e9;
    }
    double from = PlaceOf(scene, item) - Offset(scene);
    double exact = scene->way->far ? (double)PORT - from - (double)EXTENT : from;
    return fabs((double)(Down(scene) ? y : x) - exact);
}

// The furthest any item of the window stands from its place.
static double Worst(const Scene* scene)
{
    uint32_t first = 0;
    uint32_t end = 0;
    CHECK(muiNode_GetVirtualWindow(scene->context, scene->list, &first, &end) == mui_success &&
              first < end,
          "window");
    double worst = 0.0;
    for (uint32_t i = first; i < end; i++)
    {
        worst = fmax(worst, OffBy(scene, i));
    }
    return worst;
}

// The furthest any row is drawn from its place, in pixels of scale.
static double Drawn(const Scene* scene, float scale)
{
    const muiDrawInput input = {1, scale, NULL, NULL};
    muiDrawList list = {0};
    CHECK(muiNode_BuildDrawList(scene->context, scene->root, &input) == mui_success &&
              muiContext_GetDrawList(scene->context, &list) == mui_success,
          "draw");
    double worst = 0.0;
    int boxes = 0;
    for (uint32_t i = 0; i < list.commandCount; i++)
    {
        const muiDrawCommand* command = &list.commands[i];
        if (command->kind != mui_drawBox)
        {
            continue;
        }
        const muiDrawTransform* t = &list.transforms[command->transform];
        double at = Down(scene) ? (double)command->box.rect.y + (double)t->f
                                : (double)command->box.rect.x + (double)t->e;
        if (at < -(double)EXTENT || at > (double)PORT)
        {
            // Off the screen, where a row bound to a place long left may be
            // millions of units away and as coarse.
            continue;
        }
        double nearest = 1e9;
        // Rows bound outside the window may be drawn too.
        for (int row = 0; row < ROWS; row++)
        {
            uint32_t item = 0;
            if (muiNode_GetBoundVirtualItem(scene->context, scene->rows[row], &item) != mui_success)
            {
                continue;
            }
            double from = PlaceOf(scene, item) - Offset(scene);
            double exact = scene->way->far ? (double)PORT - from - (double)EXTENT : from;
            nearest = fmin(nearest, fabs(at - exact));
        }
        worst = fmax(worst, nearest * (double)scale);
        boxes++;
    }
    CHECK(boxes >= (int)((double)PORT / (double)EXTENT), "a screen of rows drawn");
    return worst;
}

static void TestSmallScrolls(const Way* way)
{
    static const uint32_t s_from[] = {0, 24000, 200000, 400000, 799000};
    muiVirtualList list = Fixed(way->axis);
    Scene scene;
    MakeScene(&scene, way, &list);
    for (size_t k = 0; k < sizeof s_from / sizeof s_from[0]; k++)
    {
        double start = PlaceOf(&scene, s_from[k]);
        double worst = 0.0;
        double drawn = 0.0;
        int stuck = 0;
        double last = -1.0;
        for (int i = 0; i < 64; i++)
        {
            GoTo(&scene, start + i * 0.37);
            stuck += Offset(&scene) == last || fabs(Offset(&scene) - (start + i * 0.37)) > 0.02;
            last = Offset(&scene);
            Layout(&scene);
            stuck += Offset(&scene) != last;
            worst = fmax(worst, Worst(&scene));
            drawn = fmax(drawn, Drawn(&scene, 2.0f));
        }
        if (stuck != 0 || worst > NEAR || drawn > 1.2)
        {
            printf("%s, from row %u: %d stuck, %g off, drawn %g pixels off\n", way->name, s_from[k],
                   stuck, worst, drawn);
        }
        CHECK(stuck == 0, "every small scroll moves the list");
        CHECK(worst <= NEAR, "every row where the list's sums put it");
        // A box is snapped to whole pixels, and the scroll with it.
        CHECK(drawn <= 1.2, "drawn there, to the pixel");
    }
    muiDestroyContext(scene.context);
}

static void TestGoTo(const Way* way)
{
    muiVirtualList list = Fixed(way->axis);
    Scene scene;
    MakeScene(&scene, way, &list);
    // The last row: the list ends there, the row whole at the far edge.
    GoTo(&scene, PlaceOf(&scene, COUNT - 1));
    Layout(&scene);
    double end = PlaceOf(&scene, COUNT - 1) + (double)EXTENT - (double)PORT;
    CHECK(fabs(Offset(&scene) - end) <= 0.02, "the end, to the pixel");
    CHECK(OffBy(&scene, COUNT - 1) <= NEAR && Worst(&scene) <= NEAR, "row 799,999 is the last");
    // One in the middle, at the near edge; then back at the start.
    GoTo(&scene, PlaceOf(&scene, 412345));
    Layout(&scene);
    CHECK(fabs(Offset(&scene) - PlaceOf(&scene, 412345)) <= 0.02 && Worst(&scene) <= NEAR,
          "row 412,345 at the edge");
    // In floats a host lands as near as a float names the place.
    float x = 0.0f;
    float y = 0.0f;
    CHECK(muiNode_SetScroll(scene.context, scene.list, Down(&scene) ? 0.0f : 9000001.0f,
                            Down(&scene) ? 9000001.0f : 0.0f) == mui_success,
          "in floats");
    CHECK(muiNode_GetScroll(scene.context, scene.list, &x, &y) == mui_success &&
              (Down(&scene) ? y : x) == 9000001.0f,
          "read in floats");
    GoTo(&scene, 0.0);
    Layout(&scene);
    CHECK(Offset(&scene) == 0.0 && Worst(&scene) <= 0.001, "the very start");
    muiDestroyContext(scene.context);
}

// The next draw list moves the rows, with no layout between, as an offset
// is set across a place the origin moves at.
static void TestDrawnAtOnce(const Way* way)
{
    muiVirtualList list = Fixed(way->axis);
    Scene scene;
    MakeScene(&scene, way, &list);
    GoTo(&scene, 524200.0);
    Layout(&scene);
    CHECK(Drawn(&scene, 2.0f) <= 1.2, "drawn");
    GoTo(&scene, 524300.0);
    CHECK(Worst(&scene) <= NEAR && Drawn(&scene, 2.0f) <= 1.2, "down by 100, the origin moved");
    GoTo(&scene, 390000.0);
    Layout(&scene);
    GoTo(&scene, 389900.0);
    CHECK(Worst(&scene) <= NEAR && Drawn(&scene, 2.0f) <= 1.2, "up by 100, the origin back");
    muiDestroyContext(scene.context);
}

static void TestScrollbar(const Way* way)
{
    muiVirtualList list = Fixed(way->axis);
    Scene scene;
    MakeScene(&scene, way, &list);
    double limit = (double)COUNT * (double)EXTENT - (double)PORT;
    // A thumb of 20 on a track of 600, dragged: the list goes where the
    // thumb is, and the thumb is where the list went.
    for (int at = 0; at <= 580; at += 29)
    {
        GoTo(&scene, limit * at / 580.0);
        Layout(&scene);
        muiScrollThumb thumb = {0};
        CHECK(muiNode_GetScrollThumb(scene.context, scene.list, way->axis, PORT, 20.0f, &thumb) ==
                  mui_success,
              "thumb");
        // From the right under rtl the offset grows from the inline start,
        // as the thumb does.
        double wanted = way->direction == mui_flexColumnReverse ? 580.0 - at : at;
        CHECK(fabs((double)thumb.start - wanted) < 0.01 && thumb.length == 20.0f,
              "the thumb where it was dragged");
        CHECK(fabs(Offset(&scene) - limit * at / 580.0) <= 0.05 && Worst(&scene) <= NEAR,
              "the rows there");
    }
    muiSize extent = {0};
    CHECK(muiNode_GetScrollExtent(scene.context, scene.list, &extent) == mui_success &&
              fabs((double)(Down(&scene) ? extent.height : extent.width) - limit - (double)PORT) <=
                  2.0,
          "the whole extent");
    muiDestroyContext(scene.context);
}

// Wheel steps and a fling carry the list across places its origin moves
// at: it goes on without a jump.
static void TestMotion(const Way* way)
{
    muiVirtualList list = Fixed(way->axis);
    Scene scene;
    MakeScene(&scene, way, &list);
    double toward = way->far ? -1.0 : 1.0;
    double from = 524200.0;
    GoTo(&scene, from);
    Layout(&scene);
    for (int i = 0; i < 6; i++)
    {
        const muiWheelEvent wheel = {.timeNs = scene.timeNs,
                                     .x = 300.0f,
                                     .y = 300.0f,
                                     .deltaX = Down(&scene) ? 0.0f : (float)toward,
                                     .deltaY = Down(&scene) ? (float)-toward : 0.0f};
        bool handled = false;
        CHECK(muiNode_RouteWheel(scene.context, scene.root, &wheel, &handled) == mui_success &&
                  handled,
              "wheel");
        double last = Offset(&scene);
        for (int frame = 0; frame < 12; frame++)
        {
            scene.timeNs += 16000000;
            Layout(&scene);
            CHECK(Offset(&scene) >= last && Offset(&scene) - last < 40.0 && Worst(&scene) <= NEAR,
                  "a step without a jump");
            last = Offset(&scene);
        }
        CHECK(fabs(last - from - 100.0 * (i + 1)) <= 0.1, "a step of 100");
    }
    // A touch drags it by 200, across such a place, and lets go at 2,000
    // units a second.
    GoTo(&scene, 0.0);
    Layout(&scene);
    GoTo(&scene, from);
    Layout(&scene);
    double before = Offset(&scene);
    for (int i = 0; i <= 10; i++)
    {
        scene.timeNs += 10000000;
        float at = (float)(300.0 - toward * 20.0 * i);
        muiPointerAction action = i == 0 ? mui_pointerPress : mui_pointerMove;
        for (int up = 0; up <= (i == 10); up++)
        {
            const muiPointerEvent event = {scene.timeNs,
                                           7,
                                           mui_pointerTouch,
                                           up ? mui_pointerRelease : action,
                                           0,
                                           up ? 0u : 1u,
                                           Down(&scene) ? 300.0f : at,
                                           Down(&scene) ? at : 300.0f,
                                           0};
            CHECK(muiNode_RoutePointer(scene.context, scene.root, &event) == mui_success, "touch");
            muiPointerRecord record = {0};
            while (muiContext_TakePointerRecord(scene.context, &record) == mui_success)
            {
                bool taken = false;
                CHECK(muiContext_DispatchPointerRecord(scene.context, &record, &taken) ==
                          mui_success,
                      "dispatch");
            }
        }
        Layout(&scene);
        CHECK(Worst(&scene) <= NEAR, "rows under the finger");
    }
    CHECK(fabs(Offset(&scene) - before - 200.0) <= 0.1, "dragged by 200");
    double last = Offset(&scene);
    for (int frame = 0; frame < 400; frame++)
    {
        scene.timeNs += 16000000;
        Layout(&scene);
        CHECK(Offset(&scene) >= last && Offset(&scene) - last < 40.0 && Worst(&scene) <= NEAR,
              "a fling without a jump");
        last = Offset(&scene);
    }
    CHECK(last - before > 600.0 && !muiNode_IsUpdatePending(scene.context, scene.root),
          "it flew and stopped");
    muiDestroyContext(scene.context);
}

static bool Key(Scene* scene, muiKeyCode code)
{
    const muiKeyEvent key = {.timeNs = scene->timeNs, .code = code, .down = true};
    bool handled = false;
    CHECK(muiNode_RouteKey(scene->context, scene->root, &key, &handled) == mui_success, "key");
    return handled;
}

// End and Home, eased over the whole list, and a page up; the end of
// some lists lies above the nearest float, of others below.
static void TestEnds(uint32_t count)
{
    muiVirtualList list = Fixed(mui_axisVertical);
    list.itemCount = count;
    Scene scene;
    MakeScene(&scene, &s_ways[0], &list);
    muiInteractionStyle focusable = muiDefaultInteractionStyle();
    focusable.focusMode = mui_focusAll;
    CHECK(muiNode_SetInteractionValues(scene.context, scene.list, &focusable,
                                       MUI_PROPERTY_BIT(mui_propertyFocusMode)) == mui_success &&
              muiContext_SetFocus(scene.context, 0, scene.list, mui_focusByCode) == mui_success,
          "focus");
    double limit = (double)count * (double)EXTENT - (double)PORT;
    CHECK(Key(&scene, mui_codeEnd), "end");
    for (int i = 0; i < 12; i++)
    {
        scene.timeNs += 16000000;
        Layout(&scene);
    }
    CHECK(fabs(Offset(&scene) - limit) <= 0.05 && OffBy(&scene, count - 1) <= NEAR &&
              Worst(&scene) <= NEAR,
          "at the very end");
    CHECK(!Key(&scene, mui_codeEnd) && Key(&scene, mui_codePageUp), "a page back");
    for (int i = 0; i < 12; i++)
    {
        scene.timeNs += 16000000;
        Layout(&scene);
    }
    CHECK(fabs(Offset(&scene) - limit + 525.0) <= 0.1 && Worst(&scene) <= NEAR, "a page of 525");
    CHECK(Key(&scene, mui_codeHome), "home");
    for (int i = 0; i < 12; i++)
    {
        scene.timeNs += 16000000;
        Layout(&scene);
    }
    CHECK(Offset(&scene) == 0.0 && Worst(&scene) <= 0.001, "at the very start");
    muiDestroyContext(scene.context);
}

// What the user reads stays put while the list changes around it.
static void TestEdits(void)
{
    muiVirtualList list = Fixed(mui_axisVertical);
    list.fixed = false;
    Scene scene;
    MakeScene(&scene, &s_ways[0], &list);
    muiContext* context = scene.context;
    GoTo(&scene, PlaceOf(&scene, 500000) + 7.25);
    Layout(&scene);
    double shown = PlaceOf(&scene, 500000) - Offset(&scene);
    CHECK(muiNode_InsertVirtualItems(context, scene.list, 10, 500) == mui_success, "insert");
    Layout(&scene);
    CHECK(fabs(PlaceOf(&scene, 500500) - Offset(&scene) - shown) <= 0.02 && Worst(&scene) <= NEAR,
          "items inserted above");
    CHECK(muiNode_RemoveVirtualItems(context, scene.list, 0, 480000) == mui_success, "remove");
    Layout(&scene);
    CHECK(fabs(PlaceOf(&scene, 20500) - Offset(&scene) - shown) <= 0.02 && Worst(&scene) <= NEAR,
          "most items above removed: its origin back at its start");
    // Longer again, and scrolled far; then set anew with few items.
    CHECK(muiNode_InsertVirtualItems(context, scene.list, 0, 400000) == mui_success, "insert");
    Layout(&scene);
    CHECK(fabs(PlaceOf(&scene, 420500) - Offset(&scene) - shown) <= 0.02 && Worst(&scene) <= NEAR,
          "far again");
    list.itemCount = 100;
    CHECK(muiNode_SetVirtualList(context, scene.list, &list) == mui_success, "set anew");
    Layout(&scene);
    muiSize extent = {0.0f, 0.0f};
    CHECK(muiNode_GetScrollExtent(context, scene.list, &extent) == mui_success &&
              Offset(&scene) == (double)(extent.height - PORT) && Worst(&scene) <= NEAR,
          "a short list, at its end");
    muiDestroyContext(context);
}

// A child that is no item is laid out from the list's start: the list
// keeps its origin there, and the child its place.
static void TestOtherChild(void)
{
    muiVirtualList list = Fixed(mui_axisVertical);
    Scene scene;
    MakeScene(&scene, &s_ways[0], &list);
    muiContext* context = scene.context;
    GoTo(&scene, 9000000.0);
    Layout(&scene);
    CHECK(Worst(&scene) <= NEAR, "rows from an origin");
    muiNodeId header = Node(context, scene.list);
    muiLayoutStyle style = muiDefaultLayoutStyle();
    style.sizing.height = (muiDimension){0.0f, 30.0f, mui_dimensionValue};
    CHECK(muiNode_SetLayoutValues(context, header, &style, MUI_PROPERTY_BIT(mui_propertyHeight)) ==
              mui_success,
          "header");
    // After one layout: it is placed from the list's start, as the list is
    // from then on.
    Compute(&scene);
    CHECK(muiNode_GetRect(context, header).y == 0.0f, "the header, after one layout");
    double was = Offset(&scene);
    CHECK(muiNode_ScrollIntoView(context, header) == mui_success && Offset(&scene) == 0.0,
          "scrolled to the header");
    GoTo(&scene, was);
    Layout(&scene);
    float x = 0.0f;
    float y = 0.0f;
    CHECK(muiNode_MapToRoot(context, header, 0.0f, 0.0f, &x, &y) == mui_success &&
              muiNode_GetRect(context, header).y == 0.0f && fabs((double)y + 9000000.0) <= 1.0,
          "the header at the list's start");
    CHECK(muiDestroyNode(context, header) == mui_success, "gone");
    Layout(&scene);
    CHECK(Worst(&scene) <= NEAR, "the origin back");
    // No list any more, or one that no longer scrolls: nothing far is left.
    CHECK(muiNode_ClearVirtualList(context, scene.list) == mui_success, "cleared");
    Compute(&scene);
    CHECK(Offset(&scene) < 100000.0, "an offset within what is left");
    muiDestroyContext(context);
}

// A hit test finds the row under the point, and accessibility its number.
static void TestReaders(void)
{
    muiVirtualList list = Fixed(mui_axisVertical);
    Scene scene;
    MakeScene(&scene, &s_ways[0], &list);
    muiContext* context = scene.context;
    GoTo(&scene, PlaceOf(&scene, 700000));
    Layout(&scene);
    for (int i = 0; i < 20; i++)
    {
        float at = (float)(i * (double)EXTENT + 10.0);
        muiHit hit = {0};
        uint32_t item = 0;
        CHECK(muiNode_HitTest(context, scene.root, 300.0f, at, &hit) == mui_success &&
                  muiNode_GetBoundVirtualItem(context, hit.node, &item) == mui_success &&
                  item == 700000u + (uint32_t)i,
              "the row under the point");
    }
    // The last row brought into view from half a screen away.
    GoTo(&scene, PlaceOf(&scene, COUNT - 1) - 700.0);
    Layout(&scene);
    muiNodeId row = scene.rows[(COUNT - 1) % ROWS];
    uint32_t item = 0;
    CHECK(muiNode_GetBoundVirtualItem(context, row, &item) == mui_success && item == COUNT - 1 &&
              muiNode_ScrollIntoView(context, row) == mui_success,
          "into view");
    Layout(&scene);
    CHECK(OffBy(&scene, COUNT - 1) <= NEAR &&
              fabs(Offset(&scene) - (double)COUNT * (double)EXTENT + (double)PORT) <= 0.05,
          "the last row at the far edge");
    muiDestroyContext(context);
}

// A row's rectangle is measured from the list's start, as in a short list.
static void TestRects(const Way* way)
{
    muiVirtualList list = Fixed(way->axis);
    Scene scene;
    MakeScene(&scene, way, &list);
    GoTo(&scene, 9000000.0);
    Layout(&scene);
    uint32_t first = 0;
    uint32_t end = 0;
    CHECK(muiNode_GetVirtualWindow(scene.context, scene.list, &first, &end) == mui_success,
          "window");
    for (uint32_t i = first; i < end; i++)
    {
        muiRect rect = muiNode_GetRect(scene.context, scene.rows[i % ROWS]);
        double place = PlaceOf(&scene, i);
        double exact = way->far ? (double)PORT - place - (double)EXTENT : place;
        CHECK(fabs((double)(Down(&scene) ? rect.y : rect.x) - exact) <= 1.0,
              "a row's rectangle from the list's start");
    }
    muiDestroyContext(scene.context);
}

// "To the end" as a large number, in a list whose origin stays at its
// start, being short or having a header: exactly the end, and End moves it
// no further.
static void TestEndFromTheStart(uint32_t count, double to, bool header)
{
    muiVirtualList list = Fixed(mui_axisVertical);
    list.itemCount = count;
    Scene scene;
    MakeScene(&scene, &s_ways[0], &list);
    muiInteractionStyle focusable = muiDefaultInteractionStyle();
    focusable.focusMode = mui_focusAll;
    CHECK(muiNode_SetInteractionValues(scene.context, scene.list, &focusable,
                                       MUI_PROPERTY_BIT(mui_propertyFocusMode)) == mui_success &&
              muiContext_SetFocus(scene.context, 0, scene.list, mui_focusByCode) == mui_success,
          "focus");
    if (header)
    {
        muiLayoutStyle style = muiDefaultLayoutStyle();
        style.sizing.height = (muiDimension){0.0f, 30.0f, mui_dimensionValue};
        CHECK(muiNode_SetLayoutValues(scene.context, Node(scene.context, scene.list), &style,
                                      MUI_PROPERTY_BIT(mui_propertyHeight)) == mui_success,
              "header");
        Compute(&scene);
    }
    GoTo(&scene, to);
    muiSize extent = {0.0f, 0.0f};
    CHECK(muiNode_GetScrollExtent(scene.context, scene.list, &extent) == mui_success &&
              Offset(&scene) == (double)(extent.height - PORT),
          "at the end");
    CHECK(!Key(&scene, mui_codeEnd), "nowhere further");
    muiDestroyContext(scene.context);
}

// Lists of any length in a container that scrolls too, sent to their end by
// a large offset, by End, or by being set anew shorter than where they
// stand, with and without a header: there they are at the end, exactly. End
// does nothing more, and a notch goes to the container.
static void TestEndIsTheEnd(void)
{
    uint32_t random = 1;
    for (uint32_t run = 0; run < 1500 && s_failures == 0; run++)
    {
        uint32_t picks[8];
        for (int i = 0; i < 8; i++)
        {
            random ^= random << 13;
            random ^= random >> 17;
            random ^= random << 5;
            picks[i] = random;
        }
        static const uint32_t s_most[] = {200, 24000, 60000, COUNT};
        static const float s_extents[] = {EXTENT, 20.0f, 33.37f, 19.3f};
        muiVirtualList list = Fixed(mui_axisVertical);
        list.extent = s_extents[picks[0] % 4];
        list.gap = picks[1] % 3 == 0 ? 1.7f : 0.0f;
        list.itemCount = 80 + picks[2] % s_most[picks[3] % 4];
        Scene scene;
        MakeScene(&scene, &s_ways[0], &list);
        muiContext* context = scene.context;
        muiLayoutStyle style = muiDefaultLayoutStyle();
        style.scrollAxes = mui_scrollVertical;
        style.container.direction = mui_flexColumn;
        style.sizing.height = (muiDimension){0.0f, PORT, mui_dimensionValue};
        muiNodeId outer = Node(context, scene.root);
        CHECK(muiNode_SetLayoutValues(context, outer, &style,
                                      MUI_PROPERTY_BIT(mui_propertyScrollAxes) |
                                          MUI_PROPERTY_BIT(mui_propertyFlexDirection) |
                                          MUI_PROPERTY_BIT(mui_propertyHeight)) == mui_success &&
                  muiNode_Detach(context, scene.list) == mui_success &&
                  muiNode_InsertChild(context, outer, scene.list, s_nullNode) == mui_success,
              "a container around it");
        style.item.shrink = 0.0f;
        CHECK(muiNode_SetLayoutValues(context, Node(context, outer), &style,
                                      MUI_PROPERTY_BIT(mui_propertyHeight) |
                                          MUI_PROPERTY_BIT(mui_propertyShrink)) == mui_success,
              "more below it");
        if (picks[4] % 3 == 0)
        {
            style.sizing.height = (muiDimension){0.0f, 31.7f, mui_dimensionValue};
            CHECK(muiNode_SetLayoutValues(context, Node(context, scene.list), &style,
                                          MUI_PROPERTY_BIT(mui_propertyHeight)) == mui_success,
                  "a header");
        }
        muiInteractionStyle focusable = muiDefaultInteractionStyle();
        focusable.focusMode = mui_focusAll;
        CHECK(muiNode_SetInteractionValues(context, scene.list, &focusable,
                                           MUI_PROPERTY_BIT(mui_propertyFocusMode)) ==
                      mui_success &&
                  muiContext_SetFocus(context, 0, scene.list, mui_focusByCode) == mui_success,
              "focus");
        Compute(&scene);
        uint32_t way = picks[5] % 3;
        if (way == 0)
        {
            GoTo(&scene, picks[6] % 2 == 0 ? 1e9 : 1e30);
        }
        else if (way == 1)
        {
            CHECK(Key(&scene, mui_codeEnd), "End");
            for (int i = 0; i < 12; i++)
            {
                scene.timeNs += 16000000;
                Compute(&scene);
            }
        }
        else
        {
            GoTo(&scene, 1e9);
            Compute(&scene);
            list.itemCount = 40 + picks[7] % (list.itemCount - 40);
            CHECK(muiNode_SetVirtualList(context, scene.list, &list) == mui_success, "set anew");
        }
        Compute(&scene);
        bool still = !Key(&scene, mui_codeEnd);
        const muiWheelEvent wheel = {
            .timeNs = scene.timeNs, .x = 300.0f, .y = 300.0f, .deltaY = -1.0f};
        bool handled = false;
        float x = 0.0f;
        float y = 0.0f;
        CHECK(muiNode_RouteWheel(context, scene.root, &wheel, &handled) == mui_success && handled,
              "a notch");
        scene.timeNs += 1000000000;
        Compute(&scene);
        CHECK(muiNode_GetScroll(context, outer, &x, &y) == mui_success, "read");
        if (!still || y != 100.0f)
        {
            printf("run %u, way %u, %u items of %g and %g%s: %.10g\n", run, way, list.itemCount,
                   (double)list.extent, (double)list.gap, picks[4] % 3 == 0 ? ", a header" : "",
                   Offset(&scene));
        }
        CHECK(still, "End does nothing at the end");
        CHECK(y == 100.0f, "a notch goes to the container");
        muiDestroyContext(context);
    }
}

// A list set anew far down with its rows bound to the same items again, so
// many fewer above that it now ends where its origin was.
static void TestSetAnewToItsOrigin(void)
{
    enum
    {
        SHOWN = 50000,
        GONE = 313 * ROWS
    };
    muiVirtualList list = Fixed(mui_axisVertical);
    list.extent = 16.0f;
    list.itemCount = 60000;
    Scene scene;
    MakeScene(&scene, &s_ways[0], &list);
    GoTo(&scene, PlaceOf(&scene, SHOWN) + 5.0);
    Layout(&scene);
    list.itemCount = 524288 / 16;
    CHECK(muiNode_SetVirtualList(scene.context, scene.list, &list) == mui_success, "set anew");
    for (int i = 0; i < ROWS; i++)
    {
        uint32_t item = 0;
        if (muiNode_GetBoundVirtualItem(scene.context, scene.rows[i], &item) == mui_success &&
            item >= GONE)
        {
            CHECK(muiNode_BindVirtualItem(scene.context, scene.rows[i], item - GONE) == mui_success,
                  "the same item");
        }
    }
    Layout(&scene);
    CHECK(fabs(Offset(&scene) - PlaceOf(&scene, SHOWN - GONE) - 5.0) <= 0.01 &&
              Worst(&scene) <= NEAR,
          "shows what it showed");
    muiDestroyContext(scene.context);
}

// A list at its end set anew with no row bound any more, then given items
// above: it moves on past where it ended before.
static void TestSetAnewThenLonger(void)
{
    muiVirtualList list = Fixed(mui_axisVertical);
    list.itemCount = 30000;
    Scene scene;
    MakeScene(&scene, &s_ways[0], &list);
    GoTo(&scene, 1e9);
    Layout(&scene);
    double before = Offset(&scene);
    CHECK(muiNode_SetVirtualList(scene.context, scene.list, &list) == mui_success, "set anew");
    for (int i = 0; i < ROWS; i++)
    {
        CHECK(muiNode_UnbindVirtualItem(scene.context, scene.rows[i]) == mui_success, "unbound");
    }
    CHECK(muiNode_InsertVirtualItems(scene.context, scene.list, 0, 1000) == mui_success, "insert");
    Compute(&scene);
    CHECK(fabs(Offset(&scene) - before - 1000.0 * (double)EXTENT) <= 0.05, "on by what came above");
    muiDestroyContext(scene.context);
}

int main(void)
{
    for (size_t i = 0; i < sizeof s_ways / sizeof s_ways[0]; i++)
    {
        TestSmallScrolls(&s_ways[i]);
        TestGoTo(&s_ways[i]);
        TestDrawnAtOnce(&s_ways[i]);
        TestScrollbar(&s_ways[i]);
        TestMotion(&s_ways[i]);
        TestRects(&s_ways[i]);
    }
    for (uint32_t k = 0; k < 4; k++)
    {
        TestEnds(COUNT - k);
    }
    for (uint32_t count = 100; count < 130; count++)
    {
        TestEndFromTheStart(count, 1e6, false);
        TestEndFromTheStart(count, 1e30, false);
        TestEndFromTheStart(49130 + count, 1e9, true);
    }
    TestEndIsTheEnd();
    TestEdits();
    TestSetAnewToItsOrigin();
    TestSetAnewThenLonger();
    TestOtherChild();
    TestReaders();
    return s_failures == 0 ? 0 : 1;
}
