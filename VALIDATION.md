# Prerelease6 development checks

Run `python source/run_tests.py` for the synthetic regressions. Add `--magic-bed /path/to/BedMagic.iff` to check the original canopy bed read-only. That optional test covers the two embedded catalog images, four states, four directions, three zooms, hiding the pillows and protection against writing an estimated preview to the IFF.

A local comparison of one supplied Objects.far found 256 supported primary definitions. Prerelease5 returned 204 default previews. The development renderer returned 231, including catalog fallbacks. Direct sprite rendering of the default state succeeded on 223 definitions, up from 193. The remaining 25 preview failures lacked a required local drawing group. Counts measure successful image generation, without verifying appearance against the game.

The self-contained Windows viewer test uses synthetic graphics. It checks control availability, rotation, state changes and selection changes. Game files are excluded from the repository.

# Validation for v1.0.0-prerelease5

The portable geometry tests include the new navigation and viewer controls. The view tests cover all rotations and zooms, tile bounds and preservation of the input image. The self-contained Windows inventory test also exercises multi-entry extraction, name collisions, malformed entries, cancellation, path confinement, indexed search, multi-object selection and archive history.

A user-supplied SPR# 505 wall was tested in memory. The reader decoded all 12 views. Catalog edits preserved all three sprite resources. Regeneration changed six angled views, and single and scaled imports were checked on both sides. Reopening each draft verified the original sprite version, palette, transparency and unchanged flat and corner frames. Synthetic tests cover both byte orders, literal rows with zero padding, interior use of palette index zero, unexpected corners, invalid offsets and unsupported versions. The supplied wall is excluded from the repository.

Use the Actions run for the exact commit to check execution status. The interactive checks below require a desktop and disposable content.

1. Switch between a folder and a FAR, then back and forward. Verify subfolders, filter, selection, scrolling and missing locations.
2. Search separate game and download roots. Open loose and archived results. Stop and refresh after moving a file.
3. Select different primary objects inside a FAR, then extract several objects, walls and floors. Check duplicate handling, cancellation and the summary.
4. Compare all three zooms in Legacy Collection with the reference guides. Check a multi-tile object and a wall hanging. Verify exported images omit the guides.
5. Check minimum window sizes, mixed DPI, Shell dialogs, Recycle Bin, Defender and SmartScreen. Repeat compatibility checks with original CD installations.

# Validation for v1.0.0-prerelease4

- The supplied plaid wall was used as a read-only input. Regeneration replaced all six angled images in a disposable copy. A separate import test replaced only the three right views. Each copy reopened with its original dimensions and transparency. An independent parser checked the resource map, palette, catalog and byte-identical flat and corner frames in the regenerated copy.
- Scaled imports on the supplied plaid wall updated all three zooms for either side and preserved the other frames. Portable regressions cover SPR# 504/1000/1001, both byte orders, exact-size PNG inputs, no-op imports and failed changes to an existing draft.
- Synthetic SPR2 1000 and 1001 floor tests verify bicubic downsampling and preservation of transparency, depth, placement, palette data, Near artwork and unrelated frames.
- Portable inventory tests cover mixed content discovery, skin texture identification, duplicate GUID rows, timestamp columns, CSV quoting and warnings. The self-contained Windows inventory test covers a synthetic installation with both loose and packed copies. It was cross-compiled.
- Combining staged angles and catalog changes on the plaid fixture kept all staged sprite bytes and palette data intact. The Windows wall/floor smoke check for the editor's View Wall controls also cross-compiled.
- Two independent Zig 0.14.1 builds produced the same 1,656,832-byte Windows x64 executable, SHA-256 `fac55ee40fa696439bbacb24dcc1ed725d599fedcd9d443bf4f608141fecc342`. Static PE checks verified `v1.0.0-prerelease4`, numeric version `1.0.0.4` and the Per-Monitor v2 manifest.
- Formatting, Ruff and scoped clang-tidy checks passed. The portable regression suite passed with AddressSanitizer and UndefinedBehaviorSanitizer. All 14 Windows integration tests cross-compiled. Native Windows execution, interactive preview, Legacy Collection rendering and comparisons of the two CD installations remain pending.

# Validation for v1.0.0-prerelease3

## Build

- Zig 0.14.1 and C++17 built the Windows x64 GUI with warnings treated as errors.
- An independent source checkout with `core.autocrlf=true` preserved the manifest's LF bytes and produced a byte-identical executable on the same host and toolchain.
- The 1,563,648-byte executable has SHA-256 `4259167813be733abf1e4e7777fa837b819793d94ef3c90fd68969102831ebed`.
- Static PE checks cover the public `v1.0.0-prerelease3` and numeric `1.0.0.3` versions, normal execution privileges and the Per-Monitor v2 manifest.

## Release checks

- Formatting, Ruff and scoped clang-tidy checks passed. The portable suite ran with AddressSanitizer and UndefinedBehaviorSanitizer. Coverage includes backup retention, mismatched FAR lengths, indexed sprite frames and guided GUID repair. The interaction check used a synthetic table with the reported four-bit truncation. Optional game and custom-content fixtures were skipped.
- All 13 Windows smoke sources cross-compiled with warnings treated as errors. The backup-management smoke covers a fresh vault, migration retry, restore after migration and a filename collision between vaults.
- The synthetic guided repair plan queued 4,096 changes in about 1.4 milliseconds on this host. The previous model took about 2.5 seconds for the same choices. These timings exclude file reading, hashing, reference checks and Windows UI work.
- The packaging script checks the executable identity, regenerates the source checksum manifest and verifies the contents of the Preview and Source ZIPs.
- Native Windows smoke execution, interactive Windows Shell and Recycle Bin behavior, mixed-DPI rendering, Legacy Collection gameplay and Defender/SmartScreen checks remain pending.

# Validation for v1.0.0-prerelease2

## Build

- Zig 0.14.1; C++17; native `x86_64-windows-gnu` GUI target.
- Warnings treated as errors. No original application or game binary is a build input.
- The complete source was copied into a separate directory and built again. Both builds produced byte-for-byte identical executables.
- Executable: 1,544,192 bytes.
- SHA-256: `7d0cc81753352cd5d791e20c0d5ca2e5a6571c63c303831d12a156a87804bb03`.

The reproducibility comparison used the same Linux host and Zig distribution. Cross-host/Windows-host byte-for-byte reproducibility has not been checked.

## Maintenance pass in v1.0.0-prerelease2

- COM references use a tested exclusive owner with explicit adopt/borrow/detach/out-parameter semantics. Copying is forbidden; moving transfers one acquired reference. Thread-bound COM apartment scopes, directory searches, backup locks and file scopes cannot be copied/moved accidentally. A focused ASan/UBSan test verifies release counts for destruction, move construction/assignment, overwritten targets, self-move, detach, failed/null out-parameters and two acquired references aliasing the same COM pointer. The aliasing case was also rerun after the final ownership adjustment.
- The main application is separated into startup, state, browsing/selection, explicit commands and Win32 message routing. Windows tests include the routing interface rather than importing/renaming app.cpp. The main viewer's bytes/selection/window tracking live in an explicit noncopyable/nonmovable per-main-window context. Snapshot viewers retain independent copied input. Existing font/module service handles and Help/About single-window tracking remain documented process UI services.
- C++ sources/headers use the committed clang-format 19.1.7 configuration with a 100-column target and expanded control flow. Include order is preserved and braces are not inserted automatically. Ruff 0.12.12 formats/checks Python sources. Python parsed syntax trees were compared before/after the formatting pass and remained identical. Long help/raw literals remain data, not compressed executable statements.
- Clang-tidy 19.1.0's configured LLVM analyzer core/C++ checks pass with warnings as errors for ownership, folder preparation, readonly, selection and geometry translation units and their portable headers. This scope is explicit; it is not whole-program Win32 analysis or a security audit. C++ formatting and Python checks pass through the new repeatable quality command.
- The complete portable suite passed with AddressSanitizer/UndefinedBehaviorSanitizer and all available optional fixtures: catalog/sprite/container preservation, dynamic-empty layers, beds/stairs, interaction and preset edits, GUID inventory/repair, backups/restore policies, selected-file and folder attribute scopes, traversal and geometry. Independent parsing/pixel checks include the 156 Santa/elevator views, 216 object-export views and all 1,360 valid wall/floor catalogs with 8,589 unchanged stored images. Uploaded fixtures remain unchanged. No third-party/user/game fixtures are distributed.
- All 13 Windows smoke sources cross-compile with warnings as errors. The added self-contained maintenance smoke checks ownership type rules, two independent main-viewer contexts, editor-style snapshot isolation, invalid-view export refusal and window-close tracking. Its final-source version was compiled again after the ownership update. **No native Windows test was executed in this Linux environment.**
- Shared tooling pins Zig 0.14.1 and centralizes Windows ABI/warning/library settings. The Windows runner distinguishes compilation from execution and refuses --run outside native Windows. It compiles the complete suite and, on Windows, runs four self-contained Temp/in-memory cases; fixture-dependent cases are explicitly reported as not executed.
- The included GitHub workflow defines Linux formatting/static/sanitizer checks and a Windows build/PE/native-test job. Action SHAs were resolved from the upstream repositories and are fully pinned; token permissions are read-only and credentials are not persisted. Workflow YAML and these invariants were checked locally. **The hosted workflow has not run here and is not claimed to be active in a repository.**
- Architecture, lifetime/ownership contracts and contributor commands are documented separately. Historical release notes are moved out of current instructions. Deterministic packaging includes the committed formatter/analyzer/CI configuration, regenerates and verifies the source manifest, compares ZIP payloads and refuses game/image assets and compiled test outputs.
- The final app and independent source-copy build are byte-identical. PE checks verify native AMD64 GUI, normal privileges, ASLR/NX, system/UCRT imports and the public `v1.0.0-prerelease2` / numeric `1.0.0.2` identity. Existing backup/preset locations and formats are unchanged.
- **Not run here:** native Windows/hosted CI execution, interactive menus/dialogs, real display scaling/fonts, actual Windows file/Recycle Bin behavior, Legacy gameplay or Defender/SmartScreen. This remains an unsigned prerelease. Existing file-protection checks are not an antivirus verdict or a guarantee against data loss.

