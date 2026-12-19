# Release history

## v1.0.0-prerelease6 (Hotfix 2) — December 18, 2026

- Match SimCategorizer 3.06.0004 for Room, Function, Subcategory, Build and the five Away Lot fields. Buy Mode Other uses 16. Away Lot Miscellaneous uses 128.
- Show subcategories for the first checked function in list order. Give each Away Lot an explicit None option and keep Build single-select.
- Preserve untouched fields and upper bytes. Applying a group replaces its category bytes. Older custom recipes using 128 for Buy Mode Other apply as 16 without rewriting the preset file.

## v1.0.0-prerelease6 — December 18, 2026

- **Hotfix 1** aligns the editor and presets with the 42 player-visible Buy Mode subcategories. Hidden values are preserved without displaying extra choices. Function categories follow the in-game order.
- Restore Decorative → Plants and separate Other across all eight Buy Mode categories.
- Correct Miscellaneous for Downtown, Vacation Island, Old Town, Studio Town and Magic Town. The editor and presets use the same flags. Review older presets that used the affected labels.
- Preview dynamic sprites in the object viewer and adjust individual layers for each tile. Image exports reflect your choices. Thumbnail writes still require verified static graphics.
- Match embedded catalog images to the selected object, including inside FAR archives. Use the same preview fallback in the editor.
- Recognize fully formed empty SPR2 placeholders during preview.

## v1.0.0-prerelease5

- Open and edit SPR# version 505 walls. Regenerate and import supported angled views while preserving their original sprite version and padding.
- Extract multiple selected IFF, wall or floor entries from a FAR into one folder. Choose how to handle name collisions and review completed, skipped and failed entries.
- Browse primary objects inside an archived IFF without triggering a write warning when the dropdown gains focus or closes.
- Return to folders and FAR archives with Back and Forward, including the previous filter and selection.
- Search multiple content folders and supported FAR entries by catalog text, filename, path or GUID. Open matching entries in the browser.
- Compare object sizes with optional isometric grid, wall and adult guides in the viewer. Saved images remain unchanged.
- Include the post-prerelease4 loose skin inventory fix and Windows test corrections.

## v1.0.0-prerelease4 — December 11, 2026

- Added angled artwork editing to the standalone wall viewer. Regenerate the left
  and right views at all three zooms from the stored flat texture, or import a PNG
  into a single angle and zoom. Review the staged images before saving the wall
  with an external backup.
- Added **Import + scale…** for walls. A Near PNG updates the chosen angle at
  all three zooms. **Regenerate smaller views** applies the same bicubic
  downsampling to compatible floor sprites using their stored Near artwork.
- Added read-only content inventory CSVs for objects, walls, floors and skin
  files, including entries in supported FAR archives.

## v1.0.0-prerelease3 — December 10, 2026

- Confirmed Recycle Bin operations can show the Windows permission prompt for protected
  folders. If Windows denies access to the file, the result explains why and retains
  the Windows error code for troubleshooting.
- Updated the expansion banner palette, including pink for Livin' Large and yellow
  with black text for Vacation.
- Preserved the oldest and newest recoverable backups per path. Save and Move
  prune individual paths between full vault sweeps.
- Verified a recovery copy before Delete, checked the Recycle Bin result, and
  unified linked-folder checks for content changes.
- Added a read-only preview for short trailing bits in encoded interaction tables.
  FAR entries with mismatched lengths report an error before reading any data.
- Indexed SPR2 frame ranges, checked sprite packets before allocating images, and
  reduced repeated validation and copying in guided GUID repair.
- Pinned LF for the build manifest and enabled Per-Monitor v2 DPI handling.
- Moved the backup folder under the Catalog Curator name and added migration for
  earlier recovery copies.
- Reorganized the README and documented how GUID repair handles recognized
  script references, using the Woodworking Table as an example.

## v1.0.0-prerelease2 — December 5, 2026

- Enforced exclusive COM ownership with tested transfer/out-parameter behavior;
  prohibited copying/moving thread-bound COM sessions and directory/lock scopes.
- Split main state, browsing, commands, message routing and executable startup.
  Main viewers now use per-window selection contexts; snapshot viewers stay independent.
- Applied committed C++/Python styles, added scoped static analysis and shared build tooling.
- Added architecture/contributor documentation and a pinned Windows/Linux CI workflow.
  Hosted Windows/CI execution is not claimed without a recorded run.
