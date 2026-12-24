#include "editor/editor.h"

#include "editor/document/edit_things.h"
#include "editor/document/import_mesh.h"
#include "editor/level_files.h"
#include "editor/panels/mod_files.h"
#include "editor/ui/panel_windows.h"
#include "editor/ui/tools.h"
#include "editor/ui/workspace.h"
#include "engine/log/sh_log.h"
#include "engine/mods/mods_admin.h"
#include "engine/mods/registry.h"
#include "formats/common/json.h"
#include "formats/png/sh_png.h"
#include "formats/open/level_list.h"
#include "formats/open/picture.h"
#include "render/frame/renderer.h"

#include <SDL3/SDL_events.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <numbers>

namespace blasto::editor {

using Status = sh::Result<void>;

namespace {

constexpr Matrix3 kIdentity{1, 0, 0, 0, 1, 0, 0, 0, 1};

const char* name_of(ShapeKind kind) {
    constexpr std::array<const char*, 7> kNames = {"plane", "wall", "box", "room", "ramp", "stairs", "cylinder"};
    return kNames[static_cast<std::size_t>(kind)];
}

}  // namespace

OpenLevel::OpenLevel(std::unique_ptr<Document> document, std::shared_ptr<Knowledge> known,
                     sh::frame::Renderer& renderer, view::TextureStore& textures)
    : doc(std::move(document)),
      knowledge(std::move(known)),
      view(*doc, renderer.meshes(), textures),
      gallery(std::make_unique<Gallery>(renderer.meshes(), textures, *knowledge)),
      sky(textures, renderer.textures()) {
    doc->on_change = [this](Ref ref) { view.touch(ref); };
}

Editor::Editor(Host& h)
    : host(h),
      workspace_(std::make_unique<Workspace>(*this)),
      tools_(std::make_unique<Tools>(*this)),
      panels_(std::make_unique<PanelWindows>(*this)) {
    make_actions();
}

Editor::~Editor() = default;

// ---- course ---------------------------------------------------------------------------------------------------------

Status Editor::start(const std::string& name, const std::string& mod) {
    if (!setup_read_) load_setup();
    active_ = true;
    playing_ = false;
    if (const std::string wanted = mod.empty() && mod_.id.empty() ? setup.mod : mod;
        !wanted.empty() && wanted != mod_.id) {
        const auto all = mods();
        const bool there = std::any_of(all.begin(), all.end(), [&](const Mod& m) { return m.id == wanted; });
        const Status used = there ? use_mod(wanted) : mod.empty() ? Status::ok() : create_mod(wanted, wanted);
        if (!used) toast(used.error(), ToastKind::Error);
    }
    if (name.empty() && level() != nullptr) return Status::ok();
    return open(!name.empty() ? name : !setup.level.empty() ? setup.level : "SPORT1");
}

void Editor::resume() {
    if (!playing_) return;
    playing_ = false;
    active_ = true;
}

bool Editor::unsaved() const {
    return panels_->panels().unsaved() ||
           std::any_of(levels_.begin(), levels_.end(), [](const auto& l) { return l->doc->dirty(); });
}

void Editor::close() {
    if (unsaved())
        workspace_->ask_to_close();
    else
        close_now();
}

bool Editor::may_quit() {
    save_setup();
    if (!unsaved()) return true;
    quit_after_ = true;
    workspace_->ask_to_close();
    return false;
}

void Editor::close_now() {
    save_setup();
    panels_->silence();
    levels_.clear();
    current_ = 0;
    active_ = playing_ = flying_ = false;
    give_back_settings();
    if (quit_after_)
        host.quit();
    else
        host.leave();
}

void Editor::handle_event(const SDL_Event& event) {
    if (active_ && level() != nullptr && event.type == SDL_EVENT_DROP_FILE && event.drop.data != nullptr)
        return workspace_->ask_to_import(event.drop.data);
    if (!active_ || !flying_ || event.type != SDL_EVENT_MOUSE_MOTION) return;
    turn_x_ += event.motion.xrel;
    turn_y_ += event.motion.yrel;
}

void Editor::before_windows() {
    if (!active_) return;
    panels_->between_pictures();
    const auto& renderer = host.renderer();
    const float fitting = style::fitting_scale(renderer.window_width(), renderer.window_height(), 0.f);
    style::use({.scale = setup.scale > 0.f ? setup.scale : fitting, .strings = &host.strings()});
}

void Editor::windows() {
    if (active_) workspace_->draw();
}

// ---- levels ---------------------------------------------------------------------------------------------------------

Status Editor::read_level(const std::string& name, std::shared_ptr<const fmt::Level>& file,
                          fmt::LevelPlacement& placement) {
    auto read = load_level(host.data(), name);
    if (!read) return Status::fail(read.error());
    file = read.value().level;
    placement = std::move(read.value().placement);
    return Status::ok();
}

void Editor::add_level(std::unique_ptr<Document> document, std::int32_t number, bool fresh) {
    auto knowledge = std::make_shared<Knowledge>(host.data(), number);
    auto made =
        std::make_unique<OpenLevel>(std::move(document), std::move(knowledge), host.renderer(), host.textures());
    made->number = number;
    made->new_level = fresh;
    made->doc->placements().each([&](Id id, const Placement&) { made->placements_in_file.push_back(id); });
    made->camera.view_angle = setup.view_angle;
    made->camera.speed = setup.speed;
    // Behind the first start point, looking the way the player does.
    const Start& start = made->doc->starts()[0];
    const double yaw = start.yaw * std::numbers::pi / 2048.0;
    made->camera.yaw = yaw;
    made->camera.pitch = -0.35;
    // Not on the other side of a wall.
    const Vec3d chest = to_double(start.position) - Vec3d{0.0, 400.0, 0.0}, back = made->camera.forward() * -1.0;
    const auto wall = made->view.pick({chest, back}, [](const Polygon& p) { return p.visible; }, true);
    made->camera.pos = chest + back * std::min(2600.0, wall ? wall->distance * 0.9 : 2600.0);
    current_ = levels_.size();
    levels_.push_back(std::move(made));
}

Status Editor::open(const std::string& wanted) {
    std::string name = wanted;
    for (char& c : name) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    for (std::size_t i = 0; i < levels_.size(); ++i)
        if (levels_[i]->doc->name() == name) return show(i), Status::ok();
    std::shared_ptr<const fmt::Level> file;
    fmt::LevelPlacement placement;
    if (auto read = read_level(name, file, placement); !read) return read;
    const std::int32_t number = host.levels().number(name);
    auto document = std::make_unique<Document>(name, std::move(file), placement);
    if (const open::LevelEntry* entry = host.levels().find(number)) document->describe(entry->title, entry->sounds);
    add_level(std::move(document), number, false);
    setup.level = name;
    return Status::ok();
}

Status Editor::new_level(const std::string& wanted) {
    std::string name = wanted;
    for (char& c : name) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    const bool fits = !name.empty() && name.size() <= 8 && std::all_of(name.begin(), name.end(), [](char c) {
        return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
    }) && !(name[0] >= '0' && name[0] <= '9');
    if (!fits) return Status::fail(tr("editor.new_level.bad_name"));
    if (host.levels().number(name) >= 0) return Status::fail(tr("editor.new_level.taken", {name}));
    for (const auto& l : levels_)
        if (l->doc->name() == name) return Status::fail(tr("editor.new_level.taken", {name}));
    auto document = new_document(name);
    const auto taken = [&](std::int32_t n) {
        return host.levels().find(n) != nullptr ||
               std::ranges::any_of(levels_, [n](const auto& l) { return l->number == n; });
    };
    // The disc's end at 49. Scripts reach levels up to 63 (GameState::next_level), and a title is shown up to 62.
    std::int32_t number = 50;
    while (number + 1 < open::kMostLevelNumbers && taken(number)) ++number;
    add_level(std::move(document), number, true);
    return Status::ok();
}

void Editor::show(std::size_t number) {
    if (number >= levels_.size()) return;
    current_ = number;
    setup.level = levels_[number]->doc->name();
    hovered.reset();
}

void Editor::close_level(std::size_t number) {
    if (number >= levels_.size()) return;
    if (levels_[number]->doc->dirty()) return workspace_->ask_to_close(number);
    levels_.erase(levels_.begin() + static_cast<std::ptrdiff_t>(number));
    if (current_ >= levels_.size()) current_ = levels_.empty() ? 0 : levels_.size() - 1;
}

sh::Result<std::map<std::string, std::string>> Editor::level_files(const OpenLevel& level) const {
    return write_level_files(host.data(), level.doc->name(), level.doc->to_level(), level.doc->to_placement());
}

open::LevelEntry Editor::list_entry(const OpenLevel& level) const {
    const open::LevelEntry* known = host.levels().find(level.number);
    open::LevelEntry entry = known != nullptr ? *known : open::LevelEntry{};
    entry.number = level.number;
    entry.name = level.doc->name();
    entry.title = level.doc->environment().title;
    entry.sounds = level.doc->environment().sounds;
    return entry;
}

// Only this level's line goes into the mod's own list, so that several mods can add levels.
Status Editor::write_list_entry(const OpenLevel& level) {
    using sh::json::Value;
    const open::LevelEntry entry = list_entry(level);
    if (const open::LevelEntry* known = host.levels().find(entry.number); known != nullptr && *known == entry)
        return Status::ok();
    constexpr const char* kFile = "convert/levels.json";
    Value file = Value::empty_object();
    if (const auto text = read_whole_file(mod_.root / kFile)) {
        auto parsed = sh::json::parse(text.value());
        if (!parsed || !parsed.value().is_object())
            return Status::fail((mod_.root / kFile).string() + ": " + (parsed ? "not an object" : parsed.error()));
        file = std::move(parsed.value());
    }
    auto line = sh::json::parse(open::write_level_list({{entry}, {}}));
    if (!line) return Status::fail(line.error());
    Value own = line.value().find("levels")->array().front();
    // What was taken away is said too, else the list below shows through.
    if (entry.title.empty()) own.set("title", Value::empty_array());
    if (entry.sounds.empty()) own.set("sounds", Value::from_string(""));
    Value levels = Value::empty_array();
    if (const Value* before = file.find("levels"); before != nullptr && before->is_array())
        for (const Value& other : before->array())
            if (const Value* name = other.find("name"); name == nullptr || name->string() != entry.name)
                levels.array_mut().push_back(other);
    levels.array_mut().push_back(std::move(own));
    file.set("levels", std::move(levels));
    return write_mod_file(mod_.root, kFile, bytes_of(sh::json::write(file)));
}

void Editor::files_written() {
    host.files_written();
    workspace_->files_changed();
    panels_->files_changed();
}

void Editor::read_knowledge_again() {
    for (const auto& l : levels_) {
        l->gallery.reset();
        l->knowledge = std::make_shared<Knowledge>(host.data(), l->number);
        l->gallery = std::make_unique<Gallery>(host.renderer().meshes(), host.textures(), *l->knowledge);
        l->problems.reset();
    }
    workspace_->knowledge_changed();
}

Status Editor::write(OpenLevel& level) {
    if (mod_.id.empty()) {
        workspace_->ask_for_mod();
        return Status::fail(tr("editor.save.no_mod"));
    }
    auto files = level_files(level);
    if (!files) return Status::fail(files.error());
    for (const auto& [path, content] : files.value())
        if (auto written = write_mod_file(mod_.root, path, bytes_of(content)); !written) return written;
    if (auto written = write_list_entry(level); !written) return written;
    level.doc->mark_saved();
    level.new_level = false;
    level.placements_in_file.clear();
    level.doc->placements().each([&](Id id, const Placement&) { level.placements_in_file.push_back(id); });
    files_written();
    return Status::ok();
}

Status Editor::save() {
    OpenLevel* l = level();
    return l == nullptr ? Status::fail(tr("editor.no_level")) : write(*l);
}

Status Editor::save_all() {
    for (const auto& l : levels_)
        if (l->doc->dirty() || l->new_level)
            if (auto written = write(*l); !written) return written;
    return Status::ok();
}

void Editor::play(bool from_camera, int start) {
    OpenLevel* l = level();
    if (l == nullptr) return;
    // A world always begins at the first start point.
    fmt::LevelPlacement placement = l->doc->to_placement();
    auto& first = placement.starts[0];
    if (from_camera) {
        // On the ground under the eye, or in a plan under the pointer.
        Vec3d at = l->camera.pos;
        if (l->camera.is_plan() && pointer) at = *pointer - Vec3d{0.0, 100.0, 0.0};
        auto floor = floor_below(*l->doc, at, 0.0);
        if (!floor && !l->camera.is_plan()) {
            // Hovering beside the ground: where one looks.
            const auto hit = l->view.pick({at, l->camera.forward()}, [](const Polygon& p) { return p.visible; }, true);
            if (hit) at = at + l->camera.forward() * (hit->distance * 0.98), floor = floor_below(*l->doc, at, 0.0);
        }
        if (!floor) return toast(tr("editor.play.no_floor"), ToastKind::Error);
        const double yaw = l->camera.is_plan() ? 0.0 : l->camera.yaw * 180.0 / std::numbers::pi;
        first = {rounded({at.x, *floor - 20.0, at.z}), turned_yaw(0, yaw)};
    } else {
        first = placement.starts[static_cast<std::size_t>(std::clamp(start, 0, 2))];
    }
    auto files = write_level_files(host.data(), l->doc->name(), l->doc->to_level(), placement);
    if (!files) return toast(files.error(), ToastKind::Error);
    open::LevelList list{{host.levels().levels().begin(), host.levels().levels().end()}, host.levels().links()};
    std::erase_if(list.levels, [&](const open::LevelEntry& e) { return e.name == l->doc->name(); });
    list.levels.push_back(list_entry(*l));
    PlayRequest request;
    request.level = l->doc->name();
    request.files = std::move(files.value());
    request.files["convert/levels.json"] = open::write_level_list(list);
    playing_ = true;
    active_ = flying_ = false;
    toasts = {};
    panels_->silence();
    give_back_settings();
    save_setup();
    host.play(std::move(request));
}

// ---- the mod --------------------------------------------------------------------------------------------------------

std::vector<Editor::Mod> Editor::mods() const {
    std::vector<Mod> out;
    for (const sh::mods::ResolvedMod& m : host.mods().pending().mods)
        out.push_back({m.candidate.manifest.id, m.candidate.manifest.name, m.candidate.root,
                       m.state == sh::mods::ModState::Active});
    return out;
}

Status Editor::use_mod(const std::string& id) {
    for (const Mod& m : mods()) {
        if (m.id != id) continue;
        if (!m.active) {
            const auto enabled = sh::mods::edit_and_save(host.mods(), id, "enable");
            if (!enabled) return Status::fail(enabled.error());
        }
        if (host.mods().plan().find(id) == nullptr || host.mods().plan().find(id)->state != sh::mods::ModState::Active)
            host.mods().rescan();
        const auto* now = host.mods().plan().find(id);
        if (now == nullptr || now->state != sh::mods::ModState::Active)
            return Status::fail(
                tr("editor.mod.not_active", {id, now != nullptr && !now->problems.empty() ? now->problems[0] : ""}));
        mod_ = m;
        mod_.active = true;
        setup.mod = id;
        files_written();
        return Status::ok();
    }
    return Status::fail(tr("editor.mod.none", {id}));
}

Status Editor::create_mod(const std::string& id, const std::string& name) {
    if (!sh::mods::valid_mod_id(id)) return Status::fail(tr("editor.mod.bad_id"));
    if (auto made = make_mod(host.mods_dir(), id, name); !made) return made;
    host.mods().rescan_pending();
    return use_mod(id);
}

// ---- choosing -------------------------------------------------------------------------------------------------------

void Editor::choose(Ref ref, Pick how) {
    Selection one;
    if (ref.kind == Kind::Polygon)
        one.polygons.insert(ref.id);
    else
        one.things.insert(ref);
    choose(one, how);
}

void Editor::choose(const Selection& selection, Pick how) {
    OpenLevel* l = level();
    if (l == nullptr) return;
    if (how == Pick::Replace) {
        l->chosen = selection;
        return;
    }
    const auto merge = [how](auto& into, const auto& from) {
        // Toggle: all of them go when all are there.
        const bool all = std::all_of(from.begin(), from.end(), [&](const auto& v) { return into.contains(v); });
        for (const auto& v : from) {
            if (how == Pick::Toggle && all)
                into.erase(v);
            else
                into.insert(v);
        }
    };
    merge(l->chosen.things, selection.things);
    merge(l->chosen.polygons, selection.polygons);
    merge(l->chosen.edges, selection.edges);
    merge(l->chosen.points, selection.points);
}

void Editor::choose_none() {
    if (level() != nullptr) level()->chosen.clear();
}

void Editor::choose_all() {
    OpenLevel* l = level();
    if (l == nullptr) return;
    Selection all;
    const Document& d = *l->doc;
    if (mode == Mode::Things) {
        d.placements().each([&](Id id, const Placement& p) {
            if (d.object_of_placement(p) == kNone) all.things.insert({Kind::Placement, id});
        });
        d.objects().each([&](Id id, const Object&) { all.things.insert({Kind::Object, id}); });
    } else {
        d.polygons().each([&](Id id, const Polygon&) { all.polygons.insert(id); });
        if (mode == Mode::Corners) all.points = points_of(d, all.polygon_list()), all.polygons.clear();
        if (mode == Mode::Edges) all.edges = edges_of(d, all.polygon_list()), all.polygons.clear();
    }
    l->chosen = std::move(all);
}

void Editor::invert() {
    OpenLevel* l = level();
    if (l == nullptr) return;
    const Selection before = l->chosen;
    choose_all();
    choose(before, Pick::Toggle);
}

void Editor::choose_linked(bool flat, bool same) {
    OpenLevel* l = level();
    if (l == nullptr) return;
    Polygons seed = l->chosen.polygon_list();
    if (seed.empty()) seed = polygons_at(*l->doc, l->chosen.corners(*l->doc));
    const Polygons all = linked(*l->doc, seed, flat, same);
    l->chosen.clear_geometry();
    l->chosen.polygons.insert(all.begin(), all.end());
    if (mode != Mode::Faces) mode = Mode::Faces;
}

void Editor::choose_alike() {
    OpenLevel* l = level();
    if (l == nullptr) return;
    const Document& d = *l->doc;
    std::set<std::string> objects;
    std::set<Kind> kinds;
    for (const Ref r : l->chosen.things) {
        if (r.kind == Kind::Placement)
            objects.insert(d.placements()[r.id].object);
        else
            kinds.insert(r.kind);
    }
    std::set<std::pair<Id, bool>> pictures;
    for (const Id id : l->chosen.polygons) pictures.insert({d.polygons()[id].texture, d.polygons()[id].visible});
    d.placements().each([&](Id id, const Placement& p) {
        if (objects.contains(p.object)) l->chosen.things.insert({Kind::Placement, id});
    });
    if (kinds.contains(Kind::Object))
        d.objects().each([&](Id id, const Object&) { l->chosen.things.insert({Kind::Object, id}); });
    if (kinds.contains(Kind::Link))
        d.links().each([&](Id id, const Link&) { l->chosen.things.insert({Kind::Link, id}); });
    if (kinds.contains(Kind::Mark))
        d.marks().each([&](Id id, const Mark&) { l->chosen.things.insert({Kind::Mark, id}); });
    if (!pictures.empty())
        d.polygons().each([&](Id id, const Polygon& p) {
            if (pictures.contains({p.texture, p.visible})) l->chosen.polygons.insert(id);
        });
}

void Editor::focus() {
    OpenLevel* l = level();
    if (l == nullptr) return;
    Bounds b = bounds_of(*l->doc, l->chosen);
    for (const Ref r : l->chosen.things)
        if (r.kind == Kind::Placement) {
            const Placement& p = l->doc->placements()[r.id];
            if (const auto* model = l->gallery->find(p.object)) {
                b.add(to_double(p.position()) + model->bounds.low);
                b.add(to_double(p.position()) + model->bounds.high);
            }
        }
    l->camera.focus(b.valid() ? b : l->view.bounds());
}

void Editor::set_mode(Mode wanted) {
    OpenLevel* l = level();
    if (wanted == mode) return;
    if (l != nullptr && mode != Mode::Things && wanted != Mode::Things) {
        // What is chosen is chosen in the other way too.
        Selection& s = l->chosen;
        const Points corners = s.corners(*l->doc);
        const Polygons faces = s.polygons.empty() ? polygons_with(*l->doc, corners) : s.polygon_list();
        Edges edges = s.edges;
        if (edges.empty()) edges = edges_of(*l->doc, faces);
        s.clear_geometry();
        if (wanted == Mode::Corners) s.points = corners;
        if (wanted == Mode::Edges) s.edges = edges;
        if (wanted == Mode::Faces) s.polygons.insert(faces.begin(), faces.end());
    }
    if (l != nullptr && (wanted == Mode::Things) != (mode == Mode::Things)) l->chosen.clear();
    mode = wanted;
    hovered.reset();
}

// ---- steps ----------------------------------------------------------------------------------------------------------

Status Editor::undo(int steps) {
    OpenLevel* l = level();
    if (l == nullptr || !l->doc->can_undo()) return Status::fail(tr("editor.undo.nothing"));
    for (int i = 0; i < steps && l->doc->undo(); ++i) {
    }
    l->chosen.prune(*l->doc);
    return Status::ok();
}

Status Editor::redo(int steps) {
    OpenLevel* l = level();
    if (l == nullptr || !l->doc->can_redo()) return Status::fail(tr("editor.redo.nothing"));
    for (int i = 0; i < steps && l->doc->redo(); ++i) {
    }
    l->chosen.prune(*l->doc);
    return Status::ok();
}

void Editor::remove() {
    OpenLevel* l = level();
    if (l == nullptr || l->chosen.empty()) return;
    Document::Edit edit(*l->doc, tr("editor.step.delete"));
    remove_chosen(*l->doc, l->chosen);
    l->chosen.clear();
}

void Editor::copy() {
    OpenLevel* l = level();
    if (l == nullptr || l->chosen.empty()) return;
    Selection what = l->chosen;
    if (what.polygons.empty() && mode != Mode::Things)
        for (const Id id : polygons_with(*l->doc, what.corners(*l->doc))) what.polygons.insert(id);
    clipboard_ = take_piece(*l->doc, what);
    toast(tr("editor.copied"));
}

void Editor::cut() {
    copy();
    remove();
}

Vec3d Editor::where_new_things_go() const {
    if (pointer) return *pointer;
    const OpenLevel& l = *level();
    const Vec3d way = l.camera.forward();
    const auto hit = l.view.pick({l.camera.pos, way}, [](const Polygon& p) { return p.visible; }, true);
    return l.camera.pos + way * (hit ? std::min(hit->distance, 6000.0) : 3000.0);
}

void Editor::paste(std::optional<Vec3i> at) {
    OpenLevel* l = level();
    if (l == nullptr) return;
    if (clipboard_.empty()) return toast(tr("editor.paste.nothing"), ToastKind::Error);
    if (!at) {
        const Vec3d place = where_new_things_go();
        at = rounded(place);
        if (setup.snap)
            at = Vec3i{static_cast<std::int32_t>(snapped(place.x, setup.step)), at->y,
                       static_cast<std::int32_t>(snapped(place.z, setup.step))};
    }
    Document::Edit edit(*l->doc, tr("editor.step.paste"));
    l->chosen = put_piece(*l->doc, clipboard_, *at);
    mode = l->chosen.things.empty() && !l->chosen.polygons.empty() ? Mode::Faces
           : l->chosen.polygons.empty()                            ? Mode::Things
                                                                   : mode;
}

void Editor::duplicate() {
    OpenLevel* l = level();
    if (l == nullptr || l->chosen.empty()) return;
    const Piece piece = take_piece(*l->doc, l->chosen);
    if (piece.empty()) return;
    Document::Edit edit(*l->doc, tr("editor.step.duplicate"));
    // Beside itself, so that it can be seen.
    const std::int32_t aside = mode == Mode::Things ? std::max(setup.step, 256) : 0;
    l->chosen = put_piece(*l->doc, piece, piece.pivot + Vec3i{aside, 0, 0});
}

double Editor::snapped(double value, double step) const { return step > 0.0 ? std::round(value / step) * step : value; }

Transform Editor::start_transform() const {
    const OpenLevel* l = level();
    return Transform(*l->doc, l->chosen, {.path_goes_along = setup.path_along});
}

Vec3d Editor::pivot() const {
    const OpenLevel* l = level();
    if (l == nullptr) return {};
    // One thing turns about itself.
    if (l->chosen.things.size() == 1 && l->chosen.no_geometry() && l->doc->has(*l->chosen.things.begin()))
        return to_double(l->doc->position(*l->chosen.things.begin()));
    const Bounds b = bounds_of(*l->doc, l->chosen);
    return b.valid() ? b.middle() : Vec3d{};
}

void Editor::step(const char* label, const Matrix3& matrix, const Vec3d& by, double turn) {
    OpenLevel* l = level();
    if (l == nullptr || l->chosen.empty()) return;
    const Vec3d about = pivot();
    const Points corners = l->chosen.corners(*l->doc);
    Document::Edit edit(*l->doc, tr(label));
    start_transform().apply(*l->doc, matrix, about, by, turn);
    // Corners and edges are known by their place.
    const auto moved = [&](const Point& p) {
        const Object* o = p.object == kNone ? nullptr : l->doc->objects().find(p.object);
        const Vec3i origin = o != nullptr ? o->position : Vec3i{};
        return Point{p.object, rounded(about + matrix * (to_double(p.at + origin) - about) + by) - origin};
    };
    Points points;
    for (const Point& p : l->chosen.points) points.insert(moved(p));
    Edges edges;
    for (const Edge& e : l->chosen.edges) edges.insert(edge_of(moved(e.a), moved(e.b)));
    l->chosen.points = std::move(points);
    l->chosen.edges = std::move(edges);
}

void Editor::move(const Vec3d& by) { step("editor.step.move", kIdentity, by); }
void Editor::turn(int axis, double degrees) {
    step("editor.step.turn", turn_about(axis, degrees), {}, axis == 1 ? degrees : 0.0);
}
void Editor::size(const Vec3d& f) { step("editor.step.size", scaling(f.x, f.y, f.z), {}); }

void Editor::drop_to_floor() {
    OpenLevel* l = level();
    if (l == nullptr || l->chosen.empty()) return;
    Document& d = *l->doc;
    Document::Edit edit(d, tr("editor.step.drop"));
    int left = 0;
    for (const Ref ref : l->chosen.things) {
        if (!d.has(ref)) continue;
        std::set<Id> own;
        if (ref.kind == Kind::Object)
            d.polygons().each([&](Id id, const Polygon& p) {
                if (p.object == ref.id) own.insert(id);
            });
        Selection one;
        one.things.insert(ref);
        const Bounds b = bounds_of(d, one);
        const Vec3d foot{b.middle().x, b.high.y, b.middle().z};
        const auto floor = floor_below(d, foot, 300.0, &own);
        if (!floor) {
            ++left;
            continue;
        }
        Transform(d, one, {.path_goes_along = false}).apply(d, kIdentity, {}, {0.0, *floor - foot.y, 0.0});
    }
    if (left > 0) toast(tr("editor.drop.no_floor", {std::to_string(left)}), ToastKind::Error);
}

void Editor::to_grid() {
    OpenLevel* l = level();
    if (l == nullptr || l->chosen.empty()) return;
    Document& d = *l->doc;
    Document::Edit edit(d, tr("editor.step.to_grid"));
    const double step = setup.step;
    for (const Ref ref : l->chosen.things) {
        if (!d.has(ref)) continue;
        Selection one;
        one.things.insert(ref);
        const Vec3d at = to_double(d.position(ref));
        Transform(d, one, {})
            .apply(d, kIdentity, {}, Vec3d{snapped(at.x, step), snapped(at.y, step), snapped(at.z, step)} - at);
    }
    snap_points(d, l->chosen.corners(d), setup.step);
    l->chosen.points.clear(), l->chosen.edges.clear();
}

void Editor::extrude(double distance) {
    OpenLevel* l = level();
    if (l == nullptr || l->chosen.no_geometry()) return;
    Document& d = *l->doc;
    Document::Edit edit(d, tr("editor.step.extrude"));
    if (!l->chosen.polygons.empty()) {
        Vec3d way;
        for (const Id id : l->chosen.polygons) way = way + facing(d.polygons()[id]) * area(d.polygons()[id]);
        blasto::editor::extrude(d, l->chosen.polygon_list(), rounded(unit(way) * distance));
    } else if (!l->chosen.edges.empty()) {
        Edges moved;
        blasto::editor::extrude(d, l->chosen.edges, rounded({0.0, -distance, 0.0}), &moved);
        l->chosen.edges = std::move(moved);
    }
}

Vec3d Editor::begin_extrusion() {
    OpenLevel* l = level();
    Document& d = *l->doc;
    if (!l->chosen.polygons.empty()) {
        Vec3d way;
        for (const Id id : l->chosen.polygons) way = way + facing(d.polygons()[id]) * area(d.polygons()[id]);
        way = unit(way);
        const double most = std::max({std::abs(way.x), std::abs(way.y), std::abs(way.z), 0.5});
        const Vec3i by = rounded(way * (1.0 / most));
        blasto::editor::extrude(d, l->chosen.polygon_list(), by);
        return to_double(by);
    }
    if (l->chosen.edges.empty()) return {};
    Edges moved;
    blasto::editor::extrude(d, l->chosen.edges, {0, -1, 0}, &moved);
    l->chosen.edges = std::move(moved);
    return {0.0, -1.0, 0.0};
}

void Editor::duplicate_in_place() {
    OpenLevel* l = level();
    const Piece piece = take_piece(*l->doc, l->chosen);
    if (piece.empty()) return;
    Document::Edit edit(*l->doc, tr("editor.step.duplicate"));
    l->chosen = put_piece(*l->doc, piece, piece.pivot);
}

void Editor::hide(bool chosen) {
    OpenLevel* l = level();
    if (l == nullptr) return;
    const Document& d = *l->doc;
    if (chosen) {
        l->hidden_polygons.insert(l->chosen.polygons.begin(), l->chosen.polygons.end());
        l->hidden_things.insert(l->chosen.things.begin(), l->chosen.things.end());
        l->chosen.clear();
    } else {
        d.polygons().each([&](Id id, const Polygon&) {
            if (!l->chosen.polygons.contains(id)) l->hidden_polygons.insert(id);
        });
    }
    l->view.hide(l->hidden_polygons);
}

void Editor::show_all() {
    OpenLevel* l = level();
    if (l == nullptr) return;
    l->hidden_polygons.clear();
    l->hidden_things.clear();
    l->view.hide({});
}

Ref Editor::place(const std::string& object, const Vec3i& at, std::int32_t yaw, const std::string& script) {
    OpenLevel* l = level();
    if (l == nullptr) return {};
    Document& d = *l->doc;
    Placement p;
    p.object = object;
    p.move_to(at);
    p.set(fmt::placement_parameter::kYaw, yaw);
    p.script = script.empty() ? usual_script(d, *l->knowledge, object) : script;
    if (const auto babe = babe_parameter(object)) {
        // The next number nobody has.
        std::set<std::int32_t> taken;
        d.placements().each([&](Id, const Placement& o) {
            if (const auto n = babe_parameter(o.object)) taken.insert(o.get(*n));
        });
        std::int32_t number = 1;
        while (taken.contains(number)) ++number;
        p.set(*babe, number);
    }
    Document::Edit edit(d, tr("editor.step.place"));
    const Ref made{Kind::Placement, d.add(std::move(p))};
    choose(made);
    return made;
}

Ref Editor::place_kind(Kind kind, const Vec3i& at) {
    OpenLevel* l = level();
    if (l == nullptr) return {};
    Document& d = *l->doc;
    Document::Edit edit(d, tr("editor.step.place"));
    Ref made{kind, kNone};
    if (kind == Kind::Waypoint) {
        made.id = free_waypoint(d);
        if (made.id == kNone) return toast(tr("editor.place.no_waypoint"), ToastKind::Error), Ref{};
        d.change<Waypoint>(made.id) = {at, 0};
    } else if (kind == Kind::Mark) {
        made.id = d.add(Mark{at});
    } else if (kind == Kind::Link) {
        std::int32_t number = 0;
        d.links().each([&](Id, const Link& link) { number = std::max(number, link.id + 1); });
        made.id = d.add(Link{at, number});
    } else if (kind == Kind::Start) {
        for (Id id = 0; id < d.starts().size() && made.id == kNone; ++id)
            if (d.starts()[id].position == Vec3i{}) made.id = id;
        if (made.id == kNone) return toast(tr("editor.place.no_start"), ToastKind::Error), Ref{};
        d.change<Start>(made.id) = {at, 0};
    }
    if (made) choose(made);
    return made;
}

void Editor::add_shape(ShapeKind kind, const Vec3i& from, const Vec3i& to, int turns) {
    OpenLevel* l = level();
    if (l == nullptr) return;
    Document& d = *l->doc;
    Document::Edit edit(d, tr((std::string("editor.shape.") + name_of(kind)).c_str()));
    Shape s;
    s.texels = setup.texels;
    if (!texture.empty())
        if (const auto id = take_texture(texture)) {
            s.like.type = fmt::PolygonType::TexturedGouraud;
            s.like.texture = id.value();
        }
    if (s.like.texture == kNone) s.like.colours.fill({150, 156, 168});
    const std::int32_t height = std::max(std::abs(to.y - from.y), 1);
    Polygons made;
    switch (kind) {
        case ShapeKind::Plane:
            made = add_plane(d, s, from, {to.x, from.y, to.z});
            break;
        case ShapeKind::Wall:
            made = add_wall(d, s, from, {to.x, from.y, to.z}, height);
            break;
        case ShapeKind::Box:
            made = add_box(d, s, from, to);
            break;
        case ShapeKind::Room:
            made = add_box(d, s, from, to, true);
            break;
        case ShapeKind::Ramp:
            made = add_ramp(d, s, from, to, turns);
            break;
        case ShapeKind::Stairs:
            made = add_stairs(d, s, from, to, turns, setup.shape_steps);
            break;
        case ShapeKind::Cylinder: {
            const std::int32_t radius = std::max({std::abs(to.x - from.x), std::abs(to.z - from.z), 2}) / 2;
            made = add_cylinder(d, s, {(from.x + to.x) / 2, std::max(from.y, to.y), (from.z + to.z) / 2}, radius,
                                height, setup.shape_sides);
            break;
        }
    }
    // Brightness as if lit from above, as the original's levels are.
    if (s.like.texture != kNone)
        light(d, made, {-0.4, -0.85, -0.35}, 84, 48);
    else
        light(d, made, {-0.4, -0.85, -0.35}, 110, 80);
    Selection chosen;
    chosen.polygons.insert(made.begin(), made.end());
    l->chosen = std::move(chosen);
    mode = Mode::Faces;
}

void Editor::to_object() {
    OpenLevel* l = level();
    if (l == nullptr || l->chosen.polygons.empty()) return;
    Document::Edit edit(*l->doc, tr("editor.step.to_object"));
    const Id object = object_from(*l->doc, l->chosen.polygon_list(), "OBJECT", "");
    if (object == kNone) return;
    mode = Mode::Things;
    choose({Kind::Object, object});
}

void Editor::to_level() {
    OpenLevel* l = level();
    if (l == nullptr) return;
    Document::Edit edit(*l->doc, tr("editor.step.to_level"));
    Selection made;
    for (const Ref ref : l->chosen.things)
        if (ref.kind == Kind::Object && l->doc->has(ref))
            for (const Id id : object_into_level(*l->doc, ref.id)) made.polygons.insert(id);
    if (made.polygons.empty()) return;
    l->chosen = std::move(made);
    mode = Mode::Faces;
}

sh::Result<Id> Editor::take_texture(const std::string& name) {
    using R = sh::Result<Id>;
    OpenLevel* l = level();
    if (l == nullptr) return R::fail(tr("editor.no_level"));
    if (const Id id = l->doc->texture_by_name(name); id != kNone) return R::ok(id);
    const view::Texture found = host.textures().level_texture(l->doc->name(), name);
    if (!found) return R::fail(tr("editor.texture.none", {name}));
    TextureEntry entry;
    entry.name = name;
    entry.picture = picture_by_name(host.data(), name, found.width, found.height);
    Document::Edit edit(*l->doc, tr("editor.step.texture"));
    return R::ok(l->doc->add(std::move(entry)));
}

// The file goes into the mod at once: the pictures of the game are files, not a part of the document.
Status Editor::import_picture(const std::filesystem::path& file) {
    OpenLevel* l = level();
    if (l == nullptr) return Status::fail(tr("editor.no_level"));
    if (mod_.id.empty()) {
        workspace_->ask_for_mod();
        return Status::fail(tr("editor.save.no_mod"));
    }
    std::ifstream in(file, std::ios::binary);
    const std::string bytes{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    const auto image = sh::png::decode_rgba8({reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()});
    if (!image) return Status::fail(tr("editor.import.bad_picture", {file.filename().string()}));
    const std::string name = fmt::texture_file_name(file.stem().string());
    if (l->doc->texture_by_name(name) != kNone || host.textures().level_texture(l->doc->name(), name))
        return Status::fail(tr("editor.import.picture_exists", {name}));
    const std::string path = "convert/textures/LEVEL1/BLF/" + l->doc->name() + "/" + name + ".png";
    if (auto written = write_mod_file(mod_.root, path, bytes_of(bytes)); !written) return written;
    files_written();
    const open::PictureSize texels = open::texel_size(image.value().width, image.value().height);
    auto picture = std::make_shared<fmt::Texture>();
    picture->name = name;
    picture->width = texels.width, picture->height = texels.height;
    Document::Edit edit(*l->doc, tr("editor.step.texture"));
    l->doc->add(TextureEntry{name, std::move(picture)});
    texture = name;
    toast(tr("editor.import.picture_done", {name}), ToastKind::Success);
    return Status::ok();
}

Status Editor::import_mesh(const std::filesystem::path& file, double scale) {
    OpenLevel* l = level();
    if (l == nullptr) return Status::fail(tr("editor.no_level"));
    if (file.extension() == ".png" || file.extension() == ".PNG") return import_picture(file);
    if (!(scale > 0.0)) return Status::fail(tr("editor.import.bad_scale"));
    const auto mesh = read_mesh(file, scale);
    if (!mesh) return Status::fail(mesh.error());
    Vec3d at = where_new_things_go();
    if (const auto floor = floor_below(*l->doc, at)) at.y = *floor;
    Document::Edit edit(*l->doc, tr("editor.step.import"));
    const Polygons made = put_mesh(*l->doc, mesh.value(), rounded(at), [this](const std::string& name) {
        // Another program knows only its own pictures: that is no fault of the file.
        const auto id = take_texture(name);
        return id ? id.value() : kNone;
    });
    set_mode(Mode::Faces);
    Selection chosen;
    chosen.polygons.insert(made.begin(), made.end());
    l->chosen = std::move(chosen);
    // Without colours of its own it would be a white spot.
    const bool plain = std::ranges::all_of(mesh.value(), [](const MeshTriangle& t) {
        return std::ranges::all_of(t.colours, [](const Rgb8& c) { return c == Rgb8{128, 128, 128}; });
    });
    if (plain) run_action("light");
    toast(tr("editor.import.done", {std::to_string(made.size())}), ToastKind::Success);
    return Status::ok();
}

void Editor::apply_texture(Id id) {
    change_faces("editor.step.texture", [id](Document& d, const Polygons& p) { set_texture(d, p, id); });
}

// As the water of the disc is: a picture that moves in waves, bright on what is below, and nothing stops at it.
void Editor::faces_to_water() {
    constexpr const char* kPicture = "ture/h2o";
    constexpr int kWaterSurface = 3;
    change_faces("editor.step.kind", [&](Document& d, const Polygons& faces) {
        Polygons bare;
        for (const Id id : faces)
            if (d.polygons()[id].texture == kNone) bare.push_back(id);
        if (!bare.empty()) {
            const auto picture = take_texture(kPicture);
            if (!picture) return toast(picture.error(), ToastKind::Error);
            set_texture(d, bare, picture.value());
            change_each(d, bare, [](Polygon& p) { p.colours.fill({112, 120, 120}); });
        }
        change_each(d, faces, [](Polygon& p) {
            p.visible = p.translucent = true;
            p.type = fmt::PolygonType::Water;
            p.set_surface(kWaterSurface);
            p.flags |= fmt::polygon_flags::kNoCollision;
        });
    });
}

void Editor::change_faces(const char* label, const std::function<void(Document&, const Polygons&)>& change) {
    OpenLevel* l = level();
    if (l == nullptr || l->chosen.no_geometry()) return;
    Polygons faces = l->chosen.polygon_list();
    if (faces.empty()) faces = polygons_with(*l->doc, l->chosen.corners(*l->doc));
    if (faces.empty()) return;
    Document::Edit edit(*l->doc, tr(label));
    change(*l->doc, faces);
}

std::string Editor::text_of(const Problem& problem) const {
    std::string text = tr((std::string("editor.problem.") + problem.text).c_str());
    for (std::size_t n = 0; n < problem.details.size(); ++n) {
        const std::string mark = "{" + std::to_string(n) + "}";
        for (std::size_t place = 0; (place = text.find(mark, place)) != std::string::npos;
             place += problem.details[n].size())
            text.replace(place, mark.size(), problem.details[n]);
    }
    return text;
}

const std::vector<Problem>& Editor::problems() {
    static const std::vector<Problem> kNone_;
    OpenLevel* l = level();
    if (l == nullptr) return kNone_;
    if (l->problems && l->checked == l->doc->revision()) return *l->problems;
    CheckAgainst known;
    known.model_exists = [l](const std::string& name) { return l->knowledge->has_model(name); };
    known.script_exists = [l](const std::string& name) {
        return name == "DONTADD" || name == "dontadd" || l->knowledge->script(name) != nullptr;
    };
    known.texture_exists = [this, l](const std::string& name) {
        return static_cast<bool>(host.textures().level_texture(l->doc->name(), name));
    };
    known.ends_level = [l](const std::string& name) {
        const auto text = l->knowledge->script_text(name);
        return text && text->find("next_level") != std::string::npos;
    };
    known.level_exists = [this](int number) { return !host.levels().name(number).empty(); };
    l->problems = check_level(*l->doc, known);
    l->checked = l->doc->revision();
    return *l->problems;
}

void Editor::go_to(const Problem& problem) {
    if (level() == nullptr || problem.things.empty()) return;
    Selection s;
    for (const Ref ref : problem.things) {
        if (ref.kind == Kind::Polygon)
            s.polygons.insert(ref.id);
        else
            s.things.insert(ref);
    }
    set_mode(s.things.empty() ? Mode::Faces : Mode::Things);
    choose(s);
    focus();
}

void Editor::toast(const std::string& text, ToastKind kind) {
    toasts.push(text, static_cast<std::uint32_t>(time_ * 1000.0), kind);
    if (kind == ToastKind::Error)
        SH_LOG_WARN(GAME, "editor: %s", text.c_str());
    else
        SH_LOG_INFO(GAME, "editor: %s", text.c_str());
}

void Editor::report(const Status& result, const std::string& done) {
    if (!result)
        toast(result.error(), ToastKind::Error);
    else if (!done.empty())
        toast(done, ToastKind::Success);
}

}  // namespace blasto::editor
