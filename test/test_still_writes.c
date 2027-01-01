// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// Writes that change nothing: a host that gives every node all its
// values before each frame gets the frames, and the work, of one that
// writes what changed alone. What a write does besides its value, taking
// a property from a class and stopping a transition, it does for an equal
// value too.

#include "test_harness.h"

#include "maul-ui/context.h"
#include "maul-ui/draw.h"
#include "maul-ui/interaction.h"
#include "maul-ui/layout.h"
#include "maul-ui/node.h"
#include "maul-ui/style.h"
#include "maul-ui/text_style.h"
#include "maul-ui/transition.h"
#include "maul-ui/visual.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

enum
{
    NODES = 24,
    FRAMES = 400
};

static const muiNodeId s_nullNode = {0, 0};

typedef struct Values
{
    muiLayoutStyle layout;
    muiVisualStyle visual;
    muiTextStyle text;
    muiInteractionStyle interaction;
} Values;

typedef struct Side
{
    muiContext* context;
    muiNodeId nodes[NODES];
} Side;

static uint32_t Random(uint32_t* state)
{
    *state ^= *state << 13;
    *state ^= *state >> 17;
    *state ^= *state << 5;
    return *state;
}

static muiDimension Length(float value)
{
    return (muiDimension){0.0f, value, mui_dimensionValue};
}

static Side MakeSide(void)
{
    Side side = {0};
    muiContextDef def = muiDefaultContextDef();
    CHECK(muiCreateContext(&def, &side.context) == mui_success, "a context");
    for (uint32_t i = 0; i < NODES; i++)
    {
        muiNodeDef node = muiDefaultNodeDef();
        CHECK(muiCreateNode(side.context, &node, &side.nodes[i]) == mui_success, "a node");
        // Each below one before it, so the tree has all depths.
        CHECK(i == 0 || muiNode_InsertChild(side.context, side.nodes[(i - 1) / 3], side.nodes[i],
                                            s_nullNode) == mui_success,
              "in the tree");
    }
    return side;
}

static void Write(const Side* side, uint32_t i, const Values* values)
{
    muiContext* context = side->context;
    muiNodeId node = side->nodes[i];
    CHECK(muiNode_SetLayoutValues(context, node, &values->layout, MUI_LAYOUT_PROPERTIES) ==
                  mui_success &&
              muiNode_SetVisualValues(context, node, &values->visual, MUI_VISUAL_PROPERTIES) ==
                  mui_success &&
              muiNode_SetTextValues(context, node, &values->text, MUI_TEXT_PROPERTIES) ==
                  mui_success &&
              muiNode_SetInteractionValues(context, node, &values->interaction,
                                           MUI_INTERACTION_PROPERTIES) == mui_success,
          "a write");
}

static muiDrawList Frame(const Side* side, uint64_t timeNs)
{
    const muiLayoutInput layout = {400.0f, 300.0f, NULL, NULL, timeNs, NULL, {0, 0, 0, 0}};
    const muiDrawInput draw = {1, 1.0f, NULL, NULL};
    muiDrawList list = {0};
    CHECK(muiNode_ComputeLayout(side->context, side->nodes[0], &layout) == mui_success &&
              muiNode_BuildDrawList(side->context, side->nodes[0], &draw) == mui_success &&
              muiContext_GetDrawList(side->context, &list) == mui_success,
          "a frame");
    return list;
}

static bool IsSameList(const muiDrawList* a, const muiDrawList* b)
{
    return a->header.generation == b->header.generation && a->commandCount == b->commandCount &&
           a->clipCount == b->clipCount && a->gradientCount == b->gradientCount &&
           memcmp(a->commands, b->commands, a->commandCount * sizeof *a->commands) == 0 &&
           memcmp(a->clips, b->clips, a->clipCount * sizeof *a->clips) == 0 &&
           memcmp(a->gradients, b->gradients, a->gradientCount * sizeof *a->gradients) == 0;
}

// Changes one value of a node, now and then to what it is.
static void Change(Values* values, uint32_t* state)
{
    float some = (float)(Random(state) % 4);
    switch (Random(state) % 8)
    {
    case 0:
        values->layout.sizing.width = Length(20.0f + 10.0f * some);
        break;
    case 1:
        values->layout.padding.start = some;
        break;
    case 2:
        values->visual.background = (muiColor){some * 0.25f, 0.5f, 0.0f, 1.0f};
        break;
    case 3:
        values->visual.radius.topEnd = Length(some);
        break;
    case 4:
        values->visual.gradient =
            (muiGradient){.kind = mui_gradientLinear,
                          .stopCount = 2,
                          .angle = some,
                          .stops = {{{1.0f, 0.0f, 0.0f, 1.0f}, 0.0f}, {{0, 0, 1, 1}, 1.0f}}};
        break;
    case 5:
        values->text.size = Length(10.0f + some);
        break;
    case 6:
        values->visual.outerShadow = (muiShadow){{0, 0, 0, 1}, some, 1.0f, 2.0f, 0.0f};
        break;
    default:
        values->interaction.tabOrder = (int32_t)some;
        break;
    }
}

