// All pictures of the disc and of the mods: small ones to choose from, by the level or model they belong to, and the
// chosen one large, with its transparency, its palettes and what it is; replaced in the mod by a PNG, or written out.
#pragma once

#include "editor/panels/host.h"
#include "editor/panels/library.h"
#include "render/gfx/textures.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <vector>

struct ImDrawList;
struct ImVec2;
namespace blasto::view {
struct Texture;
}

namespace blasto::editor {

// A picture of the game in a list. Its texels that may blend are half transparent; here they look solid.
void draw_solid(ImDrawList* list, const view::Texture& texture, const ImVec2& from, const ImVec2& to);

class TextureBrowser {
public:
    TextureBrowser(PanelHost& host, Library& library) : host_(host), library_(library) {}
    ~TextureBrowser();
    TextureBrowser(const TextureBrowser&) = delete;
    TextureBrowser& operator=(const TextureBrowser&) = delete;

    void draw();
    sh::Result<std::string> command(std::span<const std::string> words);
    // By the path below convert/textures without .png; false when there is none.
    bool show(const std::string& path);
    const std::string& chosen() const { return chosen_; }
    // Puts a PNG file in its place, in the mod. The size may differ: it is stretched over the same surfaces.
    sh::Result<void> replace(const std::filesystem::path& png);
    sh::Result<std::filesystem::path> export_png();
    void refresh();

    std::function<void(const std::string& model)> on_model;  // whose picture it is

private:
    enum class Show : int { Picture, Color, Alpha };
    void draw_list();
    void draw_chosen();
    void draw_picture(float height);
    void load();
    void make_preview();
    void filter();

    PanelHost& host_;
    Library& library_;
    char search_[64] = "";
    std::string kind_;   // "" all
    std::string owner_;  // "" all of the kind
    std::vector<const PictureInfo*> shown_;
    std::string shown_of_;
    unsigned shown_revision_ = ~0u;
    float small_ = 72.f;
    bool scroll_ = false, only_mine_ = false;

    std::string chosen_, loaded_;
    int width_ = 0, height_ = 0;
    std::vector<std::uint8_t> rgba_;
    sh::gfx::TextureId preview_;
    Show show_ = Show::Picture;
    float zoom_ = 0.f;  // 0: as large as fits
    float pan_x_ = 0.f, pan_y_ = 0.f;
    char path_[512] = "";
    bool ask_path_ = false;
};

}  // namespace blasto::editor
