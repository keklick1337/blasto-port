#include "editor/panels/model_viewer.h"

#include "editor/panels/texture_browser.h"
#include "editor/style/style.h"
#include "view/texture_store.h"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <numbers>

namespace blasto::editor {

namespace {

using view::Vec3;

constexpr float kTicks = 30.f;
constexpr float kFullTurn = 4096.f;
// How the game's camera stretches the axes, so that a model has its proportions on the narrow pixels of the canvas.
constexpr Vec3 kScale{1.f, 0.6f, 0.75f};  // [PlayerState::view_scale at the start of a level]

std::string upper(std::string_view text) {
    std::string out(text);
    for (char& c : out) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return out;
}

Vec3 to_vec(const fmt::Vec3s& v) { return {static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z)}; }

Vec3 moved(const fmt::BoneTransform& t, Vec3 p) {
    const auto row = [&](std::size_t r) {
        return t.rotation[r][0] * p.x + t.rotation[r][1] * p.y + t.rotation[r][2] * p.z + t.translation[r];
    };
    return {row(0), row(1), row(2)};
}

// Only for the collision, or added to the picture as black until its effect gives it a colour.
bool unseen(const fmt::StaticPolygon& p) {
    const auto black = [](const fmt::Rgb8& c) { return c.r <= 1 && c.g <= 1 && c.b <= 1; };
    return !p.visible || (p.translucent && p.texture < 0 && std::all_of(p.colours.begin(), p.colours.end(), black));
}

}  // namespace

ModelViewer::~ModelViewer() {
    if (view_width_ > 0) host_.renderer().destroy_view(view_);
}

void ModelViewer::forget() {
    if (drawer_) drawer_->clear();
    skin_ = nullptr;
    rigid_ = nullptr;
    geometry_.reset();
    loaded_.clear();
    objects_.clear();
    objects_of_.clear();
}

bool ModelViewer::show(std::string_view name) {
    std::string wanted = upper(name);
    if (const std::size_t slash = name.find('/'); slash != std::string_view::npos) {
        // The objects of a level keep their case.
        const std::string level = wanted.substr(0, slash);
        for (const ModelInfo& m : library_.objects_of(level)) {
            if (upper(m.name) != wanted) continue;
            list_ = List::Level;
            level_ = level;
            name_ = m.name;
            search_[0] = '\0';
            return scroll_ = true;
        }
        return false;
    }
    const ModelInfo* m = library_.model(wanted);
    if (m == nullptr) return false;
    list_ = m->bones ? List::Bodies : List::Objects;
    name_ = m->name;
    search_[0] = '\0';
    return scroll_ = true;
}

void ModelViewer::load() {
    if (loaded_ == name_) return;
    loaded_ = name_;
    skin_ = nullptr;
    rigid_ = nullptr;
    geometry_.reset();
    clips_.clear();
    error_.clear();
    clip_ = -1;
    frame_ = 0.f;
    zoom_ = 1.f;
    pan_x_ = pan_y_ = 0.f;
    if (const std::size_t slash = name_.find('/'); slash != std::string::npos) {
        info_ = {.name = name_, .level = name_.substr(0, slash)};
        geometry_ = library_.geometry().level(library_.level_table().number(info_.level));
        if (geometry_)
            for (const fmt::LevelObject& o : geometry_->file.objects)
                if (o.name == name_.substr(slash + 1)) rigid_ = &o.model;
    } else if (const ModelInfo* m = library_.model(name_)) {
        info_ = *m;
        if (m->bones)
            skin_ = library_.model_files().skin(model_key(name_));
        else
            rigid_ = library_.model_files().rigid(model_key(name_));
        if (skin_ != nullptr) clips_ = clips_in(info_, *skin_);
        if (!clips_.empty()) clip_ = 0;
    }
    if (skin_ == nullptr && rigid_ == nullptr) error_ = tr("panels.models.unreadable");
    frame_ = static_cast<float>(first_frame());
    pose(frame_);
    measure();
    turn_chosen_ = false;
}

