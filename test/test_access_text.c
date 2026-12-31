// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// A value text's marks: the selection, lines, words and clusters the
// host's text function gives, read for a node the update sends, kept where
// they fit the text; the tree copying them, refusing those that do not
// fit, writing them, and answering where a range is and what lies at a
// point.

#include "access_record.h"
#include "access_text.h"
#include "test_harness.h"

#include "maul-ui/access.h"
#include "maul-ui/access_tree.h"
#include "maul-ui/context.h"
#include "maul-ui/layout.h"
#include "maul-ui/node.h"
#include "maul-ui/style.h"

#include <math.h>
#include <string.h>

static const muiNodeId s_nullNode = {0, 0};

// What the reader gives: "héllo wörld" with its selection, two lines and
// two words; how often it was read, and how often for boundaries.
static const char s_text[] = "h\xC3\xA9llo w\xC3\xB6rld";
static size_t s_lines[2] = {0, 7};
static muiAccessWord s_words[2] = {{0, 6}, {7, 13}};
static muiAccessTextMarks s_marks = {1, 1, true, s_lines, 2, s_words, 2, NULL, NULL, 0};
static uint32_t s_reads;
static uint32_t s_boundaryReads;

static bool ReadMarks(void* user, muiNodeId nodeId, uint64_t hostKey, const muiRect* shown,
                      muiAccessContent* contentOut)
{
    (void)user;
    (void)nodeId;
    (void)hostKey;
    s_reads++;
    s_boundaryReads += shown != NULL ? 1u : 0u;
    *contentOut = (muiAccessContent){s_text, sizeof s_text - 1, s_marks};
    return true;
}

static muiNodeId Content(muiContext* context, muiNodeId parent)
{
    muiNodeDef def = muiDefaultNodeDef();
    def.hostKey = 1;
    muiNodeId node = s_nullNode;
    CHECK(muiCreateNode(context, &def, &node) == mui_success, "node");
    if (parent.index1 != 0)
    {
        CHECK(muiNode_InsertChild(context, parent, node, s_nullNode) == mui_success, "insert");
    }
    muiLayoutStyle style = muiDefaultLayoutStyle();
    style.content = mui_contentHost;
    CHECK(muiNode_SetLayoutValues(context, node, &style, MUI_PROPERTY_BIT(mui_propertyContent)) ==
              mui_success,
          "content");
    return node;
}

static const muiAccessNode* Sent(const muiAccessUpdate* update, muiNodeId node)
{
    for (uint32_t i = 0; i < update->nodeCount; i++)
    {
        if (update->nodes[i]->id == muiNode_GetAccessId(node))
        {
            return update->nodes[i];
        }
    }
    return NULL;
}

static muiAccessUpdate Build(muiContext* context, muiNodeId root)
{
    muiAccessUpdate update;
    CHECK(muiNode_BuildAccessUpdate(context, root, &update) == mui_success, "build");
    return update;
}

static void TestRead(void)
{
    muiContextDef def = muiDefaultContextDef();
    muiContext* context = NULL;
    CHECK(muiCreateContext(&def, &context) == mui_success, "context");
    muiNodeId root = Content(context, s_nullNode);
    CHECK(muiContext_SetAccessTextFunction(context, ReadMarks, NULL) == mui_success &&
              muiNode_EnableAccess(context, root, true) == mui_success,
          "reading");
    muiAccessUpdate update = Build(context, root);
    const muiAccessNode* node = Sent(&update, root);
    CHECK(node != NULL && node->marks.selected && node->marks.anchor == 1 &&
              node->marks.focus == 1 && node->marks.lineCount == 2 &&
              node->marks.lineStarts[1] == 7 && node->marks.wordCount == 2 &&
              node->marks.words[1].end == 13 && s_reads == 2 && s_boundaryReads == 1,
          "the selection, lines and words, boundaries read once it is sent");
    // Visited again, the same: read without boundaries, not sent.
    CHECK(muiNode_MarkAccessChanged(context, root) == mui_success, "marked");
    update = Build(context, root);
    CHECK(update.nodeCount == 0 && s_reads == 3 && s_boundaryReads == 1, "the same");
    // The caret moved: sent, with boundaries.
    s_marks.focus = 3;
    CHECK(muiNode_MarkAccessChanged(context, root) == mui_success, "the caret moved");
    update = Build(context, root);
    node = Sent(&update, root);
    CHECK(node != NULL && node->marks.anchor == 1 && node->marks.focus == 3 &&
              node->marks.lineCount == 2 && s_boundaryReads == 2,
          "the caret told");
    // Not editing any more: no selection, sent.
    s_marks.selected = false;
    CHECK(muiNode_MarkAccessChanged(context, root) == mui_success, "unselected");
    update = Build(context, root);
    node = Sent(&update, root);
    CHECK(node != NULL && !node->marks.selected, "no selection");
    CHECK(muiNode_MarkAccessChanged(NULL, root) == mui_errorInvalid &&
              muiNode_MarkAccessChanged(context, s_nullNode) == mui_errorInvalid,
          "refused");
    muiNodeId gone = Content(context, s_nullNode);
    CHECK(muiDestroyNode(context, gone) == mui_success &&
              muiNode_MarkAccessChanged(context, gone) == mui_errorStale,
          "a node gone");
    s_marks.selected = true;
    s_marks.focus = 1;
    muiDestroyContext(context);
}

