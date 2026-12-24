#include "formats/disc/disc_image.h"

#include "formats/common/byte_source.h"
#include "formats/disc/zip_archive.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace sh::disc {

struct Image::Impl {
    std::unique_ptr<ByteSource> source;
    std::uint32_t sectors = 0;
    bool sync_ok = false;
};

namespace {

constexpr std::uint64_t kRawSectorSize = 2352;
constexpr std::uint64_t kUserDataOffset = 24;  // sync (12) + header (4) + Form 1 subheader (8)
constexpr std::uint64_t kUserDataSize = 2048;
constexpr std::array<std::uint8_t, 12> kSync = {0x00, 0xff, 0xff, 0xff, 0xff, 0xff,
                                                0xff, 0xff, 0xff, 0xff, 0xff, 0x00};

std::string upper(std::string text) {
    for (char& c : text) {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    return text;
}

// Splits a cue line into words. Double quotes group a word that contains spaces and are removed.
std::vector<std::string> cue_words(std::string_view line) {
    std::vector<std::string> words;
    std::size_t i = 0;
    while (i < line.size()) {
        if (std::isspace(static_cast<unsigned char>(line[i]))) {
            ++i;
        } else if (line[i] == '"') {
            std::size_t end = line.find('"', i + 1);
            if (end == std::string_view::npos) {
                end = line.size();
            }
            words.emplace_back(line.substr(i + 1, end - i - 1));
            i = end + 1;
        } else {
            std::size_t end = i;
            while (end < line.size() && !std::isspace(static_cast<unsigned char>(line[end]))) {
                ++end;
            }
            words.emplace_back(line.substr(i, end - i));
            i = end;
        }
    }
    return words;
}

// The file named by the first track of the sheet. Only a MODE2/2352 track that starts at the first
// byte of the file is accepted: any other start would shift every LBA.
std::optional<std::string> parse_cue(std::istream& in) {
    std::optional<std::string> file_name;
    bool track_seen = false;
    std::string line;
    for (bool first = true; std::getline(in, line); first = false) {
        if (first && line.starts_with("\xEF\xBB\xBF")) {
            line.erase(0, 3);
        }
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        const std::vector<std::string> words = cue_words(line);
        if (words.empty()) {
            continue;
        }
        const std::string command = upper(words[0]);
        if (command == "FILE") {
            if (file_name || words.size() < 3 || upper(words[2]) != "BINARY") {
                return std::nullopt;
            }
            file_name = words[1];
        } else if (command == "TRACK") {
            if (!file_name || track_seen || words.size() < 3 || upper(words[2]) != "MODE2/2352") {
                return std::nullopt;
            }
            track_seen = true;
        } else if (command == "INDEX" && track_seen && words.size() >= 3 &&
                   (words[1] == "01" || words[1] == "1")) {
            if (words[2] != "00:00:00") {
                return std::nullopt;
            }
            return file_name;
        }
    }
    return std::nullopt;
}

std::string base_name(const std::string& member) {
    const std::size_t slash = member.find_last_of('/');
    return slash == std::string::npos ? member : member.substr(slash + 1);
}

// The file a sheet names: as written, else the one beside the sheet whose name differs only in case, as sheets made on
// Windows have it, or by a path of another machine. Empty: there is none.
std::filesystem::path find_beside(const std::filesystem::path& cue_path, std::string name) {
    std::error_code error;
    if (const std::filesystem::path given = cue_path.parent_path() / name; std::filesystem::exists(given, error)) {
        return given;
    }
    std::replace(name.begin(), name.end(), '\\', '/');
    const std::string wanted = upper(base_name(name));
    const std::filesystem::path directory = cue_path.parent_path().empty() ? "." : cue_path.parent_path();
    for (std::filesystem::directory_iterator it(directory, error), end; !error && it != end; it.increment(error)) {
        if (upper(it->path().filename().string()) == wanted) {
            return it->path();
        }
    }
    return {};
}

std::string extension_of(const std::string& member) {
    const std::size_t slash = member.find_last_of('/');
    const std::size_t dot = member.find_last_of('.');
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) {
        return {};
    }
    return upper(member.substr(dot));
}

// The member a cue sheet's FILE line names: beside the sheet first, then the only member of that name anywhere.
std::optional<std::size_t> cue_target(const ZipArchive& zip, const std::string& cue, std::string file) {
    std::replace(file.begin(), file.end(), '\\', '/');
    const std::size_t slash = cue.find_last_of('/');
    const std::string dir = slash == std::string::npos ? std::string() : cue.substr(0, slash + 1);
    if (auto found = zip.find(dir + file)) {
        return found;
    }
    std::optional<std::size_t> only;
    const std::string wanted = upper(base_name(file));
    const auto& members = zip.members();
    for (std::size_t i = 0; i < members.size(); ++i) {
        if (!members[i].directory && upper(base_name(members[i].name)) == wanted) {
            if (only) {
                return std::nullopt;
            }
            only = i;
        }
    }
    return only;
}

// Of EDC, over the bytes 16 .. 2071 of a sector of Form 1.
constexpr std::array<std::uint32_t, 256> make_edc_table() {
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t i = 0; i < table.size(); ++i) {
        std::uint32_t value = i;
        for (int bit = 0; bit < 8; ++bit) {
            value = (value >> 1) ^ ((value & 1) != 0 ? 0xD8018001u : 0);
        }
        table[i] = value;
    }
    return table;
}
constexpr std::array<std::uint32_t, 256> kEdcTable = make_edc_table();

