// A text field for code: line numbers, colours, completion, the description of the call at the caret, marks for
// mistakes and places found. Edits a TextDocument; the panel around it has the buttons.
//
// ImGui's own multi-line field does the editing (caret, selection, clipboard, input methods); its text is invisible and
// the coloured one is drawn over it.
#pragma once

#include "editor/panels/lua_language.h"
#include "editor/panels/text_document.h"

#include <imgui.h>

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace blasto::editor {

ImU32 token_color(lua::Token kind);

class CodeView {
public:
    using Selection = TextDocument::Selection;

    explicit CodeView(TextDocument& document) : document_(document) {}

    void draw(const char* id, const ImVec2& size, bool read_only, const lua::Content& content);

    // --- from outside ---
    const Selection& selection() const { return selection_; }
    int caret() const { return selection_.to; }
    void select(Selection selection, bool focus = true);  // and scrolls there
    void go_to_line(int number, bool focus = true);       // from 0
    void reset();                                         // another document text
    void focus() { focus_ = true; }
    void set_problems(std::vector<lua::Problem> problems) { problems_ = std::move(problems); }
    void set_found(std::vector<std::pair<int, int>> found) { found_ = std::move(found); }
    // Puts a text at the caret as if it was typed; the caret goes `back` bytes before its end.
    void insert(std::string_view text, int back = 0);
    void undo(bool again);
    void change(const std::function<Selection(TextDocument&, Selection)>& how);
    void open_completion() { ask_completion_ = true; }
    bool completing() const { return !completions_.items.empty(); }
    const lua::Completions& completions() const { return completions_; }
    // The description shown: of the completion that is chosen or of the call at the caret; null: none.
    const lua::Name* described() const;

    // Ctrl and a click on a text in quotes or on a word.
    std::function<void(const std::string& word)> on_follow;

private:
    static int callback(ImGuiInputTextCallbackData* data);
    void sync_field(Selection selection);
    void keys(bool read_only);
    void accept(std::size_t item);
    void update_completion(const lua::Content& content, bool always);
    void draw_lines(ImDrawList* list, const ImVec2& origin, int first, int last, float lh, float char_width);
    void draw_completion(const ImVec2& caret, float lh);
    void draw_signature(const ImVec2& caret, float lh);
    void draw_problem_tip(int line);

    TextDocument& document_;
    std::string buffer_;  // what the field works on
    unsigned shown_revision_ = ~0u;
    Selection selection_, field_selection_;
    std::optional<Selection> pending_selection_;
    ImGuiID field_ = 0;
    bool focus_ = false, ask_completion_ = false;
    int hold_scroll_ = 0;
    ImVec2 held_;
    int scroll_to_ = -1, seen_caret_ = -1;
    float zoom_ = 1.15f;  // of the text; Ctrl and the wheel change it
    float widest_ = 0.f, widest_at_ = 0.f;
    unsigned widest_revision_ = ~0u;

    std::vector<lua::Problem> problems_;
    std::vector<std::pair<int, int>> found_;

    lua::Completions completions_;
    std::size_t chosen_ = 0;
    bool scroll_list_ = false;
    lua::CallAt call_;
    int call_caret_ = -1;
    unsigned call_revision_ = ~0u;
};

}  // namespace blasto::editor
