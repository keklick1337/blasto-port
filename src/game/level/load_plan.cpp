#include "game/level/load_plan.h"

#include <algorithm>
#include <array>
#include <sstream>
#include <utility>

namespace blasto {
namespace {

template <class T, std::size_t N>
bool find(const std::array<std::pair<std::string_view, T>, N>& names, std::string_view name, T& out) {
    for (const auto& [known, value] : names) {
        if (known != name) continue;
        out = value;
        return true;
    }
    return false;
}

constexpr std::array<std::pair<std::string_view, Phase>, 6> kPhases = {{{"portals", Phase::Portals},
                                                                        {"placements", Phase::Placements},
                                                                        {"animation", Phase::Animation},
                                                                        {"effects", Phase::Effects},
                                                                        {"picture", Phase::Picture},
                                                                        {"levelchange", Phase::LevelChange}}};
constexpr std::array<std::pair<std::string_view, LoadPlan::What>, 20> kKinds = {
    {{"level", LoadPlan::What::Level},   {"model", LoadPlan::What::Model},   {"gone", LoadPlan::What::Gone},
     {"made", LoadPlan::What::Made},     {"unmade", LoadPlan::What::Unmade}, {"place", LoadPlan::What::Place},
     {"asked", LoadPlan::What::Asked},   {"loaded", LoadPlan::What::Loaded}, {"cell", LoadPlan::What::Cell},
     {"drawn", LoadPlan::What::Drawn},   {"nocell", LoadPlan::What::NoCell}, {"wait", LoadPlan::What::Wait},
     {"mute", LoadPlan::What::Mute},     {"unsaid", LoadPlan::What::Unsaid}, {"busy", LoadPlan::What::Busy},
     {"bare", LoadPlan::What::Bare},     {"open", LoadPlan::What::Open},     {"late", LoadPlan::What::Late},
     {"unread", LoadPlan::What::Unread}, {"shut", LoadPlan::What::Shut}}};

}  // namespace

sh::Result<LoadPlan> LoadPlan::parse(std::string_view text) {
    LoadPlan plan;
    std::istringstream lines{std::string(text)};
    std::string line;
    for (int number = 1; std::getline(lines, line); ++number) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream words(line);
        Entry entry;
        std::string phase, what, name;
        words >> entry.tick >> phase >> what;
        bool ok = !words.fail() && find(kPhases, phase, entry.phase) && find(kKinds, what, entry.what);
        if (ok && entry.what == What::Level) {
            words >> entry.level;
        } else if (ok && entry.what == What::Bare) {
            words >> entry.x;
            ok = entry.x >= 0 && entry.x < 32;
        } else if (ok && (entry.what == What::Loaded || entry.what == What::Cell || entry.what == What::Drawn ||
                          entry.what == What::NoCell)) {
            words >> entry.level >> entry.x >> entry.z;
        } else if (ok && entry.what == What::Place) {
            words >> entry.level >> entry.x >> name;
            entry.name = Name8(name);
        } else if (ok && entry.what != What::Wait && entry.what != What::Mute && entry.what != What::Unsaid &&
                   entry.what != What::Busy && entry.what != What::Open && entry.what != What::Late &&
                   entry.what != What::Shut) {
            words >> name;
            entry.name = Name8(name);
        }
        if (!ok || words.fail()) return sh::Result<LoadPlan>::fail("load plan, line " + std::to_string(number));
        plan.entries.push_back(entry);
    }
    return sh::Result<LoadPlan>::ok(std::move(plan));
}

bool LoadPlan::waits(s32 tick) const {
    return std::any_of(entries.begin(), entries.end(),
                       [&](const Entry& entry) { return entry.what == What::Wait && entry.tick == tick; });
}

bool LoadPlan::late(s32 tick) const {
    return std::any_of(entries.begin(), entries.end(),
                       [&](const Entry& entry) { return entry.what == What::Late && entry.tick == tick; });
}

bool LoadPlan::map_stays(s32 tick) const {
    return std::any_of(entries.begin(), entries.end(),
                       [&](const Entry& entry) { return entry.what == What::Shut && entry.tick > tick; });
}

bool LoadPlan::loads(s32 tick) const {
    return std::any_of(entries.begin(), entries.end(),
                       [&](const Entry& entry) { return entry.what == What::Busy && entry.tick == tick; });
}

bool LoadPlan::mute(s32 tick) const {
    bool closed = false, busy = false;
    for (const Entry& entry : entries) {
        closed = closed || entry.what == What::Mute;
        if (entry.what == What::Open && entry.tick <= tick) closed = false;
        busy = busy || (entry.what == What::Unsaid && entry.tick == tick);
    }
    return closed || busy;
}

u32 LoadPlan::bare(s32 tick) const {
    u32 emitters = 0;
    for (const Entry& entry : entries)
        if (entry.what == What::Bare && entry.tick == tick) emitters |= 1U << entry.x;
    return emitters;
}

std::vector<Name8> LoadPlan::unread(s32 tick) const {
    std::vector<Name8> items;
    for (const Entry& entry : entries)
        if (entry.what == What::Unread && entry.tick == tick) items.push_back(entry.name);
    return items;
}

}  // namespace blasto
