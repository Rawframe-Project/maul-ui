// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// Text blocks: their lifetime and keys, measuring lines at every kind of
// width request, line height and letter spacing, painting glyph runs
// aligned and in bidi order, and memory running out. Ahem draws every
// glyph as a box one em wide, ascent 0.8 em and descent 0.2 em, so every
// value is exact.

#include "test_harness.h"

#include "maul-ui/access.h"
#include "maul-ui/context.h"
#include "maul-ui/draw.h"
#include "maul-ui/font.h"
#include "maul-ui/glyph_atlas.h"
#include "maul-ui/layout.h"
#include "maul-ui/node.h"
#include "maul-ui/scroll.h"
#include "maul-ui/text.h"
#include "maul-ui/text_block.h"
#include "maul-ui/text_edit.h"
#include "maul-ui/text_editor.h"
#include "maul-ui/text_style.h"

#include <math.h>
#include <stdalign.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "ahem.inc"
#include "break_test.inc"
#include "liberation_sans.inc"

static const muiNodeId s_nullNode = {0, 0};

#define SIZE    MUI_PROPERTY_BIT(mui_propertyFontSize)
#define LINE    MUI_PROPERTY_BIT(mui_propertyLineHeight)
#define SPACING MUI_PROPERTY_BIT(mui_propertyLetterSpacing)
#define ALIGN   MUI_PROPERTY_BIT(mui_propertyTextAlign)
#define WRAP    MUI_PROPERTY_BIT(mui_propertyTextWrap)
#define FONT    MUI_PROPERTY_BIT(mui_propertyFont)
#define GLYPH_A 67u
#define GLYPH_B 68u
#define GLYPH_C 69u

// An allocator that fails its allocation number failAt (from 1; 0
// never), counting from when failAt was set.
typedef struct FailingAllocator
{
    int allocations;
    int failAt;
} FailingAllocator;

static void* FailingAlloc(size_t size, size_t alignment, void* context)
{
    FailingAllocator* failing = context;
    failing->allocations++;
    if (failing->failAt != 0 && failing->allocations == failing->failAt)
    {
        return NULL;
    }
    return alignment <= alignof(max_align_t) ? malloc(size) : NULL;
}

static void FailingFree(void* memory, size_t size, size_t alignment, void* context)
{
    (void)size;
    (void)alignment;
    (void)context;
    free(memory);
}

typedef struct Scene
{
    muiTextService* service;
    muiFontId font;
    muiContext* context;
    muiTextHost host;
} Scene;

static Scene MakeScene(FailingAllocator* failing)
{
    Scene scene = {0};
    muiTextServiceDef def = muiDefaultTextServiceDef();
    if (failing != NULL)
    {
        def.allocator = (muiAllocator){FailingAlloc, FailingFree, failing};
    }
    CHECK(muiCreateTextService(&def, &scene.service) == mui_success, "service");
    muiFontDef font = muiDefaultFontDef();
    font.data = s_ahem;
    font.size = sizeof s_ahem;
    CHECK(muiCreateFont(scene.service, &font, &scene.font) == mui_success &&
              muiTextService_SetDefaultFont(scene.service, scene.font) == mui_success,
          "the default font");
    muiContextDef context = muiDefaultContextDef();
    CHECK(muiCreateContext(&context, &scene.context) == mui_success, "context");
    scene.host = (muiTextHost){scene.service, scene.context};
    return scene;
}

static void FreeScene(Scene* scene)
{
    muiDestroyContext(scene->context);
    muiDestroyTextService(scene->service);
}

// A node showing a key's block at size 10.
static muiNodeId AddKey(Scene* scene, muiNodeId parent, uint64_t key)
{
    muiNodeDef def = muiDefaultNodeDef();
    def.hostKey = key;
    muiNodeId node = s_nullNode;
    CHECK(muiCreateNode(scene->context, &def, &node) == mui_success, "node");
    if (parent.index1 != 0)
    {
        CHECK(muiNode_InsertChild(scene->context, parent, node, s_nullNode) == mui_success,
              "insert");
    }
    muiLayoutStyle layout = muiDefaultLayoutStyle();
    layout.content = mui_contentHost;
    CHECK(muiNode_SetLayoutValues(scene->context, node, &layout,
                                  MUI_PROPERTY_BIT(mui_propertyContent)) == mui_success,
          "host content");
    muiTextStyle style = muiDefaultTextStyle();
    style.size = (muiDimension){0.0f, 10.0f, mui_dimensionValue};
    CHECK(muiNode_SetTextValues(scene->context, node, &style, SIZE) == mui_success, "size");
    return node;
}

// A node showing text at size 10, its key's block made for it.
static muiNodeId AddText(Scene* scene, muiNodeId parent, const char* text)
{
    muiTextBlockId block = {0, 0};
    muiTextBlockDef blockDef = muiDefaultTextBlockDef();
    blockDef.text = text;
    blockDef.length = strlen(text);
    CHECK(muiCreateTextBlock(scene->service, &blockDef, &block) == mui_success, "block");
    return AddKey(scene, parent, muiTextBlock_GetKey(block));
}

static uint32_t Random(uint32_t* state)
{
    *state ^= *state << 13;
    *state ^= *state >> 17;
    *state ^= *state << 5;
    return *state;
}

static void SetText(Scene* scene, muiNodeId node, muiTextStyle style, muiPropertyMask mask)
{
    CHECK(muiNode_SetTextValues(scene->context, node, &style, mask) == mui_success, "style");
}

// Lays a root out, which styles it, at an available width.
static void Layout(Scene* scene, muiNodeId root, float width)
{
    const muiLayoutInput input = {width, 1000.0f, muiMeasureText, &scene->host,
                                  0,     NULL,    {0, 0, 0, 0}};
    CHECK(muiNode_ComputeLayout(scene->context, root, &input) == mui_success, "layout");
}

static muiSize Measure(Scene* scene, muiNodeId node, muiMeasureMode mode, float width)
{
    return muiMeasureText(&scene->host, node, muiNode_GetHostKey(scene->context, node),
                          (muiMeasureAxis){width, mode},
                          (muiMeasureAxis){0.0f, mui_measureMaxContent});
}

static muiDrawList Paint(Scene* scene, muiNodeId root)
{
    const muiDrawInput input = {1, 1.0f, muiPaintText, &scene->host};
    CHECK(muiNode_BuildDrawList(scene->context, root, &input) == mui_success, "paint");
    muiDrawList list;
    CHECK(muiContext_GetDrawList(scene->context, &list) == mui_success, "list");
    return list;
}

static bool SameSize(muiSize size, float width, float height)
{
    return size.width == width && size.height == height;
}

