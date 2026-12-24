#include "scripts/structure.h"

#include <algorithm>
#include <regex>
#include <memory>
#include <utility>

namespace blasto::scripts {
namespace {

struct Step;
using Steps = std::vector<Step>;

struct Step {
    enum class Kind { Line, If, Loop, Break, Goto };
    Kind kind = Kind::Line;
    std::string text;       // Line; If: the condition; Loop: of `while`, empty: true
    std::string otherwise;  // If: the opposite
    std::string until;      // Loop: repeat ... until
    Steps then, other;      // Loop: `then`
    int target = -1;        // Goto
};

bool leaves(const Steps& steps);
bool leaves(const Step& step) {
    switch (step.kind) {
        case Step::Kind::Break:
        case Step::Kind::Goto:
            return true;
        case Step::Kind::Line:
            return step.text.starts_with("return");
        case Step::Kind::If:
            return leaves(step.then) && leaves(step.other);
        default:
            return false;
    }
}
bool leaves(const Steps& steps) { return !steps.empty() && leaves(steps.back()); }

int size_of(const Steps& steps) {
    int size = 0;
    for (const Step& step : steps) size += 1 + size_of(step.then) + size_of(step.other);
    return size;
}

class Structurer {
public:
    Structurer(const FlowBlocks& blocks, const std::set<int>& starts,
               const std::function<std::vector<std::string>(int)>& leave)
        : leave_(leave) {
        for (const auto& [address, block] : blocks) {
            number_[address] = static_cast<int>(blocks_.size());
            blocks_.push_back(&block);
            addresses_.push_back(address);
        }
        const std::size_t n = blocks_.size();
        ways_.resize(n);
        sources_.resize(n);
        head_.resize(n);
        inline_.resize(n);
        restarts_.resize(n);
        for (int start : starts) {
            if (const auto it = number_.find(start); it != number_.end()) head_[at(it->second)] = true;
        }
        for (std::size_t i = 0; i < n; ++i) {
            const FlowBlock& block = *blocks_[i];
            if (block.end == FlowBlock::End::Stop) continue;
            for (int target : {block.target, block.other}) {
                const auto it = number_.find(target);
                if (it == number_.end()) continue;
                if (std::ranges::find(ways_[i], it->second) != ways_[i].end()) continue;
                ways_[i].push_back(it->second);
                sources_[at(it->second)].push_back(static_cast<int>(i));
            }
        }
    }

    std::vector<FlowPart> run() {
        std::map<int, Steps> written;  // by head
        for (;;) {
            divide();
            // A way that cannot be written: its goal is written there once more when it is short, else it becomes a
            // part.
            int bad = -1;
            written.clear();
            for (std::size_t i = 0; i < blocks_.size() && bad < 0; ++i) {
                if (!head_[i]) continue;
                begin_part(static_cast<int>(i));
                Steps steps = write(static_cast<int>(i), -1);
                tidy(steps, false);
                bad = find_goto(steps);
                written.emplace(static_cast<int>(i), std::move(steps));
            }
            if (bad < 0) break;
            if (is_short(bad) && !inline_[at(bad)])
                inline_[at(bad)] = true;
            else if (!head_[at(bad)])
                head_[at(bad)] = true;
            else
                restarts_[at(bad)] = true;
        }
        std::vector<FlowPart> parts;
        for (auto& [head, steps] : written) {
            if (!steps.empty() && steps.back().kind == Step::Kind::Line && steps.back().text == "return")
                steps.pop_back();
            FlowPart part{addresses_[at(head)], {}};
            print(steps, 1, part.lines);
            parts.push_back(std::move(part));
        }
        return parts;
    }

private:
    static std::size_t at(int i) { return static_cast<std::size_t>(i); }
    int count() const { return static_cast<int>(blocks_.size()); }

    // --- Which block belongs to which part