Repeatable maintenance checks:

```text
python source/quality.py --tidy
python source/run_tests.py --sanitize
python source/run_windows_tests.py --zig /path/to/zig
```

The full optional-fixture command is recorded in the 1.15 section below. Only on native Windows use `python source/run_windows_tests.py --run`; external-fixture cases remain separately identified.

## Folder-wide read-only fix and versioning in v1.0.0-prerelease1

- Folder read-only commands now depend on an open standalone folder rather than any selected files, a populated grid or a completed browser scan. Menu labels name the current `.iff` / `.wll` / `.flr` type. Busy/no-folder/FAR guards remain. Selecting a folder permits a new independently prepared batch immediately, including when the browser is still scanning or its own result limit was reached.
- A separate incremental discovery plan freezes the folder, content type and Include subfolders setting. It performs no IFF parsing or thumbnail rendering and exposes paths only after complete discovery. Text filtering and grid selection have no effect. Preparation has progress/Cancel; one Yes/No prompt follows discovery and includes scope, file count and skipped entries. No and preparation cancellation write no attributes. Empty scopes are reported. A file/directory limit blocks the whole plan instead of applying partial results.
- Approved batches reuse the existing handle-based Windows attribute adapter, preserving unrelated attribute bits and file content. Per-file failures are counted and do not cancel other ready paths. Cancel during application preserves completed changes and stops later files. New files arriving after discovery wait for the next invocation. No folder attributes, other file types, content backups or file data are changed by these commands.
- `verify_folder_readonly.cpp` passed with ASan/UBSan and warnings as errors. It covers unfinished/limited browser scans, no browser selection/filter/object-parse dependency, recursive/shallow scopes, current type isolation, duplicate filenames, Unicode names, skipped links, cancellation before/after discovery, empty folders, file/directory limits and newly added files. Every original test-file byte and last-write time remained unchanged during preparation.
- Focused ASan/UBSan regressions passed for attribute masks and batch accounting, traversal, selected-file queues, all existing geometry, optional presets and Help/About identity/date. The seven supplied preset fixtures remained unchanged. Object/sprite/catalog writers are unchanged from the full 1.15 regression suite recorded below; that complete suite was not repeated for this folder UI/version update.
- `verify_folder_readonly_windows.cpp` cross-compiled against final application sources with warnings as errors. It is designed to check actual menu availability with empty/active/limited browser results, no-folder/busy guards and type labels; preparation/No without mutations; recursive set and shallow clear on fresh Windows Temp files; exclusion of other file types/folder attributes; Stop and limited-plan refusal. It does not start the app entry point, automate confirmation dialogs, use game files or touch the real backup vault/preferences/Recycle Bin. **It was not executed.**
- The public version string is `v1.0.0-prerelease1` in the main title, About, FileVersion and ProductVersion. Numeric file/product/manifest version is `1.0.0.1`; the native version resource has VS_FF_PRERELEASE. Static PE checks verify both forms agree with the source constants. This is a renumbering of earlier development previews, with the same backup/preset locations and formats.
- The final Windows x64 application builds with warnings as errors, and the independent source-copy build produces identical bytes. Static checks retain the existing normal-privilege/system-import/ASLR/NX protections. This does not establish a Windows Security verdict.
- **Not run here:** native Windows GUI/menu interaction, confirmation dialogs, smoke execution, actual Windows attribute writes, game behavior, Defender or SmartScreen. This is an unsigned prerelease.

## Stored graphics and storeys in 1.15

- The supplied `tso_christmas_santa.iff` has no active OBJD resource. It has a DGRP group 1100, local SPR2/palette data, CTSS and catalog images. Its inactive XXXX resource remains inactive and byte-identical. The browser now offers an explicitly labeled read-only stored-graphics preview and viewer, including rotations, stored zooms and PNG/BMP export. Catalog editing and Save thumbnail remain unavailable; this does not establish that the file is a complete standalone game object. Unsupported active definitions cannot enter this fallback mode.
- The supplied `ssw_elevator_aqTSO-Hotel.iff` has visible parts on relative levels 0 and 1, plus two noninteractive portal pads with graphic 0, no local DGRP 0 and a copied graphics count of 6. The narrow pad exemption no longer demands nonexistent drawing resources. Real DGRP 0, other missing declared graphics and visible dynamic layers are still checked. The viewer separates the storeys rather than guessing their vertical projection or overlapping both floors. State enumeration is per storey; main previews and thumbnail writes use state 0 of the lowest drawable level.
- Sanitized synthetic checks cover copied-count portal pads, actual DGRP 0, other object types, interactive parts, missing declared graphics and dynamic layers, independent storey state ranges, invalid states/levels and graphics-only eligibility. Neither XXXX data nor unsupported active OBJD data can be converted into an editable object.
- Both original inputs were read-only test inputs and remained unchanged. Santa SHA-256: `9f91cc39a510bc094310369e5792247e24b78a56c3befd69863b8a604caf01a0`. Elevator SHA-256: `635acc3aecb1d3fa79a09986621c91ab499fd92478af6c8a0cf033c80c2ec19f`. These user assets and their rendered outputs are not bundled.
- All 156 fixture views rendered: 144 elevator views (2 storeys, 6 stored states, 4 directions, 3 zooms) and 12 Santa views (4 directions, 3 zooms). Each elevator image matches an explicitly assembled visible-part reference. Pillow independently decoded all 156 PNGs and 156 BMPs against exact native dimensions/pixels and expected alpha compositing. Near/front Santa is 50 × 92 pixels; elevator is 125 × 293 pixels. Stored elevator states are not runtime animation, and several states share identical stored art.
- The elevator thumbnail was embedded into a disposable test copy. An independent raw parser confirmed that only catalog BMP 2000 changed, the resource map remained valid and every other resource/header was preserved. No Santa IFF was written; normal catalog and thumbnail writer APIs reject that input.
- The complete portable regression suite passed with AddressSanitizer/UndefinedBehaviorSanitizer, including earlier objects, dynamic-empty layers, beds/stairs, duplicate/inactive resources, catalog/interactions, presets, GUID inventory/repair, backup policy, selection, traversal, read-only handling and image export. The inventory covered 11 unchanged object fixtures with 38 active definitions. All 1,360 valid wall/floor catalogs and 8,589 stored images passed the existing preservation checks; the known truncated floor remained refused.
- Viewer geometry checks cover both the original layout and the additional Storey row at minimum and large logical sizes. `verify_object_graphics_windows.cpp` cross-compiled against the final viewer source with warnings as errors. It is designed to exercise the actual raw-group controls, hidden storey controls for Santa, both elevator storeys, six states and all zooms without writing either input or using real preferences/backups. It was **not executed**. F1/WM_HELP opens the new stored-graphics/storeys documentation topic.
- The final app and independent source-copy builds are byte-identical. Static PE checks pass for native AMD64 GUI, normal privileges, themed controls, system/UCRT dependencies and absence of application networking/process-hook/injection imports. These are not antivirus verdicts.
- **Not run here:** Windows GUI/smoke execution, actual Windows file operations, Legacy Collection gameplay, Microsoft Defender or SmartScreen. The application remains unsigned. No scripts, object initialization or game simulation are executed to produce these views.

