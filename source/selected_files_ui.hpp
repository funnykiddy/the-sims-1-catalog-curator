/* SPDX-License-Identifier: MPL-2.0
 * Exact selected-path review, cancellable capture/checks and per-file results.
 */
#pragma once
#include "file_organization_windows.hpp"
#include "object_ids_windows.hpp"
#include "selection_policy.hpp"
#include "windows_readonly.hpp"
#include "help_about.hpp"
namespace scselectedui {
using namespace scui;
enum class Action { Move, Recycle, SetReadOnly, ClearReadOnly };
enum class Phase { Capture, Review, Apply, Done };
enum { Run = 9401, Stop, Help };
struct Job {
    std::wstring path, target, message;
    scselection::Snapshot snapshot;
    bool ready = false, already = false;
    scattrs::Status result = scattrs::Status::Failed;
};
struct State {
    HWND hwnd = nullptr, note = nullptr, body = nullptr, progress = nullptr, status = nullptr;
    Action action = Action::Recycle;
    Phase phase = Phase::Capture;
    std::wstring folder;
    std::vector<Job> jobs;
    size_t capture = 0, ready = 0;
    std::unique_ptr<scidwin::Reader> reader;
    scselection::Queue queue;
    std::wstring log, pinnedPath;
    std::string pinnedHash;
    bool changed = false, processing = false, stopRequested = false;
};
inline const wchar_t* verb(Action a) {
    return a == Action::Move          ? L"Move"
           : a == Action::Recycle     ? L"Recycle"
           : a == Action::SetReadOnly ? L"Set read-only on"
                                      : L"Clear read-only on";
}
inline std::wstring summary(State* s) {
    return std::wstring(verb(s->action)) + L" selected files | Selected: " +
           std::to_wstring(s->jobs.size()) + L" | Ready: " + std::to_wstring(s->ready);
}
inline void layout(State* s) {
    auto size = client(s->hwnd);
    auto r = sclayout::selectionReview(size.cx, size.cy);
    HWND c[] = {s->note,
                s->progress,
                s->body,
                s->status,
                GetDlgItem(s->hwnd, Help),
                GetDlgItem(s->hwnd, Run),
                GetDlgItem(s->hwnd, Stop)};
    for (size_t i = 0; i < std::size(c); i++)
        place(c[i], r[i]);
}
inline std::wstring report(State* s) {
    std::wstring text = summary(s) + L"\r\n\r\nOnly the paths listed below are included. Other "
                                     L"files in the folder are not selected.\r\n";
    if (s->action == Action::Move)
        text += L"Destination folder: " + s->folder +
                L"\r\nNames are preserved; occupied or duplicate destinations are skipped.\r\n";
    if (s->action == Action::Recycle)
        text += L"Each WHOLE file will be moved to the Recycle Bin after confirmation. No "
                L"permanent-delete fallback.\r\n";
    if (s->action == Action::SetReadOnly || s->action == Action::ClearReadOnly)
        text += L"Only the Windows read-only attribute is changed. File content is not rewritten "
                L"and no content backup is made.\r\n";
    text += L"Close The Sims before moving or recycling content.\r\n\r\n";
    for (size_t i = 0; i < s->jobs.size(); i++) {
        auto& j = s->jobs[i];
        text += L"[" + std::to_wstring(i + 1) + L"] " + j.path + L"\r\n";
        if (!j.target.empty())
            text += L"  To: " + j.target + L"\r\n";
        text += j.ready ? L"  Ready for confirmation.\r\n" : L"  " + j.message + L"\r\n";
    }
    return text;
}
inline void controls(State* s) {
    bool review = s->phase == Phase::Review;
    EnableWindow(GetDlgItem(s->hwnd, Run), review && s->ready > 0);
    auto run = L"Apply to " + std::to_wstring(s->ready) + L" files…";
    SetWindowTextW(GetDlgItem(s->hwnd, Run), run.c_str());
    SetWindowTextW(GetDlgItem(s->hwnd, Stop),
                   (s->phase == Phase::Done || review) ? L"Close" : L"Stop");
}
inline void reviewed(State* s) {
    s->reader.reset();
    s->phase = Phase::Review;
    s->ready = 0;
    for (auto& j : s->jobs)
        s->ready += j.ready;
    SetWindowTextW(s->body, report(s).c_str());
    SetWindowTextW(s->note, summary(s).c_str());
    SetWindowTextW(s->status,
                   L"Review the exact paths above. Nothing has been changed. Apply requires a "
                   L"Yes/No confirmation.");
    controls(s);
}
inline void finished(State* s, const std::wstring& why) {
    s->reader.reset();
    s->phase = Phase::Done;
    KillTimer(s->hwnd, 1);
    auto counts = why + L"\r\nChanged: " + std::to_wstring(s->queue.changed) +
                  L" | Unchanged/skipped: " + std::to_wstring(s->queue.unchanged) +
                  L" | Failed/unverified: " + std::to_wstring(s->queue.failed) + L" | Processed: " +
                  std::to_wstring(s->queue.processed()) + L" / " + std::to_wstring(s->jobs.size());
    if (s->queue.stopped()) {
        s->log += L"\r\nNot processed:\r\n";
        for (size_t i = s->queue.processed(); i < s->jobs.size(); i++)
            s->log += s->jobs[i].path + L"\r\n";
    }
    SetWindowTextW(s->note, counts.c_str());
    SetWindowTextW(s->body, s->log.c_str());
    SetWindowTextW(s->status,
                   L"Completed operations remain applied. Select and copy the report if needed; "
                   L"inspect uncertain outcomes before retrying.");
    controls(s);
}
inline void complete(State* s, scattrs::Status result, const std::wstring& message) {
    auto& j = s->jobs[s->queue.next()];
    j.result = result;
    j.message = message;
    s->log += j.path + L"\r\n" + (j.target.empty() ? L"" : L"To: " + j.target + L"\r\n") + message +
              L"\r\n\r\n";
    s->queue.complete(result);
    s->reader.reset();
    if (result == scattrs::Status::Changed)
        s->changed = true;
    SendMessageW(s->progress, PBM_SETPOS, s->queue.processed(), 0);
    if (!s->queue.active())
        finished(s, L"Selected-files batch complete.");
}
inline void captureTick(State* s) {
    if (s->capture >= s->jobs.size()) {
        reviewed(s);
        return;
    }
    auto& j = s->jobs[s->capture];
    try {
        if (!j.message.empty()) {
            s->capture++;
            return;
        }
        if (!s->reader)
            s->reader = std::make_unique<scidwin::Reader>(j.path);
        s->reader->step();
        if (!s->reader->active()) {
            j.snapshot = {scmanagewin::stamp(s->reader->information()), s->reader->finish()};
            if (j.path == s->pinnedPath && !s->pinnedHash.empty())
                sc::require(j.snapshot.hash == s->pinnedHash,
                            "The focused file changed since its preview. Close this review, "
                            "refresh and select it again.");
            j.ready = true;
            s->reader.reset();
            s->capture++;
        }
    } catch (const std::exception& e) {
        j.message = L"Skipped: " + wide(scidwin::failure(e));
        s->reader.reset();
        s->capture++;
    }
    auto message = L"Reading selected-file snapshots: " + std::to_wstring(s->capture) + L" / " +
                   std::to_wstring(s->jobs.size()) + L". No changes yet.";
    SetWindowTextW(s->status, message.c_str());
    SendMessageW(s->progress, PBM_SETPOS, s->capture, 0);
}
inline void applyTick(State* s) {
    if (!s->queue.active()) {
        finished(s, L"Selected-files batch complete.");
        return;
    }
    auto& j = s->jobs[s->queue.next()];
    if (!j.ready) {
        complete(s, j.already ? scattrs::Status::Unchanged : scattrs::Status::Failed, j.message);
        return;
    }
    try {
        if (!s->reader)
            s->reader = std::make_unique<scidwin::Reader>(j.path);
        s->reader->step();
        if (s->reader->active())
            return;
        auto hash = s->reader->finish();
        sc::require(
            scselection::same(j.snapshot, scmanagewin::stamp(s->reader->information()), hash),
            "The file changed after review. It was skipped.");
        scfiles::LockedIff file(j.path);
        sc::require(scselection::same(j.snapshot,
                                      scmanagewin::stamp(file.information()),
                                      scsha256::digest(file.bytes())),
                    "The selected file was replaced or changed after review. It was skipped.");
        if (s->action == Action::Move) {
            auto r = scorganizewin::review(file, s->folder);
            auto backup = scorganizewin::move(r, file);
            complete(
                s, scattrs::Status::Changed, L"Moved and verified. Recovery backup: " + backup);
        } else if (s->action == Action::Recycle) {
            auto backup = scfiles::recycleWithBackup(file, s->hwnd);
            complete(s,
                     scattrs::Status::Changed,
                     L"Moved to the Recycle Bin. Recovery backup: " + backup);
        } else {
            auto result = scattrwin::apply(j.path, s->action == Action::SetReadOnly);
            if (result.status == scattrs::Status::Failed)
                s->changed = true;
            complete(s,
                     result.status,
                     result.status == scattrs::Status::Changed
                         ? L"Read-only attribute changed and verified."
                     : result.status == scattrs::Status::Unchanged
                         ? L"Already in the requested read-only state."
                         : result.message);
        }
    } catch (const std::exception& e) {
        s->changed = true;
        complete(s, scattrs::Status::Failed, L"Failed or unverified: " + wide(scidwin::failure(e)));
    }
}
inline void start(State* s) {
    if (s->phase != Phase::Review || !s->ready)
        return;
    auto question = std::wstring(verb(s->action)) + L" " + std::to_wstring(s->ready) +
                    L" reviewed files?\n\n" + std::to_wstring(s->jobs.size() - s->ready) +
                    L" unavailable, conflicting or already-placed entries will be skipped.\n\nOnly "
                    L"the paths in this review are included. Stop pauses before the next file; "
                    L"completed operations remain applied.";
    if (s->action == Action::Recycle)
        question += L"\n\nThis recycles each entire selected file, including all objects it "
                    L"contains. A verified recovery copy is required before recycling.";
    if (s->action == Action::Move)
        question += L"\n\nDestination: " + s->folder +
                    L"\nRecovery backups are stored outside the game directory.";
    if (MessageBoxW(s->hwnd,
                    question.c_str(),
                    L"Apply to selected files?",
                    MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDYES)
        return;
    s->queue = scselection::Queue(s->jobs.size());
    s->phase = Phase::Apply;
    s->log = summary(s) + L"\r\n\r\n";
    controls(s);
    SetWindowTextW(s->status, L"Checking reviewed snapshots and applying one file at a time…");
}
inline void stop(State* s) {
    if (s->processing && (s->phase == Phase::Capture || s->phase == Phase::Apply)) {
        s->stopRequested = true;
        SetWindowTextW(s->status, L"Stopping after the current read or file operation finishes…");
        return;
    }
    if (s->phase == Phase::Capture) {
        s->queue.stop();
        s->log = L"Snapshot preparation stopped. No files were changed.";
        finished(s, L"Stopped before confirmation.");
    } else if (s->phase == Phase::Apply) {
        s->queue.stop();
        finished(s, L"Stopped. Remaining files were not processed.");
    } else
        DestroyWindow(s->hwnd);
}
inline LRESULT CALLBACK procedure(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto s = (State*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (msg == WM_NCCREATE) {
        s = (State*)((CREATESTRUCTW*)lp)->lpCreateParams;
        s->hwnd = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)s);
    }
    if (!s)
        return DefWindowProcW(hwnd, msg, wp, lp);
    try {
        if (msg == WM_CREATE) {
            s->note = label(hwnd, summary(s).c_str());
            s->progress = control(hwnd, PROGRESS_CLASSW, L"", 0);
            SendMessageW(s->progress, PBM_SETRANGE32, 0, s->jobs.size());
            s->body = control(hwnd,
                              L"EDIT",
                              L"Reading only the selected paths. Please wait…",
                              0,
                              WS_TABSTOP | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
                              WS_EX_CLIENTEDGE);
            limit(s->body, 16 * 1024 * 1024);
            s->status = label(hwnd, L"No files have been changed.");
            button(hwnd, L"Help", Help);
            button(hwnd, L"Apply…", Run);
            button(hwnd, L"Stop", Stop);
            layout(s);
            controls(s);
            sc::require(SetTimer(hwnd, 1, 20, nullptr) != 0,
                        "Cannot start the selected-files queue");
            return 0;
        }
        if (msg == WM_TIMER && !s->processing) {
            s->processing = true;
            ULONGLONG begin = GetTickCount64();
            for (int i = 0; i < 8 && GetTickCount64() - begin < 12; i++) {
                if (s->phase == Phase::Capture)
                    captureTick(s);
                else if (s->phase == Phase::Apply)
                    applyTick(s);
                else
                    break;
                if (s->stopRequested)
                    break;
            }
            s->processing = false;
            if (s->stopRequested) {
                s->stopRequested = false;
                if (s->phase != Phase::Done)
                    stop(s);
            }
            return 0;
        }
        if (msg == WM_COMMAND) {
            int id = LOWORD(wp);
            if (id == Run)
                start(s);
            else if (id == Stop || id == IDCANCEL)
                stop(s);
            else if (id == Help)
                sccuratorassist::show(hwnd, false, "selection");
            return 0;
        }
        if (msg == WM_HELP) {
            sccuratorassist::show(hwnd, false, "selection");
            return TRUE;
        }
        if (msg == WM_CLOSE) {
            stop(s);
            return 0;
        }
        if (msg == WM_SIZE) {
            if (s->note)
                layout(s);
            return 0;
        }
        if (msg == WM_GETMINMAXINFO) {
            ((MINMAXINFO*)lp)->ptMinTrackSize = {scale(hwnd, 760), scale(hwnd, 500)};
            return 0;
        }
        if (msg == WM_DESTROY) {
            KillTimer(hwnd, 1);
            return 0;
        }
    } catch (const std::exception& e) {
        s->processing = false;
        error(hwnd, e);
        if (msg == WM_CREATE)
            return -1;
        s->queue.stop();
        s->log += L"\r\nStopped after an unexpected error.";
        finished(s, L"Stopped with an error.");
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
inline void prepare(State& s,
                    const std::vector<std::wstring>& paths,
                    Action action,
                    const std::wstring& folder = {},
                    const std::wstring& pinnedPath = {},
                    const std::string& pinnedHash = {}) {
    scselection::validatePaths(paths);
    sc::require(s.jobs.empty(),
                "Start a new selected-files review before preparing another selection");
    s.action = action;
    s.folder = folder;
    s.pinnedPath = pinnedPath;
    s.pinnedHash = pinnedHash;
    s.queue = scselection::Queue(paths.size());
    std::map<std::wstring, std::vector<size_t>> targets;
    if (action == Action::Move) {
        s.folder = scorganizewin::folderPath(folder);
        scfiles::DirectoryGuard checked(s.folder);
    }
    for (auto p : paths) {
        Job j;
        j.path = scfiles::normalize(p);
        if (action == Action::Move) {
            j.target = scorganizewin::join(s.folder, scfiles::basename(j.path));
            if (!_wcsicmp(j.path.c_str(), j.target.c_str())) {
                j.already = true;
                j.message = L"Unchanged: already in the destination folder.";
            } else if (!scfiles::missing(j.target))
                j.message = L"Skipped: a destination with this filename already exists.";
            auto key = j.target;
            CharLowerBuffW(key.data(), DWORD(key.size()));
            targets[key].push_back(s.jobs.size());
        }
        s.jobs.push_back(std::move(j));
    }
    for (const auto& entry : targets)
        if (entry.second.size() > 1)
            for (size_t i : entry.second) {
                s.jobs[i].already = false;
                s.jobs[i].message =
                    L"Skipped: multiple selected files would use the same destination filename. "
                    L"Select these separately or choose different folders.";
            }
}
inline bool show(HWND owner,
                 std::vector<std::wstring> paths,
                 Action action,
                 const std::wstring& folder = {},
                 const std::wstring& pinnedPath = {},
                 const std::string& pinnedHash = {}) {
    State s;
    prepare(s, paths, action, folder, pinnedPath, pinnedHash);
    WNDCLASSEXW c{};
    c.cbSize = sizeof(c);
    c.lpfnWndProc = scui::dpiWindowProcedure<procedure>;
    c.hInstance = instance;
    c.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    c.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    c.lpszClassName = L"CatalogCuratorSelectedFiles114";
    sc::require(RegisterClassExW(&c) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS,
                "Cannot create selected-files review");
    auto r = windowPlacement(owner, 940, 680);
    HWND w = CreateWindowExW(WS_EX_CONTROLPARENT,
                             c.lpszClassName,
                             L"Review selected files — The Sims 1 Catalog Curator",
                             WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                             r.left,
                             r.top,
                             r.right - r.left,
                             r.bottom - r.top,
                             owner,
                             nullptr,
                             instance,
                             &s);
    sc::require(IsWindow(w), "Cannot open selected-files review");
    EnableWindow(owner, FALSE);
    ShowWindow(w, SW_SHOW);
    SetFocus(GetDlgItem(w, Stop));
    MSG m{};
    while (IsWindow(w)) {
        int n = GetMessageW(&m, nullptr, 0, 0);
        if (n <= 0) {
            s.queue.stop();
            DestroyWindow(w);
            if (!n)
                PostQuitMessage(int(m.wParam));
            break;
        }
        if (!sccuratorassist::route(m) &&
            !((m.hwnd == w || IsChild(w, m.hwnd)) && IsDialogMessageW(w, &m))) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    if (IsWindow(owner)) {
        EnableWindow(owner, TRUE);
        SetForegroundWindow(owner);
    }
    return s.changed;
}
} // namespace scselectedui
