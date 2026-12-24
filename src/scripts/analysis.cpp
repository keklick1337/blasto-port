#include "scripts/analysis.h"

#include <algorithm>
#include <cctype>
#include <deque>

namespace blasto::scripts {
namespace {

enum : int {
    kStoreAndPush = 253,
    kAddStoreAndPush = 261,
    kCase = 420,
    kReserveLocals = 418,
    kPushResult = 419,
    kPushVariable = 366,
    kOnEventWhileRunning = 509,
    kRemoveTrigger = 599,
    kEndWith = 662,
    kWith = 663,
    kSpawn = 667,
    kSpawnSibling = 669,
    kSpawnSibling2 = 670,
    kGotoIfZero = 675,
    kCall = 679,
    kReturn = 683,
    kOnEvent = 684,
    kWait = 687,
    kGoto = 688,
    kLoad = 417,
};

bool is_push(int command) {
    switch (command) {
        case 253:
        case 261:
        case 292:
        case 293:
        case 318:
        case 319:
        case 320:
        case 321:
        case 322:
        case 323:
        case 346:
        case 349:
        case 350:
        case 351:
        case 352:
        case 353:
        case 354:
        case 355:
        case 360:
        case 361:
        case 366:
        case 419:
            return true;
        default:
            return false;
    }
}

bool writes(const Command& command, std::size_t index) {
    const Arg kind = command.arg(index);
    return kind == Arg::Out || kind == Arg::InOut || kind == Arg::VecOut;
}

class Analyser {
public:
    explicit Analyser(ItemInfo& info) : info_(info) {}

    // External: states in which code of other items enters COMMON.
    std::vector<std::pair<int, CodeState>> leaving;

    void enter(int pc, const CodeState& state) {
        if (pc >= kCommonCode && info_.common != &info_) {
            leaving.emplace_back(pc - kCommonCode, state);
            return;
        }
        if (pc >= kCommonCode) pc -= kCommonCode;
        if (pc < 0 || pc >= static_cast<int>(info_.code.size()) || !code(pc).instruction) {
            info_.notes.push_back("code is entered at " + std::to_string(pc) + ", where no instruction begins");
            return;
        }
        std::optional<CodeState>& known = code(pc).state;
        if (!known) {
            known = state;
            work_.push_back(pc);
            return;
        }
        CodeState merged = *known;
        merged.in_subroutine |= state.in_subroutine;
        merged.subject_is_owner &= state.subject_is_owner;
        if (merged.result != state.result) merged.result.reset();
        if (merged.subjects.size() != state.subjects.size()) {
            // The number of open `with` differs: only the present object is sure.
            info_.notes.push_back("open `with` blocks differ at " + std::to_string(pc));
            merged.subjects = {merged.subjects.back()};
            merged.subject_is_owner = false;
        } else if (merged.subjects.back() != state.subjects.back() && state.subjects.back() != Owner::Unknown) {
            if (merged.subjects.back() == Owner::Unknown) {
                merged.subjects.back() = state.subjects.back();
            } else {
                info_.notes.push_back("the subject at " + std::to_string(pc) + " has two types");
            }
        }
        if (merged.subjects != known->subjects || merged.result != known->result ||
            merged.in_subroutine != known->in_subroutine || merged.subject_is_owner != known->subject_is_owner) {
            known = merged;
            work_.push_back(pc);
        }
    }

    void run() {
        while (!work_.empty()) {
            const int pc = work_.front();
            work_.pop_front();
            step(pc);
        }
    }

private:
    CodeInfo& code(int pc) { return info_.code[static_cast<std::size_t>(pc)]; }