void ModelViewer::choose_turn(view::Camera camera, float aspect) {
    // Many models have polygons on one side only (titles, doors, lids): from behind there would be nothing to see.
    constexpr std::array<float, 3> kTilts = {0.f, 28.f, -30.f};
    std::array<float, 4 * kTilts.size()> seen{};
    const Vec3 centre = (low_ + high_) * 0.5f, half = (high_ - low_) * 0.5f;
    const float distance = 2.5f * std::sqrt(half.x * half.x + half.y * half.y + half.z * half.z);
    for (std::size_t i = 0; i < seen.size(); ++i) {
        camera.angles = {-(pitch_ + kTilts[i / 4]) / 360.f * kFullTurn,
                         (yaw_ + 90.f * static_cast<float>(i % 4)) / 360.f * kFullTurn, 0.f};
        scene_->begin({}, camera, aspect);
        const Vec3 eye = centre - scene_->eye_forward() * distance;
        const auto add = [&](Vec3 a, Vec3 b, Vec3 c) {
            const Vec3 u = b - a, v = c - a, to = (a + b + c) * (1.f / 3.f) - eye;
            const Vec3 n{u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
            seen[i] += std::max(0.f, n.x * to.x + n.y * to.y + n.z * to.z);
        };
        if (skin_ != nullptr)
            for (const fmt::SkinPolygon& p : skin_->polygons)
                if (std::all_of(p.vertices.begin(), p.vertices.end(), [&](auto v) { return v < positions_.size(); }))
                    add(positions_[p.vertices[0]], positions_[p.vertices[1]], positions_[p.vertices[2]]);
        if (rigid_ != nullptr)
            for (const fmt::StaticPolygon& p : rigid_->polygons) {
                if (unseen(p)) continue;
                const auto corners = view::dynamic_polygon(p).corners;
                add(corners[0], corners[1], corners[2]);
            }
    }
    const auto best = std::max_element(seen.begin(), seen.end());
    const std::size_t side = seen[0] >= *best * 0.35f ? 0 : static_cast<std::size_t>(best - seen.begin());
    turn_ = 90.f * static_cast<float>(side % 4);
    tilt_ = kTilts[side / 4];
}

int ModelViewer::first_frame() const {
    return clip_ >= 0 && static_cast<std::size_t>(clip_) < clips_.size() ? clips_[static_cast<std::size_t>(clip_)].first
                                                                         : 0;
}
int ModelViewer::last_frame() const {
    if (skin_ == nullptr) return 0;
    return clip_ >= 0 && static_cast<std::size_t>(clip_) < clips_.size() ? clips_[static_cast<std::size_t>(clip_)].last
                                                                         : std::max(0, skin_->frame_count - 1);
}

void ModelViewer::pose(float frame) {
    if (skin_ == nullptr) return;
    const int a = std::clamp(static_cast<int>(frame), 0, std::max(0, skin_->frame_count - 1));
    // Behind the last frame of a clip its first one follows again.
    const int b = a >= last_frame() ? first_frame() : a + 1;
    const int fraction = static_cast<int>((frame - std::floor(frame)) * 256.f);
    if (skin_->frame_count > 0)
        bone_places_ = fmt::pose(*skin_, a, b, fraction, in_place_ ? 0 : -1);
    else
        bone_places_.assign(skin_->bones.size(), {{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}}, {}});
    positions_.resize(skin_->vertices.size());
    for (std::size_t i = 0; i < positions_.size(); ++i) {
        const fmt::SkinVertex& v = skin_->vertices[i];
        positions_[i] =
            v.bone < bone_places_.size() ? moved(bone_places_[v.bone], to_vec(v.position)) : to_vec(v.position);
    }
}

void ModelViewer::measure() {
    low_ = {1e9f, 1e9f, 1e9f};
    high_ = {-1e9f, -1e9f, -1e9f};
    const auto take = [&](Vec3 p) {
        low_ = {std::min(low_.x, p.x), std::min(low_.y, p.y), std::min(low_.z, p.z)};
        high_ = {std::max(high_.x, p.x), std::max(high_.y, p.y), std::max(high_.z, p.z)};
    };
    if (skin_ != nullptr)
        for (const fmt::SkinPolygon& p : skin_->polygons)  // some vertices belong to none
            for (const std::uint16_t v : p.vertices)
                if (v < positions_.size()) take(positions_[v]);
    if (rigid_ != nullptr)
        for (const fmt::StaticPolygon& p : rigid_->polygons)
            for (const Vec3& corner : view::dynamic_polygon(p).corners) take(corner);
    if (low_.x > high_.x) low_ = {-100.f, -100.f, -100.f}, high_ = {100.f, 100.f, 100.f};
}

