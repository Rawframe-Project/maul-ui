// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// Layout bounded by the change: a tree edited at random and laid out after
// each step, which bounds what it solves, holds every node's rectangle,
// content box and scroll extent to a tree built by replaying every edit
// from nothing and laid out once.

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
#include <stdlib.h>
#include <string.h>

enum
{
    MAX_NODES = 96,
    MAX_EDITS = 1200,
    STEPS = 400,
    // Of host content, a word is three characters of 7 units, a line 16.
    WORD = 21,
    LINE = 16
};

typedef enum Kind
{
    kindCreate,
    kindStyle,
    kindContent,
    kindRemove,
    kindSpace,
    kindList,
    kindBind,
    kindExit,
    kindSafe,
    kindScroll
} Kind;

// One edit: a node made under parent (host content when value is not 0),
// a property of a node set to what value picks, a host node's text made
// value characters long, a node removed, the space laid out in, a node
// made a virtual list of what value picks (estimated when property is
// not 0), a list's child bound to item value, which takes it out of the
// flow, a node's exit begun popped (value odd) or cancelled, the
// surface's safe-area insets, or a node scrolled to what value picks.
typedef struct Edit
{
    Kind kind;
    uint32_t node;
    uint32_t parent;
    uint32_t property;
    uint32_t value;
} Edit;

typedef struct Tree
{
    muiContext* context;
    muiNodeId nodes[MAX_NODES];
    bool live[MAX_NODES];
    bool host[MAX_NODES];
    uint32_t parent[MAX_NODES];
    // A virtual list's item count; 0 for a node that is none.
    uint32_t items[MAX_NODES];
    uint32_t count;
    float space;
    muiSides safe;
} Tree;

// Characters of each host node's text, by its key, as both trees read.
static uint32_t s_characters[MAX_NODES + 1];

// Whether text that wraps takes the space it may have, as the library's
// own does, or its widest line, as a host's may; its first word is then
// five long, wider than many a maximum and space.
static bool s_fills;

// Breaks words of WORD units, the first of first units and the last of
// what is left, greedily: a line takes words while they fit, at least one.
// The widest line; how many there are.
static float BreakWords(float wide, float first, float space, float* linesOut)
{
    float across = 0.0f;
    float line = 0.0f;
    float lines = 1.0f;
    float next = first;
    for (float left = wide; left > 0.0f; left -= next, next = (float)WORD)
    {
        float word = fminf(left, next);
        if (line > 0.0f && line + word > space)
        {
            across = fmaxf(across, line);
            lines += 1.0f;
            line = 0.0f;
        }
        line += word;
    }
    *linesOut = lines;
    return fmaxf(across, line);
}

static muiSize Measure(void* user, muiNodeId nodeId, uint64_t hostKey, muiMeasureAxis width,
                       muiMeasureAxis height)
{
    (void)user;
    (void)nodeId;
    CHECK(width.mode != mui_measureExact || height.mode != mui_measureExact,
          "a size that is decided is not asked");
    float wide = (float)s_characters[hostKey] * 7.0f;
    float first = (float)(s_fills ? 5 * WORD : WORD);
    float space = width.mode == mui_measureMinContent   ? 0.0f
                  : width.mode == mui_measureMaxContent ? INFINITY
                                                        : width.size;
    float lines = 1.0f;
    float across = BreakWords(wide, first, space, &lines);
    if (s_fills && lines > 1.0f && width.mode == mui_measureAtMost)
    {
        // At the width of a word longer than the space, more may fit.
        across = across > space ? fmaxf(BreakWords(wide, first, across, &lines), across) : space;
    }
    return (muiSize){across, lines * (float)LINE};
}

// A baseline that moves with the text though its size may not.
static float Baseline(void* user, muiNodeId nodeId, uint64_t hostKey, float width, float height)
{
    (void)user;
    (void)nodeId;
    (void)width;
    (void)height;
    return 8.0f + (float)(s_characters[hostKey] % 7);
}

static uint32_t Next(uint32_t* state)
{
    *state ^= *state << 13;
    *state ^= *state >> 17;
    *state ^= *state << 5;
    return *state;
}

static muiDimension Dimension(uint32_t value)
{
    switch (value % 4)
    {
    case 0:
        return (muiDimension){0.0f, 0.0f, mui_dimensionAuto};
    case 1:
        return (muiDimension){0.0f, (float)(value % 160 + 8), mui_dimensionValue};
    case 2:
        return (muiDimension){(float)(value % 9 + 1) * 0.1f, 0.0f, mui_dimensionValue};
    default:
        return (muiDimension){0.5f, (float)(value % 40), mui_dimensionValue};
    }
}

// The layout properties an edit sets, all but content, which makes a
// node host content or not.
static const muiProperty s_properties[] = {
    mui_propertyWidth,         mui_propertyHeight,        mui_propertyMinWidth,
    mui_propertyMinHeight,     mui_propertyMaxWidth,      mui_propertyMaxHeight,
    mui_propertyAspectRatio,   mui_propertyFlexDirection, mui_propertyFlexWrap,
    mui_propertyJustify,       mui_propertyAlignItems,    mui_propertyAlignContent,
    mui_propertyRowGap,        mui_propertyColumnGap,     mui_propertyGrow,
    mui_propertyShrink,        mui_propertyBasis,         mui_propertyAlignSelf,
    mui_propertyMarginStart,   mui_propertyMarginEnd,     mui_propertyMarginTop,
    mui_propertyMarginBottom,  mui_propertyMarginAuto,    mui_propertyBorderStart,
    mui_propertyBorderEnd,     mui_propertyBorderTop,     mui_propertyBorderBottom,
    mui_propertyPaddingStart,  mui_propertyPaddingEnd,    mui_propertyPaddingTop,
    mui_propertyPaddingBottom, mui_propertyPosition,      mui_propertyInsetStart,
    mui_propertyInsetEnd,      mui_propertyInsetTop,      mui_propertyInsetBottom,
    mui_propertyAnchorX,       mui_propertyAnchorY,       mui_propertyTextDirection,
    mui_propertyScrollAxes,    mui_propertySafeArea,
};

