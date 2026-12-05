/* SPDX-License-Identifier: MPL-2.0
 * Native backup inventory, identity-checked deletion and reviewed restore.
 */
#pragma once
#include "windows_file_actions.hpp"
#include "backup_management_policy.hpp"
#include <memory>
namespace scmanagewin {
inline scmanage::Stamp stamp(const BY_HANDLE_FILE_INFORMATION& i) {
    return {i.dwVolumeSerialNumber,
            (uint64_t(i.nFileIndexHigh) << 32) | i.nFileIndexLow,
            (uint64_t(i.ftLastWriteTime.dwHighDateTime) << 32) | i.ftLastWriteTime.dwLowDateTime,
            (uint64_t(i.nFileSizeHigh) << 32) | i.nFileSizeLow,
            i.dwFileAttributes};
}
struct Record {
    std::wstring object, name, path, source, sourceError;
    uint64_t captured = 0;
    scmanage::Stamp identity;
};
inline std::wstring sourcePath(const std::wstring& vault, const std::wstring& object) {
    auto bytes = scbackup::read(vault + L"\\" + object + L"\\original-path.txt", 131072);
    sc::require(!bytes.empty(), "The original path record is empty");
    int n = MultiByteToWideChar(
        CP_UTF8, MB_ERR_INVALID_CHARS, (const char*)bytes.data(), int(bytes.size()), nullptr, 0);
    sc::require(n > 0, "The original path record is not valid UTF-8");
    std::wstring path(n, L'\0');
    MultiByteToWideChar(CP_UTF8,
                        MB_ERR_INVALID_CHARS,
                        (const char*)bytes.data(),
                        int(bytes.size()),
                        path.data(),
                        n);
    auto normalized = scfiles::normalize(path);
    sc::require(!_wcsicmp(path.c_str(), normalized.c_str()) &&
                    scbackup::objectId(normalized) == object,
                "The original path does not match this backup folder");
    return normalized;
}
class DirectoryLock {
    scbackup::File file;

  public:
    explicit DirectoryLock(const std::wstring& path)
        : file(CreateFileW(scbackup::longPath(path).c_str(),
                           FILE_READ_ATTRIBUTES,
                           FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr,
                           OPEN_EXISTING,
                           FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT,
                           nullptr)) {
        BY_HANDLE_FILE_INFORMATION info{};
        sc::require(file.h != INVALID_HANDLE_VALUE && GetFileInformationByHandle(file.h, &info) &&
                        (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                        !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT),
                    "The backup folder is unavailable or is a linked folder");
    }
};
class Lease {
    DirectoryLock root, folder;
    scbackup::File file;

