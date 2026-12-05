# Design history and decisions

Updated December 5, 2026. Versioned sections retain historical decisions. Current module and ownership contracts are in ARCHITECTURE.md; release chronology is in CHANGELOG.md. These notes do not establish Windows usability testing.

## Presets remain optional

The object editor starts with the object's own settings. Opening Presets starts at Current values (no preset), with no groups selected. A recipe populates a draft; checkboxes define the groups to use and a before/after preview shows the result. Proposed values are editable before use, and normal editor controls remain editable afterward. Save object is the explicit IFF commit.

This applies the user's requested control over customization and Microsoft's guidance to use clear action labels and safe defaults. Custom recipe management is separate from object saving. No Auto-Save or saved folder list was added.

## Help follows the task

Help has a searchable/scrollable feature list on the left and wrapping, scrollable instructions on the right. Topics offer concrete steps, relevant tips and actionable troubleshooting. Help remains available without discarding the editor's current work. F1 and Preset help supply direct entry points.

This follows Nielsen Norman Group's advice to make help searchable, concise and focused on the user's task, and Microsoft's guidance to preserve context and connect assistance to relevant topics.

## About identifies and credits the project

About is separate from instructions. It displays the product/version, fixed release-update date, target platform, funnykiddy project credit, AI-assisted coding acknowledgement, inspiration credits, license references, independence/non-affiliation wording and preview-testing limits. No support address, website or endorsement is invented.

GTK's documented About-dialog fields provide a useful cross-platform checklist for product identity, version, author credits and license information. The current main menu nests Help / Documentation and About under Help, as requested in the 1.14 update; their popup windows remain separate.

## Primary references