- Kept existing feature scope and backup/preset compatibility; no user assets are bundled.

## Earlier development releases


## New in v1.0.0-prerelease1

- **Folder-wide read-only commands work immediately after selecting a folder.** They no longer wait for browser discovery or thumbnail generation and do not require a selected file. They use a separate fresh scan, with progress and Cancel, followed by one Yes/No confirmation for all matching files.
- Select a folder in the left tree, choose **Objects / Walls / Floors** and set **Include subfolders**, then use **Tools → Set all .iff files in folder read-only…** or **Clear read-only on all .iff files in folder…**. The menu names change to `.wll` or `.flr` with the selected type. Grid selection and the text filter do not reduce this folder batch. Other file types and the folders themselves are unchanged.
- Review the exact folder, file type, subfolder setting, skipped entries and file count before choosing Yes. Cancel while scanning or choose No to leave all attributes unchanged. Cancel during application stops later files; completed changes remain applied. Empty scopes and file/directory scan limits are reported. A limited scan never applies its partial results. Added files after discovery are included on the next invocation.
- These commands change only Windows file attributes, preserve file contents and use no content backup. Selected-file read-only actions remain available for smaller, explicit selections. FAR archives still require extraction before attribute changes.
- The release is now named **v1.0.0-prerelease1**, including the title bar, About and executable version strings. Windows' numeric file/product/manifest version is **1.0.0.1**, with the prerelease flag set. This renumbers the earlier development previews; all features through 1.15 remain included. Existing backups and custom presets use the same locations/formats.

The folder preparation/policy checks and x64 cross-build are described in VALIDATION.md. Actual Windows GUI/file operations and Defender/SmartScreen remain unverified here. This is an unsigned prerelease.

## New in 1.15

- **Multi-storey objects:** the object viewer shows a **Storey** selector when drawable definitions span more than one stored level. Base level and Level +1 are relative to the object. Each storey has its own state list; floors are viewed separately without inventing vertical offsets or superimposing their pixels. Main previews/Save thumbnail use default state 0 on the lowest drawable level. Viewer exports include the selected level in their suggested filenames.
- **Portal pads:** noninteractive multi-tile portal pads with graphic 0, no actual local DGRP 0 and no dynamic layers can retain copied state counts. These no longer block drawable sections. A real DGRP 0, other missing declared graphics and visible dynamic layers remain validated. The supplied elevator now renders on both storeys across its six stored states and all four directions/three zooms.
- **IFFs without an active object definition:** if local DGRP groups exist, the browser can show their stored graphics or an unambiguous embedded catalog image, and View object offers rotations, zooms and image export. The UI explicitly marks this as a read-only graphics view. Its selector reads Stored group. A single unambiguous CTSS can supply display text.
- The supplied Santa contains graphics and CTSS/catalog images but **no active OBJD**. It now displays and opens in the viewer. Its inactive XXXX resource is retained as inactive data. Catalog editing and Save thumbnail remain unavailable for files without a supported active definition. No object definition is invented or restored automatically, and this does not establish standalone in-game functionality.
- The viewer offers contextual F1 help for graphics/storeys. Missing/unsupported data still produces a clear unavailable-view message; graphics-only mode does not bypass unsupported active definitions, external resources or malformed data. No scripts are run and stored states are not elevator animation.

Validation includes 156 fixture views (144 elevator + 12 Santa), independent PNG/BMP pixel decoding, safe elevator thumbnail round trips and unchanged uploaded hashes, plus the existing regression suite. Windows x64 builds and Windows-only smoke sources are cross-compiled; actual Windows GUI/gameplay/Defender behavior remains unverified.

## New in 1.14

