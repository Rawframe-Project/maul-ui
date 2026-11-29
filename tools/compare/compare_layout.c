// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// Layout against Yoga and Clay, on the same trees. A scene is a tree
// written once, in pre-order, and each library builds it its own way:
// Maul UI and Yoga as retained trees, Clay by declaring it again every
// frame, as an immediate-mode program does.
//
// - list: a column of 1,000 rows, each an icon, a label of measured text,
//   a spacer that grows and a badge, centered in the row (5,001 nodes).
// - deep: eight levels of three children, rows and columns in turn, each
//   sized by its content, leaves of fixed sizes (3,280 nodes).
// - wrap: 2,000 boxes of varied sizes in a row that wraps (2,001 nodes).
//   Clay has no wrapping, so it is Maul UI and Yoga alone.
//
// For the retained libraries, each scene has four steps: build (make the
// tree, lay it out, free it), resize (the root's width changes), edit
// (one label's text, or one leaf's width, changes) and static (nothing
// changes). Clay has one, frame: it declares and lays out the whole tree
// whatever changed, and that is its cost for each of the four.
//
// Text is measured by the same function in every library: 7 units a
// character, 16 tall. Yoga runs without rounding to its pixel grid and
// with the web's defaults, so that all three follow the same rules.
//
// check lays every scene out in each library, then resizes and edits it
// (the retained libraries incrementally, Clay by a new frame), and
// compares every node's rectangle in the root's space: the timings
// compare the same work only when they agree.

#include "compare.h"

#include "maul-ui/context.h"
#include "maul-ui/layout.h"
#include "maul-ui/node.h"
#include "maul-ui/style.h"

#include <yoga/Yoga.h>

#define CLAY_IMPLEMENTATION
#include "clay.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum
{
    MAX_NODES = 6000,
    ROWS = 1000,
    DEPTH = 8,
    BOXES = 2000,
    LETTERS = 8192
};

typedef uint8_t Align;

enum
{
    alignStart,
    alignCenter,
    alignStretch,
};

// One node of a scene: a container, or a leaf of fixed size or of text.
typedef struct Spec
{
    int32_t firstChild;
    int32_t nextSibling;
    int32_t lastChild;
    bool row;
    bool wrap;
    Align align;
    // Fixed sizes; 0 for automatic.
    float width;
    float height;
    float grow;
    float padding;
    float gap;
    // The characters of its text, 0 for none.
    int32_t text;
} Spec;

typedef struct Scene
{
    int32_t count;
    // The node the edit step changes: its text, or its width.
    int32_t edited;
    // The root's width as made, which resize steps leave and come back to.
    float width;
    bool clay;
    Spec nodes[MAX_NODES];
} Scene;

// The text every label shows a part of: a label's characters start at
// its own place, so that Clay, which caches a measure by the text's place
// and length, measures each label once, as each retained library does.
static const char s_letters[LETTERS] = {'x'};

static int32_t AddNode(Scene* scene, int32_t parent, Spec spec)
{
    int32_t index = scene->count++;
    spec.firstChild = -1;
    spec.nextSibling = -1;
    spec.lastChild = -1;
    scene->nodes[index] = spec;
    if (parent >= 0)
    {
        Spec* owner = &scene->nodes[parent];
        if (owner->lastChild < 0)
        {
            owner->firstChild = index;
        }
        else
        {
            scene->nodes[owner->lastChild].nextSibling = index;
        }
        owner->lastChild = index;
    }
    return index;
}

static void MakeList(Scene* scene)
{
    *scene = (Scene){.clay = true};
    int32_t root =
        AddNode(scene, -1, (Spec){.align = alignStretch, .width = 1280.0f, .height = 24.0f * ROWS});
    for (int32_t i = 0; i < ROWS; ++i)
    {
        int32_t row = AddNode(
            scene, root, (Spec){.row = true, .align = alignCenter, .padding = 4.0f, .gap = 6.0f});
        AddNode(scene, row, (Spec){.width = 16.0f, .height = 16.0f});
        int32_t label = AddNode(scene, row, (Spec){.text = 4 + (i * 7) % 20});
        if (i == ROWS / 2)
        {
            scene->edited = label;
        }
        AddNode(scene, row, (Spec){.grow = 1.0f});
        AddNode(scene, row, (Spec){.width = 40.0f, .height = 16.0f});
    }
    scene->width = scene->nodes[root].width;
}

