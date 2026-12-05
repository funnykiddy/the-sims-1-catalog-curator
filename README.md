# The Sims 1 Catalog Curator v1.0.0-prerelease2

An independent Windows x64 application for organizing The Sims 1 objects, walls
and floors. Project by **funnykiddy**, with **AI-assisted coding using OpenAI
ChatGPT / Codex**. The inspiration applications and Sims.exe are not build or
runtime inputs.

This maintenance release improves resource ownership, source readability, UI
module boundaries, developer documentation and repeatable quality checks. Existing
features, backup locations and custom presets remain compatible. See
[CHANGELOG.md](CHANGELOG.md) for release history.

This is an **unsigned prerelease**. Portable tests and cross-compilation do not
establish Windows GUI behavior, game compatibility or an antivirus verdict. Keep
Windows Security enabled; leave a detected build blocked for investigation.

Developer setup and checks: [CONTRIBUTING.md](CONTRIBUTING.md).
Module/ownership contracts: [ARCHITECTURE.md](ARCHITECTURE.md).
Performed checks and limits: [VALIDATION.md](VALIDATION.md).

## What is included

- `TheSims1CatalogCurator.exe`: independent 64-bit Windows GUI, when using the full preview package.
- `source/`: complete application source, build script, format tests and MPL-2.0 license.
- `VALIDATION.md`: checks performed and remaining Windows checks.
- `SECURITY.md`: architecture and security-testing limits.

The separate source-only archive contains no executable, DLL or compiled object file.

## Use

1. Extract the package into a new folder outside the game directory. No installation or administrator privileges are required. Have Windows Security scan the extracted folder before launching the preview.
2. Open `TheSims1CatalogCurator.exe`, then choose **Open folder**. Select your object folder. **Include subfolders** is checked by default, so selecting FolderA also lists IFFs in FolderA\FolderB\FolderC and other descendants. Uncheck it to limit the view to the selected folder. The filter matches filenames and relative folder paths.
3. Select an IFF. If it contains multiple primary objects, use the selected-object dropdown to choose one.
4. Use **Edit object** for name, description, price, disabled state, room and function flags, function subcategories, build mode and the **Lot areas** categories: Downtown, Vacation Island, Old Town, Studio Town and Magic Town. In the lists, click entries to toggle them. No selection means None. **Edit interactions…** opens menu names, availability and autonomy settings for the selected object. Unrecognized bits and fields are preserved.
5. **Save thumbnail** explicitly writes the generated catalog bitmap into the IFF. Browsing and viewing do not change the IFF. A new bitmap is generated from stored sprites; an embedded image is used as a display fallback when static rendering is unavailable.
6. **Delete IFF** asks Yes/No, with No as the default, and shows the full path. Yes moves the entire IFF, including every object it contains, to the Windows Recycle Bin. The application refuses a permanent-delete fallback. Close the game while managing its objects.

The custom screenshot commands were removed in 1.6; use the normal Windows screenshot controls.

The main window starts at **800 × 600** logical pixels and is resizable. At Windows display scaling above 100%, the physical size increases to keep controls readable. The editor starts at 960 × 700, can resize down to 800 × 600, and uses a description box with more than twice the original area at its minimum size. There is no Focus button. There is one expansion indicator.

The indicator reports the highest recognizable expansion-pack check found in the object's scripts. It is evidence of a check, **not proof of the object's minimum expansion requirement**. If none is found, it says the requirement is not determined. The program never executes those scripts.

## Find object-ID conflicts

Choose **Tools → Find object-ID conflicts…**, select a local folder and press **Scan**. **Include subfolders** includes its descendants. The scanner opens standalone IFFs read-only, hashes their complete bytes and indexes every supported OBJD definition, including nonvisual and multi-tile parts. It does not run game scripts. It does not scan inside FAR archives, saved lots or folders outside the chosen scope.

The table groups rows by the **32-bit object GUID**, shown as eight hexadecimal digits. This differs from a resource's 16-bit ID, shown separately in the OBJD column. A matching global GUID is a different issue from the ambiguous active-resource error that can prevent safe editing of a single IFF.