void ModelViewer::step(float seconds) {
    if (turning_) yaw_ = std::fmod(yaw_ + 40.f * seconds, 360.f);
    if (skin_ == nullptr || !playing_) return;
    const auto first = static_cast<float>(first_frame()), last = static_cast<float>(last_frame());
    if (last <= first) return;
    frame_ += seconds * kTicks * static_cast<float>(info_.speed) / 256.f * speed_;
    if (frame_ >= last + 1.f || frame_ < first)
        frame_ = first + std::fmod(std::max(0.f, frame_ - first), last + 1.f - first);
}

void ModelViewer::aim(float aspect) {
    view::Camera camera;
    camera.scale = kScale;
    if (!std::exchange(turn_chosen_, true)) choose_turn(camera, aspect);
    camera.angles = {-(pitch_ + tilt_) / 360.f * kFullTurn, (yaw_ + turn_) / 360.f * kFullTurn, 0.f};
    const Vec3 centre{(low_.x + high_.x) * 0.5f, (low_.y + high_.y) * 0.5f, (low_.z + high_.z) * 0.5f};
    const Vec3 half{(high_.x - low_.x) * 0.5f, (high_.y - low_.y) * 0.5f, (high_.z - low_.z) * 0.5f};
    const float radius = std::max(20.f, std::sqrt(half.x * half.x + half.y * half.y + half.z * half.z));
    // The picture is 120 lines high to each side at the projection distance; a narrow one is filled by the width first.
    const float height_share = 120.f / view::kProjection * kScale.z / kScale.y;
    const float share = height_share * std::min(1.f, aspect);
    const float distance = std::max(radius / share * 0.72f / zoom_ + radius * 0.35f, 60.f);
    scene_->begin({}, camera, aspect);
    const Vec3 forward = scene_->eye_forward(), right = scene_->eye_right(), down = scene_->eye_down();
    const float unit = distance * height_share * 2.f;  // height of the picture at the model
    camera.pos = centre - forward * distance - right * (pan_x_ * unit) - down * (pan_y_ * unit);
    scene_->begin({}, camera, aspect);
}