static void AddLevel(Scene* scene, int32_t parent, int level, bool row)
{
    for (int i = 0; i < 3; ++i)
    {
        if (level == DEPTH - 1)
        {
            int32_t n = scene->count;
            AddNode(scene, parent,
                    (Spec){.width = (float)(6 + n % 7), .height = (float)(6 + n % 5)});
            continue;
        }
        int32_t node = AddNode(scene, parent, (Spec){.row = row, .padding = 2.0f, .gap = 2.0f});
        AddLevel(scene, node, level + 1, !row);
    }
}

static void MakeDeep(Scene* scene)
{
    *scene = (Scene){.clay = true};
    int32_t root = AddNode(
        scene, -1,
        (Spec){.row = true, .width = 4000.0f, .height = 4000.0f, .padding = 2.0f, .gap = 2.0f});
    AddLevel(scene, root, 1, false);
    scene->edited = scene->count - 1;
    scene->width = scene->nodes[root].width;
}

static void MakeWrap(Scene* scene)
{
    *scene = (Scene){.clay = false};
    int32_t root = AddNode(
        scene, -1,
        (Spec){.row = true, .wrap = true, .width = 1280.0f, .height = 8000.0f, .gap = 4.0f});
    for (int32_t i = 0; i < BOXES; ++i)
    {
        int32_t box = AddNode(
            scene, root,
            (Spec){.width = (float)(20 + (i * 37) % 90), .height = (float)(16 + (i * 13) % 24)});
        if (i == BOXES / 2)
        {
            scene->edited = box;
        }
    }
    scene->width = scene->nodes[root].width;
}

// The root's width and the edited node's text or width for a step's
// index: an even one gives the scene as made, an odd one the other.
static float RootWidth(const Scene* scene, int index)
{
    return scene->width - (index % 2 != 0 ? 80.0f : 0.0f);
}

static void Edit(Scene* scene, int index)
{
    Spec* edited = &scene->nodes[scene->edited];
    int32_t delta = index % 2 != 0 ? 3 : 0;
    if (edited->text > 0)
    {
        edited->text = (edited->text & ~3) + delta;
        edited->text = edited->text < 1 ? 1 : edited->text;
    }
    else
    {
        edited->width = floorf(edited->width / 4.0f) * 4.0f + (float)delta;
    }
}

static float TextWidth(int32_t characters)
{
    return (float)characters * 7.0f;
}

static void Fail(const char* what)
{
    fprintf(stderr, "%s failed\n", what);
    exit(1);
}

// Maul UI --------------------------------------------------------------

typedef struct Maul
{
    Scene scene;
    muiContext* context;
    muiNodeId ids[MAX_NODES];
} Maul;

static muiSize MaulMeasure(void* user, muiNodeId nodeId, uint64_t hostKey, muiMeasureAxis width,
                           muiMeasureAxis height)
{
    (void)nodeId;
    (void)width;
    (void)height;
    const Scene* scene = user;
    return (muiSize){TextWidth(scene->nodes[hostKey].text), 16.0f};
}

static muiDimension MaulLength(float value)
{
    return value > 0.0f ? (muiDimension){0.0f, value, mui_dimensionValue}
                        : (muiDimension){0.0f, 0.0f, mui_dimensionAuto};
}

