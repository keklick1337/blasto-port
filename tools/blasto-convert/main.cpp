// blasto-convert: levels and models between the formats of the disc and those that other programs read, and a check of
// files that come from there.

#include "check.h"
#include "formats/blasto/nmc.h"
#include "formats/open/key_demo.h"
#include "formats/open/level.h"
#include "formats/open/placement.h"
#include "formats/open/skin_model.h"
#include "formats/open/static_model.h"
#include "import/converters.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <map>
#include <string_view>

namespace {

namespace fs = std::filesystem;
namespace bi = blasto::import;
namespace open = blasto::open;
namespace fmt = blasto::fmt;
using namespace blasto::convert;

constexpr const char* kUsage =
    "usage: blasto-convert check FILE... [--data DIR]\n"
    "           what the game makes of a .glb (level or model) or .json, and what is wrong with it\n"
    "       blasto-convert open FILE|FOLDER... OUT\n"
    "           files of the disc (BLF, BLO, BOF, NMC, KEY, TIM) to .glb, .json and .png below OUT, laid out as in\n"
    "           gamedata/convert; of a folder that holds LEVEL1 also levels.json\n"
    "       blasto-convert raw FILE.json OUT.(NMC|KEY)\n"
    "           what stands in a level, or a demo, back into the format of the disc\n"
    "       blasto-convert exact IN.glb OUT.glb [--data DIR]\n"
    "           a level or model from another program with all numbers of the game computed and stored\n"
    "  --data DIR   gamedata/convert of an import: where pictures are that a level shares with others\n";

int fail(const std::string& message) {
    std::fprintf(stderr, "blasto-convert: %s\n", message.c_str());
    return 1;
}

bool write_file(const fs::path& path, fmt::Bytes data) {
    std::error_code error;
    if (path.has_parent_path()) fs::create_directories(path.parent_path(), error);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    out.close();
    return static_cast<bool>(out);
}

// The path in the archive: from "LEVEL1" on, or for a file by itself from its extension.
std::string archive_path(const fs::path& file) {
    const std::string whole = fs::absolute(file).generic_string();
    if (const auto at = whole.rfind("/LEVEL1/"); at != whole.npos) return whole.substr(at + 1);
    const std::string extension = file.extension().string();
    return "LEVEL1/" + (extension.empty() ? "" : extension.substr(1) + "/") + file.filename().string();
}

int to_open(const std::vector<fs::path>& inputs, const fs::path& target) {
    std::map<std::string, fs::path> files;
    for (const fs::path& input : inputs) {
        std::error_code error;
        if (!fs::is_directory(input, error)) {
            files.emplace(archive_path(input), input);
            continue;
        }
        for (const auto& entry : fs::recursive_directory_iterator(input, error)) {
            if (entry.is_regular_file()) files.emplace(archive_path(entry.path()), entry.path());
        }
        if (error) return fail(input.string() + ": " + error.message());
    }
    const bi::OpenExport::Archive archive{[&](const std::string& path) { return files.contains(path); },
                                          [&](const std::string& path) {
                                              const auto it = files.find(path);
                                              auto bytes = it != files.end() ? read_file(it->second) : std::nullopt;
                                              return bytes ? sh::Result<bi::ByteVector>::ok(std::move(*bytes))
                                                           : sh::Result<bi::ByteVector>::fail(path + " cannot be read");
                                          }};
    bi::Output output(target);
    bi::TextureExport textures(output);
    bi::OpenExport exporter(archive, output, textures);
    for (const auto& [path, file] : files) {
        const bool picture = path.ends_with(".TIM");
        if (!picture && !bi::OpenExport::handles(path)) continue;
        const auto bytes = archive.read(path);
        if (!bytes) return fail(bytes.error());
        const auto done = picture ? textures.convert_tim(path, bytes.value()) : exporter.convert(path, bytes.value());
        if (!done) return fail(done.error());
    }
    if (const auto done = textures.finish(); !done) return fail(done.error());
    for (const bi::Task& task : exporter.level_tasks()) {
        if (const auto done = task.run(); !done) return fail(done.error());
    }
    if (archive.has("LEVEL1/LEVELLNK/LEVELS.LK") && archive.has("LEVEL1/MAPS/MAPINFO")) {
        if (const auto done = exporter.write_level_list({}); !done) return fail(done.error());
    }
    const bi::Report report = output.report();
    for (const bi::Skipped& skipped : report.skipped) {
        std::printf("not converted: %s: %s\n", skipped.path.c_str(), skipped.reason.c_str());
    }
    std::printf("%llu files, %.1f MB\n", static_cast<unsigned long long>(report.files),
                static_cast<double>(report.bytes) / 1e6);
    return report.skipped.empty() ? 0 : 1;
}

int to_raw(const fs::path& input, const fs::path& output) {
    const auto bytes = read_file(input);
    if (!bytes) return fail("cannot read " + input.string());
    const std::string_view text(reinterpret_cast<const char*>(bytes->data()), bytes->size());
    std::vector<std::uint8_t> raw;
    if (output.extension() == ".NMC") {
        const auto placement = open::read_placement(text);
        if (!placement) return fail(input.string() + ": " + placement.error());
        raw = fmt::write_nmc(placement.value());
    } else if (output.extension() == ".KEY") {
        const auto demo = open::read_key_demo(text);
        if (!demo) return fail(input.string() + ": " + demo.error());
        for (const std::uint16_t buttons : demo.value()) {
            raw.push_back(static_cast<std::uint8_t>(buttons));
            raw.push_back(static_cast<std::uint8_t>(buttons >> 8));
        }
    } else {
        return fail("only .NMC and .KEY are written: the game needs no other file of the disc's formats");
    }
    return write_file(output, raw) ? 0 : fail("cannot write " + output.string());
}

int to_exact(const fs::path& input, const fs::path& output, const fs::path& data) {
    const auto bytes = read_file(input);
    if (!bytes) return fail("cannot read " + input.string());
    const Kind kind = kind_of(input, *bytes);
    const open::FindPicture find = pictures_for(input, kind, data);
    open::Report report;
    const open::ReadOptions reading{find, &report};
    const std::string name = output.stem().string();
    const char* folder = kind == Kind::Level ? "BLF/" : kind == Kind::SkinModel ? "BOF/" : "BLO/";
    const open::WriteOptions writing{std::string("../textures/LEVEL1/") + folder + name + "/", name, find};
    auto glb = sh::Result<std::vector<std::uint8_t>>::fail("");
    const auto convert = [&](const auto& model, const auto& write) {
        glb = model ? write(model.value(), writing) : sh::Result<std::vector<std::uint8_t>>::fail(model.error());
    };
    if (kind == Kind::Level) convert(open::read_level(*bytes, reading), open::write_level);
    if (kind == Kind::StaticModel) convert(open::read_static_model(*bytes, reading), open::write_static_model);
    if (kind == Kind::SkinModel) convert(open::read_skin_model(*bytes, reading), open::write_skin_model);
    for (const std::string& note : report.notes) std::printf("note: %s\n", note.c_str());
    if (!glb) return fail(input.string() + ": " + glb.error());
    return write_file(output, glb.value()) ? 0 : fail("cannot write " + output.string());
}

}  // namespace

int main(int argc, char** argv) {
    std::vector<fs::path> paths;
    fs::path data;
    for (int i = 2; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--data" && i + 1 < argc) {
            data = argv[++i];
        } else if (arg.starts_with("--")) {
            return std::fputs(kUsage, stderr), 2;
        } else {
            paths.emplace_back(argv[i]);
        }
    }
    const std::string_view command = argc > 1 ? argv[1] : "";
    if (command == "check" && !paths.empty()) {
        bool good = true;
        for (const fs::path& path : paths) good = check(path, data) && good;
        return good ? 0 : 1;
    }
    if (command == "open" && paths.size() >= 2) return to_open({paths.begin(), paths.end() - 1}, paths.back());
    if (command == "raw" && paths.size() == 2) return to_raw(paths[0], paths[1]);
    if (command == "exact" && paths.size() == 2) return to_exact(paths[0], paths[1], data);
    std::fputs(kUsage, stderr);
    return 2;
}
