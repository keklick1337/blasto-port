#include "editor/style/style.h"
#include "editor/style/toasts.h"
#include "framework/sh_test.h"
#include "i18n/strings.h"

#include <cstring>
#include <set>

using namespace blasto::editor;

namespace {

// Dear ImGui without a window or a renderer: enough for sizes and for running a panel's code.
class Headless {
public:
    Headless() {
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.DisplaySize = {1280, 720};
        io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    }
    ~Headless() {
        for (ImTextureData* t : ImGui::GetPlatformIO().Textures) t->SetStatus(ImTextureStatus_Destroyed);
        ImGui::DestroyContext();
    }
    template <typename Build>
    void frame(Build&& build) {
        ImGui::GetIO().DeltaTime = 1.0f / 60.0f;
        ImGui::NewFrame();
        build();
        ImGui::Render();
        for (ImTextureData* t : ImGui::GetPlatformIO().Textures) {
            if (t->Status != ImTextureStatus_OK) t->SetTexID(1);
            t->SetStatus(ImTextureStatus_OK);
        }
    }
};

}  // namespace

SH_TEST(texts_come_from_the_table_and_fall_back_to_the_key) {
    sh::i18n::Strings strings;
    (void)sh::i18n::Strings::merge(strings.base(), R"({"editor.cancel": "Cancel", "a": "{0} of {1}"})");
    style::use({.strings = &strings});  // no context: only the texts
    SH_CHECK(std::strcmp(tr("editor.cancel"), "Cancel") == 0);
    SH_CHECK(std::strcmp(tr("no.such.key"), "no.such.key") == 0);
    SH_CHECK(tr("a", {"1", "2"}) == "1 of 2");
    SH_CHECK(tr_id("editor.cancel", "x") == "Cancel###x");
    style::use({});
}

SH_TEST(the_scale_follows_the_display) {
    SH_CHECK(style::fitting_scale(1280, 720, 1.0f) == 1.0f);
    SH_CHECK(style::fitting_scale(1920, 1080, 1.0f) == 1.0f);
    SH_CHECK(style::fitting_scale(1920, 1080, 1.5f) == 1.5f);
    SH_CHECK(style::fitting_scale(3840, 2160, 1.0f) > 1.6f);
}

SH_TEST(style_and_fonts) {
    Headless gui;
    style::use({.scale = 1.0f});
    SH_CHECK(style::px(10) == 10.0f);
    const float padding = ImGui::GetStyle().WindowPadding.x;
    style::use({.scale = 2.0f});
    style::use({.scale = 1.5f});
    SH_CHECK(ImGui::GetStyle().WindowPadding.x == padding * 1.5f);  // never compounds
    SH_CHECK(style::px(10) == 15.0f);
    SH_CHECK(style::font(style::Face::Text) != style::font(style::Face::Strong));
    gui.frame([] {
        for (const style::Face face : {style::Face::Text, style::Face::Strong, style::Face::Mono})
            for (const ImWchar c : {L'A', L'0', L'Я', L'ё', L'…', L'—'}) SH_CHECK(style::font(face)->IsGlyphInFont(c));
        // Figures of one width.
        const style::Font strong(style::Face::Strong);
        SH_CHECK(ImGui::CalcTextSize("1111").x == ImGui::CalcTextSize("8888").x);
    });
}

SH_TEST(names_are_cut_between_characters) {
    Headless gui;
    style::use({});
    gui.frame([] {
        ImGui::Begin("w");
        const std::string text = "Очень длинное название";
        const float whole = ImGui::CalcTextSize(text.c_str()).x;
        SH_CHECK(style::shortened(text, whole + 1.0f) == text);
        const std::string cut = style::shortened(text, whole * 0.5f);
        SH_CHECK(cut.size() < text.size() && cut.ends_with("…"));
        SH_CHECK(ImGui::CalcTextSize(cut.c_str()).x <= whole * 0.5f);
        const std::string kept = cut.substr(0, cut.size() - 3);
        SH_CHECK(text.starts_with(kept) && (static_cast<unsigned char>(text[kept.size()]) & 0xC0) != 0x80);
        const std::string path = style::shortened("convert/textures/LEVEL1/BLF/CITY1/01.png", 120.0f, true);
        SH_CHECK(path.starts_with("con") && path.ends_with("png"));
        ImGui::End();
    });
}

SH_TEST(every_widget_and_icon_draws) {
    std::set<std::string> names;
    for (int i = 0; i < static_cast<int>(Icon::Count); ++i) names.insert(icon_name(static_cast<Icon>(i)));
    SH_CHECK(names.size() == static_cast<std::size_t>(Icon::Count));
    Headless gui;
    style::use({});
    double at[3] = {1, 2, 3};
    bool on = true;
    int choice = 0;
    char text[32] = "abc";
    ToastQueue toasts;
    toasts.push("Готово", 0, ToastKind::Success);
    for (int frame = 0; frame < 3; ++frame)
        gui.frame([&] {
            ImGui::Begin("w");
            if (style::section("Section", true, Icon::Model, Icon::Reset)) {
                style::vector_row("Position", at, 3, 1.0f, "%.0f");
                style::number_row("Scale", at, 1.0f, "%.3f");
                style::check_row("On", &on);
                style::integer_row("Number", &choice, 0, 9);
                style::text_row("Text", text, sizeof text);
                style::value_row("Value", "5");
                style::path_row("File", "a/b/c.png");
            }
            style::search("s", "Search", text, sizeof text);
            static constexpr style::Segment kTwo[] = {{"One"}, {"Two", Icon::Grid}};
            style::segmented("seg", kTwo, 0);
            style::button("Do", {.weight = style::Weight::Primary, .icon = Icon::Save, .blocked = "no"});
            style::empty_state("Nothing.");
            const int before = ImGui::GetWindowDrawList()->VtxBuffer.Size;
            for (int i = 0; i < static_cast<int>(Icon::Count); ++i) {
                const int from = ImGui::GetWindowDrawList()->VtxBuffer.Size;
                draw_icon(ImGui::GetWindowDrawList(), {10, 10}, 16, static_cast<Icon>(i), IM_COL32_WHITE);
                SH_CHECK(ImGui::GetWindowDrawList()->VtxBuffer.Size > from);
            }
            SH_CHECK(ImGui::GetWindowDrawList()->VtxBuffer.Size > before);
            draw_toasts(toasts, 500, {0, 0}, {1280, 720});
            ImGui::End();
        });
}

SH_TEST(toasts_count_and_go) {
    ToastQueue queue;
    queue.push("saved\n", 1000);
    queue.push("saved", 1500);
    SH_CHECK(queue.toasts().size() == 1 && queue.toasts()[0].count == 2 && queue.toasts()[0].text == "saved");
    queue.push("broken", 1600, ToastKind::Error);
    SH_CHECK(queue.toasts().size() == 2 && queue.toasts()[0].text == "broken");
    SH_CHECK(ToastQueue::enter(queue.toasts()[0], 1600) == 0.0f);
    SH_CHECK(ToastQueue::leave(queue.toasts()[0], 1700) == 1.0f);
    queue.prune(1500 + 5000);
    SH_CHECK(queue.toasts().size() == 1);  // an error stays longer
    queue.prune(1600 + 60000);
    SH_CHECK(queue.toasts().empty());
    for (int i = 0; i < 9; ++i) queue.push(std::to_string(i), 100000);
    SH_CHECK(queue.toasts().size() == ToastQueue::kMaxToasts);
}
