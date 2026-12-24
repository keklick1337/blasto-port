// What the script editor knows about the language of the scripts: the coloured pieces of a line, all commands and
// fields with their descriptions (from src/game/script/commands.def, events.def and src/game/state/fields.def), what
// can be typed at the caret, the call the caret is in, and what is wrong with a text. No interface: the tests drive it
// directly.
#pragma once

#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace blasto::editor::lua {

// ---- Names ----------------------------------------------------------------------------------------------------------

// What stands in front of a name.
enum class Place {
    Global,   // nothing: script, i32, pairs
    Object,   // an object: self:set_anim, game.random, self.object_a.health
    Script,   // the running script: s:wait, s.pc
    Library,  // a table of Lua's library: string.format
};
enum class Kind { Command, Field, Function, Table, Keyword, Word, Script, Bank, Model, Level, Event };

struct Parameter {
    std::string name, kind;  // as commands.def writes them: "script", "label"
};

struct Name {
    std::string name;   // without what is in front
    std::string table;  // Place::Library: "string"
    Place place = Place::Global;
    Kind kind = Kind::Function;
    std::string signature;              // "obj:get_part_center(part) -> result, x, y, z"
    std::string help;                   // sentences; may be empty
    std::vector<Parameter> parameters;  // those that are passed
    bool waits = false;                 // returns true while it waits
};

class Language {
public:
    static const Language& get();

    const Name* find(Place place, std::string_view name) const;
    const Name* find_library(std::string_view table, std::string_view name) const;
    // By what is written: "self:set_anim", "game.random", "s.pc", "string.format", "i32"; null when nothing is known.
    const Name* find_written(std::string_view written) const;
    // Every command and field, function and event, sorted by place and name.
    const std::vector<Name>& all() const { return names_; }

private:
    Language();
    std::vector<Name> names_;
    std::map<std::pair<int, std::string>, std::size_t, std::less<>> index_;  // place and "table.name"
};

bool is_keyword(std::string_view word);

// ---- Colours --------------------------------------------------------------------------------------------------------

enum class Token {
    Text,
    Keyword,
    String,
    Comment,
    Number,
    Command,
    Field,
    Unknown,
    Library,
    Definition,
    Call,
    Object,
};

struct Span {
    int begin = 0, end = 0;  // bytes of the line
    Token kind = Token::Text;
};

// What a line leaves open for the next one: a long string or comment ([[ ]], --[==[ ]==]).
struct LexState {
    int long_level = -1;  // -1 none
    bool long_comment = false;
    bool operator==(const LexState&) const = default;
};

// The coloured pieces of a line; plain text between them is not listed. `state` goes from line to line. Unknown: a
// member of self, game or s that neither the commands nor the fields have, which stops a script when it gets there.
std::vector<Span> tokenize_line(std::string_view line, LexState& state);

// ---- At the caret ---------------------------------------------------------------------------------------------------

// What the disc and the mods have, by name; for texts in quotes.
struct Content {
    std::vector<std::string> scripts, banks, models, levels;
};

struct Completion {
    std::string text;   // replaces what was typed of the word
    std::string label;  // shown; differs for events ("5  hit")
    Kind kind = Kind::Word;
    const Name* name = nullptr;  // its description
};

struct Completions {
    int begin = 0;  // the word that is replaced: [begin, caret)
    std::string partial;
    bool member = false;  // behind a dot or a colon
    std::vector<Completion> items;
};

// What fits at byte `caret`; empty in comments and numbers. Those that start with what was typed come first, then those
// that contain it; upper and lower case are the same. `always`: also where nothing was typed yet.
Completions complete(std::string_view text, int caret, const Content& content, bool always = false,
                     std::size_t limit = 200);

struct CallAt {
    std::string written;  // "self:spawn"
    const Name* name = nullptr;
    bool inside = false;  // the caret is between the parentheses (else on the name)
    int argument = 0;
};
CallAt call_at(std::string_view text, int caret);

// The text in quotes the caret touches, without them; empty when it touches none.
std::string quoted_at(std::string_view text, int caret);

// Where parameter n stands in Name::signature: [begin, end). Empty for none. A last "..." takes all further ones.
std::pair<int, int> parameter_in(const Name& name, int argument);

// ---- Mistakes -------------------------------------------------------------------------------------------------------

struct Problem {
    int line = 0;  // from 1; 0: of the whole text
    std::string text;
    bool error = true;  // else it can run
};

struct Declared {
    std::string name, kind;
};

struct Checked {
    std::vector<Problem> problems;  // the first one is what stops it
    std::vector<Declared> scripts;  // what the text declares
    bool ok() const { return problems.empty() || !problems.front().error; }
};

// Compiles the text and runs its declarations, not the scripts. `chunk`: its name for messages.
Checked check(std::string_view text, const std::string& chunk);

// The line a message of Lua points at ("cop.lua:7: ...", "[string "x"]:7: ..."), 0 = none; and the message without it.
int error_line(std::string_view message);
std::string error_text(std::string_view message);

// ---- New scripts ----------------------------------------------------------------------------------------------------

struct Template {
    const char* id;    // "wait"; its name and description are the texts panels.template.<id> and ....tip
    const char* kind;  // OBJ, GLOBAL, LEVEL, TAGGED, COMMON
    const char* text;  // with NAME for the script's name
};
const std::vector<Template>& templates();
std::string from_template(const Template& what, std::string_view name);
// Whether a script can have this name: 1 to 8 characters, letters, digits and _.
bool valid_script_name(std::string_view name);

}  // namespace blasto::editor::lua
