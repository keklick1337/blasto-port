// Dear ImGui panels over the window, drawn through the 2D layer. Any module may build windows between new_frame() and
// draw() with ImGui:: calls (third_party/imgui/imgui.h).
#pragma once

#include "render/frame/renderer.h"

#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

union SDL_Event;
struct SDL_Window;

namespace sh::devtools {

class ImGuiLayer {
public:
    ImGuiLayer() = default;
    ~ImGuiLayer() { stop(); }
    ImGuiLayer(const ImGuiLayer&) = delete;
    ImGuiLayer& operator=(const ImGuiLayer&) = delete;

    // Panels shown while the layer is visible; `build` is called inside the frame.
    void add_panel(std::string name, std::function<void()> build);

    // Windows that take the place of the panels, over the whole window: an editor. An empty one: the panels again.
    struct Workspace {
        std::function<void()> before;      // each frame, outside of it: fonts and style
        std::function<void()> build;
        std::function<bool()> mouse_look;  // the pointer is hidden and its motion turns a view
    };
    void set_workspace(Workspace workspace) { workspace_ = std::move(workspace); }
    bool has_workspace() const { return static_cast<bool>(workspace_.build); }
    bool wants_mouse_look() const { return has_workspace() && workspace_.mouse_look && workspace_.mouse_look(); }

    bool start(SDL_Window* window, frame::Renderer& renderer);
    void stop();
    bool visible() const { return visible_ || has_workspace(); }
    void set_visible(bool visible) { visible_ = visible; }

    // True when a panel took the event.
    bool handle(const SDL_Event& event);
    // Builds the panels and queues them on renderer.overlay(). Nothing happens while hidden.
    void draw();

private:
    void update_textures();
    struct Panel {
        std::string name;
        std::function<void()> build;
        bool open = true;
    };
    void build_panels();
    std::vector<Panel> panels_;
    Workspace workspace_;
    frame::Renderer* renderer_ = nullptr;
    SDL_Window* window_ = nullptr;
    bool visible_ = false, started_ = false;
};

}  // namespace sh::devtools
