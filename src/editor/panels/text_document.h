// A text that is being edited: its lines, undo, search and the operations on whole lines. No interface. All positions
// are bytes from the start of the text, lines count from 0.
#pragma once

#include "editor/panels/lua_language.h"

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace blasto::editor {

struct FindOptions {
    bool match_case = false, whole_word = false;
};

// Everywhere `what` stands in `text`, without overlaps.
std::vector<std::pair<int, int>> find_all(std::string_view text, std::string_view what, FindOptions options);

class TextDocument {
public:
    // Another text; undo begins anew. Line ends become "\n".
    void reset(std::string text);
    const std::string& text() const { return text_; }
    int size() const { return static_cast<int>(text_.size()); }
    bool changed() const { return text_ != saved_; }
    void mark_saved() { saved_ = text_; }
    unsigned revision() const { return revision_; }  // another number after every change

    struct Selection {
        int from = 0, to = 0;  // the caret stands at `to`
        int first() const { return from < to ? from : to; }
        int last() const { return from < to ? to : from; }
        bool empty() const { return from == to; }
    };

    // Changes with an undo step of their own; the selection behind it.
    Selection replace(int from, int to, std::string_view with);
    // A text field has changed the text by itself: `before` and `caret` are how it was. Changes within a second are one
    // step.
    void typed(std::string now, Selection caret, double seconds);
    std::optional<Selection> undo();
    std::optional<Selection> redo();
    bool can_undo() const { return !undo_.empty(); }
    bool can_redo() const { return !redo_.empty(); }

    int lines() const { return static_cast<int>(starts_.size()); }
    std::string_view line(int number) const;
    int line_start(int number) const { return starts_[static_cast<std::size_t>(number)]; }
    int line_of(int position) const;
    // What long strings and comments leave open at its start.
    const lua::LexState& state_at(int number) const { return states_[static_cast<std::size_t>(number)]; }

    // The next place behind `from` (before it when `backwards`), from the other end when there is none.
    std::optional<Selection> find(std::string_view what, int from, FindOptions options, bool backwards = false) const;
    int replace_all(std::string_view what, std::string_view with, FindOptions options);

    // Four blanks more or less before every line of the selection.
    Selection indent(Selection selection, bool less);
    // "-- " before every line of it, or away when all have one.
    Selection toggle_comment(Selection selection);
    // The blanks a new line behind `position` begins with: as many as the one it stands in, more behind `then`, `do`,
    // `function(...)` and so on.
    std::string indentation_after(int position) const;

private:
    struct Step {
        std::string text;
        Selection selection;
    };
    void remember(Selection selection);
    void set(std::string text);
    std::pair<int, int> lines_of(Selection selection) const;
    Selection change_lines(Selection selection, const std::vector<std::string>& lines, int first);

    std::string text_, saved_;
    std::vector<int> starts_{0};
    std::vector<lua::LexState> states_{1};
    std::vector<Step> undo_, redo_;
    double last_typed_ = -10.0;
    unsigned revision_ = 0;
};

}  // namespace blasto::editor