| Finding | Meaning |
| --- | --- |
| Unique in scanned scope | One indexed definition uses this nonzero GUID within this scan. This does not establish uniqueness outside the selected scope. |
| Identical file copies | The files have equal size and full-file SHA-256 fingerprints. |
| Potential conflict: different file content | Different IFF content shares a nonzero GUID. Review the paths and source information; intentional replacements may do this. |
| Potential conflict within one IFF | Multiple definitions inside the same file use the GUID. This is a finding to review, not an automatic repair instruction. |
| Unassigned ID (zero) | Included in the complete inventory; not treated as a conflict. |

**Show matching IDs only** initially shows potential conflicts and identical-copy groups. Uncheck it to browse all IDs. Search accepts hexadecimal/decimal IDs, object names, resource labels and paths. A matching group retains all its rows for comparison. Select a row for its full path, definition, fingerprint and available thumbnail; **View object** opens the primary family's stored angles and zooms. The existing renderer's limitations still apply. If a source changed after scanning, rescan before viewing it. Long names may be shortened in the inventory; the resource ID and complete path identify the definition.

**Scan details** lists scope and omissions. **Export CSV** and **Export text** contain all indexed rows and recorded warnings, irrespective of the current search/display filter. CSV is UTF-8 with a byte-order mark; text cells that could start spreadsheet formulas receive a leading apostrophe. Existing report files require confirmation before replacement. Report export writes only the selected report, not IFFs or content backups.

**Stop scan** retains completed files and marks results as partial. Limits are 100,000 files/directories, 200,000 indexed definitions, 256 MB per IFF and 128 MB per exported report. Linked paths/junctions, unreadable files/entries, unsupported versions and truncated definitions are skipped and reported; up to 2,000 detailed warnings are retained alongside total counts. A finished scan with omissions is not a complete check. Results are snapshots: press Scan again after external changes. Choosing another folder or changing the subfolder scope clears the previous results.

Scanning and inventory export do not modify IFFs or create content backups. **Compare / fix…** opens a separate, explicitly confirmed repair workflow described below. The program cannot determine which potential conflict is intentional.

## Compare and fix object-ID conflicts

After a completed folder scan, choose **Compare / fix…**. The application checks the scanned scope again and indexes direct ID references. Select a group in the left list and choose entries in the **LEFT** and **RIGHT** dropdowns. Larger groups can be compared two entries at a time. The panes show their pictures, names, full paths, file sizes, modified dates, part labels and ID details. **View LEFT/RIGHT object…** opens independent viewers with the existing rotations, zoom levels and stored states. A missing image does not prove an object is defective.

| Choice | Result |
| --- | --- |
| **Keep both: new ID for LEFT/RIGHT** | Queue a replacement for that selected definition's conflicting GUID. Recognised local script references are included where ownership is unambiguous. Other IDs, images, categories and data stay unchanged. |
| **Recycle entire LEFT/RIGHT file** | Queue the whole IFF for removal, including every object/part it contains. Keep the other file. The kept counterpart is revalidated and held against ordinary writes/deletion during recycling. The operation uses the Recycle Bin with no permanent-delete fallback. |
| **Leave unchanged** | Clear this group's queued choices and leave it unchanged for this review. This creates no persistent ignore rule. |
| **Suggest all repairs…** | Prepare draft ID changes for otherwise untouched, eligible groups across the complete scanned scope, independent of the scanner search filter. Existing manual choices and Leave unchanged groups are retained. |

Suggestions keep the **first entry in path/resource order**. That rule does not identify the original, newest or preferable object. Compare the files and review which entry should keep its ID. The plan must retain at least one entry with each ID being repaired, and a kept file cannot also be queued for recycling. Whole-file removal is blocked if the file participates in a group you marked to leave unchanged.

**Mark group reviewed** approves that group's queued choices. **Review plan…** lists every target, old/new ID, included local-reference changes and full file path; its optional button marks all listed choices reviewed. Draft choices are excluded from Apply. **Clear plan** or closing the comparison window discards unapplied choices without writing IFFs. **Export plan…** saves the plan, blocked-case reasons, operation results and backup paths as text.

To apply:

