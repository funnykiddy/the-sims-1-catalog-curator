/* SPDX-License-Identifier: MPL-2.0
 * Windows-only popup integration check. Reads an IFF fixture; writes no IFFs.
 */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "editor.hpp"
#include <cassert>
int wmain(int argc, wchar_t** argv) {
    if (argc != 2) {
        fputs("Usage: verify_editor_viewer_windows.exe readable-object.iff\n", stderr);
        return 2;
    }
    try {
        scui::instance = GetModuleHandleW(nullptr);
        scui::font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        INITCOMMONCONTROLSEX init{sizeof(init), ICC_TAB_CLASSES};
        assert(InitCommonControlsEx(&init));
        scui::registerPreview();
        FILE* f = _wfopen(argv[1], L"rb");
        auto bytes = sc::readFile(f);
        fclose(f);
        sceditor::State state;
        state.path = argv[1];
        state.doc = std::make_unique<sccatalog::Document>(bytes);
        state.primary = state.doc->objects[0].id;
        HWND root = CreateWindowExW(0,
                                    L"STATIC",
                                    L"Viewer integration test",
                                    WS_OVERLAPPEDWINDOW,
                                    0,
                                    0,
                                    900,
                                    700,
                                    nullptr,
                                    nullptr,
                                    scui::instance,
                                    nullptr);
        assert(root);
        scviewer::SelectionContext selection;
        scviewer::select(selection, bytes, L"Main selection", state.primary);
        scviewer::show(selection, root, scui::instance);
        HWND mainViewer = selection.window;
        assert(mainViewer);
        WNDCLASSEXW cls{};
        cls.cbSize = sizeof(cls);
        cls.hInstance = scui::instance;
        cls.lpfnWndProc = sceditor::procedure;
        cls.lpszClassName = L"SimCatTestEditor16";
        assert(RegisterClassExW(&cls));
        HWND editor = CreateWindowExW(WS_EX_CONTROLPARENT,
                                      cls.lpszClassName,
                                      L"Editor test",
                                      WS_OVERLAPPEDWINDOW,
                                      20,
                                      20,
                                      960,
                                      700,
                                      root,
                                      nullptr,
                                      scui::instance,
                                      &state);
        assert(editor && GetDlgItem(editor, sceditor::ViewObject));
        EnableWindow(root, FALSE);
        if (state.textAvailable)
            SetWindowTextW(state.description, L"Unsaved text for viewer isolation test");
        bool dirty = state.dirty;
        SendMessageW(editor, WM_COMMAND, MAKEWPARAM(sceditor::ViewObject, BN_CLICKED), 0);
        HWND popup = state.viewer;
        assert(popup && popup != mainViewer && GetWindow(popup, GW_OWNER) == editor &&
               IsWindowEnabled(popup));
        auto view = (scviewer::State*)GetWindowLongPtrW(popup, GWLP_USERDATA);
        assert(view && !view->followsSelection && view->source == bytes &&
               view->primary == state.primary);
        assert(state.dirty == dirty && !state.saved && state.doc->original == bytes);
        auto bitmap = view->bitmap;
        scviewer::clear(selection);
        SendMessageW(mainViewer, scviewer::refreshMessage, 0, 0);
        assert(view->source == bytes && view->bitmap == bitmap);
        SendMessageW(editor, WM_COMMAND, MAKEWPARAM(sceditor::ViewObject, BN_CLICKED), 0);
        assert(state.viewer == popup);
        DestroyWindow(popup);
        SendMessageW(editor, WM_COMMAND, MAKEWPARAM(sceditor::ViewObject, BN_CLICKED), 0);
        assert(IsWindow(state.viewer));
        popup = state.viewer;
        DestroyWindow(editor);
        assert(!IsWindow(popup) && IsWindow(mainViewer));
        EnableWindow(root, TRUE);
        DestroyWindow(root);
        assert(!IsWindow(mainViewer));
        f = _wfopen(argv[1], L"rb");
        assert(sc::readFile(f) == bytes);
        fclose(f);
        puts("PASS: editor owns an independent viewer popup; main viewer remains available; "
             "unsaved edits and source bytes remain unchanged");
        puts("PASS: repeated opens reuse the editor viewer, closing/reopening works, editor "
             "destruction closes its popup");
        return 0;
    } catch (const std::exception& e) {
        fprintf(stderr, "FAIL: %s\n", e.what());
        return 1;
    }
}
