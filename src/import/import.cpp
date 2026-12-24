#include "import/import.h"

#include "formats/common/json.h"
#include "import/converters.h"
#include "import/game_disc.h"
#include "import/output.h"
#include "import/tasks.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <memory>
#include <system_error>

namespace blasto::import {
namespace {

namespace fs = std::filesystem;

constexpr std::string_view kVersionFile = "version.json";
constexpr std::string_view kArchiveDirectory = "raw/";

// Files that share data between their tasks.
struct Context {
    const GameDisc& disc;
    Output& output;
    TextureExport textures;
    OpenExport open;
    bool keep_raw = false;
};

sh::Result<void> convert_file(Context& context, const fmt::LfsFile& file) {
    const auto bytes = context.disc.read(file);
    if (!bytes) {
        return sh::Result<void>::fail(bytes.error());
    }
    if (context.keep_raw) {
        auto written = context.output.write(std::string(kArchiveDirectory) + file.path, bytes.value());
        if (!written) return written;
    }
    if (OpenExport::handles(file.path)) return context.open.convert(file.path, bytes.value());
    if (file.path.ends_with(".TIM")) return context.textures.convert_tim(file.path, bytes.value());
    if (file.path.ends_with(".VH")) {
        const fmt::LfsFile* body = context.disc.archive().find(file.path + "B");
        const auto samples = body != nullptr ? context.disc.read(*body)
                                             : sh::Result<ByteVector>::fail(file.path + ": without a .VHB file");
        return samples ? convert_sound_bank(file.path, bytes.value(), samples.value(), context.output)
                       : sh::Result<void>::fail(samples.error());
    }
    if (file.path.ends_with(".MMD") || file.path.ends_with(".MDI")) {
        return convert_music(file.path, bytes.value(), context.output);
    }
    return sh::Result<void>::ok();
}

// A copy with reading errors would give a game with holes in it. A task looks at a part of the disc.
void add_disc_checks(const sh::disc::Image& image, std::vector<Task>& tasks) {
    constexpr std::uint32_t kPart = 16384;
    for (std::uint32_t first = 0; first < image.sector_count(); first += kPart) {
        const std::uint32_t end = std::min(first + kPart, image.sector_count());
        tasks.push_back({"the disc", (end - first) * 64, [&image, first, end] {
                             for (std::uint32_t sector = first; sector < end; ++sector) {
                                 if (!image.sector_is_sound(sector)) {
                                     return sh::Result<void>::fail("the disc image is damaged at sector " +
                                                                   std::to_string(sector) +
                                                                   ": read it from the disc again");
                                 }
                             }
                             return sh::Result<void>::ok();
                         }});
    }
}

sh::Result<void> convert_disc(const GameDisc& disc, const Request& request, Output& output,
                              const ProgressFn& progress) {
    using Out = sh::Result<void>;
    const OpenExport::Archive archive{[&disc](const std::string& path) { return disc.archive().find(path) != nullptr; },
                                      [&disc](const std::string& path) {
                                          const fmt::LfsFile* file = disc.archive().find(path);
                                          return file != nullptr ? disc.read(*file)
                                                                 : sh::Result<ByteVector>::fail(path + " is missing");
                                      }};
    Context context{disc, output, TextureExport(output), {archive, output, context.textures}, request.keep_raw};
    std::vector<Task> tasks;
    for (const fmt::LfsFile& file : disc.archive().files) {
        // Levels hold most pictures; they take longer than their size tells.
        const bool pictures = OpenExport::handles(file.path) || file.path.ends_with(".TIM");
        const std::uint64_t factor = pictures ? 4 : 1;
        tasks.push_back({file.path, file.size * factor + 1, [&context, &file] { return convert_file(context, file); }});
    }
    add_disc_checks(disc.image(), tasks);
    auto speech = speech_tasks(disc, output);
    auto movies = movie_tasks(disc, output);
    if (!speech || !movies) {
        return Out::fail(speech ? movies.error() : speech.error());
    }
    std::move(speech.value().begin(), speech.value().end(), std::back_inserter(tasks));
    std::move(movies.value().begin(), movies.value().end(), std::back_inserter(tasks));
    std::map<std::int32_t, std::vector<std::string>> titles;
    tasks.push_back({"BLASTO.EXE", 1, [&] {
                         const auto info = disc.find("BLASTO.EXE");
                         const auto program =
                             info ? disc.read(info.value()) : sh::Result<ByteVector>::fail(info.error());
                         if (!program) return Out::fail(program.error());
                         auto lines = read_titles(program.value());
                         if (!lines) return Out::fail(lines.error());
                         titles = std::move(lines.value());
                         return convert_tables(program.value(), output);
                     }});
    constexpr double kFirstPart = 0.95;
    const auto part = [&progress](double from, double to) {
        return !progress ? ProgressFn() : ProgressFn([&progress, from, to](std::string_view stage, double fraction) {
            progress(stage, from + (to - from) * fraction);
        });
    };
    if (auto done = run_tasks(std::move(tasks), request.threads, request.cancel, part(0, kFirstPart)); !done) {
        return done;
    }
    if (auto done = context.textures.finish(); !done) {
        return done;
    }
    if (auto done = run_tasks(context.open.level_tasks(), request.threads, request.cancel, part(kFirstPart, 1));
        !done) {
        return done;
    }
    if (auto done = context.open.write_level_list(titles); !done) {
        return done;
    }
    sh::json::Writer version(true);
    version.begin_object().member("import_version", kImportVersion).member("game", kGameId).end_object();
    return output.write(kVersionFile, version.str());
}

// A sibling that no other import uses.
fs::path sibling(const fs::path& directory, const char* suffix) {
    fs::path path = directory;
    path += suffix;
    return path;
}

bool may_replace(const fs::path& directory) {
    std::error_code error;
    return !fs::exists(directory, error) || fs::is_empty(directory, error) || installed_version(directory).has_value();
}

// Puts `fresh` in the place of `target`.
sh::Result<void> swap_in(const fs::path& fresh, const fs::path& target) {
    using Out = sh::Result<void>;
    std::error_code error;
    const fs::path old = sibling(target, ".old");
    fs::remove_all(old, error);
    if (fs::exists(target, error)) {
        fs::rename(target, old, error);
        if (error) {
            return Out::fail(target.string() + ": cannot be replaced: " + error.message());
        }
    }
    fs::rename(fresh, target, error);
    if (error) {
        const std::string message = error.message();
        fs::rename(old, target, error);
        return Out::fail(target.string() + ": " + message);
    }
    fs::remove_all(old, error);
    return Out::ok();
}

}  // namespace

sh::Result<Report> import_disc(const Request& request, const ProgressFn& progress) {
    using Out = sh::Result<Report>;
    const fs::path target = request.output.has_filename() ? request.output : request.output.parent_path();
    if (target.empty()) {
        return Out::fail("no output directory");
    }
    if (!may_replace(target)) {
        return Out::fail(target.string() + ": holds files that no import made; choose another directory");
    }
    const auto disc = GameDisc::open(request.image);
    if (!disc) {
        return Out::fail(disc.error());
    }
    const fs::path work = sibling(target, ".partial");
    std::error_code error;
    fs::remove_all(work, error);
    fs::create_directories(work, error);
    if (error) {
        return Out::fail(work.string() + ": " + error.message());
    }
    Output output(work);
    auto done = convert_disc(disc.value(), request, output, progress);
    if (done) {
        done = swap_in(work, target);
    }
    if (!done) {
        fs::remove_all(work, error);
        return Out::fail(done.error());
    }
    if (progress) {
        progress("", 1.0);
    }
    return Out::ok(output.report());
}

std::optional<int> installed_version(const fs::path& output) {
    std::ifstream file(output / kVersionFile, std::ios::binary);
    if (!file) {
        return std::nullopt;
    }
    const std::string text{std::istreambuf_iterator<char>(file), {}};
    const auto json = sh::json::parse(text);
    const sh::json::Value* version = json ? json.value().find("import_version") : nullptr;
    if (version == nullptr || !version->is_integer()) {
        return std::nullopt;
    }
    return static_cast<int>(version->integer());
}

bool is_game_disc(const fs::path& image, std::string* why_not) {
    const auto disc = GameDisc::open(image);
    if (!disc && why_not != nullptr) {
        *why_not = disc.error();
    }
    return static_cast<bool>(disc);
}

std::optional<fs::path> find_game_disc(const std::vector<fs::path>& directories) {
    // A .cue names the right file of several; a bare .bin is the last resort.
    for (const std::string_view extension : {".cue", ".zip", ".bin"}) {
        for (const fs::path& directory : directories) {
            std::vector<fs::path> candidates;
            std::error_code error;
            for (fs::directory_iterator it(directory, error), end; !error && it != end; it.increment(error)) {
                std::string found = it->path().extension().string();
                std::transform(found.begin(), found.end(), found.begin(),
                               [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
                if (found == extension) {
                    candidates.push_back(it->path());
                }
            }
            std::sort(candidates.begin(), candidates.end());
            for (const fs::path& candidate : candidates) {
                if (is_game_disc(candidate)) {
                    return candidate;
                }
            }
        }
    }
    return std::nullopt;
}

}  // namespace blasto::import
