// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// Undo against a model of it. Random runs type, paste, erase, select,
// compose as an input method does, commit, give up, undo, redo and change
// the text from outside, in any order, in emoji, combining marks, right to
// left text and bytes that are no characters, in fields of one line, of a
// number and of a maximum length too. The model keeps every step's
// whole text and selection before and after it, and knows from the guide
// where a step ends: typing at the next word, a run of deletions at
// anything else. Every undo and redo must give exactly what it kept, a
// composition given up must leave no trace, and at the end everything is
// undone and redone once more.

#include "test_harness.h"

#include "maul-ui/text.h"
#include "maul-ui/text_block.h"
#include "maul-ui/text_edit.h"
#include "maul-ui/text_editor.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum
{
    RUNS = 1500,
    OPERATIONS = 120,
    MAX_TEXT = 2048,
    MAX_STEPS = 101
};

typedef struct Text
{
    char bytes[MAX_TEXT];
    size_t length;
} Text;

// A text and what is selected in it.
typedef struct State
{
    Text text;
    size_t anchor;
    size_t caret;
} State;

// What a run of edits is of, while the next may join it.
typedef enum Run
{
    runNone = 0,
    runTyping,
    runBackward,
    runForward,
} Run;

typedef struct Model
{
    State now;
    State before[MAX_STEPS];
    State after[MAX_STEPS];
    // A step a composition made over a selection: its two sides met only
    // once the composition went, and their bytes may have joined, the caret
    // then after that character.
    bool parted[MAX_STEPS];
    uint32_t count;
    uint32_t done;
    uint32_t limit;
    muiTextEditRules rules;
    Run open;
    // Whether the last typed text ends in white space.
    bool spaced;
    // A composition shown: now is the text without it, its caret where the
    // composition begins.
    bool composing;
    Text composition;
} Model;

typedef struct Scene
{
    muiTextService* service;
    muiTextBlockId block;
    Model* model;
} Scene;

static Model s_model;
static uint32_t s_random;
static char s_steps[8192];
static size_t s_stepLength;

static uint32_t Next(uint32_t bound)
{
    s_random ^= s_random << 13;
    s_random ^= s_random >> 17;
    s_random ^= s_random << 5;
    return s_random % bound;
}

static void Note(const char* what, uint32_t a, uint32_t b)
{
    size_t left = sizeof s_steps - s_stepLength;
    int length = snprintf(s_steps + s_stepLength, left, " %s(%u,%u)", what, a, b);
    s_stepLength += length > 0 && (size_t)length < left ? (size_t)length : 0;
}

// What is typed, pasted and composed: letters, spaces and line breaks, a
// letter with a combining mark, that mark alone, emoji joined and with a
// skin tone, a flag and half of one, Hebrew, Arabic, Hangul, half a
// surrogate pair as three bytes, a lead byte and a continuation alone.
static const char* const s_pieces[] = {
    "a",
    "b",
    "word",
    " ",
    "  ",
    "\n",
    "\t",
    "e\xCC\x81",
    "\xCC\x81",
    "\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x9A\x80",
    "\xE2\x80\x8D",
    "\xF0\x9F\x91\x8D\xF0\x9F\x8F\xBD",
    "\xF0\x9F\x87\xB9\xF0\x9F\x87\xB7",
    "\xF0\x9F\x87\xB9",
    "\xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D",
    "\xD8\xB3\xD9\x84\xD8\xA7\xD9\x85",
    "\xED\x95\x9C",
    "\xED\xA0\xBD",
    "\xF0\x9F",
    "\x91\x8D",
    "1",
    "-2.5",
};

enum
{
    PIECES = sizeof s_pieces / sizeof s_pieces[0]
};

static bool IsSpace(char byte)
{
    return byte == ' ' || byte == '\n' || byte == '\t';
}

static bool Same(const Text* a, const char* bytes, size_t length)
{
    return a->length == length && memcmp(a->bytes, bytes, length) == 0;
}

