// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// The same bits everywhere: random trees, each laid out, drawn and told to
// assistive technology over seven frames with edits between them, and a
// fingerprint of every rectangle, every draw list and every accessibility
// update. The three recorded values are the same on every platform,
// compiler and architecture, so a build that differs from the others, if
// only in the sign of a zero, fails here. The edits make a frame keep what
// it can of the last. One tree in twelve holds lengths of up to 2^127, but
// in none of these trees does a rectangle end infinite or a NaN. A NaN
// would count as one whatever its bits, which are the processor's.
//
// The text is shaped by the pinned FreeType and HarfBuzz: a build with the
// system's own may fail here with nothing wrong, and a new pin may need new
// values.
//
// A change that means to change a result records new values, which a
// failure prints, and its pull request says who sees the change. With
// MAUL_UI_PRINT_TREES=1 each tree's own fingerprints are printed: comparing
// two builds' output finds the first tree they differ in.
//
// Every random number is drawn in a statement of its own: the order of a
// call's arguments is the compiler's choice.

// The variable is read with the C library's portable call, which
// Microsoft's marks deprecated.
#define _CRT_SECURE_NO_WARNINGS

#include "test_harness.h"

#include "maul-ui/access.h"
#include "maul-ui/context.h"
#include "maul-ui/draw.h"
#include "maul-ui/font.h"
#include "maul-ui/layout.h"
#include "maul-ui/node.h"
#include "maul-ui/scroll.h"
#include "maul-ui/style.h"
#include "maul-ui/text.h"
#include "maul-ui/text_block.h"
#include "maul-ui/text_edit.h"
#include "maul-ui/text_editor.h"
#include "maul-ui/text_style.h"
#include "maul-ui/visual.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "liberation_sans.inc"

// What every build gives, of the layouts, the draw lists and the
// accessibility updates.
#define LAYOUTS 0x739222653B7AF7E0u
#define DRAWN   0x46B9E37E274E00C6u
#define TOLD    0xBB74AB0FD8950701u

enum
{
    TREES = 300,
    MAX_NODES = 160,
    FRAMES = 7,
    MAX_TEXT = 24000
};

typedef struct Node
{
    muiNodeId id;
    muiTextBlockId block;
    bool text;
    bool live;
} Node;

typedef struct World
{
    uint64_t random;
    muiContext* context;
    muiTextService* service;
    muiTextHost host;
    Node nodes[MAX_NODES];
    uint32_t count;
    bool wild;
    float width;
    float height;
    uint64_t layout;
    uint64_t draw;
    uint64_t access;
    uint32_t commands;
    uint32_t told;
} World;

static char s_text[MAX_TEXT + 64];

static void Need(muiResult status, const char* what)
{
    CHECK(status == mui_success, what);
}

static uint32_t Next(World* world)
{
    uint64_t z = world->random += 0x9E3779B97F4A7C15u;
    z = (z ^ z >> 30) * 0xBF58476D1CE4E5B9u;
    z = (z ^ z >> 27) * 0x94D049BB133111EBu;
    return (uint32_t)((z ^ z >> 31) >> 32);
}

static uint32_t Below(World* world, uint32_t bound)
{
    return Next(world) % bound;
}

static bool OneIn(World* world, uint32_t n)
{
    return Below(world, n) == 0;
}

static void Mix(uint64_t* hash, const void* bytes, size_t count)
{
    const unsigned char* at = bytes;
    uint64_t value = *hash;
    for (size_t i = 0; i < count; i++)
    {
        value = (value ^ at[i]) * 1099511628211u;
    }
    *hash = value;
}

#define MIX(hash, value) Mix(hash, &(value), sizeof(value))

// Structs of floats, with integers among them, by their 4-byte words, every
// NaN taken as one: a sum that overflowed gives a NaN whose sign and payload
// are the processor's. An integer here is far below a NaN's pattern.
static void MixFloats(uint64_t* hash, const void* bytes, size_t count)
{
    const unsigned char* at = bytes;
    for (size_t i = 0; i + 4 <= count; i += 4)
    {
        uint32_t word;
        memcpy(&word, at + i, 4);
        word = (word & 0x7FFFFFFFu) > 0x7F800000u ? 0x7FC00000u : word;
        MIX(hash, word);
    }
}