static void TestBlocksAndKeys(void)
{
    muiTextServiceDef def = muiDefaultTextServiceDef();
    def.limits.textBlocks = 2;
    muiTextService* service = NULL;
    CHECK(muiCreateTextService(&def, &service) == mui_success, "service");
    muiTextBlockId a = {0, 0};
    muiTextBlockId b = {0, 0};
    muiTextBlockId c = {7, 7};
    muiTextBlockDef blockDef = muiDefaultTextBlockDef();
    const muiTextBlockDef empty = muiDefaultTextBlockDef();
    blockDef.text = "a";
    blockDef.length = 1;
    CHECK(muiCreateTextBlock(service, &blockDef, &a) == mui_success &&
              muiCreateTextBlock(service, &empty, &b) == mui_success,
          "two blocks, the default def's empty");
    blockDef.text = "c";
    CHECK(muiCreateTextBlock(service, &blockDef, &c) == mui_errorCapacity && c.index1 == 0,
          "the limit");
    CHECK(muiTextBlock_GetKey(a) != 0 && muiTextBlock_GetKey(a) != muiTextBlock_GetKey(b), "keys");
    blockDef.text = "a";
    const muiTextBlockDef noText = {empty.cookie, NULL, 1};
    const muiTextBlockDef tooLong = {empty.cookie, "a", (size_t)MUI_MAX_TEXT_BYTES + 1};
    CHECK(muiCreateTextBlock(NULL, &blockDef, &c) == mui_errorInvalid &&
              muiCreateTextBlock(service, NULL, &c) == mui_errorInvalid &&
              muiCreateTextBlock(service, &(muiTextBlockDef){0, "a", 1}, &c) == mui_errorInvalid &&
              muiCreateTextBlock(service, &noText, &c) == mui_errorInvalid &&
              muiCreateTextBlock(service, &blockDef, NULL) == mui_errorInvalid &&
              muiCreateTextBlock(service, &tooLong, &c) == mui_errorLimit,
          "arguments: no def, no cookie, no text for a length, too long");
    CHECK(muiTextBlock_SetText(service, a, "abc", 3) == mui_success &&
              muiTextBlock_SetText(service, a, NULL, 1) == mui_errorInvalid &&
              muiTextBlock_SetText(NULL, a, "a", 1) == mui_errorInvalid &&
              muiTextBlock_SetText(service, (muiTextBlockId){0, 0}, "a", 1) == mui_errorInvalid,
          "setting text");
    CHECK(muiDestroyTextBlock(service, a) == mui_success &&
              muiDestroyTextBlock(service, a) == mui_errorStale &&
              muiTextBlock_SetText(service, a, "a", 1) == mui_errorStale &&
              muiDestroyTextBlock(NULL, b) == mui_errorInvalid &&
              muiDestroyTextBlock(service, (muiTextBlockId){0, 0}) == mui_errorInvalid,
          "destroying");
    CHECK(muiFont_GetKey((muiFontId){1, 2}) == ((uint64_t)2 << 16) &&
              muiFont_GetKey((muiFontId){0, 0}) == 0,
          "a font's key");
    CHECK(muiTextService_SetDefaultFont(NULL, (muiFontId){0, 0}) == mui_errorInvalid &&
              muiTextService_SetDefaultFont(service, (muiFontId){1, 1}) == mui_errorStale &&
              muiTextService_SetDefaultFont(service, (muiFontId){0, 0}) == mui_success,
          "the default font");
    CHECK(muiTextService_GetLayoutFailureCount(NULL) == 0 &&
              muiTextService_GetLayoutFailureCount(service) == 0,
          "no failures");
    muiDestroyTextService(service);
}

static void TestAccessText(void)
{
    // A node reads as its block's text: as the function gives it, and in
    // the accessibility tree as a label.
    Scene scene = MakeScene(NULL);
    muiNodeId node = AddText(&scene, s_nullNode, "Save");
    uint64_t key = muiNode_GetHostKey(scene.context, node);
    muiAccessContent content;
    CHECK(muiReadAccessText(&scene.host, node, key, NULL, &content) && content.length == 4 &&
              memcmp(content.text, "Save", 4) == 0 && !content.marks.selected &&
              content.marks.lineCount == 0 && content.marks.wordCount == 0,
          "the block's text, no boundaries unasked");
    CHECK(!muiReadAccessText(&scene.host, node, key + 1, NULL, &content) &&
              !muiReadAccessText(NULL, node, key, NULL, &content) &&
              !muiReadAccessText(&scene.host, node, key, NULL, NULL),
          "no block");
    CHECK(muiContext_SetAccessTextFunction(scene.context, muiReadAccessText, &scene.host) ==
                  mui_success &&
              muiNode_EnableAccess(scene.context, node, true) == mui_success,
          "read");
    muiAccessUpdate update;
    CHECK(muiNode_BuildAccessUpdate(scene.context, node, &update) == mui_success &&
              update.nodeCount == 1 && update.nodes[0]->role == mui_roleLabel &&
              update.nodes[0]->textLength[mui_accessValue] == 4 &&
              memcmp(update.nodes[0]->text[mui_accessValue], "Save", 4) == 0 &&
              update.nodes[0]->marks.lineCount == 1 && update.nodes[0]->marks.wordCount == 1,
          "a label reading Save, a line and a word");
    // Laid out 35 wide, a word a line, as painted; its words are the
    // segments that are not spaces or punctuation.
    muiNodeId wrapped = AddText(&scene, s_nullNode, "ab cd, ef");
    Layout(&scene, wrapped, 35.0f);
    key = muiNode_GetHostKey(scene.context, wrapped);
    const muiAccessTextMarks* marks = &content.marks;
    const muiRect all = {0.0f, 0.0f, 1e6f, 1e6f};
    CHECK(muiReadAccessText(&scene.host, wrapped, key, &all, &content) && marks->lineCount == 3 &&
              marks->lineStarts[0] == 0 && marks->lineStarts[1] == 3 && marks->lineStarts[2] == 7 &&
              marks->wordCount == 3 && marks->words[0].end == 2 && marks->words[1].start == 3 &&
              marks->words[1].end == 5 && marks->words[2].start == 7 && marks->words[2].end == 9 &&
              !marks->selected,
          "lines as painted, words");
    CHECK(marks->clusterCount != 0 && !marks->lineBoxes[0].omitted && !marks->lineBoxes[2].omitted,
          "every line's clusters, all of it shown");
    // Shown far below: every line's clusters left out; shown at the
    // first line's top only: the first line's clusters alone.
    const muiRect below = {0.0f, 1e5f, 35.0f, 10.0f};
    CHECK(muiReadAccessText(&scene.host, wrapped, key, &below, &content) && marks->lineCount == 3 &&
              marks->clusterCount == 0 && marks->lineBoxes[0].omitted &&
              marks->lineBoxes[2].omitted,
          "far from what is shown: no clusters, the line boxes still");
    const muiRect top = {0.0f, 0.0f, 35.0f, 1.0f};
    CHECK(muiReadAccessText(&scene.host, wrapped, key, &top, &content) &&
              marks->clusterCount != 0 && !marks->lineBoxes[0].omitted &&
              marks->lineBoxes[1].omitted && marks->lineBoxes[2].omitted &&
              marks->lineBoxes[1].firstCluster == marks->clusterCount,
          "near what is shown: the first line's clusters alone");
    // The words are the segments Unicode's word breaks call words, as
    // ICU's rule status does: "x" at 0 to 1 and the circled A at 9 to 12,
    // not the superscript two, the circled one or the half between.
    muiNodeId symbols =
        AddText(&scene, s_nullNode, "x \xC2\xB2 \xE2\x91\xA0 \xE2\x92\xB6 \xC2\xBD");
    Layout(&scene, symbols, 1000.0f);
    key = muiNode_GetHostKey(scene.context, symbols);
    CHECK(muiReadAccessText(&scene.host, symbols, key, &all, &content) && marks->wordCount == 2 &&
              marks->words[0].start == 0 && marks->words[0].end == 1 &&
              marks->words[1].start == 9 && marks->words[1].end == 12,
          "words as the word breaks tell them");
    FreeScene(&scene);
}

// The words of a block read as a new block's of its text are.
static bool SameWords(Scene* scene, muiNodeId node, uint64_t key, const char* text, size_t length)
{
    const muiRect all = {0.0f, 0.0f, 1e6f, 1e6f};
    muiAccessContent kept;
    muiAccessContent fresh;
    muiTextBlockId block = {0, 0};
    muiTextBlockDef def = muiDefaultTextBlockDef();
    def.text = text;
    def.length = length;
    CHECK(muiCreateTextBlock(scene->service, &def, &block) == mui_success, "a new block");
    bool same =
        muiReadAccessText(&scene->host, node, key, &all, &kept) &&
        muiReadAccessText(&scene->host, node, muiTextBlock_GetKey(block), &all, &fresh) &&
        kept.marks.wordCount == fresh.marks.wordCount &&
        (kept.marks.wordCount == 0 || memcmp(kept.marks.words, fresh.marks.words,
                                             kept.marks.wordCount * sizeof(muiAccessWord)) == 0);
    CHECK(muiDestroyTextBlock(scene->service, block) == mui_success, "destroyed");
    return same;
}

