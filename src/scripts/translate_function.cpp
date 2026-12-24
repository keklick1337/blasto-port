#include "scripts/translate_function.h"

#include "scripts/expression.h"
#include "scripts/structure.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <set>
#include <utility>

namespace blasto::scripts {
namespace {

// A stretch of code without jumps into its middle, written as Lua statements.
struct Block {
    int pc = 0;
    FlowBlock flow;
};

struct Pushed {
    Expr value;
    // The variable it was read from, for code that writes its arguments; empty when it was no variable.
    std::string object;
    std::string field;
    Expr object_path;  // of a field reached through another one
    bool is_stack = false;
    std::int64_t position = 0;
    bool changed = false;  // the variable may have another value now

    bool has_variable() const { return is_stack || !field.empty(); }
};

class FunctionTranslator {
public:
    FunctionTranslator(const ItemInfo& info, const GpEntry& entry, std::vector<std::string>& notes)
        : info_(info), entry_(entry), notes_(notes) {}

    TranslatedScript translate() {
        for (const auto& [pc, name] : info_.part_names) {
            if (inside(pc) && pc != entry_.start) names_.emplace(pc, name);
        }
        find_blocks();
        for (Block& block : blocks_) write_block(block);
        return assemble();
    }

private:
    // --- Blocks

    bool inside(int pc) const { return pc >= entry_.start && pc < entry_.start + entry_.size; }
    bool is_entry_point(int pc) const { return info_.entry_points.count(pc) != 0; }

    void find_blocks() {
        std::set<int> leaders{entry_.start};
        for (const auto& [pc, why] : info_.entry_points) {
            if (inside(pc)) leaders.insert(pc);
        }
        for (int pc = entry_.start; inside(pc);) {
            const GpInstruction& in = *info_.at(pc)->instruction;
            const bool jumps = in.command == 675 || in.command == 420 || in.command == 688;
            if (jumps) {
                const GpArg& target = in.args[in.command == 420 ? 1 : 0];
                if (target.type == GpArg::Type::Label && inside(target.value)) leaders.insert(target.value);
            }
            if (jumps || in.command == 683 || in.command == 679) leaders.insert(in.next);
            pc = in.next;
        }
        for (int pc : leaders) {
            // Code nothing leads to is left out.
            if (!inside(pc) || !info_.at(pc)->state) continue;
            blocks_.push_back({pc, {}});
        }
        leaders_ = std::move(leaders);
    }

    // --- The state of a block while it is written: what the original has computed and Lua has not written yet

    void line(std::string text) { block_->flow.lines.push_back(std::move(text)); }
    std::string show(const Expr& e) const { return print(e, depth_); }

    int new_temporary() {
        ++temporaries_;
        most_temporaries_ = std::max(most_temporaries_, temporaries_);
        return temporaries_;
    }

    void to_temporary(Expr& e) {
        const Expr value = wrapped(e);
        const int number = new_temporary();
        line("t" + std::to_string(number) + " = " + show(value));
        e = temporary(number, *value);
    }

    static bool is_result(const Expression& e) { return e.kind == Expression::Kind::Result; }

    // Puts the accumulator into the Lua variable r.
    void result_to_variable() {
        if (!result_ || result_->kind == Expression::Kind::Result) return;
        const Expr value = wrapped(number(result_));
        result_ = nullptr;
        others([](const Expr& e) { return contains(e, is_result); });
        line("r = " + show(value));
        result_ = result_variable();
        uses_r_ = true;
    }

    // Writes the pending values that `test` picks, apart from the accumulator.
    template <class Test>
    void others(Test test) {
        for (Expr& e : operands_) {
            if (test(e)) to_temporary(e);
        }
        for (Pushed& e : pushed_) {
            if (test(e.value)) to_temporary(e.value);
        }
    }
    template <class Test>
    void settle(Test test) {
        others(test);
        if (result_ && test(result_)) result_to_variable();
    }
    void settle_effects() {
        settle([](const Expr& e) { return e->effect; });
    }
    // Something is about to change the game's state in an unknown way.
    void settle_reads() {
        settle([](const Expr& e) { return e->reads || e->effect; });
        for (Pushed& e : pushed_) e.changed = true;
    }
    void before_store(const std::string& field) {
        settle([&](const Expr& e) {
            return e->effect || contains(e, [&](const Expression& part) {
                       return part.kind == Expression::Kind::Field && part.text == field;
                   });
        });
        for (Pushed& e : pushed_) {
            // Also when the path to it changes.
            if (e.field == field || (e.object_path && contains(e.object_path, [&](const Expression& part) {
                                         return part.kind == Expression::Kind::Field && part.text == field;
                                     }))) {
                e.changed = true;
            }
        }
    }

    // --- Writing the pending values into the script's own stacks

    void write_operands() {
        settle_effects();
        for (Expr& e : operands_) line("s:hold(" + show(number(e)) + ")");
        operands_.clear();
    }

