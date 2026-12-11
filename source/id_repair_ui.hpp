/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include <tuple>
#include "id_repair_windows.hpp"
#include "object_viewer.hpp"
#include "previews.hpp"
#include "report_export_windows.hpp"
#include "backup_manager.hpp"
#include "help_about.hpp"
namespace scidrepairui {
using namespace scui;
enum {
    Groups = 8501,
    Left,
    Right,
    ViewLeft,
    ViewRight,
    NewLeft,
    NewRight,
    RecycleLeft,
    RecycleRight,
    Reviewed,
    Leave,
    Suggest,
    Clear,
    Review,
    Export,
    ReadOnly,
    Acknowledge,
    Backups,
    Undo,
    Stop,
    Help,
    Apply,
    Close
};
enum class Work { None, Checking, Suggesting, CheckingApply, Applying, Undoing };
struct Pane {
    HWND choice = nullptr, canvas = nullptr, details = nullptr, view = nullptr, viewer = nullptr;
    Preview image;
    sc::Bytes bytes;
    size_t row = SIZE_MAX;
    int primary = -1;
    bool repairAllowed = false, removalAllowed = false;
};
struct State {
    HWND hwnd = nullptr, groups = nullptr, note = nullptr;
    HWND controls[sclayout::IdRepairCount]{};
    Pane panes[2];
    const scids::Inventory& scan;
    scidrepair::Plan plan;
    scidrepair::ReferenceIndex references, applyReferences;
    scidrepairwin::Infos infos, applyInfos;
    std::unique_ptr<scidrepairwin::Audit> audit;
    std::unique_ptr<scidwin::Reader> suggestionReader;
    std::vector<size_t> groupIndexes, rows, suggestions;
    size_t group = SIZE_MAX, suggestionIndex = 0;
    std::vector<scidrepair::Job> jobs;
    std::vector<scidrepairwin::Saved> history;
    std::vector<size_t> undoIndexes;
    size_t jobIndex = 0, done = 0;
    std::map<size_t, std::string> blocked;
    std::wstring vault, activity;
    std::string log;
    uint32_t initial = 0;
    Work work = Work::None;
    bool loading = false, action = false, processing = false, stopRequested = false, stale = false,
         changed = false, rescan = false, applyReadOnly = false;
    explicit State(const scids::Inventory& value) : scan(value), plan(value) {
    }
};
inline void layout(State* s) {
    auto size = client(s->hwnd);
    auto r = sclayout::repair(size.cx, size.cy);
    for (size_t i = 0; i < r.size(); i++) {
        auto rect = r[i];
        if (i == sclayout::RepairLeftChoice || i == sclayout::RepairRightChoice)
            rect.h = 300;
        place(s->controls[i], rect);
    }
}
inline uint32_t currentGUID(const State* s) {
    return s->group < s->groupIndexes.size() ? s->scan.groups[s->groupIndexes[s->group]].guid : 0;
}
inline void notice(State* s, const std::wstring& message = {}) {
    if (!message.empty())
        s->activity = message;
    auto text = s->activity + L"\r\nQueued: " + std::to_wstring(s->plan.changes.size()) +
                L" ID changes, " + std::to_wstring(s->plan.removals.size()) +
                L" whole-file removals; reviewed choices: " + std::to_wstring(s->plan.reviewed()) +
                L". " + std::to_wstring(s->blocked.size()) + L" entries need further review.";
    SetWindowTextW(s->note, text.c_str());
}
inline void enable(State* s) {
    bool idle = s->work == Work::None, ready = idle && !s->stale && s->references.complete,
         selected = s->panes[0].row != SIZE_MAX && s->panes[1].row != SIZE_MAX &&
                    s->panes[0].row != s->panes[1].row;
    for (int id : {Groups, Left, Right})
        EnableWindow(GetDlgItem(s->hwnd, id), idle);
    for (int id : {NewLeft, NewRight, Reviewed, Leave, Clear})
        EnableWindow(GetDlgItem(s->hwnd, id), ready);
    EnableWindow(GetDlgItem(s->hwnd, NewLeft), ready && selected && s->panes[0].repairAllowed);
    EnableWindow(GetDlgItem(s->hwnd, NewRight), ready && selected && s->panes[1].repairAllowed);
    bool different =
        selected && s->scan.rows[s->panes[0].row].file != s->scan.rows[s->panes[1].row].file;
    EnableWindow(GetDlgItem(s->hwnd, RecycleLeft),
                 ready && different && s->panes[0].removalAllowed);
    EnableWindow(GetDlgItem(s->hwnd, RecycleRight),
                 ready && different && s->panes[1].removalAllowed);
    EnableWindow(GetDlgItem(s->hwnd, Suggest), idle && !s->stale);
    EnableWindow(GetDlgItem(s->hwnd, Review), idle);
    EnableWindow(GetDlgItem(s->hwnd, Export), idle);
    EnableWindow(GetDlgItem(s->hwnd, ReadOnly), idle && !s->stale);
    EnableWindow(GetDlgItem(s->hwnd, Acknowledge), idle && !s->stale);
    EnableWindow(GetDlgItem(s->hwnd, Apply),
                 ready && s->plan.reviewed() > 0 &&
                     SendMessageW(GetDlgItem(s->hwnd, Acknowledge), BM_GETCHECK, 0, 0) ==
                         BST_CHECKED);
    bool undo = false;
    for (const auto& r : s->history)
        if (r.committed && !r.undone && r.pin)
            undo = true;
    EnableWindow(GetDlgItem(s->hwnd, Undo), idle && undo);
    EnableWindow(GetDlgItem(s->hwnd, Backups), idle);
    EnableWindow(GetDlgItem(s->hwnd, Stop), !idle);
    for (auto& p : s->panes)
        EnableWindow(p.view, p.primary >= 0 && !p.bytes.empty());
    SetWindowTextW(GetDlgItem(s->hwnd, Suggest),
                   s->references.complete ? L"Suggest all repairs…" : L"Check references…");
}
inline void refreshGroups(State* s) {
    std::map<uint32_t, std::pair<size_t, size_t>> counts;
    for (const auto& c : s->plan.changes) {
        auto& count = counts[s->scan.rows[c.first].definition.guid];
        count.first++;
        count.second += c.second.reviewed;
    }
    for (const auto& r : s->plan.removals) {
        auto& count = counts[r.second.group];
        count.first++;
        count.second += r.second.reviewed;
    }
    bool before = s->loading;
    s->loading = true;
    SendMessageW(s->groups, LB_RESETCONTENT, 0, 0);
    for (size_t g : s->groupIndexes) {
        const auto& group = s->scan.groups[g];
        auto count = counts.find(group.guid);
        size_t pending = count == counts.end() ? 0 : count->second.first;
        size_t reviewed = count == counts.end() ? 0 : count->second.second;
        std::wstring prefix = s->plan.leave.count(group.guid) ? L"[Leave] "
                              : pending ? (pending == reviewed ? L"[Reviewed] " : L"[Draft] ")
                                        : L"";
        auto label = prefix + wide(scids::hex(group.guid)) + L"  (" +
                     std::to_wstring(group.rows.size()) + L")";
        SendMessageW(s->groups, LB_ADDSTRING, 0, (LPARAM)label.c_str());
    }
    if (s->group < s->groupIndexes.size())
        SendMessageW(s->groups, LB_SETCURSEL, s->group, 0);
    s->loading = before;
}
inline void loadPane(State* s, int which) {
    auto& p = s->panes[which];
    p.bytes.clear();
    p.primary = -1;
    p.row = SIZE_MAX;
    p.repairAllowed = p.removalAllowed = false;
    p.image.bmp.clear();
    p.image.message = L"Select an entry";
    int choice = int(SendMessageW(p.choice, CB_GETCURSEL, 0, 0));
    if (choice < 0 || size_t(choice) >= s->rows.size()) {
        SetWindowTextW(p.details, L"");
        InvalidateRect(p.canvas, nullptr, TRUE);
        enable(s);
        return;
    }
    p.row = s->rows[size_t(choice)];
    const auto& r = s->scan.rows[p.row];
    const auto& d = r.definition;
    const auto& file = s->scan.files[r.file];
    std::wstring info = wide(d.name) + L"\r\n" + wide(file.path) + L"\r\nGUID: " +
                        wide(scids::hex(d.guid)) + L"  OBJD: " + std::to_wstring(d.resource) +
                        L"\r\nPart label: " + wide(d.label) + L"\r\nMaster: " +
                        std::to_wstring(d.master) + L"  Sub-index: " + std::to_wstring(d.subIndex);
    auto queued = s->plan.changes.find(p.row);
    if (queued != s->plan.changes.end())
        info += L"\r\nProposed ID: " + wide(scids::hex(queued->second.next)) +
                (queued->second.reviewed ? L" (reviewed)" : L" (draft)");
    if (s->plan.removals.count(r.file))
        info += L"\r\nWHOLE IFF queued for the Recycle Bin.";
    info += L"\r\nFile size: " + std::to_wstring(file.bytes) + L" bytes";
    if (s->group < s->groupIndexes.size())
        info += L"\r\nFinding: " +
                wide(scids::label(s->scan.groups[s->groupIndexes[s->group]].finding));
    try {
        p.bytes =
            scidrepairwin::load(s->scan, r.file, s->references.complete ? &s->infos : nullptr);
        p.primary = d.primary;
        p.removalAllowed = !scidrepair::savedLot(p.bytes);
        if (s->references.complete && !s->stale) {
            auto assessment = scidrepair::assess(s->scan, p.row, p.bytes, s->references);
            p.repairAllowed = assessment.allowed;
            info += L"\r\n" + wide(assessment.reason);
            auto attrs = s->infos.find(file.path);
            if (attrs != s->infos.end()) {
                info += (attrs->second.identity.dwFileAttributes & FILE_ATTRIBUTE_READONLY)
                            ? L"\r\nRead-only: yes"
                            : L"\r\nRead-only: no";
                auto stamp = attrs->second.identity.ftLastWriteTime;
                info += L"\r\nModified: " +
                        scbackupui::dateText((uint64_t(stamp.dwHighDateTime) << 32) |
                                             stamp.dwLowDateTime);
            }
        }
        if (p.primary < 0)
            throw std::runtime_error("No unambiguous primary object for preview");
        sccatalog::Document doc(p.bytes);
        info += L"\r\nPrice: §" + std::to_wstring(doc.value(uint16_t(p.primary), sccatalog::Price));
        p.image.bmp = sc::nativeBitmap(scpreview::image(doc, uint16_t(p.primary)));
        p.image.message.clear();
    } catch (const std::exception& e) {
        p.image.message = L"Thumbnail unavailable";
        info += L"\r\n" + wide(scidwin::failure(e));
    }
    SetWindowTextW(p.details, info.c_str());
    InvalidateRect(p.canvas, nullptr, TRUE);
    enable(s);
}
inline void selectedGroup(State* s) {
    if (s->loading)
        return;
    int selected = int(SendMessageW(s->groups, LB_GETCURSEL, 0, 0));
    if (selected < 0 || size_t(selected) >= s->groupIndexes.size())
        return;
    s->group = size_t(selected);
    s->rows = s->scan.groups[s->groupIndexes[s->group]].rows;
    std::sort(s->rows.begin(), s->rows.end(), [&](size_t a, size_t b) {
        const auto &x = s->scan.rows[a], &y = s->scan.rows[b];
        return std::make_pair(s->scan.files[x.file].path, x.definition.resource) <
               std::make_pair(s->scan.files[y.file].path, y.definition.resource);
    });
    s->loading = true;
    for (int which = 0; which < 2; which++) {
        auto& p = s->panes[which];
        SendMessageW(p.choice, CB_RESETCONTENT, 0, 0);
        for (size_t row : s->rows) {
            const auto& r = s->scan.rows[row];
            auto text = wide(r.definition.name) + L" [OBJD " +
                        std::to_wstring(r.definition.resource) + L"] — " +
                        wide(s->scan.files[r.file].relative);
            SendMessageW(p.choice, CB_ADDSTRING, 0, (LPARAM)text.c_str());
        }
        SendMessageW(p.choice, CB_SETCURSEL, std::min(size_t(which), s->rows.size() - 1), 0);
    }
    s->loading = false;
    loadPane(s, 0);
    loadPane(s, 1);
}
inline void planChanged(State* s) {
    SendMessageW(GetDlgItem(s->hwnd, Acknowledge), BM_SETCHECK, BST_UNCHECKED, 0);
    refreshGroups(s);
    loadPane(s, 0);
    loadPane(s, 1);
    notice(s);
    enable(s);
}
struct ReviewState {
    std::wstring text, title, accept;
    HWND hwnd = nullptr;
    bool accepted = false;
};
inline LRESULT CALLBACK reviewProcedure(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto s = (ReviewState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (msg == WM_NCCREATE) {
        s = (ReviewState*)((CREATESTRUCTW*)lp)->lpCreateParams;
        s->hwnd = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)s);
    }
    if (!s)
        return DefWindowProcW(hwnd, msg, wp, lp);
    if (msg == WM_CREATE) {
        auto body = control(hwnd,
                            L"EDIT",
                            L"",
                            1,
                            WS_TABSTOP | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
                            WS_EX_CLIENTEDGE);
        limit(body, 20 * 1024 * 1024);
        SetWindowTextW(body, s->text.c_str());
        if (!s->accept.empty())
            button(hwnd, s->accept.c_str(), 2);
        button(hwnd, L"Close / cancel", 3);
        return 0;
    }
    if (msg == WM_SIZE) {
        auto size = client(hwnd);
        place(GetDlgItem(hwnd, 1), 12, 12, size.cx - 24, size.cy - 64);
        if (GetDlgItem(hwnd, 2))
            place(GetDlgItem(hwnd, 2), 12, size.cy - 40, 300, 28);
        place(GetDlgItem(hwnd, 3), size.cx - 144, size.cy - 40, 132, 28);
        return 0;
    }
    if (msg == WM_COMMAND && (LOWORD(wp) == 2 || LOWORD(wp) == 3 || LOWORD(wp) == IDCANCEL)) {
        s->accepted = LOWORD(wp) == 2;
        DestroyWindow(hwnd);
        return 0;
    }
    if (msg == WM_CLOSE) {
        DestroyWindow(hwnd);
        return 0;
    }
    if (msg == WM_GETMINMAXINFO) {
        ((MINMAXINFO*)lp)->ptMinTrackSize = {scale(hwnd, 680), scale(hwnd, 420)};
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
inline bool
review(HWND owner, const wchar_t* title, const std::string& body, const wchar_t* accept = L"") {
    ReviewState s;
    s.text = wide(body);
    s.title = title;
    s.accept = accept;
    WNDCLASSEXW cls{};
    cls.cbSize = sizeof(cls);
    cls.lpfnWndProc = scui::dpiWindowProcedure<reviewProcedure>;
    cls.hInstance = instance;
    cls.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    cls.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    cls.lpszClassName = L"CuratorRepairReview112";
    sc::require(RegisterClassExW(&cls) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS,
                "Cannot create the repair review window");
    auto r = windowPlacement(owner, 940, 680);
    HWND window = CreateWindowExW(WS_EX_CONTROLPARENT,
                                  cls.lpszClassName,
                                  title,
                                  WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                  r.left,
                                  r.top,
                                  r.right - r.left,
                                  r.bottom - r.top,
                                  owner,
                                  nullptr,
                                  instance,
                                  &s);
    sc::require(window != nullptr, "Cannot open repair review");
    EnableWindow(owner, FALSE);
    ShowWindow(window, SW_SHOW);
    SetFocus(GetDlgItem(window, 1));
    MSG message{};
    while (IsWindow(window)) {
        int result = GetMessageW(&message, nullptr, 0, 0);
        if (result <= 0) {
            DestroyWindow(window);
            if (!result)
                PostQuitMessage(int(message.wParam));
            break;
        }
        if (sccuratorassist::route(message))
            continue;
        bool local = message.hwnd == window || IsChild(window, message.hwnd);
        if (local && IsDialogMessageW(window, &message))
            continue;
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    if (IsWindow(owner)) {
        EnableWindow(owner, TRUE);
        SetForegroundWindow(owner);
    }
    return s.accepted;
}
inline std::string report(const State* s) {
    std::string body = scidrepair::describe(s->plan);
    if (!s->blocked.empty())
        body += "\r\nEntries needing further review:\r\n";
    for (const auto& b : s->blocked) {
        const auto& r = s->scan.rows[b.first];
        body += s->scan.files[r.file].path + " [OBJD " + std::to_string(r.definition.resource) +
                "]\r\n" + b.second + "\r\n\r\n";
        sc::require(body.size() <= 16 * 1024 * 1024, "Review report exceeds the display limit");
    }
    if (!s->log.empty())
        body += "\r\nOperation results:\r\n" + s->log;
    for (const auto& saved : s->history)
        body += "\r\nRecovery: " + narrow(saved.path) + "\r\nBackup: " + narrow(saved.backup) +
                "\r\nStatus: " +
                (saved.undone      ? "restored"
                 : saved.committed ? "committed"
                 : saved.uncertain ? "uncertain; inspect before retrying"
                                   : "source not confirmed changed") +
                "\r\n";
    sc::require(body.size() <= 16 * 1024 * 1024, "Review report exceeds the display limit");
    return body;
}
inline void beginAudit(State* s, bool applying) {
    s->audit = std::make_unique<scidrepairwin::Audit>(
        s->scan, applying ? &s->infos : nullptr, applying ? &s->plan : nullptr);
    s->work = applying ? Work::CheckingApply : Work::Checking;
    s->stopRequested = false;
    notice(s,
           applying ? L"Rechecking the complete scanned scope before writing…"
                    : L"Checking references and source files… Comparison does not save anything.");
    enable(s);
}
inline void suggestAll(State* s) {
    sc::require(s->references.complete && !s->stale, "Complete the reference check first");
    s->suggestions.clear();
    s->suggestionReader.reset();
    s->suggestionIndex = 0;
    auto touched = s->plan.touchedGroups();
    for (size_t g : s->groupIndexes) {
        const auto& group = s->scan.groups[g];
        if (touched.count(group.guid))
            continue;
        auto rows = group.rows;
        rows.erase(std::remove_if(rows.begin(),
                                  rows.end(),
                                  [&](size_t row) {
                                      return s->plan.removals.count(s->scan.rows[row].file) != 0;
                                  }),
                   rows.end());
        std::sort(rows.begin(), rows.end(), [&](size_t a, size_t b) {
            const auto &x = s->scan.rows[a], &y = s->scan.rows[b];
            return std::tie(s->scan.files[x.file].path, x.definition.resource) <
                   std::tie(s->scan.files[y.file].path, y.definition.resource);
        });
        for (size_t i = 1; i < rows.size(); i++)
            s->suggestions.push_back(rows[i]);
    }
    s->work = Work::Suggesting;
    s->stopRequested = false;
    notice(
        s,
        L"Preparing draft suggestions. The first path/resource keeps its ID; review that choice.");
    enable(s);
}
inline void suggestStep(State* s) {
    size_t row = s->suggestions[s->suggestionIndex];
    const auto& file = s->scan.files[s->scan.rows[row].file];
    try {
        if (!s->suggestionReader) {
            s->suggestionReader = std::make_unique<scidwin::Reader>(wide(file.path));
            const auto info = s->infos.find(file.path);
            sc::require(
                info != s->infos.end() &&
                    scidrepairwin::same(info->second.identity, s->suggestionReader->information()),
                "The file's identity or attributes changed; rescan before repairing");
        }
        auto& reader = *s->suggestionReader;
        reader.step();
        if (reader.active())
            return;
        sc::require(reader.finish() == file.sha256,
                    "The file changed after scanning. Rescan before repairing.");
        auto assessment = scidrepair::assess(s->scan, row, reader.bytes, s->references);
        if (!assessment.allowed)
            s->blocked[row] = assessment.reason;
        else {
            auto next = scidrepair::allocate(s->references, s->plan, scidrepairwin::random);
            s->plan.change(row, next, assessment, false);
            s->blocked.erase(row);
        }
    } catch (const std::exception& e) {
        s->blocked[row] = scidwin::failure(e);
    }
    s->suggestionReader.reset();
    s->suggestionIndex++;
}
inline void queueChange(State* s, int which, bool reviewed = true) {
    auto& pane = s->panes[which];
    sc::require(pane.row < s->scan.rows.size(), "Choose an entry to change");
    const auto& row = s->scan.rows[pane.row];
    auto bytes = scidrepairwin::load(s->scan, row.file, &s->infos);
    auto assessment = scidrepair::assess(s->scan, pane.row, bytes, s->references);
    sc::require(assessment.allowed, assessment.reason.c_str());
    auto next = scidrepair::allocate(s->references, s->plan, scidrepairwin::random);
    s->plan.change(pane.row, next, assessment, reviewed);
    s->blocked.erase(pane.row);
    notice(s, L"Queued a new ID. The IFF will be saved only after Apply reviewed repairs.");
    planChanged(s);
}
inline void stopWork(State* s) {
    s->stopRequested = true;
    if (s->audit)
        s->audit->cancel();
    if (s->work == Work::Applying || s->work == Work::Undoing)
        notice(s, L"Stopping after the current file; completed operations remain applied.");
    else {
        s->audit.reset();
        s->suggestionReader.reset();
        s->work = Work::None;
        notice(s, L"Stopped. Completed draft choices remain; no new IFF changes were applied.");
        refreshGroups(s);
        enable(s);
    }
}
inline void finishWork(State* s, const std::wstring& message) {
    s->suggestionReader.reset();
    s->work = Work::None;
    s->processing = false;
    s->stopRequested = false;
    notice(s, message);
    refreshGroups(s);
    enable(s);
}
inline void tick(State* s) {
    if (s->processing || s->action || s->work == Work::None)
        return;
    s->processing = true;
    try {
        if (s->work == Work::Checking || s->work == Work::CheckingApply) {
            s->audit->step();
            notice(s,
                   L"Checking references: " + std::to_wstring(s->audit->checked) + L" / " +
                       std::to_wstring(s->scan.files.size()) + L" IFFs.");
            if (!s->audit->active()) {
                if (!s->audit->index.complete) {
                    std::string why = s->audit->errors.empty() ? "Reference check did not finish"
                                                               : s->audit->errors.front();
                    s->rescan = true;
                    s->stale = true;
                    throw std::runtime_error(why);
                }
                if (s->work == Work::Checking) {
                    s->references = std::move(s->audit->index);
                    s->infos = std::move(s->audit->infos);
                    s->audit.reset();
                    s->work = Work::None;
                    loadPane(s, 0);
                    loadPane(s, 1);
                    notice(s,
                           L"Reference check finished. Compare entries and queue your choices; no "
                           L"files changed.");
                    enable(s);
                } else {
                    s->applyReferences = std::move(s->audit->index);
                    s->applyInfos = std::move(s->audit->infos);
                    s->audit.reset();
                    s->jobs = scidrepair::jobs(s->plan);
                    sc::require(!s->jobs.empty(), "No reviewed choices remain");
                    bool allow = s->applyReadOnly;
                    for (const auto& c : s->plan.changes)
                        if (c.second.reviewed)
                            sc::require(!s->applyReferences.used.count(c.second.next),
                                        "A proposed ID is now used by a definition or reference. "
                                        "Clear the plan and generate another ID.");
                    for (const auto& job : s->jobs) {
                        const auto& file = s->scan.files[job.file];
                        auto found = s->applyInfos.find(file.path);
                        sc::require(found != s->applyInfos.end(),
                                    "A repair source is missing from the final check");
                        sc::require(allow || !(found->second.identity.dwFileAttributes &
                                               FILE_ATTRIBUTE_READONLY),
                                    "A reviewed IFF is read-only. Allow read-only repairs or clear "
                                    "the attribute first.");
                    }
                    if (s->vault.empty())
                        s->vault = scbackup::root();
                    else
                        sc::require(scbackup::directory(s->vault),
                                    "The test backup vault is unavailable");
                    s->jobIndex = s->done = 0;
                    s->work = Work::Applying;
                    notice(s,
                           L"Applying reviewed choices with external backups. Stop pauses before "
                           L"the next file.");
                    enable(s);
                }
            }
        } else if (s->work == Work::Suggesting) {
            if (s->stopRequested || s->suggestionIndex >= s->suggestions.size() ||
                s->plan.changes.size() + s->plan.removals.size() >= scidrepair::Plan::maxActions) {
                bool limited = s->suggestionIndex < s->suggestions.size() &&
                               s->plan.changes.size() + s->plan.removals.size() >=
                                   scidrepair::Plan::maxActions;
                refreshGroups(s);
                SendMessageW(GetDlgItem(s->hwnd, Acknowledge), BM_SETCHECK, BST_UNCHECKED, 0);
                s->work = Work::None;
                loadPane(s, 0);
                loadPane(s, 1);
                finishWork(s,
                           limited ? L"Plan limit reached. Review/apply a smaller batch, then "
                                     L"rescan remaining groups."
                                   : L"Draft suggestions prepared. Review keep/change choices "
                                     L"before marking them reviewed.");
            } else {
                auto start = GetTickCount64();
                for (unsigned i = 0; i < 32 && GetTickCount64() - start < 8 && !s->stopRequested &&
                                     s->suggestionIndex < s->suggestions.size() &&
                                     s->plan.changes.size() + s->plan.removals.size() <
                                         scidrepair::Plan::maxActions;
                     i++)
                    suggestStep(s);
                notice(s,
                       L"Preparing suggestions: " + std::to_wstring(s->suggestionIndex) + L" / " +
                           std::to_wstring(s->suggestions.size()) + L" entries. No files changed.");
            }
        } else if (s->work == Work::Applying) {
            if (s->stopRequested || s->jobIndex >= s->jobs.size()) {
                finishWork(s,
                           L"Batch finished/stopped: " + std::to_wstring(s->done) +
                               L" files changed. Undo is available here; close to rescan.");
            } else {
                const auto& job = s->jobs[s->jobIndex++];
                auto path = s->scan.files[job.file].path;
                scidrepairwin::commit(s->scan,
                                      job,
                                      s->applyReferences,
                                      s->applyInfos,
                                      s->vault,
                                      s->hwnd,
                                      s->applyReadOnly,
                                      s->history);
                s->done++;
                s->changed = s->stale = s->rescan = true;
                s->log += (job.recycle ? "RECYCLED: " : "REPAIRED: ") + path +
                          "\r\nBackup: " + narrow(s->history.back().backup) + "\r\n";
                notice(s,
                       L"Changed " + std::to_wstring(s->done) + L" / " +
                           std::to_wstring(s->jobs.size()) +
                           L" files. Backups stay protected for session undo.");
            }
        } else if (s->work == Work::Undoing) {
            if (s->stopRequested || s->jobIndex >= s->undoIndexes.size())
                finishWork(s,
                           L"Undo finished/stopped: " + std::to_wstring(s->done) +
                               L" original files restored. Close to rescan.");
            else {
                auto& saved = s->history[s->undoIndexes[s->jobIndex++]];
                scidrepairwin::undo(saved, s->vault);
                s->done++;
                s->changed = s->stale = s->rescan = true;
                s->log += "RESTORED: " + narrow(saved.path) + "\r\n";
                notice(s,
                       L"Restored " + std::to_wstring(s->done) + L" / " +
                           std::to_wstring(s->undoIndexes.size()) + L" originals.");
            }
        }
    } catch (const std::exception& e) {
        if (s->work == Work::Applying || s->work == Work::Undoing) {
            for (const auto& r : s->history)
                if (r.committed || r.uncertain)
                    s->changed = s->stale = s->rescan = true;
        }
        s->log += "STOPPED: " + scidwin::failure(e) + "\r\n";
        s->audit.reset();
        finishWork(s, wide(scidwin::failure(e)));
        error(s->hwnd, e);
    }
    s->processing = false;
}
inline void command(State* s, int id) {
    if (id == Help) {
        sccuratorassist::show(s->hwnd, false, "idrepair");
        return;
    }
    if (id == ViewLeft || id == ViewRight) {
        auto& pane = s->panes[id == ViewRight ? 1 : 0];
        sc::require(pane.primary >= 0 && !pane.bytes.empty(),
                    "This entry has no supported viewer snapshot");
        pane.viewer = scviewer::showSnapshot(s->hwnd,
                                             instance,
                                             pane.bytes,
                                             wide(s->scan.rows[pane.row].definition.name),
                                             uint16_t(pane.primary),
                                             pane.viewer);
        return;
    }
    if (id == Stop) {
        stopWork(s);
        return;
    }
    if (id == Close || id == IDCANCEL) {
        if (s->work == Work::Applying || s->work == Work::Undoing) {
            stopWork(s);
            return;
        }
        if (s->audit)
            s->audit->cancel();
        DestroyWindow(s->hwnd);
        return;
    }
    if (s->work != Work::None)
        return;
    if (id == Backups) {
        for (auto& r : s->history)
            r.pin.reset();
        bool restored = scbackupui::show(s->hwnd, s->vault);
        if (restored)
            s->changed = s->stale = s->rescan = true;
        for (auto& r : s->history)
            if (r.committed && !r.undone)
                try {
                    auto pin = std::make_unique<scidrepairwin::Pin>(s->vault, r.path, r.backup);
                    if (scsha256::digest(pin->bytes()) == r.beforeHash)
                        r.pin = std::move(pin);
                } catch (const std::exception&) {
                }
        notice(s,
               restored ? L"Backup restored. Close to rescan before planning more changes."
                        : L"Backup manager closed. Session undo remains available where the "
                          L"original backups still exist.");
        enable(s);
        return;
    }
    if (id == Undo) {
        std::string body =
            "Restore original IFFs from this session's protected backups?\r\nFiles changed outside "
            "this batch will not be overwritten. Saved houses are not restored. Current repaired "
            "content is backed up before an ID repair is undone.\r\n\r\n";
        s->undoIndexes.clear();
        for (size_t i = s->history.size(); i > 0; i--) {
            const auto& r = s->history[i - 1];
            if (r.committed && !r.undone && r.pin) {
                s->undoIndexes.push_back(i - 1);
                body += narrow(r.path) + "\r\n";
            }
        }
        sc::require(!s->undoIndexes.empty(),
                    "No protected session undo remains. Use Manage backups.");
        if (!review(s->hwnd, L"Undo reviewed repairs", body, L"Restore listed originals") ||
            !IsWindow(s->hwnd))
            return;
        s->jobIndex = s->done = 0;
        s->stopRequested = false;
        s->work = Work::Undoing;
        enable(s);
        return;
    }
    if (id == Review) {
        bool canMark = !s->stale && !s->plan.changes.empty();
        if (review(s->hwnd,
                   L"Review ID repair plan",
                   report(s),
                   canMark ? L"Mark all listed choices reviewed" : L"") &&
            IsWindow(s->hwnd)) {
            s->plan.reviewAll();
            notice(s,
                   L"Listed choices marked reviewed. Check the acknowledgement before applying.");
            planChanged(s);
        }
        return;
    }
    if (id == Export) {
        auto body = report(s);
        if (scReport::save(s->hwnd, body, false) && IsWindow(s->hwnd))
            notice(s, L"Exported this plan and operation results. Export does not apply the plan.");
        return;
    }
    if (id == Acknowledge || id == ReadOnly) {
        enable(s);
        return;
    }
    sc::require(!s->stale,
                "Files changed in this session. Close the comparison window to rescan first.");
    if (id == Suggest) {
        if (!s->references.complete)
            beginAudit(s, false);
        else
            suggestAll(s);
        return;
    }
    sc::require(s->references.complete, "Finish the reference check first");
    if (id == NewLeft || id == NewRight) {
        queueChange(s, id == NewRight ? 1 : 0);
        return;
    }
    if (id == RecycleLeft || id == RecycleRight) {
        int target = id == RecycleRight ? 1 : 0;
        auto row = s->panes[target].row;
        sc::require(row < s->scan.rows.size(), "Choose an object file first");
        auto bytes = scidrepairwin::load(s->scan, s->scan.rows[row].file, &s->infos);
        sc::require(
            !scidrepair::savedLot(bytes),
            "This file contains saved-house data. The object repair workflow will not recycle it.");
        s->plan.remove(row, s->panes[1 - target].row);
        notice(
            s,
            L"Queued the entire selected IFF for recycling, including every object it contains.");
        planChanged(s);
        return;
    }
    if (id == Reviewed) {
        s->plan.reviewGroup(currentGUID(s));
        notice(s, L"The current group's queued choices are marked reviewed.");
        planChanged(s);
        return;
    }
    if (id == Leave) {
        s->plan.clearGroup(currentGUID(s), true);
        notice(s,
               L"This group will remain unchanged in this review. No persistent ignore rule was "
               L"created.");
        planChanged(s);
        return;
    }
    if (id == Clear) {
        s->plan.clear();
        s->blocked.clear();
        notice(s, L"Cleared all unapplied choices. No files changed.");
        planChanged(s);
        return;
    }
    if (id == Apply) {
        sc::require(SendMessageW(GetDlgItem(s->hwnd, Acknowledge), BM_GETCHECK, 0, 0) ==
                        BST_CHECKED,
                    "Review the plan and acknowledge its saved-house and scope limits first");
        auto jobs = scidrepair::jobs(s->plan);
        sc::require(!jobs.empty(), "Mark at least one choice reviewed");
        std::string body =
            "Apply these reviewed changes to " + std::to_string(jobs.size()) +
            " IFF files?\r\nClose The Sims first. Each original is backed up outside the game "
            "directory. Whole-file removals use the Recycle Bin. Stop ends the remaining work; "
            "completed files stay changed. Existing houses can reference old IDs and may need "
            "objects replaced. Only the scanned standalone-IFF scope was checked; FAR contents, "
            "omitted/out-of-scope files and computed references remain unverified.\r\n\r\n" +
            scidrepair::describe(s->plan, true);
        bool allowReadOnly =
            SendMessageW(GetDlgItem(s->hwnd, ReadOnly), BM_GETCHECK, 0, 0) == BST_CHECKED;
        body += "\r\nRead-only repairs allowed: " +
                std::string(allowReadOnly ? "yes; setting will be restored" : "no") + "\r\n";
        if (!review(s->hwnd, L"Confirm reviewed repairs", body, L"Apply these reviewed changes") ||
            !IsWindow(s->hwnd))
            return;
        s->applyReadOnly = allowReadOnly;
        beginAudit(s, true);
        return;
    }
}
inline void create(State* s) {
    auto hwnd = s->hwnd;
    auto& c = s->controls;
    c[sclayout::RepairNote] = s->note = label(hwnd, L"");
    c[sclayout::RepairGroupsLabel] = label(hwnd, L"All matching ID groups");
    c[sclayout::RepairGroups] = s->groups =
        control(hwnd,
                L"LISTBOX",
                L"",
                Groups,
                WS_TABSTOP | LBS_NOTIFY | WS_VSCROLL | WS_HSCROLL | LBS_NOINTEGRALHEIGHT,
                WS_EX_CLIENTEDGE);
    SendMessageW(s->groups, LB_SETHORIZONTALEXTENT, 340, 0);
    const int labels[] = {sclayout::RepairLeftLabel, sclayout::RepairRightLabel},
              choices[] = {sclayout::RepairLeftChoice, sclayout::RepairRightChoice},
              previews[] = {sclayout::RepairLeftPreview, sclayout::RepairRightPreview},
              views[] = {sclayout::RepairLeftView, sclayout::RepairRightView},
              details[] = {sclayout::RepairLeftDetails, sclayout::RepairRightDetails};
    for (int which = 0; which < 2; which++) {
        auto& p = s->panes[which];
        c[labels[which]] = label(hwnd, which ? L"RIGHT entry" : L"LEFT entry");
        c[choices[which]] = p.choice = control(hwnd,
                                               L"COMBOBOX",
                                               L"",
                                               which ? Right : Left,
                                               WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL);
        c[previews[which]] = p.canvas = preview(hwnd, 0, &p.image);
        c[views[which]] = p.view = button(hwnd,
                                          which ? L"View RIGHT object…" : L"View LEFT object…",
                                          which ? ViewRight : ViewLeft);
        c[details[which]] = p.details =
            control(hwnd,
                    L"EDIT",
                    L"",
                    0,
                    WS_TABSTOP | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
                    WS_EX_CLIENTEDGE);
        limit(p.details, 262144);
    }
    c[sclayout::RepairReviewed] = button(hwnd, L"Mark group reviewed", Reviewed);
    c[sclayout::RepairLeave] = button(hwnd, L"Leave unchanged", Leave);
    c[sclayout::RepairNewLeft] = button(hwnd, L"Keep both: new ID for LEFT", NewLeft);
    c[sclayout::RepairNewRight] = button(hwnd, L"Keep both: new ID for RIGHT", NewRight);
    c[sclayout::RepairRecycleLeft] = button(hwnd, L"Recycle entire LEFT file", RecycleLeft);
    c[sclayout::RepairRecycleRight] = button(hwnd, L"Recycle entire RIGHT file", RecycleRight);
    c[sclayout::RepairSuggest] = button(hwnd, L"Suggest all repairs…", Suggest);
    c[sclayout::RepairClear] = button(hwnd, L"Clear plan", Clear);
    c[sclayout::RepairReview] = button(hwnd, L"Review plan…", Review);
    c[sclayout::RepairExport] = button(hwnd, L"Export plan…", Export);
    c[sclayout::RepairReadOnly] =
        button(hwnd,
               L"Allow read-only files to be repaired (read-only setting restored afterward)",
               ReadOnly,
               BS_AUTOCHECKBOX);
    c[sclayout::RepairAcknowledge] =
        button(hwnd,
               L"I reviewed the choices and understand the intentional-replacement, saved-house "
               L"and scan limits.",
               Acknowledge,
               BS_AUTOCHECKBOX);
    c[sclayout::RepairBackups] = button(hwnd, L"Manage backups…", Backups);
    c[sclayout::RepairUndo] = button(hwnd, L"Undo this batch…", Undo);
    c[sclayout::RepairStop] = button(hwnd, L"Stop", Stop);
    c[sclayout::RepairHelp] = button(hwnd, L"Help", Help);
    c[sclayout::RepairApply] = button(hwnd, L"Apply reviewed repairs…", Apply);
    c[sclayout::RepairClose] = button(hwnd, L"Close", Close);
    layout(s);
    for (size_t i = 0; i < s->scan.groups.size(); i++)
        if (s->scan.groups[i].guid && s->scan.groups[i].rows.size() > 1) {
            if (s->scan.groups[i].guid == s->initial)
                s->group = s->groupIndexes.size();
            s->groupIndexes.push_back(i);
        }
    if (s->group == SIZE_MAX && !s->groupIndexes.empty())
        s->group = 0;
    refreshGroups(s);
    if (s->group < s->groupIndexes.size())
        selectedGroup(s);
    beginAudit(s, false);
    sc::require(SetTimer(hwnd, 1, 20, nullptr) != 0, "Cannot start the comparison work queue");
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
            create(s);
            return 0;
        }
        if (msg == WM_SIZE) {
            if (s->note)
                layout(s);
            return 0;
        }
        if (msg == WM_GETMINMAXINFO) {
            ((MINMAXINFO*)lp)->ptMinTrackSize = {scale(hwnd, 800), scale(hwnd, 600)};
            return 0;
        }
        if (msg == WM_TIMER) {
            tick(s);
            return 0;
        }
        if (msg == WM_HELP) {
            sccuratorassist::show(hwnd, false, "idrepair");
            return TRUE;
        }
        if (msg == WM_COMMAND) {
            int id = LOWORD(wp);
            if (s->loading)
                return 0;
            if (id == Groups) {
                if (HIWORD(wp) == LBN_SELCHANGE && s->work == Work::None)
                    selectedGroup(s);
                return 0;
            }
            if (id == Left || id == Right) {
                if (HIWORD(wp) == CBN_SELCHANGE && s->work == Work::None)
                    loadPane(s, id == Right ? 1 : 0);
                return 0;
            }
            if ((id < Groups || id > Close) && id != IDCANCEL)
                return 0;
            if (!s->action) {
                s->action = true;
                try {
                    command(s, id);
                } catch (...) {
                    s->action = false;
                    throw;
                }
                s->action = false;
            }
            return 0;
        }
        if (msg == WM_CLOSE) {
            command(s, Close);
            return 0;
        }
        if (msg == WM_DESTROY) {
            KillTimer(hwnd, 1);
            if (s->audit)
                s->audit->cancel();
            return 0;
        }
    } catch (const std::exception& e) {
        error(hwnd, e);
        if (msg == WM_CREATE)
            return -1;
        enable(s);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
inline bool show(HWND owner, const scids::Inventory& scan, uint32_t initial = 0) {
    sc::require(scan.finished && !scan.cancelled && !scan.limited,
                "Finish a complete scan before comparing repairs");
    State s(scan);
    s.initial = initial;
    WNDCLASSEXW cls{};
    cls.cbSize = sizeof(cls);
    cls.lpfnWndProc = scui::dpiWindowProcedure<procedure>;
    cls.hInstance = instance;
    cls.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    cls.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    cls.lpszClassName = L"CatalogCuratorIDRepair112";
    sc::require(RegisterClassExW(&cls) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS,
                "Cannot create the ID comparison window");
    auto r = windowPlacement(owner, 1120, 800);
    HWND window = CreateWindowExW(WS_EX_CONTROLPARENT,
                                  cls.lpszClassName,
                                  L"Compare and fix object-ID conflicts",
                                  WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                  r.left,
                                  r.top,
                                  r.right - r.left,
                                  r.bottom - r.top,
                                  owner,
                                  nullptr,
                                  instance,
                                  &s);
    sc::require(window != nullptr, "Cannot open ID comparison");
    EnableWindow(owner, FALSE);
    ShowWindow(window, SW_SHOW);
    SetForegroundWindow(window);
    SetFocus(s.groups);
    MSG message{};
    while (IsWindow(window)) {
        int result = GetMessageW(&message, nullptr, 0, 0);
        if (result <= 0) {
            DestroyWindow(window);
            if (!result)
                PostQuitMessage(int(message.wParam));
            break;
        }
        if (sccuratorassist::route(message))
            continue;
        bool local = message.hwnd == window || IsChild(window, message.hwnd);
        if (local && IsDialogMessageW(window, &message))
            continue;
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    for (auto& record : s.history)
        record.pin.reset();
    if (!s.vault.empty() && !s.history.empty())
        try {
            scbackup::Lock lock(s.vault);
            scbackup::cleanup(s.vault);
        } catch (const std::exception&) {
        }
    if (IsWindow(owner)) {
        EnableWindow(owner, TRUE);
        SetForegroundWindow(owner);
    }
    return s.changed || s.rescan;
}
} // namespace scidrepairui
