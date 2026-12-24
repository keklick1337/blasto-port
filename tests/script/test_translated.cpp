// The disc's scripts, translated, against the reference interpreter: both run the same script on equal objects, with
// commands that answer the same made-up values, and are compared after every frame.

#include "disc_data.h"
#include "game/state/fields.h"
#include "reference.h"
#include "scripts/analysis.h"
#include "scripts/translate.h"
#include "sh_test.h"
#include "test_world.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>

using namespace blasto;
using namespace blasto::test;

namespace {

namespace fs = std::filesystem;
using Bytes = std::vector<std::uint8_t>;

const std::map<std::string, Bytes>& disc_modules() {
    static const std::map<std::string, Bytes> modules = [] {
        std::map<std::string, Bytes> out;
        const char* given = std::getenv("BL_SCRIPT_MODULES");  // or raw/MODULES of an import
        const fs::path directory = given != nullptr ? fs::path(given) : test::disc_files(BL_WORK_DIR) / "MODULES";
        std::error_code error;
        for (const auto& file : fs::directory_iterator(directory, error)) {
            if (file.path().extension() != ".GP") continue;
            std::ifstream in(file.path(), std::ios::binary);
            out[file.path().stem().string()] = Bytes(std::istreambuf_iterator<char>(in), {});
        }
        return out;
    }();
    if (modules.empty()) SH_SKIP("no files of the disc (BLASTO_DATA made with --raw)");
    return modules;
}

using Modules = std::map<std::string, Bytes>;

std::vector<scripts::LuaFile> translate(const Modules& disc) {
    std::map<std::string, std::span<const std::uint8_t>> modules;
    for (const auto& [name, bytes] : disc) modules.emplace(name, bytes);
    auto files = scripts::translate_modules(modules);
    if (!files) {
        std::printf("%s\n", files.error().c_str());
        return {};
    }
    return std::move(files.value());
}

// What the game runs: gamedata/scripts of the repository.
Files repository_files() {
    Files files;
    const fs::path root = BL_GAMEDATA;
    for (const auto& file : fs::recursive_directory_iterator(root / "scripts")) {
        if (!file.is_regular_file()) continue;
        std::ifstream in(file.path(), std::ios::binary);
        files.texts[file.path().lexically_relative(root).generic_string()] =
            std::string(std::istreambuf_iterator<char>(in), {});
    }
    return files;
}

Files as_files(const std::vector<scripts::LuaFile>& translated) {
    Files files;
    for (const scripts::LuaFile& file : translated) files.texts["scripts/" + file.path] = file.text;
    return files;
}

u64 mix(u64 a, u64 b) {
    u64 x = (a ^ (b + 0x9E3779B97F4A7C15u + (a << 6) + (a >> 2))) * 0xBF58476D1CE4E5B9u;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBu;
    return x ^ (x >> 31);
}

s32 text_value(std::string_view text) {
    u64 hash = 1;
    for (char c : text) hash = mix(hash, static_cast<u8>(c));
    return static_cast<s32>(hash);
}

// The numbers both sides see: made from the seed, the number of the call and the name of the command.
struct Oracle {
    u64 seed = 0;
    std::vector<s32> pool;

    s32 number(u64 key) const {
        const u64 x = mix(seed, key);
        const u32 low = static_cast<u32>(x >> 8);
        switch (x & 7) {
            case 0:
                return static_cast<s32>(low % 7) - 3;
            case 1:
                return static_cast<s16>(low);
            case 2:
                return (x >> 40) % 4 == 0 ? static_cast<s32>(low) : static_cast<s32>(low % 2);
            default:
                return pool[low % pool.size()] + ((x >> 40) % 4 == 0 ? static_cast<s32>((x >> 44) % 3) - 1 : 0);
        }
    }
    struct Answer {
        u64 key;
        bool waits, has_result;
    };
    Answer answer(int call, std::string_view name) const {
        const u64 key = mix(mix(static_cast<u64>(call), static_cast<u32>(text_value(name))), 77);
        return {key, mix(seed, key ^ 1) % 3 == 0, mix(seed, key ^ 2) % 4 != 0};
    }
    bool has_outs(const Answer& a) const { return mix(seed, a.key ^ 100) % 5 != 0; }  // all of them or none
    s32 out(const Answer& a, int i, int step) const { return number(a.key ^ static_cast<u64>(1000 + i * 4 + step)); }
};

struct TraceCall {
    std::string_view name;
    s32 subject = 0;
    std::vector<s32> args;
    bool operator==(const TraceCall&) const = default;
};

std::string describe(const TraceCall& call) {
    std::string text = std::string(call.name) + " on " + std::to_string(call.subject) + " (";
    for (s32 value : call.args) text += std::to_string(value) + " ";
    return text + ")";
}

// The world with the translated scripts, and the same objects for the reference.
class Twins {
public:
    explicit Twins(const Files& files) : world(files.source()) {
        ScriptSystem& system = world.scripts();
        system.on_command = [this](const Call& call) { record(call); };
        for (const CommandInfo& info : command_infos()) {
            if (info.scope == CommandScope::Inline || info.name == "wait") continue;
            system.commands().bind(info.name, CommandFunction([this](Call& call) { answer(call); }));
        }
        for (s32 i = 1; i <= system.library().item_count(); ++i) system.mutable_library().item(i).loaded = 1;

        for (int i = 0; i < 4; ++i) add(world.create_actor().self);
        add(world.create_level(3).self);
        add(world.find_or_create_group("GROUP", 1).self);
        add(world.create_model("MODEL").self);
        for (int i = 0; i < 2; ++i)
            add(world.create_tagged_object(world.level(world.first_level()), nullptr, i, i).self);
        add(world.game().self);
        world.player(0).connected = 1;

        reference.on_command = [this](const scripts::GpInstruction& in, std::vector<ReferenceArg>& args) {
            return reference_command(in, args);
        };
        reference.find_script = [this](const std::string& name, ReferenceItem& item, int& entry) {
            const auto found = world.scripts().library().find_script(Name8(name));
            if (!found) return false;
            item = items.at(found.item);
            entry = found.entry;
            return true;
        };
    }

