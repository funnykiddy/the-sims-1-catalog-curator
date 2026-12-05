/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include "presets.hpp"
#include "windows_file_actions.hpp"
namespace scpresetstore {
struct Snapshot {
    bool exists = false;
    sc::Bytes bytes;
    std::vector<scpresets::Preset> presets;
};
inline std::wstring folder() {
    PWSTR p = nullptr;
    HRESULT hr = SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p);
    std::wstring base = p ? p : L"";
    CoTaskMemFree(p);
    sc::require(SUCCEEDED(hr) && !base.empty(), "Cannot locate the user preset folder");
    return base + L"\\The Sims 1 Catalog Curator";
}
inline Snapshot load(const std::wstring& directory = {}) {
    auto root = directory.empty() ? folder() : directory;
    DWORD rootAttributes = GetFileAttributesW(scfiles::extended(root).c_str());
    if (rootAttributes != INVALID_FILE_ATTRIBUTES)
        sc::require((rootAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                        !(rootAttributes & FILE_ATTRIBUTE_REPARSE_POINT),
                    "The user preset folder must be a regular folder");
    auto path = root + L"\\presets.ccp";
    DWORD attributes = GetFileAttributesW(scfiles::extended(path).c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES) {
        DWORD error = GetLastError();
        if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)
            return {};
        throw scfiles::Failure(scfiles::errorCode(L"Cannot read your custom presets", error));
    }
    sc::require(!(attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)),
                "The custom preset library must be a regular file");
    Snapshot result;
    result.exists = true;
    try {
        result.bytes = scbackup::read(path, 131072);
        result.presets = scpresets::deserialize(result.bytes);
    } catch (const std::exception&) {
        throw std::runtime_error("Your custom preset library could not be read. It has been left "
                                 "unchanged; starter presets remain available.");
    }
    return result;
}
inline Snapshot save(const Snapshot& expected,
                     const std::vector<scpresets::Preset>& presets,
                     const std::wstring& directory = {}) {
    auto bytes = scpresets::serialize(presets);
    auto root = directory.empty() ? folder() : directory;
    if (!CreateDirectoryW(scfiles::extended(root).c_str(), nullptr) &&
        GetLastError() != ERROR_ALREADY_EXISTS)
        throw scfiles::Failure(
            scfiles::errorCode(L"Cannot create your user preset folder", GetLastError()));
    sc::require(scbackup::directory(root), "The user preset folder must be a regular folder");
    std::unique_ptr<scbackup::Lock> lock;
    try {
        lock = std::make_unique<scbackup::Lock>(root);
    } catch (const std::exception&) {
        throw std::runtime_error("Custom presets are busy in another window; try again");
    }
    auto current = load(root);
    sc::require(
        current.exists == expected.exists && current.bytes == expected.bytes,
        "Custom presets changed in another window. Close and reopen Presets before saving.");
    auto path = root + L"\\presets.ccp";
    if (current.exists && current.bytes == bytes)
        return current;
    static unsigned serial = 0;
    auto temporary = path + L".curator-" + std::to_wstring(GetCurrentProcessId()) + L"-" +
                     std::to_wstring(GetTickCount64()) + L"-" + std::to_wstring(++serial) + L".tmp";
    bool made = false;
    try {
        scbackup::writeChecked(temporary, bytes);
        made = true;
        auto check = load(root);
        sc::require(check.exists == expected.exists && check.bytes == expected.bytes,
                    "Custom presets changed during saving; no replacement was made");
        if (!MoveFileExW(scfiles::extended(temporary).c_str(),
                         scfiles::extended(path).c_str(),
                         MOVEFILE_WRITE_THROUGH |
                             (expected.exists ? MOVEFILE_REPLACE_EXISTING : 0)))
            throw scfiles::Failure(
                scfiles::errorCode(L"Cannot save your custom presets", GetLastError()));
        made = false;
    } catch (...) {
        if (made)
            DeleteFileW(scfiles::extended(temporary).c_str());
        throw std::runtime_error(
            "Your custom presets could not be saved. The object IFF has not been changed.");
    }
    Snapshot result;
    result.exists = true;
    result.bytes = std::move(bytes);
    result.presets = presets;
    return result;
}
} // namespace scpresetstore