    void step(int pc) {
        const GpInstruction& in = *code(pc).instruction;
        CodeState state = *code(pc).state;
        const std::optional<int> result = state.result;
        if (sets_result(in)) state.result.reset();
        if (in.command == kLoad && in.args[0].type == GpArg::Type::Number) state.result = in.args[0].value;
        CodeState fresh{{state.subjects.back()}, true, false, {}};  // of a script on the same object
        switch (in.command) {
            case kWith:
                state.subjects.push_back(in.args.empty() ? Owner::Unknown
                                                         : owner_of_variable(in.args[0], state.subjects.back()));
                break;
            case kEndWith:
                if (state.subjects.size() > 1) {
                    state.subjects.pop_back();
                } else {
                    info_.notes.push_back("end_with without with at " + std::to_string(pc));
                    state.subjects = {Owner::Unknown};
                    state.subject_is_owner = false;
                }
                break;
            case kReturn:
                if (state.subjects.size() > 1) info_.notes.push_back("return inside of with at " + std::to_string(pc));
                return;
            case kGoto:
                if (in.args[0].type == GpArg::Type::Label) enter(in.args[0].value, state);
                return;
            case kGotoIfZero:
                if (!result || *result == 0) enter(in.args[0].value, state);
                if (result && *result == 0) return;
                break;
            case kCase:
                enter(in.args[1].value, state);
                break;
            case kCall: {
                CodeState callee{
                    {state.subjects.back()}, state.subject_is_owner && state.subjects.size() == 1, true, {}};
                enter(in.args[0].value, callee);
                break;
            }
            default:
                // Code that is started as a script: spawn, on_event and their relatives.
                if (in.command != kRemoveTrigger) {
                    for (const GpArg& arg : in.args) {
                        if (arg.type == GpArg::Type::Label) enter(arg.value, fresh);
                    }
                }
                break;
        }
        // A subroutine can bring anything back.
        if (in.command == kCall) state.result.reset();
        if (in.next < static_cast<int>(info_.code.size())) enter(in.next, state);
    }

