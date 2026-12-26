// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// The samples' SampleRender reads back frames up to the size its header
// names, past the 1 MiB Maul RHI's device holds by default.

#include "harness.h"
#include "test_harness.h"

#include "maul-ui/context.h"
#include "maul-ui/draw.h"
#include "maul-ui/layout.h"
#include "maul-ui/node.h"
#include "maul-ui/style.h"
#include "maul-ui/visual.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

// A root filled red over a frame of a size, drawn and read back: its last
// pixel is red.
static bool Renders(Sample* sample, muiRhiRenderer* renderer, uint32_t width, uint32_t height)
{
    muiContextDef contextDef = muiDefaultContextDef();
    muiContext* context = NULL;
    muiNodeDef nodeDef = muiDefaultNodeDef();
    muiNodeId root = {0, 0};
    CHECK(muiCreateContext(&contextDef, &context) == mui_success &&
              muiCreateNode(context, &nodeDef, &root) == mui_success,
          "a root");
    muiVisualStyle visual = muiDefaultVisualStyle();
    visual.background = (muiColor){1.0f, 0.0f, 0.0f, 1.0f};
    muiLayoutStyle layout = muiDefaultLayoutStyle();
    layout.sizing.width = (muiDimension){0.0f, (float)width, mui_dimensionValue};
    layout.sizing.height = (muiDimension){0.0f, (float)height, mui_dimensionValue};
    const muiLayoutInput input = {.availableWidth = (float)width, .availableHeight = (float)height};
    const muiDrawInput draw = {.scale = 1.0f};
    muiDrawList list;
    CHECK(muiNode_SetVisualValues(context, root, &visual,
                                  MUI_PROPERTY_BIT(mui_propertyBackground)) == mui_success &&
              muiNode_SetLayoutValues(context, root, &layout,
                                      MUI_PROPERTY_BIT(mui_propertyWidth) |
                                          MUI_PROPERTY_BIT(mui_propertyHeight)) == mui_success &&
              muiNode_ComputeLayout(context, root, &input) == mui_success &&
              muiNode_BuildDrawList(context, root, &draw) == mui_success &&
              muiContext_GetDrawList(context, &list) == mui_success,
          "a frame built");
    size_t size = (size_t)width * height * 4;
    uint8_t* pixels = calloc(size, 1);
    bool drawn = pixels != NULL && SampleRender(sample, renderer, &list, width, height, pixels);
    drawn = drawn && pixels[size - 4] == 255 && pixels[size - 3] == 0 && pixels[size - 1] == 255;
    free(pixels);
    muiDestroyContext(context);
    return drawn;
}

int main(void)
{
    Sample sample;
    int opened = SampleOpen(&sample);
    if (opened != 0)
    {
        (void)SampleClose(&sample);
        return opened;
    }
    muiRhiRendererDef def = muiDefaultRhiRendererDef();
    def.device = sample.device;
    muiRhiRenderer* renderer = NULL;
    CHECK(muiCreateRhiRenderer(&def, &renderer) == mui_success &&
              SampleAwaitReady(&sample, renderer),
          "a renderer");
    CHECK(Renders(&sample, renderer, 512, 512), "1 MiB of rows");
    CHECK(Renders(&sample, renderer, 512, 513), "a row more");
    CHECK(Renders(&sample, renderer, 1200, 640), "a window's frame");
    CHECK(Renders(&sample, renderer, 2560, 1600), "the largest the header names");
    muiDestroyRhiRenderer(renderer);
    return SampleClose(&sample) == 0 && s_failures == 0 ? 0 : 1;
}
