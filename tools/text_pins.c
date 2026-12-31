// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// Writes what the text component makes of fonts and texts, one line for
// each result, so that tools/compare_text_pins.py can compare two builds.
// It uses the public API alone, so it compiles against older releases.
//
//     text_pins images FONT...         every glyph's image, as a hash
//     text_pins covers TEXT... -- FONT...   which fonts have which texts
//     text_pins words TEXT FONT        a text's words and paragraphs, laid out

#include "maul-ui/context.h"
#include "maul-ui/draw.h"
#include "maul-ui/font.h"
#include "maul-ui/glyph_image.h"
#include "maul-ui/layout.h"
#include "maul-ui/node.h"
#include "maul-ui/text.h"
#include "maul-ui/text_block.h"
#include "maul-ui/text_style.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum
{
    // The most glyphs of a font drawn, spread over it.
    GLYPHS_DRAWN = 400,
    // The bytes of a text tried to see whether a font has it.
    TRIED = 1500
};

static unsigned char s_pixels[1 << 22];

typedef struct File
{
    char* data;
    size_t size;
} File;

typedef struct Scene
{
    muiTextService* service;
    muiContext* context;
    muiTextHost host;
    muiTextBlockId block;
    muiNodeId node;
} Scene;

static void Need(muiResult status, const char* what)
{
    if (status != mui_success)
    {
        fprintf(stderr, "text_pins: %s: status %d\n", what, (int)status);
        exit(1);
    }
}

static File ReadFile(const char* path)
{
    File file = {NULL, 0};
    FILE* stream = fopen(path, "rb");
    long size = -1;
    if (stream != NULL && fseek(stream, 0, SEEK_END) == 0)
    {
        size = ftell(stream);
        rewind(stream);
    }
    file.data = size > 0 ? malloc((size_t)size) : NULL;
    if (file.data == NULL || fread(file.data, 1, (size_t)size, stream) != (size_t)size)
    {
        fprintf(stderr, "text_pins: cannot read %s\n", path);
        exit(1);
    }
    fclose(stream);
    file.size = (size_t)size;
    return file;
}

// The first face of a file; the null id for one the library refuses.
static muiFontId MakeFont(muiTextService* service, const File* file)
{
    muiFontDef def = muiDefaultFontDef();
    def.data = file->data;
    def.size = file->size;
    def.dataMode = mui_fontDataBorrow;
    muiFontId font = {0, 0};
    return muiCreateFont(service, &def, &font) == mui_success ? font : (muiFontId){0, 0};
}

static muiTextService* MakeService(void)
{
    muiTextServiceDef def = muiDefaultTextServiceDef();
    muiTextService* service = NULL;
    Need(muiCreateTextService(&def, &service), "service");
    return service;
}

// FNV-1a.
static uint64_t HashOf(const unsigned char* bytes, size_t count)
{
    uint64_t hash = 14695981039346656037u;
    for (size_t i = 0; i < count; i++)
    {
        hash = (hash ^ bytes[i]) * 1099511628211u;
    }
    return hash;
}

static void WriteImages(const char* path)
{
    File file = ReadFile(path);
    muiTextService* service = MakeService();
    muiFontId font = MakeFont(service, &file);
    muiFontMetrics metrics = {0};
    if (muiFont_IsValid(service, font))
    {
        Need(muiFont_GetMetrics(service, font, &metrics), "metrics");
    }
    uint32_t step = (metrics.glyphCount + GLYPHS_DRAWN - 1) / GLYPHS_DRAWN;
    // A quarter of a pixel off at the size of text, on the grid above it.
    static const float s_sizes[3] = {13.0f, 32.0f, 96.0f};
    for (int size = 0; size < 3; size++)
    {
        for (uint32_t glyph = 0; glyph < metrics.glyphCount; glyph += step)
        {
            muiGlyphImage image = {0, 0, 0, 0};
            muiResult status = muiTextService_RenderGlyph(service, muiFont_GetKey(font), glyph,
                                                          s_sizes[size], size == 0 ? 0.25f : 0.0f,
                                                          &image, s_pixels, sizeof s_pixels);
            size_t bytes = status == mui_success ? (size_t)image.width * image.height : 0;
            printf("%s\t%u at %g\t%d %d %d %u %u %016llx\n", path, glyph, (double)s_sizes[size],
                   (int)status, image.left, image.top, image.width, image.height,
                   (unsigned long long)HashOf(s_pixels, bytes));
        }
    }
    muiDestroyTextService(service);
    free(file.data);
}

static Scene MakeScene(void)
{
    Scene scene = {.service = MakeService()};
    muiContextDef context = muiDefaultContextDef();
    Need(muiCreateContext(&context, &scene.context), "context");
    scene.host = (muiTextHost){scene.service, scene.context};
    muiTextBlockDef block = muiDefaultTextBlockDef();
    block.text = "";
    Need(muiCreateTextBlock(scene.service, &block, &scene.block), "block");
    muiNodeDef node = muiDefaultNodeDef();
    node.hostKey = muiTextBlock_GetKey(scene.block);
    Need(muiCreateNode(scene.context, &node, &scene.node), "node");
    muiLayoutStyle layout = muiDefaultLayoutStyle();
    layout.content = mui_contentHost;
    Need(muiNode_SetLayoutValues(scene.context, scene.node, &layout,
                                 MUI_PROPERTY_BIT(mui_propertyContent)),
         "content");
    return scene;
}

