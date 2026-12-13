/* SPDX-License-Identifier: MPL-2.0
 * Win32 control creation, layout and message routing.
 * Shared by the executable and Windows smoke tests without including app.cpp.
 */
#pragma once
#include "main_commands.hpp"

namespace app {
inline void layout(State* s) {
    auto size = client(s->hwnd);
    auto r = sclayout::main(size.cx, size.cy);
    HWND controls[] = {GetDlgItem(s->hwnd, OpenFolder),
                       GetDlgItem(s->hwnd, OpenFar),
                       s->path,
                       GetDlgItem(s->hwnd, Refresh),
                       s->recursiveToggle,
                       s->filterLabel,
                       s->filter,
                       s->tree,
                       s->list,
                       s->preview,
                       s->objectLabel,
                       s->object,
                       s->details,
                       s->description,
                       s->badge,
                       s->status,
                       GetDlgItem(s->hwnd, EditObject),
                       GetDlgItem(s->hwnd, ViewObject),
                       GetDlgItem(s->hwnd, SaveThumbnail),
                       GetDlgItem(s->hwnd, DeleteIff),
                       GetDlgItem(s->hwnd, Backups),
                       s->modeLabel,
                       s->mode};
    for (size_t i = 0; i < r.size(); i++) {
        auto rectangle = r[i];
        if (i == sclayout::Object || i == sclayout::Mode)
            rectangle.h = 250;
        place(controls[i], rectangle);
    }
    place(GetDlgItem(s->hwnd, GoBack), {10, 10, 34, 28});
    place(GetDlgItem(s->hwnd, GoForward), {48, 10, 34, 28});
    place(GetDlgItem(s->hwnd, SearchAll), size.cx - 202, 10, 102, 28);
    RECT header{0, scale(s->hwnd, 44), scale(s->hwnd, size.cx), scale(s->hwnd, 80)};
    RedrawWindow(s->hwnd, &header, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}
inline void create(State* s) {
    auto hwnd = s->hwnd;
    button(hwnd, L"←", GoBack);
    button(hwnd, L"→", GoForward);
    button(hwnd, L"Open folder…", OpenFolder);
    button(hwnd, L"Open FAR…", OpenFar);
    button(hwnd, L"Search all…", SearchAll);
    button(hwnd, L"Refresh", Refresh);
    s->path = edit(hwnd, 0, ES_READONLY);
    s->filterLabel =
        control(hwnd, L"STATIC", L"Filter name/path", 0, SS_NOPREFIX | SS_LEFTNOWORDWRAP);
    s->filter = edit(hwnd, Filter);
    limit(s->filter, 256);
    s->recursiveToggle = button(hwnd, L"Include subfolders", IncludeSubfolders, BS_AUTOCHECKBOX);
    SendMessageW(s->recursiveToggle, BM_SETCHECK, BST_CHECKED, 0);
    s->modeLabel = label(hwnd, L"Show");
    s->mode =
        control(hwnd, L"COMBOBOX", L"", ContentKind, WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL);
    for (const auto* name : {L"Objects", L"Walls", L"Floors"})
        SendMessageW(s->mode, CB_ADDSTRING, 0, (LPARAM)name);
    SendMessageW(s->mode, CB_SETCURSEL, 0, 0);
    s->tree =
        control(hwnd,
                WC_TREEVIEWW,
                L"",
                FolderTree,
                WS_TABSTOP | TVS_HASLINES | TVS_LINESATROOT | TVS_HASBUTTONS | TVS_SHOWSELALWAYS,
                WS_EX_CLIENTEDGE);
    s->list =
        control(hwnd,
                WC_LISTVIEWW,
                L"",
                Files,
                WS_TABSTOP | LVS_ICON | LVS_AUTOARRANGE | LVS_SHOWSELALWAYS | LVS_SHAREIMAGELISTS,
                WS_EX_CLIENTEDGE);
    ListView_SetExtendedListViewStyle(s->list,
                                      LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP | LVS_EX_INFOTIP);
    ListView_SetBkColor(s->list, GetSysColor(COLOR_WINDOW));
    ListView_SetTextBkColor(s->list, CLR_NONE);
    s->preview = preview(hwnd, 0, &s->image);
    s->objectLabel = control(hwnd,
                             L"STATIC",
                             L"Selected object (an IFF may contain more than one)",
                             0,
                             SS_NOPREFIX | SS_PATHELLIPSIS);
    s->object =
        control(hwnd, L"COMBOBOX", L"", ObjectChoice, WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL);
    s->details = label(hwnd, L"");
    s->description = control(hwnd,
                             L"EDIT",
                             L"",
                             0,
                             WS_TABSTOP | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
                             WS_EX_CLIENTEDGE);
    s->badge = control(hwnd, L"CatalogCuratorBadge", L"", 0);
    s->status = label(hwnd, L"Choose Objects, Walls or Floors, then open a folder to begin.");
    button(hwnd, L"Edit object…", EditObject);
    button(hwnd, L"View object…", ViewObject);
    button(hwnd, L"Save thumbnail", SaveThumbnail);
    button(hwnd, L"Delete IFF…", DeleteIff);
    button(hwnd, L"Manage backups…", Backups);
    HMENU menu = CreateMenu(), file = CreatePopupMenu(), tools = CreatePopupMenu(),
          help = CreatePopupMenu();
    AppendMenuW(file, MF_STRING, OpenFolder, L"Open folder…\tCtrl+O");
    AppendMenuW(file, MF_STRING, OpenFar, L"Open FAR archive…");
    AppendMenuW(file, MF_STRING, Refresh, L"Refresh\tF5");
    AppendMenuW(file, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(file, MF_STRING, SelectAllFiles, L"Select all shown files\tCtrl+A");
    AppendMenuW(file, MF_STRING, ClearSelectedFiles, L"Clear file selection");
    AppendMenuW(file, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(file, MF_STRING, CreateFolder, L"Create new folder…");
    AppendMenuW(file, MF_STRING, MoveFile, L"Move selected files…");
    AppendMenuW(file, MF_STRING, DeleteIff, L"Recycle selected files…\tDelete");
    AppendMenuW(file, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(file, MF_STRING, Exit, L"Exit");
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)file, L"File");
    AppendMenuW(tools, MF_STRING, SetSelectedReadOnly, L"Set selected files read-only…");
    AppendMenuW(tools, MF_STRING, ClearSelectedReadOnly, L"Clear read-only on selected files…");
    AppendMenuW(tools, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(tools, MF_STRING, SetAllReadOnly, L"Set all .iff files in folder read-only…");
    AppendMenuW(
        tools, MF_STRING, ClearAllReadOnly, L"Clear read-only on all .iff files in folder…");
    AppendMenuW(tools, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(tools, MF_STRING, SearchAll, L"Search all content…\tCtrl+Shift+F");
    AppendMenuW(tools, MF_STRING, FindIDs, L"Find object-ID conflicts…");
    AppendMenuW(tools, MF_STRING, ExportContentInventory, L"Export Content Inventory…");
    AppendMenuW(tools, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(tools, MF_STRING, ManagePresets, L"Manage presets…");
    AppendMenuW(tools, MF_STRING, Backups, L"Manage backups…");
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)tools, L"Tools");
    AppendMenuW(help, MF_STRING, Help, L"Help / Documentation\tF1");
    AppendMenuW(help, MF_STRING, About, L"About");
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)help, L"Help");
    SetMenu(hwnd, menu);
    DrawMenuBar(hwnd);
    layout(s);
    actions(s);
    sc::require(SetTimer(hwnd, 1, 30, nullptr) != 0, "Cannot start the preview queue");
    if (!s->initial.empty())
        PostMessageW(hwnd, WM_COMMAND, InitialOpen, 0);
    try {
        auto vault = scbackup::root();
        scbackup::Lock lock(vault);
        scbackup::cleanup(vault);
    } catch (const std::exception&) {
    }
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
            if (s->status) {
                layout(s);
                resizeThumbnails(s);
            }
            return 0;
        }
        if (msg == WM_GETMINMAXINFO) {
            auto m = (MINMAXINFO*)lp;
            m->ptMinTrackSize = {scale(hwnd, 800), scale(hwnd, 600)};
            return 0;
        }
        if (msg == WM_TIMER) {
            scanTick(s);
            thumbnailTick(s);
            return 0;
        }
        if (msg == selectionMessage) {
            if (!s->loading && !s->action)
                syncSelection(s);
            return 0;
        }
        if (msg == scsurfaceview::surfaceSavedMessage) {
            if (!s->action && !s->archive && s->kind != sccontent::Kind::Objects)
                refresh(s);
            return 0;
        }
        if (msg == WM_INITMENUPOPUP) {
            actions(s);
            return 0;
        }
        if (msg == WM_COMMAND) {
            int id = LOWORD(wp), event = HIWORD(wp);
            if (id == SelectAllFiles && event == 1) {
                if (GetFocus() == s->filter) {
                    SendMessageW(s->filter, EM_SETSEL, 0, -1);
                    return 0;
                }
                if (GetFocus() != s->list)
                    return 0;
            }
            if (id == ContentKind && event == CBN_SELCHANGE) {
                if (s->action)
                    return 0;
                int n = int(SendMessageW(s->mode, CB_GETCURSEL, 0, 0));
                if (n >= 0 && n <= 2 && sccontent::Kind(n) != s->kind) {
                    s->kind = sccontent::Kind(n);
                    if (!s->current.empty())
                        refresh(s);
                    else
                        clearSelection(s);
                }
                return 0;
            }
            if (id == IncludeSubfolders && event == BN_CLICKED) {
                if (!s->archive && !s->current.empty())
                    loadFolder(s, s->current, s->selectedPath);
                return 0;
            }
            if (id == Filter && event == EN_CHANGE && !s->loading)
                s->restore.reset();
            if (id == Filter && event == EN_CHANGE) {
                if (!s->loading)
                    filter(s, s->selectedPath);
                return 0;
            }
            if (id == ObjectChoice && event == CBN_SELCHANGE) {
                if (s->graphics)
                    showGraphics(s);
                else
                    showObject(s);
                return 0;
            }
            if (id == InitialOpen) {
                auto path = s->initial;
                DWORD attr = GetFileAttributesW(scfiles::extended(path).c_str());
                sc::require(attr != INVALID_FILE_ATTRIBUTES, "The supplied path is unavailable");
                if (attr & FILE_ATTRIBUTE_DIRECTORY)
                    root(s, path);
                else if (extension(path, L".far"))
                    loadArchive(s, path);
                else if (sccontent::supported(path)) {
                    path = scfiles::normalize(path);
                    s->kind = extension(path, L".wll")   ? sccontent::Kind::Walls
                              : extension(path, L".flr") ? sccontent::Kind::Floors
                                                         : sccontent::Kind::Objects;
                    SendMessageW(s->mode, CB_SETCURSEL, int(s->kind), 0);
                    auto i = path.find_last_of(L'\\');
                    root(s, path.substr(0, i == 2 ? 3 : i), path);
                }
                return 0;
            }
            // Focus, dropdown and edit notifications are not file commands.
            if (id == ObjectChoice || id == Filter || id == Files || id == FolderTree ||
                id == IDOK || id == IDCANCEL)
                return 0;
            if (id < OpenFolder || id > DeleteIff || s->action)
                return 0;
            s->action = true;
            try {
                command(s, id);
            } catch (...) {
                s->action = false;
                throw;
            }
            s->action = false;
            if (IsWindow(hwnd))
                actions(s);
            return 0;
        }
        if (msg == WM_NOTIFY && !s->loading) {
            auto n = (NMHDR*)lp;
            if (n->idFrom == FolderTree && n->code == TVN_ITEMEXPANDINGW) {
                auto value = (NMTREEVIEWW*)lp;
                if (value->action == TVE_EXPAND)
                    populate(s, value->itemNew.hItem, size_t(value->itemNew.lParam));
                return 0;
            }
            if (n->idFrom == FolderTree && n->code == TVN_SELCHANGEDW) {
                auto value = (NMTREEVIEWW*)lp;
                size_t i = size_t(value->itemNew.lParam);
                if (i < s->folders.size())
                    loadFolder(s, s->folders[i].path);
                return 0;
            }
            if (n->idFrom == Files && n->code == LVN_ITEMCHANGED) {
                auto value = (NMLISTVIEW*)lp;
                if (((value->uNewState ^ value->uOldState) & (LVIS_SELECTED | LVIS_FOCUSED)) &&
                    !s->selectionPending) {
                    s->restore.reset();
                    s->selectionPending = true;
                    PostMessageW(hwnd, selectionMessage, 0, 0);
                }
                return 0;
            }
            if (n->idFrom == Files && n->code == LVN_GETINFOTIPW) {
                auto tip = (NMLVGETINFOTIPW*)lp;
                LVITEMW item{};
                item.mask = LVIF_PARAM;
                item.iItem = tip->iItem;
                if (ListView_GetItem(s->list, &item) && size_t(item.lParam) < s->items.size() &&
                    tip->cchTextMax > 0)
                    lstrcpynW(
                        tip->pszText, s->items[size_t(item.lParam)].path.c_str(), tip->cchTextMax);
                return 0;
            }
            if (n->idFrom == Files && n->code == NM_DBLCLK) {
                PostMessageW(hwnd, WM_COMMAND, EditObject, 0);
                return 0;
            }
            if (n->idFrom == Files && n->code == LVN_KEYDOWN) {
                auto key = (NMLVKEYDOWN*)lp;
                if (key->wVKey == VK_DELETE && ListView_GetSelectedCount(s->list) > 0 &&
                    !s->archive)
                    PostMessageW(hwnd, WM_COMMAND, DeleteIff, 0);
                if (key->wVKey == 'A' && (GetKeyState(VK_CONTROL) & 0x8000))
                    selectAll(s, true);
                return 0;
            }
        }
        if (msg == WM_CLOSE) {
            DestroyWindow(hwnd);
            return 0;
        }
        if (msg == WM_DESTROY) {
            KillTimer(hwnd, 1);
            if (s->scan)
                s->scan->cancel();
            if (IsWindow(s->viewerSelection.window))
                DestroyWindow(s->viewerSelection.window);
            if (s->images) {
                ImageList_Destroy(s->images);
                s->images = nullptr;
            }
            PostQuitMessage(0);
            return 0;
        }
    } catch (const std::exception& e) {
        s->loading = false;
        s->action = false;
        error(hwnd, e);
        if (msg == WM_CREATE)
            return -1;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
} // namespace app
