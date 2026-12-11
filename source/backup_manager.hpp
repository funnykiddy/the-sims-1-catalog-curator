/* SPDX-License-Identifier: MPL-2.0
 * Backup manager: review, restore, restore-as and confirmed manual deletion.
 */
#pragma once
#include "win_ui.hpp"
#include "backup_management_windows.hpp"
namespace scbackupui {
using namespace scui;
enum { List = 4001, Refresh, OpenFolder, Restore, RestoreAs, DeleteSelected, DeleteAll, Close };
struct State {
    HWND hwnd = nullptr, summary = nullptr, list = nullptr, details = nullptr, status = nullptr;
    std::wstring vault;
    scmanagewin::Inventory inventory;
    std::vector<scmanagewin::Record> jobs;
    std::vector<std::wstring> errors;
    size_t processed = 0, deleted = 0, failed = 0;
    bool busy = false, restored = false, stopped = false, listingComplete = false;
};
inline std::wstring sizeText(uint64_t bytes) {
    wchar_t text[80];
    if (bytes < 1024)
        swprintf(text, 80, L"%llu B", (unsigned long long)bytes);
    else if (bytes < 1048576)
        swprintf(text, 80, L"%.1f KB", double(bytes) / 1024);
    else
        swprintf(text, 80, L"%.1f MB", double(bytes) / 1048576);
    return text;
}
inline std::wstring dateText(uint64_t stamp) {
    FILETIME utc{DWORD(stamp), DWORD(stamp >> 32)}, local{};
    SYSTEMTIME time{};
    if (!FileTimeToLocalFileTime(&utc, &local) || !FileTimeToSystemTime(&local, &time))
        return L"Unknown date";
    wchar_t text[48];
    swprintf(text,
             48,
             L"%04u-%02u-%02u %02u:%02u",
             time.wYear,
             time.wMonth,
             time.wDay,
             time.wHour,
             time.wMinute);
    return text;
}
inline std::wstring failureText(const std::exception& e) {
    auto failure = dynamic_cast<const scfiles::Failure*>(&e);
    return failure ? failure->message : wide(e.what());
}
inline std::vector<size_t> selected(State* s) {
    std::vector<size_t> result;
    for (int i = -1; (i = ListView_GetNextItem(s->list, i, LVNI_SELECTED)) >= 0;)
        if (size_t(i) < s->inventory.records.size())
            result.push_back(size_t(i));
    return result;
}
inline void controls(State* s) {
    auto indexes = selected(s);
    bool single = indexes.size() == 1;
    EnableWindow(GetDlgItem(s->hwnd, Restore),
                 !s->busy && single && !s->inventory.records[indexes[0]].source.empty());
    EnableWindow(GetDlgItem(s->hwnd, RestoreAs), !s->busy && single);
    EnableWindow(GetDlgItem(s->hwnd, DeleteSelected), !s->busy && !indexes.empty());
    EnableWindow(GetDlgItem(s->hwnd, DeleteAll),
                 !s->busy && s->listingComplete && !s->inventory.records.empty() &&
                     !s->inventory.limited);
    EnableWindow(GetDlgItem(s->hwnd, Refresh), !s->busy);
    EnableWindow(GetDlgItem(s->hwnd, OpenFolder), !s->busy);
    EnableWindow(s->list, !s->busy);
    SetWindowTextW(GetDlgItem(s->hwnd, Close), s->busy ? L"Stop" : L"Close");
}
inline void details(State* s) {
    if (s->busy)
        return;
    auto indexes = selected(s);
    std::wstring text;
    if (indexes.size() == 1) {
        const auto& r = s->inventory.records[indexes[0]];
        text = L"Original file: " +
               (r.source.empty() ? L"Unavailable — use Restore as" : r.source) + L"\r\nBackup: " +
               r.path + L"\r\nCaptured (local): " + dateText(r.captured) + L"    Size: " +
               sizeText(r.identity.size);
        if (!r.sourceError.empty())
            text += L"\r\nSource record: " + r.sourceError;
    } else
        text =
            indexes.empty()
                ? L"Select a backup to see its original path. Restore original replaces that file "
                  L"after confirmation. Restore as lets you choose another location."
                : std::to_wstring(indexes.size()) + L" backups selected. Delete selected removes "
                                                    L"their recovery copies after confirmation.";
    SetWindowTextW(s->details, text.c_str());
    controls(s);
}
inline void layout(State* s) {
    auto size = client(s->hwnd);
    auto r = sclayout::backups(size.cx, size.cy);
    HWND controls[] = {s->summary,
                       GetDlgItem(s->hwnd, Refresh),
                       GetDlgItem(s->hwnd, OpenFolder),
                       s->list,
                       s->details,
                       s->status,
                       GetDlgItem(s->hwnd, Restore),
                       GetDlgItem(s->hwnd, RestoreAs),
                       GetDlgItem(s->hwnd, DeleteSelected),
                       GetDlgItem(s->hwnd, DeleteAll),
                       GetDlgItem(s->hwnd, Close)};
    for (size_t i = 0; i < r.size(); i++)
        place(controls[i], r[i]);
}
inline void refresh(State* s) {
    auto next = scmanagewin::inventory(s->vault);
    s->listingComplete = false;
    ListView_DeleteAllItems(s->list);
    s->inventory = std::move(next);
    uint64_t bytes = 0;
    SendMessageW(s->list, WM_SETREDRAW, FALSE, 0);
    for (size_t i = 0; i < s->inventory.records.size(); i++) {
        const auto& r = s->inventory.records[i];
        bytes += r.identity.size;
        auto name = r.source.empty() ? L"Unidentified content" : scfiles::basename(r.source);
        LVITEMW item{};
        item.mask = LVIF_TEXT;
        item.iItem = int(i);
        item.pszText = (LPWSTR)name.c_str();
        sc::require(ListView_InsertItem(s->list, &item) == int(i),
                    "Cannot display the complete backup list");
        std::wstring original = r.source.empty() ? L"Source record unavailable" : r.source,
                     date = dateText(r.captured), size = sizeText(r.identity.size), state;
        if (r.source.empty())
            state = L"Restore as available";
        else {
            DWORD a = GetFileAttributesW(scfiles::extended(r.source).c_str());
            state = a == INVALID_FILE_ATTRIBUTES    ? L"Missing / unavailable"
                    : (a & FILE_ATTRIBUTE_READONLY) ? L"Read-only file"
                                                    : L"File present";
        }
        ListView_SetItemText(s->list, int(i), 1, original.data());
        ListView_SetItemText(s->list, int(i), 2, date.data());
        ListView_SetItemText(s->list, int(i), 3, size.data());
        ListView_SetItemText(s->list, int(i), 4, state.data());
    }
    s->listingComplete = true;
    SendMessageW(s->list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(s->list, nullptr, TRUE);
    auto summary = std::to_wstring(s->inventory.records.size()) + L" backups — " + sizeText(bytes) +
                   L"\r\nAutomatic retention: latest per file, 30 days, 256 MB.";
    SetWindowTextW(s->summary, summary.c_str());
    std::wstring note =
        s->inventory.limited
            ? L"Listing limit reached. Delete all is disabled; use smaller selections."
        : s->inventory.skipped
            ? std::to_wstring(s->inventory.skipped) + L" unavailable entries were skipped."
            : L"Restoring over a file keeps its current contents as an undo backup.";
    SetWindowTextW(s->status, note.c_str());
    details(s);
}
inline void restore(State* s, bool originalLocation) {
    auto indexes = selected(s);
    sc::require(indexes.size() == 1, "Select one backup to restore");
    auto record = s->inventory.records[indexes[0]];
    std::wstring target;
    if (originalLocation) {
        sc::require(!record.source.empty(), "The original path is unavailable. Use Restore as.");
        target = record.source;
    } else {
        std::wstring ext = L".iff";
        if (!record.source.empty())
            ext = record.source.substr(record.source.size() - 4);
        else {
            scbackup::Lock lock(s->vault);
            scmanagewin::Lease lease(s->vault, record);
            auto resources = scwrite::parse(lease.bytes());
            bool object = false, wall = false, floor = false;
            for (const auto& r : resources) {
                object |= r.type() == "OBJD";
                wall |= r.type() == "SPR#" && (r.id() == 1793 || r.id() == 2049);
                floor |= r.type() == "SPR2" && r.id() == 513;
            }
            if (!object)
                ext = wall ? L".wll" : floor ? L".flr" : L".iff";
        }
        for (auto& c : ext)
            if (c >= L'A' && c <= L'Z')
                c += 32;
        auto filter = ext == L".wll"   ? L"Sims wall (*.wll)\0*.wll\0\0"
                      : ext == L".flr" ? L"Sims floor (*.flr)\0*.flr\0\0"
                                       : L"Sims object (*.iff)\0*.iff\0\0";
        target = chooseFile(s->hwnd,
                            true,
                            filter,
                            ext.c_str() + 1,
                            record.source.empty() ? L"Recovered-content" + ext
                                                  : scfiles::basename(record.source));
        if (target.empty())
            return;
        sc::require(extension(target, ext.c_str()),
                    "Keep the original content type when restoring a backup");
    }
    auto review = scmanagewin::review(s->vault, record, target);
    if (review.before.exists && review.before.bytes == review.backup) {
        MessageBoxW(s->hwnd,
                    L"The destination already matches this backup. No changes are needed.",
                    L"Restore backup",
                    MB_OK | MB_ICONINFORMATION);
        return;
    }
    std::wstring prompt = L"Restore this backup to:\n\n" + review.target +
                          L"\n\nBackup captured: " + dateText(record.captured) + L"\nSize: " +
                          sizeText(record.identity.size) + L"\n\n";
    if (review.before.exists) {
        prompt += L"This replaces the current file. Its current contents will first be kept as the "
                  L"latest undo backup.";
        if (review.before.stamp.attributes & FILE_ATTRIBUTE_READONLY)
            prompt += L"\nThe file is read-only; its read-only setting will be preserved after "
                      L"restoration.";
    } else
        prompt += L"A new writable file will be created. An existing file that appears during "
                  L"restoration will not be overwritten.";
    prompt += L"\n\nClose the game before restoring. Continue?";
    if (MessageBoxW(s->hwnd,
                    prompt.c_str(),
                    L"Restore backup?",
                    MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDYES)
        return;
    s->restored = true;
    s->busy = true;
    controls(s);
    try {
        auto result = scmanagewin::restore(s->vault, record, review, originalLocation);
        s->busy = false;
        refresh(s);
        SetWindowTextW(s->status,
                       result.changed ? L"Backup restored and verified."
                                      : L"The destination already matched; no change was made.");
        if (!result.undo.empty())
            SetWindowTextW(s->details,
                           (L"Restored: " + review.target +
                            L"\r\nUndo backup of the previous file: " + result.undo +
                            L"\r\nSelect that backup and restore it to undo this restoration.")
                               .c_str());
    } catch (...) {
        s->busy = false;
        controls(s);
        throw;
    }
}
inline void finishDeletion(State* s) {
    KillTimer(s->hwnd, 1);
    s->busy = false;
    std::set<std::wstring> folders;
    for (size_t i = 0; i < s->processed; i++)
        folders.insert(s->jobs[i].object);
    for (const auto& folder : folders)
        try {
            scmanagewin::pruneEmpty(s->vault, folder);
        } catch (const std::exception&) {
        }
    refresh(s);
    auto report = std::wstring(s->stopped ? L"Stopped. " : L"Finished. ") + L"Deleted: " +
                  std::to_wstring(s->deleted) + L"    Failed: " + std::to_wstring(s->failed) +
                  L"    Processed: " + std::to_wstring(s->processed) + L" of " +
                  std::to_wstring(s->jobs.size());
    SetWindowTextW(s->status, report.c_str());
    std::wstring body =
        L"Backup deletion results\r\n\r\n" + report +
        L"\r\n\r\nGame content files were not deleted. Completed backup deletions are permanent.";
    for (const auto& message : s->errors)
        body += L"\r\n\r\n" + message;
    if (s->failed > s->errors.size())
        body += L"\r\n\r\nOnly the first 100 failures are shown.";
    SetWindowTextW(s->details, body.c_str());
    s->jobs.clear();
}
inline void startDeletion(State* s, bool all) {
    std::vector<size_t> indexes;
    if (all) {
        sc::require(s->listingComplete && !s->inventory.limited,
                    "Refresh a complete listing before deleting all backups");
        for (size_t i = 0; i < s->inventory.records.size(); i++)
            indexes.push_back(i);
    } else
        indexes = selected(s);
    sc::require(!indexes.empty(), "Select at least one backup");
    uint64_t bytes = 0;
    for (size_t i : indexes)
        bytes += s->inventory.records[i].identity.size;
    auto prompt = L"Permanently delete " + std::to_wstring(indexes.size()) + L" backup files (" +
                  sizeText(bytes) +
                  L")?\n\nThis removes only these recovery copies. Your game files will remain in "
                  L"place. Backup deletion cannot be undone.\n\nContinue?";
    if (MessageBoxW(s->hwnd,
                    prompt.c_str(),
                    all ? L"Delete all listed backups?" : L"Delete selected backups?",
                    MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) != IDYES)
        return;
    s->jobs.clear();
    for (size_t i : indexes)
        s->jobs.push_back(s->inventory.records[i]);
    s->processed = s->deleted = s->failed = 0;
    s->errors.clear();
    s->stopped = false;
    s->busy = true;
    controls(s);
    if (!SetTimer(s->hwnd, 1, 20, nullptr)) {
        s->busy = false;
        controls(s);
        throw std::runtime_error("Cannot start backup deletion");
    }
}
inline void tick(State* s) {
    ULONGLONG start = GetTickCount64();
    size_t work = 0;
    while (s->processed < s->jobs.size() && work++ < 16 && GetTickCount64() - start < 12) {
        const auto& job = s->jobs[s->processed++];
        try {
            scmanagewin::remove(s->vault, job);
            s->deleted++;
        } catch (const std::exception& e) {
            s->failed++;
            if (s->errors.size() < 100)
                s->errors.push_back(job.path + L"\r\n" + failureText(e));
        }
    }
    auto progress = L"Deleting backups: " + std::to_wstring(s->processed) + L" of " +
                    std::to_wstring(s->jobs.size()) + L"    Deleted: " +
                    std::to_wstring(s->deleted) + L"    Failed: " + std::to_wstring(s->failed);
    SetWindowTextW(s->status, progress.c_str());
    if (s->processed == s->jobs.size())
        finishDeletion(s);
}
inline LRESULT CALLBACK procedure(HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
    auto s = (State*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (message == WM_NCCREATE) {
        s = (State*)((CREATESTRUCTW*)lp)->lpCreateParams;
        s->hwnd = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)s);
    }
    if (!s)
        return DefWindowProcW(hwnd, message, wp, lp);
    try {
        if (message == WM_CREATE) {
            s->summary = label(hwnd, L"Loading backups…");
            button(hwnd, L"Refresh", Refresh);
            button(hwnd, L"Open folder", OpenFolder);
            s->list = control(hwnd,
                              WC_LISTVIEWW,
                              L"",
                              List,
                              WS_TABSTOP | LVS_REPORT | LVS_SHOWSELALWAYS,
                              WS_EX_CLIENTEDGE);
            ListView_SetExtendedListViewStyle(
                s->list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
            int column = 0;
            for (const auto& c :
                 std::vector<std::pair<const wchar_t*, int>>{{L"File", 170},
                                                             {L"Original file path", 350},
                                                             {L"Backup date (local)", 152},
                                                             {L"Size", 90},
                                                             {L"Original status", 150}}) {
                LVCOLUMNW item{};
                item.mask = LVCF_TEXT | LVCF_WIDTH;
                item.pszText = (LPWSTR)c.first;
                item.cx = scale(hwnd, c.second);
                ListView_InsertColumn(s->list, column++, &item);
            }
            s->details =
                control(hwnd,
                        L"EDIT",
                        L"",
                        0,
                        WS_TABSTOP | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
                        WS_EX_CLIENTEDGE);
            limit(s->details, 8 * 1024 * 1024);
            s->status = label(hwnd, L"");
            button(hwnd, L"Restore original…", Restore);
            button(hwnd, L"Restore as…", RestoreAs);
            button(hwnd, L"Delete selected…", DeleteSelected);
            button(hwnd, L"Delete all…", DeleteAll);
            button(hwnd, L"Close", Close);
            layout(s);
            refresh(s);
            return 0;
        }
        if (message == WM_SIZE) {
            if (s->list)
                layout(s);
            return 0;
        }
        if (message == WM_GETMINMAXINFO) {
            auto limits = (MINMAXINFO*)lp;
            limits->ptMinTrackSize = {scale(hwnd, 760), scale(hwnd, 500)};
            return 0;
        }
        if (message == WM_NOTIFY && ((NMHDR*)lp)->idFrom == List) {
            if (((NMHDR*)lp)->code == LVN_ITEMCHANGED)
                details(s);
            if (((NMHDR*)lp)->code == NM_DBLCLK && !s->busy) {
                auto indexes = selected(s);
                if (indexes.size() == 1)
                    restore(s, !s->inventory.records[indexes[0]].source.empty());
            }
            return 0;
        }
        if (message == WM_TIMER && s->busy) {
            tick(s);
            return 0;
        }
        if (message == WM_COMMAND) {
            int id = LOWORD(wp);
            if (id == Close || id == IDCANCEL) {
                SendMessageW(hwnd, WM_CLOSE, 0, 0);
                return 0;
            }
            if (s->busy)
                return 0;
            if (id == Refresh)
                refresh(s);
            if (id == OpenFolder) {
                auto result =
                    ShellExecuteW(hwnd, L"open", s->vault.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                sc::require((INT_PTR)result > 32, "Windows could not open the backups folder");
            }
            if (id == Restore || id == RestoreAs)
                restore(s, id == Restore);
            if (id == DeleteSelected || id == DeleteAll)
                startDeletion(s, id == DeleteAll);
            return 0;
        }
        if (message == WM_CLOSE) {
            if (s->busy) {
                s->stopped = true;
                finishDeletion(s);
            } else
                DestroyWindow(hwnd);
            return 0;
        }
        if (message == WM_DESTROY) {
            KillTimer(hwnd, 1);
            return 0;
        }
    } catch (const std::exception& e) {
        if (message == WM_CREATE) {
            error(hwnd, e);
            return -1;
        }
        if (s->busy) {
            s->stopped = true;
            KillTimer(hwnd, 1);
            s->busy = false;
        }
        if (s->list) {
            SendMessageW(s->list, WM_SETREDRAW, TRUE, 0);
            controls(s);
        }
        error(hwnd, e);
        return 0;
    }
    return DefWindowProcW(hwnd, message, wp, lp);
}
inline bool show(HWND owner, const std::wstring& vault = {}) {
    State s;
    s.vault = vault.empty() ? scbackup::root() : vault;
    WNDCLASSEXW cls{};
    cls.cbSize = sizeof(cls);
    cls.lpfnWndProc = scui::dpiWindowProcedure<procedure>;
    cls.hInstance = instance;
    cls.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    cls.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    cls.lpszClassName = L"SimCatBackupManager16";
    sc::require(RegisterClassExW(&cls) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS,
                "Cannot create the backup manager");
    RECT r;
    GetWindowRect(owner, &r);
    HWND window = CreateWindowExW(WS_EX_CONTROLPARENT,
                                  cls.lpszClassName,
                                  L"Manage backups — The Sims 1 Catalog Curator",
                                  WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                  r.left + 20,
                                  r.top + 20,
                                  scale(owner, 960),
                                  scale(owner, 620),
                                  owner,
                                  nullptr,
                                  instance,
                                  &s);
    sc::require(window != nullptr, "Cannot open the backup manager");
    EnableWindow(owner, FALSE);
    ShowWindow(window, SW_SHOW);
    SetForegroundWindow(window);
    SetFocus(s.list);
    MSG message{};
    while (IsWindow(window)) {
        int result = GetMessageW(&message, nullptr, 0, 0);
        if (result <= 0) {
            DestroyWindow(window);
            if (result == 0)
                PostQuitMessage(int(message.wParam));
            break;
        }
        if (!IsDialogMessageW(window, &message)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    if (IsWindow(owner)) {
        EnableWindow(owner, TRUE);
        SetForegroundWindow(owner);
    }
    return s.restored;
}
} // namespace scbackupui
