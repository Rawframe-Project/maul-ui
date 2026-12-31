// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// What a virtual list shows stays put while the list changes above it, as
// when a chat loads its older messages: near its end and at it, with items
// inserted, removed and measured only later, at rest, and while a step, a
// fling or a finger moves it, which then goes on as if nothing happened.
// Last, all of it in any order: random edits, input and layouts, against a
// list nothing changes in that gets the same input.

#include "test_harness.h"

#include "maul-ui/context.h"
#include "maul-ui/event.h"
#include "maul-ui/focus.h"
#include "maul-ui/interaction.h"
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
    ROWS = 128,
    // Added to a key for its row: keys may be below 0.
    KEYS = 128 * 256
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
    float overscan;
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
            int32_t key = (int32_t)i - scene->above + KEYS;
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

static void MakeScene(Scene* scene, bool fixed, bool tall, float overscan)
{
    *scene = (Scene){.tall = tall, .overscan = overscan};
    muiContextDef def = muiDefaultContextDef();
    def.limits.virtualItems = 40000;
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
    list.overscan = overscan;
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
    float middle = Offset(scene) + PORT / 2.0f;
    uint32_t low = 0;
    uint32_t high = 40000;
    while (low < high)
    {
        uint32_t at = low + (high - low) / 2;
        float offset = 0.0f;
        float extent = 0.0f;
        bool before = muiNode_GetVirtualItem(scene->context, scene->list, at, &offset, &extent) ==
                          mui_success &&
                      offset + extent <= middle;
        low = before ? at + 1 : low;
        high = before ? high : at;
    }
    float offset = 0.0f;
    float extent = 0.0f;
    CHECK(muiNode_GetVirtualItem(scene->context, scene->list, low, &offset, &extent) == mui_success,
          "an item at the middle");
    return (int32_t)low - scene->above;
}

