// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// Dear ImGui's and RmlUi's side of the full-frame comparison
// (compare_frame.c says what each step does).
//
// Dear ImGui draws each panel as a window without decoration at its
// place, a row as its icon (a rectangle in the window's draw list), the
// label, the value at the row's end and a progress bar 80 by 6. Its
// renderer is told it takes textures, so the font atlas fills as glyphs
// are first drawn, and the textures it asks for are marked made.
//
// RmlUi loads the dashboard as one document whose RCSS lays it out with
// flexbox, as Maul UI does. Its render interface keeps no geometry: it
// numbers what it is given and draws nothing, so the frame is RmlUi's
// own work, the layout, text and geometry it makes.

#include "frame_scene.h"
#include "imgui.h"

#include <RmlUi/Core.h>
#include <RmlUi/Core/ElementText.h>
#include <cstdio>
#include <cstdlib>
#include <string>

// Dear ImGui ------------------------------------------------------------

namespace
{

struct Imgui
{
    Dashboard dashboard;
    ImGuiContext* context;
};

// Marks every texture Dear ImGui asks for as made, as a renderer would.
void ServeTextures(ImDrawData* data)
{
    if (data->Textures == nullptr)
    {
        return;
    }
    for (ImTextureData* texture : *data->Textures)
    {
        if (texture->Status == ImTextureStatus_WantCreate ||
            texture->Status == ImTextureStatus_WantUpdates)
        {
            texture->SetTexID((ImTextureID)1);
            texture->SetStatus(ImTextureStatus_OK);
        }
        else if (texture->Status == ImTextureStatus_WantDestroy)
        {
            texture->SetTexID(ImTextureID_Invalid);
            texture->SetStatus(ImTextureStatus_Destroyed);
        }
    }
}

ImDrawData* ImguiFrame(Imgui* imgui)
{
    const Dashboard& dashboard = imgui->dashboard;
    ImGui::SetCurrentContext(imgui->context);
    ImGuiIO& io = ImGui::GetIO();
    io.DeltaTime = 1.0f / 60.0f;
    ImGui::NewFrame();
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                   ImGuiWindowFlags_NoSavedSettings |
                                   ImGuiWindowFlags_NoBringToFrontOnFocus;
    const float panelHeight = 8.0f + 30.0f * 20.0f + 24.0f;
    for (int p = 0; p < PANELS; ++p)
    {
        float x = 8.0f + (float)(p % PANEL_COLUMNS) * (PANEL_WIDTH + 8.0f);
        float y = 8.0f + (float)(p / PANEL_COLUMNS) * (panelHeight + 8.0f);
        ImGui::SetNextWindowPos(ImVec2(x, y));
        ImGui::SetNextWindowSize(ImVec2((float)PANEL_WIDTH, panelHeight));
        ImGui::Begin(dashboard.titles[p], nullptr, flags);
        ImGui::TextUnformatted(dashboard.titles[p]);
        ImDrawList* draw = ImGui::GetWindowDrawList();
        float end = ImGui::GetContentRegionAvail().x;
        for (int r = 0; r < PANEL_ROWS; ++r)
        {
            int item = p * PANEL_ROWS + r;
            ImVec2 at = ImGui::GetCursorScreenPos();
            draw->AddRectFilled(at, ImVec2(at.x + 16.0f, at.y + 16.0f),
                                IM_COL32(230, 179, 51, 255));
            ImGui::Dummy(ImVec2(16.0f, 16.0f));
            ImGui::SameLine(0.0f, 6.0f);
            ImGui::TextUnformatted(dashboard.labels[item]);
            float value = ImGui::CalcTextSize(dashboard.values[item]).x;
            ImGui::SameLine(end - 80.0f - 6.0f - value);
            ImGui::TextUnformatted(dashboard.values[item]);
            ImGui::SameLine(0.0f, 6.0f);
            ImGui::ProgressBar(dashboard.fills[item], ImVec2(80.0f, 6.0f), "");
        }
        ImGui::End();
    }
    ImGui::Render();
    ImDrawData* data = ImGui::GetDrawData();
    ServeTextures(data);
    return data;
}

} // namespace

extern "C" void* ImguiMake(void)
{
    Imgui* imgui = new Imgui();
    MakeDashboard(&imgui->dashboard);
    imgui->context = ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.DisplaySize = ImVec2((float)FRAME_WIDTH, (float)FRAME_HEIGHT);
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    std::string path = std::string(COMPARE_FONT_DIR) + "/LiberationSans-Regular.ttf";
    if (io.Fonts->AddFontFromFileTTF(path.c_str(), (float)FONT_SIZE) == nullptr)
    {
        ImGui::DestroyContext(imgui->context);
        delete imgui;
        return nullptr;
    }
    ImGui::GetStyle().ItemSpacing = ImVec2(6.0f, 4.0f);
    ImguiFrame(imgui);
    return imgui;
}