1. Close The Sims. If objects are already placed in houses, preserve a copy of the relevant neighbourhood before testing.
2. If required, explicitly allow read-only repairs; the read-only setting is preserved after ID changes. Ordinary folder/file permissions still apply.
3. Read the acknowledgement and choose **Apply reviewed repairs…**. A final scrolling review lists the reviewed changes to be applied. Cancel leaves files unchanged.
4. Confirmation starts a fresh scope, fingerprint, identity, attribute and reference check. Added, removed or changed files or newly occupied replacement IDs abort the batch for review before writes.
5. Each affected IFF is saved once with a verified external recovery copy. **Stop** ends remaining work; completed files stay changed. A batch is a series of individually protected file operations, not an all-or-nothing transaction.
6. Test both objects in a disposable lot or copied neighbourhood, including saving/reopening that test lot. Close the comparison window to rescan the scanner and main browser.

**Undo this batch…** restores available originals captured by this comparison session. It refuses repaired files changed externally and refuses to overwrite a file that appeared at a recycled path. A repaired file's current contents are backed up before undo; undo of a recycled path recreates the original IFF from its recovery copy. Originals used for session undo are held against retention cleanup while this window is open. Manage backups temporarily releases that protection for explicit management and reacquires available unchanged originals afterward. Closing the comparison window ends session undo protection and normal retention applies. Use **Manage backups…** for later restores and cleanup; these are recent recovery copies, not permanent archives.

Supported automatic reassignment is limited to ordinary, portal/build and food object definitions with an unambiguous primary family. The reference check scans non-graphic resource data for matching literal IDs. Standard BHAV versions 0x8000–0x8002 are checked for documented literal-GUID operands in **Test Object Type**, **Create Object Instance**, and **Set To Next** object/neighbor-of-type searches. A file with one definition owning an ID is treated as the owner of its recognised local script references; those references change with that definition. Other files owning their own single copy retain their own references. References from files with no unambiguous owner, uncertain matches, unsupported script formats, characters/controllers/internal types and saved-lot IFFs are flagged for specialist review rather than guessed at. Saved-house reference matches warn about placed objects; no house data is rewritten.

A replacement ID is generated from a Windows GUID and checked against scanned definitions, recognised reference IDs and pending replacements. This is **uniqueness within the checked scope**, not a claim about every game object. FAR contents, unreadable/omitted files, out-of-scope files and computed or unsupported references remain unverified. Intentional overrides can require their original IDs. Existing houses can retain old part IDs even when the main object ID is unchanged; placed objects may need removal/re-placement. This feature does not migrate saved houses or guarantee game behavior.

The existing scan/file-size limits remain. Additional limits are 4,096 queued choices, 200,000 direct reference matches, 2,000,000 reserved IDs, 64 MB of non-graphic resource data per checked IFF and 16 MB of displayed plan text. Source IFFs remain unchanged until explicit final confirmation. No game executable, behavior script or inspiration application is executed.

## Manage presets without an object

Choose **Tools → Manage presets…** from the main window. No IFF or game folder needs to be selected.

- Select a saved recipe to see its stored groups and values. Here the checkboxes describe the preset definition; they do not apply anything to an object.
- Edit values and use **Save draft as…** to create a custom copy. Select the groups you want that recipe to store.
- **New blank preset** resets the draft. Choose groups and values, then save it under a name.
- **Update custom preset…**, **Rename…** and **Delete…** manage custom recipes. Starter recipes remain available. Custom-library changes use the same verified storage and conflict checks as the editor.
- This manager has no Use selected groups action, cannot capture categories from an object, and cannot change IFFs or backups. Apply recipes through **Edit object → Presets…**, where the before/after preview and explicit **Save object** step remain.

## Optional categorization presets

Open **Edit object → Presets…** when you want a starting point. The window initially shows **Current values (no preset)**, with no category groups checked. Selecting a recipe changes its draft preview only. It does not change the object editor or the IFF.

1. Make any manual adjustments in the object editor before opening Presets.
2. Choose a starter or custom recipe, then select only the groups you want to replace. Function / subfunction groups the function category and its subcategories together.
3. Select a group to customize the proposed values on the right. A manual draft edit explicitly selects that group. Review Current and Proposed below.
4. **Use selected groups** returns those values to the object editor. Keep customizing there if desired.
5. **Save object** writes the IFF through the normal backup and source-change checks. Closing Presets without using the values leaves the object editor unchanged; cancelling the object editor discards all unsaved IFF edits.

