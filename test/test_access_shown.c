// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// What changed in the shown tree: each kind of change by itself, and
// random updates against a comparison of every parent's children listed
// before and after.

#include "access_shown.h"
#include "test_harness.h"

#include <stdlib.h>
#include <string.h>

enum
{
    Nodes = 24,
    Told = 64
};

typedef struct Change
{
    muiShownChange change;
    uint64_t parent;
    uint64_t child;
} Change;

typedef struct Bench
{
    muiAccessTree* tree;
    muiShown shown;
    void* block;
    uint64_t scratch[Nodes];
    Change told[Told];
    uint32_t count;
} Bench;

static void Tell(void* user, muiShownChange change, uint64_t parent, uint64_t child)
{
    Bench* bench = user;
    if (bench->count < Told)
    {
        bench->told[bench->count++] = (Change){change, parent, child};
    }
}

static bool Open(Bench* bench)
{
    *bench = (Bench){0};
    muiAccessTreeDef def = muiDefaultAccessTreeDef();
    def.nodes = Nodes;
    bench->block = malloc(muiShownSize(Nodes));
    if (bench->block == NULL || muiCreateAccessTree(&def, &bench->tree) != mui_success)
    {
        return false;
    }
    muiShownInit(&bench->shown, bench->block, Nodes);
    return true;
}

static void Close(Bench* bench)
{
    muiDestroyAccessTree(bench->tree);
    free(bench->block);
}

// The nodes of a flat description: each node's id, its flags, and its
// children up to a 0.
typedef struct Line
{
    uint64_t id;
    uint32_t flags;
    uint64_t children[8];
} Line;

// Sends the lines, the first the root's when it has its id, and compares:
// false for an update refused.
static bool Send(Bench* bench, uint64_t root, const Line* lines, uint32_t count)
{
    muiAccessNode nodes[Nodes];
    const muiAccessNode* sent[Nodes];
    uint64_t children[Nodes * 8];
    uint32_t listed = 0;
    for (uint32_t i = 0; i < count; i++)
    {
        nodes[i] = (muiAccessNode){.id = lines[i].id,
                                   .role = mui_roleButton,
                                   .flags = lines[i].flags,
                                   .firstChild = listed};
        for (uint32_t k = 0; k < 8 && lines[i].children[k] != 0; k++)
        {
            children[listed++] = lines[i].children[k];
            nodes[i].childCount++;
        }
        sent[i] = &nodes[i];
    }
    const muiAccessUpdate update = {sent, count, children, lines[0].id == root ? root : 0,
                                    root, listed};
    bench->count = 0;
    if (muiAccessTree_Apply(bench->tree, &update, NULL) != mui_success)
    {
        return false;
    }
    muiShownCompare(&bench->shown, bench->tree, bench->scratch, Tell, bench);
    return true;
}

static bool ToldOne(const Bench* bench, muiShownChange change, uint64_t parent, uint64_t child)
{
    return bench->count == 1 && bench->told[0].change == change &&
           bench->told[0].parent == parent && bench->told[0].child == child;
}