#define MIX_FLOATS(hash, value) MixFloats(hash, &(value), sizeof(value))

// Offsets and lengths, whose type is 4 bytes wide on some platforms.
static void MixSize(uint64_t* hash, size_t value)
{
    uint64_t wide = value;
    MIX(hash, wide);
}

// A length of 0 or more: often 0 or whole, sometimes a fraction, and in a
// wild tree now and then so large that sums overflow.
static float Length(World* world, uint32_t most)
{
    if (world->wild && OneIn(world, 24))
    {
        float part = 1.0f + (float)Below(world, 100) / 128.0f;
        return ldexpf(part, (int)Below(world, 128));
    }
    switch (Below(world, 5))
    {
    case 0:
        return 0.0f;
    case 1:
        return (float)Below(world, most * 7) / 7.0f;
    default:
        return (float)Below(world, most);
    }
}

static float Signed(World* world, uint32_t most)
{
    float length = Length(world, most);
    return OneIn(world, 3) ? -length : length;
}

static muiDimension Dimension(World* world, uint32_t most, bool automatic)
{
    if (automatic && OneIn(world, 2))
    {
        return (muiDimension){0.0f, 0.0f, mui_dimensionAuto};
    }
    if (OneIn(world, 3))
    {
        float scale = (float)Below(world, 7) * 0.25f;
        return (muiDimension){scale, Signed(world, 12), mui_dimensionValue};
    }
    return (muiDimension){0.0f, Length(world, most), mui_dimensionValue};
}

static muiEdges Edges(World* world, uint32_t most, bool negative)
{
    float edges[4];
    for (int i = 0; i < 4; i++)
    {
        edges[i] = negative ? Signed(world, most) : Length(world, most);
    }
    return (muiEdges){edges[0], edges[1], edges[2], edges[3]};
}

static muiLayoutStyle LayoutOf(World* world)
{
    muiLayoutStyle style = muiDefaultLayoutStyle();
    style.sizing.width = Dimension(world, 300, true);
    style.sizing.height = Dimension(world, 200, true);
    style.sizing.minWidth = Dimension(world, 80, true);
    style.sizing.minHeight = Dimension(world, 60, true);
    style.sizing.maxWidth = Dimension(world, 400, true);
    style.sizing.maxHeight = Dimension(world, 300, true);
    style.sizing.aspectRatio = OneIn(world, 3) ? 0.25f + (float)Below(world, 12) / 4.0f : 0.0f;
    style.container.direction = (muiFlexDirection)Below(world, 4);
    style.container.wrap = (muiFlexWrap)Below(world, 3);
    style.container.justify = (muiJustify)Below(world, 6);
    style.container.alignItems = (muiAlign)(1 + Below(world, 5));
    style.container.alignContent = (muiAlignContent)Below(world, 7);
    style.container.rowGap = Length(world, 12);
    style.container.columnGap = Length(world, 12);
    style.item.grow = (float)Below(world, 5) * 0.5f;
    style.item.shrink = (float)Below(world, 5) * 0.5f;
    style.item.basis = Dimension(world, 120, true);
    style.item.alignSelf = (muiAlign)Below(world, 6);
    style.margin = Edges(world, 12, true);
    style.marginAuto = Below(world, 16);
    style.border = Edges(world, 5, false);
    style.padding = Edges(world, 16, false);
    style.placement.position = OneIn(world, 3) ? mui_positionAbsolute : mui_positionFlow;
    style.placement.inset.start = Dimension(world, 60, true);
    style.placement.inset.end = Dimension(world, 60, true);
    style.placement.inset.top = Dimension(world, 60, true);
    style.placement.inset.bottom = Dimension(world, 60, true);
    style.placement.anchorX = (float)Below(world, 5) / 4.0f;
    style.placement.anchorY = (float)Below(world, 5) / 4.0f;
    style.textDirection = (muiInlineDirection)Below(world, 3);
    style.scrollAxes = Below(world, 4);
    style.safeArea = Below(world, 16);
    return style;
}

static muiColor Color(World* world)
{
    muiColor color;
    color.r = (float)Below(world, 5) / 4.0f;
    color.g = (float)Below(world, 5) / 4.0f;
    color.b = (float)Below(world, 5) / 4.0f;
    color.a = (float)(1 + Below(world, 4)) / 4.0f;
    return color;
}