// Words kept across reads follow edits as a new segmentation would have
// them: letters, spaces, punctuation, combining marks and every
// paragraph separator put in and taken out at random, CR LF joined and
// split among them, read after each edit or after a few; and segmented
// whole again after memory ran out reading them.
static void TestKeptWords(void)
{
    static const char* const pieces[] = {"a",
                                         " ",
                                         "x'y",
                                         ",",
                                         "7",
                                         ".",
                                         "\n",
                                         "\r",
                                         "\r\n",
                                         "\v",
                                         "\f",
                                         "\xC2\x85",
                                         "\xE2\x80\xA8",
                                         "\xE2\x80\xA9",
                                         "\xCC\x81",
                                         "\xF0\x9F\x98\x80",
                                         "ab cd\nef"};
    Scene scene = MakeScene(NULL);
    muiNodeId node = AddText(&scene, s_nullNode, "one two\nthree, four's 5.5\r\nsix");
    uint64_t key = muiNode_GetHostKey(scene.context, node);
    const muiTextBlockId block = {(uint32_t)key, (uint32_t)(key >> 32)};
    uint32_t state = 7;
    bool same = true;
    for (int step = 0; step < 3000 && same; step++)
    {
        const char* text = NULL;
        size_t length = 0;
        CHECK(muiTextBlock_GetText(scene.service, block, &text, &length) == mui_success, "text");
        state = state * 1103515245u + 12345u;
        uint32_t start = (uint32_t)((state >> 8) % (length + 1));
        uint32_t end = start + (uint32_t)((state >> 20) % 4);
        end = end > length ? (uint32_t)length : end;
        while (start > 0 && ((unsigned char)text[start] & 0xC0) == 0x80)
        {
            start--;
        }
        while (end < length && ((unsigned char)text[end] & 0xC0) == 0x80)
        {
            end++;
        }
        const char* piece = length > 300 ? "" : pieces[(state >> 4) % 17];
        CHECK(muiTextBlock_Replace(scene.service, block, start, end, piece, strlen(piece)) ==
                  mui_success,
              "an edit");
        if (step % 3 != 1)
        {
            CHECK(muiTextBlock_GetText(scene.service, block, &text, &length) == mui_success,
                  "text");
            same = SameWords(&scene, node, key, text, length);
        }
    }
    CHECK(same, "words kept through every edit as found afresh");
    FreeScene(&scene);
    const muiRect all = {0.0f, 0.0f, 1e6f, 1e6f};
    muiAccessContent content;
    // Each allocation of the first read after an edit fails in turn, in a
    // service of its own: a later one reads within the room kept.
    bool wordless = false;
    bool found = true;
    for (int failAt = 1; failAt <= 12; failAt++)
    {
        FailingAllocator failing = {0, 0};
        scene = MakeScene(&failing);
        node = AddText(&scene, s_nullNode, "ab cd\nef gh");
        key = muiNode_GetHostKey(scene.context, node);
        const muiTextBlockId failed = {(uint32_t)key, (uint32_t)(key >> 32)};
        CHECK(muiReadAccessText(&scene.host, node, key, &all, &content) &&
                  content.marks.wordCount == 4,
              "four words");
        CHECK(muiTextBlock_Replace(scene.service, failed, 2, 2, "x", 1) == mui_success &&
                  muiTextBlock_Replace(scene.service, failed, 2, 3, "", 0) == mui_success,
              "an edit");
        failing.allocations = 0;
        failing.failAt = failAt;
        wordless = wordless || (muiReadAccessText(&scene.host, node, key, &all, &content) &&
                                content.marks.wordCount == 0);
        failing.failAt = 0;
        found = found && SameWords(&scene, node, key, "ab cd\nef gh", 11);
        FreeScene(&scene);
    }
    CHECK(wordless && found, "no words when memory runs out, found whole the next time");
    // A text read with no words keeps none, nor room for any: an edit
    // that leaves it without words, and one that adds one, follow.
    scene = MakeScene(NULL);
    node = AddText(&scene, s_nullNode, "- ");
    key = muiNode_GetHostKey(scene.context, node);
    const muiTextBlockId bare = {(uint32_t)key, (uint32_t)(key >> 32)};
    CHECK(muiReadAccessText(&scene.host, node, key, &all, &content) && content.marks.wordCount == 0,
          "no words");
    CHECK(muiTextBlock_Replace(scene.service, bare, 0, 1, ".", 1) == mui_success &&
              SameWords(&scene, node, key, ". ", 2),
          "still no words after an edit");
    CHECK(muiTextBlock_Replace(scene.service, bare, 2, 2, "ab", 2) == mui_success &&
              SameWords(&scene, node, key, ". ab", 4),
          "a word added after none");
    FreeScene(&scene);
}

// Text in a box sized by its content, in a row 100 wide: the box is as
// wide as the text where that fits, as the row where the text wraps, and
// as its longest word where that is wider, and it grows and shrinks with
// edits that make the text wrap or fit again. Its own line breaks wrap
// nothing.
static void TestWrappedWidth(void)
{
    static const struct
    {
        const char* text;
        float width;
        float height;
        const char* what;
    } texts[] = {
        {"ab cd", 50.0f, 10.0f, "one line"},
        {"aaaa bbbb cccc", 100.0f, 20.0f, "wrapped"},
        {"aaaa\nbbb", 40.0f, 20.0f, "two paragraphs that fit"},
        {"aaaa\nbbbb cccc dddd", 100.0f, 30.0f, "one that fits and one that wraps"},
        {"aaaa\nbbbb cccc", 90.0f, 20.0f, "both fit again"},
        {"aaaaaaaaaaaa bb", 120.0f, 20.0f, "a word wider than the row"},
        {"aaaaaaaaaaaa", 120.0f, 10.0f, "that word alone"},
        {"aaaaaaaaaaaa bb cccccccc", 120.0f, 20.0f, "the lines of that word's width"},
        {"aaaa bbbbb ", 100.0f, 10.0f, "a space that hangs wraps nothing"},
    };
    Scene scene = MakeScene(NULL);
    muiTextBlockId block = {0, 0};
    muiTextBlockDef def = muiDefaultTextBlockDef();
    CHECK(muiCreateTextBlock(scene.service, &def, &block) == mui_success, "block");
    // Read for its style alone: the block is measured by its key.
    muiNodeId node = AddText(&scene, s_nullNode, "");
    for (size_t i = 0; i < sizeof texts / sizeof texts[0]; i++)
    {
        CHECK(muiTextBlock_SetText(scene.service, block, texts[i].text, strlen(texts[i].text)) ==
                  mui_success,
              "a text");
        muiSize size = muiMeasureText(&scene.host, node, muiTextBlock_GetKey(block),
                                      (muiMeasureAxis){100.0f, mui_measureAtMost},
                                      (muiMeasureAxis){0.0f, mui_measureMaxContent});
        CHECK(SameSize(size, texts[i].width, texts[i].height), texts[i].what);
    }
    FreeScene(&scene);
}

// A text with a word longer than the maximum width of its own: the box is
// cut to that, and as high as the three lines the text has there, not the
// two it has at the word's width.
static void TestLongWordInItsMaximum(void)
{
    Scene scene = MakeScene(NULL);
    muiNodeId text = AddText(&scene, s_nullNode, "aaaaaaaaaaaa bb cccccccc");
    muiLayoutStyle layout = muiDefaultLayoutStyle();
    layout.sizing.maxWidth = (muiDimension){0.0f, 100.0f, mui_dimensionValue};
    CHECK(muiNode_SetLayoutValues(scene.context, text, &layout,
                                  MUI_PROPERTY_BIT(mui_propertyMaxWidth)) == mui_success,
          "its maximum");
    Layout(&scene, text, 600.0f);
    muiRect box = muiNode_GetRect(scene.context, text);
    CHECK(box.width == 100.0f && box.height == 30.0f, "three lines in 100");
    CHECK(Paint(&scene, text).commandCount == 3, "as many as are drawn");
    FreeScene(&scene);
}

// muiMeasureText, never asked with both axes exact, as layout.h promises.
static muiSize MeasureAsked(void* user, muiNodeId nodeId, uint64_t hostKey, muiMeasureAxis width,
                            muiMeasureAxis height)
{
    CHECK(width.mode != mui_measureExact || height.mode != mui_measureExact,
          "a size that is decided is not asked");
    return muiMeasureText(user, nodeId, hostKey, width, height);
}