    struct Object {
        EntityRef ref;
        StructId type;
    };

    void add(EntityRef ref) { objects.push_back({ref, world.record(ref).type}); }

    static scripts::Owner owner_of(StructId type) {
        switch (type) {
            case StructId::Actor:
                return scripts::Owner::Actor;
            case StructId::LevelInstance:
                return scripts::Owner::Level;
            case StructId::Group:
                return scripts::Owner::Group;
            case StructId::Model:
                return scripts::Owner::Model;
            case StructId::TaggedObject:
                return scripts::Owner::Tagged;
            default:
                return scripts::Owner::Game;
        }
    }

    EntityRef object_of(scripts::Owner type, u64 choice) const {
        std::vector<EntityRef> fitting;
        for (const Object& object : objects) {
            if (owner_of(object.type) == type) fitting.push_back(object.ref);
        }
        return fitting.empty() ? EntityRef{} : fitting[choice % fitting.size()];
    }

    static bool usable(const FieldInfo& field) {
        return field.original_offset >= 0 && field.type != FieldType::Name && field.type != FieldType::SafePosition &&
               field.name != "first_script" && field.name != "first_trigger" && field.name != "first_message";
    }
    static int size_of(FieldType type) {
        if (type == FieldType::S8 || type == FieldType::U8) return 1;
        return type == FieldType::S16 || type == FieldType::U16 ? 2 : 4;
    }

    // f(object, record, field) for all numbers the original has too.
    template <class F>
    void each_field(F&& f) {
        for (const Object& object : objects) {
            for (const FieldInfo& field : fields_of(object.type)) {
                if (usable(field)) f(object, world.record(object.ref).data, field);
            }
            if (object.type != StructId::GameState) continue;
            for (const FieldInfo& field : fields_of(StructId::PlayerState)) {
                if (usable(field)) f(object, static_cast<void*>(&world.player(0)), field);
            }
        }
    }

    void fill() {
        reference.objects.clear();
        for (const Object& object : objects) {
            ReferenceObject& bytes = reference.objects[object.ref.id];
            bytes.bytes.assign(0x800, 0);
            bytes.known.assign(0x800, 0);
            const int pointer = object.type == StructId::Actor           ? 0x68
                                : object.type == StructId::LevelInstance ? 0x1C
                                : object.type == StructId::Group         ? 0x5C
                                : object.type == StructId::TaggedObject  ? 0x7C
                                                                         : -1;
            for (int i = 0; pointer >= 0 && i < 4; ++i) {
                bytes.bytes[static_cast<std::size_t>(pointer + i)] =
                    static_cast<u8>(static_cast<u32>(world.game().self.id) >> (8 * i));
                bytes.known[static_cast<std::size_t>(pointer + i)] = 2;
            }
        }
        u64 number = 1u << 20;
        each_field([&](const Object& object, void* record, const FieldInfo& field) {
            ++number;
            s32 value = oracle.number(number);
            if (field.type == FieldType::Ref) {
                const scripts::FieldName* name = scripts::find_field_name(owner_of(object.type), field.original_offset);
                const u64 choice = mix(oracle.seed, number ^ 5);
                value = name != nullptr && choice % 5 != 0 ? object_of(name->points_to, choice >> 8).id : 0;
            }
            write_field(record, field, value);
            ReferenceObject& bytes = reference.objects[object.ref.id];
            const int size = size_of(field.type);
            for (int i = 0; i < size; ++i) bytes.known[static_cast<std::size_t>(field.original_offset + i)] = 1;
            bytes.write(field.original_offset, size, read_field(record, field));
        });
    }