static void MaulBuild(Maul* maul)
{
    const Scene* scene = &maul->scene;
    for (int32_t i = 0; i < scene->count; ++i)
    {
        const Spec* spec = &scene->nodes[i];
        muiNodeDef def = muiDefaultNodeDef();
        def.hostKey = (uint64_t)i;
        if (muiCreateNode(maul->context, &def, &maul->ids[i]) != mui_success)
        {
            Fail("muiCreateNode");
        }
        muiLayoutStyle style = muiDefaultLayoutStyle();
        style.sizing.width = MaulLength(spec->width);
        style.sizing.height = MaulLength(spec->height);
        style.container.direction = spec->row ? mui_flexRow : mui_flexColumn;
        style.container.wrap = spec->wrap ? mui_wrapWrap : mui_wrapNone;
        style.container.alignItems = spec->align == alignCenter    ? mui_alignCenter
                                     : spec->align == alignStretch ? mui_alignStretch
                                                                   : mui_alignStart;
        style.container.alignContent = mui_alignContentStart;
        style.container.rowGap = spec->gap;
        style.container.columnGap = spec->gap;
        style.item.grow = spec->grow;
        style.padding = (muiEdges){spec->padding, spec->padding, spec->padding, spec->padding};
        style.content = spec->text > 0 ? mui_contentHost : mui_contentNone;
        // The properties a scene writes, as a host writes those it uses.
        static const int written[] = {
            mui_propertyWidth,         mui_propertyHeight,     mui_propertyFlexDirection,
            mui_propertyFlexWrap,      mui_propertyAlignItems, mui_propertyAlignContent,
            mui_propertyRowGap,        mui_propertyColumnGap,  mui_propertyGrow,
            mui_propertyPaddingStart,  mui_propertyPaddingEnd, mui_propertyPaddingTop,
            mui_propertyPaddingBottom, mui_propertyContent,
        };
        muiPropertyMask mask = 0;
        for (size_t bit = 0; bit < sizeof written / sizeof written[0]; ++bit)
        {
            mask |= MUI_PROPERTY_BIT(written[bit]);
        }
        if (muiNode_SetLayoutValues(maul->context, maul->ids[i], &style, mask) != mui_success)
        {
            Fail("muiNode_SetLayoutValues");
        }
    }
    // Children are inserted after every node exists, each parent's in
    // order.
    for (int32_t i = 0; i < scene->count; ++i)
    {
        for (int32_t c = scene->nodes[i].firstChild; c >= 0; c = scene->nodes[c].nextSibling)
        {
            if (muiNode_InsertChild(maul->context, maul->ids[i], maul->ids[c], (muiNodeId){0, 0}) !=
                mui_success)
            {
                Fail("muiNode_InsertChild");
            }
        }
    }
}

static void MaulLayout(Maul* maul)
{
    muiLayoutInput input = {maul->scene.nodes[0].width,
                            maul->scene.nodes[0].height,
                            MaulMeasure,
                            &maul->scene,
                            0,
                            NULL,
                            {0, 0, 0, 0}};
    muiResult result = muiNode_ComputeLayout(maul->context, maul->ids[0], &input);
    if (result != mui_success)
    {
        Fail(muiGetResultName(result));
    }
}

static void MaulResize(Maul* maul, int index)
{
    maul->scene.nodes[0].width = RootWidth(&maul->scene, index);
    muiLayoutStyle style = muiDefaultLayoutStyle();
    style.sizing.width = MaulLength(maul->scene.nodes[0].width);
    if (muiNode_SetLayoutValues(maul->context, maul->ids[0], &style,
                                MUI_PROPERTY_BIT(mui_propertyWidth)) != mui_success)
    {
        Fail("resize");
    }
}

static void MaulEdit(Maul* maul, int index)
{
    Edit(&maul->scene, index);
    const Spec* edited = &maul->scene.nodes[maul->scene.edited];
    muiNodeId id = maul->ids[maul->scene.edited];
    if (edited->text > 0)
    {
        if (muiNode_MarkContentChanged(maul->context, id) != mui_success)
        {
            Fail("edit");
        }
        return;
    }
    muiLayoutStyle style = muiDefaultLayoutStyle();
    style.sizing.width = MaulLength(edited->width);
    if (muiNode_SetLayoutValues(maul->context, id, &style, MUI_PROPERTY_BIT(mui_propertyWidth)) !=
        mui_success)
    {
        Fail("edit");
    }
}

static Maul* MaulMake(void (*make)(Scene*), bool built)
{
    Maul* maul = calloc(1, sizeof(Maul));
    make(&maul->scene);
    muiContextDef def = muiDefaultContextDef();
    def.limits.nodes = MAX_NODES;
    if (muiCreateContext(&def, &maul->context) != mui_success)
    {
        free(maul);
        return NULL;
    }
    if (built)
    {
        MaulBuild(maul);
        MaulLayout(maul);
    }
    return maul;
}

static void MaulDestroy(void* state)
{
    Maul* maul = state;
    muiDestroyContext(maul->context);
    free(maul);
}

static void MaulStepBuild(void* state, int index)
{
    (void)index;
    Maul* maul = state;
    MaulBuild(maul);
    MaulLayout(maul);
    if (muiDestroyNode(maul->context, maul->ids[0]) != mui_success)
    {
        Fail("muiDestroyNode");
    }
}

static void MaulStepResize(void* state, int index)
{
    MaulResize(state, index);
    MaulLayout(state);
}

