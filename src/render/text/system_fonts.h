// The fonts of the system, for characters none of the program's own has: a mod in another language, names of files.
#pragma once

#include "i18n/font_catalog.h"
#include "i18n/outline_font.h"

#include <memory>

namespace sh::text {

class SystemFonts {
public:
    // The face of the system that suits `cp` best; empty when none has it. The first call looks through the font
    // folders, which takes a moment.
    std::unique_ptr<i18n::OutlineFont> find(char32_t cp);

private:
    std::unique_ptr<i18n::FontCatalog> catalog_;
};

}  // namespace sh::text
