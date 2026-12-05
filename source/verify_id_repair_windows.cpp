/* SPDX-License-Identifier: MPL-2.0
 * Windows-only integration checks. Input IFFs are read-only test fixtures.
 * All copies, backups and simulated missing destinations use fresh Windows
 * Temp directories. Does not start the main app or use real user preferences,
 * backup maintenance or the Windows Recycle Bin.
 */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "id_repair_ui.hpp"
#include <cassert>
#include <filesystem>
static void fails(const std::function<void()>& f) {
    bool failed = false;
    try {
        f();
    } catch (const std::exception&) {
        failed = true;
    }
    assert(failed);
}
static void audit(scidrepairwin::Audit& a) {
    size_t calls = 0;
    while (a.active()) {
        a.step();
        assert(++calls < 1000000);
    }
}
static void work(scidrepairui::State& s) {
    size_t calls = 0;
    while (s.work != scidrepairui::Work::None) {
        scidrepairui::tick(&s);
        assert(++calls < 1000000);
    }
}
static scids::Inventory inventory(const std::wstring& folder) {
    scids::Inventory result;
    result.scope = scui::narrow(folder);
    result.recursive = true;
    scscan::Scanner scan(std::filesystem::path(folder), true);
    std::vector<scscan::File> files;
    while (scan.active())
        scan.step(files);
    for (const auto& f : files) {
        scfiles::LockedIff input(f.full.wstring());
        result.add(f.full.u8string(), f.relative.u8string(), input.bytes());
        input.ensureSame();
    }
    result.discovered = scan.found;
    result.finished = true;
    result.regroup();
    return result;
}
static size_t conflictCart(const scids::Inventory& scan, const std::wstring& cart) {
    for (size_t i = 0; i < scan.rows.size(); i++)
        if (scan.files[scan.rows[i].file].path == scui::narrow(cart) &&
            scan.rows[i].definition.guid == 0xf7d51e00)
            return i;
    throw std::runtime_error("Cart conflict entry missing");
}
int wmain(int argc, wchar_t** argv) {
    if (argc != 3) {
        fputs("Usage: verify_id_repair_windows.exe path/to/bb_floma_cart4.iff "
              "path/to/bb_vinci_window2.iff\n",
              stderr);
        return 2;
    }
    try {
        scui::instance = GetModuleHandleW(nullptr);
        scui::font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        INITCOMMONCONTROLSEX init{sizeof(init), ICC_LISTVIEW_CLASSES | ICC_TAB_CLASSES};
        assert(InitCommonControlsEx(&init));
        scui::registerPreview();
        scfiles::LockedIff originalCart(argv[1]), originalWindow(argv[2]);
        auto cartBytes = originalCart.bytes(), windowBytes = originalWindow.bytes();
        auto originalAttrs = GetFileAttributesW(originalCart.path().c_str());
        wchar_t temp[MAX_PATH + 1]{}, unique[MAX_PATH + 1]{};
        assert(GetTempPathW(MAX_PATH, temp) && GetTempFileNameW(temp, L"ccr", 0, unique));
        assert(DeleteFileW(unique) && CreateDirectoryW(unique, nullptr));
        std::wstring root = unique, objects = root + L"\\objects", vault = root + L"\\test-backups";
        assert(CreateDirectoryW(objects.c_str(), nullptr) &&
               CreateDirectoryW(vault.c_str(), nullptr));
        auto cart = objects + L"\\cart-中文.iff", window = objects + L"\\window.iff";
        scbackup::writeChecked(cart, cartBytes);
        scbackup::writeChecked(window, windowBytes);
        assert(SetFileAttributesW(cart.c_str(), FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_ARCHIVE));
        auto scan = inventory(objects);
        assert(scan.files.size() == 2 && scan.potential() == 1);
        auto row = conflictCart(scan, cart);
        scidrepairwin::Audit checked(scan);
        audit(checked);
        assert(checked.index.complete && checked.infos.size() == 2);
        auto eligible = scidrepair::assess(scan, row, cartBytes, checked.index);
        assert(eligible.allowed && eligible.localReferences == 0);
        scidrepair::Plan plan(scan);
        auto next = scidrepair::allocate(checked.index, plan, scidrepairwin::random);
        assert(next && next != 0xf7d51e00);
        plan.change(row, next, eligible);
        auto jobs = scidrepair::jobs(plan);
        assert(jobs.size() == 1);
        std::vector<scidrepairwin::Saved> history;
        HWND owner = CreateWindowExW(0,
                                     L"STATIC",
                                     L"Repair test owner",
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
        fails([&] {
            scidrepairwin::commit(
                scan, jobs[0], checked.index, checked.infos, vault, owner, false, history);
        });
        assert(history.empty() && scbackup::read(cart) == cartBytes &&
               scmanagewin::inventory(vault).records.empty());
        scidrepairwin::commit(
            scan, jobs[0], checked.index, checked.infos, vault, owner, true, history);
        assert(history.size() == 1 && history[0].committed && history[0].pin);
        assert(GetFileAttributesW(cart.c_str()) & FILE_ATTRIBUTE_READONLY);
        auto patched = scbackup::read(cart);
        assert(patched != cartBytes &&
               scsha256::digest(history[0].pin->bytes()) == scsha256::digest(cartBytes));
        scidrepairwin::undo(history[0], vault);
        assert(history[0].undone && scbackup::read(cart) == cartBytes &&
               (GetFileAttributesW(cart.c_str()) & FILE_ATTRIBUTE_READONLY));
        for (auto& entry : history)
            entry.pin.reset();
        history.clear();
        // Review-time identity changes are refused even after bytes are restored.
        scidrepairwin::Audit changedIdentity(scan, &checked.infos);
        audit(changedIdentity);
        assert(!changedIdentity.index.complete && !changedIdentity.errors.empty());
        auto current = inventory(objects);
        scidrepairwin::Audit fresh(current);
        audit(fresh);
        assert(fresh.index.complete);
        auto currentRow = conflictCart(current, cart);
        auto assessment = scidrepair::assess(current, currentRow, cartBytes, fresh.index);
        scidrepair::Plan again(current);
        again.change(currentRow,
                     scidrepair::allocate(fresh.index, again, scidrepairwin::random),
                     assessment);
        auto againJob = scidrepair::jobs(again)[0];
        scidrepairwin::commit(
            current, againJob, fresh.index, fresh.infos, vault, owner, true, history);
        assert(history.size() == 1);
        auto another = patched;
        another[36] ^= 1;
        assert(SetFileAttributesW(cart.c_str(), FILE_ATTRIBUTE_NORMAL) &&
               DeleteFileW(cart.c_str()));
        scbackup::writeChecked(cart, another);
        fails([&] { scidrepairwin::undo(history[0], vault); });
        assert(scbackup::read(cart) == another);
        for (auto& entry : history)
            entry.pin.reset();
        history.clear();
        assert(DeleteFileW(cart.c_str()));
        scbackup::writeChecked(cart, cartBytes);
        auto added = objects + L"\\added.iff";
        auto stable = inventory(objects);
        scbackup::writeChecked(added, cartBytes);
        scidrepairwin::Audit addition(stable);
        audit(addition);
        assert(!addition.index.complete);
        assert(DeleteFileW(added.c_str()));
        scidrepairwin::Audit beforeRemoval(stable);
        audit(beforeRemoval);
        assert(beforeRemoval.index.complete);
        assert(DeleteFileW(window.c_str()));
        scidrepairwin::Audit missing(stable);
        audit(missing);
        assert(!missing.index.complete);
        auto keptRow = std::find_if(stable.rows.begin(), stable.rows.end(), [&](const auto& r) {
            return stable.files[r.file].path == scui::narrow(window) &&
                   r.definition.guid == 0xf7d51e00;
        });
        assert(keptRow != stable.rows.end());
        scidrepair::Plan removal(stable);
        removal.remove(conflictCart(stable, cart), size_t(keptRow - stable.rows.begin()));
        auto removalJob = scidrepair::jobs(removal)[0];
        fails([&] {
            scidrepairwin::commit(stable,
                                  removalJob,
                                  beforeRemoval.index,
                                  beforeRemoval.infos,
                                  vault,
                                  owner,
                                  false,
                                  history);
        });
        assert(history.empty() && scbackup::read(cart) == cartBytes);
        scbackup::writeChecked(window, windowBytes);
        // Undo of a recycled/missing path: simulate absence in Temp, not the real Bin.
        scidrepairwin::Saved removed;
        removed.path = cart;
        removed.recycled = removed.committed = true;
        removed.beforeHash = scsha256::digest(cartBytes);
        removed.attributes = FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_ARCHIVE;
        {
            scbackup::Lock lock(vault);
            removed.backup = scbackup::store(vault, cart, cartBytes);
            removed.pin = std::make_unique<scidrepairwin::Pin>(vault, cart, removed.backup);
        }
        assert(DeleteFileW(cart.c_str()));
        scbackup::writeChecked(cart, windowBytes);
        fails([&] { scidrepairwin::undo(removed, vault); });
        assert(scbackup::read(cart) == windowBytes);
        assert(DeleteFileW(cart.c_str()));
        scidrepairwin::undo(removed, vault);
        assert(removed.undone && scbackup::read(cart) == cartBytes &&
               (GetFileAttributesW(cart.c_str()) & FILE_ATTRIBUTE_READONLY));
        removed.pin.reset();
        assert(SetFileAttributesW(cart.c_str(), FILE_ATTRIBUTE_NORMAL));
        // Real comparison controls: no automatic plan/acknowledgement or writes.
        auto uiScan = inventory(objects);
        scidrepairui::State state(uiScan);
        state.vault = vault;
        state.initial = 0xf7d51e00;
        WNDCLASSEXW cls{};
        cls.cbSize = sizeof(cls);
        cls.hInstance = scui::instance;
        cls.lpfnWndProc = scidrepairui::procedure;
        cls.lpszClassName = L"CuratorRepairTest112";
        assert(RegisterClassExW(&cls));
        HWND compare = CreateWindowExW(WS_EX_CONTROLPARENT,
                                       cls.lpszClassName,
                                       L"Compare test",
                                       WS_OVERLAPPEDWINDOW,
                                       10,
                                       10,
                                       1100,
                                       780,
                                       owner,
                                       nullptr,
                                       scui::instance,
                                       &state);
        assert(compare);
        work(state);
        assert(state.references.complete && state.plan.changes.empty() &&
               state.plan.removals.empty() && state.history.empty());
        assert(SendMessageW(GetDlgItem(compare, scidrepairui::ReadOnly), BM_GETCHECK, 0, 0) ==
                   BST_UNCHECKED &&
               SendMessageW(GetDlgItem(compare, scidrepairui::Acknowledge), BM_GETCHECK, 0, 0) ==
                   BST_UNCHECKED &&
               !IsWindowEnabled(GetDlgItem(compare, scidrepairui::Apply)));
        scidrepairui::queueChange(&state, 0);
        assert(state.plan.changes.size() == 1 && state.plan.reviewed() == 1 &&
               scbackup::read(cart) == cartBytes && scbackup::read(window) == windowBytes &&
               !IsWindowEnabled(GetDlgItem(compare, scidrepairui::Apply)));
        scidrepairui::command(&state, scidrepairui::Clear);
        scidrepairui::suggestAll(&state);
        work(state);
        assert(state.plan.changes.size() == 1 && state.plan.reviewed() == 0 &&
               scidrepairui::report(&state).find("[DRAFT]") != std::string::npos);
        state.plan.reviewAll();
        scidrepairui::planChanged(&state);
        assert(!IsWindowEnabled(GetDlgItem(compare, scidrepairui::Apply)));
        SendMessageW(GetDlgItem(compare, scidrepairui::Acknowledge), BM_SETCHECK, BST_CHECKED, 0);
        scidrepairui::enable(&state);
        assert(IsWindowEnabled(GetDlgItem(compare, scidrepairui::Apply)));
        scidrepairui::command(&state, scidrepairui::ViewLeft);
        scidrepairui::command(&state, scidrepairui::ViewRight);
        assert(IsWindow(state.panes[0].viewer) && IsWindow(state.panes[1].viewer));
        scidrepairui::beginAudit(&state, true);
        scidrepairui::command(&state, scidrepairui::Stop);
        assert(state.work == scidrepairui::Work::None && state.history.empty() &&
               scbackup::read(cart) == cartBytes && scbackup::read(window) == windowBytes);
        DestroyWindow(compare);
        assert(!IsWindow(state.panes[0].viewer) && !IsWindow(state.panes[1].viewer));
        DestroyWindow(owner);
        originalCart.ensureSame();
        originalWindow.ensureSame();
        assert(originalCart.bytes() == cartBytes && originalWindow.bytes() == windowBytes &&
               GetFileAttributesW(originalCart.path().c_str()) == originalAttrs);
        for (const auto& entry :
             std::filesystem::recursive_directory_iterator(std::filesystem::path(root)))
            if (entry.is_regular_file())
                SetFileAttributesW(entry.path().c_str(), FILE_ATTRIBUTE_NORMAL);
        std::filesystem::remove_all(std::filesystem::path(root));
        puts("PASS: fresh-scope audits, read-only opt-in, actual backed-up GUID repair/undo and "
             "source/identity/late-destination refusal in Windows Temp");
        puts("PASS: comparison panes/viewers, empty defaults, staged/draft/review choices, "
             "acknowledgement gating and cancelled recheck; original fixtures unchanged");
        puts("LIMIT: this test does not exercise real Recycle Bin operations or user confirmation "
             "dialogs");
        return 0;
    } catch (const std::exception& e) {
        fprintf(stderr, "FAIL: %s\n", e.what());
        return 1;
    }
}
