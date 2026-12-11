/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include "win_ui.hpp"
#include "windows_readonly.hpp"
#include "folder_readonly.hpp"
#include <memory>

namespace scattrui {
using namespace scui;
enum { Close = 3001 };
struct State {
    HWND hwnd = nullptr, summary = nullptr, progress = nullptr, current = nullptr, hint = nullptr,
         details = nullptr, close = nullptr;
    scattrs::Batch batch;
    std::wstring scope;
    std::unique_ptr<scattrfolder::Plan> plan;
    bool recursive = true;
    sccontent::Kind kind = sccontent::Kind::Objects;
    bool approved = true, finished = false;
    State(std::vector<std::wstring> paths, bool readOnly, std::wstring folder)
        : batch(std::move(paths), readOnly), scope(std::move(folder)) {
    }
    State(bool readOnly,
          std::wstring folder,
          bool children,
          sccontent::Kind type,
          size_t maxFiles = 100000,
          size_t maxDirectories = 100000)
        : batch({}, readOnly), scope(std::move(folder)),
          plan(std::make_unique<scattrfolder::Plan>(
              scope, children, type, maxFiles, maxDirectories)),
          recursive(children), kind(type), approved(false) {
    }
};
inline std::wstring counts(const State& s) {
    auto& b = s.batch;
    if (s.plan && !s.approved) {
        auto phase = s.plan->phase();
        auto result = phase == scattrfolder::Phase::Empty ? L"no matching files"
                      : phase == scattrfolder::Phase::Incomplete
                          ? L"not applied: scan limit reached"
                          : L"stopped before changes";
        return std::wstring(b.enabled() ? L"Set read-only" : L"Clear read-only") + L" — " + result +
               L"\r\n\r\nNo file attributes were changed.\r\nMatching files discovered: " +
               std::to_wstring(s.plan->scan().found);
    }
    return std::wstring(b.enabled() ? L"Set read-only" : L"Clear read-only") +
           (b.cancelled() ? L" — stopped" : L" — complete") + L"\r\n\r\nUpdated and verified: " +
           std::to_wstring(b.changed) + L"    Already in that state: " +
           std::to_wstring(b.unchanged) + L"\r\nFailed or unverified: " +
           std::to_wstring(b.failed) + L"    Processed: " + std::to_wstring(b.processed()) +
           L" of " + std::to_wstring(b.total());
}
inline std::wstring scopeReport(const State& s) {
    auto report = L"Folder: " + s.scope + L"\r\n\r\n";
    if (s.plan) {
        report += L"File type: " + std::wstring(sccontent::wideExtension(s.kind)) +
                  L"\r\nSubfolders: " + (s.recursive ? L"included" : L"not included") + L"\r\n\r\n";
        if (s.plan->scan().skippedErrors)
            report +=
                std::to_wstring(s.plan->scan().skippedErrors) + L" unreadable entries skipped.\r\n";
        if (s.plan->scan().skippedLinks)
            report +=
                std::to_wstring(s.plan->scan().skippedLinks) + L" links/junctions skipped.\r\n";
    }
    return report;
}
inline std::wstring reviewPrompt(const State& s) {
    sc::require(s.plan && s.plan->phase() == scattrfolder::Phase::Ready,
                "The folder scan must finish before review");
    auto prompt = std::wstring(s.batch.enabled() ? L"Set read-only on " : L"Clear read-only on ") +
                  std::to_wstring(s.plan->paths().size()) + L" " + sccontent::plural(s.kind) +
                  L" (" + sccontent::wideExtension(s.kind) + L")?\n\n" + scopeReport(s);
    return prompt +
           L"\nThis includes every matching file found in that folder scope, even if hidden by the "
           L"browser filter or not selected in the grid. Other file types and the folders "
           L"themselves are unchanged. Files added after this scan are not included.\n\nOnly the "
           L"Windows read-only file attribute is changed; file contents are unchanged.";
}
inline void layout(State* s) {
    auto size = client(s->hwnd);
    int w = size.cx, h = size.cy;
    place(s->summary, 16, 12, w - 32, 90);
    place(s->progress, 16, 112, w - 32, 22);
    place(s->current, 16, 145, w - 32, 40);
    place(s->details, 16, 112, w - 32, h - 190);
    place(s->hint, 16, h - 67, w - 32, 22);
    place(s->close, w - 126, h - 39, 110, 27);
}
inline void finish(State* s) {
    if (s->finished)
        return;
    s->finished = true;
    KillTimer(s->hwnd, 1);
    SetWindowTextW(s->summary, counts(*s).c_str());
    ShowWindow(s->progress, SW_HIDE);
    ShowWindow(s->current, SW_HIDE);
    std::wstring report = scopeReport(*s);
    if (s->plan && !s->approved) {
        if (s->plan->phase() == scattrfolder::Phase::Incomplete)
            report += L"The folder scan reached its file/directory limit. No changes were applied "
                      L"to partial results. Choose a smaller folder and try again.";
        else if (s->plan->phase() == scattrfolder::Phase::Empty)
            report += L"No matching files were found in this scope. No changes were made.";
        else
            report +=
                L"Preparation or confirmation was cancelled. No file attributes were changed.";
    } else if (s->batch.failures.empty())
        report += s->batch.cancelled()
                      ? L"Remaining files were not changed. Completed changes remain applied."
                      : L"No failures were reported.";
    else {
        for (const auto& f : s->batch.failures)
            report += f.path + L"\r\n" + f.message + L"\r\n\r\n";
        if (s->batch.failed > s->batch.failures.size())
            report += L"Showing the first " + std::to_wstring(s->batch.failures.size()) + L" of " +
                      std::to_wstring(s->batch.failed) +
                      L" failures. Choose a smaller folder to inspect additional failures.";
    }
    SetWindowTextW(s->details, report.c_str());
    ShowWindow(s->details, SW_SHOW);
    SetWindowTextW(s->hint, L"File contents are unchanged. You can select and copy this report.");
    SetWindowTextW(s->close, L"Close");
    layout(s);
}
inline void cancel(State* s) {
    if (s->plan && !s->approved)
        s->plan->cancel();
    s->batch.cancel();
    finish(s);
}
inline void beginApply(State* s, bool consent) {
    sc::require(!s->finished && s->plan && s->plan->phase() == scattrfolder::Phase::Ready,
                "No complete folder plan is ready to apply");
    if (!consent) {
        cancel(s);
        return;
    }
    std::vector<std::wstring> paths;
    paths.reserve(s->plan->paths().size());
    for (const auto& path : s->plan->paths())
        paths.push_back(path.wstring());
    s->batch = scattrs::Batch(std::move(paths), s->batch.enabled());
    s->approved = true;
    SendMessageW(s->progress, PBM_SETMARQUEE, FALSE, 0);
    SetWindowLongPtrW(
        s->progress, GWL_STYLE, GetWindowLongPtrW(s->progress, GWL_STYLE) & ~LONG_PTR(PBS_MARQUEE));
    SendMessageW(s->progress, PBM_SETRANGE32, 0, LPARAM(s->batch.total()));
    SendMessageW(s->progress, PBM_SETPOS, 0, 0);
    SetWindowTextW(s->hint, L"Cancel stops remaining files; completed changes stay applied.");
    sc::require(SetTimer(s->hwnd, 1, 20, nullptr) != 0, "Cannot start the attribute batch");
}
inline void prepareTick(State* s) {
    ULONGLONG start = GetTickCount64();
    size_t work = 0;
    while (s->plan->phase() == scattrfolder::Phase::Scanning && work++ < 8 &&
           GetTickCount64() - start < 12)
        s->plan->step(128);
    auto summary = L"Scanning the selected folder…\r\n\r\nMatching " +
                   std::wstring(sccontent::wideExtension(s->kind)) + L" files: " +
                   std::to_wstring(s->plan->scan().found) + L"    Folders visited: " +
                   std::to_wstring(s->plan->scan().visitedDirectories) +
                   L"\r\nNo file attributes have been changed.";
    SetWindowTextW(s->summary, summary.c_str());
    if (s->plan->phase() == scattrfolder::Phase::Scanning)
        return;
    KillTimer(s->hwnd, 1);
    if (s->plan->phase() != scattrfolder::Phase::Ready) {
        finish(s);
        return;
    }
    SetWindowTextW(s->hint, L"Review the complete folder scope before confirming.");
    auto prompt = reviewPrompt(*s);
    HWND window = s->hwnd;
    int answer = MessageBoxW(window,
                             prompt.c_str(),
                             s->batch.enabled() ? L"Set folder files read-only?"
                                                : L"Clear read-only on folder files?",
                             MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION);
    if (IsWindow(window) && GetWindowLongPtrW(window, GWLP_USERDATA) == (LONG_PTR)s && !s->finished)
        beginApply(s, answer == IDYES);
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
            auto summary =
                s->plan
                    ? L"Scanning the selected folder…\r\n\r\nNo file attributes have been changed."
                    : std::wstring(s->batch.enabled() ? L"Setting read-only…"
                                                      : L"Clearing read-only…") +
                          L"\r\n\r\n" + std::to_wstring(s->batch.total()) +
                          L" content files in the selected folder scope";
            s->summary = label(hwnd, summary.c_str());
            s->progress = control(hwnd, PROGRESS_CLASSW, L"", 0, s->plan ? PBS_MARQUEE : 0);
            if (s->plan)
                SendMessageW(s->progress, PBM_SETMARQUEE, TRUE, 40);
            else
                SendMessageW(s->progress, PBM_SETRANGE32, 0, LPARAM(s->batch.total()));
            s->current =
                control(hwnd, L"STATIC", s->scope.c_str(), 0, SS_PATHELLIPSIS | SS_NOPREFIX);
            s->hint = label(
                hwnd,
                s->plan
                    ? L"Preparing a fresh file list; Cancel leaves all file attributes unchanged."
                    : L"Cancel stops remaining files; completed changes stay applied.");
            s->details =
                control(hwnd,
                        L"EDIT",
                        L"",
                        0,
                        WS_TABSTOP | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
                        WS_EX_CLIENTEDGE);
            limit(s->details, 8 * 1024 * 1024);
            ShowWindow(s->details, SW_HIDE);
            s->close = button(hwnd, L"Cancel", Close);
            layout(s);
            sc::require(SetTimer(hwnd, 1, 20, nullptr) != 0, "Cannot start the attribute batch");
            return 0;
        }
        if (message == WM_TIMER && !s->finished) {
            if (s->plan && !s->approved) {
                prepareTick(s);
                return 0;
            }
            ULONGLONG start = GetTickCount64();
            size_t work = 0;
            while (s->batch.active() && work++ < 64 && GetTickCount64() - start < 12) {
                SetWindowTextW(s->current, s->batch.nextPath().c_str());
                s->batch.step(scattrwin::apply);
            }
            SendMessageW(s->progress, PBM_SETPOS, s->batch.processed(), 0);
            auto progress =
                std::wstring(s->batch.enabled() ? L"Setting read-only…" : L"Clearing read-only…") +
                L"\r\n\r\nProcessed: " + std::to_wstring(s->batch.processed()) + L" of " +
                std::to_wstring(s->batch.total()) + L"\r\nUpdated: " +
                std::to_wstring(s->batch.changed) + L"    Already set: " +
                std::to_wstring(s->batch.unchanged) + L"    Failed: " +
                std::to_wstring(s->batch.failed);
            SetWindowTextW(s->summary, progress.c_str());
            if (!s->batch.active())
                finish(s);
            return 0;
        }
        if (message == WM_COMMAND && (LOWORD(wp) == Close || LOWORD(wp) == IDCANCEL)) {
            if (!s->finished)
                cancel(s);
            else
                DestroyWindow(hwnd);
            return 0;
        }
        if (message == WM_CLOSE) {
            if (!s->finished)
                cancel(s);
            else
                DestroyWindow(hwnd);
            return 0;
        }
        if (message == WM_SIZE) {
            if (s->close)
                layout(s);
            return 0;
        }
        if (message == WM_GETMINMAXINFO) {
            auto limits = (MINMAXINFO*)lp;
            limits->ptMinTrackSize = {scale(hwnd, 680), scale(hwnd, 420)};
            return 0;
        }
        if (message == WM_DESTROY) {
            KillTimer(hwnd, 1);
            return 0;
        }
    } catch (const std::exception& e) {
        if (s->plan && !s->approved)
            s->plan->cancel();
        s->batch.cancel();
        error(hwnd, e);
        if (message == WM_CREATE)
            return -1;
        finish(s);
        return 0;
    }
    return DefWindowProcW(hwnd, message, wp, lp);
}
inline std::wstring run(HWND owner, State& s) {
    WNDCLASSEXW cls{};
    cls.cbSize = sizeof(cls);
    cls.lpfnWndProc = scui::dpiWindowProcedure<procedure>;
    cls.hInstance = instance;
    cls.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    cls.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    cls.lpszClassName = L"SimCatReadOnlyBatch13";
    sc::require(RegisterClassExW(&cls) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS,
                "Cannot create the batch progress window");
    RECT r;
    GetWindowRect(owner, &r);
    HWND window = CreateWindowExW(WS_EX_CONTROLPARENT,
                                  cls.lpszClassName,
                                  s.batch.enabled() ? L"Set content files read-only"
                                                    : L"Clear content read-only attributes",
                                  WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                  r.left + 20,
                                  r.top + 20,
                                  scale(owner, 760),
                                  scale(owner, 480),
                                  owner,
                                  nullptr,
                                  instance,
                                  &s);
    sc::require(window != nullptr, "Cannot open the batch progress window");
    EnableWindow(owner, FALSE);
    ShowWindow(window, SW_SHOW);
    SetForegroundWindow(window);
    SetFocus(s.close);
    MSG message{};
    while (IsWindow(window)) {
        int result = GetMessageW(&message, nullptr, 0, 0);
        if (result <= 0) {
            if (s.plan && !s.approved)
                s.plan->cancel();
            s.batch.cancel();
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
    return counts(s);
}
inline std::wstring
show(HWND owner, std::vector<std::wstring> paths, bool readOnly, const std::wstring& scope) {
    State s(std::move(paths), readOnly, scope);
    return run(owner, s);
}
inline std::wstring showFolder(
    HWND owner, bool readOnly, const std::wstring& scope, bool recursive, sccontent::Kind kind) {
    State s(readOnly, scope, recursive, kind);
    return run(owner, s);
}
} // namespace scattrui