Portable command (fixture inputs are optional and are not bundled):

```text
python source/run_tests.py --sanitize --fixtures /path/to/upload --bed /path/to/upload/hsbedtimebed.iff --legacy /path/to/upload --stairs /path/to/upload/8DSsmldungeonstairs.iff --interactions /path/to/upload --image-export /path/to/upload --presets /path/to/upload --object-ids /path/to/upload --id-repair /path/to/upload --surfaces /path/to/surface_fixtures --object-graphics /path/to/upload
```

## Selection and UI update in 1.14

- Main filter label width increased from 92 to 132 logical pixels, with a 12-pixel gap before its input, no word wrapping and explicit header repaint on layout. Shared geometry checks still fit the resizable 800 × 600 default. Actual font rasterization/screenshot verification was not possible here.
- Wall/floor main and editor viewer buttons use View Wall / View Floor. One top-level Help menu contains Help / Documentation and About; the separate windows and F1 command remain. Creator/version/inspiration/AI metadata remain intact.
- The native list supports multiple selection; stable lParam identities map selection/focus across sorting. Coalesced notifications prevent loading each selected file while Ctrl+A changes many states. Preview/edit/thumbnail/export remain one focused selected file. Native Ctrl/Shift behavior has not been exercised here.
- Frozen selected-file queues capture path/identity/attributes/size/date/hash incrementally, show exact sources and proposed destinations, and require a final Yes/No confirmation. Only visible selections enter the queue. Filtering retains their visible intersection; broader folder tools remain distinct. Main accelerators are scoped to main-window messages; Ctrl+A in the filter selects text and in other popup windows does not select main-grid files.
- Per-file checks refuse changed snapshots and a focused file changed since preview. Duplicate or occupied move names are reported as skips; no automatic renaming or overwrite is requested. Moves retain external recovery copies; recycling invokes the existing exact-file Recycle Bin guard; selected readonly actions only change attributes. Independent jobs continue after a file failure. Stop retains completed operations, reports remaining paths and defers a reentrant stop until the current native operation finishes so its result can be counted.
- `verify_selection.cpp` passed with ASan/UBSan: focused selected/fallback behavior, exact frozen row targets, duplicate/path limits, all snapshot stamp fields/hash, independent outcomes, stopping before/after work and refusal of late completions. The full existing portable suite also passed with the supplied object fixtures and all 1,360 valid wall/floor inputs (8,589 unchanged stored images).
- Updated geometry checks cover the main header and the selected-file review/progress/report controls down to 744 × 441 logical client pixels. Final geometry checks passed with ASan/UBSan after the layout update. Existing editor, viewer, help/about, presets, GUID scanner/repair and backup layouts remain in the suite.
- `verify_selection_windows.cpp` cross-compiled with warnings as errors against final application sources. It includes the app's actual selection mapping, native list selection/focus across sorting, exact selected-only path review, cancellation without changes, attribute-only application to selected Temp files, stale metadata and preview refusal, duplicate destination preparation and stopping at a file boundary. It does not start the application entry point or use the real user backup vault/Recycle Bin. It was **not executed**. Confirmation dialogs are not automated by this smoke source.
- Final app and independent source-copy builds are byte-identical. The static PE checks pass for native AMD64 GUI, normal privileges, themed controls, system/UCRT dependencies and absence of app networking/process-hook/injection imports. These are not antivirus verdicts.
- **Not run here:** native Windows selection/input/rendering, smoke execution, actual move/Recycle Bin operations, game/Legacy behavior, Windows Defender or SmartScreen. The build remains unsigned. This release does not establish those runtime outcomes.

## Walls, floors and organization in 1.13

- The complete portable suite passed with AddressSanitizer/UndefinedBehaviorSanitizer, including all earlier object rendering, catalog/interactions, optional presets, object-ID inventory/repair, backup/restore policy, read-only and traversal checks. Windows x64 application and the new Windows-only integration smoke source cross-compile with warnings treated as errors. That smoke binary was not executed.
- Two public read-only fixture archives came from Jendea's own site, https://www.jendea.com/sims1jendea.html. `j1Walls.zip` is 25,928,525 bytes, SHA-256 `ebd07e0ab7de18ef9c217005e8279839cf48ae70055bf47b070992f7d3b522a4`; `j1Floors.zip` is 9,382,110 bytes, SHA-256 `971930854131822a1bf8723affcc07fd69cef5bd86956ba2f8d2921e649e3644`. The 1,361 extracted WLL/FLR inputs include uppercase FLR names. `marbletilewhite.flr` has an invalid declared resource length and is refused. These third-party assets and archives are not in the release packages.
- All 501 wall and 859 valid floor catalogs were edited in memory (name, a longer description and price). Every one of their 8,589 stored images remained pixel-identical. Original fixture hashes remained unchanged. An independent Python parser checked four edited wall/floor containers, untouched resource data/translations and rebuilt resource-map offsets/IDs/flags/labels. Pillow independently decoded 24 exported PNGs and 24 BMPs with exact dimensions/pixels. An exported wall flat-texture image was also inspected visually.
- Synthetic format tests cover SPR# 504/1000/1001 in both byte orders, PALT 0/1, SPR2 floor packets, known color/transparency values, STR formats 0/-1/-2/-3, language-specific name/price/description edits, original price spelling, comments, extra strings, tails and duplicate opaque chunks. Oversized old strings, invalid prices, missing catalogs/palettes, protected object definitions and malformed offsets/row packets are refused.
- New portable move-policy tests require a reviewed unchanged identity/attributes/bytes and absent destination, with a recovery backup before mutation and another source/destination check. They exercise stale sources, occupied and late destinations, changes during backup, mismatching copies and a remaining source after a partial move. These are policy tests, not native Windows move results.
- Scanner tests isolate Objects/Walls/Floors extensions in recursive/shallow modes, including uppercase names, while retaining the earlier Unicode/link/cycle/limit tests. Geometry checks cover the mode selector, wall/floor editor and stored-image viewer at compact and large logical sizes. They do not establish real Windows font/DPI behavior.
- `verify_surfaces_windows.cpp` is designed for actual Windows Temp-scoped readonly save/refusal, verified backups/restores, attribute changes, same-volume moves/collision refusal, image export, editor defaults, independent viewers and unchanged original inputs. It accepts a WLL and FLR fixture as read-only inputs. It does not use real preferences or the real backup vault/Recycle Bin. Its successful cross-compilation does not verify execution, Windows sharing/permissions, partial cross-volume moves or GUI behavior.
- Main default stays resizable 800 × 600; creator funnykiddy/AI acknowledgment, optional presets, Vacation Island/Old Town labels and object ID tools remain. Help includes separate wall/floor and file-organization topics and warns that restoring a pre-move backup to the old path can create a second copy. SimWallCat is acknowledged as inspiration without including or loading it.
- **Not run here:** Windows GUI/smoke execution, real Windows save/restore/move/Recycle Bin behavior, Windows 11/Legacy gameplay, Legacy wall/floor price sorting, Microsoft Defender/SmartScreen or signing verification. No source/executable scan result is an antivirus guarantee. The app remains unsigned.

Portable command (external Jendea fixtures are optional and not bundled):

```text
python source/run_tests.py --sanitize --fixtures /path/to/upload --bed /path/to/upload/hsbedtimebed.iff --legacy /path/to/upload --stairs /path/to/upload/8DSsmldungeonstairs.iff --interactions /path/to/upload --image-export /path/to/upload --presets /path/to/upload --object-ids /path/to/upload --id-repair /path/to/upload --surfaces /path/to/combined-jendea-fixtures
```

## Guided object-ID comparison and repair in 1.12