  public:
    Lease(const std::wstring& vault, const Record& record, bool deleting = false)
        : root(vault), folder(folderPath(vault, record)), file(open(vault, record, deleting)) {
        BY_HANDLE_FILE_INFORMATION info{};
        sc::require(GetFileInformationByHandle(file.h, &info) &&
                        !(info.dwFileAttributes &
                          (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) &&
                        stamp(info) == record.identity,
                    "The backup changed since it was listed. Refresh before acting on it.");
    }
    static std::wstring folderPath(const std::wstring& vault, const Record& r) {
        sc::require(scbackup::objectName(r.object) && scbackup::ownedName(r.name) &&
                        r.path == vault + L"\\" + r.object + L"\\" + r.name,
                    "Select an application-owned backup in this backup folder");
        return vault + L"\\" + r.object;
    }
    static HANDLE open(const std::wstring& vault, const Record& r, bool deleting) {
        sc::require(scbackup::objectName(r.object) && scbackup::ownedName(r.name) &&
                        r.path == vault + L"\\" + r.object + L"\\" + r.name,
                    "Select an application-owned backup in this backup folder");
        HANDLE h = CreateFileW(scbackup::longPath(r.path).c_str(),
                               FILE_READ_ATTRIBUTES | (deleting ? DELETE : GENERIC_READ),
                               FILE_SHARE_READ,
                               nullptr,
                               OPEN_EXISTING,
                               FILE_FLAG_OPEN_REPARSE_POINT,
                               nullptr);
        if (h == INVALID_HANDLE_VALUE)
            throw scfiles::Failure(scfiles::errorCode(
                L"Cannot open this backup; it may have changed or be in use", GetLastError()));
        return h;
    }
    sc::Bytes bytes() {
        LARGE_INTEGER size{};
        sc::require(GetFileSizeEx(file.h, &size) && size.QuadPart >= 0 &&
                        size.QuadPart <= 268435456,
                    "The backup is too large to restore");
        sc::Bytes b(size_t(size.QuadPart));
        DWORD n = 0;
        sc::require(ReadFile(file.h, b.data(), DWORD(b.size()), &n, nullptr) && n == b.size(),
                    "Cannot read the complete backup");
        return b;
    }
    void remove() {
        FILE_DISPOSITION_INFO info{};
        info.DeleteFile = TRUE;
        if (!SetFileInformationByHandle(file.h, FileDispositionInfo, &info, sizeof(info)))
            throw scfiles::Failure(
                scfiles::errorCode(L"Windows could not delete this backup", GetLastError()));
    }
};
struct Inventory {
    std::vector<Record> records;
    size_t skipped = 0;
    bool limited = false;
};
inline Inventory inventory(const std::wstring& vault) {
    scbackup::Lock lock(vault);
    DirectoryLock root(vault);
    Inventory result;
    WIN32_FIND_DATAW dir{};
    scbackup::Find dirs(FindFirstFileW(scbackup::longPath(vault + L"\\*").c_str(), &dir));
    if (dirs.h == INVALID_HANDLE_VALUE) {
        sc::require(GetLastError() == ERROR_FILE_NOT_FOUND, "Cannot list the backup folder");
        return result;
    }
    size_t folders = 0;
    do {
        std::wstring object = dir.cFileName;
        if (!scbackup::objectName(object) || !(dir.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
            (dir.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
            continue;
        if (++folders > 100000) {
            result.limited = true;
            break;
        }
        std::unique_ptr<DirectoryLock> folder;
        try {
            folder = std::make_unique<DirectoryLock>(vault + L"\\" + object);
        } catch (const std::exception&) {
            result.skipped++;
            continue;
        }
        std::wstring source, sourceError;
        try {
            source = sourcePath(vault, object);
        } catch (const std::exception& e) {
            auto failure = dynamic_cast<const scfiles::Failure*>(&e);
            sourceError =
                failure ? failure->message : std::wstring(e.what(), e.what() + strlen(e.what()));
        }
        WIN32_FIND_DATAW found{};
        scbackup::Find files(FindFirstFileW(
            scbackup::longPath(vault + L"\\" + object + L"\\SCB1-*.bak").c_str(), &found));
        if (files.h == INVALID_HANDLE_VALUE) {
            if (GetLastError() != ERROR_FILE_NOT_FOUND)
                result.skipped++;
            continue;
        }
        do {
            if (!scbackup::ownedName(found.cFileName) ||
                (found.dwFileAttributes &
                 (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
                continue;
            if (result.records.size() >= 100000) {
                result.limited = true;
                break;
            }
            Record record;
            record.object = object;
            record.name = found.cFileName;
            record.path = vault + L"\\" + object + L"\\" + record.name;
            record.source = source;
            record.sourceError = sourceError;
            record.captured = wcstoull(record.name.substr(5, 16).c_str(), nullptr, 16);
            scbackup::File file(CreateFileW(scbackup::longPath(record.path).c_str(),
                                            FILE_READ_ATTRIBUTES,
                                            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                            nullptr,
                                            OPEN_EXISTING,
                                            FILE_FLAG_OPEN_REPARSE_POINT,
                                            nullptr));
            BY_HANDLE_FILE_INFORMATION info{};
            if (file.h == INVALID_HANDLE_VALUE || !GetFileInformationByHandle(file.h, &info) ||
                (info.dwFileAttributes &
                 (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) {
                result.skipped++;
                continue;
            }
            record.identity = stamp(info);
            result.records.push_back(std::move(record));
        } while (FindNextFileW(files.h, &found));
        if (!result.limited && GetLastError() != ERROR_NO_MORE_FILES)
            result.skipped++;
        if (result.limited)
            break;
    } while (FindNextFileW(dirs.h, &dir));
    if (!result.limited && GetLastError() != ERROR_NO_MORE_FILES)
        result.skipped++;
    std::sort(result.records.begin(), result.records.end(), [](const Record& a, const Record& b) {
        if (a.captured != b.captured)
            return a.captured > b.captured;
        return a.path < b.path;
    });
    return result;
}
inline scmanage::Snapshot snapshot(scfiles::LockedIff& file) {
    return {true, stamp(file.information()), file.bytes()};
}
inline scmanage::Snapshot snapshot(const std::wstring& path) {
    if (scfiles::missing(path))
        return {};
    scfiles::LockedIff file(path);
    return snapshot(file);
}
inline scmanage::Review
review(const std::wstring& vault, const Record& record, const std::wstring& target) {
    scbackup::Lock lock(vault);
    Lease backup(vault, record);
    scmanage::Review result;
    result.target = scfiles::normalize(target);
    result.backup = backup.bytes();
    scwrite::parse(result.backup);
    result.before = snapshot(result.target);
    return result;
}
inline void createIff(const std::wstring& path, const sc::Bytes& bytes) {
    auto split = path.find_last_of(L'\\');
    sc::require(split != std::wstring::npos && scbackup::directory(path.substr(0, split)),
                "The destination folder does not exist or is linked. Use Restore as to choose "
                "another folder.");
    static unsigned serial = 0;
    wchar_t name[100];
    swprintf(name,
             100,
             L".simcat-restore-%016llx-%08lx-%08x.tmp",
             (unsigned long long)scbackup::now(),
             GetCurrentProcessId(),
             ++serial);
    auto temp = path + name;
    bool created = false;
    try {
        scbackup::writeChecked(temp, bytes);
        created = true;
        if (!MoveFileExW(scfiles::extended(temp).c_str(),
                         scfiles::extended(path).c_str(),
                         MOVEFILE_WRITE_THROUGH))
            throw scfiles::Failure(scfiles::errorCode(
                L"Cannot create the restored file; an existing destination will not be overwritten",
                GetLastError()));
        created = false;
        scfiles::LockedIff restored(path);
        sc::require(
            restored.bytes() == bytes,
            "The restored file could not be verified. Review the destination before retrying.");
    } catch (...) {
        if (created)
            DeleteFileW(scfiles::extended(temp).c_str());
        throw;
    }
}
inline bool discardFailedUndo(const std::wstring& vault,
                              const std::wstring& source,
                              const std::wstring& path,
                              const sc::Bytes& expected) {
    auto object = scbackup::objectId(source), name = scfiles::basename(path);
    sc::require(scbackup::ownedName(name) && path == vault + L"\\" + object + L"\\" + name,
                "Invalid provisional undo path");
    DirectoryLock root(vault), folder(vault + L"\\" + object);
    // Open the exact newly created copy against writes/renames, compare its
    // bytes and delete it by handle only after the original is verified intact.
    scbackup::File file(CreateFileW(scbackup::longPath(path).c_str(),
                                    GENERIC_READ | DELETE,
                                    FILE_SHARE_READ,
                                    nullptr,
                                    OPEN_EXISTING,
                                    FILE_FLAG_OPEN_REPARSE_POINT,
                                    nullptr));
    BY_HANDLE_FILE_INFORMATION info{};
    if (file.h == INVALID_HANDLE_VALUE || !GetFileInformationByHandle(file.h, &info) ||
        (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) ||
        info.nFileSizeHigh || info.nFileSizeLow != expected.size())
        return false;
    sc::Bytes actual(expected.size());
    DWORD n = 0;
    if (!ReadFile(file.h, actual.data(), DWORD(actual.size()), &n, nullptr) || n != actual.size() ||
        actual != expected)
        return false;
    FILE_DISPOSITION_INFO disposition{};
    disposition.DeleteFile = TRUE;
    return SetFileInformationByHandle(
               file.h, FileDispositionInfo, &disposition, sizeof(disposition)) != 0;
}
struct Backend {
    std::wstring vault, target, undo;
    const Record& record;
    std::unique_ptr<Lease> backup;
    std::unique_ptr<scfiles::LockedIff> current;
    Backend(std::wstring folder, const Record& r, std::wstring destination)
        : vault(std::move(folder)), target(std::move(destination)), record(r) {
    }
    sc::Bytes readBackup() {
        backup = std::make_unique<Lease>(vault, record);
        return backup->bytes();
    }
    scmanage::Snapshot readTarget() {
        if (scfiles::missing(target))
            return {};
        current = std::make_unique<scfiles::LockedIff>(target);
        return snapshot(*current);
    }
    void replace(const sc::Bytes& expected, const sc::Bytes& updated, uint32_t attributes) {
        sc::require(current != nullptr, "The original file is unavailable");
        try {
            auto result = scfiles::replaceBytes(*current,
                                                expected,
                                                updated,
                                                (attributes & FILE_ATTRIBUTE_READONLY) != 0,
                                                true,
                                                vault,
                                                &undo);
            undo = result.backup;
        } catch (...) {
            if (!undo.empty())
                try {
                    scfiles::LockedIff original(target);
                    if (original.bytes() == expected &&
                        discardFailedUndo(vault, target, undo, expected))
                        undo.clear();
                } catch (const std::exception&) {
                }
            throw;
        }
    }
    void create(const sc::Bytes& bytes) {
        createIff(target, bytes);
    }
};
struct Restored {
    bool changed = false;
    std::wstring undo;
};
inline Restored restore(const std::wstring& vault,
                        const Record& record,
                        const scmanage::Review& review,
                        bool originalLocation) {
    sc::require(scfiles::normalize(review.target) == review.target,
                "Review a normalized standalone content destination before restoring");
    scbackup::Lock lock(vault);
    Restored result;
    {
        Backend backend(vault, record, review.target);
        if (originalLocation) {
            DirectoryLock root(vault), folder(Lease::folderPath(vault, record));
            sc::require(sourcePath(vault, record.object) == review.target,
                        "The original path record changed. Refresh and review the restore again.");
        }
        result.changed = scmanage::restore(review, backend);
        result.undo = backend.undo;
    }
    // The selected backup stayed open against deletion during replacement.
    // Once committed, normal retention keeps the pre-restore file as the
    // latest undo copy. Failed operations do not reach this cleanup step.
    if (result.changed && !result.undo.empty())
        try {
            scbackup::cleanup(vault, result.undo);
        } catch (const std::exception&) {
        }
    return result;
}
inline void remove(const std::wstring& vault, const Record& record) {
    scbackup::Lock lock(vault);
    Lease backup(vault, record, true);
    backup.remove();
}
inline void pruneEmpty(const std::wstring& vault, const std::wstring& object) {
    sc::require(scbackup::objectName(object), "Invalid backup folder name");
    scbackup::Lock lock(vault);
    DirectoryLock root(vault);
    auto path = vault + L"\\" + object;
    {
        DirectoryLock folder(path);
        WIN32_FIND_DATAW item{};
        scbackup::Find files(FindFirstFileW(scbackup::longPath(path + L"\\*").c_str(), &item));
        if (files.h == INVALID_HANDLE_VALUE)
            return;
        do {
            std::wstring name = item.cFileName;
            if (name != L"." && name != L".." && name != L"original-path.txt")
                return;
        } while (FindNextFileW(files.h, &item));
        if (GetLastError() != ERROR_NO_MORE_FILES)
            return;
        // Only the app's path marker is eligible once all backups are gone.
        if (scbackup::regular(path + L"\\original-path.txt"))
            if (!DeleteFileW(scbackup::longPath(path + L"\\original-path.txt").c_str()))
                return;
    }
    RemoveDirectoryW(scbackup::longPath(path).c_str());
}
} // namespace scmanagewin