extern "C" void ImguiStep(void* state, int index)
{
    Imgui* imgui = static_cast<Imgui*>(state);
    ChangeDashboard(&imgui->dashboard, index);
    ImguiFrame(imgui);
}

extern "C" void ImguiDestroy(void* state)
{
    Imgui* imgui = static_cast<Imgui*>(state);
    ImGui::DestroyContext(imgui->context);
    delete imgui;
}

// Counts the quads of the frame's text: every glyph of every label must
// be one.
extern "C" bool ImguiCheck(int32_t glyphs)
{
    Imgui* imgui = static_cast<Imgui*>(ImguiMake());
    if (imgui == nullptr)
    {
        std::printf("frame.dashboard imgui: no font\n");
        return false;
    }
    ImDrawData* data = ImguiFrame(imgui);
    // The texture of the font atlas, which only glyphs and the bars'
    // rounded ends sample away from its white pixel, so the quads on it
    // are told from the solid ones by their texture coordinates.
    ImVec2 white = ImGui::GetIO().Fonts->TexUvWhitePixel;
    int32_t quads = 0;
    for (ImDrawList* list : data->CmdLists)
    {
        for (int v = 0; v + 3 < list->VtxBuffer.Size; v += 4)
        {
            const ImDrawVert& corner = list->VtxBuffer[v];
            quads += corner.uv.x != white.x || corner.uv.y != white.y ? 1 : 0;
        }
    }
    std::printf("frame.dashboard imgui: %d vertices, %d textured quads, %d glyphs\n",
                data->TotalVtxCount, (int)quads, (int)glyphs);
    bool drawn = quads >= glyphs;
    ImguiDestroy(imgui);
    return drawn;
}

// RmlUi -----------------------------------------------------------------

namespace
{

class NullRenderer : public Rml::RenderInterface
{
  public:
    Rml::CompiledGeometryHandle CompileGeometry(Rml::Span<const Rml::Vertex> vertices,
                                                Rml::Span<const int> indices) override
    {
        vertexCount += (int64_t)vertices.size();
        (void)indices;
        return (Rml::CompiledGeometryHandle)++geometries;
    }
    void RenderGeometry(Rml::CompiledGeometryHandle geometry, Rml::Vector2f translation,
                        Rml::TextureHandle texture) override
    {
        (void)geometry;
        (void)translation;
        (void)texture;
        ++drawn;
    }
    void ReleaseGeometry(Rml::CompiledGeometryHandle geometry) override
    {
        (void)geometry;
    }
    Rml::TextureHandle LoadTexture(Rml::Vector2i& dimensions, const Rml::String& source) override
    {
        (void)dimensions;
        (void)source;
        return 0;
    }
    Rml::TextureHandle GenerateTexture(Rml::Span<const Rml::byte> source,
                                       Rml::Vector2i dimensions) override
    {
        (void)source;
        (void)dimensions;
        return (Rml::TextureHandle)++textures;
    }
    void ReleaseTexture(Rml::TextureHandle texture) override
    {
        (void)texture;
    }
    void EnableScissorRegion(bool enable) override
    {
        (void)enable;
    }
    void SetScissorRegion(Rml::Rectanglei region) override
    {
        (void)region;
    }

