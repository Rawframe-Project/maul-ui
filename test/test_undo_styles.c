// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// The styles of text undo brings back. Random runs type, paste, erase,
// select, compose, undo, redo and set the block's spans anew, and a model
// keeps each byte with the style it shows. An edit, an undo or a redo must
// leave every byte it does not touch in its style, and a byte brought back
// must have the style it had when it went, whatever spans were set in
// between. Where none were since the edit, the spans are the very ones
// there were, in their order.

#include "test_harness.h"

#include "maul-ui/text.h"
#include "maul-ui/text_block.h"
#include "maul-ui/text_edit.h"
#include "maul-ui/text_editor.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum
{
    RUNS = 3000,
    OPERATIONS = 100,
    MAX_TEXT = 96,
    MAX_SPANS = 48,
    MAX_STEPS = 100
};

// A byte and the style it shows: its weight and its color's red, 0 where no
// span sets them.
typedef struct Byte
{
    char byte;
    float weight;
    float red;
} Byte;

typedef struct Bytes
{
    Byte at[MAX_TEXT];
    size_t count;
} Bytes;

typedef struct Spans
{
    muiTextSpan at[MAX_SPANS];
    uint32_t count;
} Spans;

typedef enum Run
{
    runNone = 0,
    runTyping,
    runBackward,
    runForward,
} Run;

// A step of the history: what it took out and put in, each as last seen in
// the text, and the spans before it and after it. They must come back as
// they were while none are set after the edit and it starts from the very
// spans it led to; known is whether the model saw those before it, which a
// composition shown hides.
typedef struct Step
{
    size_t start;
    Bytes removed;
    Bytes inserted;
    Spans before;
    Spans after;
    uint32_t set;
    bool exact;
    bool known;
} Step;

// Over a megabyte, more than the stack of a Windows thread: static.
typedef struct Scene
{
    muiTextService* service;
    muiTextBlockId block;
    Bytes text;
    Step steps[MAX_STEPS];
    uint32_t count;
    uint32_t done;
    uint32_t limit;
    Run open;
    bool spaced;
    bool composing;
    // Whether the composition took the place of a selection, a step.
    bool over;
    // How many times spans were set.
    uint32_t set;
} Scene;

static Scene s_scene;
static uint32_t s_random;
static char s_steps[16384];
static size_t s_stepLength;

static uint32_t Next(uint32_t bound)
{
    s_random ^= s_random << 13;
    s_random ^= s_random >> 17;
    s_random ^= s_random << 5;
    return s_random % bound;
}

static void Note(const char* what, size_t a, size_t b)
{
    size_t left = sizeof s_steps - s_stepLength;
    int length =
        snprintf(s_steps + s_stepLength, left, " %s(%u,%u)", what, (unsigned)a, (unsigned)b);
    s_stepLength += length > 0 && (size_t)length < left ? (size_t)length : 0;
}

static muiTextSpan Span(size_t start, size_t length, float weight, float red)
{
    muiTextSpan span = {.start = start, .length = length, .style = muiDefaultTextStyle()};
    if (weight != 0.0f)
    {
        span.mask |= MUI_PROPERTY_BIT(mui_propertyFontWeight);
        span.style.weight = weight;
    }
    if (red != 0.0f)
    {
        span.mask |= MUI_PROPERTY_BIT(mui_propertyTextColor);
        span.style.color = (muiColor){red, 0.0f, 0.0f, 1.0f};
    }
    return span;
}

static Spans ReadSpans(const Scene* scene)
{
    Spans spans = {0};
    const muiTextSpan* at = NULL;
    uint32_t count = 0;
    CHECK(muiTextBlock_GetSpans(scene->service, scene->block, &at, &count) == mui_success &&
              count <= MAX_SPANS,
          "spans read");
    for (uint32_t i = 0; i < count && i < MAX_SPANS; i++)
    {
        spans.at[i] = at[i];
    }
    spans.count = count;
    return spans;
}

static bool SameSpans(const Spans* a, const Spans* b)
{
    bool same = a->count == b->count;
    for (uint32_t i = 0; same && i < a->count; i++)
    {
        const muiTextSpan* x = &a->at[i];
        const muiTextSpan* y = &b->at[i];
        same = x->start == y->start && x->length == y->length && x->mask == y->mask &&
               x->style.weight == y->style.weight && x->style.color.r == y->style.color.r;
    }
    return same;
}