// Random texts of words of 1 to 15 letters, each with or without a
// minimum and a maximum width of its own, as the root and in a column or a
// row that wraps or not and stretches it or not: each box is as wide as
// CSS sizes it from the text's narrowest and widest, and as high as the
// lines the text has at that width, however long a word is.
static void TestBoxesHoldTheirLines(void)
{
    Scene scene = MakeScene(NULL);
    muiTextBlockId block = {0, 0};
    muiTextBlockDef blockDef = muiDefaultTextBlockDef();
    CHECK(muiCreateTextBlock(scene.service, &blockDef, &block) == mui_success, "block");
    const uint64_t key = muiTextBlock_GetKey(block);
    muiNodeDef def = muiDefaultNodeDef();
    muiNodeId root = s_nullNode;
    CHECK(muiCreateNode(scene.context, &def, &root) == mui_success, "a root");
    muiNodeId inner = AddKey(&scene, root, key);
    muiNodeId alone = AddKey(&scene, s_nullNode, key);
    uint32_t state = 0x9E3779B9u;
    bool same = true;
    for (uint32_t run = 0; run < 4000 && same; run++)
    {
        char text[128];
        size_t length = 0;
        for (uint32_t words = 1 + Random(&state) % 6; words > 0; words--)
        {
            for (uint32_t letters = 1 + Random(&state) % 15; letters > 0; letters--)
            {
                text[length++] = 'a';
            }
            text[length++] = words > 1 ? ' ' : '\0';
        }
        CHECK(muiTextBlock_SetText(scene.service, block, text, length - 1) == mui_success, "text");
        uint32_t pick = Random(&state);
        bool isRoot = pick % 5 == 0;
        bool row = !isRoot && pick / 5 % 2 == 0;
        bool stretched = !isRoot && !row && pick / 10 % 2 == 0;
        bool wraps = pick / 160 % 3 == 0;
        float space = (float)(40 + 10 * (Random(&state) % 20));
        bool floored = pick / 20 % 4 == 0;
        bool capped = pick / 80 % 2 == 0;
        float least = floored ? (float)(10 * (Random(&state) % 16)) : 0.0f;
        float most = capped ? (float)(10 + 10 * (Random(&state) % 20)) : INFINITY;
        muiLayoutStyle style = muiDefaultLayoutStyle();
        style.container.direction = row ? mui_flexRow : mui_flexColumn;
        style.container.wrap = wraps ? mui_wrapWrap : mui_wrapNone;
        style.container.alignItems = stretched ? mui_alignStretch : mui_alignStart;
        style.sizing.width = (muiDimension){0.0f, space, mui_dimensionValue};
        CHECK(muiNode_SetLayoutValues(scene.context, root, &style,
                                      MUI_PROPERTY_BIT(mui_propertyFlexDirection) |
                                          MUI_PROPERTY_BIT(mui_propertyFlexWrap) |
                                          MUI_PROPERTY_BIT(mui_propertyAlignItems) |
                                          MUI_PROPERTY_BIT(mui_propertyWidth)) == mui_success,
              "the root's style");
        muiNodeId node = isRoot ? alone : inner;
        style = muiDefaultLayoutStyle();
        if (floored)
        {
            style.sizing.minWidth = (muiDimension){0.0f, least, mui_dimensionValue};
        }
        if (capped)
        {
            style.sizing.maxWidth = (muiDimension){0.0f, most, mui_dimensionValue};
        }
        CHECK(muiNode_SetLayoutValues(scene.context, node, &style,
                                      MUI_PROPERTY_BIT(mui_propertyMinWidth) |
                                          MUI_PROPERTY_BIT(mui_propertyMaxWidth)) == mui_success &&
                  muiNode_MarkContentChanged(scene.context, node) == mui_success,
              "the text's");
        const muiLayoutInput input = {space, 1000.0f, MeasureAsked, &scene.host,
                                      0,     NULL,    {0, 0, 0, 0}};
        CHECK(muiNode_ComputeLayout(scene.context, isRoot ? alone : root, &input) == mui_success,
              "layout");
        float narrowest = Measure(&scene, node, mui_measureMinContent, 0.0f).width;
        float widest = Measure(&scene, node, mui_measureMaxContent, 0.0f).width;
        // A row's item shrinks to its narrowest, or to a minimum given; a
        // stretched one is as wide as the column, or, where the column
        // wraps, as its line, which a long word makes wider than that.
        float fitted = row && floored ? space : fmaxf(narrowest, space);
        float line = wraps ? fmaxf(fminf(fitted, most), space) : space;
        float width = stretched ? line : fminf(widest, fitted);
        width = fmaxf(fminf(width, most), least);
        muiRect box = muiNode_GetRect(scene.context, node);
        float height = Measure(&scene, node, mui_measureExact, width).height;
        same = box.width == width && box.height == height;
        if (!same)
        {
            printf("run %u: \"%s\" in %g, %s%s%s, within %g and %g: %g by %g, not %g by %g\n", run,
                   text, (double)space,
                   isRoot ? "the root"
                   : row  ? "a row"
                          : "a column",
                   stretched ? ", stretched" : "", wraps ? ", wrapping" : "", (double)least,
                   (double)most, (double)box.width, (double)box.height, (double)width,
                   (double)height);
        }
    }
    CHECK(same, "as wide as CSS has it, and as high as its lines");
    FreeScene(&scene);
}

// A centered paragraph in a box sized by it, in a column 100 wide that does
// not stretch it: the box is as wide as the column, and each line is
// centered in that, as browsers show it. The box was once 90 wide, as its
// first line, and the lines began at 0 and 25.
static void TestCenteredInItsBox(void)
{
    Scene scene = MakeScene(NULL);
    muiNodeDef def = muiDefaultNodeDef();
    muiNodeId column = s_nullNode;
    CHECK(muiCreateNode(scene.context, &def, &column) == mui_success, "a column");
    muiLayoutStyle layout = muiDefaultLayoutStyle();
    layout.container.direction = mui_flexColumn;
    layout.container.alignItems = mui_alignStart;
    layout.sizing.width = (muiDimension){0.0f, 100.0f, mui_dimensionValue};
    CHECK(muiNode_SetLayoutValues(scene.context, column, &layout,
                                  MUI_PROPERTY_BIT(mui_propertyFlexDirection) |
                                      MUI_PROPERTY_BIT(mui_propertyAlignItems) |
                                      MUI_PROPERTY_BIT(mui_propertyWidth)) == mui_success,
          "its style");
    muiNodeId text = AddText(&scene, column, "aaaa bbbb cccc");
    muiTextStyle style = muiDefaultTextStyle();
    style.align = mui_textAlignCenter;
    SetText(&scene, text, style, ALIGN);
    Layout(&scene, column, 1000.0f);
    muiRect box = muiNode_GetRect(scene.context, text);
    CHECK(box.width == 100.0f && box.height == 20.0f, "as wide as the column, two lines");
    muiDrawList list = Paint(&scene, column);
    CHECK(list.commandCount == 2 && list.glyphCount > 9 && list.glyphs[0].x == 5.0f &&
              list.glyphs[list.commands[1].glyphRun.firstGlyph].x == 30.0f,
          "each line centered in the box");
    FreeScene(&scene);
}

static void TestMeasuring(void)
{
    Scene scene = MakeScene(NULL);
    muiNodeId node = AddText(&scene, s_nullNode, "ab cd");
    Layout(&scene, node, 1000.0f);
    CHECK(SameSize(Measure(&scene, node, mui_measureMaxContent, 0.0f), 50.0f, 10.0f),
          "max-content: one line of five ems");
    CHECK(SameSize(Measure(&scene, node, mui_measureMinContent, 0.0f), 20.0f, 20.0f),
          "min-content: a line a word, the space hanging");
    CHECK(SameSize(Measure(&scene, node, mui_measureAtMost, 35.0f), 35.0f, 20.0f),
          "wrapped at 35, as wide as that");
    CHECK(SameSize(Measure(&scene, node, mui_measureAtMost, 50.0f), 50.0f, 10.0f), "fits at 50");
    CHECK(SameSize(Measure(&scene, node, mui_measureExact, 35.0f), 35.0f, 20.0f),
          "an exact width is the width");
    CHECK(SameSize(Measure(&scene, node, mui_measureAtMost, 5.0f), 20.0f, 20.0f),
          "a word wider than the line overflows");
    muiTextStyle style = muiDefaultTextStyle();
    style.wrap = mui_textNoWrap;
    SetText(&scene, node, style, WRAP);
    Layout(&scene, node, 1000.0f);
    CHECK(SameSize(Measure(&scene, node, mui_measureAtMost, 35.0f), 50.0f, 10.0f), "no wrapping");
    style.letterSpacing = (muiDimension){0.0f, 2.0f, mui_dimensionValue};
    style.lineHeight = (muiDimension){1.5f, 0.0f, mui_dimensionValue};
    SetText(&scene, node, style, SPACING | LINE);
    Layout(&scene, node, 1000.0f);
    CHECK(SameSize(Measure(&scene, node, mui_measureMaxContent, 0.0f), 60.0f, 15.0f),
          "spacing after each of five clusters; 1.5 lines");
    muiDestroyContext(scene.context);
    muiDestroyTextService(scene.service);
}

