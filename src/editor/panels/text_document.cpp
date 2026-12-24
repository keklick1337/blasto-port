#include "editor/panels/text_document.h"

#include <algorithm>
#include <cctype>

namespace blasto::editor {

namespace {

constexpr std::size_t kUndoSteps = 200;
constexpr double kOneStep = 1.0;  // seconds
constexpr std::string_view kIndent = "    ";

bool word_char(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }

std::size_t blanks_of(std::string_view line) { return std::min(line.find_first_not_of(" \t"), line.size()); }

}  // namespace

std::vector<std::pair<int, int>> find_all(std::string_view text, std::string_view what, FindOptions options) {
    std::vector<std::pair<int, int>> out;
    if (what.empty()) return out;
    const auto same = [&](char a, char b) {
        return a == b || (!options.match_case &&
                          std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b)));
    };
    for (auto at = text.begin();;) {
        at = std::search(at, text.end(), what.begin(), what.end(), same);
        if (at == text.end()) return out;
        const auto end = at + static_cast<std::ptrdiff_t>(what.size());
        const bool whole = (at == text.begin() || !word_char(at[-1]) || !word_char(what.front())) &&
                           (end == text.end() || !word_char(*end) || !word_char(what.back()));
        if (options.whole_word && !whole) {
            ++at;
            continue;
        }
        out.emplace_back(static_cast<int>(at - text.begin()), static_cast<int>(end - text.begin()));
        at = end;
    }
}

void TextDocument::reset(std::string text) {
    std::erase(text, '\r');
    set(std::move(text));
    saved_ = text_;
    undo_.clear();
    redo_.clear();
    last_typed_ = -10.0;
}

void TextDocument::set(std::string text) {
    text_ = std::move(text);
    ++revision_;
    starts_.assign(1, 0);
    for (std::size_t at = 0; (at = text_.find('\n', at)) != std::string::npos;)
        starts_.push_back(static_cast<int>(++at));
    states_.assign(starts_.size(), {});
    lua::LexState state;
    for (int n = 0; n < lines(); ++n) {
        states_[static_cast<std::size_t>(n)] = state;
        (void)lua::tokenize_line(line(n), state);
    }
}

std::string_view TextDocument::line(int number) const {
    const auto n = static_cast<std::size_t>(number);
    const int end = n + 1 < starts_.size() ? starts_[n + 1] - 1 : size();
    return std::string_view(text_).substr(static_cast<std::size_t>(starts_[n]),
                                          static_cast<std::size_t>(end - starts_[n]));
}

int TextDocument::line_of(int position) const {
    return static_cast<int>(std::upper_bound(starts_.begin(), starts_.end(), position) - starts_.begin()) - 1;
}

void TextDocument::remember(Selection selection) {
    undo_.push_back({text_, selection});
    if (undo_.size() > kUndoSteps) undo_.erase(undo_.begin());
    redo_.clear();
}

TextDocument::Selection TextDocument::replace(int from, int to, std::string_view with) {
    from = std::clamp(from, 0, size());
    to = std::clamp(to, from, size());
    remember({from, to});
    last_typed_ = -10.0;
    std::string text = text_;
    text.replace(static_cast<std::size_t>(from), static_cast<std::size_t>(to - from), with);
    set(std::move(text));
    const int end = from + static_cast<int>(with.size());
    return {end, end};
}

void TextDocument::typed(std::string now, Selection caret, double seconds) {
    if (now == text_) return;
    if (undo_.empty() || seconds - last_typed_ > kOneStep) remember(caret);
    redo_.clear();
    last_typed_ = seconds;
    set(std::move(now));
}

std::optional<TextDocument::Selection> TextDocument::undo() {
    if (undo_.empty()) return std::nullopt;
    Step step = std::move(undo_.back());
    undo_.pop_back();
    redo_.push_back({text_, step.selection});
    set(std::move(step.text));
    last_typed_ = -10.0;
    return step.selection;
}

std::optional<TextDocument::Selection> TextDocument::redo() {
    if (redo_.empty()) return std::nullopt;
    Step step = std::move(redo_.back());
    redo_.pop_back();
    undo_.push_back({text_, step.selection});
    set(std::move(step.text));
    last_typed_ = -10.0;
    const int caret = std::min(step.selection.last(), size());
    return Selection{caret, caret};
}

std::optional<TextDocument::Selection> TextDocument::find(std::string_view what, int from, FindOptions options,
                                                          bool backwards) const {
    const auto places = find_all(text_, what, options);
    if (places.empty()) return std::nullopt;
    if (backwards) {
        const auto it = std::find_if(places.rbegin(), places.rend(), [&](const auto& p) { return p.second <= from; });
        const auto& place = it == places.rend() ? places.back() : *it;
        return Selection{place.first, place.second};
    }
    const auto it = std::find_if(places.begin(), places.end(), [&](const auto& p) { return p.first >= from; });
    const auto& place = it == places.end() ? places.front() : *it;
    return Selection{place.first, place.second};
}