// Sets a property (property picks one of s_properties) to what value
// picks: a dimension, a length, a small count or an enumeration.
static void SetStyle(Tree* tree, uint32_t node, uint32_t property, uint32_t value)
{
    muiLayoutStyle style = muiDefaultLayoutStyle();
    float length = (float)(value % 24);
    float edge = (float)(value % 6);
    muiProperty id = s_properties[property % (sizeof s_properties / sizeof s_properties[0])];
    switch (id)
    {
    case mui_propertyWidth:
        style.sizing.width = Dimension(value);
        break;
    case mui_propertyHeight:
        style.sizing.height = Dimension(value);
        break;
    case mui_propertyMinWidth:
        style.sizing.minWidth = Dimension(value);
        break;
    case mui_propertyMinHeight:
        style.sizing.minHeight = Dimension(value);
        break;
    case mui_propertyMaxWidth:
        style.sizing.maxWidth = value % 2 == 0 ? style.sizing.maxWidth : Dimension(value | 1u);
        break;
    case mui_propertyMaxHeight:
        style.sizing.maxHeight = value % 2 == 0 ? style.sizing.maxHeight : Dimension(value | 1u);
        break;
    case mui_propertyAspectRatio:
        style.sizing.aspectRatio = value % 3 == 0 ? 0.0f : 0.5f + (float)(value % 6) * 0.25f;
        break;
    case mui_propertyFlexDirection:
        style.container.direction = (muiFlexDirection)(value % 4);
        break;
    case mui_propertyFlexWrap:
        style.container.wrap = (muiFlexWrap)(value % 3);
        break;
    case mui_propertyJustify:
        style.container.justify = (muiJustify)(value % 6);
        break;
    case mui_propertyAlignItems:
        style.container.alignItems = (muiAlign)(1 + value % 5);
        break;
    case mui_propertyAlignContent:
        style.container.alignContent = (muiAlignContent)(value % 7);
        break;
    case mui_propertyRowGap:
        style.container.rowGap = (float)(value % 12);
        break;
    case mui_propertyColumnGap:
        style.container.columnGap = (float)(value % 12);
        break;
    case mui_propertyGrow:
        style.item.grow = (float)(value % 3);
        break;
    case mui_propertyShrink:
        style.item.shrink = (float)(value % 3);
        break;
    case mui_propertyBasis:
        style.item.basis = Dimension(value);
        break;
    case mui_propertyAlignSelf:
        style.item.alignSelf = (muiAlign)(value % 6);
        break;
    case mui_propertyMarginStart:
        style.margin.start = length;
        break;
    case mui_propertyMarginEnd:
        style.margin.end = length;
        break;
    case mui_propertyMarginTop:
        style.margin.top = length;
        break;
    case mui_propertyMarginBottom:
        style.margin.bottom = length;
        break;
    case mui_propertyMarginAuto:
        style.marginAuto = (muiEdgeMask)(value % 3 == 0 ? value % 16 : 0);
        break;
    case mui_propertyBorderStart:
        style.border.start = edge;
        break;
    case mui_propertyBorderEnd:
        style.border.end = edge;
        break;
    case mui_propertyBorderTop:
        style.border.top = edge;
        break;
    case mui_propertyBorderBottom:
        style.border.bottom = edge;
        break;
    case mui_propertyPaddingStart:
        style.padding.start = length;
        break;
    case mui_propertyPaddingEnd:
        style.padding.end = length;
        break;
    case mui_propertyPaddingTop:
        style.padding.top = length;
        break;
    case mui_propertyPaddingBottom:
        style.padding.bottom = length;
        break;
    case mui_propertyPosition:
        style.placement.position = (muiPositionKind)(value % 5 == 0 ? 1 : 0);
        break;
    case mui_propertyInsetStart:
        style.placement.inset.start = Dimension(value);
        break;
    case mui_propertyInsetEnd:
        style.placement.inset.end = Dimension(value);
        break;
    case mui_propertyInsetTop:
        style.placement.inset.top = Dimension(value);
        break;
    case mui_propertyInsetBottom:
        style.placement.inset.bottom = Dimension(value);
        break;
    case mui_propertyAnchorX:
        style.placement.anchorX = (float)(value % 5) * 0.25f;
        break;
    case mui_propertyAnchorY:
        style.placement.anchorY = (float)(value % 5) * 0.25f;
        break;
    case mui_propertyTextDirection:
        style.textDirection = (muiInlineDirection)(value % 3);
        break;
    case mui_propertyScrollAxes:
        style.scrollAxes = (muiScrollAxes)(value % 4);
        break;
    default:
        style.safeArea = (muiEdgeMask)(value % 16);
        break;
    }
    CHECK(muiNode_SetLayoutValues(tree->context, tree->nodes[node], &style, MUI_PROPERTY_BIT(id)) ==
              mui_success,
          "a style");
}