- [Microsoft: Help](https://learn.microsoft.com/en-us/windows/win32/uxguide/winenv-help)
- [Microsoft: Command buttons](https://learn.microsoft.com/en-us/windows/win32/uxguide/ctrl-command-buttons)
- [Nielsen Norman Group: Help and documentation](https://www.nngroup.com/articles/help-and-documentation/)
- [GTK: AboutDialog](https://docs.gtk.org/gtk4/class.AboutDialog.html)

Microsoft's legacy desktop UX pages identify themselves as Windows 7-era guidance. Their general interaction principles informed this native Win32 design; they are not treated as a current Windows 11 visual-style specification. No GTK dependency is used.

## Object-ID review in 1.11

The user accepted an optional read-only ID scanner, with GUID editing/reassignment deferred. Tools opens it without selecting an object. A separate scope and Include subfolders option define the scan; neither the main filename filter nor a preset changes that scope. Changing it clears old results. Discovery and read/hash steps use a UI timer and bounded file chunks; cancellation keeps only completed file snapshots. Grouping/search/report generation happens after the scan or stop.

Each supported OBJD contributes its own unsigned 32-bit GUID, including multi-tile parts. Resource IDs remain separate. Zero is unassigned. Whole-file size/SHA-256 distinguish identical copies; equal GUIDs across differing content or repeated inside one file are called potential conflicts. Identical-copy subsets are still identified within mixed-content groups. No automatic choice about which file to remove is made, because intentional replacements can share IDs. Selected parts preview their unambiguous primary family using the existing renderer; missing graphics do not remove an ID from the inventory.

The default matches view includes duplicate copies and potential conflicts, with a checkbox for the complete inventory. Search retains a whole matching group so comparison paths stay visible. A virtual list avoids creating a native row object for every definition. Read-only details show complete paths and fingerprints; CSV/text exports contain all results and warnings, independent of display filters. Spreadsheet-formula prefixes are escaped in text cells. Neither scanning nor report export invokes IFF replacement or backup management.

The editor/preset labels Vacation Island and Old Town replace the former area labels; their fields, masks and saved recipe format are unchanged. The expansion indicator retains the official expansion-pack title Vacation, which refers to the pack rather than a category area.

Additional primary references:

- [Sims Object ID — Antoine Potten](https://www.antp.be/sims): feature inspiration; no source/binary is copied or loaded.
- [FreeSO OBJD.cs, pinned format reference](https://github.com/riperiperi/FreeSO/blob/4c6b3e8f5835b228723caea3c9f683c62f244f73/TSOClient/tso.files/Formats/IFF/Chunks/OBJD.cs): version-dependent lengths, GUID offset, master/sub-index family fields.
- [NIST FIPS 180-4](https://csrc.nist.gov/pubs/fips/180-4/upd1/final): independently implemented SHA-256 file fingerprints.
- [Microsoft GetFinalPathNameByHandleW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getfinalpathnamebyhandlew): normalized local-path checks.

## Guided repairs in 1.12

The user requested comparison and repair choices inside the product, including batch work. A separate Compare / fix window follows a completed scanner snapshot. Its two panes show whole-object previews plus the selected definition/part details and full paths. Separate viewer buttons allow inspection without leaving comparison. The main window remains at its existing 800 × 600 starting size; the comparison window is resizable and its layout contracts to compact work areas with scrolling detail fields.

The interaction separates decisions from writes. Direct choices stage a new ID or whole-file recycling; Leave unchanged is a per-review choice. Suggest all prepares drafts for the full scan, retaining the first path/resource entry as a plainly stated mechanical keeper rule. It does not infer an original or preferred file. Review can approve one group or all displayed choices. Final Apply lists the concrete reviewed targets and requires acknowledgement/confirmation, then performs a fresh scope/reference audit before writes. Existing manual choices and skipped groups are preserved; drafts stay unapplied. Nothing becomes an automatic future default.

Reference handling aims to preserve ordinary self references without guessing at unknown dependencies. Recognised local literal operands change with a file's single owning definition; other files owning their own copy keep their self references. Foreign references without an owning definition, ambiguous local owners and unknown data require further review. Characters/controllers/internal objects and saved-lot files are excluded from automatic reassignment. A group with difficult dependencies can still be left unchanged or an explicitly unwanted whole IFF can be removed through the existing Recycle Bin guard. No unqualified Fix all button silently assigns IDs or deletes files.

Replacement candidates use a Windows-generated GUID as a seed, then explicitly check the 32-bit result against the available definition/reference/pending-ID pools. The interface states that FAR, omitted/out-of-scope and computed references remain unchecked. Saved houses can remember part IDs, so keeping a primary GUID does not establish saved-lot compatibility. The program never guesses a house migration.

A batch combines changes by IFF, with one original external backup per changed file and verified existing write primitives. A failure/Stop leaves earlier committed files applied and reported. Undo is tied to the captured post-write file identity and protected original bytes; it refuses subsequent user edits or occupied deleted paths. The existing backup manager supplies later restoration and cleanup. Temporary session protection ends on close, keeping the user's existing bounded-retention behavior.


## Wall/floor support in 1.13

`content_types.hpp` defines the three extension modes. `folder_scan.hpp` keeps Objects as its default for existing GUID/traversal clients; the main app supplies the selected mode explicitly. FAR entry filtering and extraction also use that mode. No automatic game-path discovery was introduced.

`surfaces.hpp` reads STR# 0 catalog triples and decodes local SPR# and SPR2 frames. Name, numeric price and description belong to one language. Editors opt separately into propagating text or price to existing complete translations. Original price spelling is retained if the numeric value is unchanged. Sprite, palette, unknown chunks, extra string records, comments and tails are preserved. Edits use the existing verified container rebuild; invalid/absent catalogs do not cause invented replacement tables.

`surface_editor.hpp` and `surface_viewer.hpp` provide independent owned popup snapshots, optional language propagation, stored zoom/frame selection and existing image-only export. Material mode repurposes the main Save thumbnail slot as Export image; it never overwrites wall/floor graphics. The existing object renderer now accepts documented PALT 0 as well as 1; object rendering fixtures still serve as regressions.

`windows_file_actions.hpp` normalizes the three supported local-drive extensions for the existing backup/replace/recycle operations. Backup source identities/paths and the vault format remain unchanged. Restore-as keeps the recorded extension, or infers a conservative suggestion from graphics if the path record is unavailable. Existing application-owned IFF backup migration is unchanged.

`file_organization.hpp` separates reviewed move policy from Windows I/O: source identity/attributes/bytes and absence of destination are rechecked before and after a verified backup. The native backend holds regular ancestor directories, preserves the filename and invokes MoveFileEx without replacement. COPY_ALLOWED permits cross-volume moves; a remaining source or mismatching destination becomes an explicit incomplete/uncertain outcome with source/destination/backup paths. This is not a transaction with Windows Explorer or another process. Ordinary app checks cannot eliminate every last path race with independently changing software; users must close the game and review unexpected outcomes.


## Visible multi-selection and reviewed batches in 1.14

The native list-view no longer uses LVS_SINGLESEL. Stable item lParam identities map selection/focus through sorting; coalesced notifications update the single preview/editor target. Filtering preserves the intersection of old selected paths and the new visible rows. Other scopes/refresh use the existing scan restoration of one active path. Ctrl+A selects current visible rows, not future scan discoveries or filtered-out files.

`selection_policy.hpp` supplies focused-selected choice, frozen path limits, stamp/hash matching and independent batch/stop accounting. `selected_files_ui.hpp` captures only explicit selection paths with incremental readers, keeps snapshot metadata/hashes without holding every source in memory, shows an exact-path review and requires final confirmation. Each file is checked again before invoking existing native move/recycle/attribute operations. A changed active preview is blocked. Move preparation flags case-insensitive duplicate or occupied destinations without inventing new filenames. Per-file outcomes continue independently; stopping retains prior commits and lists remaining paths. Attribute failures can be uncertain, so the browser is refreshed after such outcomes as well.

The metadata/byte checks reduce accidental stale-target operations. They are not a guarantee against every last path race with independent software. There is no multi-file rollback. Cross-drive moves can have partial outcomes, and the existing native guards/reporting still apply. The real Recycle Bin and Windows input/rendering remain runtime validation tasks.


## Missing definitions and storeys in 1.15

The supplied Santa has zero active OBJD chunks, a single DGRP 1100, SPR2 1100, local palette, CTSS and existing catalog/speech BMPs. It also has an inactive XXXX chunk whose bytes are not treated as a recoverable definition. `graphics_only.hpp` requires absence of any active OBJD, exposes bounded local DGRP groups for read-only rendering, and uses CTSS only when unambiguous. An embedded catalog fallback is limited to a single group. Existing catalog editing/embedding APIs still require active definitions. Main browser and viewer explicitly distinguish these stored groups from object states. Unsupported active definitions cannot be bypassed with this mode.

The supplied elevator has a master plus lower/upper visible parts and lower/upper noninteractive pads. Each pad has graphic zero and a copied count of six. Renderer base-part discovery now distinguishes that narrow portal-pad case (type 8, no interaction table, no local DGRP 0, no dynamic layers) from actual graphics. OBJD LevelOffset at byte 112 separates drawable levels before state validation/dynamic checking. The default is the lowest drawable level; storey-specific states are enumerated independently. No world floor-height projection is guessed. Real DGRP 0 and declared other graphics remain mandatory.

`ObjectPart` carries a default-zero stored level. Existing call sites retain the lowest-level default; the viewer passes explicit relative levels. Existing single-storey rendering remains regression-covered. Viewer controls are hidden for one-level/raw-group files and the canvas only contracts when the storey row is visible. Export naming distinguishes storeys. Error paths clear stale parts/states and preserve the explanation when subsequent view controls are used.


## v1.0.0-prerelease1: independent folder read-only preparation

The previous folder commands depended on a finished, nonlimited browser scanner whose discovered count matched the grid model. Large recursive scopes could keep the commands disabled while the main timer also generated thumbnails. A selected object could still make the selected-file actions available, explaining the different menu states.

The folder commands now require an open standalone folder rather than browser completion or any grid selection. They freeze its path, content type and Include subfolders choice, then create a separate bounded incremental discovery plan. No object/resource parsing or thumbnail rendering participates. The modal preparation pauses the main scan/thumbnail work through the existing action guard. One confirmation follows complete discovery; no attributes are changed during discovery or after No. Empty, cancelled and limited plans cannot expose applyable paths. Unreadable entries and links are counted for review. The 100,000-file/directory limits apply to the independent plan; a limit blocks all application rather than processing a partial scope.

The existing handle-based Windows adapter still changes only READONLY, preserves other attribute bits and verifies the outcome. Removed/inaccessible files fail individually. The matched path list is frozen at confirmation, so later arrivals wait for the next invocation. The browser text filter and selections have no effect on folder scope. The window offers progress, cancellation and a copyable result report. The separate selected-file review workflow is unchanged.

The public version is v1.0.0-prerelease1. Windows numeric metadata/manifest uses 1.0.0.1 because those fields require four numeric components; FileVersion/ProductVersion strings and title/About retain the requested public label. Existing backup/preset storage locations and schemas remain unchanged.
