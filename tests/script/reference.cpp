#include "reference.h"

namespace blasto::test {

using scripts::GpArg;
using scripts::GpInstruction;

namespace {

s32 wrap(s64 value) { return static_cast<s32>(static_cast<u32>(static_cast<u64>(value))); }
s32 divide(s32 a, s32 b) { return b == 0 ? 0 : wrap(static_cast<s64>(a) / b); }  // the port's rule for zero
s32 modulo(s32 a, s32 b) { return b == 0 ? 0 : wrap(static_cast<s64>(a) % b); }
s32 left(s32 a, s32 b) { return static_cast<s32>(static_cast<u32>(a) << (b & 31)); }  // sllv, srav use five bits
s32 right(s32 a, s32 b) { return a >> (b & 31); }

}  // namespace

s32 Reference::load(const Place& place) const {
    switch (place.kind) {
        case Place::Kind::Field: {
            const auto it = objects.find(place.object);
            return it == objects.end() ? 0 : it->second.read(place.at, place.size);
        }
        case Place::Kind::Stack: {
            if (place.at < 0 || place.at >= static_cast<int>(values.size())) return 0;
            const s32 value = values[static_cast<std::size_t>(place.at)].value;
            return place.size == 2 ? static_cast<s16>(value) : value;
        }
        case Place::Kind::None:
            break;
    }
    return 0;
}

void Reference::store(const Place& place, s32 value) {
    if (place.kind == Place::Kind::Field) {
        const auto it = objects.find(place.object);
        if (it != objects.end()) it->second.write(place.at, place.size, value);
    } else if (place.kind == Place::Kind::Stack && place.at >= 0 && place.at < static_cast<int>(values.size())) {
        Entry& target = values[static_cast<std::size_t>(place.at)];
        if (target.variable.kind == Place::Kind::None) {
            target.value = value;
        } else if (target.variable.kind == Place::Kind::Stack) {
            if (target.variable.at < static_cast<int>(values.size())) {
                values[static_cast<std::size_t>(target.variable.at)].value = value;
            }
        } else {
            store(target.variable, value);
        }
    }
}

s32 Reference::pop_call() {
    if (calls.empty()) return 0;
    const s32 value = calls.back();
    calls.pop_back();
    return value;
}

Place Reference::place_of(const GpArg& arg) const {
    Place place;
    if (!arg.is_variable()) return place;
    place.size = arg.type == GpArg::Type::Half ? 2 : 4;
    if (arg.value < 0) {
        place.kind = Place::Kind::Stack;
        place.at = static_cast<int>(values.size()) + arg.value;
        return place;
    }
    place.kind = Place::Kind::Field;
    place.object = current_;
    place.at = (arg.value & 0xFFFF) + 0x10;
    if ((arg.value >> 16) != 0) {
        place.object = load({Place::Kind::Field, current_, place.at, 4});
        place.at = (arg.value >> 16) + 0x10;
    }
    return place;
}

bool Reference::run(int limit) {
    if ((flags & 4) != 0 && --wait_frames > 0) return true;
    current_ = subject != 0 ? subject : owner;
    while (true) {
        if (--limit < 0) return false;
        const bool in_common = pc >= scripts::kCommonCode;
        const auto& words = (in_common ? code.common : code.item)->code;
        const int base = in_common ? scripts::kCommonCode : 0;
        const auto decoded = scripts::decode(words, pc - base);
        if (!decoded) return false;
        const GpInstruction& in = decoded.value();
        executed.insert(pc);
        next_ = in.next + base;
        pops_ = in.pops;
        std::vector<ReferenceArg> args;
        for (const GpArg& arg : in.args) {
            undefined |= arg.is_variable() && arg.value < -static_cast<s32>(values.size());
            const Place place = place_of(arg);
            s32 value = arg.value;
            if (arg.type == GpArg::Type::Label && arg.value < scripts::kCommonCode) value += base;
            if (arg.is_variable()) value = load(place);
            args.push_back({&arg, value, place});
        }
        const int r = execute(in, args);
        if (r == 1) return true;
        pc = r == 2 ? next_ : -r;
        for (; pops_ > 0; --pops_) {
            if (!values.empty()) values.pop_back();
        }
    }
}

int Reference::execute(const GpInstruction& in, std::vector<ReferenceArg>& args) {
    const auto arg = [&](std::size_t i) { return i < args.size() ? args[i].value : 0; };
    const auto store_result = [&] { store(args[0].place, result); };
    const auto pushed = [&](s32 value) {
        result = value;
        push(value);
        return 2;
    };
    const auto set = [&](s32 value) {
        result = value;
        return 2;
    };
    const s64 r = result;
    switch (in.command) {
        case 253:
            store_result();
            push(result);
            return 2;
        case 261:
            result = wrap(r + arg(0));
            store_result();
            push(result);
            return 2;
        case 274:
            result = left(arg(0), result);
            store_result();
            return 2;
        case 275:
            result = right(arg(0), result);
            store_result();
            return 2;
        case 276:
            store_result();
            return 2;
        case 277:
            result |= arg(0);
            store_result();
            return 2;
        case 278:
            result ^= arg(0);
            store_result();
            return 2;
        case 279:
            result &= arg(0);
            store_result();
            return 2;
        case 281:
            result = wrap(r * arg(0));
            store_result();
            return 2;
        case 282:
            result = divide(arg(0), result);
            store_result();
            return 2;
        case 283:
            result = wrap(arg(0) - r);
            store_result();
            return 2;
        case 284:
            result = wrap(r + arg(0));
            store_result();
            return 2;
        case 292:
            return pushed(wrap(-r));
        case 293:
            return pushed(result == 0);
        case 300:
            return set(result == 0);
        case 301:
            return set(~result);
        case 302:
            return set((result > 0) - (result < 0));
        case 303:
            return set(result < 0 ? wrap(-r) : result);
        case 304:
            return set(wrap(-r));
        case 318:
            return pushed(result | pop_call());
        case 319:
            return pushed(result & pop_call());
        case 320:
            return pushed(divide(pop_call(), result));
        case 321:
            return pushed(wrap(r * pop_call()));
        case 322:
            return pushed(wrap(pop_call() - r));
        case 323:
            return pushed(wrap(r + pop_call()));
        case 346:
            return pushed(modulo(result, arg(0)));
        case 349:
            return pushed(result ^ arg(0));
        case 350:
            return pushed(result | arg(0));
        case 351:
            return pushed(result & arg(0));
        case 352:
            return pushed(divide(result, arg(0)));
        case 353:
            return pushed(wrap(r * arg(0)));
        case 354:
            return pushed(wrap(r - arg(0)));
        case 355:
            return pushed(wrap(r + arg(0)));
        case 360:
            return pushed(left(result, arg(0)));
        case 361:
            return pushed(right(result, arg(0)));
        case 366: {  // the entry keeps the address of the variable
            result = arg(0);
            Place variable = args[0].place;
            if (variable.kind == Place::Kind::Stack) {
                const bool exists = variable.at >= 0 && variable.at < static_cast<int>(values.size());
                if (exists && values[static_cast<std::size_t>(variable.at)].variable.kind != Place::Kind::None) {
                    variable = values[static_cast<std::size_t>(variable.at)].variable;
                } else if (!exists) {
                    variable = {};
                }
            }
            values.push_back({result, variable});
            return 2;
        }
        case 369:
            return set(std::min(pop_call(), result));
        case 370:
            return set(std::max(pop_call(), result));
        case 373:
            return set(result < pop_call());
        case 374:
            return set(pop_call() < result);
        case 375:
            return set(result ^ pop_call());
        case 376:
            return set(result | pop_call());
        case 377:
            return set(result & pop_call());
        case 378:
            return set(divide(pop_call(), result));
        case 379:
            return set(wrap(r * pop_call()));
        case 380:
            return set(wrap(pop_call() - r));
        case 381:
            return set(wrap(r + pop_call()));
        case 382:
            return set(!(result < pop_call()));
        case 383:
            return set(!(pop_call() < result));
        case 385:
            return set(right(pop_call(), result));
        case 386:
            return set(result != pop_call());
        case 387:
            return set(result == pop_call());
        case 388:
            return set(result | pop_call());
        case 389: {
            const s32 operand = pop_call();
            return set(result != 0 ? operand != 0 : 0);
        }
        case 393:
            return set(std::min(result, arg(0)));
        case 397:
            return set(modulo(result, arg(0)));
        case 398:
            return set(result > arg(0));
        case 399:
            return set(result < arg(0));
        case 401:
            return set(result | arg(0));
        case 402:
            return set(result & arg(0));
        case 403:
            return set(divide(result, arg(0)));
        case 404:
            return set(wrap(r * arg(0)));
        case 405:
            return set(wrap(r - arg(0)));
        case 406:
            return set(wrap(r + arg(0)));
        case 407:
            store(args[0].place, wrap(static_cast<s64>(arg(0)) - 1));
            return 2;
        case 408:
            store(args[0].place, wrap(static_cast<s64>(arg(0)) + 1));
            return 2;
        case 409:
            return set(result <= arg(0));
        case 410:
            return set(result >= arg(0));
        case 411:
            return set(left(result, arg(0)));
        case 412:
            return set(right(result, arg(0)));
        case 413:
            return set(result != arg(0));
        case 414:
            return set(result == arg(0));
        case 415:
            return set(result != 0 || arg(0) != 0);
        case 416:
            return set(result != 0 && arg(0) != 0);
        case 417:
            return set(arg(0));
        case 418: {
            s32 count = arg(0) - (calls.empty() ? static_cast<s32>(values.size()) : calls.back());
            if (count >= 0 && !calls.empty()) calls.back() = arg(0);
            for (; count > 0; --count) push(0);
            return 2;
        }
        case 419:
            push(result);
            return 2;
        case 420:
            return result != arg(0) ? -arg(1) : 2;
        case 421:
            calls.push_back(result);
            return 2;
        case 662:
            subject = pop_call();
            current_ = subject != 0 ? subject : owner;
            return 2;
        case 663:
            calls.push_back(subject);
            subject = arg(0);
            current_ = subject;
            return 2;
        case 675:
            return result == 0 ? -arg(0) : 2;
        case 679:
            calls.push_back(next_);
            calls.push_back(pops_);
            pops_ = 0;
            return -arg(0);
        case 680:
            store(args[0].place, pop_call());
            return 2;
        case 681:
            calls.push_back(arg(0));
            return 2;
        case 683:
            if (calls.empty()) {
                pops_ = 0;
                flags |= 1;
                return 1;
            }
            if (!args.empty()) result = arg(0);
            pops_ += pop_call();
            return -pop_call();
        case 687: {
            if ((flags & 4) != 0) {
                flags &= ~4;
                return 2;
            }
            wait_frames = static_cast<s16>(std::min(arg(0), 0x7FFF));
            if (wait_frames == 0) return 2;
            flags |= 4;
            return 1;
        }
        case 688:
            if (in.args[0].type != GpArg::Type::Name) return -arg(0);
            if (!find_script(in.args[0].text, code, entry)) {
                flags |= 1;
                return 1;
            }
            return -code.item->entries[static_cast<std::size_t>(entry)].start;
        default:
            return on_command(in, args) ? 1 : 2;
    }
}

}  // namespace blasto::test