// The block's text with what its spans show, later ones over the others.
static Bytes Read(const Scene* scene)
{
    Bytes text = {0};
    const char* bytes = NULL;
    size_t length = 0;
    CHECK(muiTextBlock_GetText(scene->service, scene->block, &bytes, &length) == mui_success &&
              length <= MAX_TEXT,
          "text read");
    for (size_t i = 0; i < length; i++)
    {
        text.at[i] = (Byte){.byte = bytes[i]};
    }
    text.count = length;
    const Spans spans = ReadSpans(scene);
    for (uint32_t i = 0; i < spans.count; i++)
    {
        const muiTextSpan* span = &spans.at[i];
        CHECK(span->length != 0 && span->start + span->length <= length, "a span within the text");
        for (size_t at = span->start; at < span->start + span->length && at < length; at++)
        {
            bool weight = (span->mask & MUI_PROPERTY_BIT(mui_propertyFontWeight)) != 0;
            bool red = (span->mask & MUI_PROPERTY_BIT(mui_propertyTextColor)) != 0;
            text.at[at].weight = weight ? span->style.weight : text.at[at].weight;
            text.at[at].red = red ? span->style.color.r : text.at[at].red;
        }
    }
    return text;
}

static bool SameBytes(const Bytes* a, const Bytes* b)
{
    bool same = a->count == b->count;
    for (size_t i = 0; same && i < a->count; i++)
    {
        same = a->at[i].byte == b->at[i].byte && a->at[i].weight == b->at[i].weight &&
               a->at[i].red == b->at[i].red;
    }
    return same;
}

static Bytes Part(const Bytes* text, size_t start, size_t count)
{
    Bytes part = {.count = count};
    memcpy(part.at, text->at + start, count * sizeof(Byte));
    return part;
}

static Bytes Splice(const Bytes* text, size_t start, size_t removed, const Bytes* in)
{
    Bytes out = *text;
    memcpy(out.at + start, in->at, in->count * sizeof(Byte));
    memcpy(out.at + start + in->count, text->at + start + removed,
           (text->count - start - removed) * sizeof(Byte));
    out.count = text->count - removed + in->count;
    return out;
}

static muiTextSelection Selection(const Scene* scene)
{
    muiTextSelection selection = {0};
    CHECK(muiTextBlock_GetSelection(scene->service, scene->block, &selection) == mui_success,
          "selection");
    return selection;
}

// Takes an edit at start into the model: what it removed in the style it
// had, what it inserted in the style the block gives it, every other byte
// as it was.
static bool Record(Scene* scene, size_t start, size_t removed, size_t inserted, Run run,
                   bool startsWord, const Spans* before)
{
    const Bytes now = Read(scene);
    if (now.count < start + inserted)
    {
        return false;
    }
    const Bytes gone = Part(&scene->text, start, removed);
    const Bytes in = Part(&now, start, inserted);
    const Bytes expected = Splice(&scene->text, start, removed, &in);
    bool joins = run != runNone && scene->open == run && scene->done != 0 && !startsWord;
    scene->count = scene->done;
    if (scene->limit == 0)
    {
        scene->count = 0;
    }
    else if (joins)
    {
        Step* step = &scene->steps[scene->done - 1];
        if (run == runTyping)
        {
            step->inserted = Splice(&step->inserted, step->inserted.count, 0, &in);
        }
        else
        {
            step->removed =
                Splice(&step->removed, run == runBackward ? 0 : step->removed.count, 0, &gone);
            step->start = start;
        }
    }
    else
    {
        if (scene->count == scene->limit)
        {
            memmove(scene->steps, scene->steps + 1, (scene->count - 1) * sizeof(Step));
            scene->count--;
        }
        scene->steps[scene->count++] = (Step){.start = start,
                                              .removed = gone,
                                              .inserted = in,
                                              .before = *before,
                                              .set = scene->set,
                                              .exact = true,
                                              .known = true};
    }
    scene->done = scene->count;
    if (scene->done != 0)
    {
        scene->steps[scene->done - 1].after = ReadSpans(scene);
    }
    scene->open = run;
    scene->text = now;
    return SameBytes(&now, &expected);
}