static const char* s_changing;

static bool ReadChanging(void* user, muiNodeId nodeId, uint64_t hostKey, const muiRect* shown,
                         muiAccessContent* contentOut)
{
    (void)user;
    (void)nodeId;
    (void)hostKey;
    (void)shown;
    *contentOut = (muiAccessContent){.text = s_changing, .length = strlen(s_changing)};
    return true;
}

// A text that changed is told by its fingerprint alone. Here the change is
// one high bit of three bytes, '.' for 'n', placed so that the first of
// them can cancel the other two in a fingerprint that mixes high bits too
// little; whether it does depends on the rest of the text.
static void TestSmallChange(void)
{
    static const char* const s_texts[][2] = {
        {"Version.1.2.3.4.", "Versionn1.2n3.4n"}, {"section.see.4.1.", "sectionnseen4.1n"},
        {"Chapter.the.end.", "Chapternthenendn"}, {"0123456.890.234.", "0123456n890n234n"},
        {"Press E.or .hit.", "Press Enor nhitn"}, {"a b c d. e . f .", "a b c dn e n f n"},
        {"loading.12 .000.", "loadingn12 n000n"}, {"Quest 7.Go .now.", "Quest 7nGo nnown"},
        {"player1.won.the.", "player1nwonnthen"}, {"New map.six.out.", "New mapnsixnoutn"},
        {"Restart.or .not.", "Restartnor nnotn"}, {"12 of 9.ok .yes.", "12 of 9nok nyesn"},
    };
    muiContextDef def = muiDefaultContextDef();
    muiContext* context = NULL;
    CHECK(muiCreateContext(&def, &context) == mui_success, "context");
    muiNodeId root = Content(context, s_nullNode);
    s_changing = "first";
    CHECK(muiContext_SetAccessTextFunction(context, ReadChanging, NULL) == mui_success &&
              muiNode_EnableAccess(context, root, true) == mui_success,
          "reading");
    (void)Build(context, root);
    for (size_t i = 0; i < sizeof s_texts / sizeof s_texts[0]; i++)
    {
        for (size_t k = 0; k < 2; k++)
        {
            s_changing = s_texts[i][k];
            CHECK(muiNode_MarkAccessChanged(context, root) == mui_success, "changed");
            muiAccessUpdate update = Build(context, root);
            const muiAccessNode* node = Sent(&update, root);
            CHECK(node != NULL && node->textLength[mui_accessValue] == strlen(s_changing) &&
                      memcmp(node->text[mui_accessValue], s_changing, strlen(s_changing)) == 0,
                  "a changed text is sent");
        }
    }
    muiDestroyContext(context);
}

// Marks that do not fit the text are left out, each part alone.
static void TestUnfit(void)
{
    muiContextDef def = muiDefaultContextDef();
    muiContext* context = NULL;
    CHECK(muiCreateContext(&def, &context) == mui_success, "context");
    muiNodeId root = Content(context, s_nullNode);
    CHECK(muiContext_SetAccessTextFunction(context, ReadMarks, NULL) == mui_success &&
              muiNode_EnableAccess(context, root, true) == mui_success,
          "reading");
    // Inside é, a line not from 0, words overlapping.
    s_marks.focus = 2;
    s_lines[0] = 1;
    s_words[1].start = 5;
    muiAccessUpdate update = Build(context, root);
    const muiAccessNode* node = Sent(&update, root);
    CHECK(node != NULL && !node->marks.selected && node->marks.lineCount == 0 &&
              node->marks.lineStarts == NULL && node->marks.wordCount == 0,
          "all left out");
    // Past the text; lines not ascending; a word empty.
    s_marks.focus = 14;
    s_lines[0] = 0;
    s_lines[1] = 0;
    s_words[1] = (muiAccessWord){7, 7};
    CHECK(muiNode_MarkAccessChanged(context, root) == mui_success, "marked");
    update = Build(context, root);
    CHECK(update.nodeCount == 0, "left out again: nothing to tell");
    // The selection fits again, the rest not: the selection alone.
    s_marks.focus = 13;
    CHECK(muiNode_MarkAccessChanged(context, root) == mui_success, "marked again");
    update = Build(context, root);
    node = Sent(&update, root);
    CHECK(node != NULL && node->marks.selected && node->marks.focus == 13 &&
              node->marks.lineCount == 0 && node->marks.wordCount == 0,
          "the selection kept alone");
    // Where size_t has 64 bits, 2^32 + 1 is past the text, not 1.
    if (sizeof(size_t) > sizeof(uint32_t))
    {
        s_marks.focus = (size_t)UINT32_MAX + 2;
        CHECK(muiNode_MarkAccessChanged(context, root) == mui_success, "marked past 32 bits");
        update = Build(context, root);
        node = Sent(&update, root);
        CHECK(node != NULL && !node->marks.selected, "a focus past 32 bits left out");
    }
    s_marks.focus = 1;
    s_lines[1] = 7;
    s_words[1] = (muiAccessWord){7, 13};
    muiDestroyContext(context);
}

