#include "editor/document/parameters.h"

#include <algorithm>
#include <regex>
#include <set>

namespace blasto::editor {
namespace {

using enum ParameterForm;
// [80053F34] LevelSystem::spawn() hands them to the actor.
constexpr std::array<ParameterInfo, fmt::kPlacementParameters> kParameters = {{
    {"x", "", Number},
    {"y", "", Number},
    {"z", "", Number},
    {"yaw", "", Angle},
    {"param_a", "param_a", Number},
    {"param_b", "param_b", Number},
    {"param_c", "param_c", Number},
    {"path_1", "waypoint_ids", Waypoints},
    {"path_2", "waypoint_ids", Waypoints},
    {"actions_1", "waypoint_actions", Actions},
    {"actions_2", "waypoint_actions", Actions},
    {"group", "required_flag", Group},
    {"extra", "extra_param", Number},
    {"unread", "", Unread},
    {"unread", "", Unread},
    {"unread", "", Unread},
    {"int_a", "script_int_a", Number},
    {"int_b", "script_int_b", Number},
    {"int_c", "script_int_c", Number},
    {"int_d", "script_int_d", Number},
    {"level_flag", "level_flag", LevelFlag},
    {"removed_flag", "removed_flag", LevelFlag},
    {"priority", "", Number},
    {"flag", "", Flag},
    {"flag", "", Flag},
    {"flag", "", Flag},
    {"flag", "", Flag},
    {"flag", "", Flag},
    {"flag", "", Flag},
    {"flag", "", Flag},
    {"flag", "", Flag},
    {"radius", "", Distance},
    {"unread", "", Unread},
    {"unread", "", Unread},
    {"unread", "", Unread},
    {"unread", "", Unread},
}};

std::string trimmed(std::string_view line) {
    const auto first = line.find_first_not_of(" \t");
    if (first == std::string_view::npos) return {};
    return std::string(line.substr(first, line.find_last_not_of(" \t\r") - first + 1));
}

}  // namespace

const ParameterInfo& parameter_info(std::size_t number) {
    return kParameters[std::min(number, kParameters.size() - 1)];
}

std::vector<ParameterUse> parameters_read_by(
    const std::string& script, const std::function<std::optional<std::string>(const std::string& script)>& text_of) {
    static const std::regex kStarts(R"re(self:(?:spawn_sibling|spawn|start_script)\("([^"]+)")re");
    // `actor` commands with another actor before the number are left out.
    static const std::regex kWaypoints(R"re(self:[a-z_]*waypoint[a-z_]*\((?:(\d{1,2})\s*[,)])?)re");
    std::vector<ParameterUse> found;
    const auto add = [&](std::size_t number, int byte, const std::string& name, std::string_view line) {
        const bool known = std::any_of(found.begin(), found.end(),
                                       [&](const ParameterUse& u) { return u.number == number && u.byte == byte; });
        if (!known) found.push_back({number, name, trimmed(line), byte});
    };
    std::set<std::string> seen;
    std::vector<std::string> open{script};
    constexpr std::size_t kMost = 12;
    for (std::size_t next = 0; next < open.size() && next < kMost; ++next) {
        const std::string name = open[next];
        if (name.empty() || !seen.insert(name).second) continue;
        const auto text = text_of(name);
        if (!text) continue;
        std::size_t at = 0;
        while (at < text->size()) {
            const std::size_t end = std::min(text->find('\n', at), text->size());
            const std::string_view line(text->data() + at, end - at);
            at = end + 1;
            if (line.find("self") == std::string_view::npos) continue;
            for (std::size_t n = 0; n < kParameters.size(); ++n) {
                const std::string_view field = kParameters[n].field;
                if (field.empty()) continue;
                const std::string wanted = "self." + std::string(field);
                const std::size_t place = line.find(wanted);
                if (place == std::string_view::npos) continue;
                const std::size_t after = place + wanted.size();
                if (after < line.size() &&
                    (std::isalnum(static_cast<unsigned char>(line[after])) || line[after] == '_'))
                    continue;
                // Only written: its value from the placement does not matter there.
                std::string_view rest = line.substr(after);
                rest.remove_prefix(std::min(rest.find_first_not_of(' '), rest.size()));
                const bool written = rest.starts_with("=") && !rest.starts_with("==") &&
                                     line.find(wanted, after) == std::string_view::npos;
                if (written) continue;
                add(n, -1, name, line);
            }
            std::match_results<std::string_view::const_iterator> match;
            // Commands take the waypoints and actions by their number, 8..15 are the actions. Some platforms keep other
            // values there: how fast they are, how long they wait.
            if (std::regex_search(line.begin(), line.end(), match, kWaypoints)) {
                const int index = match[1].matched ? std::stoi(match[1].str()) : -1;
                if (index < 16)
                    add(7 + static_cast<std::size_t>(std::max(index, 0)) / 4, index < 0 ? -1 : index % 4, name, line);
            }
            if (std::regex_search(line.begin(), line.end(), match, kStarts)) open.push_back(match[1].str());
        }
    }
    std::sort(found.begin(), found.end(), [](const ParameterUse& a, const ParameterUse& b) {
        return std::pair(a.number, a.byte) < std::pair(b.number, b.byte);
    });
    return found;
}

Role role_of(std::string_view object, std::string_view script, bool level_object) {
    if (level_object) return Role::Object;
    if (object.starts_with("BABE") || object.starts_with("CAGE")) return Role::Babe;
    if (object.starts_with("PU") || object.starts_with("SAVEPNT") || object.starts_with("OXYGEN") || object == "KFC" ||
        object == "BABCHKN")
        return Role::Item;
    if (object.starts_with("TRIG") || object.starts_with("MINE") || script.starts_with("FLTMINE")) return Role::Trap;
    return Role::Enemy;
}

std::optional<std::size_t> babe_parameter(std::string_view object) {
    if (object.starts_with("BABE")) return 6;
    if (object.starts_with("CAGE")) return 16;
    return std::nullopt;
}

}  // namespace blasto::editor