static void MaulStepEdit(void* state, int index)
{
    MaulEdit(state, index);
    MaulLayout(state);
}

static void MaulStepStatic(void* state, int index)
{
    (void)index;
    MaulLayout(state);
}

// Yoga -----------------------------------------------------------------

typedef struct Yoga
{
    Scene scene;
    YGConfigRef config;
    YGNodeRef nodes[MAX_NODES];
} Yoga;

static YGSize YogaMeasure(YGNodeConstRef node, float width, YGMeasureMode widthMode, float height,
                          YGMeasureMode heightMode)
{
    (void)width;
    (void)widthMode;
    (void)height;
    (void)heightMode;
    const Spec* spec = YGNodeGetContext(node);
    return (YGSize){TextWidth(spec->text), 16.0f};
}

static void YogaBuild(Yoga* yoga)
{
    Scene* scene = &yoga->scene;
    for (int32_t i = 0; i < scene->count; ++i)
    {
        Spec* spec = &scene->nodes[i];
        YGNodeRef node = YGNodeNewWithConfig(yoga->config);
        yoga->nodes[i] = node;
        if (spec->width > 0.0f)
        {
            YGNodeStyleSetWidth(node, spec->width);
        }
        if (spec->height > 0.0f)
        {
            YGNodeStyleSetHeight(node, spec->height);
        }
        YGNodeStyleSetFlexDirection(node, spec->row ? YGFlexDirectionRow : YGFlexDirectionColumn);
        YGNodeStyleSetFlexWrap(node, spec->wrap ? YGWrapWrap : YGWrapNoWrap);
        YGNodeStyleSetAlignItems(node, spec->align == alignCenter    ? YGAlignCenter
                                       : spec->align == alignStretch ? YGAlignStretch
                                                                     : YGAlignFlexStart);
        YGNodeStyleSetAlignContent(node, YGAlignFlexStart);
        YGNodeStyleSetGap(node, YGGutterAll, spec->gap);
        YGNodeStyleSetFlexGrow(node, spec->grow);
        YGNodeStyleSetFlexShrink(node, 1.0f);
        YGNodeStyleSetPadding(node, YGEdgeAll, spec->padding);
        if (spec->text > 0)
        {
            YGNodeSetContext(node, spec);
            YGNodeSetMeasureFunc(node, YogaMeasure);
        }
    }
    for (int32_t i = 0; i < scene->count; ++i)
    {
        size_t at = 0;
        for (int32_t c = scene->nodes[i].firstChild; c >= 0; c = scene->nodes[c].nextSibling)
        {
            YGNodeInsertChild(yoga->nodes[i], yoga->nodes[c], at++);
        }
    }
}

static void YogaLayout(Yoga* yoga)
{
    YGNodeCalculateLayout(yoga->nodes[0], YGUndefined, YGUndefined, YGDirectionLTR);
}

static Yoga* YogaMake(void (*make)(Scene*), bool built)
{
    Yoga* yoga = calloc(1, sizeof(Yoga));
    make(&yoga->scene);
    yoga->config = YGConfigNew();
    YGConfigSetUseWebDefaults(yoga->config, true);
    YGConfigSetPointScaleFactor(yoga->config, 0.0f);
    if (built)
    {
        YogaBuild(yoga);
        YogaLayout(yoga);
    }
    return yoga;
}

static void YogaDestroy(void* state)
{
    Yoga* yoga = state;
    if (yoga->nodes[0] != NULL)
    {
        YGNodeFreeRecursive(yoga->nodes[0]);
    }
    YGConfigFree(yoga->config);
    free(yoga);
}

static void YogaStepBuild(void* state, int index)
{
    (void)index;
    Yoga* yoga = state;
    YogaBuild(yoga);
    YogaLayout(yoga);
    YGNodeFreeRecursive(yoga->nodes[0]);
    yoga->nodes[0] = NULL;
}

static void YogaResize(Yoga* yoga, int index)
{
    yoga->scene.nodes[0].width = RootWidth(&yoga->scene, index);
    YGNodeStyleSetWidth(yoga->nodes[0], yoga->scene.nodes[0].width);
}

static void YogaEdit(Yoga* yoga, int index)
{
    Edit(&yoga->scene, index);
    const Spec* edited = &yoga->scene.nodes[yoga->scene.edited];
    YGNodeRef node = yoga->nodes[yoga->scene.edited];
    if (edited->text > 0)
    {
        YGNodeMarkDirty(node);
    }
    else
    {
        YGNodeStyleSetWidth(node, edited->width);
    }
}

