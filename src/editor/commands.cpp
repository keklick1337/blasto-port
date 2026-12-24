// The editor by words: the console, scripts of --exec and the tests. docs/EDITOR.md, "Commands".
#include "editor/document/edit_things.h"
#include "editor/editor.h"
#include "editor/ui/panel_windows.h"
#include "editor/ui/tools.h"
#include "editor/ui/workspace.h"
#include "formats/common/real_number.h"

#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <map>
#include <numbers>

namespace blasto::editor {
namespace {

using Answer = sh::Result<std::string>;
using Words = std::vector<std::string>;

std::string lower(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

std::optional<double> number(const std::string& text) {
    double value = 0.0;
    return sh::parse_real(text, value) ? std::optional(value) : std::nullopt;
}

// `count` numbers from words[from] on; nothing when one of them is missing or is none.
std::optional<std::vector<double>> numbers(const Words& words, std::size_t from, std::size_t count) {
    std::vector<double> out;
    for (std::size_t i = 0; i < count; ++i) {
        const auto value = from + i < words.size() ? number(words[from + i]) : std::nullopt;
        if (!value) return std::nullopt;
        out.push_back(*value);
    }
    return out;
}

std::optional<Kind> kind_named(const std::string& name) {
    static const std::map<std::string, Kind> kNames = {
        {"placement", Kind::Placement}, {"object", Kind::Object}, {"start", Kind::Start}, {"waypoint", Kind::Waypoint},
        {"mark", Kind::Mark},           {"link", Kind::Link},     {"face", Kind::Polygon}};
    const auto it = kNames.find(name);
    return it == kNames.end() ? std::nullopt : std::optional(it->second);
}

// A parameter by its number, its name in the inspector's keys or the field scripts know it by.
std::optional<std::size_t> parameter_named(const std::string& name) {
    if (const auto n = number(name); n && *n >= 0 && *n < static_cast<double>(fmt::kPlacementParameters))
        return static_cast<std::size_t>(*n);
    for (std::size_t n = 0; n < fmt::kPlacementParameters; ++n)
        if (name == parameter_info(n).name || (*parameter_info(n).field != 0 && name == parameter_info(n).field))
            return n;
    return std::nullopt;
}

std::uint8_t byte(double v) { return static_cast<std::uint8_t>(std::clamp(v, 0.0, 255.0)); }

std::string described(const Document& d, Ref ref) {
    char text[200];
    const Vec3i at = d.position(ref);
    std::string name, script;
    const char* kind = "";
    switch (ref.kind) {
        case Kind::Placement:
            kind = "placement", name = d.placements()[ref.id].object, script = d.placements()[ref.id].script;
            break;
        case Kind::Object:
            kind = "object", name = d.objects()[ref.id].name, script = d.objects()[ref.id].script;
            break;
        case Kind::Start:
            kind = "start";
            break;
        case Kind::Waypoint:
            kind = "waypoint";
            break;
        case Kind::Mark:
            kind = "mark";
            break;
        case Kind::Link:
            kind = "link", name = std::to_string(d.links()[ref.id].id);
            break;
        case Kind::Polygon:
            kind = "face";
            break;
        case Kind::Texture:
            kind = "texture";
            break;
    }
    std::snprintf(text, sizeof text, "%s %d  %s %s  at %d %d %d", kind, ref.id, name.c_str(), script.c_str(), at.x,
                  at.y, at.z);
    return text;
}

}  // namespace

Answer Editor::command(const Words& words) {
    const auto wrong = [](const char* usage) { return Answer::fail(std::string("editor ") + usage); };
    const auto done = [](const sh::Result<void>& r, std::string text = {}) {
        return r ? Answer::ok(std::move(text)) : Answer::fail(r.error());
    };
    if (words.empty()) return wrong("<command>: docs/EDITOR.md lists them");
    const std::string what = lower(words[0]);
    const std::size_t count = words.size() - 1;
    const auto word = [&](std::size_t n) { return n <= count ? words[n] : std::string(); };

    // --- course and files ---
    if (what == "open" && count == 1) return done(open(word(1)));
    if (what == "new" && count == 1) return done(new_level(word(1)));
    if (what == "resume") return resume(), Answer::ok("");
    if (what == "close") {
        if (word(1) == "force")
            close_now();
        else
            close();
        return Answer::ok("");
    }
    if (what == "mod" && count >= 1) {
        if (word(1) == "new" && count >= 2) {
            std::string name = count >= 3 ? word(3) : word(2);
            for (std::size_t i = 4; i <= count; ++i) name += " " + word(i);
            const auto made = create_mod(word(2), name);
            return done(made, mod_.root.string());
        }
        const auto used = use_mod(word(1));
        return done(used, mod_.root.string());
    }
    OpenLevel* l = level();
    if (l == nullptr) return Answer::fail(tr("editor.no_level"));
    Document& d = *l->doc;
    if (what == "save") {
        const auto saved = save();
        return done(saved, mod_.root.string());
    }
    if (what == "play" && count >= 1) {
        const auto start = number(word(1));
        if (!start || *start < 1 || *start > 3)
            return wrong("play [1..3]: the number of a start point; without one from the eye");
        return play(false, static_cast<int>(*start) - 1), Answer::ok("");
    }
    if (what == "info") {
        std::string out = d.name() + ": " + std::to_string(d.polygons().count()) + " faces, " +
                          std::to_string(d.placements().count()) + " placements, " +
                          std::to_string(d.objects().count()) + " objects, " + std::to_string(d.textures().count()) +
                          " pictures, " + std::to_string(d.undo_count()) + " steps" + (d.dirty() ? ", not saved" : "") +
                          "; mod " + (mod_.id.empty() ? "none" : mod_.id);
        for (const Ref r : l->chosen.things) out += "\n" + described(d, r);
        if (!l->chosen.polygons.empty()) out += "\n" + std::to_string(l->chosen.polygons.size()) + " faces chosen";
        if (!l->chosen.edges.empty()) out += "\n" + std::to_string(l->chosen.edges.size()) + " edges chosen";
        if (!l->chosen.points.empty()) out += "\n" + std::to_string(l->chosen.points.size()) + " corners chosen";
        return Answer::ok(out);
    }
    if (what == "list") {
        std::string out;
        const std::string search = word(1);
        const auto line = [&](Ref ref) {
            const std::string text = described(d, ref);
            if (fits_search(search, text)) out += text + "\n";
        };
        d.placements().each([&](Id id, const Placement&) { line({Kind::Placement, id}); });
        d.objects().each([&](Id id, const Object&) { line({Kind::Object, id}); });
        d.starts().each([&](Id id, const Start&) { line({Kind::Start, id}); });
        return Answer::ok(out);
    }
    if (what == "problems") {
        std::string out;
        for (const Problem& p : problems()) {
            out += p.weight == Problem::Weight::Error     ? "error: "
                   : p.weight == Problem::Weight::Warning ? "warning: "
                                                          : "note: ";
            out += text_of(p) + "\n";
        }
        return Answer::ok(out.empty() ? "none" : out);
    }

    // --- choosing ---
    if (what == "select" || what == "add") {
        const Pick how = what == "add" ? Pick::Add : Pick::Replace;
        if (count == 0)
            return what == "select" ? (tool = Tool::Select, Answer::ok("")) : wrong("add [kind] <number...>");
        Selection s;
        std::size_t from = 1;
        Kind kind = Kind::Placement;
        if (const auto named = kind_named(lower(word(1))))
            kind = *named, from = 2;
        else if (word(1) == "name" && count >= 2) {
            d.placements().each([&](Id id, const Placement& p) {
                if (p.object == word(2) && d.object_of_placement(p) == kNone) s.things.insert({Kind::Placement, id});
            });
            d.objects().each([&](Id id, const Object& o) {
                if (o.name == word(2)) s.things.insert({Kind::Object, id});
            });
            from = words.size();
        } else if (word(1) == "picture" && count >= 2) {
            const Id texture = d.texture_by_name(word(2));
            d.polygons().each([&](Id id, const Polygon& p) {
                if (texture != kNone && p.texture == texture && p.visible) s.polygons.insert(id);
            });
            from = words.size();
        }
        for (; from < words.size(); ++from) {
            const auto id = number(words[from]);
            if (!id || !d.has({kind, static_cast<Id>(*id)})) return Answer::fail("there is no " + words[from]);
            if (kind == Kind::Polygon)
                s.polygons.insert(static_cast<Id>(*id));
            else
                s.things.insert({kind, static_cast<Id>(*id)});
        }
        if (s.empty()) return Answer::fail("nothing found");
        set_mode(s.polygons.empty() ? Mode::Things : Mode::Faces);
        choose(s, how);
        return Answer::ok(std::to_string(s.things.size() + s.polygons.size()));
    }
    if (what == "ground") {  // the face under a place
        const auto at = numbers(words, 1, 3);
        if (!at) return wrong("ground <x> <y> <z>");
        const auto hit = l->view.pick(
            {{(*at)[0], (*at)[1], (*at)[2]}, {0, 1, 0}}, [](const Polygon& p) { return p.visible; }, false);
        if (!hit) return Answer::fail("nothing below");
        Selection s;
        s.polygons.insert(hit->polygon);
        if (setup.both_halves)
            if (const auto other = other_half(d, hit->polygon)) s.polygons.insert(*other);
        set_mode(Mode::Faces);
        choose(s);
        return Answer::ok(std::to_string(hit->polygon));
    }

    // --- changing ---
    if (what == "move" && count > 0) {
        const auto by = numbers(words, 1, 3);
        if (!by) return wrong("move <x> <y> <z>");
        move({(*by)[0], (*by)[1], (*by)[2]});
        return Answer::ok("");
    }
    if (what == "turn") {
        const auto degrees = numbers(words, 1, 1);
        if (!degrees) return wrong("turn <degrees> [x|y|z]");
        turn(word(2) == "x" ? 0 : word(2) == "z" ? 2 : 1, (*degrees)[0]);
        return Answer::ok("");
    }
    if (what == "size") {
        const auto one = numbers(words, 1, 1), three = numbers(words, 1, 3);
        if (!one) return wrong("size <factor> | <x> <y> <z>");
        size(three ? Vec3d{(*three)[0], (*three)[1], (*three)[2]} : Vec3d{(*one)[0], (*one)[0], (*one)[0]});
        return Answer::ok("");
    }
    if (what == "extrude" && count == 1) {
        const auto distance = number(word(1));
        if (!distance) return wrong("extrude [distance]");
        extrude(*distance);
        return Answer::ok("");
    }
    if (what == "place" && count > 0) {
        const auto at = numbers(words, 2, 3);
        if (!at) return wrong("place <name|start|waypoint|mark|link> <x> <y> <z> [yaw] [script]");
        const Vec3i place_at = rounded({(*at)[0], (*at)[1], (*at)[2]});
        const auto kind = kind_named(lower(word(1)));
        const Ref made = kind && *kind != Kind::Placement && *kind != Kind::Object && *kind != Kind::Polygon
                             ? place_kind(*kind, place_at)
                             : place(word(1), place_at, turned_yaw(0, number(word(5)).value_or(0.0)), word(6));
        set_mode(Mode::Things);
        return made ? Answer::ok(described(d, made)) : Answer::fail("not placed");
    }
    if (what == "shape" && count > 0) {
        constexpr std::array<std::string_view, 7> kShapes = {"plane", "wall",   "box",     "room",
                                                             "ramp",  "stairs", "cylinder"};
        const auto it = std::find(kShapes.begin(), kShapes.end(), lower(word(1)));
        if (it == kShapes.end())
            return wrong("shape <plane|wall|box|room|ramp|stairs|cylinder> [x y z x y z [quarter turns]]");
        shape = static_cast<ShapeKind>(it - kShapes.begin());
        if (count == 1) return tool = Tool::Shape, Answer::ok("");
        const auto at = numbers(words, 2, 6);
        if (!at) return wrong("shape <kind> <x> <y> <z> <x> <y> <z> [quarter turns]");
        add_shape(shape, rounded({(*at)[0], (*at)[1], (*at)[2]}), rounded({(*at)[3], (*at)[4], (*at)[5]}),
                  static_cast<int>(number(word(8)).value_or(0.0)));
        return Answer::ok(std::to_string(l->chosen.polygons.size()) + " faces");
    }
    if (what == "import" && count >= 1) return done(import_mesh(word(1), number(word(2)).value_or(1.0)));
    if (what == "texture" && count == 1) return texture = word(1), Answer::ok("");
    if (what == "set" || what == "clear") {
        if (count < 1 || (what == "set" && count < 2))
            return wrong("set <parameter|object|script|name> <value>, clear <parameter>");
        const std::string field = lower(word(1));
        Document::Edit edit(d, tr("editor.step.parameter"));
        int changed = 0;
        for (const Ref ref : l->chosen.things) {
            if (ref.kind == Kind::Object) {
                Object& o = d.change<Object>(ref.id);
                if (field == "script")
                    o.script = word(2);
                else if (field == "name")
                    o.name = word(2).substr(0, 8);
                else if (field == "distance")
                    o.activation_distance = static_cast<std::int32_t>(number(word(2)).value_or(0.0));
                else
                    return edit.cancel(), Answer::fail("an object has no " + field);
            } else if (ref.kind == Kind::Placement) {
                Placement& p = d.change<Placement>(ref.id);
                if (field == "object")
                    p.object = word(2);
                else if (field == "script")
                    p.script = word(2);
                else {
                    const auto n = parameter_named(field);
                    const auto value = number(word(2));
                    if (!n || (what == "set" && !value))
                        return edit.cancel(), Answer::fail("no parameter " + field + " with such a value");
                    if (what == "clear")
                        p.clear(*n);
                    else
                        p.set(*n, static_cast<std::int32_t>(*value));
                }
            } else
                continue;
            ++changed;
        }
        return changed > 0 ? Answer::ok(std::to_string(changed)) : Answer::fail("choose placements or objects first");
    }
    if (what == "face") {
        const std::string field = lower(word(1));
        const auto value = number(word(2));
        const auto each = [&](const std::function<void(Polygon&)>& change) {
            change_faces("editor.step.kind", [&](Document& doc, const Polygons& p) { change_each(doc, p, change); });
            return Answer::ok("");
        };
        if (l->chosen.no_geometry()) return Answer::fail("choose faces first");
        if (field == "texture" && count == 2) {
            Document::Edit edit(d, tr("editor.step.texture"));
            const auto id = take_texture(word(2));
            if (!id) return Answer::fail(id.error());
            apply_texture(id.value());
            return Answer::ok("");
        }
        if (field == "effect" && count == 2) {
            Document::Edit edit(d, tr("editor.step.effect"));
            const int n = word(2) == "none" ? 0 : effect_in(d, word(2));
            return each([n](Polygon& p) { p.set_effect(n); });
        }
        if (field == "colour") {
            const auto rgb = numbers(words, 2, 3);
            if (!rgb) return wrong("face colour <r> <g> <b>");
            return each([&](Polygon& p) { p.colours.fill({byte((*rgb)[0]), byte((*rgb)[1]), byte((*rgb)[2])}); });
        }
        if (!value)
            return wrong(
                "face <texture|effect|colour|surface|collision|visible|translucent|water|instance|part|layer> <value>");
        const auto v = static_cast<int>(*value);
        if (field == "surface") return each([v](Polygon& p) { p.set_surface(v & 15); });
        if (field == "collision")
            return each([v](Polygon& p) {
                p.flags = static_cast<std::uint16_t>(v != 0 ? p.flags & ~fmt::polygon_flags::kNoCollision
                                                            : p.flags | fmt::polygon_flags::kNoCollision);
            });
        if (field == "visible") return each([v](Polygon& p) { p.visible = v != 0; });
        if (field == "translucent") return each([v](Polygon& p) { p.translucent = v != 0; });
        if (field == "water" && v != 0) return faces_to_water(), Answer::ok("");
        if (field == "water")
            return each([](Polygon& p) {
                p.type = p.texture != kNone ? fmt::PolygonType::TexturedGouraud : fmt::PolygonType::Gouraud;
            });
        if (field == "instance") return each([v](Polygon& p) { p.instance = static_cast<std::uint8_t>(v); });
        if (field == "part") return each([v](Polygon& p) { p.part = static_cast<std::uint8_t>(v); });
        if (field == "layer") return each([v](Polygon& p) { p.depth_layer = static_cast<std::uint8_t>(v & 15); });
        return Answer::fail("a face has no " + field);
    }
    if (what == "level") {
        const std::string field = lower(word(1));
        const auto one = numbers(words, 2, 1), three = numbers(words, 2, 3);
        Document::Edit edit(d, tr("editor.step.level"));
        Environment& e = d.change_environment();
        if (field == "background" && count == 2)
            e.background = word(2);
        else if (field == "fog_start" && one)
            e.draw_distance = static_cast<std::int32_t>((*one)[0]);
        else if (field == "fog_colour" && three)
            e.background_colour = {byte((*three)[0]), byte((*three)[1]), byte((*three)[2])};
        else if (field == "horizon" && one)
            e.horizon.enabled = (*one)[0] != 0.0;
        else if (field == "horizon_y" && one)
            e.horizon.y = static_cast<std::int32_t>((*one)[0]);
        else if (field == "horizon_colour" && three)
            e.horizon.colour = {byte((*three)[0]), byte((*three)[1]), byte((*three)[2])};
        else if (field == "water_colour" && three)
            e.underwater.colour = {byte((*three)[0]), byte((*three)[1]), byte((*three)[2])};
        else
            return edit.cancel(),
                   wrong(
                       "level <background|fog_start|fog_colour|horizon|horizon_y|horizon_colour|water_colour> <value>");
        return Answer::ok("");
    }
    if (what == "path") {  // of a chosen object: another mark
        const auto at = numbers(words, 1, 3);
        if (!at || l->chosen.things.size() != 1 || l->chosen.things.begin()->kind != Kind::Object)
            return wrong("path <x> <y> <z>: the next place of the chosen object, from where it stands");
        const Id object = l->chosen.things.begin()->id;
        auto path = path_of(d, object);
        path.push_back({d.objects()[object].position + rounded({(*at)[0], (*at)[1], (*at)[2]})});
        Document::Edit edit(d, tr("editor.step.path"));
        set_path(d, object, path);
        return Answer::ok(std::to_string(path.size()));
    }

    // --- looking ---
    if (what == "camera") {
        if (count == 0) {
            char text[120];
            std::snprintf(text, sizeof text, "%.0f %.0f %.0f %.1f %.1f", l->camera.pos.x, l->camera.pos.y,
                          l->camera.pos.z, l->camera.yaw * 180.0 / std::numbers::pi,
                          l->camera.pitch * 180.0 / std::numbers::pi);
            return Answer::ok(text);
        }
        const auto at = numbers(words, 1, 3);
        if (!at) return wrong("camera <x> <y> <z> [yaw] [pitch]");
        l->camera.stay();
        l->camera.pos = {(*at)[0], (*at)[1], (*at)[2]};
        if (const auto yaw = number(word(4))) l->camera.yaw = *yaw * std::numbers::pi / 180.0;
        if (const auto pitch = number(word(5))) l->camera.pitch = *pitch * std::numbers::pi / 180.0;
        return Answer::ok("");
    }
    if (what == "view" && count == 1)
        return run_action("view_" + word(1)) ? Answer::ok("") : wrong("view <free|top|front|side>");
    if ((what == "step" || what == "angle") && count == 1) {
        const auto value = number(word(1));
        if (!value || *value <= 0.0) return wrong("step <units>, angle <degrees>");
        if (what == "step")
            setup.step = std::max(1, static_cast<int>(*value));
        else
            setup.angle = *value;
        return Answer::ok("");
    }
    if (what == "turn_on" || what == "turn_off") {  // whatever it is now
        const Action* a = action(word(1));
        if (a == nullptr || !a->on) return wrong("turn_on|turn_off <what can be switched>");
        if (a->on() != (what == "turn_on")) a->run();
        return Answer::ok("");
    }
    if (what == "window" && count == 1) {
        const auto it = std::ranges::find(Workspace::kIds, lower(word(1)));
        if (it == Workspace::kIds.end())
            return wrong(
                "window <outliner|inspector|library|textures|level|problems|history|lua|scripts|files|models|"
                "sounds>");
        workspace_->show_window(static_cast<Workspace::Window>(it - Workspace::kIds.begin()));
        return Answer::ok("");
    }
    if (what == "panel" && count >= 1) {
        const auto panel = Panels::from_name(lower(word(1)));
        if (!panel) return wrong("panel <lua|scripts|textures|models|sounds> [words of its own]");
        workspace_->show_window(Workspace::window_of(*panel));
        if (count == 1) return Answer::ok("");
        return panels_->panels().command(*panel, std::span(words).subspan(2));
    }
    if (what == "door" && count >= 2) {  // what a button of a panel does
        const std::string door = lower(word(1));
        if (door == "texture")
            panels_->go(PanelHost::Door::UseTexture, word(2));
        else if (door == "model")
            panels_->go(PanelHost::Door::PlaceModel, word(2));
        else if (door == "placement")
            panels_->go(PanelHost::Door::GoToPlacement, word(2));
        else
            return wrong("door <texture PATH|model NAME|placement LEVEL:NUMBER>");
        return Answer::ok("");
    }
    if (what == "library" && count == 1) {
        place_what = Kind::Placement, to_place = word(1), tool = Tool::Place;
        workspace_->show_window(Workspace::Library);
        return Answer::ok("");
    }

    // --- the mouse and the keys, for tests: parts (0..1) of the picture ---
    if (what == "mouse") {
        const auto at = numbers(words, 1, 2);
        if (!at) return wrong("mouse <x> <y> [down|up]: parts of the picture of the level");
        ImGuiIO& io = ImGui::GetIO();
        io.AddMousePosEvent(view.x + static_cast<float>((*at)[0]) * view.w,
                            view.y + static_cast<float>((*at)[1]) * view.h);
        const int button = word(4) == "right" ? 1 : word(4) == "middle" ? 2 : 0;
        if (word(3) == "down") io.AddMouseButtonEvent(button, true);
        if (word(3) == "up") io.AddMouseButtonEvent(button, false);
        return Answer::ok("");
    }
    if (what == "pixel") {  // where a place of the level is seen, for `mouse`
        const auto at = numbers(words, 1, 3);
        if (!at) return wrong("pixel <x> <y> <z>");
        const auto p = l->camera.to_pixel({(*at)[0], (*at)[1], (*at)[2]}, view);
        if (!p) return Answer::fail("behind the eye");
        char text[64];
        std::snprintf(text, sizeof text, "%.4f %.4f", (p->x - view.x) / view.w, (p->y - view.y) / view.h);
        return Answer::ok(text);
    }
    if (what == "key" && count >= 1) {
        ImGuiKey key = ImGuiKey_None;
        for (int k = ImGuiKey_NamedKey_BEGIN; k < ImGuiKey_NamedKey_END; ++k)
            if (lower(ImGui::GetKeyName(static_cast<ImGuiKey>(k))) == lower(word(1))) key = static_cast<ImGuiKey>(k);
        if (key == ImGuiKey_None) return Answer::fail("no key " + word(1));
        if (word(2) != "up") ImGui::GetIO().AddKeyEvent(key, true);
        if (word(2) != "down") ImGui::GetIO().AddKeyEvent(key, false);
        return Answer::ok("");
    }

    // --- everything else is one press: undo, delete, faces, lines, ... ---
    if (const Action* a = action(what); a != nullptr && count == 0) {
        if (a->possible && !a->possible()) return Answer::fail(what + ": not now");
        a->run();
        return Answer::ok("");
    }
    return Answer::fail("editor " + what + ": no such command, or not with these values (docs/EDITOR.md)");
}

}  // namespace blasto::editor
