/* SPDX-License-Identifier: MPL-2.0
 * Windows-only checks. All preference writes use a new Windows Temp folder.
 * The input fixture is read-only to this test; no IFF is saved.
 */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "editor.hpp"
#include <cassert>
#include <functional>
static void fails(const std::function<void()>& f) {
    bool bad = false;
    try {
        f();
    } catch (const std::exception&) {
        bad = true;
    }
    assert(bad);
}
static HWND popup(HWND owner,
                  scpresetsui::State& state,
                  const scpresets::Settings& values,
                  const std::wstring& store) {
    state.input = values;
    state.storeDirectory = store;
    HWND window = CreateWindowExW(WS_EX_CONTROLPARENT,
                                  L"CuratorTestPresets19",
                                  L"Presets test",
                                  WS_OVERLAPPEDWINDOW,
                                  20,
                                  20,
                                  1060,
                                  760,
                                  owner,
                                  nullptr,
                                  scui::instance,
                                  &state);
    assert(window);
    return window;
}
int wmain(int argc, wchar_t** argv) {
    if (argc != 2) {
        fputs("Usage: verify_presets_windows.exe path/to/jack.iff\n", stderr);
        return 2;
    }
    try {
        scui::instance = GetModuleHandleW(nullptr);
        scui::font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        INITCOMMONCONTROLSEX init{sizeof(init), ICC_LISTVIEW_CLASSES | ICC_TAB_CLASSES};
        assert(InitCommonControlsEx(&init));
        scui::registerPreview();
        scfiles::LockedIff source(argv[1]);
        auto bytes = source.bytes();
        wchar_t temp[MAX_PATH + 1]{}, name[MAX_PATH + 1]{};
        assert(GetTempPathW(MAX_PATH, temp) && GetTempFileNameW(temp, L"ccp", 0, name));
        assert(DeleteFileW(name) && CreateDirectoryW(name, nullptr));
        std::wstring root = name, store = root + L"\\preferences";
        sceditor::State parent;
        parent.path = source.path();
        parent.doc = std::make_unique<sccatalog::Document>(bytes);
        parent.primary = parent.doc->objects[0].id;
        WNDCLASSEXW c{};
        c.cbSize = sizeof(c);
        c.hInstance = scui::instance;
        c.lpfnWndProc = sceditor::procedure;
        c.lpszClassName = L"CuratorTestPresetParent19";
        assert(RegisterClassExW(&c));
        HWND editor = CreateWindowExW(WS_EX_CONTROLPARENT,
                                      c.lpszClassName,
                                      L"Editor test",
                                      WS_OVERLAPPEDWINDOW,
                                      0,
                                      0,
                                      960,
                                      700,
                                      nullptr,
                                      nullptr,
                                      scui::instance,
                                      &parent);
        assert(editor && GetDlgItem(editor, sceditor::Presets));
        SetWindowTextW(parent.name, L"Unsaved name");
        SetWindowTextW(parent.description, L"Unsaved description");
        SetWindowTextW(parent.cost, L"123");
        sceditor::stage(&parent);
        auto texts = parent.staged;
        auto current = sceditor::categoryValues(&parent);
        bool dirty = parent.dirty;
        c.lpfnWndProc = scpresetsui::procedure;
        c.lpszClassName = L"CuratorTestPresets19";
        assert(RegisterClassExW(&c));
        scpresetsui::State cancel;
        auto window = popup(editor, cancel, current, store);
        assert(cancel.selected == 0 && cancel.checked == 0 &&
               !IsWindowEnabled(GetDlgItem(window, scpresetsui::Use)) &&
               GetFileAttributesW(store.c_str()) == INVALID_FILE_ATTRIBUTES);
        SendMessageW(window, WM_CLOSE, 0, 0);
        assert(!cancel.used && sceditor::categoryValues(&parent) == current &&
               parent.dirty == dirty);
        scpresetsui::State child;
        window = popup(editor, child, current, store);
        SendMessageW(child.presets, LB_SETCURSEL, 1, 0);
        SendMessageW(window, WM_COMMAND, MAKEWPARAM(scpresetsui::Presets, LBN_SELCHANGE), 0);
        assert(child.checked == 0 && sceditor::categoryValues(&parent) == current);
        ListView_SetCheckState(child.groups, 1, TRUE);
        assert(child.checked == 2 && IsWindowEnabled(GetDlgItem(window, scpresetsui::Use)));
        assert(scui::text(child.preview).find(L"Current:") != std::wstring::npos &&
               scui::text(child.preview).find(L"Proposed:") != std::wstring::npos);
        auto expected = scpresets::apply(current, child.draft, 2);
        SendMessageW(window, WM_COMMAND, scpresetsui::Use, 0);
        assert(child.output == expected && child.used == (expected != current));
        sceditor::stagePreset(&parent, child.output);
        assert(sceditor::categoryValues(&parent) == expected && parent.staged == texts &&
               scui::text(parent.name) == L"Unsaved name" && scui::text(parent.cost) == L"123" &&
               parent.diskOriginal == bytes && parent.doc->original == bytes && !parent.saved);
        auto later = expected;
        later[0] ^= 4;
        sceditor::stagePreset(&parent, later);
        assert(sceditor::categoryValues(&parent) == later);
        assert(GetFileAttributesW(store.c_str()) == INVALID_FILE_ATTRIBUTES);
        HWND emptyMain = CreateWindowExW(0,
                                         L"STATIC",
                                         L"No object selected",
                                         WS_OVERLAPPEDWINDOW,
                                         0,
                                         0,
                                         900,
                                         700,
                                         nullptr,
                                         nullptr,
                                         scui::instance,
                                         nullptr);
        assert(emptyMain);
        scpresetsui::State manager;
        manager.managementOnly = true;
        window = popup(emptyMain, manager, {}, store);
        assert(manager.selected == 0 && manager.checked == 0 && !manager.used &&
               !IsWindowEnabled(GetDlgItem(window, scpresetsui::Use)) &&
               !(GetWindowLongPtrW(GetDlgItem(window, scpresetsui::Use), GWL_STYLE) & WS_VISIBLE));
        assert(scui::text(GetDlgItem(window, scpresetsui::SaveCurrent)) == L"New blank preset" &&
               GetFileAttributesW(store.c_str()) == INVALID_FILE_ATTRIBUTES);
        SendMessageW(manager.presets, LB_SETCURSEL, 1, 0);
        SendMessageW(window, WM_COMMAND, MAKEWPARAM(scpresetsui::Presets, LBN_SELCHANGE), 0);
        assert(manager.checked == 3 && manager.draft.values[1] == 32 &&
               !IsWindowEnabled(GetDlgItem(window, scpresetsui::Use)));
        assert(scui::text(manager.preview).find(L"Current:") == std::wstring::npos);
        ListView_SetCheckState(manager.groups, 7, TRUE);
        SendMessageW(manager.categories[8].list, LB_SETCARETINDEX, 2, FALSE);
        SendMessageW(manager.categories[8].list, LB_SETSEL, TRUE, 2);
        SendMessageW(window, WM_COMMAND, MAKEWPARAM(scpresetsui::FirstField + 8, LBN_SELCHANGE), 0);
        assert(manager.checked == (3 | 128) && manager.draft.values[8] == 2);
        scpresets::Preset managed;
        managed.id = 1;
        managed.name = "Manager recipe";
        managed.groups = manager.checked;
        managed.values = scpresets::capture(manager.draft.values);
        scpresetsui::librarySave(&manager, {managed}, managed.id);
        assert(scpresetstore::load(store).presets[0].values[8] == 2 &&
               manager.checked == (3 | 128));
        SendMessageW(window, WM_COMMAND, scpresetsui::SaveCurrent, 0);
        assert(manager.selected == 0 && manager.checked == 0 &&
               manager.draft.values == scpresets::Settings{});
        SendMessageW(window, WM_CLOSE, 0, 0);
        DestroyWindow(emptyMain);
        assert(!manager.used && source.bytes() == bytes && parent.staged == texts &&
               sceditor::categoryValues(&parent) == later);
        auto snapshot = scpresetstore::load(store);
        scpresets::Preset custom;
        custom.id = 1;
        custom.name = u8"My chair 椅子";
        custom.groups = 3;
        custom.values = scpresets::capture(current);
        snapshot = scpresetstore::save(snapshot, {custom}, store);
        assert(scpresetstore::load(store).presets[0].name == custom.name);
        auto stale = snapshot;
        custom.name = "Renamed chair";
        snapshot = scpresetstore::save(snapshot, {custom}, store);
        fails([&] { scpresetstore::save(stale, {custom}, store); });
        snapshot = scpresetstore::save(snapshot, {}, store);
        assert(scpresetstore::load(store).presets.empty());
        // Other uses bit 4. Miscellaneous also exposes Pets and Magic.
        constexpr uint16_t masks[] = {31, 31, 31, 31, 31, 31, 127, 31};
        assert(sccategoryui::subs.size() == std::size(masks));
        for (size_t i = 0; i < std::size(masks); i++)
            assert(scpresets::subMask(uint16_t(1u << i)) == masks[i]);
        auto help = sccuratorassist::show(editor, false, "presets");
        auto hs = (sccuratorassist::State*)GetWindowLongPtrW(help, GWLP_USERDATA);
        assert(hs && (GetWindowLongPtrW(hs->list, GWL_STYLE) & WS_VSCROLL) &&
               (GetWindowLongPtrW(hs->body, GWL_STYLE) & ES_READONLY));
        assert(scui::text(hs->body).find(L"No preset is selected") != std::wstring::npos);
        SetWindowTextW(hs->search, L"no-such-feature-123");
        assert(hs->shown.empty());
        sccuratorassist::show(editor, false, "presets");
        assert(!hs->shown.empty());
        auto about = sccuratorassist::show(editor, true);
        auto as = (sccuratorassist::State*)GetWindowLongPtrW(about, GWLP_USERDATA);
        auto info = scui::text(as->body);
        assert(help != about && info.find(L"funnykiddy") != std::wstring::npos &&
               info.find(L"AI-assisted") != std::wstring::npos &&
               info.find(CURATOR_VERSION_W) != std::wstring::npos &&
               info.find(CURATOR_UPDATED_W) != std::wstring::npos);
        DestroyWindow(help);
        DestroyWindow(about);
        assert(parent.staged == texts && source.bytes() == bytes);
        assert(DeleteFileW((store + L"\\presets.ccp").c_str()) && RemoveDirectoryW(store.c_str()) &&
               RemoveDirectoryW(root.c_str()));
        DestroyWindow(editor);
        puts("PASS: no default preset, explicit group preview/application, before/after manual "
             "customization, unchanged name/description/price/initial bytes and no implicit "
             "preference writes");
        puts("PASS: custom preset persistence/rename/delete/conflict protection in a disposable "
             "Temp folder; separate searchable Help/About with credits, AI acknowledgement and "
             "version/date; source IFF unchanged");
        return 0;
    } catch (const std::exception& e) {
        fprintf(stderr, "FAIL: %s\n", e.what());
        return 1;
    }
}