    // `written`: which of the topmost `count` arguments the code that gets them writes.
    void write_pushed(std::uint32_t written = 0xFFFFFFFFu, int count = 32) {
        settle_effects();
        std::string plain;
        std::int64_t plain_count = 0;
        const auto end_plain = [&] {
            if (plain_count == 0) return;
            line("s:push(" + plain + ")");
            depth_ += plain_count;
            plain.clear();
            plain_count = 0;
        };
        const std::int64_t total = static_cast<std::int64_t>(pushed_.size());
        for (std::int64_t i = 0; i < total; ++i) {
            const Pushed& e = pushed_[static_cast<std::size_t>(i)];
            const std::int64_t argument = count - (total - i);
            const bool by_reference =
                e.has_variable() && (argument < 0 || (argument >= 31 ? written >> 31 : written >> argument) % 2 != 0);
            if (!by_reference) {
                if (plain_count != 0) plain += ", ";
                plain += show(number(e.value));
                ++plain_count;
                continue;
            }
            end_plain();
            std::string text = "s:push_ref(";
            if (e.is_stack) {
                text += std::to_string(e.position - depth_);
            } else {
                text += (e.object_path ? show(e.object_path) : e.object) + ", " + quoted(e.field);
            }
            if (e.changed) text += ", " + show(number(e.value));
            line(text + ")");
            ++depth_;
        }
        end_plain();
        pushed_.clear();
    }

    void write_everything(bool result_live) {
        if (result_live) result_to_variable();
        result_ = result_live ? result_ : nullptr;
        write_operands();
        write_pushed();
    }

    // A value nobody uses: only what its calls do stays.
    void discard(const Expr& e) {
        if (!e || !e->effect) return;
        uses_dummy_ |= e->kind != Expression::Kind::Command;
        line((e->kind == Expression::Kind::Command ? "" : "_ = ") + show(e));
    }

    // Drops entries of the value stack. Entries that are still pending just vanish.
    void pop(int count) {
        while (count > 0 && !pushed_.empty()) {
            const Expr value = pushed_.back().value;
            pushed_.pop_back();
            discard(value);
            --count;
        }
        if (count <= 0) return;
        settle_effects();  // the text of a call counts the entries from the top
        const std::int64_t left = depth_ - count;
        settle([&](const Expr& e) {
            return contains(
                e, [&](const Expression& part) { return part.kind == Expression::Kind::Stack && part.value >= left; });
        });
        line("s:pop(" + std::to_string(count) + ")");
        depth_ = left;
    }

    // --- Variables

    std::string subject() const {
        const CodeState& state = *code_->state;
        if (state.subjects.size() == 1 && state.subject_is_owner) return "self";
        return "o";
    }
    std::string subject_used() {
        const std::string name = subject();
        if (name == "o") uses_o_ = true;
        return name;
    }

    struct Variable {
        Expr value;
        std::string object;  // of a field
        std::string field;
        Expr object_path;
        bool is_stack = false;
        std::int64_t position = 0;
        Pushed* pushed = nullptr;  // still pending
    };

    std::string field_name(Owner owner, int offset, const GpArg& arg, FieldName& found) {
        const FieldName* field = find_field_name(owner, offset);
        if (field == nullptr) field = find_field_name(Owner::Actor, offset);
        if (field == nullptr) {
            notes_.push_back("no name for the field " + std::to_string(offset) + " at " +
                             std::to_string(code_->instruction->pc));
            found = FieldName{"unknown_" + std::to_string(offset), 4, true, Owner::Unknown, false};
            return found.name;
        }
        found = *field;
        const int size = arg.type == GpArg::Type::Half ? 2 : 4;
        if (found.size != size || (!found.is_signed && size == 2)) {
            notes_.push_back("the field " + found.name + " is used with another size at " +
                             std::to_string(code_->instruction->pc));
        }
        return found.name;
    }

    // `step`: the element of a vector the variable begins.
    Variable variable(const GpArg& arg, int step = 0) {
        Variable out;
        if (arg.value < 0) {
            const std::int64_t back = -static_cast<std::int64_t>(arg.value);
            const std::int64_t pending = static_cast<std::int64_t>(pushed_.size());
            if (back <= pending) {
                out.pushed = &pushed_[static_cast<std::size_t>(pending - back)];
                out.value = out.pushed->value;
                return out;
            }
            out.is_stack = true;
            out.position = depth_ - (back - pending);
            out.value = stack_entry(out.position);
            return out;
        }
        const Owner owner = code_->state->subjects.back();
        const int low = (arg.value & 0xFFFF) + 0x10;
        const int high = arg.value >> 16;
        FieldName field;
        if (high == 0) {
            out.field = field_name(owner, low + step * (arg.type == GpArg::Type::Half ? 2 : 4), arg, field);
            if (field.name == "game" && field.is_reference) {
                out.value = text("game");
                out.field.clear();
                return out;
            }
            out.object = subject_used();
            out.value = blasto::scripts::field(out.object, out.field, field.size, field.is_signed);
            return out;
        }
        FieldName pointer;
        const GpArg as_pointer{GpArg::Type::Word, 0, {}};
        const std::string pointer_name = field_name(owner, low, as_pointer, pointer);
        const Owner target = pointer.is_reference ? pointer.points_to : Owner::Unknown;
        out.field = field_name(target, high + 0x10 + step * (arg.type == GpArg::Type::Half ? 2 : 4), arg, field);
        if (pointer_name == "game") {
            out.object = "game";
            out.value = blasto::scripts::field(out.object, out.field, field.size, field.is_signed);
            return out;
        }
        out.object_path = blasto::scripts::field(subject_used(), pointer_name, 4, true);
        out.value = field_of(out.object_path, out.field, field.size, field.is_signed);
        return out;
    }