    // Every block has one way in from its part: over the block that dominates it. Where several parts meet, or a loop
    // is entered at two places, a new part begins.
    void divide() {
        for (bool changed = true; changed;) {
            changed = false;
            find_dominators();
            for (int i = 0; i < count(); ++i) {
                if (!head_[at(i)] && dominator_[at(i)] == count()) head_[at(i)] = changed = true;
            }
            if (changed) continue;
            for (int i = 0; i < count() && !changed; ++i) {
                if (!head_[at(i)]) continue;
                begin_part(i);
                if (second_entry_ >= 0) head_[at(second_entry_)] = changed = true;
            }
        }
    }

    void find_dominators() {
        const int root = count();
        // Reverse postorder from all heads.
        std::vector<int> order, place(at(root) + 1, -1), state(at(root), 0);
        for (int i = root - 1; i >= 0; --i) {
            if (head_[at(i)] && state[at(i)] == 0) visit(i, state, order);
        }
        order.push_back(root);
        std::ranges::reverse(order);
        for (std::size_t i = 0; i < order.size(); ++i) place[at(order[i])] = static_cast<int>(i);
        dominator_.assign(at(root) + 1, -1);
        dominator_[at(root)] = root;
        const auto meet = [&](int a, int b) {
            while (a != b) {
                while (place[at(a)] > place[at(b)]) a = dominator_[at(a)];
                while (place[at(b)] > place[at(a)]) b = dominator_[at(b)];
            }
            return a;
        };
        for (bool changed = true; changed;) {
            changed = false;
            for (int node : order) {
                if (node == root) continue;
                int found = head_[at(node)] ? root : -1;
                for (int source : sources_[at(node)]) {
                    if (dominator_[at(source)] < 0) continue;
                    found = found < 0 ? source : meet(found, source);
                }
                if (found != dominator_[at(node)]) dominator_[at(node)] = found, changed = true;
            }
        }
    }
    void visit(int node, std::vector<int>& state, std::vector<int>& order) const {
        state[at(node)] = 1;
        for (auto it = ways_[at(node)].rbegin(); it != ways_[at(node)].rend(); ++it) {
            if (state[at(*it)] == 0) visit(*it, state, order);
        }
        state[at(node)] = 2;
        order.push_back(node);
    }

    bool dominates(int a, int b) const {
        while (b != count() && b >= 0) {
            if (a == b) return true;
            b = dominator_[at(b)];
        }
        return false;
    }

    // --- One part

    void begin_part(int head) {
        part_ = head;
        order_.assign(at(count()), -1);
        loop_.assign(at(count()), {});
        second_entry_ = -1;
        std::vector<int> state(at(count()), 0), order;
        explore(head, state, order);
        for (std::size_t i = 0; i < order.size(); ++i) order_[at(order[order.size() - 1 - i])] = static_cast<int>(i);
        pending_.clear();
        loops_.clear();
        active_.clear();
    }
    bool belongs(int node) const { return node == part_ || !head_[at(node)]; }

    void explore(int node, std::vector<int>& state, std::vector<int>& order) {
        state[at(node)] = 1;
        for (auto it = ways_[at(node)].rbegin(); it != ways_[at(node)].rend(); ++it) {
            const int to = *it;
            if (!belongs(to)) continue;
            if (state[at(to)] == 0) {
                explore(to, state, order);
            } else if (state[at(to)] == 1) {
                if (dominates(to, node))
                    add_loop(to, node);
                else if (second_entry_ < 0)
                    second_entry_ = to;
            }
        }
        state[at(node)] = 2;
        order.push_back(node);
    }
    void add_loop(int header, int from) {
        std::set<int>& body = loop_[at(header)];
        body.insert(header);
        std::vector<int> work{from};
        while (!work.empty()) {
            const int node = work.back();
            work.pop_back();
            if (!body.insert(node).second) continue;
            for (int source : sources_[at(node)]) {
                if (dominates(header, source)) work.push_back(source);
            }
        }
    }