// The bytes from at on that are one character: a code point's, or the most
// of one that is cut short, as Unicode groups ill-formed UTF-8.
static size_t CharacterLength(const Text* text, size_t at)
{
    const unsigned char* bytes = (const unsigned char*)text->bytes;
    unsigned lead = bytes[at];
    size_t length = lead >= 0xC2 && lead <= 0xDF   ? 2
                    : lead >= 0xE0 && lead <= 0xEF ? 3
                    : lead >= 0xF0 && lead <= 0xF4 ? 4
                                                   : 1;
    unsigned low = lead == 0xE0 ? 0xA0 : lead == 0xF0 ? 0x90 : 0x80;
    unsigned high = lead == 0xED ? 0x9F : lead == 0xF4 ? 0x8F : 0xBF;
    size_t held = 1;
    while (held < length && at + held < text->length && bytes[at + held] >= low &&
           bytes[at + held] <= high)
    {
        held++;
        low = 0x80;
        high = 0xBF;
    }
    return held;
}

// The first start of a character at or after a place, or the text's end.
static size_t Onward(const Text* text, size_t place)
{
    size_t at = 0;
    while (at < place)
    {
        at += CharacterLength(text, at);
    }
    return at;
}

// The text with the bytes from start up to end replaced.
static void Splice(Text* out, const Text* text, size_t start, size_t end, const char* bytes,
                   size_t length)
{
    memcpy(out->bytes, text->bytes, start);
    memcpy(out->bytes + start, bytes, length);
    memcpy(out->bytes + start + length, text->bytes + end, text->length - end);
    out->length = text->length - (end - start) + length;
}

static State Read(const Scene* scene)
{
    static State state;
    const char* bytes = NULL;
    size_t length = 0;
    muiTextSelection selection = {0};
    CHECK(muiTextBlock_GetText(scene->service, scene->block, &bytes, &length) == mui_success &&
              length <= MAX_TEXT &&
              muiTextBlock_GetSelection(scene->service, scene->block, &selection) == mui_success,
          "read");
    memcpy(state.text.bytes, bytes, length);
    state.text.length = length;
    state.anchor = selection.anchor;
    state.caret = selection.caret.offset;
    return state;
}

static bool SameState(const State* a, const State* b)
{
    return Same(&a->text, b->text.bytes, b->text.length) && a->anchor == b->anchor &&
           a->caret == b->caret;
}

static size_t First(const State* state)
{
    return state->anchor < state->caret ? state->anchor : state->caret;
}

static size_t Last(const State* state)
{
    return state->anchor > state->caret ? state->anchor : state->caret;
}

// Takes an edit that led to after into the model's history: into the step
// before it when it goes on with its run, else as a step of its own.
static void Record(Model* model, const State* after, Run run, bool startsWord)
{
    model->count = model->done;
    bool joins = run != runNone && model->open == run && model->done != 0 && !startsWord;
    if (model->limit == 0)
    {
        model->count = 0;
        model->done = 0;
    }
    else if (joins)
    {
        model->after[model->done - 1] = *after;
    }
    else
    {
        if (model->count == model->limit)
        {
            memmove(model->before, model->before + 1, (model->count - 1) * sizeof(State));
            memmove(model->after, model->after + 1, (model->count - 1) * sizeof(State));
            memmove(model->parted, model->parted + 1, (model->count - 1) * sizeof(bool));
            model->count--;
        }
        model->before[model->count] = model->now;
        model->after[model->count] = *after;
        model->parted[model->count] = false;
        model->count++;
        model->done = model->count;
    }
    model->now = *after;
    model->open = run;
}

// The text the block should show: the model's, and a composition in it.
static bool Agrees(const Scene* scene)
{
    const Model* model = scene->model;
    const State state = Read(scene);
    if (!model->composing)
    {
        return SameState(&state, &model->now);
    }
    static Text shown;
    Splice(&shown, &model->now.text, model->now.caret, model->now.caret, model->composition.bytes,
           model->composition.length);
    return Same(&state.text, shown.bytes, shown.length);
}

static bool AgreesOnSteps(const Scene* scene)
{
    bool undo = false;
    bool redo = false;
    return muiTextBlock_GetUndoState(scene->service, scene->block, &undo, &redo) == mui_success &&
           undo == (scene->model->done != 0) && redo == (scene->model->done != scene->model->count);
}

