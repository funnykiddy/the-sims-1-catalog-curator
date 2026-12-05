/* SPDX-License-Identifier: MPL-2.0
 * Windows-only integration smoke. Creates Temp files, never starts the app
 * entry point or uses game files, real backups/preferences or the Recycle Bin.
 * Review decisions are supplied directly; no confirmation dialog is automated.
 */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "main_window.hpp"
#include <cassert>
static HWND progress(scattrui::State& state, HWND owner) {
    WNDCLASSEXW c{};
    c.cbSize = sizeof(c);
    c.lpfnWndProc = scattrui::procedure;
    c.hInstance = scui::instance;
    c.lpszClassName = L"CuratorFolderReadOnlySmoke100pre1";
    assert(RegisterClassExW(&c) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS);
    HWND w = CreateWindowExW(0,
                             c.lpszClassName,
                             L"Folder attribute test",
                             WS_OVERLAPPEDWINDOW,
                             0,
                             0,
                             760,
                             480,
                             owner,
                             nullptr,
                             scui::instance,
                             &state);
    assert(w);
    KillTimer(w, 1);
    return w;
}
static void prepare(scattrui::State& state) {
    size_t steps = 0;
    while (state.plan->phase() == scattrfolder::Phase::Scanning) {
        state.plan->step(1);
        assert(++steps < 10000);
    }
}
static bool enabled(HWND window, int id) {
    auto flags = GetMenuState(GetMenu(window), id, MF_BYCOMMAND);
    assert(flags != UINT(-1));
    return !(flags & (MF_DISABLED | MF_GRAYED));
}
int wmain() {
    try {
        scfiles::ComSession com;
        assert(SUCCEEDED(com.hr));
        scui::instance = GetModuleHandleW(nullptr);
        scui::font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        INITCOMMONCONTROLSEX init{sizeof(init),
                                  ICC_STANDARD_CLASSES | ICC_LISTVIEW_CLASSES | ICC_PROGRESS_CLASS};
        assert(InitCommonControlsEx(&init));
        wchar_t temp[MAX_PATH], unique[MAX_PATH];
        DWORD n = GetTempPathW(MAX_PATH, temp);
        assert(n && n < MAX_PATH && GetTempFileNameW(temp, L"SCA", 0, unique) &&
               DeleteFileW(unique) && CreateDirectoryW(unique, nullptr));
        std::wstring root = unique, sub = root + L"\\Sub", top = root + L"\\same.iff",
                     deep = sub + L"\\same.iff", unicode = sub + L"\\café.IFF",
                     wall = root + L"\\wall.wll", other = root + L"\\notes.txt";
        struct Cleanup {
            std::wstring root, sub;
            std::vector<std::wstring> files;
            ~Cleanup() {
                for (auto& p : files) {
                    SetFileAttributesW(p.c_str(), FILE_ATTRIBUTE_NORMAL);
                    DeleteFileW(p.c_str());
                }
                RemoveDirectoryW(sub.c_str());
                RemoveDirectoryW(root.c_str());
            }
        } cleanup{root, sub, {top, deep, unicode, wall, other}};
        assert(CreateDirectoryW(sub.c_str(), nullptr));
        sc::Bytes bytes = {
            'n', 'o', 't', ' ', 'a', ' ', 'p', 'a', 'r', 's', 'e', 'd', ' ', 'I', 'F', 'F'};
        for (auto& p : cleanup.files)
            scbackup::writeChecked(p, bytes);
        std::vector<DWORD> before;
        for (auto& p : cleanup.files)
            before.push_back(GetFileAttributesW(p.c_str()));
        DWORD folderBefore = GetFileAttributesW(sub.c_str());
        HWND owner = CreateWindowExW(0,
                                     L"STATIC",
                                     L"Folder batch test owner",
                                     WS_OVERLAPPEDWINDOW,
                                     0,
                                     0,
                                     900,
                                     640,
                                     nullptr,
                                     nullptr,
                                     scui::instance,
                                     nullptr);
        assert(owner);
        HMENU menu = CreateMenu(), tools = CreatePopupMenu();
        assert(menu && tools);
        AppendMenuW(tools, MF_STRING, app::SetAllReadOnly, L"Set folder files read-only");
        AppendMenuW(tools, MF_STRING, app::ClearAllReadOnly, L"Clear folder read-only");
        AppendMenuW(menu, MF_POPUP, (UINT_PTR)tools, L"Tools");
        assert(SetMenu(owner, menu));
        app::State main;
        main.hwnd = owner;
        main.current = root;
        main.list = CreateWindowExW(0,
                                    WC_LISTVIEWW,
                                    L"",
                                    WS_CHILD | LVS_ICON,
                                    0,
                                    0,
                                    100,
                                    100,
                                    owner,
                                    nullptr,
                                    scui::instance,
                                    nullptr);
        assert(main.list);
        main.scan = std::make_unique<scscan::Scanner>(root, true, 1);
        assert(main.items.empty() && main.scan->active());
        app::actions(&main);
        assert(enabled(owner, app::SetAllReadOnly) && enabled(owner, app::ClearAllReadOnly));
        std::vector<scscan::File> browser;
        while (main.scan->active())
            main.scan->step(browser, 128);
        assert(main.scan->limitReached);
        app::actions(&main);
        assert(enabled(owner, app::SetAllReadOnly));
        main.action = true;
        app::actions(&main);
        assert(!enabled(owner, app::SetAllReadOnly));
        main.action = false;
        main.current.clear();
        app::actions(&main);
        assert(!enabled(owner, app::SetAllReadOnly));
        main.current = root;
        main.kind = sccontent::Kind::Walls;
        app::actions(&main);
        wchar_t title[200]{};
        GetMenuStringW(menu, app::SetAllReadOnly, title, 200, MF_BYCOMMAND);
        assert(wcsstr(title, L".wll"));
        scattrui::State no(true, root, true, sccontent::Kind::Objects);
        HWND nw = progress(no, owner);
        prepare(no);
        assert(no.plan->paths().size() == 3 && !no.approved && no.batch.processed() == 0);
        auto prompt = scattrui::reviewPrompt(no);
        assert(prompt.find(root) != std::wstring::npos &&
               prompt.find(L".iff") != std::wstring::npos &&
               prompt.find(L"3 objects") != std::wstring::npos &&
               prompt.find(L"included") != std::wstring::npos);
        scattrui::beginApply(&no, false);
        assert(no.finished && !no.approved && no.batch.processed() == 0);
        DestroyWindow(nw);
        for (size_t i = 0; i < cleanup.files.size(); i++)
            assert(GetFileAttributesW(cleanup.files[i].c_str()) == before[i]);
        scattrui::State set(true, root, true, sccontent::Kind::Objects);
        HWND sw = progress(set, owner);
        prepare(set);
        scattrui::beginApply(&set, true);
        size_t ticks = 0;
        while (!set.finished) {
            SendMessageW(sw, WM_TIMER, 1, 0);
            assert(++ticks < 1000);
        }
        assert(set.batch.changed == 3 && set.batch.failed == 0 && set.batch.processed() == 3);
        DestroyWindow(sw);
        for (auto& p : {top, deep, unicode})
            assert(GetFileAttributesW(p.c_str()) & FILE_ATTRIBUTE_READONLY);
        assert(!(GetFileAttributesW(wall.c_str()) & FILE_ATTRIBUTE_READONLY) &&
               !(GetFileAttributesW(other.c_str()) & FILE_ATTRIBUTE_READONLY) &&
               GetFileAttributesW(sub.c_str()) == folderBefore);
        scattrui::State clear(false, root, false, sccontent::Kind::Objects);
        HWND cw = progress(clear, owner);
        prepare(clear);
        assert(clear.plan->paths().size() == 1);
        scattrui::beginApply(&clear, true);
        while (!clear.finished)
            SendMessageW(cw, WM_TIMER, 1, 0);
        assert(clear.batch.changed == 1 &&
               !(GetFileAttributesW(top.c_str()) & FILE_ATTRIBUTE_READONLY) &&
               (GetFileAttributesW(deep.c_str()) & FILE_ATTRIBUTE_READONLY));
        DestroyWindow(cw);
        scattrui::State stop(false, root, true, sccontent::Kind::Objects);
        HWND tw = progress(stop, owner);
        prepare(stop);
        scattrui::beginApply(&stop, true);
        stop.batch.step(scattrwin::apply, 1);
        SendMessageW(tw, WM_COMMAND, scattrui::Close, 0);
        assert(stop.finished && stop.batch.cancelled() && stop.batch.processed() == 1);
        SendMessageW(tw, WM_TIMER, 1, 0);
        assert(stop.batch.processed() == 1);
        DestroyWindow(tw);
        scattrui::State limited(true, root, true, sccontent::Kind::Objects, 1);
        HWND lw = progress(limited, owner);
        prepare(limited);
        assert(limited.plan->phase() == scattrfolder::Phase::Incomplete);
        SendMessageW(lw, WM_TIMER, 1, 0);
        assert(limited.finished && !limited.approved && limited.batch.processed() == 0);
        DestroyWindow(lw);
        for (auto& p : cleanup.files)
            assert(scbackup::read(p) == bytes);
        DestroyWindow(owner);
        puts("PASS: folder menus work with empty grid and active/limited browser scans; "
             "busy/no-folder guards and current-type labels remain");
        puts("PASS: no-confirmation path writes nothing; explicit Temp-only set/clear uses "
             "recursive/shallow scopes, preserves unrelated files/folders/content, and Stop "
             "retains completed work");
        return 0;
    } catch (const scfiles::Failure& e) {
        fwprintf(stderr, L"Folder batch smoke failed: %ls\n", e.message.c_str());
        return 1;
    } catch (const std::exception& e) {
        fprintf(stderr, "Folder batch smoke failed: %s\n", e.what());
        return 1;
    }
}