// Changing wrapping alone lays the text out again, though the automatic
// line height stays the same.
static void TestWrapChanged(void)
{
    Scene scene = MakeScene(NULL);
    muiNodeId node = AddText(&scene, s_nullNode, "ab cd");
    Layout(&scene, node, 35.0f);
    CHECK(muiNode_GetRect(scene.context, node).height == 20.0f, "wrapped at 35, two lines");
    muiTextStyle style = muiDefaultTextStyle();
    style.wrap = mui_textNoWrap;
    SetText(&scene, node, style, WRAP);
    Layout(&scene, node, 35.0f);
    CHECK(muiNode_GetRect(scene.context, node).height == 10.0f, "not wrapped, one line");
    muiDestroyContext(scene.context);
    muiDestroyTextService(scene.service);
}

// Invalid input against a live service counts one misuse each, its
// atlases' and its editing's included; a NULL service, a stale id and a
// query taking the service as const count nothing.
static void TestMisuse(void)
{
    Scene scene = MakeScene(NULL);
    muiTextService* service = scene.service;
    CHECK(muiTextService_GetMisuse(service) == 0 && muiTextService_GetMisuse(NULL) == 0,
          "none yet");
    muiTextBlockId block = {0, 0};
    CHECK(muiCreateTextBlock(service, &(muiTextBlockDef){0}, &block) == mui_errorInvalid &&
              muiTextService_GetMisuse(service) == 1,
          "a def without its cookie");
    CHECK(muiCreateTextBlock(NULL, &(muiTextBlockDef){0}, &block) == mui_errorInvalid &&
              muiTextService_GetMisuse(service) == 1,
          "no service: nowhere to count");
    const muiTextBlockDef def = muiDefaultTextBlockDef();
    CHECK(muiCreateTextBlock(service, &def, &block) == mui_success, "a block");
    const muiTextSelection all = {0, {0, mui_affinityDownstream}};
    CHECK(muiTextBlock_Select(service, block, all) == mui_errorState &&
              muiTextService_GetMisuse(service) == 1,
          "selecting in a block not editing: a state, no misuse");
    const uint64_t zero = 0;
    CHECK(muiTextService_SetFallbackFonts(service, &zero, 1) == mui_errorInvalid &&
              muiTextService_GetMisuse(service) == 2,
          "a fallback that names nothing");
    muiGlyphAtlas* atlas = NULL;
    const muiGlyphAtlasDef atlasDef = muiDefaultGlyphAtlasDef();
    muiAtlasGlyph glyph = {0};
    const muiLinearColor black = {0.0f, 0.0f, 0.0f, 1.0f};
    CHECK(muiCreateGlyphAtlas(service, &atlasDef, &atlas) == mui_success &&
              muiGlyphAtlas_GetColorGlyph(atlas, 0, 1, 10.0f, 0.0f, 0.0f, 0, black, &glyph) ==
                  mui_errorUnsupported &&
              muiTextService_GetMisuse(service) == 2,
          "a colour glyph from a one-channel atlas, unsupported and no misuse");
    CHECK(muiGlyphAtlas_GetGlyph(atlas, 0, 1, 1.0f / 128.0f, 0.0f, 0.0f, &glyph) ==
                  mui_errorLimit &&
              muiTextService_GetMisuse(service) == 3,
          "a size past the floor, counted on its service");
    muiDestroyGlyphAtlas(atlas);
    CHECK(muiDestroyTextBlock(service, block) == mui_success &&
              muiDestroyTextBlock(service, block) == mui_errorStale &&
              muiTextService_GetMisuse(service) == 3,
          "a stale id is no misuse");
    CHECK(muiFont_GetMetrics(service, scene.font, NULL) == mui_errorInvalid &&
              muiTextService_GetMisuse(service) == 3,
          "a const query counts nothing");
    FreeScene(&scene);
}

static void TestLineBreaksInText(void)
{
    Scene scene = MakeScene(NULL);
    const struct
    {
        const char* text;
        float width;
        float lines;
    } cases[] = {
        {"", 0.0f, 0.0f},
        {"a\nbc", 20.0f, 2.0f},
        {"a\n", 10.0f, 2.0f},
        {"a\r\nb", 10.0f, 2.0f},
        {" ", 0.0f, 1.0f},
        {"a  ", 10.0f, 1.0f},
        {"a\xE2\x80\xA8z", 10.0f, 2.0f},
        {"a\t\t", 10.0f, 1.0f},
        {"a\xC2\x85"
         "b",
         10.0f, 2.0f},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++)
    {
        muiNodeId node = AddText(&scene, s_nullNode, cases[i].text);
        Layout(&scene, node, 1000.0f);
        muiSize size = Measure(&scene, node, mui_measureMaxContent, 0.0f);
        CHECK(SameSize(size, cases[i].width, cases[i].lines * 10.0f), cases[i].text);
    }
    FreeScene(&scene);
}

static void TestPainting(void)
{
    Scene scene = MakeScene(NULL);
    muiNodeId root = AddText(&scene, s_nullNode, "ab c");
    muiLayoutStyle layout = muiDefaultLayoutStyle();
    layout.sizing.width = (muiDimension){0.0f, 25.0f, mui_dimensionValue};
    CHECK(muiNode_SetLayoutValues(scene.context, root, &layout,
                                  MUI_PROPERTY_BIT(mui_propertyWidth)) == mui_success,
          "width");
    Layout(&scene, root, 1000.0f);
    muiDrawList list = Paint(&scene, root);
    CHECK(list.commandCount == 2 && list.glyphCount == 3,
          "two lines, three glyphs: the hanging space draws nothing");
    const muiDrawGlyphRun* first = &list.commands[0].glyphRun;
    const muiDrawGlyphRun* second = &list.commands[1].glyphRun;
    CHECK(first->font == muiFont_GetKey(scene.font) && first->size == 10.0f &&
              first->originY == 8.0f && second->originY == 18.0f,
          "the default font's key; baselines 0.8 em into each line");
    CHECK(first->glyphCount == 2 && list.glyphs[0].id == GLYPH_A && list.glyphs[1].x == 10.0f,
          "the first line");
    CHECK(second->glyphCount == 1 && list.glyphs[2].id == GLYPH_C && list.glyphs[2].x == 0.0f,
          "the second line");

    muiTextStyle style = muiDefaultTextStyle();
    style.align = mui_textAlignEnd;
    SetText(&scene, root, style, ALIGN);
    Layout(&scene, root, 1000.0f);
    list = Paint(&scene, root);
    CHECK(list.glyphs[0].x == 5.0f && list.glyphs[2].x == 15.0f,
          "end alignment, the space hanging");
    style.align = mui_textAlignCenter;
    SetText(&scene, root, style, ALIGN);
    Layout(&scene, root, 1000.0f);
    list = Paint(&scene, root);
    CHECK(list.glyphs[0].x == 2.5f && list.glyphs[2].x == 7.5f, "centered");

    // Right to left, start alignment is to the right; the latin text in
    // it keeps its order.
    layout.textDirection = mui_inlineRightToLeft;
    CHECK(muiNode_SetLayoutValues(scene.context, root, &layout,
                                  MUI_PROPERTY_BIT(mui_propertyTextDirection)) == mui_success,
          "right to left");
    style.align = mui_textAlignStart;
    SetText(&scene, root, style, ALIGN);
    Layout(&scene, root, 1000.0f);
    list = Paint(&scene, root);
    CHECK(list.glyphs[0].id == GLYPH_A && list.glyphs[0].x == 5.0f && list.glyphs[2].x == 15.0f,
          "start is the right");
    FreeScene(&scene);
}