static muiShadow Shadow(World* world)
{
    muiShadow shadow;
    shadow.color = Color(world);
    shadow.offsetX = Signed(world, 8);
    shadow.offsetY = Signed(world, 8);
    shadow.blur = Length(world, 12);
    shadow.spread = Signed(world, 4);
    return shadow;
}

static muiVisualStyle VisualOf(World* world)
{
    muiVisualStyle style = muiDefaultVisualStyle();
    style.background = Color(world);
    style.gradient.kind = (muiGradientKind)(1 + Below(world, 3));
    style.gradient.stopCount = (uint8_t)(2 + Below(world, 3));
    style.gradient.angle = (float)Below(world, 360);
    for (uint32_t i = 0; i < style.gradient.stopCount; i++)
    {
        style.gradient.stops[i] = (muiGradientStop){Color(world), (float)i / 4.0f};
    }
    style.radius.topStart = Dimension(world, 20, false);
    style.radius.topEnd = Dimension(world, 20, false);
    style.radius.bottomEnd = Dimension(world, 20, false);
    style.radius.bottomStart = Dimension(world, 20, false);
    style.borderColor.start = Color(world);
    style.borderColor.end = Color(world);
    style.borderColor.top = Color(world);
    style.borderColor.bottom = Color(world);
    style.outerShadow = Shadow(world);
    style.innerShadow = Shadow(world);
    style.image = Below(world, 3);
    style.imageSlice = (muiEdges){0.25f, 0.25f, 0.25f, 0.25f};
    style.imageTint = Color(world);
    style.imageMirrors = OneIn(world, 2);
    style.imageRepeatX = (muiImageRepeat)Below(world, 4);
    style.imageRepeatY = (muiImageRepeat)Below(world, 4);
    style.opacity = (float)Below(world, 5) / 4.0f;
    style.clip = OneIn(world, 2);
    style.scale.x = 0.5f + (float)Below(world, 5) / 4.0f;
    style.scale.y = 0.5f + (float)Below(world, 5) / 4.0f;
    style.scale.originX = 0.5f;
    style.scale.originY = 0.25f;
    return style;
}

// A call's status counts too: every build refuses the same calls.
static void Count(uint64_t* hash, muiResult status)
{
    MIX(hash, status);
}

// Of the properties, each one in keep.
static muiPropertyMask Some(World* world, uint32_t properties, uint32_t keep)
{
    muiPropertyMask mask = 0;
    for (uint32_t i = 0; i < properties; i++)
    {
        mask |= OneIn(world, keep) ? (muiPropertyMask)1 << i : 0;
    }
    return mask;
}

static void SetLayout(World* world, muiNodeId id, uint32_t keep)
{
    muiLayoutStyle style = LayoutOf(world);
    muiPropertyMask mask = Some(world, 42, keep) & ~MUI_PROPERTY_BIT(mui_propertyContent);
    // Few nodes leave the flow or scroll, or little of a tree would be in it.
    if (!OneIn(world, 3))
    {
        mask &=
            ~(MUI_PROPERTY_BIT(mui_propertyPosition) | MUI_PROPERTY_BIT(mui_propertyScrollAxes));
    }
    Count(&world->layout, muiNode_SetLayoutValues(world->context, id, &style, mask));
}

static void SetVisual(World* world, muiNodeId id, uint32_t keep)
{
    muiVisualStyle style = VisualOf(world);
    muiPropertyMask mask = Some(world, 24, keep);
    Count(&world->draw, muiNode_SetVisualValues(world->context, id, &style, mask));
}

static void SetTextStyle(World* world, muiNodeId id)
{
    muiTextStyle style = muiDefaultTextStyle();
    style.color = Color(world);
    style.size = (muiDimension){0.0f, 8.0f + (float)Below(world, 40) / 2.0f, mui_dimensionValue};
    style.lineHeight = (muiDimension){0.0f, 10.0f + (float)Below(world, 30), mui_dimensionValue};
    style.letterSpacing = (muiDimension){0.0f, (float)Below(world, 4) / 2.0f, mui_dimensionValue};
    muiPropertyMask mask = MUI_PROPERTY_BIT(mui_propertyFontSize);
    mask |= OneIn(world, 3) ? MUI_PROPERTY_BIT(mui_propertyLineHeight) : 0;
    mask |= OneIn(world, 3) ? MUI_PROPERTY_BIT(mui_propertyLetterSpacing) : 0;
    mask |= OneIn(world, 3) ? MUI_PROPERTY_BIT(mui_propertyTextColor) : 0;
    Count(&world->draw, muiNode_SetTextValues(world->context, id, &style, mask));
}

