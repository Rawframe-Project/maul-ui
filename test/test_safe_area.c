// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// New safe-area insets reach every node that pads by them, whichever root
// was laid out when they came: two surfaces with insets of their own, and
// a page taken out of the tree while the insets change. A surface whose
// own layout is done is at rest, whatever insets another one gets.

#include "test_harness.h"

#include "maul-ui/context.h"
#include "maul-ui/layout.h"
#include "maul-ui/node.h"
#include "maul-ui/style.h"

static const muiNodeId s_null = {0, 0};
static const muiSides s_upright = {40.0f, 0.0f, 0.0f, 0.0f};
static const muiSides s_none = {0.0f, 0.0f, 0.0f, 0.0f};

static muiContext* MakeContext(void)
{
    muiContextDef def = muiDefaultContextDef();
    muiContext* context = NULL;
    CHECK(muiCreateContext(&def, &context) == mui_success, "context");
    return context;
}

static muiNodeId MakeNode(muiContext* context, muiNodeId parent, muiEdgeMask safeArea)
{
    muiNodeDef def = muiDefaultNodeDef();
    muiNodeId node = s_null;
    muiLayoutStyle style = muiDefaultLayoutStyle();
    style.container.direction = mui_flexColumn;
    style.safeArea = safeArea;
    CHECK(muiCreateNode(context, &def, &node) == mui_success &&
              muiNode_SetLayoutValues(context, node, &style, MUI_LAYOUT_PROPERTIES) == mui_success,
          "a node");
    CHECK(parent.index1 == 0 || muiNode_InsertChild(context, parent, node, s_null) == mui_success,
          "in its parent");
    return node;
}

static void LayOut(muiContext* context, muiNodeId root, float width, muiSides safeArea)
{
    const muiLayoutInput input = {
        .availableWidth = width, .availableHeight = 300.0f, .safeArea = safeArea};
    CHECK(muiNode_ComputeLayout(context, root, &input) == mui_success, "laid out");
}

static float HeightOf(const muiContext* context, muiNodeId node)
{
    return muiNode_GetRect(context, node).height;
}

// A bar two levels down pads by the top inset. The insets go while another
// root is laid out, and the bar's root comes after with the same ones, in
// the space it had and in a new one.
static void TestInsetsGivenToAnotherRoot(void)
{
    for (int wider = 0; wider < 2; wider++)
    {
        muiContext* context = MakeContext();
        muiNodeId root = MakeNode(context, s_null, 0);
        muiNodeId page = MakeNode(context, root, 0);
        muiNodeId bar = MakeNode(context, page, mui_edgeTop);
        muiNodeId other = MakeNode(context, s_null, 0);
        LayOut(context, root, 200.0f, s_upright);
        CHECK(HeightOf(context, bar) == 40.0f && HeightOf(context, page) == 40.0f,
              "padded by the top inset");
        LayOut(context, other, 200.0f, s_none);
        LayOut(context, root, wider != 0 ? 250.0f : 200.0f, s_none);
        CHECK(HeightOf(context, bar) == 0.0f && HeightOf(context, page) == 0.0f,
              wider != 0 ? "no inset, no padding, wider" : "no inset, no padding");
        muiDestroyContext(context);
    }
}

// Two surfaces, one with an inset and one with none, laid out in turn: each
// keeps its own.
static void TestTwoSurfaces(void)
{
    muiContext* context = MakeContext();
    muiNodeId roots[2] = {MakeNode(context, s_null, 0), MakeNode(context, s_null, 0)};
    muiNodeId bars[2] = {MakeNode(context, roots[0], mui_edgeTop),
                         MakeNode(context, roots[1], mui_edgeTop)};
    for (int frame = 0; frame < 3; frame++)
    {
        LayOut(context, roots[0], 200.0f, s_upright);
        LayOut(context, roots[1], 200.0f, s_none);
        CHECK(HeightOf(context, bars[0]) == 40.0f && HeightOf(context, bars[1]) == 0.0f,
              "each surface's own inset");
        CHECK(!muiNode_IsUpdatePending(context, roots[0]) &&
                  !muiNode_IsUpdatePending(context, roots[1]),
              "both at rest");
    }
    muiDestroyContext(context);
}

