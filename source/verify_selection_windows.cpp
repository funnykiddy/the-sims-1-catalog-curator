/* SPDX-License-Identifier: MPL-2.0
 * Windows-only integration smoke. All mutations use fresh Temp copies.
 * Does not start the application entry point, access the real backup vault,
 * show confirmation dialogs or invoke the real Recycle Bin.
 */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "main_window.hpp"
#include <cassert>
static HWND review(scselectedui::State& s, HWND owner) {
    WNDCLASSEXW c{};
    c.cbSize = sizeof(c);
    c.lpfnWndProc = scselectedui::procedure;
    c.hInstance = scui::instance;
    c.lpszClassName = L"CuratorSelectionSmoke114";
    assert(RegisterClassExW(&c) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS);
    auto w = CreateWindowExW(0,
                             c.lpszClassName,
                             L"Selection test",
                             WS_OVERLAPPEDWINDOW,
                             0,
                             0,
                             940,
                             680,
                             owner,
                             nullptr,
                             scui::instance,
                             &s);
    assert(w);
    return w;
}
static void capture(scselectedui::State& s) {
    size_t n = 0;
    while (s.phase == scselectedui::Phase::Capture) {
        scselectedui::captureTick(&s);
        assert(++n < 1000000);
    }
}
static void apply(scselectedui::State& s) {
    s.queue = scselection::Queue(s.jobs.size());
    s.phase = scselectedui::Phase::Apply;
    size_t n = 0;
    while (s.phase == scselectedui::Phase::Apply) {
        scselectedui::applyTick(&s);
        assert(++n < 1000000);
    }
}
static int CALLBACK ascending(LPARAM a, LPARAM b, LPARAM) {
    return a < b ? -1 : a > b ? 1 : 0;
}
int wmain(int argc, wchar_t** argv) {
    if (argc != 2) {
        fputs("Usage: verify_selection_windows.exe sample.wll\n", stderr);
        return 2;
    }
    try {
        scfiles::ComSession com;
        assert(SUCCEEDED(com.hr));
        scui::instance = GetModuleHandleW(nullptr);
        scui::font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        INITCOMMONCONTROLSEX init{sizeof(init),
                                  ICC_STANDARD_CLASSES | ICC_LISTVIEW_CLASSES | ICC_PROGRESS_CLASS};
        assert(InitCommonControlsEx(&init));
        scfiles::LockedIff original(argv[1]);
        auto bytes = original.bytes();
        auto hash = scsha256::digest(bytes);
        wchar_t temp[MAX_PATH + 1]{}, unique[MAX_PATH + 1]{};
        assert(GetTempPathW(MAX_PATH, temp) && GetTempFileNameW(temp, L"ccm", 0, unique) &&
               DeleteFileW(unique) && CreateDirectoryW(unique, nullptr));
        std::wstring root = unique, one = root + L"\\one.wll", two = root + L"\\two.wll",
                     other = root + L"\\unselected.wll";
        for (auto p : {one, two, other})
            scbackup::writeChecked(p, bytes);
        HWND owner = CreateWindowExW(0,
                                     L"STATIC",
                                     L"Selection test owner",
                                     WS_OVERLAPPEDWINDOW,
                                     0,
                                     0,
                                     1000,
                                     720,
                                     nullptr,
                                     nullptr,
                                     scui::instance,
                                     nullptr);
        assert(owner);
        app::State main;
        main.hwnd = owner;
        main.list = scui::control(owner,
                                  WC_LISTVIEWW,
                                  L"",
                                  app::Files,
                                  WS_TABSTOP | LVS_ICON | LVS_AUTOARRANGE | LVS_SHOWSELALWAYS);
        main.items = {{L"one.wll", one}, {L"unselected.wll", other}, {L"two.wll", two}};
        for (int id : {2, 1, 0}) {
            LVITEMW item{};
            item.mask = LVIF_TEXT | LVIF_PARAM;
            item.iItem = ListView_GetItemCount(main.list);
            item.pszText = main.items[size_t(id)].name.data();
            item.lParam = id;
            assert(ListView_InsertItem(main.list, &item) >= 0);
        }
        ListView_SetItemState(main.list, 0, LVIS_SELECTED, LVIS_SELECTED);
        ListView_SetItemState(
            main.list, 2, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        assert(ListView_GetSelectedCount(main.list) == 2 &&
               app::selectedItems(&main) == std::vector<int>({2, 0}) &&
               app::selectedRow(&main) == 0);
        ListView_SortItems(main.list, ascending, 0);
        assert(app::selectedItems(&main) == std::vector<int>({0, 2}) &&
               app::selectedRow(&main) == 0);
        ListView_SetItemState(main.list, 1, LVIS_FOCUSED, LVIS_FOCUSED);
        assert(app::selectedRow(&main) == 0);
        std::vector<std::wstring> paths;
        for (int id : app::selectedItems(&main))
            paths.push_back(main.items[size_t(id)].path);
        assert(paths == std::vector<std::wstring>({one, two}));
        scselectedui::State set;
        scselectedui::prepare(set, paths, scselectedui::Action::SetReadOnly);
        auto w = review(set, owner);
        assert(!IsWindowEnabled(GetDlgItem(w, scselectedui::Run)));
        capture(set);
        assert(set.phase == scselectedui::Phase::Review && set.ready == 2 &&
               set.queue.changed == 0);
        auto text = scui::text(set.body);
        assert(text.find(one) != std::wstring::npos && text.find(two) != std::wstring::npos &&
               text.find(other) == std::wstring::npos);
        assert(!(GetFileAttributesW(one.c_str()) & FILE_ATTRIBUTE_READONLY));
        apply(set);
        assert(set.queue.changed == 2 && set.queue.failed == 0);
        assert((GetFileAttributesW(one.c_str()) & FILE_ATTRIBUTE_READONLY) &&
               (GetFileAttributesW(two.c_str()) & FILE_ATTRIBUTE_READONLY) &&
               !(GetFileAttributesW(other.c_str()) & FILE_ATTRIBUTE_READONLY));
        DestroyWindow(w);
        scselectedui::State stop;
        scselectedui::prepare(stop, paths, scselectedui::Action::ClearReadOnly);
        w = review(stop, owner);
        capture(stop);
        scselectedui::stop(&stop);
        assert(!IsWindow(w) && (GetFileAttributesW(one.c_str()) & FILE_ATTRIBUTE_READONLY));
        scselectedui::State stale;
        scselectedui::prepare(stale, paths, scselectedui::Action::ClearReadOnly);
        w = review(stale, owner);
        capture(stale);
        assert(SetFileAttributesW(two.c_str(), FILE_ATTRIBUTE_NORMAL));
        apply(stale);
        assert(stale.queue.changed == 1 && stale.queue.failed == 1);
        assert(!(GetFileAttributesW(one.c_str()) & FILE_ATTRIBUTE_READONLY));
        DestroyWindow(w);
        scselectedui::State boundary;
        scselectedui::prepare(boundary, paths, scselectedui::Action::SetReadOnly);
        w = review(boundary, owner);
        capture(boundary);
        boundary.phase = scselectedui::Phase::Apply;
        boundary.queue = scselection::Queue(paths.size());
        boundary.processing = true;
        scselectedui::stop(&boundary);
        assert(boundary.stopRequested && boundary.queue.active());
        while (boundary.queue.processed() == 0)
            scselectedui::applyTick(&boundary);
        boundary.processing = false;
        scselectedui::stop(&boundary);
        assert(boundary.phase == scselectedui::Phase::Done && boundary.queue.processed() == 1 &&
               boundary.queue.changed == 1 &&
               (GetFileAttributesW(one.c_str()) & FILE_ATTRIBUTE_READONLY) &&
               !(GetFileAttributesW(two.c_str()) & FILE_ATTRIBUTE_READONLY));
        DestroyWindow(w);
        scselectedui::State pin;
        scselectedui::prepare(
            pin, {one}, scselectedui::Action::Recycle, {}, one, "a mismatching preview hash");
        w = review(pin, owner);
        capture(pin);
        assert(pin.ready == 0 && !pin.jobs[0].ready &&
               !IsWindowEnabled(GetDlgItem(w, scselectedui::Run)));
        DestroyWindow(w);
        auto a = scorganizewin::createFolder(root, L"A"),
             b = scorganizewin::createFolder(root, L"B"),
             dest = scorganizewin::createFolder(root, L"dest");
        auto aa = a + L"\\duplicate.wll", bb = b + L"\\duplicate.wll";
        scbackup::writeChecked(aa, bytes);
        scbackup::writeChecked(bb, bytes);
        scselectedui::State duplicates;
        scselectedui::prepare(duplicates, {aa, bb}, scselectedui::Action::Move, dest);
        assert(!duplicates.jobs[0].message.empty() && !duplicates.jobs[1].message.empty());
        assert(scbackup::read(aa) == bytes && scbackup::read(bb) == bytes &&
               scfiles::missing(dest + L"\\duplicate.wll"));
        assert(scbackup::read(one) == bytes && scbackup::read(two) == bytes &&
               scbackup::read(other) == bytes && scsha256::digest(original.bytes()) == hash);
        DestroyWindow(owner);
        for (auto& e : std::filesystem::recursive_directory_iterator(root))
            if (e.is_regular_file())
                SetFileAttributesW(e.path().c_str(), FILE_ATTRIBUTE_NORMAL);
        std::filesystem::remove_all(root);
        puts("PASS: real list-view multi-selection and focus map to exact file identities across "
             "sorting; hidden/unselected rows excluded");
        puts("PASS: review/cancel do not mutate; selected-only read-only batches verify snapshots; "
             "changed files, preview mismatches and duplicate destinations refused; input "
             "unchanged");
        return 0;
    } catch (const scfiles::Failure& e) {
        fwprintf(stderr, L"Selection test failed: %ls\n", e.message.c_str());
        return 1;
    } catch (const std::exception& e) {
        fprintf(stderr, "Selection test failed: %s\n", e.what());
        return 1;
    }
}