static void YogaStepResize(void* state, int index)
{
    YogaResize(state, index);
    YogaLayout(state);
}

static void YogaStepEdit(void* state, int index)
{
    YogaEdit(state, index);
    YogaLayout(state);
}

static void YogaStepStatic(void* state, int index)
{
    (void)index;
    YogaLayout(state);
}

// Clay -----------------------------------------------------------------

typedef struct Clay
{
    Scene scene;
    Clay_Arena arena;
    // Whether every element is painted, so that each gives a command
    // that carries its rectangle (check).
    bool painted;
} Clay;

static Clay_Dimensions ClayMeasure(Clay_StringSlice text, Clay_TextElementConfig* config,
                                   void* user)
{
    (void)config;
    (void)user;
    return (Clay_Dimensions){TextWidth(text.length), 16.0f};
}

static void ClayError(Clay_ErrorData error)
{
    fprintf(stderr, "clay: %.*s\n", (int)error.errorText.length, error.errorText.chars);
    exit(1);
}

static Clay_SizingAxis ClayAxis(float fixed, bool grows)
{
    if (fixed > 0.0f)
    {
        return (Clay_SizingAxis){.size = {.minMax = {fixed, fixed}},
                                 .type = CLAY__SIZING_TYPE_FIXED};
    }
    return (Clay_SizingAxis){.type = grows ? CLAY__SIZING_TYPE_GROW : CLAY__SIZING_TYPE_FIT};
}

// Declares a node and its subtree. A child grows on its parent's main
// axis when it grows, and on the cross axis when its parent stretches.
static void ClayDeclare(const Clay* clay, int32_t index, const Spec* parent)
{
    const Spec* spec = &clay->scene.nodes[index];
    void* tag = (void*)(uintptr_t)(index + 1);
    if (spec->text > 0)
    {
        Clay_String text = {.isStaticallyAllocated = true,
                            .length = spec->text,
                            .chars = s_letters + index % (LETTERS - 64)};
        CLAY_TEXT(text, CLAY_TEXT_CONFIG(
                            {.userData = tag, .fontSize = 16, .wrapMode = CLAY_TEXT_WRAP_NONE}));
        return;
    }
    bool parentRow = parent != NULL && parent->row;
    bool stretched = parent != NULL && parent->align == alignStretch;
    uint16_t padding = (uint16_t)spec->padding;
    Clay_ElementDeclaration declaration = {
        .layout =
            {
                .sizing =
                    {
                        .width =
                            ClayAxis(spec->width,
                                     parent != NULL && (parentRow ? spec->grow > 0.0f : stretched)),
                        .height =
                            ClayAxis(spec->height,
                                     parent != NULL && (parentRow ? stretched : spec->grow > 0.0f)),
                    },
                .padding = {padding, padding, padding, padding},
                .childGap = (uint16_t)spec->gap,
                .layoutDirection = spec->row ? CLAY_LEFT_TO_RIGHT : CLAY_TOP_TO_BOTTOM,
            },
        .backgroundColor = {1, 1, 1, clay->painted ? 255 : 0},
        .userData = tag,
    };
    if (spec->align == alignCenter)
    {
        if (spec->row)
        {
            declaration.layout.childAlignment.y = CLAY_ALIGN_Y_CENTER;
        }
        else
        {
            declaration.layout.childAlignment.x = CLAY_ALIGN_X_CENTER;
        }
    }
    CLAY(declaration)
    {
        for (int32_t c = spec->firstChild; c >= 0; c = clay->scene.nodes[c].nextSibling)
        {
            ClayDeclare(clay, c, spec);
        }
    }
}

static Clay_RenderCommandArray ClayFrame(Clay* clay)
{
    const Spec* root = &clay->scene.nodes[0];
    Clay_SetLayoutDimensions((Clay_Dimensions){root->width, root->height});
    Clay_BeginLayout();
    ClayDeclare(clay, 0, NULL);
    return Clay_EndLayout();
}

