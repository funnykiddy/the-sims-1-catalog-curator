/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include "content_search.hpp"

namespace scsearch {
enum { Choose = 8601, Add, ScanAll, Stop, Find, Results, Open };
struct Dialog {
    Index& index;
    HWND hwnd = nullptr, roots = nullptr, input = nullptr, list = nullptr, status = nullptr,
         path = nullptr;
    std::unique_ptr<scinventory::Scan> scan;
    std::vector<size_t> visible;
    std::wstring key;
    std::optional<app::Location> selected;
    size_t next = 0;
    bool busy = false;
    explicit Dialog(Index& data) : index(data) {
    }
    const Hit* current() const {
        int row = ListView_GetNextItem(list, -1, LVNI_SELECTED);
        return row >= 0 && size_t(row) < visible.size() ? &index.rows.at(visible[row]) : nullptr;
    }
    void selection() {
        auto item = current();
        EnableWindow(GetDlgItem(hwnd, Open), item != nullptr);
        SetWindowTextW(path, item ? item->path.c_str() : L"");
    }
    void update(size_t first) {
        if (!first) {
            ListView_SetItemState(list, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
            visible.clear();
        }
        for (size_t i = first; i < index.rows.size(); ++i)
            if (index.rows[i].key.find(key) != std::wstring::npos)
                visible.push_back(i);
        ListView_SetItemCountEx(
            list, int(visible.size()), first ? LVSICF_NOSCROLL | LVSICF_NOINVALIDATEALL : 0);
        if (!first)
            selection();
        auto summary = std::wstring(busy            ? L"Scanning…  "
                                    : index.partial ? L"Partial results  "
                                                    : L"") +
                       std::to_wstring(visible.size()) + L" of " +
                       std::to_wstring(index.rows.size()) + L" results   |   " +
                       std::to_wstring(index.warnings + (scan ? scan->report.warnings : 0)) +
                       L" warnings";
        SetWindowTextW(status, summary.c_str());
    }
    void controls() {
        for (int id : {Choose, Add, ScanAll})
            EnableWindow(GetDlgItem(hwnd, id), !busy && (id != ScanAll || !index.roots.empty()));
        EnableWindow(GetDlgItem(hwnd, Stop), busy);
        std::wstring folders;
        for (auto& r : index.roots)
            folders += (folders.empty() ? L"" : L"  |  ") + r;
        SetWindowTextW(roots, folders.c_str());
    }
    void stop() {
        KillTimer(hwnd, 1);
        if (scan)
            index.warnings += scan->report.warnings;
        scan.reset();
        index.partial |= busy;
        busy = false;
        controls();
        update(index.rows.size());
    }
    void start() {
        if (index.roots.empty())
            return;
        sc::require(SetTimer(hwnd, 1, 20, nullptr) != 0, "Cannot start search");
        busy = true;
        next = 0;
        visible.clear();
        index.rows.clear();
        index.chars = index.warnings = 0;
        index.partial = false;
        update(0);
        controls();
    }
    void tick() {
        auto first = index.rows.size();
        auto startTime = GetTickCount64();
        for (int n = 0; n < 64 && GetTickCount64() - startTime < 12; ++n) {
            if (!scan) {
                if (next >= index.roots.size()) {
                    busy = false;
                    KillTimer(hwnd, 1);
                    controls();
                    break;
                }
                auto root = index.roots[next++];
                scinventory::Options options;
                options.include[3] = false;
                try {
                    scidwin::scope(root);
                    scan = std::make_unique<scinventory::Scan>(root, options);
                    scan->visit =
                        [this, root](auto kind, const auto& source, const auto& bytes, int entry) {
                            index.add(root, kind, source, bytes, entry);
                        };
                } catch (const std::exception&) {
                    ++index.warnings;
                    index.partial = true;
                    continue;
                }
            }
            if (scan->active())
                scan->step();
            if (!scan->active()) {
                scan->finish();
                index.warnings += scan->report.warnings;
                index.partial |= scan->report.partial;
                scan.reset();
            }
        }
        if (first != index.rows.size() || !busy)
            update(first);
    }
    void layout() {
        auto size = client(hwnd);
        int w = size.cx, h = size.cy;
        place(roots, 12, 10, w - 460, 26);
        place(GetDlgItem(hwnd, Choose), w - 440, 10, 120, 26);
        place(GetDlgItem(hwnd, Add), w - 312, 10, 104, 26);
        place(GetDlgItem(hwnd, ScanAll), w - 200, 10, 96, 26);
        place(GetDlgItem(hwnd, Stop), w - 96, 10, 84, 26);
        place(input, 12, 46, w - 24, 28);
        place(list, 12, 84, w - 24, h - 174);
        place(path, 12, h - 82, w - 24, 26);
        place(status, 12, h - 40, w - 296, 24);
        place(GetDlgItem(hwnd, Open), w - 272, h - 46, 162, 30);
        place(GetDlgItem(hwnd, IDCANCEL), w - 102, h - 46, 90, 30);
        ListView_SetColumnWidth(list, 0, scale(hwnd, 210));
        ListView_SetColumnWidth(list, 1, scale(hwnd, 116));
        ListView_SetColumnWidth(list, 2, scale(hwnd, w - 380));
    }
    void create() {
        roots = edit(hwnd, 0, ES_READONLY | ES_AUTOHSCROLL);
        button(hwnd, L"Set folder…", Choose);
        button(hwnd, L"Add folder…", Add);
        button(hwnd, L"Scan all", ScanAll);
        button(hwnd, L"Stop", Stop);
        input = edit(hwnd, Find, ES_AUTOHSCROLL);
        limit(input, 256);
        SendMessageW(input,
                     EM_SETCUEBANNER,
                     TRUE,
                     (LPARAM)L"Search names, descriptions, GUIDs, filenames and paths including "
                             L"FAR entries");
        list = control(hwnd,
                       WC_LISTVIEWW,
                       L"",
                       Results,
                       WS_TABSTOP | LVS_REPORT | LVS_OWNERDATA | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                       WS_EX_CLIENTEDGE);
        ListView_SetExtendedListViewStyle(
            list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
        int i = 0;
        for (auto title : {L"Catalog name", L"GUID", L"File path  /  FAR entry"}) {
            LVCOLUMNW col{};
            col.mask = LVCF_TEXT | LVCF_WIDTH;
            col.cx = 100;
            col.pszText = const_cast<wchar_t*>(title);
            ListView_InsertColumn(list, i, &col);
            ++i;
        }
        path = edit(hwnd, 0, ES_READONLY | ES_AUTOHSCROLL);
        status = label(hwnd, L"");
        button(hwnd, L"Open in browser", Open);
        button(hwnd, L"Close", IDCANCEL);
        layout();
        controls();
        SetWindowTextW(input, index.query.c_str());
        update(0);
        if (index.rows.empty())
            SetWindowTextW(status, L"Set a game or content folder, then choose Scan all.");
    }
    void command(int id, int event) {
        if (id == IDCANCEL) {
            DestroyWindow(hwnd);
            return;
        }
        if (id == Find && event == EN_CHANGE) {
            index.query = text(input);
            key = fold(index.query);
            update(0);
        } else if (id == Open || id == IDOK) {
            if (auto hit = current()) {
                selected = hit->location();
                DestroyWindow(hwnd);
            }
        } else if (id == Stop && busy)
            stop();
        else if (!busy && id == ScanAll)
            start();
        else if (!busy && (id == Choose || id == Add)) {
            auto folder =
                chooseFolder(hwnd, L"Choose a game or custom content folder to search recursively");
            if (folder.empty())
                return;
            scidwin::scope(folder);
            if (id == Choose)
                index.roots.clear();
            for (auto& other : index.roots)
                if (!_wcsicmp(other.c_str(), folder.c_str()))
                    return;
            index.roots.push_back(folder);
            start();
        }
    }
};
inline LRESULT CALLBACK procedure(HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
    auto s = (Dialog*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (message == WM_NCCREATE) {
        s = (Dialog*)((CREATESTRUCTW*)lp)->lpCreateParams;
        s->hwnd = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)s);
    }
    if (!s)
        return DefWindowProcW(hwnd, message, wp, lp);
    try {
        switch (message) {
        case WM_CREATE:
            s->create();
            return 0;
        case WM_SIZE:
            if (s->status)
                s->layout();
            return 0;
        case WM_GETMINMAXINFO:
            ((MINMAXINFO*)lp)->ptMinTrackSize = {scale(hwnd, 700), scale(hwnd, 360)};
            return 0;
        case WM_COMMAND:
            s->command(LOWORD(wp), HIWORD(wp));
            return 0;
        case WM_TIMER:
            if (s->busy)
                s->tick();
            return 0;
        case WM_NOTIFY: {
            auto n = (NMHDR*)lp;
            if (n->idFrom != Results)
                break;
            if (n->code == LVN_GETDISPINFOW) {
                auto& cell = ((NMLVDISPINFOW*)lp)->item;
                if ((cell.mask & LVIF_TEXT) && size_t(cell.iItem) < s->visible.size()) {
                    auto& hit = s->index.rows.at(s->visible[cell.iItem]);
                    auto& value = cell.iSubItem == 0   ? hit.name
                                  : cell.iSubItem == 1 ? hit.guid
                                                       : hit.path;
                    lstrcpynW(cell.pszText, value.c_str(), cell.cchTextMax);
                }
            } else if (n->code == LVN_ITEMCHANGED)
                s->selection();
            else if (n->code == NM_DBLCLK || n->code == NM_RETURN)
                PostMessageW(hwnd, WM_COMMAND, Open, 0);
            return 0;
        }
        case WM_DESTROY:
            KillTimer(hwnd, 1);
            s->index.partial |= s->busy;
            s->scan.reset();
            return 0;
        }
    } catch (const std::exception& e) {
        if (s->busy)
            s->stop();
        error(hwnd, e);
        if (message == WM_CREATE)
            return -1;
    }
    return DefWindowProcW(hwnd, message, wp, lp);
}
inline std::optional<app::Location> show(app::State* state) {
    if (!state->search) {
        state->search = std::make_shared<Index>();
        if (!state->root.empty())
            state->search->roots.push_back(state->root);
    }
    Dialog s(*state->search);
    auto owner = state->hwnd;
    WNDCLASSEXW cls{};
    cls.cbSize = sizeof(cls);
    cls.lpfnWndProc = dpiWindowProcedure<procedure>;
    cls.hInstance = instance;
    cls.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    cls.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    cls.lpszClassName = L"CatalogCuratorSearch";
    sc::require(RegisterClassExW(&cls) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS,
                "Cannot create the content search dialog");
    auto r = windowPlacement(owner, 840, 510);
    auto hwnd = CreateWindowExW(WS_EX_CONTROLPARENT,
                                cls.lpszClassName,
                                L"Search all content",
                                WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                r.left,
                                r.top,
                                r.right - r.left,
                                r.bottom - r.top,
                                owner,
                                nullptr,
                                instance,
                                &s);
    sc::require(hwnd, "Cannot open the content search dialog");
    EnableWindow(owner, FALSE);
    ShowWindow(hwnd, SW_SHOW);
    SetFocus(s.input);
    MSG message{};
    while (IsWindow(hwnd)) {
        int result = GetMessageW(&message, nullptr, 0, 0);
        if (result <= 0) {
            DestroyWindow(hwnd);
            if (!result)
                PostQuitMessage(int(message.wParam));
            break;
        }
        bool local = message.hwnd == hwnd || IsChild(hwnd, message.hwnd);
        if (!local || !IsDialogMessageW(hwnd, &message)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    if (IsWindow(owner)) {
        EnableWindow(owner, TRUE);
        SetForegroundWindow(owner);
    }
    return s.selected;
}
} // namespace scsearch
