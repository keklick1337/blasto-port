// The first start: the player shows where the disc image is and sees it being read. Nothing of the game is there yet,
// so it draws with the program's own font.
#pragma once

#include "app/game.h"
#include "formats/common/status.h"

#include <atomic>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

namespace blasto::app {

class DiscScreen {
public:
    // `import` runs on a thread of its own; `cancel` turns true when the program ends.
    using Progress = std::function<void(std::string_view stage, double done)>;
    using Import = std::function<sh::Result<void>(const std::filesystem::path& image, const std::atomic<bool>& cancel,
                                                  const Progress& progress)>;
    DiscScreen(Services& services, Import import);
    ~DiscScreen();

    void begin(const std::filesystem::path& image);
    void handle_event(const SDL_Event& event);
    void draw(double seconds);
    // The image, once everything of it was read.
    std::optional<std::filesystem::path> finished();

private:
    // What other threads hand over: the file dialog of the system and the import.
    struct Mail {
        std::mutex mutex;
        std::filesystem::path chosen;
        std::string dialog_error;
        std::string stage;
        double done = 0.0;
        std::optional<sh::Result<void>> result;
    };
    void ask_for_file();
    void press(float x, float y);  // pixels
    void follow_picker();
    void join();
    std::string tr(const char* english) const;

    Services& services_;
    Import import_;
    bool again_;  // data of an older version is there
    std::shared_ptr<Mail> mail_ = std::make_shared<Mail>();  // the dialog may answer after this screen is gone
    std::thread worker_;
    std::atomic<bool> cancel_{false};
    std::filesystem::path image_;
    std::string error_;
    std::string opening_;  // the document the phone's system is still fetching
    bool working_ = false, done_ = false, dialog_open_ = false;
    double time_ = 0.0;
};

}  // namespace blasto::app