void ModelViewer::render(int width, int height) {
    sh::frame::Renderer& renderer = host_.renderer();
    if (!drawer_) drawer_ = std::make_unique<view::ModelDrawer>(renderer.meshes(), host_.textures());
    if (!scene_) scene_ = std::make_unique<view::Scene>();
    if (view_width_ == 0)
        view_ = renderer.create_view(width, height, 4, "models of the editor");
    else if (view_width_ != width || view_height_ != height)
        renderer.resize_view(view_, width, height);
    view_width_ = width;
    view_height_ = height;

    aim(static_cast<float>(width) / static_cast<float>(height));
    const Vec3 size = high_ - low_;
    if (floor_) {
        // A floor under the feet: lines a power of two apart.
        const float reach = std::max({size.x, size.z, size.y * 0.6f}) * 0.9f;
        const float gap = std::exp2(std::round(std::log2(std::max(reach / 4.f, 8.f))));
        const float x0 = std::round((low_.x + high_.x) * 0.5f / gap) * gap,
                    z0 = std::round((low_.z + high_.z) * 0.5f / gap) * gap;
        const int count = static_cast<int>(std::ceil(reach / gap));
        const float edge = static_cast<float>(count) * gap;
        for (int i = -count; i <= count; ++i) {
            const float at = static_cast<float>(i) * gap;
            const view::Color ink = i == 0 ? view::Color{128, 134, 146} : view::Color{82, 87, 97};
            scene_->line({x0 + at, high_.y, z0 - edge}, {x0 + at, high_.y, z0 + edge}, 0.5f, ink, ink, {});
            scene_->line({x0 - edge, high_.y, z0 + at}, {x0 + edge, high_.y, z0 + at}, 0.5f, ink, ink, {});
        }
    }
    drawn_ = 0;
    if (skin_ != nullptr) {
        view::SkinDraw d;
        d.model = skin_;
        d.pictures = info_.name;
        d.positions = positions_;
        // Two lights from the side of the eye and one from behind; in full, 4096 is 1.
        const Vec3 f = scene_->eye_forward(), r = scene_->eye_right(), down = scene_->eye_down();
        const auto towards = [](Vec3 v) {
            const float length = std::max(0.001f, std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z));
            return std::array<float, 3>{v.x / length * 4096.f, v.y / length * 4096.f, v.z / length * 4096.f};
        };
        const float one = lit_ ? 1.f : 0.f;
        d.light.direction = {towards(f * -1.f - r * 0.7f - down * 0.8f), towards(f * -1.f + r * 0.9f),
                             towards(f - down * 0.5f)};
        d.light.color = {{{1450.f * one, 1420.f * one, 1360.f * one},
                          {420.f * one, 450.f * one, 530.f * one},
                          {320.f * one, 320.f * one, 380.f * one}}};
        if (!lit_) {  // the same from everywhere
            d.light.direction = {towards(f * -1.f), towards(f * -1.f), towards(f)};
            d.light.color = {{{1200.f, 1200.f, 1200.f}, {0.f, 0.f, 0.f}, {1200.f, 1200.f, 1200.f}}};
        }
        const sh::gfx::Mat4 eye = scene_->eye_turn();
        for (int row = 0; row < 3; ++row)
            for (int c = 0; c < 3; ++c)
                d.mirror[static_cast<std::size_t>(row)][static_cast<std::size_t>(c)] = eye.at(c, row);
        drawer_->draw_skin(*scene_, d);
        drawn_ = static_cast<int>(skin_->polygons.size());
    } else if (rigid_ != nullptr) {
        view::RigidDraw d;
        d.sway = false;
        const view::TextureOf texture = [&](int index) -> view::Texture {
            if (!geometry_) return drawer_->model_texture(info_.name, index);
            const auto& names = geometry_->file.texture_names;
            if (index < 0 || static_cast<std::size_t>(index) >= names.size()) return {};
            return host_.textures().level_texture(info_.level, names[static_cast<std::size_t>(index)]);
        };
        drawer_->draw_rigid(*scene_, *rigid_, texture, d);
        drawn_ = static_cast<int>(rigid_->polygons.size());
        // As an outline.
        const view::Color ink{190, 120, 255};
        for (const fmt::StaticPolygon& p : rigid_->polygons) {
            if (!unseen(p)) continue;
            const auto corners = view::dynamic_polygon(p).corners;
            for (std::size_t i = 0; i < 3; ++i) scene_->line(corners[i], corners[(i + 1) % 3], 0.6f, ink, ink, {});
        }
    }
    scene_->finish_world();
    // Lighter than the panel: many things of the game are painted nearly black.
    if (wires_) renderer.meshes().set_wireframe(true);
    renderer.draw_view(view_, scene_->meshes(), scene_->mesh_camera(), std::array<float, 4>{0.20f, 0.21f, 0.235f, 1.f});
    if (wires_) renderer.meshes().set_wireframe(false);
}

void ModelViewer::draw_bones(const ImVec2& from, const ImVec2& size) const {
    if (skin_ == nullptr || bone_places_.size() < skin_->bones.size()) return;
    ImDrawList* list = ImGui::GetWindowDrawList();
    const float half = scene_->canvas_right() - 256.f;
    const auto on_screen = [&](const fmt::BoneTransform& t) -> std::optional<ImVec2> {
        const auto p = scene_->project({t.translation[0], t.translation[1], t.translation[2]});
        if (!p) return std::nullopt;
        return ImVec2(from.x + size.x * (0.5f + (p->x - 256.f) / half * 0.5f), from.y + size.y * p->y / view::kCanvasH);
    };
    const ImVec2 mouse = ImGui::GetMousePos();
    std::string label;
    for (std::size_t i = 0; i < skin_->bones.size(); ++i) {
        const fmt::Bone& b = skin_->bones[i];
        const auto at = on_screen(bone_places_[i]);
        if (!at) continue;
        if (b.parent >= 0 && static_cast<std::size_t>(b.parent) < bone_places_.size())
            if (const auto parent = on_screen(bone_places_[static_cast<std::size_t>(b.parent)]))
                list->AddLine(*parent, *at, IM_COL32(0x6C, 0xE0, 0x8A, 230), style::px(1.5f));
        const bool over = std::abs(mouse.x - at->x) < style::px(5) && std::abs(mouse.y - at->y) < style::px(5);
        list->AddCircleFilled(*at, style::px(over ? 4.f : 2.5f),
                              over ? style::kWarning : IM_COL32(0xFF, 0xE0, 0x60, 255));
        if (over) label = tr("panels.models.bone", {std::to_string(b.number), b.name.empty() ? "-" : b.name});
    }
    if (!label.empty()) ImGui::SetTooltip("%s", label.c_str());
}

