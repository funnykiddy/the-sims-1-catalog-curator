/* SPDX-License-Identifier: MPL-2.0
 * Image-only Save as and verified temporary-file commit. No backup-vault writes.
 */
#pragma once
#include <windows.h>
#include <commdlg.h>
#include "image_export.hpp"
#include "windows_file_actions.hpp"

namespace scexportwin {
struct Review {
    std::wstring path;
    bool exists = false;
    BY_HANDLE_FILE_INFORMATION info{};
};
inline std::wstring normalize(const std::wstring& path) {
    auto selected = scimageexport::destination(path, scimageexport::Format::Png);
    sc::require(selected.path == path, "The image path must include its extension");
    std::vector<wchar_t> buffer(32768);
    DWORD count = GetFullPathNameW(path.c_str(), DWORD(buffer.size()), buffer.data(), nullptr);
    sc::require(count && count < buffer.size(), "Cannot resolve the image filename");
    std::wstring result(buffer.data(), count);
    sc::require(result.size() > 3 && result.size() < 30000 && result[1] == L':' &&
                    result[2] == L'\\' && result.find(L':', 2) == std::wstring::npos,
                "Choose an image location on a local drive");
    return result;
}
inline Review inspect(const std::wstring& path) {
    Review review;
    review.path = normalize(path);
    scfiles::Handle file(CreateFileW(scfiles::extended(review.path).c_str(),
                                     FILE_READ_ATTRIBUTES,
                                     FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                     nullptr,
                                     OPEN_EXISTING,
                                     FILE_FLAG_OPEN_REPARSE_POINT,
                                     nullptr));
    if (file.value == INVALID_HANDLE_VALUE) {
        DWORD error = GetLastError();
        if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)
            return review;
        throw scfiles::Failure(scfiles::errorCode(L"Cannot inspect the image destination", error));
    }
    sc::require(GetFileInformationByHandle(file.value, &review.info) != 0,
                "Cannot inspect the image destination");
    sc::require(
        !(review.info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)),
        "Choose a regular image file, not a folder or link");
    sc::require(!(review.info.dwFileAttributes & FILE_ATTRIBUTE_READONLY),
                "The existing image is read-only. Choose another filename or make that image "
                "writable first.");
    review.exists = true;
    return review;
}
inline bool same(const Review& old, const Review& now) {
    if (old.exists != now.exists || old.path != now.path)
        return false;
    if (!old.exists)
        return true;
    const auto &a = old.info, &b = now.info;
    return a.dwVolumeSerialNumber == b.dwVolumeSerialNumber &&
           a.nFileIndexHigh == b.nFileIndexHigh && a.nFileIndexLow == b.nFileIndexLow &&
           a.nFileSizeHigh == b.nFileSizeHigh && a.nFileSizeLow == b.nFileSizeLow &&
           a.dwFileAttributes == b.dwFileAttributes &&
           CompareFileTime(&a.ftLastWriteTime, &b.ftLastWriteTime) == 0;
}
inline void write(const Review& review, const sc::Bytes& bytes, bool overwriteConfirmed = false) {
    sc::require(!bytes.empty() && bytes.size() <= 134217728, "Invalid exported image size");
    sc::require(!review.exists || overwriteConfirmed,
                "Replacing an existing image requires confirmation");
    sc::require(same(review, inspect(review.path)),
                "The image destination changed. Choose Export image again.");
    static unsigned serial = 0;
    std::wstring temporary;
    bool created = false;
    try {
        for (unsigned attempt = 0; attempt < 100; attempt++) {
            temporary = review.path + L".simcat-export-" + std::to_wstring(GetCurrentProcessId()) +
                        L"-" + std::to_wstring(GetTickCount64()) + L"-" +
                        std::to_wstring(++serial) + L".tmp";
            scfiles::Handle file(CreateFileW(scfiles::extended(temporary).c_str(),
                                             GENERIC_READ | GENERIC_WRITE,
                                             0,
                                             nullptr,
                                             CREATE_NEW,
                                             FILE_ATTRIBUTE_NORMAL,
                                             nullptr));
            if (file.value == INVALID_HANDLE_VALUE) {
                DWORD error = GetLastError();
                if (error == ERROR_FILE_EXISTS || error == ERROR_ALREADY_EXISTS)
                    continue;
                throw scfiles::Failure(
                    scfiles::errorCode(L"Cannot create the exported image", error));
            }
            created = true;
            DWORD count = 0;
            sc::require(WriteFile(file.value, bytes.data(), DWORD(bytes.size()), &count, nullptr) &&
                            count == bytes.size() && FlushFileBuffers(file.value),
                        "The image could not be fully written; the destination was not replaced");
            LARGE_INTEGER zero{};
            sc::require(SetFilePointerEx(file.value, zero, nullptr, FILE_BEGIN) != 0,
                        "Cannot verify the exported image");
            uint8_t buffer[65536];
            size_t position = 0;
            while (position < bytes.size()) {
                DWORD wanted = DWORD(std::min(sizeof(buffer), bytes.size() - position));
                sc::require(
                    ReadFile(file.value, buffer, wanted, &count, nullptr) && count == wanted &&
                        !memcmp(buffer, bytes.data() + position, wanted),
                    "Exported image byte verification failed; the destination was not replaced");
                position += wanted;
            }
            break;
        }
        sc::require(created, "Cannot create a unique temporary image");
        sc::require(same(review, inspect(review.path)),
                    "The image destination changed during export. It was not replaced.");
        BOOL result =
            MoveFileExW(scfiles::extended(temporary).c_str(),
                        scfiles::extended(review.path).c_str(),
                        MOVEFILE_WRITE_THROUGH | (review.exists ? MOVEFILE_REPLACE_EXISTING : 0));
        if (!result)
            throw scfiles::Failure(
                scfiles::errorCode(L"The exported image could not be committed", GetLastError()));
        created = false;
    } catch (...) {
        if (created)
            DeleteFileW(scfiles::extended(temporary).c_str());
        throw;
    }
}
inline bool save(HWND owner,
                 const sc::Image& image,
                 const std::wstring& suggestion,
                 const wchar_t* title = L"Export current object image") {
    std::vector<wchar_t> filename(32768);
    std::copy_n(
        suggestion.c_str(), std::min(suggestion.size(), filename.size() - 1), filename.data());
    OPENFILENAMEW picker{};
    picker.lStructSize = sizeof(picker);
    picker.hwndOwner = owner;
    picker.lpstrTitle = title;
    picker.lpstrFile = filename.data();
    picker.nMaxFile = DWORD(filename.size());
    picker.nFilterIndex = 1;
    picker.lpstrFilter =
        L"PNG image with transparency (*.png)\0*.png\0Windows bitmap (*.bmp)\0*.bmp\0\0";
    picker.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST;
    BOOL picked = GetSaveFileNameW(&picker);
    if (!IsWindow(owner))
        return false;
    if (!picked) {
        sc::require(CommDlgExtendedError() == 0, "Windows could not open the image save dialog");
        return false;
    }
    auto chosen = scimageexport::destination(filename.data(),
                                             picker.nFilterIndex == 2 ? scimageexport::Format::Bmp
                                                                      : scimageexport::Format::Png);
    auto review = inspect(chosen.path);
    if (review.exists) {
        auto question = L"Replace this image file?\n\n" + review.path;
        int answer = MessageBoxW(
            owner, question.c_str(), L"Export image", MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION);
        if (!IsWindow(owner) || answer != IDYES)
            return false;
    }
    auto encoded = scimageexport::encode(image, chosen.format);
    write(review, encoded, review.exists);
    return true;
}
} // namespace scexportwin
