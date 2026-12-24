#include "editor/panels/texture_browser.h"

#include "editor/panels/mod_files.h"
#include "editor/style/style.h"
#include "engine/vfs/vfs.h"
#include "formats/png/sh_png.h"
#include "render/frame/renderer.h"
#include "view/texture_store.h"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <memory>

namespace blasto::editor {

namespace {

constexpr const char* kFolder = "convert/textures/";
constexpr std::array<const char*, 6> kKinds = {"BLF", "BOF", "BLO", "TIM", "PRELOAD", "MAPS"};

std::string file_of(const std::string& path) { return kFolder + path + ".png"; }
std::string last_part(const std::string& path) { return path.substr(path.rfind('/') + 1); }

std::string lower(std::string_view text) {
    std::string out(text);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

const char* kind_name(std::string_view kind) {
    if (kind == "BLF") return tr("panels.textures.levels");
    if (kind == "BOF") return tr("panels.textures.bodies");
    if (kind == "BLO") return tr("panels.textures.objects");
    if (kind == "TIM") return tr("panels.textures.effects");
    if (kind == "PRELOAD") return tr("panels.textures.common");
    if (kind == "MAPS") return tr("panels.textures.maps");
    return tr("panels.textures.all");
}

// What lies behind transparent texels.
void checkerboard(ImDrawList* list, ImVec2 from, ImVec2 to, float side) {
    list->AddRectFilled(from, to, IM_COL32(70, 70, 74, 255));
    for (int row = 0; from.y + static_cast<float>(row) * side < to.y; ++row)
        for (int column = row % 2; from.x + static_cast<float>(column) * side < to.x; column += 2) {
            const ImVec2 at(from.x + static_cast<float>(column) * side, from.y + static_cast<float>(row) * side);
            list->AddRectFilled(at, {std::min(at.x + side, to.x), std::min(at.y + side, to.y)},
                                IM_COL32(104, 104, 110, 255));
        }
}

}  // namespace

void draw_solid(ImDrawList* list, const view::Texture& texture, const ImVec2& from, const ImVec2& to) {
    // Over itself again and again it covers what is behind it, and the holes stay.
    for (int i = 0; i < (texture.translucent ? 4 : 1); ++i)
        list->AddImage(ImTextureRef(static_cast<ImTextureID>(texture.id.value)), from, to);
}

TextureBrowser::~TextureBrowser() {
    if (preview_) host_.renderer().textures().destroy(preview_);
}

void TextureBrowser::refresh() {
    shown_.clear();
    shown_revision_ = ~0u;
    loaded_.clear();
}

bool TextureBrowser::show(const std::string& path) {
    const PictureInfo* p = library_.picture(path);
    if (p == nullptr) return false;
    chosen_ = p->path;
    // The list has to have it.
    kind_ = p->kind;
    owner_ = p->owner;
    search_[0] = '\0';
    only_mine_ = false;
    scroll_ = true;
    return true;
}

void TextureBrowser::filter() {
    const std::string key = kind_ + "|" + owner_ + "|" + search_ + (only_mine_ ? "|mine" : "");
    if (shown_revision_ == library_.revision() && shown_of_ == key) return;
    shown_revision_ = library_.revision();
    shown_of_ = key;
    shown_.clear();
    const std::string wanted = lower(search_);
    for (const PictureInfo& p : library_.pictures()) {
        if (!kind_.empty() && p.kind != kind_) continue;
        if (!owner_.empty() && p.owner != owner_) continue;
        if (!wanted.empty() && lower(p.path).find(wanted) == std::string::npos) continue;
        if (only_mine_ && !is_in_mod(host_, file_of(p.path))) continue;
        shown_.push_back(&p);
    }
}

void TextureBrowser::draw_list() {
    (void)style::search("##search", tr("panels.textures.search"), search_, sizeof search_);
    const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
    ImGui::SetNextItemWidth(half);
    if (ImGui::BeginCombo("##kind", kind_name(kind_), ImGuiComboFlags_HeightLarge)) {
        if (style::combo_item(kind_name(""), kind_.empty())) kind_.clear(), owner_.clear();
        for (const char* kind : kKinds)
            if (style::combo_item(kind_name(kind), kind_ == kind)) kind_ = kind, owner_.clear();
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(half);
    std::vector<std::string> owners;
    for (const PictureInfo& p : library_.pictures())
        if (p.kind == kind_ && !p.owner.empty() && (owners.empty() || owners.back() != p.owner))
            owners.push_back(p.owner);
    ImGui::BeginDisabled(owners.empty());
    if (ImGui::BeginCombo("##owner", owner_.empty() ? tr("panels.textures.any_owner") : owner_.c_str(),
                          ImGuiComboFlags_HeightLarge)) {
        if (style::combo_item(tr("panels.textures.any_owner"), owner_.empty())) owner_.clear();
        for (const std::string& owner : owners)
            if (style::combo_item(owner.c_str(), owner_ == owner)) owner_ = owner;
        ImGui::EndCombo();
    }
    ImGui::EndDisabled();
    filter();
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(style::vec(style::kSecondary), "%s",
                       tr("panels.textures.count", {std::to_string(shown_.size())}).c_str());
    if (host_.mod()) {
        ImGui::SameLine();
        (void)style::checkbox(tr_id("panels.textures.only_mine", "mine").c_str(), &only_mine_);
    }
    ImGui::SameLine();
    const float slider = std::min(style::px(110), ImGui::GetContentRegionAvail().x);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.f, ImGui::GetContentRegionAvail().x - slider));
    ImGui::SetNextItemWidth(slider);
    ImGui::SliderFloat("##small", &small_, 40.f, 160.f, "", ImGuiSliderFlags_None);
    style::item_tip(tr("panels.textures.size.tip"));

