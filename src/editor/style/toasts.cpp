#include "editor/style/toasts.h"

#include "editor/style/style.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace blasto::editor {

namespace {

float ease_out(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    const float u = 1.0f - t;
    return 1.0f - u * u * u;
}

ImU32 faded(ImU32 colour, float alpha) { return ImGui::GetColorU32(colour, alpha); }

}  // namespace

void ToastQueue::push(std::string_view text, std::uint32_t now_ms, ToastKind kind) {
    while (!text.empty() && (text.back() == ' ' || text.back() == '\n')) text.remove_suffix(1);
    if (text.empty()) return;
    prune(now_ms);
    if (!toasts_.empty() && toasts_.front().text == text && toasts_.front().kind == kind) {
        // Held again without a second entrance: the toast stays where it is and only counts.
        Toast& same = toasts_.front();
        same.born_ms = now_ms - std::min(kInMs, now_ms - same.born_ms);
        ++same.count;
        return;
    }
    Toast toast;
    toast.text = std::string(text);
    toast.kind = kind;
    toast.born_ms = now_ms;
    toast.hold_ms = kind == ToastKind::Error ? kErrorHoldMs : kHoldMs;
    toasts_.insert(toasts_.begin(), std::move(toast));
    if (toasts_.size() > kMaxToasts) toasts_.pop_back();
}

void ToastQueue::prune(std::uint32_t now_ms) {
    std::erase_if(toasts_, [now_ms](const Toast& t) { return now_ms - t.born_ms >= life_ms(t); });
}

float ToastQueue::enter(const Toast& toast, std::uint32_t now_ms) {
    return ease_out(static_cast<float>(now_ms - toast.born_ms) / static_cast<float>(kInMs));
}

float ToastQueue::leave(const Toast& toast, std::uint32_t now_ms) {
    const std::uint32_t age = now_ms - toast.born_ms;
    if (age >= life_ms(toast)) return 0.0f;
    if (age < kInMs + toast.hold_ms) return 1.0f;
    return 1.0f - ease_out(static_cast<float>(age - kInMs - toast.hold_ms) / static_cast<float>(kOutMs));
}

void draw_toasts(ToastQueue& queue, std::uint32_t now_ms, const ImVec2& at, const ImVec2& size) {
    queue.prune(now_ms);
    if (queue.toasts().empty()) return;
    ImDrawList* list = ImGui::GetForegroundDrawList();
    ImFont* font = style::font(style::Face::Text);
    const float height = ImGui::GetFontSize(), pad = style::px(10), accent = style::px(3), gap = style::px(8);
    const float margin = style::px(14), most = std::min(style::px(420), size.x - margin * 2.0f);
    float bottom = at.y + size.y - margin;
    for (const Toast& t : queue.toasts()) {
        const float in = ToastQueue::enter(t, now_ms), alpha = std::min(in, ToastQueue::leave(t, now_ms));
        if (alpha <= 0.0f) continue;
        const std::string count = t.count > 1 ? "x" + std::to_string(t.count) : std::string();
        const float count_w = count.empty() ? 0.0f : font->CalcTextSizeA(height, FLT_MAX, 0.0f, count.c_str()).x + gap;
        const float room = most - pad * 2.0f - accent - gap - count_w;
        const ImVec2 text = font->CalcTextSizeA(height, FLT_MAX, room, t.text.c_str());
        const float w = std::round(text.x + pad * 2.0f + accent + gap + count_w), h = std::round(text.y + pad * 2.0f);
        const ImVec2 lo(std::round(at.x + size.x - margin - w + (1.0f - in) * (w + margin)), std::round(bottom - h));
        const ImVec2 hi(lo.x + w, lo.y + h);
        const float round = style::px(4);
        list->AddRectFilled({lo.x + 1.0f, lo.y + style::px(2)}, {hi.x + style::px(2), hi.y + style::px(3)},
                            faded(IM_COL32(0, 0, 0, 90), alpha), round);
        list->AddRectFilled(lo, hi, faded(style::kPopup, alpha), round);
        list->AddRect(lo, hi, faded(style::kBorder, alpha), round);
        const ImU32 ink = t.kind == ToastKind::Error     ? style::kDanger
                          : t.kind == ToastKind::Success ? style::kSuccess
                                                         : style::kAccent;
        list->AddRectFilled({lo.x + pad, lo.y + pad}, {lo.x + pad + accent, hi.y - pad}, faded(ink, alpha), accent);
        list->AddText(font, height, {lo.x + pad + accent + gap, lo.y + pad}, faded(style::kText, alpha), t.text.c_str(),
                      nullptr, room);
        if (!count.empty())
            list->AddText(font, height, {hi.x - pad - count_w + gap, lo.y + pad}, faded(style::kSecondary, alpha),
                          count.c_str());
        bottom -= (h + gap) * alpha;
    }
}

}  // namespace blasto::editor
