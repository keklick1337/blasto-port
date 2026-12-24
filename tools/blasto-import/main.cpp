// blasto-import: converts a disc image of the game into the directory the port runs from.

#include "import/import.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>

namespace {

constexpr const char* kUsage =
    "usage: blasto-import IMAGE OUTDIR [--threads N] [--raw] [--quiet]\n"
    "  IMAGE    Blasto (USA, SCUS-944.12): .cue, .bin with 2352-byte sectors, or a .zip of them;\n"
    "           a directory is searched for one\n"
    "  OUTDIR   gamedata/convert of the port; replaced when the import succeeds\n"
    "  --raw    also copy the files of the disc as they are, for the tools and tests that read them\n";

}  // namespace

int main(int argc, char** argv) {
    namespace bi = blasto::import;
    bi::Request request;
    bool quiet = false;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--quiet") {
            quiet = true;
        } else if (arg == "--raw") {
            request.keep_raw = true;
        } else if (arg == "--threads" && i + 1 < argc) {
            request.threads = static_cast<unsigned>(std::strtoul(argv[++i], nullptr, 10));
        } else if (!arg.starts_with("--") && request.image.empty()) {
            request.image = arg;
        } else if (!arg.starts_with("--") && request.output.empty()) {
            request.output = arg;
        } else {
            std::fputs(kUsage, stderr);
            return 2;
        }
    }
    if (request.output.empty()) {
        std::fputs(kUsage, stderr);
        return 2;
    }
    if (std::filesystem::is_directory(request.image)) {
        const auto found = bi::find_game_disc({request.image});
        if (!found) {
            std::fprintf(stderr, "%s: no image of the game in this directory\n", request.image.string().c_str());
            return 1;
        }
        request.image = *found;
    }

    const auto report = bi::import_disc(request, [&](std::string_view stage, double fraction) {
        if (!quiet) {
            std::printf("\r%3d%%  %-40.*s", static_cast<int>(fraction * 100), static_cast<int>(stage.size()),
                        stage.data());
            std::fflush(stdout);
        }
    });
    if (!quiet) {
        std::puts("");
    }
    if (!report) {
        std::fprintf(stderr, "%s\n", report.error().c_str());
        return 1;
    }
    for (const bi::Skipped& skipped : report.value().skipped) {
        std::printf("not converted: %s: %s\n", skipped.path.c_str(), skipped.reason.c_str());
    }
    std::printf("%llu files, %.1f MB\n", static_cast<unsigned long long>(report.value().files),
                static_cast<double>(report.value().bytes) / 1e6);
    return 0;
}
