#include "app/screens/disc_screen.h"

#include "engine/log/sh_log.h"
#include "engine/platform/phone.h"
#include "import/import.h"
#include "render/draw2d/canvas.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace blasto::app {

using sh::draw2d::Align;
using sh::draw2d::Color;
using sh::draw2d::Rect;
using sh::draw2d::TextStyle;

namespace {

constexpr Rect kButton{70.f, 132.f, 180.f, 22.f};

std::string utf8(const std::filesystem::path& path) {
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}

std::filesystem::path from_utf8(const char* text) {
    const std::string s = text;
    return std::filesystem::path(std::u8string(s.begin(), s.end()));
}

}  // namespace

DiscScreen::DiscScreen(Services& services, Import import)
    : services_(services),
      import_(std::move(import)),
      again_(import::installed_version(services.data_dir / "convert").has_value()) {}

DiscScreen::~DiscScreen() {
    cancel_ = true;
    join();
}

void DiscScreen::join() {
    if (worker_.joinable()) worker_.join();
}

std::string DiscScreen::tr(const char* english) const {
    const std::string key = std::string("ui.") + english;
    return services_.strings.has(key) ? std::string(services_.strings(key)) : english;
}

void DiscScreen::begin(const std::filesystem::path& image) {
    if (working_ || done_) return;
    join();
    image_ = image;
    error_.clear();
    working_ = true;
    {
        const std::lock_guard lock(mail_->mutex);
        mail_->stage.clear();
        mail_->done = 0.0;
        mail_->result.reset();
    }
    worker_ = std::thread([this, image, mail = mail_] {
        auto result = import_(image, cancel_, [&mail](std::string_view stage, double done) {
            const std::lock_guard lock(mail->mutex);
            mail->stage = stage;
            mail->done = done;
        });
        const std::lock_guard lock(mail->mutex);
        mail->result = std::move(result);
    });
}

void DiscScreen::ask_for_file() {
    if (dialog_open_ || working_ || !opening_.empty()) return;
    if (sh::phone::kPhone) {
        (void)sh::phone::call("pickDocument");  // the answer comes to follow_picker(), even to a new process
        return;
    }
    dialog_open_ = true;
    static constexpr SDL_DialogFileFilter kFilters[] = {{"Disc image", "cue;bin;zip;CUE;BIN;ZIP"}, {"All files", "*"}};
    const auto answered = [](void* data, const char* const* files, int) {
        const std::unique_ptr<std::shared_ptr<Mail>> mail(static_cast<std::shared_ptr<Mail>*>(data));
        const std::lock_guard lock((*mail)->mutex);
        if (files == nullptr) (*mail)->dialog_error = SDL_GetError();
        else if (files[0] != nullptr) (*mail)->chosen = from_utf8(files[0]);
    };
    SDL_ShowOpenFileDialog(answered, new std::shared_ptr<Mail>(mail_), SDL_GetMouseFocus(), kFilters, 2, nullptr, false);
    dialog_open_ = false;  // a second one may be asked for: the first can be lost behind the window
}

void DiscScreen::follow_picker() {
    if (!sh::phone::kPhone || working_ || done_) return;
    const std::string answer = sh::phone::call("takeDocument");
    if (answer.empty()) return;
    opening_.clear();
    switch (answer[0]) {
        case '~': opening_ = answer.substr(1); break;
        case '-': break;
        case '!': error_ = tr("The system has no file picker."); break;
        case '?': error_ = tr("This file cannot be opened."); break;
        default: begin(answer);
    }
}

void DiscScreen::press(float x, float y) {
    const auto at = services_.renderer.canvas().to_units(x, y);
    if (kButton.contains(at[0], at[1])) ask_for_file();
}

void DiscScreen::handle_event(const SDL_Event& e) {
    switch (e.type) {
        case SDL_EVENT_DROP_FILE:
            if (e.drop.data != nullptr) begin(from_utf8(e.drop.data));
            break;
        case SDL_EVENT_KEY_DOWN:
            if (e.key.repeat) break;
            if (e.key.scancode == SDL_SCANCODE_RETURN || e.key.scancode == SDL_SCANCODE_SPACE) ask_for_file();
            if (e.key.scancode == SDL_SCANCODE_ESCAPE) services_.quit();
            break;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
            if (e.gbutton.button == SDL_GAMEPAD_BUTTON_SOUTH || e.gbutton.button == SDL_GAMEPAD_BUTTON_START) ask_for_file();
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN: {
            if (e.button.button != SDL_BUTTON_LEFT) break;
            SDL_Window* window = SDL_GetWindowFromID(e.button.windowID);
            const float density = window != nullptr ? SDL_GetWindowPixelDensity(window) : 1.f;
            press(e.button.x * density, e.button.y * density);
            break;
        }
        case SDL_EVENT_FINGER_DOWN: {
            const auto& picture = services_.renderer.picture();
            press(e.tfinger.x * static_cast<float>(picture.w), e.tfinger.y * static_cast<float>(picture.h));
            break;
        }
        default: break;
    }
}

