#include "scripts/expression.h"

#include <algorithm>

namespace blasto::scripts {
namespace {

using Kind = Expression::Kind;

constexpr std::int64_t kMin = INT32_MIN;
constexpr std::int64_t kMax = INT32_MAX;

std::int32_t wrap(std::int64_t value) { return static_cast<std::int32_t>(static_cast<std::uint64_t>(value)); }

std::shared_ptr<Expression> make(Kind kind, std::vector<Expr> children = {}) {
    auto e = std::make_shared<Expression>();
    e->kind = kind;
    for (const Expr& child : children) {
        e->reads |= child->reads;
        e->effect |= child->effect;
    }
    e->children = std::move(children);
    return e;
}

Expr ranged(std::shared_ptr<Expression> e, std::int64_t min, std::int64_t max) {
    e->min = min;
    e->max = max;
    return e;
}

Expr boolean(Kind kind, std::vector<Expr> children, std::string_view op = {}) {
    auto e = make(kind, std::move(children));
    e->text = op;
    e->boolean = true;
    e->min = 0;
    e->max = 1;
    return e;
}

Expr function(std::string name, std::vector<Expr> children, std::int64_t min = kMin, std::int64_t max = kMax) {
    auto e = make(Kind::Function, std::move(children));
    e->text = std::move(name);
    return ranged(std::move(e), min, max);
}

Expr binary(std::string_view op, const Expr& a, const Expr& b, std::int64_t min, std::int64_t max) {
    auto e = make(Kind::Binary, {a, b});
    e->text = op;
    return ranged(std::move(e), min, max);
}

bool fits(std::int64_t min, std::int64_t max) { return min >= kMin && max <= kMax; }

std::int64_t fold(std::string_view op, std::int64_t a, std::int64_t b) {
    if (op == "+") return a + b;
    if (op == "-") return a - b;
    if (op == "*") return a * b;
    if (op == "/") return b == 0 ? 0 : a / b;
    if (op == "%") return b == 0 ? 0 : a % b;
    if (op == "&") return a & b;
    if (op == "|") return a | b;
    if (op == "~") return a ^ b;
    if (op == "<<") return static_cast<std::int64_t>(static_cast<std::uint64_t>(a) << (b & 31));
    if (op == ">>") return a >> (b & 31);
    if (op == "min") return std::min(a, b);
    return std::max(a, b);
}

std::string_view opposite(std::string_view op) {
    if (op == "==") return "~=";
    if (op == "~=") return "==";
    if (op == "<") return ">=";
    if (op == "<=") return ">";
    if (op == ">") return "<=";
    return "<";
}

// Precedence of Lua's operators, higher binds stronger.
int precedence(const Expression& e) {
    switch (e.kind) {
        case Kind::Or:
            return 1;
        case Kind::And:
            return 2;
        case Kind::Compare:
            return 3;
        case Kind::Not:
        case Kind::Unary:
            return 11;
        case Kind::Constant:
            return e.value < 0 ? 11 : 13;
        case Kind::Binary:
            if (e.text == "|") return 4;
            if (e.text == "~") return 5;
            if (e.text == "&") return 6;
            if (e.text == "<<" || e.text == ">>") return 7;
            if (e.text == "+" || e.text == "-") return 9;
            return 10;
        default:
            return 13;
    }
}

std::string number_text(std::int64_t value) {
    if (value == kMin) return "-0x80000000";
    return std::to_string(value);
}

std::string print_at(const Expr& e, std::int64_t depth, int least) {
    std::string out;
    switch (e->kind) {
        case Kind::Constant:
            out = number_text(e->value);
            break;
        case Kind::Text:
        case Kind::Command:
            return e->text;
        case Kind::Result:
            return "r";
        case Kind::Temporary:
            return "t" + std::to_string(e->value);
        case Kind::Field:
            return (e->children.empty() ? e->object : print_at(e->children[0], depth, 13)) + "." + e->text;
        case Kind::Stack:
            return "s[" + std::to_string(e->value - depth) + "]";
        case Kind::Function: {
            out = e->text + "(";
            for (std::size_t i = 0; i < e->children.size(); ++i) {
                if (i != 0) out += ", ";
                out += print_at(e->children[i], depth, 0);
            }
            return out + ")";
        }
        case Kind::Unary:
            out = e->text + print_at(e->children[0], depth, 12);
            break;
        case Kind::Not:
            out = "not " + print_at(e->children[0], depth, 12);
            break;
        case Kind::Binary:
        case Kind::Compare:
        case Kind::And:
        case Kind::Or: {
            const int own = precedence(*e);
            const Expr& right = e->children[1];
            std::string op = e->kind == Kind::And ? "and" : e->kind == Kind::Or ? "or" : e->text;
            out = print_at(e->children[0], depth, own) + " ";
            if (op == "+" && right->kind == Kind::Constant && right->value < 0 && right->value > kMin) {
                out += "- " + number_text(-right->value);
            } else {
                out += op + " " + print_at(right, depth, own + 1);
            }
            break;
        }
    }
    return precedence(*e) < least ? "(" + out + ")" : out;
}

}  // namespace

Expr constant(std::int64_t value) {
    auto e = make(Kind::Constant);
    e->value = value;
    return ranged(std::move(e), value, value);
}

Expr text(std::string text) {
    auto e = make(Kind::Text);
    e->text = std::move(text);
    return e;
}

Expr result_variable() { return make(Kind::Result); }

Expr temporary(int number, const Expression& like) {
    auto e = make(Kind::Temporary);
    e->value = number;
    e->boolean = like.boolean;
    return ranged(std::move(e), like.min, like.max);
}

Expr field(std::string object, std::string name, int size, bool is_signed) {
    auto e = make(Kind::Field);
    e->object = std::move(object);
    e->text = std::move(name);
    e->reads = true;
    if (size == 4) return e;
    const std::int64_t range = std::int64_t{1} << (8 * size);
    return is_signed ? ranged(std::move(e), -range / 2, range / 2 - 1) : ranged(std::move(e), 0, range - 1);
}

Expr field_of(const Expr& object, std::string name, int size, bool is_signed) {
    auto e = std::make_shared<Expression>(*field("", std::move(name), size, is_signed));
    e->children = {object};
    e->effect = object->effect;
    return e;
}

Expr stack_entry(std::int64_t position) {
    auto e = make(Kind::Stack);
    e->value = position;
    e->reads = true;
    return e;
}

Expr command(std::string call, std::vector<Expr> arguments) {
    auto e = make(Kind::Command);
    e->text = std::move(call);
    e->children = std::move(arguments);
    e->effect = true;
    return e;
}

Expr wrapped(const Expr& e) {
    if (fits(e->min, e->max)) return e;
    if (e->kind == Kind::Constant) return constant(wrap(e->value));
    return function("i32", {e});
}

Expr number(const Expr& e) { return e->boolean ? function("b2i", {e}, 0, 1) : e; }

Expr truth(const Expr& e) {
    if (e->boolean) return e;
    return compare("~=", e, constant(0));
}

Expr falsity(const Expr& e) {
    if (!e->boolean) return compare("==", e, constant(0));
    switch (e->kind) {
        case Kind::Compare:
            return boolean(Kind::Compare, e->children, opposite(e->text));
        case Kind::Not:
            return e->children[0];
        case Kind::And:
            return either(falsity(e->children[0]), falsity(e->children[1]));
        case Kind::Or:
            return both(falsity(e->children[0]), falsity(e->children[1]));
        default:
            return boolean(Kind::Not, {e});
    }
}

Expr arithmetic(std::string_view op, const Expr& left, const Expr& right) {
    if (left->boolean && right->boolean && op == "&") return both(left, right);
    if (left->boolean && right->boolean && op == "|") return either(left, right);
    Expr a = number(left);
    Expr b = number(right);
    if (is_constant(a) && is_constant(b)) {
        return constant(wrap(fold(op, wrap(a->value), wrap(b->value))));
    }
    if (op == "+" || op == "-") {
        if (is_constant(b) && b->value == 0) return a;
        // Sums of sums: keep far away from 64 bits.
        if (a->max - a->min > (std::int64_t{1} << 40)) a = wrapped(a);
        if (b->max - b->min > (std::int64_t{1} << 40)) b = wrapped(b);
        if (op == "+") return binary(op, a, b, a->min + b->min, a->max + b->max);
        if (is_constant(b)) return binary("+", a, constant(-b->value), a->min - b->value, a->max - b->value);
        return binary(op, a, b, a->min - b->max, a->max - b->min);
    }
    if (op == "*") {
        a = wrapped(a);
        b = wrapped(b);
        const auto [low, high] = std::minmax({a->min * b->min, a->min * b->max, a->max * b->min, a->max * b->max});
        return binary(op, a, b, low, high);
    }
    if (op == "/" || op == "%") {
        a = wrapped(a);
        b = wrapped(b);
        const bool plain = a->min >= 0 && b->min > 0;
        if (op == "/") {
            if (plain) return binary("//", a, b, 0, a->max / b->min);
            const std::int64_t largest = std::max(std::abs(a->min), std::abs(a->max));
            return function("idiv", {a, b}, std::max(-largest, kMin), std::min(largest, kMax));
        }
        const std::int64_t rest = std::max(std::abs(b->min), std::abs(b->max)) - 1;
        if (plain) return binary("%", a, b, 0, std::min(rest, a->max));
        return function("imod", {a, b}, a->min >= 0 ? 0 : std::max(-rest, kMin), std::min(rest, kMax));
    }
    if (op == "&") {
        // A mask without the sign bit takes the same bits of an unwrapped number.
        for (const auto& [value, mask] : {std::pair(a, b), std::pair(b, a)}) {
            if (is_constant(mask) && mask->value >= 0) return binary(op, a, b, 0, mask->value);
        }
        a = wrapped(a);
        b = wrapped(b);
        const bool positive = a->min >= 0 || b->min >= 0;
        return binary(op, a, b, positive ? 0 : kMin, kMax);
    }
    if (op == "|" || op == "~") {
        a = wrapped(a);
        b = wrapped(b);
        return binary(op, a, b, a->min >= 0 && b->min >= 0 ? 0 : kMin, kMax);
    }
    if (op == "<<") {
        if (!is_constant(b)) return function("shl", {a, b});
        a = wrapped(a);
        const std::int64_t factor = std::int64_t{1} << (b->value & 31);
        return binary(op, a, constant(b->value & 31), a->min * factor, a->max * factor);
    }
    if (op == ">>") {
        a = wrapped(a);
        if (!is_constant(b)) return function("sar", {a, b});
        const std::int64_t shift = b->value & 31;
        if (a->min >= 0) return binary(op, a, constant(shift), a->min >> shift, a->max >> shift);
        return function("sar", {a, constant(shift)}, a->min >> shift, a->max >> shift);
    }
    a = wrapped(a);
    b = wrapped(b);
    if (op == "min") return function("math.min", {a, b}, std::min(a->min, b->min), std::min(a->max, b->max));
    return function("math.max", {a, b}, std::max(a->min, b->min), std::max(a->max, b->max));
}

Expr compare(std::string_view op, const Expr& left, const Expr& right) {
    // What is already a boolean, compared with a number that can only mean true or false.
    if (left->boolean && is_constant(right) && (op == "==" || op == "~=") && (right->value == 0 || right->value == 1)) {
        return (op == "==") == (right->value == 1) ? left : falsity(left);
    }
    const Expr a = wrapped(number(left));
    const Expr b = wrapped(number(right));
    if (is_constant(a) && is_constant(b)) {
        const std::int64_t x = a->value;
        const std::int64_t y = b->value;
        const bool value = op == "=="   ? x == y
                           : op == "~=" ? x != y
                           : op == "<"  ? x < y
                           : op == "<=" ? x <= y
                           : op == ">"  ? x > y
                                        : x >= y;
        return constant(value ? 1 : 0);
    }
    return boolean(Kind::Compare, {a, b}, op);
}

Expr both(const Expr& a, const Expr& b) {
    const Expr x = truth(a);
    const Expr y = truth(b);
    if (is_constant(x)) return x->value != 0 ? y : x;
    if (is_constant(y)) return y->value != 0 ? x : y;
    return boolean(Kind::And, {x, y});
}

Expr either(const Expr& a, const Expr& b) {
    const Expr x = truth(a);
    const Expr y = truth(b);
    if (is_constant(x)) return x->value != 0 ? x : y;
    if (is_constant(y)) return y->value != 0 ? y : x;
    return boolean(Kind::Or, {x, y});
}

Expr negated(const Expr& e) {
    const Expr a = number(e);
    if (is_constant(a)) return constant(wrap(-a->value));
    auto out = make(Kind::Unary, {a});
    out->text = "-";
    return ranged(std::move(out), -a->max, -a->min);
}

Expr complement(const Expr& e) {
    const Expr a = wrapped(number(e));
    if (is_constant(a)) return constant(~a->value);
    auto out = make(Kind::Unary, {a});
    out->text = "~";
    return ranged(std::move(out), ~a->max, ~a->min);
}

Expr absolute(const Expr& e) {
    const Expr a = wrapped(number(e));
    if (is_constant(a)) return constant(wrap(std::abs(a->value)));
    return function("math.abs", {a}, 0, std::max(std::abs(a->min), std::abs(a->max)));
}

Expr sign(const Expr& e) {
    const Expr a = wrapped(number(e));
    if (is_constant(a)) return constant((a->value > 0) - (a->value < 0));
    return function("sign", {a}, -1, 1);
}

bool is_constant(const Expr& e) { return e->kind == Kind::Constant; }

bool is_simple(const Expr& e) {
    return e->kind == Kind::Constant || e->kind == Kind::Result || e->kind == Kind::Temporary ||
           e->kind == Kind::Text || e->kind == Kind::Stack || (e->kind == Kind::Field && e->children.empty());
}

bool contains(const Expr& e, const std::function<bool(const Expression&)>& test) {
    if (test(*e)) return true;
    return std::any_of(e->children.begin(), e->children.end(),
                       [&](const Expr& child) { return contains(child, test); });
}

std::string print(const Expr& e, std::int64_t depth) { return print_at(e, depth, 0); }

}  // namespace blasto::scripts