    ItemInfo& info_;
    std::deque<int> work_;
};

// The accumulator's liveness, backwards until nothing changes.
void find_live_results(ItemInfo& info) {
    const auto before = [&](int pc) {
        const ItemInfo& where = pc >= kCommonCode ? *info.common : info;
        const CodeInfo* target = where.at(pc >= kCommonCode ? pc - kCommonCode : pc);
        return target != nullptr && target->result_live_before;
    };
    for (bool changed = true; changed;) {
        changed = false;
        for (std::size_t i = info.code.size(); i-- > 0;) {
            CodeInfo& code = info.code[i];
            if (!code.instruction || !code.state) continue;
            const GpInstruction& in = *code.instruction;
            bool after = false;
            switch (in.command) {
                case kReturn:
                    after = code.state->in_subroutine;  // the caller may read it
                    break;
                case kGoto:
                    after = in.args[0].type == GpArg::Type::Label && before(in.args[0].value);
                    break;
                case kGotoIfZero:
                    after = before(in.args[0].value) || before(in.next);
                    break;
                case kCase:
                    after = before(in.args[1].value) || before(in.next);
                    break;
                case kCall:
                    after = before(in.args[0].value);
                    break;
                default:
                    after = before(in.next);
                    break;
            }
            const Command* command = find_command(in.command);
            const bool keeps = command != nullptr && command->result == ResultKind::MayKeep;
            const bool live = uses_result(in.command) || (after && (keeps || !sets_result(in)));
            if (after != code.result_live_after || live != code.result_live_before) {
                code.result_live_after = after;
                code.result_live_before = live;
                changed = true;
            }
        }
    }
}

// Each name once in a script. Code that is only started is called by the name it gives itself.
void name_parts(ItemInfo& info) {
    constexpr int kSetScriptName = 686;
    for (const GpEntry& entry : info.item->entries) {
        std::set<std::string> used;
        for (auto it = info.part_names.lower_bound(entry.start);
             it != info.part_names.end() && it->first < entry.start + entry.size; ++it) {
            if (it->first == entry.start) continue;
            if (it->second == "task" || it->second == "sub" || it->second == "shared") {
                int pc = it->first;
                for (int i = 0; i < 6 && pc < entry.start + entry.size && info.at(pc)->instruction; ++i) {
                    const GpInstruction& in = *info.at(pc)->instruction;
                    if (in.command == kSetScriptName && !in.args.empty() && !in.args[0].text.empty()) {
                        std::string name;
                        for (char c : in.args[0].text)
                            name += std::isalnum(static_cast<unsigned char>(c)) != 0
                                        ? static_cast<char>(std::tolower(static_cast<unsigned char>(c)))
                                        : '_';
                        if (std::isdigit(static_cast<unsigned char>(name[0])) != 0) name = "_" + name;
                        it->second = name;
                        break;
                    }
                    pc = in.next;
                }
            }
            std::string name = it->second;
            for (std::string_view word :
                 {"and", "break", "do", "else",   "end",    "false", "for",  "goto",  "if",    "in",      "local",
                  "nil", "not",   "or", "repeat", "return", "then",  "true", "until", "while", "function"}) {
                if (name == word) it->second = name += "_";
            }
            for (int n = 2; !used.insert(name).second; ++n)
                name = it->second + (it->second.ends_with("_") ? "" : "_") + std::to_string(n);
            it->second = name;
        }
    }
}

void find_entry_points(std::vector<ItemInfo>& infos) {
    for (ItemInfo& info : infos) {
        // `name`: of the code that begins there; empty where a script only goes on.
        const auto add = [&](int pc, const std::string& why, const std::string& name) {
            ItemInfo& where = pc >= kCommonCode ? const_cast<ItemInfo&>(*info.common) : info;
            if (!name.empty()) {
                std::string& part = where.part_names[pc >= kCommonCode ? pc - kCommonCode : pc];
                if (part.empty() || (part == "task" && name != "sub")) part = name;
            }
            std::string& text = where.entry_points[pc >= kCommonCode ? pc - kCommonCode : pc];
            if (text.empty()) {
                text = why;
            } else if (text.find(why) == std::string::npos && text.size() < 60) {
                text += ", " + why;
            }
        };
        for (const CodeInfo& code : info.code) {
            if (!code.instruction || !code.state) continue;
            const GpInstruction& in = *code.instruction;
            const GpEntry* own = info.entry_at(in.pc);
            const auto jump = [&](int target) {
                const GpEntry* other = target >= kCommonCode ? nullptr : info.entry_at(target);
                if (other != own) add(target, "from " + (own != nullptr ? own->name : std::string("?")), "shared");
            };
            const Command* command = find_command(in.command);
            if (in.command == kGoto || in.command == kGotoIfZero) {
                if (in.args[0].type == GpArg::Type::Label) jump(in.args[0].value);
            } else if (in.command == kCase) {
                jump(in.args[1].value);
            } else if (in.command == kCall) {
                add(in.args[0].value, "subroutine", "sub");
                add(in.next, "back from the subroutine", "");
            } else if (in.command == kWait) {
                add(in.next, "after the wait", "");
            } else if (command != nullptr && command->flow == Flow::Wait) {
                add(in.pc, "waits", "");
            } else if (in.command != kRemoveTrigger) {
                for (std::size_t i = 0; i < in.args.size(); ++i) {
                    if (in.args[i].type != GpArg::Type::Label) continue;
                    std::string why = "started", part = "task";
                    if ((in.command == kOnEvent || in.command == kOnEventWhileRunning) && in.args.size() > 1 &&
                        in.args[1].type == GpArg::Type::Number) {
                        const std::string_view name = event_name(in.args[1].value);
                        const std::string shown = name.empty() ? std::to_string(in.args[1].value) : std::string(name);
                        why = "event " + shown;
                        part = (name.empty() ? "on_event_" : "on_") + shown;
                    }
                    add(in.args[i].value, why, part);
                }
            }
            // The end of a script that runs into the next one.
            if (own != nullptr && in.next == own->start + own->size && in.command != kReturn && in.command != kGoto &&
                in.command != kCall && in.command != kWait) {
                add(in.next, "from " + own->name, "shared");
            }
        }
    }
    for (ItemInfo& info : infos) name_parts(info);
}

struct WrittenArguments {
    std::map<std::pair<const ItemInfo*, int>, int> depth;  // of the value stack before the instruction
    std::uint32_t written = 0;
};

void follow(const ItemInfo& info, int pc, int depth, int count, WrittenArguments& out) {
    constexpr std::uint32_t kAll = 0xFFFFFFFFu;
    const ItemInfo* where = &info;
    while (out.written != kAll) {
        if (pc >= kCommonCode) {
            where = where->common;
            pc -= kCommonCode;
        }
        const CodeInfo* code = where->at(pc);
        if (code == nullptr || !code->instruction) return;
        const auto [it, added] = out.depth.emplace(std::pair(where, pc), depth);
        if (!added) {
            if (it->second != depth) out.written = kAll;
            return;
        }
        const GpInstruction& in = *code->instruction;
        const Command* command = find_command(in.command);
        for (std::size_t i = 0; i < in.args.size(); ++i) {
            const GpArg& arg = in.args[i];
            if (!arg.is_variable() || arg.value >= 0) continue;
            const int slot = depth + arg.value;
            // An argument that is passed on by reference may be written there.
            const bool passed_on = in.command == kPushVariable;
            if ((passed_on || (command != nullptr && writes(*command, i))) && slot < count) {
                if (slot < 0) {
                    out.written = kAll;
                } else {
                    out.written |= 1u << std::min(slot, 31);
                }
            }
        }
        if (in.command == kReturn) return;
        if (is_push(in.command)) ++depth;
        if (in.command == kReserveLocals && in.args[0].type == GpArg::Type::Number)
            depth = std::max(depth, in.args[0].value);
        depth -= in.pops;  // a call: dropped by the return
        if (in.command == kGoto) {
            if (in.args[0].type != GpArg::Type::Label) return;
            pc = in.args[0].value;
            continue;
        }
        if (in.command == kGotoIfZero) follow(*where, in.args[0].value, depth, count, out);
        if (in.command == kCase) follow(*where, in.args[1].value, depth, count, out);
        pc = in.next;
    }
}

}  // namespace

const GpEntry* ItemInfo::entry_at(int pc) const {
    for (const GpEntry& entry : item->entries) {
        if (pc >= entry.start && pc < entry.start + entry.size) return &entry;
    }
    return nullptr;
}

Owner owner_of_variable(const GpArg& arg, Owner subject) {
    if (!arg.is_variable() || arg.value < 0) return Owner::Unknown;
    const int low = (arg.value & 0xFFFF) + 0x10;
    const int high = arg.value >> 16;
    const FieldName* field = find_field_name(subject, low);
    if (field == nullptr) return Owner::Unknown;
    if (high == 0) return field->points_to;
    const FieldName* second = find_field_name(field->points_to, high + 0x10);
    return second != nullptr ? second->points_to : Owner::Unknown;
}

bool uses_result(int command) {
    if (command == kCase || command == kGotoIfZero || command == kPushResult || command == 421) return true;
    if (command == kLoad || command == kPushVariable || command == kReserveLocals || command == 407 || command == 408) {
        return false;
    }
    // The operators and assignments of the original's table lie together.
    return (command >= 253 && command <= 304) || (command >= 318 && command <= 416);
}

bool sets_result(const GpInstruction& in) {
    if (in.command == kReturn) return !in.args.empty();
    const Command* command = find_command(in.command);
    return command != nullptr && command->result != ResultKind::None;
}

std::uint32_t written_arguments(const ItemInfo& info, int target, int count) {
    WrittenArguments out;
    follow(info, target, count, count, out);
    return out.written;
}

sh::Result<std::vector<ItemInfo>> analyse(const std::vector<GpItem>& items) {
    using R = sh::Result<std::vector<ItemInfo>>;
    std::vector<ItemInfo> infos(items.size());
    ItemInfo* common = nullptr;
    for (std::size_t i = 0; i < items.size(); ++i) {
        ItemInfo& info = infos[i];
        info.item = &items[i];
        info.code.resize(items[i].code.size());
        for (const GpEntry& entry : items[i].entries) {
            for (int pc = entry.start; pc < entry.start + entry.size;) {
                auto instruction = decode(items[i].code, pc);
                if (!instruction) return R::fail("item " + items[i].name + ": " + instruction.error());
                if (find_command(instruction.value().command) == nullptr) {
                    return R::fail("item " + items[i].name + ": unknown command " +
                                   std::to_string(instruction.value().command) + " at " + std::to_string(pc));
                }
                const int next = instruction.value().next;
                info.code[static_cast<std::size_t>(pc)].instruction = std::move(instruction.value());
                pc = next;
            }
        }
        if (items[i].name == "COMMON") common = &info;
    }
    if (common == nullptr) return R::fail("the module has no item COMMON");
    for (ItemInfo& info : infos) info.common = common;

    std::vector<std::pair<int, CodeState>> entering;
    const auto analyse_item = [&](ItemInfo& info) {
        Analyser analyser(info);
        for (const GpEntry& entry : info.item->entries) {
            if (entry.size != 0) analyser.enter(entry.start, {{owner_from_kind(entry.kind)}, true, false, {}});
        }
        analyser.run();
        if (&info == common) {
            for (const auto& [pc, state] : entering) analyser.enter(pc, state);
            analyser.run();
        }
        entering.insert(entering.end(), analyser.leaving.begin(), analyser.leaving.end());
    };
    for (ItemInfo& info : infos) {
        if (&info != common) analyse_item(info);
    }
    analyse_item(*common);
    find_live_results(*common);
    for (ItemInfo& info : infos) {
        if (&info != common) find_live_results(info);
    }
    find_entry_points(infos);
    return R::ok(std::move(infos));
}

}  // namespace blasto::scripts
