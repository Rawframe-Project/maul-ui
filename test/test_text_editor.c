// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// The text editor: typing undone word by word and deletions in runs, redo
// dropped by a new edit, the undo limit, a field's rules (read-only,
// password, single line, number filters, a maximum length), text changed
// elsewhere, and presses, drags and moves through laid-out text.

#include "test_harness.h"

#include "maul-ui/context.h"
#include "maul-ui/draw.h"
#include "maul-ui/font.h"
#include "maul-ui/layout.h"
#include "maul-ui/node.h"
#include "maul-ui/style.h"
#include "maul-ui/text.h"
#include "maul-ui/text_block.h"
#include "maul-ui/text_edit.h"
#include "maul-ui/text_editor.h"
#include "maul-ui/text_style.h"

#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "ahem.inc"

static const muiNodeId s_nullNode = {0, 0};
// All of a node shown, for reading its lines, words and clusters.
static const muiRect s_everything = {0.0f, 0.0f, 1e6f, 1e6f};

typedef struct Scene
{
    muiTextService* service;
    muiContext* context;
    muiTextHost host;
    muiTextBlockId block;
    muiNodeId node;
} Scene;

// A service with Ahem at size 10, a block of text editing under rules,
// and a root node 1000 wide showing it.
static Scene MakeScene(const char* text, muiTextEditFlags flags)
{
    Scene scene = {0};
    muiTextServiceDef def = muiDefaultTextServiceDef();
    CHECK(muiCreateTextService(&def, &scene.service) == mui_success, "service");
    muiFontDef font = muiDefaultFontDef();
    font.data = s_ahem;
    font.size = sizeof s_ahem;
    muiFontId fontId = {0, 0};
    CHECK(muiCreateFont(scene.service, &font, &fontId) == mui_success &&
              muiTextService_SetDefaultFont(scene.service, fontId) == mui_success,
          "the default font");
    muiContextDef context = muiDefaultContextDef();
    CHECK(muiCreateContext(&context, &scene.context) == mui_success, "context");
    scene.host = (muiTextHost){scene.service, scene.context};
    muiTextBlockDef blockDef = muiDefaultTextBlockDef();
    blockDef.text = text;
    blockDef.length = strlen(text);
    CHECK(muiCreateTextBlock(scene.service, &blockDef, &scene.block) == mui_success, "block");
    muiTextEditRules edit = muiDefaultTextEditRules();
    edit.flags = flags;
    CHECK(muiTextBlock_SetEditing(scene.service, scene.block, &edit) == mui_success, "editing");
    muiNodeDef node = muiDefaultNodeDef();
    node.hostKey = muiTextBlock_GetKey(scene.block);
    scene.node = s_nullNode;
    CHECK(muiCreateNode(scene.context, &node, &scene.node) == mui_success, "node");
    muiLayoutStyle layout = muiDefaultLayoutStyle();
    layout.content = mui_contentHost;
    muiTextStyle style = muiDefaultTextStyle();
    style.size = (muiDimension){0.0f, 10.0f, mui_dimensionValue};
    CHECK(muiNode_SetLayoutValues(scene.context, scene.node, &layout,
                                  MUI_PROPERTY_BIT(mui_propertyContent)) == mui_success &&
              muiNode_SetTextValues(scene.context, scene.node, &style,
                                    MUI_PROPERTY_BIT(mui_propertyFontSize)) == mui_success,
          "host content");
    return scene;
}

static void FreeScene(Scene* scene)
{
    muiDestroyContext(scene->context);
    muiDestroyTextService(scene->service);
}

static void Layout(Scene* scene)
{
    const muiLayoutInput layout = {1000.0f, 1000.0f, muiMeasureText, &scene->host,
                                   0,       NULL,    {0, 0, 0, 0}};
    CHECK(muiNode_MarkContentChanged(scene->context, scene->node) == mui_success &&
              muiNode_ComputeLayout(scene->context, scene->node, &layout) == mui_success,
          "laid out");
}

static bool Holds(const Scene* scene, const char* expected)
{
    const char* text = NULL;
    size_t length = 0;
    return muiTextBlock_GetText(scene->service, scene->block, &text, &length) == mui_success &&
           length == strlen(expected) && memcmp(text, expected, length) == 0;
}

static muiTextSelection Selection(const Scene* scene)
{
    muiTextSelection selection = {0};
    CHECK(muiTextBlock_GetSelection(scene->service, scene->block, &selection) == mui_success,
          "a selection");
    return selection;
}

static bool Selects(const Scene* scene, uint32_t anchor, uint32_t caret)
{
    muiTextSelection selection = Selection(scene);
    return selection.anchor == anchor && selection.caret.offset == caret;
}

static void Type(Scene* scene, const char* text)
{
    CHECK(muiTextBlock_Type(scene->service, scene->block, text, strlen(text), NULL) == mui_success,
          "typed");
}

static void Paste(Scene* scene, const char* text)
{
    CHECK(muiTextBlock_Paste(scene->service, scene->block, text, strlen(text), NULL) == mui_success,
          "pasted");
}

static bool Undo(Scene* scene)
{
    bool changed = false;
    return muiTextBlock_Undo(scene->service, scene->block, &changed) == mui_success && changed;
}

static bool Redo(Scene* scene)
{
    bool changed = false;
    return muiTextBlock_Redo(scene->service, scene->block, &changed) == mui_success && changed;
}

static void Select(Scene* scene, uint32_t anchor, uint32_t caret)
{
    const muiTextSelection selection = {anchor, {caret, mui_affinityDownstream}};
    CHECK(muiTextBlock_Select(scene->service, scene->block, selection) == mui_success, "selected");
}

static void TestCalls(void)
{
    Scene scene = MakeScene("abc", 0);
    muiTextEditRules def = muiDefaultTextEditRules();
    CHECK(def.flags == 0 && def.filter == mui_filterNone && def.purpose == mui_purposeText &&
              def.maxLength == 0 && def.undoLimit == 100,
          "the default rules");
    muiInputPurpose purpose = mui_purposeUrl;
    CHECK(muiTextBlock_GetInputPurpose(scene.service, scene.block, &purpose) == mui_success &&
              purpose == mui_purposeText,
          "plain text");
    def.purpose = mui_purposeEmail;
    CHECK(muiTextBlock_SetEditing(scene.service, scene.block, &def) == mui_success &&
              muiTextBlock_GetInputPurpose(scene.service, scene.block, &purpose) == mui_success &&
              purpose == mui_purposeEmail,
          "an email");
    def.filter = mui_filterDecimal;
    CHECK(muiTextBlock_SetEditing(scene.service, scene.block, &def) == mui_success &&
              muiTextBlock_GetInputPurpose(scene.service, scene.block, &purpose) == mui_success &&
              purpose == mui_purposeNumber,
          "a number filter, a number");
    def.flags = mui_editPassword;
    CHECK(muiTextBlock_SetEditing(scene.service, scene.block, &def) == mui_success &&
              muiTextBlock_GetInputPurpose(scene.service, scene.block, &purpose) == mui_success &&
              purpose == mui_purposePassword,
          "a password first");
    def = muiDefaultTextEditRules();
    def.purpose = 5;
    CHECK(muiTextBlock_SetEditing(scene.service, scene.block, &def) == mui_errorInvalid,
          "a purpose out of range");
    def = muiDefaultTextEditRules();
    CHECK(muiTextBlock_SetEditing(scene.service, scene.block, &def) == mui_success &&
              Selects(&scene, 3, 3),
          "editing again, the caret at the end");
    CHECK(Selects(&scene, 3, 3), "the caret at the end");
    def.flags = 8;
    CHECK(muiTextBlock_SetEditing(scene.service, scene.block, &def) == mui_errorInvalid,
          "a flag out of range");
    def.flags = 0;
    def.filter = 3;
    CHECK(muiTextBlock_SetEditing(scene.service, scene.block, &def) == mui_errorInvalid,
          "a filter out of range");
    CHECK(muiTextBlock_Select(scene.service, scene.block,
                              (muiTextSelection){4, {0, mui_affinityDownstream}}) ==
              mui_errorInvalid,
          "past the text");
    // Where size_t has 64 bits, 2^32 + 1 is past the text, not 1.
    if (sizeof(size_t) > sizeof(uint32_t))
    {
        const size_t far = (size_t)UINT32_MAX + 2;
        CHECK(muiTextBlock_Select(scene.service, scene.block,
                                  (muiTextSelection){far, {far, mui_affinityDownstream}}) ==
                      mui_errorInvalid &&
                  Selects(&scene, 3, 3),
              "past 32 bits");
    }
    def.filter = mui_filterNone;
    muiTextBlockId other = {0, 0};
    muiTextBlockDef blockDef = muiDefaultTextBlockDef();
    blockDef.text = "\xC3\xA9";
    blockDef.length = 2;
    CHECK(muiCreateTextBlock(scene.service, &blockDef, &other) == mui_success, "another");
    muiTextSelection selection;
    CHECK(muiTextBlock_GetSelection(scene.service, other, &selection) == mui_errorState,
          "a block not editing");
    CHECK(muiTextBlock_SetEditing(scene.service, other, &def) == mui_success &&
              muiTextBlock_Select(scene.service, other,
                                  (muiTextSelection){1, {0, mui_affinityDownstream}}) ==
                  mui_errorInvalid,
          "inside a character");
    CHECK(muiTextBlock_SetEditing(scene.service, other, NULL) == mui_errorInvalid, "no rules");
    CHECK(muiTextBlock_ClearEditing(scene.service, other) == mui_success &&
              muiTextBlock_GetSelection(scene.service, other, &selection) == mui_errorState &&
              muiTextBlock_ClearEditing(scene.service, other) == mui_success,
          "editing ended, and again");
    CHECK(muiTextBlock_ClearEditing(NULL, other) == mui_errorInvalid &&
              muiTextBlock_ClearEditing(scene.service, (muiTextBlockId){0}) == mui_errorInvalid,
          "clearing refused");
    CHECK(muiTextBlock_Type(scene.service, scene.block, NULL, 1, NULL) == mui_errorInvalid,
          "no text");
    CHECK(muiTextBlock_Erase(scene.service, scene.block, 2, NULL) == mui_errorInvalid,
          "a deletion out of range");
    CHECK(muiDestroyTextBlock(scene.service, other) == mui_success &&
              muiTextBlock_Type(scene.service, other, "a", 1, NULL) == mui_errorStale &&
              muiTextBlock_SetEditing(scene.service, other, &def) == mui_errorStale &&
              muiTextBlock_ClearEditing(scene.service, other) == mui_errorStale &&
              muiTextBlock_SetSpans(scene.service, other, NULL, 0) == mui_errorStale,
          "a block gone");
    const muiTextHost noContext = {scene.service, NULL};
    CHECK(muiNode_MoveEditCaret(&noContext, scene.node, mui_moveRight, false) == mui_errorInvalid,
          "a host without its context");
    FreeScene(&scene);
}