static size_t WriteText(World* world, uint32_t words)
{
    static const char* const s_words[] = {"a",
                                          "the",
                                          "layout",
                                          "of",
                                          "accessibility",
                                          "frame",
                                          "x",
                                          "caf\xC3\xA9",
                                          "WAVE",
                                          "\xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D",
                                          "fi",
                                          "tree.",
                                          "12,5",
                                          "\xE2\x82\xAC",
                                          "incomprehensibilities",
                                          "\xF0\x9F\x98\x80",
                                          "row",
                                          "keeps",
                                          "its",
                                          "(same)"};
    size_t length = 0;
    for (uint32_t i = 0; i < words && length < MAX_TEXT; i++)
    {
        const char* word = s_words[Below(world, sizeof s_words / sizeof s_words[0])];
        size_t size = strlen(word);
        memcpy(s_text + length, word, size);
        length += size;
        s_text[length++] = OneIn(world, 24) ? '\n' : ' ';
    }
    return length;
}

static uint32_t Words(World* world)
{
    return OneIn(world, 48) ? 200 + Below(world, 1500) : Below(world, 24);
}

static Node* Pick(World* world)
{
    for (uint32_t draws = 0; draws < 32; draws++)
    {
        Node* node = &world->nodes[Below(world, world->count)];
        if (node->live && muiNode_IsValid(world->context, node->id))
        {
            return node;
        }
    }
    return &world->nodes[0];
}

static void SetAccess(World* world, muiNodeId id)
{
    Count(&world->access, muiNode_SetAccessRole(world->context, id, (muiRole)Below(world, 90)));
    muiAccessFlags flags = Next(world) & 0x7FFu;
    flags &= Next(world);
    Count(&world->access, muiNode_SetAccessFlags(world->context, id, flags));
    size_t length = WriteText(world, Below(world, 12));
    if (length > 0 && OneIn(world, 12))
    {
        // Mostly no longer well-formed, which must be refused alike.
        size_t at = Below(world, (uint32_t)length);
        s_text[at] = (char)Below(world, 256);
    }
    Count(&world->access,
          muiNode_SetAccessText(world->context, id, (muiAccessTextKind)Below(world, 7), s_text,
                                length));
}

static void AddNode(World* world)
{
    if (world->count == MAX_NODES)
    {
        return;
    }
    Node* node = &world->nodes[world->count];
    *node = (Node){.live = true};
    node->text = world->count > 0 && OneIn(world, 3);
    muiNodeDef def = muiDefaultNodeDef();
    if (node->text)
    {
        muiTextBlockDef block = muiDefaultTextBlockDef();
        block.length = WriteText(world, Words(world));
        block.text = s_text;
        Need(muiCreateTextBlock(world->service, &block, &node->block), "block");
        def.hostKey = muiTextBlock_GetKey(node->block);
        if (OneIn(world, 6))
        {
            muiTextEditRules rules = muiDefaultTextEditRules();
            rules.flags = mui_editMultiline;
            Count(&world->access, muiTextBlock_SetEditing(world->service, node->block, &rules));
        }
    }
    Need(muiCreateNode(world->context, &def, &node->id), "node");
    if (node->text)
    {
        muiLayoutStyle style = muiDefaultLayoutStyle();
        style.content = mui_contentHost;
        Need(muiNode_SetLayoutValues(world->context, node->id, &style,
                                     MUI_PROPERTY_BIT(mui_propertyContent)),
             "content");
    }
    SetLayout(world, node->id, 5);
    if (OneIn(world, 2))
    {
        SetVisual(world, node->id, 5);
    }
    if (OneIn(world, 5))
    {
        SetTextStyle(world, node->id);
    }
    if (OneIn(world, 4))
    {
        SetAccess(world, node->id);
    }
    if (world->count > 0)
    {
        Node* parent = Pick(world);
        parent = parent->text ? &world->nodes[0] : parent;
        muiNodeId before =
            OneIn(world, 3) ? muiNode_GetFirstChild(world->context, parent->id) : (muiNodeId){0, 0};
        Count(&world->layout, muiNode_InsertChild(world->context, parent->id, node->id, before));
    }
    world->count++;
}

