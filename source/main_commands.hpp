/* SPDX-License-Identifier: MPL-2.0
 * Explicit main-window user commands.
 * Routes reviewed operations to existing services; browsing alone does not call
 * content writers. The caller keeps State alive and guards nested commands.
 */
#pragma once
#include "main_browser.hpp"
#include "archive_extract.hpp"
#include "editor.hpp"
#include "batch_readonly.hpp"
#include "backup_manager.hpp"
#include "help_about.hpp"
#include "object_ids_ui.hpp"
#include "content_inventory_ui.hpp"
#include "content_search_ui.hpp"
#include "surface_editor.hpp"
#include "file_organization_windows.hpp"
#include "selected_files_ui.hpp"

namespace app {
inline void selectedBatch(State* s, scselectedui::Action action) {
    sc::require(!s->archive,
                "Selected-file batches require standalone files. Use Extract for archives.");
    std::vector<std::wstring> paths;
    for (int id : selectedItems(s))
        paths.push_back(s->items[size_t(id)].path);
    scselection::validatePaths(paths);
    std::wstring destination;
    if (action == scselectedui::Action::Move) {
        destination = chooseFolder(
            s->hwnd, L"Choose a folder for the selected files; filenames will be kept");
        if (destination.empty())
            return;
    }
    auto pinnedPath = s->selectedPath;
    auto pinnedHash = (s->doc || s->surface || !s->selectedBytes.empty())
                          ? scsha256::digest(s->selectedBytes)
                          : std::string();
    if (scselectedui::show(s->hwnd, std::move(paths), action, destination, pinnedPath, pinnedHash))
        refresh(s);
    else
        syncSelection(s);
}
inline void extract(State* s) {
    sc::require(s->archive && s->selected >= 0, "Select an archive entry first");
    auto ids = selectedItems(s);
    sc::require(!ids.empty(), "Select archive entries first");
    if (ids.size() > 1)
        return scextract::batch(s, ids);
    auto bytes = s->archive->entry(size_t(s->items.at(size_t(ids.front())).archiveIndex));
    scwrite::parse(bytes);
    auto name = scfiles::basename(s->items[size_t(ids.front())].name);
    const wchar_t* filter = s->kind == sccontent::Kind::Objects ? L"Sims object (*.iff)\0*.iff\0\0"
                            : s->kind == sccontent::Kind::Walls ? L"Sims wall (*.wll)\0*.wll\0\0"
                                                                : L"Sims floor (*.flr)\0*.flr\0\0";
    auto path = chooseFile(s->hwnd, true, filter, sccontent::wideExtension(s->kind) + 1, name);
    if (path.empty())
        return;
    path = scfiles::normalize(path);
    sc::require(extension(path, sccontent::wideExtension(s->kind)),
                "Keep the original content type when extracting");
    auto destination = scfiles::parentDirectory(path);
    {
        scfiles::DirectoryGuard folder(destination);
        sc::require(scfiles::missing(path),
                    "Choose a new filename. Extraction does not overwrite existing files.");
        scbackup::writeChecked(path, bytes);
    }
    root(s, destination, path);
    status(s, L"Extracted a new file. The FAR archive was not changed.");
}
inline void batchReadOnly(State* s, bool enabled) {
    sc::require(!s->archive && !s->current.empty(),
                "Open or select a folder before changing read-only attributes");
    auto scope = s->current;
    auto kind = s->kind;
    bool recursive = SendMessageW(s->recursiveToggle, BM_GETCHECK, 0, 0) == BST_CHECKED;
    auto report = scattrui::showFolder(s->hwnd, enabled, scope, recursive, kind);
    for (wchar_t& c : report)
        if (c == L'\r' || c == L'\n')
            c = L' ';
    status(s, report);
}
inline void command(State* s, int id) {
    if (s->selectionPending)
        syncSelection(s);
    if (id == SelectAllFiles) {
        selectAll(s, true);
        return;
    }
    if (id == ClearSelectedFiles) {
        selectAll(s, false);
        return;
    }
    if (id == SearchAll) {
        if (auto target = scsearch::show(s))
            navigate(s, std::move(*target));
        return;
    }
    if (id == GoBack || id == GoForward)
        return travel(s, id == GoBack);
    if (id == OpenFolder) {
        auto path = chooseFolder(s->hwnd);
        if (!path.empty())
            root(s, path);
        return;
    }
    if (id == OpenFar) {
        auto path = chooseFile(s->hwnd, false, L"Sims FAR archive (*.far)\0*.far\0\0", L"far");
        if (!path.empty())
            loadArchive(s, path);
        return;
    }
    if (id == Refresh) {
        refresh(s);
        return;
    }
    if (id == Exit) {
        SendMessageW(s->hwnd, WM_CLOSE, 0, 0);
        return;
    }
    if (id == Backups) {
        if (scbackupui::show(s->hwnd))
            refresh(s);
        return;
    }
    if (id == SetAllReadOnly || id == ClearAllReadOnly) {
        batchReadOnly(s, id == SetAllReadOnly);
        return;
    }
    if (id == SetSelectedReadOnly || id == ClearSelectedReadOnly) {
        selectedBatch(s,
                      id == SetSelectedReadOnly ? scselectedui::Action::SetReadOnly
                                                : scselectedui::Action::ClearReadOnly);
        return;
    }
    if (id == Help) {
        sccuratorassist::show(s->hwnd);
        return;
    }
    if (id == About) {
        sccuratorassist::show(s->hwnd, true);
        return;
    }
    if (id == ManagePresets) {
        scpresetsui::showManager(s->hwnd);
        return;
    }
    if (id == FindIDs) {
        if (scidui::show(s->hwnd, s->archive ? L"" : s->current))
            refresh(s);
        return;
    }
    if (id == ExportContentInventory) {
        scinventoryui::show(s->hwnd, s->archive ? L"" : s->root);
        return;
    }
    if (id == CreateFolder) {
        sc::require(!s->archive && !s->current.empty(), "Open a folder first");
        auto parent = s->current;
        std::wstring name;
        if (!scorganizewin::folderName(s->hwnd, name))
            return;
        auto created = scorganizewin::createFolder(parent, name);
        root(s, s->root, s->selectedPath);
        status(s, L"Created folder: " + created);
        return;
    }
    sc::require(s->selected >= 0 && size_t(s->selected) < s->items.size(), "Select a file first");
    if (id == ViewObject) {
        if (s->surface) {
            scsurfaceview::show(s->hwnd,
                                s->selectedBytes,
                                s->kind,
                                scfiles::basename(s->items[size_t(s->selected)].name),
                                s->archive ? L"" : s->selectedPath);
            return;
        }
        sc::require(s->doc != nullptr || s->graphics != nullptr, "This object cannot be previewed");
        scviewer::show(s->viewerSelection, s->hwnd, instance);
        return;
    }
    if (id == EditObject) {
        if (s->archive)
            extract(s);
        else if (s->graphics)
            scviewer::show(s->viewerSelection, s->hwnd, instance);
        else if (s->surface) {
            if (scsurfaceedit::show(s->hwnd, s->selectedPath, s->selectedBytes, s->kind))
                refresh(s);
        } else {
            sc::require(s->doc != nullptr, "This object cannot be edited");
            if (sceditor::show(s->hwnd, s->selectedPath, s->selectedBytes, s->primary))
                refresh(s);
        }
        return;
    }
    if (id == SaveThumbnail && s->surface) {
        auto image = s->surface->image();
        auto frame = s->surface->preferredFrame();
        auto name = scimageexport::suggestedName(
            scfiles::basename(s->items[size_t(s->selected)].name), 0, int(frame.index), frame.zoom);
        if (scexportwin::save(s->hwnd, image, name, L"Export wall or floor image"))
            status(s, L"Image exported. The wall/floor file was not changed.");
        return;
    }
    sc::require(!s->archive, "Archive entries are read-only. Extract the file first.");
    if (id == MoveFile) {
        selectedBatch(s, scselectedui::Action::Move);
        return;
    }
    if (id == SaveThumbnail) {
        sc::require(s->doc != nullptr, "This object has no supported catalog");
        auto output = s->doc->thumbnail();
        scfiles::LockedIff file(s->selectedPath);
        sc::require(!file.readonly(),
                    "This IFF is read-only. Uncheck Read only in the editor first.");
        auto result = scfiles::replaceBytes(file, s->selectedBytes, output.file, false);
        refresh(s);
        status(s,
               result.changed ? L"Thumbnail embedded in the IFF. The previous file was backed up "
                                L"outside the game folder."
                              : L"The IFF already contains this thumbnail; no file was changed.");
        return;
    }
    if (id == DeleteIff) {
        selectedBatch(s, scselectedui::Action::Recycle);
        return;
    }
}

} // namespace app
