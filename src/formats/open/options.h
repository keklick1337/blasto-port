#pragma once

#include "formats/open/picture.h"
#include "formats/open/report.h"

#include <string>

namespace blasto::open {

struct WriteOptions {
    std::string texture_folder;  // relative address of the folder with the pictures, ending in '/'
    std::string name = "level";
    // Pictures a level uses but does not have. Without it they are missing in other programs.
    FindPicture find_picture;
};

struct ReadOptions {
    // The size of pictures that the file does not know: those of a level or model made in another program.
    FindPicture find_picture;
    Report* report = nullptr;
};

}  // namespace blasto::open
