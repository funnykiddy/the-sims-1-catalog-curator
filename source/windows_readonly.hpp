/* SPDX-License-Identifier: MPL-2.0
 * Change only a regular IFF's read-only attribute, through an open handle.
 */
#pragma once
#include "windows_file_actions.hpp"
#include "readonly_policy.hpp"

namespace scattrwin {
static_assert(FILE_ATTRIBUTE_READONLY == scattrs::readOnly &&
                  FILE_ATTRIBUTE_NORMAL == scattrs::normal,
              "Windows attribute definitions changed");
inline FILE_BASIC_INFO inspect(HANDLE file) {
    FILE_BASIC_INFO info{};
    if (!GetFileInformationByHandleEx(file, FileBasicInfo, &info, sizeof(info)))
        throw scfiles::Failure(
            scfiles::errorCode(L"Cannot inspect the file attributes", GetLastError()));
    sc::require(!(info.FileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT |
                                         FILE_ATTRIBUTE_DEVICE)),
                "Attribute changes require a regular content file; folders and links are skipped");
    return info;
}
inline scattrs::Outcome apply(const std::wstring& input, bool readOnly) {
    try {
        auto path = scfiles::normalize(input);
        scfiles::DirectoryGuard folder(scfiles::parentDirectory(path));
        {
            // Files already in the requested state need no write access.
            scfiles::Handle query(
                CreateFileW(scfiles::extended(path).c_str(),
                            FILE_READ_ATTRIBUTES,
                            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                            nullptr,
                            OPEN_EXISTING,
                            FILE_FLAG_OPEN_REPARSE_POINT,
                            nullptr));
            if (query.value == INVALID_HANDLE_VALUE)
                throw scfiles::Failure(
                    scfiles::errorCode(L"Cannot open the file attributes", GetLastError()));
            auto current = inspect(query.value);
            if (scattrs::isReadOnly(current.FileAttributes) == readOnly)
                return {scattrs::Status::Unchanged, {}};
        }
        // Deny rename/replacement while this exact file handle is updated.
        // FILE_WRITE_ATTRIBUTES changes metadata; no data-write access is used.
        scfiles::Handle target(CreateFileW(scfiles::extended(path).c_str(),
                                           FILE_READ_ATTRIBUTES | FILE_WRITE_ATTRIBUTES,
                                           FILE_SHARE_READ | FILE_SHARE_WRITE,
                                           nullptr,
                                           OPEN_EXISTING,
                                           FILE_FLAG_OPEN_REPARSE_POINT,
                                           nullptr));
        if (target.value == INVALID_HANDLE_VALUE)
            throw scfiles::Failure(scfiles::errorCode(
                L"Cannot obtain permission to change the file attributes", GetLastError()));
        auto before = inspect(target.value);
        if (scattrs::isReadOnly(before.FileAttributes) == readOnly)
            return {scattrs::Status::Unchanged, {}};
        FILE_BASIC_INFO update{};
        update.FileAttributes = scattrs::desired(before.FileAttributes, readOnly);
        if (!SetFileInformationByHandle(target.value, FileBasicInfo, &update, sizeof(update)))
            throw scfiles::Failure(scfiles::errorCode(
                L"Windows could not change the read-only attribute", GetLastError()));
        auto after = inspect(target.value);
        sc::require(scattrs::isReadOnly(after.FileAttributes) == readOnly,
                    "The read-only change could not be verified; the flag may have changed");
        sc::require(
            (before.FileAttributes & ~(FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_NORMAL)) ==
                (after.FileAttributes & ~(FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_NORMAL)),
            "Other attributes changed during verification; inspect this file before retrying");
        return {scattrs::Status::Changed, {}};
    } catch (const scfiles::Failure& e) {
        return {scattrs::Status::Failed, e.message};
    } catch (const std::exception& e) {
        return {scattrs::Status::Failed, std::wstring(e.what(), e.what() + strlen(e.what()))};
    }
}
} // namespace scattrwin