    // Starts the same code on both sides.
    void start(EntityRef owner, s32 item, int entry, s32 pc, u64 seed) {
        started_item = item;
        ScriptSystem& system = world.scripts();
        for (const Object& object : objects) system.remove_object(object.ref);
        oracle.seed = seed;
        fill();
        calls = reference_calls = 0;
        trace.clear();
        reference_trace.clear();
        reference.calls.clear();
        reference.values.clear();
        reference.undefined = false;
        reference.code = items.at(item);
        reference.entry = entry;
        reference.pc = pc;
        reference.owner = owner.id;
        reference.subject = reference.result = reference.flags = reference.wait_frames = 0;
        const s32 start = system.library().item(item).entries[static_cast<std::size_t>(entry)].start;
        script = system.create_script(owner, item, entry, pc < kCommonCode ? pc - start : pc, 0);
        for (u64 i = 0; i < mix(seed, 3) % 7; ++i) {
            const s32 value = oracle.number(500 + i);
            system.push_argument(script, value);
            reference.values.push_back({value, {}});
        }
    }

    enum class Outcome { Waits, Ended, Endless, Differs };

    Outcome frame(std::string& what) {
        if (!reference.run(20000) || (ignore_undefined && reference.undefined)) return Outcome::Endless;
        ScriptSystem& system = world.scripts();
        system.run();
        for (std::size_t i = 0; i < std::max(trace.size(), reference_trace.size()); ++i) {
            const TraceCall none{"nothing", 0, {}};
            const TraceCall& a = i < trace.size() ? trace[i] : none;
            const TraceCall& b = i < reference_trace.size() ? reference_trace[i] : none;
            if (a != b) {
                what = "call " + std::to_string(i) + ": " + describe(a) + " instead of " + describe(b);
                return Outcome::Differs;
            }
        }
        trace.clear();
        reference_trace.clear();
        each_field([&](const Object& object, const void* record, const FieldInfo& field) {
            const int size = size_of(field.type);
            const ReferenceObject& bytes = reference.objects[object.ref.id];
            s32 expected = bytes.read(field.original_offset, size);
            const s32 value = read_field(record, field);
            if (size == 2) expected = field.type == FieldType::U16 ? static_cast<u16>(expected) : expected;
            if (field.type == FieldType::S8) expected = static_cast<s8>(expected);
            if (value != expected && what.empty()) {
                what = std::string(struct_name(field.owner)) + "." + std::string(field.name) + " = " +
                       std::to_string(value) + " instead of " + std::to_string(expected);
            }
        });
        if (!what.empty()) return Outcome::Differs;

        ScriptInstance* running = system.scripts().find(script);
        const bool ended = (reference.flags & 1) != 0;
        if ((running == nullptr) != ended) {
            what = ended ? "did not end" : "ended";
            return Outcome::Differs;
        }
        if (ended) return Outcome::Ended;
        std::vector<s32> values;
        for (const StackValue& value : running->values) values.push_back(value.value);
        std::vector<s32> expected;
        for (std::size_t i = 0; i < reference.values_after_wait(); ++i) expected.push_back(reference.values[i].value);
        const auto list = [](const std::vector<s32>& numbers) {
            std::string text;
            for (s32 number : numbers) text += std::to_string(number) + " ";
            return text;
        };
        const auto place = [&](s32 pc) {
            return items.at(started_item).item->name == "COMMON" ? pc & ~scripts::kCommonCode : pc;
        };
        if (place(running->pc) != place(reference.pc_after_wait())) {
            what = "pc " + std::to_string(running->pc) + " instead of " + std::to_string(reference.pc_after_wait());
        } else if (values != expected) {
            what = "stack " + list(values) + "instead of " + list(expected);
        } else if (running->calls != reference.calls) {
            what = "operands " + list(running->calls) + "instead of " + list(reference.calls);
        } else if (running->subject.id != reference.subject) {
            what = "subject";
        } else if ((reference.flags & 4) != 0 && running->wait_frames != reference.wait_frames) {
            what = "wait " + std::to_string(running->wait_frames);
        }
        if (!what.empty()) return Outcome::Differs;
        if ((reference.flags & 4) != 0) running->wait_frames = 1, reference.wait_frames = 1;  // not wait it out
        return Outcome::Waits;
    }

    World world;
    Reference reference;
    Oracle oracle;
    std::map<s32, ReferenceItem> items;  // by number in the library
    s32 script = 0;
    s32 started_item = 0;
    bool ignore_undefined = false;

private:
    // A script in COMMON names its own places in either of two ways: from its beginning, or as code in COMMON.
    s32 one_form(s32 address) const {
        if (address < scripts::kCommonCode || reference.code.item->name != "COMMON") return address;
        const scripts::GpEntry& own = reference.code.item->entries[static_cast<std::size_t>(reference.entry)];
        const s32 at = address - scripts::kCommonCode - own.start;
        return at >= 0 && at < own.size ? at : address;
    }

