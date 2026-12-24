#include "engine/devtools/imgui_layer.h"

#include "engine/log/sh_log.h"
#include "render/text/font.h"

#include "backends/imgui_impl_sdl3.h"
#include "imgui.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstring>

namespace sh::devtools {

void ImGuiLayer::add_panel(std::string name, std::function<void()> build) {
    std::erase_if(panels_, [&](const Panel& p) { return p.name == name; });
    panels_.push_back({std::move(name), std::move(build), true});
}

bool ImGuiLayer::start(SDL_Window* window, frame::Renderer& renderer) {
    if (started_) return true;
    window_ = window;
    renderer_ = &renderer;
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.BackendRendererName = "sh_draw2d";
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    ImGui::StyleColorsDark();
    const auto font = text::builtin_mono_font();
    ImFontConfig config;
    config.FontDataOwnedByAtlas = false;
    io.Fonts->AddFontFromMemoryTTF(const_cast<std::uint8_t*>(font.data()), static_cast<int>(font.size()), 15.f, &config);
    if (!ImGui_ImplSDL3_InitForOther(window)) {
        SH_WARN("[DEV] Dear ImGui did not start");
        ImGui::DestroyContext();
        return false;
    }
    started_ = true;
    return true;
}

void ImGuiLayer::stop() {
    if (!started_) return;
    for (ImTextureData* t : ImGui::GetPlatformIO().Textures) {
        if (t->TexID != ImTextureID_Invalid) renderer_->textures().destroy({static_cast<std::uint32_t>(t->TexID)});
        t->SetTexID(ImTextureID_Invalid);
        t->SetStatus(ImTextureStatus_Destroyed);
    }
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    started_ = false;
}

bool ImGuiLayer::handle(const SDL_Event& event) {
    if (!started_ || !visible()) return false;
    ImGui_ImplSDL3_ProcessEvent(&event);
    const ImGuiIO& io = ImGui::GetIO();
    switch (event.type) {
        case SDL_EVENT_MOUSE_MOTION:
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_WHEEL: return io.WantCaptureMouse;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_TEXT_INPUT: return io.WantCaptureKeyboard && io.WantTextInput;
        default: return false;
    }
}

void ImGuiLayer::update_textures() {
    for (ImTextureData* t : ImGui::GetPlatformIO().Textures) {
        gfx::Textures& textures = renderer_->textures();
        if (t->Status == ImTextureStatus_WantCreate) {
            gfx::TextureOptions options;
            options.mips = false;
            options.wrap_u = options.wrap_v = gfx::Wrap::Clamp;
            options.filtering = gfx::Filtering::Bilinear;
            options.name = "imgui";
            const auto id = textures.create(t->Width, t->Height,
                                            {static_cast<const std::uint8_t*>(t->GetPixels()),
                                             static_cast<std::size_t>(t->Width * t->Height * 4)},
                                            options);
            t->SetTexID(id.value);
            t->SetStatus(ImTextureStatus_OK);
        } else if (t->Status == ImTextureStatus_WantUpdates) {
            const ImTextureRect& r = t->UpdateRect;
            std::vector<std::uint8_t> pixels(static_cast<std::size_t>(r.w) * r.h * 4);
            for (int y = 0; y < r.h; ++y)
                std::memcpy(&pixels[static_cast<std::size_t>(y) * r.w * 4], t->GetPixelsAt(r.x, r.y + y), r.w * 4u);
            textures.update({static_cast<std::uint32_t>(t->TexID)}, r.x, r.y, r.w, r.h, pixels);
            t->SetStatus(ImTextureStatus_OK);
        } else if (t->Status == ImTextureStatus_WantDestroy && t->UnusedFrames > 0) {
            textures.destroy({static_cast<std::uint32_t>(t->TexID)});
            t->SetTexID(ImTextureID_Invalid);
            t->SetStatus(ImTextureStatus_Destroyed);
        }
    }
}

void ImGuiLayer::build_panels() {
    if (ImGui::BeginMainMenuBar()) {
        if (ImGui::BeginMenu("Panels")) {
            for (Panel& p : panels_) ImGui::MenuItem(p.name.c_str(), nullptr, &p.open);
            ImGui::EndMenu();
        }
        ImGui::EndMainMenuBar();
    }
    float place = 30.f;
    for (Panel& p : panels_) {
        ImGui::SetNextWindowPos({place, place}, ImGuiCond_FirstUseEver);
        place += 28.f;
        if (!p.open) continue;
        ImGui::SetNextWindowSize({380.f, 300.f}, ImGuiCond_FirstUseEver);
        if (ImGui::Begin(p.name.c_str(), &p.open)) p.build();
        ImGui::End();
    }
}

void ImGuiLayer::draw() {
    if (!started_ || !visible()) return;
    if (has_workspace() && workspace_.before) workspace_.before();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    // A copy: what is done in it may end it.
    if (const auto build = workspace_.build) build();
    else build_panels();
    ImGui::Render();
    update_textures();

    const ImDrawData* data = ImGui::GetDrawData();
    draw2d::Canvas& canvas = renderer_->overlay();
    const float sx = data->FramebufferScale.x, sy = data->FramebufferScale.y;
    std::vector<draw2d::Point> points;
    for (const ImDrawList* list : data->CmdLists) {
        for (const ImDrawCmd& cmd : list->CmdBuffer) {
            if (cmd.UserCallback) continue;
            canvas.push_clip({cmd.ClipRect.x * sx, cmd.ClipRect.y * sy, (cmd.ClipRect.z - cmd.ClipRect.x) * sx,
                              (cmd.ClipRect.w - cmd.ClipRect.y) * sy});
            points.clear();
            for (unsigned i = 0; i < cmd.ElemCount; ++i) {
                const ImDrawVert& v = list->VtxBuffer[static_cast<int>(
                    cmd.VtxOffset + list->IdxBuffer[static_cast<int>(cmd.IdxOffset + i)])];
                const ImVec4 c = ImGui::ColorConvertU32ToFloat4(v.col);
                points.push_back({v.pos.x * sx, v.pos.y * sy, v.uv.x, v.uv.y, {c.x, c.y, c.z, c.w}});
            }
            canvas.triangles({static_cast<std::uint32_t>(cmd.GetTexID())}, points);
            canvas.pop_clip();
        }
    }
}

}  // namespace sh::devtools