std::optional<std::filesystem::path> DiscScreen::finished() {
    follow_picker();
    std::filesystem::path chosen;
    {
        const std::lock_guard lock(mail_->mutex);
        chosen = std::exchange(mail_->chosen, {});
        if (!mail_->dialog_error.empty()) {
            SH_LOG_WARN(GAME, "file dialog: %s", mail_->dialog_error.c_str());
            error_ = tr("The system has no file dialog. Drop the file on this window.");
            mail_->dialog_error.clear();
        }
        if (mail_->result) {
            working_ = false;
            done_ = static_cast<bool>(*mail_->result);
            if (!done_) {
                error_ = mail_->result->error();
                SH_LOG_ERROR(GAME, "%s", error_.c_str());
            }
            mail_->result.reset();
        }
    }
    if (!chosen.empty()) begin(chosen);
    if (!done_) return std::nullopt;
    join();
    return image_;
}

void DiscScreen::draw(double seconds) {
    time_ += seconds;
    auto& canvas = services_.renderer.canvas();
    auto& font = services_.renderer.ui_font();
    canvas.set_units_centered(320.f, 240.f);
    const float left = canvas.left(), width = canvas.right() - left;
    canvas.gradient({left, 0.f, width, 240.f}, Color::rgb(0x0A1030), Color::rgb(0x2A0E3A));
    canvas.rect({left, 58.f, width, 0.75f}, Color::rgb(0xF08020));

    TextStyle title;
    title.size = 26.f;
    title.align = Align::Center;
    title.color = Color::rgb(0xFFA030);
    title.shadow = Color::rgb(0x000000, 0.7f);
    canvas.text(font, 160.f, 26.f, "BLASTO PC", title);

    TextStyle text;
    text.size = 10.f;
    text.align = Align::Center;
    text.color = Color::rgb(0xD8E0F0);
    text.wrap = 280.f;
    if (working_) {
        std::string stage;
        double done = 0.0;
        {
            const std::lock_guard lock(mail_->mutex);
            stage = mail_->stage;
            done = mail_->done;
        }
        canvas.text(font, 160.f, 84.f, tr("Reading the disc. This is done once."), text);
        const auto share = static_cast<float>(std::clamp(done, 0.0, 1.0));
        canvas.frame({60.f, 118.f, 200.f, 10.f}, 0.75f, Color::rgb(0x8090B0));
        canvas.rect({62.f, 120.f, 196.f * share, 6.f}, Color::rgb(0xF0A030));
        text.size = 8.f;
        text.color = Color::rgb(0x8C98B8);
        canvas.text(font, 160.f, 134.f, std::to_string(static_cast<int>(share * 100.f)) + "%  " + stage, text);
        canvas.text(font, 160.f, 200.f, utf8(sh::phone::kPhone ? image_.filename() : image_), text);
        return;
    }
    canvas.text(font, 160.f, 72.f,
                again_
                    ? tr("This version of the program reads the disc differently. Choose the image once more: settings and "
                         "saved games stay.")
                : sh::phone::kPhone
                    ? tr("The game's data is read from your own disc of Blasto (USA, SCUS-94412). Choose its image: the .bin file, or "
                         "a .zip with it. It needs 330 MB of space.")
                    : tr("The game's data is read from your own disc of Blasto (USA, SCUS-94412). Choose its image (.cue, .bin or .zip) "
                         "or drop the file on this window."),
                text);
    const float glow = 0.5f + 0.5f * static_cast<float>(std::sin(time_ * 3.0));
    canvas.rect(kButton, Color::rgb(0x40205A));
    canvas.frame(kButton, 1.f, Color{0.94f, 0.5f + 0.2f * glow, 0.2f, 1.f});
    TextStyle button = text;
    button.color = Color::rgb(0xFFFFFF);
    canvas.text(font, 160.f, kButton.y + 6.f, opening_.empty() ? tr("Choose the disc image") : tr("Opening the file..."), button);
    if (!error_.empty()) {
        text.color = Color::rgb(0xFF7060);
        text.size = 9.f;
        canvas.text(font, 160.f, 168.f, error_, text);
    }
    text.size = 8.f;
    text.color = Color::rgb(0x8C98B8);
    if (sh::phone::kPhone) return;
    canvas.text(font, 160.f, 220.f, tr("Enter: choose a file     Esc: quit"), text);
}

}  // namespace blasto::app
