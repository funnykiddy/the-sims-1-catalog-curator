/* SPDX-License-Identifier: MPL-2.0
 * Read-only native-sprite viewer: four rotations, three stored zoom levels.
 */
#pragma once
#include <windows.h>
#include <memory>
#include <new>
#include "renderer.hpp"
#include "scale_guides.hpp"
#include "image_export_windows.hpp"
#include "layout.hpp"
#include "graphics_only.hpp"
#include "help_about.hpp"

namespace scviewer {
inline constexpr UINT refreshMessage = WM_APP + 0x474;
inline constexpr int rotateLeft = 101, rotateRight = 102, farZoom = 103, mediumZoom = 104,
                     nearZoom = 105, centerView = 106, closeView = 107, graphicChoice = 108,
                     exportImage = 109, storeyChoice = 110, grid = 111, walls = 112, person = 113,
                     resetGuides = 114, layerMenu = 115;
/** Main-window-owned selection for its following viewer. UI-thread only.
 * Must outlive its viewer HWND; close that window before destroying the context.
 * Snapshot viewers never retain or modify this context.
 */
struct SelectionContext {
    SelectionContext() = default;
    SelectionContext(const SelectionContext&) = delete;
    SelectionContext& operator=(const SelectionContext&) = delete;
    SelectionContext(SelectionContext&&) = delete;
    SelectionContext& operator=(SelectionContext&&) = delete;
    HWND window = nullptr;
    sc::Bytes input;
    std::wstring label;
    uint64_t generation = 0;
    int primary = -1;
};
inline void
select(SelectionContext& context, sc::Bytes bytes, std::wstring label, int primary = -1) {
    context.primary = primary;
    context.input = std::move(bytes);
    context.label = std::move(label);
    ++context.generation;
    if (IsWindow(context.window))
        PostMessageW(context.window, refreshMessage, 0, 0);
}
inline void clear(SelectionContext& context) {
    select(context, {}, L"");
}
inline bool available(const SelectionContext& context) {
    return !context.input.empty();
}
inline std::wstring wide(const char* text) {
    int n = MultiByteToWideChar(CP_UTF8, 0, text, -1, nullptr, 0);
    if (!n)
        return L"Cannot render this object";
    std::wstring value(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text, -1, value.data(), n);
    value.resize(n - 1);
    return value;
}
struct State {
    HWND hwnd = nullptr, label = nullptr, status = nullptr, close = nullptr, graphicLabel = nullptr,
         graphics = nullptr, levelLabel = nullptr, levelChoice = nullptr;
    HINSTANCE module = nullptr;
    SelectionContext* selection = nullptr;
    bool followsSelection = false;
    sc::Bytes source;
    std::wstring sourceLabel, currentLabel;
    int sourcePrimary = -1;
    std::unique_ptr<sc::Iff> iff;
    std::vector<sc::ObjectPart> parts;
    sc::Layers layers;
    sc::Bytes bitmap;
    sc::Image image;
    std::vector<sc::GraphicState> states;
    std::vector<uint16_t> levels;
    int graphicState = 0, primary = -1, level = -1;
    bool graphicsOnly = false;
    std::wstring message, loadFailure;
    int rotation = 0, zoom = 3, width = 0, height = 0, panX = 0, panY = 0, lastX = 0, lastY = 0,
        wheel = 0;
    bool dragging = false, first = true;
    uint64_t seen = ~uint64_t(0);
};
inline int direction(int rotation) {
    const int directions[] = {4, 16, 64, 1};
    return directions[rotation & 3];
}
inline void layout(State* s) {
    bool storeys = s->levels.size() > 1;
    auto size = scui::client(s->hwnd);
    auto rectangles = sclayout::viewer(size.cx, size.cy, storeys);
    HWND controls[] = {GetDlgItem(s->hwnd, rotateLeft),
                       GetDlgItem(s->hwnd, rotateRight),
                       GetDlgItem(s->hwnd, farZoom),
                       GetDlgItem(s->hwnd, mediumZoom),
                       GetDlgItem(s->hwnd, nearZoom),
                       GetDlgItem(s->hwnd, centerView),
                       s->close,
                       s->graphicLabel,
                       s->graphics,
                       s->label,
                       GetDlgItem(s->hwnd, exportImage),
                       s->status,
                       nullptr,
                       s->levelLabel,
                       s->levelChoice,
                       GetDlgItem(s->hwnd, grid),
                       GetDlgItem(s->hwnd, walls),
                       GetDlgItem(s->hwnd, person),
                       GetDlgItem(s->hwnd, resetGuides),
                       GetDlgItem(s->hwnd, layerMenu)};
    for (size_t i = 0; i < std::size(controls); i++)
        if (controls[i]) {
            auto box = rectangles[i];
            if (i == sclayout::ViewerState || i == sclayout::ViewerLevel)
                box.h = 260;
            scui::place(controls[i], box);
        }
    ShowWindow(s->levelLabel, storeys ? SW_SHOW : SW_HIDE);
    ShowWindow(s->levelChoice, storeys ? SW_SHOW : SW_HIDE);
}
inline void render(State* s) {
    s->bitmap.clear();
    s->image = sc::Image();
    s->width = s->height = 0;
    s->panX = s->panY = 0;
    s->message.clear();
    scguides::Options options{IsDlgButtonChecked(s->hwnd, grid) == BST_CHECKED,
                              IsDlgButtonChecked(s->hwnd, walls) == BST_CHECKED,
                              IsDlgButtonChecked(s->hwnd, person) == BST_CHECKED};
    auto tiles =
        s->graphicsOnly ? scguides::Size{} : scguides::bounds(s->parts, direction(s->rotation));
    bool guides = options.grid || options.walls || options.person;
    if (!s->iff || s->parts.empty())
        s->message = s->loadFailure.empty()
                         ? L"Select an object in the main window to inspect it here."
                         : s->loadFailure;
    else
        try {
            s->image =
                sc::renderDirection(*s->iff, s->parts, direction(s->rotation), s->zoom, &s->layers);
            s->width = s->image.w;
            s->height = s->image.h;
            if (guides && s->width <= 3900 && s->height <= 3400) {
                auto scene = scguides::scene(s->image, tiles, s->zoom, options);
                s->bitmap = sc::nativeBitmap(scene);
                s->width = scene.w;
                s->height = scene.h;
            } else
                s->bitmap = sc::nativeBitmap(s->image);
        } catch (const std::exception& e) {
            if (!strcmp(e.what(), "Object has no visible sprites in this direction"))
                s->message = L"No visible sprites for this rotation.\nTry another angle.";
            else
                s->message = L"This view cannot be drawn.\n\n" + wide(e.what());
        }
    for (int id = farZoom; id <= nearZoom; id++)
        SendDlgItemMessageW(s->hwnd,
                            id,
                            BM_SETCHECK,
                            (id - farZoom + 1) == s->zoom ? BST_CHECKED : BST_UNCHECKED,
                            0);
    wchar_t text[320];
    const wchar_t* name = s->zoom == 3 ? L"Near" : s->zoom == 2 ? L"Medium" : L"Far";
    if (guides && !s->bitmap.empty()) {
        auto bounds =
            tiles.x ? std::to_wstring(tiles.x) + L" × " + std::to_wstring(tiles.y) + L" tile bounds"
                    : L"Unknown tile bounds";
        swprintf(text,
                 320,
                 L"%ls | %ls | %d × %d px | %ls",
                 name,
                 bounds.c_str(),
                 s->image.w,
                 s->image.h,
                 s->width == s->image.w ? L"Too large for guides"
                                        : L"Approximate scale • Export omits guides");
    } else if (s->graphicsOnly)
        swprintf(text,
                 320,
                 L"%ls | Graphics-only DGRP %d | Rotation %d/4 | %d x %d px | No active object "
                 L"definition",
                 name,
                 s->graphicState,
                 s->rotation + 1,
                 s->width,
                 s->height);
    else
        swprintf(
            text,
            320,
            L"%ls | State %d | Storey +%d | Rotation %d/4 | %d x %d px | Wheel: zoom; drag: pan",
            name,
            s->graphicState,
            std::max(0, s->level),
            s->rotation + 1,
            s->width,
            s->height);
    EnableWindow(GetDlgItem(s->hwnd, exportImage), !s->bitmap.empty());
    EnableWindow(GetDlgItem(s->hwnd, layerMenu), !s->layers.empty());
    if (s->status) {
        std::wstring status = text;
        if (!s->layers.empty())
            status = L"Layer preview (approximate) | " + status;
        SetWindowTextW(s->status, status.c_str());
    }
    InvalidateRect(s->hwnd, nullptr, FALSE);
}
inline void saveImage(State* s) {
    HWND owner = s->hwnd, status = s->status;
    auto alive = [&] {
        return IsWindow(owner) && GetWindowLongPtrW(owner, GWLP_USERDATA) == (LONG_PTR)s;
    };
    try {
        sc::require(!s->bitmap.empty(), "This view has no rendered object image to export");
        // Freeze the displayed pixels and context before opening a nested
        // dialog. Main selection updates must not change the pending export.
        sc::Image snapshot;
        snapshot.w = s->image.w;
        snapshot.h = s->image.h;
        snapshot.px = s->image.px;
        auto name =
            scimageexport::suggestedName(s->currentLabel, s->graphicState, s->rotation, s->zoom);
        if (!s->graphicsOnly && s->levels.size() > 1)
            name += L"_level" + std::to_wstring(s->level);
        if (scexportwin::save(owner, snapshot, name) && alive() && IsWindow(status)) {
            auto message = L"Image exported: " + std::to_wstring(snapshot.w) + L" x " +
                           std::to_wstring(snapshot.h) + L" pixels.";
            SetWindowTextW(status, message.c_str());
        }
    } catch (const std::exception& e) {
        if (alive()) {
            auto failure = dynamic_cast<const scfiles::Failure*>(&e);
            auto message = failure ? failure->message : wide(e.what());
            MessageBoxW(owner, message.c_str(), L"Export image", MB_OK | MB_ICONERROR);
        }
    }
}
inline void chooseLayers(State* s) {
    if (s->layers.empty())
        return;
    HWND hwnd = s->hwnd;
    auto generation = s->seen;
    RECT button{};
    GetWindowRect(GetDlgItem(hwnd, layerMenu), &button);
    std::vector<std::wstring> names;
    for (const auto& item : s->layers) {
        const auto& part = s->parts.at(item.first.first);
        auto id = item.first.second;
        auto name = L"Tile (" + std::to_wstring(part.x) + L", " + std::to_wstring(part.y) +
                    L")   SPR2 " + std::to_wstring(id);
        for (const auto& chunk : s->iff->resources())
            if (chunk.type == "SPR2" && chunk.id == id && !chunk.label.empty()) {
                auto label = wide(chunk.label.c_str());
                for (auto& ch : label)
                    if (ch < 32 || ch == L'&')
                        ch = L' ';
                name += L"   " + label;
                break;
            }
        names.push_back(name);
    }
    HMENU menu = CreatePopupMenu();
    if (!menu)
        return;
    AppendMenuW(menu, MF_STRING, 1, L"Automatic per tile");
    AppendMenuW(menu, MF_STRING, 2, L"Hide all dynamic layers");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    size_t index = 0;
    for (const auto& item : s->layers) {
        AppendMenuW(menu,
                    MF_STRING | (item.second ? MF_CHECKED : MF_UNCHECKED),
                    3 + index,
                    names[index].c_str());
        ++index;
    }
    int choice = TrackPopupMenu(
        menu, TPM_RETURNCMD | TPM_NONOTIFY, button.left, button.bottom, 0, hwnd, nullptr);
    DestroyMenu(menu);
    // A popup runs a nested message loop. Selection or ownership can change.
    if (!choice || !IsWindow(hwnd) || GetWindowLongPtrW(hwnd, GWLP_USERDATA) != LONG_PTR(s) ||
        generation != s->seen)
        return;
    if (choice == 1)
        sc::automaticLayers(s->layers);
    else if (choice == 2)
        for (auto& item : s->layers)
            item.second = false;
    else if (choice >= 3 && size_t(choice - 3) < s->layers.size()) {
        auto& enabled = std::next(s->layers.begin(), choice - 3)->second;
        enabled = !enabled;
    }
    render(s);
}
inline void loadState(State* s) {
    s->parts.clear();
    s->layers.clear();
    s->loadFailure.clear();
    if (s->iff)
        try {
            s->parts =
                s->graphicsOnly
                    ? scgraphics::parts(*s->iff, s->graphicState)
                    : sc::objectParts(*s->iff, s->primary, s->graphicState, s->level, &s->layers);
            if (s->first) {
                for (int i = 0; i < 4; i++)
                    try {
                        sc::renderDirection(*s->iff, s->parts, direction(i), 3, &s->layers);
                        s->rotation = i;
                        break;
                    } catch (const std::exception&) {
                    }
                s->first = false;
            }
        } catch (const std::exception& e) {
            s->loadFailure = L"This stored state cannot be previewed yet.\n\n" + wide(e.what());
        }
    render(s);
}
inline void populateStates(State* s, int desired = -1) {
    s->states.clear();
    SendMessageW(s->graphics, CB_RESETCONTENT, 0, 0);
    EnableWindow(s->graphics, FALSE);
    s->states = s->graphicsOnly ? scgraphics::groups(*s->iff)
                                : sc::storedStates(*s->iff, s->primary, s->level);
    size_t choice = 0;
    for (size_t i = 0; i < s->states.size(); i++) {
        const auto& state = s->states[i];
        auto label = std::to_wstring(state.index) + L": " + wide(state.label.c_str());
        SendMessageW(s->graphics, CB_ADDSTRING, 0, (LPARAM)label.c_str());
        if (state.index == desired)
            choice = i;
    }
    s->graphicState = s->states[choice].index;
    SendMessageW(s->graphics, CB_SETCURSEL, choice, 0);
    EnableWindow(s->graphics, s->states.size() > 1);
}
inline void reload(State* s) {
    uint64_t version = s->followsSelection ? s->selection->generation : 0;
    if (s->seen == version)
        return;
    s->seen = version;
    const auto& bytes = s->followsSelection ? s->selection->input : s->source;
    const auto& label = s->followsSelection ? s->selection->label : s->sourceLabel;
    s->iff.reset();
    s->parts.clear();
    s->layers.clear();
    s->bitmap.clear();
    s->loadFailure.clear();
    s->states.clear();
    s->levels.clear();
    s->level = -1;
    s->graphicsOnly = false;
    s->graphicState = 0;
    s->primary = s->followsSelection ? s->selection->primary : s->sourcePrimary;
    s->first = true;
    s->currentLabel = label;
    if (s->label)
        SetWindowTextW(s->label, label.c_str());
    if (s->graphics) {
        SendMessageW(s->graphics, CB_RESETCONTENT, 0, 0);
        EnableWindow(s->graphics, FALSE);
    }
    if (!bytes.empty())
        try {
            s->iff = std::make_unique<sc::Iff>(bytes);
            s->graphicsOnly = scgraphics::eligible(bytes);
            SetWindowTextW(s->graphicLabel, s->graphicsOnly ? L"Stored group" : L"Stored state");
            SendMessageW(s->levelChoice, CB_RESETCONTENT, 0, 0);
            if (!s->graphicsOnly) {
                s->levels = sc::objectLevels(*s->iff, s->primary);
                s->level = s->levels.front();
                for (auto level : s->levels) {
                    auto name = level == 0 ? std::wstring(L"Base level")
                                           : L"Level +" + std::to_wstring(level);
                    SendMessageW(s->levelChoice, CB_ADDSTRING, 0, (LPARAM)name.c_str());
                }
                SendMessageW(s->levelChoice, CB_SETCURSEL, 0, 0);
            }
            populateStates(s, s->graphicsOnly ? s->primary : -1);
            layout(s);
            loadState(s);
        } catch (const std::exception& e) {
            s->iff.reset();
            s->levels.clear();
            s->level = -1;
            s->loadFailure = L"This object cannot be previewed yet.\n\n" + wide(e.what());
            render(s);
        }
    else
        render(s);
    layout(s);
}
inline void change(State* s, int command) {
    if (command == rotateLeft)
        s->rotation = (s->rotation + 3) & 3;
    if (command == rotateRight)
        s->rotation = (s->rotation + 1) & 3;
    if (command >= farZoom && command <= nearZoom)
        s->zoom = command - farZoom + 1;
    render(s);
    SetFocus(s->hwnd);
}
inline void paint(State* s) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(s->hwnd, &ps);
    RECT r;
    GetClientRect(s->hwnd, &r);
    HBRUSH bg = CreateSolidBrush(RGB(238, 238, 238));
    FillRect(dc, &r, bg);
    DeleteObject(bg);
    auto size = scui::client(s->hwnd);
    auto box = sclayout::viewer(size.cx, size.cy, s->levels.size() > 1)[sclayout::ViewerCanvas];
    RECT viewport{scui::scale(s->hwnd, box.x),
                  scui::scale(s->hwnd, box.y),
                  scui::scale(s->hwnd, box.x + box.w),
                  scui::scale(s->hwnd, box.y + box.h)};
    int saved = SaveDC(dc);
    IntersectClipRect(dc, viewport.left, viewport.top, viewport.right, viewport.bottom);
    if (!s->bitmap.empty()) {
        int w = viewport.right - viewport.left, h = viewport.bottom - viewport.top,
            maxX = std::max(0, (s->width - w + 1) / 2), maxY = std::max(0, (s->height - h + 1) / 2);
        s->panX = std::max(-maxX, std::min(s->panX, maxX));
        s->panY = std::max(-maxY, std::min(s->panY, maxY));
        int x = viewport.left + (w - s->width) / 2 + s->panX,
            y = viewport.top + (h - s->height) / 2 + s->panY;
        SetDIBitsToDevice(dc,
                          x,
                          y,
                          s->width,
                          s->height,
                          0,
                          0,
                          0,
                          s->height,
                          s->bitmap.data() + 54,
                          (const BITMAPINFO*)(s->bitmap.data() + 14),
                          DIB_RGB_COLORS);
    } else {
        SelectObject(dc, scui::windowFont(s->hwnd));
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(70, 70, 70));
        RECT text = viewport;
        text.left += scui::scale(s->hwnd, 32);
        text.right -= scui::scale(s->hwnd, 32);
        text.top += (viewport.bottom - viewport.top) / 3;
        DrawTextW(dc, s->message.c_str(), -1, &text, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
    }
    RestoreDC(dc, saved);
    EndPaint(s->hwnd, &ps);
}
struct Startup {
    const sc::Bytes& bytes;
    const std::wstring& label;
    int primary;
    SelectionContext* selection = nullptr;
};
inline LRESULT CALLBACK procedure(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    State* s = (State*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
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
            auto create = (CREATESTRUCTW*)lp;
            s->module = create->hInstance;
            HFONT font = scui::windowFont(hwnd);
            if (auto start = (Startup*)create->lpCreateParams) {
                s->selection = start->selection;
                s->followsSelection = s->selection != nullptr;
                if (!s->followsSelection) {
                    s->source = start->bytes;
                    s->sourceLabel = start->label;
                    s->sourcePrimary = start->primary;
                }
            }
            struct Button {
                int id, x, w;
                const wchar_t* text;
                bool radio;
            };
            for (const auto& b : {Button{rotateLeft, 12, 100, L"Rotate left", false},
                                  Button{rotateRight, 120, 100, L"Rotate right", false},
                                  Button{farZoom, 232, 60, L"Far", true},
                                  Button{mediumZoom, 300, 80, L"Medium", true},
                                  Button{nearZoom, 388, 60, L"Near", true},
                                  Button{centerView, 460, 82, L"Center", false},
                                  Button{layerMenu, 230, 80, L"Layers…", false},
                                  Button{closeView, 560, 78, L"Close", false}}) {
                DWORD style = WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                              (b.radio ? BS_AUTORADIOBUTTON : BS_PUSHBUTTON);
                if (b.id == farZoom)
                    style |= WS_GROUP;
                HWND control = CreateWindowExW(0,
                                               L"BUTTON",
                                               b.text,
                                               style,
                                               b.x,
                                               10,
                                               b.w,
                                               28,
                                               hwnd,
                                               (HMENU)(uintptr_t)b.id,
                                               s->module,
                                               nullptr);
                if (control)
                    SendMessageW(control, WM_SETFONT, (WPARAM)font, TRUE);
                if (b.id == closeView)
                    s->close = control;
            }
            scui::button(hwnd, L"Grid", grid, BS_AUTOCHECKBOX);
            scui::button(hwnd, L"Walls", walls, BS_AUTOCHECKBOX);
            scui::button(hwnd, L"Adult", person, BS_AUTOCHECKBOX);
            scui::button(hwnd, L"Reset", resetGuides);
            s->graphicLabel = CreateWindowExW(0,
                                              L"STATIC",
                                              L"Stored state",
                                              WS_CHILD | WS_VISIBLE,
                                              12,
                                              48,
                                              82,
                                              20,
                                              hwnd,
                                              nullptr,
                                              s->module,
                                              nullptr);
            s->graphics =
                CreateWindowExW(0,
                                L"COMBOBOX",
                                L"",
                                WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
                                100,
                                44,
                                210,
                                260,
                                hwnd,
                                (HMENU)(uintptr_t)graphicChoice,
                                s->module,
                                nullptr);
            s->label = CreateWindowExW(0,
                                       L"STATIC",
                                       L"",
                                       WS_CHILD | WS_VISIBLE | SS_PATHELLIPSIS | SS_NOPREFIX,
                                       322,
                                       46,
                                       300,
                                       22,
                                       hwnd,
                                       nullptr,
                                       s->module,
                                       nullptr);
            HWND exporter = CreateWindowExW(0,
                                            L"BUTTON",
                                            L"Export image…",
                                            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                            560,
                                            44,
                                            122,
                                            28,
                                            hwnd,
                                            (HMENU)(uintptr_t)exportImage,
                                            s->module,
                                            nullptr);
            sc::require(exporter != nullptr, "Cannot create the image export button");
            SendMessageW(exporter, WM_SETFONT, (WPARAM)font, TRUE);
            s->status = CreateWindowExW(0,
                                        L"STATIC",
                                        L"",
                                        WS_CHILD | WS_VISIBLE | SS_LEFTNOWORDWRAP | SS_NOPREFIX,
                                        12,
                                        400,
                                        600,
                                        22,
                                        hwnd,
                                        nullptr,
                                        s->module,
                                        nullptr);
            s->levelLabel = CreateWindowExW(0,
                                            L"STATIC",
                                            L"Storey",
                                            WS_CHILD | SS_NOPREFIX,
                                            12,
                                            84,
                                            82,
                                            20,
                                            hwnd,
                                            nullptr,
                                            s->module,
                                            nullptr);
            s->levelChoice = CreateWindowExW(0,
                                             L"COMBOBOX",
                                             L"",
                                             WS_CHILD | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
                                             100,
                                             80,
                                             210,
                                             260,
                                             hwnd,
                                             (HMENU)(uintptr_t)storeyChoice,
                                             s->module,
                                             nullptr);
            sc::require(s->levelLabel && s->levelChoice, "Cannot create the storey controls");
            for (HWND c :
                 {s->label, s->status, s->graphicLabel, s->graphics, s->levelLabel, s->levelChoice})
                if (c)
                    SendMessageW(c, WM_SETFONT, (WPARAM)font, TRUE);
            layout(s);
            reload(s);
            return 0;
        }
        if (msg == refreshMessage) {
            reload(s);
            return 0;
        }
        if (msg == WM_HELP) {
            sccuratorassist::show(hwnd, false, "objectgraphics");
            return TRUE;
        }
        if (msg == WM_COMMAND) {
            int id = LOWORD(wp);
            if (id == graphicChoice && HIWORD(wp) == CBN_SELCHANGE) {
                int item = int(SendMessageW(s->graphics, CB_GETCURSEL, 0, 0));
                if (item >= 0 && size_t(item) < s->states.size()) {
                    s->graphicState = s->states[size_t(item)].index;
                    loadState(s);
                }
            } else if (id == storeyChoice && HIWORD(wp) == CBN_SELCHANGE) {
                int item = int(SendMessageW(s->levelChoice, CB_GETCURSEL, 0, 0));
                if (item >= 0 && size_t(item) < s->levels.size()) {
                    s->level = s->levels[size_t(item)];
                    s->first = true;
                    populateStates(s, s->graphicState);
                    loadState(s);
                }
            } else if (id >= grid && id <= resetGuides && HIWORD(wp) == BN_CLICKED) {
                if (id == resetGuides) {
                    for (int n = grid; n <= person; ++n)
                        CheckDlgButton(hwnd, n, BST_UNCHECKED);
                    s->rotation = 0;
                    s->zoom = 3;
                }
                render(s);
            } else if (id == layerMenu)
                chooseLayers(s);
            else if (id == exportImage)
                saveImage(s);
            else if (id == closeView)
                DestroyWindow(hwnd);
            else if (id >= rotateLeft && id <= centerView)
                change(s, id);
            return 0;
        }
        if (msg == WM_PAINT) {
            paint(s);
            return 0;
        }
        if (msg == WM_ERASEBKGND)
            return 1;
        if (msg == WM_SIZE) {
            layout(s);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (msg == WM_GETMINMAXINFO) {
            RECT r{0, 0, scui::scale(hwnd, 650), scui::scale(hwnd, 360)};
            AdjustWindowRectExForDpi(&r, WS_OVERLAPPEDWINDOW, FALSE, 0, scui::windowDpi(hwnd));
            auto m = (MINMAXINFO*)lp;
            m->ptMinTrackSize = {r.right - r.left, r.bottom - r.top};
            return 0;
        }
        if (msg == WM_MOUSEWHEEL) {
            s->wheel += GET_WHEEL_DELTA_WPARAM(wp);
            while (abs(s->wheel) >= WHEEL_DELTA) {
                int delta = s->wheel > 0 ? 1 : -1;
                s->wheel -= delta * WHEEL_DELTA;
                s->zoom = std::max(1, std::min(3, s->zoom + delta));
                render(s);
            }
            SetFocus(hwnd);
            return 0;
        }
        if (msg == WM_LBUTTONDOWN && short(HIWORD(lp)) >= (s->levels.size() > 1 ? 112 : 76)) {
            s->dragging = true;
            s->lastX = short(LOWORD(lp));
            s->lastY = short(HIWORD(lp));
            SetCapture(hwnd);
            SetFocus(hwnd);
            return 0;
        }
        if (msg == WM_MOUSEMOVE && s->dragging) {
            int x = short(LOWORD(lp)), y = short(HIWORD(lp));
            s->panX += x - s->lastX;
            s->panY += y - s->lastY;
            s->lastX = x;
            s->lastY = y;
            InvalidateRect(hwnd, nullptr, FALSE);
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
        if (msg == WM_KEYDOWN) {
            if (wp == VK_F1) {
                sccuratorassist::show(hwnd, false, "objectgraphics");
                return 0;
            }
            if (wp == VK_ESCAPE) {
                DestroyWindow(hwnd);
                return 0;
            }
            if (wp == VK_LEFT) {
                change(s, rotateLeft);
                return 0;
            }
            if (wp == VK_RIGHT) {
                change(s, rotateRight);
                return 0;
            }
            if (wp >= '1' && wp <= '3') {
                change(s, farZoom + int(wp - '1'));
                return 0;
            }
            if (wp == 'C') {
                change(s, centerView);
                return 0;
            }
        }
    } catch (const std::exception& e) {
        if (msg == WM_CREATE)
            return -1;
        s->parts.clear();
        s->layers.clear();
        s->bitmap.clear();
        s->image = sc::Image();
        EnableWindow(GetDlgItem(hwnd, exportImage), FALSE);
        s->message = L"The viewer could not complete this view.\n\n" + wide(e.what());
        s->loadFailure = s->message;
        InvalidateRect(hwnd, nullptr, FALSE);
    }
    if (msg == WM_NCDESTROY) {
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        if (s->selection && s->selection->window == hwnd)
            s->selection->window = nullptr;
        delete s;
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
inline HWND create(HWND owner, HINSTANCE module, Startup* startup = nullptr) {
    WNDCLASSEXW cls{};
    cls.cbSize = sizeof(cls);
    cls.style = CS_HREDRAW | CS_VREDRAW;
    cls.lpfnWndProc = scui::dpiWindowProcedure<procedure>;
    cls.hInstance = module;
    cls.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    cls.lpszClassName = L"TheSims1CatalogCuratorViewer16";
    sc::require(RegisterClassExW(&cls) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS,
                "Cannot initialize the object viewer");
    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    RECT work{0, 0, 1024, 768};
    if (GetMonitorInfoW(MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST), &monitor))
        work = monitor.rcWork;
    int w = std::min(scui::scale(owner, 820), int(work.right - work.left) - 32),
        h = std::min(scui::scale(owner, 680), int(work.bottom - work.top) - 32);
    HWND result = CreateWindowExW(0,
                                  cls.lpszClassName,
                                  L"The Sims 1 Catalog Curator - Object viewer",
                                  WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                  work.left + 16,
                                  work.top + 16,
                                  w,
                                  h,
                                  owner,
                                  nullptr,
                                  module,
                                  startup);
    sc::require(IsWindow(result), "Cannot open the object viewer");
    HICON icon = (HICON)SendMessageW(owner, WM_GETICON, ICON_SMALL, 0);
    if (icon)
        SendMessageW(result, WM_SETICON, ICON_SMALL, (LPARAM)icon);
    return result;
}
inline void activate(HWND hwnd) {
    ShowWindow(hwnd, SW_SHOWNORMAL);
    SetForegroundWindow(hwnd);
    SetFocus(hwnd);
}
inline void show(SelectionContext& context, HWND owner, HINSTANCE module) {
    sc::require(available(context), "Select an object thumbnail before opening the viewer");
    if (!IsWindow(context.window)) {
        Startup start{context.input, context.label, context.primary, &context};
        context.window = create(owner, module, &start);
    }
    activate(context.window);
}
inline HWND showSnapshot(HWND owner,
                         HINSTANCE module,
                         const sc::Bytes& bytes,
                         const std::wstring& label,
                         int primary,
                         HWND previous = nullptr) {
    wchar_t type[80]{};
    bool existing = IsWindow(previous) && GetWindow(previous, GW_OWNER) == owner &&
                    GetClassNameW(previous, type, 80) &&
                    !wcscmp(type, L"TheSims1CatalogCuratorViewer16");
    if (!existing) {
        Startup startup{bytes, label, primary};
        previous = create(owner, module, &startup);
    }
    activate(previous);
    return previous;
}
} // namespace scviewer
