#include "editor/panels/mod_files.h"

#include "editor/panels/host.h"
#include "editor/style/style.h"
#include "engine/vfs/vfs.h"
#include "formats/common/json.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <fstream>
#include <iterator>
#include <system_error>

namespace blasto::editor {

namespace fs = std::filesystem;
using Status = sh::Result<void>;

namespace {

std::string lower(std::string_view text) {
    std::string out(text);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

// Names Windows keeps for devices, whatever extension they have.
bool is_device(std::string_view part) {
    const std::string stem = lower(part.substr(0, part.find('.')));
    static constexpr std::array<std::string_view, 4> kNames = {"con", "prn", "aux", "nul"};
    if (std::find(kNames.begin(), kNames.end(), stem) != kNames.end()) return true;
    return stem.size() == 4 && (stem.starts_with("com") || stem.starts_with("lpt")) && stem[3] >= '1' && stem[3] <= '9';
}

bool inside(const fs::path& folder, const fs::path& file) {
    std::error_code ec;
    const fs::path root = fs::weakly_canonical(folder, ec);
    if (ec) return false;
    const fs::path full = fs::weakly_canonical(file, ec);
    if (ec) return false;
    return std::mismatch(root.begin(), root.end(), full.begin(), full.end()).first == root.end();
}

fs::path from_utf8(std::string_view path) {
    return fs::path(std::u8string(reinterpret_cast<const char8_t*>(path.data()), path.size()));
}

}  // namespace

bool valid_mod_path(std::string_view path) {
    if (path.empty() || path.size() > 240 || path.find_first_of("\\:*?\"<>|") != std::string_view::npos) return false;
    if (lower(path) == "mod.json") return false;
    for (std::size_t start = 0; start <= path.size();) {
        const std::size_t slash = std::min(path.find('/', start), path.size());
        const std::string_view part = path.substr(start, slash - start);
        if (part.empty() || part == "." || part == ".." || part.back() == '.' || part.back() == ' ' || is_device(part))
            return false;
        if (std::any_of(part.begin(), part.end(), [](char c) { return static_cast<unsigned char>(c) < 0x20; }))
            return false;
        start = slash + 1;
    }
    return true;
}

Status write_whole_file(const fs::path& file, std::span<const std::uint8_t> bytes) {
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    if (ec) return Status::fail("cannot make " + file.parent_path().string() + ": " + ec.message());
    fs::path part = file;
    part += ".part";
    {
        std::ofstream out(part, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        out.close();
        if (!out) {
            fs::remove(part, ec);
            return Status::fail("cannot write " + part.string());
        }
    }
    fs::rename(part, file, ec);
    if (ec) {
        const std::string why = ec.message();
        fs::remove(part, ec);
        return Status::fail("cannot replace " + file.string() + ": " + why);
    }
    return Status::ok();
}

sh::Result<std::string> read_whole_file(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) return sh::Result<std::string>::fail("cannot read " + file.string());
    return sh::Result<std::string>::ok(std::string(std::istreambuf_iterator<char>(in), {}));
}

Status write_mod_file(const fs::path& mod_root, std::string_view path, std::span<const std::uint8_t> bytes) {
    if (!valid_mod_path(path)) return Status::fail("not a path for a file of a mod: " + std::string(path));
    std::error_code ec;
    if (mod_root.empty() || !fs::is_directory(mod_root, ec)) return Status::fail("no such mod: " + mod_root.string());
    const fs::path file = mod_root / from_utf8(path);
    if (!inside(mod_root, file)) return Status::fail("leads out of the mod's folder: " + std::string(path));
    return write_whole_file(file, bytes);
}

Status remove_mod_file(const fs::path& mod_root, std::string_view path) {
    if (!valid_mod_path(path)) return Status::fail("not a path for a file of a mod: " + std::string(path));
    const fs::path file = mod_root / from_utf8(path);
    std::error_code ec;
    if (mod_root.empty() || !inside(mod_root, file) || !fs::is_regular_file(file, ec))
        return Status::fail("the mod has no " + std::string(path));
    if (!fs::remove(file, ec)) return Status::fail("cannot remove " + file.string() + ": " + ec.message());
    // Folders that are empty now go too.
    for (fs::path folder = file.parent_path(); folder != mod_root && fs::is_empty(folder, ec) && !ec;
         folder = folder.parent_path())
        if (!fs::remove(folder, ec)) break;
    return Status::ok();
}

sh::Result<std::string> manifest_with_scripts(std::string_view manifest) {
    using Text = sh::Result<std::string>;
    auto parsed = sh::json::parse(manifest);
    if (!parsed) return Text::fail("mod.json: " + parsed.error());
    sh::json::Value value = std::move(parsed.value());
    if (!value.is_object()) return Text::fail("mod.json is not an object");
    const sh::json::Value* scripts = value.find("scripts");
    if (scripts != nullptr && scripts->is_bool() && scripts->boolean()) return Text::ok(std::string(manifest));
    value.set("scripts", sh::json::Value::from_bool(true));
    return Text::ok(sh::json::write(value, true) + "\n");
}

sh::Result<bool> allow_scripts(const fs::path& mod_root) {
    using Changed = sh::Result<bool>;
    const fs::path file = mod_root / "mod.json";
    const auto text = read_whole_file(file);
    if (!text) return Changed::fail(text.error());
    const auto wanted = manifest_with_scripts(text.value());
    if (!wanted) return Changed::fail(wanted.error());
    if (wanted.value() == text.value()) return Changed::ok(false);
    if (const auto written = write_whole_file(file, bytes_of(wanted.value())); !written)
        return Changed::fail(written.error());
    return Changed::ok(true);
}

// ---- host.h ---------------------------------------------------------------------------------------------------------

Status save_to_mod(PanelHost& host, const std::string& path, std::span<const std::uint8_t> bytes) {
    const auto mod = host.mod();
    if (!mod) return Status::fail(tr("panels.no_mod"));
    if (lower(path).ends_with(".lua"))
        if (const auto allowed = allow_scripts(mod->root); !allowed) return Status::fail(allowed.error());
    if (const auto written = write_mod_file(mod->root, path, bytes); !written) return written;
    host.files_written({&path, 1});
    return Status::ok();
}

Status save_to_mod(PanelHost& host, const std::string& path, std::string_view text) {
    return save_to_mod(host, path, bytes_of(text));
}

Status remove_from_mod(PanelHost& host, const std::string& path) {
    const auto mod = host.mod();
    if (!mod) return Status::fail(tr("panels.no_mod"));
    if (const auto removed = remove_mod_file(mod->root, path); !removed) return removed;
    host.files_written({&path, 1});
    return Status::ok();
}

bool is_in_mod(const PanelHost& host, const std::string& path) {
    const auto mod = host.mod();
    if (!mod) return false;
    const fs::path file = host.files().host_path(path);
    return !file.empty() && inside(mod->root, file);
}

}  // namespace blasto::editor
