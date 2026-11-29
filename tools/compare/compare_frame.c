// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// A whole frame against Clay, Dear ImGui and RmlUi: the dashboard of
// frame_scene.h laid out and turned into what a renderer draws. Maul UI
// and Clay are here; Dear ImGui and RmlUi, which are C++, are in
// compare_frame_rivals.cpp.
//
// - Maul UI: muiNode_ComputeLayout and muiNode_BuildDrawList, with its
//   text shaped and placed as glyph runs.
// - Clay: its frame, declared and laid out whole, into render commands.
//   Its text commands are strings, which a renderer has still to turn
//   into glyphs; it measures text by a table of Liberation Sans's
//   advances, without kerning, as a host gives it.
// - Dear ImGui: its frame, a window a panel, into its draw lists of
//   vertices, with its glyphs from its own atlas.
// - RmlUi: the dashboard as a document of RML and RCSS, updated and
//   rendered into geometry a render interface would draw, with its
//   FreeType font engine on the FreeType Maul UI builds.
//
// The retained libraries, Maul UI and RmlUi, are timed on three steps:
// build (make the dashboard, draw its first frame, free it), static
// (draw a frame with nothing changed) and change (50 rows get a new
// value and fill, then a frame). Clay and Dear ImGui have one, frame,
// which is their cost whatever changed.
//
// check draws the dashboard once in each library and counts what each
// drew: every label in a text command, every glyph placed.

#include "compare.h"
#include "frame_scene.h"

#include "maul-ui/context.h"
#include "maul-ui/draw.h"
#include "maul-ui/font.h"
#include "maul-ui/layout.h"
#include "maul-ui/node.h"
#include "maul-ui/style.h"
#include "maul-ui/text.h"
#include "maul-ui/text_block.h"
#include "maul-ui/text_style.h"
#include "maul-ui/visual.h"

#define CLAY_IMPLEMENTATION
#include "clay.h"

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "imstb_truetype.h"

#include <stdlib.h>

// Dear ImGui and RmlUi (compare_frame_rivals.cpp).
void* ImguiMake(void);
void ImguiStep(void* state, int index);
void ImguiDestroy(void* state);
bool ImguiCheck(int32_t glyphs);
void* RmlMakeBuilt(void);
void* RmlMakeEmpty(void);
void RmlStepBuild(void* state, int index);
void RmlStepStatic(void* state, int index);
void RmlStepChange(void* state, int index);
void RmlDestroy(void* state);
bool RmlCheck(int32_t glyphs);

static void* ReadFile(const char* name, size_t* sizeOut)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", COMPARE_FONT_DIR, name);
    FILE* file = fopen(path, "rb");
    if (file == NULL)
    {
        return NULL;
    }
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, 0, SEEK_SET);
    void* data = malloc((size_t)size);
    if (data == NULL || fread(data, 1, (size_t)size, file) != (size_t)size)
    {
        free(data);
        fclose(file);
        return NULL;
    }
    fclose(file);
    *sizeOut = (size_t)size;
    return data;
}

static void Must(muiResult result, const char* what)
{
    if (result != mui_success)
    {
        fprintf(stderr, "%s failed: %s\n", what, muiGetResultName(result));
        exit(1);
    }
}

// Maul UI -------------------------------------------------------------

typedef struct Maul
{
    Dashboard dashboard;
    void* font;
    muiTextService* service;
    muiContext* context;
    muiTextHost host;
    muiNodeId root;
    muiTextBlockId titleBlocks[PANELS];
    muiTextBlockId labelBlocks[ITEMS];
    muiTextBlockId valueBlocks[ITEMS];
    muiNodeId values[ITEMS];
    muiNodeId fills[ITEMS];
} Maul;

static muiDimension Length(float value)
{
    return (muiDimension){0.0f, value, mui_dimensionValue};
}

static muiNodeId Add(Maul* maul, muiNodeId parent, const muiLayoutStyle* style,
                     muiPropertyMask mask, uint64_t hostKey)
{
    muiNodeDef def = muiDefaultNodeDef();
    def.hostKey = hostKey;
    muiNodeId node = {0, 0};
    Must(muiCreateNode(maul->context, &def, &node), "node");
    Must(muiNode_SetLayoutValues(maul->context, node, style, mask), "layout");
    if (parent.index1 != 0)
    {
        Must(muiNode_InsertChild(maul->context, parent, node, (muiNodeId){0, 0}), "insert");
    }
    return node;
}