- The main **Filter name/path** label has a wider, single-line area with extra space before the input. Resizing invalidates/repaints the header row to clear leftover text. The main default remains a resizable 800 × 600 logical-pixel window.
- Main-screen and editor buttons say **View Floor…** or **View Wall…** for those content types.
- The top-level **Help** menu now contains **Help / Documentation** (F1) and **About**, each opening its existing separate window.
- **Ctrl+click** selects separate files; **Shift+click** selects a range. **Ctrl+A** in the file grid or **File → Select all shown files** selects visible results. **File → Clear file selection** clears the selection. Ctrl+A in the filter selects its text. Selection changes are coalesced so a large Ctrl+A does not load every file into the preview.
- The selected count appears in the status bar. Preview, catalog editing, viewing, thumbnail saving and image export use one focused SELECTED file, or the first selected file if focus is outside the selection. They do not bulk-edit catalog text or categories.
- **File → Move selected files…**, **File → Recycle selected files…** (also the Delete button/key) and **Tools → Set/Clear read-only on selected files…** open an exact-path review. Preparation reads snapshots incrementally and changes nothing. Applying requires a Yes/No confirmation with No as the default. A file whose identity/attributes/date/size/bytes changed after review is skipped. A focused file changed since preview is blocked until refreshed.
- Selected batches use only listed visible selections. The existing folder-wide read-only tools retain their broader, clearly named scope. Filtering retains only selections still visible; hidden selections are not batch targets. Folder/mode changes and Refresh rebuild selection. Ctrl+A during a running scan selects currently shown rows, not future arrivals.
- Multiple files with the same destination filename, occupied destinations, unavailable sources and already-placed files are explicitly reported. Moves preserve names, avoid overwrites and keep external recovery copies. Recycling removes WHOLE files through the existing Recycle Bin guard; it does not remove one definition or use permanent deletion. Read-only batches change metadata only and make no content backups.
- Per-file failures do not cancel independent ready files. **Stop** ends remaining work; completed operations stay applied. The final selectable/copyable report names outcomes, move backups and unprocessed paths after Stop. This is a per-file batch rather than a multi-file transaction. A native move/recycle already underway must finish before Stop is handled.
- Selected batches are limited to 4,096 files, 2 million source-path characters and 256 MB per file. FAR entries can be selected for browsing; extraction remains one focused entry and write batches require standalone files. Existing presets, translations, backups and ID-repair data are unchanged.

Portable policy/regression checks and the x64 build are validated in VALIDATION.md. Native Windows selection/attribute checks were cross-compiled but **not run**; actual GUI rendering, Shift/Ctrl input, file moves, Recycle Bin, gameplay and Defender remain unverified here.

## New in 1.13

- **Show → Objects / Walls / Floors** uses the chosen folder and Include subfolders setting to browse `.iff`, `.wll` or `.flr` content. Mode changes do not change files or detect a game installation. The main default remains a resizable 800 × 600 logical-pixel window.
- Walls/floors have thumbnail and larger stored-image previews, a resizable catalog editor for name/description/price and read-only state, and separate optional all-language text/price controls. Neither all-language checkbox is selected automatically. Other translations/comments/extra strings and all graphics remain intact. Changing price can affect in-game cost and, according to SimWallCat's readme, catalog ordering; Legacy ordering is unverified.
- **View image…** opens from the main screen or wall/floor editor. Choose the available stored Far/Medium/Near size and frame, including wall flat/angled images. Wheel magnifies; drag pans; Center resets. There are no synthesized perspectives, animations, texture replacement or asset creation. Missing/unsupported images are reported while supported catalog editing remains available.
- **Export image…** writes lossless PNG with alpha or BMP with the standard background. The viewer exports its current stored frame/zoom; main/editor export uses the preferred stored image. Browsing/export does not embed or regenerate wall/floor thumbnails. Object Save thumbnail retains its existing behavior.
- **Tools → Set/Clear read-only on all files of selected type…** applies only to the chosen Objects/Walls/Floors mode in the completed folder scope. The text filter does not reduce the batch. The confirmation names the type, count and subfolder scope.
- Wall/floor edits use the existing verified external backups; **Manage backups** can restore their original `.wll`/`.flr` paths or another matching-extension path. Existing object backups remain compatible. Confirmed wall/floor deletion uses the existing exact-file Recycle Bin operation with no permanent-delete fallback.
- **File → Create new folder…** creates one named child under the folder currently selected in the tree and refreshes the tree. **File → Move selected file…** reviews source/destination and preserves the original filename. Existing targets are never overwritten; an external recovery copy precedes the move. Choose a folder the game can load. Links/junctions are refused. A cross-drive copy with an undeleted source is reported as an incomplete move with both paths and the recovery backup.
- Move recovery through Restore original recreates the OLD path and can create a duplicate beside the moved file. Restore as can instead target the current location. Backup restoration restores bytes; it does not reverse folder creation or automatically move files back. Normal latest-per-source / 30-day / 256-MB retention applies.
- FAR v1 browsing filters uncompressed entries by the selected content type. **Extract file…** creates a new matching-extension file without editing the archive. Compressed entries and FAR v3 remain unsupported. Object presets, interactions and GUID repair are object features.

