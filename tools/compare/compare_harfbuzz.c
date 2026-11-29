// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// HarfBuzz's side of the text comparison (compare_text.c is Maul UI's):
// hb_shape on each paragraph of text_scenes.h, as one buffer whose
// direction, script and language HarfBuzz guesses, with its own Unicode
// data and OpenType functions, at the version Maul UI pins, built as
// HarfBuzz builds itself. It breaks no lines, orders no bidirectional
// text and picks no fonts, so it is the least that laying out a paragraph
// can cost.
//
// check prints every glyph of each script's first paragraph, its id and
// its pen position in units at size 16, for run.sh to compare with
// compare_text's.

#include "compare.h"
#include "text_scenes.h"

#include <hb.h>

typedef struct Shaper
{
    hb_blob_t* blob;
    hb_face_t* face;
    hb_font_t* font;
    hb_buffer_t* buffer;
    void* data;
    char paragraphs[2][TEXT_BYTES];
    size_t lengths[2];
} Shaper;

static Shaper* MakeShaper(const TextScript* script)
{
    Shaper* shaper = calloc(1, sizeof(Shaper));
    size_t size = 0;
    shaper->data = ReadFont(script->font, &size);
    if (shaper->data == NULL)
    {
        free(shaper);
        return NULL;
    }
    shaper->blob =
        hb_blob_create(shaper->data, (unsigned)size, HB_MEMORY_MODE_READONLY, NULL, NULL);
    shaper->face = hb_face_create(shaper->blob, 0);
    shaper->font = hb_font_create(shaper->face);
    shaper->buffer = hb_buffer_create();
    for (int i = 0; i < 2; ++i)
    {
        shaper->lengths[i] = MakeParagraph(script, i, shaper->paragraphs[i]);
    }
    return shaper;
}

static void Shape(Shaper* shaper, int which)
{
    hb_buffer_clear_contents(shaper->buffer);
    hb_buffer_add_utf8(shaper->buffer, shaper->paragraphs[which], (int)shaper->lengths[which], 0,
                       -1);
    hb_buffer_guess_segment_properties(shaper->buffer);
    hb_shape(shaper->font, shaper->buffer, NULL, 0);
}

static void DestroyShaper(void* state)
{
    Shaper* shaper = state;
    hb_buffer_destroy(shaper->buffer);
    hb_font_destroy(shaper->font);
    hb_face_destroy(shaper->face);
    hb_blob_destroy(shaper->blob);
    free(shaper->data);
    free(shaper);
}

static void StepShape(void* state, int index)
{
    Shape(state, index % 2);
}

static void* MakeLatin(void)
{
    return MakeShaper(&s_scripts[0]);
}

static void* MakeArabic(void)
{
    return MakeShaper(&s_scripts[1]);
}

static void* MakeJapanese(void)
{
    return MakeShaper(&s_scripts[2]);
}

static const CompareCase s_cases[] = {
    {"text.latin.shape.harfbuzz", MakeLatin, StepShape, DestroyShaper},
    {"text.arabic.shape.harfbuzz", MakeArabic, StepShape, DestroyShaper},
    {"text.japanese.shape.harfbuzz", MakeJapanese, StepShape, DestroyShaper},
};

static bool Check(void)
{
    for (int s = 0; s < 3; ++s)
    {
        Shaper* shaper = MakeShaper(&s_scripts[s]);
        if (shaper == NULL)
        {
            printf("%s: no font\n", s_scripts[s].name);
            return false;
        }
        Shape(shaper, 0);
        unsigned count = 0;
        const hb_glyph_info_t* infos = hb_buffer_get_glyph_infos(shaper->buffer, &count);
        const hb_glyph_position_t* positions =
            hb_buffer_get_glyph_positions(shaper->buffer, &count);
        float scale = (float)TEXT_SIZE / (float)hb_face_get_upem(shaper->face);
        int32_t pen = 0;
        for (unsigned i = 0; i < count; ++i)
        {
            printf("%s %u %.2f\n", s_scripts[s].name, infos[i].codepoint,
                   (double)((float)(pen + positions[i].x_offset) * scale));
            pen += positions[i].x_advance;
        }
        DestroyShaper(shaper);
    }
    return true;
}

int main(int argc, char** argv)
{
    return CompareMain(argc, argv, s_cases, (int)(sizeof s_cases / sizeof s_cases[0]), Check);
}
