/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include "main_state.hpp"
#include "file_organization_windows.hpp"
#include <shlobj.h>

namespace scextract {
struct Result {
    size_t saved = 0, skipped = 0, failed = 0, renamed = 0;
    std::wstring details;
    void note(const std::wstring& name, const std::wstring& reason) {
        if (details.size() < 4096)
            details += name.substr(0, 180) + L" — " + reason + L"\r\n";
    }
};
inline std::wstring leaf(const std::wstring& entry, sccontent::Kind kind) {
    auto name = scfiles::basename(entry);
    sc::require(sccontent::folderName(name) &&
                    scui::extension(name, sccontent::wideExtension(kind)),
                "Unsafe, long or mismatched filename");
    auto base = name.substr(0, name.find(L'.'));
    while (!base.empty() && base.back() == L' ')
        base.pop_back();
    for (auto& c : base)
        if (c == L'¹' || c == L'²' || c == L'³')
            c = L'1';
    sc::require(sccontent::folderName(base) && _wcsicmp(base.c_str(), L"CONIN$") &&
                    _wcsicmp(base.c_str(), L"CONOUT$"),
                "Reserved Windows filename");
    return name;
}
// Keep the source handle open and the destination parents pinned for the whole batch.
// Flatten archive paths. Only a validated filename ever reaches the destination.
template <class Progress>
Result run(app::FarReader& reader,
           const std::vector<size_t>& entries,
           sccontent::Kind kind,
           const std::wstring& destination,
           bool rename,
           Progress progress) {
    auto folder = scorganizewin::folderPath(destination);
    scfiles::DirectoryGuard guard(folder);
    Result result;
    std::map<std::wstring, unsigned> suffix;
    for (size_t i = 0; i < entries.size(); ++i) {
        auto index = entries[i];
        auto entry = scui::wide(reader.entries.at(index).name, 1252);
        if (!progress(i, entry))
            break;
        try {
            auto name = leaf(entry, kind);
            auto path = scorganizewin::join(folder, name);
            bool collision = !scfiles::missing(path);
            if (collision && !rename) {
                ++result.skipped;
                result.note(entry, L"Skipped (name in use)");
                continue;
            }
            if (collision) {
                auto dot = name.rfind(L'.');
                auto& next = suffix[name];
                do {
                    sc::require(++next <= 10000, "Too many matching names");
                    auto alternative = name.substr(0, dot) + L" (" + std::to_wstring(next + 1) +
                                       L")" + name.substr(dot);
                    path = scorganizewin::join(folder, alternative);
                } while (!scfiles::missing(path));
            }
            auto bytes = reader.entry(index);
            scwrite::parse(bytes);
            scbackup::writeChecked(path, bytes);
            ++result.saved;
            if (collision) {
                ++result.renamed;
                result.note(entry, scfiles::basename(path));
            }
        } catch (const std::exception& e) {
            ++result.failed;
            result.note(entry, scui::wide(e.what()));
        }
    }
    return result;
}
inline void batch(app::State* s, const std::vector<int>& ids) {
    std::vector<size_t> entries;
    for (int id : ids)
        entries.push_back(size_t(s->items.at(size_t(id)).archiveIndex));
    auto folder = scui::chooseFolder(s->hwnd, L"Extract selected entries into one folder");
    if (folder.empty())
        return;
    auto question =
        L"Extract " + std::to_wstring(ids.size()) + L" files into:\n" + folder +
        L"\n\nAutomatically rename duplicate or existing names?\nYes — keep both copies.\nNo — "
        L"skip matching names.\n\nExisting files will never be overwritten.";
    int answer = MessageBoxW(s->hwnd,
                             question.c_str(),
                             L"Extract selected files",
                             MB_YESNOCANCEL | MB_DEFBUTTON2 | MB_ICONQUESTION);
    if (answer != IDYES && answer != IDNO)
        return;
    Result result;
    {
        scfiles::ComPtr<IProgressDialog> dialog;
        sc::require(SUCCEEDED(CoCreateInstance(CLSID_ProgressDialog,
                                               nullptr,
                                               CLSCTX_INPROC_SERVER,
                                               IID_IProgressDialog,
                                               reinterpret_cast<void**>(dialog.put()))),
                    "Cannot create extraction progress window");
        dialog->SetTitle(L"Extract selected files");
        sc::require(SUCCEEDED(dialog->StartProgressDialog(
                        s->hwnd, nullptr, PROGDLG_MODAL | PROGDLG_NOTIME, nullptr)),
                    "Cannot show extraction progress");
        struct Stop {
            IProgressDialog* p;
            ~Stop() {
                p->StopProgressDialog();
            }
        } stop{dialog.get()};
        result = run(*s->archive,
                     entries,
                     s->kind,
                     folder,
                     answer == IDYES,
                     [&](size_t i, const std::wstring& name) {
                         dialog->SetLine(1, name.c_str(), TRUE, nullptr);
                         dialog->SetProgress64(i, entries.size());
                         return !dialog->HasUserCancelled();
                     });
    }
    size_t left = ids.size() - result.saved - result.skipped - result.failed;
    auto summary = std::to_wstring(result.saved) + L" extracted (" +
                   std::to_wstring(result.renamed) + L" renamed), " +
                   std::to_wstring(result.skipped) + L" skipped, " +
                   std::to_wstring(result.failed) + L" failed, " + std::to_wstring(left) +
                   L" not processed.\n" + folder;
    TASKDIALOGCONFIG config{};
    config.cbSize = sizeof(config);
    config.hwndParent = s->hwnd;
    config.pszWindowTitle = L"FAR extraction";
    config.pszMainInstruction = left ? L"Extraction stopped" : L"Extraction complete";
    config.pszContent = summary.c_str();
    config.pszExpandedInformation = result.details.empty() ? nullptr : result.details.c_str();
    config.pszExpandedControlText = L"Hide details";
    config.pszCollapsedControlText = L"Show details (first changes and errors)";
    config.dwCommonButtons = TDCBF_CLOSE_BUTTON;
    TASKDIALOG_BUTTON open{101, L"Open destination folder"};
    config.cButtons = 1;
    config.pButtons = &open;
    config.nDefaultButton = IDCLOSE;
    int selected = 0;
    if (FAILED(TaskDialogIndirect(&config, &selected, nullptr, nullptr)))
        MessageBoxW(s->hwnd, summary.c_str(), config.pszWindowTitle, MB_OK);
    if (selected == 101)
        ShellExecuteW(s->hwnd, L"explore", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}
} // namespace scextract
