/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include "object_ids.hpp"
#include <array>
#include <string_view>

namespace scinventory {
enum class Kind { Object, Wall, Floor, Skin, None };
inline constexpr std::array<const char*, 4> kinds{"Object", "Wall", "Floor", "Skin"};

inline std::string normalized(std::string path) {
    for (auto& c : path) {
        if (c == '\\')
            c = '/';
        else if (c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
    }
    return path;
}
inline std::string_view filename(std::string_view path) {
    auto slash = path.find_last_of("/\\");
    return slash == path.npos ? path : path.substr(slash + 1);
}
inline std::string_view extension(std::string_view path) {
    auto name = filename(path);
    auto dot = name.find_last_of('.');
    return dot == name.npos ? std::string_view{} : name.substr(dot);
}
inline bool skinFolder(std::string_view path) {
    for (size_t slash; (slash = path.find('/')) != path.npos; path.remove_prefix(slash + 1)) {
        auto folder = path.substr(0, slash);
        if (folder == "skins" || folder == "skinsbuy")
            return true;
    }
    return false;
}
struct Options {
    std::array<bool, 4> include{true, true, true, true};
    bool recursive = true, archives = true;

    Kind classify(std::string path, const std::string& container = {}) const {
        path = normalized(std::move(path));
        auto ext = extension(path);
        if (include[0] && ext == ".iff")
            return Kind::Object;
        if (include[1] && ext == ".wll")
            return Kind::Wall;
        if (include[2] && ext == ".flr")
            return Kind::Floor;
        if (!include[3])
            return Kind::None;
        if (ext == ".cmx" || ext == ".skn" || ext == ".bcf" || ext == ".bmf")
            return Kind::Skin;
        if (ext == ".bmp") {
            auto archive = normalized(container);
            auto name = filename(archive);
            // Base-game textures are also packed in dedicated texture archives.
            if (skinFolder(path) || skinFolder(archive) || name == "skins.far" ||
                name == "skinsbuy.far" || name == "texture.far" || name == "textures.far")
                return Kind::Skin;
        }
        return Kind::None;
    }
    bool matches(const std::string& path) const {
        return (archives && extension(normalized(path)) == ".far") || classify(path) != Kind::None;
    }
};
struct Source {
    std::string path, entry, fileModified, archiveModified;
};
struct Limit : std::runtime_error {
    Limit() : std::runtime_error("Inventory report limit reached") {
    }
};
inline std::string csvLine(const std::array<std::string, 12>& cells) {
    std::string row;
    for (size_t i = 0; i < cells.size(); ++i) {
        if (i)
            row += ',';
        row += scids::csvCell(cells[i], i != 4 && i != 7);
    }
    row += "\r\n";
    return row;
}
struct Report {
    static constexpr size_t maxRows = 200000, maxWarnings = 2000;
    std::array<size_t, 4> counts{};
    size_t rows = 0, warnings = 0, archives = 0, candidates = 0;
    bool partial = false;
    std::string root, started, stopReason, warningPreview;
    Options options;

    void issue(const Source& source, const std::string& reason) {
        ++warnings;
        if (warnings <= 25) {
            auto location = source.path;
            if (!source.entry.empty())
                location += " / " + source.entry;
            if (!location.empty())
                warningPreview += location.substr(0, 512) + ": ";
            warningPreview += reason.substr(0, 512) + "\r\n";
        }
        if (warnings > maxWarnings)
            return;
        auto row = csvLine({"Warning",
                            "",
                            "",
                            "",
                            "",
                            source.path,
                            source.entry,
                            "",
                            "",
                            source.fileModified,
                            source.archiveModified,
                            reason});
        if (warningsCsv_.size() + row.size() <= 4 * 1024 * 1024) {
            warningsCsv_ += row;
            ++savedWarnings_;
        }
    }
    void append(Kind kind,
                const Source& source,
                const std::string& name,
                size_t bytes,
                const std::string& hash,
                const std::string& guid = {},
                const std::string& resource = {}) {
        auto row = csvLine({"Content",
                            kinds[size_t(kind)],
                            name,
                            guid,
                            resource,
                            source.path,
                            source.entry,
                            std::to_string(bytes),
                            hash,
                            source.fileModified,
                            source.archiveModified,
                            ""});
        if (rows == maxRows || rowsCsv_.size() + row.size() > 120 * 1024 * 1024)
            throw Limit();
        rowsCsv_ += row;
        ++rows;
        ++counts[size_t(kind)];
    }
    std::string status() const {
        if (partial)
            return "Partial scan";
        return warnings ? "Finished with warnings" : "Scan complete";
    }
    std::string csv() const {
        std::string result = "\xef\xbb\xbf";
        result.reserve(rowsCsv_.size() + warningsCsv_.size() + root.size() + 1024);
        result += csvLine({"Record type",
                           "Content type",
                           "Name",
                           "Object GUID (hex)",
                           "OBJD resource ID",
                           "Relative path",
                           "FAR entry",
                           "File bytes",
                           "SHA-256",
                           "File modified (UTC)",
                           "FAR modified (UTC)",
                           "Notes"});
        auto note = status() + ". Folder: " + root + ". Started: " + started +
                    ". Subfolders: " + (options.recursive ? "included" : "excluded") +
                    ". FAR archives: " + (options.archives ? "included" : "excluded") +
                    ". Content types:";
        for (size_t i = 0; i < kinds.size(); ++i)
            if (options.include[i])
                note += " " + std::string(kinds[i]);
        note += ". Rows: " + std::to_string(rows) + ". Warnings: " + std::to_string(warnings) +
                " (" + std::to_string(savedWarnings_) + " detailed).";
        if (!stopReason.empty())
            note += " " + stopReason;
        result += csvLine({"Summary", "", "", "", "", "", "", "", "", "", "", note});
        result += rowsCsv_;
        result += warningsCsv_;
        return result;
    }

  private:
    std::string rowsCsv_, warningsCsv_;
    size_t savedWarnings_ = 0;
};
} // namespace scinventory
