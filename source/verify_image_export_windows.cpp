/* SPDX-License-Identifier: MPL-2.0
 * Windows-only image export/viewer check. Export writes use a new Temp folder;
 * the supplied readable object fixture is never modified. No dialogs opened.
 */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "win_ui.hpp"
#include "object_viewer.hpp"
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
int wmain(int argc, wchar_t** argv) {
    if (argc != 2) {
        fputs("Usage: verify_image_export_windows.exe path/to/jack.iff\n", stderr);
        return 2;
    }
    try {
        HINSTANCE module = GetModuleHandleW(nullptr);
        INITCOMMONCONTROLSEX init{sizeof(init), ICC_STANDARD_CLASSES};
        assert(InitCommonControlsEx(&init));
        scfiles::LockedIff source(argv[1]);
        auto bytes = source.bytes();
        sc::Iff iff(bytes);
        HWND root = CreateWindowExW(0,
                                    L"STATIC",
                                    L"Export test",
                                    WS_OVERLAPPEDWINDOW,
                                    0,
                                    0,
                                    900,
                                    700,
                                    nullptr,
                                    nullptr,
                                    module,
                                    nullptr);
        assert(root);
        HWND viewer = scviewer::showSnapshot(root, module, bytes, L"Test object", -1);
        auto state = (scviewer::State*)GetWindowLongPtrW(viewer, GWLP_USERDATA);
        assert(state && !state->bitmap.empty() && GetDlgItem(viewer, scviewer::exportImage) &&
               IsWindowEnabled(GetDlgItem(viewer, scviewer::exportImage)));
        sc::Image snapshot;
        snapshot.w = state->image.w;
        snapshot.h = state->image.h;
        snapshot.px = state->image.px;
        auto frozen = scimageexport::png(snapshot);
        auto label = state->currentLabel;
        assert(label == L"Test object");
        SendMessageW(viewer, WM_COMMAND, scviewer::farZoom, 0);
        SendMessageW(viewer, WM_COMMAND, scviewer::rotateRight, 0);
        assert(state->zoom == 1 && state->rotation >= 0 && state->rotation < 4);
        auto rendered =
            sc::renderDirection(*state->iff, state->parts, scviewer::direction(state->rotation), 1);
        assert(state->bitmap == sc::nativeBitmap(rendered) &&
               state->bitmap == sc::nativeBitmap(state->image));
        assert(scimageexport::png(snapshot) == frozen);
        HWND unavailable = scviewer::create(root, module);
        assert(!IsWindowEnabled(GetDlgItem(unavailable, scviewer::exportImage)));
        DestroyWindow(unavailable);
        wchar_t temp[MAX_PATH + 1]{}, folder[MAX_PATH + 1]{};
        assert(GetTempPathW(MAX_PATH, temp) && GetTempFileNameW(temp, L"scx", 0, folder));
        assert(DeleteFileW(folder) && CreateDirectoryW(folder, nullptr));
        std::wstring directory = folder;
        auto path = directory + L"\\image-\u684c\u5b50.png";
        auto original = scexportwin::inspect(path);
        assert(!original.exists);
        scexportwin::write(original, frozen);
        assert(scbackup::read(path) == frozen);
        auto current = scexportwin::inspect(path);
        fails([&] { scexportwin::write(current, frozen); });
        assert(scbackup::read(path) == frozen);
        sc::Image synthetic(3, 2);
        for (auto& pixel : synthetic.px)
            pixel = {20, 30, 40, 128};
        auto updated = scimageexport::png(synthetic);
        assert(updated != frozen);
        scexportwin::write(current, updated, true);
        assert(scbackup::read(path) == updated);
        fails([&] { scexportwin::write(current, frozen, true); });
        assert(scbackup::read(path) == updated);
        assert(SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_READONLY));
        fails([&] { scexportwin::inspect(path); });
        assert(SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL));
        current = scexportwin::inspect(path);
        {
            scfiles::Handle locked(CreateFileW(path.c_str(),
                                               GENERIC_READ,
                                               FILE_SHARE_READ,
                                               nullptr,
                                               OPEN_EXISTING,
                                               FILE_ATTRIBUTE_NORMAL,
                                               nullptr));
            assert(locked.value != INVALID_HANDLE_VALUE);
            fails([&] { scexportwin::write(current, frozen, true); });
            assert(scbackup::read(path) == updated);
        }
        auto latePath = directory + L"\\late.png";
        auto late = scexportwin::inspect(latePath);
        scexportwin::write(late, updated);
        fails([&] { scexportwin::write(late, frozen); });
        assert(scbackup::read(latePath) == updated);
        auto bmpPath = directory + L"\\object.bmp";
        auto bitmap = scimageexport::encode(snapshot, scimageexport::Format::Bmp);
        scexportwin::write(scexportwin::inspect(bmpPath), bitmap);
        assert(scbackup::read(bmpPath) == bitmap);
        fails([&] { scexportwin::inspect(directory + L"\\object.iff"); });
        fails([&] { scexportwin::inspect(source.path()); });
        auto dirPath = directory + L"\\folder.png";
        assert(CreateDirectoryW(dirPath.c_str(), nullptr));
        fails([&] { scexportwin::inspect(dirPath); });
        assert(RemoveDirectoryW(dirPath.c_str()));
        WIN32_FIND_DATAW entry{};
        HANDLE files = FindFirstFileW((directory + L"\\*").c_str(), &entry);
        assert(files != INVALID_HANDLE_VALUE);
        do {
            assert(!wcsstr(entry.cFileName, L".simcat-export-"));
        } while (FindNextFileW(files, &entry));
        FindClose(files);
        assert(DeleteFileW(path.c_str()) && DeleteFileW(latePath.c_str()) &&
               DeleteFileW(bmpPath.c_str()) && RemoveDirectoryW(directory.c_str()));
        DestroyWindow(viewer);
        DestroyWindow(root);
        assert(source.bytes() == bytes);
        puts("PASS: export control availability, current native view and frozen image snapshot; "
             "source IFF unchanged");
        puts("PASS: new PNG/BMP, Unicode paths, confirmed replacement, changed/late targets, "
             "read-only/locked targets, IFF/folder refusal and failed-export temporary cleanup in "
             "a test-only Temp folder");
        return 0;
    } catch (const std::exception& e) {
        fprintf(stderr, "FAIL: %s\n", e.what());
        return 1;
    }
}
