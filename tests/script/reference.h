#pragma once

#include "game/state/types.h"
#include "scripts/gp_module.h"
#include "scripts/names.h"

#include <algorithm>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

// A plain interpreter of the original's script code, written from pathkern.c and scriptops.c of the decompilation. It
// shares the decoder with the translator, and nothing else: objects are bytes in the layout of BLASTO.EXE, and there is
// only one script. The commands of the game are a function of the test.
namespace blasto::test {

struct ReferenceObject {
    std::vector<u8> bytes;
    std::vector<u8> known;  // 1 = the port has a field there; others read as 0 and take no writes, as in the port

    s32 read(int offset, int size) const {
        u32 value = 0;
        for (int i = 0; i < size; ++i) {
            const auto at = static_cast<std::size_t>(offset + i);
            if (at < bytes.size() && known[at] != 0) value |= static_cast<u32>(bytes[at]) << (8 * i);
        }
        return size == 2 ? static_cast<s16>(value) : static_cast<s32>(value);
    }
    void write(int offset, int size, s32 value) {
        for (int i = 0; i < size; ++i) {
            const auto at = static_cast<std::size_t>(offset + i);
            if (at < bytes.size() && known[at] == 1) bytes[at] = static_cast<u8>(static_cast<u32>(value) >> (8 * i));
        }
    }
};

// Where a variable lies: the pointer the original passes to a command.
struct Place {
    enum class Kind { None, Field, Stack } kind = Kind::None;
    s32 object = 0;
    int at = 0;    // offset in the object, or index from the bottom of the value stack
    int size = 4;  // of the variable's type
};

struct ReferenceArg {
    const scripts::GpArg* source = nullptr;
    s32 value = 0;
    Place place;
};

struct ReferenceItem {
    const scripts::GpItem* item = nullptr;
    const scripts::GpItem* common = nullptr;
    s32 number = 0;  // in the ScriptLibrary
};

class Reference {
public:
    struct Entry {
        s32 value = 0;
        Place variable;
    };

    std::map<s32, ReferenceObject> objects;  // by EntityRef::id
    std::vector<s32> calls;                  // 1C
    std::vector<Entry> values;               // 20
    ReferenceItem code;
    int entry = 0;
    s32 pc = 0;
    s32 wait_frames = 0;
    s32 owner = 0;
    s32 subject = 0;  // 44
    s32 result = 0;
    s32 flags = 0;
    bool undefined = false;  // the script used an entry of the value stack that is not there
    std::set<s32> executed;  // addresses, for the coverage

    // A command that is not one of the interpreter's own; true = it waits. It reads the arguments and stores its
    // results with the functions below.
    std::function<bool(const scripts::GpInstruction&, std::vector<ReferenceArg>&)> on_command;
    // goto with a name: false when there is no such script.
    std::function<bool(const std::string&, ReferenceItem&, int& entry)> find_script;

    // After a frame that ended in the command `wait`: where the script is once the wait is over. The original runs the
    // command a second time then; the translated code stores this at once.
    s32 pc_after_wait() const { return (flags & 4) != 0 ? next_ : pc; }
    std::size_t values_after_wait() const {
        const std::size_t drop = (flags & 4) != 0 ? static_cast<std::size_t>(pops_) : 0;
        return values.size() - std::min(values.size(), drop);
    }

    // One frame. False when it runs for more than `limit` instructions.
    bool run(int limit);

    s32 current() const { return current_; }
    s32 load(const Place& place) const;
    void store(const Place& place, s32 value);
    s32 pop_call();

private:
    Place place_of(const scripts::GpArg& arg) const;
    void push(s32 value) { values.push_back({value, {}}); }
    // The return value of the original's handlers: 1 waits, 2 goes on behind it, <= 0 goes to -result.
    int execute(const scripts::GpInstruction& in, std::vector<ReferenceArg>& args);

    s32 current_ = 0;  // object of the variables: D_800CDC64
    int pops_ = 0;     // D_800CDC48
    s32 next_ = 0;     // D_800CDCDC
};

}  // namespace blasto::test
