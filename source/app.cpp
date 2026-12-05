/* SPDX-License-Identifier: MPL-2.0
 * Native Windows application entry point. UI behavior is in main_window.hpp.
 */
#include "main_window.hpp"

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR, int show) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_SYSTEM_AWARE);
    scfiles::ComSession com;
    try {
        sc::require(SUCCEEDED(com.hr), "Cannot initialize Windows file services");
        scui::instance = instance;
        INITCOMMONCONTROLSEX common{sizeof(common),
                                    ICC_LISTVIEW_CLASSES | ICC_TREEVIEW_CLASSES | ICC_TAB_CLASSES |
                                        ICC_STANDARD_CLASSES | ICC_PROGRESS_CLASS};
        sc::require(InitCommonControlsEx(&common) != 0, "Cannot initialize Windows controls");
        scui::font = CreateFontW(-MulDiv(9, int(GetDpiForSystem()), 72),
                                 0,
                                 0,
                                 0,
                                 FW_NORMAL,
                                 FALSE,
                                 FALSE,
                                 FALSE,
                                 DEFAULT_CHARSET,
                                 OUT_DEFAULT_PRECIS,
                                 CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY,
                                 DEFAULT_PITCH,
                                 L"Segoe UI");
        sc::require(scui::font != nullptr, "Cannot create the UI font");
        scui::registerPreview();
        WNDCLASSEXW c{};
        c.cbSize = sizeof(c);
        c.lpfnWndProc = app::procedure;
        c.hInstance = instance;
        c.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        c.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        c.lpszClassName = L"TheSims1CatalogCurator10";
        c.hIcon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));
        c.hIconSm = c.hIcon;
        sc::require(RegisterClassExW(&c) != 0, "Cannot register the main window");
        app::State state;
        int count = 0;
        LPWSTR* args = CommandLineToArgvW(GetCommandLineW(), &count);
        if (args) {
            if (count > 1)
                state.initial = args[1];
            LocalFree(args);
        }
        int width = MulDiv(800, GetDpiForSystem(), 96), height = MulDiv(600, GetDpiForSystem(), 96);
        HWND window = CreateWindowExW(WS_EX_CONTROLPARENT,
                                      c.lpszClassName,
                                      CURATOR_NAME_W L" " CURATOR_VERSION_W,
                                      WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                      CW_USEDEFAULT,
                                      CW_USEDEFAULT,
                                      width,
                                      height,
                                      nullptr,
                                      nullptr,
                                      instance,
                                      &state);
        sc::require(window != nullptr, "Cannot open the application window");
        scui::mainWindow = window;
        ACCEL keys[] = {{FVIRTKEY | FCONTROL, 'O', app::OpenFolder},
                        {FVIRTKEY | FCONTROL, 'A', app::SelectAllFiles},
                        {FVIRTKEY, VK_F5, app::Refresh},
                        {FVIRTKEY, VK_F1, app::Help}};
        HACCEL accelerators = CreateAcceleratorTableW(keys, int(std::size(keys)));
        ShowWindow(window, show);
        UpdateWindow(window);
        MSG message{};
        int result = 0;
        while ((result = GetMessageW(&message, nullptr, 0, 0)) > 0) {
            bool mainMessage = message.hwnd == window || IsChild(window, message.hwnd);
            if (!sccuratorassist::route(message) && !scsurfaceview::route(message) &&
                !(mainMessage && TranslateAcceleratorW(window, accelerators, &message)) &&
                !(mainMessage && IsDialogMessageW(window, &message))) {
                TranslateMessage(&message);
                DispatchMessageW(&message);
            }
        }
        if (accelerators)
            DestroyAcceleratorTable(accelerators);
        DeleteObject(scui::font);
        return result < 0 ? 1 : int(message.wParam);
    } catch (const std::exception& e) {
        scui::error(nullptr, e);
        if (scui::font)
            DeleteObject(scui::font);
        return 1;
    }
}