Unselected groups and unrecognized flags are retained. Presets do not change names, descriptions, price, disabled/read-only state, thumbnails or interactions. Older objects retain their missing fields. The 22 starter recipes cover common room/buy-mode categories; a separate Clear recognized categories recipe is available for explicit use. Other draft groups start with your current values, so you can customize and include them deliberately.

**Save draft as…** captures the proposed values for the checked groups. **Save current as…** captures the object editor's current values for those groups. **Update custom preset…**, **Rename…** and **Delete…** manage custom recipes; starter recipes are retained and can be adapted by saving a custom copy. Update/delete require confirmation. Preset management saves the separate preset library immediately; it does not write the IFF.

Custom presets are stored in `%LOCALAPPDATA%\The Sims 1 Catalog Curator\presets.ccp`. Opening the window does not create a preset file. Damaged or unsupported custom libraries are left unchanged; starter recipes remain usable and custom-library writes are disabled for that window. Concurrent modifications require reopening the window before saving. No saved recipe becomes a default for another object. The legacy `presets.dat` and SimOrganizer executable are not required or loaded.

## Help and About

Choose **Help → Help / Documentation** or press **F1**. Search by feature or task, select a topic in the scrollable left list, and read its instructions/tips on the right. The instructions wrap and scroll; normal Windows selection/copy controls work. Help can remain open while you work and never commits edits. **Preset help** opens the matching topic from the preset window. Editor/interaction F1 help targets their relevant topic where Windows routes WM_HELP.

**About** is a separate window with the application name, version, last-updated date, Windows x64 target, funnykiddy credit, AI-assisted coding acknowledgement, inspiration credits, license information, independence statement and preview-testing limits. There is no invented support address or project website. See `ACKNOWLEDGEMENTS.md` for the full credits and `DESIGN_NOTES.md` for the researched design rationale.

## Interactions editor added in 1.7

Choose **Edit object → Edit interactions…**. The popup lists the selected object's existing local interactions and has two tabs:

- **Menu and access:** edit a menu name in an existing language; enable or disable adults, children and visitors; allow the same action to be queued repeatedly. Other translations remain unchanged. A displayed English fallback does not create a missing translation.
- **Advanced autonomy:** change the stored autonomy threshold, Auto first select flag, distance attenuation preset/custom value, and advertised motive scores/personality modifiers. Advertised motives affect an action's appeal to autonomous Sims; they do not change how much the action actually satisfies a need. The threshold is a stored integer, not a percentage. Base + variation is the second advertising endpoint; negative variations are retained. Older tables expose only fields they actually store.

**Apply to object editor** stages the changes in memory. It does not write the file. Click **Save object** in the parent editor to save interaction and catalog edits together, using the usual external backup and read-only/source-change checks. Cancel in the interactions popup discards changes made since opening it; Cancel in the parent editor discards all unsaved changes, including applied interaction edits. **View object…** is also available inside the interaction popup.

The editor preserves the selected TTAB version/compression, existing action/check script references, interaction indexes, joining IDs, unknown flags, other tables, language comments and opaque trailing bytes. It supports TS1 TTAB versions 4–9, including version 9 compressed field streams, and existing TTAs name formats 0, -1, -2 and -3. It does not add/delete/reorder interactions or change behavior scripts.

Objects with no supported local interaction table show an explanation. For example, `SmallWoodTable1.iff` has no local table to edit. A table also referenced by another primary object or a different physical object family in the same IFF is shown read-only. Missing/unsupported local name data disables name editing while leaving supported flags available. Shared or external game menus are not modified.

Enabling an age group does not add missing animations or behavior; scripts can still hide or reject the action. Game behavior and the new popup still need Windows/in-game verification. Use disposable copies for initial testing.

## Multi-tile stairs supported in 1.5

The supplied `8DSsmldungeonstairs.iff` now renders as a complete staircase at Far, Medium and Near zoom, with four rotations and four stored graphic states. Generated thumbnails use the assembled visible sections. **Save thumbnail** can embed them into its six catalog BMP resources; browsing and viewing leave the file untouched.

This object contains four visible stair sections and five nonvisual landing pads/upper stubs. The renderer now excludes multi-tile child entries only when they declare graphic ID zero, zero graphic states and no dynamic layers, and no local DGRP 0 exists. It retains those entries unchanged in the IFF. An actual DGRP 0 still draws, and missing declared graphics or visible dynamic layers remain unsupported. This fix is verified for the supplied staircase; other stairs with different graphics or initialization needs may still need additional support.