// Lines of "a" at size 10, each 10 tall, in a scroll container 50 tall,
// scrolled down by scroll; the list painted.
static muiDrawList PaintScrolled(Scene* scene, uint32_t lines, float scroll, float scale)
{
    static char text[2 * 128];
    uint32_t length = 0;
    for (uint32_t i = 0; i < lines; i++)
    {
        text[length++] = 'a';
        text[length++] = '\n';
    }
    text[length - 1] = '\0';
    muiNodeDef def = muiDefaultNodeDef();
    muiNodeId root = s_nullNode;
    CHECK(muiCreateNode(scene->context, &def, &root) == mui_success, "root");
    muiLayoutStyle layout = muiDefaultLayoutStyle();
    layout.sizing.width = (muiDimension){0.0f, 100.0f, mui_dimensionValue};
    layout.sizing.height = (muiDimension){0.0f, 50.0f, mui_dimensionValue};
    layout.scrollAxes = mui_scrollVertical;
    CHECK(muiNode_SetLayoutValues(scene->context, root, &layout,
                                  MUI_PROPERTY_BIT(mui_propertyWidth) |
                                      MUI_PROPERTY_BIT(mui_propertyHeight) |
                                      MUI_PROPERTY_BIT(mui_propertyScrollAxes)) == mui_success,
          "a scroll container");
    muiNodeId node = AddText(scene, root, text);
    muiLayoutStyle item = muiDefaultLayoutStyle();
    item.item.alignSelf = mui_alignStart;
    CHECK(muiNode_SetLayoutValues(scene->context, node, &item,
                                  MUI_PROPERTY_BIT(mui_propertyAlignSelf)) == mui_success,
          "its full height");
    muiVisualStyle visual = muiDefaultVisualStyle();
    visual.scale = (muiLocalScale){scale, 1.0f, 0.0f, 0.0f};
    CHECK(muiNode_SetVisualValues(scene->context, node, &visual,
                                  MUI_PROPERTY_BIT(mui_propertyScaleX)) == mui_success,
          "scaled");
    Layout(scene, root, 1000.0f);
    CHECK(muiNode_SetScroll(scene->context, root, 0.0f, scroll) == mui_success, "scrolled");
    return Paint(scene, root);
}

// Whether a list's runs, one a line, are lines first up to end in order.
static bool PaintsLines(const muiDrawList* list, uint32_t first, uint32_t end)
{
    bool in = list->commandCount == end - first;
    for (uint32_t i = 0; in && i < list->commandCount; i++)
    {
        in = list->commands[i].kind == mui_drawGlyphRun &&
             list->commands[i].glyphRun.originY == (float)(first + i) * 10.0f + 8.0f;
    }
    return in;
}

// A paragraph of many lines paints those that can be seen and one more
// each way; one of few paints them all.
static void TestPaintingWhatIsSeen(void)
{
    Scene scene = MakeScene(NULL);
    muiDrawList list = PaintScrolled(&scene, 100, 0.0f, 1.0f);
    CHECK(PaintsLines(&list, 0, 7), "lines 0 to 5 meet the port, and line 6");
    FreeScene(&scene);
    scene = MakeScene(NULL);
    list = PaintScrolled(&scene, 100, 200.0f, 1.0f);
    CHECK(PaintsLines(&list, 18, 27), "lines 19 to 25 meet it scrolled 200, and one each way");
    FreeScene(&scene);
    scene = MakeScene(NULL);
    list = PaintScrolled(&scene, 100, 950.0f, 1.0f);
    CHECK(PaintsLines(&list, 93, 100), "at the end, lines 94 to 99 and one before");
    FreeScene(&scene);
    scene = MakeScene(NULL);
    list = PaintScrolled(&scene, 64, 200.0f, 1.0f);
    CHECK(PaintsLines(&list, 0, 64), "64 lines are painted whole");
    FreeScene(&scene);
    scene = MakeScene(NULL);
    list = PaintScrolled(&scene, 100, 0.0f, 0.0f);
    CHECK(list.commandCount == 0, "none when nothing can be seen");
    FreeScene(&scene);
}

// Kept lines follow the line scale: a block measured again after its
// size or spacing changes measures as one given them first.
static void TestKeptLines(void)
{
    Scene scene = MakeScene(NULL);
    const char* text = "aaaa bbbb cccc\ndddd";
    muiNodeId kept = AddText(&scene, s_nullNode, text);
    // Laid out at the width measured, so the width alone breaks nothing
    // again.
    Layout(&scene, kept, 100.0f);
    muiSize before = Measure(&scene, kept, mui_measureAtMost, 100.0f);
    CHECK(SameSize(before, 100.0f, 30.0f), "two words, then one, then the last paragraph");
    muiTextStyle style = muiDefaultTextStyle();
    style.size = (muiDimension){0.0f, 20.0f, mui_dimensionValue};
    SetText(&scene, kept, style, SIZE);
    Layout(&scene, kept, 100.0f);
    muiNodeId fresh = AddText(&scene, s_nullNode, text);
    SetText(&scene, fresh, style, SIZE);
    Layout(&scene, fresh, 1000.0f);
    muiSize after = Measure(&scene, kept, mui_measureAtMost, 100.0f);
    muiSize first = Measure(&scene, fresh, mui_measureAtMost, 100.0f);
    CHECK(SameSize(after, 100.0f, 80.0f) && SameSize(after, first.width, first.height),
          "a word a line at size 20, as a block given it first");
    style.letterSpacing = (muiDimension){0.0f, 5.0f, mui_dimensionValue};
    SetText(&scene, kept, style, SIZE | SPACING);
    SetText(&scene, fresh, style, SIZE | SPACING);
    Layout(&scene, kept, 100.0f);
    after = Measure(&scene, kept, mui_measureMaxContent, 0.0f);
    first = Measure(&scene, fresh, mui_measureMaxContent, 0.0f);
    CHECK(after.width == first.width && after.width > 280.0f, "spacing as given first");
    FreeScene(&scene);
}

static void TestLineHeightSpacingAndSlack(void)
{
    Scene scene = MakeScene(NULL);
    muiNodeId node = AddText(&scene, s_nullNode, "ab");
    muiTextStyle style = muiDefaultTextStyle();
    style.lineHeight = (muiDimension){1.5f, 0.0f, mui_dimensionValue};
    style.letterSpacing = (muiDimension){0.0f, 2.0f, mui_dimensionValue};
    SetText(&scene, node, style, LINE | SPACING);
    Layout(&scene, node, 1000.0f);
    muiDrawList list = Paint(&scene, node);
    // Half of 5 units of leading above the ascent: 10.5, snapped to 11.
    CHECK(list.commandCount == 1 && list.commands[0].glyphRun.originY == 11.0f,
          "the baseline under half the leading");
    CHECK(list.glyphs[1].x == 12.0f, "spacing after the first cluster");
    // A width a little under the measured one, as layout may give back,
    // keeps the line whole.
    muiNodeId words = AddText(&scene, s_nullNode, "a b");
    muiLayoutStyle layout = muiDefaultLayoutStyle();
    layout.sizing.width = (muiDimension){0.0f, 29.999f, mui_dimensionValue};
    CHECK(muiNode_SetLayoutValues(scene.context, words, &layout,
                                  MUI_PROPERTY_BIT(mui_propertyWidth)) == mui_success,
          "narrower by a thousandth");
    Layout(&scene, words, 1000.0f);
    CHECK(Paint(&scene, words).commandCount == 1, "one line still");
    FreeScene(&scene);
}