static bool Takes(const muiAccessNode* node, muiAccessAction action)
{
    return node != NULL && (node->actions & (1u << action)) != 0;
}

// Text being edited takes its selection set and its text replaced; read
// only, its selection alone; disabled or not edited, neither. An empty
// field is a value. The context leaves both to the host.
static void TestActions(void)
{
    muiContextDef def = muiDefaultContextDef();
    muiContext* context = NULL;
    CHECK(muiCreateContext(&def, &context) == mui_success, "context");
    muiNodeId root = Content(context, s_nullNode);
    CHECK(muiContext_SetAccessTextFunction(context, ReadMarks, NULL) == mui_success &&
              muiNode_EnableAccess(context, root, true) == mui_success,
          "reading");
    muiAccessUpdate update = Build(context, root);
    CHECK(Takes(Sent(&update, root), mui_actionSetSelection) &&
              Takes(Sent(&update, root), mui_actionReplaceText),
          "both taken");
    bool handled = true;
    muiAccessRequest request = {.action = mui_actionReplaceText,
                                .target = muiNode_GetAccessId(root)};
    CHECK(muiContext_PerformAccessAction(context, &request, &handled) == mui_empty && !handled,
          "the host's, not the context's");
    request.action = mui_actionSetSelection;
    CHECK(muiContext_PerformAccessAction(context, &request, &handled) == mui_empty && !handled,
          "a selection too");
    CHECK(muiNode_SetAccessFlags(context, root, mui_accessReadOnly) == mui_success, "read only");
    update = Build(context, root);
    CHECK(Takes(Sent(&update, root), mui_actionSetSelection) &&
              !Takes(Sent(&update, root), mui_actionReplaceText),
          "read only: the selection alone");
    CHECK(muiNode_SetAccessFlags(context, root, 0) == mui_success &&
              muiNode_SetStates(context, root, mui_stateDisabled) == mui_success,
          "disabled");
    update = Build(context, root);
    CHECK(!Takes(Sent(&update, root), mui_actionSetSelection) &&
              !Takes(Sent(&update, root), mui_actionReplaceText),
          "disabled: neither");
    CHECK(muiNode_SetStates(context, root, 0) == mui_success, "enabled");
    s_marks.selected = false;
    update = Build(context, root);
    CHECK(!Takes(Sent(&update, root), mui_actionSetSelection), "not edited: neither");
    muiDestroyContext(context);
    s_marks.selected = true;
}

// An empty text being edited is an empty value with its caret; not
// edited, none.
static const char* s_emptyText = "";
static bool ReadEmpty(void* user, muiNodeId nodeId, uint64_t hostKey, const muiRect* shown,
                      muiAccessContent* contentOut)
{
    (void)user;
    (void)nodeId;
    (void)hostKey;
    (void)shown;
    *contentOut = (muiAccessContent){s_emptyText, 0, {.selected = s_marks.selected}};
    return true;
}

static void TestEmpty(void)
{
    muiContextDef def = muiDefaultContextDef();
    muiContext* context = NULL;
    CHECK(muiCreateContext(&def, &context) == mui_success, "context");
    muiNodeId root = Content(context, s_nullNode);
    CHECK(muiContext_SetAccessTextFunction(context, ReadEmpty, NULL) == mui_success &&
              muiNode_EnableAccess(context, root, true) == mui_success,
          "reading");
    muiAccessUpdate update = Build(context, root);
    const muiAccessNode* node = Sent(&update, root);
    CHECK(node != NULL && node->text[mui_accessValue] != NULL &&
              node->textLength[mui_accessValue] == 0 && node->marks.selected &&
              node->marks.focus == 0 && Takes(node, mui_actionReplaceText),
          "an empty field: an empty value, the caret at 0");
    s_marks.selected = false;
    CHECK(muiNode_MarkAccessChanged(context, root) == mui_success, "marked");
    update = Build(context, root);
    node = Sent(&update, root);
    CHECK(node != NULL && node->text[mui_accessValue] == NULL && !node->marks.selected,
          "not edited: none");
    s_marks.selected = true;
    muiDestroyContext(context);
}

static muiAccessUpdate One(const muiAccessNode* const* node)
{
    return (muiAccessUpdate){node, 1, NULL, 1, 1, 0};
}

