/* SPDX-License-Identifier: MPL-2.0
 * Per-user backup storage, separate from game files, with bounded retention.
 */
#pragma once
#include <windows.h>
#include <shlobj.h>
#include "iff_writer.hpp"
#include "backup_policy.hpp"
#include "version.h"

namespace scbackup {
inline std::wstring longPath(const std::wstring& p) {
    return p.compare(0, 4, L"\\\\?\\") == 0 ? p : L"\\\\?\\" + p;
}
struct File {
    HANDLE h = INVALID_HANDLE_VALUE;
    explicit File(HANDLE value) : h(value) {
    }
    ~File() {
        if (h != INVALID_HANDLE_VALUE && h)
            CloseHandle(h);
    }
    File(const File&) = delete;
    File& operator=(const File&) = delete;
    File(File&&) = delete;
    File& operator=(File&&) = delete;
};
struct Find {
    HANDLE h;
    explicit Find(HANDLE value) : h(value) {
    }
    ~Find() {
        if (h != INVALID_HANDLE_VALUE)
            FindClose(h);
    }
    Find(const Find&) = delete;
    Find& operator=(const Find&) = delete;
    Find(Find&&) = delete;
    Find& operator=(Find&&) = delete;
};
inline uint64_t now() {
    FILETIME t;
    GetSystemTimeAsFileTime(&t);
    return (uint64_t(t.dwHighDateTime) << 32) | t.dwLowDateTime;
}
inline bool regular(const std::wstring& path) {
    DWORD a = GetFileAttributesW(longPath(path).c_str());
    return a != INVALID_FILE_ATTRIBUTES &&
           !(a & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT));
}
inline bool directory(const std::wstring& path) {
    DWORD a = GetFileAttributesW(longPath(path).c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) &&
           !(a & FILE_ATTRIBUTE_REPARSE_POINT);
}
inline void mkdir(const std::wstring& path) {
    if (!CreateDirectoryW(longPath(path).c_str(), nullptr))
        sc::require(GetLastError() == ERROR_ALREADY_EXISTS,
                    "Cannot create the backup folder in Local AppData");
    sc::require(directory(path), "The backup location must be a regular folder");
}
inline std::wstring objectId(std::wstring path) {
    CharLowerBuffW(path.data(), DWORD(path.size()));
    uint64_t hash = 14695981039346656037ULL;
    for (wchar_t c : path) {
        hash ^= uint8_t(c);
        hash *= 1099511628211ULL;
        hash ^= uint8_t(c >> 8);
        hash *= 1099511628211ULL;
    }
    wchar_t text[24];
    swprintf(text, 24, L"%016llx", (unsigned long long)hash);
    return text;
}
struct Lock {
    Lock(const Lock&) = delete;
    Lock& operator=(const Lock&) = delete;
    Lock(Lock&&) = delete;
    Lock& operator=(Lock&&) = delete;
    File mutex;
    bool held = false;
    explicit Lock(const std::wstring& folder)
        : mutex(
              CreateMutexW(nullptr, FALSE, (L"Local\\SimCatBackups-" + objectId(folder)).c_str())) {
        sc::require(mutex.h && mutex.h != INVALID_HANDLE_VALUE, "Cannot initialize backup storage");
        DWORD state = WaitForSingleObject(mutex.h, 5000);
        held = state == WAIT_OBJECT_0 || state == WAIT_ABANDONED;
        sc::require(held, "Backup storage is busy in another window; try again");
    }
    ~Lock() {
        if (held)
            ReleaseMutex(mutex.h);
    }
};
inline sc::Bytes read(const std::wstring& path, uint32_t maxBytes = 268435456) {
    File file(CreateFileW(longPath(path).c_str(),
                          GENERIC_READ,
                          FILE_SHARE_READ | FILE_SHARE_DELETE,
                          nullptr,
                          OPEN_EXISTING,
                          FILE_FLAG_OPEN_REPARSE_POINT,
                          nullptr));
    sc::require(file.h != INVALID_HANDLE_VALUE, "Cannot read a backup file");
    BY_HANDLE_FILE_INFORMATION info{};
    sc::require(
        GetFileInformationByHandle(file.h, &info) &&
            !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) &&
            info.nFileSizeHigh == 0 && info.nFileSizeLow <= maxBytes,
        "Invalid backup file");
    sc::Bytes bytes(info.nFileSizeLow);
    DWORD n = 0;
    sc::require(ReadFile(file.h, bytes.data(), DWORD(bytes.size()), &n, nullptr) &&
                    n == bytes.size(),
                "Cannot read a complete backup");
    return bytes;
}
inline void writeChecked(const std::wstring& path, const sc::Bytes& bytes) {
    bool created = false;
    try {
        File out(CreateFileW(longPath(path).c_str(),
                             GENERIC_READ | GENERIC_WRITE,
                             0,
                             nullptr,
                             CREATE_NEW,
                             FILE_ATTRIBUTE_NORMAL,
                             nullptr));
        sc::require(out.h != INVALID_HANDLE_VALUE,
                    "Cannot create the external backup; IFF not changed");
        created = true;
        DWORD n = 0;
        sc::require(WriteFile(out.h, bytes.data(), DWORD(bytes.size()), &n, nullptr) &&
                        n == bytes.size() && FlushFileBuffers(out.h),
                    "Cannot finish the external backup; IFF not changed");
        LARGE_INTEGER zero{};
        sc::require(SetFilePointerEx(out.h, zero, nullptr, FILE_BEGIN) != 0,
                    "Cannot validate the backup");
        uint8_t buffer[65536];
        size_t p = 0;
        while (p < bytes.size()) {
            DWORD count = DWORD(std::min(sizeof(buffer), bytes.size() - p));
            sc::require(ReadFile(out.h, buffer, count, &n, nullptr) && n == count &&
                            !memcmp(buffer, bytes.data() + p, count),
                        "Backup byte verification failed; IFF not changed");
            p += count;
        }
    } catch (...) {
        if (created)
            DeleteFileW(longPath(path).c_str());
        throw;
    }
}
inline sc::Bytes pathBytes(const std::wstring& path) {
    int n = WideCharToMultiByte(
        CP_UTF8, WC_ERR_INVALID_CHARS, path.data(), int(path.size()), nullptr, 0, nullptr, nullptr);
    sc::require(n > 0, "Cannot record the backup source path");
    sc::Bytes bytes(n);
    sc::require(WideCharToMultiByte(CP_UTF8,
                                    WC_ERR_INVALID_CHARS,
                                    path.data(),
                                    int(path.size()),
                                    (char*)bytes.data(),
                                    n,
                                    nullptr,
                                    nullptr) == n,
                "Cannot encode backup path");
    return bytes;
}
inline std::wstring recordedSource(const std::wstring& marker) {
    auto b = read(marker, 131072);
    sc::require(!b.empty(), "The original path record is empty");
    int n = MultiByteToWideChar(
        CP_UTF8, MB_ERR_INVALID_CHARS, (char*)b.data(), int(b.size()), nullptr, 0);
    sc::require(n > 0, "The original path record is not valid UTF-8");
    std::wstring saved(n, L'\0');
    sc::require(
        MultiByteToWideChar(
            CP_UTF8, MB_ERR_INVALID_CHARS, (char*)b.data(), int(b.size()), saved.data(), n) == n &&
            saved.find(L'\0') == std::wstring::npos,
        "Invalid backup source record");
    return saved;
}
inline std::wstring objectFolder(const std::wstring& vault, const std::wstring& source) {
    auto folder = vault + L"\\" + objectId(source);
    mkdir(folder);
    auto marker = folder + L"\\original-path.txt";
    if (regular(marker)) {
        auto saved = recordedSource(marker);
        sc::require(!_wcsicmp(saved.c_str(), source.c_str()),
                    "This backup folder belongs to a different source; IFF not changed");
    } else
        writeChecked(marker, pathBytes(source));
    return folder;
}
inline std::wstring backupName(uint64_t stamp) {
    static unsigned serial = 0;
    wchar_t name[80];
    swprintf(name,
             80,
             L"SCB1-%016llx-%08lx-%08x.bak",
             (unsigned long long)stamp,
             GetCurrentProcessId(),
             ++serial);
    return name;
}
inline uint64_t backupStamp(const std::wstring& name) {
    return wcstoull(name.substr(5, 16).c_str(), nullptr, 16);
}
inline std::wstring store(const std::wstring& vault,
                          const std::wstring& source,
                          const sc::Bytes& bytes,
                          uint64_t stamp = 0) {
    auto path = objectFolder(vault, source) + L"\\" + backupName(stamp ? stamp : now());
    writeChecked(path, bytes);
    return path;
}
inline bool objectName(const std::wstring& name) {
    if (name.size() != 16)
        return false;
    for (wchar_t c : name)
        if (!((c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'f')))
            return false;
    return true;
}
inline bool relocateBackup(const std::wstring& from, const std::wstring& to) {
    return MoveFileExW(longPath(from).c_str(), longPath(to).c_str(), MOVEFILE_WRITE_THROUGH) != 0;
}
// Both vault mutexes are held. Existing targets and unrecognised legacy data
// are preserved, so interrupted upgrades can retry the remaining copies.
inline void mergeLegacyVault(const std::wstring& legacy, const std::wstring& current) {
    WIN32_FIND_DATAW dir{};
    Find dirs(FindFirstFileW(longPath(legacy + L"\\*").c_str(), &dir));
    if (dirs.h == INVALID_HANDLE_VALUE)
        return;
    do {
        std::wstring object = dir.cFileName, from = legacy + L"\\" + object,
                     to = current + L"\\" + object;
        if (!objectName(object) || !directory(from))
            continue;
        if (relocateBackup(from, to) || !directory(to))
            continue;
        try {
            auto source = recordedSource(from + L"\\original-path.txt");
            auto other = recordedSource(to + L"\\original-path.txt");
            if (objectId(source) != object || _wcsicmp(source.c_str(), other.c_str()) != 0)
                continue;
        } catch (const std::exception&) {
            continue;
        }
        WIN32_FIND_DATAW snapshot{};
        Find files(FindFirstFileW(longPath(from + L"\\SCB1-*.bak").c_str(), &snapshot));
        if (files.h == INVALID_HANDLE_VALUE)
            continue;
        do {
            std::wstring name = snapshot.cFileName, path = from + L"\\" + name;
            if (!ownedName(name) || !regular(path))
                continue;
            auto destination = to + L"\\" + name;
            if (!relocateBackup(path, destination) &&
                GetFileAttributesW(longPath(destination).c_str()) != INVALID_FILE_ATTRIBUTES)
                relocateBackup(path, to + L"\\" + backupName(backupStamp(name)));
        } while (FindNextFileW(files.h, &snapshot));
    } while (FindNextFileW(dirs.h, &dir));
}
inline std::wstring rootAt(const std::wstring& base, bool create = true) {
    auto parent = base + L"\\" CURATOR_NAME_W, current = parent + L"\\Backups";
    if (!create)
        return current;
    auto legacyParent = base + L"\\SimCategorizer", legacy = legacyParent + L"\\Backups";
    try {
        mkdir(parent);
    } catch (const std::exception&) {
        if (directory(legacyParent) && directory(legacy))
            return legacy;
        throw;
    }
    if (directory(legacyParent) && directory(legacy)) {
        Lock oldLock(legacy), newLock(current);
        if (directory(legacyParent) && directory(legacy)) {
            if (relocateBackup(legacy, current)) {
                sc::require(directory(current), "The migrated backup location is unavailable");
                return current;
            }
            // Keep the old vault usable if Windows has blocked the rename.
            if (!directory(current))
                return legacy;
            mergeLegacyVault(legacy, current);
            RemoveDirectoryW(longPath(legacy).c_str());
            return current;
        }
    }
    mkdir(current);
    return current;
}
inline std::wstring root(bool create = true) {
    PWSTR value = nullptr;
    HRESULT hr = SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &value);
    std::wstring base = value ? value : L"";
    CoTaskMemFree(value);
    sc::require(SUCCEEDED(hr) && !base.empty(),
                "Cannot locate your Local AppData folder; IFF not changed");
    return rootAt(base, create);
}
inline void cleanup(const std::wstring& vault, const std::wstring& protect = L"") {
    // Call under the vault lock. Prune the changed source on every save, with
    // an occasional full sweep to apply the shared budget and age other copies.
    constexpr ULONGLONG interval = 5 * 60 * 1000;
    static std::map<std::wstring, ULONGLONG> sweeps;
    auto tick = GetTickCount64();
    auto last = sweeps.find(vault);
    bool full = protect.empty() || last == sweeps.end() || tick - last->second >= interval;
    std::vector<Entry> entries;
    std::vector<std::wstring> folders;
    auto collect = [&](const std::wstring& name) {
        auto folder = vault + L"\\" + name;
        if (!objectName(name) || !directory(folder) || !regular(folder + L"\\original-path.txt"))
            return;
        folders.push_back(folder);
        WIN32_FIND_DATAW file{};
        Find files(FindFirstFileW(longPath(folder + L"\\SCB1-*.bak").c_str(), &file));
        if (files.h == INVALID_HANDLE_VALUE)
            return;
        do {
            if ((file.dwFileAttributes &
                 (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) ||
                !ownedName(file.cFileName))
                continue;
            std::wstring filename = file.cFileName;
            uint64_t stamp = backupStamp(filename);
            entries.push_back({folder + L"\\" + filename,
                               name,
                               stamp,
                               (uint64_t(file.nFileSizeHigh) << 32) | file.nFileSizeLow});
        } while (FindNextFileW(files.h, &file));
    };
    if (full) {
        WIN32_FIND_DATAW dir{};
        Find dirs(FindFirstFileW(longPath(vault + L"\\*").c_str(), &dir));
        if (dirs.h == INVALID_HANDLE_VALUE)
            return;
        do {
            if (dir.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                collect(dir.cFileName);
        } while (FindNextFileW(dirs.h, &dir));
        sweeps[vault] = tick;
    } else {
        auto prefix = vault + L"\\";
        auto end = protect.find(L'\\', prefix.size());
        if (protect.compare(0, prefix.size(), prefix) == 0 && end != std::wstring::npos)
            collect(protect.substr(prefix.size(), end - prefix.size()));
    }
    for (size_t i : expired(entries, now(), protect, full))
        DeleteFileW(longPath(entries[i].path).c_str());
    for (auto& folder : folders) {
        unsigned count = 0;
        bool markerOnly = true;
        WIN32_FIND_DATAW file{};
        Find files(FindFirstFileW(longPath(folder + L"\\*").c_str(), &file));
        if (files.h == INVALID_HANDLE_VALUE)
            continue;
        do {
            std::wstring n = file.cFileName;
            if (n == L"." || n == L"..")
                continue;
            count++;
            if (n != L"original-path.txt")
                markerOnly = false;
        } while (FindNextFileW(files.h, &file));
        if (count == 1 && markerOnly) {
            DeleteFileW(longPath(folder + L"\\original-path.txt").c_str());
            RemoveDirectoryW(longPath(folder).c_str());
        }
    }
}
inline unsigned collectLegacy(const std::wstring& vault, const std::wstring& folder) {
    WIN32_FIND_DATAW found{};
    Find files(FindFirstFileW(longPath(folder + L"\\*.iff.simcat-*.bak").c_str(), &found));
    if (files.h == INVALID_HANDLE_VALUE)
        return 0;
    unsigned count = 0;
    do {
        std::wstring name = found.cFileName, sourceName = legacySource(name);
        if (sourceName.empty() ||
            (found.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
            continue;
        auto path = folder + L"\\" + name;
        try {
            // Hold the old backup against writes while copying and removing it.
            File locked(CreateFileW(longPath(path).c_str(),
                                    GENERIC_READ,
                                    FILE_SHARE_READ | FILE_SHARE_DELETE,
                                    nullptr,
                                    OPEN_EXISTING,
                                    FILE_FLAG_OPEN_REPARSE_POINT,
                                    nullptr));
            if (locked.h == INVALID_HANDLE_VALUE)
                continue;
            auto bytes = read(path);
            scwrite::parse(bytes);
            auto suffix = name.substr(sourceName.size() + 8);
            SYSTEMTIME local{}, utc{};
            FILETIME stamp{};
            local.wYear = WORD(std::stoi(suffix.substr(0, 4)));
            local.wMonth = WORD(std::stoi(suffix.substr(4, 2)));
            local.wDay = WORD(std::stoi(suffix.substr(6, 2)));
            local.wHour = WORD(std::stoi(suffix.substr(9, 2)));
            local.wMinute = WORD(std::stoi(suffix.substr(11, 2)));
            local.wSecond = WORD(std::stoi(suffix.substr(13, 2)));
            sc::require(TzSpecificLocalTimeToSystemTime(nullptr, &local, &utc) &&
                            SystemTimeToFileTime(&utc, &stamp),
                        "Invalid old backup timestamp");
            auto counterPosition = suffix.find(L'-', 16);
            uint64_t counter = wcstoull(suffix.c_str() + counterPosition + 1, nullptr, 10);
            uint64_t timestamp = ((uint64_t(stamp.dwHighDateTime) << 32) | stamp.dwLowDateTime) +
                                 std::min(counter, uint64_t(9999999));
            store(vault, folder + L"\\" + sourceName, bytes, timestamp);
            if (DeleteFileW(longPath(path).c_str()))
                count++;
        } catch (const std::exception&) {
        } // A failed collection leaves the old backup intact.
    } while (FindNextFileW(files.h, &found));
    return count;
}
} // namespace scbackup