static void TestBidiOrder(void)
{
    Scene scene = MakeScene(NULL);
    // RIGHT-TO-LEFT OVERRIDE: the letters display right to left, and the
    // control itself draws nothing.
    muiNodeId node = AddText(&scene, s_nullNode,
                             "\xE2\x80\xAE"
                             "abc");
    Layout(&scene, node, 1000.0f);
    muiDrawList list = Paint(&scene, node);
    CHECK(list.glyphCount == 3 && list.glyphs[0].id == GLYPH_C && list.glyphs[1].id == GLYPH_B &&
              list.glyphs[2].id == GLYPH_A && list.glyphs[2].x == 20.0f,
          "c b a, left to right");
    // The same block shaped again for another direction: the final
    // exclamation mark takes the paragraph's, so it moves to the left.
    muiNodeId mark = AddText(&scene, s_nullNode, "ab!");
    Layout(&scene, mark, 1000.0f);
    list = Paint(&scene, mark);
    uint32_t exclamation = list.glyphs[2].id;
    CHECK(list.glyphs[0].id == GLYPH_A, "left to right: a b !");
    muiLayoutStyle direction = muiDefaultLayoutStyle();
    direction.textDirection = mui_inlineRightToLeft;
    CHECK(muiNode_SetLayoutValues(scene.context, mark, &direction,
                                  MUI_PROPERTY_BIT(mui_propertyTextDirection)) == mui_success,
          "right to left");
    Layout(&scene, mark, 1000.0f);
    list = Paint(&scene, mark);
    CHECK(list.glyphCount == 3 && list.glyphs[0].id == exclamation && list.glyphs[1].id == GLYPH_A,
          "right to left: ! a b");
    // A node takes its direction from its ancestors.
    muiNodeId parent = AddText(&scene, s_nullNode, "");
    muiNodeId child = AddText(&scene, parent, "ab");
    muiLayoutStyle layout = muiDefaultLayoutStyle();
    layout.textDirection = mui_inlineRightToLeft;
    CHECK(!muiNode_IsRightToLeft(scene.context, child) &&
              muiNode_SetLayoutValues(scene.context, parent, &layout,
                                      MUI_PROPERTY_BIT(mui_propertyTextDirection)) == mui_success &&
              muiNode_IsRightToLeft(scene.context, child) && !muiNode_IsRightToLeft(NULL, child) &&
              !muiNode_IsRightToLeft(scene.context, s_nullNode),
          "direction from an ancestor");
    FreeScene(&scene);
}

static void TestFontsAndChanges(void)
{
    Scene scene = MakeScene(NULL);
    muiNodeId node = AddText(&scene, s_nullNode, "abc");
    Layout(&scene, node, 1000.0f);
    CHECK(SameSize(Measure(&scene, node, mui_measureMaxContent, 0.0f), 30.0f, 10.0f), "abc");
    // A changed text measures anew once the node is told.
    muiTextBlockId block = {(uint32_t)muiNode_GetHostKey(scene.context, node),
                            (uint32_t)(muiNode_GetHostKey(scene.context, node) >> 32)};
    CHECK(muiTextBlock_SetText(scene.service, block, "abcd", 4) == mui_success &&
              muiNode_MarkContentChanged(scene.context, node) == mui_success,
          "new text");
    Layout(&scene, node, 1000.0f);
    CHECK(muiNode_GetRect(scene.context, node).width == 40.0f, "laid out anew");
    // A font key that names no font, or no default font, lays out nothing.
    muiTextStyle style = muiDefaultTextStyle();
    style.font = 12345;
    SetText(&scene, node, style, FONT);
    Layout(&scene, node, 1000.0f);
    CHECK(SameSize(Measure(&scene, node, mui_measureMaxContent, 0.0f), 0.0f, 0.0f) &&
              Paint(&scene, node).commandCount == 0,
          "no such font");
    style.font = 0;
    SetText(&scene, node, style, FONT);
    CHECK(muiTextService_SetDefaultFont(scene.service, (muiFontId){0, 0}) == mui_success, "none");
    Layout(&scene, node, 1000.0f);
    CHECK(SameSize(Measure(&scene, node, mui_measureMaxContent, 0.0f), 0.0f, 0.0f),
          "no default font");
    CHECK(SameSize(muiMeasureText(&scene.host, node, 99,
                                  (muiMeasureAxis){0.0f, mui_measureMaxContent},
                                  (muiMeasureAxis){0.0f, mui_measureMaxContent}),
                   0.0f, 0.0f) &&
              SameSize(muiMeasureText(NULL, node, 99, (muiMeasureAxis){0.0f, mui_measureMaxContent},
                                      (muiMeasureAxis){0.0f, mui_measureMaxContent}),
                       0.0f, 0.0f),
          "a key that names no block, and no host");
    FreeScene(&scene);
}

static void TestRealShaping(void)
{
    // Liberation Sans kerns A and V, and has a line gap; at its units per
    // em (2048) a unit of size is a unit of the font.
    Scene scene = MakeScene(NULL);
    muiFontDef def = muiDefaultFontDef();
    def.data = s_liberationSans;
    def.size = sizeof s_liberationSans;
    def.dataMode = mui_fontDataBorrow;
    muiFontId font = {0, 0};
    muiFontMetrics metrics;
    CHECK(muiCreateFont(scene.service, &def, &font) == mui_success &&
              muiFont_GetMetrics(scene.service, font, &metrics) == mui_success &&
              metrics.lineGap > 0.0f,
          "Liberation Sans, with a line gap");
    muiNodeId node = AddText(&scene, s_nullNode, "AV");
    muiTextStyle style = muiDefaultTextStyle();
    style.font = muiFont_GetKey(font);
    style.size = (muiDimension){0.0f, 2048.0f, mui_dimensionValue};
    SetText(&scene, node, style, FONT | SIZE);
    Layout(&scene, node, 100000.0f);
    muiSize size = Measure(&scene, node, mui_measureMaxContent, 0.0f);
    float content = (metrics.ascent + metrics.descent) * 2048.0f;
    CHECK(size.width == 1214.0f + 1366.0f, "A kerned against V: 1366 less 152");
    CHECK(size.height == content + metrics.lineGap * 2048.0f, "the line gap in the line height");
    FreeScene(&scene);
}

// The break test font, at its units per em (1000) so a unit of size is
// a unit of the font: A, V and x 600 wide, a hyphen 300 less 200 before
// V, and a space and x one ligature 850 wide.
static muiNodeId AddBreakTest(Scene* scene, const char* text)
{
    muiFontDef def = muiDefaultFontDef();
    def.data = s_breakTest;
    def.size = sizeof s_breakTest;
    def.dataMode = mui_fontDataBorrow;
    muiFontId font = {0, 0};
    CHECK(muiCreateFont(scene->service, &def, &font) == mui_success, "the break test font");
    muiNodeId node = AddText(scene, s_nullNode, text);
    muiTextStyle style = muiDefaultTextStyle();
    style.font = muiFont_GetKey(font);
    style.size = (muiDimension){0.0f, 1000.0f, mui_dimensionValue};
    SetText(scene, node, style, FONT | SIZE);
    return node;
}

static void SetWidth(Scene* scene, muiNodeId node, float width)
{
    muiLayoutStyle layout = muiDefaultLayoutStyle();
    layout.sizing.width = (muiDimension){0.0f, width, mui_dimensionValue};
    CHECK(muiNode_SetLayoutValues(scene->context, node, &layout,
                                  MUI_PROPERTY_BIT(mui_propertyWidth)) == mui_success,
          "width");
}