    if (ImGui::BeginChild("##pictures", {0.f, 0.f}, ImGuiChildFlags_Borders)) {
        if (shown_.empty()) style::note("%s", tr("panels.nothing_found"));
        const float side = style::px(small_), gap = ImGui::GetStyle().ItemSpacing.x, text = ImGui::GetTextLineHeight();
        const int columns = std::max(1, static_cast<int>((ImGui::GetContentRegionAvail().x + gap) / (side + gap)));
        const int rows = (static_cast<int>(shown_.size()) + columns - 1) / columns;
        const float row_height = side + text + style::px(10);
        if (scroll_) {
            const auto it =
                std::find_if(shown_.begin(), shown_.end(), [&](const PictureInfo* p) { return p->path == chosen_; });
            if (it != shown_.end())
                ImGui::SetScrollY(std::max(0.f, static_cast<float>((it - shown_.begin()) / columns) *
                                                        (row_height + ImGui::GetStyle().ItemSpacing.y) -
                                                    row_height));
            scroll_ = false;
        }
        ImDrawList* list = ImGui::GetWindowDrawList();
        ImGuiListClipper clip;
        clip.Begin(rows, row_height + ImGui::GetStyle().ItemSpacing.y);
        while (clip.Step()) {
            for (int r = clip.DisplayStart; r < clip.DisplayEnd; ++r) {
                for (int c = 0; c < columns; ++c) {
                    const auto n = static_cast<std::size_t>(r * columns + c);
                    if (n >= shown_.size()) break;
                    const PictureInfo& p = *shown_[n];
                    if (c > 0) ImGui::SameLine();
                    ImGui::PushID(p.path.c_str());
                    const ImVec2 at = ImGui::GetCursorScreenPos();
                    if (ImGui::InvisibleButton("##one", {side, row_height})) chosen_ = p.path;
                    const bool here = p.path == chosen_, over = ImGui::IsItemHovered();
                    if (here || over)
                        list->AddRectFilled({at.x - 2.f, at.y - 2.f}, {at.x + side + 2.f, at.y + row_height},
                                            here ? style::kSelectedRow : style::kHover, style::px(3));
                    checkerboard(list, at, {at.x + side, at.y + side}, style::px(6));
                    if (const view::Texture t = host_.textures().by_path(p.path)) {
                        const float larger = static_cast<float>(std::max(p.width, p.height));
                        const float w = side * static_cast<float>(p.width) / larger,
                                    h = side * static_cast<float>(p.height) / larger;
                        const ImVec2 from(at.x + (side - w) * 0.5f, at.y + (side - h) * 0.5f);
                        draw_solid(list, t, from, {from.x + w, from.y + h});
                    }
                    const style::Font small_text(style::Face::Text);
                    const std::string name = style::shortened(p.name.empty() ? last_part(p.path) : p.name, side);
                    list->AddText({at.x + std::max(0.f, (side - ImGui::CalcTextSize(name.c_str()).x) * 0.5f),
                                   at.y + side + style::px(3)},
                                  here ? IM_COL32_WHITE : style::kText, name.c_str());
                    if (over)
                        style::item_tip(
                            (p.path + "\n" + std::to_string(p.width) + " x " + std::to_string(p.height)).c_str());
                    ImGui::PopID();
                }
            }
        }
    }
    ImGui::EndChild();
}

void TextureBrowser::load() {
    if (loaded_ == chosen_) return;
    if (loaded_.empty() || loaded_ != chosen_) zoom_ = 0.f, pan_x_ = pan_y_ = 0.f;
    loaded_ = chosen_;
    rgba_.clear();
    width_ = height_ = 0;
    if (auto pixels = host_.textures().pixels(chosen_)) {
        width_ = pixels->width;
        height_ = pixels->height;
        rgba_ = std::move(pixels->rgba);
    }
    make_preview();
}

void TextureBrowser::make_preview() {
    if (rgba_.empty()) return;
    std::vector<std::uint8_t> shown = rgba_;
    for (std::size_t i = 0; i + 3 < shown.size(); i += 4) {
        if (show_ == Show::Alpha) shown[i] = shown[i + 1] = shown[i + 2] = shown[i + 3];
        // Half transparent texels blend only on surfaces that ask for it; everywhere else they are solid.
        if (show_ != Show::Picture || shown[i + 3] != 0) shown[i + 3] = 255;
    }
    auto& textures = host_.renderer().textures();
    if (preview_ && textures.replace(preview_, width_, height_, shown)) return;
    // Its texels are to be seen, so nothing is smoothed.
    preview_ = textures.create(width_, height_, shown,
                               {.wrap_u = sh::gfx::Wrap::Clamp,
                                .wrap_v = sh::gfx::Wrap::Clamp,
                                .mips = false,
                                .filtering = sh::gfx::Filtering::Nearest,
                                .name = "picture of the editor"});
}

void TextureBrowser::draw_picture(float height) {
    const ImVec2 area(ImGui::GetContentRegionAvail().x, height);
    const ImVec2 at = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##picture", {std::max(area.x, 1.f), std::max(area.y, 1.f)},
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle);
    ImDrawList* list = ImGui::GetWindowDrawList();
    list->AddRectFilled(at, {at.x + area.x, at.y + area.y}, style::kField, style::px(3));
    if (width_ <= 0) return;
    const float w = static_cast<float>(width_), h = static_cast<float>(height_);
    const float fitting = std::max(0.05f, std::min((area.x - style::px(16)) / w, (area.y - style::px(16)) / h));
    float zoom = zoom_ > 0.f ? zoom_ : fitting >= 1.f ? std::floor(fitting) : fitting;
    const ImGuiIO& io = ImGui::GetIO();
    if (ImGui::IsItemHovered()) {
        ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);
        if (io.MouseWheel != 0.f) {
            const float next = std::clamp(zoom * (io.MouseWheel > 0.f ? 1.25f : 0.8f), 0.05f, 64.f);
            // What the pointer rests on stays under it.
            const float mx = io.MousePos.x - (at.x + area.x * 0.5f) - pan_x_,
                        my = io.MousePos.y - (at.y + area.y * 0.5f) - pan_y_;
            pan_x_ -= mx * (next / zoom - 1.f);
            pan_y_ -= my * (next / zoom - 1.f);
            zoom_ = zoom = next;
        }
        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) zoom_ = 0.f, pan_x_ = pan_y_ = 0.f;
    }
    if (ImGui::IsItemActive()) pan_x_ += io.MouseDelta.x, pan_y_ += io.MouseDelta.y;
    const ImVec2 from(std::round(at.x + (area.x - w * zoom) * 0.5f + pan_x_),
                      std::round(at.y + (area.y - h * zoom) * 0.5f + pan_y_));
    const ImVec2 to(from.x + w * zoom, from.y + h * zoom);
    list->PushClipRect(at, {at.x + area.x, at.y + area.y}, true);
    checkerboard(list, {std::max(from.x, at.x), std::max(from.y, at.y)},
                 {std::min(to.x, at.x + area.x), std::min(to.y, at.y + area.y)}, style::px(8));
    list->AddImage(ImTextureRef(static_cast<ImTextureID>(preview_.value)), from, to);
    list->AddRect(from, to, style::kBorder);
    char text[64];
    std::snprintf(text, sizeof text, "%d%%", static_cast<int>(std::lround(zoom * 100.f)));
    list->AddText({at.x + style::px(6), at.y + area.y - ImGui::GetTextLineHeight() - style::px(4)}, style::kSecondary,
                  text);
    list->PopClipRect();
    const int x = static_cast<int>(std::floor((io.MousePos.x - from.x) / zoom)),
              y = static_cast<int>(std::floor((io.MousePos.y - from.y) / zoom));
    if (ImGui::IsItemHovered() && !ImGui::IsItemActive() && x >= 0 && y >= 0 && x < width_ && y < height_) {
        const std::uint8_t* p =
            &rgba_[(static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(x)) * 4];
        const char* alpha = p[3] == 0    ? tr("panels.textures.hole")
                            : p[3] < 255 ? tr("panels.textures.blends")
                                         : tr("panels.textures.opaque");
        ImGui::SetTooltip("%d, %d\n%u %u %u\n%s", x, y, p[0], p[1], p[2], alpha);
    }
}

