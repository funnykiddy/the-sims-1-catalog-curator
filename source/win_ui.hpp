/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <memory>
#include "windows_file_actions.hpp"
#include "catalog.hpp"
#include "layout.hpp"

namespace scui {
// Process UI resources, initialized before any application window is created.
// They are UI-thread-only services; per-window selection/model state belongs
// to app::State or the popup's own State, not these ambient resource handles.
inline HINSTANCE instance = nullptr;
inline HFONT font = nullptr;
inline HWND mainWindow = nullptr;
inline HFONT createFont(UINT dpi) {
    return CreateFontW(-MulDiv(9, int(dpi), 72),
                       0,
                       0,
                       0,
                       FW_NORMAL,
                       FALSE,
                       FALSE,
                       FALSE,
                       DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS,
                       CLEARTYPE_QUALITY,
                       DEFAULT_PITCH,
                       L"Segoe UI");
}
inline HFONT fontForDpi(UINT dpi) noexcept {
    if (font && dpi == GetDpiForSystem())
        return font;
    try {
        // Keep every assigned font alive while any window may still use it.
        struct Fonts {
            std::map<UINT, HFONT> values;
            ~Fonts() {
                for (auto [dpi, handle] : values) {
                    if (handle)
                        DeleteObject(handle);
                }
            }
        };
        static Fonts fonts;
        auto [entry, inserted] = fonts.values.try_emplace(dpi, nullptr);
        if (inserted)
            entry->second = createFont(dpi);
        if (entry->second)
            return entry->second;
    } catch (const std::exception&) {
    }
    return font ? font : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
}
inline UINT windowDpi(HWND hwnd) noexcept {
    UINT dpi = GetDpiForWindow(hwnd);
    return dpi ? dpi : GetDpiForSystem();
}
inline HFONT windowFont(HWND hwnd) noexcept {
    return fontForDpi(windowDpi(hwnd));
}
inline BOOL CALLBACK applyChildFont(HWND child, LPARAM font) {
    SendMessageW(child, WM_SETFONT, WPARAM(font), FALSE);
    return TRUE;
}
template <WNDPROC Procedure>
inline LRESULT CALLBACK dpiWindowProcedure(HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
    if (message != WM_DPICHANGED || !lp)
        return Procedure(hwnd, message, wp, lp);

    auto bounds = *reinterpret_cast<const RECT*>(lp);
    RECT before{}, after{};
    GetClientRect(hwnd, &before);
    SetWindowPos(hwnd,
                 nullptr,
                 bounds.left,
                 bounds.top,
                 bounds.right - bounds.left,
                 bounds.bottom - bounds.top,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    EnumChildWindows(hwnd, applyChildFont, LPARAM(fontForDpi(HIWORD(wp))));
    GetClientRect(hwnd, &after);
    // Moving to the new monitor can leave the client dimensions unchanged.
    // Ask the existing size handler to lay out at the new scale in that case.
    if (!IsIconic(hwnd) && before.right == after.right && before.bottom == after.bottom)
        SendMessageW(hwnd,
                     WM_SIZE,
                     IsZoomed(hwnd) ? SIZE_MAXIMIZED : SIZE_RESTORED,
                     MAKELPARAM(after.right, after.bottom));
    RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
    return 0;
}
inline std::wstring wide(const std::string& s, UINT cp = CP_UTF8) {
    if (s.empty())
        return L"";
    int n = MultiByteToWideChar(cp, 0, s.data(), int(s.size()), nullptr, 0);
    sc::require(n > 0, "Text cannot be decoded");
    std::wstring value(n, L'\0');
    MultiByteToWideChar(cp, 0, s.data(), int(s.size()), value.data(), n);
    return value;
}
inline std::string narrow(const std::wstring& s, UINT cp = CP_UTF8) {
    if (s.empty())
        return {};
    BOOL substituted = FALSE;
    bool utf = cp == CP_UTF8;
    int n = WideCharToMultiByte(cp,
                                utf ? WC_ERR_INVALID_CHARS : WC_NO_BEST_FIT_CHARS,
                                s.data(),
                                int(s.size()),
                                nullptr,
                                0,
                                nullptr,
                                utf ? nullptr : &substituted);
    sc::require(n > 0 && !substituted,
                "This language's game encoding cannot represent some of the entered characters");
    std::string value(n, '\0');
    substituted = FALSE;
    sc::require(WideCharToMultiByte(cp,
                                    utf ? WC_ERR_INVALID_CHARS : WC_NO_BEST_FIT_CHARS,
                                    s.data(),
                                    int(s.size()),
                                    value.data(),
                                    n,
                                    nullptr,
                                    utf ? nullptr : &substituted) == n &&
                    !substituted,
                "Text encoding failed");
    return value;
}
inline UINT codepage(int16_t format, uint8_t language) {
    if (format == -1)
        return CP_UTF8;
    switch (language) {
    case 12:
        return 1255;
    case 13:
        return 1251;
    case 15:
        return 932;
    case 16:
        return 1250;
    case 17:
        return 936;
    case 18:
        return 950;
    case 19:
        return 874;
    case 20:
        return 949;
    default:
        return 1252;
    }
}
inline std::wstring languageName(uint8_t language) {
    const wchar_t* names[] = {L"Default",
                              L"English (US)",
                              L"English (UK)",
                              L"French",
                              L"German",
                              L"Italian",
                              L"Spanish",
                              L"Dutch",
                              L"Danish",
                              L"Swedish",
                              L"Norwegian",
                              L"Finnish",
                              L"Hebrew",
                              L"Russian",
                              L"Portuguese",
                              L"Japanese",
                              L"Polish",
                              L"Chinese (simplified)",
                              L"Chinese (traditional)",
                              L"Thai",
                              L"Korean"};
    return language <= 20 ? names[language] : L"Language " + std::to_wstring(language);
}
inline std::wstring text(HWND c) {
    int n = GetWindowTextLengthW(c);
    std::wstring result(size_t(n) + 1, L'\0');
    GetWindowTextW(c, result.data(), n + 1);
    result.resize(n);
    return result;
}
inline void error(HWND owner, const std::exception& e) {
    auto failure = dynamic_cast<const scfiles::Failure*>(&e);
    std::wstring message = failure ? failure->message : wide(e.what());
    MessageBoxW(owner, message.c_str(), L"The Sims 1 Catalog Curator", MB_OK | MB_ICONERROR);
}
inline int scale(HWND hwnd, int v) {
    return MulDiv(v, int(windowDpi(hwnd)), 96);
}
inline RECT windowPlacement(HWND owner, int width, int height) {
    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    RECT work{0, 0, 1280, 720}, parent{};
    GetWindowRect(owner, &parent);
    if (GetMonitorInfoW(MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST), &monitor))
        work = monitor.rcWork;
    int w = std::min(scale(owner, width), int(work.right - work.left) - 16),
        h = std::min(scale(owner, height), int(work.bottom - work.top) - 16);
    int x = std::max(int(work.left) + 8,
                     std::min(int(parent.left) + (int(parent.right - parent.left) - w) / 2,
                              int(work.right) - w - 8)),
        y = std::max(int(work.top) + 8,
                     std::min(int(parent.top) + (int(parent.bottom - parent.top) - h) / 2,
                              int(work.bottom) - h - 8));
    return {x, y, x + w, y + h};
}
inline void place(HWND c, int x, int y, int w, int h) {
    auto owner = GetParent(c);
    MoveWindow(c, scale(owner, x), scale(owner, y), scale(owner, w), scale(owner, h), TRUE);
}
inline void place(HWND c, sclayout::Rect r) {
    place(c, r.x, r.y, r.w, r.h);
}
inline SIZE client(HWND hwnd) {
    RECT r;
    GetClientRect(hwnd, &r);
    UINT dpi = windowDpi(hwnd);
    return {MulDiv(r.right, 96, dpi), MulDiv(r.bottom, 96, dpi)};
}
inline void layoutNameDialog(HWND caption, HWND input) {
    if (!input)
        return;
    HWND owner = GetParent(input);
    int width = client(owner).cx;
    place(caption, 12, 12, width - 24, 20);
    place(input, 12, 38, width - 24, 27);
    place(GetDlgItem(owner, IDOK), width - 224, 82, 100, 28);
    place(GetDlgItem(owner, IDCANCEL), width - 112, 82, 100, 28);
}
inline HWND control(
    HWND owner, const wchar_t* cls, const wchar_t* title, int id, DWORD style = 0, DWORD ex = 0) {
    HWND c = CreateWindowExW(ex,
                             cls,
                             title,
                             WS_CHILD | WS_VISIBLE | style,
                             0,
                             0,
                             10,
                             10,
                             owner,
                             (HMENU)(uintptr_t)id,
                             instance,
                             nullptr);
    sc::require(c != nullptr, "Cannot create an application control");
    SendMessageW(c, WM_SETFONT, (WPARAM)windowFont(owner), TRUE);
    return c;
}
inline HWND label(HWND owner, const wchar_t* title, int id = 0) {
    return control(owner, L"STATIC", title, id, SS_NOPREFIX);
}
inline HWND button(HWND owner, const wchar_t* title, int id, DWORD style = BS_PUSHBUTTON) {
    return control(owner, L"BUTTON", title, id, WS_TABSTOP | style);
}
inline HWND edit(HWND owner, int id, DWORD style = 0) {
    return control(owner, L"EDIT", L"", id, WS_TABSTOP | ES_AUTOHSCROLL | style, WS_EX_CLIENTEDGE);
}
inline void limit(HWND c, unsigned n) {
    SendMessageW(c, EM_SETLIMITTEXT, n, 0);
}
inline std::wstring
chooseFolder(HWND owner,
             const wchar_t* title = L"Choose a folder containing Sims objects, walls or floors") {
    scfiles::ComPtr<IFileDialog> dialog;
    HRESULT hr = CoCreateInstance(CLSID_FileOpenDialog,
                                  nullptr,
                                  CLSCTX_INPROC_SERVER,
                                  IID_IFileDialog,
                                  reinterpret_cast<void**>(dialog.put()));
    sc::require(SUCCEEDED(hr), "Cannot open the folder picker");
    DWORD flags;
    dialog->GetOptions(&flags);
    dialog->SetOptions(flags | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
    dialog->SetTitle(title);
    hr = dialog->Show(owner);
    if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED))
        return {};
    sc::require(SUCCEEDED(hr), "The folder could not be selected");
    scfiles::ComPtr<IShellItem> item;
    sc::require(SUCCEEDED(dialog->GetResult(item.put())), "Cannot read the selected folder");
    PWSTR path = nullptr;
    hr = item->GetDisplayName(SIGDN_FILESYSPATH, &path);
    std::wstring result = path ? path : L"";
    CoTaskMemFree(path);
    sc::require(SUCCEEDED(hr), "Cannot read the selected folder path");
    return result;
}
inline std::wstring chooseFile(HWND owner,
                               bool save,
                               const wchar_t* filter,
                               const wchar_t* extension,
                               const std::wstring& suggestion = {}) {
    std::vector<wchar_t> path(32768);
    std::copy_n(suggestion.c_str(), std::min(suggestion.size(), path.size() - 1), path.data());
    OPENFILENAMEW o{};
    o.lStructSize = sizeof(o);
    o.hwndOwner = owner;
    o.lpstrFile = path.data();
    o.nMaxFile = DWORD(path.size());
    o.lpstrFilter = filter;
    o.lpstrDefExt = extension;
    o.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST |
              (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    if (!(save ? GetSaveFileNameW(&o) : GetOpenFileNameW(&o))) {
        sc::require(CommDlgExtendedError() == 0, "Windows could not open the file picker");
        return {};
    }
    return path.data();
}
inline sc::Bytes load(const std::wstring& path) {
    return scbackup::read(path);
}
inline bool extension(const std::wstring& name, const wchar_t* suffix) {
    size_t n = wcslen(suffix);
    return name.size() >= n && !_wcsicmp(name.c_str() + name.size() - n, suffix);
}
inline HBITMAP bitmap(const sc::Bytes& bmp) {
    sc::require(bmp.size() >= 54 && bmp[0] == 'B' && bmp[1] == 'M', "Invalid preview bitmap");
    sc::Reader info(bmp, 10);
    auto offset = info.u32();
    info.p = 18;
    int w = info.i32(), h = info.i32();
    sc::require(w > 0 && w <= 4096 && h > 0 && h <= 4096 && offset <= bmp.size(),
                "Invalid preview dimensions");
    info.p = 28;
    sc::require(info.u16() == 24, "Unsupported preview bitmap format");
    size_t stride = (size_t(w) * 3 + 3) & ~size_t(3);
    sc::require(size_t(h) * stride <= bmp.size() - offset, "Truncated preview bitmap");
    HDC dc = GetDC(nullptr);
    void* pixels = nullptr;
    HBITMAP handle = CreateDIBSection(
        dc, (const BITMAPINFO*)(bmp.data() + 14), DIB_RGB_COLORS, &pixels, nullptr, 0);
    ReleaseDC(nullptr, dc);
    sc::require(handle && pixels, "Cannot create preview image");
    memcpy(pixels, bmp.data() + offset, stride * h);
    return handle;
}
struct Preview {
    sc::Bytes bmp;
    std::wstring message = L"Select an object";
};
inline LRESULT CALLBACK previewProcedure(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT r;
        GetClientRect(hwnd, &r);
        FillRect(dc, &r, (HBRUSH)(COLOR_WINDOW + 1));
        auto data = (Preview*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
        if (data && !data->bmp.empty()) {
            const auto& b = data->bmp;
            int w = int(sc::Reader(b, 18).u32()), h = int(sc::Reader(b, 22).u32());
            double ratio =
                std::min(1.0, std::min(double(r.right - 8) / w, double(r.bottom - 8) / h));
            int dw = std::max(1, int(w * ratio)), dh = std::max(1, int(h * ratio));
            SetStretchBltMode(dc, HALFTONE);
            StretchDIBits(dc,
                          (r.right - dw) / 2,
                          (r.bottom - dh) / 2,
                          dw,
                          dh,
                          0,
                          0,
                          w,
                          h,
                          b.data() + 54,
                          (const BITMAPINFO*)(b.data() + 14),
                          DIB_RGB_COLORS,
                          SRCCOPY);
        } else if (data) {
            SelectObject(dc, windowFont(hwnd));
            SetBkMode(dc, TRANSPARENT);
            r.left += 8;
            r.right -= 8;
            r.top += 12;
            DrawTextW(dc, data->message.c_str(), -1, &r, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    if (msg == WM_ERASEBKGND)
        return 1;
    return DefWindowProcW(hwnd, msg, wp, lp);
}
inline LRESULT CALLBACK badgeProcedure(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT r;
        GetClientRect(hwnd, &r);
        unsigned pack = unsigned(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        const COLORREF colors[] = {RGB(85, 85, 85),
                                   RGB(190, 40, 110),
                                   RGB(140, 0, 160),
                                   RGB(175, 12, 12),
                                   RGB(242, 203, 61),
                                   RGB(40, 40, 180),
                                   RGB(0, 115, 130),
                                   RGB(191, 76, 0),
                                   RGB(20, 37, 75)};
        HBRUSH brush = CreateSolidBrush(colors[std::min(pack, 8u)]);
        FillRect(dc, &r, brush);
        DeleteObject(brush);
        SelectObject(dc, windowFont(hwnd));
        SetBkMode(dc, TRANSPARENT);
        constexpr unsigned vacation = 4;
        SetTextColor(dc, pack == vacation ? RGB(0, 0, 0) : RGB(255, 255, 255));
        r.left += 8;
        r.right -= 8;
        auto title = text(hwnd);
        DrawTextW(
            dc, title.c_str(), -1, &r, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
        EndPaint(hwnd, &ps);
        return 0;
    }
    if (msg == WM_ERASEBKGND)
        return 1;
    return DefWindowProcW(hwnd, msg, wp, lp);
}
inline void registerPreview() {
    WNDCLASSEXW c{};
    c.cbSize = sizeof(c);
    c.lpfnWndProc = previewProcedure;
    c.hInstance = instance;
    c.lpszClassName = L"CatalogCuratorPreview";
    c.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    sc::require(RegisterClassExW(&c) != 0, "Cannot create preview controls");
    c.lpfnWndProc = badgeProcedure;
    c.lpszClassName = L"CatalogCuratorBadge";
    sc::require(RegisterClassExW(&c) != 0, "Cannot create the expansion label");
}
inline HWND preview(HWND owner, int id, Preview* data) {
    auto c = control(owner, L"CatalogCuratorPreview", L"", id, WS_BORDER);
    SetWindowLongPtrW(c, GWLP_USERDATA, (LONG_PTR)data);
    return c;
}
} // namespace scui