    bool is_short(int node) const {
        const FlowBlock& block = *blocks_[at(node)];
        return block.end == FlowBlock::End::Stop && block.lines.size() <= 4 &&
               std::ranges::none_of(block.lines,
                                    [](const std::string& line) { return line.find('\1') != std::string::npos; });
    }

    // Ways into it from its own part that do not go back in a loop.
    int entries(int node) const {
        int number = 0;
        for (int source : sources_[at(node)]) {
            if (order_[at(source)] >= 0 && dominates(part_, source) && !dominates(node, source)) ++number;
        }
        return number;
    }

    struct Loop {
        int header, behind;
    };

    // The code of a block and all it dominates. `follow`: the block that comes behind it by itself, -1 = none.
    Steps write(int node, int follow) {
        if (loop_[at(node)].empty() || active_.contains(node)) return write_block(node, follow);
        const std::set<int>& body = loop_[at(node)];
        const int behind = behind_loop(node, body, follow);
        active_.insert(node);
        loops_.push_back({node, behind});
        const bool own = behind >= 0 && behind != follow && !pending_.contains(behind) && dominates(node, behind) &&
                         !is_goal_of_outer_loop(behind);
        Step loop{.kind = Step::Kind::Loop};
        loop.then = write_block(node, node);
        loops_.pop_back();
        active_.erase(node);
        Steps out{std::move(loop)};
        if (behind >= 0) {
            Steps rest = own ? write(behind, follow) : way(behind, follow);
            std::ranges::move(rest, std::back_inserter(out));
        }
        return out;
    }
    bool is_goal_of_outer_loop(int node) const {
        for (std::size_t i = 0; i + 1 < loops_.size(); ++i) {
            if (loops_[i].header == node || loops_[i].behind == node) return true;
        }
        return false;
    }

    // Where `break` leads: what comes behind anyhow, or the way out that the others lead to, or the last one.
    int behind_loop(int header, const std::set<int>& body, int follow) const {
        std::vector<int> exits;
        for (int node : body) {
            for (int to : ways_[at(node)]) {
                if (!body.contains(to) && belongs(to) && !inline_[at(to)] &&
                    std::ranges::find(exits, to) == exits.end())
                    exits.push_back(to);
            }
        }
        if (exits.empty()) return -1;
        if (std::ranges::find(exits, follow) != exits.end()) return follow;
        if (exits.size() == 1) return exits[0];
        std::ranges::sort(exits, {}, [&](int node) { return order_[at(node)]; });
        int best = -1, best_reached = 0;
        for (int exit : exits) {
            int reached = 0;
            for (int other : exits) reached += other != exit && reaches(other, exit, body);
            if (reached > best_reached) best = exit, best_reached = reached;
        }
        if (best >= 0) return best;
        // The one `while` would have, unless it only ends the script.
        for (int to : ways_[at(header)]) {
            if (!body.contains(to) && std::ranges::find(exits, to) != exits.end() &&
                blocks_[at(to)]->end != FlowBlock::End::Stop)
                return to;
        }
        int largest = exits[0];
        for (int exit : exits) {
            if (weight(exit) > weight(largest)) largest = exit;
        }
        return largest;
    }
    // The lines it dominates.
    std::size_t weight(int node) const {
        std::size_t lines = 0;
        for (int i = 0; i < count(); ++i) {
            if (order_[at(i)] >= 0 && dominates(node, i)) lines += blocks_[at(i)]->lines.size() + 1;
        }
        return lines;
    }
    bool reaches(int from, int to, const std::set<int>& without) const {
        std::set<int> seen;
        std::vector<int> work{from};
        while (!work.empty()) {
            const int node = work.back();
            work.pop_back();
            if (node == to) return true;
            if (without.contains(node) || !belongs(node) || !seen.insert(node).second) continue;
            for (int next : ways_[at(node)]) work.push_back(next);
        }
        return false;
    }

