#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// Expressions the translator builds from the accumulator code of the scripts, and how they are written in Lua.
//
// The original computes with 32 bits that wrap, Lua with 64. An expression knows the range its Lua value can have;
// where the exact 32-bit value matters (comparisons, divisions, right shifts, variables of the function) wrapped() puts
// i32() around it if the range is too large. Everything that stores a number keeps the low 32 bits, so it needs none.
namespace blasto::scripts {

struct Expression;
using Expr = std::shared_ptr<const Expression>;

struct Expression {
    enum class Kind {
        Constant,   // value
        Text,       // text: written as it is
        Result,     // the local variable r
        Temporary,  // value: number of the local variable t1, t2 ...
        Field,      // object.text
        Stack,      // value: absolute position in the value stack, counted from the block's beginning
        Unary,      // text a
        Binary,     // a text b
        Function,   // text(children)
        Command,    // text: a call with effects, not written yet; children: its arguments, for contains()
        Compare,    // a text b, a boolean
        Not,
        And,
        Or,
    };
    Kind kind = Kind::Constant;
    std::int64_t value = 0;
    std::string text;
    std::string object;
    std::vector<Expr> children;
    std::int64_t min = INT32_MIN;
    std::int64_t max = INT32_MAX;
    bool boolean = false;
    bool reads = false;   // reads the game's state: must be written before something changes it
    bool effect = false;  // contains a Command: must be written exactly once, in its place
};

Expr constant(std::int64_t value);
Expr text(std::string text);
Expr result_variable();
Expr temporary(int number, const Expression& like);
Expr field(std::string object, std::string name, int size, bool is_signed);
Expr stack_entry(std::int64_t position);
// `arguments`: what the text of the call contains, for contains().
Expr command(std::string call, std::vector<Expr> arguments = {});
Expr field_of(const Expr& object, std::string name, int size, bool is_signed);

Expr wrapped(const Expr& e);  // the exact 32-bit value
Expr number(const Expr& e);   // booleans as 0 and 1
Expr truth(const Expr& e);    // a boolean: e is not 0
Expr falsity(const Expr& e);

// op: + - * / % & | ~ (exclusive or) << >> min max, with the meaning they have in the original.
Expr arithmetic(std::string_view op, const Expr& a, const Expr& b);
Expr compare(std::string_view op, const Expr& a, const Expr& b);  // == ~= < <= > >=
Expr both(const Expr& a, const Expr& b);
Expr either(const Expr& a, const Expr& b);
Expr negated(const Expr& e);     // -e
Expr complement(const Expr& e);  // all bits turned
Expr absolute(const Expr& e);
Expr sign(const Expr& e);

bool is_constant(const Expr& e);
// Can be written twice without harm: a constant, a variable, one field.
bool is_simple(const Expr& e);
bool contains(const Expr& e, const std::function<bool(const Expression&)>& test);

// Lua text. `depth`: how many entries the value stack has now, counted from the block's beginning.
std::string print(const Expr& e, std::int64_t depth);

}  // namespace blasto::scripts
