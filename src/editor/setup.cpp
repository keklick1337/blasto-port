// editor.json in the user's folder: how the editor is set up.
#include "editor/editor.h"
#include "editor/panels/mod_files.h"
#include "editor/ui/workspace.h"
#include "engine/log/sh_log.h"
#include "formats/common/json.h"

#include <algorithm>
#include <utility>

namespace blasto::editor {
namespace {

using sh::json::Value;

// One description of the file for both ways.
template <class F>
void each_field(Setup& s, F&& f) {
    f("snap", s.snap), f("step", s.step), f("angle", s.angle), f("snap_to_grid", s.snap_to_grid),
        f("snap_to_corner", s.snap_to_corner);
    f("path_along", s.path_along), f("both_halves", s.both_halves), f("grid", s.grid);
    f("lines", s.look.lines), f("hidden", s.look.hidden), f("fog", s.look.fog), f("sky", s.sky), f("labels", s.labels),
        f("models", s.models);
    f("ranges", s.ranges), f("paths", s.paths), f("all_paths", s.all_paths);
    f("view_angle", s.view_angle), f("speed", s.speed), f("turn_speed", s.turn_speed), f("texels", s.texels);
    f("shape_height", s.shape_height), f("shape_sides", s.shape_sides), f("shape_steps", s.shape_steps),
        f("scale", s.scale);
    f("mod", s.mod), f("level", s.level), f("layout", s.layout);
}

Value to_value(bool v) { return Value::from_bool(v); }
Value to_value(int v) { return Value::from_integer(v); }
Value to_value(double v) { return Value::from_real(v); }
Value to_value(float v) { return Value::from_real(v); }
Value to_value(const std::string& v) { return Value::from_string(v); }
void from_value(const Value& from, bool& v) {
    if (from.is_bool()) v = from.boolean();
}
void from_value(const Value& from, int& v) {
    if (from.is_integer()) v = static_cast<int>(from.integer());
}
void from_value(const Value& from, double& v) {
    if (from.is_number()) v = from.number();
}
void from_value(const Value& from, float& v) {
    if (from.is_number()) v = static_cast<float>(from.number());
}
void from_value(const Value& from, std::string& v) {
    if (from.is_string()) v = from.string();
}

}  // namespace

void Editor::load_setup() {
    setup_read_ = true;
    const auto text = read_whole_file(host.user_dir() / "editor.json");
    if (!text) return;  // the first time
    const auto file = sh::json::parse(text.value());
    if (!file || !file.value().is_object()) {
        SH_LOG_WARN(GAME, "editor.json: %s", file ? "not an object" : file.error().c_str());
        return;
    }
    each_field(setup, [&](const char* name, auto& value) {
        if (const Value* from = file.value().find(name)) from_value(*from, value);
    });
    setup.step = std::clamp(setup.step, 1, 8192);
    setup.angle = std::clamp(setup.angle, 0.1, 180.0);
    setup.speed = std::clamp(setup.speed, 200.0, 80000.0);
    setup.view_angle = std::clamp(setup.view_angle, 20.0, 120.0);
    setup.shape_sides = std::clamp(setup.shape_sides, 3, 64);
    setup.shape_steps = std::clamp(setup.shape_steps, 1, 100);
    if (const Value* windows = file.value().find("windows"); windows != nullptr && windows->is_array())
        for (std::size_t i = 0; i < std::min(windows->array().size(), workspace_->open_windows().size()); ++i)
            from_value(windows->array()[i], workspace_->open_windows()[i]);
    style::set_folded_sections(file.value().find("folded"));
}

void Editor::save_setup() {
    if (!setup_read_) return;
    Value file = Value::empty_object();
    each_field(setup, [&](const char* name, auto& value) { file.set(name, to_value(value)); });
    Value windows = Value::empty_array();
    for (const bool open : workspace_->open_windows()) windows.array_mut().push_back(Value::from_bool(open));
    file.set("windows", std::move(windows));
    file.set("folded", style::folded_sections());
    if (const auto written = write_whole_file(host.user_dir() / "editor.json", bytes_of(sh::json::write(file, true)));
        !written)
        SH_LOG_WARN(GAME, "editor.json: %s", written.error().c_str());
}

}  // namespace blasto::editor
