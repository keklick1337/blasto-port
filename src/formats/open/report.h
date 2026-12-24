#pragma once

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace blasto::open {

// What a reader or a build step has to say about a file that it could use: things it had to guess or to change.
struct Report {
    // True: the file is as this program wrote it, and all numbers were taken as they are.
    bool exact = false;
    std::vector<std::string> notes;
    std::size_t notes_left_out = 0;

    void note(std::string text) {
        constexpr std::size_t kMost = 40;
        if (std::find(notes.begin(), notes.end(), text) != notes.end()) return;
        if (notes.size() < kMost) {
            notes.push_back(std::move(text));
        } else {
            ++notes_left_out;
        }
    }
};

}  // namespace blasto::open