## Legacy files supported in 1.4

The three supplied objects (`jack.iff`, `SmallWoodTable1.iff` and `ShotGun1.iff`) now pass thumbnail generation and object-view tests at all three zoom levels and all four rotations. The pumpkin also exposes seven stored graphic states.

The previous parser blocked repeated opaque `XXXX` resource entries in the table and shotgun, and one extra terminal `0xA3` byte in `jack.iff`. These are now retained without discarding resource data. Browsing changes no files; explicit thumbnail saves and catalog edits preserve every unrelated resource and the terminal byte. Conflicting IDs for active resources remain blocked with a more specific error. This update does not add script execution or full dynamic-sprite initialization.

## Recursive folders

The folder tree changes the scope being listed. With Include subfolders checked, selecting a folder lists its own standalone IFFs and those below it. Results arrive incrementally, so the application can process input between scan batches. Changing the folder or checkbox cancels the previous scan. Refresh rescans the same scope and attempts to restore the selected file.

Each icon shows the filename and its subfolder where applicable. Hover to see the complete source path; selection also shows that path above the object dropdown. Files with the same name in different folders remain separate items. Edits, thumbnail saves and deletion target the selected full path. Objects are not copied into the parent folder.

Windows junctions/reparse points and file/directory symlinks inside the selected scope are skipped to avoid loops and wandering outside it. Select a linked folder directly with Open folder if you intend to scan that location. Unreadable entries are skipped and counted. The scanner reports if its 100,000-file or 100,000-directory limit is reached. It does not extract IFFs from FAR archives during a folder scan; use Open FAR for those.

## Object viewer

**View object** on the main screen opens a separate window that follows the selected object. The same button inside **Edit object** and **Edit interactions** opens an independent viewer owned by that editor. It leaves unsaved edits in place and closes with the editor. The viewers offer:

- Rotate left/right for the four stored game directions. Arrow keys work when the viewer canvas has focus.
- Far, Medium and Near select the three actual stored sprite zoom levels; keys 1, 2 and 3 or the mouse wheel also select them.
- **Stored state** selects a complete existing graphic set across the object’s tiles, using its resource labels. The bed fixture exposes made, sleeping, unmade and ready sets. This changes the viewer only. Save thumbnail in the main window always uses default graphic state 0.
- Drag to pan a large object. Center resets the pan. Esc closes the viewer.
- **Export image…** saves the current object view as a separate PNG or BMP. It is available in every object viewer.

This renders stored SPR2/DGRP graphics. It does not run BHAVs, animate objects, or reproduce game lighting. Version 1.2 accepts a declared dynamic range when its referenced frames are verified completely transparent, or when the selected graphic set does not reference that range. Visibility flags cannot affect an empty layer. The supplied bed has three such placeholder sprites, each with twelve empty frames, and can now be previewed and have its catalog thumbnails saved.

States containing **visible** dynamic layers still require initialization support and are refused automatically. The check covers all stored directions and zooms for the selected state; a truncated or malformed frame is never accepted as proof of transparency. Missing/external graphics can also prevent rendering. Some wall objects have empty rear views; those views remain empty. Stored states are capped at 64 common tile indices and are not a running game simulation. See `DYNAMIC_RENDERING.md` for the inspected bed and remaining work.

## Image export added in 1.8

Open **View object**, choose the angle, Far/Medium/Near zoom and any stored state, then click **Export image…**. Choose a filename and either PNG or Windows bitmap in the save dialog. The suggested name includes the object, stored state, zoom and angle. If you type a `.png` or `.bmp` extension yourself, it determines the output format.

- **PNG** preserves the rendered colours and transparency, including partially transparent pixels.
- **BMP** saves a 24-bit image against the same fixed light grey background used by the viewer.

Exports contain the complete object at its native pixel dimensions. Panning, window size and cropping by the viewer window do not change the exported image. Names, buttons and other window contents are excluded. Export uses a snapshot of the displayed image, so a main-window selection change while the save dialog is open cannot replace the pending image.

