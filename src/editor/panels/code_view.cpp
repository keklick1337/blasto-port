#include "editor/panels/code_view.h"

#include "editor/style/style.h"

#include <imgui_internal.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace blasto::editor {

namespace {

// The field must not see a key that means something else here: the arrows of the list of completions, Tab, Escape
// (which would put its old text back). It reads as up while this lives.
class HiddenKeys {
public:
    HiddenKeys() = default;
    HiddenKeys(const HiddenKeys&) = delete;
    HiddenKeys& operator=(const HiddenKeys&) = delete;
    ~HiddenKeys() {
        for (const auto& [data, value] : saved_) *data = value;
    }
    void hide(ImGuiKey key) {
        ImGuiKeyData* data = ImGui::GetKeyData(key);
        saved_.emplace_back(data, *data);
        data->Down = false;
        data->DownDuration = data->DownDurationPrev = -1.0f;
    }

private:
    std::vector<std::pair<ImGuiKeyData*, ImGuiKeyData>> saved_;
};

bool pressed(ImGuiKey key, bool repeat = true) { return ImGui::IsKeyPressed(key, repeat); }

const char* kind_text(lua::Kind kind) {
    switch (kind) {
        case lua::Kind::Command:
            return tr("panels.kind.command");
        case lua::Kind::Field:
            return tr("panels.kind.field");
        case lua::Kind::Function:
            return tr("panels.kind.function");
        case lua::Kind::Table:
            return tr("panels.kind.table");
        case lua::Kind::Keyword:
            return tr("panels.kind.keyword");
        case lua::Kind::Word:
            return tr("panels.kind.word");
        case lua::Kind::Script:
            return tr("panels.kind.script");
        case lua::Kind::Bank:
            return tr("panels.kind.bank");
        case lua::Kind::Model:
            return tr("panels.kind.model");
        case lua::Kind::Level:
            return tr("panels.kind.level");
        case lua::Kind::Event:
            return tr("panels.kind.event");
    }
    return "";
}

}  // namespace

ImU32 token_color(lua::Token kind) {
    switch (kind) {
        case lua::Token::Keyword:
            return IM_COL32(0xC7, 0x8C, 0xE8, 255);
        case lua::Token::String:
            return IM_COL32(0x98, 0xC9, 0x7A, 255);
        case lua::Token::Comment:
            return IM_COL32(0x7C, 0x86, 0x92, 255);
        case lua::Token::Number:
            return IM_COL32(0xE6, 0xB2, 0x6A, 255);
        case lua::Token::Command:
            return IM_COL32(0x5F, 0xC4, 0xDD, 255);
        case lua::Token::Field:
            return IM_COL32(0xA8, 0xCB, 0xE8, 255);
        case lua::Token::Unknown:
            return style::kDanger;
        case lua::Token::Library:
            return IM_COL32(0x82, 0xA8, 0xFF, 255);
        case lua::Token::Definition:
            return IM_COL32(0xF2, 0xD4, 0x6B, 255);
        case lua::Token::Call:
            return IM_COL32(0xDD, 0xD0, 0xA6, 255);
        case lua::Token::Object:
            return IM_COL32(0xE8, 0x9A, 0x8C, 255);
        case lua::Token::Text:
            break;
    }
    return style::kText;
}

void CodeView::reset() {
    selection_ = field_selection_ = {};
    pending_selection_.reset();
    problems_.clear();
    found_.clear();
    completions_ = {};
    shown_revision_ = ~0u;
    scroll_to_ = 0;
    seen_caret_ = 0;
}

void CodeView::select(Selection selection, bool focus) {
    selection_ = selection;
    pending_selection_ = selection;
    scroll_to_ = document_.line_of(selection.first());
    seen_caret_ = selection.to;
    if (focus) focus_ = true;
    completions_ = {};
}

void CodeView::go_to_line(int number, bool focus) {
    const int start = document_.line_start(std::clamp(number, 0, document_.lines() - 1));
    select({start, start}, focus);
}

void CodeView::change(const std::function<Selection(TextDocument&, Selection)>& how) {
    const Selection after = how(document_, selection_);
    selection_ = after;
    pending_selection_ = after;
    completions_ = {};
}

