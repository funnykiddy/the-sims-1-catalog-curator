/* SPDX-License-Identifier: MPL-2.0
 * Windows-only scanner/report smoke test. All created files use a fresh Temp
 * directory. Does not start the app, invoke backup maintenance or edit input.
 */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "object_ids_ui.hpp"
#include "category_ui.hpp"
#include "presets.hpp"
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
static void run(scidui::State& s) {
    size_t calls = 0;
    while (s.busy) {
        scidui::tick(&s);
        assert(++calls < 1000000);
    }
}
int wmain(int argc, wchar_t** argv) {
    if (argc != 2) {
        fputs("Usage: verify_object_ids_windows.exe path/to/jack.iff\n", stderr);
        return 2;
    }
    try {
        scui::instance = GetModuleHandleW(nullptr);
        scui::font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        INITCOMMONCONTROLSEX init{sizeof(init), ICC_LISTVIEW_CLASSES | ICC_TAB_CLASSES};
        assert(InitCommonControlsEx(&init));
        scui::registerPreview();
        scfiles::LockedIff original(argv[1]);
        auto bytes = original.bytes();
        auto attributes = original.attributes();
        auto digest = scsha256::digest(bytes);
        auto parsed = scids::parse(bytes);
        assert(!parsed.definitions.empty());
        wchar_t temp[MAX_PATH + 1]{}, name[MAX_PATH + 1]{};
        assert(GetTempPathW(MAX_PATH, temp) && GetTempFileNameW(temp, L"cci", 0, name));
        assert(DeleteFileW(name) && CreateDirectoryW(name, nullptr));
        std::wstring root = name, child = root + L"\\FolderB", deep = child + L"\\FolderC";
        assert(CreateDirectoryW(child.c_str(), nullptr) && CreateDirectoryW(deep.c_str(), nullptr));
        auto a = root + L"\\A.iff", b = deep + L"\\A-中文.iff", c = root + L"\\Different.iff",
             bad = root + L"\\Bad.iff";
        scbackup::writeChecked(a, bytes);
        scbackup::writeChecked(b, bytes);
        assert(SetFileAttributesW(b.c_str(), FILE_ATTRIBUTE_READONLY));
        auto variant = bytes;
        auto ranges = sc::iffLayout(variant);
        bool changed = false;
        for (auto r : ranges.chunks)
            if (!memcmp(variant.data() + r.offset, "OBJD", 4) && r.size >= 114) {
                variant[r.offset + 76 + 36] ^= 1;
                changed = true;
                break;
            }
        assert(changed);
        scbackup::writeChecked(c, variant);
        scbackup::writeChecked(bad, sc::Bytes{'b', 'a', 'd'});
        HWND owner = CreateWindowExW(0,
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
        assert(owner);
        WNDCLASSEXW cls{};
        cls.cbSize = sizeof(cls);
        cls.lpfnWndProc = scidui::procedure;
        cls.hInstance = scui::instance;
        cls.lpszClassName = L"CuratorTestIDs111";
        assert(RegisterClassExW(&cls));
        scidui::State s;
        HWND window = CreateWindowExW(WS_EX_CONTROLPARENT,
                                      cls.lpszClassName,
                                      L"ID scan test",
                                      WS_OVERLAPPEDWINDOW,
                                      20,
                                      20,
                                      1040,
                                      740,
                                      owner,
                                      nullptr,
                                      scui::instance,
                                      &s);
        assert(window && !s.busy && !s.inventory.finished &&
               !IsWindowEnabled(GetDlgItem(window, scidui::Csv)));
        SetWindowTextW(s.scope, root.c_str());
        SendMessageW(window, WM_COMMAND, scidui::Scan, 0);
        assert(s.busy);
        run(s);
        assert(s.inventory.finished && s.inventory.files.size() == 3 && s.inventory.failed == 1 &&
               s.inventory.potential() > 0);
        assert((GetFileAttributesW(b.c_str()) & FILE_ATTRIBUTE_READONLY) &&
               original.bytes() == bytes && original.attributes() == attributes);
        assert(IsWindowEnabled(GetDlgItem(window, scidui::Csv)) &&
               IsWindowEnabled(GetDlgItem(window, scidui::Warnings)));
        bool copy = false;
        for (const auto& g : s.inventory.groups)
            if (!g.identicalAt.empty())
                copy = true;
        assert(copy);
        SendMessageW(s.matches, BM_SETCHECK, BST_UNCHECKED, 0);
        scidui::filter(&s);
        assert(s.visible.size() == s.inventory.rows.size());
        SetWindowTextW(s.search, L"A-中文");
        assert(!s.visible.empty());
        for (size_t row : s.visible) {
            auto& g = s.inventory.groups[s.groupForRow[row]];
            assert(g.files == 3);
        }
        SetWindowTextW(s.search, L"");
        ListView_SetItemState(
            s.list, 0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        scidui::select(&s);
        assert(s.selectedPrimary >= 0 && !s.selectedBytes.empty() &&
               IsWindowEnabled(GetDlgItem(window, scidui::View)));
        scidui::command(&s, scidui::View);
        assert(IsWindow(s.viewer));
        auto snapshot = s.selectedBytes;
        assert(DeleteFileW(a.c_str()));
        scbackup::writeChecked(a, variant);
        scidui::select(&s);
        assert(s.selectedPrimary < 0 && s.selectedBytes.empty() &&
               scui::text(s.status).find(L"changed after scanning") != std::wstring::npos);
        assert(scsha256::digest(snapshot) == digest);
        auto csv = scids::csv(s.inventory), txt = scids::plain(s.inventory);
        auto csvPath = root + L"\\inventory-中文.csv", txtPath = root + L"\\inventory.txt";
        auto reviewed = scReport::inspect(csvPath, true);
        scReport::write(reviewed, csv, true);
        assert(scbackup::read(csvPath) == sc::Bytes(csv.begin(), csv.end()));
        fails([&] { scReport::write(scReport::inspect(csvPath, true), csv, true); });
        auto current = scReport::inspect(csvPath, true);
        scReport::write(current, csv + "\r\n", true, true);
        fails([&] { scReport::write(current, csv, true, true); });
        auto textReview = scReport::inspect(txtPath, false);
        scReport::write(textReview, txt, false);
        assert(scbackup::read(txtPath) == sc::Bytes(txt.begin(), txt.end()));
        assert(SetFileAttributesW(csvPath.c_str(), FILE_ATTRIBUTE_READONLY));
        fails([&] { scReport::inspect(csvPath, true); });
        assert(SetFileAttributesW(csvPath.c_str(), FILE_ATTRIBUTE_NORMAL));
        fails([&] { scReport::inspect(a, true); });
        fails([&] { scReport::inspect(txtPath, true); });
        auto lockedReview = scReport::inspect(txtPath, false);
        {
            scfiles::Handle locked(CreateFileW(txtPath.c_str(),
                                               GENERIC_READ,
                                               FILE_SHARE_READ,
                                               nullptr,
                                               OPEN_EXISTING,
                                               FILE_ATTRIBUTE_NORMAL,
                                               nullptr));
            assert(locked.value != INVALID_HANDLE_VALUE);
            fails([&] { scReport::write(lockedReview, txt + "\r\n", false, true); });
        }
        SendMessageW(s.recursive, BM_SETCHECK, BST_UNCHECKED, 0);
        scidui::start(&s);
        run(s);
        assert(s.inventory.files.size() == 2 && s.inventory.failed == 1 && !s.inventory.recursive);
        scidui::start(&s);
        scidui::command(&s, scidui::Stop);
        assert(s.inventory.cancelled && s.inventory.finished &&
               s.inventory.status().find("partial") != std::string::npos);
        auto categories = sccategoryui::definitions();
        assert(std::wstring(categories[5].title) == L"Vacation Island" &&
               std::wstring(categories[6].title) == L"Old Town" &&
               std::string(scpresets::groupNames[4]) == "Vacation Island" &&
               std::string(scpresets::groupNames[5]) == "Old Town");
        assert(scpresets::fields[5] == 194 && scpresets::fields[6] == 198);
        WIN32_FIND_DATAW entry{};
        HANDLE entries = FindFirstFileW((root + L"\\*").c_str(), &entry);
        assert(entries != INVALID_HANDLE_VALUE);
        do {
            assert(!wcsstr(entry.cFileName, L".curator-report-"));
        } while (FindNextFileW(entries, &entry));
        FindClose(entries);
        DestroyWindow(window);
        assert(!IsWindow(s.viewer));
        DestroyWindow(owner);
        assert(SetFileAttributesW(b.c_str(), FILE_ATTRIBUTE_NORMAL));
        for (const auto& path : {a, b, c, bad, csvPath, txtPath})
            assert(DeleteFileW(path.c_str()));
        assert(RemoveDirectoryW(deep.c_str()) && RemoveDirectoryW(child.c_str()) &&
               RemoveDirectoryW(root.c_str()));
        assert(original.bytes() == bytes && original.attributes() == attributes);
        puts("PASS: recursive/shallow/partial read-only scanning, Unicode paths, exact-copy "
             "subsets, source-change checks, result viewer and category/preset labels");
        puts("PASS: report creation/verified replacement, changed/locked/read-only targets, "
             "rejected IFF/wrong extensions and temporary cleanup; input IFF unchanged");
        return 0;
    } catch (const std::exception& e) {
        fprintf(stderr, "FAIL: %s\n", e.what());
        return 1;
    }
}