static void Paint(Maul* maul, muiNodeId node, muiColor color)
{
    muiVisualStyle visual = muiDefaultVisualStyle();
    visual.background = color;
    Must(muiNode_SetVisualValues(maul->context, node, &visual,
                                 MUI_PROPERTY_BIT(mui_propertyBackground)),
         "background");
}

static muiNodeId AddText(Maul* maul, muiNodeId parent, const char* text, muiTextBlockId* block)
{
    muiTextBlockDef def = muiDefaultTextBlockDef();
    def.text = text;
    def.length = strlen(text);
    Must(muiCreateTextBlock(maul->service, &def, block), "block");
    muiLayoutStyle style = muiDefaultLayoutStyle();
    style.content = mui_contentHost;
    return Add(maul, parent, &style, MUI_PROPERTY_BIT(mui_propertyContent),
               muiTextBlock_GetKey(*block));
}

static void SetFill(Maul* maul, int32_t item)
{
    muiLayoutStyle style = muiDefaultLayoutStyle();
    style.sizing.width = (muiDimension){maul->dashboard.fills[item], 0.0f, mui_dimensionValue};
    Must(muiNode_SetLayoutValues(maul->context, maul->fills[item], &style,
                                 MUI_PROPERTY_BIT(mui_propertyWidth)),
         "fill");
}

static void MaulBuild(Maul* maul)
{
    const Dashboard* dashboard = &maul->dashboard;
    muiLayoutStyle style = muiDefaultLayoutStyle();
    style.sizing.width = Length((float)FRAME_WIDTH);
    style.container.direction = mui_flexColumn;
    style.container.alignItems = mui_alignStart;
    style.container.rowGap = 8.0f;
    style.padding = (muiEdges){8.0f, 8.0f, 8.0f, 8.0f};
    maul->root = Add(
        maul, (muiNodeId){0, 0}, &style,
        MUI_PROPERTY_BIT(mui_propertyWidth) | MUI_PROPERTY_BIT(mui_propertyFlexDirection) |
            MUI_PROPERTY_BIT(mui_propertyAlignItems) | MUI_PROPERTY_BIT(mui_propertyRowGap) |
            MUI_PROPERTY_BIT(mui_propertyPaddingStart) | MUI_PROPERTY_BIT(mui_propertyPaddingEnd) |
            MUI_PROPERTY_BIT(mui_propertyPaddingTop) | MUI_PROPERTY_BIT(mui_propertyPaddingBottom),
        0);
    muiTextStyle text = muiDefaultTextStyle();
    text.size = Length((float)FONT_SIZE);
    Must(muiNode_SetTextValues(maul->context, maul->root, &text,
                               MUI_PROPERTY_BIT(mui_propertyFontSize)),
         "size");
    for (int line = 0; line < PANEL_LINES; ++line)
    {
        style = muiDefaultLayoutStyle();
        style.container.alignItems = mui_alignStart;
        style.container.columnGap = 8.0f;
        muiNodeId panels = Add(
            maul, maul->root, &style,
            MUI_PROPERTY_BIT(mui_propertyAlignItems) | MUI_PROPERTY_BIT(mui_propertyColumnGap), 0);
        for (int column = 0; column < PANEL_COLUMNS; ++column)
        {
            int p = line * PANEL_COLUMNS + column;
            style = muiDefaultLayoutStyle();
            style.sizing.width = Length((float)PANEL_WIDTH);
            style.container.direction = mui_flexColumn;
            style.container.rowGap = 4.0f;
            style.padding = (muiEdges){8.0f, 8.0f, 8.0f, 8.0f};
            muiNodeId panel = Add(maul, panels, &style,
                                  MUI_PROPERTY_BIT(mui_propertyWidth) |
                                      MUI_PROPERTY_BIT(mui_propertyFlexDirection) |
                                      MUI_PROPERTY_BIT(mui_propertyRowGap) |
                                      MUI_PROPERTY_BIT(mui_propertyPaddingStart) |
                                      MUI_PROPERTY_BIT(mui_propertyPaddingEnd) |
                                      MUI_PROPERTY_BIT(mui_propertyPaddingTop) |
                                      MUI_PROPERTY_BIT(mui_propertyPaddingBottom),
                                  0);
            Paint(maul, panel, (muiColor){0.1f, 0.1f, 0.12f, 0.8f});
            (void)AddText(maul, panel, dashboard->titles[p], &maul->titleBlocks[p]);
            for (int r = 0; r < PANEL_ROWS; ++r)
            {
                int32_t item = p * PANEL_ROWS + r;
                style = muiDefaultLayoutStyle();
                style.container.alignItems = mui_alignCenter;
                style.container.columnGap = 6.0f;
                muiNodeId row = Add(maul, panel, &style,
                                    MUI_PROPERTY_BIT(mui_propertyAlignItems) |
                                        MUI_PROPERTY_BIT(mui_propertyColumnGap),
                                    0);
                style = muiDefaultLayoutStyle();
                style.sizing.width = Length(16.0f);
                style.sizing.height = Length(16.0f);
                muiNodeId icon = Add(
                    maul, row, &style,
                    MUI_PROPERTY_BIT(mui_propertyWidth) | MUI_PROPERTY_BIT(mui_propertyHeight), 0);
                Paint(maul, icon, (muiColor){0.9f, 0.7f, 0.2f, 1.0f});
                (void)AddText(maul, row, dashboard->labels[item], &maul->labelBlocks[item]);
                style = muiDefaultLayoutStyle();
                style.item.grow = 1.0f;
                (void)Add(maul, row, &style, MUI_PROPERTY_BIT(mui_propertyGrow), 0);
                maul->values[item] =
                    AddText(maul, row, dashboard->values[item], &maul->valueBlocks[item]);
                style = muiDefaultLayoutStyle();
                style.sizing.width = Length(80.0f);
                style.sizing.height = Length(6.0f);
                muiNodeId track = Add(
                    maul, row, &style,
                    MUI_PROPERTY_BIT(mui_propertyWidth) | MUI_PROPERTY_BIT(mui_propertyHeight), 0);
                Paint(maul, track, (muiColor){0.2f, 0.2f, 0.2f, 1.0f});
                style = muiDefaultLayoutStyle();
                maul->fills[item] = Add(maul, track, &style, 0, 0);
                Paint(maul, maul->fills[item], (muiColor){0.3f, 0.8f, 0.3f, 1.0f});
                SetFill(maul, item);
            }
        }
    }
}