static void PlaceCaret(Model* model, size_t place)
{
    model->now.anchor = place;
    model->now.caret = place;
}

// Takes a composition the block no longer shows out of the model: the text
// as if it had never been, no step more, the caret where it began or after
// the character its two sides make there. With none nothing changes.
static bool Uncompose(Scene* scene)
{
    Model* model = scene->model;
    if (model->composing)
    {
        PlaceCaret(model, Onward(&model->now.text, model->now.caret));
        model->open = runNone;
        model->composing = false;
    }
    const State state = Read(scene);
    return SameState(&state, &model->now);
}

// Whether a field's rules may have let kept in of bytes: all of it, a line
// break as a space where there is one line; no more than its start under a
// maximum length; under a filter a number's characters among it, in order.
static bool MayKeep(const Model* model, const char* kept, size_t keptLength, const char* bytes,
                    size_t length)
{
    bool filtered = model->rules.filter != mui_filterNone;
    size_t at = 0;
    for (size_t i = 0; i < length && at < keptLength; i++)
    {
        bool breaks = bytes[i] == '\n' && (model->rules.flags & mui_editMultiline) == 0;
        if (kept[at] == (breaks ? ' ' : bytes[i]) &&
            (!filtered || strchr("0123456789+-.", kept[at]) != NULL))
        {
            at++;
        }
        else if (!filtered)
        {
            return false;
        }
    }
    return at == keptLength && (filtered || model->rules.maxLength != 0 || keptLength == length);
}

// Whether the block's selection is a caret at the first character's start
// from a place on.
static bool CaretAt(const State* state, size_t place)
{
    return state->anchor == state->caret && state->caret == Onward(&state->text, place);
}

// Types or pastes text: over the selection, or where a composition shown
// began, after the character its two sides make there.
static bool Put(Scene* scene, const char* bytes, size_t length, bool typed)
{
    Model* model = scene->model;
    bool changed = false;
    muiResult result =
        typed ? muiTextBlock_Type(scene->service, scene->block, bytes, length, &changed)
              : muiTextBlock_Paste(scene->service, scene->block, bytes, length, &changed);
    if (result != mui_success)
    {
        return false;
    }
    if (!changed)
    {
        // The rules let nothing in: the selection stays, a composition goes.
        return MayKeep(model, "", 0, bytes, length) && Uncompose(scene);
    }
    const State state = Read(scene);
    if (model->composing)
    {
        PlaceCaret(model, Onward(&model->now.text, model->now.caret));
    }
    size_t start = First(&model->now);
    size_t end = Last(&model->now);
    size_t rest = model->now.text.length - (end - start);
    if (state.text.length < rest || state.text.length - rest > length)
    {
        return false;
    }
    const char* kept = state.text.bytes + start;
    size_t keptLength = state.text.length - rest;
    static Text expected;
    Splice(&expected, &model->now.text, start, end, kept, keptLength);
    bool well = Same(&expected, state.text.bytes, state.text.length) &&
                MayKeep(model, kept, keptLength, bytes, length) &&
                CaretAt(&state, start + keptLength);
    bool startsWord = model->spaced && keptLength != 0 && !IsSpace(kept[0]);
    Record(model, &state, typed ? runTyping : runNone, startsWord);
    // Where bytes joined those after them the caret went on, and the run
    // ends.
    model->open = state.caret == start + keptLength ? model->open : runNone;
    model->spaced = typed && keptLength != 0 && IsSpace(kept[keptLength - 1]);
    model->composing = false;
    return well;
}

// Takes the bytes from start up to end out of the model, as a deletion of a
// kind did from the block.
static bool Erased(Scene* scene, size_t start, size_t end, Run run)
{
    Model* model = scene->model;
    const State state = Read(scene);
    static Text expected;
    Splice(&expected, &model->now.text, start, end, "", 0);
    bool well = Same(&expected, state.text.bytes, state.text.length) && CaretAt(&state, start);
    Record(model, &state, run, false);
    model->open = state.caret == start ? model->open : runNone;
    model->composing = false;
    return well;
}

