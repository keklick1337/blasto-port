// A level that is being edited: its tables, the steps that can be taken back, and the way from and to the structures of
// the file (fmt::Level, fmt::LevelPlacement). No drawing, no files, no window: the tools, the console and the tests all
// work through this.
#pragma once

#include "editor/document/table.h"
#include "editor/document/types.h"

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <vector>

namespace blasto::editor {

class Document {
public:
    Document(std::string name, std::shared_ptr<const fmt::Level> level, const fmt::LevelPlacement& placement);
    Document(const Document&) = delete;
    Document& operator=(const Document&) = delete;

    const std::string& name() const { return name_; }
    void rename(std::string name) { name_ = std::move(name); }
    // What the list of levels says about it; for a level that was just read, no step.
    void describe(std::vector<std::string> title, std::string sounds) {
        environment_.title = std::move(title), environment_.sounds = std::move(sounds);
    }

    const Table<Placement>& placements() const { return std::get<Table<Placement>>(tables_); }
    const Table<Object>& objects() const { return std::get<Table<Object>>(tables_); }
    const Table<Start>& starts() const { return std::get<Table<Start>>(tables_); }           // always 3
    const Table<Waypoint>& waypoints() const { return std::get<Table<Waypoint>>(tables_); }  // always 256
    const Table<Mark>& marks() const { return std::get<Table<Mark>>(tables_); }
    const Table<Link>& links() const { return std::get<Table<Link>>(tables_); }
    const Table<Polygon>& polygons() const { return std::get<Table<Polygon>>(tables_); }
    const Table<TextureEntry>& textures() const { return std::get<Table<TextureEntry>>(tables_); }
    const Environment& environment() const { return environment_; }

    bool has(Ref ref) const;
    // Where a thing stands, in the coordinates of the level; a polygon: the middle of its corners.
    Vec3i position(Ref ref) const;
    // The place a polygon's corners are relative to.
    Vec3i origin_of(const Polygon& polygon) const {
        const Object* object = polygon.object == kNone ? nullptr : objects().find(polygon.object);
        return object != nullptr ? object->position : Vec3i{};
    }
    // The placement that gives a moving object its parameters: the last one with its name, as the game looks for it.
    Id placement_of_object(Id object) const;
    // The object a placement is about, kNone when it stands for itself.
    Id object_of_placement(const Placement& placement) const;
    Id texture_by_name(std::string_view name) const;

    // --- changing ------------------------------------------------------------------------------------------------

    // While one lives, all changes are one step under its label. One inside another belongs to it. Steps with the same
    // `gesture` (not 0) one after the other become one: a drag of the mouse.
    class Edit {
    public:
        Edit(Document& document, std::string label, int gesture = 0);
        ~Edit();
        Edit(const Edit&) = delete;
        Edit& operator=(const Edit&) = delete;
        void cancel();  // everything as before; the step is not made

    private:
        Document& document_;
        bool outer_;
    };

    // Only while an Edit lives. The reference holds until the next add().
    template <class T>
    T& change(Id id) {
        remember<T>(id);
        return *std::get<Table<T>>(tables_).slot(id);
    }
    template <class T>
    Id add(T value) {
        Table<T>& table = std::get<Table<T>>(tables_);
        const Id id = table.size();
        remember<T>(id);
        table.put(id, std::move(value));
        return id;
    }
    template <class T>
    void remove(Id id) {
        remember<T>(id);
        std::get<Table<T>>(tables_).put(id, std::nullopt);
    }
    Environment& change_environment();

    // --- steps ---------------------------------------------------------------------------------------------------

    bool can_undo() const { return !undo_.empty(); }
    bool can_redo() const { return !redo_.empty(); }
    std::string undo_label() const { return undo_.empty() ? std::string() : undo_.back().label; }
    std::string redo_label() const { return redo_.empty() ? std::string() : redo_.back().label; }
    std::vector<std::string> undo_labels() const;  // the last one first
    bool undo();
    bool redo();
    std::size_t undo_count() const { return undo_.size(); }
    // Of the last step: the things it changed that exist now, to be selected after an undo.
    std::vector<Ref> last_touched() const { return touched_; }

    int last_gesture() const { return undo_.empty() ? 0 : undo_.back().gesture; }

    bool dirty() const { return revision_ != saved_; }
    void mark_saved() { saved_ = revision_; }
    std::uint64_t revision() const { return revision_; }  // another number for every state

    // Called for each thing that was changed, added or removed, after a step, an undo or a redo. Kind::Texture stands
    // for the environment too when the id is kNone.
    std::function<void(Ref)> on_change;

    // --- the file ------------------------------------------------------------------------------------------------

    // The level with its cells, planes and copies made anew where something was changed; everything else as it was.
    fmt::Level to_level() const;
    fmt::LevelPlacement to_placement() const;

private:
    template <class T>
    struct Record {
        Id id = kNone;
        std::optional<T> before, after;
    };
    using Records = std::tuple<std::vector<Record<Placement>>, std::vector<Record<Object>>, std::vector<Record<Start>>,
                               std::vector<Record<Waypoint>>, std::vector<Record<Mark>>, std::vector<Record<Link>>,
                               std::vector<Record<Polygon>>, std::vector<Record<TextureEntry>>>;
    struct Step {
        std::string label;
        int gesture = 0;
        std::uint64_t before = 0, after = 0;  // revisions
        Records records;
        std::optional<Environment> environment_before, environment_after;
        std::size_t bytes = 0;
    };

    template <class T>
    static constexpr Kind kind_of();
    template <class T>
    void remember(Id id);
    void begin(std::string label, int gesture);
    void finish(bool keep);
    void apply(const Step& step, bool forward);
    template <class F>
    void each_table(F&& f);

    std::string name_;
    std::shared_ptr<const fmt::Level> source_;
    std::tuple<Table<Placement>, Table<Object>, Table<Start>, Table<Waypoint>, Table<Mark>, Table<Link>, Table<Polygon>,
               Table<TextureEntry>>
        tables_;
    Environment environment_;

    // The triangles of the file, in its order. A copy in another cell names the polygon it stands for.
    struct SourcePolygon {
        std::int32_t cell = 0;    // -1 - n: of the object n
        std::int32_t number = 0;  // in the cell or the object's model
        Id polygon = kNone;
        bool copy = false;
    };
    std::vector<SourcePolygon> source_polygons_;
    std::vector<Polygon> source_values_;  // by polygon number: as they were read

    std::vector<Step> undo_, redo_;
    std::optional<Step> open_;
    std::array<std::unordered_map<Id, std::size_t>, kKinds> open_places_;
    int depth_ = 0;
    std::uint64_t revision_ = 1, saved_ = 1, last_revision_ = 1;
    std::vector<Ref> touched_;
};

}  // namespace blasto::editor