static Clay* ClayMake(void (*make)(Scene*), bool painted)
{
    Clay* clay = calloc(1, sizeof(Clay));
    make(&clay->scene);
    if (!clay->scene.clay)
    {
        free(clay);
        return NULL;
    }
    clay->painted = painted;
    Clay_SetMaxElementCount(2 * MAX_NODES);
    uint32_t size = Clay_MinMemorySize();
    clay->arena = Clay_CreateArenaWithCapacityAndMemory(size, malloc(size));
    const Spec* root = &clay->scene.nodes[0];
    Clay_Initialize(clay->arena, (Clay_Dimensions){root->width, root->height},
                    (Clay_ErrorHandler){ClayError, NULL});
    Clay_SetMeasureTextFunction(ClayMeasure, NULL);
    return clay;
}

static void ClayDestroy(void* state)
{
    Clay* clay = state;
    // Clay keeps its context in a global; the next one must not read
    // this one's freed memory.
    Clay_SetCurrentContext(NULL);
    free(clay->arena.memory);
    free(clay);
}

static void ClayStepFrame(void* state, int index)
{
    Clay* clay = state;
    clay->scene.nodes[0].width = RootWidth(&clay->scene, index);
    Edit(&clay->scene, index);
    ClayFrame(clay);
}

// Cases ------------------------------------------------------------------

#define SCENE_CASES(scene, make)                                                                   \
    static void* Maul##scene##Built(void)                                                          \
    {                                                                                              \
        return MaulMake(make, true);                                                               \
    }                                                                                              \
    static void* Maul##scene##Empty(void)                                                          \
    {                                                                                              \
        return MaulMake(make, false);                                                              \
    }                                                                                              \
    static void* Yoga##scene##Built(void)                                                          \
    {                                                                                              \
        return YogaMake(make, true);                                                               \
    }                                                                                              \
    static void* Yoga##scene##Empty(void)                                                          \
    {                                                                                              \
        return YogaMake(make, false);                                                              \
    }                                                                                              \
    static void* Clay##scene(void)                                                                 \
    {                                                                                              \
        return ClayMake(make, false);                                                              \
    }

SCENE_CASES(List, MakeList)
SCENE_CASES(Deep, MakeDeep)
SCENE_CASES(Wrap, MakeWrap)