int TextDocument::replace_all(std::string_view what, std::string_view with, FindOptions options) {
    const auto places = find_all(text_, what, options);
    if (places.empty()) return 0;
    std::string out;
    int at = 0;
    for (const auto& [from, to] : places) {
        out.append(text_, static_cast<std::size_t>(at), static_cast<std::size_t>(from - at));
        out += with;
        at = to;
    }
    out.append(text_, static_cast<std::size_t>(at), std::string::npos);
    remember({places.front().first, places.front().second});
    last_typed_ = -10.0;
    set(std::move(out));
    return static_cast<int>(places.size());
}

// The lines a selection touches; a line whose start only its end reaches is not one of them.
std::pair<int, int> TextDocument::lines_of(Selection s) const {
    const int first = line_of(s.first());
    int last = line_of(s.last());
    if (last > first && s.last() == line_start(last)) --last;
    return {first, last};
}

TextDocument::Selection TextDocument::change_lines(Selection selection, const std::vector<std::string>& lines,
                                                   int first) {
    std::string block;
    for (std::size_t i = 0; i < lines.size(); ++i) block += (i == 0 ? "" : "\n") + lines[i];
    const int last = first + static_cast<int>(lines.size()) - 1;
    const int from = line_start(first), to = line_start(last) + static_cast<int>(line(last).size());
    const int before_caret = static_cast<int>(line(last).size()), after_caret = static_cast<int>(lines.back().size());
    const bool single = selection.empty();
    const int caret = selection.to;
    (void)replace(from, to, block);
    undo_.back().selection = selection;
    if (single) {
        const int moved = std::max(from, caret + after_caret - before_caret);
        return {moved, moved};
    }
    return {from, from + static_cast<int>(block.size())};
}

TextDocument::Selection TextDocument::indent(Selection selection, bool less) {
    const auto [first, last] = lines_of(selection);
    std::vector<std::string> out;
    for (int n = first; n <= last; ++n) {
        std::string text(line(n));
        if (!less) {
            if (!text.empty() || first == last) text.insert(0, kIndent);
        } else {
            std::size_t blanks = 0;
            while (blanks < kIndent.size() && blanks < text.size() && text[blanks] == ' ') ++blanks;
            if (blanks == 0 && text.starts_with('\t')) blanks = 1;
            text.erase(0, blanks);
        }
        out.push_back(std::move(text));
    }
    return change_lines(selection, out, first);
}

TextDocument::Selection TextDocument::toggle_comment(Selection selection) {
    const auto [first, last] = lines_of(selection);
    bool all = true, some = false;
    std::size_t column = std::string::npos;
    for (int n = first; n <= last; ++n) {
        const std::string_view text = line(n);
        const std::size_t blanks = blanks_of(text);
        if (blanks == text.size()) continue;
        some = true;
        all = all && text.substr(blanks).starts_with("--");
        column = std::min(column, blanks);
    }
    if (!some) return selection;
    std::vector<std::string> out;
    for (int n = first; n <= last; ++n) {
        std::string text(line(n));
        const std::size_t blanks = blanks_of(text);
        if (blanks == text.size()) {
        } else if (all) {
            text.erase(blanks, text.compare(blanks, 3, "-- ") == 0 ? 3 : 2);
        } else {
            text.insert(column, "-- ");
        }
        out.push_back(std::move(text));
    }
    return change_lines(selection, out, first);
}

std::string TextDocument::indentation_after(int position) const {
    position = std::clamp(position, 0, size());
    const int number = line_of(position);
    const std::string_view text = line(number).substr(0, static_cast<std::size_t>(position - line_start(number)));
    std::string out(text.substr(0, blanks_of(text)));
    // Blocks this line opens and does not close.
    lua::LexState state = state_at(number);
    int open = 0;
    std::size_t code_end = text.size();
    for (const lua::Span& s : lua::tokenize_line(text, state)) {
        if (s.kind == lua::Token::Comment) code_end = std::min(code_end, static_cast<std::size_t>(s.begin));
        if (s.kind != lua::Token::Keyword) continue;
        const std::string_view word =
            text.substr(static_cast<std::size_t>(s.begin), static_cast<std::size_t>(s.end - s.begin));
        if ((word == "elseif" || word == "else") && open > 0) --open;  // the branch before
        if (word == "then" || word == "do" || word == "repeat" || word == "function" || word == "else") ++open;
        if (word == "end" || word == "until") --open;
    }
    while (code_end > 0 && (text[code_end - 1] == ' ' || text[code_end - 1] == '\t')) --code_end;
    if (open > 0 || (code_end > 0 && (text[code_end - 1] == '{' || text[code_end - 1] == '('))) out += kIndent;
    return out;
}

}  // namespace blasto::editor