// The tree copies marks that fit, refuses an update with marks that do
// not, and writes them.
static void TestTree(void)
{
    muiAccessTreeDef def = muiDefaultAccessTreeDef();
    def.nodes = 4;
    muiAccessTree* tree = NULL;
    CHECK(muiCreateAccessTree(&def, &tree) == mui_success, "tree");
    size_t lines[2] = {0, 7};
    muiAccessWord words[2] = {{0, 6}, {7, 13}};
    muiAccessNode node = {.id = 1, .role = mui_roleTextInput};
    node.text[mui_accessValue] = s_text;
    node.textLength[mui_accessValue] = sizeof s_text - 1;
    node.marks = (muiAccessTextMarks){3, 1, true, lines, 2, words, 2, NULL, NULL, 0};
    const muiAccessNode* sent[1] = {&node};
    muiAccessUpdate update = One(sent);
    CHECK(muiAccessTree_Apply(tree, &update, NULL) == mui_success, "applied");
    lines[1] = 8;
    words[0].end = 5;
    const muiAccessNode* held = muiAccessTree_Find(tree, 1);
    CHECK(held != NULL && held->marks.lineStarts != lines && held->marks.lineStarts[1] == 7 &&
              held->marks.words[0].end == 6 && held->marks.anchor == 3,
          "copied");
    char text[256];
    size_t length = 0;
    CHECK(muiAccessTree_Write(tree, text, sizeof text, &length) == mui_success &&
              strstr(text, " selection=3-1 lines=2 words=2\n") != NULL,
          "written");
    // Each part that does not fit refuses the update, the tree kept.
    muiAccessNode bad = node;
    bad.marks.focus = 2;
    sent[0] = &bad;
    update = One(sent);
    CHECK(muiAccessTree_Apply(tree, &update, NULL) == mui_errorInvalid, "inside a character");
    bad = node;
    bad.marks.lineStarts = NULL;
    CHECK(muiAccessTree_Apply(tree, &update, NULL) == mui_errorInvalid, "no line starts");
    bad = node;
    lines[1] = 14;
    CHECK(muiAccessTree_Apply(tree, &update, NULL) == mui_errorInvalid, "a line past the end");
    lines[1] = 7;
    bad = node;
    words[0].end = 8;
    CHECK(muiAccessTree_Apply(tree, &update, NULL) == mui_errorInvalid, "words overlapping");
    words[0].end = 6;
    // A text past the limit is refused before a byte of it is read.
    bad = node;
    bad.textLength[mui_accessValue] = (size_t)MUI_MAX_TEXT_BYTES + 1;
    uint64_t misuse = muiAccessTree_GetMisuse(tree);
    CHECK(muiAccessTree_Apply(tree, &update, NULL) == mui_errorLimit &&
              muiAccessTree_GetMisuse(tree) == misuse + 1,
          "a text past the limit, counted");
    // Where size_t has 64 bits, 2^32 + 3 is past the text, not 3.
    if (sizeof(size_t) > sizeof(uint32_t))
    {
        bad = node;
        bad.marks.anchor = (size_t)UINT32_MAX + 4;
        CHECK(muiAccessTree_Apply(tree, &update, NULL) == mui_errorInvalid,
              "an anchor past 32 bits");
    }
    bad = node;
    bad.marks.words = NULL;
    CHECK(muiAccessTree_Apply(tree, &update, NULL) == mui_errorInvalid, "no words");
    bad = node;
    bad.text[mui_accessValue] = NULL;
    CHECK(muiAccessTree_Apply(tree, &update, NULL) == mui_errorInvalid, "no text");
    held = muiAccessTree_Find(tree, 1);
    CHECK(held->marks.focus == 1 && held->marks.lineStarts[1] == 7, "kept");
    // Marks gone: freed, written without them.
    node.marks = (muiAccessTextMarks){0};
    sent[0] = &node;
    CHECK(muiAccessTree_Apply(tree, &update, NULL) == mui_success &&
              muiAccessTree_Write(tree, text, sizeof text, &length) == mui_success &&
              strstr(text, "selection") == NULL && strstr(text, "lines") == NULL,
          "gone");
    muiDestroyAccessTree(tree);
}