// Typing goes back a word at a time; a moved caret starts a new edit;
// a new edit drops what was undone.
static void TestTyping(void)
{
    Scene scene = MakeScene("", 0);
    const char* keys[] = {"a", "b", " ", "c", "d"};
    for (int i = 0; i < 5; i++)
    {
        Type(&scene, keys[i]);
    }
    CHECK(Holds(&scene, "ab cd") && Selects(&scene, 5, 5), "typed");
    CHECK(Undo(&scene) && Holds(&scene, "ab ") && Selects(&scene, 3, 3), "the second word");
    CHECK(Undo(&scene) && Holds(&scene, "") && Selects(&scene, 0, 0), "the first word");
    CHECK(!Undo(&scene), "nothing more");
    CHECK(Redo(&scene) && Redo(&scene) && Holds(&scene, "ab cd") && !Redo(&scene), "redone");
    Select(&scene, 0, 0);
    Type(&scene, "x");
    Type(&scene, "y");
    CHECK(Holds(&scene, "xyab cd"), "typed at the start");
    Select(&scene, 7, 7);
    Type(&scene, "z");
    CHECK(Undo(&scene) && Holds(&scene, "xyab cd"), "a moved caret, a new edit");
    CHECK(Undo(&scene) && Holds(&scene, "ab cd"), "the typing before it whole");
    Select(&scene, 5, 5);
    Type(&scene, "q");
    bool undo = false;
    bool redo = true;
    CHECK(muiTextBlock_GetUndoState(scene.service, scene.block, &undo, &redo) == mui_success &&
              undo && !redo && !Redo(&scene),
          "what was undone dropped");
    // Typing over a selection comes back with it.
    Select(&scene, 0, 2);
    Type(&scene, "X");
    CHECK(Holds(&scene, "X cdq"), "replaced");
    CHECK(Undo(&scene) && Holds(&scene, "ab cdq") && Selects(&scene, 0, 2), "the selection back");
    FreeScene(&scene);
    // After a character of more than one byte, as after any letter, typing
    // goes on in the same word; after a no-break space, U+00A0, it starts
    // a new one.
    scene = MakeScene("", 0);
    Type(&scene, "\xC3\xA9");
    Type(&scene, "b");
    Type(&scene, "\xC2\xA0");
    Type(&scene, "c");
    CHECK(Holds(&scene, "\xC3\xA9"
                        "b\xC2\xA0"
                        "c") &&
              Undo(&scene) &&
              Holds(&scene, "\xC3\xA9"
                            "b\xC2\xA0") &&
              Undo(&scene) && Holds(&scene, ""),
          "words after characters of two bytes");
    FreeScene(&scene);
}

// Backspaces and forward deletions go back in runs; a paste alone.
static void TestDeleting(void)
{
    Scene scene = MakeScene("hello world", 0);
    for (int i = 0; i < 3; i++)
    {
        CHECK(muiTextBlock_Erase(scene.service, scene.block, mui_deleteBackward, NULL) ==
                  mui_success,
              "backspace");
    }
    CHECK(Holds(&scene, "hello wo"), "three back");
    Select(&scene, 0, 0);
    for (int i = 0; i < 2; i++)
    {
        CHECK(muiTextBlock_Erase(scene.service, scene.block, mui_deleteForward, NULL) ==
                  mui_success,
              "delete");
    }
    CHECK(Holds(&scene, "llo wo"), "two forward");
    CHECK(Undo(&scene) && Holds(&scene, "hello wo") && Selects(&scene, 0, 0), "forward run");
    CHECK(Undo(&scene) && Holds(&scene, "hello world") && Selects(&scene, 11, 11), "back run");
    bool changed = true;
    CHECK(muiTextBlock_Erase(scene.service, scene.block, mui_deleteForward, &changed) ==
                  mui_success &&
              !changed,
          "nothing past the end");
    CHECK(muiTextBlock_EraseTo(scene.service, scene.block, 6, &changed) == mui_success && changed &&
              Holds(&scene, "hello "),
          "to a word's start");
    Paste(&scene, "there");
    Paste(&scene, "!");
    CHECK(Undo(&scene) && Holds(&scene, "hello there"), "a paste alone");
    FreeScene(&scene);
}

static void TestLimit(void)
{
    Scene scene = MakeScene("", 0);
    muiTextEditRules def = muiDefaultTextEditRules();
    def.undoLimit = 2;
    CHECK(muiTextBlock_SetEditing(scene.service, scene.block, &def) == mui_success, "limited");
    Paste(&scene, "a");
    Paste(&scene, "b");
    Paste(&scene, "c");
    CHECK(Undo(&scene) && Undo(&scene) && !Undo(&scene) && Holds(&scene, "a"), "two kept");
    CHECK(Redo(&scene) && Redo(&scene) && Holds(&scene, "abc"), "and redone");
    def.undoLimit = 0;
    CHECK(muiTextBlock_SetEditing(scene.service, scene.block, &def) == mui_success, "none");
    Paste(&scene, "d");
    CHECK(!Undo(&scene) && Holds(&scene, "abcd"), "nothing kept");
    FreeScene(&scene);
}

static void TestRules(void)
{
    Scene scene = MakeScene("secret", mui_editReadOnly | mui_editPassword);
    bool changed = true;
    CHECK(muiTextBlock_Type(scene.service, scene.block, "x", 1, &changed) == mui_success &&
              !changed && Holds(&scene, "secret"),
          "read-only");
    Select(&scene, 0, 6);
    const char* text = NULL;
    size_t length = 1;
    CHECK(muiTextBlock_GetSelectedText(scene.service, scene.block, &text, &length) == mui_success &&
              length == 0,
          "a password copies nothing");
    FreeScene(&scene);

    scene = MakeScene("", 0);
    Paste(&scene, "a\r\nb\nc\xE2\x80\xA8"
                  "d\x08\x7F");
    CHECK(Holds(&scene, "a b c d"), "a single line: breaks as spaces, controls gone");
    FreeScene(&scene);
    scene = MakeScene("", mui_editMultiline);
    Paste(&scene, "a\r\nb\x01");
    CHECK(Holds(&scene, "a\r\nb"), "lines kept");
    Select(&scene, 0, 4);
    CHECK(muiTextBlock_GetSelectedText(scene.service, scene.block, &text, &length) == mui_success &&
              length == 4 && memcmp(text, "a\r\nb", 4) == 0,
          "the selected text");
    FreeScene(&scene);
}

static void Filtered(muiTextFilter filter, const char* start, const char* typed, uint32_t caret,
                     const char* expected)
{
    Scene scene = MakeScene(start, 0);
    muiTextEditRules def = muiDefaultTextEditRules();
    def.filter = filter;
    CHECK(muiTextBlock_SetEditing(scene.service, scene.block, &def) == mui_success, "a filter");
    Select(&scene, caret, caret);
    for (const char* at = typed; *at != '\0'; at++)
    {
        CHECK(muiTextBlock_Type(scene.service, scene.block, at, 1, NULL) == mui_success, "typed");
    }
    CHECK(Holds(&scene, expected), expected);
    FreeScene(&scene);
}

static void TestFilters(void)
{
    Filtered(mui_filterInteger, "", "-12a3.4-", 0, "-1234");
    Filtered(mui_filterInteger, "-5", "+3", 0, "-5");
    Filtered(mui_filterDecimal, "", "+1.2.3", 0, "+1.23");
    Filtered(mui_filterDecimal, "1.5", ".9", 1, "19.5");
    Filtered(mui_filterDecimal, "", "-.5", 0, "-.5");
    // A selection nothing typed may replace stays.
    Scene scene = MakeScene("12", 0);
    muiTextEditRules def = muiDefaultTextEditRules();
    def.filter = mui_filterInteger;
    CHECK(muiTextBlock_SetEditing(scene.service, scene.block, &def) == mui_success, "a filter");
    Select(&scene, 0, 2);
    Type(&scene, "a");
    CHECK(Holds(&scene, "12") && Selects(&scene, 0, 2), "the selection kept");
    FreeScene(&scene);
}

static void TestLength(void)
{
    Scene scene = MakeScene("", 0);
    muiTextEditRules def = muiDefaultTextEditRules();
    def.maxLength = 3;
    CHECK(muiTextBlock_SetEditing(scene.service, scene.block, &def) == mui_success, "limited");
    // e and a combining acute are one cluster.
    Paste(&scene, "ae\xCC\x81"
                  "bc");
    CHECK(Holds(&scene, "ae\xCC\x81"
                        "b"),
          "cut to three clusters");
    bool changed = true;
    CHECK(muiTextBlock_Type(scene.service, scene.block, "d", 1, &changed) == mui_success &&
              !changed,
          "full");
    Select(&scene, 0, 1);
    Type(&scene, "xy");
    CHECK(Holds(&scene, "xe\xCC\x81"
                        "b"),
          "over a selection, as much as fits");
    FreeScene(&scene);
}

// Text changed elsewhere empties the history, the selection kept in it.
static void TestElsewhere(void)
{
    Scene scene = MakeScene("", 0);
    Type(&scene, "hello");
    CHECK(muiTextBlock_SetText(scene.service, scene.block, "hi", 2) == mui_success, "set");
    bool undo = true;
    bool redo = true;
    CHECK(muiTextBlock_GetUndoState(scene.service, scene.block, &undo, &redo) == mui_success &&
              !undo && !redo && Selects(&scene, 2, 2),
          "history gone, the caret kept within");
    FreeScene(&scene);
}