// Types or pastes bytes, or commits them in a composition's place.
static bool Put(Scene* scene, const char* bytes, bool typed)
{
    size_t length = strlen(bytes);
    const Spans before = ReadSpans(scene);
    const muiTextSelection selection = Selection(scene);
    size_t anchor = selection.anchor;
    size_t caret = selection.caret.offset;
    size_t shown = 0;
    size_t start = anchor < caret ? anchor : caret;
    size_t removed = (anchor > caret ? anchor : caret) - start;
    if (scene->composing)
    {
        CHECK(muiTextBlock_GetComposition(scene->service, scene->block, &start, &shown) ==
                  mui_success,
              "composition");
        removed = 0;
    }
    bool changed = false;
    muiResult result =
        typed ? muiTextBlock_Type(scene->service, scene->block, bytes, length, &changed)
              : muiTextBlock_Paste(scene->service, scene->block, bytes, length, &changed);
    bool startsWord = scene->spaced && bytes[0] != ' ';
    bool composed = scene->composing;
    scene->composing = false;
    bool well =
        result == mui_success && changed &&
        Record(scene, start, removed, length, typed ? runTyping : runNone, startsWord, &before);
    if (composed && scene->done != 0)
    {
        // The spans before it held the composition.
        scene->steps[scene->done - 1].known = false;
    }
    scene->spaced = typed && bytes[length - 1] == ' ';
    return well;
}

static bool Erase(Scene* scene, bool backward)
{
    const Spans before = ReadSpans(scene);
    const muiTextSelection selection = Selection(scene);
    size_t anchor = selection.anchor;
    size_t caret = selection.caret.offset;
    size_t start = anchor < caret ? anchor : caret;
    size_t removed = (anchor > caret ? anchor : caret) - start;
    Run run = removed != 0 ? runNone : backward ? runBackward : runForward;
    if (run != runNone && (backward ? start != 0 : start < scene->text.count))
    {
        start -= backward ? 1u : 0u;
        removed = 1;
    }
    bool changed = false;
    muiResult result = muiTextBlock_Erase(
        scene->service, scene->block, backward ? mui_deleteBackward : mui_deleteForward, &changed);
    return result == mui_success && changed == (removed != 0) &&
           (!changed || Record(scene, start, removed, 0, run, false, &before));
}

static bool Select(Scene* scene)
{
    size_t anchor = Next((uint32_t)scene->text.count + 1);
    size_t caret = Next(4) == 0 ? anchor : Next((uint32_t)scene->text.count + 1);
    scene->open = runNone;
    return muiTextBlock_Select(scene->service, scene->block,
                               (muiTextSelection){anchor, {caret, mui_affinityDownstream}}) ==
           mui_success;
}

// Shows a composition, over the selection where there is one.
static bool Compose(Scene* scene, const char* bytes)
{
    const Spans before = ReadSpans(scene);
    const muiTextSelection selection = Selection(scene);
    size_t anchor = selection.anchor;
    size_t caret = selection.caret.offset;
    size_t start = anchor < caret ? anchor : caret;
    size_t removed = scene->composing ? 0 : (anchor > caret ? anchor : caret) - start;
    size_t length = strlen(bytes);
    bool changed = false;
    if (muiTextBlock_Compose(scene->service, scene->block, bytes, length, length, NULL, 0,
                             &changed) != mui_success ||
        !changed)
    {
        return false;
    }
    bool well = true;
    if (removed != 0)
    {
        // Checked without the composition, which the model never holds.
        Bytes now = Read(scene);
        const Bytes none = {0};
        const Bytes without = Splice(&now, start, length, &none);
        const Bytes gone = Part(&scene->text, start, removed);
        const Bytes expected = Splice(&scene->text, start, removed, &none);
        well = SameBytes(&without, &expected);
        scene->count = scene->done;
        if (scene->limit == 0)
        {
            scene->count = 0;
        }
        else
        {
            if (scene->count == scene->limit)
            {
                memmove(scene->steps, scene->steps + 1, (scene->count - 1) * sizeof(Step));
                scene->count--;
            }
            scene->steps[scene->count++] = (Step){.start = start,
                                                  .removed = gone,
                                                  .before = before,
                                                  .set = scene->set,
                                                  .exact = true,
                                                  .known = true};
        }
        scene->done = scene->count;
        scene->text = without;
    }
    scene->over = scene->composing ? scene->over : removed != 0;
    scene->open = runNone;
    scene->composing = true;
    return well;
}