    Expr value(const GpArg& arg) {
        switch (arg.type) {
            case GpArg::Type::Name:
            case GpArg::Type::Text:
                return text(quoted(arg.text));
            case GpArg::Type::Half:
            case GpArg::Type::Word:
                return variable(arg).value;
            case GpArg::Type::Label:
                return text(code_at(arg.value));
            default:
                return constant(arg.value);
        }
    }

    // How the scripts name code: part.hit, or at("COP", "hit") of another script.
    std::string code_at(int target) const {
        if (inside(target)) {
            if (target == entry_.start) return "at(" + quoted(entry_.name) + ")";
            const auto it = names_.find(target);
            return it != names_.end() ? "part." + it->second : std::to_string(target);
        }
        const ItemInfo& where = target >= kCommonCode ? *info_.common : info_;
        const int address = target >= kCommonCode ? target - kCommonCode : target;
        const GpEntry* other = where.entry_at(address);
        if (other == nullptr) return std::to_string(target);
        if (address == other->start) return "at(" + quoted(other->name) + ")";
        const auto it = where.part_names.find(address);
        return it != where.part_names.end() ? "at(" + quoted(other->name) + ", " + quoted(it->second) + ")"
                                            : std::to_string(target);
    }

    // Reads something that is not pending: a call that was not written yet comes first.
    void before_reading(const GpArg& arg) {
        if (!arg.is_variable()) return;
        if (arg.value < 0 && -arg.value <= static_cast<int>(pushed_.size())) return;
        settle_effects();
    }

    static std::string place(const Variable& v, const Expr& path_text, std::int64_t depth) {
        if (v.is_stack) return "s[" + std::to_string(v.position - depth) + "]";
        if (path_text) return print(path_text, depth) + "." + v.field;
        return v.object + "." + v.field;
    }

    void store_pending(std::int64_t index, const Expr& value) {
        if (index >= static_cast<std::int64_t>(pushed_.size())) return;
        discard(pushed_[static_cast<std::size_t>(index)].value);
        pushed_[static_cast<std::size_t>(index)].value = wrapped(number(value));
        for (Pushed& e : pushed_) e.changed |= e.is_stack && e.position == depth_ + index;
    }

    void store(const GpArg& arg, const Expr& value) {
        Variable v = variable(arg);
        if (v.pushed != nullptr) {
            Pushed& entry = *v.pushed;
            if (!entry.has_variable()) {
                store_pending(&entry - pushed_.data(), value);
                return;
            }
            if (entry.is_stack && entry.position >= depth_) {
                store_pending(entry.position - depth_, value);
                return;
            }
            // Written through to the variable it came from; the entry keeps the value it has.
            v = Variable{};
            v.object = entry.object;
            v.field = entry.field;
            v.object_path = entry.object_path;
            v.is_stack = entry.is_stack;
            v.position = entry.position;
        }
        if (!v.is_stack && v.field.empty()) {
            // Two scripts write the pointer to the game into the field where it is already.
            uses_dummy_ = true;
            line("_ = " + show(number(value)));
            return;
        }
        if (v.is_stack) {
            settle_reads();  // the entry may stand for any variable
        } else {
            before_store(v.field);
        }
        line(place(v, v.object_path, depth_) + " = " + show(number(value)));
    }

    // --- Instructions

    // The accumulator for one more use besides the ones after this instruction.
    Expr share_result(bool also_needed) {
        if (also_needed) {
            if (!is_simple(result_)) result_to_variable();
            return result_;
        }
        return std::exchange(result_, nullptr);
    }

    // The value of an argument. One that is pending and dropped by the instruction moves out of the stack.
    Expr use_argument(const GpInstruction& in, std::size_t index) {
        const GpArg& arg = in.args[index];
        before_reading(arg);
        if (arg.is_variable() && arg.value < 0) {
            const Variable v = variable(arg);
            if (v.pushed != nullptr && v.value->effect) {
                if (-arg.value <= in.pops) return std::exchange(v.pushed->value, constant(0));
                settle_effects();
                return v.pushed->value;
            }
        }
        return value(arg);
    }

    Expr take_operand() {
        if (!operands_.empty()) {
            const Expr e = operands_.back();
            operands_.pop_back();
            return e;
        }
        settle_effects();
        return command("s:take()");
    }

    // The order of evaluation matters when one of the two is a call that is not written yet.
    void one_effect(Expr& a, Expr& b) {
        if (a->effect && (b->reads || b->effect || a->boolean || b->boolean)) to_temporary(a);
        if (b->effect && (a->reads || a->boolean || b->boolean)) to_temporary(b);
    }

    void push(const Expr& value) { pushed_.push_back({value, {}, {}, nullptr, false, 0, false}); }

    void set_result(const Expr& value) { result_ = value; }