void CodeView::insert(std::string_view text, int back) {
    change([&](TextDocument& d, Selection s) {
        Selection after = d.replace(s.first(), s.last(), text);
        after.from = after.to = after.to - back;
        return after;
    });
    focus_ = true;
}

void CodeView::undo(bool again) {
    if (const auto selection = again ? document_.redo() : document_.undo()) {
        selection_ = *selection;
        pending_selection_ = *selection;
        scroll_to_ = -1;
        seen_caret_ = -1;  // the caret is brought into sight
        completions_ = {};
    }
}

const lua::Name* CodeView::described() const {
    if (completing()) return completions_.items[chosen_].name;
    return call_.name;
}

int CodeView::callback(ImGuiInputTextCallbackData* data) {
    CodeView& view = *static_cast<CodeView*>(data->UserData);
    if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
        view.buffer_.resize(static_cast<std::size_t>(data->BufTextLen));
        data->Buf = view.buffer_.data();
    } else if (data->EventFlag == ImGuiInputTextFlags_CallbackAlways) {
        if (view.pending_selection_) {
            data->SelectionStart = std::clamp(view.pending_selection_->from, 0, data->BufTextLen);
            data->SelectionEnd = data->CursorPos = std::clamp(view.pending_selection_->to, 0, data->BufTextLen);
            view.pending_selection_.reset();
        }
        const int from = data->SelectionStart == data->CursorPos ? data->SelectionEnd : data->SelectionStart;
        view.field_selection_ = {data->HasSelection() ? from : data->CursorPos, data->CursorPos};
    }
    return 0;
}

// The document has changed without the field: it reads its text again.
void CodeView::sync_field(Selection selection) {
    buffer_ = document_.text();
    shown_revision_ = document_.revision();
    if (ImGuiInputTextState* state = ImGui::GetInputTextState(field_);
        state != nullptr && ImGui::GetActiveID() == field_) {
        state->ReloadUserBufAndKeepSelection();
        pending_selection_ = selection;
    }
}

void CodeView::accept(std::size_t item) {
    if (item >= completions_.items.size()) return;
    const lua::Completion chosen = completions_.items[item];
    const int begin = completions_.begin, end = std::max(begin, selection_.to);
    completions_ = {};
    std::string text = chosen.text;
    int back = 0;
    const bool called = chosen.kind == lua::Kind::Command || chosen.kind == lua::Kind::Function;
    const bool open = end < document_.size() && document_.text()[static_cast<std::size_t>(end)] == '(';
    if (called && !open) {
        text += "()";
        back = chosen.name != nullptr && chosen.name->parameters.empty() ? 0 : 1;
    }
    change([&](TextDocument& d, Selection) {
        Selection after = d.replace(begin, end, text);
        after.from = after.to = after.to - back;
        return after;
    });
}

void CodeView::update_completion(const lua::Content& content, bool always) {
    const std::string before = completing() ? completions_.items[chosen_].text : std::string();
    const int begin = completions_.begin;
    completions_ = lua::complete(document_.text(), selection_.to, content, always);
    if (completions_.items.size() == 1 && completions_.items[0].text == completions_.partial) completions_ = {};
    chosen_ = 0;
    if (completions_.begin == begin && !completions_.partial.empty() && !before.empty() && always)
        for (std::size_t i = 0; i < completions_.items.size(); ++i)
            if (completions_.items[i].text == before) chosen_ = i;
    scroll_list_ = true;
}

