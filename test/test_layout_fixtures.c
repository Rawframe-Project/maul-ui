// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// Runs the layout fixture corpus (test/layout/*.txt): builds each tree,
// lays it out, and compares every rectangle with Chrome's within 1/32
// unit, twice Chrome's 1/64 px step, and every scroll container's extent
// along the axes it scrolls with Chrome's scrollWidth and scrollHeight,
// whole pixels, within 1.

#include "test_harness.h"

#include "generated/layout_fixtures.h"
#include "maul-ui/context.h"
#include "maul-ui/layout.h"
#include "maul-ui/node.h"
#include "maul-ui/scroll.h"
#include "maul-ui/style.h"

#include <math.h>
#include <stdio.h>

enum
{
    MAX_NODES = 64
};

static const float TOLERANCE = 1.0f / 32.0f;

// An image keeps its ratio when one side is given, and is as large as it
// is otherwise: only its container's flexing makes it smaller.
static muiSize MeasureImage(muiSize natural, muiMeasureAxis width, muiMeasureAxis height)
{
    if (width.mode == mui_measureExact)
    {
        return (muiSize){width.size, width.size * natural.height / natural.width};
    }
    if (height.mode == mui_measureExact)
    {
        return (muiSize){height.size * natural.width / natural.height, height.size};
    }
    return natural;
}

// Words of their own widths, broken greedily at a width, at least one a
// line: the widest line, and how many there are.
static float BreakWords(const LayoutFixtureNode* node, float width, float* linesOut)
{
    float widest = 0.0f;
    float line = 0.0f;
    *linesOut = 1.0f;
    for (uint32_t i = 0; i < node->words; i++)
    {
        if (line > 0.0f && line + node->widths[i] > width + TOLERANCE)
        {
            *linesOut += 1.0f;
            line = 0.0f;
        }
        line += node->widths[i];
        widest = fmaxf(widest, line);
    }
    return widest;
}

// As muiMeasureText measures a text of those words.
static muiSize MeasureWords(const LayoutFixtureNode* node, muiMeasureAxis width)
{
    float lines = 1.0f;
    float space = width.mode == mui_measureMinContent   ? 0.0f
                  : width.mode == mui_measureMaxContent ? INFINITY
                                                        : width.size;
    float across = BreakWords(node, space, &lines);
    if (width.mode == mui_measureExact)
    {
        across = width.size;
    }
    else if (width.mode == mui_measureAtMost && lines > 1.0f)
    {
        float longest = fmaxf(across, space);
        if (across > space)
        {
            (void)BreakWords(node, longest, &lines);
        }
        across = longest;
    }
    return (muiSize){across, lines * node->content.height};
}

// Host content: the fixture node whose index is the host key. Words wrap
// greedily as Chrome's inline blocks do: as many a line as the width
// holds, at least one.
static muiSize MeasureFixture(void* user, muiNodeId nodeId, uint64_t hostKey, muiMeasureAxis width,
                              muiMeasureAxis height)
{
    (void)nodeId;
    const LayoutFixture* fixture = user;
    const LayoutFixtureNode* node = &fixture->nodes[hostKey];
    if (node->image)
    {
        return MeasureImage(node->content, width, height);
    }
    if (node->widths != NULL)
    {
        return MeasureWords(node, width);
    }
    if (node->words == 0 || node->content.width <= 0.0f)
    {
        return node->content;
    }
    float word = node->content.width;
    float words = (float)node->words;
    float wide = words * word;
    float size = wide;
    if (width.mode == mui_measureExact)
    {
        size = width.size;
    }
    else if (width.mode == mui_measureAtMost)
    {
        size = fminf(wide, fmaxf(word, width.size));
    }
    else if (width.mode == mui_measureMinContent)
    {
        size = word;
    }
    float perLine = fmaxf(floorf((size + TOLERANCE) / word), 1.0f);
    return (muiSize){size, ceilf(words / perLine) * node->content.height};
}

// Its baseline: Chrome renders host content as a box of its size at the
// top of the content box, whose baseline is its bottom; words, as the
// bottom of their first line.
static float BaselineFixture(void* user, muiNodeId nodeId, uint64_t hostKey, float width,
                             float height)
{
    (void)nodeId;
    (void)width;
    (void)height;
    const LayoutFixture* fixture = user;
    return fixture->nodes[hostKey].content.height;
}

static bool Near(float a, float b)
{
    return fabsf(a - b) <= TOLERANCE;
}

static void CheckRect(const LayoutFixture* fixture, int index, muiRect got)
{
    muiRect want = fixture->nodes[index].expected;
    bool same = Near(got.x, want.x) && Near(got.y, want.y) && Near(got.width, want.width) &&
                Near(got.height, want.height);
    if (!same)
    {
        fprintf(stderr, "%s node %d: got %g %g %g %g, Chrome %g %g %g %g\n", fixture->name, index,
                (double)got.x, (double)got.y, (double)got.width, (double)got.height, (double)want.x,
                (double)want.y, (double)want.width, (double)want.height);
    }
    CHECK(same, "rectangle matches Chrome");
}