static void Apply(Tree* tree, const Edit* edit)
{
    switch (edit->kind)
    {
    case kindCreate:
    {
        muiNodeDef def = muiDefaultNodeDef();
        uint32_t index = tree->count++;
        def.hostKey = edit->value != 0 ? index + 1 : 0;
        CHECK(muiCreateNode(tree->context, &def, &tree->nodes[index]) == mui_success, "made");
        tree->live[index] = true;
        tree->host[index] = edit->value != 0;
        tree->parent[index] = edit->parent;
        if (index != 0)
        {
            CHECK(muiNode_InsertChild(tree->context, tree->nodes[edit->parent], tree->nodes[index],
                                      (muiNodeId){0, 0}) == mui_success,
                  "inserted");
        }
        if (tree->host[index])
        {
            muiLayoutStyle style = muiDefaultLayoutStyle();
            style.content = mui_contentHost;
            CHECK(muiNode_SetLayoutValues(tree->context, tree->nodes[index], &style,
                                          MUI_PROPERTY_BIT(mui_propertyContent)) == mui_success,
                  "host content");
        }
        break;
    }
    case kindStyle:
        SetStyle(tree, edit->node, edit->property, edit->value);
        break;
    case kindContent:
        CHECK(muiNode_MarkContentChanged(tree->context, tree->nodes[edit->node]) == mui_success,
              "content");
        break;
    case kindRemove:
        CHECK(muiDestroyNode(tree->context, tree->nodes[edit->node]) == mui_success, "removed");
        tree->live[edit->node] = false;
        break;
    case kindSpace:
        tree->space = (float)edit->value;
        break;
    case kindList:
    {
        muiVirtualList list = muiDefaultVirtualList();
        list.itemCount = 1 + edit->value % 12;
        list.extent = (float)(16 + edit->value % 24);
        list.fixed = edit->property == 0;
        list.overscan = 0.0f;
        CHECK(muiNode_SetVirtualList(tree->context, tree->nodes[edit->node], &list) == mui_success,
              "a list");
        tree->items[edit->node] = list.itemCount;
        break;
    }
    case kindBind:
        CHECK(muiNode_BindVirtualItem(tree->context, tree->nodes[edit->node], edit->value) ==
                  mui_success,
              "bound");
        break;
    case kindSafe:
        tree->safe = (muiSides){(float)(edit->value % 9), (float)(edit->value / 9 % 9),
                                (float)(edit->value / 81 % 9), (float)(edit->value / 729 % 9)};
        break;
    case kindScroll:
        CHECK(muiNode_SetScroll(tree->context, tree->nodes[edit->node], (float)(edit->value % 200),
                                (float)(edit->value / 200 % 200)) == mui_success,
              "scrolled");
        break;
    case kindExit:
        if (edit->value % 2 != 0)
        {
            muiInteractionStyle values = muiDefaultInteractionStyle();
            values.exitLayout = mui_exitPop;
            CHECK(muiNode_SetInteractionValues(tree->context, tree->nodes[edit->node], &values,
                                               MUI_PROPERTY_BIT(mui_propertyExitLayout)) ==
                          mui_success &&
                      muiNode_BeginExit(tree->context, tree->nodes[edit->node]) == mui_success,
                  "popped");
        }
        else
        {
            CHECK(muiNode_CancelExit(tree->context, tree->nodes[edit->node]) == mui_success,
                  "back");
        }
        break;
    }
}

static void LayOut(Tree* tree)
{
    const muiLayoutInput input = {tree->space, 600.0f, Measure, NULL, 0, Baseline, tree->safe};
    CHECK(muiNode_ComputeLayout(tree->context, tree->nodes[0], &input) == mui_success, "laid out");
}

static bool SameRect(muiRect a, muiRect b)
{
    return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
}

// Whether two trees lay every live node out alike.
static bool Same(const Tree* a, const Tree* b)
{
    for (uint32_t i = 0; i < a->count; i++)
    {
        if (!a->live[i])
        {
            continue;
        }
        muiSize x = {0.0f, 0.0f};
        muiSize y = {0.0f, 0.0f};
        (void)muiNode_GetScrollExtent(a->context, a->nodes[i], &x);
        (void)muiNode_GetScrollExtent(b->context, b->nodes[i], &y);
        if (!SameRect(muiNode_GetRect(a->context, a->nodes[i]),
                      muiNode_GetRect(b->context, b->nodes[i])) ||
            !SameRect(muiNode_GetContentRect(a->context, a->nodes[i]),
                      muiNode_GetContentRect(b->context, b->nodes[i])) ||
            x.width != y.width || x.height != y.height)
        {
            printf("node %u differs\n", i);
            return false;
        }
    }
    return true;
}

static Tree MakeTree(void)
{
    Tree tree;
    memset(&tree, 0, sizeof tree);
    muiContextDef def = muiDefaultContextDef();
    // Any node may become a list, or exit.
    def.limits.virtualLists = MAX_NODES;
    def.limits.exits = MAX_NODES;
    // The rest as small as the trees are: thousands are made.
    def.limits.nodes = MAX_NODES;
    def.limits.propertySets = 1;
    def.limits.notifications = 16;
    def.limits.tokenNames = 1;
    def.limits.themeOverrides = 1;
    def.limits.drawCommands = 16;
    def.limits.drawClips = 16;
    def.limits.drawGradients = 1;
    def.limits.drawGlyphs = 1;
    CHECK(muiCreateContext(&def, &tree.context) == mui_success, "a context");
    tree.space = 400.0f;
    return tree;
}

static bool IsLeaf(const Tree* tree, uint32_t node)
{
    for (uint32_t i = node + 1; i < tree->count; i++)
    {
        if (tree->live[i] && tree->parent[i] == node)
        {
            return false;
        }
    }
    return true;
}

// A random edit the tree can take; with history, estimated lists, exits
// and scrolling too, which a replay laid out once cannot match.
static Edit RandomEdit(const Tree* tree, uint32_t* state, bool history)
{
    uint32_t pick = Next(state) % 16;
    uint32_t node = Next(state) % tree->count;
    while (!tree->live[node])
    {
        node = (node + 1) % tree->count;
    }
    if (pick < 2 && tree->count < MAX_NODES)
    {
        // Under a live node that is not host content.
        uint32_t parent = node;
        while (!tree->live[parent] || tree->host[parent])
        {
            parent = (parent + 1) % tree->count;
        }
        return (Edit){kindCreate, 0, parent, 0, Next(state) % 3 == 0 ? 0u : 1u};
    }
    if (pick < 6 && tree->host[node])
    {
        return (Edit){kindContent, node, 0, 0, 1 + Next(state) % 40};
    }
    if (pick == 6 && node != 0 && IsLeaf(tree, node))
    {
        return (Edit){kindRemove, node, 0, 0, 0};
    }
    if (pick == 7)
    {
        return (Edit){kindSpace, 0, 0, 0, 120 + Next(state) % 400};
    }
    if (pick == 8 && !tree->host[node] && tree->items[node] == 0)
    {
        return (Edit){kindList, node, 0, history ? Next(state) % 2 : 0u, Next(state)};
    }
    uint32_t parent = tree->parent[node];
    if (pick == 9 && node != 0 && tree->live[parent] && tree->items[parent] != 0)
    {
        return (Edit){kindBind, node, 0, 0, Next(state) % tree->items[parent]};
    }
    if (pick == 10 && history && node != 0)
    {
        return (Edit){kindExit, node, 0, 0, Next(state)};
    }
    if (pick == 11)
    {
        return (Edit){kindSafe, 0, 0, 0, Next(state)};
    }
    if (pick == 12 && history)
    {
        return (Edit){kindScroll, node, 0, 0, Next(state)};
    }
    return (Edit){kindStyle, node, 0, Next(state), Next(state)};
}