    void operate(const GpInstruction& in) {
        const bool live = code_->result_live_after;
        const auto argument = [&] { return use_argument(in, 0); };
        // result = a op b
        const auto binary = [&](std::string_view op, Expr a, Expr b) {
            one_effect(a, b);
            if (op == "and" || op == "or") {  // with a constant one side goes away
                if (a->effect) to_temporary(a);
                if (b->effect) to_temporary(b);
            }
            const bool compares = op == "==" || op == "~=" || op == "<" || op == "<=" || op == ">" || op == ">=";
            set_result(compares      ? compare(op, a, b)
                       : op == "and" ? both(a, b)
                       : op == "or"  ? either(a, b)
                                     : arithmetic(op, a, b));
        };
        const auto with_argument = [&](std::string_view op) {
            const Expr b = argument();
            binary(op, result_, b);
        };
        const auto with_operand = [&](std::string_view op, bool operand_first) {
            const Expr operand = take_operand();
            if (operand_first) {
                binary(op, operand, result_);
            } else {
                binary(op, result_, operand);
            }
        };
        // variable = result = variable op result
        const auto assign = [&](std::string_view op, bool needed = false) {
            const Expr a = argument();
            binary(op, a, result_);
            store(in.args[0], share_result(live || needed));
        };
        const auto push_result = [&] { push(share_result(live)); };

        switch (in.command) {
            case 253: {
                const Expr e = share_result(true);
                store(in.args[0], e);
                push(result_);
                break;
            }
            case 261:
                assign("+", true);
                push(result_);
                break;
            case 274:
                assign("<<");
                break;
            case 275:
                assign(">>");
                break;
            case 276:
                store(in.args[0], share_result(live));
                break;
            case 277:
                assign("|");
                break;
            case 278:
                assign("~");
                break;
            case 279:
                assign("&");
                break;
            case 281:
                assign("*");
                break;
            case 282:
                assign("/");
                break;
            case 283:
                assign("-");
                break;
            case 284:
                assign("+");
                break;
            case 292:
                set_result(negated(result_));
                push_result();
                break;
            case 293:
                set_result(falsity(result_));
                push_result();
                break;
            case 300:
                set_result(falsity(result_));
                break;
            case 301:
                set_result(complement(result_));
                break;
            case 302:
                set_result(sign(result_));
                break;
            case 303:
                set_result(absolute(result_));
                break;
            case 304:
                set_result(negated(result_));
                break;
            case 318:
                with_operand("|", false);
                push_result();
                break;
            case 319:
                with_operand("&", false);
                push_result();
                break;
            case 320:
                with_operand("/", true);
                push_result();
                break;
            case 321:
                with_operand("*", false);
                push_result();
                break;
            case 322:
                with_operand("-", true);
                push_result();
                break;
            case 323:
                with_operand("+", true);
                push_result();
                break;
            case 346:
                with_argument("%");
                push_result();
                break;
            case 349:
                with_argument("~");
                push_result();
                break;
            case 350:
                with_argument("|");
                push_result();
                break;
            case 351:
                with_argument("&");
                push_result();
                break;
            case 352:
                with_argument("/");
                push_result();
                break;
            case 353:
                with_argument("*");
                push_result();
                break;
            case 354:
                with_argument("-");
                push_result();
                break;
            case 355:
                with_argument("+");
                push_result();
                break;
            case 360:
                with_argument("<<");
                push_result();
                break;
            case 361:
                with_argument(">>");
                push_result();
                break;
            case 366: {
                const GpArg& arg = in.args[0];
                before_reading(arg);
                Pushed entry{};
                if (arg.is_variable()) {
                    Variable v = variable(arg);
                    if (v.pushed != nullptr && v.pushed->value->effect) {
                        settle_effects();
                        v = variable(arg);
                    }
                    if (v.pushed != nullptr) {
                        entry = *v.pushed;
                        if (!entry.has_variable()) {
                            entry.is_stack = true;
                            entry.position = depth_ + (v.pushed - pushed_.data());
                        }
                    } else {
                        entry = {v.value, v.object, v.field, v.object_path, v.is_stack, v.position, false};
                    }
                } else {
                    entry.value = value(arg);
                }
                if (live) set_result(entry.value);
                pushed_.push_back(std::move(entry));
                break;
            }
            case 369:
                with_operand("min", false);
                break;
            case 370:
                with_operand("max", false);
                break;
            case 373:
                with_operand("<", false);
                break;
            case 374:
                with_operand("<", true);
                break;
            case 375:
                with_operand("~", false);
                break;
            case 376:
                with_operand("|", true);
                break;
            case 377:
                with_operand("&", true);
                break;
            case 378:
                with_operand("/", true);
                break;
            case 379:
                with_operand("*", true);
                break;
            case 380:
                with_operand("-", true);
                break;
            case 381:
                with_operand("+", true);
                break;
            case 382:
                with_operand(">=", false);
                break;
            case 383:
                with_operand("<=", false);
                break;
            case 385:
                with_operand(">>", true);
                break;
            case 386:
                with_operand("~=", true);
                break;
            case 387:
                with_operand("==", true);
                break;
            case 388:
                with_operand("|", true);
                break;
            case 389:
                with_operand("and", true);
                break;
            case 393:
                with_argument("min");
                break;
            case 397:
                with_argument("%");
                break;
            case 398:
                with_argument(">");
                break;
            case 399:
                with_argument("<");
                break;
            case 401:
                with_argument("|");
                break;
            case 402:
                with_argument("&");
                break;
            case 403:
                with_argument("/");
                break;
            case 404:
                with_argument("*");
                break;
            case 405:
                with_argument("-");
                break;
            case 406:
                with_argument("+");
                break;
            case 407:
            case 408: {
                const Expr changed = arithmetic(in.command == 408 ? "+" : "-", argument(), constant(1));
                store(in.args[0], changed);
                break;
            }
            case 409:
                with_argument("<=");
                break;
            case 410:
                with_argument(">=");
                break;
            case 411:
                with_argument("<<");
                break;
            case 412:
                with_argument(">>");
                break;
            case 413:
                with_argument("~=");
                break;
            case 414:
                with_argument("==");
                break;
            case 415:
                with_argument("or");
                break;
            case 416:
                with_argument("and");
                break;
            case 417:
                set_result(argument());
                break;
            case 418:
                settle_reads();  // positions in the stack are counted anew
                write_operands();
                write_pushed();
                line("s:reserve(" + show(value(in.args[0])) + ")");
                depth_ = 0;
                break;
            case 419:
                push_result();
                break;
            case 421:
                operands_.push_back(share_result(live));
                break;
            case 662:
            case 663: {
                const Expr object = in.command == 663 ? argument() : nullptr;
                // What was read from `o` belongs to the object before the change.
                settle_reads();
                write_operands();
                uses_o_ = true;
                line(object ? "o = s:with(" + show(object) + ")" : "o = s:end_with()");
                break;
            }
            case 680:
                store(in.args[0], take_operand());
                break;
            case 681: {
                const Expr e = argument();
                operands_.push_back(e);
                break;
            }
            default:
                notes_.push_back("the command " + std::to_string(in.command) + " is not translated");
                break;
        }
        if (!live) discard(std::exchange(result_, nullptr));
        pop(in.pops);
    }

