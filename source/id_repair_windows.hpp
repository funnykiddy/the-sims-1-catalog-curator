/* SPDX-License-Identifier: MPL-2.0
 * Reference audit and reviewed, backed-up Windows IFF repair/undo operations.
 */
#pragma once
#include "id_repair.hpp"
#include "object_ids_windows.hpp"
#include "folder_scan.hpp"
#include "backup_management_windows.hpp"
namespace scidrepairwin {
struct FileInfo {
    BY_HANDLE_FILE_INFORMATION identity{};
};
using Infos = std::map<std::string, FileInfo>;
inline std::wstring parent(const std::wstring& path) {
    size_t split = path.find_last_of(L'\\');
    sc::require(split != std::wstring::npos, "Invalid IFF folder path");
    return path.substr(0, split == 2 ? 3 : split);
}
inline bool same(const BY_HANDLE_FILE_INFORMATION& a, const BY_HANDLE_FILE_INFORMATION& b) {
    return scidwin::same(a, b) && a.dwFileAttributes == b.dwFileAttributes;
}
inline uint32_t random() {
    GUID guid{};
    sc::require(SUCCEEDED(CoCreateGuid(&guid)), "Windows could not generate a replacement ID");
    sc::Bytes bytes(sizeof(guid));
    memcpy(bytes.data(), &guid, sizeof(guid));
    auto digest = scsha256::digest(bytes);
    return uint32_t(std::stoul(digest.substr(0, 8), nullptr, 16));
}
class Audit {
    const scids::Inventory& base;
    const Infos* expected;
    std::map<std::string, size_t> originals;
    std::set<std::string> omissions, seen;
    std::set<uint32_t> targets;
    scscan::Scanner walk;
    std::deque<scscan::File> queue;
    std::unique_ptr<scidwin::Reader> reader;
    scscan::File current;
    bool active_ = true;
    void fail(const std::string& why) {
        errors.push_back(why);
        active_ = false;
        walk.cancel();
        reader.reset();
        queue.clear();
    }
    void finish() {
        if (seen.size() != base.files.size() || walk.found != base.discovered) {
            fail("The scanned IFF set changed or a file is missing. Close this window and rescan.");
            return;
        }
        if (walk.limitReached || walk.skippedErrors > base.entryErrors) {
            fail("Folder discovery changed or reached a limit. Rescan before repairing.");
            return;
        }
        active_ = false;
        index.complete = true;
    }