static void MaulFrame(Maul* maul)
{
    muiLayoutInput layout = {
        (float)FRAME_WIDTH, (float)FRAME_HEIGHT, muiMeasureText, &maul->host, 0, NULL,
        {0, 0, 0, 0}};
    Must(muiNode_ComputeLayout(maul->context, maul->root, &layout), "layout");
    const muiDrawInput draw = {1, 1.0f, muiPaintText, &maul->host};
    Must(muiNode_BuildDrawList(maul->context, maul->root, &draw), "draw");
}

static void MaulFree(Maul* maul)
{
    Must(muiDestroyNode(maul->context, maul->root), "destroy");
    for (int p = 0; p < PANELS; ++p)
    {
        Must(muiDestroyTextBlock(maul->service, maul->titleBlocks[p]), "title");
    }
    for (int i = 0; i < ITEMS; ++i)
    {
        Must(muiDestroyTextBlock(maul->service, maul->labelBlocks[i]), "label");
        Must(muiDestroyTextBlock(maul->service, maul->valueBlocks[i]), "value");
    }
}

static Maul* MaulMake(bool built)
{
    Maul* maul = calloc(1, sizeof(Maul));
    MakeDashboard(&maul->dashboard);
    size_t size = 0;
    maul->font = ReadFile("LiberationSans-Regular.ttf", &size);
    if (maul->font == NULL)
    {
        free(maul);
        return NULL;
    }
    muiTextServiceDef serviceDef = muiDefaultTextServiceDef();
    serviceDef.limits.textBlocks = 2 * ITEMS + PANELS;
    Must(muiCreateTextService(&serviceDef, &maul->service), "service");
    muiFontDef fontDef = muiDefaultFontDef();
    fontDef.data = maul->font;
    fontDef.size = size;
    fontDef.dataMode = mui_fontDataBorrow;
    muiFontId font = {0, 0};
    Must(muiCreateFont(maul->service, &fontDef, &font), "font");
    Must(muiTextService_SetDefaultFont(maul->service, font), "default font");
    muiContextDef def = muiDefaultContextDef();
    def.limits.nodes = 4096;
    def.limits.drawGlyphs = 32768;
    Must(muiCreateContext(&def, &maul->context), "context");
    maul->host = (muiTextHost){maul->service, maul->context};
    if (built)
    {
        MaulBuild(maul);
        MaulFrame(maul);
    }
    return maul;
}