    void record(const Call& call) {
        if (call.info.name == "wait") return;
        TraceCall entry{call.info.name, call.subject.id, {}};
        for (int i = 0; i < call.count(); ++i) {
            const ArgKind kind = call.info.arg_kind(i);
            if (kind == ArgKind::Out || kind == ArgKind::VecOut) continue;
            if (kind == ArgKind::Vec) {
                entry.args.insert(entry.args.end(), {call.vec(i).x, call.vec(i).y, call.vec(i).z});
            } else if (call.is_text(i) && kind != ArgKind::Id4) {
                entry.args.push_back(text_value(call.text(i)));
            } else {
                entry.args.push_back(kind == ArgKind::Label ? one_form(world.scripts().label_offset(call, i))
                                                            : call.arg(i));
            }
        }
        trace.push_back(std::move(entry));
        ++calls;
    }

    void answer(Call& call) {
        const Oracle::Answer answer = oracle.answer(calls, call.info.name);
        if (call.info.flow == CommandFlow::Wait && answer.waits) call.wait();
        if (call.info.result == CommandResult::Always || answer.has_result) call.result(oracle.out(answer, 50, 0));
        for (int i = 0; i < kMaxCommandArgs; ++i) {
            const ArgKind kind = call.info.arg_kind(i);
            if (!oracle.has_outs(answer)) break;
            if (kind == ArgKind::Out || kind == ArgKind::InOut) call.out(i, oracle.out(answer, i, 0));
            if (kind == ArgKind::VecOut) {
                call.out(i, Vec3i{oracle.out(answer, i, 0), oracle.out(answer, i, 1), oracle.out(answer, i, 2)});
            }
        }
    }

    bool reference_command(const scripts::GpInstruction& in, std::vector<ReferenceArg>& args) {
        const CommandInfo* info = find_command(in.command);
        if (info == nullptr) return false;
        const bool on_object = info->scope == CommandScope::Object;
        TraceCall entry{info->name, on_object ? reference.current() : 0, {}};
        const s32 start = reference.code.item->entries[static_cast<std::size_t>(reference.entry)].start;
        const auto step = [](Place place, int number) {
            place.at += place.kind == Place::Kind::Field ? number * place.size : number;
            return place;
        };
        for (std::size_t i = 0; i < args.size(); ++i) {
            const ArgKind kind = info->arg_kind(static_cast<int>(i));
            const ReferenceArg& arg = args[i];
            if (kind == ArgKind::Out || kind == ArgKind::VecOut) continue;
            if (kind == ArgKind::Vec) {
                for (int k = 0; k < 3; ++k) entry.args.push_back(reference.load(step(arg.place, k)));
            } else if (arg.source->type == scripts::GpArg::Type::Name ||
                       arg.source->type == scripts::GpArg::Type::Text) {
                entry.args.push_back(text_value(arg.source->text));
            } else if (arg.source->type == scripts::GpArg::Type::Label) {
                entry.args.push_back(one_form(arg.value < scripts::kCommonCode ? arg.value - start : arg.value));
            } else {
                entry.args.push_back(arg.value);
            }
        }
        reference_trace.push_back(std::move(entry));
        ++reference_calls;

        const bool exists = !on_object || reference.objects.count(reference.current()) != 0;
        const Oracle::Answer answer = oracle.answer(reference_calls, info->name);
        if (info->result == CommandResult::Always) {
            reference.result = exists ? oracle.out(answer, 50, 0) : 0;
        } else if (info->result == CommandResult::MayKeep && exists && answer.has_result) {
            reference.result = oracle.out(answer, 50, 0);
        }
        for (std::size_t i = 0; exists && i < args.size(); ++i) {
            const ArgKind kind = info->arg_kind(static_cast<int>(i));
            const int number = static_cast<int>(i);
            if (!oracle.has_outs(answer)) break;
            if (kind == ArgKind::Out || kind == ArgKind::InOut) {
                reference.store(args[i].place, oracle.out(answer, number, 0));
            }
            for (int k = 0; kind == ArgKind::VecOut && k < 3; ++k) {
                reference.store(step(args[i].place, k), oracle.out(answer, number, k));
            }
        }
        return info->flow == CommandFlow::Wait && exists && answer.waits;
    }