void TextureBrowser::draw_chosen() {
    const PictureInfo* const known = chosen_.empty() ? nullptr : library_.picture(chosen_);
    if (known == nullptr) {
        style::empty_state(tr("panels.textures.empty"));
        return;
    }
    const PictureInfo p = *known;  // a button below may have the library read again
    load();
    const std::string file = file_of(p.path);
    const bool mine = is_in_mod(host_, file);
    const char* no_mod = host_.mod() ? nullptr : tr("panels.no_mod");
    if (style::flow(tr_id("panels.textures.replace", "replace").c_str(),
                    {.weight = style::Weight::Primary,
                     .icon = Icon::Replace,
                     .tip = tr("panels.textures.replace.tip"),
                     .blocked = no_mod},
                    true)) {
        const bool asked = host_.choose_file("png", [this, path = p.path](std::filesystem::path chosen) {
            if (path != chosen_ && !show(path)) return;
            if (const auto done = replace(chosen); !done) host_.notify(done.error(), ToastKind::Error);
        });
        ask_path_ = !asked;
    }
    if (mine && style::flow(tr_id("panels.restore", "restore").c_str(),
                            {.icon = Icon::Reset, .tip = tr("panels.restore.tip")})) {
        if (const auto removed = remove_from_mod(host_, file); !removed)
            host_.notify(removed.error(), ToastKind::Error);
        loaded_.clear();
        load();
    }
    if (!host_.export_dir().empty() && style::flow(tr_id("panels.export", "export").c_str(),
                                                   {.icon = Icon::Export, .tip = tr("panels.textures.export.tip")})) {
        const auto written = export_png();
        if (written)
            host_.notify(tr("panels.exported", {written.value().string()}), ToastKind::Success);
        else
            host_.notify(written.error(), ToastKind::Error);
    }
    if (host_.can(PanelHost::Door::UseTexture) &&
        style::flow(tr_id("panels.textures.use", "use").c_str(),
                    {.icon = Icon::Paint, .tip = tr("panels.textures.use.tip")}))
        host_.go(PanelHost::Door::UseTexture, p.path);
    if (ask_path_) {
        ImGui::SetNextItemWidth(-style::px(90));
        const bool entered = ImGui::InputTextWithHint("##file", tr("panels.path_of", {"PNG"}).c_str(), path_,
                                                      sizeof path_, ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SameLine();
        if (style::button(tr_id("panels.take", "take").c_str(), {.width = -1.f}) || entered) {
            if (const auto done = replace(std::filesystem::path(reinterpret_cast<const char8_t*>(path_))); !done)
                host_.notify(done.error(), ToastKind::Error);
            else
                ask_path_ = false;
        }
    }

    const style::Segment modes[] = {
        {.label = tr("panels.textures.as_drawn"), .tip = tr("panels.textures.as_drawn.tip")},
        {.label = tr("panels.textures.color"), .tip = tr("panels.textures.color.tip")},
        {.label = tr("panels.textures.alpha"), .tip = tr("panels.textures.alpha.tip")}};
    if (const int now = style::segmented("##show", modes, static_cast<int>(show_)); now >= 0) {
        show_ = static_cast<Show>(now);
        make_preview();
    }
    ImGui::SameLine();
    if (style::icon_button("##one_to_one", Icon::Scale, zoom_ == 1.f, tr("panels.textures.full_size")))
        zoom_ = 1.f, pan_x_ = pan_y_ = 0.f;
    ImGui::SameLine();
    if (style::icon_button("##fit", Icon::Focus, zoom_ == 0.f, tr("panels.textures.fit")))
        zoom_ = 0.f, pan_x_ = pan_y_ = 0.f;
    draw_picture(std::max(style::px(140), ImGui::GetContentRegionAvail().y - style::px(210)));

    if (rgba_.empty()) style::problem("%s", tr("panels.textures.unreadable"));
    // Its other palettes: "BFONT" and "BFONT.1", "BFONT.2".
    std::string base = p.path;
    if (const std::size_t dot = base.rfind('.'); dot != std::string::npos && dot > base.rfind('/') &&
                                                 dot + 1 < base.size() &&
                                                 std::all_of(base.begin() + static_cast<std::ptrdiff_t>(dot) + 1,
                                                             base.end(), [](char c) { return c >= '0' && c <= '9'; }))
        base.resize(dot);
    if (const PictureInfo* first = library_.picture(base); first != nullptr && first->palettes > 1) {
        style::row(tr("panels.textures.palette"), tr("panels.textures.palette.tip"));
        const std::string now = p.path == base ? "0" : p.path.substr(base.size() + 1);
        if (ImGui::BeginCombo("##palette", now.c_str())) {
            for (int i = 0; i < first->palettes; ++i) {
                const std::string path = i == 0 ? base : base + "." + std::to_string(i);
                if (library_.picture(path) != nullptr && style::combo_item(std::to_string(i).c_str(), path == p.path))
                    chosen_ = path;
            }
            ImGui::EndCombo();
        }
    }
    style::path_row(tr("panels.textures.path"), p.path);
    std::string size = std::to_string(p.width) + " x " + std::to_string(p.height);
    if (width_ > 0 && (width_ != p.width || height_ != p.height))
        size += tr("panels.textures.now", {std::to_string(width_) + " x " + std::to_string(height_)});
    style::value_row(tr("panels.textures.size"), size);
    std::string of = std::to_string(p.bits) + " bit";
    if (p.holes) of += std::string(", ") + tr("panels.textures.has_holes");
    if (p.translucent) of += std::string(", ") + tr("panels.textures.has_translucent");
    style::value_row(tr("panels.textures.texels"), of, tr("panels.textures.texels.tip"));
    style::path_row(tr("panels.textures.source"), p.source);
    const sh::vfs::Layer* layer = host_.files().find(file);
    style::value_row(tr("panels.from"), mine                                          ? tr("panels.from_my_mod")
                                        : layer != nullptr && layer->name() == "mods" ? tr("panels.from_other_mod")
                                                                                      : tr("panels.from_disc"));
    if ((p.kind == "BOF" || p.kind == "BLO") && library_.model(p.owner) != nullptr && on_model) {
        if (style::button(tr_id("panels.textures.show_model", "model").c_str(), {.icon = Icon::Model}))
            on_model(p.owner);
    }
}

void TextureBrowser::draw() {
    ImGui::PushID("texture_browser");
    if (kind_.empty() && owner_.empty() && shown_revision_ == ~0u && chosen_.empty() && !host_.level().empty()) {
        // At first: what the level at hand is made of.
        for (const PictureInfo& p : library_.pictures())
            if (p.kind == "BLF" && p.owner == host_.level()) {
                kind_ = p.kind;
                owner_ = p.owner;
                break;
            }
    }
    const bool wide = ImGui::GetContentRegionAvail().x > style::px(600);
    const float height = ImGui::GetContentRegionAvail().y;
    if (ImGui::BeginChild("##list",
                          wide ? ImVec2(ImGui::GetContentRegionAvail().x * 0.5f, 0.f) : ImVec2(0.f, height * 0.42f)))
        draw_list();
    ImGui::EndChild();
    if (wide) ImGui::SameLine();
    if (ImGui::BeginChild("##chosen", {}, ImGuiChildFlags_Borders)) draw_chosen();
    ImGui::EndChild();
    ImGui::PopID();
}

sh::Result<void> TextureBrowser::replace(const std::filesystem::path& png) {
    using R = sh::Result<void>;
    if (library_.picture(chosen_) == nullptr) return R::fail(tr("panels.textures.empty"));
    const auto bytes = read_whole_file(png);
    if (!bytes) return R::fail(bytes.error());
    const auto image = sh::png::decode_rgba8(bytes_of(bytes.value()));
    if (!image) return R::fail(tr("panels.textures.not_png", {png.filename().string(), image.error()}));
    if (auto written = save_to_mod(host_, file_of(chosen_), bytes_of(bytes.value())); !written) return written;
    loaded_.clear();
    host_.notify(tr("panels.saved", {last_part(chosen_) + ".png"}), ToastKind::Success);
    return R::ok();
}

sh::Result<std::filesystem::path> TextureBrowser::export_png() {
    using R = sh::Result<std::filesystem::path>;
    const auto bytes = host_.files().read(file_of(chosen_));
    if (chosen_.empty() || !bytes) return R::fail(tr("panels.textures.unreadable"));
    const std::filesystem::path file =
        host_.export_dir() / "textures" /
        std::filesystem::path(reinterpret_cast<const char8_t*>((chosen_ + ".png").c_str()));
    if (const auto written = write_whole_file(file, *bytes); !written) return R::fail(written.error());
    return R::ok(file);
}

sh::Result<std::string> TextureBrowser::command(std::span<const std::string> words) {
    using R = sh::Result<std::string>;
    const std::string what = words.empty() ? "" : words[0], a = words.size() > 1 ? words[1] : "",
                      b = words.size() > 2 ? words[2] : "";
    if (what == "show") return show(a) ? R::ok(chosen_) : R::fail("no such picture");
    if (what == "list") {
        kind_ = a;
        owner_ = b;
        return filter(), R::ok(std::to_string(shown_.size()));
    }
    if (what == "find") return std::snprintf(search_, sizeof search_, "%s", a.c_str()), R::ok("");
    if (what == "as")
        return show_ = a == "alpha"   ? Show::Alpha
                       : a == "color" ? Show::Color
                                      : Show::Picture,
               make_preview(), R::ok("");
    if (what == "zoom") return zoom_ = static_cast<float>(std::atof(a.c_str())), R::ok("");
    if (what == "replace") {
        const auto done = replace(a);
        return done ? R::ok(file_of(chosen_)) : R::fail(done.error());
    }
    if (what == "restore") {
        const auto done = remove_from_mod(host_, file_of(chosen_));
        loaded_.clear();
        return done ? R::ok("") : R::fail(done.error());
    }
    if (what == "export") {
        const auto done = export_png();
        return done ? R::ok(done.value().string()) : R::fail(done.error());
    }
    return R::fail(
        "show PATH, list KIND OWNER, find TEXT, as drawn|color|alpha, zoom N, replace FILE, restore, export");
}

}  // namespace blasto::editor