- The scanner exposes Compare / fix after a completed, non-stopped/non-limited scan. Two panes compare names, paths, thumbnails, sizes, modified dates, prices and selected definitions; independent viewer windows remain available. Scanner search does not limit the repair group's full-scope list.
- Direct choices queue a new ID or whole-IFF recycling; Leave unchanged is per-review only. Suggestions retain the first path/resource entry as a documented mechanical keeper rule and remain drafts. No choice is staged on open and no draft is automatically applied. Review/acknowledgement/final confirmation precede a fresh scope/reference audit and writes. All source paths and old/new IDs are shown in the plan.
- Portable sanitizer tests cover keeper/original-ID invariants, conflicting whole-file choices, intentionally skipped groups, draft/review filtering, unique replacement generation, reserved/scanned/pending-ID collisions, stale bytes, overlapping fields and combining changes into one job per IFF.
- Reference tests cover recognised local GUID operands in Test Object Type, Create Object Instance and Set To Next, separate foreign owners' own references, ownerless foreign dependencies, unknown data matches, unsupported script versions, character/internal type restrictions, ambiguous local owners, ignored pixel-pattern matches and saved-house warnings. No behavior script is executed.
- The supplied cart/window fixture pair goes from one matching-ID group to zero across ten definitions. The cart's right-part GUID changes from F7D51E00 to deterministic test value 08AF579A. Independent Python checks verify exactly bytes 460–463 differ and every cart resource-map entry still matches its actual offset, ID, flags and label. All 12 cart rotation/zoom renderings are pixel-identical. Both original uploaded files remain byte-identical.
- The existing full portable regression suite passed with AddressSanitizer and UndefinedBehaviorSanitizer. The GUID inventory's independent decoder now checks 33 definitions across nine supplied IFFs. Prior catalog, interactions, optional presets, image export, rendering, backups, read-only and traversal checks still pass.
- Shared geometry checks cover comparison and review controls down to a compact 744 × 521 logical-pixel client area through 3,824 × 2,101, in addition to the existing 800 × 600 main-window layout. Thumbnail/detail heights contract in small work areas; detail panes scroll. These are mathematical checks, not Windows font-rendering or DPI screenshots.
- A post-confirmation incremental Windows audit re-enumerates the selected scope and validates all previously readable IFF hashes/identities/attributes. Added/missing/changed sources and replacement-ID/reference collisions abort before jobs. Initial omissions remain explicit limitations, not implied verification. Each changed IFF uses the existing verified external backup and temporary-file replacement path, preserving read-only state after opt-in. Saved-lot IFFs are refused for both reassignment and guided whole-file removal.
- Changes are combined by file. Recycling rechecks its kept counterpart and protects ordinary kept files against writes/deletion during removal, captures a recovery copy, then invokes the existing exact-file Recycle Bin guard. A failure or Stop ends the remaining batch while prior committed files stay changed. This is not a multi-file atomic transaction. Reports retain backup paths and uncertain outcomes for review.
- Session undo protects original recovery copies against retention/deletion, verifies their hashes, and checks complete post-repair identities/attributes/bytes or exclusive absent-path creation before restore. Outside edits and late destinations are not overwritten. Backup management releases/reacquires surviving protection for manual management; closing comparison releases it and normal retention applies. Later restoration remains available through Manage backups, subject to retention. Saved houses are never migrated.
- `verify_id_repair_windows.cpp` was cross-compiled with warnings treated as errors. It is designed to check actual Windows Temp-scoped repair/backup/undo, read-only opt-in/preservation, stale identity/source refusal, added/missing IFF audits, simulated missing/reoccupied-path restoration, empty comparison defaults, draft/review/acknowledgement state, separate viewers and cancelled preflight without changing its input fixtures or real preference/backup storage. It does not use the real Recycle Bin. **It was not executed here.** Windows dialogs, filesystem/sharing behavior, the real Recycle Bin, GUI interaction, Defender and Sims Legacy gameplay remain unverified.
- Help now includes 20 embedded topics and describes the reviewed batch workflow, conservative reference handling, explicit scope/FAR/saved-house limitations, undo/retention and all limits. Product version is 1.12.0.0 preview; creator/AI/inspiration credits and fixed December 4, 2026 update date remain intact. The main default size, Vacation Island/Old Town labels, preset format/path and backup format/path are unchanged.

## Read-only object-ID scanner and area labels in 1.11

- Tools → Find object-ID conflicts is available with no object selected. Its independent scope includes a local folder and optional descendants. It does not use the main text filter or automatically scan the game installation. The main window's 800 × 600 default and existing actions remain intact.
- Every supported OBJD contributes its 32-bit GUID, including masters, multi-tile parts and nonvisual definitions. The 16-bit resource ID is kept separate. Synthetic cases exercise all supported versions (136 and 138–142), their minimum lengths, truncated/unknown definitions, unsigned/zero IDs, master/part relationships, orphan/ambiguous families and duplicate active-resource rejection.
- Tests distinguish identical full-file content from different-content matches, repeated GUIDs in a single IFF, and identical-copy subsets inside a mixed group. Zero is not treated as a collision. Definition limits reject the whole over-limit input before adding it. Cancelled/limited scans and unreadable/unsupported entries remain explicit in report status/counts.
- SHA-256 passed empty, abc, million-a and incremental block-boundary vectors. An independent Python hashlib comparison verifies 132 generated digest vectors. SHA-256 is used as a file fingerprint, not a malware or authenticity verdict.
- All **23 OBJD definitions in seven supplied IFFs** were independently compared with raw little-endian GUID/master/sub-index fields by Python. Every reported full-file hash matched hashlib; input fixtures remained byte-identical. The native scan tests and prior editing/rendering/backup/preset tests ran with AddressSanitizer and UndefinedBehaviorSanitizer.
- Independent Python CSV decoding verifies column/row counts, Unicode, multiline/quoted names, unsigned decimal IDs, formula-like text escaping and warning/scope/omission records. Reports include every indexed row regardless of display filter. Export does not write an IFF or recovery copy.
- Shared geometry tests cover scanner scope/search/virtual list, thumbnail/details, viewer/export/help actions and status without overlap at client sizes 744 × 521 through 3,824 × 2,101. These checks do not establish Windows font rendering or actual display scaling.
- Windows IFF reads are split into 256 KB chunks on a UI timer, with a 256 MB per-file limit, read-only handles, linked/final-path checks and post-read identity validation. Viewer snapshots are checked against the scanned full-file hash. Read failures do not stop later files. No ID-changing, automatic reassignment, IFF deletion or attribute-changing command is exposed by the scanner.
- The report adapter restricts destinations to CSV/TXT, asks before replacement, flushes/read-verifies a unique temporary file and rechecks the reviewed destination. New destinations do not replace existing files that arrive later. Temporary cleanup is limited to that export's temporary file.
- `verify_object_ids_windows.cpp` constructs the scanner under a plain window without main-app backup maintenance or an object context. Its temporary-folder cases cover recursive/shallow/cancelled scans, unreadable input, Unicode paths, preserved source attributes/bytes, mixed-copy groups, filtering, viewer access, stale sources, report creation/replacement/locked/read-only/wrong-extension targets and failed-write cleanup. It cross-compiles with warnings as errors but **was not executed here**. Windows dialogs, sharing/commit semantics, actual GUI and Defender remain unverified.
- Vacation Island and Old Town replace the former category labels in editor/preset controls, previews and Help. Their binary offsets (194/198), bits, preset group ordering/version/path and backup storage remain unchanged. The expansion indicator still uses the official expansion title Vacation. About/acknowledgements add Sims Object ID by Antoine Potten as inspiration, without using its binary or source.
- Help now has 19 embedded task topics. Scanner help explains scope, potential rather than proven conflicts, intentional replacements, zero IDs, resource-ID distinctions, limits, export and read-only behavior.

## Standalone preset management in 1.10