static bool GiveUp(Scene* scene)
{
    bool changed = false;
    bool composing = scene->composing;
    muiResult result =
        muiTextBlock_Compose(scene->service, scene->block, NULL, 0, 0, NULL, 0, &changed);
    scene->open = composing ? runNone : scene->open;
    scene->composing = false;
    if (composing && scene->over && scene->done != 0)
    {
        scene->steps[scene->done - 1].after = ReadSpans(scene);
    }
    const Bytes now = Read(scene);
    return result == mui_success && changed == composing && SameBytes(&now, &scene->text);
}

static bool Turn(Scene* scene, bool back)
{
    bool has = !scene->composing && (back ? scene->done != 0 : scene->done != scene->count);
    const Spans before = ReadSpans(scene);
    bool changed = false;
    muiResult result = back ? muiTextBlock_Undo(scene->service, scene->block, &changed)
                            : muiTextBlock_Redo(scene->service, scene->block, &changed);
    if (result != mui_success || changed != has || !has)
    {
        return result == mui_success && changed == has;
    }
    scene->done -= back ? 1u : 0u;
    Step* step = &scene->steps[scene->done];
    scene->done += back ? 0u : 1u;
    scene->open = runNone;
    Bytes* out = back ? &step->inserted : &step->removed;
    const Bytes* in = back ? &step->removed : &step->inserted;
    const Bytes expected = Splice(&scene->text, step->start, out->count, in);
    *out = Part(&scene->text, step->start, out->count);
    const Bytes now = Read(scene);
    const Spans spans = ReadSpans(scene);
    bool exact = step->exact && step->set == scene->set &&
                 SameSpans(&before, back ? &step->after : &step->before);
    bool well = SameBytes(&now, &expected) &&
                (!exact || !step->known || SameSpans(&spans, back ? &step->before : &step->after));
    step->before = back ? spans : before;
    step->after = back ? before : spans;
    step->exact = exact;
    step->known = true;
    scene->text = now;
    return well;
}

static bool SetSpans(Scene* scene)
{
    static const float s_weights[] = {0.0f, 700.0f, 300.0f};
    static const float s_reds[] = {0.0f, 1.0f, 0.5f};
    muiTextSpan spans[6];
    uint32_t count = scene->text.count != 0 ? Next(7) : 0;
    for (uint32_t i = 0; i < count; i++)
    {
        size_t start = Next((uint32_t)scene->text.count);
        size_t length = 1 + Next((uint32_t)(scene->text.count - start));
        uint32_t weight = Next(3);
        spans[i] = Span(start, length, s_weights[weight], s_reds[weight == 0 ? 1 : Next(3)]);
        Note("span", start, length);
    }
    muiResult result = muiTextBlock_SetSpans(scene->service, scene->block, spans, count);
    scene->set++;
    scene->text = Read(scene);
    return result == mui_success;
}

static bool Operate(Scene* scene)
{
    static const char* const s_pieces[] = {"a", "b", "cd", "efg", " ", "h ", " i"};
    const char* bytes = s_pieces[Next(sizeof s_pieces / sizeof s_pieces[0])];
    bool full = scene->text.count + 8 > MAX_TEXT / 2;
    uint32_t kind = full ? 3 + Next(2) : Next(15);
    Note(kind < 3    ? "type"
         : kind == 3 ? "backspace"
         : kind == 4 ? "delete"
         : kind == 5 ? "paste"
         : kind < 8  ? "select"
         : kind == 8 ? "compose"
         : kind == 9 ? "give-up"
         : kind < 12 ? "undo"
         : kind < 14 ? "redo"
                     : "set",
         (size_t)bytes[0], strlen(bytes));
    switch (kind)
    {
    case 0:
    case 1:
    case 2:
        return Put(scene, bytes, true);
    case 3:
    case 4:
        return (!scene->composing || GiveUp(scene)) && Erase(scene, kind == 3);
    case 5:
        return Put(scene, bytes, false);
    case 6:
    case 7:
        return scene->composing || Select(scene);
    case 8:
        return Compose(scene, bytes);
    case 9:
        return GiveUp(scene);
    case 10:
    case 11:
        return Turn(scene, true);
    case 12:
    case 13:
        return Turn(scene, false);
    default:
        return scene->composing || SetSpans(scene);
    }
}

