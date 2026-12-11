/* SPDX-License-Identifier: MPL-2.0
 * Report-only Save as. Verified temporary file; never accepts IFF destinations.
 */
#pragma once
#include "win_ui.hpp"
#include "object_ids_windows.hpp"
namespace scReport {
struct Review {
    std::wstring path;
    bool exists = false;
    BY_HANDLE_FILE_INFORMATION info{};
};
inline std::wstring normalize(const std::wstring& path, bool csv) {
    sc::require(!path.empty() && path.size() < 30000 && path.find(L'\0') == std::wstring::npos,
                "Invalid report filename");
    sc::require(scui::extension(path, csv ? L".csv" : L".txt"),
                csv ? "Use a .csv filename for this report"
                    : "Use a .txt filename for this report");
    std::vector<wchar_t> buffer(32768);
    DWORD n = GetFullPathNameW(path.c_str(), DWORD(buffer.size()), buffer.data(), nullptr);
    sc::require(n && n < buffer.size(), "Cannot resolve the report filename");
    std::wstring result(buffer.data(), n);
    sc::require(result.size() > 3 && result[1] == L':' && result[2] == L'\\' &&
                    result.find(L':', 2) == std::wstring::npos,
                "Choose a report location on a local drive");
    return result;
}
inline Review inspect(const std::wstring& path, bool csv) {
    Review r;
    r.path = normalize(path, csv);
    scfiles::Handle h(CreateFileW(scfiles::extended(r.path).c_str(),
                                  FILE_READ_ATTRIBUTES,
                                  FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                  nullptr,
                                  OPEN_EXISTING,
                                  FILE_FLAG_OPEN_REPARSE_POINT,
                                  nullptr));
    if (h.value == INVALID_HANDLE_VALUE) {
        DWORD code = GetLastError();
        if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND)
            return r;
        throw scfiles::Failure(scfiles::errorCode(L"Cannot inspect the report destination", code));
    }
    sc::require(GetFileInformationByHandle(h.value, &r.info) != 0,
                "Cannot inspect the report destination");
    sc::require(
        !(r.info.dwFileAttributes &
          (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_READONLY)),
        "Choose a writable regular report file, not a folder or link");
    r.exists = true;
    return r;
}
inline bool same(const Review& a, const Review& b) {
    return a.path == b.path && a.exists == b.exists &&
           (!a.exists ||
            (scidwin::same(a.info, b.info) && a.info.dwFileAttributes == b.info.dwFileAttributes));
}
inline void
write(const Review& review, const std::string& bytes, bool csv, bool confirmed = false) {
    sc::require(!bytes.empty() && bytes.size() <= 134217728, "Invalid report size");
    sc::require(!review.exists || confirmed, "Report replacement requires confirmation");
    sc::require(same(review, inspect(review.path, csv)),
                "The report destination changed; export again");
    static unsigned serial = 0;
    std::wstring temporary;
    bool created = false;
    try {
        for (unsigned attempt = 0; attempt < 100; attempt++) {
            temporary = review.path + L".curator-report-" + std::to_wstring(GetCurrentProcessId()) +
                        L"-" + std::to_wstring(GetTickCount64()) + L"-" +
                        std::to_wstring(++serial) + L".tmp";
            scfiles::Handle h(CreateFileW(scfiles::extended(temporary).c_str(),
                                          GENERIC_READ | GENERIC_WRITE,
                                          0,
                                          nullptr,
                                          CREATE_NEW,
                                          FILE_ATTRIBUTE_NORMAL,
                                          nullptr));
            if (h.value == INVALID_HANDLE_VALUE) {
                DWORD code = GetLastError();
                if (code == ERROR_FILE_EXISTS || code == ERROR_ALREADY_EXISTS)
                    continue;
                throw scfiles::Failure(scfiles::errorCode(L"Cannot create the report", code));
            }
            created = true;
            DWORD count = 0;
            sc::require(WriteFile(h.value, bytes.data(), DWORD(bytes.size()), &count, nullptr) &&
                            count == bytes.size() && FlushFileBuffers(h.value),
                        "Cannot finish the report; the destination was not replaced");
            LARGE_INTEGER zero{};
            sc::require(SetFilePointerEx(h.value, zero, nullptr, FILE_BEGIN) != 0,
                        "Cannot verify the report");
            uint8_t buffer[65536];
            size_t p = 0;
            while (p < bytes.size()) {
                DWORD wanted = DWORD(std::min(sizeof(buffer), bytes.size() - p));
                sc::require(ReadFile(h.value, buffer, wanted, &count, nullptr) && count == wanted &&
                                !memcmp(buffer, bytes.data() + p, wanted),
                            "Report byte verification failed; the destination was not replaced");
                p += wanted;
            }
            break;
        }
        sc::require(created, "Cannot create a unique temporary report");
        sc::require(same(review, inspect(review.path, csv)),
                    "The report destination changed during export; it was not replaced");
        if (!MoveFileExW(scfiles::extended(temporary).c_str(),
                         scfiles::extended(review.path).c_str(),
                         MOVEFILE_WRITE_THROUGH | (review.exists ? MOVEFILE_REPLACE_EXISTING : 0)))
            throw scfiles::Failure(scfiles::errorCode(L"Cannot commit the report", GetLastError()));
        created = false;
    } catch (...) {
        if (created)
            DeleteFileW(scfiles::extended(temporary).c_str());
        throw;
    }
}
inline bool save(HWND owner,
                 const std::string& bytes,
                 bool csv,
                 const wchar_t* name = nullptr,
                 const wchar_t* title = nullptr) {
    std::vector<wchar_t> path(32768);
    auto suggested = name ? name : csv ? L"Object-ID-inventory.csv" : L"Object-ID-inventory.txt";
    std::copy_n(suggested, std::min(wcslen(suggested), path.size() - 1), path.data());
    OPENFILENAMEW o{};
    o.lStructSize = sizeof(o);
    o.hwndOwner = owner;
    o.lpstrTitle = title ? title : L"Export complete object-ID inventory";
    o.lpstrFile = path.data();
    o.nMaxFile = DWORD(path.size());
    o.lpstrFilter = csv ? L"CSV report (*.csv)\0*.csv\0\0" : L"Text report (*.txt)\0*.txt\0\0";
    o.lpstrDefExt = csv ? L"csv" : L"txt";
    o.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST;
    BOOL picked = GetSaveFileNameW(&o);
    if (!IsWindow(owner))
        return false;
    if (!picked) {
        sc::require(CommDlgExtendedError() == 0, "Windows could not open the report save dialog");
        return false;
    }
    auto review = inspect(path.data(), csv);
    if (review.exists) {
        auto question = L"Replace this report file?\n\n" + review.path;
        int answer = MessageBoxW(owner,
                                 question.c_str(),
                                 title ? title : L"Export object-ID inventory",
                                 MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION);
        if (!IsWindow(owner) || answer != IDYES)
            return false;
    }
    write(review, bytes, csv, review.exists);
    return true;
}
} // namespace scReport
