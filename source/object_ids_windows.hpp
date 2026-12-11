/* SPDX-License-Identifier: MPL-2.0
 * Bounded, incremental read-only file reads for the ID and content scans.
 * Each scanner selects its own supported file types.
 */
#pragma once
#include "win_ui.hpp"
#include "object_ids.hpp"
namespace scidwin {
inline std::wstring finalPath(HANDLE handle) {
    std::vector<wchar_t> buffer(32768);
    DWORD n = GetFinalPathNameByHandleW(
        handle, buffer.data(), DWORD(buffer.size()), FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    sc::require(n && n < buffer.size(), "Cannot verify the scan path");
    return std::wstring(buffer.data(), n);
}
inline bool same(const BY_HANDLE_FILE_INFORMATION& a, const BY_HANDLE_FILE_INFORMATION& b) {
    return a.dwVolumeSerialNumber == b.dwVolumeSerialNumber &&
           a.nFileIndexHigh == b.nFileIndexHigh && a.nFileIndexLow == b.nFileIndexLow &&
           a.nFileSizeHigh == b.nFileSizeHigh && a.nFileSizeLow == b.nFileSizeLow &&
           CompareFileTime(&a.ftLastWriteTime, &b.ftLastWriteTime) == 0;
}
inline void scope(const std::wstring& path) {
    sc::require(path.size() > 2 && path[1] == L':' && path[2] == L'\\' &&
                    path.find(L':', 2) == std::wstring::npos,
                "Choose a folder on a local drive for scanning");
    scfiles::Handle h(CreateFileW(scfiles::extended(path).c_str(),
                                  FILE_READ_ATTRIBUTES,
                                  FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                  nullptr,
                                  OPEN_EXISTING,
                                  FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT,
                                  nullptr));
    BY_HANDLE_FILE_INFORMATION info{};
    sc::require(h.value != INVALID_HANDLE_VALUE && GetFileInformationByHandle(h.value, &info) &&
                    (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                    !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT),
                "Choose a regular folder, not a link or junction");
    auto expected = scfiles::extended(path);
    while (expected.size() > 7 && expected.back() == L'\\')
        expected.pop_back();
    auto actual = finalPath(h.value);
    while (actual.size() > 7 && actual.back() == L'\\')
        actual.pop_back();
    sc::require(!_wcsicmp(expected.c_str(), actual.c_str()),
                "Choose the folder's actual location; linked or abbreviated paths are not scanned");
}
class Reader {
    std::wstring path_;
    scfiles::Handle file;
    BY_HANDLE_FILE_INFORMATION original{};
    size_t position = 0;
    scsha256::Hash hash;

  public:
    sc::Bytes bytes;
    explicit Reader(const std::wstring& path)
        : path_(scfiles::normalizeLocalFile(path)),
          file(CreateFileW(scfiles::extended(path_).c_str(),
                           GENERIC_READ,
                           FILE_SHARE_READ | FILE_SHARE_DELETE,
                           nullptr,
                           OPEN_EXISTING,
                           FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN,
                           nullptr)) {
        if (file.value == INVALID_HANDLE_VALUE)
            throw scfiles::Failure(scfiles::errorCode(L"Cannot read this file", GetLastError()));
        sc::require(GetFileInformationByHandle(file.value, &original) != 0,
                    "Cannot inspect the file");
        sc::require(!(original.dwFileAttributes &
                      (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)),
                    "Linked files and folders are skipped");
        sc::require(!_wcsicmp(scfiles::extended(path_).c_str(), finalPath(file.value).c_str()),
                    "A parent folder is linked or changed; this file was skipped");
        sc::require(!original.nFileSizeHigh && original.nFileSizeLow <= 268435456,
                    "File exceeds the 256 MB scan limit");
        bytes.resize(original.nFileSizeLow);
    }
    bool active() const {
        return position < bytes.size();
    }
    const BY_HANDLE_FILE_INFORMATION& information() const {
        return original;
    }
    void step() {
        if (!active())
            return;
        DWORD n = 0, wanted = DWORD(std::min(size_t(262144), bytes.size() - position));
        sc::require(ReadFile(file.value, bytes.data() + position, wanted, &n, nullptr) &&
                        n == wanted,
                    "Cannot read all bytes of the file");
        hash.update(bytes.data() + position, n);
        position += n;
    }
    std::string finish() {
        sc::require(!active(), "The file read is incomplete");
        scfiles::Handle now(CreateFileW(scfiles::extended(path_).c_str(),
                                        FILE_READ_ATTRIBUTES,
                                        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                        nullptr,
                                        OPEN_EXISTING,
                                        FILE_FLAG_OPEN_REPARSE_POINT,
                                        nullptr));
        BY_HANDLE_FILE_INFORMATION info{};
        sc::require(now.value != INVALID_HANDLE_VALUE &&
                        GetFileInformationByHandle(now.value, &info) &&
                        !(info.dwFileAttributes &
                          (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) &&
                        same(original, info) &&
                        !_wcsicmp(scfiles::extended(path_).c_str(), finalPath(now.value).c_str()),
                    "The file changed while scanning; rescan to include it");
        return hash.hex();
    }
};
inline std::string failure(const std::exception& e) {
    auto f = dynamic_cast<const scfiles::Failure*>(&e);
    return f ? scui::narrow(f->message) : e.what();
}
inline void unicode(scids::Inventory& inventory, size_t start) {
    for (size_t i = start; i < inventory.rows.size(); i++) {
        auto& d = inventory.rows[i].definition;
        d.name = scui::narrow(
            scui::wide(d.name, d.catalogName ? scui::codepage(d.textFormat, d.language) : 1252));
        d.label = scui::narrow(scui::wide(d.label, 1252));
    }
}
} // namespace scidwin