    Steps write_block(int node, int follow) {
        const FlowBlock& block = *blocks_[at(node)];
        // Blocks that several of the ways from here lead to come behind it, one after the other.
        std::vector<int> meetings;
        for (int i = 0; i < count(); ++i) {
            if (i == node || order_[at(i)] < 0 || dominator_[at(i)] != node || head_[at(i)] || inline_[at(i)]) continue;
            if (entries(i) < 2 || pending_.contains(i)) continue;
            if (std::ranges::any_of(loops_, [&](const Loop& loop) { return loop.behind == i; })) continue;
            meetings.push_back(i);
        }
        std::ranges::sort(meetings, {}, [&](int i) { return order_[at(i)]; });
        pending_.insert(meetings.begin(), meetings.end());

        Steps out;
        for (const std::string& line : block.lines) out.push_back({.text = line});
        const int next = meetings.empty() ? follow : meetings[0];
        if (block.end == FlowBlock::End::Jump) {
            Steps rest = way(block.target, next, true);
            std::ranges::move(rest, std::back_inserter(out));
        } else if (block.end == FlowBlock::End::Branch) {
            Step step{.kind = Step::Kind::If, .text = block.condition, .otherwise = block.otherwise};
            step.then = way(block.target, next, true);
            step.other = way(block.other, next, true);
            out.push_back(std::move(step));
        }
        for (std::size_t i = 0; i < meetings.size(); ++i) {
            pending_.erase(meetings[i]);
            Steps rest = write(meetings[i], i + 1 < meetings.size() ? meetings[i + 1] : follow);
            std::ranges::move(rest, std::back_inserter(out));
        }
        return out;
    }

    // From the end of a block to another one. `address`: `to` is not a number of a block yet.
    Steps way(int to, int follow, bool address = false) {
        if (address) {
            const auto it = number_.find(to);
            if (it == number_.end()) return left(to);
            to = it->second;
        }
        if (to == follow) return {};
        if (!loops_.empty() && loops_.back().behind == to) return {{.kind = Step::Kind::Break}};
        if (!belongs(to)) return left(addresses_[at(to)]);
        if (inline_[at(to)]) {
            Steps out;
            for (const std::string& line : blocks_[at(to)]->lines) out.push_back({.text = line});
            return out;
        }
        if (restarts_[at(to)]) return left(addresses_[at(to)]);
        if (pending_.contains(to) || active_.contains(to) || is_goal_of_outer_loop(to))
            return {{.kind = Step::Kind::Goto, .target = to}};
        return write(to, follow);
    }
    Steps left(int address) const {
        Steps out;
        for (std::string& line : leave_(address)) out.push_back({.text = std::move(line)});
        return out;
    }

    // --- How it reads

    static int find_goto(const Steps& steps) {
        for (const Step& step : steps) {
            if (step.kind == Step::Kind::Goto) return step.target;
            if (const int found = find_goto(step.then); found >= 0) return found;
            if (const int found = find_goto(step.other); found >= 0) return found;
        }
        return -1;
    }
    static bool has_break(const Steps& steps) {
        return std::ranges::any_of(steps, [](const Step& step) {
            return step.kind == Step::Kind::Break ||
                   (step.kind == Step::Kind::If && (has_break(step.then) || has_break(step.other)));
        });
    }

    static void turn(Step& step) {
        std::swap(step.then, step.other);
        std::swap(step.text, step.otherwise);
    }