// A page with a bar is taken out, the inset goes, with the device turned or
// with its status bar hidden in the same space, and the page comes back.
static void TestPageOutWhileTheInsetGoes(void)
{
    for (int turned = 0; turned < 2; turned++)
    {
        muiContext* context = MakeContext();
        muiNodeId root = MakeNode(context, s_null, 0);
        muiNodeId page = MakeNode(context, root, 0);
        muiNodeId body = MakeNode(context, page, 0);
        muiNodeId bar = MakeNode(context, body, mui_edgeTop);
        float width = turned != 0 ? 300.0f : 200.0f;
        LayOut(context, root, 200.0f, s_upright);
        CHECK(HeightOf(context, bar) == 40.0f, "padded by the top inset");
        CHECK(muiNode_Detach(context, page) == mui_success, "the page out");
        LayOut(context, root, width, s_none);
        CHECK(muiNode_InsertChild(context, root, page, s_null) == mui_success, "the page back");
        LayOut(context, root, width, s_none);
        CHECK(HeightOf(context, bar) == 0.0f && HeightOf(context, page) == 0.0f,
              turned != 0 ? "back, turned" : "back, the status bar hidden");
        muiDestroyContext(context);
    }
}

static uint32_t s_random = 1;

static uint32_t Next(uint32_t bound)
{
    s_random ^= s_random << 13;
    s_random ^= s_random >> 17;
    s_random ^= s_random << 5;
    return s_random % bound;
}

// Pages move between two surfaces and out of both while the insets of each
// change, in any order: a bar is as high as the inset its surface was last
// laid out with, and with both laid out neither has an update pending.
static void TestAnyOrder(void)
{
    enum
    {
        PAGES = 6,
        STEPS = 20000
    };
    muiContext* context = MakeContext();
    muiNodeId roots[2] = {MakeNode(context, s_null, 0), MakeNode(context, s_null, mui_edgeTop)};
    muiNodeId pages[PAGES];
    muiNodeId bars[PAGES];
    int under[PAGES];
    float insets[2] = {0.0f, 0.0f};
    for (int i = 0; i < PAGES; i++)
    {
        pages[i] = MakeNode(context, s_null, 0);
        bars[i] = MakeNode(context, MakeNode(context, pages[i], 0), mui_edgeTop);
        under[i] = 2;
    }
    for (int step = 0; step < STEPS && s_failures == 0; step++)
    {
        uint32_t page = Next(PAGES);
        uint32_t surface = Next(2);
        if (Next(3) == 0)
        {
            int to = (int)Next(3);
            CHECK(muiNode_Detach(context, pages[page]) == mui_success, "out");
            CHECK(to == 2 ||
                      muiNode_InsertChild(context, roots[to], pages[page], s_null) == mui_success,
                  "in");
            under[page] = to;
        }
        if (Next(3) == 0)
        {
            insets[surface] = (float)(Next(3) * 20);
        }
        uint32_t count = 1 + Next(2);
        for (uint32_t i = 0; i < count; i++)
        {
            uint32_t root = (surface + i) % 2;
            LayOut(context, roots[root], 200.0f, (muiSides){insets[root], 0.0f, 0.0f, 0.0f});
            for (int at = 0; at < PAGES; at++)
            {
                CHECK(under[at] != (int)root || HeightOf(context, bars[at]) == insets[root],
                      "as high as its surface's inset");
            }
            CHECK(!muiNode_IsUpdatePending(context, roots[root]), "laid out, nothing pending");
        }
        CHECK(count == 1 || !muiNode_IsUpdatePending(context, roots[surface]),
              "both laid out, both at rest");
        if (s_failures != 0)
        {
            printf("step %d\n", step);
        }
    }
    muiDestroyContext(context);
}

int main(void)
{
    TestInsetsGivenToAnotherRoot();
    TestTwoSurfaces();
    TestPageOutWhileTheInsetGoes();
    TestAnyOrder();
    return s_failures == 0 ? 0 : 1;
}
