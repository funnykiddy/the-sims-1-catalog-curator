/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include "content_inventory.hpp"
#include "main_state.hpp"
#include "object_ids_windows.hpp"

namespace scinventory {
inline std::string utc(const SYSTEMTIME& time) {
    char buffer[32];
    snprintf(buffer,
             sizeof(buffer),
             "%04u-%02u-%02uT%02u:%02u:%02uZ",
             unsigned(time.wYear),
             unsigned(time.wMonth),
             unsigned(time.wDay),
             unsigned(time.wHour),
             unsigned(time.wMinute),
             unsigned(time.wSecond));
    return buffer;
}
inline std::string utc(const FILETIME& stamp) {
    SYSTEMTIME time{};
    return FileTimeToSystemTime(&stamp, &time) ? utc(time) : "";
}
inline std::string surfaceName(const sc::Bytes& bytes, std::wstring* description = nullptr) {
    auto layout = sc::iffLayout(bytes);
    for (const auto& chunk : layout.chunks) {
        auto start = chunk.offset;
        if (memcmp(bytes.data() + start, "STR#", 4) || sc::Reader(bytes, start + 8).be16() != 0)
            continue;
        sccatalog::StringTable table(
            sc::Bytes(bytes.begin() + start + 76, bytes.begin() + start + chunk.size));
        auto languages = table.languages();
        if (languages.empty())
            return {};
        auto language = std::find(languages.begin(), languages.end(), uint8_t(1)) != languages.end()
                            ? uint8_t(1)
                            : languages.front();
        auto indexes = table.indexes(language);
        if (indexes.empty())
            return {};
        if (description && indexes.size() > 1)
            *description = scui::wide(table.records[indexes[1]].value.substr(0, 4096),
                                      scui::codepage(table.format, language));
        return scui::narrow(
            scui::wide(table.records[indexes[0]].value, scui::codepage(table.format, language)));
    }
    return {};
}
inline void record(Report& report,
                   Kind kind,
                   const Source& source,
                   const sc::Bytes& bytes,
                   const std::string& hash) {
    if (kind == Kind::Object) {
        auto parsed = scids::parse(bytes);
        for (const auto& warning : parsed.warnings)
            report.issue(source, warning);
        for (const auto& object : parsed.definitions) {
            auto codepage =
                object.catalogName ? scui::codepage(object.textFormat, object.language) : 1252;
            report.append(kind,
                          source,
                          scui::narrow(scui::wide(object.name, codepage)),
                          bytes.size(),
                          hash,
                          "0x" + scids::hex(object.guid),
                          std::to_string(object.resource));
        }
        return;
    }
    std::string name;
    if (kind != Kind::Skin) {
        try {
            name = surfaceName(bytes);
        } catch (const std::exception& e) {
            report.issue(source, std::string("Could not read catalog name: ") + e.what());
        }
    }
    if (name.empty())
        name = filename(source.entry.empty() ? source.path : source.entry);
    report.append(kind, source, name, bytes.size(), hash);
}

class Scan {
    std::string pathContext_;
    scscan::Scanner walk_;
    std::deque<scscan::File> queue_;
    Source source_;
    Kind kind_ = Kind::None;
    std::unique_ptr<scidwin::Reader> file_;
    std::unique_ptr<app::FarReader> archive_;
    size_t nextEntry_ = 0;
    const scfar::Entry* entry_ = nullptr;
    sc::Bytes bytes_;
    scsha256::Hash hash_;
    bool finished_ = false;