// Where a text is shown: "héllo wörld" on two lines, 10 high, the second
// from 7, its node at 100, 50 at twice the size: rectangles of a range
// and the character at a point, through the transform; geometry that
// does not fit refused.
static void TestGeometry(void)
{
    static const size_t s_starts[2] = {0, 7};
    static const muiAccessLineBox s_boxes[2] = {{0.0f, 10.0f, 0, false}, {10.0f, 20.0f, 6, false}};
    static const muiAccessCluster s_clusters[11] = {
        {0, 1, 0.0f, 5.0f},     {1, 3, 5.0f, 10.0f},    {3, 4, 10.0f, 13.0f},  {4, 5, 13.0f, 16.0f},
        {5, 6, 16.0f, 22.0f},   {6, 7, 22.0f, 25.0f},   {7, 8, 0.0f, 8.0f},    {8, 10, 8.0f, 14.0f},
        {10, 11, 14.0f, 18.0f}, {11, 12, 18.0f, 21.0f}, {12, 13, 21.0f, 27.0f}};
    muiAccessTreeDef def = muiDefaultAccessTreeDef();
    def.nodes = 4;
    muiAccessTree* tree = NULL;
    CHECK(muiCreateAccessTree(&def, &tree) == mui_success, "tree");
    muiAccessNode node = {.id = 1,
                          .role = mui_roleTextInput,
                          .bounds = {0.0f, 0.0f, 40.0f, 20.0f},
                          .transform = {2.0f, 0.0f, 0.0f, 2.0f, 100.0f, 50.0f}};
    node.text[mui_accessValue] = s_text;
    node.textLength[mui_accessValue] = sizeof s_text - 1;
    node.marks = (muiAccessTextMarks){.lineStarts = s_starts,
                                      .lineCount = 2,
                                      .lineBoxes = s_boxes,
                                      .clusters = s_clusters,
                                      .clusterCount = 11};
    const muiAccessNode* sent[1] = {&node};
    muiAccessUpdate update = One(sent);
    CHECK(muiAccessTree_Apply(tree, &update, NULL) == mui_success, "applied");
    muiRect rects[2];
    uint32_t count = 0;
    CHECK(muiAccessTree_GetTextRects(tree, 1, 0, 13, rects, 2, &count) == mui_success &&
              count == 2 && rects[0].x == 100.0f && rects[0].y == 50.0f &&
              rects[0].width == 50.0f && rects[0].height == 20.0f && rects[1].y == 70.0f &&
              rects[1].width == 54.0f,
          "a range over two lines: a rectangle each, through the transform");
    CHECK(muiAccessTree_GetTextRects(tree, 1, 1, 3, rects, 2, &count) == mui_success &&
              count == 1 && rects[0].x == 110.0f && rects[0].width == 10.0f &&
              muiAccessTree_GetTextRects(tree, 1, 3, 3, rects, 2, &count) == mui_success &&
              count == 0,
          "a character; an empty range, none");
    CHECK(muiAccessTree_GetTextRects(tree, 1, 0, 13, rects, 1, &count) == mui_errorCapacity &&
              count == 2 &&
              muiAccessTree_GetTextRects(tree, 1, 0, 13, NULL, 0, &count) == mui_errorCapacity &&
              count == 2,
          "counted past the capacity");
    size_t offset = 99;
    CHECK(muiAccessTree_GetTextOffsetAt(tree, 1, 124.0f, 60.0f, &offset) == mui_success &&
              offset == 3 &&
              muiAccessTree_GetTextOffsetAt(tree, 1, 1000.0f, 75.0f, &offset) == mui_success &&
              offset == 12 &&
              muiAccessTree_GetTextOffsetAt(tree, 1, 104.0f, 0.0f, &offset) == mui_success &&
              offset == 0,
          "the character at a point, or the nearest");
    // UTF-16 from é: é, l, l, o, the space, w on the second line, then
    // past the end.
    const muiAllocator allocator = {0};
    bool busy = false;
    muiRect units[12];
    CHECK(muiAccessUnitRects(tree, 1, 1, 12, &allocator, &busy, units) && !busy &&
              units[0].x == 110.0f && units[0].width == 10.0f && units[5].x == 100.0f &&
              units[5].y == 70.0f && units[9].width == 12.0f && units[10].width == -1.0f &&
              units[11].width == -1.0f,
          "a rectangle each UTF-16 unit, none past the text");
    char text[256];
    size_t length = 0;
    CHECK(muiAccessTree_Write(tree, text, sizeof text, &length) == mui_success &&
              strstr(text, " lines=2 clusters=11\n") != NULL,
          "written");
    muiAccessCluster bad[11];
    memcpy(bad, s_clusters, sizeof bad);
    muiAccessLineBox badBoxes[2] = {s_boxes[0], s_boxes[1]};
    muiAccessNode wrong = node;
    wrong.marks.clusters = bad;
    wrong.marks.lineBoxes = badBoxes;
    sent[0] = &wrong;
    bad[1].start = 2;
    CHECK(muiAccessTree_Apply(tree, &update, NULL) == mui_errorInvalid, "inside a character");
    bad[1].start = 1;
    bad[1].left = NAN;
    CHECK(muiAccessTree_Apply(tree, &update, NULL) == mui_errorInvalid, "an edge not finite");
    bad[1].left = 5.0f;
    badBoxes[1].firstCluster = 12;
    CHECK(muiAccessTree_Apply(tree, &update, NULL) == mui_errorInvalid, "past the clusters");
    badBoxes[1].firstCluster = 6;
    wrong.marks.lineBoxes = NULL;
    CHECK(muiAccessTree_Apply(tree, &update, NULL) == mui_errorInvalid, "clusters without boxes");
    // The second line's clusters left out: placed across the node, its
    // characters at its start; clusters on it refused.
    wrong = node;
    badBoxes[1] = (muiAccessLineBox){10.0f, 20.0f, 6, true};
    wrong.marks.lineBoxes = badBoxes;
    wrong.marks.clusters = s_clusters;
    wrong.marks.clusterCount = 6;
    sent[0] = &wrong;
    CHECK(muiAccessTree_Apply(tree, &update, NULL) == mui_success &&
              muiAccessTree_GetTextRects(tree, 1, 4, 9, rects, 2, &count) == mui_success &&
              count == 2 && rects[0].x == 126.0f && rects[1].x == 100.0f &&
              rects[1].width == 80.0f && rects[1].y == 70.0f &&
              muiAccessTree_GetTextOffsetAt(tree, 1, 150.0f, 75.0f, &offset) == mui_success &&
              offset == 7,
          "a line whose clusters are left out");
    wrong.marks.clusterCount = 11;
    CHECK(muiAccessTree_Apply(tree, &update, NULL) == mui_errorInvalid,
          "clusters on a line said to have none");
    // The first line's clusters left out: a range over both lines takes it
    // across the node up to where the second starts; a range on the second
    // alone does not touch it.
    badBoxes[0] = (muiAccessLineBox){0.0f, 10.0f, 0, true};
    badBoxes[1] = (muiAccessLineBox){10.0f, 20.0f, 0, false};
    wrong.marks.clusters = s_clusters + 6;
    wrong.marks.clusterCount = 5;
    CHECK(muiAccessTree_Apply(tree, &update, NULL) == mui_success &&
              muiAccessTree_GetTextRects(tree, 1, 2, 9, rects, 2, &count) == mui_success &&
              count == 2 && rects[0].x == 100.0f && rects[0].width == 80.0f &&
              rects[0].y == 50.0f && rects[1].x == 100.0f && rects[1].width == 28.0f &&
              rects[1].y == 70.0f &&
              muiAccessTree_GetTextRects(tree, 1, 8, 10, rects, 2, &count) == mui_success &&
              count == 1 && rects[0].y == 70.0f &&
              muiAccessTree_GetTextOffsetAt(tree, 1, 150.0f, 55.0f, &offset) == mui_success &&
              offset == 0,
          "a first line whose clusters are left out");
    // Without geometry: nothing to answer by.
    node.marks = (muiAccessTextMarks){0};
    sent[0] = &node;
    CHECK(muiAccessTree_Apply(tree, &update, NULL) == mui_success &&
              muiAccessTree_GetTextRects(tree, 1, 0, 3, rects, 2, &count) == mui_empty &&
              count == 0 &&
              muiAccessTree_GetTextOffsetAt(tree, 1, 0.0f, 0.0f, &offset) == mui_empty &&
              muiAccessTree_GetTextRects(tree, 9, 0, 3, rects, 2, &count) == mui_empty,
          "no clusters; a node not held");
    CHECK(muiAccessTree_GetTextRects(NULL, 1, 0, 3, rects, 2, &count) == mui_errorInvalid &&
              muiAccessTree_GetTextRects(tree, 1, 0, 3, NULL, 2, &count) == mui_errorInvalid &&
              muiAccessTree_GetTextOffsetAt(tree, 1, NAN, 0.0f, &offset) == mui_errorInvalid &&
              muiAccessTree_GetTextOffsetAt(tree, 1, 0.0f, 0.0f, NULL) == mui_errorInvalid,
          "refused");
    muiDestroyAccessTree(tree);
}

