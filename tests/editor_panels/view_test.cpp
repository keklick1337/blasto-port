// The code field with a real keyboard behind it, without a window: what is typed goes through Dear ImGui as in the
// game.
#include "editor/panels/code_view.h"
#include "editor/style/style.h"
#include "framework/sh_test.h"

#include <initializer_list>
#include <string>

using namespace blasto::editor;

namespace {

class Typist {
public:
    explicit Typist(const std::string& text, bool read_only = false) : read_only_(read_only) {
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.DisplaySize = {1280, 720};
        io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
        io.ConfigInputTrickleEventQueue = false;
        style::use({});
        document.reset(text);
        content.scripts = {"ENDPLAT", "BABE"};
        view.focus();
        frame(3);
    }
    ~Typist() {
        for (ImTextureData* t : ImGui::GetPlatformIO().Textures) t->SetStatus(ImTextureStatus_Destroyed);
        ImGui::DestroyContext();
    }
    void frame(int count = 1) {
        for (int i = 0; i < count; ++i) {
            ImGui::GetIO().DeltaTime = 1.0f / 60.0f;
            ImGui::NewFrame();
            ImGui::SetNextWindowSize({900, 600});
            ImGui::Begin("code");
            view.draw("##code", {880, 560}, read_only_, content);
            ImGui::End();
            ImGui::Render();
            for (ImTextureData* t : ImGui::GetPlatformIO().Textures) {
                if (t->Status != ImTextureStatus_OK) t->SetTexID(1);
                t->SetStatus(ImTextureStatus_OK);
            }
        }
    }
    void type(const char* text) {
        for (const char* c = text; *c != '\0'; ++c) {
            ImGui::GetIO().AddInputCharacter(static_cast<unsigned>(*c));
            frame();
        }
        frame();
    }
    void press(std::initializer_list<ImGuiKey> keys) {
        ImGuiIO& io = ImGui::GetIO();
        for (const ImGuiKey k : keys) io.AddKeyEvent(k, true);
        frame();
        for (const ImGuiKey k : keys) io.AddKeyEvent(k, false);
        frame(2);
    }
    void caret(int at) {
        view.select({at, at});
        frame(3);
    }
    std::string text() const { return std::string(document.text()); }

    TextDocument document;
    CodeView view{document};
    blasto::editor::lua::Content content;

private:
    bool read_only_;
};

}  // namespace

SH_TEST(typing_reaches_the_document) {
    Typist t("local a = 1\n");
    t.caret(12);
    t.type("a = 2");
    SH_CHECK(t.text() == "local a = 1\na = 2");
    SH_CHECK(t.view.caret() == 17 && t.document.changed());
    t.press({ImGuiMod_Ctrl, ImGuiKey_Z});
    SH_CHECK(t.text() == "local a = 1\n" && !t.document.changed());
    t.press({ImGuiMod_Ctrl, ImGuiKey_Y});
    SH_CHECK(t.text() == "local a = 1\na = 2");
}

SH_TEST(a_name_is_completed_with_tab) {
    Typist t("script(\"A\", \"OBJ\", function(self, s)\n    \nend)\n");
    t.caret(41);
    t.type("self:set_shared_v");
    SH_CHECK(t.view.completing());
    t.press({ImGuiKey_Tab});
    SH_CHECK(!t.view.completing());
    SH_CHECK(t.text().find("self:set_shared_value(") != std::string::npos);
    t.press({ImGuiMod_Ctrl, ImGuiKey_Z});
    SH_CHECK(t.text().find("set_shared_value") == std::string::npos);
}

SH_TEST(escape_closes_the_list_and_enter_goes_on) {
    Typist t("");
    t.type("  sel");
    SH_CHECK(t.view.completing());
    t.press({ImGuiKey_Escape});
    SH_CHECK(!t.view.completing() && t.text() == "  sel");
    t.press({ImGuiKey_Enter});
    SH_CHECK(t.text() == "  sel\n  ");
}

SH_TEST(lines_are_moved_in_and_commented) {
    Typist t("a = 1\nb = 2\n");
    t.view.select({0, 11});
    t.frame(3);
    t.press({ImGuiKey_Tab});
    SH_CHECK(t.text() == "    a = 1\n    b = 2\n");
    t.press({ImGuiMod_Shift, ImGuiKey_Tab});
    SH_CHECK(t.text() == "a = 1\nb = 2\n");
    t.press({ImGuiMod_Ctrl, ImGuiKey_Slash});
    SH_CHECK(t.text() == "-- a = 1\n-- b = 2\n");
    t.press({ImGuiMod_Ctrl, ImGuiKey_Slash});
    SH_CHECK(t.text() == "a = 1\nb = 2\n");
}

SH_TEST(a_script_of_the_disc_does_not_change) {
    Typist t("a = 1\n", true);
    t.caret(5);
    t.type("0");
    t.press({ImGuiKey_Enter});
    t.press({ImGuiKey_Tab});
    t.press({ImGuiMod_Ctrl, ImGuiKey_Slash});
    t.press({ImGuiMod_Ctrl, ImGuiKey_D});
    SH_CHECK(t.text() == "a = 1\n" && !t.document.changed());
}

SH_TEST(another_text_takes_the_place_of_the_first) {
    Typist t("one\ntwo\nthree\n");
    t.caret(10);
    t.document.reset("x\n");
    t.view.reset();
    t.frame(3);
    SH_CHECK(t.text() == "x\n" && t.view.caret() <= 2);
    t.view.focus();
    t.caret(1);
    t.type("y");
    SH_CHECK(t.text() == "xy\n");
}