static void Record(Edit* edits, uint32_t* count, Tree* tree, Edit edit)
{
    if (edit.kind == kindContent)
    {
        s_characters[edit.node + 1] = edit.value;
    }
    edits[(*count)++] = edit;
    Apply(tree, &edit);
}

static void TestBoundedMatchesWhole(void)
{
    static Edit edits[MAX_EDITS];
    uint32_t count = 0;
    uint32_t state = 0x9E3779B9u;
    Tree edited = MakeTree();
    Record(edits, &count, &edited, (Edit){kindCreate, 0, 0, 0, 0});
    for (uint32_t i = 1; i < 24; i++)
    {
        Record(edits, &count, &edited, (Edit){kindCreate, 0, Next(&state) % i, 0, 0});
    }
    // Host content at the leaves of the first ones, of some length.
    for (uint32_t i = 0; i < 24; i++)
    {
        Record(edits, &count, &edited, (Edit){kindCreate, 0, i, 0, 1});
        s_characters[edited.count] = 1 + Next(&state) % 30;
    }
    LayOut(&edited);
    bool same = true;
    for (uint32_t step = 0; step < STEPS && same && count + 3 < MAX_EDITS; step++)
    {
        uint32_t many = 1 + Next(&state) % 3;
        for (uint32_t k = 0; k < many; k++)
        {
            Record(edits, &count, &edited, RandomEdit(&edited, &state, false));
        }
        LayOut(&edited);
        Tree whole = MakeTree();
        for (uint32_t k = 0; k < count; k++)
        {
            Apply(&whole, &edits[k]);
        }
        LayOut(&whole);
        same = Same(&edited, &whole);
        if (!same)
        {
            printf("step %u\n", step);
        }
        muiDestroyContext(whole.context);
    }
    CHECK(same, "a bounded layout is the whole one");
    muiDestroyContext(edited.context);
}

// Gives an edit to a tree and its twin.
static void Both(Tree* tree, Tree* twin, Edit edit)
{
    if (edit.kind == kindContent)
    {
        s_characters[edit.node + 1] = edit.value;
    }
    Apply(tree, &edit);
    Apply(twin, &edit);
}

// Lays both out, the twin from nothing, every node of it marked first, and
// compares them.
static bool SameAsFresh(Tree* edited, Tree* twin)
{
    LayOut(edited);
    for (uint32_t i = 0; i < twin->count; i++)
    {
        CHECK(!twin->live[i] ||
                  muiNode_MarkContentChanged(twin->context, twin->nodes[i]) == mui_success,
              "marked");
    }
    LayOut(twin);
    return Same(edited, twin);
}

// An edit around what a maximum width cuts: a text of 3, 7, 11, 15, 19 or
// 23 characters, or longer than that, a maximum as wide as one of them, a
// space a little wider than one, or wide, a box's height given, a column;
// and one in four any other.
static Edit SnugEdit(const Tree* tree, uint32_t* state)
{
    uint32_t pick = Next(state);
    uint32_t node = Next(state) % tree->count;
    uint32_t length = 3 + Next(state) % 6 * 4;
    if (pick % 4 == 0 || !tree->live[node])
    {
        return RandomEdit(tree, state, true);
    }
    if (pick % 4 == 1)
    {
        uint32_t wide = pick / 4 % 3 == 0 ? 390u : length * 7 + 1 + pick / 16 % 13;
        return (Edit){kindSpace, 0, 0, 0, wide};
    }
    if (tree->host[node])
    {
        return (Edit){kindContent, node, 0, 0, length + (pick / 4 % 2 == 0 ? 0u : pick / 8 % 18)};
    }
    // s_properties' height, direction and maximum width, as SetStyle reads
    // their values: only a column is cut, its texts asked its whole space.
    const Edit styles[] = {
        {kindStyle, node, 0, 1, 41},
        {kindStyle, node, 0, 7, 2},
        {kindStyle, node, 0, 4, length * 7 - 8},
    };
    return styles[pick / 4 % 3];
}

// A tree edited at random beside a twin given the same edits at the same
// steps, every node of it marked before each layout so that it is solved
// from nothing: estimated lists, which keep what they measured, and
// popped exits, which keep their last rectangle, have one history in
// both. It starts from some boxes, each holding host content if filled;
// snug, its edits are SnugEdit's.
static void CheckBoundedMatchesFresh(uint32_t seed, uint32_t steps, uint32_t boxes, bool filled,
                                     bool snug)
{
    uint32_t state = seed;
    Tree edited = MakeTree();
    Tree twin = MakeTree();
    Both(&edited, &twin, (Edit){kindCreate, 0, 0, 0, 0});
    for (uint32_t i = 1; i < boxes; i++)
    {
        Both(&edited, &twin, (Edit){kindCreate, 0, Next(&state) % i, 0, 0});
    }
    for (uint32_t i = 0; filled && i < boxes; i++)
    {
        Both(&edited, &twin, (Edit){kindCreate, 0, i, 0, 1});
        s_characters[edited.count] = 1 + Next(&state) % 30;
    }
    bool same = true;
    for (uint32_t step = 0; step < steps && same; step++)
    {
        uint32_t many = 1 + Next(&state) % 3;
        for (uint32_t k = 0; k < many; k++)
        {
            Both(&edited, &twin,
                 snug ? SnugEdit(&edited, &state) : RandomEdit(&edited, &state, true));
        }
        same = SameAsFresh(&edited, &twin);
        if (!same)
        {
            printf("step %u\n", step);
        }
    }
    CHECK(same, "a bounded layout is a fresh one, history and all");
    muiDestroyContext(twin.context);
    muiDestroyContext(edited.context);
}

