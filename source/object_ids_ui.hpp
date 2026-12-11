/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include "folder_scan.hpp"
#include "object_ids_windows.hpp"
#include "report_export_windows.hpp"
#include "object_viewer.hpp"
#include "previews.hpp"
#include "help_about.hpp"
#include "id_repair_ui.hpp"
namespace scidui {
using namespace scui;
enum {
    Choose = 8101,
    Recursive,
    Scan,
    Stop,
    Search,
    Matches,
    List,
    View,
    Csv,
    Text,
    Warnings,
    Help,
    Close,
    Repair
};
struct State {
    HWND hwnd = nullptr, scope = nullptr, recursive = nullptr, summary = nullptr, search = nullptr,
         matches = nullptr, list = nullptr, preview = nullptr, details = nullptr, status = nullptr,
         viewer = nullptr;
    HWND controls[sclayout::IdScannerCount]{};
    Preview image;
    scids::Inventory inventory;
    std::unique_ptr<scscan::Scanner> walk;
    std::deque<scscan::File> queue;
    std::unique_ptr<scidwin::Reader> reading;
    scscan::File current;
    std::vector<size_t> visible, groupForRow;
    std::vector<HWND> detailWindows;
    std::wstring cell;
    sc::Bytes selectedBytes;
    std::wstring selectedName;
    int selectedPrimary = -1;
    bool busy = false, loading = false, action = false, changed = false;
};
inline void layout(State* s) {
    auto size = client(s->hwnd);
    auto r = sclayout::ids(size.cx, size.cy);
    for (size_t i = 0; i < r.size(); i++)
        place(s->controls[i], r[i]);
}
inline void note(State* s, const std::wstring& message) {
    SetWindowTextW(s->status, message.c_str());
}
inline std::wstring details(const scids::Inventory& scan) {
    std::string result =
        "Folder: " + scan.scope + "\r\nSubfolders: " + (scan.recursive ? "included" : "excluded") +
        "\r\nStarted: " + scan.started + "\r\n\r\n" + scan.summary() +
        "\r\n\r\nStandalone IFFs only; FAR contents, saved lots and folders outside this scope are "
        "not checked. Linked paths are skipped. This is a snapshot: rescan after external changes. "
        "Potential matches may be intentional replacements. This inventory scan does not change "
        "identifiers or IFF bytes.\r\n\r\n";
    if (scan.issues.empty())
        result += "No detailed warnings were recorded.";
    else {
        result += "Warnings (first 2,000 entries):\r\n";
        for (const auto& i : scan.issues)
            result += i.path + "\r\n" + i.message + "\r\n\r\n";
    }
    return wide(result);
}
inline void clearSelection(State* s) {
    s->selectedBytes.clear();
    s->selectedPrimary = -1;
    s->selectedName.clear();
    s->image.bmp.clear();
    s->image.message = L"Select a result for its thumbnail";
    EnableWindow(GetDlgItem(s->hwnd, View), FALSE);
    InvalidateRect(s->preview, nullptr, TRUE);
}
inline int selected(State* s) {
    int i = ListView_GetNextItem(s->list, -1, LVNI_SELECTED);
    return i >= 0 && size_t(i) < s->visible.size() ? int(s->visible[size_t(i)]) : -1;
}
inline void select(State* s) {
    if (s->loading || s->busy)
        return;
    clearSelection(s);
    int index = selected(s);
    if (index < 0) {
        SetWindowTextW(s->details,
                       L"Select a row to inspect its full path and definition. Scan details lists "
                       L"warnings and omissions.");
        return;
    }
    const auto& r = s->inventory.rows[size_t(index)];
    const auto& d = r.definition;
    const auto& file = s->inventory.files[r.file];
    const auto& g = s->inventory.groups[s->groupForRow[size_t(index)]];
    auto value = L"GUID: " + wide(scids::hex(d.guid)) + L"  (" + std::to_wstring(d.guid) +
                 L")\r\n" + wide(scids::label(g.finding)) + L" — " + std::to_wstring(g.files) +
                 L" file locations, " + std::to_wstring(g.rows.size()) +
                 L" definitions\r\nObject: " + wide(d.name) + L"\r\nOBJD resource: " +
                 std::to_wstring(d.resource) + L"  Master: " + std::to_wstring(d.master) +
                 L"  Sub-index: " + std::to_wstring(d.subIndex) + L"\r\n" + wide(file.path) +
                 L"\r\nSHA-256: " + wide(file.sha256);
    auto copies = scids::copyNote(g, r.file);
    if (!copies.empty())
        value += L"\r\n" + wide(copies);
    SetWindowTextW(s->details, value.c_str());
    try {
        scfiles::LockedIff iff(wide(file.path));
        auto bytes = iff.bytes();
        iff.ensureSame();
        sc::require(scsha256::digest(bytes) == file.sha256,
                    "The file changed after scanning. Rescan before viewing it.");
        sc::require(d.primary >= 0,
                    "No unambiguous primary object for this definition; its ID remains included in "
                    "the inventory");
        s->selectedBytes = std::move(bytes);
        s->selectedPrimary = d.primary;
        s->selectedName = wide(d.name);
        EnableWindow(GetDlgItem(s->hwnd, View), TRUE);
        sccatalog::Document doc(s->selectedBytes);
        bool embedded = false;
        s->image.bmp = sc::nativeBitmap(scpreview::image(doc, uint16_t(d.primary), &embedded));
        s->image.message.clear();
        note(s,
             embedded                  ? L"Embedded thumbnail. A rotatable view may be unavailable."
             : d.primary != d.resource ? L"Showing the primary object for this multi-tile part. "
                                         L"View object opens its stored angles and zooms."
                                       : L"View object opens the stored angles and zooms. Results "
                                         L"are a read-only snapshot.");
    } catch (const std::exception& e) {
        s->image.message = L"Thumbnail unavailable";
        note(s, wide(scidwin::failure(e)));
    }
    InvalidateRect(s->preview, nullptr, TRUE);
}
inline std::wstring lower(std::wstring value) {
    if (!value.empty())
        CharLowerBuffW(value.data(), DWORD(value.size()));
    return value;
}
inline bool match(const State* s, const scids::Group& group, const std::wstring& query) {
    auto idQuery = query;
    if (idQuery.compare(0, 2, L"0x") == 0)
        idQuery = idQuery.substr(2);
    if (query.empty() || lower(wide(scids::hex(group.guid))).find(idQuery) != std::wstring::npos ||
        std::to_wstring(group.guid).find(query) != std::wstring::npos)
        return true;
    for (size_t index : group.rows) {
        const auto& r = s->inventory.rows[index];
        const auto& f = s->inventory.files[r.file];
        if (lower(wide(r.definition.name + " " + r.definition.label + " " + f.path)).find(query) !=
            std::wstring::npos)
            return true;
    }
    return false;
}
inline void filter(State* s) {
    s->loading = true;
    ListView_SetItemState(s->list, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
    clearSelection(s);
    s->visible.clear();
    auto query = lower(text(s->search));
    bool only = SendMessageW(s->matches, BM_GETCHECK, 0, 0) == BST_CHECKED;
    for (const auto& g : s->inventory.groups) {
        if (only && (g.finding == scids::Finding::Unique || g.finding == scids::Finding::Zero))
            continue;
        if (match(s, g, query))
            s->visible.insert(s->visible.end(), g.rows.begin(), g.rows.end());
    }
    ListView_SetItemCountEx(s->list, int(s->visible.size()), LVSICF_NOSCROLL);
    InvalidateRect(s->list, nullptr, TRUE);
    s->loading = false;
    SetWindowTextW(s->details,
                   L"Rows are grouped by GUID. A search keeps every row in a matching group. "
                   L"Uncheck Show matching IDs only for the complete searchable inventory.");
    note(s,
         std::to_wstring(s->visible.size()) +
             L" definitions shown. Reports include all indexed definitions and warnings, "
             L"regardless of this filter.");
}
inline void actions(State* s) {
    for (int id : {Choose, Scan, Search, Matches, Csv, Text})
        EnableWindow(GetDlgItem(s->hwnd, id),
                     !s->busy && ((id != Csv && id != Text) || s->inventory.finished));
    EnableWindow(s->recursive, !s->busy);
    EnableWindow(GetDlgItem(s->hwnd, Stop), s->busy);
    EnableWindow(GetDlgItem(s->hwnd, Warnings), s->inventory.finished);
    EnableWindow(GetDlgItem(s->hwnd, View),
                 !s->busy && s->selectedPrimary >= 0 && !s->selectedBytes.empty());
    bool matches = false;
    for (const auto& g : s->inventory.groups)
        if (g.guid && g.rows.size() > 1) {
            matches = true;
            break;
        }
    EnableWindow(GetDlgItem(s->hwnd, Repair),
                 !s->busy && s->inventory.finished && !s->inventory.cancelled &&
                     !s->inventory.limited && matches);
}
inline void resetResults(State* s) {
    s->loading = true;
    clearSelection(s);
    s->visible.clear();
    s->groupForRow.clear();
    ListView_SetItemCountEx(s->list, 0, 0);
    s->inventory = scids::Inventory{};
    s->loading = false;
    actions(s);
    SetWindowTextW(s->summary,
                   L"Folder or scope changed. Press Scan to build a new object-ID inventory.");
    SetWindowTextW(s->details, L"");
    note(s, L"No results for this scope yet.");
}
inline void finish(State* s) {
    KillTimer(s->hwnd, 1);
    s->reading.reset();
    s->queue.clear();
    s->busy = false;
    s->inventory.finished = true;
    if (s->walk) {
        s->inventory.discovered = s->walk->found;
        s->inventory.entryErrors = s->walk->skippedErrors;
        s->inventory.links = s->walk->skippedLinks;
        s->inventory.limited = s->inventory.limited || s->walk->limitReached;
        s->walk->cancel();
    }
    s->inventory.regroup();
    s->groupForRow.assign(s->inventory.rows.size(), 0);
    for (size_t g = 0; g < s->inventory.groups.size(); g++)
        for (size_t r : s->inventory.groups[g].rows)
            s->groupForRow[r] = g;
    const auto& i = s->inventory;
    auto summary = wide(i.status()) + L". " + std::to_wstring(i.files.size()) + L" IFFs read / " +
                   std::to_wstring(i.discovered) + L" found; " + std::to_wstring(i.rows.size()) +
                   L" definitions.\r\n" + std::to_wstring(i.potential()) +
                   L" potential-conflict ID groups; " + std::to_wstring(i.copies()) +
                   L" identical-copy ID groups.\r\nUnreadable IFFs: " + std::to_wstring(i.failed) +
                   L"; skipped definitions: " + std::to_wstring(i.skippedDefinitions) +
                   L"; entry errors: " + std::to_wstring(i.entryErrors) + L"; skipped links: " +
                   std::to_wstring(i.links) + L".";
    SetWindowTextW(s->summary, summary.c_str());
    filter(s);
    actions(s);
}
inline void start(State* s) {
    auto path = text(s->scope);
    scidwin::scope(path);
    bool recursive = SendMessageW(s->recursive, BM_GETCHECK, 0, 0) == BST_CHECKED;
    auto next = std::make_unique<scscan::Scanner>(std::filesystem::path(path), recursive);
    clearSelection(s);
    s->visible.clear();
    s->groupForRow.clear();
    ListView_SetItemCountEx(s->list, 0, 0);
    s->inventory = scids::Inventory{};
    s->inventory.scope = narrow(path);
    s->inventory.recursive = recursive;
    SYSTEMTIME time{};
    GetLocalTime(&time);
    wchar_t stamp[40];
    swprintf(stamp,
             40,
             L"%04u-%02u-%02u %02u:%02u:%02u (local)",
             time.wYear,
             time.wMonth,
             time.wDay,
             time.wHour,
             time.wMinute,
             time.wSecond);
    s->inventory.started = narrow(stamp);
    s->walk = std::move(next);
    s->queue.clear();
    s->reading.reset();
    s->busy = true;
    actions(s);
    SetWindowTextW(s->summary, L"Scanning object definitions… IFF files are opened read-only.");
    SetWindowTextW(s->details,
                   L"Stop scan keeps completed results and marks the inventory as partial. No file "
                   L"attributes, thumbnails, categories or identifiers are changed.");
    note(s, L"Discovering standalone IFFs…");
    sc::require(SetTimer(s->hwnd, 1, 20, nullptr) != 0, "Cannot start the object-ID scan");
}
inline void tick(State* s) {
    ULONGLONG began = GetTickCount64();
    size_t work = 0;
    while (s->busy && work++ < 16 && GetTickCount64() - began < 12) {
        if (!s->reading && s->queue.empty() && s->walk->active()) {
            std::vector<scscan::File> added;
            s->walk->step(added, 64);
            for (auto& f : added)
                s->queue.push_back(std::move(f));
            s->inventory.discovered = s->walk->found;
        }
        if (!s->reading && !s->queue.empty()) {
            s->current = std::move(s->queue.front());
            s->queue.pop_front();
            try {
                s->reading = std::make_unique<scidwin::Reader>(s->current.full.wstring());
            } catch (const std::exception& e) {
                s->inventory.failed++;
                s->inventory.issue(s->current.full.u8string(), scidwin::failure(e));
                continue;
            }
        }
        if (s->reading) {
            try {
                s->reading->step();
                if (!s->reading->active()) {
                    auto hash = s->reading->finish();
                    size_t begin = s->inventory.rows.size();
                    s->inventory.add(s->current.full.u8string(),
                                     s->current.relative.u8string(),
                                     s->reading->bytes,
                                     hash);
                    scidwin::unicode(s->inventory, begin);
                    s->reading.reset();
                }
            } catch (const std::exception& e) {
                std::string why = scidwin::failure(e);
                if (dynamic_cast<const scids::Limit*>(&e)) {
                    s->inventory.limited = true;
                    s->inventory.issue(s->current.full.u8string(), why);
                    finish(s);
                    return;
                }
                s->inventory.failed++;
                s->inventory.issue(s->current.full.u8string(), why);
                s->reading.reset();
            }
        }
        if (!s->reading && s->queue.empty() && !s->walk->active()) {
            finish(s);
            return;
        }
    }
    SetWindowTextW(s->summary,
                   (L"Scanning… " + std::to_wstring(s->inventory.files.size()) + L" IFFs read / " +
                    std::to_wstring(s->walk->found) + L" found; " +
                    std::to_wstring(s->inventory.rows.size()) + L" definitions. Unreadable IFFs: " +
                    std::to_wstring(s->inventory.failed) + L".")
                       .c_str());
    if (s->reading)
        note(s, s->current.full.wstring());
}
// A small, independently owned report window for scope/warning review.
inline LRESULT CALLBACK detailProcedure(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_CREATE) {
        auto create = (CREATESTRUCTW*)lp;
        auto value = (std::wstring*)create->lpCreateParams;
        HWND body = control(hwnd,
                            L"EDIT",
                            value->c_str(),
                            1,
                            WS_TABSTOP | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
                            WS_EX_CLIENTEDGE);
        limit(body, 16 * 1024 * 1024);
        button(hwnd, L"Close", 2);
        return 0;
    }
    if (msg == WM_SIZE) {
        auto size = client(hwnd);
        place(GetDlgItem(hwnd, 1), 12, 12, size.cx - 24, size.cy - 64);
        place(GetDlgItem(hwnd, 2), size.cx - 104, size.cy - 40, 92, 28);
        return 0;
    }
    if (msg == WM_COMMAND && (LOWORD(wp) == 2 || LOWORD(wp) == IDCANCEL)) {
        DestroyWindow(hwnd);
        return 0;
    }
    if (msg == WM_GETMINMAXINFO) {
        ((MINMAXINFO*)lp)->ptMinTrackSize = {scale(hwnd, 520), scale(hwnd, 340)};
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
inline void showDetails(State* s) {
    WNDCLASSEXW cls{};
    cls.cbSize = sizeof(cls);
    cls.lpfnWndProc = scui::dpiWindowProcedure<detailProcedure>;
    cls.hInstance = instance;
    cls.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    cls.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    cls.lpszClassName = L"CatalogCuratorIDScanDetails";
    sc::require(RegisterClassExW(&cls) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS,
                "Cannot create scan details");
    auto value = details(s->inventory);
    auto r = windowPlacement(s->hwnd, 780, 560);
    auto window = CreateWindowExW(WS_EX_CONTROLPARENT,
                                  cls.lpszClassName,
                                  L"Object-ID scan details",
                                  WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                  r.left,
                                  r.top,
                                  r.right - r.left,
                                  r.bottom - r.top,
                                  s->hwnd,
                                  nullptr,
                                  instance,
                                  &value);
    sc::require(window != nullptr, "Cannot open scan details");
    s->detailWindows.push_back(window);
    ShowWindow(window, SW_SHOW);
    SetFocus(GetDlgItem(window, 1));
}
inline void command(State* s, int id) {
    if (id == Close || id == IDCANCEL) {
        if (s->busy) {
            s->inventory.cancelled = true;
            finish(s);
        }
        DestroyWindow(s->hwnd);
        return;
    }
    if (id == Help) {
        sccuratorassist::show(s->hwnd, false, "objectids");
        return;
    }
    if (id == Stop && s->busy) {
        s->inventory.cancelled = true;
        finish(s);
        return;
    }
    if (s->busy)
        return;
    if (id == Choose) {
        auto path = chooseFolder(s->hwnd);
        if (IsWindow(s->hwnd) && !path.empty()) {
            SetWindowTextW(s->scope, path.c_str());
            resetResults(s);
        }
        return;
    }
    if (id == Recursive) {
        resetResults(s);
        return;
    }
    if (id == Scan) {
        start(s);
        return;
    }
    if (id == Matches) {
        filter(s);
        return;
    }
    if (id == Repair) {
        int row = selected(s);
        uint32_t guid = row >= 0 ? s->inventory.rows[size_t(row)].definition.guid : 0;
        if (scidrepairui::show(s->hwnd, s->inventory, guid)) {
            s->changed = true;
            start(s);
        }
        return;
    }
    if (id == Warnings) {
        if (s->inventory.finished)
            showDetails(s);
        return;
    }
    if (id == View) {
        sc::require(s->selectedPrimary >= 0 && !s->selectedBytes.empty(),
                    "Select a supported object first");
        s->viewer = scviewer::showSnapshot(s->hwnd,
                                           instance,
                                           s->selectedBytes,
                                           s->selectedName,
                                           uint16_t(s->selectedPrimary),
                                           s->viewer);
        return;
    }
    if (id == Csv || id == Text) {
        sc::require(s->inventory.finished, "Finish or stop the scan before exporting");
        auto bytes = id == Csv ? scids::csv(s->inventory) : scids::plain(s->inventory);
        if (scReport::save(s->hwnd, bytes, id == Csv) && IsWindow(s->hwnd))
            note(s,
                 L"Exported all indexed definitions, scan scope and warnings. IFF files were not "
                 L"changed.");
        return;
    }
}
inline void create(State* s) {
    auto hwnd = s->hwnd;
    auto& c = s->controls;
    c[sclayout::IdScope] = s->scope = edit(hwnd, 0, ES_READONLY);
    c[sclayout::IdChoose] = button(hwnd, L"Choose folder…", Choose);
    c[sclayout::IdRecursive] = s->recursive =
        button(hwnd, L"Include subfolders", Recursive, BS_AUTOCHECKBOX);
    SendMessageW(s->recursive, BM_SETCHECK, BST_CHECKED, 0);
    c[sclayout::IdScan] = button(hwnd, L"Scan", Scan);
    c[sclayout::IdStop] = button(hwnd, L"Stop scan", Stop);
    c[sclayout::IdSummary] = s->summary = label(
        hwnd,
        L"Choose a folder, then Scan. This optional tool reads object IDs without changing IFFs.");
    c[sclayout::IdSearchLabel] = label(hwnd, L"Search");
    c[sclayout::IdSearch] = s->search = edit(hwnd, Search);
    limit(s->search, 256);
    c[sclayout::IdMatches] = s->matches =
        button(hwnd, L"Show matching IDs only", Matches, BS_AUTOCHECKBOX);
    SendMessageW(s->matches, BM_SETCHECK, BST_CHECKED, 0);
    c[sclayout::IdList] = s->list =
        control(hwnd,
                WC_LISTVIEWW,
                L"",
                List,
                WS_TABSTOP | LVS_REPORT | LVS_OWNERDATA | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                WS_EX_CLIENTEDGE);
    ListView_SetExtendedListViewStyle(
        s->list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP | LVS_EX_INFOTIP);
    const wchar_t* names[] = {
        L"GUID (hex)", L"Finding", L"Object / primary family", L"OBJD", L"Full IFF path"};
    int widths[] = {104, 270, 210, 72, 520};
    for (int i = 0; i < 5; i++) {
        LVCOLUMNW column{};
        column.mask = LVCF_TEXT | LVCF_WIDTH;
        column.pszText = (LPWSTR)names[i];
        column.cx = scale(hwnd, widths[i]);
        ListView_InsertColumn(s->list, i, &column);
    }
    c[sclayout::IdPreview] = s->preview = preview(hwnd, 0, &s->image);
    c[sclayout::IdDetails] = s->details =
        control(hwnd,
                L"EDIT",
                L"",
                0,
                WS_TABSTOP | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
                WS_EX_CLIENTEDGE);
    limit(s->details, 16 * 1024 * 1024);
    c[sclayout::IdStatus] = s->status = label(
        hwnd,
        L"Scanning does not run object scripts. A matching ID can be an intentional replacement.");
    c[sclayout::IdView] = button(hwnd, L"View object…", View);
    c[sclayout::IdCsv] = button(hwnd, L"Export CSV…", Csv);
    c[sclayout::IdText] = button(hwnd, L"Export text…", Text);
    c[sclayout::IdWarnings] = button(hwnd, L"Scan details…", Warnings);
    c[sclayout::IdHelp] = button(hwnd, L"Help", Help);
    c[sclayout::IdClose] = button(hwnd, L"Close", Close);
    c[sclayout::IdRepair] = button(hwnd, L"Compare / fix…", Repair);
    layout(s);
    actions(s);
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
        if (msg == WM_TIMER && s->busy && !s->action) {
            tick(s);
            return 0;
        }
        if (msg == WM_SIZE) {
            if (s->status)
                layout(s);
            return 0;
        }
        if (msg == WM_GETMINMAXINFO) {
            ((MINMAXINFO*)lp)->ptMinTrackSize = {scale(hwnd, 840), scale(hwnd, 640)};
            return 0;
        }
        if (msg == WM_HELP) {
            sccuratorassist::show(hwnd, false, "objectids");
            return TRUE;
        }
        if (msg == WM_COMMAND) {
            int id = LOWORD(wp);
            if (id == Search && HIWORD(wp) == EN_CHANGE) {
                if (!s->busy)
                    filter(s);
                return 0;
            }
            if (!s->action) {
                s->action = true;
                try {
                    command(s, id);
                } catch (...) {
                    s->action = false;
                    throw;
                }
                s->action = false;
            }
            return 0;
        }
        if (msg == WM_NOTIFY) {
            auto n = (NMHDR*)lp;
            if (n->idFrom == List) {
                if (n->code == LVN_GETDISPINFOW) {
                    auto info = (NMLVDISPINFOW*)lp;
                    int i = info->item.iItem;
                    if (i >= 0 && size_t(i) < s->visible.size() && (info->item.mask & LVIF_TEXT)) {
                        size_t index = s->visible[size_t(i)];
                        const auto& r = s->inventory.rows[index];
                        const auto& d = r.definition;
                        switch (info->item.iSubItem) {
                        case 0:
                            s->cell = wide(scids::hex(d.guid));
                            break;
                        case 1:
                            s->cell = wide(
                                scids::label(s->inventory.groups[s->groupForRow[index]].finding));
                            break;
                        case 2:
                            s->cell = wide(d.name);
                            break;
                        case 3:
                            s->cell = std::to_wstring(d.resource);
                            break;
                        default:
                            s->cell = wide(s->inventory.files[r.file].path);
                        }
                        info->item.pszText = s->cell.data();
                    }
                    return 0;
                }
                if (n->code == LVN_ITEMCHANGED && !s->loading) {
                    auto change = (NMLISTVIEW*)lp;
                    if ((change->uNewState ^ change->uOldState) & LVIS_SELECTED)
                        select(s);
                    return 0;
                }
                if (n->code == NM_DBLCLK) {
                    if (s->selectedPrimary >= 0)
                        command(s, View);
                    return 0;
                }
                if (n->code == LVN_GETINFOTIPW) {
                    auto tip = (NMLVGETINFOTIPW*)lp;
                    if (tip->iItem >= 0 && size_t(tip->iItem) < s->visible.size() &&
                        tip->cchTextMax > 0) {
                        auto& r = s->inventory.rows[s->visible[size_t(tip->iItem)]];
                        auto path = wide(s->inventory.files[r.file].path);
                        lstrcpynW(tip->pszText, path.c_str(), tip->cchTextMax);
                    }
                    return 0;
                }
            }
        }
        if (msg == WM_CLOSE) {
            command(s, Close);
            return 0;
        }
        if (msg == WM_DESTROY) {
            KillTimer(hwnd, 1);
            if (s->walk)
                s->walk->cancel();
            s->reading.reset();
            return 0;
        }
    } catch (const std::exception& e) {
        if (s->busy) {
            s->inventory.cancelled = true;
            s->inventory.issue(s->inventory.scope, scidwin::failure(e));
            finish(s);
        }
        error(hwnd, e);
        if (msg == WM_CREATE)
            return -1;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
inline bool show(HWND owner, const std::wstring& initial = {}) {
    State s;
    WNDCLASSEXW cls{};
    cls.cbSize = sizeof(cls);
    cls.lpfnWndProc = scui::dpiWindowProcedure<procedure>;
    cls.hInstance = instance;
    cls.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    cls.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    cls.lpszClassName = L"CatalogCuratorObjectIDs111";
    sc::require(RegisterClassExW(&cls) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS,
                "Cannot create the object-ID scanner");
    auto r = windowPlacement(owner, 1040, 740);
    HWND window = CreateWindowExW(WS_EX_CONTROLPARENT,
                                  cls.lpszClassName,
                                  L"Find object-ID conflicts",
                                  WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                  r.left,
                                  r.top,
                                  r.right - r.left,
                                  r.bottom - r.top,
                                  owner,
                                  nullptr,
                                  instance,
                                  &s);
    sc::require(window != nullptr, "Cannot open the object-ID scanner");
    SetWindowTextW(s.scope, initial.c_str());
    EnableWindow(owner, FALSE);
    ShowWindow(window, SW_SHOW);
    SetForegroundWindow(window);
    SetFocus(GetDlgItem(window, initial.empty() ? Choose : Scan));
    MSG message{};
    while (IsWindow(window)) {
        int result = GetMessageW(&message, nullptr, 0, 0);
        if (result <= 0) {
            DestroyWindow(window);
            if (!result)
                PostQuitMessage(int(message.wParam));
            break;
        }
        if (sccuratorassist::route(message))
            continue;
        s.detailWindows.erase(std::remove_if(s.detailWindows.begin(),
                                             s.detailWindows.end(),
                                             [](HWND h) { return !IsWindow(h); }),
                              s.detailWindows.end());
        bool handled = false;
        for (auto h : s.detailWindows)
            if ((message.hwnd == h || IsChild(h, message.hwnd)) && IsDialogMessageW(h, &message)) {
                handled = true;
                break;
            }
        if (handled)
            continue;
        bool local = message.hwnd == window || IsChild(window, message.hwnd);
        if (local && IsDialogMessageW(window, &message))
            continue;
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    if (IsWindow(owner)) {
        EnableWindow(owner, TRUE);
        SetForegroundWindow(owner);
    }
    return s.changed;
}
} // namespace scidui
