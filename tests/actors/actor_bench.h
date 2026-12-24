#pragma once

#include "game/actors/actors.h"
#include "game/actors/anim.h"
#include "game/state/fields.h"
#include "level/original.h"

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace blasto::test {

// A call into another part of the game: what, with which numbers.
struct OtherCall {
    std::string what;
    std::vector<s32> args;
    bool operator==(const OtherCall&) const = default;
};

// The original in a level and a World with the same actors, models and kinds of characters. Both run one function on
// the same state; the original's memory is then put back.
class ActorBench {
public:
    explicit ActorBench(const std::string& level_name);
    ~ActorBench();

    // Copies the state after the original has run.
    void refresh();
    // The actors of the original, in the order of its list.
    const std::vector<u32>& found() const { return found_; }
    Actor& ported(u32 address);
    const fmt::SkinModel* skin(u32 address) { return actors(o.world).data(ported(address)).skin; }

    // Runs both on an actor and compares it, whom it carries and rides, the calls of other parts and the random
    // numbers. `change` first changes both alike. Counts, and reports the first differences.
    void compare(const std::string& what, u32 address, const std::function<s32()>& original,
                 const std::function<s32(Actor&)>& port, bool compare_result = true);
    // Writes a field of an actor on both sides.
    void set(u32 address, std::string_view field, s32 value);
    s32 get(u32 address, std::string_view field);

    s32 original_value(const FieldInfo& field, u32 address);  // as it would be in the World

    void difference(const std::string& text);  // counts and reports

    // While set, calls into other parts are written down and not done.
    void set_stubbed(bool stubbed) { stubbed_ = stubbed; }

    Original o;
    oracle::Machine& m;
    int compared = 0, different = 0;
    std::map<std::string, int> seen;  // calls of other parts

private:
    friend class RecordedLinks;
    std::string fields_that_differ(const Actor& actor, u32 address);
    void sync_characters();

    std::vector<u32> found_;
    std::vector<int> hooks_;
    bool stubbed_ = false;
    std::vector<OtherCall> wanted_, calls_;
    int reported_ = 0;
};

}  // namespace blasto::test