// What the keys do beyond ImGui's field; it is active.
void CodeView::keys(bool read_only) {
    const ImGuiIO& io = ImGui::GetIO();
    const bool ctrl = io.KeyCtrl || io.KeySuper;
    if (read_only) return;
    if (ctrl && !io.KeyAlt) {
        if (pressed(ImGuiKey_Z)) undo(io.KeyShift);
        if (pressed(ImGuiKey_Y)) undo(true);
        if (pressed(ImGuiKey_Space, false)) ask_completion_ = true;
        if (pressed(ImGuiKey_Slash, false)) change([](TextDocument& d, Selection s) { return d.toggle_comment(s); });
        if (pressed(ImGuiKey_D, false))
            change([](TextDocument& d, Selection s) {
                const int line = d.line_of(s.to), column = s.to - d.line_start(line);
                const std::string copy = "\n" + std::string(d.line(line));
                const int end = d.line_start(line) + static_cast<int>(d.line(line).size());
                (void)d.replace(end, end, copy);
                return Selection{end + 1 + column, end + 1 + column};
            });
        return;
    }
    if (pressed(ImGuiKey_Tab) && !completing()) {
        change([&](TextDocument& d, Selection s) {
            if (io.KeyShift || d.line_of(s.from) != d.line_of(s.to)) return d.indent(s, io.KeyShift);
            const int column = s.first() - d.line_start(d.line_of(s.first()));
            return d.replace(s.first(), s.last(), std::string(static_cast<std::size_t>(4 - column % 4), ' '));
        });
    } else if ((pressed(ImGuiKey_Enter) || pressed(ImGuiKey_KeypadEnter)) && !completing()) {
        change([](TextDocument& d, Selection s) {
            return d.replace(s.first(), s.last(), "\n" + d.indentation_after(s.first()));
        });
    }
}