// A paragraph ends only at a separator, not at another character led by
// the line separator's first byte, E2.
static void TestParagraphSeparators(void)
{
    // The dagger, U+2020, shares the separators' first two bytes.
    Scene scene = MakeScene("a\xE2\x82\xAC"
                            "\xE2\x80\xA0"
                            "b\xE2\x80\xA8"
                            "c",
                            mui_editMultiline);
    Layout(&scene);
    CHECK(muiNode_HandleEditPress(&scene.host, scene.node, 1.0f, 5.0f, 3, false) == mui_success &&
              Selects(&scene, 0, 12),
          "a triple click: the line separator inside the paragraph, to the text's end");
    FreeScene(&scene);
    // U+2029 ends a paragraph; VT and FF break a line inside one.
    scene = MakeScene("a\vb\fc\xE2\x80\xA9"
                      "d",
                      mui_editMultiline);
    Layout(&scene);
    CHECK(muiNode_HandleEditPress(&scene.host, scene.node, 1.0f, 5.0f, 3, false) == mui_success &&
              Selects(&scene, 0, 5),
          "a triple click up to the paragraph separator, past VT and FF");
    FreeScene(&scene);
    // NEL, U+0085, separates paragraphs too.
    scene = MakeScene("ab\xC2\x85"
                      "cd",
                      mui_editMultiline);
    Layout(&scene);
    CHECK(muiNode_HandleEditPress(&scene.host, scene.node, 1.0f, 5.0f, 3, false) == mui_success &&
              Selects(&scene, 0, 2),
          "a triple click up to NEL");
    FreeScene(&scene);
}

// Stray UTF-8 continuation bytes are characters of their own, as the
// U+FFFD each is laid out as; a byte inside a sequence is not. Text that
// starts with one keeps a selection within it (found by fuzz_text: the
// selection, pulled back from inside such a byte, wrapped past 0 and
// took minutes).
static void TestStrayBytes(void)
{
    Scene scene = MakeScene("ab", mui_editMultiline);
    Select(&scene, 1, 1);
    CHECK(muiTextBlock_SetText(scene.service, scene.block, "\x80\xBF", 2) == mui_success &&
              Selects(&scene, 1, 1),
          "the selection kept at the second stray byte");
    CHECK(muiTextBlock_Select(scene.service, scene.block,
                              (muiTextSelection){0, {2, mui_affinityDownstream}}) == mui_success,
          "each stray byte a character");
    CHECK(muiTextBlock_SetText(scene.service, scene.block, "\xC3\xA9\xE2\x82\x82\x82", 6) ==
                  mui_success &&
              muiTextBlock_Select(scene.service, scene.block,
                                  (muiTextSelection){1, {1, mui_affinityDownstream}}) ==
                  mui_errorInvalid &&
              muiTextBlock_Select(scene.service, scene.block,
                                  (muiTextSelection){2, {5, mui_affinityDownstream}}) ==
                  mui_success &&
              muiTextBlock_Select(scene.service, scene.block,
                                  (muiTextSelection){4, {4, mui_affinityDownstream}}) ==
                  mui_errorInvalid,
          "inside a sequence is not a start; past one, a stray byte is");
    FreeScene(&scene);
}

static bool Erases(Scene* scene, muiTextDeletion deletion)
{
    bool changed = false;
    return muiTextBlock_Erase(scene->service, scene->block, deletion, &changed) == mui_success &&
           changed;
}

// Bytes an edit puts beside others can join them into one character, its
// maximal ill-formed subpart: the caret goes after it, never inside, the
// run of edits ends there, and undo and redo give the text back with the
// caret on a character's start (found by fuzz_text).
static void TestJoinedBytes(void)
{
    // E6 typed before 97: E6 97 is one character, 1 to 3.
    Scene scene = MakeScene("a\x97", 0);
    Select(&scene, 1, 1);
    Type(&scene, "\xE6");
    CHECK(Holds(&scene, "a\xE6\x97") && Selects(&scene, 3, 3), "typed: after the character");
    CHECK(Undo(&scene) && Holds(&scene, "a\x97") && Selects(&scene, 1, 1) && Redo(&scene) &&
              Holds(&scene, "a\xE6\x97") && Selects(&scene, 3, 3),
          "undone and redone");
    // A word typed before 8A: E2 8A is one character, 2 to 4; what is
    // typed next is an edit of its own.
    FreeScene(&scene);
    scene = MakeScene("\x8A"
                      "ee",
                      0);
    Select(&scene, 0, 0);
    Type(&scene, "ur\xE2");
    CHECK(Holds(&scene, "ur\xE2\x8A"
                        "ee") &&
              Selects(&scene, 4, 4),
          "a word ending in a lead");
    Type(&scene, "x");
    CHECK(Holds(&scene, "ur\xE2\x8Ax"
                        "ee") &&
              Undo(&scene) &&
              Holds(&scene, "ur\xE2\x8A"
                            "ee") &&
              Selects(&scene, 4, 4) && Undo(&scene) &&
              Holds(&scene, "\x8A"
                            "ee") &&
              Selects(&scene, 0, 0),
          "the run ended at the character");
    FreeScene(&scene);
    // A deleted between F0 9F and 91: F0 9F 91 is one character, 0 to 3,
    // and a deletion after that is an edit of its own, back or forward.
    scene = MakeScene("\xF0\x9F"
                      "A\x91Z",
                      0);
    Select(&scene, 3, 3);
    CHECK(Erases(&scene, mui_deleteBackward) && Holds(&scene, "\xF0\x9F\x91Z") &&
              Selects(&scene, 3, 3),
          "a backspace joining both sides");
    CHECK(Erases(&scene, mui_deleteBackward) && Holds(&scene, "Z") && Selects(&scene, 0, 0) &&
              Undo(&scene) && Holds(&scene, "\xF0\x9F\x91Z") && Selects(&scene, 3, 3) &&
              Undo(&scene) &&
              Holds(&scene, "\xF0\x9F"
                            "A\x91Z") &&
              Selects(&scene, 3, 3),
          "backspaces undone one by one");
    Select(&scene, 2, 2);
    CHECK(Erases(&scene, mui_deleteForward) && Holds(&scene, "\xF0\x9F\x91Z") &&
              Selects(&scene, 3, 3) && Erases(&scene, mui_deleteForward) &&
              Holds(&scene, "\xF0\x9F\x91") && Undo(&scene) && Holds(&scene, "\xF0\x9F\x91Z") &&
              Selects(&scene, 3, 3) && Undo(&scene) &&
              Holds(&scene, "\xF0\x9F"
                            "A\x91Z") &&
              Selects(&scene, 2, 2),
          "deletions forward undone one by one");
    FreeScene(&scene);
    // A composition ending in E6 before 97, its caret at its end.
    scene = MakeScene("a\x97", 0);
    Select(&scene, 1, 1);
    CHECK(muiTextBlock_Compose(scene.service, scene.block, "\xE6", 1, 1, NULL, 0, NULL) ==
                  mui_success &&
              Holds(&scene, "a\xE6\x97") && Selects(&scene, 3, 3),
          "a composition's caret after the character");
    FreeScene(&scene);
    // A composition between E3 and 81 8B, the E3 put before it by the
    // host, taken out by an edit: E3 81 8B is one character, 0 to 3, and
    // the edit lands after it (found by fuzz_text: the caret inside it).
    for (int erase = 0; erase < 3; erase++)
    {
        scene = MakeScene(erase == 2 ? "a\x81\x8Bz" : "a\x81\x8B", 0);
        Select(&scene, 1, 1);
        CHECK(muiTextBlock_Compose(scene.service, scene.block, "x", 1, 1, NULL, 0, NULL) ==
                      mui_success &&
                  muiTextBlock_Replace(scene.service, scene.block, 0, 1, "\xE3", 1) ==
                      mui_success &&
                  Holds(&scene, erase == 2 ? "\xE3x\x81\x8Bz" : "\xE3x\x81\x8B"),
              "a lead put before the composition");
        if (erase == 2)
        {
            CHECK(Erases(&scene, mui_deleteForward) && Holds(&scene, "\xE3\x81\x8B") &&
                      Selects(&scene, 3, 3) && Undo(&scene) && Holds(&scene, "\xE3\x81\x8Bz") &&
                      Selects(&scene, 3, 3),
                  "a deletion forward after the joined character");
        }
        else if (erase != 0)
        {
            CHECK(Erases(&scene, mui_deleteBackward) && Holds(&scene, "") && Selects(&scene, 0, 0),
                  "a backspace erasing the joined character");
        }
        else
        {
            Type(&scene, "y");
            CHECK(Holds(&scene, "\xE3\x81\x8By") && Selects(&scene, 4, 4),
                  "typed after the joined character");
        }
        FreeScene(&scene);
    }
    // A composition that is the whole text, a deletion beside it: the
    // text without it is empty, and the deletion takes the composition
    // alone (found by fuzz_text: a copy into scratch never reserved).
    for (int forward = 0; forward < 2; forward++)
    {
        scene = MakeScene("", 0);
        bool changed = true;
        size_t start = 1;
        size_t shown = 1;
        muiTextDeletion deletion = forward != 0 ? mui_deleteForward : mui_deleteBackward;
        CHECK(muiTextBlock_Compose(scene.service, scene.block, "x", 1, 1, NULL, 0, NULL) ==
                      mui_success &&
                  muiTextBlock_Erase(scene.service, scene.block, deletion, &changed) ==
                      mui_success &&
                  !changed && Holds(&scene, "") && Selects(&scene, 0, 0) &&
                  muiTextBlock_GetComposition(scene.service, scene.block, &start, &shown) ==
                      mui_success &&
                  shown == 0,
              "a deletion beside a composition that is the whole text");
        FreeScene(&scene);
    }
}

// An edit ends a press: a drag after the text changed extends from the
// selection, never from the press's paragraph in the old text (found by
// fuzz_text: an anchor past the text's end).
static void TestDragAfterAnEdit(void)
{
    Scene scene = MakeScene("ab cd\nef gh", mui_editMultiline);
    Layout(&scene);
    CHECK(muiNode_HandleEditPress(&scene.host, scene.node, 15.0f, 15.0f, 3, false) == mui_success &&
              Selects(&scene, 6, 11),
          "a triple click, the second paragraph");
    Select(&scene, 0, 11);
    bool changed = false;
    CHECK(muiTextBlock_Erase(scene.service, scene.block, mui_deleteBackward, &changed) ==
                  mui_success &&
              changed,
          "all of it erased");
    Layout(&scene);
    CHECK(muiNode_HandleEditDrag(&scene.host, scene.node, 5.0f, 5.0f) == mui_success &&
              Selects(&scene, 0, 0),
          "a drag in the empty text");
    FreeScene(&scene);
}