static void ChangeText(World* world, Node* node)
{
    const char* text = NULL;
    size_t length = 0;
    Need(muiTextBlock_GetText(world->service, node->block, &text, &length), "text");
    size_t at = length > 0 ? Below(world, (uint32_t)length) : 0;
    while (at > 0 && ((unsigned char)text[at] & 0xC0) == 0x80)
    {
        at--;
    }
    switch (Below(world, 4))
    {
    case 0:
        length = WriteText(world, Words(world));
        Count(&world->access, muiTextBlock_SetText(world->service, node->block, s_text, length));
        break;
    case 1:
        Count(&world->access,
              muiTextBlock_Replace(world->service, node->block, at, at, "wide word ", 10));
        break;
    case 2:
        Count(&world->access,
              muiTextBlock_Select(world->service, node->block,
                                  (muiTextSelection){at, {at, mui_affinityDownstream}}));
        break;
    default:
        Count(&world->access, muiTextBlock_Type(world->service, node->block, "a", 1, NULL));
        break;
    }
    Count(&world->layout, muiNode_MarkContentChanged(world->context, node->id));
}

static void Edit(World* world)
{
    Node* node = Pick(world);
    switch (Below(world, 12))
    {
    case 0:
    case 1:
    case 2:
        SetLayout(world, node->id, 24);
        break;
    case 3:
        SetVisual(world, node->id, 10);
        break;
    case 4:
        SetTextStyle(world, node->id);
        break;
    case 5:
        SetAccess(world, node->id);
        break;
    case 6:
        AddNode(world);
        break;
    case 7:
        if (node != &world->nodes[0] && OneIn(world, 2))
        {
            Count(&world->layout, muiDestroyNode(world->context, node->id));
            node->live = false;
        }
        break;
    case 8:
    {
        Node* parent = Pick(world);
        if (node != &world->nodes[0] && !parent->text)
        {
            // Refused where the parent is below the node.
            Count(&world->layout,
                  muiNode_InsertChild(world->context, parent->id, node->id,
                                      muiNode_GetFirstChild(world->context, parent->id)));
        }
        break;
    }
    case 9:
    {
        float x = Length(world, 80);
        float y = Length(world, 80);
        Count(&world->layout, muiNode_SetScroll(world->context, node->id, x, y));
        break;
    }
    case 10:
        world->width = 50.0f + Length(world, 900);
        world->height = 50.0f + Length(world, 600);
        break;
    default:
        for (uint32_t i = 0; i < world->count; i++)
        {
            Node* text = Pick(world);
            if (text->text)
            {
                ChangeText(world, text);
                break;
            }
        }
        break;
    }
}

static void PrintLayout(World* world)
{
    for (uint32_t i = 0; i < world->count; i++)
    {
        muiNodeId id = world->nodes[i].id;
        muiRect rect = muiNode_GetRect(world->context, id);
        muiRect content = muiNode_GetContentRect(world->context, id);
        muiSize extent = {0.0f, 0.0f};
        float x = 0.0f;
        float y = 0.0f;
        muiResult scrolls = muiNode_GetScrollExtent(world->context, id, &extent);
        muiResult scrolled = muiNode_GetScroll(world->context, id, &x, &y);
        MIX_FLOATS(&world->layout, rect);
        MIX_FLOATS(&world->layout, content);
        MIX(&world->layout, scrolls);
        MIX_FLOATS(&world->layout, extent);
        MIX(&world->layout, scrolled);
        MIX_FLOATS(&world->layout, x);
        MIX_FLOATS(&world->layout, y);
    }
}

