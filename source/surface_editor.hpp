/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include "surface_viewer.hpp"
#include "help_about.hpp"
namespace scsurfaceedit {
using namespace scui;
enum {
    Name = 501,
    Cost,
    Description,
    Language,
    ReadOnly,
    AllText,
    AllPrice,
    View,
    Export,
    Save,
    Cancel
};
struct Draft {
    std::wstring name, description, cost;
    bool operator==(const Draft& v) const {
        return name == v.name && description == v.description && cost == v.cost;
    }
};
struct State {
    HWND hwnd = nullptr, name = nullptr, cost = nullptr, description = nullptr, language = nullptr,
         readonly = nullptr, allText = nullptr, allPrice = nullptr, note = nullptr,
         preview = nullptr;
    HWND nameLabel = nullptr, priceLabel = nullptr, languageLabel = nullptr, priceNote = nullptr,
         descriptionLabel = nullptr, previewLabel = nullptr;
    std::unique_ptr<scsurface::Document> doc;
    sc::Bytes imageEdits;
    std::wstring path;
    std::vector<uint8_t> languages;
    std::map<uint8_t, Draft> originals, staged;
    uint8_t current = 1;
    Preview image;
    bool initial = true, dirty = false, saved = false, wasReadonly = false;
    HWND viewer = nullptr;
};
inline void stage(State* s) {
    s->staged[s->current] = {text(s->name), text(s->description), text(s->cost)};
}
inline void showLanguage(State* s) {
    int i = int(SendMessageW(s->language, CB_GETCURSEL, 0, 0));
    if (i < 0 || size_t(i) >= s->languages.size())
        return;
    s->current = s->languages[size_t(i)];
    auto& d = s->staged[s->current];
    bool before = s->initial;
    s->initial = true;
    SetWindowTextW(s->name, d.name.c_str());
    SetWindowTextW(s->description, d.description.c_str());
    SetWindowTextW(s->cost, d.cost.c_str());
    s->initial = before;
}
inline void layout(State* s) {
    auto size = client(s->hwnd);
    auto r = sclayout::surfaceEditor(size.cx, size.cy);
    HWND c[] = {s->nameLabel,
                s->name,
                s->priceLabel,
                s->cost,
                s->languageLabel,
                s->language,
                s->readonly,
                s->allText,
                s->allPrice,
                s->priceNote,
                s->descriptionLabel,
                s->description,
                s->previewLabel,
                s->preview,
                s->note,
                GetDlgItem(s->hwnd, View),
                GetDlgItem(s->hwnd, Export),
                GetDlgItem(s->hwnd, Save),
                GetDlgItem(s->hwnd, Cancel)};
    for (size_t i = 0; i < std::size(c); i++) {
        auto b = r[i];
        if (i == sclayout::SurfaceLanguage)
            b.h = 280;
        place(c[i], b);
    }
}
inline void create(State* s) {
    auto hwnd = s->hwnd;
    s->nameLabel = label(hwnd, L"Name");
    s->name = edit(hwnd, Name);
    limit(s->name, 65535);
    s->priceLabel = label(hwnd, L"Price (§)");
    s->cost = edit(hwnd, Cost, ES_NUMBER);
    limit(s->cost, 10);
    s->languageLabel = label(hwnd, L"Catalog language");
    s->language =
        control(hwnd, L"COMBOBOX", L"", Language, WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL);
    s->readonly = button(hwnd, L"Read only", ReadOnly, BS_AUTOCHECKBOX);
    s->allText =
        button(hwnd, L"Use this name and description for all languages", AllText, BS_AUTOCHECKBOX);
    s->allPrice = button(hwnd, L"Use this price for all languages", AllPrice, BS_AUTOCHECKBOX);
    s->priceNote = label(hwnd,
                         L"Price is stored with each translation. Changing it may also affect the "
                         L"in-game catalog order.");
    s->descriptionLabel = label(hwnd, L"Description");
    s->description =
        control(hwnd,
                L"EDIT",
                L"",
                Description,
                WS_TABSTOP | ES_MULTILINE | ES_WANTRETURN | ES_AUTOVSCROLL | WS_VSCROLL,
                WS_EX_CLIENTEDGE);
    limit(s->description, 65535);
    s->previewLabel = label(hwnd, L"Stored image");
    s->preview = preview(hwnd, 0, &s->image);
    s->note = label(hwnd,
                    L"Save writes this file and keeps a recovery copy outside the game folder. "
                    L"Browsing does not change files.");
    button(hwnd, s->doc->kind == sccontent::Kind::Walls ? L"View Wall…" : L"View Floor…", View);
    button(hwnd, L"Export image…", Export);
    button(hwnd, L"Save", Save, BS_DEFPUSHBUTTON);
    button(hwnd, L"Cancel", Cancel);
    SendMessageW(s->readonly, BM_SETCHECK, s->wasReadonly ? BST_CHECKED : BST_UNCHECKED, 0);
    auto t = s->doc->strings();
    s->languages = s->doc->languages();
    for (auto l : s->languages) {
        auto c = s->doc->catalog(l);
        auto cp = codepage(t.format, l);
        s->originals[l] = {wide(c.name, cp), wide(c.description, cp), std::to_wstring(c.cost)};
        auto name = languageName(l);
        SendMessageW(s->language, CB_ADDSTRING, 0, (LPARAM)name.c_str());
    }
    s->staged = s->originals;
    auto preferred =
        std::find(s->languages.begin(), s->languages.end(), s->doc->preferredLanguage());
    SendMessageW(s->language, CB_SETCURSEL, preferred - s->languages.begin(), 0);
    showLanguage(s);
    try {
        s->image.bmp = sc::nativeBitmap(s->doc->image());
    } catch (const std::exception& e) {
        s->image.message = wide(e.what());
        EnableWindow(GetDlgItem(hwnd, Export), FALSE);
    }
    layout(s);
    s->initial = false;
}
inline void save(State* s) {
    sc::require(!scsurfaceview::hasStagedImages(s->viewer, s->hwnd),
                "Apply or discard the staged images in the viewer before saving.");
    stage(s);
    bool allText = SendMessageW(s->allText, BM_GETCHECK, 0, 0) == BST_CHECKED,
         allPrice = SendMessageW(s->allPrice, BM_GETCHECK, 0, 0) == BST_CHECKED;
    auto shared = s->staged.at(s->current);
    auto table = s->doc->strings();
    std::vector<scsurface::Edit> changes;
    for (auto l : s->languages) {
        auto value = s->staged.at(l);
        if (allText) {
            value.name = shared.name;
            value.description = shared.description;
        }
        if (allPrice)
            value.cost = shared.cost;
        if (value == s->originals.at(l))
            continue;
        auto cp = codepage(table.format, l);
        changes.push_back({l,
                           narrow(value.name, cp),
                           narrow(value.description, cp),
                           scsurface::price(narrow(value.cost, 1252))});
    }
    auto updated = s->imageEdits.empty()
                       ? s->doc->edit(changes)
                       : scsurface::Document(s->imageEdits, s->doc->kind).edit(changes);
    bool readOnly = SendMessageW(s->readonly, BM_GETCHECK, 0, 0) == BST_CHECKED;
    scfiles::LockedIff file(s->path);
    auto result = scfiles::replaceBytes(file, s->doc->original, updated, readOnly);
    s->saved = result.changed;
    s->dirty = false;
    if (result.changed)
        MessageBoxW(s->hwnd,
                    result.backup.empty()
                        ? L"File read-only setting updated."
                        : L"Saved. A backup of the previous file is kept outside the game folder.",
                    L"The Sims 1 Catalog Curator",
                    MB_OK | MB_ICONINFORMATION);
    DestroyWindow(s->hwnd);
}
inline LRESULT CALLBACK procedure(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto s = (State*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (msg == WM_NCCREATE) {
        s = (State*)((CREATESTRUCTW*)lp)->lpCreateParams;
        s->hwnd = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)s);
    }
    if (!s)
        return DefWindowProcW(hwnd, msg, wp, lp);
    try {
        if (msg == WM_CREATE) {
            create(s);
            return 0;
        }
        if (msg == WM_SIZE) {
            if (s->note)
                layout(s);
            return 0;
        }
        if (msg == WM_HELP) {
            sccuratorassist::show(hwnd, false, "surfaces");
            return TRUE;
        }
        if (msg == WM_GETMINMAXINFO) {
            auto m = (MINMAXINFO*)lp;
            m->ptMinTrackSize = {scale(hwnd, 800), scale(hwnd, 600)};
            return 0;
        }
        if (msg == WM_COMMAND) {
            int id = LOWORD(wp), event = HIWORD(wp);
            if (id == Language && event == CBN_SELCHANGE) {
                stage(s);
                showLanguage(s);
                return 0;
            }
            if (id == Save) {
                save(s);
                return 0;
            }
            if (id == Cancel || id == IDCANCEL) {
                SendMessageW(hwnd, WM_CLOSE, 0, 0);
                return 0;
            }
            if (id == View) {
                if (scsurfaceview::viewerState(s->viewer) &&
                    GetWindow(s->viewer, GW_OWNER) == hwnd) {
                    ShowWindow(s->viewer, SW_SHOWNORMAL);
                    SetForegroundWindow(s->viewer);
                } else {
                    auto apply = [s](sc::Bytes images) {
                        s->imageEdits = std::move(images);
                        s->dirty = true;
                        SetWindowTextW(s->note,
                                       L"Images staged. Save to write the file and keep a "
                                       L"recovery copy.");
                    };
                    const auto& bytes = s->imageEdits.empty() ? s->doc->original : s->imageEdits;
                    s->viewer =
                        scsurfaceview::show(hwnd, bytes, s->doc->kind, text(s->name), L"", apply);
                }
                return 0;
            }
            if (id == Export) {
                auto image = s->doc->image();
                auto frame = s->doc->preferredFrame();
                auto name = scimageexport::suggestedName(
                    scfiles::basename(s->path), 0, int(frame.index), frame.zoom);
                scexportwin::save(hwnd, image, name, L"Export wall or floor image");
                return 0;
            }
            if (!s->initial &&
                (((id == Name || id == Description || id == Cost) && event == EN_CHANGE) ||
                 ((id == ReadOnly || id == AllText || id == AllPrice) && event == BN_CLICKED)))
                s->dirty = true;
            return 0;
        }
        if (msg == WM_CLOSE) {
            if ((s->dirty || scsurfaceview::hasStagedImages(s->viewer, hwnd)) &&
                MessageBoxW(hwnd,
                            L"Discard your unsaved edits?",
                            L"Close wall/floor editor?",
                            MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDYES)
                return 0;
            DestroyWindow(hwnd);
            return 0;
        }
    } catch (const std::exception& e) {
        error(hwnd, e);
        if (msg == WM_CREATE)
            return -1;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
inline bool
show(HWND owner, const std::wstring& path, const sc::Bytes& bytes, sccontent::Kind kind) {
    State s;
    s.path = path;
    s.doc = std::make_unique<scsurface::Document>(bytes, kind);
    scfiles::LockedIff file(path);
    sc::require(file.bytes() == bytes, "The file changed. Refresh before editing.");
    s.wasReadonly = file.readonly();
    WNDCLASSEXW c{};
    c.cbSize = sizeof(c);
    c.lpfnWndProc = scui::dpiWindowProcedure<procedure>;
    c.hInstance = instance;
    c.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    c.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    c.lpszClassName = L"CatalogCuratorSurfaceEditor13";
    sc::require(RegisterClassExW(&c) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS,
                "Cannot create the wall/floor editor");
    auto r = windowPlacement(owner, 920, 680);
    auto title =
        std::wstring(L"Edit ") + sccontent::singular(kind) + L" — " + scfiles::basename(path);
    HWND window = CreateWindowExW(WS_EX_CONTROLPARENT,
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
                                  &s);
    sc::require(IsWindow(window), "Cannot open the wall/floor editor");
    EnableWindow(owner, FALSE);
    ShowWindow(window, SW_SHOW);
    SetFocus(s.name);
    MSG m{};
    while (IsWindow(window)) {
        int result = GetMessageW(&m, nullptr, 0, 0);
        if (result <= 0) {
            DestroyWindow(window);
            if (result == 0)
                PostQuitMessage(int(m.wParam));
            break;
        }
        bool child = m.hwnd == window || IsChild(window, m.hwnd);
        if (!sccuratorassist::route(m) && !scsurfaceview::route(m) &&
            (!child || !IsDialogMessageW(window, &m))) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    if (IsWindow(owner)) {
        EnableWindow(owner, TRUE);
        SetForegroundWindow(owner);
    }
    return s.saved;
}
} // namespace scsurfaceedit