// --- The interface ---------------------------------------------------------------------------------------------------

void ModelViewer::draw_list() {
    (void)style::search("##search", tr("panels.models.search"), search_, sizeof search_);
    const style::Segment lists[] = {{.label = tr("panels.models.bodies"), .tip = tr("panels.models.bodies.tip")},
                                    {.label = tr("panels.models.objects"), .tip = tr("panels.models.objects.tip")},
                                    {.label = tr("panels.models.level"), .tip = tr("panels.models.level.tip")}};
    if (const int now = style::segmented("##lists", lists, static_cast<int>(list_)); now >= 0)
        list_ = static_cast<List>(now);
    if (list_ == List::Level) {
        if (level_.empty())
            level_ = host_.level().empty() && !library_.levels().empty() ? library_.levels().front() : host_.level();
        ImGui::SetNextItemWidth(-1.f);
        if (ImGui::BeginCombo("##level", level_.c_str(), ImGuiComboFlags_HeightLarge)) {
            for (const std::string& level : library_.levels())
                if (style::combo_item(level.c_str(), level == level_)) level_ = level;
            ImGui::EndCombo();
        }
        if (objects_of_ != level_ || objects_revision_ != library_.revision()) {
            objects_ = library_.objects_of(level_);
            objects_of_ = level_;
            objects_revision_ = library_.revision();
        }
    }
    const std::string wanted = upper(search_);
    if (ImGui::BeginChild("##models", {0.f, 0.f}, ImGuiChildFlags_Borders)) {
        int shown = 0;
        const auto& models = list_ == List::Level ? objects_ : library_.models();
        for (const ModelInfo& m : models) {
            if (list_ != List::Level && m.bones != (list_ == List::Bodies)) continue;
            const std::string label = list_ == List::Level ? m.name.substr(m.name.find('/') + 1) : m.name;
            if (!wanted.empty() && upper(label).find(wanted) == std::string::npos) continue;
            ++shown;
            const bool here = m.name == name_;
            const float left = ImGui::GetCursorPosX();
            if (ImGui::Selectable((label + "##" + m.name + std::to_string(shown)).c_str(), here)) name_ = m.name;
            if (here && scroll_) {
                ImGui::SetScrollHereY();
                scroll_ = false;
            }
            if (!m.clips.empty()) {
                const std::string count = std::to_string(m.clips.size());
                const float width = ImGui::CalcTextSize(count.c_str()).x;
                ImGui::SameLine(left + ImGui::GetContentRegionAvail().x - width);
                ImGui::TextColored(style::vec(style::kDisabled), "%s", count.c_str());
                if (ImGui::IsItemHovered()) style::item_tip(tr("panels.models.clips.tip"));
            }
        }
        if (shown == 0) style::note("%s", tr("panels.nothing_found"));
    }
    ImGui::EndChild();
}

void ModelViewer::draw_bar() {
    const auto toggle = [](const char* id, Icon icon, bool& value, const char* name) {
        if (style::icon_button(id, icon, value, name)) value = !value;
        ImGui::SameLine();
    };
    toggle("##wires", Icon::Wireframe, wires_, tr("panels.models.wires"));
    if (skin_ != nullptr) toggle("##bones", Icon::Skeleton, bones_, tr("panels.models.bones"));
    if (skin_ != nullptr) toggle("##light", Icon::Light, lit_, tr("panels.models.light"));
    toggle("##floor", Icon::Grid, floor_, tr("panels.models.floor"));
    toggle("##turn", Icon::Rotate, turning_, tr("panels.models.turn"));
    if (style::icon_button("##reset", Icon::Focus, false, tr("panels.models.reset"))) {
        yaw_ = 215.f;
        pitch_ = 12.f;
        zoom_ = 1.f;
        pan_x_ = pan_y_ = 0.f;
        pose(frame_);
        measure();
    }
    if (host_.can(PanelHost::Door::PlaceModel) && info_.level.empty()) {
        ImGui::SameLine(0.f, style::px(12));
        if (style::button(tr_id("panels.models.place", "place").c_str(),
                          {.weight = style::Weight::Primary, .icon = Icon::Add, .tip = tr("panels.models.place.tip")}))
            host_.go(PanelHost::Door::PlaceModel, info_.name);
    }
}

