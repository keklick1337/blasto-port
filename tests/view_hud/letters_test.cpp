#include "i18n/outline_font.h"
#include "i18n/strings.h"
#include "render/text/font.h"
#include "sh_test.h"
#include "view/hud/drawn_letters.h"
#include "view/hud/letter_sheet.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <numeric>
#include <regex>
#include <set>
#include <sstream>
#include <string>

using namespace blasto::view;

namespace {

float covered(const LetterShape& shape, int size, float grow = 0.f) {
    const auto pixels = fill_shape(shape, -4.f, -4.f, 4.f, 4.f, size * 4, size * 4, grow);
    return static_cast<float>(std::accumulate(pixels.begin(), pixels.end(), 0L)) / 255.f / 16.f;
}

}  // namespace

SH_TEST(a_traced_shape_covers_what_its_pixels_did) {
    const auto square = trace_shape(20, 20, [](int x, int y) { return x >= 3 && x < 17 && y >= 3 && y < 17; });
    SH_CHECK(square.contours.size() == 1 && std::abs(covered(square, 28) - 196.f) < 4.f);
    const auto ring = trace_shape(24, 24, [](int x, int y) {
        const float d = std::hypot(static_cast<float>(x) - 11.5f, static_cast<float>(y) - 11.5f);
        return d < 11.f && d > 5.f;
    });
    const float area = 3.14159f * (121.f - 25.f);
    SH_CHECK(ring.contours.size() == 2 && std::abs(covered(ring, 32) - area) < area * 0.04f);
    // The edge of a slanted line is one straight line, not a stair.
    const auto wedge = trace_shape(30, 30, [](int x, int y) { return x * 3 < y; });
    SH_CHECK(wedge.contours.size() == 1 && wedge.contours[0].size() < 40);
    SH_CHECK(covered(square, 28, 1.f) > covered(square, 28) + 50.f);
    SH_CHECK(trace_shape(8, 8, [](int, int) { return false; }).empty());
    // Two pixels that touch at a corner, one alone, a full picture: no crash, no endless loop.
    (void)trace_shape(4, 4, [](int x, int y) { return x == y; });
    (void)trace_shape(1, 1, [](int, int) { return true; });
    SH_CHECK(!trace_shape(6, 6, [](int, int) { return true; }).empty());
}

SH_TEST(every_letter_of_the_texts_has_a_shape) {
    std::map<std::string, std::unique_ptr<sh::i18n::OutlineFont>, std::less<>> fonts;
    for (const sh::text::LanguageFont& font : sh::text::builtin_language_fonts())
        fonts.emplace(font.language, sh::i18n::OutlineFont::from_bytes({font.bytes.begin(), font.bytes.end()}));
    const auto ui = sh::text::builtin_ui_font();
    const auto inter = sh::i18n::OutlineFont::from_bytes({ui.begin(), ui.end()});
    int languages = 0;
    for (const auto& file : std::filesystem::directory_iterator(BL_SOURCE_DIR "/gamedata/text")) {
        const std::string language = file.path().stem().string();
        std::ifstream in(file.path(), std::ios::binary);
        std::stringstream text;
        text << in.rdbuf();
        const std::string all = sh::text::visual_order(text.str());
        SH_CHECK(!all.empty());
        ++languages;
        const auto own = fonts.find(language);
        std::set<char32_t> lacking;
        for (std::size_t at = 0; at < all.size();) {
            const char32_t c = to_capital(sh::text::next_char(all, at));
            if (c <= 0x7F || c == 0xA0) continue;
            const Marked marked = marked_letter(c);
            const bool drawn = drawn_letter(c) != nullptr || large_font_cell(twin_of(c).c) != nullptr || c == U'¿' ||
                               c == U'¡' || c == U'„' || (marked.base != 0 && drawn_letter(marked.mark) != nullptr);
            // The languages with a font of their own are drawn in it; the others all in the manner of the game.
            const bool there = own != fonts.end() ? drawn || own->second->has(c) || inter->has(c) : drawn;
            if (!there) lacking.insert(c);
        }
        for (const char32_t c : lacking)
            std::printf("no letter U+%04X for %s\n", static_cast<unsigned>(c), language.c_str());
        SH_CHECK(lacking.empty());
    }
    SH_CHECK(languages >= 14);
    for (const char32_t c : {U'Б', U'Ф', U'Щ', U'Æ', U'Œ', U'ß', U'Ł', kSmallE}) {
        const DrawnLetter* letter = drawn_letter(c);
        SH_CHECK(letter != nullptr && covered(letter->shape, 44) > 150.f);
    }
    // The capital of the Turkish i with a dot keeps it, the one without has none.
    SH_CHECK(to_capital(U'ı') == U'I' && to_capital(U'İ') == U'İ' && to_capital(U'ş') == U'Ş');
    SH_CHECK(to_capital(U'ź') == U'Ź' && to_capital(U'ł') == U'Ł' && to_capital(U'é') == U'É' &&
             to_capital(U'÷') == U'÷');
}

// Of each text in one language: the keys, and what the program puts something else in the place of.
SH_TEST(every_language_has_every_text) {
    const auto read = [](const std::filesystem::path& file) {
        std::ifstream in(file, std::ios::binary);
        std::stringstream text;
        text << in.rdbuf();
        sh::i18n::Strings::Table table;
        SH_CHECK(static_cast<bool>(sh::i18n::Strings::merge(table, text.str())));
        return table;
    };
    const std::filesystem::path folder = BL_SOURCE_DIR "/gamedata/text";
    const auto english = read(folder / "en.json"), russian = read(folder / "ru.json");
    const auto of_editor = [](const std::string& key) {
        return key.starts_with("editor") || key.starts_with("panels");
    };
    const auto places = [](const std::string& text) {
        std::multiset<std::string> found;
        static const std::regex kPlace("\\{[a-z_0-9]+\\}|[*#]|\n");
        for (std::sregex_iterator at(text.begin(), text.end(), kPlace), end; at != end; ++at) found.insert(at->str());
        return found;
    };
    for (const auto& file : std::filesystem::directory_iterator(folder)) {
        const std::string language = file.path().stem().string();
        if (language == "en") continue;
        const auto table = read(file.path());
        for (const auto& [key, text] : russian) {
            if (of_editor(key)) continue;  // the editor speaks English and Russian
            const auto own = table.find(key);
            const auto base = english.find(key);
            const std::string original = base != english.end()       ? base->second
                                         : key.starts_with("title.") ? std::string()
                                                                     : key.substr(key.find('.') + 1);
            const bool right = own != table.end() && !own->second.empty() && places(own->second) == places(original);
            if (!right) std::printf("%s: %s\n", language.c_str(), key.c_str());
            SH_CHECK(right);
        }
        for (const auto& [key, text] : table) SH_CHECK(russian.contains(key));
    }
}

SH_TEST(arabic_is_joined_and_goes_from_right_to_left) {
    // "lam alef" is one sign; the full stop of a sentence stands at its left end.
    const std::string ordered = sh::text::visual_order("سلام.");
    std::size_t at = 0;
    SH_CHECK(sh::text::next_char(ordered, at) == U'.');
    SH_CHECK(ordered == ".م\uFEFC\uFEB3");
    SH_CHECK(sh::text::visual_order("F10 test") == "F10 test");
    // A button's name first: the sentence is Arabic all the same, so its beginning is on the right.
    SH_CHECK(sh::text::visual_order("L2 سلام").ends_with(" L2"));
    SH_CHECK(sh::text::visual_order("Folder: سلام").starts_with("Folder: "));
}
