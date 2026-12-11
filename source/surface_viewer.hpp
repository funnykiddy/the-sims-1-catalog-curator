/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include "win_ui.hpp"
#include "surfaces.hpp"
#include "image_export_windows.hpp"
#include "help_about.hpp"
#include "wall_angles_windows.hpp"
#include "floor_views.hpp"
#include <functional>
namespace scsurfaceview {
using namespace scui;
enum {
    Far = 401,
    Medium,
    Near,
    Center,
    Export,
    Close,
    Frames,
    Regenerate,
    Import,
    ImportScaled,
    SaveImages,
    Discard
};
inline constexpr UINT surfaceSavedMessage = WM_APP + 0x516;
inline constexpr wchar_t viewerClass[] = L"CatalogCuratorSurfaceViewer13";
using ApplyImages = std::function<void(sc::Bytes)>;
struct Startup {
    const sc::Bytes& bytes;
    sccontent::Kind kind;
    const std::wstring& name;
    const std::wstring& path;
    ApplyImages applyImages;
};
struct State {
    HWND hwnd = nullptr, frames = nullptr, title = nullptr, status = nullptr;
    std::unique_ptr<scsurface::Document> doc;
    std::unique_ptr<scwall::Draft> draft;
    std::unique_ptr<scfloor::Draft> floorDraft;
    ApplyImages applyImages;
    std::vector<scsurface::Frame> all, choices;
    std::wstring name, path, message;
    sc::Image image;
    sc::Bytes bitmap, before;
    int zoom = 3, frame = 0, panX = 0, panY = 0, lastX = 0, lastY = 0;
    double magnify = 1;
    bool dragging = false;
    bool editsImages() const {
        return !path.empty() || bool(applyImages);
    }
    bool isWall() const {
        return doc->kind == sccontent::Kind::Walls;
    }
    size_t staged() const {
        return draft ? draft->count() : floorDraft ? floorDraft->count() : 0;
    }
    const sc::Image* preview(const scsurface::Frame& frame) const {
        return draft ? draft->preview(frame) : floorDraft ? floorDraft->preview(frame) : nullptr;
    }
    void discard() {
        draft.reset();
        floorDraft.reset();
    }
};
inline const State* viewerState(HWND hwnd) {
    wchar_t name[80]{};
    if (!hwnd || !GetClassNameW(hwnd, name, 80) || wcscmp(name, viewerClass))
        return nullptr;
    return reinterpret_cast<const State*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
}
inline bool hasStagedImages(HWND hwnd, HWND owner) {
    if (GetWindow(hwnd, GW_OWNER) != owner)
        return false;
    const auto* s = viewerState(hwnd);
    return s && s->staged();
}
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
    auto r = sclayout::surfaceViewer(size.cx, size.cy, s->editsImages(), s->isWall());
    HWND c[] = {GetDlgItem(s->hwnd, Far),
                GetDlgItem(s->hwnd, Medium),
                GetDlgItem(s->hwnd, Near),
                GetDlgItem(s->hwnd, Center),
                GetDlgItem(s->hwnd, Export),
                GetDlgItem(s->hwnd, Close),
                GetDlgItem(s->hwnd, 0x713),
                s->frames,
                s->title,
                s->status,
                GetDlgItem(s->hwnd, Regenerate),
                GetDlgItem(s->hwnd, Import),
                GetDlgItem(s->hwnd, ImportScaled),
                GetDlgItem(s->hwnd, SaveImages),
                GetDlgItem(s->hwnd, Discard)};
    for (size_t i = 0; i < std::size(c); i++) {
        if (!c[i])
            continue;
        auto b = r[i];
        if (i == sclayout::SurfaceFrame)
            b.h = 280;
        place(c[i], b);
    }
    InvalidateRect(s->hwnd, nullptr, TRUE);
}
inline const scsurface::Frame* selectedFrame(const State* s) {
    int n = int(SendMessageW(s->frames, CB_GETCURSEL, 0, 0));
    return n >= 0 && size_t(n) < s->choices.size() ? &s->choices[size_t(n)] : nullptr;
}
inline void render(State* s, bool refill = true) {
    s->bitmap.clear();
    s->before.clear();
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
        const auto* frame = selectedFrame(s);
        sc::require(frame, "Select a stored image");
        s->image = s->doc->image(*frame);
        if (const auto* after = s->preview(*frame)) {
            s->before = sc::nativeBitmap(s->image);
            s->image = *after;
        }
        s->bitmap = sc::nativeBitmap(s->image);
    } catch (const std::exception& e) {
        s->message = wide(e.what());
    }
    for (int id = Far; id <= Near; id++)
        SendDlgItemMessageW(
            s->hwnd, id, BM_SETCHECK, id - Far + 1 == s->zoom ? BST_CHECKED : BST_UNCHECKED, 0);
    EnableWindow(GetDlgItem(s->hwnd, Export), !s->bitmap.empty());
    auto staged = s->staged();
    const auto* current = selectedFrame(s);
    if (s->editsImages()) {
        auto canImport = s->isWall() && current && scwall::angled(*current);
        if (s->isWall()) {
            EnableWindow(GetDlgItem(s->hwnd, Import), canImport);
            EnableWindow(GetDlgItem(s->hwnd, ImportScaled), canImport);
        } else {
            EnableWindow(GetDlgItem(s->hwnd, Regenerate),
                         current && !current->legacy && scfloor::supports(s->all, current->index));
        }
        EnableWindow(GetDlgItem(s->hwnd, SaveImages), staged != 0);
        EnableWindow(GetDlgItem(s->hwnd, Discard), staged != 0);
    }
    auto note = std::to_wstring(s->image.w) + L" × " + std::to_wstring(s->image.h) +
                L" pixels | Mouse wheel: magnify; drag: pan";
    if (staged)
        note += L" | " + std::to_wstring(staged) + L" views staged";
    else if (s->editsImages() && s->isWall() && (!current || !scwall::angled(*current)))
        note += L" | Select Left or Right to import PNG";
    SetWindowTextW(s->status, note.c_str());
    InvalidateRect(s->hwnd, nullptr, TRUE);
}
inline void exportCurrent(State* s) {
    sc::require(!s->bitmap.empty(), "This stored image is unavailable");
    auto image = s->image;
    auto name = scimageexport::suggestedName(s->name, 0, s->frame, s->zoom);
    scexportwin::save(s->hwnd, image, name, L"Export wall or floor image");
}
inline bool confirm(State* s, const std::wstring& message, const wchar_t* title) {
    auto hwnd = s->hwnd;
    return MessageBoxW(hwnd, message.c_str(), title, MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) ==
               IDYES &&
           GetWindowLongPtrW(hwnd, GWLP_USERDATA) == reinterpret_cast<LONG_PTR>(s);
}
inline void regenerate(State* s) {
    sc::require(s->editsImages(), "Open a standalone wall or floor to edit its images");
    const auto* selected = selectedFrame(s);
    if (!s->isWall()) {
        sc::require(selected && !selected->legacy && scfloor::supports(s->all, selected->index),
                    "This frame needs Near, Medium and Far SPR2 images");
        auto index = selected->index;
        if (!s->floorDraft)
            s->floorDraft = std::make_unique<scfloor::Draft>(*s->doc);
        s->floorDraft->regenerate(index);
        auto changed = std::find_if(s->all.rbegin(), s->all.rend(), [&](const auto& frame) {
            return frame.index == index && s->preview(frame);
        });
        if (changed != s->all.rend())
            s->zoom = changed->zoom;
        render(s);
        if (changed == s->all.rend())
            SetWindowTextW(s->status, L"The regenerated views already match the stored images.");
        return;
    }
    if (s->draft && s->draft->count() &&
        !confirm(s,
                 L"Replace the staged images with freshly regenerated angles?",
                 L"Regenerate angled views"))
        return;
    auto draft = std::make_unique<scwall::Draft>(*s->doc);
    draft->regenerate();
    if (!draft->count()) {
        s->draft.reset();
        render(s);
        SetWindowTextW(s->status, L"The regenerated views already match the stored images.");
        return;
    }
    s->draft = std::move(draft);
    const auto* frame = selectedFrame(s);
    if (!frame || !s->draft->preview(*frame)) {
        auto changed = std::find_if(
            s->all.rbegin(), s->all.rend(), [&](const auto& f) { return s->draft->preview(f); });
        sc::require(changed != s->all.rend(), "Cannot display the regenerated wall");
        s->zoom = changed->zoom;
        s->frame = int(changed->index);
    }
    render(s);
}
inline void importAngle(State* s, bool scaleToOtherZooms) {
    sc::require(s->editsImages() && s->isWall(), "Open a standalone wall to edit its angles");
    const auto* current = selectedFrame(s);
    sc::require(current && scwall::angled(*current), "Select a Left view or Right view first");
    auto frame = *current;
    if (scaleToOtherZooms)
        frame = {scsurface::wallSpriteId(3), frame.index, 3, true};
    if (!s->draft)
        s->draft = std::make_unique<scwall::Draft>(*s->doc);
    auto [width, height] = s->draft->importSize(frame);
    auto hwnd = s->hwnd;
    auto path = chooseFile(hwnd, false, L"PNG image (*.png)\0*.png\0\0", L"png");
    if (path.empty() || GetWindowLongPtrW(hwnd, GWLP_USERDATA) != reinterpret_cast<LONG_PTR>(s))
        return;
    auto png =
        scwallwin::readPng(path,
                           width,
                           height,
                           scaleToOtherZooms ? "Use a PNG matching the Near angled view"
                                             : "Use a PNG matching the selected angled view");
    if (scaleToOtherZooms) {
        s->draft->importScaled(frame.index, std::move(png));
        s->zoom = frame.zoom;
        if (!s->preview(frame)) {
            auto changed = std::find_if(s->all.rbegin(), s->all.rend(), [&](const auto& view) {
                return view.index == frame.index && s->preview(view);
            });
            if (changed != s->all.rend())
                s->zoom = changed->zoom;
        }
    } else {
        s->draft->import(frame, png);
    }
    render(s, scaleToOtherZooms);
    if (!scaleToOtherZooms && !s->draft->preview(frame))
        SetWindowTextW(s->status, L"The PNG matches the stored view after palette conversion.");
}
inline void saveImages(State* s) {
    sc::require(s->editsImages() && s->staged(), "Stage new images first");
    if (s->applyImages) {
        auto hwnd = s->hwnd;
        s->applyImages(s->draft ? s->draft->build() : s->floorDraft->build());
        DestroyWindow(hwnd);
        return;
    }
    if (!confirm(s,
                 L"Save the staged images and keep a verified backup of the original file?\n\n" +
                     s->path,
                 L"Save images"))
        return;
    auto saved = std::make_unique<scsurface::Document>(
        s->draft ? s->draft->build() : s->floorDraft->build(), s->doc->kind);
    scwallwin::save(s->path, s->doc->original, saved->original);
    s->discard();
    s->doc = std::move(saved);
    render(s, false);
    SetWindowTextW(s->status, L"Images saved. The previous file is available in Manage backups.");
    if (auto owner = GetWindow(s->hwnd, GW_OWNER))
        PostMessageW(owner, surfaceSavedMessage, 0, 0);
}
inline RECT canvas(State* s) {
    auto size = client(s->hwnd);
    auto r = sclayout::surfaceViewer(
        size.cx, size.cy, s->editsImages(), s->isWall())[sclayout::SurfaceCanvas];
    return {scale(s->hwnd, r.x),
            scale(s->hwnd, r.y),
            scale(s->hwnd, r.x + r.w),
            scale(s->hwnd, r.y + r.h)};
}
inline void paintImage(State* s, HDC dc, RECT area, const sc::Bytes& bmp, double scale) {
    int saved = SaveDC(dc);
    IntersectClipRect(dc, area.left, area.top, area.right, area.bottom);
    int width = std::max(1, int(s->image.w * scale)), height = std::max(1, int(s->image.h * scale));
    int x = (area.left + area.right - width) / 2 + s->panX;
    int y = (area.top + area.bottom - height) / 2 + s->panY;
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
                  bmp.data() + 54,
                  reinterpret_cast<const BITMAPINFO*>(bmp.data() + 14),
                  DIB_RGB_COLORS,
                  SRCCOPY);
    RestoreDC(dc, saved);
}
inline void paint(State* s) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(s->hwnd, &ps);
    RECT full;
    GetClientRect(s->hwnd, &full);
    FillRect(dc, &full, (HBRUSH)(COLOR_WINDOW + 1));
    auto area = canvas(s);
    if (!s->bitmap.empty()) {
        if (s->before.empty())
            paintImage(s, dc, area, s->bitmap, s->magnify);
        else {
            int mid = (area.left + area.right) / 2;
            int y = area.top + scale(s->hwnd, 22);
            RECT left{area.left, area.top, mid, y}, right{mid, area.top, area.right, y};
            SelectObject(dc, windowFont(s->hwnd));
            SetBkMode(dc, TRANSPARENT);
            DrawTextW(dc, L"Original", -1, &left, DT_CENTER | DT_SINGLELINE);
            DrawTextW(dc, L"Preview", -1, &right, DT_CENTER | DT_SINGLELINE);
            left.top = right.top = y;
            left.bottom = right.bottom = area.bottom;
            double fit = std::min(1.0, double(area.bottom - y) / s->image.h);
            paintImage(s, dc, left, s->before, fit * s->magnify);
            paintImage(s, dc, right, s->bitmap, fit * s->magnify);
        }
    } else {
        RECT r{24, area.top + 30, full.right - 24, area.bottom};
        SelectObject(dc, windowFont(s->hwnd));
        SetBkMode(dc, TRANSPARENT);
        DrawTextW(dc, s->message.c_str(), -1, &r, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
    }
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
            s->path = p->path;
            s->applyImages = std::move(p->applyImages);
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
            if (s->editsImages()) {
                button(hwnd,
                       s->isWall() ? L"Regenerate angled views" : L"Regenerate smaller views",
                       Regenerate);
                if (s->isWall()) {
                    button(hwnd, L"Import angled view…", Import);
                    button(hwnd, L"Import + scale…", ImportScaled);
                }
                auto saveLabel = s->isWall() ? (s->applyImages ? L"Apply angles" : L"Save angles…")
                                             : (s->applyImages ? L"Apply images" : L"Save images…");
                button(hwnd, saveLabel, SaveImages);
                button(hwnd, L"Discard", Discard);
            }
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
            else if (id == Regenerate)
                regenerate(s);
            else if (id == Import || id == ImportScaled)
                importAngle(s, id == ImportScaled);
            else if (id == SaveImages)
                saveImages(s);
            else if (id == Discard) {
                s->discard();
                render(s, false);
            } else if (id == Close || id == IDCANCEL)
                SendMessageW(hwnd, WM_CLOSE, 0, 0);
            return 0;
        }
        if (msg == WM_CLOSE) {
            if (!s->staged() || confirm(s, L"Discard the staged images?", L"Close image viewer"))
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
        if (msg == WM_LBUTTONDOWN && short(HIWORD(lp)) >= canvas(s).top) {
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
            SendMessageW(hwnd, WM_CLOSE, 0, 0);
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
inline HWND show(HWND owner,
                 const sc::Bytes& bytes,
                 sccontent::Kind kind,
                 const std::wstring& name,
                 const std::wstring& path = {},
                 ApplyImages applyImages = {}) {
    WNDCLASSEXW c{};
    c.cbSize = sizeof(c);
    c.lpfnWndProc = scui::dpiWindowProcedure<procedure>;
    c.hInstance = instance;
    c.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    c.lpszClassName = viewerClass;
    sc::require(RegisterClassExW(&c) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS,
                "Cannot create the wall/floor viewer");
    Startup start{bytes, kind, name, path, std::move(applyImages)};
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
    if (!viewerState(root))
        return false;
    return IsDialogMessageW(root, &m) != FALSE;
}
} // namespace scsurfaceview
