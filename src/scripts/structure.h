#pragma once

#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

// From blocks that jump to each other to `while` and `if`.
namespace blasto::scripts {

// Lines without a jump into their middle, and where they lead. A line may end with "\1" and the address at which the
// script goes on when it waits there.
struct FlowBlock {
    enum class End { Jump, Branch, Stop };
    std::vector<std::string> lines;
    End end = End::Stop;
    int target = -1;        // Jump; Branch: where it goes when the condition is true
    int other = -1;         // Branch: when it is not
    std::string condition;  // and its opposite
    std::string otherwise;
};
using FlowBlocks = std::map<int, FlowBlock>;  // by address

struct FlowPart {
    int address = 0;
    std::vector<std::string> lines;  // indented by four spaces for each level
};

// The parts of the code: one for each address in `starts`, and for every block that several parts lead to, or that lies
// where `while` and `if` cannot express the way. `leave` writes the way into another part or out of the blocks; it ends
// with a return.
std::vector<FlowPart> structure(const FlowBlocks& blocks, const std::set<int>& starts,
                                const std::function<std::vector<std::string>(int address)>& leave);

}  // namespace blasto::scripts