// Deletes backward or forward: the selection, or what the library takes for
// one character beside the caret, or beside where a composition shown began.
static bool Erase(Scene* scene, muiTextDeletion deletion)
{
    Model* model = scene->model;
    bool backward = deletion == mui_deleteBackward;
    bool changed = false;
    if (muiTextBlock_Erase(scene->service, scene->block, deletion, &changed) != mui_success)
    {
        return false;
    }
    bool selected = model->now.anchor != model->now.caret;
    if (!changed)
    {
        return !selected && Uncompose(scene);
    }
    if (model->composing)
    {
        PlaceCaret(model, Onward(&model->now.text, model->now.caret));
    }
    size_t start = First(&model->now);
    size_t end = Last(&model->now);
    if (selected)
    {
        return Erased(scene, start, end, runNone);
    }
    size_t left = Read(scene).text.length;
    size_t gone = left < model->now.text.length ? model->now.text.length - left : 0;
    if (gone == 0 || gone > (backward ? start : model->now.text.length - start))
    {
        return false;
    }
    return backward ? Erased(scene, start - gone, start, runBackward)
                    : Erased(scene, start, start + gone, runForward);
}

// Deletes from the caret to a place, as to a word's start: the selection
// where there is one, and nothing while a composition shows.
static bool EraseTo(Scene* scene)
{
    Model* model = scene->model;
    const State shown = Read(scene);
    size_t to = Onward(&shown.text, Next((uint32_t)shown.text.length + 1));
    bool changed = false;
    if (muiTextBlock_EraseTo(scene->service, scene->block, to, &changed) != mui_success)
    {
        return false;
    }
    bool selected = model->now.anchor != model->now.caret;
    size_t caret = model->now.caret;
    if (model->composing || (!selected && to == caret))
    {
        return !changed;
    }
    return changed && (selected     ? Erased(scene, First(&model->now), Last(&model->now), runNone)
                       : to < caret ? Erased(scene, to, caret, runNone)
                                    : Erased(scene, caret, to, runNone));
}

// Selects between two places the block takes as such.
static bool Select(Scene* scene)
{
    Model* model = scene->model;
    size_t length = Read(scene).text.length;
    size_t anchor = Next((uint32_t)length + 1);
    size_t caret = Next(3) == 0 ? Next((uint32_t)length + 1) : anchor;
    muiTextSelection selection = {anchor, {caret, mui_affinityDownstream}};
    muiResult result = muiTextBlock_Select(scene->service, scene->block, selection);
    if (result == mui_success)
    {
        model->open = runNone;
        if (!model->composing)
        {
            model->now.anchor = anchor;
            model->now.caret = caret;
        }
    }
    return result == mui_success || result == mui_errorInvalid;
}

// Shows a composition, or a new one in place of the one shown.
static bool Compose(Scene* scene, const char* bytes, size_t length)
{
    Model* model = scene->model;
    bool changed = false;
    if (muiTextBlock_Compose(scene->service, scene->block, bytes, length, length, NULL, 0,
                             &changed) != mui_success ||
        !changed)
    {
        return false;
    }
    if (!model->composing && model->now.anchor != model->now.caret)
    {
        // The selection it goes over is deleted, a step of its own.
        static State after;
        size_t start = First(&model->now);
        Splice(&after.text, &model->now.text, start, Last(&model->now), "", 0);
        after.anchor = start;
        after.caret = start;
        Record(model, &after, runNone, false);
        if (model->done != 0)
        {
            model->parted[model->done - 1] = true;
        }
    }
    model->open = runNone;
    model->composing = true;
    memcpy(model->composition.bytes, bytes, length);
    model->composition.length = length;
    return true;
}

// Gives a composition up.
static bool GiveUp(Scene* scene)
{
    bool composing = scene->model->composing;
    bool changed = false;
    muiResult result =
        muiTextBlock_Compose(scene->service, scene->block, NULL, 0, 0, NULL, 0, &changed);
    return result == mui_success && changed == composing && Uncompose(scene);
}