// The boundaries every adapter reads a text by, and its offsets in code
// points and UTF-16: "héllo wörld\r\nnext 𝄞" on lines from 7 and 14,
// its words at 0, 7 and 15.
static void TestBoundaries(void)
{
    static const char s_value[] = "h\xC3\xA9llo w\xC3\xB6rld\r\nnext \xF0\x9D\x84\x9E";
    static const size_t s_starts[3] = {0, 7, 15};
    static const muiAccessWord s_three[3] = {{0, 6}, {7, 13}, {15, 19}};
    muiAccessNode node = {.id = 1};
    node.text[mui_accessValue] = s_value;
    node.textLength[mui_accessValue] = sizeof s_value - 1;
    node.marks = (muiAccessTextMarks){
        .lineStarts = s_starts, .lineCount = 3, .words = s_three, .wordCount = 3};
    muiAccessText text = muiAccessValueOf(&node);
    CHECK(text.length == 24 && muiAccessBoundaryAfter(&text, mui_unitCharacter, 1) == 3 &&
              muiAccessBoundaryBefore(&text, mui_unitCharacter, 3) == 1 &&
              muiAccessBoundaryAfter(&text, mui_unitCharacter, 20) == 24 &&
              muiAccessBoundaryBefore(&text, mui_unitCharacter, 24) == 20,
          "characters: code points");
    CHECK(muiAccessBoundaryAfter(&text, mui_unitWord, 0) == 7 &&
              muiAccessBoundaryAfter(&text, mui_unitWord, 15) == 24 &&
              muiAccessBoundaryBefore(&text, mui_unitWord, 7) == 0 &&
              muiAccessBoundaryBefore(&text, mui_unitWord, 9) == 7,
          "words from start to start, the text's ends");
    CHECK(muiAccessBoundaryAfter(&text, mui_unitLine, 3) == 7 &&
              muiAccessBoundaryAfter(&text, mui_unitLine, 14) == 15 &&
              muiAccessBoundaryBefore(&text, mui_unitLine, 15) == 7,
          "lines from their starts");
    CHECK(muiAccessBoundaryAfter(&text, mui_unitParagraph, 0) == 15 &&
              muiAccessBoundaryAfter(&text, mui_unitParagraph, 13) == 15 &&
              muiAccessBoundaryAfter(&text, mui_unitParagraph, 15) == 24 &&
              muiAccessBoundaryBefore(&text, mui_unitParagraph, 20) == 15 &&
              muiAccessBoundaryBefore(&text, mui_unitParagraph, 15) == 0,
          "paragraphs after CR LF, kept whole");
    CHECK(muiAccessBoundaryAfter(&text, mui_unitDocument, 5) == 24 &&
              muiAccessBoundaryBefore(&text, mui_unitDocument, 5) == 0 &&
              muiAccessBoundaryAfter(&text, mui_unitWord, 24) == 24 &&
              muiAccessBoundaryBefore(&text, mui_unitLine, 0) == 0,
          "the document; nothing past the ends");
    CHECK(muiAccessPointsBefore(s_value, 24) == 19 && muiAccessUtf16Before(s_value, 24) == 20 &&
              muiAccessUtf16Before(s_value, 3) == 2 && muiAccessByteOfPoints(&text, 2) == 3 &&
              muiAccessByteOfPoints(&text, 99) == 24 && muiAccessByteOfUtf16(&text, 18) == 20 &&
              muiAccessByteOfUtf16(&text, 19) == 20 && muiAccessByteOfUtf16(&text, 20) == 24,
          "code points and UTF-16 units, a surrogate pair kept whole");
    node.marks = (muiAccessTextMarks){0};
    node.text[mui_accessValue] = NULL;
    text = muiAccessValueOf(&node);
    CHECK(text.length == 0 && muiAccessBoundaryAfter(&text, mui_unitLine, 0) == 0 &&
              muiAccessByteOfUtf16(&text, 3) == 0,
          "no text");
}