static void TestRun(muiTextService* service, uint32_t run)
{
    static const uint32_t s_limits[] = {100, 100, 100, 3, 1, 0};
    s_random = run * 2654435769u + 1;
    s_stepLength = 0;
    Scene* scene = &s_scene;
    scene->service = service;
    scene->count = 0;
    scene->done = 0;
    scene->open = runNone;
    scene->spaced = false;
    scene->composing = false;
    scene->set = 0;
    scene->limit = s_limits[Next(sizeof s_limits / sizeof s_limits[0])];
    muiTextEditRules rules = muiDefaultTextEditRules();
    rules.undoLimit = scene->limit;
    muiTextBlockDef def = muiDefaultTextBlockDef();
    def.text = "bold plain red";
    def.length = strlen(def.text);
    CHECK(muiCreateTextBlock(service, &def, &scene->block) == mui_success &&
              muiTextBlock_SetEditing(service, scene->block, &rules) == mui_success,
          "block");
    scene->text = Read(scene);
    bool well = SetSpans(scene);
    for (uint32_t i = 0; well && i < OPERATIONS; i++)
    {
        well = Operate(scene);
    }
    well = well && GiveUp(scene);
    for (uint32_t i = 0; well && i < 2 * MAX_STEPS; i++)
    {
        Note(i < MAX_STEPS ? "undo-all" : "redo-all", i, 0);
        well = Turn(scene, i < MAX_STEPS);
    }
    if (!well)
    {
        printf("run %u, limit %u:%s\n", run, scene->limit, s_steps);
        const Spans spans = ReadSpans(scene);
        for (uint32_t i = 0; i < spans.count; i++)
        {
            printf("  %u to %u, weight %g, red %g\n", (unsigned)spans.at[i].start,
                   (unsigned)(spans.at[i].start + spans.at[i].length),
                   (double)spans.at[i].style.weight, (double)spans.at[i].style.color.r);
        }
        CHECK(false, "styles as the model keeps them");
    }
    CHECK(muiDestroyTextBlock(service, scene->block) == mui_success, "gone");
}

static void Make(Scene* scene, const char* text, size_t length)
{
    muiTextEditRules rules = muiDefaultTextEditRules();
    muiTextBlockDef def = muiDefaultTextBlockDef();
    def.text = text;
    def.length = length;
    CHECK(muiCreateTextBlock(scene->service, &def, &scene->block) == mui_success &&
              muiTextBlock_SetEditing(scene->service, scene->block, &rules) == mui_success,
          "block");
}

static bool EraseRange(const Scene* scene, size_t start, size_t end)
{
    return muiTextBlock_Select(scene->service, scene->block,
                               (muiTextSelection){start, {end, mui_affinityDownstream}}) ==
               mui_success &&
           muiTextBlock_Erase(scene->service, scene->block, mui_deleteBackward, NULL) ==
               mui_success;
}

static bool Shows(const Scene* scene, const muiTextSpan* spans, uint32_t count)
{
    Spans expected = {.count = count};
    for (uint32_t i = 0; i < count; i++)
    {
        expected.at[i] = spans[i];
    }
    const Spans now = ReadSpans(scene);
    return SameSpans(&now, &expected);
}

