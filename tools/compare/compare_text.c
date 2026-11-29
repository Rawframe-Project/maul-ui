// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// Maul UI's side of the text comparison (compare_harfbuzz.c is
// HarfBuzz's): a text block of one paragraph of text_scenes.h in a node
// 600 units wide, at size 16, laid out by muiNode_ComputeLayout, which
// finds its fonts, orders its bidirectional text, shapes it with the
// HarfBuzz Maul UI pins and breaks its lines. Three steps:
//
// - shape: the block's text is replaced by the script's other paragraph,
//   so all of it is shaped and broken again, the work hb_shape does and
//   the line breaking it does not;
// - width: the node's width changes, to one of 97 widths from 408 to
//   600 in turn, which breaks the lines again without shaping (two widths
//   in turn would find both in the measure cache);
// - edit: one letter is typed in the middle of the paragraph, or taken
//   out again.
//
// check lays each script's first paragraph out on one line and prints
// every glyph's id and its pen position, as compare_harfbuzz does.

#include "compare.h"
#include "text_scenes.h"

#include "maul-ui/context.h"
#include "maul-ui/draw.h"
#include "maul-ui/font.h"
#include "maul-ui/layout.h"
#include "maul-ui/node.h"
#include "maul-ui/style.h"
#include "maul-ui/text.h"
#include "maul-ui/text_block.h"
#include "maul-ui/text_style.h"

enum
{
    WIDTH = 600
};

// A letter of each script that the edit step types.
static const char* const s_typed[] = {"a", "\xD8\xA8", "\xE3\x81\x82"};

typedef struct Text
{
    const TextScript* script;
    const char* typed;
    muiTextService* service;
    muiContext* context;
    muiTextHost host;
    muiNodeId root;
    muiNodeId node;
    muiTextBlockId block;
    void* data;
    float width;
    // Where the edit step types: the start of a character near the
    // middle of the first paragraph.
    size_t middle;
    char paragraphs[2][TEXT_BYTES];
    size_t lengths[2];
} Text;

static void Fail(const char* what, muiResult result)
{
    fprintf(stderr, "%s failed: %s\n", what, muiGetResultName(result));
    exit(1);
}

static void Must(muiResult result, const char* what)
{
    if (result != mui_success)
    {
        Fail(what, result);
    }
}

static void SetWidth(Text* text, float width)
{
    text->width = width;
    muiLayoutStyle style = muiDefaultLayoutStyle();
    style.sizing.width = (muiDimension){0.0f, width, mui_dimensionValue};
    Must(muiNode_SetLayoutValues(text->context, text->root, &style,
                                 MUI_PROPERTY_BIT(mui_propertyWidth)),
         "width");
}

static void Layout(Text* text)
{
    muiLayoutInput input = {text->width, 1e9f, muiMeasureText, &text->host, 0, NULL, {0, 0, 0, 0}};
    Must(muiNode_ComputeLayout(text->context, text->root, &input), "layout");
}

static Text* MakeText(const TextScript* script, const char* typed, float width)
{
    Text* text = calloc(1, sizeof(Text));
    text->script = script;
    text->typed = typed;
    size_t size = 0;
    text->data = ReadFont(script->font, &size);
    if (text->data == NULL)
    {
        free(text);
        return NULL;
    }
    for (int i = 0; i < 2; ++i)
    {
        text->lengths[i] = MakeParagraph(script, i, text->paragraphs[i]);
    }
    text->middle = text->lengths[0] / 2;
    while ((text->paragraphs[0][text->middle] & 0xC0) == 0x80)
    {
        ++text->middle;
    }
    muiTextServiceDef serviceDef = muiDefaultTextServiceDef();
    Must(muiCreateTextService(&serviceDef, &text->service), "service");
    muiFontDef fontDef = muiDefaultFontDef();
    fontDef.data = text->data;
    fontDef.size = size;
    fontDef.dataMode = mui_fontDataBorrow;
    muiFontId font = {0, 0};
    Must(muiCreateFont(text->service, &fontDef, &font), "font");
    Must(muiTextService_SetDefaultFont(text->service, font), "default font");
    muiContextDef contextDef = muiDefaultContextDef();
    contextDef.limits.drawGlyphs = 4 * TEXT_BYTES;
    Must(muiCreateContext(&contextDef, &text->context), "context");
    text->host = (muiTextHost){text->service, text->context};

    muiNodeDef def = muiDefaultNodeDef();
    Must(muiCreateNode(text->context, &def, &text->root), "root");
    muiLayoutStyle layout = muiDefaultLayoutStyle();
    layout.container.direction = mui_flexColumn;
    Must(muiNode_SetLayoutValues(text->context, text->root, &layout,
                                 MUI_PROPERTY_BIT(mui_propertyFlexDirection)),
         "column");
    SetWidth(text, width);
    muiTextStyle style = muiDefaultTextStyle();
    style.size = (muiDimension){0.0f, (float)TEXT_SIZE, mui_dimensionValue};
    Must(muiNode_SetTextValues(text->context, text->root, &style,
                               MUI_PROPERTY_BIT(mui_propertyFontSize)),
         "size");

    muiTextBlockDef blockDef = muiDefaultTextBlockDef();
    blockDef.text = text->paragraphs[0];
    blockDef.length = text->lengths[0];
    Must(muiCreateTextBlock(text->service, &blockDef, &text->block), "block");
    def.hostKey = muiTextBlock_GetKey(text->block);
    Must(muiCreateNode(text->context, &def, &text->node), "node");
    Must(muiNode_InsertChild(text->context, text->root, text->node, (muiNodeId){0, 0}), "insert");
    // As wide as its lines, up to the root's width, so that a line of
    // right-to-left text starts at 0 as HarfBuzz's pen does.
    layout = muiDefaultLayoutStyle();
    layout.content = mui_contentHost;
    layout.item.alignSelf = mui_alignStart;
    Must(muiNode_SetLayoutValues(text->context, text->node, &layout,
                                 MUI_PROPERTY_BIT(mui_propertyContent) |
                                     MUI_PROPERTY_BIT(mui_propertyAlignSelf)),
         "content");
    Layout(text);
    return text;
}