void CodeView::draw(const char* id, const ImVec2& size, bool read_only, const lua::Content& content) {
    const ImGuiIO& io = ImGui::GetIO();
    ImGui::PushFont(style::font(style::Face::Mono), std::round(ImGui::GetStyle().FontSizeBase * zoom_));
    const float char_width = ImGui::CalcTextSize("0").x, lh = ImGui::GetTextLineHeight();

    ImGui::PushStyleColor(ImGuiCol_ChildBg, style::kField);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::BeginChild(id, size, ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoNav);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) {
        ImGui::EndChild();
        ImGui::PopFont();
        return;
    }
    field_ = ImGui::GetID("##code");
    const bool was_active = ImGui::GetActiveID() == field_;

    {
        HiddenKeys hidden;
        if (was_active) {
            if (completing()) {
                const std::size_t count = completions_.items.size();
                if (pressed(ImGuiKey_DownArrow)) chosen_ = (chosen_ + 1) % count, scroll_list_ = true;
                if (pressed(ImGuiKey_UpArrow)) chosen_ = (chosen_ + count - 1) % count, scroll_list_ = true;
                if (pressed(ImGuiKey_PageDown)) chosen_ = std::min(chosen_ + 8, count - 1), scroll_list_ = true;
                if (pressed(ImGuiKey_PageUp)) chosen_ = chosen_ > 8 ? chosen_ - 8 : 0, scroll_list_ = true;
                const bool take = pressed(ImGuiKey_Tab, false) || pressed(ImGuiKey_Enter, false) ||
                                  pressed(ImGuiKey_KeypadEnter, false);
                for (const ImGuiKey key : {ImGuiKey_DownArrow, ImGuiKey_UpArrow, ImGuiKey_PageDown, ImGuiKey_PageUp})
                    hidden.hide(key);
                if (take)
                    accept(chosen_);
                else
                    keys(read_only);
            } else {
                keys(read_only);
            }
            if (pressed(ImGuiKey_Escape, false)) completions_ = {};
            for (const ImGuiKey key : {ImGuiKey_Escape, ImGuiKey_Tab, ImGuiKey_Enter, ImGuiKey_KeypadEnter})
                hidden.hide(key);
        }
        if (shown_revision_ != document_.revision()) sync_field(selection_);

        if (widest_revision_ != document_.revision() || widest_at_ != ImGui::GetFontSize()) {
            widest_ = 0.f;
            for (int n = 0; n < document_.lines(); ++n) {
                const std::string_view line = document_.line(n);
                if (static_cast<float>(line.size()) * char_width * 4.f > widest_)
                    widest_ = std::max(widest_, ImGui::CalcTextSize(line.data(), line.data() + line.size()).x);
            }
            widest_revision_ = document_.revision();
            widest_at_ = ImGui::GetFontSize();
        }
        const int digits = std::max(3, static_cast<int>(std::to_string(document_.lines()).size()));
        const float gutter = char_width * (static_cast<float>(digits) + 2.5f);
        const ImVec2 pad(style::px(4), style::px(4));
        const ImVec2 view = ImGui::GetContentRegionAvail();
        // The field is as large as the whole text: only this window scrolls, never a second one inside of it.
        const ImVec2 field_size(std::max(view.x - gutter, widest_ + char_width * 6.f + pad.x * 2.f),
                                std::max(view.y, static_cast<float>(document_.lines() + 2) * lh + pad.y * 2.f));
        if (io.KeyCtrl && io.MouseWheel != 0.f &&
            ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem)) {
            zoom_ = std::clamp(zoom_ + (io.MouseWheel > 0.f ? 0.1f : -0.1f), 0.7f, 2.5f);
            ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);
        }
        if (focus_) {
            // ImGui would scroll the whole field into sight, that is to its beginning.
            ImGui::SetKeyboardFocusHere();
            focus_ = false;
            hold_scroll_ = 3;
            held_ = {ImGui::GetScrollX(), ImGui::GetScrollY()};
        }
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + gutter);
        for (const ImGuiCol color : {ImGuiCol_Text, ImGuiCol_FrameBg, ImGuiCol_FrameBgHovered, ImGuiCol_FrameBgActive,
                                     ImGuiCol_Border, ImGuiCol_NavCursor})
            ImGui::PushStyleColor(color, 0);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, pad);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.f);
        const Selection before = selection_;
        const bool changed = ImGui::InputTextMultiline(
            "##code", buffer_.data(), buffer_.capacity() + 1, field_size,
            ImGuiInputTextFlags_CallbackResize | ImGuiInputTextFlags_CallbackAlways | ImGuiInputTextFlags_NoUndoRedo |
                (read_only ? ImGuiInputTextFlags_ReadOnly : 0),
            &callback, this);
        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor(6);
        const bool active = ImGui::IsItemActive();
        const bool hovered = ImGui::IsItemHovered();
        const ImVec2 origin(ImGui::GetItemRectMin().x + pad.x, ImGui::GetItemRectMin().y + pad.y);
        if (active) selection_ = field_selection_;

        if (changed && !read_only) {
            const bool longer = buffer_.size() > document_.text().size();
            document_.typed(buffer_.c_str(), before, ImGui::GetTime());
            shown_revision_ = document_.revision();
            found_.clear();
            const char last = selection_.to > 0 ? document_.text()[static_cast<std::size_t>(selection_.to) - 1] : '\0';
            const bool name = std::isalnum(static_cast<unsigned char>(last)) || last == '_' || last == '.' ||
                              last == ':' || last == '"';
            if (completing() || (longer && name)) update_completion(content, false);
        } else if (completing() && active && selection_.to != before.to) {
            update_completion(content, false);
        }
        if (ask_completion_ && !read_only) update_completion(content, true);
        ask_completion_ = false;
        if (call_caret_ != selection_.to || call_revision_ != document_.revision()) {
            call_ = lua::call_at(document_.text(), selection_.to);
            call_caret_ = selection_.to;
            call_revision_ = document_.revision();
        }
        if (hovered && io.KeyCtrl && ImGui::IsMouseReleased(ImGuiMouseButton_Left) && on_follow) {
            std::string word = lua::quoted_at(document_.text(), selection_.to);
            if (word.empty()) word = lua::call_at(document_.text(), selection_.to).written;
            if (!word.empty()) on_follow(word);
        }

        // --- the picture
        const ImRect clip = window->ClipRect;
        const float top = window->Pos.y, view_h = window->Size.y;
        const int first = std::max(0, static_cast<int>((top - origin.y) / lh) - 1);
        const int last = std::min(document_.lines() - 1, first + static_cast<int>(view_h / lh) + 3);
        ImDrawList* list = ImGui::GetWindowDrawList();
        list->PushClipRect({window->Pos.x + gutter - char_width * 0.5f, clip.Min.y}, clip.Max, true);
        draw_lines(list, origin, first, last, lh, char_width);
        list->PopClipRect();
        // The numbers stay in place when the text scrolls sideways.
        const float left = window->Pos.x + 1.f;
        list->AddRectFilled({left, clip.Min.y}, {left + gutter - char_width * 0.75f, clip.Max.y}, style::kWindow);
        const int caret_line = document_.line_of(std::min(selection_.to, document_.size()));
        int tip_line = -1;
        for (int n = first; n <= last; ++n) {
            const float y = origin.y + static_cast<float>(n) * lh;
            char number[16];
            std::snprintf(number, sizeof number, "%*d", digits, n + 1);
            const auto problem =
                std::find_if(problems_.begin(), problems_.end(), [&](const auto& p) { return p.line == n + 1; });
            const ImU32 ink = problem != problems_.end() ? (problem->error ? style::kDanger : style::kWarning)
                              : n == caret_line          ? style::kText
                                                         : style::kDisabled;
            list->AddText({left + char_width * 0.75f, y}, ink, number);
            if (problem != problems_.end() && ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) &&
                io.MousePos.y >= y && io.MousePos.y < y + lh)
                tip_line = n + 1;
        }
        if (tip_line > 0) draw_problem_tip(tip_line);

        // --- where the window stands
        if (hold_scroll_ > 0) {
            --hold_scroll_;
            ImGui::SetScrollX(held_.x);
            ImGui::SetScrollY(held_.y);
        }
        const float scroll_x = ImGui::GetScrollX(), scroll_y = ImGui::GetScrollY();
        const auto width_to = [&](int position) {
            const char* text = document_.text().data();
            const int start = document_.line_start(document_.line_of(position));
            return ImGui::CalcTextSize(text + start, text + position).x;
        };
        if (scroll_to_ >= 0) {
            held_ = {0.f, std::max(0.f, static_cast<float>(scroll_to_) * lh - view_h * 0.3f)};
            const float x = width_to(std::min(selection_.last(), document_.size()));
            if (x > view.x - gutter - char_width * 4.f) held_.x = x - view.x * 0.5f;
            ImGui::SetScrollX(held_.x);
            ImGui::SetScrollY(held_.y);
            scroll_to_ = -1;
            hold_scroll_ = std::max(hold_scroll_, 1);
        } else if (active && selection_.to != seen_caret_ && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            const float y = static_cast<float>(caret_line) * lh + pad.y;
            if (y < scroll_y)
                ImGui::SetScrollY(y - pad.y);
            else if (y + lh * 2.f > scroll_y + view_h)
                ImGui::SetScrollY(y + lh * 2.f - view_h);
            const float x = width_to(std::min(selection_.to, document_.size())) + pad.x;
            if (x < scroll_x)
                ImGui::SetScrollX(std::max(0.f, x - char_width * 4.f));
            else if (x + char_width * 2.f > scroll_x + view.x - gutter)
                ImGui::SetScrollX(x + char_width * 8.f - view.x + gutter);
        }
        seen_caret_ = selection_.to;

        const int caret = std::min(selection_.to, document_.size());
        const ImVec2 at(origin.x + width_to(caret), origin.y + static_cast<float>(caret_line) * lh);
        const bool in_sight = at.y + lh > top && at.y < top + view_h;
        ImGui::EndChild();
        // A list for a caret nobody sees or a field nobody types into would only be in the way. The frame in which a
        // click on the list takes the focus away still needs it.
        if (completing() && in_sight)
            draw_completion(at, lh);
        else if (active && in_sight && !read_only)
            draw_signature(at, lh);
    }
    ImGui::PopFont();
}