    bool may_meet(const std::vector<std::pair<Variable, bool>>& outputs) const {
        for (std::size_t i = 0; i < outputs.size(); ++i) {
            for (std::size_t k = 0; k < i; ++k) {
                const Variable& a = outputs[i].first;
                const Variable& b = outputs[k].first;
                if (!outputs[i].second || !outputs[k].second) continue;
                if (a.is_stack || b.is_stack) {
                    // An argument of a subroutine can stand for any variable.
                    if (code_->state->in_subroutine) return true;
                } else if (a.field == b.field && (a.object != b.object || a.object_path || b.object_path)) {
                    return true;
                }
            }
        }
        return false;
    }

    // --- Commands of the game

    void call_command(const GpInstruction& in, const Command& command) {
        const bool live = code_->result_live_after;
        const bool waits = command.flow == Flow::Wait;
        const bool is_wait = in.command == 687;
        if (in.command == 137 || in.command == 138) write_operands();  // work on the stack of the operands

        bool reads_state = false;
        bool writes_stack = false;
        std::map<const Pushed*, int> uses;
        for (std::size_t i = 0; i < in.args.size(); ++i) {
            const GpArg& arg = in.args[i];
            if (!arg.is_variable()) continue;
            const Arg kind = command.arg(i);
            const bool output = kind == Arg::Out || kind == Arg::VecOut || kind == Arg::InOut;
            const bool pending = arg.value < 0 && -arg.value <= static_cast<int>(pushed_.size());
            if (output && arg.value < 0) writes_stack = true;
            if (kind == Arg::Out || kind == Arg::VecOut) continue;
            if (pending) {
                ++uses[variable(arg).pushed];
            } else {
                reads_state = true;
            }
        }
        // A call that is not written yet can stand among the arguments when nothing else is read there.
        const bool keeps = command.result == ResultKind::MayKeep;
        bool settle_first = reads_state || writes_stack || (result_ && result_->effect) || (waits && !is_wait);
        for (const Expr& e : operands_) settle_first |= e->effect;
        int effects = 0;
        for (const Pushed& e : pushed_) {
            if (!e.value->effect) {
                const auto it = uses.find(&e);
                if (it != uses.end() && e.value->reads) settle_first |= effects != 0;
                continue;
            }
            ++effects;
            const auto it = uses.find(&e);
            const bool dropped = &e >= pushed_.data() + pushed_.size() -
                                           std::min<std::size_t>(pushed_.size(), static_cast<std::size_t>(in.pops));
            if (it == uses.end() || it->second != 1 || !dropped) settle_first = true;
        }
        for (const Pushed& e : pushed_) {
            if (effects != 0 && uses.count(&e) != 0 && !e.value->effect && e.value->reads) settle_first = true;
        }
        if (settle_first || effects > 1) settle_effects();
        if (writes_stack) write_pushed();

        if (live && (keeps || waits)) result_to_variable();  // before an argument mentions what `r` was until now

        // The arguments, and the places of the results.
        std::vector<Expr> arguments;
        std::vector<std::pair<Variable, bool>> outputs;
        for (std::size_t i = 0; i < in.args.size(); ++i) {
            const GpArg& arg = in.args[i];
            const Arg kind = command.arg(i);
            if (kind == Arg::Out || kind == Arg::VecOut || kind == Arg::InOut) {
                for (int step = 0; step < (kind == Arg::VecOut ? 3 : 1); ++step) {
                    if (arg.is_variable()) {
                        const Variable v = variable(arg, step);
                        outputs.emplace_back(v, true);
                        if (kind == Arg::InOut) arguments.push_back(v.value);
                    } else {
                        outputs.emplace_back(Variable{}, false);
                        if (kind == Arg::InOut) arguments.push_back(constant(arg.value));
                    }
                }
            } else if (kind == Arg::Vec && arg.is_variable()) {
                for (int step = 0; step < 3; ++step) arguments.push_back(variable(arg, step).value);
            } else if (kind == Arg::Id4 && arg.type == GpArg::Type::Number && is_id4(arg.value)) {
                arguments.push_back(text(quoted(id4_text(arg.value))));
            } else {
                arguments.push_back(number(value(arg)));
            }
        }

        // The pending arguments it drops are used up now.
        int pops = in.pops;
        while (pops > 0 && !pushed_.empty()) {
            pushed_.pop_back();
            --pops;
        }
        if (!live || command.result == ResultKind::Always) result_ = nullptr;
        if (keeps && live) result_to_variable();
        settle_reads();
        if (waits) {
            if (live) result_to_variable();
            write_operands();
            write_pushed();
        }
        if (is_wait && pops > 0) {  // the wait goes on behind it, so the entries are dropped before
            for (Expr& e : arguments) {
                if (e->reads || e->effect) to_temporary(e);
            }
            pop(pops);
            pops = 0;
        }

        // A wait that is asked again when the script goes on: local variables are gone then.
        const bool again = waits && !is_wait;
        std::string call = command.scope == Scope::Object
                               ? (again && subject() == "o" ? "s.subject" : subject_used()) + ":"
                           : command.scope == Scope::Script ? "s:"
                                                            : "game.";
        call += std::string(command.name) + "(";
        for (std::size_t i = 0; i < arguments.size(); ++i) {
            if (i != 0) call += ", ";
            if (again && contains(arguments[i], [](const Expression& e) { return e.kind == Expression::Kind::Result; }))
                notes_.push_back("a wait uses the result at " + std::to_string(in.pc));
            const std::size_t event = in.command == 684 || in.command == 509   ? 1
                                      : in.command == 599 || in.command == 555 ? 0
                                                                               : 99;
            if (i == event && in.args[i].type == GpArg::Type::Number && !event_name(in.args[i].value).empty()) {
                call += "event." + std::string(event_name(in.args[i].value));
                continue;
            }
            call += show(arguments[i]);
        }
        call += ")";

        const bool wants_result = live && command.result != ResultKind::None;
        if (outputs.empty() && !waits && pops == 0 && wants_result && !keeps) {
            result_ = blasto::scripts::command(call, arguments);
            return;
        }
        // place, place = command(...)
        if (wants_result) {  // `r` gets a new value
            others([](const Expr& e) { return contains(e, is_result); });
        }
        std::vector<std::string> places;
        std::string kept;
        if (command.result == ResultKind::Always && (wants_result || !outputs.empty())) {
            places.push_back(wants_result ? "r" : "_");
        } else if (keeps && (wants_result || !outputs.empty())) {
            if (wants_result && !outputs.empty()) {
                kept = "t" + std::to_string(new_temporary());
                places.push_back(kept);
            } else {
                places.push_back(wants_result ? "r" : "_");
            }
        }
        for (const auto& [v, is_place] : outputs) places.push_back(is_place ? place(v, v.object_path, depth_) : "_");
        // The original writes one after the other, so the last counts; Lua leaves the order open.
        for (std::size_t i = 0; i < places.size(); ++i) {
            const auto later = places.begin() + static_cast<std::ptrdiff_t>(i) + 1;
            if (std::find(later, places.end(), places[i]) != places.end()) places[i] = "_";
        }
        // Two places that can be the same: a field of two objects that may be one.
        std::vector<std::string> assignments;
        const std::size_t first_output = places.size() - outputs.size();
        for (std::size_t i = first_output; may_meet(outputs) && i < places.size(); ++i) {
            if (places[i] == "_") continue;
            const std::string temporary_name = "t" + std::to_string(new_temporary());
            assignments.push_back(places[i] + " = " + temporary_name);
            places[i] = temporary_name;
        }
        for (const std::string& name : places) uses_dummy_ |= name == "_";
        std::string statement;
        for (std::size_t i = 0; i < places.size(); ++i) statement += (i != 0 ? ", " : "") + places[i];
        if (!statement.empty()) statement += " = ";
        statement += call;
        const std::string before = again ? "s.result" : "r";
        if (keeps && wants_result && kept.empty() && !waits) statement += " or r";
        if (wants_result) {
            uses_r_ = true;
            result_ = result_variable();
        }

        if (waits) {
            // The result of what was before is kept in the script while it waits.
            const bool save = is_wait ? live : code_->result_live_before;
            if (save) {
                uses_r_ = true;
                line("s.result = r");
            }
            line(statement + "\1" + std::to_string(is_wait ? in.next : in.pc));
            for (std::string& assignment : assignments) line(std::move(assignment));
            if (!kept.empty())
                line("r = " + kept + " or " + before);
            else if (keeps && wants_result)
                line("r = r or " + before);
            else if (live && !wants_result)
                line("r = s.result");
            if (is_wait) {
                go_on(in.next, false);
            } else if (subject() == "o") {
                uses_o_ = true;
                line("o = s.subject");
            }
            pop(pops);
            return;
        }
        line(statement);
        for (std::string& assignment : assignments) line(std::move(assignment));
        if (!kept.empty()) line("r = " + kept + " or r");
        pop(pops);
    }