    std::vector<Object> objects;
    std::vector<TraceCall> trace, reference_trace;
    int calls = 0;
    int reference_calls = 0;
};

// Where the interpreter can begin in an item: its scripts, and what they start and hang on events.
struct Start {
    int entry;
    s32 pc;
    scripts::Owner owner;
};

std::vector<Start> starts_of(const scripts::ItemInfo& info) {
    std::map<s32, Start> starts;
    const auto entry_at = [&](int pc) {
        const scripts::GpEntry* entry = info.entry_at(pc);
        return entry == nullptr ? 0 : static_cast<int>(entry - info.item->entries.data());
    };
    for (std::size_t i = 0; i < info.item->entries.size(); ++i) {
        const scripts::GpEntry& entry = info.item->entries[i];
        if (entry.size == 0) continue;
        starts[entry.start] = {static_cast<int>(i), entry.start, scripts::owner_from_kind(entry.kind)};
    }
    for (const auto& [pc, why] : info.entry_points) {
        if (why.find("started") == std::string::npos && why.find("event") == std::string::npos) continue;
        const scripts::CodeInfo* code = info.at(pc);
        if (code == nullptr || !code->state) continue;
        starts.emplace(pc, Start{entry_at(pc), pc, code->state->subjects.back()});
    }
    // Code of COMMON that this item starts.
    for (const scripts::CodeInfo& code : info.code) {
        if (!code.instruction || !code.state) continue;
        const int command = code.instruction->command;
        if (command == 420 || command == 675 || command == 679 || command == 688) continue;
        for (const scripts::GpArg& arg : code.instruction->args) {
            if (arg.type != scripts::GpArg::Type::Label || arg.value < scripts::kCommonCode) continue;
            const scripts::CodeInfo* target = info.common->at(arg.value - scripts::kCommonCode);
            if (target == nullptr || !target->state) continue;
            starts.emplace(arg.value, Start{entry_at(code.instruction->pc), arg.value, target->state->subjects.back()});
        }
    }
    std::vector<Start> list;
    for (const auto& [pc, start] : starts) list.push_back(start);
    return list;
}

struct Comparison {
    int runs = 0, endless = 0, differ = 0;
    long frames = 0;
    std::size_t executed = 0, reachable = 0;
};

void print(const Comparison& out) {
    std::printf("%d runs, %ld frames, %d without an end, %d differ; %zu of %zu instructions ran\n", out.runs,
                out.frames, out.endless, out.differ, out.executed, out.reachable);
}

// Every start of every item, `seeds` times each. `only`: items whose name contains it.
Comparison compare(const Modules& disc, const Files& files, u64 seeds, const char* only = nullptr,
                   bool ignore_undefined = false) {
    Comparison out;
    Twins twins(files);
    twins.ignore_undefined = ignore_undefined;
    const ScriptLibrary& library = twins.world.scripts().library();

    std::map<std::string, std::vector<scripts::GpItem>> modules;
    std::map<std::string, std::vector<scripts::ItemInfo>> infos;
    for (const auto& [name, bytes] : disc) {
        auto items = scripts::read_gp_module(bytes);
        SH_CHECK(items);
        const auto& kept = modules.emplace(name, std::move(items.value())).first->second;
        auto analysed = scripts::analyse(kept);
        SH_CHECK(analysed);
        infos.emplace(name, std::move(analysed.value()));
        std::string lower = name;
        for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        s32 module = library.find_module(name);
        if (module == 0) module = library.find_module(lower);
        SH_CHECK(module != 0);
        for (const scripts::ItemInfo& info : infos.at(name)) {
            const s32 number = library.find_item(module, Name8(info.item->name));
            SH_CHECK(number != 0);
            twins.items[number] = {info.item, info.common->item, number};
        }
    }

    for (const auto& [number, item] : twins.items) {
        const std::string& module = library.module(library.item(number).module).name;
        const std::string name = module + "/" + item.item->name;
        if (only != nullptr && name.find(only) == std::string::npos) continue;
        const scripts::ItemInfo* info = nullptr;
        for (const auto& [module_name, list] : infos) {
            for (const scripts::ItemInfo& candidate : list) {
                if (candidate.item == item.item) info = &candidate;
            }
        }
        twins.reference.executed.clear();
        // Numbers the code compares with are the interesting ones.
        std::vector<s32> pool = {0, 1, -1};
        std::map<s32, bool> seen;
        for (const scripts::CodeInfo& code : info->code) {
            if (!code.instruction) continue;
            for (const scripts::GpArg& arg : code.instruction->args) {
                if (arg.type == scripts::GpArg::Type::Number && !std::exchange(seen[arg.value], true)) {
                    pool.push_back(arg.value);
                }
            }
        }
        for (u64 i = 0; i < pool.size() / 4 + 1; ++i) {
            pool.push_back(twins.object_of(scripts::Owner::Actor, i).id);
        }
        twins.oracle.pool = pool;

        std::map<s32, int> shown;
        for (const Start& start : starts_of(*info)) {
            // Runs on into the script behind it, which is for groups: `object_c` is at another place there. Nothing
            // comes of it in the game, where the actor has no object_a.
            if (name == "BUZZ/COMMON" && start.pc == 125) continue;
            for (u64 seed = 1; seed <= seeds; ++seed) {
                const EntityRef owner = twins.object_of(start.owner, seed);
                if (!owner) continue;
                twins.start(owner, number, start.entry, start.pc, mix(seed, static_cast<u64>(start.pc)));
                ++out.runs;
                for (int frame = 0; frame < (seed == 1 ? 300 : 40); ++frame) {  // some count down for seconds
                    ++out.frames;
                    std::string what;
                    const auto outcome = twins.frame(what);
                    if (outcome == Twins::Outcome::Waits) continue;
                    if (outcome == Twins::Outcome::Endless) ++out.endless;
                    if (outcome == Twins::Outcome::Differs) {
                        ++out.differ;
                        if (shown[start.pc]++ == 0 && out.differ < 200) {
                            std::printf("%s %s from %d, seed %d, frame %d: %s\n", name.c_str(),
                                        item.item->entries[static_cast<std::size_t>(start.entry)].name.c_str(),
                                        start.pc, static_cast<int>(seed), frame, what.c_str());
                        }
                    }
                    break;
                }
            }
        }
        for (std::size_t pc = 0; pc < info->code.size(); ++pc) {
            if (!info->code[pc].instruction || !info->code[pc].state) continue;
            ++out.reachable;
            out.executed += twins.reference.executed.count(static_cast<s32>(pc));
        }
    }
    return out;
}

// --- Made-up modules

// Writes code words, and jumps by the number of the instruction they go to.
class Assembler {
public:
    struct Arg {
        int type;  // 1 number, 2 variable of 16 bits, 3 of 32 bits, 4 label: number of an instruction
        std::int32_t value;
    };
    struct Instruction {
        int command;
        std::vector<Arg> args;
        int pops = 0;
    };