Supported wall/floor data: STR# 0 catalog triples (name, price, description) and the existing string formats 0 through -3; SPR# 504/1000/1001 wall frames in either byte order; SPR2 1000/1001 floor frames; local PALT 0/1 palettes. Price edits accept nonnegative 32-bit integers through 2,147,483,647. Legacy per-string byte/encoding limits are preserved. Unsupported/missing/external/truncated resources are refused rather than rewritten speculatively. No original program executable or game binary is a build input or runtime dependency.

Validation: 1,360 real walls/floors from Jendea's public archives were edited in memory, with all 8,589 stored views pixel-identical afterward. One truncated floor was refused. Independent parsing checks edited containers/maps, untouched resources/translations and PNG/BMP pixels. Portable sanitizer regressions and the native x64 cross-build are described in VALIDATION.md. **Windows GUI, actual Windows file operations, Recycle Bin, gameplay/Legacy sorting and Defender are not verified here.** This is an unsigned preview.

A separate, independently developed native Windows x64 editor for The Sims 1 object files. Project by **funnykiddy**, with **AI-assisted coding using OpenAI ChatGPT / Codex**. It uses its own application source and does not require or load the inspiration applications, their support DLLs, a VB6 runtime, or Sims.exe.

**This is an unsigned preview build.** The data-format tests and cross-compilation checks passed; Windows GUI interaction, Windows file operations and Microsoft Defender scanning have not been run in this workspace. A successful build is not an antivirus verdict. Keep Defender enabled. If it flags this build, leave it blocked and retain the exact detection name for investigation.

## New in version 1.12

- **Compare / fix…** in the ID scanner opens two comparison panes with independent object viewers, names, paths, sizes, modified dates and definition details.
- Keep both objects by generating a new ID for the chosen entry, recycle an unwanted whole IFF, or leave an intentional replacement unchanged. Supported local script references are included in an ID change; ambiguous cases are flagged for further review.
- **Suggest all repairs…** prepares draft proposals across the complete scanned scope. Review keeper choices, approve individual groups or all listed choices, then **Apply reviewed repairs…**. Nothing is applied by default.
- Changes to the same IFF are combined into one verified save and one original backup. Source/reference checks run again before a batch. Stop ends remaining work; **Undo this batch…** restores available protected originals while the comparison window is open.
- **Manage backups…** remains available for later restoration and cleanup. Closing after changes refreshes the scanner and main browser.

## Changes introduced in version 1.11

- **Tools → Find object-ID conflicts…** scans a selected folder and optional subfolders without modifying IFF files. No object needs to be selected first.
- Search the GUID inventory, compare matching files and multi-tile definitions, inspect thumbnails and open an object viewer. Results distinguish identical file copies from potential ID conflicts across different file content, including identical-copy subsets within a mixed group.
- Export the complete inventory as CSV or text, including scope, scan status and warnings. Stop keeps completed results and labels them as partial. No GUID editing or automatic reassignment is included.
- Category labels now read **Vacation Island** and **Old Town** in the editor and presets. Their existing IFF fields and saved-preset format are unchanged.
- Help includes the new scanner, and About acknowledges **Sims Object ID by Antoine Potten** as feature inspiration.

## Changes introduced in version 1.10

- **Tools → Manage presets…** opens the preset library with no folder or object selected. Create blank recipes, customize starter copies, update, rename and delete custom recipes.
- The standalone manager shows the groups stored in each recipe. It cannot apply changes to an IFF. Existing recipes remain compatible, and object-editor presets are still optional.
- The middle-column label **Function / subfunction** makes the former Buy mode grouping explicit.

## Changes introduced in version 1.9

- Renamed throughout to **The Sims 1 Catalog Curator**, executable `TheSims1CatalogCurator.exe`.
- Optional categorization presets with explicit group selection, editable proposed values and before/after previews. Nothing is applied automatically.
- Separate **Help** and **About** entries on the main menu. Help has a searchable, scrollable feature list on the left and instructions/tips on the right. About has version 1.9.0.0, release date December 4, 2026, project/AI credits and acknowledgements.
- Existing backups remain accessible in their existing compatibility location; no manual file moves are needed.

