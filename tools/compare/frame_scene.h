// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// The dashboard the full-frame harness draws in every library: twelve
// panels, four in each of three lines, each 300 wide with a title and 30
// rows. A row is an icon of 16 by 16, a label of one or two words, a
// spacer that grows, a value (a number) and a bar 80 by 6 with its fill.
// In Liberation Sans at 14. A change gives 50 rows a new value and fill,
// as a game's HUD changes some of its numbers every frame.

#ifndef MAUL_UI_FRAME_SCENE_H
#define MAUL_UI_FRAME_SCENE_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum
{
    PANEL_COLUMNS = 4,
    PANEL_LINES = 3,
    PANELS = PANEL_COLUMNS * PANEL_LINES,
    PANEL_ROWS = 30,
    ITEMS = PANELS * PANEL_ROWS,
    CHANGES = 50,
    PANEL_WIDTH = 300,
    FRAME_WIDTH = 1280,
    FRAME_HEIGHT = 2200,
    FONT_SIZE = 14
};

static const char* const s_dashboardWords[] = {
    "speed",  "frame",   "health", "armor", "ammo",  "shield", "energy", "fuel",
    "signal", "network", "memory", "time",  "score", "level",  "rank",   "range",
};

typedef struct Dashboard
{
    char titles[PANELS][16];
    char labels[ITEMS][24];
    char values[ITEMS][8];
    float fills[ITEMS];
    // The rows the last change touched.
    int32_t changed[CHANGES];
} Dashboard;

static void MakeDashboard(Dashboard* dashboard)
{
    memset(dashboard, 0, sizeof *dashboard);
    for (int p = 0; p < PANELS; ++p)
    {
        snprintf(dashboard->titles[p], sizeof dashboard->titles[p], "Panel %d", p + 1);
    }
    for (int i = 0; i < ITEMS; ++i)
    {
        const char* first = s_dashboardWords[(i * 7) % 16];
        if (i % 3 == 0)
        {
            snprintf(dashboard->labels[i], sizeof dashboard->labels[i], "%s %s", first,
                     s_dashboardWords[(i * 5 + 3) % 16]);
        }
        else
        {
            snprintf(dashboard->labels[i], sizeof dashboard->labels[i], "%s", first);
        }
        snprintf(dashboard->values[i], sizeof dashboard->values[i], "%d", (i * 37) % 1000);
        dashboard->fills[i] = (float)((i * 13) % 100) / 100.0f;
    }
}

// The change of a step's index: 50 rows spread over the panels, each a
// new value and fill.
static void ChangeDashboard(Dashboard* dashboard, int index)
{
    for (int k = 0; k < CHANGES; ++k)
    {
        int32_t row = (int32_t)(((uint32_t)index * CHANGES + (uint32_t)k) * 7919u % ITEMS);
        dashboard->changed[k] = row;
        snprintf(dashboard->values[row], sizeof dashboard->values[row], "%d",
                 (index * 31 + k * 17) % 10000);
        dashboard->fills[row] = (float)((index + k * 3) % 100) / 100.0f;
    }
}

// The glyphs the dashboard's text needs: its letters and digits, and its
// spaces too when spaces counts, as Maul UI places a space's glyph and
// Dear ImGui does not.
static int32_t DashboardGlyphs(const Dashboard* dashboard, bool spaces)
{
    int32_t count = 0;
    const char* texts[3] = {NULL, NULL, NULL};
    for (int i = 0; i < ITEMS + PANELS; ++i)
    {
        texts[0] = i < PANELS ? dashboard->titles[i] : "";
        texts[1] = i < ITEMS ? dashboard->labels[i] : "";
        texts[2] = i < ITEMS ? dashboard->values[i] : "";
        for (int t = 0; t < 3; ++t)
        {
            for (const char* c = texts[t]; *c != '\0'; ++c)
            {
                count += spaces || *c != ' ' ? 1 : 0;
            }
        }
    }
    return count;
}

#endif // MAUL_UI_FRAME_SCENE_H