// Words and paragraphs around a press anywhere in the text, its end
// included, where the unit is the one that ends there.
static void TestUnitsAround(void)
{
    Scene scene = MakeScene("ab cd ef\ngh ij\r\nkl", mui_editMultiline);
    Layout(&scene);
    const muiTextHost* host = &scene.host;
    // A press right of a letter's middle places the caret after it: the
    // line break follows "ef", and the space comes before "cd".
    CHECK(muiNode_HandleEditPress(host, scene.node, 75.0f, 5.0f, 2, false) == mui_success &&
              Selects(&scene, 8, 9),
          "a double click after a line's last letter, the line break");
    CHECK(muiNode_HandleEditPress(host, scene.node, 25.0f, 5.0f, 2, false) == mui_success &&
              Selects(&scene, 3, 5),
          "a double click after a space, the word it leads");
    CHECK(muiNode_HandleEditPress(host, scene.node, 200.0f, 25.0f, 2, false) == mui_success &&
              Selects(&scene, 16, 18),
          "a double click past the text's end, the last word");
    CHECK(muiNode_HandleEditPress(host, scene.node, 200.0f, 25.0f, 3, false) == mui_success &&
              Selects(&scene, 16, 18),
          "a triple click past the end, the paragraph after CR LF");
    CHECK(muiNode_HandleEditPress(host, scene.node, 41.0f, 15.0f, 3, false) == mui_success &&
              Selects(&scene, 9, 14),
          "a triple click in the middle paragraph, up to its CR");
    CHECK(muiNode_HandleEditPress(host, scene.node, 1.0f, 5.0f, 3, false) == mui_success &&
              Selects(&scene, 0, 8),
          "a triple click in the first paragraph");
    FreeScene(&scene);
}

// Presses place the caret, select words and paragraphs, and drags extend
// by the same unit; moves collapse a selection to the edge they go to.
static void TestPointer(void)
{
    Scene scene = MakeScene("ab cd\nef gh", mui_editMultiline);
    Layout(&scene);
    const muiTextHost* host = &scene.host;
    CHECK(muiNode_HandleEditPress(host, scene.node, 21.0f, 5.0f, 1, false) == mui_success &&
              Selects(&scene, 2, 2),
          "a click between b and the space");
    CHECK(muiNode_HandleEditDrag(host, scene.node, 41.0f, 5.0f) == mui_success &&
              Selects(&scene, 2, 4),
          "dragged a cluster at a time");
    CHECK(muiNode_HandleEditPress(host, scene.node, 35.0f, 5.0f, 2, false) == mui_success &&
              Selects(&scene, 3, 5),
          "a double click, a word");
    CHECK(muiNode_HandleEditDrag(host, scene.node, 5.0f, 5.0f) == mui_success &&
              Selects(&scene, 5, 0),
          "dragged back by words, keeping the first");
    CHECK(muiNode_HandleEditDrag(host, scene.node, 31.0f, 5.0f) == mui_success &&
              Selects(&scene, 3, 5),
          "back to the word's start, the word again");
    CHECK(muiNode_HandleEditPress(host, scene.node, 29.0f, 5.0f, 2, false) == mui_success &&
              Selects(&scene, 3, 5),
          "a double click at a word's start, that word");
    CHECK(muiNode_HandleEditPress(host, scene.node, 15.0f, 15.0f, 3, false) == mui_success &&
              Selects(&scene, 6, 11),
          "a triple click, the second paragraph");
    CHECK(muiNode_HandleEditPress(host, scene.node, 11.0f, 15.0f, 4, false) == mui_success &&
              Selects(&scene, 7, 7),
          "a fourth, one again");
    CHECK(muiNode_HandleEditPress(host, scene.node, 1.0f, 5.0f, 1, true) == mui_success &&
              Selects(&scene, 7, 0),
          "Shift and a press extend from the anchor");
    CHECK(muiNode_HandleEditPress(host, scene.node, NAN, 5.0f, 1, false) == mui_errorInvalid &&
              muiNode_HandleEditPress(host, scene.node, 1.0f, 5.0f, 0, false) == mui_errorInvalid,
          "no point, no click");
    Select(&scene, 1, 4);
    CHECK(muiNode_MoveEditCaret(host, scene.node, mui_moveLeft, false) == mui_success &&
              Selects(&scene, 1, 1),
          "left collapses to the left edge");
    Select(&scene, 4, 1);
    CHECK(muiNode_MoveEditCaret(host, scene.node, mui_moveRight, false) == mui_success &&
              Selects(&scene, 4, 4),
          "right to the right edge");
    CHECK(muiNode_MoveEditCaret(host, scene.node, mui_moveRight, true) == mui_success &&
              Selects(&scene, 4, 5),
          "Shift extends");
    CHECK(muiNode_MoveEditCaret(host, scene.node, mui_moveLineDown, false) == mui_success &&
              Selects(&scene, 11, 11),
          "down a line, at the same x");
    CHECK(muiNode_MoveEditCaret(host, scene.node, 13, false) == mui_errorInvalid, "out of range");
    FreeScene(&scene);
}

// The clipboard the tests write to.
typedef struct Clipboard
{
    char text[64];
    size_t length;
    int writes;
} Clipboard;

static void WriteClipboard(void* user, const char* text, size_t length)
{
    Clipboard* clipboard = user;
    clipboard->length = length < sizeof clipboard->text ? length : sizeof clipboard->text;
    memcpy(clipboard->text, text, clipboard->length);
    clipboard->writes++;
}

// A key's event under a keymap: a letter's meaning, or a named key.
static muiTextEditOutcome Key(Scene* scene, muiKeymap keymap, Clipboard* clipboard, muiKeyCode code,
                              muiKey key, muiModifiers modifiers)
{
    muiEvent event = {0};
    event.kind = mui_eventKeyDown;
    event.code = code;
    event.key = key != 0 ? key : MUI_KEY_NAMED | code;
    event.modifiers = modifiers;
    const muiTextEditInput input = {keymap, WriteClipboard, clipboard};
    muiTextEditOutcome outcome = {true, true, true, true};
    CHECK(muiNode_HandleEditEvent(&scene->host, scene->node, &event, &input, &outcome) ==
              mui_success,
          "an event");
    return outcome;
}

enum
{
    CODE_A = 4,
    CODE_C = 6,
    CODE_V = 25,
    CODE_X = 27,
    CODE_Y = 28,
    CODE_Z = 29,
    CODE_F1 = 58
};

static void TestPcKeys(void)
{
    Scene scene = MakeScene("ab cd", 0);
    Layout(&scene);
    Clipboard clipboard = {0};
    const muiModifiers ctrl = mui_modControl;
    const muiModifiers shift = mui_modShift;
    muiTextEditOutcome outcome = Key(&scene, mui_keymapPc, &clipboard, CODE_A, 'a', ctrl);
    CHECK(outcome.handled && !outcome.changed && !outcome.paste && Selects(&scene, 0, 5),
          "Control and A select all");
    Key(&scene, mui_keymapPc, &clipboard, CODE_C, 'c', ctrl);
    CHECK(clipboard.length == 5 && memcmp(clipboard.text, "ab cd", 5) == 0, "copied");
    outcome = Key(&scene, mui_keymapPc, &clipboard, CODE_X, 'x', ctrl);
    CHECK(outcome.changed && Holds(&scene, "") && clipboard.writes == 2, "cut");
    outcome = Key(&scene, mui_keymapPc, &clipboard, CODE_Z, 'z', ctrl);
    CHECK(outcome.handled && outcome.changed && Holds(&scene, "ab cd"), "undone");
    CHECK(Key(&scene, mui_keymapPc, &clipboard, CODE_Y, 'y', ctrl).changed && Holds(&scene, ""),
          "redone with Y");
    CHECK(Key(&scene, mui_keymapPc, &clipboard, CODE_Z, 'Z', ctrl | shift).changed == false &&
              Key(&scene, mui_keymapPc, &clipboard, CODE_Z, 'z', ctrl).changed &&
              Key(&scene, mui_keymapPc, &clipboard, CODE_Z, 'Z', ctrl | shift).changed &&
              Holds(&scene, ""),
          "redone with Shift and Z");
    Key(&scene, mui_keymapPc, &clipboard, CODE_Z, 'z', ctrl);
    outcome = Key(&scene, mui_keymapPc, &clipboard, CODE_V, 'v', ctrl);
    CHECK(outcome.handled && outcome.paste && !outcome.changed, "a paste asked for");
    CHECK(Key(&scene, mui_keymapPc, &clipboard, mui_codeInsert, 0, shift).paste &&
              Key(&scene, mui_keymapPc, &clipboard, mui_codeInsert, 0, ctrl).handled,
          "Shift and Insert, Control and Insert");
    Key(&scene, mui_keymapPc, &clipboard, mui_codeEnd, 0, 0);
    CHECK(!Key(&scene, mui_keymapPc, &clipboard, CODE_X, 'x', mui_modControl).changed &&
              Holds(&scene, "ab cd") && clipboard.writes == 3,
          "no cut without a selection");
    Key(&scene, mui_keymapPc, &clipboard, mui_codeHome, 0, 0);
    CHECK(Selects(&scene, 0, 0), "Home");
    Key(&scene, mui_keymapPc, &clipboard, mui_codeArrowRight, 0, ctrl);
    CHECK(Selects(&scene, 3, 3), "Control and right to the next word");
    Key(&scene, mui_keymapPc, &clipboard, mui_codeEnd, 0, shift);
    CHECK(Selects(&scene, 3, 5), "Shift and End extend");
    Key(&scene, mui_keymapPc, &clipboard, mui_codeArrowUp, 0, 0);
    CHECK(Selects(&scene, 0, 0), "up on a single line, its start");
    Key(&scene, mui_keymapPc, &clipboard, mui_codeEnd, 0, 0);
    outcome = Key(&scene, mui_keymapPc, &clipboard, mui_codeBackspace, 0, ctrl);
    CHECK(outcome.changed && Holds(&scene, "ab "), "Control and Backspace, a word");
    CHECK(!Key(&scene, mui_keymapPc, &clipboard, mui_codeEnter, 0, 0).handled,
          "Enter left to the host on a single line");
    CHECK(!Key(&scene, mui_keymapPc, &clipboard, CODE_A, 'a', ctrl | mui_modAlt).handled &&
              !Key(&scene, mui_keymapPc, &clipboard, CODE_F1, 0, 0).handled &&
              !Key(&scene, mui_keymapPc, &clipboard, mui_codeArrowLeft, 0, mui_modAlt).handled,
          "AltGr, F1 and Alt and left not taken");
    // On AZERTY the key at A types q: Control and q is no shortcut.
    CHECK(!Key(&scene, mui_keymapPc, &clipboard, CODE_A, 'q', ctrl).handled,
          "Control and a letter of no shortcut");
    FreeScene(&scene);
}