    void tidy(Steps& steps, bool in_loop) const {
        for (std::size_t i = 0; i < steps.size(); ++i) {
            Step& step = steps[i];
            tidy(step.then, step.kind == Step::Kind::Loop || in_loop);
            tidy(step.other, in_loop);
            if (step.kind == Step::Kind::If) {
                if (step.then.empty() && step.other.empty()) {
                    // The way is the same, but a command in the condition is still called.
                    static const std::regex kCommand(R"(:\w+\(|\bgame\.\w+\()");
                    if (std::regex_search(step.text, kCommand)) {
                        step = {.kind = Step::Kind::Line, .text = "_ = " + step.text};
                        continue;
                    }
                    steps.erase(steps.begin() + static_cast<std::ptrdiff_t>(i--));
                    continue;
                }
                // What leaves comes first, and the rest needs no else.
                if (step.then.empty()) turn(step);
                if (step.other.empty()) continue;
                const bool then = leaves(step.then), other = leaves(step.other);
                if (other && (!then || size_of(step.other) < size_of(step.then))) turn(step);
                if (!then && !other) {
                    if (step.other.size() != 1 && step.then.size() == 1 && step.then[0].kind == Step::Kind::If)
                        turn(step);
                    continue;
                }
                Steps rest = std::move(step.other);
                step.other.clear();
                if (leaves(rest)) steps.resize(i + 1);  // nothing gets behind both
                steps.insert(steps.begin() + static_cast<std::ptrdiff_t>(i) + 1, std::make_move_iterator(rest.begin()),
                             std::make_move_iterator(rest.end()));
            } else if (step.kind == Step::Kind::Loop) {
                tidy_loop(step);
            }
        }
    }

    static bool is_break(const Step& step) {
        return step.kind == Step::Kind::If && step.other.empty() && step.then.size() == 1 &&
               step.then[0].kind == Step::Kind::Break;
    }
    static void tidy_loop(Step& loop) {
        Steps& body = loop.then;
        if (body.size() > 1 && is_break(body.front())) {
            loop.text = body.front().otherwise;
            body.erase(body.begin());
        } else if (body.size() > 1 && is_break(body.back())) {
            loop.until = body.back().text;
            body.pop_back();
        }
    }

    static void print(const Steps& steps, int level, std::vector<std::string>& out) {
        const auto line = [&](const std::string& text) {
            out.push_back(std::string(static_cast<std::size_t>(level) * 4, ' ') + text);
        };
        for (const Step& step : steps) {
            switch (step.kind) {
                case Step::Kind::Line:
                    line(step.text);
                    break;
                case Step::Kind::Break:
                    line("break");
                    break;
                case Step::Kind::Goto:
                    break;
                case Step::Kind::Loop:
                    line(!step.until.empty() ? "repeat" : "while " + (step.text.empty() ? "true" : step.text) + " do");
                    print(step.then, level + 1, out);
                    line(!step.until.empty() ? "until " + step.until : "end");
                    break;
                case Step::Kind::If: {
                    line("if " + step.text + " then");
                    print(step.then, level + 1, out);
                    const Steps* other = &step.other;
                    while (other->size() == 1 && other->front().kind == Step::Kind::If) {
                        line("elseif " + other->front().text + " then");
                        print(other->front().then, level + 1, out);
                        other = &other->front().other;
                    }
                    if (!other->empty()) {
                        line("else");
                        print(*other, level + 1, out);
                    }
                    line("end");
                    break;
                }
            }
        }
    }

    const std::function<std::vector<std::string>(int)>& leave_;
    std::map<int, int> number_;  // of a block, by address
    std::vector<const FlowBlock*> blocks_;
    std::vector<int> addresses_;
    std::vector<std::vector<int>> ways_, sources_;
    std::vector<char> head_;      // a part begins here
    std::vector<char> inline_;    // written wherever a way leads to it
    std::vector<char> restarts_;  // a part that begins anew instead of going round in a loop
    std::vector<int> dominator_;

    // Of the part that is being written:
    int part_ = 0;
    int second_entry_ = -1;
    std::vector<int> order_;  // -1: not in this part
    std::vector<std::set<int>> loop_;
    std::set<int> pending_;  // blocks that come behind one that is not finished
    std::set<int> active_;   // headers of the loops we are in
    std::vector<Loop> loops_;
};

}  // namespace

std::vector<FlowPart> structure(const FlowBlocks& blocks, const std::set<int>& starts,
                                const std::function<std::vector<std::string>(int address)>& leave) {
    return Structurer(blocks, starts, leave).run();
}

}  // namespace blasto::scripts
