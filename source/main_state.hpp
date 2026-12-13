/* SPDX-License-Identifier: MPL-2.0
 * UI-thread-owned main-window state and control identities.
 * Model snapshots and viewer selection live as long as the owning window.
 */
#pragma once
#include "win_ui.hpp"
#include <optional>
#include <set>
#include "object_viewer.hpp"
#include "previews.hpp"
#include "far.hpp"
#include "folder_scan.hpp"
#include "surfaces.hpp"

namespace scsearch {
struct Index;
}
namespace app {
using namespace scui;
enum {
    OpenFolder = 101,
    OpenFar,
    Refresh,
    Exit,
    Backups,
    Help,
    SetAllReadOnly = 108,
    ClearAllReadOnly,
    About,
    ManagePresets,
    FindIDs,
    MoveFile,
    CreateFolder,
    SetSelectedReadOnly,
    ClearSelectedReadOnly,
    SelectAllFiles,
    ClearSelectedFiles,
    ExportContentInventory,
    GoBack,
    GoForward,
    SearchAll,
    FolderTree = 201,
    Files,
    Filter,
    ObjectChoice,
    EditObject,
    ViewObject,
    SaveThumbnail,
    DeleteIff,
    InitialOpen,
    IncludeSubfolders,
    ContentKind
};
struct FarReader {
    scfiles::Handle handle;
    uint64_t size = 0;
    FILETIME modified{};
    std::vector<scfar::Entry> entries;
    std::wstring path;
    explicit FarReader(const std::wstring& filename)
        : handle(CreateFileW(scfiles::extended(filename).c_str(),
                             GENERIC_READ,
                             FILE_SHARE_READ,
                             nullptr,
                             OPEN_EXISTING,
                             FILE_FLAG_OPEN_REPARSE_POINT,
                             nullptr)),
          path(filename) {
        sc::require(handle.value != INVALID_HANDLE_VALUE, "Cannot open this FAR archive");
        BY_HANDLE_FILE_INFORMATION info{};
        sc::require(GetFileInformationByHandle(handle.value, &info) &&
                        !(info.dwFileAttributes &
                          (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)),
                    "Select a regular FAR file");
        size = (uint64_t(info.nFileSizeHigh) << 32) | info.nFileSizeLow;
        modified = info.ftLastWriteTime;
        auto header = read(0, 16);
        auto offset = scfar::manifestOffset(header, size);
        entries = scfar::readManifest(read(offset, size - offset), size, offset);
    }
    sc::Bytes read(uint64_t offset, uint64_t count) {
        sc::require(count <= 268435456 && offset <= size && count <= size - offset,
                    "This archive entry is invalid or too large");
        LARGE_INTEGER position;
        position.QuadPart = LONGLONG(offset);
        sc::require(SetFilePointerEx(handle.value, position, nullptr, FILE_BEGIN) != 0,
                    "Cannot seek inside the archive");
        sc::Bytes result(size_t(count), 0);
        DWORD got = 0;
        sc::require(ReadFile(handle.value, result.data(), DWORD(count), &got, nullptr) &&
                        got == count,
                    "Cannot read the complete archive entry");
        return result;
    }
    sc::Bytes entry(size_t index) {
        sc::require(index < entries.size(), "Archive entry is unavailable");
        const auto& entry = entries[index];
        sc::require(entry.readable(),
                    "This FAR entry has mismatched length fields and cannot be previewed or "
                    "extracted");
        return read(entry.offset, entry.size);
    }
};
struct Item {
    std::wstring name, path;
    int archiveIndex = -1, image = 0;
    bool processed = false;
    std::wstring warning, relative, display;
};
struct Folder {
    std::wstring path;
    bool loaded = false;
};
struct Location {
    std::wstring path, filter, focus;
    sccontent::Kind kind = sccontent::Kind::Objects;
    bool recursive = true, archive = false, reveal = false;
    int primary = -1, entry = -1;
    size_t cost = 0;
    POINT origin{};
    std::set<std::pair<std::wstring, int>> selected;
};
struct State {
    std::shared_ptr<scsearch::Index> search;
    std::vector<Location> back, forward;
    std::optional<Location> restore;
    bool travelling = false;
    HWND hwnd = nullptr, tree = nullptr, list = nullptr, path = nullptr, filter = nullptr,
         object = nullptr, description = nullptr, details = nullptr, badge = nullptr,
         status = nullptr, preview = nullptr;
    HWND recursiveToggle = nullptr, filterLabel = nullptr, objectLabel = nullptr,
         modeLabel = nullptr, mode = nullptr;
    HIMAGELIST images = nullptr;
    UINT thumbnailDpi = 0;
    std::vector<Item> items;
    std::vector<Folder> folders;
    std::unique_ptr<FarReader> archive;
    std::wstring root, current, selectedPath, initial;
    int selected = -1;
    uint16_t primary = 0;
    sc::Bytes selectedBytes;
    std::unique_ptr<sccatalog::Document> doc;
    std::unique_ptr<scsurface::Document> surface;
    std::unique_ptr<scgraphics::Document> graphics;
    sccontent::Kind kind = sccontent::Kind::Objects;
    Preview image;
    scviewer::SelectionContext viewerSelection;
    size_t pending = 0;
    bool loading = false, action = false;
    std::unique_ptr<scscan::Scanner> scan;
    std::wstring scanKeep;
    std::vector<int> rowForItem;
    bool selectionPending = false;
};
inline constexpr UINT selectionMessage = WM_APP + 0x515;

} // namespace app