static void MaulDestroy(void* state)
{
    Maul* maul = state;
    muiDestroyContext(maul->context);
    muiDestroyTextService(maul->service);
    free(maul->font);
    free(maul);
}

static void* MaulMakeBuilt(void)
{
    return MaulMake(true);
}

static void* MaulMakeEmpty(void)
{
    return MaulMake(false);
}

static void MaulStepBuild(void* state, int index)
{
    (void)index;
    Maul* maul = state;
    MaulBuild(maul);
    MaulFrame(maul);
    MaulFree(maul);
}

static void MaulStepStatic(void* state, int index)
{
    (void)index;
    MaulFrame(state);
}

static void MaulStepChange(void* state, int index)
{
    Maul* maul = state;
    ChangeDashboard(&maul->dashboard, index);
    for (int k = 0; k < CHANGES; ++k)
    {
        int32_t item = maul->dashboard.changed[k];
        const char* value = maul->dashboard.values[item];
        Must(muiTextBlock_SetText(maul->service, maul->valueBlocks[item], value, strlen(value)),
             "value");
        Must(muiNode_MarkContentChanged(maul->context, maul->values[item]), "changed");
        SetFill(maul, item);
    }
    MaulFrame(maul);
}

// Clay ----------------------------------------------------------------

typedef struct Clay
{
    Dashboard dashboard;
    Clay_Arena arena;
    // Liberation Sans's advances at size 14, by byte.
    float advances[128];
} Clay;

static Clay_Dimensions ClayMeasure(Clay_StringSlice text, Clay_TextElementConfig* config,
                                   void* user)
{
    (void)config;
    const Clay* clay = user;
    float width = 0.0f;
    for (int32_t i = 0; i < text.length; ++i)
    {
        width += clay->advances[(unsigned char)text.chars[i] & 127];
    }
    return (Clay_Dimensions){width, 16.0f};
}

static void ClayError(Clay_ErrorData error)
{
    fprintf(stderr, "clay: %.*s\n", (int)error.errorText.length, error.errorText.chars);
    exit(1);
}

static Clay_String ClayText(const char* text)
{
    return (Clay_String){
        .isStaticallyAllocated = false, .length = (int32_t)strlen(text), .chars = text};
}

