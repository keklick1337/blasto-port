#include "editor/panels/text_document.h"
#include "framework/sh_test.h"

using namespace blasto::editor;

SH_TEST(lines_and_changes) {
    TextDocument d;
    d.reset("one\r\ntwo\nthree");
    SH_CHECK(d.text() == "one\ntwo\nthree" && d.lines() == 3 && !d.changed());
    SH_CHECK(d.line(1) == "two" && d.line_start(2) == 8 && d.line_of(7) == 1 && d.line_of(8) == 2);
    const unsigned before = d.revision();
    const auto s = d.replace(4, 7, "2");
    SH_CHECK(d.text() == "one\n2\nthree" && s.to == 5 && d.changed() && d.revision() != before);
    SH_CHECK(d.undo().has_value() && d.text() == "one\ntwo\nthree" && !d.changed());
    SH_CHECK(d.redo().has_value() && d.line(1) == "2");
    d.mark_saved();
    SH_CHECK(!d.changed() && d.undo().has_value() && d.changed());
    d.reset("");
    SH_CHECK(d.lines() == 1 && !d.undo().has_value());
}

SH_TEST(typing_is_undone_in_bursts) {
    TextDocument d;
    d.reset("");
    d.typed("a", {0, 0}, 1.0);
    d.typed("ab", {1, 1}, 1.2);
    d.typed("abc", {2, 2}, 5.0);
    (void)d.undo();
    SH_CHECK(d.text() == "ab");
    (void)d.undo();
    SH_CHECK(d.text().empty() && !d.can_undo() && d.can_redo());
    d.typed("x", {0, 0}, 9.0);
    SH_CHECK(!d.can_redo());
}

SH_TEST(search_and_replace) {
    TextDocument d;
    d.reset("cop COP copper\ncop");
    SH_CHECK(find_all(d.text(), "cop", {}).size() == 4);
    SH_CHECK(find_all(d.text(), "cop", {.match_case = true}).size() == 3);
    SH_CHECK(find_all(d.text(), "cop", {.match_case = true, .whole_word = true}).size() == 2);
    SH_CHECK(find_all("aaaa", "aa", {}).size() == 2 && find_all("a", "", {}).empty());
    auto found = d.find("cop", 1, {.match_case = true, .whole_word = true});
    SH_CHECK(found && found->first() == 15);
    found = d.find("cop", 16, {.match_case = true});  // around the end
    SH_CHECK(found && found->first() == 0);
    found = d.find("cop", 0, {}, true);
    SH_CHECK(found && found->first() == 15);
    SH_CHECK(!d.find("nothing", 0, {}));
    SH_CHECK(d.replace_all("cop", "ant", {.match_case = true, .whole_word = true}) == 2 &&
             d.text() == "ant COP copper\nant");
    (void)d.undo();  // one step
    SH_CHECK(d.text() == "cop COP copper\ncop");
}

SH_TEST(whole_lines) {
    TextDocument d;
    d.reset("a\n  b\n\nc");
    auto s = d.indent({0, 4}, false);
    SH_CHECK(d.text() == "    a\n      b\n\nc");
    (void)d.indent(s, true);
    SH_CHECK(d.text() == "a\n  b\n\nc");
    s = d.toggle_comment({0, 4});
    SH_CHECK(d.line(0) == "-- a" && d.line(1) == "--   b" && d.line(2).empty() && d.line(3) == "c");
    (void)d.toggle_comment(s);
    SH_CHECK(d.text() == "a\n  b\n\nc");
}

SH_TEST(new_lines_are_indented) {
    TextDocument d;
    const auto behind = [&](std::string text) {
        d.reset(text);
        return d.indentation_after(d.size()).size();
    };
    SH_CHECK(behind("  a = 1") == 2);
    SH_CHECK(behind("if a then") == 4);
    SH_CHECK(behind("if a then b() end") == 0);
    SH_CHECK(behind("  else") == 6);
    SH_CHECK(behind("  elseif a then") == 6);
    SH_CHECK(behind("script(\"A\", \"OBJ\", function(self, s)") == 4);
    SH_CHECK(behind("-- then") == 0);
    SH_CHECK(behind("t = {") == 4);
}
