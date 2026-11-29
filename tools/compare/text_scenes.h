// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// The paragraphs the text harnesses shape, the same in both: one in Latin
// letters (Liberation Sans), one in Arabic (Noto Sans Arabic) and one in
// Japanese (Noto Sans JP), each about 2,000 bytes of UTF-8 made of words
// picked by a fixed sequence. Each script has two paragraphs, so that a
// step that shapes new text can change it back and forth.

#ifndef MAUL_UI_TEXT_SCENES_H
#define MAUL_UI_TEXT_SCENES_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum
{
    TEXT_BYTES = 2000,
    TEXT_SIZE = 16
};

typedef struct TextScript
{
    const char* name;
    // The font's file name in COMPARE_FONT_DIR.
    const char* font;
    const char* const* words;
    int wordCount;
    // What goes between two words: a space, or nothing in Japanese.
    const char* separator;
} TextScript;

static const char* const s_latinWords[] = {
    "the",    "layout", "of",    "text",  "breaks", "lines",    "where",  "Unicode",
    "allows", "and",    "glyph", "runs",  "follow", "each",     "item",   "shaped",
    "once",   "for",    "every", "width", "button", "settings", "office", "fluffy",
};

static const char* const s_arabicWords[] = {
    "النص",    "يتم",     "تشكيل",  "الحروف",  "في",    "كل",       "سطر",    "من",
    "الفقرة",  "العربية", "مع",     "الكلمات", "التي",  "تتصل",     "ببعضها", "عند",
    "الكتابة", "على",     "الشاشة", "بسرعة",   "كبيرة", "والقائمة", "زر",     "إعدادات",
};

static const char* const s_japaneseWords[] = {
    "日本語の", "文章は",     "単語の", "間に",     "空白を",       "置かずに", "書かれるので、",
    "行の",     "折り返しは", "文字の", "間で",     "行われます。", "ボタンや", "メニューの",
    "ラベルは", "短く、",     "設定の", "画面では", "長い",         "説明が",   "続きます。",
};

static const TextScript s_scripts[] = {
    {"latin", "LiberationSans-Regular.ttf", s_latinWords,
     (int)(sizeof s_latinWords / sizeof s_latinWords[0]), " "},
    {"arabic", "NotoSansArabic.ttf", s_arabicWords,
     (int)(sizeof s_arabicWords / sizeof s_arabicWords[0]), " "},
    {"japanese", "NotoSansJP.ttf", s_japaneseWords,
     (int)(sizeof s_japaneseWords / sizeof s_japaneseWords[0]), ""},
};

// Writes paragraph number which (0 or 1) of a script into out, of at
// most TEXT_BYTES bytes and whole words, and returns its length.
static size_t MakeParagraph(const TextScript* script, int which, char* out)
{
    uint32_t state = 17u + (uint32_t)which * 7919u;
    size_t length = 0;
    for (;;)
    {
        state = state * 1664525u + 1013904223u;
        const char* word = script->words[(state >> 8) % (uint32_t)script->wordCount];
        const char* separator = length == 0 ? "" : script->separator;
        size_t size = strlen(word);
        size_t gap = strlen(separator);
        if (length + gap + size > TEXT_BYTES)
        {
            return length;
        }
        memcpy(out + length, separator, gap);
        memcpy(out + length + gap, word, size);
        length += gap + size;
    }
}

// Reads a font file of COMPARE_FONT_DIR whole; NULL when it cannot.
static void* ReadFont(const char* name, size_t* sizeOut)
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

#endif // MAUL_UI_TEXT_SCENES_H