// One side writes everything before every frame, the other only what was
// changed: the same lists, generation and all, and the same work.
static void TestEveryFrame(void)
{
    Side all = MakeSide();
    Side few = MakeSide();
    static Values s_values[NODES];
    static Values s_written[NODES];
    for (uint32_t i = 0; i < NODES; i++)
    {
        s_values[i] = (Values){muiDefaultLayoutStyle(), muiDefaultVisualStyle(),
                               muiDefaultTextStyle(), muiDefaultInteractionStyle()};
        s_values[i].layout.sizing.height = Length(12.0f);
        s_written[i] = s_values[i];
        Write(&all, i, &s_values[i]);
        Write(&few, i, &s_values[i]);
    }
    uint32_t state = 0x2545F491u;
    bool same = true;
    uint32_t still = 0;
    for (uint32_t frame = 0; frame < FRAMES && same; frame++)
    {
        // Most frames change nothing, as most of a program's do.
        uint32_t changes = Random(&state) % 4 == 0 ? 1 + Random(&state) % 3 : 0;
        for (; changes > 0; changes--)
        {
            Change(&s_values[Random(&state) % NODES], &state);
        }
        uint64_t before = 0;
        muiDrawList last = {0};
        (void)muiContext_GetDrawList(all.context, &last);
        before = last.header.generation;
        for (uint32_t i = 0; i < NODES; i++)
        {
            Write(&all, i, &s_values[i]);
            if (memcmp(&s_written[i], &s_values[i], sizeof s_values[i]) != 0)
            {
                Write(&few, i, &s_values[i]);
                s_written[i] = s_values[i];
            }
        }
        muiDrawList a = Frame(&all, 0);
        muiDrawList b = Frame(&few, 0);
        still += a.header.generation == before ? 1 : 0;
        muiWorkCounts x = muiContext_GetWorkCounts(all.context);
        muiWorkCounts y = muiContext_GetWorkCounts(few.context);
        same = IsSameList(&a, &b) && memcmp(&x, &y, sizeof x) == 0;
        if (!same)
        {
            printf("frame %u: generations %llu and %llu, painted %llu and %llu, sized %llu and "
                   "%llu\n",
                   frame, (unsigned long long)a.header.generation,
                   (unsigned long long)b.header.generation, (unsigned long long)x.paintCount,
                   (unsigned long long)y.paintCount, (unsigned long long)x.sizeCount,
                   (unsigned long long)y.sizeCount);
        }
    }
    CHECK(same, "writing everything is writing what changed");
    CHECK(still > FRAMES / 2, "and a frame that changes nothing keeps its list");
    muiDestroyContext(all.context);
    muiDestroyContext(few.context);
}

// An equal value takes the property from the class, whose next change
// does not reach the node, and a zero's sign is a change.
static void TestWhatAWriteDoes(void)
{
    Side side = MakeSide();
    muiContext* context = side.context;
    const muiPropertyMask background = MUI_PROPERTY_BIT(mui_propertyBackground);
    const muiStyleDef def = muiDefaultStyleDef();
    muiStyleId style = {0};
    muiVisualStyle visual = muiDefaultVisualStyle();
    visual.background = (muiColor){1.0f, 0.0f, 0.0f, 1.0f};
    CHECK(muiCreateStyle(context, &def, &style) == mui_success &&
              muiStyle_SetVisualValues(context, style, mui_variantBase, &visual, background) ==
                  mui_success &&
              muiNode_SetClasses(context, side.nodes[1], &style, 1) == mui_success,
          "a class");
    (void)Frame(&side, 0);
    CHECK(muiNode_SetVisualValues(context, side.nodes[1], &visual, background) == mui_success,
          "the class's own value");
    visual.background.g = 1.0f;
    CHECK(muiStyle_SetVisualValues(context, style, mui_variantBase, &visual, background) ==
              mui_success,
          "the class changes");
    (void)Frame(&side, 0);
    muiVisualStyle now = {0};
    CHECK(muiNode_GetVisualStyle(context, side.nodes[1], &now) == mui_success &&
              now.background.g == 0.0f,
          "the node keeps what it was given");
    now.background.g = -0.0f;
    CHECK(muiNode_SetVisualValues(context, side.nodes[1], &now, background) == mui_success &&
              muiNode_GetVisualStyle(context, side.nodes[1], &now) == mui_success &&
              signbit(now.background.g),
          "a zero of the other sign is written");
    muiDestroyContext(context);
}

