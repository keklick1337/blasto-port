#include "editor/document/check.h"

#include "editor/document/edit_things.h"

#include <algorithm>
#include <map>

namespace blasto::editor {
namespace {

using Weight = Problem::Weight;

constexpr double kDeepFall = 3000.0;  // under a start point

class Check {
public:
    Check(const Document& document, const CheckAgainst& against) : d_(document), known_(against) {}

    std::vector<Problem> run() {
        starts();
        placements();
        objects();
        polygons();
        way_out();
        std::stable_sort(found_.begin(), found_.end(),
                         [](const Problem& a, const Problem& b) { return a.weight > b.weight; });
        return std::move(found_);
    }

private:
    void add(Weight weight, const char* text, std::vector<std::string> details, std::vector<Ref> things) {
        Problem p{weight, text, std::move(details), std::move(things), {}};
        if (!p.things.empty()) p.at = d_.position(p.things.front());
        found_.push_back(std::move(p));
    }

    void starts() {
        d_.starts().each([&](Id id, const Start& s) {
            const bool used = s.position != Vec3i{};
            if (!used) {
                if (id == 0) add(Weight::Error, "no_start", {}, {{Kind::Start, id}});
                return;
            }
            const auto floor = floor_below(d_, to_double(s.position), 400.0);
            const std::string number = std::to_string(id + 1);
            if (!floor)
                add(id == 0 ? Weight::Error : Weight::Warning, "start_without_floor", {number}, {{Kind::Start, id}});
            else if (*floor - s.position.y > kDeepFall)
                add(Weight::Warning, "start_high", {number}, {{Kind::Start, id}});
        });
    }

    void placements() {
        std::map<std::string, std::vector<Ref>> models, scripts;
        d_.placements().each([&](Id id, const Placement& p) {
            const Ref ref{Kind::Placement, id};
            if (p.object.empty()) return add(Weight::Warning, "placement_without_object", {}, {ref});
            const Id object = d_.object_of_placement(p);
            if (object == kNone && known_.model_exists && !known_.model_exists(p.object))
                models[p.object].push_back(ref);
            if (object == kNone && !p.script.empty() && known_.script_exists && !known_.script_exists(p.script))
                scripts[p.script].push_back(ref);
            for (std::size_t n = 7; n < 9; ++n)
                for (int i = 0; p.has(n) && i < 4; ++i) {
                    const auto number = static_cast<Id>(static_cast<std::uint32_t>(p.get(n)) >> (i * 8) & 0xFF);
                    if (number != 0 && !d_.waypoints()[number].used())
                        return add(Weight::Warning, "waypoint_unused", {p.object, std::to_string(number)}, {ref});
                }
        });
        for (auto& [name, things] : models) add(Weight::Warning, "no_model", {name, count(things)}, things);
        for (auto& [name, things] : scripts) add(Weight::Warning, "no_script", {name, count(things)}, things);
    }

    void objects() {
        std::map<std::string, std::vector<Ref>> names;
        std::map<Id, int> sizes;
        d_.polygons().each([&](Id, const Polygon& p) {
            if (p.object != kNone) ++sizes[p.object];
        });
        std::map<std::string, std::vector<Ref>> scripts;
        d_.objects().each([&](Id id, const Object& o) {
            names[o.name].push_back({Kind::Object, id});
            if (o.name.empty() || o.name[0] < 'A' || o.name[0] > 'Z')
                add(Weight::Warning, "object_name", {o.name}, {{Kind::Object, id}});
            if (!sizes.contains(id)) add(Weight::Warning, "object_empty", {o.name}, {{Kind::Object, id}});
            if (!o.script.empty() && known_.script_exists && !known_.script_exists(o.script))
                scripts[o.script].push_back({Kind::Object, id});
        });
        for (auto& [name, things] : names)
            if (things.size() > 1) add(Weight::Note, "object_twice", {name, count(things)}, things);
        for (auto& [name, things] : scripts) add(Weight::Warning, "no_script", {name, count(things)}, things);
    }

    void polygons() {
        std::vector<Ref> flat, large, bare;
        std::map<std::string, std::vector<Ref>> textures;
        d_.polygons().each([&](Id id, const Polygon& p) {
            const Ref ref{Kind::Polygon, id};
            if (p.source < 0 && area(p) < 0.5) flat.push_back(ref);  // the disc's own have always been there
            for (std::size_t i = 0; i < 3 && p.object != kNone; ++i)
                if (std::max({std::abs(p.at[i].x), std::abs(p.at[i].y), std::abs(p.at[i].z)}) > 32767) {
                    large.push_back(ref);
                    break;
                }
            if (!p.visible || !fmt::is_textured(p.type)) return;
            const TextureEntry* t = p.texture == kNone ? nullptr : d_.textures().find(p.texture);
            if (t == nullptr) {
                if (p.source < 0) bare.push_back(ref);
            } else if (!t->picture && known_.texture_exists && !known_.texture_exists(t->name)) {
                textures[t->name].push_back(ref);
            }
        });
        if (!flat.empty()) add(Weight::Warning, "flat_polygons", {count(flat)}, flat);
        if (!large.empty()) add(Weight::Error, "object_too_large", {count(large)}, large);
        if (!bare.empty()) add(Weight::Warning, "without_picture", {count(bare)}, bare);
        for (auto& [name, things] : textures) add(Weight::Warning, "no_texture", {name, count(things)}, things);
    }

    void way_out() {
        if (!known_.ends_level) return;
        bool found = d_.links().count() > 0;
        d_.placements().each([&](Id, const Placement& p) { found = found || known_.ends_level(p.script); });
        d_.objects().each([&](Id, const Object& o) { found = found || known_.ends_level(o.script); });
        const auto& names = d_.environment().effect_names;
        std::vector<Ref> nowhere;
        d_.polygons().each([&](Id id, const Polygon& p) {
            const auto effect = static_cast<std::size_t>(p.effect());
            if (effect == 0 || effect > names.size() || names[effect - 1].empty()) return;
            const std::string& name = names[effect - 1];
            if (name == "ENDLEV" && known_.level_exists && !known_.level_exists(p.instance - 1))
                nowhere.push_back({Kind::Polygon, id});
            else
                found = found || known_.ends_level(name);
        });
        if (!nowhere.empty()) add(Weight::Warning, "exit_nowhere", {}, nowhere);
        if (!found) add(Weight::Warning, "no_exit", {}, {});
    }

    static std::string count(const std::vector<Ref>& things) { return std::to_string(things.size()); }

    const Document& d_;
    const CheckAgainst& known_;
    std::vector<Problem> found_;
};

}  // namespace

std::vector<Problem> check_level(const Document& document, const CheckAgainst& against) {
    return Check(document, against).run();
}

}  // namespace blasto::editor