void CodeView::draw_lines(ImDrawList* list, const ImVec2& origin, int first, int last, float lh, float char_width) {
    const float left = ImGui::GetWindowPos().x, right = left + ImGui::GetWindowSize().x;
    const int caret_line = document_.line_of(std::min(selection_.to, document_.size()));
    for (int n = first; n <= last; ++n) {
        const std::string_view line = document_.line(n);
        const int start = document_.line_start(n), end = start + static_cast<int>(line.size());
        const float y = origin.y + static_cast<float>(n) * lh;
        const auto x_of = [&](int column) { return ImGui::CalcTextSize(line.data(), line.data() + column).x; };
        if (n == caret_line && selection_.empty())
            list->AddRectFilled({left, y}, {right, y + lh}, IM_COL32(255, 255, 255, 9));
        const auto problem =
            std::find_if(problems_.begin(), problems_.end(), [&](const auto& p) { return p.line == n + 1; });
        if (problem != problems_.end() && problem->error)
            list->AddRectFilled({left, y}, {right, y + lh}, IM_COL32(0xE0, 0x62, 0x5C, 46));
        for (const auto& [from, to] : found_) {
            if (to <= start || from > end) continue;
            list->AddRectFilled({origin.x + x_of(std::max(from - start, 0)), y},
                                {origin.x + x_of(std::min(to, end) - start), y + lh}, IM_COL32(0xE5, 0xAE, 0x49, 70),
                                2.f);
        }
        // The field has drawn the selection too, but only while it has the focus.
        if (ImGui::GetActiveID() != field_ && !selection_.empty() && selection_.first() <= end &&
            selection_.last() > start) {
            const float to = selection_.last() > end ? x_of(static_cast<int>(line.size())) + char_width
                                                     : x_of(selection_.last() - start);
            list->AddRectFilled({origin.x + x_of(std::max(selection_.first() - start, 0)), y}, {origin.x + to, y + lh},
                                IM_COL32(0x3D, 0x7E, 0xDB, 90));
        }
        lua::LexState state = document_.state_at(n);
        int at = 0;
        float x = origin.x;
        const auto piece = [&](int from, int to, lua::Token kind) {
            if (to <= from) return;
            const float width = ImGui::CalcTextSize(line.data() + from, line.data() + to).x;
            list->AddText({x, y}, token_color(kind), line.data() + from, line.data() + to);
            if (kind == lua::Token::Unknown)
                list->AddLine({x, y + lh - 1.f}, {x + width, y + lh - 1.f}, token_color(kind));
            x += width;
        };
        for (const lua::Span& s : lua::tokenize_line(line, state)) {
            piece(at, s.begin, lua::Token::Text);
            piece(s.begin, s.end, s.kind);
            at = s.end;
        }
        piece(at, static_cast<int>(line.size()), lua::Token::Text);
    }
}