Image export is available from the main viewer and the viewers opened from Edit object or Edit interactions, including supported objects being browsed in a FAR archive or read-only IFF. It creates a separate image file and does not modify the IFF, thumbnail resources, editor changes or backup storage. A view that cannot be rendered, including an empty rear angle, disables export; choose a visible angle/state first.

Existing images require a separate replacement confirmation, with No as the default. Cancel makes no export. A temporary image is written, flushed and byte-verified in the destination folder before it is moved into place. Changed destinations, read-only files and write failures are reported. Successful exports remove the temporary file. Image locations currently require a local drive.

PNG output is lossless and uses stored DEFLATE blocks to keep the build independent of additional codecs. Files can be larger than compression-optimized PNGs. JPEG and the other historical ObjectViewer export formats are not included in this version. There is no background-colour picker or automatic game-folder detection.

## Text and read-only files

Catalog languages are selectable in the editor. Editing one language preserves the others. **Use this name and description for all languages** is a separate checkbox; checking it applies the currently displayed pair to all existing complete language pairs. Comments and extra strings are preserved. Unsupported characters are rejected instead of silently replaced.

The text limit is 65,535 encoded bytes per string; old Pascal-string catalogs retain their 255-byte format limit. Unsupported, missing or shared catalog string tables disable text editing while leaving supported categorization fields available. The application does not add fields absent from an older OBJD resource.

**Read only** controls the IFF's Windows file attribute. If a file is already read-only, uncheck it before saving content changes. Saving a thumbnail requires a writable file. Protected folders can still deny access; errors are reported instead of bypassing permissions.

## Batch read-only attributes

After choosing a folder and letting its scan finish, use **Tools → Clear read-only on all IFFs…** to make its objects writable, or **Tools → Set all IFFs read-only…** to mark them read-only again.

The action follows **Include subfolders**. With it checked, the scope includes every discovered standalone IFF below the chosen folder; unchecked limits it to that folder's own files. The name/path filter does not reduce the batch. The confirmation shows the folder, subfolder setting and total file count, with No as the default. A truncated/incomplete scan cannot start a folder-wide batch. Skipped unreadable entries and links remain excluded.

The batch changes only the Windows read-only attribute. It preserves unrelated attributes and does not read or rewrite the IFF content, edit categories or thumbnails, or create content backups. Files already in the requested state are counted separately. This does not override Windows access permissions; failures or unverified changes are reported by path.

A progress window shows the current file and processed count. **Cancel** stops the remaining files; completed attribute changes stay applied. The result reports updated, already-set and failed/unverified counts, with a selectable/copyable report containing the first 100 failures. FAR archives are not eligible for these actions. Open the object's editor afterward to see its updated Read only checkbox.

## Backups and thumbnails

Before replacing IFF content, the program writes, flushes and byte-verifies the previous file under:

`%LOCALAPPDATA%\SimCategorizer\Backups`

This compatibility location is retained from earlier previews so existing recovery copies remain visible. The new product name does not move, discard or duplicate them.

It then writes and verifies a temporary IFF beside the original, checks that the selected source has not changed, and commits with Windows ReplaceFile. Successful saves remove the temporary file. Backups stay outside the game directory, including when the game is on another drive.

**Manage backups…**, on the main screen and in Tools, opens the backup manager. It lists object names, original paths, local capture dates, sizes and original-file status. Select one row to see its full original/backup paths. Ctrl/Shift selection supports deleting multiple rows.

- **Restore original…** restores a selected backup to its recorded IFF path after confirmation. When an IFF already exists, its current bytes are first saved as the latest undo backup, then the backup is restored. Its read-only setting and other file attributes are preserved. Select the resulting undo backup and restore it to undo that change. If the destination already matches, no replacement or new backup is made.
- **Restore as…** lets you choose another local `.iff` path. It can also recover a backup whose original-path record is unavailable or invalid. A missing destination is created as a new writable IFF. It cannot overwrite a file that appeared after review; existing destinations use the same confirmation and undo protection.
- **Delete selected…** and **Delete all…** permanently remove the selected/listed application-owned backup copies after Yes/No confirmation. This does not delete game IFFs. **Stop** halts remaining deletions; completed deletions remain permanent. The manager reports successes and failures. Delete all is disabled for a listing that hit its size/count limit. Unknown files, linked paths and unrecognized backup names are excluded.
- **Refresh** rescans storage. **Open folder** opens this location in File Explorer for inspection. Empty managed folders are removed after their last backup is manually deleted; folders containing unknown files are retained.

