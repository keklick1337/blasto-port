#include "render/text/system_fonts.h"

#include "engine/log/sh_log.h"

#include <chrono>

namespace sh::text {

std::unique_ptr<i18n::OutlineFont> SystemFonts::find(char32_t cp) {
    if (!catalog_) {
        catalog_ = std::make_unique<i18n::FontCatalog>();
        const auto from = std::chrono::steady_clock::now();
        for (const auto& dir : i18n::system_font_directories()) catalog_->add_directory(dir, i18n::FontTier::System);
        const auto took =
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - from);
        SH_LOG_INFO(RENDER, "%zu font faces of the system, read in %lld ms", catalog_->entries().size(),
                    static_cast<long long>(took.count()));
    }
    const i18n::FontFace* face = catalog_->choose(cp, {});
    if (face == nullptr) {
        SH_LOG_WARN(RENDER, "no font has the character U+%04X", static_cast<unsigned>(cp));
        return nullptr;
    }
    auto font = i18n::OutlineFont::load(*face);
    SH_LOG_INFO(RENDER, "the character U+%04X comes from the font %s %s%s", static_cast<unsigned>(cp),
                face->family.c_str(), face->style.c_str(), font ? "" : ", which cannot be read");
    return font;
}

}  // namespace sh::text
