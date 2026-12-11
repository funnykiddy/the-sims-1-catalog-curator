/* SPDX-License-Identifier: MPL-2.0
 * Windows-only integration checks. Two wall/floor arguments are read-only
 * inputs. All edits, backups, moves and exports use a fresh Windows Temp tree.
 * Does not use the real Recycle Bin, application preferences or backup vault.
 */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "surface_editor.hpp"
#include "file_organization_windows.hpp"
#include "windows_readonly.hpp"
#include "folder_scan.hpp"
#include "sha256.hpp"
#include <cassert>
#include <filesystem>
#include <functional>
static void fails(const std::function<void()>& fn) {
    bool failed = false;
    try {
        fn();
    } catch (const std::exception&) {
        failed = true;
    }
    assert(failed);
}
int wmain(int argc, wchar_t** argv) {
    if (argc != 3) {
        fputs("Usage: verify_surfaces_windows.exe sample.wll sample.flr\n", stderr);
        return 2;
    }
    try {
        scfiles::ComSession com;
        assert(SUCCEEDED(com.hr));
        scui::instance = GetModuleHandleW(nullptr);
        scui::font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        INITCOMMONCONTROLSEX c{sizeof(c),
                               ICC_STANDARD_CLASSES | ICC_LISTVIEW_CLASSES | ICC_TAB_CLASSES};
        assert(InitCommonControlsEx(&c));
        scui::registerPreview();
        scfiles::LockedIff wall(argv[1]), floor(argv[2]);
        auto wallBytes = wall.bytes(), floorBytes = floor.bytes();
        auto wallHash = scsha256::digest(wallBytes), floorHash = scsha256::digest(floorBytes);
        wchar_t temp[MAX_PATH + 1]{}, unique[MAX_PATH + 1]{};
        assert(GetTempPathW(MAX_PATH, temp) && GetTempFileNameW(temp, L"ccs", 0, unique) &&
               DeleteFileW(unique) && CreateDirectoryW(unique, nullptr));
        std::wstring root = unique, source = scorganizewin::createFolder(root, L"source"),
                     destination = scorganizewin::createFolder(root, L"destination"),
                     vault = scorganizewin::createFolder(root, L"test-backups");
        fails([&] { scorganizewin::createFolder(root, L"source"); });
        fails([&] { scorganizewin::createFolder(root, L"..\\escape"); });
        auto unicode = scorganizewin::createFolder(source, L"中文");
        assert(scbackup::directory(unicode));
        HWND owner = CreateWindowExW(0,
                                     L"STATIC",
                                     L"Wall/floor test owner",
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
        for (int i = 0; i < 2; i++) {
            auto kind = i ? sccontent::Kind::Floors : sccontent::Kind::Walls;
            const auto& bytes = i ? floorBytes : wallBytes;
            auto path = source + L"\\test-中文" + sccontent::wideExtension(kind);
            scbackup::writeChecked(path, bytes);
            scsurface::Document original(bytes, kind);
            auto change = original.catalog(original.preferredLanguage());
            change.name += " [Windows test]";
            change.cost++;
            auto edited = original.edit({change});
            assert(
                SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_ARCHIVE));
            {
                scfiles::LockedIff locked(path);
                fails([&] { scfiles::replaceBytes(locked, bytes, edited, true, false, vault); });
                assert(scbackup::read(path) == bytes);
                auto saved = scfiles::replaceBytes(locked, bytes, edited, true, true, vault);
                assert(!saved.backup.empty() && scbackup::read(saved.backup) == bytes);
            }
            assert((GetFileAttributesW(path.c_str()) & FILE_ATTRIBUTE_READONLY) &&
                   scbackup::read(path) == edited);
            auto inventory = scmanagewin::inventory(vault);
            auto record = std::find_if(inventory.records.begin(),
                                       inventory.records.end(),
                                       [&](const auto& r) { return r.source == path; });
            assert(record != inventory.records.end());
            auto review = scmanagewin::review(vault, *record, path);
            auto restored = scmanagewin::restore(vault, *record, review, true);
            assert(restored.changed && scbackup::read(path) == bytes &&
                   (GetFileAttributesW(path.c_str()) & FILE_ATTRIBUTE_READONLY));
            auto attr = scattrwin::apply(path, false);
            assert(attr.status == scattrs::Status::Changed &&
                   !(GetFileAttributesW(path.c_str()) & FILE_ATTRIBUTE_READONLY));
            assert(scbackup::read(path) == bytes);
            scscan::Scanner scan(std::filesystem::path(source), true, 100000, 100000, kind);
            std::vector<scscan::File> entries;
            while (scan.active())
                scan.step(entries);
            assert(entries.size() == 1);
            scsurfaceedit::State state;
            state.path = path;
            state.doc = std::make_unique<scsurface::Document>(bytes, kind);
            WNDCLASSEXW cls{};
            cls.cbSize = sizeof(cls);
            cls.lpfnWndProc = scsurfaceedit::procedure;
            cls.hInstance = scui::instance;
            cls.lpszClassName = L"CuratorSurfaceSmoke13";
            assert(RegisterClassExW(&cls) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS);
            HWND editor = CreateWindowExW(WS_EX_CONTROLPARENT,
                                          cls.lpszClassName,
                                          L"Wall/floor editor test",
                                          WS_OVERLAPPEDWINDOW,
                                          0,
                                          0,
                                          920,
                                          680,
                                          owner,
                                          nullptr,
                                          scui::instance,
                                          &state);
            assert(editor && state.languages.size() > 0 && !state.dirty);
            assert(SendMessageW(state.allText, BM_GETCHECK, 0, 0) == BST_UNCHECKED &&
                   SendMessageW(state.allPrice, BM_GETCHECK, 0, 0) == BST_UNCHECKED);
            assert(GetWindowTextLengthW(state.description) > 0);
            SendMessageW(editor, WM_COMMAND, scsurfaceedit::View, 0);
            assert(IsWindow(state.viewer));
            if (kind == sccontent::Kind::Walls) {
                assert(IsWindow(GetDlgItem(state.viewer, scsurfaceview::Regenerate)));
                assert(IsWindow(GetDlgItem(state.viewer, scsurfaceview::Import)));
                assert(IsWindow(GetDlgItem(state.viewer, scsurfaceview::ImportScaled)));
                assert(scui::text(GetDlgItem(state.viewer, scsurfaceview::SaveImages)) ==
                       L"Apply angles");
            } else {
                assert(IsWindow(GetDlgItem(state.viewer, scsurfaceview::Regenerate)));
                assert(!GetDlgItem(state.viewer, scsurfaceview::ImportScaled));
                assert(scui::text(GetDlgItem(state.viewer, scsurfaceview::SaveImages)) ==
                       L"Apply images");
            }
            auto standalone = scsurfaceview::show(owner, bytes, kind, L"Independent viewer");
            assert(standalone != state.viewer &&
                   !GetDlgItem(standalone, scsurfaceview::Regenerate));
            SendMessageW(standalone, WM_COMMAND, scsurfaceview::Far, 0);
            auto view = (scsurfaceview::State*)GetWindowLongPtrW(standalone, GWLP_USERDATA);
            assert(view && view->zoom == 1 && !view->bitmap.empty());
            auto image = destination + L"\\export-" + std::to_wstring(i) + L".png";
            scexportwin::write(scexportwin::inspect(image),
                               scimageexport::encode(view->image, scimageexport::Format::Png));
            assert(scbackup::regular(image));
            DestroyWindow(standalone);
            DestroyWindow(editor);
            assert(!IsWindow(state.viewer) && scbackup::read(path) == bytes);
            {
                scfiles::LockedIff file(path);
                auto move = scorganizewin::review(file, destination);
                scbackup::writeChecked(move.destination, bytes);
                fails([&] { scorganizewin::move(move, file, vault); });
                assert(scbackup::read(path) == bytes && scbackup::read(move.destination) == bytes);
                assert(DeleteFileW(move.destination.c_str()));
                auto backup = scorganizewin::move(move, file, vault);
                assert(scbackup::read(backup) == bytes && scfiles::missing(path) &&
                       scbackup::read(move.destination) == bytes);
            }
        }
        DestroyWindow(owner);
        assert(scsha256::digest(wall.bytes()) == wallHash &&
               scsha256::digest(floor.bytes()) == floorHash);
        for (auto& e : std::filesystem::recursive_directory_iterator(root))
            if (e.is_regular_file())
                SetFileAttributesW(e.path().c_str(), FILE_ATTRIBUTE_NORMAL);
        std::filesystem::remove_all(root);
        puts("PASS: actual Windows wall/floor saves, read-only preservation, verified external "
             "backup/restore, collision-refused moves, file verification and image export");
        puts("PASS: editor all-language choices start unchecked; independent stored-image viewers "
             "work; all mutations confined to Temp and original inputs unchanged");
        return 0;
    } catch (const scfiles::Failure& e) {
        fwprintf(stderr, L"Windows surface test failed: %ls\n", e.message.c_str());
        return 1;
    } catch (const std::exception& e) {
        fprintf(stderr, "Windows surface test failed: %s\n", e.what());
        return 1;
    }
}
