/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include "win_ui.hpp"
#include "backup_management_windows.hpp"
#include "file_organization.hpp"
namespace scorganizewin {
using namespace scui;
inline std::wstring folderPath(const std::wstring& input) {
    sc::require(input.size() >= 3 && input.size() < 29000 &&
                    input.find(L'\0') == std::wstring::npos,
                "Choose a local folder");
    std::vector<wchar_t> b(32768);
    DWORD n = GetFullPathNameW(input.c_str(), DWORD(b.size()), b.data(), nullptr);
    sc::require(n && n < b.size(), "Cannot resolve the folder path");
    std::wstring p(b.data(), n);
    while (p.size() > 3 && p.back() == L'\\')
        p.pop_back();
    sc::require(p.size() >= 3 && p[1] == L':' && p[2] == L'\\' &&
                    p.find(L':', 2) == std::wstring::npos,
                "Choose a folder on a local drive");
    return p;
}
inline std::wstring join(const std::wstring& folder, const std::wstring& name) {
    return folder + (folder.back() == L'\\' ? L"" : L"\\") + name;
}
inline scorganize::Review review(scfiles::LockedIff& source, const std::wstring& folder) {
    auto target = join(folderPath(folder), scfiles::basename(source.path()));
    sc::require(_wcsicmp(target.c_str(), source.path().c_str()) != 0,
                "The file is already in that folder");
    sc::require(scfiles::missing(target),
                "A file with that name already exists in the destination. Choose another folder.");
    source.ensureSame();
    return {source.path(), target, scmanagewin::snapshot(source)};
}
struct Backend {
    const scorganize::Review& review;
    std::wstring vault, backupPath;
    scfiles::LockedIff& file;
    Backend(const scorganize::Review& r, scfiles::LockedIff& f, std::wstring v)
        : review(r), vault(std::move(v)), file(f) {
    }
    scmanage::Snapshot source() {
        file.ensureSame();
        return scmanagewin::snapshot(file.path());
    }
    bool destinationMissing() {
        return scfiles::missing(review.destination);
    }
    void backup(const sc::Bytes& bytes) {
        scwrite::parse(bytes);
        backupPath = scbackup::store(vault, review.source, bytes);
    }
    void move() {
        if (!MoveFileExW(scfiles::extended(review.source).c_str(),
                         scfiles::extended(review.destination).c_str(),
                         MOVEFILE_COPY_ALLOWED | MOVEFILE_WRITE_THROUGH))
            throw scfiles::Failure(
                scfiles::errorCode(L"Windows could not complete this move. Review both folders "
                                   L"before retrying; a recovery backup is available",
                                   GetLastError()));
    }
    sc::Bytes destinationBytes() {
        scfiles::LockedIff target(review.destination);
        return target.bytes();
    }
    bool sourceMissing() {
        return scfiles::missing(review.source);
    }
};
inline std::wstring
move(const scorganize::Review& review, scfiles::LockedIff& file, const std::wstring& vault = {}) {
    sc::require(review.source == file.path() &&
                    scfiles::normalize(review.destination) == review.destination &&
                    scfiles::basename(review.destination) == scfiles::basename(review.source),
                "Review a move that preserves the original filename");
    scfiles::DirectoryGuard sourceDirectory(scfiles::parentDirectory(review.source)),
        destinationDirectory(scfiles::parentDirectory(review.destination));
    auto folder = vault.empty() ? scbackup::root() : vault;
    sc::require(scbackup::directory(folder), "The recovery backup folder is unavailable");
    scbackup::Lock lock(folder);
    Backend backend(review, file, folder);
    try {
        scorganize::move(review, backend);
    } catch (const std::exception& e) {
        auto f = dynamic_cast<const scfiles::Failure*>(&e);
        auto message = f ? f->message : wide(e.what());
        message += L"\n\nSource: " + review.source + L"\nDestination: " + review.destination;
        if (!backend.backupPath.empty())
            message += L"\nRecovery backup: " + backend.backupPath;
        throw scfiles::Failure(message);
    }
    try {
        scbackup::cleanup(folder, backend.backupPath);
    } catch (const std::exception&) {
    }
    return backend.backupPath;
}
inline std::wstring createFolder(const std::wstring& parent, const std::wstring& name) {
    sc::require(sccontent::folderName(name),
                "Enter a folder name without slashes, reserved Windows names, trailing spaces/dots "
                "or special characters");
    auto path = folderPath(parent);
    scfiles::DirectoryGuard locked(path);
    auto target = join(path, name);
    if (!CreateDirectoryW(scfiles::extended(target).c_str(), nullptr))
        throw scfiles::Failure(scfiles::errorCode(
            L"Cannot create that folder. Existing folders are not replaced", GetLastError()));
    sc::require(scbackup::directory(target), "The new folder could not be verified");
    return target;
}
struct NameState {
    HWND hwnd = nullptr, caption = nullptr, input = nullptr;
    std::wstring value;
    bool accepted = false;
};
inline LRESULT CALLBACK nameProcedure(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto s = (NameState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (msg == WM_NCCREATE) {
        s = (NameState*)((CREATESTRUCTW*)lp)->lpCreateParams;
        s->hwnd = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)s);
    }
    if (!s)
        return DefWindowProcW(hwnd, msg, wp, lp);
    try {
        if (msg == WM_CREATE) {
            s->caption = label(hwnd, L"New folder name");
            s->input = edit(hwnd, 101);
            limit(s->input, 200);
            button(hwnd, L"Create", IDOK, BS_DEFPUSHBUTTON);
            button(hwnd, L"Cancel", IDCANCEL);
            layoutNameDialog(s->caption, s->input);
            return 0;
        }
        if (msg == WM_SIZE) {
            layoutNameDialog(s->caption, s->input);
            return 0;
        }
        if (msg == WM_COMMAND) {
            if (LOWORD(wp) == IDOK) {
                auto n = text(s->input);
                sc::require(sccontent::folderName(n),
                            "Enter a valid Windows folder name of up to 200 characters");
                s->value = n;
                s->accepted = true;
                DestroyWindow(hwnd);
                return 0;
            }
            if (LOWORD(wp) == IDCANCEL) {
                DestroyWindow(hwnd);
                return 0;
            }
        }
        if (msg == WM_CLOSE) {
            DestroyWindow(hwnd);
            return 0;
        }
    } catch (const std::exception& e) {
        error(hwnd, e);
        if (msg == WM_CREATE)
            return -1;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
inline bool folderName(HWND owner, std::wstring& out) {
    NameState s;
    WNDCLASSEXW c{};
    c.cbSize = sizeof(c);
    c.lpfnWndProc = scui::dpiWindowProcedure<nameProcedure>;
    c.hInstance = instance;
    c.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    c.lpszClassName = L"CatalogCuratorNewFolder13";
    sc::require(RegisterClassExW(&c) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS,
                "Cannot create the folder-name dialog");
    auto r = windowPlacement(owner, 488, 164);
    HWND window = CreateWindowExW(WS_EX_CONTROLPARENT,
                                  c.lpszClassName,
                                  L"Create a folder in the selected folder",
                                  WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
                                  r.left,
                                  r.top,
                                  r.right - r.left,
                                  r.bottom - r.top,
                                  owner,
                                  nullptr,
                                  instance,
                                  &s);
    sc::require(IsWindow(window), "Cannot open the folder-name dialog");
    EnableWindow(owner, FALSE);
    ShowWindow(window, SW_SHOW);
    SetFocus(s.input);
    MSG m{};
    while (IsWindow(window)) {
        int n = GetMessageW(&m, nullptr, 0, 0);
        if (n <= 0) {
            DestroyWindow(window);
            if (!n)
                PostQuitMessage(int(m.wParam));
            break;
        }
        if (!((m.hwnd == window || IsChild(window, m.hwnd)) && IsDialogMessageW(window, &m))) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    if (IsWindow(owner)) {
        EnableWindow(owner, TRUE);
        SetForegroundWindow(owner);
    }
    if (s.accepted)
        out = s.value;
    return s.accepted;
}
} // namespace scorganizewin
