/* SPDX-License-Identifier: MPL-2.0
 * Main-window browsing/selection controller.
 * Owns discovery, grid identity mapping and preview refresh; content mutations
 * are dispatched separately by main_commands.hpp.
 */
#pragma once
#include "main_state.hpp"
#include "selection_policy.hpp"
#include <set>

namespace app {
inline void refresh(State* s);
inline std::wstring join(const std::wstring& folder, const std::wstring& name) {
    return folder + ((folder.empty() || folder.back() != L'\\') ? L"\\" : L"") + name;
}
inline void status(State* s, const std::wstring& value) {
    SetWindowTextW(s->status, value.c_str());
}
inline void actions(State* s) {
    EnableWindow(GetDlgItem(s->hwnd, GoBack), !s->back.empty());
    EnableWindow(GetDlgItem(s->hwnd, GoForward), !s->forward.empty());
    int count = ListView_GetSelectedCount(s->list);
    bool selected = count > 0 && s->selected >= 0 && size_t(s->selected) < s->items.size(),
         local = selected && !s->archive,
         valid = selected && (s->doc != nullptr || s->surface != nullptr || s->graphics != nullptr),
         objects = s->kind == sccontent::Kind::Objects;
    bool editable = s->doc != nullptr;
    if (s->surface)
        try {
            s->surface->languages();
            editable = true;
        } catch (const std::exception&) {
        }
    auto editTitle = s->archive                          ? L"Extract file…"
                     : s->graphics                       ? L"Catalog unavailable"
                     : objects                           ? L"Edit object…"
                     : s->kind == sccontent::Kind::Walls ? L"Edit wall…"
                                                         : L"Edit floor…";
    EnableWindow(GetDlgItem(s->hwnd, EditObject), selected && (s->archive || editable));
    auto title = s->archive && count > 1 ? L"Extract " + std::to_wstring(count) + L" files…"
                                         : std::wstring(editTitle);
    SetWindowTextW(GetDlgItem(s->hwnd, EditObject), title.c_str());
    SetWindowTextW(GetDlgItem(s->hwnd, ViewObject),
                   objects                             ? L"View object…"
                   : s->kind == sccontent::Kind::Walls ? L"View Wall…"
                                                       : L"View Floor…");
    SetWindowTextW(GetDlgItem(s->hwnd, SaveThumbnail),
                   objects ? L"Save thumbnail" : L"Export image…");
    SetWindowTextW(GetDlgItem(s->hwnd, DeleteIff),
                   count > 1 ? L"Delete selected…"
                   : objects ? L"Delete IFF…"
                             : L"Delete file…");
    EnableWindow(GetDlgItem(s->hwnd, ViewObject), valid);
    EnableWindow(GetDlgItem(s->hwnd, SaveThumbnail),
                 objects ? (local && s->doc && s->doc->objects.size() == 1)
                         : (s->surface && !s->image.bmp.empty()));
    bool selectedLocal = count > 0 && !s->archive;
    EnableWindow(GetDlgItem(s->hwnd, DeleteIff), selectedLocal);
    EnableWindow(s->object,
                 (s->doc && s->doc->objects.size() > 1) ||
                     (s->graphics && s->graphics->states.size() > 1));
    EnableMenuItem(
        GetMenu(s->hwnd), MoveFile, MF_BYCOMMAND | (selectedLocal ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(GetMenu(s->hwnd),
                   CreateFolder,
                   MF_BYCOMMAND | (!s->archive && !s->current.empty() ? MF_ENABLED : MF_GRAYED));
    for (int id : {SetSelectedReadOnly, ClearSelectedReadOnly})
        EnableMenuItem(
            GetMenu(s->hwnd), id, MF_BYCOMMAND | (selectedLocal ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(GetMenu(s->hwnd),
                   SelectAllFiles,
                   MF_BYCOMMAND | (ListView_GetItemCount(s->list) ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(
        GetMenu(s->hwnd), ClearSelectedFiles, MF_BYCOMMAND | (count ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(
        GetMenu(s->hwnd), DeleteIff, MF_BYCOMMAND | (selectedLocal ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(GetMenu(s->hwnd), FindIDs, MF_BYCOMMAND | (objects ? MF_ENABLED : MF_GRAYED));
    bool batchReady = !s->action && !s->loading && !s->archive && !s->current.empty();
    auto type = std::wstring(sccontent::wideExtension(s->kind));
    auto setTitle = L"Set all " + type + L" files in folder read-only…",
         clearTitle = L"Clear read-only on all " + type + L" files in folder…";
    ModifyMenuW(GetMenu(s->hwnd),
                SetAllReadOnly,
                MF_BYCOMMAND | MF_STRING,
                SetAllReadOnly,
                setTitle.c_str());
    ModifyMenuW(GetMenu(s->hwnd),
                ClearAllReadOnly,
                MF_BYCOMMAND | MF_STRING,
                ClearAllReadOnly,
                clearTitle.c_str());
    for (int id : {SetAllReadOnly, ClearAllReadOnly})
        EnableMenuItem(GetMenu(s->hwnd), id, MF_BYCOMMAND | (batchReady ? MF_ENABLED : MF_GRAYED));
}
inline std::wstring objectName(const sccatalog::Document& doc, uint16_t id) {
    try {
        auto table = doc.strings(id);
        auto languages = table.languages();
        uint8_t l = std::find(languages.begin(), languages.end(), uint8_t(1)) != languages.end()
                        ? 1
                        : languages.at(0);
        auto keys = table.indexes(l);
        if (!keys.empty())
            return wide(table.records[keys[0]].value, codepage(table.format, l));
    } catch (const std::exception&) {
    }
    auto name = doc.object(id).label;
    return name.empty() ? L"Object " + std::to_wstring(id) : wide(name, 1252);
}
inline void clearSelection(State* s) {
    s->selected = -1;
    s->primary = 0;
    s->selectedPath.clear();
    s->selectedBytes.clear();
    s->doc.reset();
    s->surface.reset();
    s->graphics.reset();
    s->image.bmp.clear();
    s->image.message = std::wstring(L"Select a ") + sccontent::singular(s->kind);
    SendMessageW(s->object, CB_RESETCONTENT, 0, 0);
    SetWindowTextW(s->objectLabel,
                   s->kind == sccontent::Kind::Objects
                       ? L"Selected object (an IFF may contain more than one)"
                       : L"Selected wall or floor file");
    SetWindowTextW(s->details, L"");
    SetWindowTextW(s->description, L"");
    SetWindowTextW(s->badge, L"");
    InvalidateRect(s->badge, nullptr, TRUE);
    scviewer::clear(s->viewerSelection);
    InvalidateRect(s->preview, nullptr, TRUE);
    actions(s);
}
inline void showSurface(State* s) {
    auto name = scfiles::basename(s->selectedPath);
    std::wstring details = name, description;
    try {
        auto l = s->surface->preferredLanguage();
        auto c = s->surface->catalog(l);
        auto t = s->surface->strings();
        auto cp = codepage(t.format, l);
        name = wide(c.name, cp);
        description = wide(c.description, cp);
        details = name + L"  ·  §" + std::to_wstring(c.cost);
    } catch (const std::exception& e) {
        description = wide(e.what());
    }
    SetWindowTextW(s->details, details.c_str());
    SetWindowTextW(s->description, description.c_str());
    SendMessageW(s->object, CB_ADDSTRING, 0, (LPARAM)name.c_str());
    SendMessageW(s->object, CB_SETCURSEL, 0, 0);
    SetWindowLongPtrW(s->badge, GWLP_USERDATA, 0);
    SetWindowTextW(s->badge,
                   s->kind == sccontent::Kind::Walls ? L"Wall covering (.wll)"
                                                     : L"Floor covering (.flr)");
    InvalidateRect(s->badge, nullptr, TRUE);
    scviewer::clear(s->viewerSelection);
    try {
        s->image.bmp = sc::nativeBitmap(s->surface->image());
        s->image.message.clear();
        status(s,
               std::wstring(L"Showing a stored image. ") +
                   (s->kind == sccontent::Kind::Walls ? L"View Wall" : L"View Floor") +
                   L" opens available zooms and frames; Export image saves PNG or BMP.");
    } catch (const std::exception& e) {
        s->image.bmp.clear();
        s->image.message = L"Stored image unavailable";
        status(s, wide(e.what()));
    }
    if (s->archive)
        status(s, L"FAR archive: read-only browsing. Extract this file before editing it.");
    InvalidateRect(s->preview, nullptr, TRUE);
    actions(s);
}
inline void showGraphics(State* s) {
    int index = int(SendMessageW(s->object, CB_GETCURSEL, 0, 0));
    if (!s->graphics || index < 0 || size_t(index) >= s->graphics->states.size())
        return;
    auto group = s->graphics->states[size_t(index)].index;
    auto name = scfiles::basename(s->selectedPath);
    std::wstring description =
        L"No active OBJD object definition is stored. Catalog editing and thumbnail writing are "
        L"unavailable; stored graphics can be viewed and exported.";
    try {
        auto t = s->graphics->strings();
        auto languages = t.languages();
        sc::require(!languages.empty(), "No catalog language");
        auto l = std::find(languages.begin(), languages.end(), uint8_t(1)) != languages.end()
                     ? uint8_t(1)
                     : languages.front();
        auto keys = t.indexes(l);
        if (!keys.empty())
            name = wide(t.records[keys[0]].value, codepage(t.format, l));
        if (keys.size() > 1)
            description =
                wide(t.records[keys[1]].value, codepage(t.format, l)) + L"\r\n\r\n" + description;
    } catch (const std::exception&) {
    }
    auto details = name + L" — graphics-only group " + std::to_wstring(group);
    SetWindowTextW(s->details, details.c_str());
    SetWindowTextW(s->description, description.c_str());
    SetWindowTextW(s->badge, L"Graphics-only IFF: no active object definition");
    SetWindowLongPtrW(s->badge, GWLP_USERDATA, 0);
    InvalidateRect(s->badge, nullptr, TRUE);
    try {
        bool embedded = false;
        s->image.bmp = sc::nativeBitmap(s->graphics->thumbnail(&embedded, group));
        s->image.message.clear();
        status(s,
               embedded ? L"Showing a stored catalog image. This file has no active object "
                          L"definition; catalog editing is unavailable."
                        : L"Read-only stored-graphics preview. View object opens its angles/zooms "
                          L"and image export; catalog editing is unavailable.");
    } catch (const std::exception& e) {
        s->image.bmp.clear();
        s->image.message = L"Stored graphics unavailable";
        status(s, wide(e.what()));
    }
    scviewer::select(s->viewerSelection, s->selectedBytes, name, group);
    InvalidateRect(s->preview, nullptr, TRUE);
    actions(s);
}
inline void showObject(State* s) {
    if (!s->doc)
        return;
    int index = int(SendMessageW(s->object, CB_GETCURSEL, 0, 0));
    if (index < 0 || size_t(index) >= s->doc->objects.size())
        return;
    s->primary = s->doc->objects[size_t(index)].id;
    auto caption = L"Object " + std::to_wstring(index + 1) + L" of " +
                   std::to_wstring(s->doc->objects.size()) + L"   |   " + s->selectedPath;
    SetWindowTextW(s->objectLabel, caption.c_str());
    auto name = objectName(*s->doc, s->primary);
    std::wstring info =
        name + L"  ·  §" + std::to_wstring(s->doc->value(s->primary, sccatalog::Price));
    if (s->doc->value(s->primary, sccatalog::Disabled) & 1)
        info += L"  ·  Disabled";
    SetWindowTextW(s->details, info.c_str());
    try {
        auto table = s->doc->strings(s->primary);
        auto languages = table.languages();
        uint8_t l = std::find(languages.begin(), languages.end(), uint8_t(1)) != languages.end()
                        ? 1
                        : languages.at(0);
        auto keys = table.indexes(l);
        sc::require(keys.size() >= 2, "No catalog description");
        auto value = wide(table.records[keys[1]].value, codepage(table.format, l));
        SetWindowTextW(s->description, value.c_str());
    } catch (const std::exception& e) {
        SetWindowTextW(s->description, wide(e.what()).c_str());
    }
    const wchar_t* packs[] = {L"",
                              L"Livin' Large",
                              L"House Party",
                              L"Hot Date",
                              L"Vacation",
                              L"The Sims Deluxe",
                              L"Unleashed",
                              L"Superstar",
                              L"Makin' Magic"};
    unsigned pack = s->doc->expansionCheck();
    std::wstring badge = pack ? std::wstring(L"Expansion check: ") + packs[pack]
                              : L"Expansion requirement: not determined";
    SetWindowLongPtrW(s->badge, GWLP_USERDATA, LONG_PTR(pack));
    SetWindowTextW(s->badge, badge.c_str());
    InvalidateRect(s->badge, nullptr, TRUE);
    try {
        bool embedded = false, estimated = false;
        s->image.bmp =
            sc::nativeBitmap(scpreview::image(*s->doc, s->primary, &embedded, &estimated));
        s->image.message.clear();
        status(s,
               estimated ? L"Approximate preview. Use View object to adjust dynamic layers."
               : embedded
                   ? L"Showing an embedded catalog image. Use View object to inspect sprites."
                   : L"Preview generated from the object’s stored sprites. "
                     L"Saving requires a verified static preview.");
    } catch (const std::exception& e) {
        s->image.bmp.clear();
        s->image.message = L"Preview unavailable";
        status(s, L"Catalog editing is available. Preview: " + wide(e.what()));
    }
    if (s->archive)
        status(s, L"FAR archive is read-only. Use View object for sprites. Extract to edit.");
    scviewer::select(s->viewerSelection, s->selectedBytes, name, s->primary);
    InvalidateRect(s->preview, nullptr, TRUE);
    actions(s);
}
inline void select(State* s, int index) {
    if (index < 0 || size_t(index) >= s->items.size()) {
        clearSelection(s);
        return;
    }
    s->selected = index;
    s->scanKeep.clear();
    auto& item = s->items[size_t(index)];
    s->selectedPath = item.path;
    s->doc.reset();
    s->surface.reset();
    s->graphics.reset();
    s->selectedBytes.clear();
    SetWindowTextW(s->objectLabel, item.path.c_str());
    SendMessageW(s->object, CB_RESETCONTENT, 0, 0);
    try {
        s->selectedBytes =
            s->archive ? s->archive->entry(size_t(item.archiveIndex)) : load(item.path);
        if (s->kind != sccontent::Kind::Objects) {
            s->surface = std::make_unique<scsurface::Document>(s->selectedBytes, s->kind);
            showSurface(s);
            return;
        }
        if (scgraphics::eligible(s->selectedBytes)) {
            s->graphics = std::make_unique<scgraphics::Document>(s->selectedBytes);
            for (auto g : s->graphics->states) {
                auto label = L"DGRP " + std::to_wstring(g.index) + L": " + wide(g.label, 1252);
                SendMessageW(s->object, CB_ADDSTRING, 0, (LPARAM)label.c_str());
            }
            SendMessageW(s->object, CB_SETCURSEL, 0, 0);
            showGraphics(s);
            return;
        }
        s->doc = std::make_unique<sccatalog::Document>(s->selectedBytes);
        for (const auto& object : s->doc->objects) {
            auto name = objectName(*s->doc, object.id) + L" [" + std::to_wstring(object.id) + L"]";
            SendMessageW(s->object, CB_ADDSTRING, 0, (LPARAM)name.c_str());
        }
        SendMessageW(s->object, CB_SETCURSEL, 0, 0);
        showObject(s);
    } catch (const std::exception& e) {
        s->doc.reset();
        s->surface.reset();
        s->graphics.reset();
        scviewer::clear(s->viewerSelection);
        s->image.bmp.clear();
        s->image.message = L"No supported preview";
        SetWindowTextW(s->details, item.name.c_str());
        SetWindowTextW(s->description, wide(e.what()).c_str());
        SetWindowTextW(s->badge, L"");
        status(s, L"This file cannot be edited by this preview build.");
        InvalidateRect(s->preview, nullptr, TRUE);
        actions(s);
    }
}
inline std::vector<int> selectedItems(State* s) {
    std::vector<int> ids;
    for (int row = -1; (row = ListView_GetNextItem(s->list, row, LVNI_SELECTED)) >= 0;) {
        LVITEMW item{};
        item.mask = LVIF_PARAM;
        item.iItem = row;
        if (ListView_GetItem(s->list, &item) && item.lParam >= 0 &&
            size_t(item.lParam) < s->items.size())
            ids.push_back(int(item.lParam));
    }
    return ids;
}
inline int selectedRow(State* s) {
    auto selected = selectedItems(s);
    int row = ListView_GetNextItem(s->list, -1, LVNI_FOCUSED);
    LVITEMW item{};
    item.mask = LVIF_PARAM;
    item.iItem = row;
    int focused = row >= 0 && ListView_GetItem(s->list, &item) ? int(item.lParam) : -1;
    return scselection::active(selected, focused);
}
inline std::wstring query(State* s) {
    auto value = text(s->filter);
    CharLowerBuffW(value.data(), DWORD(value.size()));
    return value;
}
inline int addRow(State* s, size_t index, const std::wstring& filter) {
    auto& item = s->items[index];
    auto search = item.name + L" " + item.relative;
    CharLowerBuffW(search.data(), DWORD(search.size()));
    if (!filter.empty() && search.find(filter) == std::wstring::npos)
        return -1;
    auto name = item.display.empty() ? item.name : item.display;
    LVITEMW row{};
    row.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_PARAM;
    row.iItem = ListView_GetItemCount(s->list);
    row.pszText = name.data();
    row.iImage = item.image;
    row.lParam = LPARAM(index);
    int result = ListView_InsertItem(s->list, &row);
    if (index < s->rowForItem.size())
        s->rowForItem[index] = result;
    return result;
}
inline int CALLBACK compareItems(LPARAM a, LPARAM b, LPARAM context) {
    auto s = (State*)context;
    if (size_t(a) >= s->items.size() || size_t(b) >= s->items.size())
        return 0;
    const auto &left = s->items[size_t(a)], &right = s->items[size_t(b)];
    int name = _wcsicmp(left.name.c_str(), right.name.c_str());
    return name ? name : _wcsicmp(left.relative.c_str(), right.relative.c_str());
}
inline void sortRows(State* s) {
    bool before = s->loading;
    s->loading = true;
    ListView_SortItems(s->list, compareItems, (LPARAM)s);
    s->rowForItem.assign(s->items.size(), -1);
    for (int row = 0; row < ListView_GetItemCount(s->list); row++) {
        LVITEMW item{};
        item.mask = LVIF_PARAM;
        item.iItem = row;
        if (ListView_GetItem(s->list, &item) && size_t(item.lParam) < s->rowForItem.size())
            s->rowForItem[size_t(item.lParam)] = row;
    }
    s->loading = before;
}
inline void scanStatus(State* s) {
    if (s->archive) {
        status(s, L"FAR archive: read-only browsing. Extract a file to edit it.");
        return;
    }
    std::wstring message = std::to_wstring(ListView_GetSelectedCount(s->list)) + L" selected | " +
                           std::to_wstring(ListView_GetItemCount(s->list)) + L" shown / " +
                           std::to_wstring(s->items.size()) + L" " + sccontent::plural(s->kind) +
                           L" (" + sccontent::wideExtension(s->kind) + L")";
    bool recursive = SendMessageW(s->recursiveToggle, BM_GETCHECK, 0, 0) == BST_CHECKED;
    message += recursive ? L" in this folder and its subfolders." : L" in this folder.";
    if (s->scan) {
        if (s->scan->active())
            message += L" Scanning…";
        if (s->scan->skippedErrors)
            message +=
                L" " + std::to_wstring(s->scan->skippedErrors) + L" unreadable entries skipped.";
        if (s->scan->skippedLinks)
            message += L" " + std::to_wstring(s->scan->skippedLinks) + L" links/junctions skipped.";
        if (s->scan->limitReached)
            message += L" Scan limit reached; choose a smaller folder.";
    }
    status(s, message);
}
/** Rebuilds visible rows, retaining only selections still shown by the filter.
 * List-view lParam holds a stable item index, never the sortable row number.
 * Notifications are suppressed while rows are replaced; selection is synced
 * once afterward. UI-thread only; State and its child controls must be live.
 */
inline void filter(State* s, const std::wstring& keep = {}) {
    // Filtering changes rows, never the backing items. Paths are not unique in a FAR.
    std::vector<bool> retained(s->items.size());
    auto previous = selectedItems(s);
    for (int id : previous)
        retained[size_t(id)] = true;
    int focus = s->selected;
    if (previous.empty() && !keep.empty() && !s->archive) {
        for (size_t i = 0; i < s->items.size(); ++i)
            if (s->items[i].path == keep) {
                retained[i] = true;
                focus = int(i);
                break;
            }
    }
    bool loading = s->loading;
    s->loading = true;
    SendMessageW(s->list, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(s->list);
    auto search = query(s);
    int selected = -1;
    s->rowForItem.assign(s->items.size(), -1);
    for (size_t i = 0; i < s->items.size(); i++) {
        int added = addRow(s, i, search);
        if (added >= 0 && retained[i]) {
            ListView_SetItemState(s->list, added, LVIS_SELECTED, LVIS_SELECTED);
            if (int(i) == focus)
                selected = added;
        }
    }
    if (selected >= 0) {
        ListView_SetItemState(
            s->list, selected, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(s->list, selected, FALSE);
    }
    SendMessageW(s->list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(s->list, nullptr, TRUE);
    s->loading = loading;
    sortRows(s);
    select(s, selectedRow(s));
    scanStatus(s);
}
inline void syncSelection(State* s) {
    s->selectionPending = false;
    int item = selectedRow(s);
    if (item != s->selected)
        select(s, item);
    else
        actions(s);
    if (!s->archive)
        scanStatus(s);
    else {
        auto message =
            std::to_wstring(ListView_GetSelectedCount(s->list)) +
            L" selected | FAR: preview shows one entry. Extract copies all selected files.";
        status(s, message);
    }
}
inline void selectAll(State* s, bool enabled) {
    s->restore.reset();
    s->loading = true;
    ListView_SetItemState(s->list, -1, enabled ? LVIS_SELECTED : 0, LVIS_SELECTED);
    if (enabled && ListView_GetNextItem(s->list, -1, LVNI_FOCUSED) < 0 &&
        ListView_GetItemCount(s->list))
        ListView_SetItemState(s->list, 0, LVIS_FOCUSED, LVIS_FOCUSED);
    s->loading = false;
    syncSelection(s);
}
inline void placeholder(State* s) {
    int size = scale(s->hwnd, 64);
    auto images = ImageList_Create(size, size, ILC_COLOR32 | ILC_MASK, 32, 32);
    sc::require(images != nullptr, "Cannot initialize thumbnail list");
    HDC dc = GetDC(s->hwnd), mem = CreateCompatibleDC(dc);
    HBITMAP bmp = CreateCompatibleBitmap(dc, size, size);
    auto old = SelectObject(mem, bmp);
    RECT r{0, 0, size, size};
    FillRect(mem, &r, (HBRUSH)(COLOR_BTNFACE + 1));
    SetBkMode(mem, TRANSPARENT);
    SelectObject(mem, windowFont(s->hwnd));
    DrawTextW(mem, L"?", 1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(mem, old);
    DeleteDC(mem);
    ReleaseDC(s->hwnd, dc);
    int index = ImageList_Add(images, bmp, nullptr);
    DeleteObject(bmp);
    if (index < 0) {
        ImageList_Destroy(images);
        throw std::runtime_error("Cannot initialize the thumbnail placeholder");
    }
    ListView_SetImageList(s->list, images, LVSIL_NORMAL);
    if (s->images)
        ImageList_Destroy(s->images);
    s->images = images;
    s->thumbnailDpi = windowDpi(s->hwnd);
    ListView_SetIconSpacing(s->list, scale(s->hwnd, 108), scale(s->hwnd, 98));
}
inline void resizeThumbnails(State* s) {
    if (!s->images || s->thumbnailDpi == windowDpi(s->hwnd))
        return;
    placeholder(s);
    for (auto& item : s->items) {
        item.image = 0;
        item.processed = false;
    }
    LVITEMW image{};
    image.mask = LVIF_IMAGE;
    for (int row = 0; row < ListView_GetItemCount(s->list); row++) {
        image.iItem = row;
        ListView_SetItem(s->list, &image);
    }
    s->pending = 0;
}
inline Location capture(State* s) {
    Location v;
    v.path = s->current;
    v.kind = s->kind;
    v.archive = bool(s->archive);
    v.filter = text(s->filter);
    v.recursive = IsDlgButtonChecked(s->hwnd, IncludeSubfolders) == BST_CHECKED;
    v.primary = s->doc ? s->primary : -1;
    v.focus = s->selectedPath;
    ListView_GetOrigin(s->list, &v.origin);
    for (auto id : selectedItems(s)) {
        auto& item = s->items[size_t(id)];
        v.selected.emplace(item.path, item.archiveIndex);
        if (id == s->selected)
            v.entry = item.archiveIndex;
    }
    return v;
}
inline void pushLocation(std::vector<Location>& list, Location value) {
    // Bound aggregate history even when repeatedly selecting an entire large archive.
    size_t budget = value.focus.size() + value.path.size();
    for (const auto& entry : value.selected)
        budget += entry.first.size() + 32;
    if (budget > 2 * 1024 * 1024) {
        value.selected.clear();
        if (!value.focus.empty())
            value.selected.emplace(value.focus, value.entry);
        budget = value.focus.size() * 2 + value.path.size() + 32;
    }
    value.cost = budget;
    for (auto& saved : list)
        budget += saved.cost;
    while (!list.empty() && (list.size() >= 40 || budget > 8 * 1024 * 1024)) {
        budget -= list.front().cost;
        list.erase(list.begin());
    }
    list.push_back(std::move(value));
}
inline void remember(State* s, const std::wstring& path) {
    s->restore.reset();
    if (s->travelling || s->current.empty() || !_wcsicmp(s->current.c_str(), path.c_str()))
        return;
    pushLocation(s->back, capture(s));
    s->forward.clear();
}
inline void restoreView(State* s) {
    if (!s->restore)
        return;
    auto target = std::move(*s->restore);
    s->restore.reset();
    s->loading = true;
    int focused = -1;
    for (size_t i = 0; i < s->items.size(); ++i) {
        const auto& item = s->items[i];
        int row = s->rowForItem[i];
        if (row < 0 || !target.selected.count({item.path, item.archiveIndex}))
            continue;
        ListView_SetItemState(s->list, row, LVIS_SELECTED, LVIS_SELECTED);
        if (item.path == target.focus && item.archiveIndex == target.entry) {
            focused = row;
            ListView_SetItemState(s->list, row, LVIS_FOCUSED, LVIS_FOCUSED);
        }
    }
    s->loading = false;
    select(s, selectedRow(s));
    if (s->doc && target.primary >= 0 && focused >= 0) {
        for (size_t i = 0; i < s->doc->objects.size(); ++i)
            if (s->doc->objects[i].id == target.primary) {
                SendMessageW(s->object, CB_SETCURSEL, i, 0);
                showObject(s);
                break;
            }
    }
    if (target.reveal && focused >= 0)
        ListView_EnsureVisible(s->list, focused, FALSE);
    else {
        POINT current{};
        ListView_GetOrigin(s->list, &current);
        ListView_Scroll(s->list, target.origin.x - current.x, target.origin.y - current.y);
    }
    if (target.reveal && focused < 0)
        status(s, L"Result no longer available. Refresh the search.");
}
inline void loadFolder(State* s, const std::wstring& folder, const std::wstring& keep = {}) {
    // Snapshot references before clearing state: Refresh can pass current and
    // selectedPath directly, and the replacement scan must own its scope.
    auto scope = folder, restore = keep;
    bool recursive = SendMessageW(s->recursiveToggle, BM_GETCHECK, 0, 0) == BST_CHECKED;
    auto next = std::make_unique<scscan::Scanner>(
        std::filesystem::path(scope), recursive, 100000, 100000, s->kind);
    remember(s, scope);
    if (s->scan)
        s->scan->cancel();
    s->scan.reset();
    s->loading = true;
    ListView_DeleteAllItems(s->list);
    clearSelection(s);
    s->items.clear();
    s->rowForItem.clear();
    s->archive.reset();
    s->current = scope;
    EnableWindow(s->tree, TRUE);
    EnableWindow(s->recursiveToggle, TRUE);
    SetWindowTextW(s->path, scope.c_str());
    placeholder(s);
    s->scan = std::move(next);
    s->scanKeep = restore;
    s->pending = 0;
    s->loading = false;
    actions(s);
    scanStatus(s);
    try {
        scfiles::DirectoryGuard guarded(scope);
        auto vault = scbackup::root();
        scbackup::Lock lock(vault);
        if (scbackup::collectLegacy(vault, scope))
            scbackup::cleanup(vault);
    } catch (const std::exception&) {
    }
}
inline void scanTick(State* s) {
    if (s->loading || s->action || !s->scan || !s->scan->active())
        return;
    std::vector<scscan::File> added;
    s->scan->step(added, 128);
    int restore = -1;
    if (!added.empty()) {
        auto search = query(s);
        s->loading = true;
        SendMessageW(s->list, WM_SETREDRAW, FALSE, 0);
        for (const auto& file : added) {
            Item item;
            item.path = file.full.wstring();
            item.name = file.full.filename().wstring();
            item.relative = file.relative.wstring();
            auto parent = file.relative.parent_path().wstring();
            item.display = item.name + (parent.empty() ? L"" : L"\n" + parent);
            size_t index = s->items.size();
            s->items.push_back(std::move(item));
            s->rowForItem.push_back(-1);
            int row = addRow(s, index, search);
            if (row >= 0 && !s->scanKeep.empty() &&
                !_wcsicmp(s->items[index].path.c_str(), s->scanKeep.c_str()))
                restore = row;
        }
        if (restore >= 0) {
            ListView_SetItemState(
                s->list, restore, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
            ListView_EnsureVisible(s->list, restore, FALSE);
        }
        SendMessageW(s->list, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(s->list, nullptr, TRUE);
        s->loading = false;
        if (restore >= 0)
            select(s, selectedRow(s));
    }
    if (!s->scan->active()) {
        sortRows(s);
        restoreView(s);
        s->scanKeep.clear();
        actions(s);
    }
    if (!added.empty() || !s->scan->active())
        scanStatus(s);
}
inline void addFolder(State* s, HTREEITEM parent, const std::wstring& path) {
    size_t index = s->folders.size();
    s->folders.push_back({path, false});
    auto name = scfiles::basename(path);
    if (name.empty())
        name = path;
    TVINSERTSTRUCTW item{};
    item.hParent = parent;
    item.hInsertAfter = TVI_SORT;
    item.item.mask = TVIF_TEXT | TVIF_PARAM | TVIF_CHILDREN;
    item.item.pszText = name.data();
    item.item.lParam = LPARAM(index);
    item.item.cChildren = 1;
    TreeView_InsertItem(s->tree, &item);
}
inline void populate(State* s, HTREEITEM item, size_t index) {
    if (index >= s->folders.size() || s->folders[index].loaded)
        return;
    s->folders[index].loaded = true;
    auto path = s->folders[index].path;
    bool any = false;
    WIN32_FIND_DATAW data{};
    scbackup::Find find(FindFirstFileW(scfiles::extended(join(path, L"*")).c_str(), &data));
    if (find.h != INVALID_HANDLE_VALUE)
        do {
            if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                !(data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
                wcscmp(data.cFileName, L".") && wcscmp(data.cFileName, L"..")) {
                addFolder(s, item, join(path, data.cFileName));
                any = true;
            }
        } while (FindNextFileW(find.h, &data));
    if (!any) {
        TVITEMW change{};
        change.mask = TVIF_CHILDREN;
        change.hItem = item;
        change.cChildren = 0;
        TreeView_SetItem(s->tree, &change);
    }
}
inline void root(State* s, const std::wstring& folder, const std::wstring& keep = {}) {
    s->loading = true;
    TreeView_DeleteAllItems(s->tree);
    s->folders.clear();
    s->root = folder;
    addFolder(s, TVI_ROOT, folder);
    auto item = TreeView_GetRoot(s->tree);
    TreeView_SelectItem(s->tree, item);
    populate(s, item, 0);
    TreeView_Expand(s->tree, item, TVE_EXPAND);
    s->loading = false;
    loadFolder(s, folder, keep);
}
inline void loadArchive(State* s, const std::wstring& path) {
    auto scope = path;
    auto reader = std::make_unique<FarReader>(scope);
    remember(s, scope);
    if (s->scan)
        s->scan->cancel();
    s->scan.reset();
    s->scanKeep.clear();
    s->loading = true;
    ListView_DeleteAllItems(s->list);
    clearSelection(s);
    s->items.clear();
    s->rowForItem.clear();
    s->archive = std::move(reader);
    s->current = path;
    SetWindowTextW(s->path, scope.c_str());
    EnableWindow(s->tree, FALSE);
    EnableWindow(s->recursiveToggle, FALSE);
    placeholder(s);
    for (size_t i = 0; i < s->archive->entries.size(); i++) {
        auto name = wide(s->archive->entries[i].name, 1252);
        if (extension(name, sccontent::wideExtension(s->kind)))
            s->items.push_back({name, scope + L" :: " + name, int(i)});
    }
    std::sort(s->items.begin(), s->items.end(), [](const Item& a, const Item& b) {
        return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0;
    });
    s->pending = 0;
    s->loading = false;
    filter(s);
    status(s, L"FAR archive: read-only browsing. Extract a file to edit it.");
}
inline void thumbnailTick(State* s) {
    if (s->loading || s->action || s->pending >= s->items.size())
        return;
    size_t index = s->pending++;
    auto& item = s->items[index];
    try {
        auto bytes = s->archive ? s->archive->entry(size_t(item.archiveIndex)) : load(item.path);
        sc::Image im;
        if (s->kind == sccontent::Kind::Objects) {
            if (scgraphics::eligible(bytes)) {
                scgraphics::Document doc(std::move(bytes));
                im = doc.thumbnail();
            } else {
                sccatalog::Document doc(std::move(bytes));
                im = scpreview::image(doc, doc.objects[0].id);
            }
        } else {
            scsurface::Document doc(std::move(bytes), s->kind);
            im = doc.image();
        }
        HBITMAP bmp = bitmap(sc::bitmap(im, scale(s->hwnd, 64), false));
        int image = ImageList_Add(s->images, bmp, nullptr);
        DeleteObject(bmp);
        sc::require(image >= 0, "Cannot add thumbnail to the grid");
        item.image = image;
        if (index < s->rowForItem.size() && s->rowForItem[index] >= 0) {
            LVITEMW value{};
            value.mask = LVIF_IMAGE;
            value.iItem = s->rowForItem[index];
            value.iImage = image;
            ListView_SetItem(s->list, &value);
        }
    } catch (const std::exception& e) {
        item.warning = wide(e.what());
    }
    item.processed = true;
}
inline void settings(State* s, const Location& v) {
    s->loading = true;
    s->kind = v.kind;
    SendMessageW(s->mode, CB_SETCURSEL, int(v.kind), 0);
    CheckDlgButton(s->hwnd, IncludeSubfolders, v.recursive ? BST_CHECKED : BST_UNCHECKED);
    SetWindowTextW(s->filter, v.filter.c_str());
    s->loading = false;
}
// Search and history both reopen the source, never retaining live archive handles or file bytes.
inline void navigate(State* s, Location v, bool history = false, bool backwards = false) {
    auto attrs = GetFileAttributesW(scfiles::extended(v.path).c_str());
    sc::require(attrs != INVALID_FILE_ATTRIBUTES &&
                    bool(attrs & FILE_ATTRIBUTE_DIRECTORY) != v.archive,
                "This location is no longer available.");
    auto old = capture(s);
    s->travelling = true;
    try {
        settings(s, v);
        if (v.archive)
            loadArchive(s, v.path);
        else
            root(s, v.path);
    } catch (...) {
        settings(s, old);
        s->travelling = false;
        throw;
    }
    s->travelling = false;
    if (!old.path.empty())
        pushLocation(backwards ? s->forward : s->back, std::move(old));
    if (!history)
        s->forward.clear();
    s->restore = std::move(v);
    if (s->archive || !s->scan || !s->scan->active())
        restoreView(s);
}
inline void travel(State* s, bool backwards) {
    auto& list = backwards ? s->back : s->forward;
    while (!list.empty()) {
        auto target = std::move(list.back());
        list.pop_back();
        if (GetFileAttributesW(scfiles::extended(target.path).c_str()) == INVALID_FILE_ATTRIBUTES)
            continue;
        navigate(s, std::move(target), true, backwards);
        return;
    }
    status(s, L"No available location in this direction.");
}
inline void refresh(State* s) {
    auto keep = s->selectedPath;
    if (s->archive)
        loadArchive(s, s->current);
    else if (!s->current.empty())
        loadFolder(s, s->current, keep);
}

} // namespace app