static void PrintDraw(World* world, float scale)
{
    const muiDrawInput input = {1, scale, muiPaintText, &world->host};
    muiResult status = muiNode_BuildDrawList(world->context, world->nodes[0].id, &input);
    Count(&world->draw, status);
    muiDrawList list;
    if (status != mui_success || muiContext_GetDrawList(world->context, &list) != mui_success)
    {
        return;
    }
    MIX(&world->draw, list.header.generation);
    MIX_FLOATS(&world->draw, list.header.width);
    MIX_FLOATS(&world->draw, list.header.height);
    MIX_FLOATS(&world->draw, list.header.scale);
    MIX(&world->draw, list.commandCount);
    MixFloats(&world->draw, list.commands, list.commandCount * sizeof(muiDrawCommand));
    MixFloats(&world->draw, list.clips, list.clipCount * sizeof(muiDrawClip));
    MixFloats(&world->draw, list.gradients, list.gradientCount * sizeof(muiDrawGradient));
    MixFloats(&world->draw, list.transforms, list.transformCount * sizeof(muiDrawTransform));
    MixFloats(&world->draw, list.glyphs, list.glyphCount * sizeof(muiGlyph));
    world->commands += list.commandCount;
}

static void PrintMarks(World* world, const muiAccessTextMarks* marks)
{
    uint64_t* hash = &world->access;
    MixSize(hash, marks->anchor);
    MixSize(hash, marks->focus);
    MIX(hash, marks->selected);
    MIX(hash, marks->lineCount);
    MIX(hash, marks->wordCount);
    MIX(hash, marks->clusterCount);
    for (uint32_t i = 0; marks->lineStarts != NULL && i < marks->lineCount; i++)
    {
        MixSize(hash, marks->lineStarts[i]);
    }
    for (uint32_t i = 0; marks->words != NULL && i < marks->wordCount; i++)
    {
        MixSize(hash, marks->words[i].start);
        MixSize(hash, marks->words[i].end);
    }
    for (uint32_t i = 0; marks->lineBoxes != NULL && i < marks->lineCount; i++)
    {
        MIX_FLOATS(hash, marks->lineBoxes[i].top);
        MIX_FLOATS(hash, marks->lineBoxes[i].bottom);
        MIX(hash, marks->lineBoxes[i].firstCluster);
        MIX(hash, marks->lineBoxes[i].omitted);
    }
    for (uint32_t i = 0; marks->clusters != NULL && i < marks->clusterCount; i++)
    {
        MixSize(hash, marks->clusters[i].start);
        MixSize(hash, marks->clusters[i].end);
        MIX_FLOATS(hash, marks->clusters[i].left);
        MIX_FLOATS(hash, marks->clusters[i].right);
    }
}

static void PrintAccessNode(World* world, const muiAccessNode* node)
{
    uint64_t* hash = &world->access;
    MIX(hash, node->id);
    MIX(hash, node->role);
    MIX(hash, node->flags);
    MIX(hash, node->actions);
    MIX_FLOATS(hash, node->bounds);
    MIX_FLOATS(hash, node->transform);
    MIX_FLOATS(hash, node->value);
    MIX_FLOATS(hash, node->minimum);
    MIX_FLOATS(hash, node->maximum);
    MIX_FLOATS(hash, node->step);
    MIX_FLOATS(hash, node->scrollX);
    MIX_FLOATS(hash, node->scrollY);
    MIX_FLOATS(hash, node->scrollXMax);
    MIX_FLOATS(hash, node->scrollYMax);
    MIX(hash, node->values);
    MIX(hash, node->firstChild);
    MIX(hash, node->childCount);
    for (int i = 0; i < MUI_ACCESS_TEXTS; i++)
    {
        MixSize(hash, node->textLength[i]);
        Mix(hash, node->text[i], node->text[i] != NULL ? node->textLength[i] : 0);
    }
    PrintMarks(world, &node->marks);
}

static void PrintAccess(World* world)
{
    muiAccessUpdate update;
    memset(&update, 0, sizeof update);
    muiResult status = muiNode_BuildAccessUpdate(world->context, world->nodes[0].id, &update);
    Count(&world->access, status);
    if (status != mui_success)
    {
        return;
    }
    MIX(&world->access, update.nodeCount);
    MIX(&world->access, update.root);
    MIX(&world->access, update.focus);
    for (uint32_t i = 0; i < update.nodeCount; i++)
    {
        PrintAccessNode(world, update.nodes[i]);
    }
    Mix(&world->access, update.children, update.childCount * sizeof(uint64_t));
    world->told += update.nodeCount;
}

