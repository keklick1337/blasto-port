// The readers over every file of the disc's archive. The `raw` folder of an import holds them (BLASTO_DATA);
// without it the cases are skipped.

#include "framework/disc_data.h"
#include "framework/sh_test.h"

#include "formats/blasto/blf.h"
#include "formats/blasto/bof.h"
#include "formats/blasto/level_files.h"
#include "formats/blasto/music.h"
#include "formats/blasto/nmc.h"
#include "formats/blasto/sound_bank.h"
#include "formats/blasto/speech.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>

namespace {

namespace fs = std::filesystem;
namespace fmt = blasto::fmt;

fs::path archive_dir() {
    const fs::path dir = blasto::test::disc_files(BL_WORK_DIR);
    if (!fs::is_directory(dir / "LEVEL1")) {
        SH_SKIP("no files of the disc (BLASTO_DATA made with --raw)");
    }
    return dir;
}

std::vector<std::uint8_t> read(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

std::vector<fs::path> files(const std::string& dir, const std::string& extension) {
    std::vector<fs::path> out;
    for (const auto& entry : fs::recursive_directory_iterator(archive_dir() / dir)) {
        if (entry.path().extension() == extension) {
            out.push_back(entry.path());
        }
    }
    return out;
}

template <typename T>
bool good(const sh::Result<T>& result, const fs::path& path) {
    if (!result) {
        std::printf("    %s: %s\n", path.filename().c_str(), result.error().c_str());
    }
    return static_cast<bool>(result);
}

// Files of the disc that the game itself refuses.
const std::set<std::string> kOldModels = {"BCCHAIR.BOF",  "GUN1.BOF",  "MINE.BOF",
                                          "BLASTOKF.BOF", "BLAST.BOF", "FRED.BOF"};

SH_TEST(disc_tim) {
    for (const fs::path& path : files("LEVEL1", ".TIM")) {
        SH_CHECK(good(fmt::parse_tim_texture(read(path), path.stem().string()), path));
    }
}

SH_TEST(disc_bof) {
    for (const fs::path& path : files("LEVEL1", ".BOF")) {
        const bool old = kOldModels.contains(path.filename().string());
        const auto model = fmt::parse_bof(read(path));
        SH_CHECK(old ? !model : good(model, path));
        if (model) {
            SH_CHECK(!model.value().polygons.empty());
        }
    }
}

SH_TEST(disc_blo) {
    for (const fs::path& path : files("LEVEL1", ".BLO")) {
        const auto data = read(path);
        const auto model = fmt::parse_blo(data);
        SH_CHECK(good(model, path));
        SH_CHECK(!model || model.value().file_bytes == static_cast<std::int64_t>(data.size()));
    }
}

SH_TEST(disc_blf) {
    for (const fs::path& path : files("LEVEL1", ".BLF")) {
        const auto level = fmt::parse_blf(read(path));
        SH_CHECK(good(level, path));
        std::size_t polygons = 0;
        for (const fmt::LevelCell& cell : level.value().cells) {
            polygons += cell.polygons.size();
        }
        SH_CHECK(polygons > 0);
    }
}

SH_TEST(disc_nmc) {
    for (const fs::path& path : files("LEVEL1", ".NMC")) {
        SH_CHECK(good(fmt::parse_nmc(read(path)), path));
    }
}

SH_TEST(disc_sound) {
    for (const fs::path& path : files("LEVEL1/AUDIO", ".VH")) {
        fs::path body = path;
        body.replace_extension(".VHB");
        SH_CHECK(good(fmt::parse_sound_bank(read(path), read(body)), path));
    }
    for (const char* extension : {".MMD", ".MDI"}) {
        for (const fs::path& path : files("LEVEL1/AUDIO", extension)) {
            const auto music = fmt::parse_music(read(path));
            SH_CHECK(good(music, path));
            SH_CHECK(!music || music.value().trailing_bytes < 4);
        }
    }
    for (const fs::path& path : files("XA", ".XH")) {
        SH_CHECK(good(fmt::parse_speech_index(read(path)), path));
    }
}

SH_TEST(disc_small_files) {
    const fs::path level = archive_dir() / "LEVEL1";
    const auto links = fmt::parse_level_links(read(level / "LEVELLNK/LEVELS.LK"));
    SH_CHECK(links && links.value().size() == 28);
    const auto maps = fmt::parse_map_info(read(level / "MAPS/MAPINFO"));
    SH_CHECK(maps && maps.value().size() == 13);
    const auto heads = fmt::parse_blh(read(level / "PRELOAD/BLFHEAD.BLH"));
    SH_CHECK(heads && heads.value().size() == 64);
    const auto streams = fmt::parse_animation_streams(read(level / "ANIMDAT.STE"));
    SH_CHECK(streams && streams.value().size() == 14);
    for (const fs::path& path : files("LEVEL1/KEYDEMOS", ".KEY")) {
        SH_CHECK(good(fmt::parse_key_demo(read(path)), path));
    }
    SH_CHECK(!fmt::parse_file_list(read(level / "PRELOAD/FILELIST")).empty());
}

}  // namespace