- Tools → Manage presets is available without a folder/object selection. Its command executes before the selected-IFF guard and creates a separate blank library-management state. It does not pass selected object bytes or staged editor fields into the manager.
- Management mode shows recipe contents and stored-group metadata, provides New blank preset in place of Save current as, and hides/disables/guards Use selected groups. Existing object-editor mode retains unchecked application scopes and explicit staging/Save object. The function/subfunction group label is now explicit.
- Preset storage, masks and serialization are unchanged; existing version-1.9 recipes remain compatible. No object-ID scanning/editing was added.
- The Windows preset smoke test was extended to construct the manager under a plain window with no object context. It checks blank defaults, hidden/disabled apply controls, loaded recipe scopes, editing Magic Town in a saved custom recipe, resetting a blank draft, no implicit file creation and unchanged IFF/parent editor state. Preference writes are confined to the test Temp folder. It cross-compiles with warnings treated as errors, but was not executed here.
- The portable preset, catalog, interaction, rendering/export, backup, read-only and layout regression suite was rerun with sanitizers. The independent preset IFF checker still verifies unchanged unselected fields/resources and inputs.

## Optional presets, Help/About and product identity in 1.9

- The application/executable and visible windows are named The Sims 1 Catalog Curator. Version metadata and About identify 1.9.0.0 preview, December 4, 2026, funnykiddy and AI-assisted coding. About acknowledges SimCategorizer, blueprint MenuEditor/ObjectViewer and SimOrganizer as inspiration, separately from FreeSO format references and compiler/runtime license notices. It describes a separate, independently developed application rather than a version of those programs.
- Presets start at Current values (no preset), with no groups selected. Choosing a recipe populates a draft only. The popup lets users choose groups and customize proposed values before returning them to the editor. Manual editing remains available before and after use. Only Save object writes IFF content; price, text, disabled/read-only state, images and interactions are outside preset scope.
- The portable model's sanitized tests cover explicit/empty scopes, room-only and coupled buy-mode changes, unselected groups, unknown bits, transitions between category/subcategory masks, missing fields and recognized-category clearing. Custom-library tests cover bounded UTF-8 names, 256-record limits, unique IDs, versioned serialization, empty libraries and malformed/truncated data.
- Seven supplied IFFs were edited in temporary copies. Prior manual price/room edits survive a buy-mode recipe, and later room customization remains possible. An independent Python parser verifies that only the selected primary OBJD's function/subcategory words change during preset use; every other resource/header, language text, script, image, other object and opaque trailer is retained. Resource-map entries are checked. Original fixture bytes remain unchanged.
- Help uses 18 embedded task topics, a scrollable left feature list, search across titles/instructions and a wrapping, scrollable right instruction pane. About is a separate modeless window. Search/topic keys, credit/date/version text and absence of product-rebuild wording are checked in portable tests. Main F1 and context entry points preserve editor state.
- Shared geometry checks cover Help/About, presets and the extra editor button at minimum and large sizes. The preset window is checked down to an 824 x 601 logical-pixel client area (840 x 640 outer minimum). Initial Help/About/preset placement is clamped to the monitor work area. The presets preview and manual category controls fit without overlap; prior main/editor/viewer/backup layouts remain checked. These are mathematical checks, not Windows screenshots or font-rendering tests.
- Custom recipes are saved only through explicit management commands in a separate per-user folder. Damaged libraries remain unchanged and management is disabled while starters stay available. Existing backup storage/schema remain unchanged, preserving access to earlier preview recovery copies without migration or duplication.
- `verify_presets_windows.cpp` cross-compiles with warnings treated as errors. It is designed to check real control defaults, explicit scope/preview/use, parent text/price preservation, post-preset editing, no implicit preference writes, custom-library persistence/rename/delete/conflicts in a new Windows Temp folder and separate Help/About search/credits/date. It never saves its input IFF or uses the real preset folder. **It was not executed here.**
- `DESIGN_NOTES.md` records the web research, source links, design decisions and the limitations of legacy Win32 UX guidance. The implementation is native Win32; no GTK dependency or remote documentation loader was added.

## Image export added in 1.8

- Every object viewer has Export image, using the currently rendered angle, native zoom and stored state. A separate pixel snapshot and name are captured before the save dialog opens, so nested selection updates cannot substitute another image. Window size/panning affect presentation only. Unsupported/empty views disable export. Closing an owner during a nested save/confirmation dialog cancels pending writes and avoids accessing the destroyed viewer state.
- The independent PNG writer preserves straight 8-bit RGBA, with filter None, stored DEFLATE blocks, zlib Adler-32 and PNG CRCs. BMP reuses the existing 24-bit viewer bitmap with its fixed grey background. Dimensions/pixel counts are validated and bounded to 4,096 × 4,096. No codec DLL or external program is used.
- Portable C++ tests ran with AddressSanitizer and UndefinedBehaviorSanitizer. They cover empty/incomplete/out-of-range images, image-only destination extensions, extension selection, filename sanitization and naming of the selected state/zoom/angle. Synthetic 1 × 1, 3 × 2 and 257 × 70 images cover fully transparent, nearly transparent, partial-alpha and opaque pixels, varied colours, row orientation, BMP padding and multiple stored DEFLATE blocks.
- Seven supplied IFFs produced **216 visible state/zoom/angle images**, including multi-tile beds/stairs, seven pumpkin states and the paintings' supported front angles. Empty rear angles remain unavailable. Every original IFF was reread and remained byte-identical.
- Independent Python/Pillow decoding checked **219 PNGs and 219 BMPs** against native source RGBA references. Dimensions and every pixel matched. The checker additionally verified each PNG chunk CRC, zlib/Adler decoding, raw RGBA rows and BMP compositing/orientation/padding.
- Shared geometry tests include every viewer control and the image canvas from minimum client size 650 × 360 through 3,824 × 2,101. The new button and filename fit without overlap. These checks do not establish actual Windows font rendering or display scaling behavior.
- The image save adapter allows PNG/BMP paths on a local drive, reviews regular writable destinations, asks before replacement, then writes/flushes/byte-verifies a temporary image and rechecks the destination before MoveFileEx. A missing destination uses a move without replacement. The operation never invokes the IFF writer or backup store/cleanup functions.
- `verify_image_export_windows.cpp` is designed to check the actual viewer's cached native pixels, frozen snapshots and export availability, plus image creation/replacement, Unicode paths, explicit overwrite protection, changed/late destinations, read-only/locked files, refused IFF/folder paths and failed-write temporary cleanup in a newly created Windows Temp folder. It reads its object fixture and writes no IFF. **The Windows smoke test was cross-compiled, not executed.** Native file-picker behavior, confirmation/cancellation, Windows file operations and actual viewer interaction remain unverified.

## Interaction editor added in 1.7

- The selected primary OBJD's byte-14 table reference selects its local TTAB and matching TTAs. Other local tables remain untouched. Another primary/object family referring to the same table makes the editor read-only; same-family physical child references remain supported. Missing/external tables are explained without modifying shared game data.
- Synthetic C++ tests cover TS1 TTAB versions 4–9, raw fields and version-9 compressed field streams, integer encoding boundaries, unchanged field encodings, no-op byte identity, opaque trailing bytes, protected script/index/join fields, unknown flags, internal motives, unknown modifier protection, invalid custom floats, truncation and count/field budgets. Test fixtures use a separate bit encoder. These tests ran with AddressSanitizer and UndefinedBehaviorSanitizer.
- Table updates retain their original version/compression. Unchanged compressed field bit spans and full trailing bytes are copied exactly. Changes in encoded field widths can change final partial-byte alignment; a no-op keeps the entire original stream. Every output table is reparsed and every field is verified against the requested changes.
- Synthetic multilingual name tests retain comments, tail data, unedited languages and unreferenced strings. The name editor uses the existing catalog-string parser/writer, whose formats 0, -1, -2 and -3 also pass their separate round-trip tests.
- Six supplied fixtures were edited in temporary copies and reopened: `jack.iff`, `hsbedtimebed.iff`, `8DSsmldungeonstairs.iff`, `ShotGun1.iff`, and both aircraft paintings. Test changes cover an English name, the inverse adult-availability bit, autonomy threshold, Fun advertising base/variation and personality. The bed's selected table is 132, rather than its first table 129. Its other tables and inactive stored float bits are retained.
- An independent Python TTAB bit decoder verified each changed value, every untouched field's original encoding, protected links/indexes/unknown fields, all unedited resources in order, all language comments/translations, container/table tails and every resource-map offset/type/ID/flags/label. Combined interaction + price edits were also verified. All seven original input IFFs remain unchanged. `SmallWoodTable1.iff` correctly reports no local menu table.
- Shared layout tests cover the parent editor's additional button and both interaction tabs from minimum client size 884 × 621 through 3,824 × 2,101 logical pixels. Controls fit within the window/tab without overlap. This does not establish actual Windows text rendering or tab navigation.
- `verify_interactions_windows.cpp` is designed to check real popup controls, inverse adult flags, name/threshold/motive staging, validation rollback, no-op Apply, editor-owned viewer cleanup, missing/shared-table disabling, unchanged input IFFs and preservation of unsaved parent text/price/categories plus the initial disk snapshot. It reads the pumpkin fixture and writes no IFFs. The test and existing Windows integration checks cross-compiled with warnings treated as errors; **they were not executed here**.
- Apply changes only the parent editor's working bytes. Save object uses the original disk snapshot and existing verified backup/replacement path; Cancel creates no content write. Actual Windows save/cancel integration and Legacy Collection behavior remain unverified.