    void deliver(const sc::Bytes& bytes, const std::string& hash) {
        if (visit)
            visit(kind_, source_, bytes, archive_ ? int(nextEntry_ - 1) : -1);
        else
            record(report, kind_, source_, bytes, hash);
    }
    void open(scscan::File file) {
        source_ = {file.relative.u8string(), {}, {}, {}};
        auto path = file.full.wstring();
        if (extension(normalized(source_.path)) == ".far") {
            auto archive = std::make_unique<app::FarReader>(path);
            sc::require(!_wcsicmp(scfiles::extended(path).c_str(),
                                  scidwin::finalPath(archive->handle.value).c_str()),
                        "A parent folder is linked or changed; this FAR was skipped");
            source_.archiveModified = utc(archive->modified);
            archive_ = std::move(archive);
            nextEntry_ = 0;
            ++report.archives;
            return;
        }
        kind_ = report.options.classify(pathContext_ + source_.path);
        file_ = std::make_unique<scidwin::Reader>(path);
        source_.fileModified = utc(file_->information().ftLastWriteTime);
    }
    void advanceArchive() {
        if (!entry_) {
            if (nextEntry_ == archive_->entries.size()) {
                archive_.reset();
                sc::Bytes{}.swap(bytes_);
                return;
            }
            const auto& next = archive_->entries[nextEntry_++];
            source_.entry = scui::narrow(scui::wide(next.name, 1252));
            kind_ = report.options.classify(source_.entry, pathContext_ + source_.path);
            if (kind_ == Kind::None)
                return;
            sc::require(next.readable(), "FAR entry has mismatched lengths and cannot be read");
            sc::require(next.size <= 268435456, "FAR entry exceeds the 256 MB scan limit");
            bytes_.clear();
            bytes_.reserve(next.size);
            hash_ = {};
            entry_ = &next;
        }
        size_t remaining = entry_->size - bytes_.size();
        if (remaining) {
            auto chunk = archive_->read(uint64_t(entry_->offset) + bytes_.size(),
                                        std::min<size_t>(remaining, 262144));
            hash_.update(chunk.data(), chunk.size());
            bytes_.insert(bytes_.end(), chunk.begin(), chunk.end());
        }
        if (bytes_.size() == entry_->size) {
            deliver(bytes_, hash_.hex());
            entry_ = nullptr;
        }
    }

  public:
    Report report;
    // Optional read-only search consumer. The scanner owns bytes for this call only.
    std::function<void(Kind, const Source&, const sc::Bytes&, int)> visit;
    Scan(const std::wstring& root, Options options)
        : pathContext_(scscan::fs::path(root).lexically_normal().filename().u8string() + "/"),
          walk_(root,
                options.recursive,
                100000,
                100000,
                sccontent::Kind::Objects,
                [context = pathContext_, options](const scscan::fs::path& path) {
                    return options.matches(context + path.u8string());
                }) {
        report.root = walk_.root().u8string();
        report.options = options;
        SYSTEMTIME now{};
        GetSystemTime(&now);
        report.started = utc(now);
    }
    bool active() const {
        return file_ || archive_ || !queue_.empty() || walk_.active();
    }
    void step() {
        try {
            if (archive_) {
                advanceArchive();
            } else if (file_) {
                file_->step();
                if (!file_->active()) {
                    auto hash = file_->finish();
                    deliver(file_->bytes, hash);
                    file_.reset();
                }
            } else if (!queue_.empty()) {
                auto file = std::move(queue_.front());
                queue_.pop_front();
                open(std::move(file));
            } else if (walk_.active()) {
                source_ = {};
                std::vector<scscan::File> files;
                walk_.step(files, 32);
                for (auto& file : files)
                    queue_.push_back(std::move(file));
                report.candidates = walk_.found;
            }
        } catch (const Limit&) {
            finish(visit ? "Search index limit reached."
                         : "The CSV reached its size or row limit.");
        } catch (const std::exception& e) {
            report.issue(source_, scidwin::failure(e));
            file_.reset();
            entry_ = nullptr;
            if (source_.path.empty())
                finish("Folder discovery could not continue.");
        }
    }
    void finish(std::string reason = {}) {
        if (finished_)
            return;
        finished_ = true;
        if (walk_.limitReached)
            report.issue({}, "Folder or file discovery reached its limit.");
        if (walk_.skippedErrors)
            report.issue({}, std::to_string(walk_.skippedErrors) + " folder discovery errors.");
        if (walk_.skippedLinks)
            report.issue({}, std::to_string(walk_.skippedLinks) + " links or junctions skipped.");
        report.partial = !reason.empty() || walk_.limitReached;
        report.stopReason = std::move(reason);
        walk_.cancel();
        queue_.clear();
        file_.reset();
        entry_ = nullptr;
        archive_.reset();
        sc::Bytes{}.swap(bytes_);
    }
};
} // namespace scinventory
