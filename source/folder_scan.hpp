/* SPDX-License-Identifier: MPL-2.0
 * Incremental, read-only discovery of content files.
 * The same traversal is used by the Windows app and portable filesystem tests.
 */
#pragma once
#include <filesystem>
#include <functional>
#include <deque>
#include <optional>
#include <string>
#include <vector>
#include <stdexcept>
#include "content_types.hpp"
#ifdef _WIN32
#include <windows.h>
#endif

namespace scscan {
namespace fs = std::filesystem;
struct File {
    fs::path full, relative;
};
inline fs::path apiPath(const fs::path& path) {
#ifdef _WIN32
    auto value = path.wstring();
    if (value.compare(0, 4, L"\\\\?\\") == 0)
        return path;
    if (value.compare(0, 2, L"\\\\") == 0)
        return fs::path(L"\\\\?\\UNC\\" + value.substr(2));
    return fs::path(L"\\\\?\\" + value);
#else
    return path;
#endif
}
inline fs::path displayPath(const fs::path& path) {
#ifdef _WIN32
    auto value = path.wstring();
    if (value.compare(0, 8, L"\\\\?\\UNC\\") == 0)
        return fs::path(L"\\\\" + value.substr(8));
    if (value.compare(0, 4, L"\\\\?\\") == 0)
        return fs::path(value.substr(4));
#endif
    return path;
}
inline bool iffName(const fs::path& path) {
    auto extension = path.extension().u8string();
    for (char& c : extension)
        if (c >= 'A' && c <= 'Z')
            c += 32;
    return extension == ".iff";
}
class Scanner {
    fs::path root_;
    bool recursive_;
    sccontent::Kind kind_;
    std::function<bool(const fs::path&)> filter_;
    std::deque<fs::path> pending_;
    std::optional<fs::directory_iterator> iterator_;
    size_t maxFiles_, maxDirectories_;
    bool stopped_ = false;
    void finish() {
        iterator_.reset();
        pending_.clear();
        stopped_ = true;
    }

  public:
    size_t found = 0, visitedDirectories = 0, skippedErrors = 0, skippedLinks = 0;
    bool limitReached = false;
    explicit Scanner(const fs::path& root,
                     bool recursive = true,
                     size_t maxFiles = 100000,
                     size_t maxDirectories = 100000,
                     sccontent::Kind kind = sccontent::Kind::Objects,
                     std::function<bool(const fs::path&)> filter = {})
        : recursive_(recursive), kind_(kind), filter_(std::move(filter)), maxFiles_(maxFiles),
          maxDirectories_(maxDirectories) {
        std::error_code ec;
        root_ = displayPath(fs::absolute(root, ec)).lexically_normal();
        if (ec || !fs::is_directory(apiPath(root_), ec) || ec)
            throw std::runtime_error("Cannot open the selected folder");
        pending_.push_back(root_);
    }
    const fs::path& root() const {
        return root_;
    }
    bool active() const {
        return !stopped_ && (iterator_.has_value() || !pending_.empty());
    }
    void cancel() {
        finish();
    }
    // At most `budget` directory-open / entry steps. No recursive function,
    // worker thread or queued callback survives changing the selected folder.
    void step(std::vector<File>& added, size_t budget = 128) {
        if (stopped_)
            return;
        for (size_t work = 0; work < budget && active(); work++) {
            std::error_code ec;
            if (!iterator_) {
                if (visitedDirectories >= maxDirectories_) {
                    limitReached = true;
                    finish();
                    break;
                }
                auto folder = pending_.front();
                pending_.pop_front();
                visitedDirectories++;
                iterator_.emplace(apiPath(folder), fs::directory_options::none, ec);
                if (ec) {
                    skippedErrors++;
                    iterator_.reset();
                } else if (*iterator_ == fs::directory_iterator{})
                    iterator_.reset();
                continue;
            }
            fs::directory_entry entry = **iterator_;
            auto path = displayPath(entry.path());
            bool link = false, regular = false, directory = false;
#ifdef _WIN32
            DWORD attributes = GetFileAttributesW(apiPath(path).c_str());
            if (attributes == INVALID_FILE_ATTRIBUTES)
                skippedErrors++;
            else {
                link = (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
                directory = (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
                regular = !directory;
            }
#else
            auto attributes = entry.symlink_status(ec);
            if (ec)
                skippedErrors++;
            else {
                link = fs::is_symlink(attributes);
                directory = fs::is_directory(attributes);
                regular = fs::is_regular_file(attributes);
            }
#endif
            if (link)
                skippedLinks++;
            else if (directory && recursive_) {
                pending_.push_back(path);
            } else if (regular &&
                       (filter_ || sccontent::matches(path.filename().u8string(), kind_))) {
                auto relative = path.lexically_relative(root_);
                if (!filter_ || filter_(relative)) {
                    if (found >= maxFiles_) {
                        limitReached = true;
                        finish();
                        break;
                    }
                    if (relative.empty() || *relative.begin() == fs::path(".."))
                        skippedErrors++;
                    else {
                        added.push_back({path, relative});
                        found++;
                    }
                }
            }
            ec.clear();
            iterator_->increment(ec);
            if (ec) {
                skippedErrors++;
                iterator_.reset();
            } else if (*iterator_ == fs::directory_iterator{})
                iterator_.reset();
        }
    }
};
} // namespace scscan