// Six histories; the second and third once took a content size for the own
// one of a node with an aspect ratio below it, or its own, the fourth a
// scaled width's answer for another parent extent; the fifth laid a held
// node out alone in the direction it had before a list above it turned,
// the sixth moved a popped exit by mirroring it to and fro, each run as
// far as it went.
static void TestBoundedMatchesFresh(void)
{
    CheckBoundedMatchesFresh(0x85EBCA6Bu, STEPS, 24, true, false);
    CheckBoundedMatchesFresh(0x9E3779B1u, STEPS, 24, true, false);
    CheckBoundedMatchesFresh(0x33333335u, STEPS, 24, true, false);
    CheckBoundedMatchesFresh(0xF0F0F0F1u, STEPS, 24, true, false);
    // These two from no text, as they were found.
    memset(s_characters, 0, sizeof s_characters);
    CheckBoundedMatchesFresh(0x777777A2u, 580, 24, true, false);
    memset(s_characters, 0, sizeof s_characters);
    CheckBoundedMatchesFresh(0x999999C3u, 1322, 24, true, false);
}

// Many short histories, two for each number: one of a few empty boxes,
// which their first children come into between layouts, and one of a
// few boxes with texts, some exactly as wide as a maximum.
static void TestShortHistories(uint32_t first, uint32_t last)
{
    for (uint32_t run = first; run <= last && s_failures == 0; run++)
    {
        memset(s_characters, 0, sizeof s_characters);
        CheckBoundedMatchesFresh(run * 2654435769u, 40, 3 + run % 6, false, false);
        memset(s_characters, 0, sizeof s_characters);
        s_fills = run % 2 == 0;
        CheckBoundedMatchesFresh(run * 2654435769u, 40, 2 + run % 4, true, true);
        s_fills = false;
        if (s_failures != 0)
        {
            printf("run %u\n", run);
        }
    }
}

// An item of a basis of 50 laid out empty, then given a child of 100: its
// automatic minimum is the child's size, as in a whole layout.
static void TestFilledAfterLayout(void)
{
    for (int column = 0; column < 2; column++)
    {
        Tree tree = MakeTree();
        tree.space = 400.0f;
        Apply(&tree, &(Edit){kindCreate, 0, 0, 0, 0});
        Apply(&tree, &(Edit){kindCreate, 0, 0, 0, 0});
        muiLayoutStyle style = muiDefaultLayoutStyle();
        style.container.direction = column != 0 ? mui_flexColumn : mui_flexRow;
        style.sizing.width = (muiDimension){0.0f, 400.0f, mui_dimensionValue};
        style.sizing.height = style.sizing.width;
        style.item.basis = (muiDimension){0.0f, 50.0f, mui_dimensionValue};
        CHECK(muiNode_SetLayoutValues(tree.context, tree.nodes[0], &style,
                                      MUI_PROPERTY_BIT(mui_propertyFlexDirection) |
                                          MUI_PROPERTY_BIT(mui_propertyWidth) |
                                          MUI_PROPERTY_BIT(mui_propertyHeight)) == mui_success &&
                  muiNode_SetLayoutValues(tree.context, tree.nodes[1], &style,
                                          MUI_PROPERTY_BIT(mui_propertyBasis)) == mui_success,
              "an item of a given basis");
        LayOut(&tree);
        muiRect empty = muiNode_GetRect(tree.context, tree.nodes[1]);
        Apply(&tree, &(Edit){kindCreate, 0, 1, 0, 0});
        style.sizing.width.offset = 100.0f;
        style.sizing.height.offset = 100.0f;
        CHECK(muiNode_SetLayoutValues(tree.context, tree.nodes[2], &style,
                                      MUI_PROPERTY_BIT(mui_propertyWidth) |
                                          MUI_PROPERTY_BIT(mui_propertyHeight)) == mui_success,
              "a child of 100");
        LayOut(&tree);
        muiRect filled = muiNode_GetRect(tree.context, tree.nodes[1]);
        CHECK(column != 0 ? empty.height == 50.0f && filled.height == 100.0f
                          : empty.width == 50.0f && filled.width == 100.0f,
              "as large as what it holds");
        muiDestroyContext(tree.context);
    }
}

// A chain of eight boxes, the last inside a safe area's edge, turns right
// to left from its second box on. The sixth, edited then, is asked what
// its parent had asked before the turn, and asks those below it left to
// right again. They keep their layout, and the last its inset at the
// right, though nothing visits it: once it was left at the left.
static void TestInsetKeptBelow(void)
{
    static const struct
    {
        Edit edit;
        bool layOut;
    } steps[] = {
        {{kindCreate, 0, 0, 0, 0}, false},
        {{kindCreate, 0, 0, 0, 0}, false},
        {{kindCreate, 0, 1, 0, 0}, false},
        {{kindCreate, 0, 2, 0, 0}, false},
        {{kindCreate, 0, 3, 0, 0}, true},
        {{kindCreate, 0, 4, 0, 0}, true},
        {{kindExit, 1, 0, 0, 1}, false},
        // Widths that are asked again at each layout.
        {{kindStyle, 2, 0, 16, 1}, false},
        {{kindCreate, 0, 5, 0, 0}, true},
        {{kindStyle, 2, 0, 2, 1}, true},
        {{kindCreate, 0, 6, 0, 0}, false},
        {{kindStyle, 4, 0, 16, 1}, false},
        // An inset of one unit, the last box's start edge in it, and the turn.
        {{kindSafe, 0, 0, 0, 9}, false},
        {{kindStyle, 7, 0, 40, 1}, true},
        {{kindStyle, 1, 0, 38, 2}, true},
        {{kindList, 5, 0, 1, 0}, true},
    };
    Tree edited = MakeTree();
    Tree twin = MakeTree();
    bool same = true;
    for (size_t i = 0; i < sizeof steps / sizeof steps[0]; i++)
    {
        Both(&edited, &twin, steps[i].edit);
        same = (!steps[i].layOut || SameAsFresh(&edited, &twin)) && same;
    }
    CHECK(same, "an inset stays on the side its box was laid out with");
    muiDestroyContext(twin.context);
    muiDestroyContext(edited.context);
}

