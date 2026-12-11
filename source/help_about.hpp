/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include "win_ui.hpp"
#include "help_content.hpp"
namespace sccuratorassist {
using namespace scui;
inline HWND helpWindow = nullptr, aboutWindow = nullptr;
enum { Search = 6101, Topics, Body, Close };
struct State {
    HWND hwnd = nullptr, searchLabel = nullptr, search = nullptr, listLabel = nullptr,
         list = nullptr, title = nullptr, body = nullptr, close = nullptr;
    bool about = false, initial = true;
    std::vector<size_t> shown;
};
inline std::wstring lines(const char* source) {
    auto out = wide(source);
    std::wstring result;
    for (wchar_t c : out) {
        if (c == L'\n')
            result += L'\r';
        result += c;
    }
    return result;
}
inline void select(State* s) {
    int item = int(SendMessageW(s->list, LB_GETCURSEL, 0, 0));
    if (item < 0 || size_t(item) >= s->shown.size()) {
        SetWindowTextW(s->title, L"No matching features");
        SetWindowTextW(s->body,
                       L"Try a shorter search, or clear Find a feature to see every topic.");
        return;
    }
    const auto& topic = sccuratorhelp::topics[s->shown[size_t(item)]];
    SetWindowTextW(s->title, wide(topic.title).c_str());
    SetWindowTextW(s->body, lines(topic.text).c_str());
    SendMessageW(s->body, EM_SETSEL, 0, 0);
    SendMessageW(s->body, EM_SCROLLCARET, 0, 0);
}
inline void filter(State* s, const char* key = nullptr) {
    s->initial = true;
    s->shown = sccuratorhelp::matches(narrow(text(s->search)));
    SendMessageW(s->list, LB_RESETCONTENT, 0, 0);
    int selected = 0;
    for (size_t i = 0; i < s->shown.size(); i++) {
        const auto& topic = sccuratorhelp::topics[s->shown[i]];
        SendMessageW(s->list, LB_ADDSTRING, 0, (LPARAM)wide(topic.title).c_str());
        if (key && topic.key == std::string(key))
            selected = int(i);
    }
    if (!s->shown.empty())
        SendMessageW(s->list, LB_SETCURSEL, selected, 0);
    s->initial = false;
    select(s);
}
inline void layout(State* s) {
    auto size = client(s->hwnd);
    auto rectangles =
        s->about ? sclayout::about(size.cx, size.cy) : sclayout::help(size.cx, size.cy);
    HWND controls[] = {
        s->searchLabel, s->search, s->listLabel, s->list, s->title, s->body, s->close};
    for (size_t i = 0; i < rectangles.size(); i++)
        if (controls[i])
            place(controls[i], rectangles[i]);
}
inline LRESULT CALLBACK procedure(HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
    auto s = (State*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (message == WM_NCCREATE) {
        auto create = (CREATESTRUCTW*)lp;
        s = new (std::nothrow) State;
        if (!s)
            return FALSE;
        s->hwnd = hwnd;
        s->about = create->lpCreateParams != nullptr;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)s);
    }
    if (!s)
        return DefWindowProcW(hwnd, message, wp, lp);
    try {
        if (message == WM_CREATE) {
            if (!s->about) {
                s->searchLabel = label(hwnd, L"Find a feature");
                s->search = edit(hwnd, Search);
                limit(s->search, 128);
                s->listLabel = label(hwnd, L"Features");
                s->list = control(hwnd,
                                  L"LISTBOX",
                                  L"",
                                  Topics,
                                  WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT |
                                      LBS_DISABLENOSCROLL,
                                  WS_EX_CLIENTEDGE);
            }
            s->title = label(hwnd, s->about ? CURATOR_NAME_W : L"Getting started");
            s->body = control(hwnd,
                              L"EDIT",
                              L"",
                              Body,
                              WS_TABSTOP | ES_READONLY | ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL,
                              WS_EX_CLIENTEDGE);
            limit(s->body, 131072);
            s->close = button(hwnd, L"Close", Close, BS_DEFPUSHBUTTON);
            if (s->about)
                SetWindowTextW(s->body, sccuratorhelp::about().c_str());
            else
                filter(s);
            s->initial = false;
            layout(s);
            return 0;
        }
        if (message == WM_SIZE) {
            if (s->body)
                layout(s);
            return 0;
        }
        if (message == WM_GETMINMAXINFO) {
            auto m = (MINMAXINFO*)lp;
            m->ptMinTrackSize = {scale(hwnd, s->about ? 640 : 840), scale(hwnd, 560)};
            return 0;
        }
        if (message == WM_COMMAND) {
            int id = LOWORD(wp), event = HIWORD(wp);
            if (id == Close || id == IDCANCEL) {
                DestroyWindow(hwnd);
                return 0;
            }
            if (!s->about && !s->initial) {
                if (id == Search && event == EN_CHANGE)
                    filter(s);
                if (id == Topics && event == LBN_SELCHANGE)
                    select(s);
            }
            return 0;
        }
        if (message == WM_CLOSE) {
            DestroyWindow(hwnd);
            return 0;
        }
    } catch (const std::exception& e) {
        error(hwnd, e);
        if (message == WM_CREATE)
            return -1;
    }
    if (message == WM_NCDESTROY) {
        if (helpWindow == hwnd)
            helpWindow = nullptr;
        if (aboutWindow == hwnd)
            aboutWindow = nullptr;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        delete s;
        return DefWindowProcW(hwnd, message, wp, lp);
    }
    return DefWindowProcW(hwnd, message, wp, lp);
}
inline HWND show(HWND owner, bool about = false, const char* key = nullptr) {
    HWND& window = about ? aboutWindow : helpWindow;
    if (!IsWindow(window)) {
        WNDCLASSEXW c{};
        c.cbSize = sizeof(c);
        c.lpfnWndProc = scui::dpiWindowProcedure<procedure>;
        c.hInstance = instance;
        c.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        c.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        c.lpszClassName = L"CatalogCuratorAssistance19";
        sc::require(RegisterClassExW(&c) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS,
                    "Cannot initialize the assistance window");
        auto r = windowPlacement(owner, about ? 720 : 1000, 680);
        window = CreateWindowExW(WS_EX_CONTROLPARENT,
                                 c.lpszClassName,
                                 about ? L"About — The Sims 1 Catalog Curator"
                                       : L"Help / Documentation — The Sims 1 Catalog Curator",
                                 WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                 r.left,
                                 r.top,
                                 r.right - r.left,
                                 r.bottom - r.top,
                                 owner,
                                 nullptr,
                                 instance,
                                 about ? (void*)1 : nullptr);
        sc::require(IsWindow(window), "Cannot open the assistance window");
    }
    if (!about && key) {
        auto s = (State*)GetWindowLongPtrW(window, GWLP_USERDATA);
        s->initial = true;
        SetWindowTextW(s->search, L"");
        s->initial = false;
        filter(s, key);
    }
    ShowWindow(window, SW_SHOWNORMAL);
    SetForegroundWindow(window);
    auto s = (State*)GetWindowLongPtrW(window, GWLP_USERDATA);
    SetFocus(about ? s->body : s->search);
    return window;
}
inline bool route(MSG& message) {
    for (HWND window : {helpWindow, aboutWindow})
        if (IsWindow(window) && (message.hwnd == window || IsChild(window, message.hwnd)) &&
            IsDialogMessageW(window, &message))
            return true;
    return false;
}
} // namespace sccuratorassist