## Editor viewer and backup manager in 1.6

- The Tools screenshot item, viewer system-menu screenshot item and custom clipboard-capture function were removed. Native Windows screenshot controls are unaffected.
- The editor has its own View object button. Its popup stores an independent read-only snapshot of the edited object's sprite bytes and primary-object selection; the main viewer still follows the main selection. Editor view actions do not save/stage content or reset the editor's dirty state. Windows ownership closes the editor's popup with its editor. The editor message loop dispatches popup messages separately and handles shutdown without leaving a live window pointing at stack state.
- Portable geometry checks cover the added editor button and backup manager controls at compact and large client sizes. Controls fit without overlap; the larger description and all-languages checkbox checks remain in place. This is mathematical geometry checking, not rendered Windows UI verification.
- Sanitized shared restore-policy tests cover backup revalidation, complete destination snapshot comparisons (existence, volume/file ID, last-write time, size, attributes, bytes), undo-before-replacement ordering, read/undo/commit failures in the model, identical/no-op restores, missing destinations, late arrivals and malformed backups.
- Native Windows backup management scans exact managed names, retains rows with invalid original markers for Restore as/deletion, rejects links, and uses identity-checked handles for deletion. Restore original rechecks its source marker. Existing destinations reuse the verified replacement/undo path; missing destinations use a verified same-directory temporary file and a move without overwrite.
- Backup deletion is incremental on a UI timer with Stop, counts and bounded per-path failure details. Only the approved row snapshot is processed. Empty owned folders are pruned without deleting unknown files. Actual timer/UI interaction and filesystem deletion remain unverified.
- `verify_backup_management_windows.cpp` is an integration test designed to exercise a disposable temporary vault only: restore and undo, read-only preservation, no-op, missing destination, changed review data, locked/replaced backups, a refused ReplaceFile operation, invalid original markers, restore-as and strict deletion scope. If a restore fails with the original still byte-identical, the newly created redundant undo copy is byte-checked and discarded by handle, preserving the selected recovery copy for normal retention. It never selects the real game or Local AppData backup folder.
- `verify_editor_viewer_windows.cpp` is designed to create real main/editor viewer windows, check independent input and unsaved-edit preservation, reuse/reopen behavior and ownership cleanup. It reads a supplied fixture and writes no IFF.
- The application and both new Windows-only tests cross-compile with warnings treated as errors. **The Windows tests were not executed here.** The portable model and layout checks do not verify actual ReplaceFile, file-disposition, popup focus or clipboard behavior.

## Multi-tile nonvisual pads/stubs fixed in 1.5

The supplied `8DSsmldungeonstairs.iff` has ten OBJD definitions: one master, four visible sections and five nonvisual pads/stubs. Previously the renderer required DGRP 0 for the nonvisual pieces, blocking object views and fresh thumbnail generation. The prior thumbnail path could fall back to an existing embedded catalog bitmap; it could not assemble a fresh preview.

- Multi-tile children are excluded from drawing/state enumeration only when their graphic ID, graphic count and dynamic count are all zero and no local DGRP 0 exists. They remain in the file unchanged. Nonzero graphic/count/dynamic declarations still require their graphics; actual DGRP 0, legacy nonzero graphic with zero count, and standalone objects retain their previous handling.
- Synthetic tests cover nonvisual pads, all-nonvisual objects, preserved real DGRP 0 drawing, missing declared graphics/dynamic layers, standalone handling and state-count preservation. Tests ran under AddressSanitizer and UndefinedBehaviorSanitizer.
- All 48 combinations of four stored states, four rotations and three zooms render and match an explicit reference assembled from the known four visible OBJD sections. The 48 referenced dynamic frames (404–407, 12 frames each) were individually decoded and verified fully transparent.
- Near views measure 312 × 388 or 312 × 267 pixels by direction; Medium 156 × 195 or 156 × 134; Far 78 × 98 or 78 × 68. Automatic thumbnail display now uses a fresh render rather than embedded fallback.
- All six catalog BMPs can be generated and embedded into test copies. Every other non-map header and payload is byte-identical, including all ten definitions, scripts, text, palettes, sprites and invisible pieces. Repeated embedding is byte-identical. All 48 views retain identical pixels after embedding.
- Price/room edits round-trip on test copies without changing their rendered pixels. An independent Python parser checks exact changed-resource scope and every output resource-map offset, type, ID, flags and label. All unrelated resources remain byte-identical. A no-op edit returns the original bytes.
- The supplied IFF remains unchanged, SHA-256: `3c7882e7288c1c23b4cb559963e2ef0d0bcc154f7e660baf89f8686cdec6fd64`.

This is verified support for the supplied structure, not a claim that every stair object can be simulated. Visible dynamic layers, external resources and other layouts may still require additional support. Windows UI, file replacement, Defender scanning and in-game behavior remain unverified here.

## Legacy object compatibility fixed in 1.4

The supplied files exposed container-reader restrictions, rather than missing dynamic-sprite initialization:

| Input | Earlier blocker | Checks passed |
| --- | --- | --- |
| `jack.iff` | One terminal `0xA3` byte following the last complete resource | Seven stored states, all 84 state/rotation/zoom views, two catalog BMPs, catalog edit round trips |
| `SmallWoodTable1.iff` | Three distinct `XXXX` entries bearing ID 4096 | All 12 rotation/zoom views, two catalog BMPs, catalog edit round trips |
| `ShotGun1.iff` | Repeated `XXXX` IDs 4107, 4097 and 0 | All 12 rotation/zoom views, one catalog BMP, catalog edit round trips |

- Graphics and catalog reading now share the same bounded container scanner. Each `XXXX` occurrence is retained as opaque data; active resource types still require unique type/ID pairs. Errors for active conflicts identify the type and numeric ID.
- A single terminal `0xA3` byte is tolerated only for IFF 2.5 after at least one complete resource. This is compatibility with the observed file, not a general allowance for arbitrary trailing data. It is preserved verbatim on content saves, even if a text edit changes the preceding length parity. All other one-byte suffixes, multiple padding bytes and other incomplete headers remain rejected.
- Serializer verification compares every non-map resource in sequence, including duplicate `XXXX` entries, normalized chunk lengths, full remaining headers and full payloads. The resource map excludes `XXXX`, as before.
- Sanitized C++ tests and an independent Python parser verified thumbnail embedding and both odd/even-length catalog-text edits. Only intended catalog images, the selected definition/catalog strings and the regenerated map changed in the corresponding tests. Language/comment/tail preservation was checked. No-op edits retain the entire original byte stream.
- The independent parser checked every output map offset, ID, flags and label. All 36 default-state native BMP hashes match baselines captured with the 1.3 sprite renderer before parser changes; jack used a disposable copy with only its final trailer removed for that baseline. All 108 stored views retain identical pixels after thumbnail embedding. Repeated embedding is byte-identical.
- The original three inputs remain unchanged:

```text
0a8c5859cdd11d8607e314973197f2871ddc6deb264acd5599364e43725a85b9  jack.iff
dcfc31163b00c3b422aa0fcfa18fcdbf3f422d1eb8b9bee1d6ed9d75965bcde5  SmallWoodTable1.iff
339b3821bf29e436018b3ae0a9f9f46fce4048e8cd356deffcfb12cd9aa263e1  ShotGun1.iff
```

These are direct portable renderer/data-format tests. Windows GUI interaction, actual Windows replacement and in-game behavior remain unverified. No uploaded IFFs or test-output IFFs are included in the application/source archives.

## Read-only batch checks