void ModelViewer::draw_view(float height) {
    const ImVec2 size(std::max(16.f, std::floor(ImGui::GetContentRegionAvail().x)), std::max(16.f, std::floor(height)));
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const ImVec2 density = ImGui::GetIO().DisplayFramebufferScale;
    render(static_cast<int>(size.x * density.x), static_cast<int>(size.y * density.y));
    ImGui::InvisibleButton(
        "##view", size,
        ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
    ImGui::GetWindowDrawList()->AddImage(
        ImTextureRef(static_cast<ImTextureID>(host_.renderer().view_texture(view_).value)), at,
        {at.x + size.x, at.y + size.y});
    const ImGuiIO& io = ImGui::GetIO();
    if (ImGui::IsItemHovered()) {
        ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);
        if (io.MouseWheel != 0.f) zoom_ = std::clamp(zoom_ * std::exp2(io.MouseWheel * 0.25f), 0.1f, 20.f);
    }
    if (ImGui::IsItemActive()) {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left) && !io.KeyShift) {
            yaw_ = std::fmod(yaw_ + io.MouseDelta.x * 0.4f + 360.f, 360.f);
            pitch_ = std::clamp(pitch_ + io.MouseDelta.y * 0.4f, -89.f, 89.f);
        } else {
            pan_x_ += io.MouseDelta.x / size.y;
            pan_y_ += io.MouseDelta.y / size.y;
        }
    }
    ImGui::PushClipRect(at, {at.x + size.x, at.y + size.y}, true);
    if (bones_) draw_bones(at, size);
    ImDrawList* list = ImGui::GetWindowDrawList();
    if (!error_.empty()) list->AddText({at.x + style::px(10), at.y + style::px(8)}, style::kDanger, error_.c_str());
    if (ImGui::IsItemHovered() && !ImGui::IsItemActive())
        list->AddText({at.x + style::px(8), at.y + size.y - ImGui::GetTextLineHeight() - style::px(6)},
                      style::kSecondary, tr("panels.models.mouse"));
    ImGui::PopClipRect();
}