  public:
    scidrepair::ReferenceIndex index;
    Infos infos;
    std::vector<std::string> errors;
    size_t checked = 0, knownOmissions = 0;
    std::string currentPath;
    Audit(const scids::Inventory& inventory,
          const Infos* reviewed = nullptr,
          const scidrepair::Plan* plan = nullptr)
        : base(inventory), expected(reviewed),
          walk(std::filesystem::u8path(inventory.scope), inventory.recursive) {
        sc::require(base.finished && !base.cancelled && !base.limited,
                    "Complete a folder scan before using guided repairs");
        for (size_t i = 0; i < base.files.size(); i++)
            originals[base.files[i].path] = i;
        for (const auto& issue : base.issues)
            if (!originals.count(issue.path))
                omissions.insert(issue.path);
        for (const auto& group : base.groups)
            if (group.guid && group.rows.size() > 1)
                targets.insert(group.guid);
        if (plan)
            for (const auto& c : plan->changes)
                targets.insert(c.second.next);
        for (const auto& row : base.rows)
            scidrepair::reserve(index, row.definition.guid);
    }
    bool active() const {
        return active_;
    }
    void cancel() {
        if (active_)
            fail("Reference check stopped; no new changes were applied.");
    }
    void step() {
        if (!active_)
            return;
        ULONGLONG began = GetTickCount64();
        size_t work = 0;
        try {
            while (active_ && work++ < 16 && GetTickCount64() - began < 12) {
                if (!reader && queue.empty() && walk.active()) {
                    std::vector<scscan::File> found;
                    walk.step(found, 64);
                    for (auto& f : found)
                        queue.push_back(std::move(f));
                }
                if (!reader && !queue.empty()) {
                    current = std::move(queue.front());
                    queue.pop_front();
                    currentPath = current.full.u8string();
                    if (!originals.count(currentPath) && !omissions.count(currentPath)) {
                        fail("An IFF was added after scanning: " + currentPath +
                             ". Rescan to review it.");
                        return;
                    }
                    try {
                        reader = std::make_unique<scidwin::Reader>(current.full.wstring());
                    } catch (const std::exception& e) {
                        if (omissions.count(currentPath)) {
                            knownOmissions++;
                            continue;
                        }
                        fail(currentPath + ": " + scidwin::failure(e));
                        return;
                    }
                }
                if (reader) {
                    reader->step();
                    if (!reader->active()) {
                        auto hash = reader->finish();
                        auto found = originals.find(currentPath);
                        if (found == originals.end()) {
                            try {
                                sc::iffLayout(reader->bytes);
                            } catch (const std::exception&) {
                                knownOmissions++;
                                reader.reset();
                                continue;
                            }
                            fail("A formerly unreadable IFF can now be parsed. Rescan to include "
                                 "it: " +
                                 currentPath);
                            return;
                        }
                        sc::require(
                            hash == base.files[found->second].sha256,
                            "An IFF changed after scanning; rescan before applying this plan");
                        if (expected) {
                            auto reviewed = expected->find(currentPath);
                            sc::require(
                                reviewed != expected->end() &&
                                    same(reviewed->second.identity, reader->information()),
                                "An IFF's identity or attributes changed during review; rescan");
                        }
                        scidrepair::indexFile(index, currentPath, reader->bytes, targets);
                        infos[currentPath] = {reader->information()};
                        seen.insert(currentPath);
                        checked++;
                        reader.reset();
                    }
                }
                if (!reader && queue.empty() && !walk.active()) {
                    finish();
                    return;
                }
            }
        } catch (const std::exception& e) {
            fail(currentPath + ": " + scidwin::failure(e));
        }
    }
};
inline sc::Bytes load(const scids::Inventory& scan, size_t file, const Infos* infos = nullptr) {
    sc::require(file < scan.files.size(), "Select a file from this scan");
    const auto& entry = scan.files[file];
    auto path = scui::wide(entry.path);
    scidwin::scope(parent(path));
    scfiles::LockedIff source(path);
    if (infos) {
        auto found = infos->find(entry.path);
        sc::require(found != infos->end() && same(found->second.identity, source.information()),
                    "The file's identity or attributes changed; rescan before repairing");
    }
    auto bytes = source.bytes();
    source.ensureSame();
    sc::require(scsha256::digest(bytes) == entry.sha256,
                "The file changed after scanning. Rescan before repairing.");
    return bytes;
}
class Pin {
    scmanagewin::DirectoryLock root, folder;
    scfiles::Handle file;
    BY_HANDLE_FILE_INFORMATION identity{};