    // What the local variables hold again where a script goes on.
    void go_on(int pc, bool result) {
        const ItemInfo& where = pc >= kCommonCode ? *info_.common : info_;
        const CodeInfo* code = where.at(pc >= kCommonCode ? pc - kCommonCode : pc);
        if (code == nullptr || !code->state) return;
        if (result && code->result_live_before) {
            uses_r_ = true;
            line("r = s.result");
        }
        if (code->state->subjects.size() != 1 || !code->state->subject_is_owner) {
            uses_o_ = true;
            line("o = s.subject");
        }
    }

    static std::string id4_text(int value) {
        std::string text;
        for (int i = 0; i < 4; ++i) {
            const char c = static_cast<char>(static_cast<std::uint32_t>(value) >> (8 * i));
            if (c != '\0') text += c;
        }
        return text;
    }
    static bool is_id4(int value) {
        bool ended = false;
        for (int i = 0; i < 4; ++i) {
            const unsigned c = (static_cast<std::uint32_t>(value) >> (8 * i)) & 0xFF;
            if (c == 0) {
                ended = true;
            } else if (ended || c < 0x20 || c > 0x7E) {
                return false;
            }
        }
        return (value & 0xFF) != 0;
    }

    // --- Ends of blocks

    bool live_at(int target) const {
        const ItemInfo& where = target >= kCommonCode ? *info_.common : info_;
        const CodeInfo* code = where.at(target >= kCommonCode ? target - kCommonCode : target);
        return code != nullptr && code->result_live_before;
    }