static void TestEach(void)
{
    Bench bench;
    CHECK(Open(&bench), "a tree and its record");
    CHECK(Send(&bench, 1, (const Line[]){{1, 0, {2, 3}}, {2, 0, {0}}, {3, 0, {0}}}, 3) &&
              ToldOne(&bench, mui_shownMany, 1, 0),
          "a first root");
    CHECK(Send(&bench, 1, (const Line[]){{1, 0, {2, 3}}}, 1) && bench.count == 0,
          "nothing for the same tree");
    CHECK(Send(&bench, 1, (const Line[]){{1, 0, {2, 4, 3}}, {4, 0, {5}}, {5, 0, {0}}}, 3) &&
              ToldOne(&bench, mui_shownAdded, 1, 4),
          "a child with one of its own, told once");
    CHECK(Send(&bench, 1, (const Line[]){{4, mui_accessHidden, {5}}}, 1) &&
              ToldOne(&bench, mui_shownRemoved, 1, 4),
          "a child hidden");
    CHECK(Send(&bench, 1, (const Line[]){{4, 0, {5}}}, 1) && ToldOne(&bench, mui_shownAdded, 1, 4),
          "a hidden child shown");
    CHECK(Send(&bench, 1, (const Line[]){{1, 0, {3, 2, 4}}}, 1) &&
              ToldOne(&bench, mui_shownReordered, 1, 0),
          "children in another order");
    CHECK(Send(&bench, 1, (const Line[]){{1, 0, {3, 6, 4}}, {6, 0, {0}}}, 2) &&
              ToldOne(&bench, mui_shownMany, 1, 0),
          "a child replaced by another");
    CHECK(Send(&bench, 1, (const Line[]){{1, 0, {4, 3}}}, 1) &&
              ToldOne(&bench, mui_shownMany, 1, 0),
          "a child gone and the others in another order");
    CHECK(Send(&bench, 1, (const Line[]){{4, 0, {0}}, {3, 0, {5}}}, 2) && bench.count == 2 &&
              bench.told[0].change == mui_shownRemoved && bench.told[0].parent == 4 &&
              bench.told[0].child == 5 && bench.told[1].change == mui_shownAdded &&
              bench.told[1].parent == 3 && bench.told[1].child == 5,
          "a child moved to another parent");
    // Back to a parent before it in the tree: still told gone first.
    CHECK(Send(&bench, 1, (const Line[]){{4, 0, {5}}, {3, 0, {0}}}, 2) && bench.count == 2 &&
              bench.told[0].change == mui_shownRemoved && bench.told[0].parent == 3 &&
              bench.told[0].child == 5 && bench.told[1].change == mui_shownAdded &&
              bench.told[1].parent == 4 && bench.told[1].child == 5,
          "a child moved to a parent before its own");
    // Moved so again while a child beside it goes.
    CHECK(Send(&bench, 1, (const Line[]){{3, 0, {7, 8}}, {7, 0, {0}}, {8, 0, {0}}}, 3) &&
              ToldOne(&bench, mui_shownMany, 3, 0),
          "two children come");
    CHECK(Send(&bench, 1, (const Line[]){{4, 0, {5, 7}}, {3, 0, {0}}}, 2) && bench.count == 2 &&
              bench.told[0].change == mui_shownMany && bench.told[0].parent == 3 &&
              bench.told[1].change == mui_shownAdded && bench.told[1].parent == 4 &&
              bench.told[1].child == 7,
          "a child moved to a parent before its own as one beside it went");
    // What is not compared but remembered is not told.
    const muiAccessNode bare = {.id = 3, .role = mui_roleButton};
    const muiAccessUpdate update = {(const muiAccessNode*[]){&bare}, 1, NULL, 0, 1, 0};
    CHECK(muiAccessTree_Apply(bench.tree, &update, NULL) == mui_success, "a child gone unseen");
    muiShownRemember(&bench.shown, bench.tree, bench.scratch);
    bench.count = 0;
    muiShownCompare(&bench.shown, bench.tree, bench.scratch, Tell, &bench);
    CHECK(bench.count == 0, "nothing after remembering");
    CHECK(Send(&bench, 9, (const Line[]){{9, 0, {0}}}, 1) && ToldOne(&bench, mui_shownMany, 9, 0),
          "another root");
    Close(&bench);
}

// The shown children of every node, by id; shown false for one not shown.
typedef struct Lists
{
    bool shown[Nodes + 1];
    uint32_t count[Nodes + 1];
    uint64_t children[Nodes + 1][Nodes];
} Lists;

static void ListAll(const muiAccessTree* tree, uint64_t id, Lists* lists)
{
    uint64_t walk[Nodes] = {id};
    uint32_t count = 1;
    memset(lists, 0, sizeof *lists);
    for (uint32_t at = 0; at < count; at++)
    {
        uint64_t node = walk[at];
        lists->shown[node] = true;
        CHECK(muiAccessTree_GetShownChildren(tree, node, lists->children[node], Nodes,
                                             &lists->count[node]) == mui_success,
              "children listed");
        for (uint32_t i = 0; i < lists->count[node] && count < Nodes; i++)
        {
            walk[count++] = lists->children[node][i];
        }
    }
}

static bool Holds(const Lists* lists, uint64_t parent, uint64_t child)
{
    for (uint32_t i = 0; i < lists->count[parent]; i++)
    {
        if (lists->children[parent][i] == child)
        {
            return true;
        }
    }
    return false;
}

// What must be told of a parent: false for nothing.
static bool Expected(const Lists* old, const Lists* now, uint64_t parent, Change* out)
{
    uint64_t keptOld[Nodes];
    uint64_t keptNow[Nodes];
    uint32_t kept = 0;
    uint32_t added = 0;
    uint32_t removed = 0;
    *out = (Change){mui_shownMany, parent, 0};
    for (uint32_t i = 0; i < old->count[parent]; i++)
    {
        uint64_t child = old->children[parent][i];
        if (Holds(now, parent, child))
        {
            keptOld[kept++] = child;
        }
        else
        {
            removed++;
            out->child = child;
        }
    }
    kept = 0;
    for (uint32_t i = 0; i < now->count[parent]; i++)
    {
        uint64_t child = now->children[parent][i];
        if (Holds(old, parent, child))
        {
            keptNow[kept++] = child;
        }
        else
        {
            added++;
            out->child = child;
        }
    }
    bool ordered = memcmp(keptOld, keptNow, kept * sizeof(uint64_t)) == 0;
    if (added + removed == 1 && ordered)
    {
        out->change = added != 0 ? mui_shownAdded : mui_shownRemoved;
        return true;
    }
    out->child = 0;
    out->change = added + removed == 0 ? mui_shownReordered : mui_shownMany;
    return added + removed != 0 || !ordered;
}