// Builds, edits and prints tree seed into all.
static void PrintTree(const muiFontDef* font, uint32_t seed, bool print, World* all)
{
    World world = {.random = (uint64_t)seed * 0xD1342543DE82EF95u + 1};
    world.layout = world.draw = world.access = 14695981039346656037u;
    muiTextServiceDef service = muiDefaultTextServiceDef();
    Need(muiCreateTextService(&service, &world.service), "service");
    muiFontId face = {0, 0};
    Need(muiCreateFont(world.service, font, &face), "font");
    Need(muiTextService_SetDefaultFont(world.service, face), "default font");
    muiContextDef def = muiDefaultContextDef();
    def.limits.nodes = 256;
    def.limits.drawCommands = 16384;
    def.limits.drawClips = 512;
    def.limits.drawGradients = 512;
    def.limits.drawTransforms = 512;
    def.limits.drawGlyphs = 65536;
    Need(muiCreateContext(&def, &world.context), "context");
    world.host = (muiTextHost){world.service, world.context};
    Need(muiContext_SetAccessTextFunction(world.context, muiReadAccessText, &world.host), "reads");
    world.wild = OneIn(&world, 12);
    world.width = 100.0f + Length(&world, 900);
    world.height = 100.0f + Length(&world, 600);
    uint32_t nodes = 2 + Below(&world, OneIn(&world, 4) ? 120 : 30);
    for (uint32_t i = 0; i < nodes; i++)
    {
        AddNode(&world);
    }
    Need(muiNode_EnableAccess(world.context, world.nodes[0].id, true), "access");
    float scale = 1.0f + (float)Below(&world, 5) / 4.0f;
    for (uint32_t frame = 0; frame < FRAMES; frame++)
    {
        for (uint32_t edits = frame > 0 ? Below(&world, 6) : 0; edits > 0; edits--)
        {
            Edit(&world);
        }
        muiLayoutInput input = {world.width, world.height,           muiMeasureText, &world.host,
                                0,           muiMeasureTextBaseline, {0, 0, 0, 0}};
        if (OneIn(&world, 6))
        {
            input.safeArea = (muiSides){20.0f, 5.0f, 12.5f, 40.0f};
        }
        Count(&world.layout, muiNode_ComputeLayout(world.context, world.nodes[0].id, &input));
        PrintLayout(&world);
        // Now and then a frame is not drawn or not told, so that the next
        // carries the changes of two.
        if (!OneIn(&world, 8))
        {
            PrintDraw(&world, scale);
        }
        if (!OneIn(&world, 8))
        {
            PrintAccess(&world);
        }
    }
    if (print)
    {
        printf("%u %016llx %016llx %016llx\n", seed, (unsigned long long)world.layout,
               (unsigned long long)world.draw, (unsigned long long)world.access);
    }
    MIX(&all->layout, world.layout);
    MIX(&all->draw, world.draw);
    MIX(&all->access, world.access);
    all->commands += world.commands;
    all->told += world.told;
    muiDestroyContext(world.context);
    muiDestroyTextService(world.service);
}

int main(void)
{
    muiFontDef font = muiDefaultFontDef();
    font.data = s_liberationSans;
    font.size = sizeof s_liberationSans;
    font.dataMode = mui_fontDataBorrow;
    bool print = getenv("MAUL_UI_PRINT_TREES") != NULL;
    World all = {.layout = 14695981039346656037u};
    all.draw = all.layout;
    all.access = all.layout;
    for (uint32_t seed = 0; seed < TREES; seed++)
    {
        PrintTree(&font, seed, print, &all);
    }
    CHECK(all.commands > 100000 && all.told > 10000, "trees with much in them");
    CHECK(all.layout == LAYOUTS && all.draw == DRAWN && all.access == TOLD,
          "the recorded bits, the same on every platform");
    if (s_failures != 0)
    {
        printf("layouts 0x%016llX, drawn 0x%016llX, told 0x%016llX\n",
               (unsigned long long)all.layout, (unsigned long long)all.draw,
               (unsigned long long)all.access);
    }
    return s_failures == 0 ? 0 : 1;
}
