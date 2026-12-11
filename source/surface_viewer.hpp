/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include "win_ui.hpp"
#include "surfaces.hpp"
#include "image_export_windows.hpp"
#include "help_about.hpp"
namespace scsurfaceview {
using namespace scui;
enum { Far = 401, Medium, Near, Center, Export, Close, Frames };
struct Startup {
    const sc::Bytes& bytes;
    sccontent::Kind kind;
    const std::wstring& name;
};
struct State {
    HWND hwnd = nullptr, frames = nullptr, title = nullptr, status = nullptr;
    std::unique_ptr<scsurface::Document> doc;
    std::vector<scsurface::Frame> all, choices;
    std::wstring name, message;
    sc::Image image;
    sc::Bytes bitmap;
    int zoom = 3, frame = 0, panX = 0, panY = 0, lastX = 0, lastY = 0;
    double magnify = 1;
    bool dragging = false;
};
inline std::wstring frameName(const scsurface::Frame& f, sccontent::Kind kind) {
    if (kind == sccontent::Kind::Walls) {
        if (f.index == 0)
            return L"Left view";
        if (f.index == 1)
            return L"Right view";
        if (f.index == 2)
            return L"Flat texture";
    }
    return L"Stored frame " + std::to_wstring(f.index + 1);
}
inline void layout(State* s) {
    auto size = client(s->hwnd);
    auto r = sclayout::surfaceViewer(size.cx, size.cy);
    HWND c[] = {GetDlgItem(s->hwnd, Far),
                GetDlgItem(s->hwnd, Medium),
                GetDlgItem(s->hwnd, Near),
                GetDlgItem(s->hwnd, Center),
                GetDlgItem(s->hwnd, Export),
                GetDlgItem(s->hwnd, Close),
                GetDlgItem(s->hwnd, 0x713),
                s->frames,
                s->title,
                s->status};
    for (size_t i = 0; i < std::size(c); i++) {
        auto b = r[i];
        if (i == sclayout::SurfaceFrame)
            b.h = 280;
        place(c[i], b);
    }
    InvalidateRect(s->hwnd, nullptr, TRUE);
}
inline void render(State* s, bool refill = true) {
    s->bitmap.clear();
    s->image = sc::Image();
    s->message.clear();
    s->panX = s->panY = 0;
    s->magnify = 1;
    try {
        if (refill) {
            s->choices.clear();
            SendMessageW(s->frames, CB_RESETCONTENT, 0, 0);
            for (auto f : s->all)
                if (f.zoom == s->zoom) {
                    s->choices.push_back(f);
                    auto n = frameName(f, s->doc->kind);
                    SendMessageW(s->frames, CB_ADDSTRING, 0, (LPARAM)n.c_str());
                }
            sc::require(!s->choices.empty(), "No image is stored for this zoom level");
            auto i = std::find_if(s->choices.begin(), s->choices.end(), [&](const auto& f) {
                return f.index == unsigned(s->frame);
            });
            if (i == s->choices.end()) {
                i = s->choices.begin();
                s->frame = int(i->index);
            }
            SendMessageW(s->frames, CB_SETCURSEL, i - s->choices.begin(), 0);
            EnableWindow(s->frames, s->choices.size() > 1);
        }
        int n = int(SendMessageW(s->frames, CB_GETCURSEL, 0, 0));
        sc::require(n >= 0 && size_t(n) < s->choices.size(), "Select a stored image");
        s->image = s->doc->image(s->choices[size_t(n)]);
        s->bitmap = sc::nativeBitmap(s->image);
    } catch (const std::exception& e) {
        s->message = wide(e.what());
    }
    for (int id = Far; id <= Near; id++)
        SendDlgItemMessageW(
            s->hwnd, id, BM_SETCHECK, id - Far + 1 == s->zoom ? BST_CHECKED : BST_UNCHECKED, 0);
    EnableWindow(GetDlgItem(s->hwnd, Export), !s->bitmap.empty());
    auto note = std::to_wstring(s->image.w) + L" × " + std::to_wstring(s->image.h) +
                L" pixels | Mouse wheel: magnify; drag: pan | Stored images only";
    SetWindowTextW(s->status, note.c_str());
    InvalidateRect(s->hwnd, nullptr, TRUE);
}
inline void exportCurrent(State* s) {
    sc::require(!s->bitmap.empty(), "This stored image is unavailable");
    auto image = s->image;
    auto name = scimageexport::suggestedName(s->name, 0, s->frame, s->zoom);
    scexportwin::save(s->hwnd, image, name, L"Export wall or floor image");
}
inline void paint(State* s) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(s->hwnd, &ps);
    RECT full;
    GetClientRect(s->hwnd, &full);
    FillRect(dc, &full, (HBRUSH)(COLOR_WINDOW + 1));
    int top = scale(s->hwnd, 84), bottom = full.bottom - scale(s->hwnd, 40), saved = SaveDC(dc);
    IntersectClipRect(dc, 0, top, full.right, bottom);
    if (!s->bitmap.empty()) {
        int width = std::max(1, int(s->image.w * s->magnify)),
            height = std::max(1, int(s->image.h * s->magnify));
        int x = (full.right - width) / 2 + s->panX, y = top + (bottom - top - height) / 2 + s->panY;
        SetStretchBltMode(dc, COLORONCOLOR);
        StretchDIBits(dc,
                      x,
                      y,
                      width,
                      height,
                      0,
                      0,
                      s->image.w,
                      s->image.h,
                      s->bitmap.data() + 54,
                      (const BITMAPINFO*)(s->bitmap.data() + 14),
                      DIB_RGB_COLORS,
                      SRCCOPY);
    } else {
        RECT r{24, top + 30, full.right - 24, bottom};
        SelectObject(dc, windowFont(s->hwnd));
        SetBkMode(dc, TRANSPARENT);
        DrawTextW(dc, s->message.c_str(), -1, &r, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
    }
    RestoreDC(dc, saved);
    EndPaint(s->hwnd, &ps);
}
inline LRESULT CALLBACK procedure(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto s = (State*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (msg == WM_NCCREATE) {
        s = new (std::nothrow) State;
        if (!s)
            return FALSE;
        s->hwnd = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)s);
    }
    if (!s)
        return DefWindowProcW(hwnd, msg, wp, lp);
    try {
        if (msg == WM_CREATE) {
            auto p = (Startup*)((CREATESTRUCTW*)lp)->lpCreateParams;
            sc::require(p, "Missing wall/floor image");
            s->name = p->name;
            s->doc = std::make_unique<scsurface::Document>(p->bytes, p->kind);
            s->all = s->doc->frames();
            auto preferred = s->doc->preferredFrame();
            s->zoom = preferred.zoom;
            s->frame = int(preferred.index);
            button(hwnd, L"Far", Far, BS_AUTORADIOBUTTON | WS_GROUP);
            button(hwnd, L"Medium", Medium, BS_AUTORADIOBUTTON);
            button(hwnd, L"Near", Near, BS_AUTORADIOBUTTON);
            button(hwnd, L"Center", Center);
            button(hwnd, L"Export image…", Export);
            button(hwnd, L"Close", Close);
            label(hwnd, L"Image", 0x713);
            s->frames =
                control(hwnd, L"COMBOBOX", L"", Frames, WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL);
            s->title = label(hwnd, s->name.c_str());
            s->status = label(hwnd, L"");
            layout(s);
            render(s);
            return 0;
        }
        if (msg == WM_SIZE) {
            if (s->status)
                layout(s);
            return 0;
        }
        if (msg == WM_GETMINMAXINFO) {
            auto m = (MINMAXINFO*)lp;
            m->ptMinTrackSize = {scale(hwnd, 650), scale(hwnd, 400)};
            return 0;
        }
        if (msg == WM_HELP) {
            sccuratorassist::show(hwnd, false, "surfaces");
            return TRUE;
        }
        if (msg == WM_COMMAND) {
            int id = LOWORD(wp);
            if (id >= Far && id <= Near) {
                s->zoom = id - Far + 1;
                render(s);
            } else if (id == Frames && HIWORD(wp) == CBN_SELCHANGE) {
                int i = int(SendMessageW(s->frames, CB_GETCURSEL, 0, 0));
                if (i >= 0 && size_t(i) < s->choices.size()) {
                    s->frame = int(s->choices[size_t(i)].index);
                    render(s, false);
                }
            } else if (id == Center) {
                s->panX = s->panY = 0;
                s->magnify = 1;
                InvalidateRect(hwnd, nullptr, TRUE);
            } else if (id == Export)
                exportCurrent(s);
            else if (id == Close || id == IDCANCEL)
                DestroyWindow(hwnd);
            return 0;
        }
        if (msg == WM_PAINT) {
            paint(s);
            return 0;
        }
        if (msg == WM_ERASEBKGND)
            return 1;
        if (msg == WM_MOUSEWHEEL) {
            s->magnify = std::max(
                0.25, std::min(8.0, s->magnify * (GET_WHEEL_DELTA_WPARAM(wp) > 0 ? 1.25 : 0.8)));
            InvalidateRect(hwnd, nullptr, TRUE);
            return 0;
        }
        if (msg == WM_LBUTTONDOWN && short(HIWORD(lp)) >= scale(hwnd, 84)) {
            s->dragging = true;
            s->lastX = short(LOWORD(lp));
            s->lastY = short(HIWORD(lp));
            SetCapture(hwnd);
            return 0;
        }
        if (msg == WM_MOUSEMOVE && s->dragging) {
            int x = short(LOWORD(lp)), y = short(HIWORD(lp));
            s->panX += x - s->lastX;
            s->panY += y - s->lastY;
            s->lastX = x;
            s->lastY = y;
            InvalidateRect(hwnd, nullptr, TRUE);
            return 0;
        }
        if (msg == WM_LBUTTONUP) {
            s->dragging = false;
            if (GetCapture() == hwnd)
                ReleaseCapture();
            return 0;
        }
        if (msg == WM_CAPTURECHANGED) {
            s->dragging = false;
            return 0;
        }
        if (msg == WM_KEYDOWN && wp == VK_ESCAPE) {
            DestroyWindow(hwnd);
            return 0;
        }
    } catch (const std::exception& e) {
        if (msg == WM_CREATE)
            return -1;
        error(hwnd, e);
    }
    if (msg == WM_NCDESTROY) {
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        delete s;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
inline HWND
show(HWND owner, const sc::Bytes& bytes, sccontent::Kind kind, const std::wstring& name) {
    WNDCLASSEXW c{};
    c.cbSize = sizeof(c);
    c.lpfnWndProc = scui::dpiWindowProcedure<procedure>;
    c.hInstance = instance;
    c.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    c.lpszClassName = L"CatalogCuratorSurfaceViewer13";
    sc::require(RegisterClassExW(&c) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS,
                "Cannot create the wall/floor viewer");
    Startup start{bytes, kind, name};
    auto r = windowPlacement(owner, 800, 640);
    std::wstring title =
        std::wstring(L"View ") + sccontent::singular(kind) + L" — The Sims 1 Catalog Curator";
    HWND w = CreateWindowExW(WS_EX_CONTROLPARENT,
                             c.lpszClassName,
                             title.c_str(),
                             WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                             r.left,
                             r.top,
                             r.right - r.left,
                             r.bottom - r.top,
                             owner,
                             nullptr,
                             instance,
                             &start);
    sc::require(IsWindow(w), "Cannot open the wall/floor viewer");
    ShowWindow(w, SW_SHOW);
    SetForegroundWindow(w);
    return w;
}
inline bool route(MSG& m) {
    auto root = GetAncestor(m.hwnd, GA_ROOT);
    wchar_t name[80]{};
    if (!root || !GetClassNameW(root, name, 80) || wcscmp(name, L"CatalogCuratorSurfaceViewer13"))
        return false;
    return IsDialogMessageW(root, &m) != FALSE;
}
} // namespace scsurfaceview