// Every mandatory break ends a paragraph: a CR alone, LF, VT, FF, NEL,
// LS and PS, each whole.
static void TestParagraphBreaks(void)
{
    static const char s_value[] = "a\rb\nc\vd\fe\xC2\x85"
                                  "f\xE2\x80\xA8"
                                  "g\xE2\x80\xA9h";
    static const uint32_t s_ends[] = {2, 4, 6, 8, 11, 15, 19, 20};
    muiAccessNode node = {.id = 1};
    node.text[mui_accessValue] = s_value;
    node.textLength[mui_accessValue] = sizeof s_value - 1;
    muiAccessText text = muiAccessValueOf(&node);
    bool forward = text.length == 20;
    uint32_t at = 0;
    for (size_t i = 0; i < sizeof s_ends / sizeof s_ends[0]; i++)
    {
        forward = forward && muiAccessBoundaryAfter(&text, mui_unitParagraph, at) == s_ends[i];
        at = s_ends[i];
    }
    CHECK(forward, "paragraphs end after each break, forward");
    bool backward = true;
    for (size_t i = sizeof s_ends / sizeof s_ends[0] - 1; i > 0; i--)
    {
        backward = backward &&
                   muiAccessBoundaryBefore(&text, mui_unitParagraph, s_ends[i]) == s_ends[i - 1];
    }
    CHECK(backward && muiAccessBoundaryBefore(&text, mui_unitParagraph, 2) == 0,
          "paragraphs start after each break, backward");
    CHECK(muiAccessBoundaryAfter(&text, mui_unitParagraph, 10) == 11 &&
              muiAccessBoundaryBefore(&text, mui_unitParagraph, 13) == 11 &&
              muiAccessBoundaryBefore(&text, mui_unitParagraph, 17) == 15,
          "inside a break of two or three bytes, its paragraphs' edges");
}