static Clay_RenderCommandArray ClayFrame(Clay* clay)
{
    const Dashboard* dashboard = &clay->dashboard;
    Clay_TextElementConfig* text = NULL;
    Clay_BeginLayout();
    CLAY({.layout = {.sizing = {.width = CLAY_SIZING_FIXED((float)FRAME_WIDTH)},
                     .padding = CLAY_PADDING_ALL(8),
                     .childGap = 8,
                     .layoutDirection = CLAY_TOP_TO_BOTTOM}})
    {
        for (int line = 0; line < PANEL_LINES; ++line)
        {
            CLAY({.layout = {.childGap = 8}})
            {
                for (int column = 0; column < PANEL_COLUMNS; ++column)
                {
                    int p = line * PANEL_COLUMNS + column;
                    CLAY({.layout = {.sizing = {.width = CLAY_SIZING_FIXED((float)PANEL_WIDTH)},
                                     .padding = CLAY_PADDING_ALL(8),
                                     .childGap = 4,
                                     .layoutDirection = CLAY_TOP_TO_BOTTOM},
                          .backgroundColor = {26, 26, 31, 204}})
                    {
                        text = CLAY_TEXT_CONFIG({.textColor = {255, 255, 255, 255},
                                                 .fontSize = FONT_SIZE,
                                                 .wrapMode = CLAY_TEXT_WRAP_NONE});
                        CLAY_TEXT(ClayText(dashboard->titles[p]), text);
                        for (int r = 0; r < PANEL_ROWS; ++r)
                        {
                            int32_t item = p * PANEL_ROWS + r;
                            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)},
                                             .childGap = 6,
                                             .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}})
                            {
                                CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(16),
                                                            CLAY_SIZING_FIXED(16)}},
                                      .backgroundColor = {230, 179, 51, 255}})
                                {
                                }
                                CLAY_TEXT(ClayText(dashboard->labels[item]), text);
                                CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}}})
                                {
                                }
                                CLAY_TEXT(ClayText(dashboard->values[item]), text);
                                CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(80),
                                                            CLAY_SIZING_FIXED(6)}},
                                      .backgroundColor = {51, 51, 51, 255}})
                                {
                                    CLAY({.layout = {.sizing = {CLAY_SIZING_PERCENT(
                                                                    dashboard->fills[item]),
                                                                CLAY_SIZING_GROW(0)}},
                                          .backgroundColor = {77, 204, 77, 255}})
                                    {
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    return Clay_EndLayout();
}

static void* ClayMake(void)
{
    Clay* clay = calloc(1, sizeof(Clay));
    MakeDashboard(&clay->dashboard);
    size_t size = 0;
    unsigned char* font = ReadFile("LiberationSans-Regular.ttf", &size);
    stbtt_fontinfo info;
    if (font == NULL || !stbtt_InitFont(&info, font, 0))
    {
        free(font);
        free(clay);
        return NULL;
    }
    float scale = stbtt_ScaleForMappingEmToPixels(&info, (float)FONT_SIZE);
    for (int c = 32; c < 127; ++c)
    {
        int advance = 0;
        int bearing = 0;
        stbtt_GetCodepointHMetrics(&info, c, &advance, &bearing);
        clay->advances[c] = (float)advance * scale;
    }
    free(font);
    Clay_SetMaxElementCount(8192);
    uint32_t memory = Clay_MinMemorySize();
    clay->arena = Clay_CreateArenaWithCapacityAndMemory(memory, malloc(memory));
    Clay_Initialize(clay->arena, (Clay_Dimensions){(float)FRAME_WIDTH, (float)FRAME_HEIGHT},
                    (Clay_ErrorHandler){ClayError, NULL});
    Clay_SetMeasureTextFunction(ClayMeasure, clay);
    return clay;
}

static void ClayDestroy(void* state)
{
    Clay* clay = state;
    Clay_SetCurrentContext(NULL);
    free(clay->arena.memory);
    free(clay);
}

static void ClayStepFrame(void* state, int index)
{
    Clay* clay = state;
    ChangeDashboard(&clay->dashboard, index);
    ClayFrame(clay);
}

// Cases and check ------------------------------------------------------

static const CompareCase s_cases[] = {
    {"frame.dashboard.build.maul", MaulMakeEmpty, MaulStepBuild, MaulDestroy},
    {"frame.dashboard.static.maul", MaulMakeBuilt, MaulStepStatic, MaulDestroy},
    {"frame.dashboard.change.maul", MaulMakeBuilt, MaulStepChange, MaulDestroy},
    {"frame.dashboard.build.rmlui", RmlMakeEmpty, RmlStepBuild, RmlDestroy},
    {"frame.dashboard.static.rmlui", RmlMakeBuilt, RmlStepStatic, RmlDestroy},
    {"frame.dashboard.change.rmlui", RmlMakeBuilt, RmlStepChange, RmlDestroy},
    {"frame.dashboard.frame.clay", ClayMake, ClayStepFrame, ClayDestroy},
    {"frame.dashboard.frame.imgui", ImguiMake, ImguiStep, ImguiDestroy},
};

static bool Check(void)
{
    Dashboard dashboard;
    MakeDashboard(&dashboard);
    int32_t glyphs = DashboardGlyphs(&dashboard, false);
    int32_t placed = DashboardGlyphs(&dashboard, true);
    bool same = true;

    Maul* maul = MaulMake(true);
    muiDrawList list;
    Must(muiContext_GetDrawList(maul->context, &list), "list");
    printf("frame.dashboard maul: %u commands, %u glyphs of %d, spaces included\n",
           list.commandCount, list.glyphCount, (int)placed);
    same = list.glyphCount == (uint32_t)placed && same;
    MaulDestroy(maul);

    Clay* clay = ClayMake();
    Clay_RenderCommandArray commands = ClayFrame(clay);
    int32_t texts = 0;
    for (int32_t i = 0; i < commands.length; ++i)
    {
        texts += commands.internalArray[i].commandType == CLAY_RENDER_COMMAND_TYPE_TEXT ? 1 : 0;
    }
    printf("frame.dashboard clay: %d commands, %d texts of %d\n", (int)commands.length, (int)texts,
           2 * ITEMS + PANELS);
    same = texts == 2 * ITEMS + PANELS && same;
    ClayDestroy(clay);

    same = ImguiCheck(glyphs) && same;
    same = RmlCheck(glyphs) && same;
    printf("frame.dashboard: %s\n", same ? "every library drew every label" : "DIFFERENT");
    return same;
}

int main(int argc, char** argv)
{
    return CompareMain(argc, argv, s_cases, (int)(sizeof s_cases / sizeof s_cases[0]), Check);
}
