/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include "category_ui.hpp"
#include "presets_store.hpp"
#include "help_about.hpp"
namespace scpresetsui {
using namespace scui;
using sccategoryui::Category;
enum {
    Presets = 7001,
    Groups,
    Use,
    Close,
    SaveDraft,
    SaveCurrent,
    Update,
    Rename,
    Delete,
    Help,
    FirstField = 7100
};
struct NameState {
    HWND hwnd = nullptr, caption = nullptr, edit = nullptr;
    std::wstring value;
    bool accepted = false;
};
inline LRESULT CALLBACK nameProcedure(HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
    auto s = (NameState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (message == WM_NCCREATE) {
        s = (NameState*)((CREATESTRUCTW*)lp)->lpCreateParams;
        s->hwnd = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)s);
    }
    if (!s)
        return DefWindowProcW(hwnd, message, wp, lp);
    try {
        if (message == WM_CREATE) {
            s->caption = scui::label(hwnd, L"Preset name");
            s->edit = edit(hwnd, 101);
            limit(s->edit, 96);
            SetWindowTextW(s->edit, s->value.c_str());
            button(hwnd, L"Save", IDOK, BS_DEFPUSHBUTTON);
            button(hwnd, L"Cancel", IDCANCEL);
            layoutNameDialog(s->caption, s->edit);
            return 0;
        }
        if (message == WM_SIZE) {
            layoutNameDialog(s->caption, s->edit);
            return 0;
        }
        if (message == WM_COMMAND) {
            if (LOWORD(wp) == IDOK) {
                auto value = text(s->edit);
                while (!value.empty() && value.front() == L' ')
                    value.erase(value.begin());
                while (!value.empty() && value.back() == L' ')
                    value.pop_back();
                sc::require(scpresets::validName(narrow(value)),
                            "Enter a nonempty preset name of up to 96 characters, without control "
                            "characters");
                s->value = std::move(value);
                s->accepted = true;
                DestroyWindow(hwnd);
                return 0;
            }
            if (LOWORD(wp) == IDCANCEL) {
                DestroyWindow(hwnd);
                return 0;
            }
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
    return DefWindowProcW(hwnd, message, wp, lp);
}
inline bool nameDialog(HWND owner, std::wstring& name, const wchar_t* title) {
    NameState s;
    s.value = name;
    WNDCLASSEXW c{};
    c.cbSize = sizeof(c);
    c.hInstance = instance;
    c.lpfnWndProc = scui::dpiWindowProcedure<nameProcedure>;
    c.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    c.lpszClassName = L"CuratorPresetName19";
    sc::require(RegisterClassExW(&c) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS,
                "Cannot initialize the preset name dialog");
    RECT r;
    GetWindowRect(owner, &r);
    HWND window = CreateWindowExW(WS_EX_CONTROLPARENT,
                                  c.lpszClassName,
                                  title,
                                  WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
                                  r.left + 30,
                                  r.top + 30,
                                  scale(owner, 464),
                                  scale(owner, 162),
                                  owner,
                                  nullptr,
                                  instance,
                                  &s);
    sc::require(IsWindow(window), "Cannot open the preset name dialog");
    EnableWindow(owner, FALSE);
    ShowWindow(window, SW_SHOW);
    SetFocus(s.edit);
    SendMessageW(s.edit, EM_SETSEL, 0, -1);
    MSG m{};
    while (IsWindow(window)) {
        int result = GetMessageW(&m, nullptr, 0, 0);
        if (result <= 0) {
            DestroyWindow(window);
            if (!result)
                PostQuitMessage(int(m.wParam));
            break;
        }
        if (!sccuratorassist::route(m) &&
            !((m.hwnd == window || IsChild(window, m.hwnd)) && IsDialogMessageW(window, &m))) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    if (IsWindow(owner)) {
        EnableWindow(owner, TRUE);
        SetForegroundWindow(owner);
    }
    if (s.accepted)
        name = std::move(s.value);
    return s.accepted;
}
struct State {
    HWND hwnd = nullptr, note = nullptr, presetLabel = nullptr, presets = nullptr,
         groupLabel = nullptr, groups = nullptr, valuesLabel = nullptr, previewLabel = nullptr,
         preview = nullptr, status = nullptr;
    std::vector<Category> categories;
    std::vector<scpresets::Preset> recipes;
    scpresetstore::Snapshot library;
    scpresets::Settings input{}, output{};
    scpresets::Preset draft;
    size_t selected = 0;
    unsigned group = 0, checked = 0, fieldsPresent = 511;
    bool initial = true, used = false, writable = true, managementOnly = false;
    std::wstring storeDirectory;
};
inline std::wstring describeField(size_t field, const scpresets::Settings& values) {
    auto categories = sccategoryui::definitions();
    auto& category = categories[field];
    if (field == 2) {
        int bit = -1;
        for (int i = 0; i < 8; i++)
            if ((values[1] & 255) == (1u << i))
                bit = i;
        category.subFunction = bit;
        if (bit >= 0)
            category.names = sccategoryui::subs[size_t(bit)];
        else
            for (int i = 0; i < 16; i++)
                category.names.push_back(L"Flag " + std::to_wstring(i + 1));
    }
    if (category.enumeration)
        return values[field] < category.names.size()
                   ? category.names[values[field]]
                   : L"Stored value " + std::to_wstring(values[field]);
    std::wstring result;
    for (size_t i = 0; i < category.names.size(); i++)
        if (values[field] & category.flag(i)) {
            if (!result.empty())
                result += L", ";
            result += category.names[i];
        }
    return result.empty() ? L"None" : result;
}
inline std::wstring describe(unsigned group, const scpresets::Settings& values, unsigned present) {
    std::wstring result;
    for (size_t i = 0; i < scpresets::fields.size(); i++)
        if (scpresets::groupFor(i) == group && (present & (1u << i))) {
            if (!result.empty())
                result += L" / ";
            result += describeField(i, values);
        }
    return result;
}
inline bool custom(State* s) {
    return s->selected > 0 && s->selected <= s->recipes.size() &&
           !s->recipes[s->selected - 1].starter;
}
inline void refreshPreview(State* s) {
    std::wstring body;
    if (s->managementOnly) {
        if (!s->checked)
            body = L"Choose the groups to store in this preset, then customize their values above. "
                   L"Save draft as creates a custom recipe.\r\n\r\nNo object is opened or changed "
                   L"in this manager.";
        else {
            for (unsigned group = 0; group < 8; group++)
                if (s->checked & (1u << group))
                    body += wide(scpresets::groupNames[group]) + L"\r\n" +
                            describe(group, s->draft.values, s->fieldsPresent) + L"\r\n\r\n";
            body += L"These groups define the saved recipe. Use Save draft as for a new custom "
                    L"preset, or Update custom preset to replace the selected custom recipe. No "
                    L"IFF is changed.";
        }
    } else if (!s->checked)
        body = L"Choose the category groups you want to replace. Nothing is applied "
               L"automatically.\r\n\r\nYou can customize proposed values above before using them, "
               L"then keep editing in the object editor afterward.";
    else {
        auto after = scpresets::apply(s->input, s->draft, s->checked, s->fieldsPresent);
        for (unsigned group = 0; group < 8; group++)
            if (s->checked & (1u << group))
                body += wide(scpresets::groupNames[group]) + L"\r\nCurrent: " +
                        describe(group, s->input, s->fieldsPresent) + L"\r\nProposed: " +
                        describe(group, after, s->fieldsPresent) + L"\r\n\r\n";
        body += L"Unselected groups keep your manual settings. Unrecognized bits are preserved. "
                L"Save object in the parent editor is the step that writes the IFF.";
    }
    SetWindowTextW(s->preview, body.c_str());
    EnableWindow(GetDlgItem(s->hwnd, Use), !s->managementOnly && s->checked != 0);
    EnableWindow(GetDlgItem(s->hwnd, SaveDraft), s->writable && s->checked);
    EnableWindow(GetDlgItem(s->hwnd, SaveCurrent),
                 s->managementOnly || (s->writable && s->checked));
    EnableWindow(GetDlgItem(s->hwnd, Update), s->writable && custom(s) && s->checked);
    for (int id : {Rename, Delete})
        EnableWindow(GetDlgItem(s->hwnd, id), s->writable && custom(s));
}
inline void layout(State* s) {
    auto size = client(s->hwnd);
    auto r = sclayout::presets(size.cx, size.cy);
    HWND controls[] = {s->note,
                       s->presetLabel,
                       s->presets,
                       s->groupLabel,
                       s->groups,
                       s->valuesLabel,
                       s->previewLabel,
                       s->preview,
                       s->status,
                       GetDlgItem(s->hwnd, SaveDraft),
                       GetDlgItem(s->hwnd, SaveCurrent),
                       GetDlgItem(s->hwnd, Update),
                       GetDlgItem(s->hwnd, Rename),
                       GetDlgItem(s->hwnd, Delete),
                       GetDlgItem(s->hwnd, Help),
                       GetDlgItem(s->hwnd, Use),
                       GetDlgItem(s->hwnd, Close)};
    for (size_t i = 0; i < r.size(); i++)
        place(controls[i], r[i]);
    std::vector<Category*> shown;
    for (size_t i = 0; i < s->categories.size(); i++) {
        bool visible = scpresets::groupFor(i) == s->group;
        ShowWindow(s->categories[i].label, visible ? SW_SHOW : SW_HIDE);
        ShowWindow(s->categories[i].list, visible ? SW_SHOW : SW_HIDE);
        if (visible)
            shown.push_back(&s->categories[i]);
    }
    for (size_t i = 0; i < shown.size(); i++) {
        place(shown[i]->label, sclayout::presetCategory(size.cx, int(shown.size()), int(i), true));
        place(shown[i]->list, sclayout::presetCategory(size.cx, int(shown.size()), int(i), false));
    }
}
inline void fillFields(State* s) {
    bool before = s->initial;
    s->initial = true;
    unsigned function = s->draft.values[1] & 255;
    int bit = -1;
    for (int i = 0; i < 8; i++)
        if (function == (1u << i))
            bit = i;
    auto& sub = s->categories[2];
    sub.subFunction = bit;
    sub.names.clear();
    if (bit >= 0)
        sub.names = sccategoryui::subs[size_t(bit)];
    else
        for (int i = 0; i < 16; i++)
            sub.names.push_back(L"Subcategory flag " + std::to_wstring(i + 1));
    for (size_t i = 0; i < s->categories.size(); i++) {
        sccategoryui::fill(s->categories[i], s->draft.values[i]);
        EnableWindow(s->categories[i].list, (s->fieldsPresent & (1u << i)) && (i != 2 || function));
    }
    s->initial = before;
    layout(s);
}
inline void fillRecipes(State* s, uint32_t selectedId = 0) {
    s->initial = true;
    s->recipes = scpresets::starters();
    s->recipes.insert(s->recipes.end(), s->library.presets.begin(), s->library.presets.end());
    SendMessageW(s->presets, LB_RESETCONTENT, 0, 0);
    SendMessageW(
        s->presets,
        LB_ADDSTRING,
        0,
        (LPARAM)(s->managementOnly ? L"New preset (blank values)" : L"Current values (no preset)"));
    s->selected = 0;
    for (size_t i = 0; i < s->recipes.size(); i++) {
        auto label = (s->recipes[i].starter ? L"" : L"Custom: ") + wide(s->recipes[i].name);
        SendMessageW(s->presets, LB_ADDSTRING, 0, (LPARAM)label.c_str());
        if (selectedId && s->recipes[i].id == selectedId)
            s->selected = i + 1;
    }
    SendMessageW(s->presets, LB_SETCURSEL, s->selected, 0);
    s->initial = false;
}
inline void choose(State* s) {
    int selected = int(SendMessageW(s->presets, LB_GETCURSEL, 0, 0));
    if (selected < 0 || size_t(selected) > s->recipes.size())
        return;
    s->selected = size_t(selected);
    s->draft = {};
    s->draft.values = s->input;
    s->draft.groups = scpresets::availableGroups(s->fieldsPresent);
    if (s->selected) {
        const auto& recipe = s->recipes[s->selected - 1];
        unsigned available = recipe.groups & s->draft.groups;
        if (available)
            s->draft.values = scpresets::apply(s->input, recipe, available, s->fieldsPresent);
    }
    s->initial = true;
    s->checked = s->managementOnly && s->selected
                     ? (s->recipes[s->selected - 1].groups & s->draft.groups)
                     : 0;
    for (int i = 0; i < 8; i++)
        ListView_SetCheckState(s->groups, i, (s->checked & (1u << i)) != 0);
    s->initial = false;
    fillFields(s);
    refreshPreview(s);
}
inline void librarySave(State* s,
                        std::vector<scpresets::Preset> presets,
                        uint32_t selected = 0,
                        bool reload = true) {
    unsigned checked = s->checked;
    s->library = scpresetstore::save(s->library, presets, s->storeDirectory);
    fillRecipes(s, selected);
    if (reload) {
        choose(s);
        if (selected) {
            s->checked = checked & s->draft.groups;
            s->initial = true;
            for (int i = 0; i < 8; i++)
                ListView_SetCheckState(s->groups, i, (s->checked & (1u << i)) != 0);
            s->initial = false;
        }
    }
    SetWindowTextW(s->status, L"Custom preset library saved. The object IFF has not been changed.");
    refreshPreview(s);
}
inline void saveAs(State* s, bool fromCurrent) {
    sc::require(!fromCurrent || !s->managementOnly,
                "Open an object to capture its current categories");
    sc::require(s->checked, "Select the category groups to include in your preset");
    std::wstring name;
    if (!nameDialog(s->hwnd,
                    name,
                    fromCurrent ? L"Save current categories as a preset"
                                : L"Save draft as a preset") ||
        !IsWindow(s->hwnd))
        return;
    scpresets::Preset preset;
    preset.id = scpresets::nextId(s->library.presets);
    preset.name = narrow(name);
    preset.groups = s->checked;
    preset.values = scpresets::capture(fromCurrent ? s->input : s->draft.values);
    auto presets = s->library.presets;
    presets.push_back(preset);
    librarySave(s, std::move(presets), preset.id);
}
inline void manage(State* s, int command) {
    sc::require(s->writable && custom(s), "Choose a custom preset to manage");
    auto selected = s->recipes[s->selected - 1];
    auto presets = s->library.presets;
    auto found = std::find_if(presets.begin(), presets.end(), [&](const auto& preset) {
        return preset.id == selected.id;
    });
    sc::require(found != presets.end(), "The custom preset is no longer available");
    if (command == Rename) {
        auto name = wide(found->name);
        if (!nameDialog(s->hwnd, name, L"Rename custom preset") || !IsWindow(s->hwnd))
            return;
        found->name = narrow(name);
    } else {
        auto question = command == Delete
                            ? L"Delete this custom preset? This does not change any IFF.\r\n\r\n"
                            : L"Replace this custom preset with the selected draft groups?\r\n\r\n";
        int answer = MessageBoxW(s->hwnd,
                                 (std::wstring(question) + wide(found->name)).c_str(),
                                 L"Custom preset",
                                 MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION);
        if (!IsWindow(s->hwnd) || answer != IDYES)
            return;
        if (command == Delete)
            presets.erase(found);
        else {
            found->groups = s->checked;
            found->values = scpresets::capture(s->draft.values);
        }
    }
    librarySave(s, std::move(presets), command == Delete ? 0 : selected.id, command != Rename);
}
inline void create(State* s) {
    auto hwnd = s->hwnd;
    s->note = label(hwnd,
                    s->managementOnly
                        ? L"Manage your preset library without opening an object. Choose stored "
                          L"groups, customize values, and save custom recipes. No IFF is changed."
                        : L"Optional: choose a recipe, select groups and review the proposed "
                          L"values. Use selected groups stages them; Save object writes the IFF.");
    s->presetLabel = label(hwnd, L"Presets");
    s->presets = control(hwnd,
                         L"LISTBOX",
                         L"",
                         Presets,
                         WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
                         WS_EX_CLIENTEDGE);
    s->groupLabel = label(
        hwnd, s->managementOnly ? L"Groups stored in this preset" : L"Groups to include / replace");
    s->groups =
        control(hwnd,
                WC_LISTVIEWW,
                L"",
                Groups,
                WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_NOCOLUMNHEADER,
                WS_EX_CLIENTEDGE);
    ListView_SetExtendedListViewStyle(
        s->groups, LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    LVCOLUMNW column{};
    column.mask = LVCF_WIDTH;
    column.cx = scale(hwnd, 214);
    ListView_InsertColumn(s->groups, 0, &column);
    unsigned available = scpresets::availableGroups(s->fieldsPresent);
    for (unsigned i = 0; i < 8; i++) {
        auto text = wide(scpresets::groupNames[i]);
        if (!(available & (1u << i)))
            text += L" (unavailable)";
        LVITEMW item{};
        item.mask = LVIF_TEXT;
        item.iItem = int(i);
        item.pszText = text.data();
        ListView_InsertItem(s->groups, &item);
    }
    ListView_SetItemState(s->groups, 0, LVIS_SELECTED, LVIS_SELECTED);
    s->valuesLabel =
        label(hwnd, s->managementOnly ? L"Edit preset values" : L"Customize proposed values");
    s->previewLabel =
        label(hwnd, s->managementOnly ? L"Preset contents" : L"Before / after preview");
    s->preview = control(hwnd,
                         L"EDIT",
                         L"",
                         0,
                         WS_TABSTOP | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
                         WS_EX_CLIENTEDGE);
    limit(s->preview, 65535);
    s->status = label(hwnd,
                      s->managementOnly
                          ? L"Preset library only. To apply a recipe, open an object's editor."
                          : L"Opening or choosing a preset does not change the object.");
    button(hwnd, L"Save draft as…", SaveDraft);
    button(hwnd, s->managementOnly ? L"New blank preset" : L"Save current as…", SaveCurrent);
    button(hwnd, L"Update custom preset…", Update);
    button(hwnd, L"Rename…", Rename);
    button(hwnd, L"Delete…", Delete);
    button(hwnd, L"Preset help", Help);
    button(hwnd, L"Use selected groups", Use, s->managementOnly ? BS_PUSHBUTTON : BS_DEFPUSHBUTTON);
    button(hwnd, L"Close", Close, s->managementOnly ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON);
    if (s->managementOnly)
        ShowWindow(GetDlgItem(hwnd, Use), SW_HIDE);
    s->categories = sccategoryui::definitions();
    for (size_t i = 0; i < s->categories.size(); i++) {
        auto& category = s->categories[i];
        category.label = label(hwnd, category.title);
        category.list = control(hwnd,
                                L"LISTBOX",
                                L"",
                                FirstField + int(i),
                                WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT |
                                    (category.enumeration ? 0 : LBS_MULTIPLESEL),
                                WS_EX_CLIENTEDGE);
    }
    try {
        s->library = scpresetstore::load(s->storeDirectory);
    } catch (const std::exception& e) {
        s->writable = false;
        SetWindowTextW(s->status, wide(e.what()).c_str());
    }
    fillRecipes(s);
    choose(s);
    s->initial = false;
}
inline LRESULT CALLBACK procedure(HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
    auto s = (State*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (message == WM_NCCREATE) {
        s = (State*)((CREATESTRUCTW*)lp)->lpCreateParams;
        s->hwnd = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)s);
    }
    if (!s)
        return DefWindowProcW(hwnd, message, wp, lp);
    try {
        if (message == WM_CREATE) {
            create(s);
            return 0;
        }
        if (message == WM_SIZE) {
            if (s->preview)
                layout(s);
            return 0;
        }
        if (message == WM_GETMINMAXINFO) {
            auto m = (MINMAXINFO*)lp;
            m->ptMinTrackSize = {scale(hwnd, 840), scale(hwnd, 640)};
            return 0;
        }
        if (message == WM_NOTIFY && !s->initial) {
            auto notification = (NMHDR*)lp;
            if (notification->idFrom == Groups && notification->code == LVN_ITEMCHANGED) {
                auto item = (NMLISTVIEW*)lp;
                if (item->iItem >= 0 && item->iItem < 8) {
                    s->initial = true;
                    unsigned group = unsigned(item->iItem);
                    if (!(scpresets::availableGroups(s->fieldsPresent) & (1u << group)))
                        ListView_SetCheckState(s->groups, item->iItem, FALSE);
                    s->checked = 0;
                    for (int i = 0; i < 8; i++)
                        if (ListView_GetCheckState(s->groups, i))
                            s->checked |= 1u << i;
                    s->initial = false;
                    if (item->uNewState & LVIS_SELECTED) {
                        s->group = group;
                        layout(s);
                    }
                    refreshPreview(s);
                }
                return 0;
            }
        }
        if (message == WM_COMMAND) {
            int id = LOWORD(wp), event = HIWORD(wp);
            if (id == Close || id == IDCANCEL) {
                DestroyWindow(hwnd);
                return 0;
            }
            if (id == Help) {
                sccuratorassist::show(hwnd, false, "presets");
                return 0;
            }
            if (s->initial)
                return 0;
            if (id == Presets && event == LBN_SELCHANGE) {
                choose(s);
                return 0;
            }
            if (id >= FirstField && id < FirstField + 9 && event == LBN_SELCHANGE) {
                size_t field = size_t(id - FirstField);
                s->draft.values[field] = sccategoryui::selection(s->categories[field]);
                if (field == 1) {
                    s->draft.values[2] = sccategoryui::selection(s->categories[2]);
                    fillFields(s);
                }
                unsigned group = scpresets::groupFor(field);
                s->initial = true;
                ListView_SetCheckState(s->groups, int(group), TRUE);
                s->checked |= 1u << group;
                s->initial = false;
                refreshPreview(s);
                return 0;
            }
            if (id == Use) {
                sc::require(!s->managementOnly, "Apply presets from an object's editor");
                s->output = scpresets::apply(s->input, s->draft, s->checked, s->fieldsPresent);
                s->used = s->output != s->input;
                DestroyWindow(hwnd);
                return 0;
            }
            if (id == SaveCurrent && s->managementOnly) {
                SendMessageW(s->presets, LB_SETCURSEL, 0, 0);
                choose(s);
                SetWindowTextW(
                    s->status,
                    L"Blank draft ready. Choose stored groups and values, then Save draft as.");
                return 0;
            }
            if (id == SaveDraft || id == SaveCurrent) {
                saveAs(s, id == SaveCurrent);
                return 0;
            }
            if (id == Update || id == Rename || id == Delete) {
                manage(s, id);
                return 0;
            }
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
    return DefWindowProcW(hwnd, message, wp, lp);
}
inline bool show(HWND owner,
                 const scpresets::Settings& current,
                 unsigned present,
                 scpresets::Settings& output,
                 bool managementOnly = false) {
    State s;
    s.input = current;
    s.fieldsPresent = present;
    s.managementOnly = managementOnly;
    WNDCLASSEXW c{};
    c.cbSize = sizeof(c);
    c.lpfnWndProc = scui::dpiWindowProcedure<procedure>;
    c.hInstance = instance;
    c.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    c.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    c.lpszClassName = L"CuratorPresets19";
    sc::require(RegisterClassExW(&c) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS,
                "Cannot initialize the presets window");
    auto r = windowPlacement(owner, 1000, 700);
    HWND window = CreateWindowExW(WS_EX_CONTROLPARENT,
                                  c.lpszClassName,
                                  managementOnly ? L"Manage categorization presets"
                                                 : L"Optional categorization presets",
                                  WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                  r.left,
                                  r.top,
                                  r.right - r.left,
                                  r.bottom - r.top,
                                  owner,
                                  nullptr,
                                  instance,
                                  &s);
    sc::require(IsWindow(window), "Cannot open the presets window");
    EnableWindow(owner, FALSE);
    ShowWindow(window, SW_SHOW);
    SetFocus(s.presets);
    MSG m{};
    while (IsWindow(window)) {
        int result = GetMessageW(&m, nullptr, 0, 0);
        if (result <= 0) {
            DestroyWindow(window);
            if (!result)
                PostQuitMessage(int(m.wParam));
            break;
        }
        if (!sccuratorassist::route(m) &&
            !((m.hwnd == window || IsChild(window, m.hwnd)) && IsDialogMessageW(window, &m))) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    if (IsWindow(owner)) {
        EnableWindow(owner, TRUE);
        SetForegroundWindow(owner);
    }
    if (s.used)
        output = s.output;
    return s.used;
}
inline void showManager(HWND owner) {
    scpresets::Settings blank{}, unused;
    show(owner, blank, 511, unused, true);
}
} // namespace scpresetsui