// A write of the value a transition has reached stops it there.
static void TestStopsATransition(void)
{
    Side side = MakeSide();
    muiContext* context = side.context;
    const muiPropertyMask opacity = MUI_PROPERTY_BIT(mui_propertyOpacity);
    const muiStyleDef def = muiDefaultStyleDef();
    muiTransitionDef motion = muiDefaultTransitionDef();
    motion.durationNs = 1000;
    muiTransitionId transition = {0};
    muiStyleId style = {0};
    muiVisualStyle visual = muiDefaultVisualStyle();
    visual.opacity = 0.0f;
    CHECK(muiCreateStyle(context, &def, &style) == mui_success &&
              muiCreateTransition(context, &motion, &transition) == mui_success &&
              muiStyle_SetVisualValues(context, style, mui_variantHovered, &visual, opacity) ==
                  mui_success &&
              muiStyle_SetTransition(context, style, mui_variantBase, transition, mui_groupVisual,
                                     opacity) == mui_success &&
              muiStyle_SetTransition(context, style, mui_variantHovered, transition,
                                     mui_groupVisual, opacity) == mui_success &&
              muiNode_SetClasses(context, side.nodes[1], &style, 1) == mui_success,
          "a class that fades");
    (void)Frame(&side, 1);
    CHECK(muiNode_SetStates(context, side.nodes[1], mui_stateHovered) == mui_success, "hovered");
    (void)Frame(&side, 1);
    (void)Frame(&side, 500);
    // What does not move is written again at no cost, whatever else does.
    muiLayoutStyle layout = muiDefaultLayoutStyle();
    layout.sizing.width = Length(40.0f);
    CHECK(muiNode_SetLayoutValues(context, side.nodes[1], &layout, MUI_LAYOUT_PROPERTIES) ==
              mui_success,
          "a width");
    (void)Frame(&side, 550);
    uint64_t sized = muiContext_GetWorkCounts(context).sizeCount;
    CHECK(muiNode_SetLayoutValues(context, side.nodes[1], &layout, MUI_LAYOUT_PROPERTIES) ==
              mui_success,
          "the same width");
    (void)Frame(&side, 600);
    CHECK(muiContext_GetWorkCounts(context).sizeCount == sized, "no layout while it fades");
    muiVisualStyle now = {0};
    CHECK(muiNode_GetVisualStyle(context, side.nodes[1], &now) == mui_success &&
              now.opacity > 0.0f && now.opacity < 1.0f,
          "half way");
    float reached = now.opacity;
    CHECK(muiNode_SetVisualValues(context, side.nodes[1], &now, opacity) == mui_success,
          "given what it is at");
    (void)Frame(&side, 900);
    CHECK(muiNode_GetVisualStyle(context, side.nodes[1], &now) == mui_success &&
              now.opacity == reached &&
              !muiNode_IsTransitioning(context, side.nodes[1], mui_propertyOpacity),
          "it stays there");
    muiDestroyContext(context);
}

// A gradient filled field by field in memory that held something else:
// its padding and the stops it does not use are not compared.
static void TestGradientFromUsedMemory(void)
{
    Side side = MakeSide();
    uint64_t first = 0;
    for (int pattern = 0; pattern < 3; pattern++)
    {
        muiVisualStyle visual = muiDefaultVisualStyle();
        memset(&visual.gradient, pattern * 0x3C, sizeof visual.gradient);
        visual.gradient.kind = mui_gradientLinear;
        visual.gradient.stopCount = 2;
        visual.gradient.angle = 90.0f;
        visual.gradient.stops[0] = (muiGradientStop){{1.0f, 0.0f, 0.0f, 1.0f}, 0.0f};
        visual.gradient.stops[1] = (muiGradientStop){{0.0f, 0.0f, 1.0f, 1.0f}, 1.0f};
        CHECK(muiNode_SetVisualValues(side.context, side.nodes[0], &visual,
                                      MUI_VISUAL_PROPERTIES) == mui_success,
              "a gradient");
        uint64_t generation = Frame(&side, 0).header.generation;
        CHECK(pattern == 0 || generation == first, "the same gradient keeps the list");
        first = generation;
    }
    muiVisualStyle visual = {0};
    CHECK(muiNode_GetVisualStyle(side.context, side.nodes[0], &visual) == mui_success, "its look");
    visual.gradient.stops[1].position = 0.5f;
    CHECK(muiNode_SetVisualValues(side.context, side.nodes[0], &visual, MUI_VISUAL_PROPERTIES) ==
                  mui_success &&
              Frame(&side, 0).header.generation != first,
          "another last stop does not");
    // One of no kind has no angle and no stops to compare.
    for (int pattern = 0; pattern < 3; pattern++)
    {
        memset(&visual.gradient, pattern * 0x3C, sizeof visual.gradient);
        visual.gradient.kind = mui_gradientNone;
        visual.gradient.stopCount = 0;
        CHECK(muiNode_SetVisualValues(side.context, side.nodes[0], &visual,
                                      MUI_VISUAL_PROPERTIES) == mui_success,
              "no gradient");
        uint64_t generation = Frame(&side, 0).header.generation;
        CHECK(pattern == 0 || generation == first, "none again keeps the list");
        first = generation;
    }
    muiDestroyContext(side.context);
}

int main(void)
{
    TestEveryFrame();
    TestGradientFromUsedMemory();
    TestWhatAWriteDoes();
    TestStopsATransition();
    return s_failures == 0 ? 0 : 1;
}