void say(std::string* why, std::string text) {
    if (why != nullptr) {
        *why = std::move(text);
    }
}

}  // namespace

Image::Image(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}

Image::~Image() = default;

std::unique_ptr<Image> Image::open(const std::filesystem::path& path, std::string* why) {
    const std::string ext = upper(path.extension().string());
    std::error_code error;
    if (!std::filesystem::exists(path, error)) {
        say(why, "there is no such file");
        return nullptr;
    }
    std::filesystem::path bin;
    if (ext == ".BIN") {
        bin = path;
    } else if (ext == ".CUE") {
        std::ifstream in(path, std::ios::binary);
        const std::optional<std::string> name = parse_cue(in);
        if (!name) {
            say(why, "not a cue sheet with one MODE2/2352 track");
            return nullptr;
        }
        bin = find_beside(path, *name);
        if (bin.empty()) {
            say(why, "the file it names, " + *name + ", is not there");
            return nullptr;
        }
    } else if (ext == ".ZIP") {
        ZipImage zipped = open_zip_image(path);
        if (!zipped.ok()) {
            say(why, zipped.status == ZipImage::Status::NotZip ? "not a zip archive that can be read"
                                                               : "a zip archive without a disc image");
            return nullptr;
        }
        return open(std::move(zipped.source), why);
    } else {
        say(why, "not a disc image this program can read (.cue, .bin with sectors of 2352 bytes, or a .zip of them)");
        return nullptr;
    }
    return open(open_file_source(bin), why);
}

std::unique_ptr<Image> Image::open(std::unique_ptr<ByteSource> source, std::string* why) {
    if (!source) {
        say(why, "the file cannot be opened");
        return nullptr;
    }
    const std::uint64_t size = source->size();
    if (size == 0 || size % kRawSectorSize != 0 ||
        size / kRawSectorSize > std::numeric_limits<std::uint32_t>::max()) {
        say(why, size == 0 ? "the file is empty" : "cut short, or not an image with sectors of 2352 bytes");
        return nullptr;
    }

    auto impl = std::make_unique<Impl>();
    impl->sectors = static_cast<std::uint32_t>(size / kRawSectorSize);
    std::array<std::uint8_t, 12> sync{};
    impl->sync_ok = source->read_at(0, sync.data(), sync.size()) && sync == kSync;
    impl->source = std::move(source);
    return std::unique_ptr<Image>(new Image(std::move(impl)));
}