    // On in code that is not of this function.
    std::vector<std::string> leave_for(int target) {
        std::vector<std::string> lines;
        if (live_at(target)) {
            lines.push_back("s.result = r");
            uses_r_ = true;
        }
        lines.push_back("return s:jump(" + code_at(target) + ")");
        return lines;
    }

    void end_with_jump(int target) {
        block_->flow.end = FlowBlock::End::Jump;
        block_->flow.target = target;
    }

    void branch(const GpInstruction& in) {
        const bool live = code_->result_live_after;
        const int target = in.args[in.command == 420 ? 1 : 0].value;
        Expr condition;
        if (live) result_to_variable();
        if (in.command == 675) {
            // The analysis follows only the way a known number takes.
            const std::optional<int>& known = code_->state->result;
            condition = known ? constant(*known == 0) : falsity(result_);
        } else {
            before_reading(in.args[0]);
            const Expr with = value(in.args[0]);
            Expr r = result_;
            Expr w = with;
            one_effect(r, w);
            condition = compare("~=", r, w);
        }
        if (!live) result_ = nullptr;
        if (in.pops > static_cast<int>(pushed_.size()) || !operands_.empty() || !pushed_.empty()) {
            if (condition->reads || condition->effect) to_temporary(condition);
        }
        pop(in.pops);
        write_operands();
        write_pushed();
        if (is_constant(condition)) {
            end_with_jump(condition->value != 0 ? target : in.next);
            return;
        }
        block_->flow.end = FlowBlock::End::Branch;
        block_->flow.target = target;
        block_->flow.other = in.next;
        block_->flow.condition = show(condition);
        block_->flow.otherwise = condition->kind == Expression::Kind::Temporary && condition->boolean
                                     ? "not " + show(condition)
                                     : show(falsity(condition));
    }

    void write_block(Block& block) {
        block_ = &block;
        depth_ = 0;
        temporaries_ = 0;
        operands_.clear();
        pushed_.clear();
        result_ = result_variable();
        if (info_.at(block.pc)->result_live_before) uses_r_ = true;

        for (int pc = block.pc;;) {
            code_ = info_.at(pc);
            const GpInstruction& in = *code_->instruction;
            const bool live = code_->result_live_after;
            const Command& command = *find_command(in.command);
            if (in.command == 675 || in.command == 420) {
                branch(in);
                return;
            }
            if (in.command == 688) {
                if (in.args[0].type == GpArg::Type::Label) {
                    pop(in.pops);
                    write_everything(live);
                    end_with_jump(in.args[0].value);
                } else {
                    write_everything(false);
                    line("return s:become(" + quoted(in.args[0].text) + ")");
                }
                return;
            }
            if (in.command == 679) {
                const int target = in.args[0].value;
                if (live) result_to_variable();
                write_operands();
                const ItemInfo& where = target >= kCommonCode ? *info_.common : info_;
                const int local = target >= kCommonCode ? target - kCommonCode : target;
                write_pushed(in.pops == 0 ? 0 : written_arguments(where, local, in.pops), in.pops);
                if (live) line("s.result = r");
                line("s:call(" + code_at(target) + (in.pops != 0 ? ", " + std::to_string(in.pops) : "") + ")\1" +
                     std::to_string(in.next));
                go_on(in.next, true);
                end_with_jump(in.next);
                return;
            }
            if (in.command == 683) {
                write_return(in);
                return;
            }
            if (command.scope == Scope::Inline) {
                operate(in);
            } else {
                call_command(in, command);
            }
            pc = in.next;
            if (!inside(pc) || leaders_.count(pc) != 0) {
                write_everything(code_->result_live_after);
                end_with_jump(pc);
                return;
            }
        }
    }