// The bold word of "bold plain" cut across its end, brought back bold.
static void TestBoldBack(muiTextService* service)
{
    static Scene scene;
    scene.service = service;
    Make(&scene, "bold plain", 10);
    const muiTextSpan bold = Span(0, 4, 700.0f, 0.0f);
    const muiTextSpan left = Span(0, 2, 700.0f, 0.0f);
    CHECK(muiTextBlock_SetSpans(service, scene.block, &bold, 1) == mui_success &&
              EraseRange(&scene, 2, 7) && Shows(&scene, &left, 1),
          "cut");
    CHECK(muiTextBlock_Undo(service, scene.block, NULL) == mui_success && Shows(&scene, &bold, 1),
          "bold again");
    CHECK(muiTextBlock_Redo(service, scene.block, NULL) == mui_success && Shows(&scene, &left, 1),
          "cut again");
    CHECK(muiDestroyTextBlock(service, scene.block) == mui_success, "gone");
}

// Text a host styles once it is typed comes back so on redo, and text
// erased plain comes back plain inside a span set since.
static void TestStyledSince(muiTextService* service)
{
    static Scene scene;
    scene.service = service;
    Make(&scene, "ab", 2);
    const muiTextSpan bold = Span(2, 1, 700.0f, 0.0f);
    CHECK(muiTextBlock_Type(service, scene.block, "c", 1, NULL) == mui_success &&
              muiTextBlock_SetSpans(service, scene.block, &bold, 1) == mui_success &&
              muiTextBlock_Undo(service, scene.block, NULL) == mui_success &&
              Shows(&scene, NULL, 0) &&
              muiTextBlock_Redo(service, scene.block, NULL) == mui_success &&
              Shows(&scene, &bold, 1),
          "typed, styled, undone and redone");
    CHECK(muiTextBlock_SetSpans(service, scene.block, NULL, 0) == mui_success &&
              EraseRange(&scene, 1, 2),
          "the b erased plain");
    const muiTextSpan all = Span(0, 2, 700.0f, 0.0f);
    const muiTextSpan sides[] = {Span(0, 1, 700.0f, 0.0f), Span(2, 1, 700.0f, 0.0f)};
    CHECK(muiTextBlock_SetSpans(service, scene.block, &all, 1) == mui_success &&
              muiTextBlock_Undo(service, scene.block, NULL) == mui_success &&
              Shows(&scene, sides, 2),
          "and plain between the bold");
    CHECK(muiDestroyTextBlock(service, scene.block) == mui_success, "gone");
}

// Text brought back between two sides that would be one span, but for
// another between them in the order: joined, they would win over it.
static void TestOrderKept(muiTextService* service)
{
    static Scene scene;
    scene.service = service;
    Make(&scene, "abcd", 4);
    const muiTextSpan bold = Span(0, 4, 700.0f, 0.0f);
    const muiTextSpan since[] = {Span(1, 1, 700.0f, 0.0f), Span(0, 2, 300.0f, 0.0f),
                                 Span(0, 1, 700.0f, 0.0f)};
    const muiTextSpan back[] = {Span(3, 1, 700.0f, 0.0f), Span(0, 1, 300.0f, 0.0f),
                                Span(3, 1, 300.0f, 0.0f), Span(0, 3, 700.0f, 0.0f)};
    CHECK(muiTextBlock_SetSpans(service, scene.block, &bold, 1) == mui_success &&
              EraseRange(&scene, 1, 3) &&
              muiTextBlock_SetSpans(service, scene.block, since, 3) == mui_success &&
              muiTextBlock_Undo(service, scene.block, NULL) == mui_success &&
              Shows(&scene, back, 4),
          "the d still light");
    CHECK(muiDestroyTextBlock(service, scene.block) == mui_success, "gone");
}

// As many spans as a block holds, one around the text brought back: where
// its two sides would be one too many, the spans stay as they moved.
static void TestMostSpans(muiTextService* service)
{
    static muiTextSpan s_spans[MUI_MAX_TEXT_SPANS];
    static char s_text[MUI_MAX_TEXT_SPANS + 4];
    memset(s_text, 'x', sizeof s_text);
    static Scene scene;
    scene.service = service;
    Make(&scene, s_text, sizeof s_text);
    CHECK(EraseRange(&scene, 1, 2), "erased plain");
    s_spans[0] = Span(0, 3, 700.0f, 0.0f);
    for (uint32_t i = 1; i < MUI_MAX_TEXT_SPANS; i++)
    {
        s_spans[i] = Span(i + 2, 1, 0.0f, 1.0f);
    }
    const muiTextSpan* now = NULL;
    uint32_t count = 0;
    CHECK(muiTextBlock_SetSpans(service, scene.block, s_spans, MUI_MAX_TEXT_SPANS) == mui_success &&
              muiTextBlock_Undo(service, scene.block, NULL) == mui_success &&
              muiTextBlock_GetSpans(service, scene.block, &now, &count) == mui_success &&
              count == MUI_MAX_TEXT_SPANS && now[0].start == 0 && now[0].length == 4,
          "no more spans than a block holds");
    CHECK(muiDestroyTextBlock(service, scene.block) == mui_success, "gone");
}