// A box of at most 161 in a wider space offers its text no more than
// that, so a larger space changes nothing: the box is as wide as the text
// where that fits, and where it wraps as its widest line there, 147, or as
// its maximum when the text takes the space it may have. Its height is
// given, so that an edit may leave its size as it was; once the box kept
// 161 from a space of 390 in one of 163.
static void TestOffersItsMaximum(void)
{
    static const Edit made[] = {
        {kindCreate, 0, 0, 0, 0}, {kindCreate, 0, 0, 0, 0},   {kindCreate, 0, 1, 0, 1},
        {kindStyle, 0, 0, 7, 2},  {kindStyle, 1, 0, 7, 2},    {kindStyle, 1, 0, 4, 153},
        {kindStyle, 1, 0, 1, 41}, {kindContent, 2, 0, 0, 23}, {kindSpace, 0, 0, 0, 390},
    };
    for (int fills = 0; fills < 2; fills++)
    {
        s_fills = fills != 0;
        float wrapped = s_fills ? 161.0f : 147.0f;
        Tree edited = MakeTree();
        Tree twin = MakeTree();
        for (size_t i = 0; i < sizeof made / sizeof made[0]; i++)
        {
            Both(&edited, &twin, made[i]);
        }
        CHECK(SameAsFresh(&edited, &twin) &&
                  muiNode_GetRect(edited.context, edited.nodes[0]).width == 161.0f,
              "as wide as its text");
        Both(&edited, &twin, (Edit){kindContent, 2, 0, 0, 40});
        CHECK(SameAsFresh(&edited, &twin) &&
                  muiNode_GetRect(edited.context, edited.nodes[0]).width == wrapped,
              "wrapped within its maximum");
        Both(&edited, &twin, (Edit){kindSpace, 0, 0, 0, 163});
        CHECK(SameAsFresh(&edited, &twin) &&
                  muiNode_GetRect(edited.context, edited.nodes[0]).width == wrapped,
              "the same in a smaller space");
        muiDestroyContext(twin.context);
        muiDestroyContext(edited.context);
    }
    s_fills = false;
}

// An image of 100 by 80 that keeps its ratio within the height it is asked.
static muiSize MeasureImage(void* user, muiNodeId nodeId, uint64_t hostKey, muiMeasureAxis width,
                            muiMeasureAxis height)
{
    (void)user;
    (void)nodeId;
    (void)hostKey;
    (void)width;
    bool open = height.mode == mui_measureMaxContent || height.mode == mui_measureMinContent;
    float tall = open ? 80.0f : fminf(80.0f, height.size);
    return (muiSize){tall * 1.25f, tall};
}

// An image in a root row of at most 50 makes it 100 wide whatever height
// is free, as in Chrome and Firefox: the height a root may have limits
// nothing in it. It was once 75 wide where 60 were free.
static void TestFreeHeightLimitsNothing(void)
{
    Tree tree = MakeTree();
    Apply(&tree, &(Edit){kindCreate, 0, 0, 0, 0});
    Apply(&tree, &(Edit){kindCreate, 0, 0, 0, 1});
    muiLayoutStyle style = muiDefaultLayoutStyle();
    style.sizing.maxHeight = (muiDimension){0.0f, 50.0f, mui_dimensionValue};
    CHECK(muiNode_SetLayoutValues(tree.context, tree.nodes[0], &style,
                                  MUI_PROPERTY_BIT(mui_propertyMaxHeight)) == mui_success,
          "a row of at most 50");
    static const float heights[] = {60.0f, 600.0f, 60.0f};
    for (size_t i = 0; i < sizeof heights / sizeof heights[0]; i++)
    {
        const muiLayoutInput input = {600.0f, heights[i], MeasureImage, NULL,
                                      0,      NULL,       {0, 0, 0, 0}};
        CHECK(muiNode_ComputeLayout(tree.context, tree.nodes[0], &input) == mui_success,
              "laid out");
        muiRect row = muiNode_GetRect(tree.context, tree.nodes[0]);
        CHECK(row.width == 100.0f && row.height == 50.0f, "as wide as the image");
    }
    muiDestroyContext(tree.context);
}

// A row 161 wide laid out alone under a right-to-left root keeps the
// direction it inherits: its label at its right.
static void TestRightToLeftAlone(void)
{
    static Edit edits[16];
    uint32_t count = 0;
    Tree tree = MakeTree();
    const Edit made[] = {
        {kindCreate, 0, 0, 0, 0},  {kindCreate, 0, 0, 0, 0},  {kindCreate, 0, 1, 0, 1},
        {kindStyle, 0, 0, 38, 2},  {kindStyle, 0, 0, 7, 2},   {kindStyle, 0, 0, 0, 153},
        {kindStyle, 1, 0, 0, 153}, {kindContent, 2, 0, 0, 3},
    };
    for (size_t i = 0; i < sizeof made / sizeof made[0]; i++)
    {
        Record(edits, &count, &tree, made[i]);
    }
    tree.space = 300.0f;
    LayOut(&tree);
    Record(edits, &count, &tree, (Edit){kindContent, 2, 0, 0, 4});
    LayOut(&tree);
    Tree whole = MakeTree();
    whole.space = 300.0f;
    for (uint32_t k = 0; k < count; k++)
    {
        Apply(&whole, &edits[k]);
    }
    LayOut(&whole);
    muiRect label = muiNode_GetRect(tree.context, tree.nodes[2]);
    bool same = Same(&tree, &whole);
    CHECK(same && label.x > 0.0f, "mirrored as a whole layout mirrors it");
    muiDestroyContext(whole.context);
    muiDestroyContext(tree.context);
}