- Portable policy tests ran under AddressSanitizer and UndefinedBehaviorSanitizer. They check set/clear results across all 65,536 low-bit attribute combinations, preservation of unrelated bits, and correct use of FILE_ATTRIBUTE_NORMAL when clearing the final flag.
- Batch tests cover stable full-path snapshots, duplicate basenames in separate folders, incremental processing, already-set files, per-file failures/exceptions, cancellation, processed/changed/unchanged/failure counts and bounded failure details.
- The native Windows adapter opens regular IFFs using metadata-only access, rejects directories/reparse points, uses FileBasicInfo through an open handle, and checks the resulting read-only bit and unrelated attributes. It does not request file-data write access or invoke a shell command.
- The application and `verify_readonly_windows.cpp` smoke test cross-compiled successfully with warnings treated as errors. The Windows-only test keeps assertions active even with release compiler settings. It creates disposable temporary files and is designed to check real set/clear operations, unrelated attributes, unchanged bytes and rejected folder/missing/non-IFF paths.
- **The Windows smoke test was compiled, not executed here.** The portable tests use a metadata backend; they do not substitute for a real Windows API/UI integration run.
- The main batch actions are unavailable until a complete, non-truncated folder scan is present. They use all discovered file paths, independently of the visible text filter, and show their scope/count before starting.

The portable format, renderer, backup, folder-scan, attribute-policy, interaction, image-export and shared-layout tests were rerun for version 1.10, including the original paintings, bed, three legacy fixtures and staircase. The checks are included in `run_tests.py`.

## Data and layout tests passed

The portable C++ tests ran with AddressSanitizer and UndefinedBehaviorSanitizer. Independent Python parsers checked output resources and resource-map offsets.

- Catalog strings in formats 0, -1, -2 and -3 round-trip without discarding comments or trailing data. Malformed/truncated records are rejected. Old Pascal-string length limits are enforced.
- Name, price, room flags and an 8,192-character description round-trip on both supplied painting objects. Other languages and comments are preserved. Only the intended primary OBJD bytes, the edited CTSS resource and the rebuilt resource map change. Other resource headers/payloads are unchanged.
- Protected object fields, absent extended fields and shared-text edits are rejected. Multi-primary files can edit a selected primary; ambiguous multi-catalog thumbnail writes are refused.
- All 12 rotation/zoom combinations are checked against distinct synthetic stored sprites and multi-tile positions.
- Both supplied paintings have native view sizes of 28 × 50 at Far, 57 × 99 at Medium and 116 × 198 at Near. Each has two visible and two empty rotations per zoom. Empty wall-object rear views are not invented.
- SPR2 v1000/v1001 and DGRP v20003/v20004 regression cases pass. Missing palettes, unsupported dynamic sprites and malformed files fail without producing writes. Forty deterministic sprite mutations completed without sanitizer errors.
- Each painting receives ten embedded catalog BMP resources. Other resources remain unchanged and every resource-map entry points to the correct resource. Repeated thumbnail embedding is byte-for-byte identical. Missing catalog images and conflicting IDs are handled explicitly.
- IFF 2.0 without a resource map and IFF 2.5 are supported; ambiguous IFF 2.0-with-map files and duplicate active resource IDs are rejected. Opaque `XXXX` entries may share an ID and are preserved in order.
- Backup retention tests cover latest-per-source, 30-day expiry, the 256 MB cap, active-save protection and strict owned-backup filename matching.
- Synthetic FAR v1a/v1b manifest tests cover both filename-length formats and reject invalid/truncated ranges. No user-supplied FAR archive was available for end-to-end archive verification.
- The shared layout code is checked at client widths 784–3,824 and heights 541–2,101 logical pixels. Main controls fit without overlap at the intended 800 × 600 outer size. The editor description area exceeds twice the original area at its minimum size, and the all-languages checkbox receives at least 500 logical pixels of width. These are geometry checks, not rendered Windows screenshots.
- Both input IFF files remain unchanged:

```text
a987088c39a2a7209734af86662b5d59600a7b8c1972879d4d4fb7a0625a31ef  bb_aircraftpainting1.iff
418bc5565500066245bbce299d46484c22ace55da48377ae9bf05daf79dd9028  bb_aircraftpainting2.iff
```

## Empty dynamic layers and stored states

The supplied `hsbedtimebed.iff` was inspected and tested directly. Its three dynamic pillow SPR2 resources (6000–6002) contain 12 fully transparent frames each. The visible bed is drawn by the other stored sprites. The earlier blanket rejection of any nonzero dynamic-sprite count was therefore unnecessary for this file.

- All 36 placeholder frames decode to zero visible pixels.
- All 48 combinations of four stored graphic sets, four directions and three zooms render and match a separately assembled three-tile reference.
- The Near / direction 4 image measures 231 × 262 pixels in all four graphic sets.
- Made, sleeping and unmade graphics differ. Ready and unmade share their visible sprite data in this object, so they look the same.
- Five catalog BMP resources can be embedded. All other non-map resource headers and payloads, including definitions, scripts, palettes, sprites and text, stay byte-identical. Repeating thumbnail embedding is byte-for-byte stable.
- Synthetic cases accept verified empty and unreferenced dynamic ranges, reject visible dynamic layers, reject malformed/truncated empty-looking frames, and reject invalid graphic-state indices.
- The original supplied bed remains unchanged: `bb1f1f1a448a23eb4ecd1d3c6f910d011e916225564af7a5b3fcd8416d69fe98`.

The Stored state dropdown is a read-only browser of existing common tile graphic indices. It does not execute initialization or choose states from game behavior. Windows GUI interaction with the new dropdown remains unverified here.

## Recursive scanning tests passed

The application and portable tests use the same `folder_scan.hpp` traversal code. Tests cover:

- Selecting FolderA discovers IFFs in FolderB/FolderC while shallow mode returns only FolderA's own files.
- Duplicate basenames retain separate full paths; uppercase `.IFF` extensions and Unicode paths work.
- Directory cycles, links leading outside the selected folder and linked files are skipped.
- Scanning proceeds in bounded batches and cancellation prevents further results.
- Refresh reflects deleted files; explicit scan limits stop and report instead of overflowing.

The Windows application uses this code on a UI timer, adds matching results incrementally, and keeps stable item IDs/full paths while sorting or filtering. Its Windows list-view integration, tooltips and long-path behaviour still need GUI testing.

## Static Windows executable checks passed

- AMD64 PE32+ Windows GUI executable.
- ASLR, high-entropy address space and NX flags enabled; no writable executable sections.
- Imports consist of Windows system libraries and the Windows Universal C Runtime. No VB6 runtime or project support DLL dependency.
- No application-source calls for code patching, custom process hooks, remote-process injection or networking were found. The compiler runtime's VirtualProtect/VirtualQuery imports are identified separately in `SECURITY.md`.
- Embedded manifest requests normal user privileges and Windows themed common controls.
- No Authenticode signature is present. **This is not an antivirus assessment.**

## Re-run the checks

Build the Windows executable using Python 3.10+ and Zig 0.14.1:

```text
python source/build.py --zig /path/to/zig
```

Portable tests require a native C++17 compiler. The fixture regression scripts additionally require Pillow. Run on Linux/WSL or another compatible native build environment:

```text
python source/run_tests.py --sanitize --fixtures /path/to/painting-fixtures --bed /path/to/hsbedtimebed.iff --legacy /path/to/three-legacy-fixtures --stairs /path/to/8DSsmldungeonstairs.iff --interactions /path/to/seven-interaction-fixtures --image-export /path/to/seven-object-fixtures --presets /path/to/seven-object-fixtures --object-ids /path/to/nine-object-fixtures --id-repair /path/to/cart-window-fixtures
```

Without `--fixtures`, `--bed`, `--legacy`, `--stairs`, `--interactions` or `--image-export` or `--presets` or `--object-ids` or `--id-repair`, the corresponding synthetic tests still run. The supplied object fixtures are not redistributed. Without sanitizer support, omit `--sanitize`.

Static executable checks require the Python `pefile` package:

```text
python source/verify_binary.py TheSims1CatalogCurator.exe
```

## Windows attribute smoke test

On Windows, with Zig 0.14.1 available, the optional integration test can be built from the package root:

```text
zig c++ -target x86_64-windows-gnu -std=c++17 -O2 -static -municode -DUNICODE -D_UNICODE -DNOMINMAX -DWIN32_LEAN_AND_MEAN source/verify_readonly_windows.cpp -o verify_readonly_windows.exe -luser32 -lole32 -lshell32 -luuid
```