    std::vector<Instruction> code;

    void add(int command, std::vector<Arg> args = {}, int pops = 0) {
        code.push_back({command, std::move(args), pops});
    }

    std::vector<std::int32_t> words(std::vector<int>& addresses) const {
        addresses.clear();
        int at = 0;
        for (const Instruction& in : code) {
            addresses.push_back(at);
            const int count = static_cast<int>(in.args.size());
            at += 1 + (count > 2 ? (count - 3) / 8 + 1 : 0) + count;
        }
        addresses.push_back(at);
        std::vector<std::int32_t> out;
        for (const Instruction& in : code) {
            const std::size_t count = in.args.size();
            u32 op = static_cast<u32>(in.command) | static_cast<u32>(count) << 22 | static_cast<u32>(in.pops) << 27;
            for (std::size_t i = 0; i < count && i < 2; ++i) op |= static_cast<u32>(in.args[i].type) << (14 + 4 * i);
            out.push_back(static_cast<std::int32_t>(op));
            for (std::size_t i = 2; i < count; i += 8) {
                u32 types = 0;
                for (std::size_t k = i; k < count && k < i + 8; ++k) {
                    types |= static_cast<u32>(in.args[k].type) << (4 * (k - i));
                }
                out.push_back(static_cast<std::int32_t>(types));
            }
            for (const Arg& arg : in.args) {
                const int here = static_cast<int>(out.size());
                out.push_back(arg.type == 4 ? (addresses[static_cast<std::size_t>(arg.value)] - here) * 65536
                                            : arg.value);
            }
        }
        return out;
    }
};

Bytes module_file(const std::vector<std::int32_t>& code, const std::vector<scripts::GpEntry>& entries) {
    const std::size_t item = 0x40;
    const std::size_t code_offset = entries.size() * 20;
    Bytes file(item + code_offset + code.size() * 4, 0);
    const auto put = [&](std::size_t at, u32 value, int size) {
        for (int i = 0; i < size; ++i) file[at + static_cast<std::size_t>(i)] = static_cast<u8>(value >> (8 * i));
    };
    const auto put_name = [&](std::size_t at, std::string_view name) {
        for (std::size_t i = 0; i < name.size(); ++i) file[at + i] = static_cast<u8>(name[i]);
    };
    put(12, 1, 4);
    put(0x20, static_cast<u32>(item), 4);
    put_name(0x28, "COMMON");
    put(0x30, static_cast<u32>(code_offset), 4);
    put(0x34, static_cast<u32>(code.size() * 4), 4);
    put(0x38, static_cast<u32>(entries.size()), 4);
    for (std::size_t i = 0; i < entries.size(); ++i) {
        put_name(item + i * 20, entries[i].name);
        put_name(item + i * 20 + 8, entries[i].kind);
        put(item + i * 20 + 16, static_cast<u32>(entries[i].start), 2);
        put(item + i * 20 + 18, static_cast<u32>(entries[i].size), 2);
    }
    for (std::size_t i = 0; i < code.size(); ++i) put(item + code_offset + i * 4, static_cast<u32>(code[i]), 4);
    return file;
}

// 30 scripts of random instructions: a main part and a subroutine each, with jumps to and fro in both.
Bytes random_module(u32 seed) {
    std::mt19937 random(seed);
    const auto below = [&](int count) { return static_cast<int>(random() % static_cast<u32>(count)); };
    const auto pick = [&](std::initializer_list<int> list) {
        return *(list.begin() + below(static_cast<int>(list.size())));
    };
    using Arg = Assembler::Arg;
    // Fields of an actor by offset - 0x10, and those of the actor that object_a points to.
    const auto field_of = [](std::string_view name) {
        return find_field(StructId::Actor, name)->original_offset - 0x10;
    };
    const auto variable = [&]() -> Arg {
        if (below(5) < 2) return {3, -1 - below(4)};
        const bool half = below(2) == 0;
        const int offset = half
                               ? field_of(std::array{"script_short_a", "script_short_b", "rot_y"}[random() % 3])
                               : field_of(std::array{"script_int_a", "script_int_b", "pos_x", "floor_y"}[random() % 4]);
        if (below(4) != 0) return {half ? 2 : 3, offset};
        return {half ? 2 : 3, field_of("object_a") | offset << 16};
    };
    const auto value = [&]() -> Arg {
        return below(2) == 0 ? variable() : Arg{1, pick({0, 1, 2, 3, -1, 7, 100, 4096, below(100000) - 50000})};
    };

    // Pushed with its address. A field of 16 bits would let a script of the original overwrite the one behind it, which
    // the disc's scripts never do.
    const auto pushed = [&]() -> Arg {
        Arg arg = value();
        while (arg.type == 2) arg = value();
        return arg;
    };

    const auto pushes = [](int command) {
        return command == 253 || command == 261 || command == 292 || command == 293 || command == 419 ||
               (command >= 318 && command <= 323) || (command >= 346 && command <= 366);
    };

    Assembler code;
    std::vector<std::pair<int, int>> parts;  // first instruction and the end of each script
    for (int script = 0; script < 30; ++script) {
        const int first = static_cast<int>(code.code.size());
        const Arg subroutine{4, -1}, somewhere{4, -2};  // filled in at the end
        const auto body = [&](int size, bool in_sub) {
            const int begin = static_cast<int>(code.code.size());
            std::vector<int> places;  // jumps go between groups of instructions that belong together
            code.add(418, {{1, in_sub ? 1 + below(4) : 4 + below(6)}});
            while (static_cast<int>(code.code.size()) < begin + size) {
                places.push_back(static_cast<int>(code.code.size()));
                const std::size_t group = code.code.size();
                const int pops = !in_sub && below(4) == 0 ? 1 + below(2) : 0;
                switch (below(18)) {
                    case 0:
                        code.add(pick({675, 688}), {somewhere}, 0);
                        break;
                    case 1:
                        code.add(675, {somewhere}, pops);
                        break;
                    case 2:
                        code.add(687, {{1, below(3)}}, pops);
                        break;
                    case 3:
                        if (!in_sub) {
                            code.add(366, {pushed()});
                            code.add(679, {subroutine}, 1);
                        }
                        break;
                    case 4:
                        code.add(pick({253, 261, 274, 275, 276, 276, 276, 277, 278, 279, 281, 282, 283, 284, 407, 408}),
                                 {variable()}, pops);
                        break;
                    case 5:
                        code.add(pick({292, 293, 300, 301, 302, 303, 304, 419}), {}, pops);
                        break;
                    case 6:
                        code.add(pick({346, 349, 350, 351, 352, 353, 354, 355, 360, 361}), {value()});
                        break;
                    case 16:
                        code.add(366, {pushed()});
                        break;
                    case 7:
                    case 8:
                        code.add(pick({393, 397, 398, 399, 401, 402, 403, 404, 405, 406, 409, 410, 411, 412, 413, 414,
                                       415, 416}),
                                 {value()}, pops);
                        break;
                    case 9:
                    case 10:
                        code.add(417, {value()}, pops);
                        break;
                    case 11:  // an operand and what takes it
                        code.add(421);
                        code.add(417, {value()});
                        code.add(pick({318, 319, 320, 321, 322, 323, 369, 370, 373, 374, 375, 376,
                                       377, 378, 379, 380, 381, 382, 383, 385, 386, 387, 388, 389}),
                                 {}, pops);
                        break;
                    case 12:
                        code.add(681, {value()});
                        code.add(pick({276, 408}), {variable()});
                        code.add(680, {variable()});
                        break;
                    case 13:
                        code.add(pick({123, 201}), {value(), value(), value(), variable(), variable()}, pops);
                        break;
                    case 14:
                        code.add(25, {value(), value(), variable(), variable(), variable()}, pops);
                        break;
                    default:
                        code.add(663, {{3, field_of("object_a")}});
                        code.add(276, {variable()});
                        code.add(662);
                        break;
                }
                // A subroutine drops what it pushes: the return counts on it. A variable is only pushed for a command
                // or a subroutine that takes it.
                int left = 0;
                for (std::size_t i = group; i < code.code.size(); ++i) {
                    const int command = code.code[i].command;
                    if (in_sub || command == 366) left += pushes(command);
                    if (command == 679) left -= 1;
                }
                if (left != 0) code.add(123, {value(), value(), value()}, left);
            }
            if (in_sub && below(2) == 0) {
                code.add(683, {value()});
            } else {
                code.add(683);
            }
            for (std::size_t i = static_cast<std::size_t>(begin); i < code.code.size(); ++i) {
                for (Arg& arg : code.code[i].args) {
                    if (arg.type == 4 && arg.value == -2) arg.value = places[random() % places.size()];
                }
            }
            return begin;
        };
        body(5 + below(35), false);
        const int sub = body(3 + below(12), true);
        for (std::size_t i = static_cast<std::size_t>(first); i < code.code.size(); ++i) {
            for (Arg& arg : code.code[i].args) {
                if (arg.type == 4 && arg.value == -1) arg.value = sub;
            }
        }
        parts.emplace_back(first, static_cast<int>(code.code.size()));
    }
    std::vector<int> addresses;
    const std::vector<std::int32_t> words = code.words(addresses);
    std::vector<scripts::GpEntry> entries;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        const int start = addresses[static_cast<std::size_t>(parts[i].first)];
        const int end = addresses[static_cast<std::size_t>(parts[i].second)];
        entries.push_back({"random" + std::to_string(i), "OBJ", start, end - start});
    }
    return module_file(words, entries);
}

}  // namespace