void CodeView::draw_problem_tip(int line) {
    for (const lua::Problem& p : problems_) {
        if (p.line != line) continue;
        const std::string text = p.error ? p.text : tr("panels.lua.unknown_name", {p.text});
        const style::Font normal(style::Face::Text);
        style::tooltip(nullptr, nullptr, nullptr, text.c_str());
        return;
    }
}

namespace {
constexpr ImGuiWindowFlags kFloating =
    ImGuiWindowFlags_Tooltip | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
    ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing |
    ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoDocking;
}  // namespace

void CodeView::draw_completion(const ImVec2& caret, float lh) {
    const float row = ImGui::GetTextLineHeightWithSpacing(), font = ImGui::GetFontSize();
    const float most = row * 10.f + ImGui::GetStyle().WindowPadding.y * 2.f;
    const bool below = caret.y + lh + most <= ImGui::GetIO().DisplaySize.y;
    // The list begins under the first letter of the word that is replaced.
    const float x = caret.x - ImGui::CalcTextSize(completions_.partial.c_str()).x - ImGui::GetStyle().WindowPadding.x;
    ImGui::SetNextWindowPos({x, below ? caret.y + lh + 2.f : caret.y - 2.f}, ImGuiCond_Always,
                            {0.f, below ? 0.f : 1.f});
    ImGui::SetNextWindowSizeConstraints({font * 18.f, 0.f}, {font * 44.f, most});
    ImGui::SetNextWindowBgAlpha(1.f);
    std::size_t clicked = completions_.items.size();
    bool hovered = false;
    float right = 0.f, top = 0.f;
    if (ImGui::Begin("##completion", nullptr, kFloating)) {
        float widest = 0.f;
        for (const lua::Completion& c : completions_.items)
            widest = std::max(widest, ImGui::CalcTextSize(c.label.c_str()).x);
        widest = std::min(widest, font * 24.f);
        for (std::size_t i = 0; i < completions_.items.size(); ++i) {
            const lua::Completion& c = completions_.items[i];
            ImGui::PushID(static_cast<int>(i));
            const float left = ImGui::GetCursorPosX();
            const ImU32 ink = c.kind == lua::Kind::Command    ? token_color(lua::Token::Command)
                              : c.kind == lua::Kind::Field    ? token_color(lua::Token::Field)
                              : c.kind == lua::Kind::Keyword  ? token_color(lua::Token::Keyword)
                              : c.kind == lua::Kind::Function ? token_color(lua::Token::Library)
                              : c.kind == lua::Kind::Word     ? style::kText
                                                              : token_color(lua::Token::String);
            ImGui::PushStyleColor(ImGuiCol_Text, ink);
            if (ImGui::Selectable(c.label.c_str(), i == chosen_)) clicked = i;
            ImGui::PopStyleColor();
            if (i == chosen_ && scroll_list_) ImGui::SetScrollHereY(0.5f);
            ImGui::SameLine(left + widest + font);
            const style::Font small(style::Face::Text);
            ImGui::TextColored(style::vec(style::kSecondary), "%s", kind_text(c.kind));
            ImGui::PopID();
        }
        scroll_list_ = false;
        hovered = ImGui::IsWindowHovered();
        right = ImGui::GetWindowPos().x + ImGui::GetWindowSize().x;
        top = ImGui::GetWindowPos().y;
    }
    ImGui::End();
    if (const lua::Name* name = completions_.items[chosen_].name; name != nullptr) {
        ImGui::SetNextWindowPos({right + 2.f, top});
        ImGui::SetNextWindowBgAlpha(1.f);
        if (ImGui::Begin("##completion_help", nullptr, kFloating | ImGuiWindowFlags_NoInputs)) {
            ImGui::PushTextWrapPos(font * 26.f);
            ImGui::TextColored(style::vec(token_color(lua::Token::Command)), "%s", name->signature.c_str());
            const style::Font normal(style::Face::Text);
            ImGui::TextUnformatted(name->help.c_str());
            ImGui::PopTextWrapPos();
        }
        ImGui::End();
    }
    if (clicked < completions_.items.size()) {
        accept(clicked);
        focus_ = true;
    } else if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !hovered) {
        completions_ = {};
    }
}