Scan the resulting executable normally before running it. The test uses a newly created directory under Windows Temp, not a game folder. It was not run in this workspace, and no extra test executable is bundled in the download.

API references: [SetFileInformationByHandle](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-setfileinformationbyhandle), [FILE_BASIC_INFO](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-file_basic_info).

## New Windows integration checks

These checks were cross-compiled, **not executed**. From the package root, using Zig 0.14.1 on Windows:

```text
zig c++ -target x86_64-windows-gnu -std=c++17 -O2 -static -municode -DUNICODE -D_UNICODE -DNOMINMAX -DWIN32_LEAN_AND_MEAN source/verify_backup_management_windows.cpp -o verify_backup_management_windows.exe -luser32 -lole32 -lshell32 -luuid
verify_backup_management_windows.exe

zig c++ -target x86_64-windows-gnu -std=c++17 -O2 -static -municode -DUNICODE -D_UNICODE -DNOMINMAX -DWIN32_LEAN_AND_MEAN source/verify_editor_viewer_windows.cpp -o verify_editor_viewer_windows.exe -luser32 -lgdi32 -lole32 -lshell32 -luuid -lcomctl32 -lcomdlg32
verify_editor_viewer_windows.exe path/to/a-readable-object.iff

zig c++ -target x86_64-windows-gnu -std=c++17 -O2 -static -municode -DUNICODE -D_UNICODE -DNOMINMAX -DWIN32_LEAN_AND_MEAN source/verify_interactions_windows.cpp -o verify_interactions_windows.exe -luser32 -lgdi32 -lole32 -lshell32 -luuid -lcomctl32 -lcomdlg32
verify_interactions_windows.exe path/to/jack.iff

zig c++ -target x86_64-windows-gnu -std=c++17 -O2 -static -municode -DUNICODE -D_UNICODE -DNOMINMAX -DWIN32_LEAN_AND_MEAN source/verify_image_export_windows.cpp -o verify_image_export_windows.exe -luser32 -lgdi32 -lole32 -lshell32 -luuid -lcomctl32 -lcomdlg32
verify_image_export_windows.exe path/to/jack.iff

zig c++ -target x86_64-windows-gnu -std=c++17 -O2 -static -municode -DUNICODE -D_UNICODE -DNOMINMAX -DWIN32_LEAN_AND_MEAN source/verify_presets_windows.cpp -o verify_presets_windows.exe -luser32 -lgdi32 -lole32 -lshell32 -luuid -lcomctl32 -lcomdlg32
verify_presets_windows.exe path/to/jack.iff

zig c++ -target x86_64-windows-gnu -std=c++17 -O2 -static -municode -DUNICODE -D_UNICODE -DNOMINMAX -DWIN32_LEAN_AND_MEAN source/verify_object_ids_windows.cpp -o verify_object_ids_windows.exe -luser32 -lgdi32 -lole32 -lshell32 -luuid -lcomctl32 -lcomdlg32
verify_object_ids_windows.exe path/to/jack.iff

zig c++ -target x86_64-windows-gnu -std=c++17 -O2 -static -municode -DUNICODE -D_UNICODE -DNOMINMAX -DWIN32_LEAN_AND_MEAN source/verify_id_repair_windows.cpp -o verify_id_repair_windows.exe -luser32 -lgdi32 -lole32 -lshell32 -luuid -lcomctl32 -lcomdlg32
verify_id_repair_windows.exe path/to/bb_floma_cart4.iff path/to/bb_vinci_window2.iff
```

The backup test uses a newly created Windows Temp tree and a test-only vault passed through the same restoration adapter. The image-export test writes images in a newly created Temp tree. The preset test writes a preference library only in its new Temp tree. Neither uses the real game folder or real Local AppData vault. Viewer/interaction tests open temporary test windows and read their fixture. No test writes an input IFF. No test executable is bundled in the release archives.

Manual Windows checks still needed: open View object from both main and editor, rotate/zoom, retain unsaved editor text across popup opening/closing, and close/reopen the editor. On disposable IFFs/backups, review restore/undo, Restore as, read-only preservation, missing destinations, No on all confirmations, multiple selection, Delete all, Stop, failed deletions and empty-folder cleanup. Verify screenshot commands are absent and ordinary Windows Print Screen works.

## Remaining Windows 11 checks

These are unverified, and should be tried on copies of objects outside the game folder after normal Windows Security scanning:

1. Launch and native text rendering at 100%, 125% and 150% display scaling; resize the main window, editor and viewer; verify label/checkbox clipping, tab navigation and window screenshots.
2. Browse actual game folders with Include subfolders both checked and unchecked, including duplicate filenames. Change scopes while scanning, filter by subfolder, and refresh after an edit/delete. Verify each action targets the displayed full path. Also browse a real FAR v1a/v1b archive. Verify extraction to a fresh filename and unchanged archive bytes.
3. Exercise both Tools read-only actions with Include subfolders checked and unchecked, a nonempty text filter and duplicate filenames. Check the confirmation count and target paths, mixed attributes, already-set files, per-file permission failures, cancellation and the result report. Verify bytes and unrelated attributes remain unchanged.
4. Save catalog changes, reopen the file and inspect it in the game. Confirm translated text, price and sorting behave as intended.
5. Save a thumbnail, reopen the IFF and confirm the new embedded catalog image is visible. Verify the central backup contains the exact previous IFF bytes.
6. Exercise read-only attributes, access-denied folders, a changed source file, a cancelled save and a simulated write failure. Check that errors preserve or clearly identify recovery files.
7. Use a disposable copy and test No, then Yes. Compare both the Recycle Bin restore and the Manage backups restore with the original bytes. Repeat for a protected folder with normal app privileges, canceling and then approving the Windows permission prompt. Check that a mapped or removable drive is refused and that a disabled Recycle Bin on a fixed drive leaves a recoverable file. A report without a returned Recycle Bin item should show a failure and the recovery path if a copy was created.
8. Verify backup migration/retention using disposable backups, including a game folder on another drive.
9. Obtain an actual Microsoft Defender verdict. If flagged, stop and investigate the exact family, filename and hash; do not disable security protection to complete the test.
10. On disposable copies, open Edit interactions from the selected object editor. Change a name in one language and switch languages/interactions/motives/tabs. Verify adult/child/visitor and repeated-queue flags, threshold, attenuation and advertising values survive Apply → Save object → reopen. Keep unsaved parent catalog changes through the popup. Cancel at each level and confirm the disk file remains unchanged. Check the single backup contains the exact original bytes. Verify shared/missing local tables cannot write. Test supported actions in Legacy Collection; enabling an age group does not provide missing animations or script support.
11. Export PNG and BMP from the main, object-editor and interaction-editor viewers. Select different angles/zooms/states; pan/resize and confirm the complete native image is exported. Check transparent PNGs in an image editor and BMPs against the viewer. Test a filename with no extension, uppercase PNG/BMP extensions, both file-type selections, Cancel, No/Yes to replacement, Unicode names, read-only/locked/changed destinations, unavailable rear views selection changes and closing an editor/viewer while the dialog is open. Confirm IFFs, unsaved catalog/interaction edits and backups remain unchanged. FAR and read-only IFF browsing should still permit rendered-image export.

12. Open a fresh editor and confirm no preset applies automatically. Open Presets, choose recipes, check individual groups, customize proposed values, review before/after, use them and continue editing. Close without using to preserve the parent. Cancel the parent to preserve the disk. Save/reopen to verify selected groups, translations, price and interaction edits. Test custom preset save/update/rename/delete, a damaged library, concurrent edits and a read-only preference file using disposable data.
13. Open Help and About from their separate main-menu entries. Check the left feature list, filtering/no results, right-pane scrolling, selection/copy, F1, keyboard focus, resize and closing while editors have unsaved work. Verify About and Windows file properties show the new name/version/date/credit. Verify existing backups remain listed.

14. With no folder/object selected, open Tools → Manage presets. Create a blank recipe, customize a starter copy, update/rename/delete a custom recipe and reopen to verify storage. Confirm recipe groups load as definition metadata and there is no object-apply action. Open an IFF afterward and verify object-editor scopes remain unchecked until chosen, with the normal before/after preview. Check that IFFs and backup storage remain unchanged during standalone management.

No Windows GUI launch, Defender scan, external antivirus submission, in-game play test or Windows file-operation integration test was performed here.