// Whether a node below the one at index has host content: Chrome draws
// it as a box that may overflow its node, which layout, knowing the node
// alone, does not see.
static bool ContentBelow(const LayoutFixture* fixture, int index)
{
    for (int i = index + 1;
         i < fixture->count && fixture->nodes[i].depth > fixture->nodes[index].depth; i++)
    {
        if (fixture->nodes[i].style.content == mui_contentHost)
        {
            return true;
        }
    }
    return false;
}

// Along the axes the node scrolls: across one it does not, Chrome's
// scroll size is its client size, as clip leaves nothing to scroll to.
static void CheckExtent(const LayoutFixture* fixture, int index, muiSize got)
{
    muiSize want = fixture->nodes[index].extent;
    muiScrollAxes axes = fixture->nodes[index].style.scrollAxes;
    bool same = ((axes & mui_scrollHorizontal) == 0 || fabsf(got.width - want.width) < 1.0f) &&
                ((axes & mui_scrollVertical) == 0 || fabsf(got.height - want.height) < 1.0f);
    if (!same)
    {
        fprintf(stderr, "%s node %d: extent %g %g, Chrome %g %g\n", fixture->name, index,
                (double)got.width, (double)got.height, (double)want.width, (double)want.height);
    }
    CHECK(same, "extent matches Chrome");
}

// Builds the fixture's tree, the root first; parents come before their
// children in preorder, so each node's parent is the last one a level up.
static bool Build(muiContext* context, const LayoutFixture* fixture, muiNodeId* ids)
{
    muiNodeId parents[MAX_NODES] = {0};
    for (int i = 0; i < fixture->count; i++)
    {
        const LayoutFixtureNode* node = &fixture->nodes[i];
        muiNodeDef def = muiDefaultNodeDef();
        def.hostKey = (uint64_t)i;
        if (muiCreateNode(context, &def, &ids[i]) != mui_success ||
            muiNode_SetLayoutValues(context, ids[i], &node->style, MUI_LAYOUT_PROPERTIES) !=
                mui_success)
        {
            return false;
        }
        if (node->depth > 0 && muiNode_InsertChild(context, parents[node->depth - 1], ids[i],
                                                   (muiNodeId){0, 0}) != mui_success)
        {
            return false;
        }
        parents[node->depth] = ids[i];
    }
    return true;
}

static void RunFixture(const LayoutFixture* fixture)
{
    muiContextDef def = muiDefaultContextDef();
    def.limits.nodes = MAX_NODES;
    muiContext* context = NULL;
    CHECK(muiCreateContext(&def, &context) == mui_success, "create context");
    muiNodeId ids[MAX_NODES];
    CHECK(fixture->count <= MAX_NODES && Build(context, fixture, ids), fixture->name);
    muiLayoutInput input = {
        .availableWidth = fixture->availableWidth,
        .availableHeight = fixture->availableHeight,
        .measure = MeasureFixture,
        .user = (void*)fixture,
        .baseline = BaselineFixture,
    };
    // In a space of its own, first in a larger one and in a smaller one,
    // which leave nothing behind: what the root had before is not to be
    // seen in its layout. The many in the usual space skip that, which would
    // double the suite's time.
    bool usual = input.availableWidth == 500.0f && input.availableHeight == 400.0f;
    const float others[] = {input.availableWidth * 3.0f + 7.0f, input.availableWidth / 3.0f};
    for (size_t i = 0; i < sizeof others / sizeof others[0] && !usual; i++)
    {
        muiLayoutInput before = input;
        before.availableWidth = others[i];
        before.availableHeight = input.availableHeight * (i == 0 ? 2.0f : 0.25f);
        CHECK(muiNode_ComputeLayout(context, ids[0], &before) == mui_success, "another space");
    }
    CHECK(muiNode_ComputeLayout(context, ids[0], &input) == mui_success, "layout");
    for (int i = 0; i < fixture->count; i++)
    {
        CheckRect(fixture, i, muiNode_GetRect(context, ids[i]));
        // A scroll container's own content is not scrolled, and content
        // below it overflows its node only in Chrome's rendering: such an
        // extent is not compared.
        if (fixture->nodes[i].style.scrollAxes != mui_scrollNone &&
            fixture->nodes[i].style.content != mui_contentHost && !ContentBelow(fixture, i))
        {
            muiSize extent = {0};
            CHECK(muiNode_GetScrollExtent(context, ids[i], &extent) == mui_success, "extent");
            CheckExtent(fixture, i, extent);
        }
    }
    muiDestroyContext(context);
}

int main(void)
{
    for (size_t i = 0; i < sizeof(s_layoutFixtures) / sizeof(s_layoutFixtures[0]); i++)
    {
        RunFixture(&s_layoutFixtures[i]);
    }
    return s_failures == 0 ? 0 : 1;
}
