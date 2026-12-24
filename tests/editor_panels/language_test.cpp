#include "editor/panels/lua_language.h"
#include "framework/sh_test.h"

#include <algorithm>

using namespace blasto::editor::lua;

namespace {

Token kind_of(std::string_view line, std::string_view word) {
    LexState state;
    const auto at = static_cast<int>(line.find(word));
    for (const Span& s : tokenize_line(line, state))
        if (s.begin == at && s.end == at + static_cast<int>(word.size())) return s.kind;
    return Token::Text;
}

// The text with the caret where the | stands.
std::pair<std::string, int> at_bar(std::string text) {
    const std::size_t at = text.find('|');
    text.erase(at, 1);
    return {text, static_cast<int>(at)};
}

bool offers(const Completions& c, std::string_view text) {
    return std::any_of(c.items.begin(), c.items.end(), [&](const Completion& i) { return i.text == text; });
}

Completions completed(const std::string& text, bool always = false) {
    static const Content content{{"COP", "COPDIE"}, {"AMFX"}, {"BLASTO"}, {"SPORT1"}};
    const auto [code, caret] = at_bar(text);
    return complete(code, caret, content, always);
}

}  // namespace

SH_TEST(every_command_and_field_is_known) {
    const Language& language = Language::get();
    SH_CHECK(language.all().size() > 400);
    const Name* spawn = language.find_written("self:spawn");
    SH_CHECK(spawn != nullptr && spawn->kind == Kind::Command && !spawn->signature.empty());
    SH_CHECK(language.find_written("game.player") != nullptr);
    SH_CHECK(language.find_written("s:wait") != nullptr);
    SH_CHECK(language.find_written("string.format") != nullptr);
    SH_CHECK(language.find_written("self:no_such_command") == nullptr);
}

SH_TEST(colours) {
    SH_CHECK(kind_of("local a = 1 -- note", "local") == Token::Keyword);
    SH_CHECK(kind_of("local a = 0x1F -- note", "0x1F") == Token::Number);
    SH_CHECK(kind_of("local a = 1 -- note", "-- note") == Token::Comment);
    SH_CHECK(kind_of("self:spawn(\"A--B\")", "\"A--B\"") == Token::String);
    SH_CHECK(kind_of("self:spawn(\"A\")", "spawn") == Token::Command);
    SH_CHECK(kind_of("self.rot_y = 1", "rot_y") == Token::Field);
    SH_CHECK(kind_of("self.rot_yy = 1", "rot_yy") == Token::Unknown);
    SH_CHECK(kind_of("self:spwan(\"A\")", "spwan") == Token::Unknown);
    SH_CHECK(kind_of("::again::", "again") == Token::Definition);
    SH_CHECK(kind_of("goto again", "again") == Token::Definition);
    SH_CHECK(kind_of("function part.hit(self, s)", "part.hit") == Token::Definition);
    SH_CHECK(kind_of("self:spawn(part.hit)", "hit") != Token::Unknown);
    SH_CHECK(kind_of("x = event.hit", "hit") == Token::Library);
    SH_CHECK(kind_of("x = event.hitt", "hitt") == Token::Unknown);
    SH_CHECK(kind_of("own.thing = 1", "thing") == Token::Text);  // no object of the game for sure
    LexState state;
    (void)tokenize_line("a = [==[ long", state);
    SH_CHECK(state.long_level == 2 && !state.long_comment);
    const auto middle = tokenize_line("self:spawn ]] still", state);
    SH_CHECK(middle.size() == 1 && middle[0].kind == Token::String);
    (void)tokenize_line("end ]==] local", state);
    SH_CHECK(state.long_level == -1);
}

SH_TEST(completion) {
    const Completions commands = completed("self:set_a|");
    SH_CHECK(commands.member && commands.partial == "set_a" && offers(commands, "set_anim"));
    SH_CHECK(!commands.items.empty() && commands.items[0].text.starts_with("set_a"));
    SH_CHECK(offers(completed("self.ro|"), "rot_y"));
    SH_CHECK(offers(completed("loc|"), "local"));
    SH_CHECK(offers(completed("local distance = 1\ndis|"), "distance"));
    const Completions scripts = completed("self:spawn(\"CO|\")");
    SH_CHECK(scripts.items.size() == 2 && scripts.items[0].kind == Kind::Script);
    SH_CHECK(offers(completed("self:on_event(\"A\", hi|"), "event.hit"));
    SH_CHECK(offers(completed("self:on_event(\"A\", event.hi|"), "hit"));
    SH_CHECK(offers(completed("self:spawn(at(\"CO|\"))"), "COP"));
    SH_CHECK(completed("-- self:set|").items.empty());
    SH_CHECK(completed("x = 12|").items.empty());
    SH_CHECK(completed("x = \"hel|\"").items.empty());
    SH_CHECK(!completed("self:|", true).items.empty());
}

