# Architecture and ownership

This describes v1.0.0-prerelease5. Earlier release decisions are in
[CHANGELOG.md](CHANGELOG.md) and [DESIGN_NOTES.md](DESIGN_NOTES.md).

## Module boundaries

| Layer | Files | Responsibility |
| --- | --- | --- |
| Entry point | `source/app.cpp` | Initialize the UI/COM apartment and run the Windows message loop. |
| Main window | `main_state.hpp`, `main_browser.hpp`, `main_commands.hpp`, `main_window.hpp` | Own state, discover/select/preview, dispatch explicit actions, and route native messages respectively. |
| Popups | `editor.hpp`, `object_viewer.hpp`, `surface_*`, `presets_ui.hpp`, `*_ui.hpp` | Own each popup's controls and editing/viewing state. |
| Portable models | `catalog.hpp`, `surfaces.hpp`, `wall_angles.hpp`, `floor_views.hpp`, `surface_filter.hpp`, `content_inventory.hpp`, `presets.hpp`, `object_ids.hpp`, `id_repair.hpp` | Validate and propose changes without opening Windows dialogs. |
| Graphics/container | `renderer.hpp`, `graphics_only.hpp`, `iff_writer.hpp`, `image_export.hpp` | Decode stored resources, assemble images and create validated output bytes. |
| Policies | `*_policy.hpp`, `folder_scan.hpp`, `folder_readonly.hpp` | Define bounded discovery, reviewed operations and retention rules independently of the GUI. |
| Windows adapters | `windows_file_actions.hpp`, `windows_readonly.hpp`, `*_windows.hpp`, `backup_store.hpp` | Perform native operations, verify results and enforce recovery/revalidation rules. |
| Tooling | `build.py`, `toolchain.py`, `run_tests.py`, `run_windows_tests.py`, `quality.py` | Share build settings, check formatting/analysis and distinguish compilation from test execution. |

The core remains predominantly header-based. Headers are organized by responsibility;
the main-window modules are shared with native tests without importing the executable
entry point. A separate library/build system is not required to compile the app.

## Lifetime and threading contracts

- All UI state and callbacks are confined to the UI thread. Incremental work uses
  timers; it does not imply background threads or thread-safe model mutation.
- `app::State` outlives its main HWND. Its `viewerSelection` is noncopyable and
  nonmovable because a following viewer holds a pointer to it. Close that viewer
  before destroying the state. `WM_DESTROY` performs this ordering.
- Each main viewer receives an explicit `SelectionContext`. A change to one context
  cannot change another context. Editor/scanner/repair viewers instead copy their
  snapshot during creation and do not subscribe to a main selection.
- `scui::instance`, `font` and `mainWindow` are the remaining process UI service
  handles. Initialize them before creating windows; they are not storage for
  per-document selections. Help/About also retain their existing single-window
  tracking. These bounded process services have not been replaced with a new UI
  framework in this maintenance pass.
- A control's `GWLP_USERDATA` points to its live State. Main/editor-owned stack state
  must survive the nested message loop. Heap-owned viewer state is deleted at
  `WM_NCDESTROY`. Do not retain State pointers after destroying their windows.
- Native callbacks catch exceptions at their boundary. Do not allow exceptions to
  escape into Windows. A nested save dialog must freeze pixels/bytes and validate
  its owner before accessing state after the dialog returns.

## Resource ownership

`scresource::ComOwner<T>` owns exactly one acquired COM reference. Its constructor
and `reset` adopt an acquired reference without `AddRef`, including a separately
acquired reference whose pointer value equals the current one. Do not reset to a
borrowed `get()` without acquiring a new reference. `get` borrows it; `release` transfers
it to the caller. `put` first releases the previous reference and then exposes a
synchronous COM out-parameter. Copying is forbidden and moving transfers ownership.
Do not keep the out-parameter address after the owner is reset, moved or destroyed.

`ComSession` is bound to its creating thread and cannot be copied or moved. Every
successful `CoInitializeEx`, including `S_FALSE`, is balanced once by `CoUninitialize`.
File handles, directory searches and backup locks are likewise exclusive scopes;
they cannot be copied/moved accidentally. `verify_ownership.cpp` checks COM ownership
with counted fake references without a Windows dependency.

## Browsing and inspection

- The main state keeps up to 40 locations in each direction. History stores paths, archive entry indexes and view settings. Returning reopens the source and matches items after sorting. A new user selection cancels deferred restoration.
- The session search index consumes complete files from the incremental inventory scanner on a timer. Its virtual list stores row indexes. Results route through the same navigation logic as history. **Scan all** rebuilds the index.
- Archive extraction fixes the selected manifest indexes before prompting. The reader and directory guard stay open while files are created and verified, one at a time.
- The viewer composites reference layers into a separate display image. Export still reads the original rendered pixels.

## Selection, editing and writes

- `Item` indexes identify the main model; list-view row numbers are presentation.
  `lParam` stores the stable item index. Sorting rebuilds `rowForItem`; filtering
  retains only selections still visible. Coalesced notifications load one focused
  selected file rather than every row selected by Ctrl+A.
- Original bytes and edited working bytes are distinct. Opening a viewer or preset
  does not commit an IFF. Preset Apply stages explicitly selected groups; Save
  object invokes the Windows save adapter against the original disk snapshot.
- Container/resource writers return bytes in memory. They do not create backups,
  alter attributes or choose paths. Native commits revalidate the source, create
  and verify an external recovery copy, verify a temporary replacement, then ask
  Windows to replace it. An error after commit can report final-attribute failure;
  this is not a multi-file transaction.
- Folder read-only preparation owns a fresh bounded scan. Only Ready exposes a
  path list. Empty, Stopped and Incomplete plans cannot be applied. User consent
  precedes attribute changes. Selected-file and folder-wide scopes remain separate.

## Graphics contracts

Object part x/y offsets are tile positions; rendered image dimensions are native
pixels. A stored zoom is not a window magnification. Relative storeys are rendered
separately, not projected using invented vertical heights. Unsupported visible
dynamic layers remain unavailable; no object scripts or game initialization run.

An IFF with DGRP groups and no active OBJD can enter explicitly labeled read-only
graphics mode. Inactive XXXX chunks are never restored as definitions. Viewing and
image export do not establish that such a file is independently functional in game.

A wall-angle draft belongs to one standalone wall viewer's original file snapshot.
The portable writer replaces only the selected SPR# frame packets and verifies the
output against the staged previews. The editor's owned viewer applies angle changes
to the editor's working bytes, so its Save combines them with pending catalog edits.
Disk writes use the backup adapter and compare against the original file snapshot.
Windows PNG import is limited to the stored frame dimensions and uses the built-in
[Windows Imaging Component](https://learn.microsoft.com/en-us/windows/win32/wic/-wic-about-windows-imaging-codec).

## Validation boundaries

See [CONTRIBUTING.md](CONTRIBUTING.md) for commands and [VALIDATION.md](VALIDATION.md)
for results. Portable policies, pixel/container comparisons, static analysis and
Windows compilation establish different things. Native Windows tests, real display
scaling, interactive dialogs, Legacy gameplay and antivirus verdicts require their
own execution; none is implied by a successful cross-build.
