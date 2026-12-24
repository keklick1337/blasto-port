#include "disc.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace oracle {

Disc::Disc(const std::string& cue_or_bin) {
    std::filesystem::path bin = cue_or_bin;
    if (bin.extension() == ".cue" || bin.extension() == ".CUE") {
        std::ifstream cue(bin);
        std::string line;
        while (std::getline(cue, line)) {
            size_t a = line.find('"'), b = line.rfind('"');
            if (line.find("FILE") != std::string::npos && a != b) {
                bin = bin.parent_path() / line.substr(a + 1, b - a - 1);
                break;
            }
        }
    }
    file_.reset(std::fopen(bin.string().c_str(), "rb"));
    if (!file_) throw std::runtime_error("cannot open the disc image " + bin.string());
    sectors_ = static_cast<u32>(std::filesystem::file_size(bin) / kRawSector);
}

bool Disc::read_raw(u32 lba, u8* out) const {
    if (lba >= sectors_) return false;
    std::fseek(file_.get(), static_cast<long>(lba) * kRawSector, SEEK_SET);
    return std::fread(out, kRawSector, 1, file_.get()) == 1;
}

namespace {

u32 le32(const u8* p) {
    u32 v;
    std::memcpy(&v, p, 4);
    return v;
}

std::string upper(std::string s) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

}  // namespace

std::optional<Disc::File> Disc::find(std::string path) const {
    path = upper(path);
    if (size_t v = path.find(';'); v != std::string::npos) path.resize(v);
    u8 raw[kRawSector];
    if (!read_raw(16, raw)) return std::nullopt;
    const u8* root = raw + 24 + 156;
    File dir{le32(root + 2), le32(root + 10)};
    size_t at = 0;
    while (at < path.size()) {
        while (at < path.size() && (path[at] == '\\' || path[at] == '/')) at++;
        size_t end = path.find_first_of("\\/", at);
        if (end == std::string::npos) end = path.size();
        std::string part = path.substr(at, end - at);
        at = end;
        bool found = false;
        for (u32 s = 0; s < (dir.size + 2047) / 2048 && !found; s++) {
            if (!read_raw(dir.lba + s, raw)) return std::nullopt;
            const u8* p = raw + 24;
            for (u32 o = 0; o < 2048 && p[o];) {
                const u8* e = p + o;
                std::string name(reinterpret_cast<const char*>(e + 33), e[32]);
                if (size_t v = name.find(';'); v != std::string::npos) name.resize(v);
                if (upper(name) == part) {
                    dir = {le32(e + 2), le32(e + 10)};
                    found = true;
                    break;
                }
                o += p[o];
            }
        }
        if (!found) return std::nullopt;
    }
    return dir;
}

std::vector<u8> Disc::read_file(const std::string& path) const {
    auto f = find(path);
    if (!f) throw std::runtime_error("not on the disc: " + path);
    std::vector<u8> out(f->size);
    u8 raw[kRawSector];
    for (u32 o = 0; o < f->size; o += 2048) {
        if (!read_raw(f->lba + o / 2048, raw)) throw std::runtime_error("short read: " + path);
        std::memcpy(&out[o], raw + 24, std::min<u32>(2048, f->size - o));
    }
    return out;
}

}  // namespace oracle