// Undoes or redoes a step: exactly what the model kept, or nothing where
// it has none or a composition shows.
static bool Step(Scene* scene, bool back)
{
    Model* model = scene->model;
    bool changed = false;
    muiResult result = back ? muiTextBlock_Undo(scene->service, scene->block, &changed)
                            : muiTextBlock_Redo(scene->service, scene->block, &changed);
    bool has = !model->composing && (back ? model->done != 0 : model->done != model->count);
    if (has)
    {
        model->now = back ? model->before[model->done - 1] : model->after[model->done];
        if (!back && model->parted[model->done])
        {
            PlaceCaret(model, Onward(&model->now.text, model->now.caret));
        }
        model->done = back ? model->done - 1 : model->done + 1;
        model->open = runNone;
    }
    // The block takes its own selection: both ends start a character. Not
    // at every step, as selecting ends a run that an undo should have.
    if (Next(4) != 0)
    {
        return result == mui_success && changed == has;
    }
    const State state = Read(scene);
    muiTextSelection selection = {state.anchor, {state.caret, mui_affinityDownstream}};
    return result == mui_success && changed == has &&
           (!has || muiTextBlock_Select(scene->service, scene->block, selection) == mui_success);
}

// Changes the text from outside the editor, or keeps a composition as it
// is: either empties the history.
static bool FromOutside(Scene* scene, const char* bytes, size_t length)
{
    Model* model = scene->model;
    if (model->composing)
    {
        if (muiTextBlock_EndComposition(scene->service, scene->block) != mui_success)
        {
            return false;
        }
    }
    else
    {
        size_t place = Next(2) == 0 ? 0 : model->now.text.length;
        if (muiTextBlock_Replace(scene->service, scene->block, place, place, bytes, length) !=
            mui_success)
        {
            return false;
        }
    }
    model->now = Read(scene);
    model->composing = false;
    model->count = 0;
    model->done = 0;
    model->open = runNone;
    return true;
}

static bool Operate(Scene* scene)
{
    Model* model = scene->model;
    uint32_t piece = Next(PIECES);
    const char* bytes = s_pieces[piece];
    size_t length = strlen(bytes);
    // Room for what a step puts in.
    bool full = model->now.text.length + 2 * length > MAX_TEXT / 2;
    uint32_t kind = full ? 4 + Next(2) : Next(17);
    Note(kind < 4    ? "type"
         : kind == 4 ? "backspace"
         : kind == 5 ? "delete"
         : kind == 6 ? "paste"
         : kind == 7 ? "select"
         : kind < 10 ? "compose"
         : kind < 12 ? "give-up"
         : kind < 14 ? "undo"
         : kind < 15 ? "redo"
         : kind < 16 ? "outside"
                     : "erase-to",
         kind, piece);
    switch (kind)
    {
    case 0:
    case 1:
    case 2:
    case 3:
        return Put(scene, bytes, length, true);
    case 4:
        return Erase(scene, mui_deleteBackward);
    case 5:
        return Erase(scene, mui_deleteForward);
    case 6:
        return Put(scene, bytes, length, false);
    case 7:
        return Select(scene);
    case 8:
    case 9:
        return Compose(scene, bytes, length);
    case 10:
    case 11:
        return GiveUp(scene);
    case 12:
    case 13:
        return Step(scene, true);
    case 14:
        return Step(scene, false);
    case 15:
        return Next(6) == 0 ? FromOutside(scene, bytes, length) : Step(scene, true);
    default:
        return EraseTo(scene);
    }
}

static bool Check(const Scene* scene, uint32_t run, bool well)
{
    const char* wrong = !well                   ? "the call's answer"
                        : !Agrees(scene)        ? "the text or the selection"
                        : !AgreesOnSteps(scene) ? "what can be undone or redone"
                                                : NULL;
    if (wrong != NULL)
    {
        const State state = Read(scene);
        printf("run %u, limit %u, flags %u, filter %d, most %u: %s;%s\n", run, scene->model->limit,
               scene->model->rules.flags, scene->model->rules.filter, scene->model->rules.maxLength,
               wrong, s_steps);
        printf("text of %zu, selected %zu to %zu; the model's of %zu, %zu to %zu%s\n",
               state.text.length, state.anchor, state.caret, scene->model->now.text.length,
               scene->model->now.anchor, scene->model->now.caret,
               scene->model->composing ? ", composing" : "");
        CHECK(false, "undo as the model keeps it");
    }
    return wrong == NULL;
}