static void TestUnsafeBreaks(void)
{
    Scene scene = MakeScene(NULL);
    // Kerning across a break: the hyphen ending a line is not kerned
    // against the V that starts the next.
    muiNodeId kerned = AddBreakTest(&scene, "A-V");
    Layout(&scene, kerned, 100000.0f);
    CHECK(SameSize(Measure(&scene, kerned, mui_measureMaxContent, 0.0f), 1300.0f, 1000.0f),
          "kerned on one line");
    CHECK(SameSize(Measure(&scene, kerned, mui_measureAtMost, 1000.0f), 1000.0f, 2000.0f),
          "broken after the hyphen");
    muiTextStyle style = muiDefaultTextStyle();
    style.align = mui_textAlignEnd;
    SetText(&scene, kerned, style, ALIGN);
    SetWidth(&scene, kerned, 1000.0f);
    Layout(&scene, kerned, 100000.0f);
    muiDrawList list = Paint(&scene, kerned);
    CHECK(list.commandCount == 2 && list.glyphCount == 3 && list.glyphs[0].x == 100.0f &&
              list.glyphs[1].x == 700.0f && list.glyphs[2].x == 400.0f,
          "aligned by the widths of the lines as broken");

    // A ligature across a break: the x after the break is drawn.
    muiNodeId ligature = AddBreakTest(&scene, "A x");
    Layout(&scene, ligature, 100000.0f);
    CHECK(SameSize(Measure(&scene, ligature, mui_measureMaxContent, 0.0f), 1450.0f, 1000.0f),
          "the space and x as one glyph");
    SetWidth(&scene, ligature, 1000.0f);
    Layout(&scene, ligature, 100000.0f);
    list = Paint(&scene, ligature);
    CHECK(list.commandCount == 2 && list.glyphCount == 2 && list.glyphs[1].id == 5 &&
              list.commands[1].glyphRun.originY == 1800.0f,
          "x alone on the second line");
    CHECK(SameSize(Measure(&scene, ligature, mui_measureAtMost, 1000.0f), 1000.0f, 2000.0f),
          "two lines");

    // A line shaped alone in pieces: an override to right to left, its
    // end, then the space and x across the break.
    muiNodeId pieces = AddBreakTest(&scene, "\xE2\x80\xAE"
                                            "AV"
                                            "\xE2\x80\xAC"
                                            " x");
    SetWidth(&scene, pieces, 1300.0f);
    Layout(&scene, pieces, 100000.0f);
    list = Paint(&scene, pieces);
    CHECK(list.commandCount == 2 && list.glyphCount == 3 && list.glyphs[0].id == 4 &&
              list.glyphs[1].id == 3 && list.glyphs[1].x == 600.0f && list.glyphs[2].id == 5,
          "V A, then x: each piece shaped once");
    FreeScene(&scene);
}

static void TestBaselines(void)
{
    Scene scene = MakeScene(NULL);
    muiNodeDef def = muiDefaultNodeDef();
    muiNodeId row = s_nullNode;
    CHECK(muiCreateNode(scene.context, &def, &row) == mui_success, "row");
    muiLayoutStyle layout = muiDefaultLayoutStyle();
    layout.container.alignItems = mui_alignBaseline;
    CHECK(muiNode_SetLayoutValues(scene.context, row, &layout,
                                  MUI_PROPERTY_BIT(mui_propertyAlignItems)) == mui_success,
          "aligned by baseline");
    // Ahem's ascent is 0.8 of its size: baselines 8 and 3 + 16 down.
    muiNodeId small = AddText(&scene, row, "ab");
    muiNodeId large = AddText(&scene, row, "ab");
    muiNodeId empty = AddText(&scene, row, "");
    muiTextStyle style = muiDefaultTextStyle();
    style.size = (muiDimension){0.0f, 20.0f, mui_dimensionValue};
    SetText(&scene, large, style, SIZE);
    layout.padding.top = 3.0f;
    CHECK(muiNode_SetLayoutValues(scene.context, large, &layout,
                                  MUI_PROPERTY_BIT(mui_propertyPaddingTop)) == mui_success,
          "padding");
    CHECK(muiMeasureTextBaseline(&scene.host, small, muiNode_GetHostKey(scene.context, small), 0.0f,
                                 0.0f) == 8.0f &&
              isnan(muiMeasureTextBaseline(&scene.host, empty,
                                           muiNode_GetHostKey(scene.context, empty), 0.0f, 0.0f)),
          "first baselines");
    const muiLayoutInput input = {
        500.0f, 1000.0f, muiMeasureText, &scene.host, 0, muiMeasureTextBaseline, {0, 0, 0, 0}};
    CHECK(muiNode_ComputeLayout(scene.context, row, &input) == mui_success, "layout");
    // Empty text has no baseline, so its box's bottom is one.
    muiRect rects[3] = {muiNode_GetRect(scene.context, small),
                        muiNode_GetRect(scene.context, large),
                        muiNode_GetRect(scene.context, empty)};
    CHECK(rects[0].y == 11.0f && rects[1].y == 0.0f && rects[2].y == 19.0f &&
              muiNode_GetRect(scene.context, row).height == 23.0f,
          "baselines line up, the row as tall as the deepest");
    FreeScene(&scene);
}

// Lays out and paints a node whose service's memory may run out: each
// answers mui_errorCapacity when the service counted a failure in it.
static void LayOutAndPaint(Scene* scene, muiNodeId node, float width)
{
    const muiLayoutInput layout = {width, 1000.0f, muiMeasureText, &scene->host,
                                   0,     NULL,    {0, 0, 0, 0}};
    uint64_t failures = muiTextService_GetLayoutFailureCount(scene->service);
    muiResult laid = muiNode_ComputeLayout(scene->context, node, &layout);
    bool failed = muiTextService_GetLayoutFailureCount(scene->service) != failures;
    CHECK(laid == (failed ? mui_errorCapacity : mui_success), "layout");
    const muiDrawInput input = {1, 1.0f, muiPaintText, &scene->host};
    failures = muiTextService_GetLayoutFailureCount(scene->service);
    muiResult painted = muiNode_BuildDrawList(scene->context, node, &input);
    failed = muiTextService_GetLayoutFailureCount(scene->service) != failures;
    CHECK(painted == (failed ? mui_errorCapacity : mui_success), "paint");
}

static void TestMemoryRunningOut(void)
{
    // Each allocation of shaping and painting fails in turn: the service
    // counts it, layout or the build that met it answers
    // mui_errorCapacity, and nothing leaks (the sanitizers check).
    for (int failAt = 1; failAt < 40; failAt++)
    {
        FailingAllocator failing = {0, 0};
        Scene scene = MakeScene(&failing);
        muiNodeId node = AddText(&scene, s_nullNode,
                                 "ab cd\xE2\x80\xAE"
                                 "ef");
        failing = (FailingAllocator){0, failAt};
        LayOutAndPaint(&scene, node, 1000.0f);
        bool failed = failing.allocations >= failAt;
        CHECK(failed == (muiTextService_GetLayoutFailureCount(scene.service) != 0), "counted");
        FreeScene(&scene);
    }
    // And lines shaped alone, at an unsafe break.
    for (int failAt = 1; failAt < 30; failAt++)
    {
        FailingAllocator failing = {0, 0};
        Scene scene = MakeScene(&failing);
        muiNodeId node = AddBreakTest(&scene, "A x A-V");
        SetWidth(&scene, node, 1000.0f);
        failing = (FailingAllocator){0, failAt};
        LayOutAndPaint(&scene, node, 100000.0f);
        bool failed = failing.allocations >= failAt;
        CHECK(failed == (muiTextService_GetLayoutFailureCount(scene.service) != 0), "counted");
        FreeScene(&scene);
    }
    // Setting text keeps the old one when memory runs out.
    FailingAllocator failing = {0, 0};
    Scene scene = MakeScene(&failing);
    muiTextBlockId block = {0, 0};
    muiTextBlockDef blockDef = muiDefaultTextBlockDef();
    blockDef.text = "ab";
    blockDef.length = 2;
    CHECK(muiCreateTextBlock(scene.service, &blockDef, &block) == mui_success, "block");
    failing = (FailingAllocator){0, 1};
    blockDef.text = "x";
    blockDef.length = 1;
    CHECK(muiTextBlock_SetText(scene.service, block, "abcd", 4) == mui_errorCapacity &&
              muiCreateTextBlock(scene.service, &blockDef, &block) == mui_success,
          "refused, then fine");
    FreeScene(&scene);
}

int main(void)
{
    TestBlocksAndKeys();
    TestAccessText();
    TestKeptWords();
    TestMeasuring();
    TestWrappedWidth();
    TestCenteredInItsBox();
    TestLongWordInItsMaximum();
    TestBoxesHoldTheirLines();
    TestWrapChanged();
    TestMisuse();
    TestLineBreaksInText();
    TestPainting();
    TestPaintingWhatIsSeen();
    TestKeptLines();
    TestLineHeightSpacingAndSlack();
    TestBidiOrder();
    TestFontsAndChanges();
    TestRealShaping();
    TestUnsafeBreaks();
    TestBaselines();
    TestMemoryRunningOut();
    return s_failures == 0 ? 0 : 1;
}