    int64_t vertexCount = 0;
    uint64_t geometries = 0;
    uint64_t textures = 0;
    int64_t drawn = 0;
};

class FixedClock : public Rml::SystemInterface
{
  public:
    double GetElapsedTime() override
    {
        return 0.0;
    }
};

const char* const s_rcss = R"(
body { display: flex; flex-direction: column; align-items: flex-start; row-gap: 8px;
       padding: 8px; width: 1280px; font-family: "Liberation Sans"; font-size: 14px;
       color: #ffffff; }
.panels { display: flex; flex-direction: row; align-items: flex-start; column-gap: 8px; }
.panel { display: flex; flex-direction: column; row-gap: 4px; width: 300px; padding: 8px;
         background-color: #1a1a1fcc; }
.row { display: flex; flex-direction: row; align-items: center; column-gap: 6px; }
.icon { width: 16px; height: 16px; background-color: #e6b333; }
.spacer { flex-grow: 1; }
.track { display: flex; width: 80px; height: 6px; background-color: #333333; }
.fill { background-color: #4dcc4d; }
)";

struct RmlState
{
    Dashboard dashboard;
    NullRenderer renderer;
    FixedClock clock;
    ::Rml::Context* context = nullptr;
    ::Rml::ElementDocument* document = nullptr;
    std::string markup;
    ::Rml::ElementText* values[ITEMS] = {};
    ::Rml::Element* fills[ITEMS] = {};
};

std::string Markup(const Dashboard& dashboard)
{
    std::string rml = "<rml><head><style>";
    rml += s_rcss;
    rml += "</style></head><body>";
    char buffer[512];
    for (int line = 0; line < PANEL_LINES; ++line)
    {
        rml += "<div class=\"panels\">";
        for (int column = 0; column < PANEL_COLUMNS; ++column)
        {
            int p = line * PANEL_COLUMNS + column;
            rml += "<div class=\"panel\"><div>";
            rml += dashboard.titles[p];
            rml += "</div>";
            for (int r = 0; r < PANEL_ROWS; ++r)
            {
                int item = p * PANEL_ROWS + r;
                std::snprintf(buffer, sizeof buffer,
                              "<div class=\"row\"><div class=\"icon\"/><div>%s</div>"
                              "<div class=\"spacer\"/><div id=\"v%d\">%s</div>"
                              "<div class=\"track\"><div id=\"f%d\" class=\"fill\" "
                              "style=\"width: %g%%;\"/></div></div>",
                              dashboard.labels[item], item, dashboard.values[item], item,
                              (double)(dashboard.fills[item] * 100.0f));
                rml += buffer;
            }
            rml += "</div>";
        }
        rml += "</div>";
    }
    rml += "</body></rml>";
    return rml;
}

void RmlLoad(RmlState* rml)
{
    rml->document = rml->context->LoadDocumentFromMemory(rml->markup);
    if (rml->document == nullptr)
    {
        std::fprintf(stderr, "rmlui: the document did not load\n");
        std::exit(1);
    }
    rml->document->Show();
    char id[16];
    for (int item = 0; item < ITEMS; ++item)
    {
        std::snprintf(id, sizeof id, "v%d", item);
        ::Rml::Element* value = rml->document->GetElementById(id);
        std::snprintf(id, sizeof id, "f%d", item);
        rml->fills[item] = rml->document->GetElementById(id);
        if (value == nullptr || value->GetFirstChild() == nullptr || rml->fills[item] == nullptr)
        {
            std::fprintf(stderr, "rmlui: row %d is missing\n", item);
            std::exit(1);
        }
        rml->values[item] = static_cast<::Rml::ElementText*>(value->GetFirstChild());
    }
}

void RmlFrame(RmlState* rml)
{
    rml->context->Update();
    rml->context->Render();
}

RmlState* RmlMake(bool built)
{
    RmlState* rml = new RmlState();
    MakeDashboard(&rml->dashboard);
    rml->markup = Markup(rml->dashboard);
    ::Rml::SetRenderInterface(&rml->renderer);
    ::Rml::SetSystemInterface(&rml->clock);
    ::Rml::Initialise();
    std::string path = std::string(COMPARE_FONT_DIR) + "/LiberationSans-Regular.ttf";
    if (!::Rml::LoadFontFace(path, true))
    {
        ::Rml::Shutdown();
        delete rml;
        return nullptr;
    }
    rml->context = ::Rml::CreateContext("dashboard", ::Rml::Vector2i(FRAME_WIDTH, FRAME_HEIGHT));
    if (built)
    {
        RmlLoad(rml);
        RmlFrame(rml);
    }
    return rml;
}

} // namespace

extern "C" void* RmlMakeBuilt(void)
{
    return RmlMake(true);
}

extern "C" void* RmlMakeEmpty(void)
{
    return RmlMake(false);
}

extern "C" void RmlStepBuild(void* state, int index)
{
    (void)index;
    RmlState* rml = static_cast<RmlState*>(state);
    RmlLoad(rml);
    RmlFrame(rml);
    rml->document->Close();
    // A closed document goes at the next update.
    rml->context->Update();
}

extern "C" void RmlStepStatic(void* state, int index)
{
    (void)index;
    RmlFrame(static_cast<RmlState*>(state));
}

extern "C" void RmlStepChange(void* state, int index)
{
    RmlState* rml = static_cast<RmlState*>(state);
    ChangeDashboard(&rml->dashboard, index);
    for (int k = 0; k < CHANGES; ++k)
    {
        int item = rml->dashboard.changed[k];
        rml->values[item]->SetText(rml->dashboard.values[item]);
        rml->fills[item]->SetProperty(
            ::Rml::PropertyId::Width,
            ::Rml::Property(rml->dashboard.fills[item] * 100.0f, ::Rml::Unit::PERCENT));
    }
    RmlFrame(rml);
}

extern "C" void RmlDestroy(void* state)
{
    RmlState* rml = static_cast<RmlState*>(state);
    ::Rml::Shutdown();
    delete rml;
}

// Counts the glyphs RmlUi gave its text geometry: four vertices each.
extern "C" bool RmlCheck(int32_t glyphs)
{
    RmlState* rml = RmlMake(true);
    if (rml == nullptr)
    {
        std::printf("frame.dashboard rmlui: no font\n");
        return false;
    }
    int64_t before = rml->renderer.drawn;
    RmlFrame(rml);
    std::printf("frame.dashboard rmlui: %lld geometries drawn, %lld vertices made, %d glyphs\n",
                (long long)(rml->renderer.drawn - before), (long long)rml->renderer.vertexCount,
                (int)glyphs);
    bool drawn = rml->renderer.vertexCount >= 4 * (int64_t)glyphs;
    RmlDestroy(rml);
    return drawn;
}