static void TestMacKeys(void)
{
    Scene scene = MakeScene("ab cd\nef", mui_editMultiline);
    Layout(&scene);
    Clipboard clipboard = {0};
    const muiModifiers command = mui_modMeta;
    const muiModifiers option = mui_modAlt;
    Select(&scene, 4, 4);
    Key(&scene, mui_keymapMac, &clipboard, mui_codeArrowLeft, 0, option);
    CHECK(Selects(&scene, 3, 3), "Option and left, a word back");
    Key(&scene, mui_keymapMac, &clipboard, mui_codeArrowRight, 0, command);
    CHECK(Selects(&scene, 5, 5), "Command and right, the line's end");
    Key(&scene, mui_keymapMac, &clipboard, mui_codeArrowDown, 0, command);
    CHECK(Selects(&scene, 8, 8), "Command and down, the text's end");
    CHECK(Key(&scene, mui_keymapMac, &clipboard, mui_codeEnter, 0, 0).changed &&
              Holds(&scene, "ab cd\nef\n"),
          "Enter breaks a line");
    Select(&scene, 5, 5);
    CHECK(Key(&scene, mui_keymapMac, &clipboard, mui_codeBackspace, 0, command).changed &&
              Holds(&scene, "\nef\n"),
          "Command and Backspace, to the line's start");
    Key(&scene, mui_keymapMac, &clipboard, CODE_Z, 'z', command);
    Select(&scene, 0, 0);
    CHECK(Key(&scene, mui_keymapMac, &clipboard, mui_codeDelete, 0, option).changed &&
              Holds(&scene, " cd\nef\n"),
          "Option and Delete, to the word's end");
    CHECK(!Key(&scene, mui_keymapMac, &clipboard, CODE_Y, 'y', command).handled,
          "no Command and Y");
    CHECK(Key(&scene, mui_keymapMac, &clipboard, CODE_A, 'a', command).handled &&
              Selects(&scene, 0, 7),
          "Command and A");
    CHECK(!Key(&scene, mui_keymapMac, &clipboard, CODE_A, 'a', mui_modControl).handled &&
              !Key(&scene, mui_keymapMac, &clipboard, mui_codeArrowLeft, 0, mui_modControl).handled,
          "Control left to the host");
    CHECK(!Key(&scene, mui_keymapMac, &clipboard, CODE_F1, 0, 0).handled, "F1 left to the host");
    FreeScene(&scene);
}

// The keys of a multi-line field on a PC: up and down by line, Control
// and left by word, Control and Home or End to the text's ends, the
// erasing keys, and Shift and Delete cutting.
static void TestPcLines(void)
{
    Scene scene = MakeScene("ab cd\nef gh", mui_editMultiline);
    Layout(&scene);
    Clipboard clipboard = {0};
    const muiModifiers ctrl = mui_modControl;
    Select(&scene, 8, 8);
    Key(&scene, mui_keymapPc, &clipboard, mui_codeArrowUp, 0, 0);
    CHECK(Selects(&scene, 2, 2), "up a line, at the same x");
    Key(&scene, mui_keymapPc, &clipboard, mui_codeArrowDown, 0, 0);
    CHECK(Selects(&scene, 8, 8), "and down");
    Key(&scene, mui_keymapPc, &clipboard, mui_codeArrowLeft, 0, ctrl);
    CHECK(Selects(&scene, 6, 6), "Control and left, the word's start");
    Key(&scene, mui_keymapPc, &clipboard, mui_codeHome, 0, ctrl);
    CHECK(Selects(&scene, 0, 0), "Control and Home, the text's start");
    Key(&scene, mui_keymapPc, &clipboard, mui_codeEnd, 0, ctrl);
    CHECK(Selects(&scene, 11, 11), "Control and End, its end");
    CHECK(Key(&scene, mui_keymapPc, &clipboard, mui_codeBackspace, 0, 0).changed &&
              Holds(&scene, "ab cd\nef g"),
          "Backspace, a cluster");
    Select(&scene, 0, 0);
    CHECK(Key(&scene, mui_keymapPc, &clipboard, mui_codeDelete, 0, 0).changed &&
              Holds(&scene, "b cd\nef g"),
          "Delete, the next");
    CHECK(Key(&scene, mui_keymapPc, &clipboard, mui_codeDelete, 0, ctrl).changed &&
              Holds(&scene, "cd\nef g"),
          "Control and Delete, to the next word");
    Select(&scene, 0, 2);
    CHECK(Key(&scene, mui_keymapPc, &clipboard, mui_codeDelete, 0, mui_modShift).changed &&
              Holds(&scene, "\nef g") && clipboard.length == 2 &&
              memcmp(clipboard.text, "cd", 2) == 0,
          "Shift and Delete cut");
    FreeScene(&scene);
}

// The Mac's other keys: Command and left to the line's start, Option and
// right to a word's end, up and down by line, Command and up to the
// text's start, Delete and Option and Backspace; Option and Command
// together are the host's.
static void TestMacLines(void)
{
    Scene scene = MakeScene("ab cd\nef", mui_editMultiline);
    Layout(&scene);
    Clipboard clipboard = {0};
    const muiModifiers command = mui_modMeta;
    const muiModifiers option = mui_modAlt;
    Select(&scene, 4, 4);
    Key(&scene, mui_keymapMac, &clipboard, mui_codeArrowLeft, 0, command);
    CHECK(Selects(&scene, 0, 0), "Command and left, the line's start");
    Key(&scene, mui_keymapMac, &clipboard, mui_codeArrowRight, 0, option);
    CHECK(Selects(&scene, 2, 2), "Option and right, the word's end");
    Key(&scene, mui_keymapMac, &clipboard, mui_codeArrowDown, 0, 0);
    CHECK(Selects(&scene, 8, 8), "down a line");
    Key(&scene, mui_keymapMac, &clipboard, mui_codeArrowUp, 0, 0);
    CHECK(Selects(&scene, 2, 2), "up a line");
    Select(&scene, 7, 7);
    Key(&scene, mui_keymapMac, &clipboard, mui_codeArrowUp, 0, command);
    CHECK(Selects(&scene, 0, 0), "Command and up, the text's start");
    CHECK(Key(&scene, mui_keymapMac, &clipboard, mui_codeDelete, 0, 0).changed &&
              Holds(&scene, "b cd\nef"),
          "Delete, the next cluster");
    Select(&scene, 4, 4);
    CHECK(Key(&scene, mui_keymapMac, &clipboard, mui_codeBackspace, 0, option).changed &&
              Holds(&scene, "b \nef"),
          "Option and Backspace, a word");
    CHECK(!Key(&scene, mui_keymapMac, &clipboard, mui_codeArrowLeft, 0, option | command).handled,
          "Option and Command left to the host");
    FreeScene(&scene);
}

// A drag's records through events extend what a press placed; an empty
// password holds its caret at the start.
static void TestDragAndEmpty(void)
{
    Scene scene = MakeScene("ab cd", 0);
    Layout(&scene);
    Clipboard clipboard = {0};
    const muiTextEditInput input = {mui_keymapPc, WriteClipboard, &clipboard};
    muiPointerRecord record = {0};
    record.kind = mui_pointerRecordPress;
    record.clickCount = 1;
    record.x = 1.0f;
    record.y = 5.0f;
    muiEvent event = {0};
    event.kind = mui_eventPointer;
    event.pointer = &record;
    muiTextEditOutcome outcome;
    CHECK(muiNode_HandleEditEvent(&scene.host, scene.node, &event, &input, &outcome) ==
                  mui_success &&
              outcome.handled && Selects(&scene, 0, 0),
          "a press");
    record.kind = mui_pointerRecordDragMove;
    record.x = 31.0f;
    CHECK(muiNode_HandleEditEvent(&scene.host, scene.node, &event, &input, &outcome) ==
                  mui_success &&
              outcome.handled && Selects(&scene, 0, 3),
          "a drag extends");
    FreeScene(&scene);
    scene = MakeScene("", mui_editPassword);
    Layout(&scene);
    muiTextCaret caret;
    muiTextPosition at = {5, 0};
    CHECK(muiNode_GetTextCaret(&scene.host, scene.node, 1000.0f, (muiTextPosition){0, 0}, &caret) ==
                  mui_success &&
              caret.x == 0.0f &&
              muiNode_HitTestText(&scene.host, scene.node, 1000.0f, 15.0f, 5.0f, &at) ==
                  mui_success &&
              at.offset == 0,
          "an empty password: the caret and a hit at its start");
    Type(&scene, "a");
    Layout(&scene);
    CHECK(muiNode_GetTextCaret(&scene.host, scene.node, 1000.0f, (muiTextPosition){1, 0}, &caret) ==
                  mui_success &&
              caret.x == 10.0f,
          "a bullet once typed");
    FreeScene(&scene);
}

// The node's height in a column, laid out anew, and its text's baseline.
static float HeightOf(Scene* scene, float* baselineOut)
{
    Layout(scene);
    muiSize size = muiMeasureText(&scene->host, scene->node, muiTextBlock_GetKey(scene->block),
                                  (muiMeasureAxis){1000.0f, mui_measureAtMost},
                                  (muiMeasureAxis){1000.0f, mui_measureAtMost});
    *baselineOut = muiMeasureTextBaseline(
        &scene->host, scene->node, muiTextBlock_GetKey(scene->block), size.width, size.height);
    CHECK(muiNode_GetRect(scene->context, scene->node).height == size.height, "as measured");
    return size.height;
}