// Bytes a composition parted keep their span where what is typed goes
// after the character they make once it is out.
static void TestJoinedSides(muiTextService* service)
{
    static Scene scene;
    scene.service = service;
    Make(&scene,
         "\xF0\x9F"
         "x"
         "\x91\x8D",
         5);
    const muiTextSpan red = Span(3, 2, 0.0f, 1.0f);
    const muiTextSpan moved = Span(2, 2, 0.0f, 1.0f);
    muiTextSelection letter = {2, {3, mui_affinityDownstream}};
    CHECK(muiTextBlock_SetSpans(service, scene.block, &red, 1) == mui_success &&
              muiTextBlock_Select(service, scene.block, letter) == mui_success &&
              muiTextBlock_Compose(service, scene.block, "a", 1, 1, NULL, 0, NULL) == mui_success &&
              muiTextBlock_Type(service, scene.block, "b", 1, NULL) == mui_success,
          "typed after the emoji");
    CHECK(Shows(&scene, &moved, 1), "its bytes as styled as they were");
    CHECK(muiDestroyTextBlock(service, scene.block) == mui_success, "gone");
}

static size_t s_held;

static void* Allocate(size_t size, size_t alignment, void* context)
{
    (void)alignment;
    (void)context;
    void* memory = malloc(size);
    s_held += memory != NULL ? size : 0;
    return memory;
}

static void Release(void* memory, size_t size, size_t alignment, void* context)
{
    (void)alignment;
    (void)context;
    s_held -= memory != NULL ? size : 0;
    free(memory);
}

// Typing over what was undone lets its styles go: the same edit made and
// undone again and again holds no more memory.
static void TestNothingLeft(void)
{
    muiTextServiceDef def = muiDefaultTextServiceDef();
    def.allocator = (muiAllocator){Allocate, Release, NULL};
    static Scene scene;
    CHECK(muiCreateTextService(&def, &scene.service) == mui_success, "service");
    Make(&scene, "bold", 4);
    const muiTextSpan bold = Span(0, 4, 700.0f, 0.0f);
    const muiTextSelection middle = {2, {2, mui_affinityDownstream}};
    bool well = muiTextBlock_SetSpans(scene.service, scene.block, &bold, 1) == mui_success;
    size_t held = 0;
    for (uint32_t i = 0; well && i < 2000; i++)
    {
        held = i == 20 ? s_held : held;
        well = muiTextBlock_Select(scene.service, scene.block, middle) == mui_success &&
               muiTextBlock_Type(scene.service, scene.block, "x", 1, NULL) == mui_success &&
               muiTextBlock_Undo(scene.service, scene.block, NULL) == mui_success;
    }
    CHECK(well && Shows(&scene, &bold, 1) && held != 0 && s_held == held, "no more held");
    muiDestroyTextService(scene.service);
    CHECK(s_held == 0, "all given back");
}

int main(void)
{
    muiTextServiceDef def = muiDefaultTextServiceDef();
    muiTextService* service = NULL;
    CHECK(muiCreateTextService(&def, &service) == mui_success, "service");
    TestBoldBack(service);
    TestStyledSince(service);
    TestOrderKept(service);
    TestMostSpans(service);
    TestJoinedSides(service);
    TestNothingLeft();
    for (uint32_t run = 1; run <= RUNS && s_failures < 8; run++)
    {
        TestRun(service, run);
    }
    muiDestroyTextService(service);
    return s_failures == 0 ? 0 : 1;
}