// Where the item of a key stands on the surface.
static float Top(const Scene* scene, int32_t key)
{
    muiNodeId row = scene->rows[(key + KEYS) % ROWS];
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
        MakeScene(&scene, fixed, tall, 60.0f);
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
    MakeScene(&scene, false, true, 60.0f);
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
    MakeScene(&scene, false, tall, 60.0f);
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
                                   action,        0, action >= mui_pointerRelease ? 0u : 1u,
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
    MakeScene(&scene, false, tall, 60.0f);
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

static void SetCount(Scene* scene, bool fixed, uint32_t count)
{
    muiVirtualList list = muiDefaultVirtualList();
    list.itemCount = count;
    list.extent = 20.0f;
    list.fixed = fixed;
    list.overscan = scene->overscan;
    CHECK(muiNode_SetVirtualList(scene->context, scene->list, &list) == mui_success, "set anew");
}

// Sets the list anew with count items, change more of them above, and
// binds each row to its item again.
static void Reload(Scene* scene, bool fixed, uint32_t count, int32_t change)
{
    SetCount(scene, fixed, count);
    for (int i = 0; i < ROWS; i++)
    {
        uint32_t bound = 0;
        if (muiNode_GetBoundVirtualItem(scene->context, scene->rows[i], &bound) != mui_success)
        {
            continue;
        }
        int64_t index = (int64_t)bound + change;
        CHECK((index >= 0 && index < count
                   ? muiNode_BindVirtualItem(scene->context, scene->rows[i], (uint32_t)index)
                   : muiNode_UnbindVirtualItem(scene->context, scene->rows[i])) == mui_success,
              "bound again");
    }
    scene->above += change;
}

// A finger moves between the insertion and the next layout, and may lift
// there: the list goes on from where it is.
static void TestInputBeforeLayout(void)
{
    Scene scene;
    MakeScene(&scene, true, false, 60.0f);
    GoTo(&scene, 1700.0f);
    Touch(&scene, mui_pointerPress, 20.0f);
    scene.timeNs += 10000000;
    Touch(&scene, mui_pointerMove, 30.0f);
    CHECK(Offset(&scene) == 1690.0f, "down by 10");
    Insert(&scene, 50);
    scene.timeNs += 10000000;
    Touch(&scene, mui_pointerMove, 40.0f);
    CHECK(Offset(&scene) == 2680.0f, "by 10 more, 1,000 further on");
    Touch(&scene, mui_pointerCancel, 40.0f);
    Layout(&scene);
    CHECK(Offset(&scene) == 2680.0f, "there");
    muiDestroyContext(scene.context);
}

// A step up, and the list set anew without its first thirty items under
// way: it ends where they would have been left out from the start.
static void TestSetAnewShorter(void)
{
    Scene scene;
    MakeScene(&scene, true, false, 60.0f);
    GoTo(&scene, 1700.0f);
    const muiWheelEvent wheel = {.timeNs = scene.timeNs, .x = 100.0f, .y = 100.0f, .deltaY = 1.0f};
    bool handled = false;
    CHECK(muiNode_RouteWheel(scene.context, scene.root, &wheel, &handled) == mui_success && handled,
          "wheel");
    float moved = Watch(&scene, 2, 1.0f, 40.0f, 0);
    Reload(&scene, true, 70, -30);
    Layout(&scene);
    moved += Watch(&scene, 12, 1.0f, 40.0f, 0);
    CHECK(Near(moved, 100.0f) && Near(Offset(&scene), 1000.0f), "at 1,000");
    muiDestroyContext(scene.context);
}

// Destroys every row and makes new ones, bound to nothing.
static void Renew(Scene* scene)
{
    for (int i = 0; i < ROWS; i++)
    {
        CHECK(muiDestroyNode(scene->context, scene->rows[i]) == mui_success, "destroyed");
        scene->rows[i] = Node(scene->context, scene->list);
    }
}

// Set anew and edited before the layout: emptied and filled again, its
// rows still bound, and near its end with its rows destroyed and more items
// inserted above than are left below.
static void TestSetAnewThenEdited(bool fixed)
{
    Scene scene;
    MakeScene(&scene, fixed, false, 60.0f);
    GoTo(&scene, 1700.0f);
    SetCount(&scene, fixed, 0);
    CHECK(muiNode_InsertVirtualItems(scene.context, scene.list, 0, 100) == mui_success, "filled");
    Layout(&scene);
    CHECK(Offset(&scene) == 1700.0f, "filled again: where it was");
    SetCount(&scene, fixed, 100);
    Renew(&scene);
    Insert(&scene, 50);
    Layout(&scene);
    CHECK(Offset(&scene) == 2700.0f, "fifty more above: 1,000 further on");
    muiDestroyContext(scene.context);
}

// Reloaded while a step glides: the step goes on from where it was.
static void TestSetAnew(void)
{
    Scene scene;
    MakeScene(&scene, true, false, 60.0f);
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

static uint32_t s_random;

// The next number below bound of a fixed sequence (xorshift).
static uint32_t Next(uint32_t bound)
{
    s_random ^= s_random << 13;
    s_random ^= s_random >> 17;
    s_random ^= s_random << 5;
    return s_random % bound;
}

// What a random run did, printed when it fails.
static char s_steps[16384];
static size_t s_stepLength;

static void Note(const char* what, uint32_t a, uint32_t b)
{
    size_t left = sizeof s_steps - s_stepLength;
    int length = snprintf(s_steps + s_stepLength, left, " %s(%u,%u)", what, a, b);
    s_stepLength += length > 0 && (size_t)length < left ? (size_t)length : 0;
}

static uint32_t CountOf(const Scene* scene)
{
    // The count is the first index with no item.
    uint32_t low = 0;
    uint32_t high = 1u << 20;
    while (low < high)
    {
        uint32_t middle = low + (high - low) / 2;
        float offset = 0.0f;
        float extent = 0.0f;
        bool there = muiNode_GetVirtualItem(scene->context, scene->list, middle, &offset,
                                            &extent) == mui_success;
        low = there ? middle + 1 : low;
        high = there ? high : middle;
    }
    return low;
}

// Where the item of a key stands in the viewport, by the list's sums and
// its offset, bound to a row or not.
static float Stands(const Scene* scene, int32_t key)
{
    double offset = 0.0;
    float extent = 0.0f;
    double x = 0.0;
    double y = 0.0;
    CHECK(muiNode_GetVirtualItemPosition(scene->context, scene->list,
                                         (uint32_t)(key + scene->above), &offset,
                                         &extent) == mui_success &&
              muiNode_GetScrollPosition(scene->context, scene->list, &x, &y) == mui_success,
          "an item");
    return (float)(offset - y);
}

// The two lists of a random run, and the finger on both.
typedef struct Pair
{
    Scene changed;
    Scene still;
    bool fixed;
    // Items above all the run plays with: many put it where a long list
    // moves its origin.
    uint32_t base;
    // Set anew since the last layout: until the next, its offset and its
    // items' places are the old list's.
    bool reloaded;
    // And its rows destroyed: the list no longer knows what it showed, so
    // only its own edits may change it before the next layout.
    bool lost;
    bool touching;
    float finger;
} Pair;

static void Advance(Pair* pair, uint64_t ns)
{
    pair->changed.timeNs += ns;
    pair->still.timeNs += ns;
}

static void Finger(Pair* pair, muiPointerAction action)
{
    Touch(&pair->changed, action, pair->finger);
    Touch(&pair->still, action, pair->finger);
}

static void Turn(Pair* pair, float delta)
{
    Scene* const scenes[] = {&pair->changed, &pair->still};
    for (int i = 0; i < 2; i++)
    {
        const muiWheelEvent wheel = {
            .timeNs = scenes[i]->timeNs, .x = 100.0f, .y = 100.0f, .deltaY = delta};
        bool handled = false;
        CHECK(muiNode_RouteWheel(scenes[i]->context, scenes[i]->root, &wheel, &handled) ==
                  mui_success,
              "wheel");
    }
}

static void Page(Pair* pair)
{
    Scene* const scenes[] = {&pair->changed, &pair->still};
    for (int i = 0; i < 2; i++)
    {
        const muiKeyEvent key = {.timeNs = scenes[i]->timeNs, .code = mui_codePageUp, .down = true};
        bool handled = false;
        CHECK(muiNode_RouteKey(scenes[i]->context, scenes[i]->root, &key, &handled) == mui_success,
              "key");
    }
}

// Loads the same items again: emptied and filled by an insertion, its rows
// left bound, or set anew with every row destroyed. The latter not where
// items are measured: their sizes above would be lost with it.
static void LoadAgain(Pair* pair)
{
    Scene* scene = &pair->changed;
    uint32_t count = CountOf(scene);
    bool renew = !scene->tall && !pair->reloaded && Next(2) == 0;
    Note(renew ? "renew" : "refill", count, 0);
    SetCount(scene, pair->fixed, renew ? count : 0);
    if (renew)
    {
        Renew(scene);
    }
    else
    {
        CHECK(muiNode_InsertVirtualItems(scene->context, scene->list, 0, count) == mui_success,
              "filled again");
    }
    pair->reloaded = true;
    pair->lost = renew;
}

// One edit: above what is shown, or below it, far enough from both that no
// motion of the run meets a limit of the list but the one it begins at.
static void Edit(Pair* pair, int32_t key)
{
    Scene* scene = &pair->changed;
    uint32_t shown = (uint32_t)(key + scene->above);
    uint32_t count = CountOf(scene);
    uint32_t some = 1 + Next(60);
    bool more = shown < pair->base + 400 || (Next(2) == 0 && shown < pair->base + 900);
    switch (pair->lost ? 1 + Next(3) : Next(5))
    {
    case 0:
    {
        int32_t change = more ? (int32_t)some : -(int32_t)some;
        uint32_t below = count - shown - 1;
        // As many below, fewer or more, but a screen of them.
        uint32_t left = below > 30 && Next(2) == 0 ? below - Next(below - 30) : below + Next(9);
        Note(more ? "reload-more" : "reload-fewer", some, left);
        Reload(scene, pair->fixed, (uint32_t)((int32_t)shown + change) + 1 + left, change);
        pair->reloaded = true;
        break;
    }
    case 1:
        Note("insert-below", shown + 15 < count ? shown + 15 : count, some);
        CHECK(muiNode_InsertVirtualItems(scene->context, scene->list,
                                         shown + 15 < count ? shown + 15 : count,
                                         some) == mui_success,
              "inserted below");
        break;
    case 2:
        if (count > shown + 40)
        {
            some = 1 + Next(count - shown - 30);
            Note("remove-below", shown + 30, some);
            CHECK(muiNode_RemoveVirtualItems(scene->context, scene->list, shown + 30, some) ==
                      mui_success,
                  "removed below");
            break;
        }
        [[fallthrough]];
    case 3:
    {
        uint32_t at = Next(shown - 60);
        muiResult result = mui_success;
        if (more)
        {
            result = muiNode_InsertVirtualItems(scene->context, scene->list, at, some);
        }
        else
        {
            some = some < shown - 60 - at ? some : shown - 60 - at;
            result = muiNode_RemoveVirtualItems(scene->context, scene->list, at, some);
        }
        Note(more ? "insert" : "remove", at, some);
        CHECK(result == mui_success, "changed above");
        scene->above += more ? (int32_t)some : -(int32_t)some;
        break;
    }
    default:
        LoadAgain(pair);
        break;
    }
}

// Some input on both lists, all of it toward the start.
static void Input(Pair* pair)
{
    uint32_t kind = pair->touching ? 5 + Next(3) : Next(6);
    Note(kind == 0   ? "wheel"
         : kind == 1 ? "smooth-wheel"
         : kind == 2 ? "page-up"
         : kind == 5 ? "press-or-lift"
         : kind > 5  ? "finger"
                     : "nothing",
         kind, (uint32_t)pair->finger);
    switch (kind)
    {
    case 0:
        Turn(pair, 1.0f);
        break;
    case 1:
        Turn(pair, 0.3f);
        break;
    case 2:
        Page(pair);
        break;
    case 3:
    case 4:
        break;
    case 5:
        if (!pair->touching)
        {
            pair->finger = 20.0f;
            Finger(pair, mui_pointerPress);
            pair->touching = true;
            break;
        }
        Finger(pair, mui_pointerRelease);
        pair->touching = false;
        break;
    default:
        Advance(pair, 8000000);
        pair->finger += 1.0f + (float)Next(14);
        Finger(pair, mui_pointerMove);
        break;
    }
}

static void TestAnyOrder(uint32_t seed)
{
    s_random = seed * 2654435769u + 1;
    s_stepLength = 0;
    s_steps[0] = 0;
    // Items are 20 or 45 long: the base ends near 524,288, by estimates.
    Pair pair = {.fixed = Next(3) == 0, .base = seed % 20 == 0 ? 25900 : 0};
    // As far as the input between two layouts can go, so that items are
    // measured before they are shown: one that first grows in view pushes
    // what is below it on.
    MakeScene(&pair.changed, pair.fixed, !pair.fixed && Next(2) == 0, 1100.0f);
    MakeScene(&pair.still, true, false, 60.0f);
    Scene* scenes[] = {&pair.changed, &pair.still};
    for (int i = 0; i < 2; i++)
    {
        muiInteractionStyle focusable = muiDefaultInteractionStyle();
        focusable.focusMode = mui_focusAll;
        CHECK(muiNode_SetInteractionValues(scenes[i]->context, scenes[i]->list, &focusable,
                                           MUI_PROPERTY_BIT(mui_propertyFocusMode)) ==
                      mui_success &&
                  muiContext_SetFocus(scenes[i]->context, 0, scenes[i]->list, mui_focusByCode) ==
                      mui_success,
              "focus");
        Insert(scenes[i], i == 0 ? pair.base + 500 : 9000);
        Layout(scenes[i]);
        GoTo(scenes[i], 1e6f);
        GoTo(scenes[i], 1e6f);
    }
    GoTo(&pair.still, 100000.0f);
    // At the end, or some way from it.
    GoTo(&pair.changed, Offset(&pair.changed) - (float)(Next(3) * Next(200)));
    for (int layout = 0; layout < 40; layout++)
    {
        int32_t key = Shown(&pair.changed);
        float stood = Stands(&pair.changed, key);
        float still = Offset(&pair.still);
        uint32_t events = Next(5);
        for (uint32_t i = 0; i < events; i++)
        {
            if (Next(2) == 0)
            {
                Edit(&pair, key);
            }
            else
            {
                Input(&pair);
            }
            // Between an edit and a layout too, a row is where the list has
            // its item; and one in view needs no scrolling into it.
            uint32_t bound = 0;
            muiNodeId row = pair.changed.rows[(key + KEYS) % ROWS];
            float x = 0.0f;
            float y = 0.0f;
            if (!pair.reloaded &&
                muiNode_GetBoundVirtualItem(pair.changed.context, row, &bound) == mui_success &&
                (int32_t)bound == key + pair.changed.above)
            {
                float stands = Stands(&pair.changed, key);
                CHECK(muiNode_MapToRoot(pair.changed.context, row, 0.0f, 0.0f, &x, &y) ==
                              mui_success &&
                          fabsf(y - stands) <= 0.02f,
                      "a row where its item is, before the layout");
                if (stands >= 0.0f && stands + 50.0f <= PORT)
                {
                    CHECK(muiNode_ScrollIntoView(pair.changed.context, row) == mui_success &&
                              Stands(&pair.changed, key) == stands,
                          "in view already");
                }
            }
        }
        uint32_t milliseconds = 1 + Next(30);
        Note("layout", (uint32_t)layout, milliseconds);
        Advance(&pair, 1000000ull * milliseconds);
        Layout(&pair.changed);
        Layout(&pair.still);
        pair.reloaded = false;
        pair.lost = false;
        float moved = Stands(&pair.changed, key) - stood;
        float alone = still - Offset(&pair.still);
        if (fabsf(moved - alone) > 0.1f)
        {
            printf("seed %u, layout %d: moved by %g, by the motion alone %g\n", seed, layout,
                   (double)moved, (double)alone);
            printf("fixed %d, tall %d:%s\n", pair.fixed, pair.changed.tall, s_steps);
            CHECK(false, "what is shown moves by the motion alone");
            break;
        }
    }
    muiDestroyContext(pair.changed.context);
    muiDestroyContext(pair.still.context);
}

int main(void)
{
    for (uint32_t seed = 1; seed <= 400; seed++)
    {
        TestAnyOrder(seed);
    }
    // Far down, a step whose target is where the list ends for a moment,
    // set anew, while the origin moves.
    TestAnyOrder(59660);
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
    TestSetAnewShorter();
    TestInputBeforeLayout();
    TestSetAnewThenEdited(true);
    TestSetAnewThenEdited(false);
    return s_failures == 0 ? 0 : 1;
}
