/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include "win_ui.hpp"
#include "previews.hpp"
#include "object_viewer.hpp"
#include "interaction_editor.hpp"
#include "category_ui.hpp"
#include "presets_ui.hpp"

namespace sceditor {
using namespace scui;
using namespace sccategoryui;
enum {
    Name = 2001,
    Cost,
    Description,
    Language,
    AllLanguages,
    Disabled,
    ReadOnly,
    Tabs,
    Save,
    Cancel,
    ViewObject,
    Interactions,
    Presets,
    FirstList = 2100
};
struct State {
    HWND hwnd = nullptr, name = nullptr, cost = nullptr, description = nullptr, language = nullptr,
         all = nullptr, disabled = nullptr, readonly = nullptr, tabs = nullptr, note = nullptr,
         help = nullptr, preview = nullptr;
    HWND nameLabel = nullptr, costLabel = nullptr, languageLabel = nullptr,
         descriptionLabel = nullptr, viewer = nullptr;
    std::unique_ptr<sccatalog::Document> doc;
    sc::Bytes diskOriginal;
    std::wstring path;
    uint16_t primary = 0;
    bool initial = true, dirty = false, saved = false, wasReadonly = false, textAvailable = false;
    std::optional<sccatalog::StringTable> strings;
    std::vector<uint8_t> languages;
    uint8_t currentLanguage = 1;
    std::map<uint8_t, std::pair<std::wstring, std::wstring>> originals, staged;
    std::vector<Category> groups;
    Preview image;
};
inline void subcategories(State* s, bool userEdit = false) {
    auto &function = s->groups[1], &sub = s->groups[2];
    uint16_t mask = selection(function) & 255, value = selection(sub);
    if (userEdit && sub.activeFunction != scpresets::firstFunction(mask))
        value &= 0xff00;
    setSubcategories(sub, mask);
    fill(sub, value);
    EnableWindow(sub.list, mask != 0 && s->doc->has(s->primary, sccatalog::Subcategory));
}
inline void stage(State* s) {
    if (s->textAvailable)
        s->staged[s->currentLanguage] = {text(s->name), text(s->description)};
}
inline void showLanguage(State* s) {
    int selected = int(SendMessageW(s->language, CB_GETCURSEL, 0, 0));
    if (selected < 0 || size_t(selected) >= s->languages.size())
        return;
    s->currentLanguage = s->languages[size_t(selected)];
    auto& entry = s->staged[s->currentLanguage];
    bool before = s->initial;
    s->initial = true;
    SetWindowTextW(s->name, entry.first.c_str());
    SetWindowTextW(s->description, entry.second.c_str());
    s->initial = before;
}
inline void layout(State* s) {
    auto size = client(s->hwnd);
    auto r = sclayout::editor(size.cx, size.cy);
    HWND controls[] = {s->nameLabel,
                       s->name,
                       s->costLabel,
                       s->cost,
                       s->languageLabel,
                       s->language,
                       s->readonly,
                       s->disabled,
                       s->all,
                       s->descriptionLabel,
                       s->description,
                       s->preview,
                       s->note,
                       s->tabs,
                       s->help,
                       GetDlgItem(s->hwnd, ViewObject),
                       GetDlgItem(s->hwnd, Interactions),
                       GetDlgItem(s->hwnd, Presets),
                       GetDlgItem(s->hwnd, Save),
                       GetDlgItem(s->hwnd, Cancel)};
    for (size_t i = 0; i < r.size(); i++) {
        auto rectangle = r[i];
        if (i == sclayout::Language)
            rectangle.h = 280;
        place(controls[i], rectangle);
    }
    int active = TabCtrl_GetCurSel(s->tabs);
    std::vector<Category*> visible;
    for (auto& group : s->groups) {
        bool show = group.tab == active;
        ShowWindow(group.label, show ? SW_SHOW : SW_HIDE);
        ShowWindow(group.list, show ? SW_SHOW : SW_HIDE);
        if (show)
            visible.push_back(&group);
    }
    int columns = int(visible.size());
    for (int i = 0; i < columns; i++) {
        place(visible[i]->label, sclayout::category(r[sclayout::Tab], columns, i, true));
        place(visible[i]->list, sclayout::category(r[sclayout::Tab], columns, i, false));
    }
}
inline void create(State* s) {
    if (s->diskOriginal.empty())
        s->diskOriginal = s->doc->original;
    auto hwnd = s->hwnd;
    s->nameLabel = label(hwnd, L"Name");
    s->name = edit(hwnd, Name);
    limit(s->name, 65535);
    s->costLabel = label(hwnd, L"Price (§)");
    s->cost = edit(hwnd, Cost, ES_NUMBER);
    limit(s->cost, 5);
    s->languageLabel = label(hwnd, L"Catalog language");
    s->language =
        control(hwnd, L"COMBOBOX", L"", Language, WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL);
    s->readonly = button(hwnd, L"Read only", ReadOnly, BS_AUTOCHECKBOX);
    s->disabled = button(hwnd, L"Disabled", Disabled, BS_AUTOCHECKBOX);
    s->all = button(
        hwnd, L"Use this name and description for all languages", AllLanguages, BS_AUTOCHECKBOX);
    s->descriptionLabel = label(hwnd, L"Description");
    s->description =
        control(hwnd,
                L"EDIT",
                L"",
                Description,
                WS_TABSTOP | ES_MULTILINE | ES_WANTRETURN | ES_AUTOVSCROLL | WS_VSCROLL,
                WS_EX_CLIENTEDGE);
    limit(s->description, 65535);
    s->preview = preview(hwnd, 0, &s->image);
    s->note =
        label(hwnd, L"Saving updates the IFF and keeps a recovery copy outside the game folder.");
    s->tabs = control(hwnd, WC_TABCONTROLW, L"", Tabs, WS_TABSTOP);
    int index = 0;
    for (const wchar_t* name : {L"Rooms and buy mode", L"Build mode", L"Lot areas"}) {
        TCITEMW item{};
        item.mask = TCIF_TEXT;
        item.pszText = (LPWSTR)name;
        TabCtrl_InsertItem(s->tabs, index++, &item);
    }
    s->help = label(
        hwnd,
        L"Click entries to toggle them. The first selected function determines the subcategories.");
    s->groups = sccategoryui::definitions();
    for (size_t i = 0; i < s->groups.size(); i++) {
        auto& g = s->groups[i];
        g.label = label(hwnd, g.title);
        g.list = control(hwnd,
                         L"LISTBOX",
                         L"",
                         FirstList + int(i),
                         WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT |
                             (g.enumeration ? 0 : LBS_MULTIPLESEL),
                         WS_EX_CLIENTEDGE);
        g.original = s->doc->value(s->primary, g.field);
        fill(g, g.original);
        EnableWindow(g.list, s->doc->has(s->primary, g.field));
    }
    // The subcategory control is initially empty. Restore its complete original
    // word before deriving names from the selected function category.
    s->groups[2].known = 0;
    subcategories(s);
    button(hwnd, L"View object…", ViewObject);
    button(hwnd, L"Edit interactions…", Interactions);
    button(hwnd, L"Presets…", Presets);
    button(hwnd, L"Save object", Save, BS_DEFPUSHBUTTON);
    button(hwnd, L"Cancel", Cancel);
    SetWindowTextW(s->cost, std::to_wstring(s->doc->value(s->primary, sccatalog::Price)).c_str());
    SendMessageW(s->disabled,
                 BM_SETCHECK,
                 (s->doc->value(s->primary, sccatalog::Disabled) & 1) ? BST_CHECKED : BST_UNCHECKED,
                 0);
    SendMessageW(s->readonly, BM_SETCHECK, s->wasReadonly ? BST_CHECKED : BST_UNCHECKED, 0);
    try {
        sc::require(!s->doc->sharedStrings(s->primary),
                    "Catalog text is shared by multiple objects; text editing is disabled.");
        s->strings = s->doc->strings(s->primary);
        for (auto l : s->strings->languages()) {
            auto keys = s->strings->indexes(l);
            if (keys.size() < 2)
                continue;
            UINT cp = codepage(s->strings->format, l);
            s->originals[l] = {wide(s->strings->records[keys[0]].value, cp),
                               wide(s->strings->records[keys[1]].value, cp)};
            s->languages.push_back(l);
            auto name = languageName(l);
            SendMessageW(s->language, CB_ADDSTRING, 0, (LPARAM)name.c_str());
        }
        sc::require(!s->languages.empty(), "No complete name / description pairs in this catalog");
        s->staged = s->originals;
        s->textAvailable = true;
        auto english = std::find(s->languages.begin(), s->languages.end(), uint8_t(1));
        int position = english == s->languages.end() ? 0 : int(english - s->languages.begin());
        SendMessageW(s->language, CB_SETCURSEL, position, 0);
        showLanguage(s);
    } catch (const std::exception& e) {
        SetWindowTextW(s->note, wide(e.what()).c_str());
        for (HWND c : {s->name, s->description, s->language, s->all})
            EnableWindow(c, FALSE);
    }
    try {
        s->image.bmp = sc::nativeBitmap(scpreview::image(*s->doc, s->primary));
    } catch (const std::exception&) {
        s->image.message = L"No preview available. Catalog editing is still available.";
    }
    layout(s);
    s->initial = false;
}
inline void stageInteractions(State* s, sc::Bytes updated) {
    if (updated == s->doc->original)
        return;
    auto next = std::make_unique<sccatalog::Document>(std::move(updated));
    next->object(s->primary);
    s->doc = std::move(next);
    s->dirty = true;
}
inline scpresets::Settings categoryValues(State* s) {
    scpresets::Settings values{};
    for (size_t i = 0; i < values.size(); i++)
        values[i] = selection(s->groups[i]);
    return values;
}
inline unsigned categoryFields(State* s) {
    unsigned fields = 0;
    for (size_t i = 0; i < scpresets::fields.size(); i++)
        if (s->doc->has(s->primary, scpresets::fields[i]))
            fields |= 1u << i;
    return fields;
}
inline void stagePreset(State* s, const scpresets::Settings& values) {
    if (categoryValues(s) == values)
        return;
    bool before = s->initial;
    s->initial = true;
    for (size_t i = 0; i < values.size(); i++)
        fill(s->groups[i], values[i]);
    s->groups[2].known = 0;
    subcategories(s);
    s->initial = before;
    s->dirty = true;
}
inline void save(State* s) {
    stage(s);
    auto price = text(s->cost);
    sc::require(
        !price.empty() && price.size() <= 5 &&
            std::all_of(price.begin(), price.end(), [](wchar_t c) { return c >= '0' && c <= '9'; }),
        "Enter a price from 0 to 65535");
    auto number = std::stoul(price);
    sc::require(number <= 65535, "Enter a price from 0 to 65535");
    sccatalog::Changes changes;
    changes.words[sccatalog::Price] = uint16_t(number);
    uint16_t oldDisabled = s->doc->value(s->primary, sccatalog::Disabled);
    changes.words[sccatalog::Disabled] = uint16_t(
        (oldDisabled & ~1) | (SendMessageW(s->disabled, BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0));
    for (const auto& g : s->groups)
        if (s->doc->has(s->primary, g.field))
            changes.words[g.field] = selection(g);
    if (s->textAvailable) {
        bool all = SendMessageW(s->all, BM_GETCHECK, 0, 0) == BST_CHECKED;
        auto current = s->staged[s->currentLanguage];
        for (auto l : s->languages) {
            auto value = all ? current : s->staged[l];
            if (value == s->originals[l])
                continue;
            UINT cp = codepage(s->strings->format, l);
            changes.text.push_back({l, narrow(value.first, cp), narrow(value.second, cp)});
        }
    }
    auto updated = s->doc->edit(s->primary, changes);
    bool readonly = SendMessageW(s->readonly, BM_GETCHECK, 0, 0) == BST_CHECKED;
    scfiles::LockedIff file(s->path);
    auto result = scfiles::replaceBytes(file, s->diskOriginal, updated, readonly);
    s->saved = true;
    s->dirty = false;
    if (result.changed)
        MessageBoxW(
            s->hwnd,
            result.backup.empty()
                ? L"File read-only setting updated."
                : L"Object saved. A backup of the previous file is kept outside the game folder.",
            L"The Sims 1 Catalog Curator",
            MB_OK | MB_ICONINFORMATION);
    DestroyWindow(s->hwnd);
}
inline LRESULT CALLBACK procedure(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    State* s = (State*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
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
        if (msg == WM_HELP) {
            sccuratorassist::show(hwnd, false, "catalog");
            return TRUE;
        }
        if (msg == WM_SIZE) {
            if (s->tabs)
                layout(s);
            return 0;
        }
        if (msg == WM_GETMINMAXINFO) {
            auto m = (MINMAXINFO*)lp;
            m->ptMinTrackSize = {scale(hwnd, 800), scale(hwnd, 600)};
            return 0;
        }
        if (msg == WM_NOTIFY && ((NMHDR*)lp)->idFrom == Tabs &&
            ((NMHDR*)lp)->code == TCN_SELCHANGE) {
            layout(s);
            return 0;
        }
        if (msg == WM_COMMAND) {
            int id = LOWORD(wp), event = HIWORD(wp);
            if (id == Presets) {
                scpresets::Settings values;
                if (scpresetsui::show(hwnd, categoryValues(s), categoryFields(s), values))
                    stagePreset(s, values);
                return 0;
            }
            if (id == Interactions) {
                sc::Bytes updated;
                if (scinteractionui::show(hwnd, s->path, s->doc->original, s->primary, updated))
                    stageInteractions(s, std::move(updated));
                return 0;
            }
            if (id == ViewObject) {
                auto name = text(s->name);
                if (name.empty())
                    name = scfiles::basename(s->path);
                s->viewer = scviewer::showSnapshot(
                    hwnd, instance, s->doc->original, name, s->primary, s->viewer);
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
            if (id == Language && event == CBN_SELCHANGE) {
                stage(s);
                showLanguage(s);
                return 0;
            }
            if (!s->initial && ((id >= Name && id <= ReadOnly && event == EN_CHANGE) ||
                                (id >= AllLanguages && id <= ReadOnly && event == BN_CLICKED) ||
                                (id >= FirstList && event == LBN_SELCHANGE))) {
                s->dirty = true;
                if (id >= FirstList && size_t(id - FirstList) < s->groups.size() &&
                    event == LBN_SELCHANGE) {
                    sccategoryui::changed(s->groups[size_t(id - FirstList)]);
                    if (id == FirstList + 1)
                        subcategories(s, true);
                }
            }
            return 0;
        }
        if (msg == WM_CLOSE) {
            if (s->dirty && MessageBoxW(hwnd,
                                        L"Discard your unsaved edits?",
                                        L"Close object editor?",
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
inline bool show(HWND owner, const std::wstring& path, const sc::Bytes& file, uint16_t primary) {
    State s;
    s.path = path;
    s.primary = primary;
    s.doc = std::make_unique<sccatalog::Document>(file);
    scfiles::LockedIff lock(path);
    sc::require(lock.bytes() == file, "The IFF changed. Refresh the folder before editing.");
    s.wasReadonly = lock.readonly();
    WNDCLASSEXW c{};
    c.cbSize = sizeof(c);
    c.lpfnWndProc = scui::dpiWindowProcedure<procedure>;
    c.hInstance = instance;
    c.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    c.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    c.lpszClassName = L"CatalogCuratorEditor10";
    sc::require(RegisterClassExW(&c) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS,
                "Cannot create the object editor");
    std::wstring title = L"Edit object — " + scfiles::basename(path);
    RECT r;
    GetWindowRect(owner, &r);
    HWND window = CreateWindowExW(WS_EX_CONTROLPARENT,
                                  c.lpszClassName,
                                  title.c_str(),
                                  WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                  r.left + 20,
                                  r.top + 20,
                                  scale(owner, 960),
                                  scale(owner, 700),
                                  owner,
                                  nullptr,
                                  instance,
                                  &s);
    sc::require(window != nullptr, "Cannot open the object editor");
    EnableWindow(owner, FALSE);
    ShowWindow(window, SW_SHOW);
    SetForegroundWindow(window);
    SetFocus(s.name);
    MSG message{};
    while (IsWindow(window)) {
        int result = GetMessageW(&message, nullptr, 0, 0);
        if (result <= 0) {
            DestroyWindow(window);
            if (result == 0)
                PostQuitMessage(int(message.wParam));
            break;
        }
        bool editorMessage = message.hwnd == window || IsChild(window, message.hwnd);
        if (!sccuratorassist::route(message) &&
            (!editorMessage || !IsDialogMessageW(window, &message))) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    if (IsWindow(owner)) {
        EnableWindow(owner, TRUE);
        SetForegroundWindow(owner);
    }
    return s.saved;
}
} // namespace sceditor
