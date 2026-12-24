#include "game/actors/models.h"

#include "engine/log/sh_log.h"
#include "formats/blasto/blo.h"
#include "formats/open/skin_model.h"
#include "formats/open/static_model.h"
#include "game/data_files.h"

namespace blasto {
namespace {

constexpr const char* kModels = "convert/models/";

// convert/models/<name>.glb, else the first of convert/raw/LEVEL1/<directory>/<name><extension> that can be read and
// parsed; remembered, also when there is none.
template <class T, class ReadOpen>
const T* load(const DataSource& data, std::map<std::string, std::unique_ptr<T>, std::less<>>& cache, Name8 name,
              bool bones, ReadOpen read_open, std::initializer_list<const char*> directories, const char* extension,
              sh::Result<T> (*parse_raw)(fmt::Bytes)) {
    if (name.empty() || !data.read) return nullptr;
    const auto [it, fresh] = cache.try_emplace(name.str());
    if (!fresh) return it->second.get();
    const auto keep = [&, &slot = it->second](const std::string& path, sh::Result<T> parsed) {
        if (parsed) {
            slot = std::make_unique<T>(std::move(parsed.value()));
            return true;
        }
        SH_LOG_ERROR(MODEL, "%s: %s", path.c_str(), parsed.error().c_str());
        return false;
    };
    const std::string open_path = kModels + name.str() + ".glb";
    for (const char* directory : directories) {
        const std::string raw_path = std::string("convert/raw/LEVEL1/") + directory + "/" + name.str() + extension;
        const auto file = read_data_file(data, open_path, raw_path);
        if (!file) continue;
        if (file->raw) {
            if (keep(file->path, parse_raw(bytes_of(file->bytes)))) break;
            continue;
        }
        // One name may stand for a model of the other kind.
        if (open::has_skin(bytes_of(file->bytes)) != bones) break;
        open::Report report;
        const std::string pictures = std::string("LEVEL1/") + (bones ? "BOF/" : "BLO/") + name.str();
        auto model = read_open(bytes_of(file->bytes), open::ReadOptions{pictures_in(data, pictures), &report});
        log_notes(file->path, report);
        keep(file->path, std::move(model));
        break;
    }
    return it->second.get();
}

}  // namespace

const fmt::SkinModel* ModelFiles::skin(Name8 name) {
    return load(data_, skins_, name, true, &open::read_skin_model, {"BOF", "PRELOAD"}, ".BOF", &fmt::parse_bof);
}

const fmt::StaticModel* ModelFiles::rigid(Name8 name) {
    return load(data_, rigids_, name, false, &open::read_static_model, {"BLO", "PRELOAD"}, ".BLO", &fmt::parse_blo);
}

Name8 model_key(std::string_view name) {
    Name8 key(name);
    for (char& c : key.chars) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    }
    return key;
}

}  // namespace blasto
