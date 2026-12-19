# The Sims 1 Catalog Curator

An independent Windows x64 application for organizing The Sims 1 objects, walls and floors: edit catalog data, preview objects, find and fix object-ID conflicts, and manage recovery copies safely.

Project by **funnykiddy**, with **AI-assisted coding using OpenAI ChatGPT / Codex**.
Version: `v1.0.0-prerelease6-hotfix2-dev` · License: MPL-2.0 · Release history: [CHANGELOG.md](CHANGELOG.md)

> **Unsigned prerelease.** Portable tests and cross-compilation do not establish Windows GUI behavior, game compatibility or an antivirus verdict. Keep Windows Security enabled and leave a detected build blocked for investigation. Test on disposable copies first, and close the game while managing its objects.

## Contents

- [Features at a glance](#features-at-a-glance)
- [What is included](#what-is-included)
- [Quick start](#quick-start)
- [What changes your files](#what-changes-your-files)
- [Browsing objects](#browsing-objects)
- [Editing an object](#editing-an-object)
- [Categorization presets](#categorization-presets)
- [Interactions editor](#interactions-editor)
- [Object viewer and image export](#object-viewer-and-image-export)
- [Editing angled wall views](#editing-angled-wall-views)
- [Regenerating smaller floor views](#regenerating-smaller-floor-views)
- [Thumbnails](#thumbnails)
- [Find object-ID conflicts](#find-object-id-conflicts)
- [Export Content Inventory](#export-content-inventory)
- [Compare and fix object-ID conflicts](#compare-and-fix-object-id-conflicts)
- [Backups and recovery](#backups-and-recovery)
- [Batch read-only attributes](#batch-read-only-attributes)
- [FAR archives](#far-archives)
- [Limits](#limits)
- [Known limitations](#known-limitations)
- [Troubleshooting](#troubleshooting)
- [Help and About](#help-and-about)
- [Build from source](#build-from-source)
- [Credits, license and references](#credits-license-and-references)

Developer documents: [CONTRIBUTING.md](CONTRIBUTING.md) (setup and checks) · [ARCHITECTURE.md](ARCHITECTURE.md) (module and ownership contracts) · [VALIDATION.md](VALIDATION.md) (checks performed and limits) · [SECURITY.md](SECURITY.md) (architecture and security-testing limits)

## Features at a glance

- Browse standalone IFFs recursively, with filename and folder-path filtering.
- Edit name, description, price, room/function flags, subcategories, build mode and lot areas, and edit object interactions.
- Apply optional categorization presets (22 starters plus your own custom recipes).
- Preview stored SPR2/DGRP graphics at all rotations and zoom levels, and export images as PNG or BMP.
- Explicitly save generated catalog thumbnails into an IFF.
- Scan folders for duplicate 32-bit object GUIDs, then compare objects and apply reviewed repairs.
- Verified external backups, a backup manager and undo for every content change.
- Search across folders and FAR archives, revisit locations and extract several files at once.
- Regenerate angled wall views, import PNGs, and rebuild smaller floor views from Near artwork.
- Export a content inventory CSV for loose files and supported FAR entries.
- Built-in searchable help (**F1**).

Browsing, viewing and scanning never modify IFFs. Saving preserves untouched category fields and the upper byte of every category word.

## What is included

| Item | Description |
| --- | --- |
| `TheSims1CatalogCurator.exe` | The independent 64-bit Windows GUI (full preview package only). |
| `source/` | Complete application source, build script, format tests and MPL-2.0 license. |
| `VALIDATION.md` | Checks performed and remaining Windows checks. |
| `SECURITY.md` | Architecture and security-testing limits. |

The separate source-only archive contains no executable, DLL or compiled object file. The inspiration applications and `Sims.exe` are not build or runtime inputs.

## Quick start

1. **Extract** the package into a new folder outside the game directory. No installation or administrator privileges are needed. Have Windows Security scan the folder before launching.
2. **Open** `TheSims1CatalogCurator.exe` and choose **Open folder**. Select your object folder.
3. **Select** an IFF. If it contains several primary objects, use the selected-object dropdown.
4. **Edit** with **Edit object** (catalog data) or **Edit interactions…** (menus and autonomy). Use **Presets…** inside the editor for a starting point.
5. **Save object** writes the IFF after creating a verified backup. Cancel discards all unsaved changes.
6. **Optionally** use **Save thumbnail** to embed a generated catalog bitmap. This is always explicit.

The main window starts at 800 × 600 logical pixels and is resizable. Windows and controls follow the display scale when moved between monitors. The editor starts at 960 × 700 and can shrink to 800 × 600.

## What changes your files

| Action | Writes to the IFF? | Backup created? |
| --- | --- | --- |
| Browse, filter, view objects, export images | No | n/a |
| Scan for ID conflicts or export a content inventory | No (writes only the chosen report file) | n/a |
| Save object (catalog data, interactions) | Yes | Yes |
| Save thumbnail | Yes | Yes |
| Save wall angles or floor images | Yes (writes the `.wll` or `.flr`) | Yes |
| Apply reviewed ID repairs | Yes | Yes |
| Restore a backup | Yes | Yes (current file saved first, as an undo copy) |
| Clear / set read-only on all IFFs | Windows attribute only | No |
| Delete IFF | Recycles the file | Yes |
| Extract from FAR | Creates new standalone files | n/a |
| Preset management | No (writes the preset library only) | n/a |

Content backups are stored outside the game directory. See [Backups and recovery](#backups-and-recovery).

## Browsing objects

**Back / Forward** (Alt+Left / Alt+Right) revisit folders and archives opened in this session. Curator rereads the source and restores the filter, content type, subfolder setting, visible selections and scroll position where possible. Folder selections return after the scan finishes. Very large selections may restore only the focused file to limit memory use. Missing locations are skipped.

**Search all…** (Ctrl+Shift+F) opens a separate search window. Set a game installation or custom content folder, then add any other content folders. Each folder is scanned recursively, including supported FARs. If a folder is already shown, **Scan all** starts or refreshes the index. Search by filename, full path, archive, object name, description or GUID (decimal or hexadecimal). Open a result to select it in its folder or archive. Use Back to return.

Search covers objects, walls and floors. Each supported object definition has a row, including multi-tile parts that lead to their primary object. Missing text can limit results to paths or resource labels. Search checks the preferred catalog language and up to 4,096 description bytes. The session index holds up to 100,000 rows or 48 million UTF-16 units of text. Stopped or limited scans show partial results. Use **Scan all** after external changes. No index is saved on disk.

### Folders and recursion

Choose **Open folder**. **Include subfolders** is checked by default, so selecting `FolderA` also lists IFFs in `FolderA\FolderB\FolderC` and other descendants. Uncheck it to limit the view to the selected folder. The filter matches filenames and relative folder paths.

- Results arrive incrementally, so the application stays responsive during a scan. Changing the folder or checkbox cancels the previous scan. **Refresh** rescans the same scope and tries to restore the selection.
- Each icon shows the filename and its subfolder. Hover for the full path. Selecting an item also shows the path above the object dropdown.
- Files with the same name in different folders remain separate items. Edits, thumbnail saves and deletion target the selected full path. Objects are never copied into the parent folder.
- Junctions, reparse points and file/directory symlinks inside the scope are skipped to avoid loops and wandering outside it. To scan a linked location, select it directly with **Open folder**. Unreadable entries are skipped and counted.
- Folder scans do not extract IFFs from FAR archives. Use **Open FAR** for those.
- The grid's images are kept in memory for the current folder only; there is no persistent thumbnail cache. **Refresh** rereads the files.

### Expansion-pack indicator

The indicator reports the highest recognizable expansion-pack check found in the object's scripts. It is evidence of a check, **not proof of the object's minimum expansion requirement**. If none is found, it says the requirement is not determined. Scripts are never executed.

### Deleting an IFF

**Delete IFF** asks Yes/No (No is the default) and shows the full path. The app verifies a recovery copy, then asks Windows to recycle the entire file. This requires a supported fixed local drive. The result shows the backup path and confirms the move when Windows returns a Recycle Bin item.

## Editing an object

**Edit object** edits:

- name, description, price and disabled state
- room and function flags, and function subcategories
- build mode
- **Lot areas**: Downtown, Vacation Island, Old Town, Studio Town and Magic Town

Click entries to toggle them. The first checked function in list order determines the subcategories. Changing that function clears the previous subcategory selection. Choose one Build mode entry, including None. Each Away Lot accepts multiple choices. Selecting None clears only that lot.

**Category changes in prerelease6**

The editor and presets use the flag values from SimCategorizer 3.06.0004. There are 42 Buy Mode subcategories across eight functions. Decorative → Plants uses 8 and Buy Mode → Other uses 16. Miscellaneous also offers Pets (32) and Magic (64). In all five Away Lot lists, Miscellaneous uses 128. Build mode uses a single value from 0 (None) to 7 (Pool).

An edit replaces the selected category byte, including any unlisted settings in it. Untouched fields and upper bytes are preserved. Older objects keep their original fields.

**If you used Hotfix 1**, review objects saved with Buy Mode → Other. To change the old value of 128, select Other and save. Opening an object or editing its price leaves the original category bytes intact. Curator interprets 128 in a saved custom preset’s Buy Mode subcategory as Other when applying the recipe. The preset file stays unchanged until you explicitly edit it.

Catalog edits can target a selected primary OBJD without changing other primaries. Shared catalog text is protected.

### Text and languages

- Catalog languages are selectable. Editing one language preserves the others.
- **Use this name and description for all languages** applies the displayed pair to all existing complete language pairs. Comments and extra strings are preserved.
- Unsupported characters are rejected instead of silently replaced.
- Limit: 65,535 encoded bytes per string. Old Pascal-string catalogs keep their 255-byte format limit.
- Unsupported, missing or shared catalog string tables disable text editing but leave categorization fields available.

### Read-only files

**Read only** controls the IFF's Windows file attribute. If a file is already read-only, uncheck it before saving content changes. Saving a thumbnail also requires a writable file. Protected folders can still deny access; errors are reported rather than bypassed. To change many files at once, see [Batch read-only attributes](#batch-read-only-attributes).

## Categorization presets

Presets are optional starting points for categories. They never change names, descriptions, price, disabled/read-only state, thumbnails or interactions.

### Applying a preset to an object

Open **Edit object → Presets…**. It initially shows **Current values (no preset)** with no groups checked. Selecting a recipe only changes the draft preview.

1. Make any manual adjustments in the object editor first.
2. Choose a starter or custom recipe, then check only the groups you want to replace. *Function / subfunction* groups the function category and its subcategories together.
3. Select a group to customize the proposed values on the right. A manual draft edit selects that group. Review Current and Proposed below.
4. **Use selected groups** returns those values to the object editor. Keep customizing there if desired.
5. **Save object** writes the IFF through the normal backup and source-change checks.

Closing Presets without using the values leaves the editor unchanged. Unselected groups are retained. A checked group replaces its category bytes, including any unlisted settings shown in the preview.

The 22 starter recipes cover common room and buy-mode categories. A separate **Clear recognized categories** recipe is available for explicit use. Groups you did not choose start with your current values.

### Managing custom presets

- **Save draft as…** stores the proposed values for the checked groups. **Save current as…** stores the object editor's current values for those groups.
- **Update custom preset…**, **Rename…** and **Delete…** manage custom recipes. Update and delete require confirmation. Starter recipes are retained; save a custom copy to adapt one.
- Changes are saved to the preset library immediately. They never write the IFF.

### Preset manager without an object

Choose **Tools → Manage presets…**. No IFF or game folder needs to be selected.

- Select a recipe to see its stored groups and values. Here the checkboxes describe the preset definition and apply nothing to an object.
- Edit values and use **Save draft as…** to create a custom copy, or use **New blank preset** to start fresh.
- This manager cannot capture categories from an object, has no *Use selected groups* action, and cannot change IFFs or backups. Apply recipes through **Edit object → Presets…**.

### Preset storage

Custom presets are stored in `%LOCALAPPDATA%\The Sims 1 Catalog Curator\presets.ccp`.

- Opening the window does not create a preset file.
- Damaged or unsupported libraries are left unchanged. Starter recipes remain usable and custom-library writes are disabled for that window.
- Concurrent modifications require reopening the window before saving.
- No recipe becomes a default for another object.
- The legacy `presets.dat` and the SimOrganizer executable are not required or loaded.

## Interactions editor

Choose **Edit object → Edit interactions…**. The popup lists the selected object's existing local interactions in two tabs.

**Menu and access**
- Edit a menu name in an existing language. Other translations remain unchanged. A displayed English fallback does not create a missing translation.
- Enable or disable adults, children and visitors.
- Allow the same action to be queued repeatedly.

**Advanced autonomy**
- Change the stored autonomy threshold (a stored integer, not a percentage), the *Auto first select* flag, and the distance-attenuation preset or custom value.
- Edit advertised motive scores and personality modifiers. These affect an action's appeal to autonomous Sims, not how much it actually satisfies a need. Base + variation is the second advertising endpoint; negative variations are retained.
- Older tables expose only the fields they actually store.

**Saving.** **Apply to object editor** stages changes in memory only. Click **Save object** in the parent editor to save interaction and catalog edits together, using the usual backup and source-change checks. Cancel in the popup discards changes made since opening it. Cancel in the parent editor discards everything unsaved, including applied interaction edits. **View object…** is also available in the popup.

**What is preserved.** The selected TTAB version and compression, existing action/check script references, interaction indexes, joining IDs, unknown flags, other tables, language comments and opaque trailing bytes.

**Supported formats.** TS1 TTAB versions 4–9 (including version 9 compressed field streams) and existing TTAs name formats 0, -1, -2 and -3.

**Not supported.** Adding, deleting or reordering interactions, and changing behavior scripts.

**When editing is unavailable.**
- Objects with no supported local interaction table show an explanation.
- A table also referenced by another primary object, or by a different physical object family in the same IFF, is shown read-only.
- Missing or unsupported local name data disables name editing but leaves supported flags available.
- Shared or external game menus are never modified.

Enabling an age group does not add missing animations or behavior; scripts can still hide or reject the action.

## Object viewer and image export

### Opening a viewer

**Grid**, **Walls** and **Adult** toggle independent size references in the viewer. The grid uses 128 × 64 pixels per Near tile. Walls use 232 pixels of Near artwork. The original adult silhouette is an approximate 160-pixel reference. These measurements halve at each smaller zoom. Tile bounds describe drawable parts on the current storey, including any gaps. The shaded rectangle is omitted for unknown or oversized bounds. A cropped sprite uses an estimated base, so a hanging object may appear lower than in game. Guides do not determine placement or routing. **Reset** clears the guides and restores the initial rotation and Near zoom. Exports and catalog thumbnails omit guides.

**View object** on the main screen opens a window that follows the selected object. The same button inside **Edit object** and **Edit interactions** opens an independent viewer owned by that editor. It leaves unsaved edits in place and closes with the editor.

### Controls

| Control | Action |
| --- | --- |
| Rotate left / right | Cycle the four stored game directions. Arrow keys work when the canvas has focus. |
| Far / Medium / Near | Select one of the three stored sprite zoom levels. Keys **1**, **2**, **3** or the mouse wheel also work. |
| Stored state | Select a complete existing graphic set across all tiles, using its resource labels (the bed fixture exposes made, sleeping, unmade and ready sets). Affects the viewer only. |
| Drag / Center | Pan a large object. Center resets the pan. |
| Export image… | Save the current view as PNG or BMP. |
| Esc | Close the viewer. |

**Layers…** lets you toggle dynamic sprites by tile. If a tile has one visible layer in the selected state, Curator shows it automatically. When there are multiple choices on a tile, they start hidden to avoid mixing alternatives. Use **Automatic per tile** to restore these defaults. Choices survive rotation and zoom and reset when you change the object, state or storey. Image exports include the visible layers. The viewer marks these previews as approximate.

The viewer renders stored SPR2/DGRP graphics. It does not run BHAVs, animate objects or reproduce game lighting. Stored states are capped at 64 common tile indices. **Save thumbnail** in the main window always uses default graphic state 0.

### Exporting an image

Click **Export image…**, choose a filename and either PNG or Windows bitmap. The suggested name includes the object, stored state, zoom and angle. A `.png` or `.bmp` extension you type determines the format.

- **PNG** preserves colours and transparency, including partially transparent pixels. It uses stored DEFLATE blocks to avoid extra codec dependencies, so files can be larger than optimized PNGs.
- **BMP** is 24-bit, drawn against the viewer's fixed light grey background.
- Exports contain the whole object at native pixel size. Panning, window size, names, buttons and other window contents do not affect it.
- The export uses a snapshot of the displayed image, so changing the main-window selection while the save dialog is open cannot replace it.
- Available from every viewer, including objects browsed in a FAR archive or read-only IFF. It creates only a separate image file and never touches IFFs, thumbnails, editor changes or backups.
- A view that cannot be rendered (for example an empty rear angle) disables export.
- Replacing an existing image needs a separate confirmation (No is the default). A temporary image is written, flushed and byte-verified in the destination folder before it is moved into place; changed destinations, read-only files and write failures are reported. Destinations must be on a local drive.
- Not included: JPEG and other historical ObjectViewer formats, a background-colour picker, and automatic game-folder detection.

## Editing angled wall views

Choose **Show → Walls**, select a standalone `.wll`, and open **View Wall…**. The angle controls are available from the main window and from **Edit wall**.

| Action | What it stages |
| --- | --- |
| **Regenerate angled views** | Smooths both angles at Far, Medium, and Near using the flat artwork stored in the wall. It uses bicubic sampling and averages the result down to each sprite's original size. |
| **Import angled view…** | Uses a PNG for the selected Left or Right view and zoom. Export that stored view as a PNG template, then keep its dimensions and make the art opaque inside the wall outline. Repeat for each angle and zoom you want to change. |
| **Import + scale…** | Uses one Near PNG for the selected Left or Right side. Export the Near view as a template. The Curator imports that image at Near and uses bicubic downsampling to generate Medium and Far for the same side, fitting each stored outline. |

The viewer shows **Original** and **Preview** side by side for staged views. The preview shows the colours available in the existing palette and the original transparent outline. **Discard** clears the staged edits.

- From the main window, **Save angles…** confirms the full path and checks the source again before replacing the wall with a verified backup.
- From **Edit wall**, choose **Apply angles**, then **Save** in the editor to write the staged images and catalog edits together with one backup.

Curator reads SPR# wall sprite versions 504, 505, 1000 and 1001. Saving a supported wall keeps its original sprite version. For version 505 walls with standard zero-padded angled views, Curator masks the triangular margins while keeping palette colour zero visible inside the artwork.

Regeneration requires the usual sizes for all six angle sprites and a complete 128 × 232 flat texture in the Near sprite. Import also works on supported angle canvases whose unusual outlines prevent regeneration. The wall keeps its flat and corner views, catalog text, palette, and other resources. Straight joins can retain a visible pattern seam.

## Regenerating smaller floor views

Open **View Floor…** for a standalone `.flr`, choose a stored frame, and click **Regenerate smaller views**. The Curator uses that frame's stored Near artwork to regenerate its Medium and Far images with bicubic downsampling. The existing palette, transparency, depth, and sprite placement are retained. The frame needs local SPR2 images at all three zooms. Compare the Original and Preview, then choose **Save images…**. If you opened the viewer from **Edit floor**, choose **Apply images**, then **Save** in the editor.

## Thumbnails

**Save thumbnail** explicitly writes the generated catalog bitmap into the IFF. Browsing and viewing never change it.

- A new bitmap is generated from stored sprites. When static rendering is unavailable, Curator looks for an embedded image matching the selected object’s catalog ID. It can also use a single catalog image in a single-object file. Dynamic objects without a matching image can show an estimated preview.
- Embedding the same generated image repeatedly produces identical IFF bytes.
- Thumbnail embedding requires exactly one primary object, because overwriting unrelated catalog images would be unsafe. This includes the two supplied multi-tile painting fixtures, which each have one primary and two tile definitions.
- Multi-tile objects use their assembled visible sections. For example, the supplied `8DSsmldungeonstairs.iff` renders as a complete staircase at Far, Medium and Near zoom, with four rotations and four stored graphic states, and can embed thumbnails into its six catalog BMP resources.

## Find object-ID conflicts

Choose **Tools → Find object-ID conflicts…**, select a local folder and press **Scan**. **Include subfolders** includes descendants.

The scanner opens standalone IFFs read-only, hashes their complete bytes and indexes every supported OBJD definition, including nonvisual and multi-tile parts. It does not run game scripts, and does not scan inside FAR archives, saved lots or folders outside the chosen scope.

Rows are grouped by the **32-bit object GUID** (eight hexadecimal digits). This differs from a resource's 16-bit ID, shown separately in the OBJD column. A matching global GUID is a different issue from the ambiguous active-resource error that can prevent safe editing of a single IFF.

### Findings

| Finding | Meaning |
| --- | --- |
| Unique in scanned scope | One indexed definition uses this nonzero GUID in this scan. This does not establish uniqueness outside the scope. |
| Identical file copies | The files have equal size and full-file SHA-256 fingerprints. |
| Potential conflict: different file content | Different IFF content shares a nonzero GUID. Review paths and source information; intentional replacements may do this. |
| Potential conflict within one IFF | Multiple definitions in one file use the GUID. Review it; it is not an automatic repair instruction. |
| Unassigned ID (zero) | Part of the inventory; not treated as a conflict. |

### Using the results

- **Show matching IDs only** initially shows potential conflicts and identical-copy groups. Uncheck it to browse all IDs.
- Search accepts hexadecimal or decimal IDs, object names, resource labels and paths. A matching group keeps all its rows for comparison.
- Select a row for its full path, definition, fingerprint and available thumbnail. **View object** opens the primary family's stored angles and zooms (existing renderer limits apply). If a source changed after scanning, rescan first.
- Long names may be shortened in the inventory; the resource ID and complete path identify the definition.
- **Scan details** lists the scope and omissions.
- **Export CSV** and **Export text** contain all indexed rows and recorded warnings, regardless of the current search or display filter. CSV is UTF-8 with a byte-order mark; text cells that could start spreadsheet formulas get a leading apostrophe. Replacing an existing report needs confirmation. Export writes only the selected report.
- **Stop scan** keeps completed files and marks results as partial.
- Skipped items (linked paths and junctions, unreadable files or entries, unsupported versions, truncated definitions) are reported. Up to 2,000 detailed warnings are kept alongside total counts. A finished scan with omissions is not a complete check.
- Results are snapshots: press **Scan** again after external changes. Choosing another folder or changing the subfolder scope clears the previous results.

Scanning and exporting never modify IFFs or create content backups. The program cannot determine which potential conflict is intentional. To resolve conflicts, use **Compare / fix…**.

## Compare and fix object-ID conflicts

After a completed scan, choose **Compare / fix…**. The application rechecks the scanned scope and indexes direct ID references.

### Comparing

Select a group in the left list, then choose entries in the **LEFT** and **RIGHT** dropdowns (larger groups are compared two at a time). The panes show pictures, names, full paths, file sizes, modified dates, part labels and ID details. **View LEFT/RIGHT object…** opens independent viewers. A missing image does not prove an object is defective.

### Repair choices

| Choice | Result |
| --- | --- |
| **Keep both: new ID for LEFT/RIGHT** | Queues a replacement GUID for the selected definition. On apply, Curator updates the definition and any recognised script references it can confidently match to it in the same IFF. Other IDs, images, categories and data are unchanged. |
| **Recycle entire LEFT/RIGHT file** | Queues the whole IFF for removal, including every object and part it contains. The kept counterpart is revalidated and held against ordinary writes and deletion during recycling. Uses the Recycle Bin with no permanent-delete fallback. |
| **Leave unchanged** | Clears this group's queued choices for this review. Creates no persistent ignore rule. |
| **Suggest all repairs…** | Drafts ID changes for untouched, eligible groups across the whole scanned scope, independent of the scanner search filter. Existing manual choices and *Leave unchanged* groups are kept. |

**About suggestions.** Suggestions keep the *first entry in path/resource order*. That rule does not identify the original, newest or preferable object, so compare the files yourself. The plan must keep at least one entry for each ID being repaired, and a kept file cannot also be queued for recycling. Whole-file removal is blocked if the file takes part in a group marked *Leave unchanged*.

### Reviewing a plan

- **Mark group reviewed** approves that group's queued choices.
- **Review plan…** lists every target, old/new ID, included local-reference changes and full file path. Its optional button marks all listed choices reviewed. Draft choices are excluded from Apply.
- **Clear plan** or closing the comparison window discards unapplied choices without writing IFFs.
- **Export plan…** saves the plan, blocked-case reasons, operation results and backup paths as text.

### Applying repairs

1. Close The Sims. If objects are already placed in houses, keep a copy of the relevant neighbourhood before testing.
2. If required, explicitly allow read-only repairs. The read-only setting is preserved after ID changes; ordinary folder and file permissions still apply.
3. Read the acknowledgement and choose **Apply reviewed repairs…**. A final scrolling review lists the changes. Cancel leaves files unchanged.
4. Confirmation starts a fresh scope, fingerprint, identity, attribute and reference check. Added, removed or changed files, or newly occupied replacement IDs, abort the batch for review before any writes.
5. Each affected IFF is saved once with a verified external recovery copy. **Stop** ends remaining work; completed files stay changed. A batch is a series of individually protected file operations, **not an all-or-nothing transaction**.
6. Test both objects in a disposable lot or copied neighbourhood, including saving and reopening that lot. Close the comparison window to rescan the scanner and main browser.

### Undoing a batch

**Undo this batch…** restores available originals captured by this comparison session.

- It refuses repaired files changed externally, and refuses to overwrite a file that appeared at a recycled path.
- A repaired file's current contents are backed up before undo. Undoing a recycled path recreates the original IFF from its recovery copy.
- Originals used for session undo are held against retention cleanup while the window is open. **Manage backups…** temporarily releases that protection and reacquires available unchanged originals afterward. Closing the comparison window ends session protection, and normal retention applies.
- For later restores and cleanup, use [Manage backups…](#backup-manager). These are recent recovery copies, not permanent archives.

### What can be repaired automatically

Automatic reassignment is limited to ordinary, portal/build and food object definitions with an unambiguous primary family.

- The reference check scans non-graphic resource data for matching literal IDs.
- Standard BHAV versions 0x8000–0x8002 are checked for documented literal-GUID operands in **Test Object Type**, **Create Object Instance** and **Set To Next** object/neighbor-of-type searches.
- A file whose single definition owns an ID is treated as the owner of its recognised local script references, and those change with the definition. Other files owning their own single copy keep their own references.
- Flagged for specialist review rather than guessed at: references from files with no unambiguous owner, uncertain matches, unsupported script formats, characters, controllers, internal types and saved-lot IFFs.
- Saved-house reference matches warn about placed objects. No house data is rewritten.

### Replacement ID guarantees

A replacement ID is generated from a Windows GUID and checked against scanned definitions, recognised reference IDs and pending replacements. This is **uniqueness within the checked scope**, not a claim about every game object.

- Unverified: FAR contents, unreadable or omitted files, out-of-scope files, and computed or unsupported references.
- Intentional overrides can require their original IDs.
- Existing houses can retain old part IDs even when the main object ID is unchanged, so placed objects may need removal and re-placement.
- Saved houses are not migrated and game behavior is not guaranteed.

Source IFFs remain unchanged until the explicit final confirmation. No game executable, behavior script or inspiration application is executed.

## Backups and recovery

### How saves are protected

Before replacing IFF content, the program writes, flushes and byte-verifies the previous file under:

`%LOCALAPPDATA%\The Sims 1 Catalog Curator\Backups`

Curator moves existing backups from `%LOCALAPPDATA%\SimCategorizer\Backups` when it opens the backup folder. If both locations contain backups, Curator moves the recognised copies it can safely match and gives conflicting filenames distinct names. Copies Windows cannot move stay in the previous folder for a later retry. Backups are stored outside the game directory, including when the game is on another drive.

It then writes and verifies a temporary IFF beside the original, checks that the source has not changed, and commits with Windows ReplaceFile. Successful saves remove the temporary file.

### Backup manager

Open **Manage backups…** from the main screen or the Tools menu. It lists object names, original paths, local capture dates, sizes and original-file status. Select a row to see its full original and backup paths. Ctrl/Shift selection supports multi-row deletion.

| Button | What it does |
| --- | --- |
| **Restore original…** | Restores the backup to its recorded IFF path after confirmation. If an IFF exists, its current bytes are first saved as the latest undo backup. Read-only state and other attributes are preserved. Restore the resulting undo backup to undo the change. If the destination already matches, nothing is replaced and no backup is made. |
| **Restore as…** | Restores to another local `.iff` path. Also recovers a backup whose original-path record is missing or invalid. A missing destination is created as a new writable IFF. It cannot overwrite a file that appeared after review; existing destinations use the same confirmation and undo protection. |
| **Delete selected…** / **Delete all…** | Permanently removes selected or listed application-owned backup copies after Yes/No confirmation. Never deletes game IFFs. **Stop** halts remaining deletions (completed ones stay permanent). Delete all is disabled for a listing that hit its size or count limit. Unknown files, linked paths and unrecognized backup names are excluded. |
| **Refresh** | Rescans storage. |
| **Open folder** | Opens the backup location in File Explorer. Empty managed folders are removed after their last backup is deleted; folders with unknown files are kept. |

The restore dialog shows the exact destination, backup date, whether an existing IFF will be replaced and whether its read-only state will be retained. If the backup or destination changes during review, the operation aborts for a new review. Close the game before restoring.

### Retention

Backups are complete previous IFFs meant for recovery from recent edits, not permanent archives.

- Cleanup keeps the oldest available and newest backup for each original path, plus up to two intermediate copies.
- Intermediate copies become eligible after 30 days, or when the vault exceeds its 256 MB budget. The oldest, newest and active recovery copies take priority over the budget.
- Saves and moves prune the affected path, with occasional sweeps of the full vault.
- Exact-format backups from a previous preview can be verified and migrated when their folder is opened.

## Batch read-only attributes

After choosing a folder and letting its scan finish, use **Tools → Clear read-only on all IFFs…** to make objects writable, or **Tools → Set all IFFs read-only…** to mark them read-only again.

- The scope follows **Include subfolders**: checked means every discovered standalone IFF below the folder; unchecked means only that folder's files. The name/path filter does not reduce the batch. Skipped unreadable entries and links stay excluded.
- A truncated or incomplete scan cannot start a folder-wide batch.
- The confirmation shows the folder, subfolder setting and total file count, with No as the default.
- Only the Windows read-only attribute changes. Unrelated attributes are preserved; IFF content, categories and thumbnails are not read or rewritten, and no content backups are made. Windows access permissions are not overridden.
- A progress window shows the current file and count. **Cancel** stops remaining files; completed changes stay applied.
- The result reports updated, already-set and failed/unverified counts, with a selectable, copyable report of the first 100 failures.
- FAR archives are not eligible. Reopen an object's editor afterward to see its updated Read only checkbox.

## Export Content Inventory

Choose **Tools → Export Content Inventory…**, choose the installation or content
folder, and select the content types to include. **Include subfolders** and
**Include FAR archives** are on by default. Click **Scan**, review the counts and
warnings, then click **Save CSV…**. A stopped or limited scan is marked partial.
The scan opens files read-only and writes only the CSV you choose to save.

The CSV includes supported object definitions with their GUID and OBJD resource
ID, walls and floors, and individual skin textures, meshes, and definitions.
Skin BMPs are identified by skin folders or dedicated skin and texture archives.
Each row includes the relative source path, size, and SHA-256. Identical loose and
packed files have the same hash. Loose files have a file modified timestamp;
packed files have an entry name and the archive modified timestamp. The timestamp
columns use UTC. Unsupported archives and unreadable entries are reported.

To compare game editions, save a CSV for each installation. Match object rows by
GUID and use the hash to check for identical IFFs. For a before-and-after install
comparison, match relative paths and archive entry names to see which files were
added or changed. A changed hash identifies a change in file contents. The CSV
describes the files on disk and leaves in-game load order to the game.

## FAR archives

**Open FAR** supports read-only browsing of uncompressed FAR v1a/v1b entries.

- Entries with mismatched lengths are listed with an error and are unavailable for preview or extraction.
- The **Object … of …** dropdown switches between primary definitions inside one IFF. View them without extracting. Extraction always copies the complete file.
- **Extract file…** keeps the single-file Save As workflow and opens the destination folder.
- Select multiple entries with Ctrl, Shift or Ctrl+A, choose **Extract … files…** and pick one folder. Curator keeps filenames and discards internal folder paths. Choose automatic numbering or skip duplicate names. Existing files are preserved.
- Each new file is verified byte for byte. Cancellation stops between entries and keeps completed copies. The summary includes the first renames, skips and failures. The archive stays open.
- Archive content cannot be edited; only standalone files are supported for editing.

## Limits

| Area | Limit |
| --- | --- |
| Folder scans (browser and conflict scanner) | 100,000 files/directories |
| Indexed object definitions | 200,000 |
| IFF file size scanned | 256 MB each |
| Exported report size | 128 MB |
| Detailed scan warnings retained | 2,000 (total counts are kept) |
| Queued repair choices | 4,096 |
| Direct reference matches | 200,000 |
| Reserved IDs | 2,000,000 |
| Non-graphic resource data per checked IFF | 64 MB |
| Displayed plan text | 16 MB |
| Stored states (common tile indices) | 64 |
| Catalog string length | 65,535 encoded bytes (255 bytes for old Pascal-string catalogs) |
| Backup vault budget | 256 MB (see [Retention](#retention)) |

## Known limitations

- **Dynamic layers.** Curator can preview and export estimated layer combinations. **Save thumbnail** still requires a verified static render. Objects with transparent or unused dynamic sprites remain eligible if all required frames pass strict validation. See [dynamic rendering](DYNAMIC_RENDERING.md).
- **Missing or external graphics** can prevent rendering. Some wall objects have empty rear views, and those stay empty. See `DYNAMIC_RENDERING.md` for the inspected bed and remaining work.
- **Multi-tile children.** The renderer excludes multi-tile child entries only when they declare graphic ID zero, zero graphic states and no dynamic layers, and no local DGRP 0 exists. They are retained unchanged in the IFF. An actual DGRP 0 still draws; missing declared graphics can prevent rendering. The fix is verified for the supplied staircase (four visible sections plus five nonvisual landing pads and upper stubs); other stairs may need additional support.
- **Interactions** cannot be added, deleted or reordered, and behavior scripts are not editable.
- **FAR archives** are read-only, and only uncompressed v1a/v1b entries are supported.
- **Windows verification is outstanding.** Game behavior, the new popups and the GUI still need Windows and in-game verification. See [VALIDATION.md](VALIDATION.md).

## Troubleshooting

| Problem | What to try |
| --- | --- |
| Cannot save: file is read-only | Uncheck **Read only** in the editor, or use **Tools → Clear read-only on all IFFs…**. Folder permissions can still block saving. |
| Error mentions a junction or symbolic link | Open the actual folder directly with **Open folder**. The error names the folder to check. |
| Files in a linked folder are missing from the list | Links inside the scope are skipped by design. Select the linked folder directly. |
| Text editing disabled | The catalog string table is missing, unsupported or shared with another object. Categorization fields remain available. |
| Interactions shown read-only | The table is shared with another primary object or physical family, or has no supported local data. |
| "Ambiguous active resource" error | A single IFF has conflicting resources; this is different from a global GUID conflict found by the scanner. |
| Object will not render, or export is disabled | Try another angle, zoom or stored state. Check **Layers…** for hidden choices. Some rear views are empty. |
| Scan finished but marked partial | You stopped it, or limits and skipped files applied. Check **Scan details**, then rescan. |
| Scan results seem stale | Results are snapshots. Press **Scan** again after external changes. |
| Need to undo a save | Open **Manage backups…** and restore the latest backup. |
| Antivirus flags the build | This prerelease is unsigned. Leave a detected build blocked and investigate. |

## Help and About

Choose **Help → Help / Documentation** or press **F1**. Search by feature or task, select a topic in the left list and read the instructions on the right. Text wraps and scrolls, and normal Windows selection and copy work. Help can stay open while you work and never commits edits. **Preset help** opens the matching topic from the preset window, and editor and interaction F1 help targets their relevant topic where Windows routes `WM_HELP`.

**About** is a separate window showing the application name, version, last-updated date, Windows x64 target, AI-assisted coding acknowledgement, inspiration credits, license information, independence statement and preview-testing limits. See `ACKNOWLEDGEMENTS.md` for full credits and `DESIGN_NOTES.md` for the design rationale.

## Build from source

Requirements: Python 3.10+ and the official **Zig 0.14.1** toolchain. The script does not download anything.

```text
python source/build.py --zig C:\path\to\zig.exe
```

On Linux, use the corresponding path to `zig`. The script cross-compiles for `x86_64-windows-gnu`, compiles the manifest and version resource, links standard Windows libraries and the C++ runtime, and prints a SHA-256. The output is `TheSims1CatalogCurator.exe` beside this README. No original application binary or game content is a build input.

See [VALIDATION.md](VALIDATION.md) for reproducibility and test commands, and [CONTRIBUTING.md](CONTRIBUTING.md) for developer setup. The source package can be reviewed or built independently of the prebuilt executable.

## Credits, license and references

**Credits.** Project by funnykiddy, with AI-assisted coding using OpenAI ChatGPT / Codex. Inspiration: SimCategorizer by James A. Sausville; blueprint MenuEditor and ObjectViewer by Bil Simser; SimOrganizer by Millennium Sims. FreeSO was consulted for format documentation. See `ACKNOWLEDGEMENTS.md` and `THIRD_PARTY_NOTICES.md`.

**Independence.** This is a separate application, not an official release by or affiliated with the creators of the inspiration applications, Maxis or EA. The original program executables and support DLLs are not distributed or loaded. Original game and program binaries, graphics and the supplied custom object fixtures are not redistributed.

**License.** MPL-2.0. See `source/LICENSE-MPL-2.0.txt`.

**Format references** (used while implementing the readers; nothing is downloaded or required at runtime):

- [FreeSO OBJD/STR/BHAV readers](https://github.com/riperiperi/FreeSO/tree/master/TSOClient/tso.files/Formats/IFF/Chunks)
- [FreeSO FAR1 reader](https://github.com/riperiperi/FreeSO/blob/master/TSOClient/tso.files/FAR1/FAR1Archive.cs)
- [Historical Sims object-file documentation](https://donhopkins.com/home/TheSimsDesignDocuments/ObjectFileFormat.pdf)
- For interactions: FreeSO's [TTAB reader](https://github.com/riperiperi/FreeSO/blob/4c6b3e8f5835b228723caea3c9f683c62f244f73/TSOClient/tso.files/Formats/IFF/Chunks/TTAB.cs), [field encoding](https://github.com/riperiperi/FreeSO/blob/4c6b3e8f5835b228723caea3c9f683c62f244f73/TSOClient/tso.files/Formats/IFF/Chunks/IffFieldEncode.cs), and the TTAs/OBJD readers at that commit. The old blueprint MenuEditor installer and manual supplied by the user were inspected without executing them to establish feature scope; its code and binaries are not included or loaded.