// Two fields for one place of the original: a script would read the one nobody writes.
SH_TEST(fields_do_not_overlap) {
    const auto structure = [](StructId id) { return id == StructId::PlayerState ? StructId::GameState : id; };
    std::map<std::pair<StructId, int>, std::string_view> taken;
    for (const FieldInfo& field : fields()) {
        if (field.original_offset < 0 || field.type == FieldType::SafePosition) continue;
        const int size = field.type == FieldType::Name ? 8 : Twins::size_of(field.type);
        for (int i = 0; i < size; ++i) {
            const auto [other, is_free] =
                taken.emplace(std::pair(structure(field.owner), field.original_offset + i), field.name);
            if (!is_free && other->second != field.name) {
                std::printf("%s lies on %s\n", std::string(field.name).c_str(), std::string(other->second).c_str());
                SH_CHECK(false);
            }
        }
    }
}

SH_TEST(disc_scripts_translate_and_compile) {
    const auto files = translate(disc_modules());
    SH_CHECK(files.size() > 400);
    World world(as_files(files).source());
    const auto errors = world.scripts().compile_all();
    for (const std::string& error : errors) std::printf("does not compile: %s\n", error.c_str());
    SH_CHECK(errors.empty());

    const auto again = translate(disc_modules());
    SH_CHECK(again.size() == files.size());
    for (std::size_t i = 0; i < files.size() && i < again.size(); ++i) {
        SH_CHECK(files[i].path == again[i].path && files[i].text == again[i].text);
    }
}