// An empty field is as tall as a line, with its baseline, so that its
// caret has room and the first letter typed moves nothing; empty text that
// is not a field has neither (as browsers' inputs and editable elements,
// and their empty blocks).
static void TestEmptyHeight(void)
{
    static const muiTextEditFlags s_flags[] = {0, mui_editMultiline, mui_editPassword};
    for (size_t i = 0; i < sizeof s_flags / sizeof s_flags[0]; i++)
    {
        Scene scene = MakeScene("", s_flags[i]);
        float baseline = 0.0f;
        muiTextCaret caret = {0};
        CHECK(HeightOf(&scene, &baseline) == 10.0f && baseline == 8.0f, "a line's height");
        CHECK(muiNode_GetTextCaret(&scene.host, scene.node, 1000.0f, (muiTextPosition){0, 0},
                                   &caret) == mui_success &&
                  caret.y == 0.0f && caret.height == 10.0f,
              "the caret fills it");
        Type(&scene, "a");
        CHECK(HeightOf(&scene, &baseline) == 10.0f && baseline == 8.0f, "the same with a letter");
        CHECK(muiTextBlock_SetText(scene.service, scene.block, "", 0) == mui_success &&
                  muiTextBlock_ClearEditing(scene.service, scene.block) == mui_success &&
                  HeightOf(&scene, &baseline) == 0.0f && isnan(baseline),
              "none when it is no field");
        FreeScene(&scene);
    }
}

// A password copies and cuts nothing; typed text types, control
// characters are the keys'; the pointer through events.
static void TestEvents(void)
{
    Scene scene = MakeScene("pass", mui_editPassword);
    Layout(&scene);
    Clipboard clipboard = {0};
    Key(&scene, mui_keymapPc, &clipboard, CODE_A, 'a', mui_modControl);
    Key(&scene, mui_keymapPc, &clipboard, CODE_C, 'c', mui_modControl);
    Key(&scene, mui_keymapPc, &clipboard, CODE_X, 'x', mui_modControl);
    CHECK(clipboard.writes == 0 && Holds(&scene, "pass"), "a password stays");
    const muiTextEditInput input = {mui_keymapPc, WriteClipboard, &clipboard};
    muiEvent event = {0};
    event.kind = mui_eventText;
    event.text = "word";
    event.length = 4;
    muiTextEditOutcome outcome;
    CHECK(muiNode_HandleEditEvent(&scene.host, scene.node, &event, &input, &outcome) ==
                  mui_success &&
              outcome.handled && outcome.changed && Holds(&scene, "word"),
          "typed text");
    event.text = "\t";
    event.length = 1;
    CHECK(muiNode_HandleEditEvent(&scene.host, scene.node, &event, &input, &outcome) ==
                  mui_success &&
              !outcome.handled && Holds(&scene, "word"),
          "a tab left to focus");
    event.text = "\x7F";
    CHECK(muiNode_HandleEditEvent(&scene.host, scene.node, &event, &input, &outcome) ==
                  mui_success &&
              !outcome.handled && Holds(&scene, "word"),
          "DEL left to the keys");
    muiPointerRecord record = {0};
    record.kind = mui_pointerRecordPress;
    record.clickCount = 2;
    record.x = 15.0f;
    record.y = 5.0f;
    event = (muiEvent){0};
    event.kind = mui_eventPointer;
    event.pointer = &record;
    CHECK(muiNode_HandleEditEvent(&scene.host, scene.node, &event, &input, &outcome) ==
                  mui_success &&
              outcome.handled && Selects(&scene, 0, 4),
          "a double press");
    record.button = 2;
    record.clickCount = 1;
    CHECK(muiNode_HandleEditEvent(&scene.host, scene.node, &event, &input, &outcome) ==
                  mui_success &&
              !outcome.handled && Selects(&scene, 0, 4),
          "a secondary press left to the host");
    record.kind = mui_pointerRecordRelease;
    CHECK(muiNode_HandleEditEvent(&scene.host, scene.node, &event, &input, &outcome) ==
                  mui_success &&
              !outcome.handled,
          "a release not taken");
    const muiTextEditInput bad = {2, NULL, NULL};
    CHECK(muiNode_HandleEditEvent(&scene.host, scene.node, &event, &bad, &outcome) ==
              mui_errorInvalid,
          "a keymap out of range");
    // A text event's text is read for its first byte: one without text
    // but with a length is refused before that.
    event = (muiEvent){0};
    event.kind = mui_eventText;
    event.length = 1;
    uint64_t misuse = muiTextService_GetMisuse(scene.service);
    CHECK(muiNode_HandleEditEvent(&scene.host, scene.node, &event, &input, &outcome) ==
                  mui_errorInvalid &&
              muiTextService_GetMisuse(scene.service) == misuse + 1 && Holds(&scene, "word"),
          "a text event without its text");
    FreeScene(&scene);
}

// A composition shown at the caret, over a selection, taken out, then
// committed as typing; undo waits for it.
static void TestComposition(void)
{
    Scene scene = MakeScene("ab", 0);
    bool changed = false;
    CHECK(muiTextBlock_Compose(scene.service, scene.block, "\xE3\x81\x8B", 3, 3, NULL, 0,
                               &changed) == mui_success &&
              changed && Holds(&scene, "ab\xE3\x81\x8B") && Selects(&scene, 5, 5),
          "shown at the caret");
    CHECK(!Undo(&scene), "undo waits");
    CHECK(muiTextBlock_Compose(scene.service, scene.block, "\xE3\x81\x8B\xE3\x81\xAA", 6, 3, NULL,
                               0, NULL) == mui_success &&
              Holds(&scene, "ab\xE3\x81\x8B\xE3\x81\xAA") && Selects(&scene, 5, 5),
          "replaced, the caret inside");
    CHECK(muiTextBlock_Compose(scene.service, scene.block, "x", 1, 2, NULL, 0, NULL) ==
                  mui_errorInvalid &&
              muiTextBlock_Compose(scene.service, scene.block, "\xE3\x81\x8B", 3, 1, NULL, 0,
                                   NULL) == mui_errorInvalid,
          "a caret out of place");
    Type(&scene, "\xE4\xBB\xAE");
    CHECK(Holds(&scene, "ab\xE4\xBB\xAE") && Selects(&scene, 5, 5), "committed as typing");
    CHECK(Undo(&scene) && Holds(&scene, "ab"), "and undone");
    Select(&scene, 0, 2);
    CHECK(muiTextBlock_Compose(scene.service, scene.block, "x", 1, 1, NULL, 0, NULL) ==
                  mui_success &&
              Holds(&scene, "x"),
          "over a selection");
    CHECK(muiTextBlock_Compose(scene.service, scene.block, NULL, 0, 0, NULL, 0, &changed) ==
                  mui_success &&
              changed && Holds(&scene, "") && Selects(&scene, 0, 0),
          "taken out");
    CHECK(Undo(&scene) && Holds(&scene, "ab") && Selects(&scene, 0, 2), "the selection back");
    FreeScene(&scene);
}

// A composition ended by muiTextBlock_EndComposition keeps its text, which
// the history never recorded: it starts over, rather than undoing what
// came before at offsets the kept text moved (found by fuzz_text).
static void TestKeptComposition(void)
{
    Scene scene = MakeScene("", 0);
    Type(&scene, "abc");
    Select(&scene, 0, 0);
    CHECK(muiTextBlock_Compose(scene.service, scene.block, "XY", 2, 2, NULL, 0, NULL) ==
                  mui_success &&
              muiTextBlock_EndComposition(scene.service, scene.block) == mui_success &&
              Holds(&scene, "XYabc") && Selects(&scene, 2, 2),
          "kept, the caret after it");
    CHECK(!Undo(&scene) && Holds(&scene, "XYabc"), "nothing from before to undo");
    Type(&scene, "z");
    CHECK(Holds(&scene, "XYzabc") && Undo(&scene) && Holds(&scene, "XYabc") &&
              Selects(&scene, 2, 2),
          "edits after it undone");
    FreeScene(&scene);
}

// A password is laid out, hit and read as a bullet per cluster; it moves
// and double-clicks as one word, and takes no composition.
// The ids of the first two glyphs painted.
static bool FirstGlyphs(Scene* scene, uint32_t ids[2])
{
    const muiDrawInput input = {1, 1.0f, muiPaintText, &scene->host};
    muiDrawList list = {0};
    if (muiNode_BuildDrawList(scene->context, scene->node, &input) != mui_success ||
        muiContext_GetDrawList(scene->context, &list) != mui_success || list.glyphCount < 2)
    {
        return false;
    }
    ids[0] = list.glyphs[0].id;
    ids[1] = list.glyphs[1].id;
    return true;
}

// A field laid out and painted as its text, then made a password and its
// node marked changed, is painted as bullets; made a field again, or
// taken out of editing, as its text.
static void TestPasswordLater(void)
{
    Scene scene = MakeScene("ab", 0);
    Layout(&scene);
    uint32_t ids[2] = {0, 0};
    CHECK(FirstGlyphs(&scene, ids) && ids[0] != ids[1], "a and b");
    muiTextEditRules rules = muiDefaultTextEditRules();
    rules.flags = mui_editPassword;
    CHECK(muiTextBlock_SetEditing(scene.service, scene.block, &rules) == mui_success, "a password");
    Layout(&scene);
    CHECK(FirstGlyphs(&scene, ids) && ids[0] == ids[1], "two bullets");
    rules.flags = 0;
    CHECK(muiTextBlock_SetEditing(scene.service, scene.block, &rules) == mui_success,
          "a field again");
    Layout(&scene);
    CHECK(FirstGlyphs(&scene, ids) && ids[0] != ids[1], "a and b again");
    rules.flags = mui_editPassword;
    CHECK(muiTextBlock_SetEditing(scene.service, scene.block, &rules) == mui_success &&
              muiTextBlock_ClearEditing(scene.service, scene.block) == mui_success,
          "a password, then not editing");
    Layout(&scene);
    CHECK(FirstGlyphs(&scene, ids) && ids[0] != ids[1], "a and b, not editing");
    FreeScene(&scene);
}