#define CASES(name, scene)                                                                         \
    {name ".build.maul", Maul##scene##Empty, MaulStepBuild, MaulDestroy},                          \
        {name ".resize.maul", Maul##scene##Built, MaulStepResize, MaulDestroy},                    \
        {name ".edit.maul", Maul##scene##Built, MaulStepEdit, MaulDestroy},                        \
        {name ".static.maul", Maul##scene##Built, MaulStepStatic, MaulDestroy},                    \
        {name ".build.yoga", Yoga##scene##Empty, YogaStepBuild, YogaDestroy},                      \
        {name ".resize.yoga", Yoga##scene##Built, YogaStepResize, YogaDestroy},                    \
        {name ".edit.yoga", Yoga##scene##Built, YogaStepEdit, YogaDestroy},                        \
        {name ".static.yoga", Yoga##scene##Built, YogaStepStatic, YogaDestroy},                    \
    {                                                                                              \
        name ".frame.clay", Clay##scene, ClayStepFrame, ClayDestroy                                \
    }

static const CompareCase s_cases[] = {
    CASES("layout.list", List),
    CASES("layout.deep", Deep),
    CASES("layout.wrap", Wrap),
};

// Check ----------------------------------------------------------------

typedef struct Box
{
    float x;
    float y;
    float width;
    float height;
} Box;

// Each node's rectangle in the root's space, by its pre-order index.
static void MaulBoxes(const Maul* maul, Box* boxes)
{
    for (int32_t i = 0; i < maul->scene.count; ++i)
    {
        muiRect rect = muiNode_GetRect(maul->context, maul->ids[i]);
        boxes[i] = (Box){rect.x, rect.y, rect.width, rect.height};
    }
    for (int32_t i = 0; i < maul->scene.count; ++i)
    {
        for (int32_t c = maul->scene.nodes[i].firstChild; c >= 0;
             c = maul->scene.nodes[c].nextSibling)
        {
            boxes[c].x += boxes[i].x;
            boxes[c].y += boxes[i].y;
        }
    }
}

static void YogaBoxes(const Yoga* yoga, Box* boxes)
{
    for (int32_t i = 0; i < yoga->scene.count; ++i)
    {
        YGNodeConstRef node = yoga->nodes[i];
        boxes[i] = (Box){YGNodeLayoutGetLeft(node), YGNodeLayoutGetTop(node),
                         YGNodeLayoutGetWidth(node), YGNodeLayoutGetHeight(node)};
    }
    for (int32_t i = 0; i < yoga->scene.count; ++i)
    {
        for (int32_t c = yoga->scene.nodes[i].firstChild; c >= 0;
             c = yoga->scene.nodes[c].nextSibling)
        {
            boxes[c].x += boxes[i].x;
            boxes[c].y += boxes[i].y;
        }
    }
}

static bool ClayBoxes(Clay* clay, Box* boxes)
{
    Clay_RenderCommandArray commands = ClayFrame(clay);
    int32_t found = 0;
    for (int32_t i = 0; i < commands.length; ++i)
    {
        const Clay_RenderCommand* command = &commands.internalArray[i];
        uintptr_t tag = (uintptr_t)command->userData;
        if (tag == 0 || tag > (uintptr_t)clay->scene.count)
        {
            continue;
        }
        const Clay_BoundingBox* box = &command->boundingBox;
        boxes[tag - 1] = (Box){box->x, box->y, box->width, box->height};
        ++found;
    }
    if (found != clay->scene.count)
    {
        printf("clay gave %d of %d rectangles\n", (int)found, (int)clay->scene.count);
        return false;
    }
    return true;
}

static bool Same(const char* what, const Box* a, const Box* b, int32_t count)
{
    int32_t wrong = 0;
    for (int32_t i = 0; i < count; ++i)
    {
        if (fabsf(a[i].x - b[i].x) > 0.01f || fabsf(a[i].y - b[i].y) > 0.01f ||
            fabsf(a[i].width - b[i].width) > 0.01f || fabsf(a[i].height - b[i].height) > 0.01f)
        {
            if (wrong < 5)
            {
                printf("%s: node %d at %g,%g %gx%g against %g,%g %gx%g\n", what, (int)i,
                       (double)a[i].x, (double)a[i].y, (double)a[i].width, (double)a[i].height,
                       (double)b[i].x, (double)b[i].y, (double)b[i].width, (double)b[i].height);
            }
            ++wrong;
        }
    }
    if (wrong > 0)
    {
        printf("%s: %d of %d rectangles differ\n", what, (int)wrong, (int)count);
    }
    return wrong == 0;
}

static bool CheckScene(const char* name, void (*make)(Scene*))
{
    static Box maulBoxes[MAX_NODES];
    static Box yogaBoxes[MAX_NODES];
    static Box clayBoxes[MAX_NODES];
    Maul* maul = MaulMake(make, true);
    Yoga* yoga = YogaMake(make, true);
    Clay* clay = ClayMake(make, true);
    if (maul == NULL || yoga == NULL)
    {
        Fail("check");
    }
    bool same = true;
    int32_t count = maul->scene.count;
    char what[64];
    for (int index = 0; index < 2; ++index)
    {
        if (index == 1)
        {
            MaulResize(maul, index);
            MaulEdit(maul, index);
            MaulLayout(maul);
            YogaResize(yoga, index);
            YogaEdit(yoga, index);
            YogaLayout(yoga);
            if (clay != NULL)
            {
                clay->scene.nodes[0].width = RootWidth(&clay->scene, index);
                Edit(&clay->scene, index);
            }
        }
        MaulBoxes(maul, maulBoxes);
        YogaBoxes(yoga, yogaBoxes);
        snprintf(what, sizeof what, "%s%s, yoga", name, index == 0 ? "" : " changed");
        same = Same(what, maulBoxes, yogaBoxes, count) && same;
        if (clay != NULL)
        {
            snprintf(what, sizeof what, "%s%s, clay", name, index == 0 ? "" : " changed");
            same = ClayBoxes(clay, clayBoxes) && Same(what, maulBoxes, clayBoxes, count) && same;
        }
    }
    printf("%s: %d nodes, %s\n", name, (int)count, same ? "the same rectangles" : "DIFFERENT");
    MaulDestroy(maul);
    YogaDestroy(yoga);
    if (clay != NULL)
    {
        ClayDestroy(clay);
    }
    return same;
}

static bool Check(void)
{
    bool list = CheckScene("layout.list", MakeList);
    bool deep = CheckScene("layout.deep", MakeDeep);
    bool wrap = CheckScene("layout.wrap", MakeWrap);
    return list && deep && wrap;
}

int main(int argc, char** argv)
{
    return CompareMain(argc, argv, s_cases, (int)(sizeof s_cases / sizeof s_cases[0]), Check);
}
