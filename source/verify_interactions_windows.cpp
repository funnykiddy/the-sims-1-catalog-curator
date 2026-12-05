/* SPDX-License-Identifier: MPL-2.0
 * Windows-only interaction popup/staging check. Reads a fixture; writes no IFFs.
 * Pass jack.iff from the supplied fixtures. This is not an in-game test.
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
static sc::Bytes load(const wchar_t* path) {
    FILE* f = _wfopen(path, L"rb");
    auto b = sc::readFile(f);
    fclose(f);
    return b;
}
static HWND
popup(HWND owner, scinteractionui::State& state, const sc::Bytes& bytes, uint16_t primary) {
    state.path = L"Read-only test fixture";
    state.original = bytes;
    state.primary = primary;
    HWND result = CreateWindowExW(WS_EX_CONTROLPARENT,
                                  L"SimCatTestInteractions17",
                                  L"Interaction test",
                                  WS_OVERLAPPEDWINDOW,
                                  20,
                                  20,
                                  960,
                                  720,
                                  owner,
                                  nullptr,
                                  scui::instance,
                                  &state);
    assert(result);
    return result;
}
int wmain(int argc, wchar_t** argv) {
    if (argc != 2) {
        fputs("Usage: verify_interactions_windows.exe path/to/jack.iff\n", stderr);
        return 2;
    }
    try {
        scui::instance = GetModuleHandleW(nullptr);
        scui::font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        INITCOMMONCONTROLSEX init{sizeof(init), ICC_TAB_CLASSES};
        assert(InitCommonControlsEx(&init));
        scui::registerPreview();
        auto bytes = load(argv[1]);
        sceditor::State parent;
        parent.path = argv[1];
        parent.doc = std::make_unique<sccatalog::Document>(bytes);
        parent.primary = parent.doc->objects[0].id;
        WNDCLASSEXW cls{};
        cls.cbSize = sizeof(cls);
        cls.hInstance = scui::instance;
        cls.lpfnWndProc = sceditor::procedure;
        cls.lpszClassName = L"SimCatTestInteractionParent17";
        assert(RegisterClassExW(&cls));
        HWND owner = CreateWindowExW(WS_EX_CONTROLPARENT,
                                     cls.lpszClassName,
                                     L"Parent editor test",
                                     WS_OVERLAPPEDWINDOW,
                                     0,
                                     0,
                                     960,
                                     700,
                                     nullptr,
                                     nullptr,
                                     scui::instance,
                                     &parent);
        assert(owner);
        assert(GetDlgItem(owner, sceditor::ViewObject) &&
               GetDlgItem(owner, sceditor::Interactions));
        assert(parent.textAvailable && parent.diskOriginal == bytes);
        SetWindowTextW(parent.description, L"Unsaved parent description");
        SetWindowTextW(parent.cost, L"123");
        sceditor::stage(&parent);
        auto parentStaged = parent.staged;
        auto category = sceditor::selection(parent.groups[0]);
        cls.lpfnWndProc = scinteractionui::procedure;
        cls.lpszClassName = L"SimCatTestInteractions17";
        assert(RegisterClassExW(&cls));
        scinteractionui::State child;
        HWND window = popup(owner, child, bytes, parent.primary);
        assert(child.doc && !child.doc->shared && child.entry == 0);
        auto entry = child.doc->table.entries[0];
        auto flags = child.doc->table.value(entry.flags);
        HWND adults = child.general[sclayout::InteractionAdults];
        bool adult = SendMessageW(adults, BM_GETCHECK, 0, 0) == BST_CHECKED;
        assert(adult == !(flags & scinteract::noAdult));
        SetWindowTextW(scinteractionui::name(&child), L"Viewer interaction test");
        SendMessageW(adults, BM_SETCHECK, adult ? BST_UNCHECKED : BST_CHECKED, 0);
        SendMessageW(window, WM_COMMAND, MAKEWPARAM(scinteractionui::Adults, BN_CLICKED), 0);
        TabCtrl_SetCurSel(child.tabs, 1);
        NMHDR notification{child.tabs, scinteractionui::Tabs, TCN_SELCHANGE};
        SendMessageW(window, WM_NOTIFY, scinteractionui::Tabs, (LPARAM)&notification);
        assert(child.tab == 1);
        SetWindowTextW(child.advanced[sclayout::Autonomy], L"51");
        auto fun = std::find(child.motiveIndexes.begin(), child.motiveIndexes.end(), size_t(15));
        assert(fun != child.motiveIndexes.end());
        SendMessageW(child.advanced[sclayout::MotiveList],
                     LB_SETCURSEL,
                     fun - child.motiveIndexes.begin(),
                     0);
        SendMessageW(window, WM_COMMAND, MAKEWPARAM(scinteractionui::Motives, LBN_SELCHANGE), 0);
        assert(child.motive == 15);
        SetWindowTextW(child.advanced[sclayout::MotiveMinimum], L"3");
        SetWindowTextW(child.advanced[sclayout::MotiveMaximum], L"40");
        SendMessageW(child.advanced[sclayout::Personality], CB_SETCURSEL, 7, 0);
        auto before = child.changes.fields;
        SetWindowTextW(child.advanced[sclayout::Autonomy], L"4294967296");
        fails([&] { scinteractionui::stage(&child); });
        assert(before == child.changes.fields);
        SetWindowTextW(child.advanced[sclayout::Autonomy], L"51");
        SendMessageW(window, WM_COMMAND, MAKEWPARAM(scinteractionui::View, BN_CLICKED), 0);
        assert(IsWindow(child.viewer) && GetWindow(child.viewer, GW_OWNER) == window);
        HWND viewer = child.viewer;
        SendMessageW(window, WM_COMMAND, MAKEWPARAM(scinteractionui::Apply, BN_CLICKED), 0);
        assert(child.applied && !IsWindow(window) && !IsWindow(viewer));
        assert(load(argv[1]) == bytes);
        scinteract::Document checked(child.output, parent.primary);
        const auto& updated = checked.table.entries[0];
        assert(checked.table.value(updated.flags) == (flags ^ scinteract::noAdult) &&
               checked.table.value(updated.autonomy) == 51);
        assert(checked.names->records[*checked.nameRecord(0, 1)].value ==
               "Viewer interaction test");
        assert(checked.table.value(updated.motives[15].delta) == 37);
        sceditor::stageInteractions(&parent, child.output);
        assert(parent.dirty && !parent.saved && parent.diskOriginal == bytes &&
               parent.doc->original == child.output);
        assert(parent.staged == parentStaged &&
               scui::text(parent.description) == L"Unsaved parent description" &&
               scui::text(parent.cost) == L"123" &&
               sceditor::selection(parent.groups[0]) == category);
        scinteractionui::State noChange;
        window = popup(owner, noChange, parent.doc->original, parent.primary);
        SendMessageW(window, WM_COMMAND, MAKEWPARAM(scinteractionui::Apply, BN_CLICKED), 0);
        assert(!noChange.applied && noChange.output == parent.doc->original);
        auto resources = checked.catalog.resources;
        auto position = checked.catalog.object(parent.primary)
                            .resource; // Selected OBJD, not a first-table guess.
        sccatalog::put(resources[position].data, 14, 65535);
        auto missing = scwrite::rebuild(bytes, resources);
        scinteractionui::State unavailable;
        window = popup(owner, unavailable, missing, parent.primary);
        assert(!unavailable.doc && !IsWindowEnabled(GetDlgItem(window, scinteractionui::Apply)) &&
               !IsWindowEnabled(scinteractionui::name(&unavailable)) &&
               IsWindowEnabled(GetDlgItem(window, scinteractionui::View)));
        DestroyWindow(window);
        resources = checked.catalog.resources;
        auto extra = scwrite::newResource("OBJD", 65530, 16, "Other primary");
        extra.data = resources[position].data;
        sccatalog::put(extra.data, 20, 0);
        sccatalog::put(extra.data, 22, 0);
        resources.push_back(extra);
        scinteractionui::State shared;
        window = popup(owner, shared, scwrite::rebuild(bytes, resources), parent.primary);
        assert(shared.doc && shared.doc->shared &&
               !IsWindowEnabled(GetDlgItem(window, scinteractionui::Apply)) &&
               !IsWindowEnabled(shared.general[sclayout::InteractionAdults]));
        DestroyWindow(window);
        DestroyWindow(owner);
        assert(load(argv[1]) == bytes);
        puts("PASS: child Apply stages interaction changes without writing; parent "
             "text/price/categories and initial disk snapshot remain intact; no-op Apply is "
             "unchanged");
        puts("PASS: inverse adult flag, name, threshold, motive range and validation; child viewer "
             "ownership; missing/shared local tables disable writes; source IFF remains unchanged");
        return 0;
    } catch (const std::exception& e) {
        fprintf(stderr, "FAIL: %s\n", e.what());
        return 1;
    }
}