  public:
    Pin(const std::wstring& vault, const std::wstring& source, const std::wstring& path)
        : root(vault), folder(vault + L"\\" + scbackup::objectId(source)),
          file(CreateFileW(scfiles::extended(path).c_str(),
                           GENERIC_READ,
                           FILE_SHARE_READ,
                           nullptr,
                           OPEN_EXISTING,
                           FILE_FLAG_OPEN_REPARSE_POINT,
                           nullptr)) {
        sc::require(scbackup::ownedName(scfiles::basename(path)) &&
                        path == vault + L"\\" + scbackup::objectId(source) + L"\\" +
                                    scfiles::basename(path),
                    "Invalid repair backup path");
        sc::require(file.value != INVALID_HANDLE_VALUE &&
                        GetFileInformationByHandle(file.value, &identity) &&
                        !(identity.dwFileAttributes &
                          (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)),
                    "Cannot pin the repair backup for undo");
    }
    sc::Bytes bytes() {
        sc::require(!identity.nFileSizeHigh && identity.nFileSizeLow <= 268435456,
                    "Undo backup exceeds the supported size");
        LARGE_INTEGER zero{};
        sc::require(SetFilePointerEx(file.value, zero, nullptr, FILE_BEGIN) != 0,
                    "Cannot read the undo backup");
        sc::Bytes bytes(identity.nFileSizeLow);
        DWORD count = 0;
        sc::require(ReadFile(file.value, bytes.data(), DWORD(bytes.size()), &count, nullptr) &&
                        count == bytes.size(),
                    "Cannot read all undo bytes");
        return bytes;
    }
};
struct Saved {
    std::wstring path, backup;
    std::string beforeHash, afterHash;
    DWORD attributes = 0;
    BY_HANDLE_FILE_INFORMATION afterInfo{};
    bool recycled = false, committed = false, uncertain = false, undone = false;
    std::unique_ptr<Pin> pin;
};
inline void commit(const scids::Inventory& scan,
                   const scidrepair::Job& job,
                   const scidrepair::ReferenceIndex& index,
                   const Infos& infos,
                   const std::wstring& vault,
                   HWND owner,
                   bool allowReadOnly,
                   std::vector<Saved>& history) {
    sc::require(job.file < scan.files.size(), "Invalid repair file");
    const auto& entry = scan.files[job.file];
    auto path = scui::wide(entry.path);
    scidwin::scope(parent(path));
    scfiles::LockedIff source(path);
    auto reviewed = infos.find(entry.path);
    sc::require(reviewed != infos.end() && same(reviewed->second.identity, source.information()),
                "The source changed during review; no repair was attempted");
    auto before = source.bytes();
    source.ensureSame();
    sc::require(scsha256::digest(before) == entry.sha256,
                "The source contents changed; rescan before repairing");
    sc::require(!source.readonly() || allowReadOnly,
                "This IFF is read-only. Allow read-only repairs or clear the attribute first.");
    sc::require(!scidrepair::savedLot(before),
                "This IFF contains saved-house data. Object repair/removal does not change or "
                "recycle houses.");
    std::unique_ptr<scfiles::Handle> keeperGuard;
    std::wstring keeperPath;
    BY_HANDLE_FILE_INFORMATION keeperInfo{};
    if (job.recycle) {
        sc::require(job.keeper < scan.files.size() && job.keeper != job.file,
                    "Review a different file to keep before recycling");
        const auto& kept = scan.files[job.keeper];
        keeperPath = scui::wide(kept.path);
        auto known = infos.find(kept.path);
        sc::require(known != infos.end(), "The kept file is no longer in the reviewed scope");
        keeperInfo = known->second.identity;
        std::string expectedHash = kept.sha256;
        for (const auto& earlier : history)
            if (!_wcsicmp(earlier.path.c_str(), keeperPath.c_str()) && earlier.committed &&
                !earlier.undone && !earlier.recycled) {
                keeperInfo = earlier.afterInfo;
                expectedHash = earlier.afterHash;
            }
        scidwin::scope(parent(keeperPath));
        const auto& target = source.information();
        bool alias = keeperInfo.dwVolumeSerialNumber == target.dwVolumeSerialNumber &&
                     keeperInfo.nFileIndexHigh == target.nFileIndexHigh &&
                     keeperInfo.nFileIndexLow == target.nFileIndexLow;
        keeperGuard = std::make_unique<scfiles::Handle>(
            CreateFileW(scfiles::extended(keeperPath).c_str(),
                        GENERIC_READ,
                        FILE_SHARE_READ | (alias ? FILE_SHARE_DELETE : 0),
                        nullptr,
                        OPEN_EXISTING,
                        FILE_FLAG_OPEN_REPARSE_POINT,
                        nullptr));
        BY_HANDLE_FILE_INFORMATION actual{};
        sc::require(keeperGuard->value != INVALID_HANDLE_VALUE &&
                        GetFileInformationByHandle(keeperGuard->value, &actual) &&
                        same(actual, keeperInfo) &&
                        !(actual.dwFileAttributes &
                          (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)),
                    "The file chosen to keep changed or disappeared; no removal was attempted");
        sc::require(!_wcsicmp(scfiles::extended(keeperPath).c_str(),
                              scidwin::finalPath(keeperGuard->value).c_str()),
                    "The kept file's path changed");
        scfiles::LockedIff verify(keeperPath);
        sc::require(scsha256::digest(verify.bytes()) == expectedHash,
                    "The kept file's contents changed; no removal was attempted");
        verify.ensureSame();
    }
    auto updated =
        job.recycle ? sc::Bytes{} : scidrepair::patch(before, scan, job.file, job.changes, index);
    Saved saved;
    saved.path = source.path();
    saved.beforeHash = entry.sha256;
    saved.afterHash = job.recycle ? "" : scsha256::digest(updated);
    saved.attributes = source.attributes();
    saved.recycled = job.recycle;
    try {
        if (job.recycle) {
            scfiles::RecycleOperation operation(source);
            {
                scbackup::Lock lock(vault);
                saved.backup = scbackup::store(vault, source.path(), before);
                saved.pin = std::make_unique<Pin>(vault, source.path(), saved.backup);
            }
            source.ensureSame();
            sc::require(source.bytes() == before, "The file changed before recycling");
            operation.run(owner);
            saved.committed = true;
            scfiles::LockedIff kept(keeperPath);
            sc::require(same(keeperInfo, kept.information()),
                        "The unwanted file was recycled, but its kept counterpart changed. Review "
                        "the backup before continuing.");
        } else {
            scfiles::replaceBytes(
                source, before, updated, source.readonly(), allowReadOnly, vault, &saved.backup);
            saved.pin = std::make_unique<Pin>(vault, source.path(), saved.backup);
            scfiles::LockedIff verified(source.path());
            sc::require(verified.bytes() == updated,
                        "Repair was committed but the resulting IFF could not be verified; review "
                        "its backup");
            saved.afterInfo = verified.information();
            saved.committed = true;
        }
        sc::require(saved.pin && scsha256::digest(saved.pin->bytes()) == saved.beforeHash,
                    "The repair backup could not be reverified; use Manage backups");
        history.push_back(std::move(saved));
    } catch (...) {
        if (!saved.backup.empty()) {
            if (!saved.pin)
                try {
                    saved.pin = std::make_unique<Pin>(vault, saved.path, saved.backup);
                } catch (const std::exception&) {
                }
            try {
                if (job.recycle && scfiles::missing(saved.path))
                    saved.committed = true;
                else if (!job.recycle) {
                    scfiles::LockedIff actual(saved.path);
                    auto hash = scsha256::digest(actual.bytes());
                    if (hash == saved.afterHash) {
                        saved.committed = true;
                        saved.afterInfo = actual.information();
                    } else if (hash != saved.beforeHash)
                        saved.uncertain = true;
                }
            } catch (const std::exception&) {
                saved.uncertain = true;
            }
            history.push_back(std::move(saved));
        }
        throw;
    }
}
inline void undo(Saved& saved, const std::wstring& vault) {
    sc::require(saved.committed && !saved.undone && saved.pin != nullptr,
                "This repair has no available session undo");
    auto original = saved.pin->bytes();
    sc::require(scsha256::digest(original) == saved.beforeHash,
                "The undo backup differs from the captured original");
    sc::iffLayout(original);
    scfiles::DirectoryGuard folder(scfiles::parentDirectory(saved.path));
    try {
        if (saved.recycled) {
            sc::require(
                scfiles::missing(saved.path),
                "A file now exists at the recycled path; it will not be overwritten by undo");
            scmanagewin::createIff(saved.path, original);
            DWORD supported =
                saved.attributes &
                (FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM |
                 FILE_ATTRIBUTE_ARCHIVE | FILE_ATTRIBUTE_TEMPORARY | FILE_ATTRIBUTE_OFFLINE |
                 FILE_ATTRIBUTE_NOT_CONTENT_INDEXED);
            if (!supported)
                supported = FILE_ATTRIBUTE_NORMAL;
            if (!SetFileAttributesW(scfiles::extended(saved.path).c_str(), supported))
                throw scfiles::Failure(scfiles::errorCode(
                    L"The IFF was restored but its attributes could not all be restored",
                    GetLastError()));
        } else {
            scfiles::LockedIff current(saved.path);
            sc::require(same(saved.afterInfo, current.information()),
                        "The repaired file changed since this batch. Use Manage backups to review "
                        "a restore instead.");
            auto before = current.bytes();
            sc::require(scsha256::digest(before) == saved.afterHash,
                        "The repaired contents changed; undo will not overwrite them");
            scfiles::replaceBytes(current,
                                  before,
                                  original,
                                  (saved.attributes & FILE_ATTRIBUTE_READONLY) != 0,
                                  true,
                                  vault);
        }
        scfiles::LockedIff verified(saved.path);
        sc::require(scsha256::digest(verified.bytes()) == saved.beforeHash,
                    "Undo could not verify the restored IFF");
        saved.undone = true;
    } catch (...) {
        try {
            scfiles::LockedIff actual(saved.path);
            if (scsha256::digest(actual.bytes()) == saved.beforeHash)
                saved.undone = true;
        } catch (const std::exception&) {
        }
        throw;
    }
}
} // namespace scidrepairwin