void ModelViewer::draw_timeline() {
    if (skin_ == nullptr) return;
    const auto name_of = [&](int index) {
        if (index < 0) return tr("panels.models.whole_file", {std::to_string(skin_->frame_count)});
        const Clip& c = clips_[static_cast<std::size_t>(index)];
        return tr("panels.models.clip", {std::to_string(c.number), std::to_string(c.first), std::to_string(c.last)});
    };
    const float width = ImGui::GetContentRegionAvail().x;
    ImGui::SetNextItemWidth(std::min(width * 0.42f, style::px(230)));
    if (ImGui::BeginCombo("##clip", name_of(clip_).c_str(), ImGuiComboFlags_HeightLarge)) {
        for (int i = -1; i < static_cast<int>(clips_.size()); ++i) {
            ImGui::PushID(i);
            if (style::combo_item(name_of(i).c_str(), i == clip_)) {
                clip_ = i;
                frame_ = static_cast<float>(first_frame());
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    style::item_tip(tr("panels.models.clip.tip"));
    ImGui::SameLine();
    const int first = first_frame(), last = last_frame();
    if (style::icon_button("##play", playing_ ? Icon::Pause : Icon::Play, false,
                           tr(playing_ ? "panels.models.pause" : "panels.models.play")))
        playing_ = !playing_;
    ImGui::SameLine(0.f, style::px(2));
    const auto one = [&](int by) {
        playing_ = false;
        const int frames = last - first + 1;
        frame_ = static_cast<float>(first + (static_cast<int>(frame_) - first + by + frames) % frames);
    };
    if (style::icon_button("##back", Icon::Left, false, tr("panels.models.frame_back"))) one(-1);
    ImGui::SameLine(0.f, style::px(2));
    if (style::icon_button("##next", Icon::Right, false, tr("panels.models.frame_on"))) one(1);
    ImGui::SameLine();
    const float speed = style::px(74);
    ImGui::SetNextItemWidth(
        std::max(style::px(60), ImGui::GetContentRegionAvail().x - speed - ImGui::GetStyle().ItemSpacing.x));
    int frame = static_cast<int>(frame_);
    ImGui::BeginDisabled(last <= first);
    if (ImGui::SliderInt("##frame", &frame, first, std::max(last, first + 1), "%d")) {
        frame_ = static_cast<float>(std::clamp(frame, first, last));
        playing_ = false;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1.f);
    ImGui::DragFloat("##speed", &speed_, 0.01f, 0.05f, 4.f, "%.2fx", ImGuiSliderFlags_AlwaysClamp);
    style::item_tip(tr("panels.models.speed.tip"));
}

void ModelViewer::draw_facts() {
    {
        const style::Font strong(style::Face::Strong);
        ImGui::TextUnformatted(name_.c_str());
    }
    const auto number = [](std::size_t n) { return std::to_string(n); };
    if (skin_ != nullptr) {
        style::value_row(tr("panels.models.polygons"), number(skin_->polygons.size()));
        style::value_row(tr("panels.models.vertices"), number(skin_->vertices.size()));
        style::value_row(tr("panels.models.bone_count"), number(skin_->bones.size()));
        style::value_row(tr("panels.models.frames"), std::to_string(skin_->frame_count));
        (void)style::check_row(tr("panels.models.in_place"), &in_place_, tr("panels.models.in_place.tip"));
    } else if (rigid_ != nullptr) {
        style::value_row(tr("panels.models.polygons"), number(rigid_->polygons.size()));
        const auto count = std::count_if(rigid_->polygons.begin(), rigid_->polygons.end(), unseen);
        if (count > 0)
            style::value_row(tr("panels.models.unseen"), std::to_string(count), tr("panels.models.unseen.tip"));
    }
    char size[64];
    std::snprintf(size, sizeof size, "%.0f x %.0f x %.0f", static_cast<double>(high_.x - low_.x),
                  static_cast<double>(high_.y - low_.y), static_cast<double>(high_.z - low_.z));
    style::value_row(tr("panels.models.size"), size, tr("panels.models.size.tip"));

    std::vector<std::string> pictures;
    if (geometry_ && rigid_ != nullptr) {
        for (const fmt::StaticPolygon& p : rigid_->polygons) {
            const auto& names = geometry_->file.texture_names;
            if (p.texture < 0 || static_cast<std::size_t>(p.texture) >= names.size()) continue;
            const std::string path = "LEVEL1/BLF/" + info_.level + "/" + names[static_cast<std::size_t>(p.texture)];
            if (std::find(pictures.begin(), pictures.end(), path) == pictures.end() &&
                library_.picture(path) != nullptr)
                pictures.push_back(path);
        }
    } else {
        for (const PictureInfo& p : library_.pictures())
            if (p.owner == info_.name && p.kind != "BLF") pictures.push_back(p.path);
    }
    if (!pictures.empty() &&
        style::section(
            (std::string(tr("panels.models.pictures")) + "  (" + number(pictures.size()) + ")###pictures").c_str())) {
        const float side = style::px(52), gap = ImGui::GetStyle().ItemSpacing.x;
        const float right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
        for (std::size_t i = 0; i < pictures.size(); ++i) {
            if (i > 0 && ImGui::GetItemRectMax().x + gap + side <= right) ImGui::SameLine();
            ImGui::PushID(static_cast<int>(i));
            const ImVec2 at = ImGui::GetCursorScreenPos();
            if (ImGui::InvisibleButton("##picture", {side, side}) && on_picture) on_picture(pictures[i]);
            const bool over = ImGui::IsItemHovered();
            ImDrawList* list = ImGui::GetWindowDrawList();
            if (const view::Texture t = host_.textures().by_path(pictures[i]))
                draw_solid(list, t, at, {at.x + side, at.y + side});
            list->AddRect(at, {at.x + side, at.y + side}, over ? style::kAccent : style::kBorder);
            if (over) style::item_tip(pictures[i].c_str());
            ImGui::PopID();
        }
    }
    if (skin_ != nullptr && style::section((std::string(tr("panels.models.bones")) + "###bone_list").c_str(), false)) {
        const style::Font mono(style::Face::Mono);
        for (const fmt::Bone& b : skin_->bones)
            ImGui::Text("%3d  %-5s < %d", b.number, b.name.c_str(),
                        b.parent >= 0 ? skin_->bones[static_cast<std::size_t>(b.parent)].number : 0);
    }
}

void ModelViewer::draw() {
    ImGui::PushID("model_viewer");
    const float width = ImGui::GetContentRegionAvail().x, height = ImGui::GetContentRegionAvail().y;
    const bool wide = width > style::px(480), facts_beside = width > style::px(860);
    if (ImGui::BeginChild("##list", wide ? ImVec2(std::clamp(width * 0.25f, style::px(170), style::px(230)), 0.f)
                                         : ImVec2(0.f, height * 0.32f)))
        draw_list();
    ImGui::EndChild();
    if (wide) ImGui::SameLine();
    if (ImGui::BeginChild("##model")) {
        if (name_.empty()) {
            style::empty_state(tr("panels.models.empty"));
        } else {
            load();
            step(std::min(ImGui::GetIO().DeltaTime, 0.1f));
            pose(frame_);
            const float beside = facts_beside ? style::px(230) + ImGui::GetStyle().ItemSpacing.x : 0.f;
            if (ImGui::BeginChild("##middle", {beside > 0.f ? -beside : 0.f,
                                               facts_beside ? 0.f : ImGui::GetContentRegionAvail().y * 0.68f})) {
                draw_bar();
                draw_view(ImGui::GetContentRegionAvail().y -
                          (skin_ != nullptr ? ImGui::GetFrameHeightWithSpacing() : 0.f) -
                          ImGui::GetStyle().ItemSpacing.y * 0.5f);
                draw_timeline();
            }
            ImGui::EndChild();
            if (facts_beside) ImGui::SameLine();
            if (ImGui::BeginChild("##facts", {}, ImGuiChildFlags_Borders)) draw_facts();
            ImGui::EndChild();
        }
    }
    ImGui::EndChild();
    ImGui::PopID();
}

sh::Result<std::string> ModelViewer::command(std::span<const std::string> words) {
    using R = sh::Result<std::string>;
    const std::string what = words.empty() ? "" : words[0], a = words.size() > 1 ? words[1] : "";
    const auto number = [&](std::size_t i, float otherwise) {
        return i < words.size() ? static_cast<float>(std::atof(words[i].c_str())) : otherwise;
    };
    const bool on = a != "0" && a != "off";
    if (what == "show") return show(a) ? R::ok(name_) : R::fail("no such model");
    if (what == "list") {  // "list SPORT1": the objects of a level
        std::string names;
        for (const ModelInfo& m : a.empty() ? library_.models() : library_.objects_of(upper(a))) names += m.name + "\n";
        return R::ok(names);
    }
    if (what == "clip") {
        load();
        const auto wanted = static_cast<int>(number(1, -1.f));
        const auto it = std::find_if(clips_.begin(), clips_.end(), [&](const Clip& c) { return c.number == wanted; });
        clip_ = it == clips_.end() ? -1 : static_cast<int>(it - clips_.begin());
        frame_ = static_cast<float>(first_frame()) + number(2, 0.f);
        playing_ = words.size() < 3;
        return R::ok(std::to_string(first_frame()) + ".." + std::to_string(last_frame()));
    }
    if (what == "turn") return yaw_ = number(1, yaw_), pitch_ = number(2, pitch_), zoom_ = number(3, zoom_), R::ok("");
    if (what == "wires") return wires_ = on, R::ok("");
    if (what == "bones") return bones_ = on, R::ok("");
    if (what == "light") return lit_ = on, R::ok("");
    if (what == "play") return playing_ = on, R::ok("");
    if (what == "state")
        return R::ok(name_ + " " + std::to_string(drawn_) + " polygons" + (error_.empty() ? "" : ": " + error_));
    return R::fail(
        "list [LEVEL], show NAME, clip NUMBER [FRAME], turn YAW PITCH ZOOM, wires|bones|light|play 0|1, state");
}

}  // namespace blasto::editor