// Which value texts are names: a role named by its contents, with no
// label, or one that says the same, and nothing that labels it.
static void TestValueIsName(void)
{
    static const muiAccessLink s_labelled[1] = {{9, mui_relationLabelledBy}};
    muiAccessNode button = {.id = 2, .role = mui_roleButton};
    CHECK(!muiRecordValueIsName(&button), "no text");
    button.text[mui_accessValue] = "OK";
    button.textLength[mui_accessValue] = 2;
    CHECK(muiRecordValueIsName(&button) && muiRecordValueTextOf(&button) == NULL &&
              muiRecordNameKindOf(&button) == mui_accessValue,
          "a button's own text");
    muiAccessNode renamed = button;
    renamed.text[mui_accessValue] = "No";
    CHECK(muiRecordNameDiffers(&button, &renamed) && !muiRecordValueDiffers(&button, &renamed),
          "its text changed, the name and not a value");
    muiAccessNode labelled = button;
    labelled.text[mui_accessLabel] = "OK";
    CHECK(muiRecordValueIsName(&labelled), "a label that says the same");
    labelled.text[mui_accessLabel] = "Accept";
    CHECK(!muiRecordValueIsName(&labelled) && muiRecordValueDiffers(&button, &labelled) &&
              muiRecordNameKindOf(&labelled) == mui_accessLabel,
          "a label that says something else");
    muiAccessNode linked = button;
    linked.links = s_labelled;
    linked.linkCount = 1;
    CHECK(!muiRecordValueIsName(&linked), "labelled by another node");
    muiAccessNode input = button;
    input.role = mui_roleTextInput;
    CHECK(!muiRecordValueIsName(&input), "a field's text");
    input.role = mui_roleComboBox;
    CHECK(!muiRecordValueIsName(&input), "a combo box's choice");
    muiAccessNode numeric = button;
    numeric.flags = mui_accessNumeric;
    CHECK(!muiRecordValueIsName(&numeric), "a number's text");
}

// Text edited in place, in a cell say: a value while it is, and told as
// one, though the cell is named by it before, meanwhile and after.
static void TestEditedValueIsName(void)
{
    muiAccessNode cell = {.id = 2, .role = mui_roleGridCell};
    cell.text[mui_accessValue] = "12";
    cell.textLength[mui_accessValue] = 2;
    muiAccessNode edited = cell;
    edited.marks.selected = true;
    CHECK(muiRecordValueIsName(&cell) && !muiRecordValueIsName(&edited) &&
              muiRecordNameKindOf(&edited) == mui_accessValue,
          "edited, a value as well as the name");
    CHECK(muiRecordValueDiffers(&cell, &edited) && !muiRecordNameDiffers(&cell, &edited),
          "editing begun: a value come, the name the same");
    muiAccessNode typed = edited;
    typed.text[mui_accessValue] = "123";
    typed.textLength[mui_accessValue] = 3;
    CHECK(muiRecordValueDiffers(&edited, &typed) && !muiRecordNameDiffers(&edited, &typed),
          "typed into: the value told alone");
    muiAccessNode done = typed;
    done.marks.selected = false;
    CHECK(muiRecordNameDiffers(&typed, &done) && muiRecordValueIsName(&done),
          "editing ended: the name told");
    edited.text[mui_accessLabel] = "12";
    CHECK(!muiRecordValueIsName(&edited), "a label that says the same as edited text");
}

// Each sequence, well-formed as Unicode defines it or not, at every place
// of a text long enough for the check to take eight bytes at a time around
// it.
static void TestUtf8(void)
{
    static const struct
    {
        const char* bytes;
        size_t length;
        bool formed;
    } cases[] = {
        {"a", 1, true},
        {"\x01", 1, true},
        {"\x7F", 1, true},
        {"\0", 1, false},
        {"\x80", 1, false},
        {"\xFF", 1, false},
        {"\xC3\xA9", 2, true},
        {"\xC1\xBF", 2, false},
        {"\xC3", 1, false},
        {"\xE2\x82\xAC", 3, true},
        {"\xE0\x9F\xBF", 3, false},
        {"\xED\xA0\x80", 3, false},
        {"\xE2\x82", 2, false},
        {"\xF0\x9F\x98\x80", 4, true},
        {"\xF0\x8F\xBF\xBF", 4, false},
        {"\xF4\x90\x80\x80", 4, false},
        {"\xF0\x9F\x98", 3, false},
        {"\x01\0", 2, false},
        {"\0\x01", 2, false},
    };
    for (size_t c = 0; c < sizeof cases / sizeof cases[0]; c++)
    {
        for (size_t length = 0; length <= 40; length++)
        {
            for (size_t at = 0; at <= length; at++)
            {
                unsigned char text[48];
                memset(text, 'x', sizeof text);
                memcpy(text + at, cases[c].bytes, cases[c].length);
                CHECK(muiAccessIsUtf8(text, length + cases[c].length) == cases[c].formed,
                      "a sequence among eight bytes at a time");
            }
        }
    }
    CHECK(muiAccessIsUtf8((const unsigned char*)"", 0), "no text is well-formed");
}

int main(void)
{
    TestUtf8();
    TestValueIsName();
    TestEditedValueIsName();
    TestBoundaries();
    TestParagraphBreaks();
    TestGeometry();
    TestRead();
    TestSmallChange();
    TestUnfit();
    TestActions();
    TestEmpty();
    TestTree();
    return s_failures == 0 ? 0 : 1;
}