// Where a parent was told of, or -1.
static int ToldAt(const Bench* bench, uint64_t parent)
{
    for (uint32_t i = 0; i < bench->count; i++)
    {
        if (bench->told[i].parent == parent)
        {
            return (int)i;
        }
    }
    return -1;
}

// Whether every child that moved between two parents that stayed was told
// gone from the one before it was told of at the other. Two parents that
// both lost and gained have no order that serves both.
static bool GoneFirst(const Bench* bench, const Lists* old, const Lists* now)
{
    for (uint64_t from = 1; from <= Nodes; from++)
    {
        for (uint32_t i = 0; now->shown[from] && i < old->count[from]; i++)
        {
            for (uint64_t to = 1; to <= Nodes; to++)
            {
                if (to == from || !old->shown[to] || !Holds(now, to, old->children[from][i]))
                {
                    continue;
                }
                int gone = ToldAt(bench, from);
                int come = ToldAt(bench, to);
                bool both = gone >= 0 && come >= 0 && bench->told[gone].change == mui_shownMany &&
                            bench->told[come].change == mui_shownMany;
                if (gone < 0 || come < 0 || (gone > come && !both))
                {
                    return false;
                }
            }
        }
    }
    return true;
}

static uint32_t Random(uint32_t* state, uint32_t below)
{
    *state = *state * 1664525u + 1013904223u;
    return (*state >> 16) % below;
}

// A random tree over the ids 1 to Nodes, 1 its root: each next id left
// out, or put under one already in it at a random place. Those the tree
// holds and this one leaves out are sent with no children, as a node may
// move only from a parent sent.
static uint32_t RandomTree(uint32_t* state, const muiAccessTree* tree, Line* lines)
{
    uint64_t left[Nodes];
    uint32_t leftCount = 0;
    uint32_t count = 1;
    memset(lines, 0, sizeof(Line) * Nodes);
    lines[0].id = 1;
    for (uint64_t id = 2; id <= Nodes; id++)
    {
        uint32_t parent = Random(state, count);
        uint64_t* children = lines[parent].children;
        if (Random(state, 4) == 0 || children[6] != 0)
        {
            left[leftCount] = id;
            leftCount += muiAccessTree_Find(tree, id) != NULL ? 1 : 0;
            continue;
        }
        uint32_t held = 0;
        while (children[held] != 0)
        {
            held++;
        }
        uint32_t at = Random(state, held + 1);
        memmove(&children[at + 1], &children[at], (held - at) * sizeof(uint64_t));
        children[at] = id;
        lines[count].id = id;
        lines[count++].flags = Random(state, 6) == 0 ? mui_accessHidden : 0;
    }
    for (uint32_t i = 0; i < leftCount; i++)
    {
        lines[count++].id = left[i];
    }
    return count;
}

static void TestRandom(void)
{
    static Lists s_old;
    static Lists s_now;
    Bench bench;
    CHECK(Open(&bench), "a tree and its record");
    uint32_t state = 7;
    bool ok = true;
    Line lines[Nodes];
    CHECK(Send(&bench, 1, lines, RandomTree(&state, bench.tree, lines)), "a first tree");
    for (int round = 0; round < 5000 && ok; round++)
    {
        ListAll(bench.tree, 1, &s_old);
        ok = Send(&bench, 1, lines, RandomTree(&state, bench.tree, lines));
        ListAll(bench.tree, 1, &s_now);
        uint32_t expected = 0;
        for (uint64_t id = 1; id <= Nodes; id++)
        {
            Change change;
            if (!s_old.shown[id] || !s_now.shown[id] || !Expected(&s_old, &s_now, id, &change))
            {
                continue;
            }
            expected++;
            bool told = false;
            for (uint32_t i = 0; i < bench.count; i++)
            {
                told = told || (bench.told[i].change == change.change &&
                                bench.told[i].parent == id && bench.told[i].child == change.child);
            }
            ok = ok && told;
        }
        ok = ok && bench.count == expected && GoneFirst(&bench, &s_old, &s_now);
    }
    CHECK(ok, "random updates told as a comparison of the lists tells");
    Close(&bench);
}

int main(void)
{
    TestEach();
    TestRandom();
    return s_failures == 0 ? 0 : 1;
}
