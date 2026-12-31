// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// New safe-area insets reach every node that pads by them, whichever root
// was laid out when they came: two surfaces with insets of their own, and
// a page taken out of the tree while the insets change.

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

int main(void)
{
    TestInsetsGivenToAnotherRoot();
    TestTwoSurfaces();
    TestPageOutWhileTheInsetGoes();
    return s_failures == 0 ? 0 : 1;
}