void CodeView::draw_signature(const ImVec2& caret, float lh) {
    if (!call_.inside || call_.name == nullptr || call_.name->signature.empty() || call_.name->name == "script") return;
    const float font = ImGui::GetFontSize();
    const bool above = caret.y > font * 7.f;
    ImGui::SetNextWindowPos({caret.x, above ? caret.y - 3.f : caret.y + lh + 3.f}, ImGuiCond_Always,
                            {0.f, above ? 1.f : 0.f});
    ImGui::SetNextWindowBgAlpha(1.f);
    if (ImGui::Begin("##signature", nullptr, kFloating | ImGuiWindowFlags_NoInputs)) {
        const std::string& text = call_.name->signature;
        const auto [from, to] = lua::parameter_in(*call_.name, call_.argument);
        const ImVec4 ink = style::vec(token_color(lua::Token::Command));
        if (to > from) {
            const auto b = static_cast<std::size_t>(from), e = static_cast<std::size_t>(to);
            ImGui::TextColored(ink, "%s", text.substr(0, b).c_str());
            ImGui::SameLine(0.f, 0.f);
            ImGui::TextColored(style::vec(token_color(lua::Token::Definition)), "%s", text.substr(b, e - b).c_str());
            const ImVec2 lo = ImGui::GetItemRectMin(), hi = ImGui::GetItemRectMax();
            ImGui::GetWindowDrawList()->AddLine({lo.x, hi.y}, {hi.x, hi.y}, token_color(lua::Token::Definition));
            ImGui::SameLine(0.f, 0.f);
            ImGui::TextColored(ink, "%s", text.substr(e).c_str());
        } else {
            ImGui::TextColored(ink, "%s", text.c_str());
        }
        const style::Font normal(style::Face::Text);
        ImGui::PushTextWrapPos(font * 34.f);
        ImGui::PushStyleColor(ImGuiCol_Text, style::kSecondary);
        ImGui::TextUnformatted(call_.name->help.c_str());
        ImGui::PopStyleColor();
        ImGui::PopTextWrapPos();
    }
    ImGui::End();
}

}  // namespace blasto::editor
