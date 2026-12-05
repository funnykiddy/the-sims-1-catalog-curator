/* SPDX-License-Identifier: MPL-2.0
 * Windows-only read-only viewer checks. Does not launch the app entry point,
 * alter inputs, invoke saves, use user preferences or access the backup vault.
 */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "object_viewer.hpp"
#include "win_ui.hpp"
#include "sha256.hpp"
#include <cassert>
int wmain(int argc, wchar_t** argv) {
    if (argc != 3) {
        fputs("Usage: verify_object_graphics_windows.exe santa.iff elevator.iff\n", stderr);
        return 2;
    }
    try {
        scfiles::ComSession com;
        assert(SUCCEEDED(com.hr));
        scui::instance = GetModuleHandleW(nullptr);
        scui::font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        INITCOMMONCONTROLSEX init{sizeof(init), ICC_STANDARD_CLASSES};
        assert(InitCommonControlsEx(&init));
        scfiles::LockedIff santa(argv[1]), elevator(argv[2]);
        auto sb = santa.bytes(), eb = elevator.bytes();
        auto sh = scsha256::digest(sb), eh = scsha256::digest(eb);
        HWND owner = CreateWindowExW(0,
                                     L"STATIC",
                                     L"Object graphics test owner",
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
        auto raw =
            scviewer::showSnapshot(owner, scui::instance, sb, L"Santa read-only graphics", 1100);
        auto s = (scviewer::State*)GetWindowLongPtrW(raw, GWLP_USERDATA);
        assert(s && s->graphicsOnly && s->states.size() == 1 && s->graphicState == 1100 &&
               !s->bitmap.empty() && s->levels.empty() && !IsWindowVisible(s->levelChoice));
        assert(IsWindowEnabled(GetDlgItem(raw, scviewer::exportImage)));
        for (int z = 1; z <= 3; z++) {
            SendMessageW(raw, WM_COMMAND, scviewer::farZoom + z - 1, 0);
            for (int d = 0; d < 4; d++) {
                SendMessageW(raw, WM_COMMAND, scviewer::rotateRight, 0);
                assert(s->zoom == z && !s->bitmap.empty());
            }
        }
        auto normal = scviewer::showSnapshot(owner, scui::instance, eb, L"Elevator", 16807);
        auto e = (scviewer::State*)GetWindowLongPtrW(normal, GWLP_USERDATA);
        assert(e && !e->graphicsOnly && e->levels == std::vector<uint16_t>({0, 1}) &&
               e->level == 0 && e->states.size() == 6 && e->parts.size() == 1 &&
               !e->bitmap.empty() && IsWindowVisible(e->levelChoice));
        for (int level = 0; level < 2; level++) {
            SendMessageW(e->levelChoice, CB_SETCURSEL, level, 0);
            SendMessageW(normal, WM_COMMAND, MAKEWPARAM(scviewer::storeyChoice, CBN_SELCHANGE), 0);
            assert(e->level == level && e->states.size() == 6 && e->parts.size() == 1 &&
                   e->parts[0].level == level);
            for (int state = 0; state < 6; state++) {
                SendMessageW(e->graphics, CB_SETCURSEL, state, 0);
                SendMessageW(
                    normal, WM_COMMAND, MAKEWPARAM(scviewer::graphicChoice, CBN_SELCHANGE), 0);
                assert(e->graphicState == state && !e->bitmap.empty());
                for (int z = 1; z <= 3; z++) {
                    SendMessageW(normal, WM_COMMAND, scviewer::farZoom + z - 1, 0);
                    assert(!e->bitmap.empty());
                }
            }
        }
        DestroyWindow(raw);
        DestroyWindow(normal);
        DestroyWindow(owner);
        assert(scsha256::digest(santa.bytes()) == sh && scsha256::digest(elevator.bytes()) == eh);
        puts("PASS: read-only Santa group viewer, hidden storey controls for raw graphics, and "
             "elevator storey/state/zoom selection; inputs unchanged");
        return 0;
    } catch (const scfiles::Failure& e) {
        fwprintf(stderr, L"Object graphics test failed: %ls\n", e.message.c_str());
        return 1;
    } catch (const std::exception& e) {
        fprintf(stderr, "Object graphics test failed: %s\n", e.what());
        return 1;
    }
}