Backups are complete previous IFFs and are intended for recovery from recent edits, rather than permanent archives. Close the game before restoring. The restore dialog shows the exact destination, backup date, whether an existing IFF will be replaced, and whether its read-only state will be retained. If the backup or destination changes during review, the operation aborts for a new review.

Cleanup runs automatically: keep the latest backup per source, expire backups older than 30 days, and cap stored backup bytes at 256 MB. Oldest eligible backups are removed to meet the cap. A backup protecting an active save is protected during that save. Exact-format backups left by the previous preview can be verified and migrated when their folder is opened.

There is no persistent thumbnail cache in this application. The grid's images are kept in memory for the current folder; Refresh reads the files again. Explicitly saved BMP resources remain inside the IFF. Repeated embedding of the same generated image produces identical IFF bytes.

## FAR archives and multiple objects

**Open FAR** supports read-only browsing of uncompressed FAR v1a/v1b entries. **Extract IFF** writes a new standalone IFF to a filename you choose and opens its folder. Extraction does not overwrite an existing file or modify the archive. Direct archive editing/deletion, FAR v3 and compressed-entry decoding are not implemented.

Catalog edits can target a selected primary OBJD without changing other primaries. Shared catalog text is protected. Thumbnail embedding currently requires exactly one primary object because overwriting unrelated catalog images would be unsafe; this includes the two supplied multi-tile painting fixtures, which each have one primary and two tile definitions.

## Build from source

Use Python 3.10+ and the official **Zig 0.14.1** toolchain. The script does not download anything. From the extracted package:

```text
python source/build.py --zig C:\path\to\zig.exe
```

On Linux, use the corresponding path to `zig`. The script cross-compiles for `x86_64-windows-gnu`, compiles the manifest/version resource, links standard Windows libraries and the C++ runtime, and prints a SHA-256. No original application binary or game content is a build input. The output is `TheSims1CatalogCurator.exe` beside this README.

See `VALIDATION.md` for reproducibility and test commands. The source package can be reviewed or built independently without downloading the prebuilt executable.

## Credits

Project by funnykiddy, with AI-assisted coding using OpenAI ChatGPT / Codex. Inspiration: SimCategorizer by James A. Sausville; blueprint MenuEditor and ObjectViewer by Bil Simser; SimOrganizer by Millennium Sims. This is a separate application; the original program executables/support DLLs are not distributed or loaded. FreeSO was consulted for format documentation. See `ACKNOWLEDGEMENTS.md` and `THIRD_PARTY_NOTICES.md`.

## License and references

The source is provided under MPL-2.0; see `source/LICENSE-MPL-2.0.txt`. This is a separate application, not an official release by or affiliation with the creators of the inspiration applications, Maxis or EA. Original game/program binaries, graphics and the supplied custom object fixtures are not redistributed.

Format references used while implementing the data readers include [FreeSO's OBJD/STR/BHAV readers](https://github.com/riperiperi/FreeSO/tree/master/TSOClient/tso.files/Formats/IFF/Chunks), [FreeSO's FAR1 reader](https://github.com/riperiperi/FreeSO/blob/master/TSOClient/tso.files/FAR1/FAR1Archive.cs), and the historical [Sims object-file documentation](https://donhopkins.com/home/TheSimsDesignDocuments/ObjectFileFormat.pdf). The application does not download or depend on these projects at runtime.

For interactions, the primary format references were FreeSO's [TTAB reader](https://github.com/riperiperi/FreeSO/blob/4c6b3e8f5835b228723caea3c9f683c62f244f73/TSOClient/tso.files/Formats/IFF/Chunks/TTAB.cs), [field encoding](https://github.com/riperiperi/FreeSO/blob/4c6b3e8f5835b228723caea3c9f683c62f244f73/TSOClient/tso.files/Formats/IFF/Chunks/IffFieldEncode.cs), and TTAs/OBJD readers at that commit. The old blueprint MenuEditor installer/manual supplied by the user was inspected without executing it to establish the feature scope; its code and binaries are not included or loaded.