ZipImage open_zip_image(const std::filesystem::path& zip_path) {
    ZipImage result;
    const std::unique_ptr<ZipArchive> zip = ZipArchive::open(zip_path);
    if (!zip) {
        return result;
    }
    const auto& members = zip->members();
    std::vector<std::size_t> by_name(members.size());
    for (std::size_t i = 0; i < by_name.size(); ++i) {
        by_name[i] = i;
    }
    std::sort(by_name.begin(), by_name.end(),
              [&](std::size_t a, std::size_t b) { return members[a].name < members[b].name; });

    const auto take = [&](std::size_t index, std::string cue) {
        std::unique_ptr<ByteSource> source = zip->open_member(index);
        if (!source) {
            return false;
        }
        result.status = ZipImage::Status::Ok;
        result.cue = std::move(cue);
        result.member = members[index].name;
        result.size = members[index].size;
        result.source = std::move(source);
        return true;
    };

    // A cue sheet is text of a few hundred bytes; anything far larger is not one.
    constexpr std::uint64_t kMaxCueBytes = 1u << 16;
    ZipImage::Status cue_problem = ZipImage::Status::NoImage;
    for (const std::size_t i : by_name) {
        if (members[i].directory || extension_of(members[i].name) != ".CUE") {
            continue;
        }
        std::string text(static_cast<std::size_t>(std::min(members[i].size, kMaxCueBytes)), '\0');
        const std::unique_ptr<ByteSource> sheet = zip->open_member(i);
        if (!sheet || members[i].size > kMaxCueBytes || !sheet->read_at(0, text.data(), text.size())) {
            cue_problem = ZipImage::Status::CueNoFile;
            continue;
        }
        std::istringstream in(text);
        const std::optional<std::string> file = parse_cue(in);
        if (!file) {
            cue_problem = ZipImage::Status::CueNoFile;
            continue;
        }
        const std::optional<std::size_t> target = cue_target(*zip, members[i].name, *file);
        if (target && take(*target, members[i].name)) {
            return result;
        }
        cue_problem = ZipImage::Status::CueTargetMissing;
        result.cue_target = *file;
    }
    for (const char* ext : {".BIN", ".ISO", ".IMG"}) {
        for (const std::size_t i : by_name) {
            if (members[i].readable && extension_of(members[i].name) == ext && take(i, {})) {
                return result;
            }
        }
    }
    result.status = cue_problem;
    return result;
}

std::uint32_t Image::sector_count() const {
    return impl_->sectors;
}

bool Image::sync_ok() const {
    return impl_->sync_ok;
}

bool Image::read_user_data(std::uint32_t lba, void* dst) const {
    if (lba >= impl_->sectors) {
        return false;
    }
    const std::uint64_t offset = static_cast<std::uint64_t>(lba) * kRawSectorSize + kUserDataOffset;
    return impl_->source->read_at(offset, dst, kUserDataSize);
}

bool Image::read_raw(std::uint32_t lba, void* dst) const {
    if (lba >= impl_->sectors) {
        return false;
    }
    return impl_->source->read_at(static_cast<std::uint64_t>(lba) * kRawSectorSize, dst, kRawSectorSize);
}

bool Image::sector_is_sound(std::uint32_t lba) const {
    std::array<std::uint8_t, kRawSectorSize> raw;
    if (!read_raw(lba, raw.data()) || !std::equal(kSync.begin(), kSync.end(), raw.begin())) {
        return false;
    }
    constexpr std::size_t kMode = 15, kSubmode = 18, kFirst = 16, kSum = 2072;
    if (raw[kMode] != 2 || (raw[kSubmode] & 0x20) != 0) {
        return true;
    }
    std::uint32_t sum = 0;
    for (std::size_t i = kFirst; i < kSum; ++i) {
        sum = (sum >> 8) ^ kEdcTable[(sum ^ raw[i]) & 0xFF];
    }
    const std::uint32_t stored =
        raw[kSum] | raw[kSum + 1] << 8 | raw[kSum + 2] << 16 | static_cast<std::uint32_t>(raw[kSum + 3]) << 24;
    return stored == 0 || stored == sum;
}

}  // namespace sh::disc
