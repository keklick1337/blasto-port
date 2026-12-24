// Short feedback in a corner of the editor: saved, exported, an error. Each toast slides in, holds and fades out; a few
// stack, the newest first, and the same text arriving again while shown counts up instead of stacking. Time comes from
// the caller in milliseconds, so the queue runs in unit tests.
//
//     toasts.push("Saved", now, ToastKind::Success);
//     draw_toasts(toasts, now, ImGui::GetMainViewport()->WorkPos, ImGui::GetMainViewport()->WorkSize);  // last of all
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

struct ImVec2;

namespace blasto::editor {

enum class ToastKind : std::uint8_t { Info, Success, Error };

struct Toast {
    std::string text;
    ToastKind kind = ToastKind::Info;
    std::uint32_t born_ms = 0;
    int count = 1;
    std::uint32_t hold_ms = 3200;
};

class ToastQueue {
public:
    static constexpr std::size_t kMaxToasts = 4;
    static constexpr std::uint32_t kInMs = 220;
    static constexpr std::uint32_t kHoldMs = 3200;
    static constexpr std::uint32_t kErrorHoldMs = 7000;  // an error is longer and has to be read
    static constexpr std::uint32_t kOutMs = 420;

    void push(std::string_view text, std::uint32_t now_ms, ToastKind kind = ToastKind::Info);
    // The time from a toast's entrance to its end.
    static std::uint32_t life_ms(const Toast& toast) { return kInMs + toast.hold_ms + kOutMs; }
    // Drops the toasts whose time is over.
    void prune(std::uint32_t now_ms);

    // Newest first.
    const std::vector<Toast>& toasts() const { return toasts_; }

    // 0..1 eased progress of the toast's entrance and of its exit (1 while it holds, 0 once gone).
    static float enter(const Toast& toast, std::uint32_t now_ms);
    static float leave(const Toast& toast, std::uint32_t now_ms);

private:
    std::vector<Toast> toasts_;
};

// In the lower right corner of the area, over every window. Forgets those whose time is over.
void draw_toasts(ToastQueue& queue, std::uint32_t now_ms, const ImVec2& at, const ImVec2& size);

}  // namespace blasto::editor
