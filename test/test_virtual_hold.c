// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// What a virtual list shows stays put while the list changes above it, as
// when a chat loads its older messages: near its end and at it, with items
// inserted, removed and measured only later, at rest, and while a step, a
// fling or a finger moves it, which then goes on as if nothing happened.

#include "test_harness.h"

#include "maul-ui/context.h"
#include "maul-ui/event.h"
#include "maul-ui/layout.h"
#include "maul-ui/node.h"
#include "maul-ui/pointer.h"
#include "maul-ui/scroll.h"
#include "maul-ui/style.h"
#include "maul-ui/virtual.h"

#include <math.h>
#include <stddef.h>

enum
{
    ROWS = 32
};

#define PORT 200.0f

static const muiNodeId s_nullNode = {0, 0};

// A list 200 by 200 of items of 20, or of the heights HeightOf gives when
// tall, whose rows are bound to the window's items after every layout.
typedef struct Scene
{
    muiContext* context;
    muiNodeId root;
    muiNodeId list;
    muiNodeId rows[ROWS];
    uint64_t timeNs;
    bool tall;
    // How many items were inserted above since the start, less those
    // removed: an item's index less this is its key.
    int32_t above;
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

static void SetHeight(muiContext* context, muiNodeId node, float height)
{
    muiLayoutStyle style = muiDefaultLayoutStyle();
    style.sizing.height = (muiDimension){0.0f, height, mui_dimensionValue};
    CHECK(muiNode_SetLayoutValues(context, node, &style, MUI_PROPERTY_BIT(mui_propertyHeight)) ==
              mui_success,
          "height");
}

static void Compute(Scene* scene)
{
    const muiLayoutInput input = {PORT, PORT, NULL, NULL, scene->timeNs, NULL, {0, 0, 0, 0}};
    CHECK(muiNode_ComputeLayout(scene->context, scene->root, &input) == mui_success, "layout");
}

// Lays out, binds a row to every item of the window, and lays out again,
// as a host's frame does; until no window changes.
static void Layout(Scene* scene)
{
    Compute(scene);
    for (int pass = 0; pass < 4; pass++)
    {
        uint32_t first = 0;
        uint32_t end = 0;
        CHECK(muiNode_GetVirtualWindow(scene->context, scene->list, &first, &end) == mui_success &&
                  end - first <= ROWS,
              "a window the rows cover");
        bool changed = false;
        for (uint32_t i = first; i < end; i++)
        {
            int32_t key = (int32_t)i - scene->above + 3200;
            muiNodeId row = scene->rows[key % ROWS];
            uint32_t bound = 0;
            if (muiNode_GetBoundVirtualItem(scene->context, row, &bound) != mui_success ||
                bound != i)
            {
                changed = true;
                SetHeight(scene->context, row,
                          scene->tall ? 30.0f + 10.0f * (float)(key % 3) : 20.0f);
                CHECK(muiNode_BindVirtualItem(scene->context, row, i) == mui_success, "bind");
            }
        }
        if (!changed)
        {
            break;
        }
        Compute(scene);
    }
}

static void MakeScene(Scene* scene, bool fixed, bool tall)
{
    *scene = (Scene){.tall = tall};
    muiContextDef def = muiDefaultContextDef();
    CHECK(muiCreateContext(&def, &scene->context) == mui_success, "context");
    muiContext* context = scene->context;
    scene->root = Node(context, s_nullNode);
    scene->list = Node(context, scene->root);
    muiLayoutStyle style = muiDefaultLayoutStyle();
    style.scrollAxes = mui_scrollVertical;
    style.container.direction = mui_flexColumn;
    style.sizing.width = (muiDimension){0.0f, PORT, mui_dimensionValue};
    style.sizing.height = (muiDimension){0.0f, PORT, mui_dimensionValue};
    CHECK(muiNode_SetLayoutValues(context, scene->list, &style,
                                  MUI_PROPERTY_BIT(mui_propertyScrollAxes) |
                                      MUI_PROPERTY_BIT(mui_propertyFlexDirection) |
                                      MUI_PROPERTY_BIT(mui_propertyWidth) |
                                      MUI_PROPERTY_BIT(mui_propertyHeight)) == mui_success,
          "list style");
    muiVirtualList list = muiDefaultVirtualList();
    list.itemCount = 100;
    list.extent = 20.0f;
    list.fixed = fixed;
    list.overscan = 60.0f;
    CHECK(muiNode_SetVirtualList(context, scene->list, &list) == mui_success, "list");
    for (int i = 0; i < ROWS; i++)
    {
        scene->rows[i] = Node(context, scene->list);
    }
    Layout(scene);
}

static void GoTo(Scene* scene, float y)
{
    CHECK(muiNode_SetScroll(scene->context, scene->list, 0.0f, y) == mui_success, "scroll");
    Layout(scene);
}

static float Offset(const Scene* scene)
{
    float x = 0.0f;
    float y = 0.0f;
    CHECK(muiNode_GetScroll(scene->context, scene->list, &x, &y) == mui_success, "read");
    return y;
}

// The key of the item at the middle of the list's viewport.
static int32_t Shown(const Scene* scene)
{
    for (uint32_t i = 0; i < 1000; i++)
    {
        float offset = 0.0f;
        float extent = 0.0f;
        if (muiNode_GetVirtualItem(scene->context, scene->list, i, &offset, &extent) ==
                mui_success &&
            offset + extent > Offset(scene) + PORT / 2.0f)
        {
            return (int32_t)i - scene->above;
        }
    }
    CHECK(false, "an item at the middle");
    return 0;
}

// Where the item of a key stands on the surface.
static float Top(const Scene* scene, int32_t key)
{
    muiNodeId row = scene->rows[(key + 3200) % ROWS];
    uint32_t bound = 0;
    float x = 0.0f;
    float y = 0.0f;
    CHECK(muiNode_GetBoundVirtualItem(scene->context, row, &bound) == mui_success &&
              (int32_t)bound - scene->above == key &&
              muiNode_MapToRoot(scene->context, row, 0.0f, 0.0f, &x, &y) == mui_success,
          "its row");
    return y;
}

static void Insert(Scene* scene, uint32_t count)
{
    CHECK(muiNode_InsertVirtualItems(scene->context, scene->list, 0, count) == mui_success,
          "inserted above");
    scene->above += (int32_t)count;
}

static void Remove(Scene* scene, uint32_t count)
{
    CHECK(muiNode_RemoveVirtualItems(scene->context, scene->list, 0, count) == mui_success,
          "removed above");
    scene->above -= (int32_t)count;
}

static bool Near(float a, float b)
{
    return fabsf(a - b) <= 0.01f;
}

static float End(const Scene* scene)
{
    muiSize extent = {0};
    CHECK(muiNode_GetScrollExtent(scene->context, scene->list, &extent) == mui_success, "extent");
    return extent.height - PORT;
}

// At rest: near the end and at it, few items and more than are left below.
static void TestAtRest(bool fixed, bool tall)
{
    static const float s_back[] = {0.0f, 7.0f, 100.0f};
    for (size_t i = 0; i < sizeof s_back / sizeof s_back[0]; i++)
    {
        Scene scene;
        MakeScene(&scene, fixed, tall);
        // Twice: an estimated list grows as its last items are measured.
        GoTo(&scene, 1e6f);
        GoTo(&scene, 1e6f);
        GoTo(&scene, End(&scene) - s_back[i]);
        int32_t key = Shown(&scene);
        float top = Top(&scene, key);
        float back = End(&scene) - Offset(&scene);
        Insert(&scene, 3);
        Layout(&scene);
        CHECK(Near(Top(&scene, key), top) && Near(End(&scene) - Offset(&scene), back),
              "three inserted above");
        Insert(&scene, 50);
        Layout(&scene);
        CHECK(Near(Top(&scene, key), top) && Near(End(&scene) - Offset(&scene), back),
              "fifty inserted above");
        Remove(&scene, 60);
        Layout(&scene);
        CHECK(Near(Top(&scene, key), top) && Near(End(&scene) - Offset(&scene), back),
              "sixty removed above");
        // Inserted and laid out twice, as a host with nothing else to do.
        Insert(&scene, 40);
        Layout(&scene);
        Layout(&scene);
        CHECK(Near(Top(&scene, key), top), "forty more");
        muiDestroyContext(scene.context);
    }
}

// Items above measured only when they come near: scrolled up a little at a
// time from the end, what is shown moves by the scroll alone.
static void TestMeasuredLater(void)
{
    Scene scene;
    MakeScene(&scene, false, true);
    GoTo(&scene, 1e6f);
    GoTo(&scene, 1e6f);
    Insert(&scene, 50);
    Layout(&scene);
    for (int i = 0; i < 150; i++)
    {
        int32_t key = Shown(&scene);
        float top = Top(&scene, key);
        GoTo(&scene, Offset(&scene) - 11.0f);
        CHECK(Near(Top(&scene, key), top + 11.0f), "moved by 11, whatever is measured above");
    }
    muiDestroyContext(scene.context);
}

// Goes frames frames on, what is shown moving one way, by at most most a
// frame; how far it moved. Items are inserted above after the third.
static float Watch(Scene* scene, int frames, float sign, float most, uint32_t insert)
{
    float moved = 0.0f;
    for (int i = 0; i < frames; i++)
    {
        int32_t key = Shown(scene);
        float top = Top(scene, key);
        if (i == 3 && insert != 0)
        {
            Insert(scene, insert);
        }
        scene->timeNs += 16000000;
        Layout(scene);
        float step = (Top(scene, key) - top) * sign;
        CHECK(step >= -0.01f && step <= most, "a frame without a jump");
        moved += step;
    }
    return moved;
}

static void TestStep(bool tall, uint32_t insert)
{
    // Up from the end: items above come into view, and are measured, while
    // the step glides.
    Scene scene;
    MakeScene(&scene, false, tall);
    GoTo(&scene, 1e6f);
    GoTo(&scene, 1e6f);
    const muiWheelEvent wheel = {.timeNs = scene.timeNs, .x = 100.0f, .y = 100.0f, .deltaY = 1.0f};
    bool handled = false;
    CHECK(muiNode_RouteWheel(scene.context, scene.root, &wheel, &handled) == mui_success && handled,
          "wheel");
    float moved = Watch(&scene, 12, 1.0f, 40.0f, insert);
    CHECK(Near(moved, 100.0f), "a step of 100");
    CHECK(!muiNode_IsUpdatePending(scene.context, scene.root), "done");
    muiDestroyContext(scene.context);
}

static void Touch(Scene* scene, muiPointerAction action, float y)
{
    const muiPointerEvent event = {scene->timeNs, 7, mui_pointerTouch,
                                   action,        0, action == mui_pointerRelease ? 0u : 1u,
                                   100.0f,        y, 0};
    CHECK(muiNode_RoutePointer(scene->context, scene->root, &event) == mui_success, "touch");
    muiPointerRecord record = {0};
    while (muiContext_TakePointerRecord(scene->context, &record) == mui_success)
    {
        bool taken = false;
        CHECK(muiContext_DispatchPointerRecord(scene->context, &record, &taken) == mui_success,
              "dispatch");
    }
}

// A finger pulls the list down from its end, its older items inserted
// under way, and lets it fly.
static void TestDragAndFling(bool tall, uint32_t insert)
{
    Scene scene;
    MakeScene(&scene, false, tall);
    GoTo(&scene, 1e6f);
    GoTo(&scene, 1e6f);
    Touch(&scene, mui_pointerPress, 20.0f);
    int32_t key = 0;
    float top = 0.0f;
    for (int i = 1; i <= 10; i++)
    {
        scene.timeNs += 10000000;
        Touch(&scene, mui_pointerMove, 20.0f + 12.0f * (float)i);
        Layout(&scene);
        if (i > 1)
        {
            CHECK(Near(Top(&scene, key), top + 12.0f), "under the finger");
        }
        if (i == 5 && insert != 0)
        {
            Insert(&scene, insert);
            Layout(&scene);
        }
        key = Shown(&scene);
        top = Top(&scene, key);
    }
    Touch(&scene, mui_pointerRelease, 140.0f);
    CHECK(muiNode_IsUpdatePending(scene.context, scene.root), "flies");
    float moved = Watch(&scene, 60, 1.0f, 25.0f, insert);
    CHECK(moved > 300.0f, "far");
    muiDestroyContext(scene.context);
}

// Reloaded while a step glides: the step goes on from where it was.
static void TestSetAnew(void)
{
    Scene scene;
    MakeScene(&scene, true, false);
    GoTo(&scene, 1000.0f);
    const muiWheelEvent wheel = {.timeNs = scene.timeNs, .x = 100.0f, .y = 100.0f, .deltaY = -1.0f};
    bool handled = false;
    CHECK(muiNode_RouteWheel(scene.context, scene.root, &wheel, &handled) == mui_success && handled,
          "wheel");
    float moved = Watch(&scene, 4, -1.0f, 40.0f, 0);
    int32_t key = Shown(&scene);
    float top = Top(&scene, key);
    // Thirty more items above, by a list set anew and every row bound to
    // its item's new index.
    muiVirtualList list = muiDefaultVirtualList();
    list.itemCount = 130;
    list.extent = 20.0f;
    list.fixed = true;
    list.overscan = 60.0f;
    CHECK(muiNode_SetVirtualList(scene.context, scene.list, &list) == mui_success, "set anew");
    for (int i = 0; i < ROWS; i++)
    {
        uint32_t bound = 0;
        if (muiNode_GetBoundVirtualItem(scene.context, scene.rows[i], &bound) == mui_success)
        {
            CHECK(muiNode_BindVirtualItem(scene.context, scene.rows[i], bound + 30) == mui_success,
                  "bound again");
        }
    }
    scene.above += 30;
    Layout(&scene);
    CHECK(Near(Top(&scene, key), top), "where it was");
    moved += Watch(&scene, 10, -1.0f, 40.0f, 0);
    CHECK(Near(moved, 100.0f), "a step of 100 in all");
    muiDestroyContext(scene.context);
}

int main(void)
{
    TestAtRest(true, false);
    TestAtRest(false, false);
    TestAtRest(false, true);
    TestMeasuredLater();
    for (int tall = 0; tall < 2; tall++)
    {
        TestStep(tall != 0, 0);
        TestStep(tall != 0, 50);
        TestDragAndFling(tall != 0, 0);
        TestDragAndFling(tall != 0, 50);
    }
    TestSetAnew();
    return s_failures == 0 ? 0 : 1;
}
