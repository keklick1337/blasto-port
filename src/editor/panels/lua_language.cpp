#include "editor/panels/lua_language.h"

#include "engine/script/script_state.h"
#include "game/script/script_form.h"
#include "game/script/commands.h"
#include "game/script/script_events.h"
#include "game/state/fields.h"

extern "C" {
#include "lauxlib.h"
#include "lua.h"
}

#include <algorithm>
#include <array>
#include <cctype>
#include <set>
#include <tuple>

namespace blasto::editor::lua {

namespace {

constexpr std::array<std::string_view, 22> kKeywords = {
    "and", "break", "do",  "else", "elseif", "end",    "false",  "for",  "function", "goto",  "if",
    "in",  "local", "nil", "not",  "or",     "repeat", "return", "then", "true",     "until", "while"};

bool ident_start(char c) { return std::isalpha(static_cast<unsigned char>(c)) || c == '_'; }
bool ident_char(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }
bool blank(char c) { return c == ' ' || c == '\t'; }
bool digit(char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }

std::string lower(std::string_view s) {
    std::string out(s);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

// What no .def file says: the script's own functions (script_lua.cpp) and Lua's library as the sandbox leaves it.
struct Fixed {
    Place place;
    Kind kind;
    const char* table;
    const char* signature;
    const char* help;
};
constexpr Fixed kFixed[] = {
    {Place::Global, Kind::Function, "", "script(name, kind, function)",
     "Declares a script. kind: OBJ an actor, LEVEL, TAGGED a surface or part of a level, GLOBAL the game, COMMON a "
     "group of actors."},
    {Place::Global, Kind::Function, "", "at(script, part)",
     "The code of another script of the same module, or of a part of it, for a command that starts code: "
     "self:spawn(at(\"COP\", \"walk\"))."},
    {Place::Global, Kind::Table, "", "part",
     "The parts of this script: function part.hit(self, s) ... end behind the script, self:on_event(part.hit, "
     "event.hit) in it."},
    {Place::Global, Kind::Table, "", "event", "The numbers of the events by name: event.hit is 5."},
    {Place::Global, Kind::Function, "", "i32(x)", "Cuts x to 32 bits, as every number of the original is."},
    {Place::Global, Kind::Function, "", "idiv(a, b)", "Divides towards zero, 32 bits; 0 when b is 0."},
    {Place::Global, Kind::Function, "", "imod(a, b)", "The rest of idiv; 0 when b is 0."},
    {Place::Global, Kind::Function, "", "shl(a, n)", "Shifts left, 32 bits."},
    {Place::Global, Kind::Function, "", "sar(a, n)", "Shifts right and keeps the sign, 32 bits."},
    {Place::Global, Kind::Function, "", "sign(x)", "-1, 0 or 1."},
    {Place::Global, Kind::Function, "", "b2i(x)", "1 for true, 0 for false or nil."},
    {Place::Global, Kind::Field, "", "game",
     "The game: its fields, the player's fields, commands that need no object."},
    {Place::Global, Kind::Field, "", "self", "The object the script belongs to."},
    {Place::Script, Kind::Field, "", "s.pc",
     "Only for a script that looks after its waits itself: where to go on. Others need not touch it."},
    {Place::Script, Kind::Field, "", "s.result", "What the subroutine called by s:call gave back."},
    {Place::Script, Kind::Field, "", "s.subject", "The object commands work on between s:with and s:end_with."},
    {Place::Script, Kind::Command, "", "s:push(values...)", "Adds values behind the script's own: the last is s[-1]."},
    {Place::Script, Kind::Command, "", "s:pop(count)", "Drops the last values."},
    {Place::Script, Kind::Command, "", "s:reserve(count)",
     "Makes sure there are so many values, arguments included; new ones are 0. The first thing a script with "
     "arguments does."},
    {Place::Script, Kind::Command, "", "s:finish()",
     "The script ends, also out of a subroutine. A plain return ends a script too."},
    {Place::Script, Kind::Command, "", "s:become(script)", "Goes on as another script: return s:become(\"NAME\")"},
    {Place::Script, Kind::Command, "", "s:with(object) -> object",
     "Translated code: commands go to another object until s:end_with, also over a wait."},
    {Place::Script, Kind::Command, "", "s:end_with() -> object", "Ends s:with."},
    {Place::Script, Kind::Command, "", "s:call(target, count)",
     "Runs a part as a subroutine, which may wait: s:call(part.walk). The last count values of s:push are its "
     "arguments and are dropped behind it; s.result is what it gave to s:ret."},
    {Place::Script, Kind::Command, "", "s:ret(value)",
     "Ends a subroutine with a result: return s:ret(1). In a script that was not called: ends it."},
    {Place::Script, Kind::Command, "", "s:jump(target)", "Goes on in another part: return s:jump(part.walk)"},
    {Place::Script, Kind::Command, "", "s:hold(value)",
     "Translated code: keeps an unfinished calculation over a wait."},
    {Place::Script, Kind::Command, "", "s:take() -> value", "Translated code: takes back what s:hold kept."},
    {Place::Script, Kind::Command, "", "s:push_ref(object, field)", "Translated code: a reference to a field."},
    {Place::Global, Kind::Function, "", "assert(value, message)",
     "Stops the script with the message when value is false."},
    {Place::Global, Kind::Function, "", "error(message)", "Stops the script with a message."},
    {Place::Global, Kind::Function, "", "ipairs(table)", "For the elements 1, 2, 3 ... of a table."},
    {Place::Global, Kind::Function, "", "next(table, key)", "The entry behind a key."},
    {Place::Global, Kind::Function, "", "pairs(table)", "For all entries of a table, in the same order in every run."},
    {Place::Global, Kind::Function, "", "pcall(function, values...)", "Calls a function and catches its error."},
    {Place::Global, Kind::Function, "", "print(values...)", "Writes to the log."},
    {Place::Global, Kind::Function, "", "select(n, values...)", "The values from the n-th on; \"#\": their number."},
    {Place::Global, Kind::Function, "", "tonumber(text, base)", "A text as a number, or nil."},
    {Place::Global, Kind::Function, "", "tostring(value)", "A value as text."},
    {Place::Global, Kind::Function, "", "type(value)", "\"number\", \"string\", \"table\", ..."},
    {Place::Global, Kind::Table, "", "math", "Lua's mathematics. Without random: use game.random."},
    {Place::Global, Kind::Table, "", "string", "Lua's functions for text."},
    {Place::Global, Kind::Table, "", "table", "Lua's functions for tables."},
    {Place::Global, Kind::Table, "", "utf8", "Lua's functions for UTF-8."},
    {Place::Library, Kind::Function, "math", "math.abs(x)", ""},
    {Place::Library, Kind::Function, "math", "math.max(values...)", ""},
    {Place::Library, Kind::Function, "math", "math.min(values...)", ""},
    {Place::Library, Kind::Function, "math", "math.floor(x)", ""},
    {Place::Library, Kind::Function, "math", "math.ceil(x)", ""},
    {Place::Library, Kind::Function, "math", "math.sqrt(x)", "Not whole: the simulation must stay with whole numbers."},
    {Place::Library, Kind::Function, "math", "math.tointeger(x)", ""},
    {Place::Library, Kind::Function, "math", "math.ult(a, b)", "Compares as numbers without a sign."},
    {Place::Library, Kind::Function, "string", "string.byte(text, from, to)", ""},
    {Place::Library, Kind::Function, "string", "string.char(codes...)", ""},
    {Place::Library, Kind::Function, "string", "string.find(text, pattern, from, plain)", ""},
    {Place::Library, Kind::Function, "string", "string.format(format, values...)", ""},
    {Place::Library, Kind::Function, "string", "string.gmatch(text, pattern)", ""},
    {Place::Library, Kind::Function, "string", "string.gsub(text, pattern, with, count)", ""},
    {Place::Library, Kind::Function, "string", "string.len(text)", ""},
    {Place::Library, Kind::Function, "string", "string.lower(text)", ""},
    {Place::Library, Kind::Function, "string", "string.match(text, pattern, from)", ""},
    {Place::Library, Kind::Function, "string", "string.rep(text, count, between)", ""},
    {Place::Library, Kind::Function, "string", "string.reverse(text)", ""},
    {Place::Library, Kind::Function, "string", "string.sub(text, from, to)", ""},
    {Place::Library, Kind::Function, "string", "string.upper(text)", ""},
    {Place::Library, Kind::Function, "table", "table.concat(table, between, from, to)", ""},
    {Place::Library, Kind::Function, "table", "table.insert(table, at, value)", ""},
    {Place::Library, Kind::Function, "table", "table.move(from, first, last, at, to)", ""},
    {Place::Library, Kind::Function, "table", "table.pack(values...)", ""},
    {Place::Library, Kind::Function, "table", "table.remove(table, at)", ""},
    {Place::Library, Kind::Function, "table", "table.sort(table, less)", ""},
    {Place::Library, Kind::Function, "table", "table.unpack(table, from, to)", ""},
    {Place::Library, Kind::Function, "utf8", "utf8.char(codes...)", ""},
    {Place::Library, Kind::Function, "utf8", "utf8.codepoint(text, from, to)", ""},
    {Place::Library, Kind::Function, "utf8", "utf8.codes(text)", ""},
    {Place::Library, Kind::Function, "utf8", "utf8.len(text, from, to)", ""},
    {Place::Library, Kind::Function, "utf8", "utf8.offset(text, n, from)", ""},
};

struct EventInfo {
    s32 number;
    const char* name;
    const char* meaning;
};
constexpr EventInfo kEvents[] = {
#define BL_SCRIPT_EVENT(number, name, meaning) {number, #name, meaning},
#include "game/script/events.def"
};

std::string number_text(s32 number) {
    if (number < 0x10000) return std::to_string(number);
    char text[16];
    std::snprintf(text, sizeof text, "0x%X", static_cast<unsigned>(number));
    return text;
}

std::string sentence(std::string_view text) {
    std::string out(text);
    if (out.empty()) return out;
    out[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(out[0])));
    if (out.back() != '.' && out.back() != '?') out += '.';
    return out;
}

Name name_of_command(const CommandInfo& info) {
    Name n;
    n.name = info.name;
    n.place = info.scope == CommandScope::Script ? Place::Script : Place::Object;
    n.kind = Kind::Command;
    n.waits = info.flow == CommandFlow::Wait;
    std::string passed, given = info.result == CommandResult::None ? "" : "result";
    std::string_view rest = info.arguments;
    while (!rest.empty()) {
        const std::size_t space = std::min(rest.find(' '), rest.size());
        const std::string_view word = rest.substr(0, space);
        rest.remove_prefix(std::min(space + 1, rest.size()));
        const std::size_t colon = word.find(':');
        if (colon == std::string_view::npos) continue;
        const std::string kind(word.substr(colon + 1));
        const bool many = kind.ends_with("...");
        const std::string name = std::string(word.substr(0, colon)) + (many ? "..." : "");
        const bool out = kind.starts_with("out") || kind.starts_with("vec_out");
        if (!out) {
            passed += (passed.empty() ? "" : ", ") + name;
            n.parameters.push_back({name, many ? kind.substr(0, kind.size() - 3) : kind});
        }
        if (out || kind.starts_with("inout")) {
            if (given.empty()) given = "_";
            given += ", " + name;
        }
    }
    const char* receiver = info.scope == CommandScope::Script ? "s:"
                           : info.scope == CommandScope::Game ? "game."
                                                              : "obj:";
    n.signature = receiver + n.name + "(" + passed + ")" + (given.empty() ? "" : " -> " + given);
    n.help = sentence(info.meaning);
    if (!info.result_meaning.empty())
        n.help += (n.help.empty() ? "" : " ") + ("Result: " + std::string(info.result_meaning) + ".");
    if (info.name == "wait")
        n.help += " s:wait(30) is a second.";
    else if (n.waits)
        n.help += " The script waits here and is asked again in every frame.";
    if (n.waits) n.help += " Local variables are lost over a wait: keep values in fields or in s[-1].";
    return n;
}

Name name_of_fixed(const Fixed& f) {
    Name n;
    const std::string signature = f.signature;
    const std::size_t open = signature.find('(');
    std::string written = signature.substr(0, open);
    if (const std::size_t dot = written.find_last_of(".:"); dot != std::string::npos) written = written.substr(dot + 1);
    n.name = written;
    n.table = f.table;
    n.place = f.place;
    n.kind = f.kind;
    n.signature = signature;
    n.help = f.help;
    if (open != std::string::npos) {
        std::string list = signature.substr(open + 1, signature.find(')') - open - 1);
        for (std::size_t at = 0; at < list.size();) {
            const std::size_t comma = std::min(list.find(',', at), list.size());
            std::string one = list.substr(at, comma - at);
            one.erase(0, one.find_first_not_of(' '));
            n.parameters.push_back({one, one == "script" || one == "target" ? "label" : "value"});
            at = comma + 1;
        }
    }
    return n;
}

}  // namespace

bool is_keyword(std::string_view word) {
    return std::find(kKeywords.begin(), kKeywords.end(), word) != kKeywords.end();
}

// ---- Names ----------------------------------------------------------------------------------------------------------

const Language& Language::get() {
    static const Language language;
    return language;
}

Language::Language() {
    for (const Fixed& f : kFixed) names_.push_back(name_of_fixed(f));
    for (const EventInfo& e : kEvents) {
        Name n;
        n.name = e.name;
        n.place = Place::Library;
        n.table = "event";
        n.kind = Kind::Event;
        n.signature = "event." + n.name + " = " + number_text(e.number);
        n.help = sentence(e.meaning);
        names_.push_back(std::move(n));
    }
    for (const CommandInfo& info : command_infos())
        if (info.scope != CommandScope::Inline) names_.push_back(name_of_command(info));
    for (const FieldInfo& field : fields()) {
        Name n;
        n.name = field.name;
        n.place = Place::Object;
        n.kind = Kind::Field;
        const bool of_game = field.owner == StructId::GameState || field.owner == StructId::PlayerState;
        n.signature = (of_game ? "game." : "obj.") + n.name;
        n.help = std::string(struct_name(field.owner)) + ": " + std::string(field.meaning);
        if (field.meaning.empty()) n.help.resize(n.help.size() - 2);
        names_.push_back(std::move(n));
    }
    std::stable_sort(names_.begin(), names_.end(), [](const Name& a, const Name& b) {
        return std::tie(a.place, a.table, a.name) < std::tie(b.place, b.table, b.name);
    });
    // A name of two commands or of fields of several structures is listed once, with every description.
    std::vector<Name> once;
    for (Name& n : names_) {
        if (!once.empty() && once.back().place == n.place && once.back().table == n.table &&
            once.back().name == n.name) {
            Name& kept = once.back();
            if (n.kind == Kind::Field && kept.kind == Kind::Field && kept.help.find(n.help) == std::string::npos)
                kept.help += "\n" + n.help;
            else if (n.kind != Kind::Field && kept.kind == Kind::Field)
                kept = std::move(n);
            continue;
        }
        once.push_back(std::move(n));
    }
    names_ = std::move(once);
    for (std::size_t i = 0; i < names_.size(); ++i)
        index_[{static_cast<int>(names_[i].place),
                names_[i].table.empty() ? names_[i].name : names_[i].table + "." + names_[i].name}] = i;
}

const Name* Language::find(Place place, std::string_view name) const {
    const auto it = index_.find(std::pair(static_cast<int>(place), std::string(name)));
    return it == index_.end() ? nullptr : &names_[it->second];
}

const Name* Language::find_library(std::string_view table, std::string_view name) const {
    return find(Place::Library, std::string(table) + "." + std::string(name));
}

const Name* Language::find_written(std::string_view written) const {
    const std::size_t dot = written.find_last_of(".:");
    if (dot == std::string_view::npos) return find(Place::Global, written);
    const std::string_view front = written.substr(0, dot), name = written.substr(dot + 1);
    if (front == "s") return find(Place::Script, name);
    if (const Name* table = find(Place::Global, front); table != nullptr && table->kind == Kind::Table)
        return find_library(front, name);
    return find(Place::Object, name);
}

// ---- Colours --------------------------------------------------------------------------------------------------------

namespace {

// "[", "=" * level, "[" at `i`: the level, or -1 when it is not a long bracket.
int long_open_level(std::string_view s, std::size_t i) {
    if (i >= s.size() || s[i] != '[') return -1;
    std::size_t j = i + 1;
    while (j < s.size() && s[j] == '=') ++j;
    return j < s.size() && s[j] == '[' ? static_cast<int>(j - i - 1) : -1;
}

// One past the end of "]", "=" * level, "]" from `i`, or npos.
std::size_t long_close_end(std::string_view s, std::size_t i, int level) {
    for (std::size_t p = i; p < s.size(); ++p) {
        if (s[p] != ']') continue;
        std::size_t j = p + 1;
        int equals = 0;
        while (j < s.size() && s[j] == '=') ++j, ++equals;
        if (equals == level && j < s.size() && s[j] == ']') return j + 1;
    }
    return std::string_view::npos;
}

// The chain of names from `i`: "self.object_a.health", "s:wait".
struct Chain {
    std::vector<std::pair<std::size_t, std::size_t>> parts;
    std::size_t end = 0;
};
Chain chain_from(std::string_view s, std::size_t i) {
    Chain chain;
    for (std::size_t at = i;;) {
        std::size_t j = at;
        while (j < s.size() && ident_char(s[j])) ++j;
        chain.parts.emplace_back(at, j);
        chain.end = j;
        const bool more = j + 1 < s.size() && (s[j] == '.' || s[j] == ':') && ident_start(s[j + 1]);
        if (!more) return chain;
        at = j + 1;
    }
}

}  // namespace

std::vector<Span> tokenize_line(std::string_view s, LexState& state) {
    const Language& language = Language::get();
    std::vector<Span> out;
    const auto push = [&](std::size_t from, std::size_t to, Token kind) {
        out.push_back({static_cast<int>(from), static_cast<int>(to), kind});
    };
    std::size_t i = 0;
    if (state.long_level >= 0) {
        const Token kind = state.long_comment ? Token::Comment : Token::String;
        const std::size_t end = long_close_end(s, 0, state.long_level);
        if (end == std::string_view::npos) {
            if (!s.empty()) push(0, s.size(), kind);
            return out;
        }
        push(0, end, kind);
        state = {};
        i = end;
    }
    while (i < s.size()) {
        const char c = s[i];
        const bool comment = c == '-' && i + 1 < s.size() && s[i + 1] == '-';
        if (const int level = long_open_level(s, comment ? i + 2 : i); level >= 0) {
            const Token kind = comment ? Token::Comment : Token::String;
            const std::size_t end = long_close_end(s, i + (comment ? 4u : 2u) + static_cast<std::size_t>(level), level);
            push(i, std::min(end, s.size()), kind);
            if (end == std::string_view::npos) {
                state = {level, comment};
                return out;
            }
            i = end;
        } else if (comment) {
            push(i, s.size(), Token::Comment);
            return out;
        } else if (c == '"' || c == '\'') {
            std::size_t j = i + 1;
            while (j < s.size() && s[j] != c) j += s[j] == '\\' ? 2 : 1;
            j = std::min(j + 1, s.size());
            push(i, j, Token::String);
            i = j;
        } else if (digit(c) || (c == '.' && i + 1 < s.size() && digit(s[i + 1]))) {
            const bool hex = c == '0' && i + 1 < s.size() && (s[i + 1] == 'x' || s[i + 1] == 'X');
            std::size_t j = i + (hex ? 2 : 0);
            while (j < s.size()) {
                const char d = static_cast<char>(std::tolower(static_cast<unsigned char>(s[j])));
                if (d == (hex ? 'p' : 'e') && j + 1 < s.size() && (s[j + 1] == '+' || s[j + 1] == '-'))
                    j += 2;
                else if (ident_char(d) || (d == '.' && !(j + 1 < s.size() && s[j + 1] == '.')))
                    ++j;
                else
                    break;
            }
            push(i, j, Token::Number);
            i = j;
        } else if (c == ':' && i + 1 < s.size() && s[i + 1] == ':') {
            // ::label::
            std::size_t j = i + 2;
            while (j < s.size() && ident_char(s[j])) ++j;
            if (j > i + 2) push(i + 2, j, Token::Definition);
            i = std::min(j + 2, s.size());
        } else if (ident_start(c)) {
            std::size_t j = i + 1;
            while (j < s.size() && ident_char(s[j])) ++j;
            const std::string_view word = s.substr(i, j - i);
            const bool member = i > 0 && ((s[i - 1] == '.' && !(i > 1 && s[i - 2] == '.')) || s[i - 1] == ':');
            if (!member && is_keyword(word)) {
                push(i, j, Token::Keyword);
                i = j;
                if (word != "function" && word != "goto") continue;
                // The name that is defined ("function a.b:c(") or jumped to.
                while (i < s.size() && blank(s[i])) ++i;
                if (i < s.size() && ident_start(s[i])) {
                    const Chain chain = chain_from(s, i);
                    push(i, chain.end, Token::Definition);
                    i = chain.end;
                }
                continue;
            }
            const Chain chain = chain_from(s, i);
            std::size_t after = chain.end;
            while (after < s.size() && blank(s[after])) ++after;
            const bool called = after < s.size() && (s[after] == '(' || s[after] == '"' || s[after] == '\'' ||
                                                     s[after] == '{' || long_open_level(s, after) >= 0);
            const auto part = [&](std::size_t n) {
                return s.substr(chain.parts[n].first, chain.parts[n].second - chain.parts[n].first);
            };
            Place place = Place::Object;
            std::size_t first = 0;
            bool certain = false;  // what follows is an object of the game for sure
            std::string table;
            if (!member) {
                const Name* global = language.find(Place::Global, part(0));
                first = 1;
                if (part(0) == "s") {
                    place = Place::Script;
                    certain = true;
                    push(chain.parts[0].first, chain.parts[0].second, Token::Object);
                } else if (part(0) == "self" || part(0) == "game") {
                    certain = true;
                    push(chain.parts[0].first, chain.parts[0].second, Token::Object);
                } else if (global != nullptr && (chain.parts.size() == 1 ? called || global->kind == Kind::Table
                                                                         : global->kind == Kind::Table)) {
                    push(chain.parts[0].first, chain.parts[0].second, Token::Library);
                    // The parts are the script's own names.
                    if (global->kind == Kind::Table)
                        place = Place::Library, table = global->name, certain = table != "part";
                } else if (chain.parts.size() == 1 && called) {
                    push(chain.parts[0].first, chain.parts[0].second, Token::Call);
                }
            }
            for (std::size_t n = first; n < chain.parts.size(); ++n) {
                const Name* name =
                    place == Place::Library ? language.find_library(table, part(n)) : language.find(place, part(n));
                const bool last = n + 1 == chain.parts.size();
                if (name != nullptr)
                    push(chain.parts[n].first, chain.parts[n].second,
                         place == Place::Library       ? Token::Library
                         : name->kind == Kind::Command ? Token::Command
                                                       : Token::Field);
                else if (certain)
                    push(chain.parts[n].first, chain.parts[n].second, Token::Unknown);
                else if (last && called)
                    push(chain.parts[n].first, chain.parts[n].second, Token::Call);
                place = Place::Object;  // a field of an object names an object again
            }
            i = chain.end;
        } else {
            ++i;
        }
    }
    return out;
}

// ---- At the caret ---------------------------------------------------------------------------------------------------

namespace {

// Calls fn(begin of the line, line, state before it) for every line.
template <typename Fn>
void each_line(std::string_view text, Fn&& fn) {
    for (std::size_t begin = 0; begin <= text.size();) {
        const std::size_t end = std::min(text.find('\n', begin), text.size());
        if (!fn(begin, text.substr(begin, end - begin))) return;
        begin = end + 1;
    }
}

// The piece of colour the caret is in; Text when it is in none.
Span span_at(std::string_view text, std::size_t caret) {
    Span found;
    LexState state;
    each_line(text, [&](std::size_t begin, std::string_view line) {
        const bool open_before = state.long_level >= 0;
        const auto spans = tokenize_line(line, state);
        if (caret > begin + line.size()) return true;
        const int column = static_cast<int>(caret - begin);
        for (const Span& s : spans) {
            const bool from_above = open_before && s.begin == 0;
            // Behind the closing quote the caret is outside again; behind a comment it is not.
            const bool closed = s.kind == Token::String && column == s.end && s.end - s.begin > 1;
            if ((from_above || column > s.begin) && column <= s.end && !closed)
                found = {static_cast<int>(begin) + s.begin, static_cast<int>(begin) + s.end, s.kind};
        }
        return false;
    });
    return found;
}

std::size_t clamp_caret(std::string_view text, int caret) {
    return static_cast<std::size_t>(std::clamp(caret, 0, static_cast<int>(text.size())));
}

// The names joined by dots and colons that end at `end`: "self.object_a" before a dot. Empty when it hangs on something
// else, such as the result of a call.
std::string chain_before(std::string_view text, std::size_t end) {
    std::size_t at = end;
    for (;;) {
        std::size_t begin = at;
        while (begin > 0 && ident_char(text[begin - 1])) --begin;
        if (begin == at || !ident_start(text[begin])) return {};
        at = begin;
        const bool joined = at > 1 && (text[at - 1] == '.' || text[at - 1] == ':') && text[at - 2] != '.';
        if (!joined) return std::string(text.substr(at, end - at));
        --at;
    }
}

int rank_of(std::string_view word, std::string_view partial, std::string_view partial_low) {
    if (partial.empty() || word.starts_with(partial)) return 0;
    const std::string low = lower(word);
    if (low.starts_with(partial_low)) return 1;
    return low.find(partial_low) != std::string::npos ? 2 : 3;
}

}  // namespace

Completions complete(std::string_view text, int caret_at, const Content& content, bool always, std::size_t limit) {
    const Language& language = Language::get();
    const std::size_t caret = clamp_caret(text, caret_at);
    Completions out;
    out.begin = static_cast<int>(caret);
    const Span span = span_at(text, caret);
    std::vector<Completion> found;
    std::set<std::string> seen;
    const auto add = [&](std::string word, std::string label, Kind kind, const Name* name) {
        if (!seen.insert(word).second) return;
        found.push_back({std::move(word), std::move(label), kind, name});
    };
    const auto add_names = [&](const std::vector<std::string>& names, Kind kind) {
        for (const std::string& name : names) add(name, name, kind, nullptr);
    };

    const CallAt call = call_at(text, caret_at);
    const Parameter* parameter = nullptr;
    if (call.inside && call.name != nullptr && !call.name->parameters.empty()) {
        const auto& all = call.name->parameters;
        if (static_cast<std::size_t>(call.argument) < all.size())
            parameter = &all[static_cast<std::size_t>(call.argument)];
    }

    if (span.kind == Token::Comment) return out;
    if (span.kind == Token::String) {
        if (parameter == nullptr) return out;
        const std::size_t begin = static_cast<std::size_t>(span.begin) + 1;
        if (caret < begin) return out;
        out.begin = static_cast<int>(begin);
        out.partial = std::string(text.substr(begin, caret - begin));
        const std::string& name = parameter->name;
        if (parameter->kind == "label" || name == "script")
            add_names(content.scripts, Kind::Script);
        else if (name == "bank")
            add_names(content.banks, Kind::Bank);
        else if (name == "model")
            add_names(content.models, Kind::Model);
        else if (name == "level" || name == "level_name")
            add_names(content.levels, Kind::Level);
        if (out.partial.empty() && !always && found.empty()) return out;
    } else {
        std::size_t begin = caret;
        while (begin > 0 && ident_char(text[begin - 1])) --begin;
        if (begin < caret && !ident_start(text[begin])) return out;  // a number
        out.begin = static_cast<int>(begin);
        out.partial = std::string(text.substr(begin, caret - begin));
        const char before = begin > 0 ? text[begin - 1] : '\0';
        const char before2 = begin > 1 ? text[begin - 2] : '\0';
        out.member = (before == '.' && before2 != '.') || (before == ':' && before2 != ':');
        if (out.partial.empty() && !out.member && !always) return out;
        if (out.member) {
            const std::string front = chain_before(text, begin - 1);
            const Name* table = language.find(Place::Global, front);
            const bool library = table != nullptr && table->kind == Kind::Table;
            for (const Name& n : language.all()) {
                const bool fits = library        ? n.place == Place::Library && n.table == front
                                  : front == "s" ? n.place == Place::Script
                                                 : n.place == Place::Object;
                // Behind a colon only what can be called; behind a dot on `game` commands too: game.random(10).
                if (!fits || (before == ':' && n.kind != Kind::Command)) continue;
                if (!library && before == '.' && n.kind == Kind::Command && !n.signature.starts_with("game.")) continue;
                if (!library && before == '.' && n.kind == Kind::Command && front != "game") continue;
                add(n.name, n.name, n.kind, &n);
            }
        } else {
            if (parameter != nullptr && parameter->name == "event") {
                for (const EventInfo& e : kEvents) {
                    if (rank_of(e.name, out.partial, lower(out.partial)) < 3)
                        add(std::string("event.") + e.name, e.name + ("  " + number_text(e.number)), Kind::Event,
                            language.find_library("event", e.name));
                }
            }
            for (const Name& n : language.all())
                if (n.place == Place::Global) add(n.name, n.name, n.kind, &n);
            add("s", "s", Kind::Field, nullptr);
            for (const std::string_view word : kKeywords)
                add(std::string(word), std::string(word), Kind::Keyword, nullptr);
            // The words of the text itself.
            LexState state;
            each_line(text, [&](std::size_t at, std::string_view line) {
                const auto spans = tokenize_line(line, state);
                std::size_t next = 0;
                for (std::size_t i = 0; i < line.size();) {
                    while (next < spans.size() && static_cast<std::size_t>(spans[next].end) <= i) ++next;
                    const bool skipped = next < spans.size() && static_cast<std::size_t>(spans[next].begin) <= i &&
                                         spans[next].kind != Token::Definition && spans[next].kind != Token::Call;
                    if (skipped) {
                        i = static_cast<std::size_t>(spans[next].end);
                    } else if (!ident_start(line[i])) {
                        ++i;
                    } else {
                        std::size_t end = i;
                        while (end < line.size() && ident_char(line[end])) ++end;
                        if (at + i != begin)
                            add(std::string(line.substr(i, end - i)), std::string(line.substr(i, end - i)), Kind::Word,
                                nullptr);
                        i = end;
                    }
                }
                return true;
            });
        }
    }

    const std::string low = lower(out.partial);
    std::vector<std::pair<int, std::size_t>> order;
    for (std::size_t i = 0; i < found.size(); ++i) {
        // Events are looked for by their name, which stands in the label.
        const int rank = found[i].kind == Kind::Event ? 0 : rank_of(found[i].text, out.partial, low);
        if (rank < 3) order.emplace_back(rank, i);
    }
    std::stable_sort(order.begin(), order.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (const auto& [rank, i] : order) {
        if (out.items.size() >= limit) break;
        out.items.push_back(std::move(found[i]));
    }
    return out;
}

CallAt call_at(std::string_view text, int caret_at) {
    const Language& language = Language::get();
    const std::size_t caret = clamp_caret(text, caret_at);
    CallAt out;
    // Backwards over the lines before, a few at most; texts in quotes and comments are blanked first.
    std::size_t from = caret > 3000 ? text.find('\n', caret - 3000) : 0;
    if (from == std::string_view::npos || from > caret) from = 0;
    std::string code(text.substr(from, caret - from));
    {
        LexState state;
        std::string blanked = code;
        each_line(code, [&](std::size_t begin, std::string_view line) {
            for (const Span& s : tokenize_line(line, state))
                if (s.kind == Token::String || s.kind == Token::Comment)
                    std::fill(blanked.begin() + static_cast<std::ptrdiff_t>(begin) + s.begin,
                              blanked.begin() + static_cast<std::ptrdiff_t>(begin) + s.end, '_');
            return true;
        });
        code = std::move(blanked);
    }
    int depth = 0, commas = 0, blocks = 0;
    for (std::size_t p = code.size(); p > 0; --p) {
        const char c = code[p - 1];
        if (depth == 0 && ident_char(c)) {
            std::size_t begin = p;
            while (begin > 0 && ident_char(code[begin - 1])) --begin;
            const std::string_view word = std::string_view(code).substr(begin, p - begin);
            if (word == "end") ++blocks;
            // The caret is in the body of a function or in another block, not in an argument of what is around it.
            else if ((word == "function" || word == "if" || word == "do") && --blocks < 0)
                break;
            p = begin + 1;
            continue;
        }
        if (c == ')' || c == '}' || c == ']') {
            ++depth;
        } else if (c == '{' || c == '[') {
            if (depth == 0)
                commas = 0;  // inside a table or an index: the commas were its own
            else
                --depth;
        } else if (c == ',' && depth == 0) {
            ++commas;
        } else if (c == '(') {
            if (depth > 0) {
                --depth;
                continue;
            }
            std::size_t end = p - 1;
            while (end > 0 && blank(code[end - 1])) --end;
            std::size_t begin = end;
            while (begin > 0 && (ident_char(code[begin - 1]) || code[begin - 1] == '.' || code[begin - 1] == ':'))
                --begin;
            const std::string written = code.substr(begin, end - begin);
            if (!written.empty() && !is_keyword(written) && written != "function") {
                out.written = written;
                out.name = language.find_written(written);
                out.inside = true;
                out.argument = commas;
                return out;
            }
            if (written == "function") break;
            commas = 0;
        }
    }
    std::size_t end = caret;
    while (end < text.size() && ident_char(text[end])) ++end;
    std::size_t begin = caret;
    while (begin > 0 && (ident_char(text[begin - 1]) || ((text[begin - 1] == '.' || text[begin - 1] == ':') &&
                                                         begin > 1 && ident_char(text[begin - 2]))))
        --begin;
    if (end > begin && (ident_start(text[begin]))) {
        out.written = std::string(text.substr(begin, end - begin));
        out.name = language.find_written(out.written);
    }
    return out;
}

std::string quoted_at(std::string_view text, int caret_at) {
    const std::size_t caret = clamp_caret(text, caret_at);
    LexState state;
    std::string found;
    each_line(text, [&](std::size_t begin, std::string_view line) {
        const auto spans = tokenize_line(line, state);
        if (caret > begin + line.size()) return true;
        const int column = static_cast<int>(caret - begin);
        for (const Span& s : spans)
            if (s.kind == Token::String && column >= s.begin && column <= s.end && s.end - s.begin >= 2 &&
                line[static_cast<std::size_t>(s.begin)] != '[')
                found = std::string(
                    line.substr(static_cast<std::size_t>(s.begin) + 1, static_cast<std::size_t>(s.end - s.begin) - 2));
        return false;
    });
    return found;
}

std::pair<int, int> parameter_in(const Name& name, int argument) {
    if (name.parameters.empty() || argument < 0) return {0, 0};
    std::size_t n = static_cast<std::size_t>(argument);
    if (n >= name.parameters.size()) {
        if (!name.parameters.back().name.ends_with("...")) return {0, 0};
        n = name.parameters.size() - 1;
    }
    std::size_t at = name.signature.find('(');
    if (at == std::string::npos) return {0, 0};
    ++at;
    for (std::size_t i = 0; i < n; ++i) at += name.parameters[i].name.size() + 2;
    return {static_cast<int>(at), static_cast<int>(at + name.parameters[n].name.size())};
}

// ---- Mistakes -------------------------------------------------------------------------------------------------------

int error_line(std::string_view m) {
    std::size_t from = 0;
    if (m.starts_with("[string \""))
        if (const std::size_t close = m.find("\"]"); close != std::string_view::npos) from = close + 2;
    for (std::size_t p = m.find(':', from); p != std::string_view::npos; p = m.find(':', p + 1)) {
        std::size_t j = p + 1;
        int line = 0;
        while (j < m.size() && digit(m[j]) && line < 100000000) line = line * 10 + (m[j++] - '0');
        if (j > p + 1 && j < m.size() && m[j] == ':') return line;
    }
    return 0;
}

std::string error_text(std::string_view m) {
    const int line = error_line(m);
    if (line == 0) return std::string(m);
    const std::string mark = ":" + std::to_string(line) + ":";
    std::size_t at = m.find(mark) + mark.size();
    while (at < m.size() && m[at] == ' ') ++at;
    const std::size_t end = std::min(m.find('\n', at), m.size());  // without the call chain
    return std::string(m.substr(at, end - at));
}

Checked check(std::string_view text, const std::string& chunk) {
    Checked out;
    sh::script::Options options;
    options.name = "check";
    options.log = [](int, const std::string&) {};
    options.instruction_budget = 1'000'000;
    sh::script::State state(std::move(options));
    if (!state.valid()) return out;
    const luaL_Reg kDeclarations[] = {
        {"script",
         [](lua_State* L) {
             auto& declared = *static_cast<std::vector<Declared>*>(lua_touserdata(L, lua_upvalueindex(1)));
             const std::string name = luaL_checkstring(L, 1), kind = luaL_checkstring(L, 2);
             luaL_checktype(L, 3, LUA_TFUNCTION);
             declared.push_back({name, kind});
             return 0;
         }},
        {"__part", [](lua_State*) { return 0; }},
        {"module", [](lua_State*) { return 0; }},
        {nullptr, nullptr}};
    state.add_functions("", kDeclarations, &out.scripts);
    // Numbers are objects in the scripts; what a file does with them while it is read is not to be reported here.
    const auto file = ScriptFile::read(text);
    if (!file) {
        out.problems.push_back(
            {std::atoi(file.error().c_str()), file.error().substr(file.error().find(' ') + 1), true});
        return out;
    }
    std::size_t places = 0;
    for (const ScriptForm& form : file.value().scripts()) places += static_cast<std::size_t>(form.points);
    if (const auto ran = state.run(file.value().text(std::vector<s32>(places)), chunk); !ran)
        out.problems.push_back({error_line(ran.error()), error_text(ran.error()), true});

    int number = 0;
    LexState lex;
    std::set<std::string> told;
    each_line(text, [&](std::size_t, std::string_view line) {
        ++number;
        for (const Span& s : tokenize_line(line, lex)) {
            if (s.kind != Token::Unknown) continue;
            const std::string word(
                line.substr(static_cast<std::size_t>(s.begin), static_cast<std::size_t>(s.end - s.begin)));
            if (told.insert(word).second) out.problems.push_back({number, word, false});
        }
        return true;
    });
    return out;
}

// ---- New scripts ----------------------------------------------------------------------------------------------------

const std::vector<Template>& templates() {
    static const std::vector<Template> all = {
        {"wait", "OBJ",
         R"lua(-- Runs on an object: self is the actor. Another script starts it with obj:spawn("NAME").
script("NAME", "OBJ", function(self, s)
    while true do
        self.rot_y = self.rot_y + 64  -- 4096 is a full turn
        s:wait(1)                     -- 30 frames are a second
    end
end)
)lua"},
        {"event", "OBJ",
         R"lua(-- Something happened to the object. Another script asks for it: obj:on_event("NAME", event.hit) runs this once
-- when the object is hit, obj:on_event("NAME", event.hit, 1) every time.
script("NAME", "OBJ", function(self, s)
    s:reserve(1)
    local other = s[-1]  -- who did it
    if other == game.player then self:play_sound("amfx", 3) end
end)
)lua"},
        {"replace", "OBJ",
         R"lua(-- A script with the name of one of the game's takes its place everywhere it is started by name.
script("NAME", "OBJ", function(self, s)
    -- The arguments of spawn or of an event: the last one is s[-1].
    s:reserve(1)
end)
)lua"},
        {"game", "GLOBAL",
         R"lua(-- Runs on the game itself: self and game are the same.
script("NAME", "GLOBAL", function(self, s)
    game.player.health = 6000
end)
)lua"},
        {"part", "TAGGED",
         R"lua(-- Runs on a surface or a part of a level.
script("NAME", "TAGGED", function(self, s)
    self:set_part_color(1, 128, 32, 32)
end)
)lua"},
        {"level", "LEVEL",
         R"lua(-- Runs on a level.
script("NAME", "LEVEL", function(self, s)
end)
)lua"},
    };
    return all;
}

std::string from_template(const Template& what, std::string_view name) {
    std::string out = what.text;
    for (std::size_t at = 0; (at = out.find("NAME", at)) != std::string::npos; at += name.size())
        out.replace(at, 4, name);
    return out;
}

bool valid_script_name(std::string_view name) {
    return !name.empty() && name.size() <= 8 && std::all_of(name.begin(), name.end(), ident_char);
}

}  // namespace blasto::editor::lua