SH_TEST(the_call_at_the_caret) {
    auto [text, caret] = at_bar("self:on_event(\"A\", |5, 1)");
    CallAt call = call_at(text, caret);
    SH_CHECK(call.inside && call.written == "self:on_event" && call.argument == 1);
    SH_CHECK(call.name != nullptr);
    if (call.name != nullptr) {
        const auto [from, to] = parameter_in(*call.name, 1);
        SH_CHECK(to > from &&
                 call.name->signature.substr(static_cast<std::size_t>(from), static_cast<std::size_t>(to - from)) ==
                     call.name->parameters[1].name);
    }
    std::tie(text, caret) = at_bar("self:on_event(\"A,B(\", f(1, 2), |)");
    call = call_at(text, caret);
    SH_CHECK(call.written == "self:on_event" && call.argument == 2);
    std::tie(text, caret) = at_bar("self:spa|wn(\"A\")");
    call = call_at(text, caret);
    SH_CHECK(!call.inside && call.written == "self:spawn");
    // Inside of a script's body the caret is not in the call of script().
    std::tie(text, caret) = at_bar("script(\"A\", \"OBJ\", function(self, s)\n  |\nend)");
    SH_CHECK(!call_at(text, caret).inside);
    std::tie(text, caret) = at_bar("self:spawn(\"CO|P\")");
    SH_CHECK(quoted_at(text, caret) == "COP");
}

SH_TEST(mistakes_with_their_line) {
    const Checked good = check("script(\"A\", \"OBJ\", function(self, s) do return s:finish() end end)\n", "a.lua");
    SH_CHECK(good.ok() && good.problems.empty());
    SH_CHECK(good.scripts.size() == 1 && good.scripts[0].name == "A" && good.scripts[0].kind == "OBJ");
    const Checked bad = check("local a = 1\nif a then\n", "a.lua");
    SH_CHECK(!bad.ok() && bad.problems[0].line == 3);
    const Checked call = check("\nnothing()\n", "a.lua");
    SH_CHECK(!call.ok() && call.problems[0].line == 2);
    const Checked unknown = check("script(\"A\", \"OBJ\", function(self, s)\n self:spwan(1)\nend)", "a.lua");
    SH_CHECK(unknown.ok() && unknown.problems.size() == 1 && unknown.problems[0].line == 2 &&
             unknown.problems[0].text == "spwan");
    // Waits, parts and the names of events, as in the game.
    const Checked waits = check(
        "script(\"A\", \"OBJ\", function(self, s)\n while true do s:wait(1) end\nend)\n"
        "function part.b(self, s)\n self:on_event(part.b, event.hit)\nend\n",
        "a.lua");
    SH_CHECK(waits.ok() && waits.problems.empty() && waits.scripts.size() == 1);
    const Checked loop =
        check("script(\"A\", \"OBJ\", function(self, s)\n for i = 1, 3 do\n s:wait(1)\n end\nend)\n", "a.lua");
    SH_CHECK(!loop.ok() && loop.problems[0].line >= 2 && loop.problems[0].line <= 3);
    // A file that never ends must not hang the editor.
    SH_CHECK(!check("while true do end", "a.lua").ok());
    SH_CHECK(error_line("scripts/x.lua:17: boom") == 17);
    SH_CHECK(error_line("[string \"a:3:b\"]:4: boom") == 4);
    SH_CHECK(error_text("scripts/x.lua:17: boom\nstack traceback:") == "boom");
}

SH_TEST(every_template_is_right) {
    SH_CHECK(templates().size() >= 5);
    for (const Template& t : templates()) {
        const Checked done = check(from_template(t, "MINE"), "t.lua");
        SH_CHECK(done.ok() && done.problems.empty());
        SH_CHECK(done.scripts.size() == 1 && done.scripts[0].name == "MINE" && done.scripts[0].kind == t.kind);
    }
    SH_CHECK(valid_script_name("MY_COP1") && !valid_script_name("") && !valid_script_name("NINELETTR") &&
             !valid_script_name("a-b"));
}