static void TestRun(muiTextService* service, uint32_t run)
{
    static const uint32_t s_limits[] = {100, 100, 100, 3, 1, 0};
    s_random = run * 2654435769u + 1;
    s_stepLength = 0;
    s_steps[0] = 0;
    Scene scene = {.service = service, .model = &s_model};
    s_model.count = 0;
    s_model.done = 0;
    s_model.open = runNone;
    s_model.spaced = false;
    s_model.composing = false;
    s_model.limit = s_limits[Next(sizeof s_limits / sizeof s_limits[0])];
    muiTextEditRules rules = muiDefaultTextEditRules();
    rules.flags = Next(3) == 0 ? 0 : mui_editMultiline;
    rules.filter = Next(6) == 0 ? mui_filterDecimal : mui_filterNone;
    rules.maxLength = Next(4) == 0 ? 12 : 0;
    rules.undoLimit = s_model.limit;
    s_model.rules = rules;
    muiTextBlockDef def = muiDefaultTextBlockDef();
    def.text = rules.filter != mui_filterNone ? "12" : "two words";
    def.length = strlen(def.text);
    CHECK(muiCreateTextBlock(service, &def, &scene.block) == mui_success &&
              muiTextBlock_SetEditing(service, scene.block, &rules) == mui_success,
          "block");
    s_model.now = Read(&scene);
    bool well = true;
    for (uint32_t i = 0; well && i < OPERATIONS; i++)
    {
        bool answer = Operate(&scene);
        well = Check(&scene, run, answer);
    }
    // Everything undone, and everything redone.
    Note("give-up-all", 0, 0);
    well = well && Check(&scene, run, GiveUp(&scene));
    for (int back = 1; back >= 0; back--)
    {
        for (uint32_t i = 0; well && i < MAX_STEPS; i++)
        {
            Note(back != 0 ? "undo" : "redo", i, 0);
            well = Check(&scene, run, Step(&scene, back != 0));
        }
    }
    CHECK(muiDestroyTextBlock(service, scene.block) == mui_success, "gone");
}

// The two halves of an emoji's bytes around a letter: composed over and
// given up, they meet, and the caret goes after the emoji, on redo too.
static void TestSidesJoin(muiTextService* service)
{
    muiTextBlockDef def = muiDefaultTextBlockDef();
    def.text = "\xF0\x9F"
               "x"
               "\x91\x8D";
    def.length = 5;
    muiTextEditRules rules = muiDefaultTextEditRules();
    Scene scene = {.service = service};
    muiTextSelection letter = {2, {3, mui_affinityDownstream}};
    bool changed = false;
    CHECK(muiCreateTextBlock(service, &def, &scene.block) == mui_success &&
              muiTextBlock_SetEditing(service, scene.block, &rules) == mui_success &&
              muiTextBlock_Select(service, scene.block, letter) == mui_success &&
              muiTextBlock_Compose(service, scene.block, "a", 1, 1, NULL, 0, NULL) == mui_success &&
              muiTextBlock_Compose(service, scene.block, NULL, 0, 0, NULL, 0, NULL) == mui_success,
          "composed over the letter and given up");
    CHECK(Read(&scene).text.length == 4 && Read(&scene).caret == 4, "after the emoji");
    CHECK(muiTextBlock_Undo(service, scene.block, &changed) == mui_success && changed &&
              Read(&scene).text.length == 5 && Read(&scene).anchor == 2 && Read(&scene).caret == 3,
          "the letter back, selected");
    CHECK(muiTextBlock_Redo(service, scene.block, &changed) == mui_success && changed &&
              Read(&scene).text.length == 4 && Read(&scene).caret == 4,
          "after the emoji again");
    CHECK(muiDestroyTextBlock(service, scene.block) == mui_success, "gone");
}

int main(void)
{
    muiTextServiceDef def = muiDefaultTextServiceDef();
    muiTextService* service = NULL;
    CHECK(muiCreateTextService(&def, &service) == mui_success, "service");
    TestSidesJoin(service);
    for (uint32_t run = 1; run <= RUNS && s_failures < 12; run++)
    {
        TestRun(service, run);
    }
    muiDestroyTextService(service);
    return s_failures == 0 ? 0 : 1;
}