static void TestPassword(void)
{
    // a, b, a space, c, and e with a combining acute: five clusters.
    Scene scene = MakeScene("ab ce\xCC\x81", mui_editPassword);
    Layout(&scene);
    const muiTextHost* host = &scene.host;
    muiTextPosition at = {0, 0};
    CHECK(muiNode_HitTestText(host, scene.node, 1000.0f, 31.0f, 5.0f, &at) == mui_success &&
              at.offset == 3,
          "a hit between the third and fourth bullets, before c");
    CHECK(muiNode_HitTestText(host, scene.node, 1000.0f, 49.0f, 5.0f, &at) == mui_success &&
              at.offset == 7,
          "past the last bullet, the text's end");
    muiTextCaret caret;
    CHECK(muiNode_GetTextCaret(host, scene.node, 1000.0f, (muiTextPosition){4, 0}, &caret) ==
                  mui_success &&
              caret.x == 40.0f,
          "a caret before e, after four bullets");
    muiRect rect;
    uint32_t count = 0;
    CHECK(muiNode_GetTextRangeRects(host, scene.node, 1000.0f, 3, 7, &rect, 1, &count) ==
                  mui_success &&
              count == 1 && rect.x == 30.0f && rect.width == 20.0f,
          "the last two clusters as two bullets");
    CHECK(muiNode_MoveTextPosition(host, scene.node, 1000.0f, (muiTextPosition){0, 0},
                                   mui_moveNextWordEnd, 0.0f, &at) == mui_success &&
              at.offset == 7 &&
              muiNode_MoveTextPosition(host, scene.node, 1000.0f, (muiTextPosition){4, 0},
                                       mui_movePreviousWordStart, 0.0f, &at) == mui_success &&
              at.offset == 0 &&
              muiNode_MoveTextPosition(host, scene.node, 1000.0f, (muiTextPosition){0, 0},
                                       mui_moveRight, 0.0f, &at) == mui_success &&
              at.offset == 1,
          "words to the ends, clusters one at a time");
    CHECK(muiNode_HandleEditPress(host, scene.node, 15.0f, 5.0f, 2, false) == mui_success &&
              Selects(&scene, 0, 7),
          "a double click, the whole password");
    muiAccessContent content;
    CHECK(muiReadAccessText(&scene.host, scene.node, muiTextBlock_GetKey(scene.block),
                            &s_everything, &content) &&
              content.length == 15 && memcmp(content.text, "\xE2\x80\xA2", 3) == 0 &&
              content.marks.selected && content.marks.anchor == 0 && content.marks.focus == 15 &&
              content.marks.lineCount == 1 && content.marks.wordCount == 0,
          "read as bullets, selected by them, no words");
    const muiAccessCluster* clusters = content.marks.clusters;
    CHECK(content.marks.lineBoxes != NULL && content.marks.lineBoxes[0].firstCluster == 0 &&
              content.marks.clusterCount == 5 && clusters[3].start == 9 && clusters[3].end == 12 &&
              clusters[3].left - clusters[0].left == 30.0f &&
              clusters[3].right - clusters[3].left == 10.0f,
          "where the bullets are, as hit testing has them");
    bool changed = true;
    CHECK(muiTextBlock_Compose(scene.service, scene.block, "x", 1, 1, NULL, 0, &changed) ==
                  mui_success &&
              !changed && Holds(&scene, "ab ce\xCC\x81"),
          "no composition");
    Select(&scene, 7, 7);
    Type(&scene, "d");
    Layout(&scene);
    CHECK(muiNode_GetTextCaret(host, scene.node, 1000.0f, (muiTextPosition){8, 0}, &caret) ==
                  mui_success &&
              caret.x == 60.0f,
          "a sixth bullet for what was typed");
    FreeScene(&scene);
}

// Allocations that fail once a budget, given in context, runs out.
static void* Budgeted(size_t size, size_t alignment, void* context)
{
    int* left = context;
    if (*left <= 0)
    {
        return NULL;
    }
    (*left)--;
    // The library asks for no more than max_align_t, which malloc serves.
    return alignment <= alignof(max_align_t) ? malloc(size) : NULL;
}

static void Unbudgeted(void* memory, size_t size, size_t alignment, void* context)
{
    (void)size;
    (void)alignment;
    (void)context;
    free(memory);
}

// A password whose mask finds no memory reads as nothing, never as its
// text, at every allocation that can fail.
static void TestPasswordWithoutMemory(void)
{
    int left = 1000;
    muiTextServiceDef def = muiDefaultTextServiceDef();
    def.allocator = (muiAllocator){Budgeted, Unbudgeted, &left};
    muiTextService* service = NULL;
    CHECK(muiCreateTextService(&def, &service) == mui_success, "service");
    muiTextHost host = {service, NULL};
    bool hidden = true;
    bool masked = false;
    for (int budget = 0; budget < 40 && !masked; budget++)
    {
        left = 1000;
        muiTextBlockId block = {0, 0};
        muiTextEditRules edit = muiDefaultTextEditRules();
        edit.flags = mui_editPassword;
        muiTextBlockDef blockDef = muiDefaultTextBlockDef();
        blockDef.text = "secret";
        blockDef.length = 6;
        CHECK(muiCreateTextBlock(service, &blockDef, &block) == mui_success &&
                  muiTextBlock_SetEditing(service, block, &edit) == mui_success,
              "a password");
        left = budget;
        muiAccessContent content;
        if (muiReadAccessText(&host, s_nullNode, muiTextBlock_GetKey(block), NULL, &content))
        {
            masked = content.length == 18 && memcmp(content.text, "\xE2\x80\xA2", 3) == 0;
            hidden = hidden && masked;
        }
        left = 1000;
        CHECK(muiDestroyTextBlock(service, block) == mui_success, "destroyed");
    }
    CHECK(hidden && masked, "nothing read until the mask is made, then bullets");
    muiDestroyTextService(service);
}

// What editing meets beside typing: a read-only field's erasing keys
// change nothing; the host setting the text keeps the selection within
// it, at a character's start, and forgets the history; an erase to a
// point inside a character is refused, and one during a composition
// waits for it.
static void TestEditingEdges(void)
{
    Scene scene = MakeScene("abc", mui_editReadOnly);
    Layout(&scene);
    Clipboard clipboard = {0};
    Select(&scene, 3, 3);
    CHECK(!Key(&scene, mui_keymapPc, &clipboard, mui_codeBackspace, 0, 0).changed &&
              !Key(&scene, mui_keymapPc, &clipboard, mui_codeDelete, 0, mui_modControl).changed &&
              Holds(&scene, "abc"),
          "a read-only field erases nothing");
    FreeScene(&scene);
    scene = MakeScene("abcdef", 0);
    Select(&scene, 6, 6);
    Type(&scene, "g");
    Select(&scene, 2, 7);
    CHECK(muiTextBlock_SetText(scene.service, scene.block, "a\xC3\xA9", 3) == mui_success &&
              Selects(&scene, 1, 3) && !Undo(&scene),
          "the host's text: the selection within it at characters' starts, no history");
    bool changed = true;
    CHECK(muiTextBlock_EraseTo(scene.service, scene.block, 2, &changed) == mui_errorInvalid &&
              !changed && Holds(&scene, "a\xC3\xA9"),
          "no erase to inside a character");
    Select(&scene, 3, 3);
    CHECK(muiTextBlock_Compose(scene.service, scene.block, "x", 1, 1, NULL, 0, NULL) ==
                  mui_success &&
              muiTextBlock_EraseTo(scene.service, scene.block, 0, &changed) == mui_success &&
              !changed && Holds(&scene, "a\xC3\xA9x"),
          "no erase while composing");
    FreeScene(&scene);
}

// Typing that finds no memory, at each allocation that can fail, keeps
// the text, and leaves no undo of an edit that did not happen.
static void TestTypingWithoutMemory(void)
{
    int left = 1000;
    muiTextServiceDef def = muiDefaultTextServiceDef();
    def.allocator = (muiAllocator){Budgeted, Unbudgeted, &left};
    muiTextService* service = NULL;
    CHECK(muiCreateTextService(&def, &service) == mui_success, "service");
    bool kept = true;
    bool failed = false;
    bool typed = false;
    for (int budget = 0; budget < 40 && !typed; budget++)
    {
        left = 1000;
        muiTextBlockId block = {0, 0};
        muiTextEditRules edit = muiDefaultTextEditRules();
        bool changed = false;
        muiTextBlockDef blockDef = muiDefaultTextBlockDef();
        blockDef.text = "ab";
        blockDef.length = 2;
        CHECK(muiCreateTextBlock(service, &blockDef, &block) == mui_success &&
                  muiTextBlock_SetEditing(service, block, &edit) == mui_success &&
                  muiTextBlock_Select(service, block, (muiTextSelection){2, {2, 0}}) ==
                      mui_success &&
                  muiTextBlock_Type(service, block, "c", 1, NULL) == mui_success,
              "a field typed in");
        left = budget;
        muiResult result = muiTextBlock_Type(service, block, "d", 1, &changed);
        left = 1000;
        const char* text = NULL;
        size_t length = 0;
        CHECK(muiTextBlock_GetText(service, block, &text, &length) == mui_success, "its text");
        if (result == mui_errorCapacity)
        {
            failed = true;
            kept = kept && !changed && length == 3 && memcmp(text, "abc", 3) == 0;
            // An undo, if any, takes back what was typed before.
            CHECK(muiTextBlock_Undo(service, block, &changed) == mui_success &&
                      muiTextBlock_GetText(service, block, &text, &length) == mui_success,
                  "an undo");
            kept = kept && (length == 2 || length == 3) && memcmp(text, "ab", 2) == 0;
        }
        else
        {
            typed = result == mui_success && changed && length == 4 && memcmp(text, "abcd", 4) == 0;
        }
        CHECK(muiDestroyTextBlock(service, block) == mui_success, "destroyed");
    }
    CHECK(kept && failed && typed, "the text kept until there is memory, then typed");
    muiDestroyTextService(service);
}

// Sizes the scene's node, its content box that size.
static void Size(Scene* scene, float width, float height)
{
    muiLayoutStyle layout = muiDefaultLayoutStyle();
    layout.sizing.width = (muiDimension){0.0f, width, mui_dimensionValue};
    layout.sizing.height = (muiDimension){0.0f, height, mui_dimensionValue};
    CHECK(muiNode_SetLayoutValues(scene->context, scene->node, &layout,
                                  MUI_PROPERTY_BIT(mui_propertyWidth) |
                                      MUI_PROPERTY_BIT(mui_propertyHeight)) == mui_success,
          "sized");
    Layout(scene);
}