    void write_return(const GpInstruction& in) {
        const CodeState& state = *code_->state;
        if (!state.in_subroutine && state.subjects.size() == 1 && operands_.empty()) {
            settle_effects();
            line("return");
            return;
        }
        Expr result = code_->result_live_after ? result_ : nullptr;
        if (!in.args.empty()) {
            before_reading(in.args[0]);
            result = value(in.args[0]);
        }
        std::string text = result ? show(number(result)) : "";
        if (!operands_.empty() || !pushed_.empty()) {
            if (result && !is_simple(result)) {
                to_temporary(result);
                text = show(number(result));
            }
            write_operands();
            write_pushed();
            if (result) text = show(number(result));
        }
        if (in.pops != 0) text += (text.empty() ? "nil, " : ", ") + std::to_string(in.pops);
        line(text.empty() ? "return" : "return s:ret(" + text + ")");
    }

    // --- The file: a function for the script and one for each part

    static bool uses(const std::vector<std::string>& lines, std::string_view variable) {
        for (const std::string& line : lines) {
            bool quoted = false;
            for (std::size_t i = 0; i < line.size(); ++i) {
                if (line[i] == '"') quoted = !quoted;
                if (quoted || !std::string_view(line).substr(i).starts_with(variable)) continue;
                const auto part_of_name = [&](std::size_t at) {
                    return at < line.size() &&
                           (std::isalnum(static_cast<unsigned char>(line[at])) != 0 || line[at] == '_');
                };
                if (!part_of_name(i + variable.size()) &&
                    (i == 0 || (!part_of_name(i - 1) && line[i - 1] != '.' && line[i - 1] != ':')))
                    return true;
            }
        }
        return false;
    }

    TranslatedScript assemble() {
        FlowBlocks blocks;
        std::set<int> starts{entry_.start};
        for (Block& block : blocks_) blocks.emplace(block.pc, std::move(block.flow));
        for (const auto& [pc, name] : names_) {
            if (blocks.contains(pc)) starts.insert(pc);
        }
        // Parts that only the form of the code asks for are named when they are first needed.
        std::set<std::string> used;
        for (const auto& [pc, name] : names_) used.insert(name);
        const auto leave = [&](int target) {
            if (inside(target) && target != entry_.start && !names_.contains(target)) {
                std::string name = "rest";
                for (int n = 2; !used.insert(name).second; ++n) name = "rest_" + std::to_string(n);
                names_.emplace(target, name);
            }
            return leave_for(target);
        };
        std::vector<FlowPart> parts = structure(blocks, starts, leave);
        // The names in the order of the file.
        TranslatedScript out;
        for (FlowPart& part : parts) {
            // The end of a function returns by itself.
            if (part.lines.size() > 1 && part.lines.back() == "    return") part.lines.pop_back();
            out.points.push_back(part.address);
            if (part.address == entry_.start) {
                out.text += "script(" + quoted(entry_.name) + ", " + quoted(entry_.kind) + ", function(self, s)\n";
            } else {
                out.text += "\nfunction part." + names_.at(part.address) + "(self, s)\n";
            }
            const CodeInfo& code = *info_.at(part.address);
            std::string locals;
            const auto local = [&](const std::string& name) {
                if (uses(part.lines, name)) locals += (locals.empty() ? "" : ", ") + name;
            };
            if (code.result_live_before)
                out.text += "    local r = s.result\n";
            else
                local("r");
            if (code.state->subjects.size() != 1 || !code.state->subject_is_owner) {
                if (uses(part.lines, "o")) out.text += "    local o = s.subject\n";
            } else {
                local("o");
            }
            for (int i = 1; i <= most_temporaries_; ++i) local("t" + std::to_string(i));
            local("_");
            if (!locals.empty()) out.text += "    local " + locals + "\n";
            for (const std::string& line : part.lines) {
                const std::size_t mark = line.find('\1');
                if (mark != std::string::npos) out.points.push_back(std::stoi(line.substr(mark + 1)));
                out.text += line.substr(0, mark) + "\n";
            }
            out.text += part.address == entry_.start ? "end)\n" : "end\n";
        }
        return out;
    }

    const ItemInfo& info_;
    const GpEntry& entry_;
    std::vector<std::string>& notes_;
    std::vector<Block> blocks_;
    std::set<int> leaders_;
    std::map<int, std::string> names_;  // of the parts
    int most_temporaries_ = 0;
    bool uses_r_ = false;
    bool uses_o_ = false;
    bool uses_dummy_ = false;

    // Of the block that is being written:
    Block* block_ = nullptr;
    const CodeInfo* code_ = nullptr;
    Expr result_;                 // null: nobody needs it any more
    std::vector<Expr> operands_;  // pushed on the original's call stack
    std::vector<Pushed> pushed_;  // pushed on its value stack
    std::int64_t depth_ = 0;      // entries really on the value stack, from the block's beginning
    int temporaries_ = 0;
};

}  // namespace

std::string quoted(std::string_view text) {
    std::string out = "\"";
    for (char c : text) {
        const unsigned char byte = static_cast<unsigned char>(c);
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (byte < 0x20 || byte > 0x7E) {
            char escape[8];
            std::snprintf(escape, sizeof escape, "\\x%02X", byte);
            out += escape;
        } else {
            out += c;
        }
    }
    return out + "\"";
}

TranslatedScript translate_function(const ItemInfo& info, const GpEntry& entry, std::vector<std::string>& notes) {
    return FunctionTranslator(info, entry, notes).translate();
}

}  // namespace blasto::scripts