// Styles a row whose height its ratio gives (node 0), a column with a
// ratio that wraps (node 1), stretched in it to its maximum height, and
// a sibling that grows the row (node 2); the column's items are a host
// leaf 10 wide (node 3), a box of 5 (node 4) and one of 50 (node 5), which
// already makes the column as tall as its stretch. Its lines break at its
// ratio's height, 20, one item each, not at its stretched 40.
static void StyleRatioLines(Tree* tree)
{
    muiLayoutStyle row = muiDefaultLayoutStyle();
    row.sizing.width = (muiDimension){0.0f, 40.0f, mui_dimensionValue};
    row.sizing.aspectRatio = 2.0f;
    muiLayoutStyle column = muiDefaultLayoutStyle();
    column.sizing.width = (muiDimension){0.5f, 0.0f, mui_dimensionValue};
    column.sizing.maxHeight = (muiDimension){0.0f, 40.0f, mui_dimensionValue};
    column.sizing.aspectRatio = 1.0f;
    column.container.direction = mui_flexColumn;
    column.container.wrap = mui_wrapWrap;
    muiLayoutStyle sibling = muiDefaultLayoutStyle();
    sibling.sizing.height = (muiDimension){0.0f, 120.0f, mui_dimensionValue};
    muiLayoutStyle leaf = muiDefaultLayoutStyle();
    leaf.sizing.width = (muiDimension){0.0f, 10.0f, mui_dimensionValue};
    muiLayoutStyle low = muiDefaultLayoutStyle();
    low.sizing.width = (muiDimension){0.0f, 10.0f, mui_dimensionValue};
    low.sizing.height = (muiDimension){0.0f, 5.0f, mui_dimensionValue};
    muiLayoutStyle tall = muiDefaultLayoutStyle();
    tall.sizing.width = (muiDimension){0.0f, 10.0f, mui_dimensionValue};
    tall.sizing.height = (muiDimension){0.0f, 50.0f, mui_dimensionValue};
    const muiPropertyMask sizing =
        MUI_PROPERTY_BIT(mui_propertyWidth) | MUI_PROPERTY_BIT(mui_propertyHeight) |
        MUI_PROPERTY_BIT(mui_propertyMaxHeight) | MUI_PROPERTY_BIT(mui_propertyAspectRatio) |
        MUI_PROPERTY_BIT(mui_propertyFlexDirection) | MUI_PROPERTY_BIT(mui_propertyFlexWrap);
    const muiLayoutStyle* styles[] = {&row, &column, &sibling, &leaf, &low, &tall};
    for (uint32_t i = 0; i < 6; i++)
    {
        CHECK(muiNode_SetLayoutValues(tree->context, tree->nodes[i], styles[i], sizing) ==
                  mui_success,
              "styled");
    }
}

// A wrapping column with a ratio, stretched in a single line of definite
// height and held at its size while a leaf in it grows from one line to
// two, is laid out alone with its lines still broken at its ratio's
// height, as a whole layout breaks them.
static void TestRatioLinesAlone(void)
{
    static Edit edits[16];
    uint32_t count = 0;
    Tree tree = MakeTree();
    const Edit made[] = {
        {kindCreate, 0, 0, 0, 0},  {kindCreate, 0, 0, 0, 0}, {kindCreate, 0, 0, 0, 0},
        {kindCreate, 0, 1, 0, 1},  {kindCreate, 0, 1, 0, 0}, {kindCreate, 0, 1, 0, 0},
        {kindContent, 3, 0, 0, 1},
    };
    for (size_t i = 0; i < sizeof made / sizeof made[0]; i++)
    {
        Record(edits, &count, &tree, made[i]);
    }
    StyleRatioLines(&tree);
    LayOut(&tree);
    Record(edits, &count, &tree, (Edit){kindContent, 3, 0, 0, 4});
    LayOut(&tree);
    Tree whole = MakeTree();
    for (uint32_t k = 0; k < count; k++)
    {
        Apply(&whole, &edits[k]);
        if (k == 5)
        {
            StyleRatioLines(&whole);
        }
    }
    LayOut(&whole);
    CHECK(Same(&tree, &whole), "lines broken as a whole layout breaks them");
    muiDestroyContext(whole.context);
    muiDestroyContext(tree.context);
}

// One label's new text in a list of 40 rows that keep their size
// solves the label and its row, not the list.
static void TestOneChangeIsBounded(void)
{
    Tree tree = MakeTree();
    static Edit edits[1];
    uint32_t count = 0;
    Apply(&tree, &(Edit){kindCreate, 0, 0, 0, 0});
    // A column of rows, each stretched across it, sized as a window is.
    muiLayoutStyle column = muiDefaultLayoutStyle();
    column.container.direction = mui_flexColumn;
    column.sizing.width = (muiDimension){0.0f, 400.0f, mui_dimensionValue};
    column.sizing.height = (muiDimension){0.0f, 600.0f, mui_dimensionValue};
    CHECK(muiNode_SetLayoutValues(tree.context, tree.nodes[0], &column,
                                  MUI_PROPERTY_BIT(mui_propertyFlexDirection) |
                                      MUI_PROPERTY_BIT(mui_propertyWidth) |
                                      MUI_PROPERTY_BIT(mui_propertyHeight)) == mui_success,
          "a column");
    for (uint32_t i = 0; i < 40; i++)
    {
        uint32_t row = tree.count;
        Apply(&tree, &(Edit){kindCreate, 0, 0, 0, 0});
        SetStyle(&tree, row, 3, 0);
        Apply(&tree, &(Edit){kindCreate, 0, row, 0, 1});
        s_characters[tree.count] = 3;
    }
    LayOut(&tree);
    muiWorkCounts before = muiContext_GetWorkCounts(tree.context);
    count = 0;
    Record(edits, &count, &tree, (Edit){kindContent, 2, 0, 0, 4});
    LayOut(&tree);
    muiWorkCounts after = muiContext_GetWorkCounts(tree.context);
    // Its queries asked again and the row laid out: a few sizes, fewer
    // than the rows, where the whole list solves 87.
    CHECK(after.measureCount - before.measureCount <= 4 && after.sizeCount - before.sizeCount <= 16,
          "the label and its row alone");
    muiDestroyContext(tree.context);
}