// The x of the first glyph painted.
static float FirstGlyphX(Scene* scene)
{
    const muiDrawInput input = {1, 1.0f, muiPaintText, &scene->host};
    muiDrawList list = {0};
    CHECK(muiNode_BuildDrawList(scene->context, scene->node, &input) == mui_success &&
              muiContext_GetDrawList(scene->context, &list) == mui_success && list.glyphCount != 0,
          "painted");
    return list.glyphCount != 0 ? list.glyphs[0].x : NAN;
}

// A field narrower than its text scrolls to show the caret, and back as
// the caret goes back or the text shortens; one shorter than its lines
// scrolls down to the caret's line.
static void TestScroll(void)
{
    Scene scene = MakeScene("abcdefgh", 0);
    Size(&scene, 50.0f, 10.0f);
    const muiTextHost* host = &scene.host;
    muiTextCaret caret;
    CHECK(muiNode_GetTextCaret(host, scene.node, 50.0f, (muiTextPosition){8, 0}, &caret) ==
                  mui_success &&
              caret.x == 49.0f,
          "scrolled to the caret at the end, a unit's room for it");
    CHECK(FirstGlyphX(&scene) == -31.0f, "painted scrolled");
    muiTextPosition at = {0, 0};
    CHECK(muiNode_HitTestText(host, scene.node, 50.0f, 8.0f, 5.0f, &at) == mui_success &&
              at.offset == 4,
          "a hit at 8, 39 into the text");
    Select(&scene, 5, 5);
    CHECK(muiNode_GetTextCaret(host, scene.node, 50.0f, (muiTextPosition){5, 0}, &caret) ==
                  mui_success &&
              caret.x == 19.0f,
          "a caret already shown keeps the scroll");
    Select(&scene, 1, 1);
    CHECK(muiNode_GetTextCaret(host, scene.node, 50.0f, (muiTextPosition){1, 0}, &caret) ==
                  mui_success &&
              caret.x == 0.0f,
          "back to a caret left of the box");
    Select(&scene, 8, 8);
    CHECK(muiNode_GetTextCaret(host, scene.node, 50.0f, (muiTextPosition){8, 0}, &caret) ==
                  mui_success &&
              caret.x == 49.0f &&
              muiTextBlock_SetText(scene.service, scene.block, "abc", 3) == mui_success,
          "at the end again");
    Layout(&scene);
    CHECK(muiNode_GetTextCaret(host, scene.node, 50.0f, (muiTextPosition){3, 0}, &caret) ==
                  mui_success &&
              caret.x == 30.0f && FirstGlyphX(&scene) == 0.0f,
          "a shorter text comes back");
    FreeScene(&scene);

    scene = MakeScene("a\nb\nc\nd", mui_editMultiline);
    Size(&scene, 50.0f, 20.0f);
    CHECK(muiNode_GetTextCaret(host = &scene.host, scene.node, 50.0f, (muiTextPosition){7, 0},
                               &caret) == mui_success &&
              caret.y == 10.0f,
          "down to the last line, two lines shown");
    CHECK(muiNode_HitTestText(host, scene.node, 50.0f, 1.0f, 1.0f, &at) == mui_success &&
              at.offset == 4,
          "the top shows the third line");
    CHECK(muiTextBlock_SetText(scene.service, scene.block, "a\nb", 3) == mui_success, "shorter");
    Layout(&scene);
    CHECK(muiNode_HitTestText(host, scene.node, 50.0f, 1.0f, 1.0f, &at) == mui_success &&
              at.offset == 0,
          "two lines fit: back to the top");
    FreeScene(&scene);
}

// Assistive technology's requests: the selection set and text replaced
// in the offsets accessibility reads, a paste's edit, the caret after it;
// a password's by its bullets; offsets out of place refused.
static muiTextEditOutcome Request(Scene* scene, muiAccessAction action, uint32_t anchor,
                                  uint32_t focus, const char* text, muiResult expected)
{
    const muiAccessRequest request = {.action = action,
                                      .target = muiNode_GetAccessId(scene->node),
                                      .anchor = anchor,
                                      .focus = focus,
                                      .text = text,
                                      .length = text != NULL ? (uint32_t)strlen(text) : 0};
    muiTextEditOutcome outcome = {true, true, true, true};
    CHECK(muiPerformTextAccessAction(&scene->host, &request, &outcome) == expected, "a request");
    return outcome;
}

// A client's offsets come through its adapter's copy of the text, which
// may predate an edit: offsets that fit the copy but not the text now are
// refused without misuse, since a correct host passes on what it is
// asked, and the selection stays.
static void TestStaleAccessOffsets(void)
{
    // The adapter last saw "h\xC3\xA9llo world": 12 is its end, 3 the start
    // of its first l.
    Scene scene = MakeScene("h\xC3\xA9llo world", 0);
    Layout(&scene);
    CHECK(muiTextBlock_SetText(scene.service, scene.block, "\xC3\xA9\xC3\xA9", 4) == mui_success,
          "the text changed after the adapter's update");
    Layout(&scene);
    uint64_t misuse = muiTextService_GetMisuse(scene.service);
    (void)Request(&scene, mui_actionSetSelection, 12, 12, NULL, mui_errorFormat);
    (void)Request(&scene, mui_actionSetSelection, 3, 3, NULL, mui_errorFormat);
    (void)Request(&scene, mui_actionReplaceText, 3, 12, "x", mui_errorFormat);
    CHECK(Holds(&scene, "\xC3\xA9\xC3\xA9") && muiTextService_GetMisuse(scene.service) == misuse,
          "past the text and inside a character now: refused, no misuse");
    FreeScene(&scene);
}

static void TestAccessRequests(void)
{
    Scene scene = MakeScene("h\xC3\xA9llo world", 0);
    muiTextEditOutcome outcome = Request(&scene, mui_actionSetSelection, 7, 1, NULL, mui_success);
    CHECK(Selects(&scene, 7, 1) && outcome.handled && outcome.selected && !outcome.changed,
          "selected backward");
    outcome = Request(&scene, mui_actionSetSelection, 7, 1, NULL, mui_success);
    CHECK(!outcome.selected && !outcome.changed, "the same: nothing moved");
    outcome = Request(&scene, mui_actionSetSelection, 2, 2, NULL, mui_errorFormat);
    CHECK(Selects(&scene, 7, 1) && !outcome.handled, "inside a character refused");
    outcome = Request(&scene, mui_actionReplaceText, 12, 7, "there", mui_success);
    CHECK(Holds(&scene, "h\xC3\xA9llo there") && Selects(&scene, 12, 12) && outcome.changed &&
              outcome.selected,
          "a word replaced, the caret after it");
    CHECK(muiTextBlock_Undo(scene.service, scene.block, NULL) == mui_success &&
              Holds(&scene, "h\xC3\xA9llo world"),
          "undone as one edit");
    outcome = Request(&scene, mui_actionReplaceText, 0, 3, NULL, mui_success);
    CHECK(Holds(&scene, "llo world") && outcome.changed, "deleted");
    (void)Request(&scene, mui_actionSetSelection, 2, 10, NULL, mui_errorFormat);
    CHECK(Selects(&scene, 0, 0), "past the end refused, the selection kept");
    const muiAccessRequest nulled = {
        .action = mui_actionReplaceText, .target = muiNode_GetAccessId(scene.node), .length = 2};
    CHECK(muiPerformTextAccessAction(&scene.host, &nulled, &outcome) == mui_errorInvalid &&
              !outcome.handled,
          "a NULL text with a length refused");
    (void)Request(&scene, mui_actionClick, 0, 0, NULL, mui_empty);
    CHECK(muiPerformTextAccessAction(NULL, &nulled, &outcome) == mui_errorInvalid &&
              muiPerformTextAccessAction(&scene.host, NULL, &outcome) == mui_errorInvalid &&
              muiPerformTextAccessAction(&scene.host, &nulled, NULL) == mui_errorInvalid,
          "NULL arguments refused");
    const muiAccessRequest stray = {.action = mui_actionSetSelection, .target = 1u << 20};
    CHECK(muiPerformTextAccessAction(&scene.host, &stray, &outcome) == mui_errorStale,
          "a node that is not");
    FreeScene(&scene);
    // Read only: selected, its text kept.
    scene = MakeScene("abc", mui_editReadOnly);
    outcome = Request(&scene, mui_actionReplaceText, 0, 1, "x", mui_success);
    CHECK(Holds(&scene, "abc") && !outcome.changed && outcome.selected, "read only: kept");
    FreeScene(&scene);
    // A password, by its bullets of three bytes.
    scene = MakeScene("ab\xC3\xA9", mui_editPassword);
    outcome = Request(&scene, mui_actionSetSelection, 3, 9, NULL, mui_success);
    CHECK(Selects(&scene, 1, 4) && outcome.selected, "a password selected by its bullets");
    (void)Request(&scene, mui_actionSetSelection, 1, 3, NULL, mui_errorFormat);
    outcome = Request(&scene, mui_actionReplaceText, 0, 3, "z", mui_success);
    CHECK(Holds(&scene, "zb\xC3\xA9") && outcome.changed, "a password's character replaced");
    FreeScene(&scene);
    // Not editing: refused.
    scene = MakeScene("abc", 0);
    CHECK(muiTextBlock_ClearEditing(scene.service, scene.block) == mui_success, "not editing");
    (void)Request(&scene, mui_actionSetSelection, 0, 1, NULL, mui_errorFormat);
    FreeScene(&scene);
}

int main(void)
{
    TestCalls();
    TestTyping();
    TestDeleting();
    TestLimit();
    TestRules();
    TestFilters();
    TestLength();
    TestElsewhere();
    TestUnitsAround();
    TestPointer();
    TestParagraphSeparators();
    TestDragAfterAnEdit();
    TestStrayBytes();
    TestJoinedBytes();
    TestPcKeys();
    TestMacKeys();
    TestPcLines();
    TestMacLines();
    TestDragAndEmpty();
    TestEmptyHeight();
    TestPasswordWithoutMemory();
    TestEditingEdges();
    TestTypingWithoutMemory();
    TestEvents();
    TestComposition();
    TestKeptComposition();
    TestPassword();
    TestPasswordLater();
    TestScroll();
    TestAccessRequests();
    TestStaleAccessOffsets();
    return s_failures == 0 ? 0 : 1;
}