static void DestroyText(void* state)
{
    Text* text = state;
    muiDestroyContext(text->context);
    muiDestroyTextService(text->service);
    free(text->data);
    free(text);
}

static void StepShape(void* state, int index)
{
    Text* text = state;
    int which = index % 2;
    Must(muiTextBlock_SetText(text->service, text->block, text->paragraphs[which],
                              text->lengths[which]),
         "text");
    Must(muiNode_MarkContentChanged(text->context, text->node), "changed");
    Layout(text);
}

static void StepWidth(void* state, int index)
{
    Text* text = state;
    SetWidth(text, (float)WIDTH - (float)(index % 97) * 2.0f);
    Layout(text);
}

static void StepEdit(void* state, int index)
{
    Text* text = state;
    size_t typed = strlen(text->typed);
    if (index % 2 == 0)
    {
        Must(muiTextBlock_Replace(text->service, text->block, text->middle, text->middle,
                                  text->typed, typed),
             "type");
    }
    else
    {
        Must(muiTextBlock_Replace(text->service, text->block, text->middle, text->middle + typed,
                                  "", 0),
             "delete");
    }
    Must(muiNode_MarkContentChanged(text->context, text->node), "changed");
    Layout(text);
}

#define SCRIPT_CASES(name, index)                                                                  \
    static void* Make##name(void)                                                                  \
    {                                                                                              \
        return MakeText(&s_scripts[index], s_typed[index], (float)WIDTH);                          \
    }

SCRIPT_CASES(Latin, 0)
SCRIPT_CASES(Arabic, 1)
SCRIPT_CASES(Japanese, 2)

#define CASES(name, make)                                                                          \
    {"text." name ".shape.maul", make, StepShape, DestroyText},                                    \
        {"text." name ".width.maul", make, StepWidth, DestroyText},                                \
    {                                                                                              \
        "text." name ".edit.maul", make, StepEdit, DestroyText                                     \
    }

static const CompareCase s_cases[] = {
    CASES("latin", MakeLatin),
    CASES("arabic", MakeArabic),
    CASES("japanese", MakeJapanese),
};

static bool Check(void)
{
    for (int s = 0; s < 3; ++s)
    {
        Text* text = MakeText(&s_scripts[s], s_typed[s], 1e6f);
        if (text == NULL)
        {
            printf("%s: no font\n", s_scripts[s].name);
            return false;
        }
        const muiDrawInput input = {1, 1.0f, muiPaintText, &text->host};
        Must(muiNode_BuildDrawList(text->context, text->root, &input), "paint");
        muiDrawList list;
        Must(muiContext_GetDrawList(text->context, &list), "list");
        for (uint32_t c = 0; c < list.commandCount; ++c)
        {
            if (list.commands[c].kind != mui_drawGlyphRun)
            {
                continue;
            }
            const muiDrawGlyphRun* run = &list.commands[c].glyphRun;
            for (uint32_t g = run->firstGlyph; g < run->firstGlyph + run->glyphCount; ++g)
            {
                printf("%s %u %.2f\n", s_scripts[s].name, list.glyphs[g].id,
                       (double)(run->originX + list.glyphs[g].x));
            }
        }
        DestroyText(text);
    }
    return true;
}

int main(int argc, char** argv)
{
    return CompareMain(argc, argv, s_cases, (int)(sizeof s_cases / sizeof s_cases[0]), Check);
}