// A change at the foot of a deep chain, under a box of fixed size, is
// solved there: the box keeps its answers and, with nothing aligned by
// baselines, its moved baseline is read by none, so none of the thirty
// ancestors is solved again.
static void TestDeepChangeIsBounded(void)
{
    static Edit edits[40];
    uint32_t count = 0;
    Tree tree = MakeTree();
    Record(edits, &count, &tree, (Edit){kindCreate, 0, 0, 0, 0});
    for (uint32_t i = 1; i <= 30; i++)
    {
        Record(edits, &count, &tree, (Edit){kindCreate, 0, i - 1, 0, 0});
    }
    // The deepest a box of 109 by 69, its text three characters.
    Record(edits, &count, &tree, (Edit){kindStyle, 30, 0, 0, 101});
    Record(edits, &count, &tree, (Edit){kindStyle, 30, 0, 1, 61});
    Record(edits, &count, &tree, (Edit){kindCreate, 0, 30, 0, 1});
    Record(edits, &count, &tree, (Edit){kindContent, 31, 0, 0, 3});
    LayOut(&tree);
    muiWorkCounts before = muiContext_GetWorkCounts(tree.context);
    Record(edits, &count, &tree, (Edit){kindContent, 31, 0, 0, 4});
    LayOut(&tree);
    muiWorkCounts after = muiContext_GetWorkCounts(tree.context);
    CHECK(after.sizeCount - before.sizeCount <= 8, "the text and its box alone");
    Tree whole = MakeTree();
    for (uint32_t k = 0; k < count; k++)
    {
        Apply(&whole, &edits[k]);
    }
    LayOut(&whole);
    CHECK(Same(&tree, &whole), "as the whole tree laid out");
    muiDestroyContext(whole.context);
    muiDestroyContext(tree.context);
}

// A change wider than the bound checks at once, forty texts each in its
// own box changed in one layout, solves the whole tree, as a tree built
// from nothing does.
static void TestWideChangeSolvesTheWhole(void)
{
    enum
    {
        TEXTS = 40
    };
    static Edit edits[1 + 3 * TEXTS];
    uint32_t count = 0;
    Tree tree = MakeTree();
    Record(edits, &count, &tree, (Edit){kindCreate, 0, 0, 0, 0});
    for (uint32_t i = 0; i < TEXTS; i++)
    {
        uint32_t box = tree.count;
        Record(edits, &count, &tree, (Edit){kindCreate, 0, 0, 0, 0});
        Record(edits, &count, &tree, (Edit){kindCreate, 0, box, 0, 1});
        s_characters[box + 2] = 3;
    }
    LayOut(&tree);
    for (uint32_t i = 0; i < TEXTS; i++)
    {
        Record(edits, &count, &tree, (Edit){kindContent, 2 + 2 * i, 0, 0, 30 + i});
    }
    LayOut(&tree);
    Tree whole = MakeTree();
    for (uint32_t k = 0; k < count; k++)
    {
        Apply(&whole, &edits[k]);
    }
    LayOut(&whole);
    CHECK(Same(&tree, &whole), "as the whole tree laid out");
    muiDestroyContext(whole.context);
    muiDestroyContext(tree.context);
}

// A node of fixed size keeps its answers when its first child's text
// moves its baseline; a container aligning by baselines still places it
// anew. By its items' alignment, then by its own.
static void TestBaselinesAreRead(void)
{
    for (uint32_t own = 0; own < 2; own++)
    {
        static Edit edits[16];
        uint32_t count = 0;
        Tree tree = MakeTree();
        // A root, a row aligning by baselines, a box of 109 by 69 with text
        // first in it, and text beside the box.
        const Edit made[] = {
            {kindCreate, 0, 0, 0, 0},
            {kindCreate, 0, 0, 0, 0},
            {kindCreate, 0, 1, 0, 0},
            {kindCreate, 0, 2, 0, 1},
            {kindCreate, 0, 1, 0, 1},
            {kindStyle, own == 0 ? 1u : 2u, 0, own == 0 ? 10u : 17u, own == 0 ? 4u : 5u},
            {kindStyle, 2, 0, 0, 101},
            {kindStyle, 2, 0, 1, 61},
            {kindContent, 3, 0, 0, 3},
            {kindContent, 4, 0, 0, 2},
        };
        for (size_t i = 0; i < sizeof made / sizeof made[0]; i++)
        {
            Record(edits, &count, &tree, made[i]);
        }
        // By their own alignment, the text beside aligns by its baseline
        // too, so the box's moves it.
        if (own == 1)
        {
            Record(edits, &count, &tree, (Edit){kindStyle, 4, 0, 17, 5});
        }
        LayOut(&tree);
        // One character more: the same size, a baseline one lower.
        Record(edits, &count, &tree, (Edit){kindContent, 3, 0, 0, 4});
        LayOut(&tree);
        Tree whole = MakeTree();
        for (uint32_t k = 0; k < count; k++)
        {
            Apply(&whole, &edits[k]);
        }
        LayOut(&whole);
        CHECK(Same(&tree, &whole),
              own == 0 ? "aligned by its items' baselines" : "aligned by its own baseline");
        muiDestroyContext(whole.context);
        muiDestroyContext(tree.context);
    }
}

// With a number, the history a failure printed alone; with two, those
// from the first to the last, as the nightly runs 50,000.
int main(int argc, char** argv)
{
    if (argc > 1)
    {
        uint32_t first = (uint32_t)strtoul(argv[1], nullptr, 10);
        uint32_t last = argc > 2 ? (uint32_t)strtoul(argv[2], nullptr, 10) : first;
        CHECK(first != 0 && first <= last, "usage: test_layout_bound [first [last]]");
        TestShortHistories(first, last);
        return s_failures == 0 ? 0 : 1;
    }
    TestBaselinesAreRead();
    TestRightToLeftAlone();
    TestInsetKeptBelow();
    TestOffersItsMaximum();
    TestFreeHeightLimitsNothing();
    TestRatioLinesAlone();
    TestBoundedMatchesWhole();
    TestBoundedMatchesFresh();
    TestShortHistories(1, 1500);
    // Found by more of them: a popped scroll container measured at the
    // rectangle it left with, not at the size it was laid out at, and a
    // safe-area inset left on the other side by a question asked in the
    // other direction, and the height an aspect ratio gives, held within
    // limits of the parent's height, which a box laid out alone lacked.
    TestShortHistories(6105, 6105);
    TestShortHistories(121599, 121599);
    TestShortHistories(42411, 42411);
    // A width cut to a maximum in a larger space, once given again to a
    // smaller one: in a first answer, after an edit that left the box its
    // size, and through the maximum height of a box with an aspect ratio.
    TestShortHistories(492018, 492018);
    TestShortHistories(13533, 13533);
    TestShortHistories(33125, 33125);
    TestFilledAfterLayout();
    TestOneChangeIsBounded();
    TestDeepChangeIsBounded();
    TestWideChangeSolvesTheWhole();
    return s_failures == 0 ? 0 : 1;
}