SH_TEST(disc_scripts_do_what_the_original_does) {
    const char* given = std::getenv("BL_SCRIPT_SEEDS");
    const char* only = std::getenv("BL_SCRIPT");  // "MATT/COMMON", or a part of it
    const Comparison all =
        compare(disc_modules(), repository_files(), given != nullptr ? std::strtoull(given, nullptr, 10) : 6, only);
    print(all);
    SH_CHECK(all.differ == 0);
    if (only == nullptr) SH_CHECK(all.executed * 10 > all.reachable * 7);
}

// Programs nobody wrote, for the combinations the disc does not have and for machines without the disc.
SH_TEST(made_up_scripts_do_what_the_original_does) {
    const char* given = std::getenv("BL_SCRIPT_PROGRAMS");
    const int modules = given != nullptr ? std::atoi(given) : 6;
    const char* first =
        std::getenv("BL_SCRIPT_FIRST");  // the number of the first one: to repeat one, or to share the work
    const int begin = first != nullptr ? std::atoi(first) : 1;
    Comparison sum;
    for (int number = begin; number < begin + modules; ++number) {
        const Bytes file = random_module(static_cast<u32>(number));
        if (const char* directory = std::getenv("BL_SCRIPT_KEEP")) {  // to look at one that differs
            const fs::path path = fs::path(directory) / std::to_string(number) / "PATHS.GP";
            fs::create_directories(path.parent_path());
            std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(file.data()), std::ssize(file));
        }
        const Modules made_up{{"PATHS", file}};
        const Comparison all = compare(made_up, as_files(translate(made_up)), 12, nullptr, true);
        SH_CHECK(all.runs > 100);
        if (all.differ != 0) std::printf("random module %d\n", number);
        sum.runs += all.runs;
        sum.frames += all.frames;
        sum.endless += all.endless;
        sum.differ += all.differ;
        sum.executed += all.executed;
        sum.reachable += all.reachable;
    }
    print(sum);
    SH_CHECK(sum.differ == 0);
}

// A subroutine that comes back to the beginning of the part that called it.
SH_TEST(made_up_script_that_goes_on_at_a_beginning) {
    const Modules made_up{{"PATHS", random_module(1517)}};
    const Comparison all = compare(made_up, as_files(translate(made_up)), 12, nullptr, true);
    SH_CHECK(all.runs > 100 && all.differ == 0);
}