static void SetFont(Scene* scene, muiFontId font)
{
    muiTextStyle style = muiDefaultTextStyle();
    style.font = muiFont_GetKey(font);
    style.size = (muiDimension){0.0f, 100.0f, mui_dimensionValue};
    Need(muiNode_SetTextValues(scene->context, scene->node, &style,
                               MUI_PROPERTY_BIT(mui_propertyFont) |
                                   MUI_PROPERTY_BIT(mui_propertyFontSize)),
         "style");
}

// Lays out a text on one line and paints it.
static muiDrawList Paint(Scene* scene, const char* text, size_t length)
{
    Need(muiTextBlock_SetText(scene->service, scene->block, text, length), "text");
    Need(muiNode_MarkContentChanged(scene->context, scene->node), "changed");
    const muiLayoutInput input = {1e6f, 1e6f, muiMeasureText, &scene->host, 0, NULL, {0, 0, 0, 0}};
    Need(muiNode_ComputeLayout(scene->context, scene->node, &input), "layout");
    const muiDrawInput draw = {1, 1.0f, muiPaintText, &scene->host};
    Need(muiNode_BuildDrawList(scene->context, scene->node, &draw), "paint");
    muiDrawList list;
    Need(muiContext_GetDrawList(scene->context, &list), "list");
    return list;
}

// Whether a font has nearly every character of a text's beginning: a
// glyph 0 stands for one it lacks.
static bool Covers(Scene* scene, const File* text)
{
    size_t length = text->size < TRIED ? text->size : TRIED;
    while (length < text->size && text->data[length] != '\n')
    {
        length++;
    }
    muiDrawList list = Paint(scene, text->data, length);
    uint32_t missing = 0;
    for (uint32_t i = 0; i < list.glyphCount; i++)
    {
        missing += list.glyphs[i].id == 0 ? 1u : 0u;
    }
    return list.glyphCount != 0 && missing * 50 <= list.glyphCount;
}

static void WriteCovers(char** texts, int textCount, const char* path)
{
    File file = ReadFile(path);
    Scene scene = MakeScene();
    muiFontId font = MakeFont(scene.service, &file);
    if (muiFont_IsValid(scene.service, font))
    {
        SetFont(&scene, font);
        for (int i = 0; i < textCount; i++)
        {
            File text = ReadFile(texts[i]);
            if (Covers(&scene, &text))
            {
                printf("%s\t%s\n", texts[i], path);
            }
            free(text.data);
        }
    }
    muiDestroyContext(scene.context);
    muiDestroyTextService(scene.service);
    free(file.data);
}

static void WritePiece(Scene* scene, const char* kind, const char* text, size_t length)
{
    muiDrawList list = Paint(scene, text, length);
    printf("%s\t%.*s\t", kind, (int)length, text);
    for (uint32_t i = 0; i < list.commandCount; i++)
    {
        const muiDrawGlyphRun* run = &list.commands[i].glyphRun;
        for (uint32_t g = run->firstGlyph; g < run->firstGlyph + run->glyphCount; g++)
        {
            printf("%u:%.9g:%.9g ", list.glyphs[g].id, (double)(run->originX + list.glyphs[g].x),
                   (double)(run->originY + list.glyphs[g].y));
        }
    }
    putchar('\n');
}

// Each paragraph whole, then each of its words with the spaces beside it,
// which a word's shape can depend on.
static void WriteWords(const char* textPath, const char* fontPath)
{
    File file = ReadFile(fontPath);
    File text = ReadFile(textPath);
    Scene scene = MakeScene();
    muiFontId font = MakeFont(scene.service, &file);
    // A font this build refuses gives no lines, which the comparison tells.
    bool valid = muiFont_IsValid(scene.service, font);
    if (valid)
    {
        SetFont(&scene, font);
    }
    for (size_t start = valid ? 0 : text.size; start < text.size;)
    {
        size_t end = start;
        while (end < text.size && text.data[end] != '\n')
        {
            end++;
        }
        WritePiece(&scene, "paragraph", text.data + start, end - start);
        for (size_t word = start; word < end;)
        {
            size_t after = word;
            while (after < end && text.data[after] != ' ')
            {
                after++;
            }
            size_t from = word > start ? word - 1 : word;
            size_t to = after < end ? after + 1 : after;
            WritePiece(&scene, "word", text.data + from, to - from);
            word = after + 1;
        }
        start = end + 1;
    }
    muiDestroyContext(scene.context);
    muiDestroyTextService(scene.service);
    free(text.data);
    free(file.data);
}

int main(int argc, char** argv)
{
    const char* what = argc > 2 ? argv[1] : "";
    if (strcmp(what, "images") == 0)
    {
        for (int i = 2; i < argc; i++)
        {
            WriteImages(argv[i]);
        }
        return 0;
    }
    if (strcmp(what, "words") == 0 && argc == 4)
    {
        WriteWords(argv[2], argv[3]);
        return 0;
    }
    int split = 2;
    while (split < argc && strcmp(argv[split], "--") != 0)
    {
        split++;
    }
    if (strcmp(what, "covers") == 0 && split < argc)
    {
        for (int i = split + 1; i < argc; i++)
        {
            WriteCovers(argv + 2, split - 2, argv[i]);
        }
        return 0;
    }
    fprintf(stderr,
            "usage: text_pins images FONT... | covers TEXT... -- FONT... | words TEXT FONT\n");
    return 2;
}
