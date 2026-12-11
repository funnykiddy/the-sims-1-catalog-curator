/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include "content_inventory_windows.hpp"
#include "report_export_windows.hpp"

namespace scinventoryui {
using namespace scui;
enum {
    Choose = 8201,
    Objects,
    Walls,
    Floors,
    Skins,
    Subfolders,
    Archives,
    Scan,
    Stop,
    Save,
    Close = IDCANCEL
};
struct State {
    HWND hwnd = nullptr, folder = nullptr, summary = nullptr, details = nullptr;
    std::wstring root;
    std::unique_ptr<scinventory::Scan> scan;
    bool busy = false, action = false;
};
inline scinventory::Options options(HWND hwnd) {
    scinventory::Options result;
    for (int i = Objects; i <= Skins; ++i)
        result.include[size_t(i - Objects)] = IsDlgButtonChecked(hwnd, i) == BST_CHECKED;
    result.recursive = IsDlgButtonChecked(hwnd, Subfolders) == BST_CHECKED;
    result.archives = IsDlgButtonChecked(hwnd, Archives) == BST_CHECKED;
    return result;
}
inline void actions(const State& s) {
    for (int i = Choose; i <= Archives; ++i)
        EnableWindow(GetDlgItem(s.hwnd, i), !s.busy);
    auto selected = options(s.hwnd).include;
    EnableWindow(GetDlgItem(s.hwnd, Scan),
                 !s.busy && !s.root.empty() && std::count(selected.begin(), selected.end(), true));
    EnableWindow(GetDlgItem(s.hwnd, Stop), s.busy);
    EnableWindow(GetDlgItem(s.hwnd, Save), s.scan && !s.busy);
}
inline void display(const State& s) {
    if (!s.scan) {
        SetWindowTextW(s.summary, L"Choose a game installation folder, then click Scan.");
        SetWindowTextW(s.details, L"");
        return;
    }
    const auto& report = s.scan->report;
    auto summary = s.busy ? std::string("Scanning") : report.status();
    summary += "  |  " + std::to_string(report.rows) + " rows  |  " +
               std::to_string(report.candidates) + " files found";
    SetWindowTextW(s.summary, wide(summary).c_str());
    if (s.busy)
        return;
    std::string details;
    for (size_t i = 0; i < report.counts.size(); ++i)
        if (report.options.include[i])
            details += std::string(scinventory::kinds[i]) +
                       " rows: " + std::to_string(report.counts[i]) + "\r\n";
    details += "FAR archives read: " + std::to_string(report.archives) + "\r\n";
    if (!report.stopReason.empty())
        details += "\r\n" + report.stopReason + "\r\n";
    details += "\r\nWarnings: " + std::to_string(report.warnings) + "\r\n";
    if (report.warnings > 25)
        details += "Showing the first 25. See the CSV for more details.\r\n";
    details += report.warningPreview;
    SetWindowTextW(s.details, wide(details).c_str());
}
inline void finish(State& s, const std::string& reason = {}) {
    KillTimer(s.hwnd, 1);
    s.scan->finish(reason);
    s.busy = false;
    display(s);
    actions(s);
    SetFocus(GetDlgItem(s.hwnd, Save));
}
inline void layout(const State& s) {
    auto size = client(s.hwnd);
    place(s.folder, 12, 12, size.cx - 166, 28);
    place(GetDlgItem(s.hwnd, Choose), size.cx - 144, 12, 132, 28);
    for (int i = Objects; i <= Skins; ++i)
        place(GetDlgItem(s.hwnd, i), 12 + (i - Objects) * 104, 48, 100, 24);
    place(GetDlgItem(s.hwnd, Subfolders), 12, 78, 166, 24);
    place(GetDlgItem(s.hwnd, Archives), 182, 78, 192, 24);
    place(s.summary, 12, 113, size.cx - 24, 24);
    place(s.details, 12, 139, size.cx - 24, size.cy - 194);
    place(GetDlgItem(s.hwnd, Scan), 12, size.cy - 42, 84, 30);
    place(GetDlgItem(s.hwnd, Stop), 104, size.cy - 42, 96, 30);
    place(GetDlgItem(s.hwnd, Save), size.cx - 224, size.cy - 42, 116, 30);
    place(GetDlgItem(s.hwnd, Close), size.cx - 100, size.cy - 42, 88, 30);
}
inline void create(State& s) {
    auto hwnd = s.hwnd;
    s.folder = edit(hwnd, 0, ES_READONLY);
    SetWindowTextW(s.folder, s.root.c_str());
    button(hwnd, L"Choose folder…", Choose);
    const wchar_t* names[] = {
        L"Objects", L"Walls", L"Floors", L"Skins", L"Include subfolders", L"Include FAR archives"};
    for (int i = Objects; i <= Archives; ++i) {
        auto control = button(hwnd, names[i - Objects], i, BS_AUTOCHECKBOX);
        SendMessageW(control, BM_SETCHECK, BST_CHECKED, 0);
    }
    s.summary = label(hwnd, L"");
    s.details = control(hwnd,
                        L"EDIT",
                        L"",
                        0,
                        WS_TABSTOP | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
                        WS_EX_CLIENTEDGE);
    button(hwnd, L"Scan", Scan);
    button(hwnd, L"Stop scan", Stop);
    button(hwnd, L"Save CSV…", Save);
    button(hwnd, L"Close", Close);
    layout(s);
    display(s);
    actions(s);
}
inline void command(State& s, int id) {
    if (id == Close) {
        DestroyWindow(s.hwnd);
        return;
    }
    if (s.busy) {
        if (id == Stop)
            finish(s, "Scan stopped. This report contains the rows read so far.");
        return;
    }
    if (id == Choose) {
        auto root = chooseFolder(s.hwnd, L"Choose the game installation or content folder");
        if (root.empty())
            return;
        s.root = std::move(root);
        SetWindowTextW(s.folder, s.root.c_str());
        s.scan.reset();
    } else if (id >= Objects && id <= Archives) {
        s.scan.reset();
    } else if (id == Scan && IsWindowEnabled(GetDlgItem(s.hwnd, Scan))) {
        scidwin::scope(s.root);
        auto scan = std::make_unique<scinventory::Scan>(s.root, options(s.hwnd));
        sc::require(SetTimer(s.hwnd, 1, 25, nullptr), "Cannot start the content inventory scan");
        s.scan = std::move(scan);
        s.busy = true;
        SetWindowTextW(s.details, L"");
    } else if (id == Save && s.scan) {
        scReport::save(s.hwnd,
                       s.scan->report.csv(),
                       true,
                       L"Sims-content-inventory.csv",
                       L"Save content inventory");
        return;
    }
    display(s);
    actions(s);
    if (s.busy)
        SetFocus(GetDlgItem(s.hwnd, Stop));
}
inline LRESULT CALLBACK procedure(HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
    auto s = reinterpret_cast<State*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        s = static_cast<State*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        s->hwnd = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(s));
    }
    if (!s)
        return DefWindowProcW(hwnd, message, wp, lp);
    try {
        switch (message) {
        case WM_CREATE:
            create(*s);
            return 0;
        case WM_SIZE:
            if (s->details)
                layout(*s);
            return 0;
        case WM_GETMINMAXINFO:
            reinterpret_cast<MINMAXINFO*>(lp)->ptMinTrackSize = {scale(hwnd, 500),
                                                                 scale(hwnd, 340)};
            return 0;
        case WM_COMMAND:
            if (!s->action && HIWORD(wp) == BN_CLICKED) {
                s->action = true;
                command(*s, LOWORD(wp));
                s->action = false;
            }
            return 0;
        case WM_TIMER:
            if (wp == 1 && s->busy && !s->action) {
                auto start = GetTickCount64();
                for (int i = 0; s->scan->active() && i < 32 && GetTickCount64() - start < 10; ++i)
                    s->scan->step();
                if (s->scan->active())
                    display(*s);
                else
                    finish(*s);
            }
            return 0;
        case WM_CLOSE:
            if (!s->action)
                DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            KillTimer(hwnd, 1);
            s->scan.reset();
            return 0;
        }
    } catch (const std::exception& e) {
        s->action = false;
        if (s->busy)
            finish(*s, "The scan could not continue.");
        error(hwnd, e);
        if (message == WM_CREATE)
            return -1;
    }
    return DefWindowProcW(hwnd, message, wp, lp);
}
inline void show(HWND owner, const std::wstring& initial) {
    State s;
    s.root = initial;
    WNDCLASSEXW cls{};
    cls.cbSize = sizeof(cls);
    cls.lpfnWndProc = dpiWindowProcedure<procedure>;
    cls.hInstance = instance;
    cls.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    cls.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    cls.lpszClassName = L"CatalogCuratorContentInventory";
    sc::require(RegisterClassExW(&cls) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS,
                "Cannot create the content inventory dialog");
    auto r = windowPlacement(owner, 600, 420);
    auto hwnd = CreateWindowExW(WS_EX_CONTROLPARENT,
                                cls.lpszClassName,
                                L"Export Content Inventory",
                                WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                r.left,
                                r.top,
                                r.right - r.left,
                                r.bottom - r.top,
                                owner,
                                nullptr,
                                instance,
                                &s);
    sc::require(hwnd, "Cannot open the content inventory dialog");
    EnableWindow(owner, FALSE);
    ShowWindow(hwnd, SW_SHOW);
    SetFocus(GetDlgItem(hwnd, initial.empty() ? Choose : Scan));
    MSG message{};
    while (IsWindow(hwnd)) {
        int result = GetMessageW(&message, nullptr, 0, 0);
        if (result <= 0) {
            DestroyWindow(hwnd);
            if (!result)
                PostQuitMessage(int(message.wParam));
            break;
        }
        bool local = message.hwnd == hwnd || IsChild(hwnd, message.hwnd);
        if (!local || !IsDialogMessageW(hwnd, &message)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    if (IsWindow(owner)) {
        EnableWindow(owner, TRUE);
        SetForegroundWindow(owner);
    }
}
} // namespace scinventoryui
