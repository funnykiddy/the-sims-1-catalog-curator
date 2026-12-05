/* SPDX-License-Identifier: MPL-2.0
 * Self-contained Windows ownership/viewer smoke. Uses disposable hidden
 * windows and in-memory invalid samples; no game files, settings or backups.
 */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "object_viewer.hpp"
#include <cassert>
#include <cstdio>
#include <type_traits>
static_assert(!std::is_copy_constructible_v<scfiles::ComPtr<IUnknown>>);
static_assert(std::is_nothrow_move_constructible_v<scfiles::ComPtr<IUnknown>>);
static_assert(!std::is_copy_constructible_v<scfiles::ComSession>);
static_assert(!std::is_move_constructible_v<scfiles::ComSession>);
static_assert(!std::is_copy_constructible_v<scbackup::Find>);
static_assert(!std::is_copy_constructible_v<scviewer::SelectionContext>);
static_assert(!std::is_move_constructible_v<scviewer::SelectionContext>);
static scviewer::State* state(HWND window) {
    return reinterpret_cast<scviewer::State*>(GetWindowLongPtrW(window, GWLP_USERDATA));
}
int wmain() {
    try {
        scfiles::ComSession apartment;
        assert(SUCCEEDED(apartment.hr));
        scui::instance = GetModuleHandleW(nullptr);
        scui::font = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
        INITCOMMONCONTROLSEX init{sizeof(init), ICC_STANDARD_CLASSES};
        assert(InitCommonControlsEx(&init));
        HWND owner = CreateWindowExW(0,
                                     L"STATIC",
                                     L"Maintenance smoke owner",
                                     WS_OVERLAPPEDWINDOW,
                                     0,
                                     0,
                                     900,
                                     700,
                                     nullptr,
                                     nullptr,
                                     scui::instance,
                                     nullptr);
        assert(owner);
        scviewer::SelectionContext first, second;
        scviewer::select(first, {1}, L"First selection", 7);
        scviewer::select(second, {2}, L"Second selection", 8);
        scviewer::show(first, owner, scui::instance);
        scviewer::show(second, owner, scui::instance);
        HWND a = first.window, b = second.window;
        assert(a && b && a != b);
        assert(state(a)->selection == &first && state(b)->selection == &second);
        assert(state(a)->followsSelection && state(a)->currentLabel == L"First selection");
        assert(state(b)->currentLabel == L"Second selection");
        // Invalid IFF samples must fail visibly, not leave an exportable old image.
        assert(state(a)->bitmap.empty() && !IsWindowEnabled(GetDlgItem(a, scviewer::exportImage)));
        auto snapshot =
            scviewer::showSnapshot(owner, scui::instance, {3}, L"Independent snapshot", 9);
        assert(!state(snapshot)->followsSelection && !state(snapshot)->selection);
        assert(state(snapshot)->source == sc::Bytes{3});
        scviewer::select(first, {4}, L"Updated first", 10);
        SendMessageW(a, scviewer::refreshMessage, 0, 0);
        assert(state(a)->currentLabel == L"Updated first" && state(a)->primary == 10);
        assert(state(b)->currentLabel == L"Second selection" && second.primary == 8);
        assert(state(snapshot)->source == sc::Bytes{3} &&
               state(snapshot)->currentLabel == L"Independent snapshot");
        scviewer::clear(first);
        SendMessageW(a, scviewer::refreshMessage, 0, 0);
        assert(!scviewer::available(first) && scviewer::available(second));
        assert(state(a)->bitmap.empty() && state(snapshot)->source == sc::Bytes{3});
        DestroyWindow(a);
        assert(!first.window && IsWindow(b));
        DestroyWindow(b);
        DestroyWindow(snapshot);
        DestroyWindow(owner);
        assert(!second.window);
        puts("PASS: compile-time ownership rules, independent main-viewer contexts, snapshot "
             "isolation, invalid-view export refusal and close cleanup");
        return 0;
    } catch (const std::exception& e) {
        fprintf(stderr, "Maintenance smoke failed: %s\n", e.what());
        return 1;
    }
}
