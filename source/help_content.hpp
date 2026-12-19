/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include "version.h"
#include <string>
#include <vector>
#include <algorithm>
namespace sccuratorhelp {
struct Topic {
    const char *key, *title, *text;
};
// clang-format off
inline const std::vector<Topic> topics = {
    {"start",
     "Getting started",
     R"(1. Extract the application into a folder outside the game directory.
2. Open your object folder with Open folder. Include subfolders is on initially.
3. Select an IFF and, if needed, choose the object inside that file.
4. Open Edit object to change its catalog information. Save object commits your changes.

Tip: Close The Sims while editing or deleting its objects. Try new operations on disposable copies first. Browsing, Help and About do not change IFF content.)"},
    {"folders",
     "Browse folders and find objects",
     R"(1. Choose Open folder, then select the folder you want to manage.
2. Choose Objects, Walls or Floors. Keep Include subfolders checked to find that type in all folders below it. Uncheck it for that folder alone.
3. Use the filter to search filenames and relative paths. Hover a result to see its full path.
4. Press F5 or Refresh after changes made outside the application.

Tips: Identical filenames in different folders remain separate objects. The scan runs in batches. Linked files and junctions are skipped. If a scan limit is reported, choose a smaller scope. The filter does not reduce a folder-wide read-only batch.)"},
    {"catalog",
     "Edit catalog information",
     R"(1. Select the intended object, then choose Edit object.
2. Change its name, description, price or categories. Choose a catalog language to edit that translation.
3. Use the category tabs for rooms/buy mode, build mode and Lot areas (Downtown, Vacation Island, Old Town, Studio Town and Magic Town). The first checked function in list order determines the subcategories. Changing that function clears the old subcategory selection. Select one Build mode entry. For each lot, choose any combination or select None to clear it. An edit replaces the selected field’s category byte, including unlisted settings.
4. Save object writes the IFF and keeps a recovery copy outside the game folder. Cancel discards all unsaved changes.

Tips: Other languages remain unchanged unless you deliberately check Use this name and description for all languages. Unsupported or shared catalog text is unavailable for editing. Fields absent from older objects are not added.)"},
    {"presets",
     "Optional categorization presets",
     R"(Presets are optional starting points. No preset is selected or applied to an object automatically.

1. In Edit object, make any manual adjustments you want, then open Presets.
2. Choose a starter or custom preset. Select only the category groups you want to replace.
3. Select a group to customize its proposed values. Review Current and Proposed in the preview.
4. Use selected groups returns those values to the object editor. Continue customizing there if you wish.
5. Save object is the step that writes the IFF. Close in Presets leaves the object editor unchanged.

To manage recipes without selecting an object, choose Tools > Manage presets. Select a recipe to see which groups it stores, edit values and use Save draft as, Update custom preset, Rename or Delete. New blank preset starts an empty draft. Stored-group checkboxes here describe the recipe, not changes to an object. This manager cannot apply values to an IFF.

In an object editor, Function / subfunction groups function categories and their subcategories together. Click a group name to display its values; check its box to include it.

Save draft as stores your proposed values as a custom preset. Save current as stores the object editor's current category values. Both use the groups you selected. Update, Rename and Delete affect custom presets only. Starter recipes remain available; save a custom copy to adapt one.

Tips: Presets do not set the name, description, price, read-only state, thumbnail or interactions. Only the checked groups are replaced, including their unlisted settings. Saved custom presets are stored separately from the game and are not remembered as a default for new objects. Preset-library changes are saved when you explicitly use a preset-management command; they are independent of Save object.)"},
    {"objectgraphics",
     "Missing definitions and multi-storey objects",
     R"(Some IFFs contain local stored graphics but no active OBJD object definition. Their catalog name/description may still be readable from one unambiguous CTSS. The app labels them Graphics-only IFF, shows available graphics/catalog images and enables View object. The viewer labels its selector Stored group and can rotate/zoom/export those local DGRP images.

Graphics-only viewing is read-only for object content. Catalog editing and Save thumbnail are unavailable without a supported active object definition. An inactive XXXX resource is never treated as a recovered definition or changed into an OBJD automatically. This view is not proof that the IFF is independently placeable or functional in The Sims; it may be an incomplete or replacement resource file.

For multi-storey objects such as elevators, the Storey selector shows drawable base/upper levels stored in the definitions. It is visible only when more than one drawable storey exists. Base level is the lowest stored level; Level +1 is relative to the object's base, not a neighbourhood floor number. Each level has its own stored-state list. The viewer does not superimpose floors or invent their vertical positions.

Noninteractive multi-tile portal pads with graphic 0, no local DGRP 0 and no dynamic layers can retain a copied state count. They are omitted from static drawing. Real DGRP 0 resources, other missing declared graphics and visible dynamic layers remain subject to the usual validation. This is stored graphics viewing, not script execution or running elevator animation.

In View object, Grid, Walls and Adult show approximate size references at the selected zoom. Tile bounds describe drawable parts, including gaps. The base of a cropped sprite is estimated. Reset clears guides and restores the initial angle and Near zoom. Guides never appear in thumbnails or exports.

The browser preview and Save thumbnail use default state 0 on the lowest drawable storey. Export image in the viewer saves the selected storey/state/angle/zoom; multi-storey filenames include the relative level to distinguish exports. Changing storey or viewing a graphics-only file does not modify its IFF.)"},
    {"selection",
     "Select multiple files",
     R"(1. Ctrl+click selects separate files; Shift+click selects a range. Ctrl+A in the file grid, or File > Select all shown files, selects the visible results. File > Clear file selection clears the selection. Ctrl+A in the filter selects its text instead.
2. The status bar shows the selected count. Preview, Edit object/wall/floor, View, Save thumbnail and Export image apply to the focused SELECTED file; if focus is outside the selection, they use the first selected file. The editor's title identifies that file. Those actions do not bulk-edit catalogs.
3. File > Move selected files, File > Recycle selected files (or the Delete button/key), and Tools > Set selected files read-only / Clear read-only on selected files open a selected-path review. The older folder-wide Tools actions still apply to every discovered file of the current type, including filtered-out results.
4. The review reads file snapshots incrementally. Only listed selected paths are included. It lists unavailable entries and duplicate/occupied move destinations as skips; the app never chooses an automatic rename or overwrites another file. Nothing changes during preparation or review. Close returns without applying.
5. Review the paths/count, then choose the action and confirm Yes. No is the default. Each ready file is rechecked for changed identity, attributes, size, date and bytes before its operation. A changed focused preview is skipped until you refresh it. Other independent files continue if one fails. This is not an all-or-nothing transaction.
6. Stop ends remaining work; completed operations stay applied. The final report lists results, failures, recovery paths for moves and unprocessed paths after Stop. Select/copy the report if useful. Uncertain outcomes should be inspected before retrying.
7. Moves preserve filenames and require a game-loadable destination. Recycling applies to whole files on supported fixed local drives. Both operations verify an external backup before proceeding. Use Manage backups to recover moved, edited or recycled files. Read-only actions change attributes only.

Filtering preserves only selections still visible; hidden results are not part of a selected-files batch. Changing folder/mode or Refresh rebuilds selection. Select all while a scan is still running selects currently shown rows, not files discovered afterward. In a FAR, preview follows one selected file. Extract copies all selected entries. Move, recycle and read-only changes require standalone files.

Limits: 1-4096 paths per selected-files batch, 2 million source-path characters for review, and 256 MB per content file. Preparation and rechecking can be stopped between read chunks; a Windows move/recycle call already in progress must finish before Stop is handled. Keep the game closed when moving/recycling assets.)"},
    {"surfaces",
     "Walls and floors",
     R"(1. Choose Walls or Floors in the main screen's Show list, then Open folder. The app reads .wll walls or .flr floors from your selected folder; Include subfolders includes descendants. It does not detect your game installation automatically.
2. Select a file for its name, price, description and stored image. Edit wall / Edit floor opens a resizable editor with a large description field. Select the catalog language to edit its translation.
3. Name, price and description are stored together for each translation. The Use this name and description for all languages and Use this price for all languages checkboxes are separate, optional and initially unchecked. Other translations, comments and extra strings are preserved unless explicitly changed. The accepted price range is 0 through 2147483647. Original string-format length and encoding limits still apply.
4. Uncheck Read only if you need to change protected content. Save writes the file with an external recovery backup. Cancel leaves unsaved edits unwritten. Tools' folder-wide read-only actions apply only to the current content type and include files hidden by the text filter.
5. View Wall / View Floor is available from the main screen and editor. Choose a stored Far/Medium/Near image and frame. Wall frames can include left, right, flat texture and additional stored frames. Use the mouse wheel to magnify, drag to pan and Center to reset.
6. Open View Wall from the main screen or from Edit wall for a standalone WLL to edit its angled views. Regenerate angled views uses the stored flat artwork to smooth both angles at all three zooms. Select Left or Right and a zoom before using Import angled view. Export the selected view as a PNG template. Import uses the same image size, wall outline and palette. The PNG needs opaque artwork inside the outline.
7. To use one PNG for all three zooms of a wall angle, select Left or Right and choose Import + scale. Use a PNG matching the Near view. The Curator imports it at Near and generates Medium and Far for that same angle with bicubic downsampling.
8. For a standalone FLR with matching SPR2 images at all three zooms, choose Regenerate smaller views in View Floor. This uses the selected frame's stored Near image for Medium and Far. The floor keeps its palette, transparency, placement and depth.
9. Compare Original and Preview at each edited zoom. From the main screen, choose Save angles or Save images to confirm the path and save with a verified backup. In the editor's viewer, apply the images, then Save in the editor to save the images and catalog edits together. Saving rechecks the original file. Discard clears the staged images.
10. Export image saves the displayed frame as PNG with transparency or BMP with the standard background. Main and editor export use the default stored image. Viewer export uses the current frame and zoom, including a staged preview when selected.
11. Choose Delete file and confirm Yes to recycle the entire file. There is no permanent-delete fallback. Manage backups supports wall/floor edits and restores with the original extension.

The original SimWallCat readme describes walls/floors being sorted by price. Changing a price also changes its in-game cost; this is not an independent drag-and-drop order. Legacy Collection sorting has not been verified here. Existing object category presets, interaction editing and object-GUID repairs remain object features.

Limits: standalone .wll/.flr files and uncompressed FAR v1 entries; STR# 0 catalog text; supported local SPR# 504/505/1000/1001 wall images, SPR2 1000/1001 floor images and local palettes. Angle regeneration needs supported wall outlines and a complete flat texture. The angled views share the original palette. FAR entries are view-only. Missing/external images, unsupported formats and truncated data are reported. Text editing can remain available without a preview.)"},
    {"organize",
     "Create folders and move files",
     R"(Create a folder: select its parent in the folder tree, then choose File > Create new folder. Enter one Windows folder name and choose Create. This creates a child of the currently selected folder, refreshes the tree and reports its full path. An existing folder is not replaced.

Move a file: select an object IFF, wall WLL or floor FLR, then choose File > Move selected file. Pick the destination folder, review both full paths and confirm Yes. No is the default. The entire file moves with its filename unchanged. Existing destinations are never overwritten. The app checks the source again and keeps a verified recovery copy outside the game folder before requesting the move. Archive entries must be extracted first.

Close The Sims before moving content. Choose a destination the game can load: organizing files outside the appropriate game folders can make them disappear from the catalog. The app does not choose or detect those folders for you. Linked folders/junctions are refused. A move across drives can involve copying; if Windows leaves the original behind, the app reports an incomplete move. Inspect both paths before retrying.

Recovery: Manage backups can restore the saved bytes. Restore original recreates the OLD path; after a successful move, this can produce a second copy alongside the moved file. Check the reported paths. Restore as lets you target the current location instead. Restoring a content backup does not reverse folder creation or automatically relocate files. Normal backup retention applies.)"},
    {"objectids",
     "Find object-ID conflicts",
     R"(1. Choose Tools > Find object-ID conflicts. No object needs to be selected.
2. Choose a local folder. Include subfolders scans its descendants. Press Scan.
3. Results are grouped by the 8-digit hexadecimal object GUID. Show matching IDs only includes potential conflicts and identical file copies. Uncheck it for the complete ID inventory, including unique and zero/unassigned IDs.
4. Search by hexadecimal/decimal ID, object name, resource label or full path. A match keeps the entire group visible so you can compare every file.
5. Select a row for its path, definition details and available thumbnail. View object opens the primary object's stored angles and zooms, including from a multi-tile part.
6. Export CSV or Export text saves the complete inventory, scope, status and warnings, regardless of filters. Scan details lists omissions. Stop scan retains completed results and marks them as partial.
7. After a complete scan, choose Compare / fix to compare entries and prepare reviewed repairs or file removals. See Compare and fix object IDs for that separate workflow.

A potential conflict means the same nonzero object GUID occurs in different file content, or more than once inside an IFF. Intentional replacements can share GUIDs; the scanner cannot decide which file you should keep. Identical copies are identified by full-file size and SHA-256. Zero is unassigned and is excluded from matching groups.

Scanning and inventory export are read-only. Compare / fix is a separate, explicitly confirmed repair workflow; it does not run automatically. Scan covers standalone IFFs in the chosen scope, including all supported OBJD definitions and multi-tile parts; it does not inspect FAR entries or saved lots. This object GUID is different from the 16-bit resource ID shown in the OBJD column. The ambiguous-resource error in Preview and save problems describes that separate resource mapping.

Limits: 100,000 files/directories, 200,000 definitions and 256 MB per IFF. Linked paths/junctions, unreadable entries and unsupported/truncated definitions are skipped and reported. A finished scan with omissions is not a complete check. Rescan after external edits. Thumbnails and views have the same stored-sprite limitations as the main viewer. CSV uses UTF-8 and protects text cells that could be interpreted as spreadsheet formulas.)"},
    {"inventory",
     "Export Content Inventory",
     R"(Choose Tools > Export Content Inventory. Choose a game installation or content folder and the content types to include. Include subfolders and Include FAR archives are on by default. Click Scan, review the counts and warnings, then click Save CSV. Stop scan keeps completed rows and marks the report as partial.

The scan is read-only. The CSV lists supported object GUIDs and OBJD resource IDs, walls, floors and individual skin files. It records relative paths, sizes and SHA-256 hashes. Packed entries show their FAR archive and entry name and use the archive's UTC modified date. Loose files show their own UTC modified date.

Export once per installation, or before and after installing a bonus disc. Match object rows by GUID and compare the hashes to identify identical IFFs. Use relative paths and FAR entry names to see which files were added or changed. Check scan warnings before treating an absent row as missing content.)"},
    {"idrepair",
     "Compare and fix object IDs",
     R"(1. Finish Tools > Find object-ID conflicts, then choose Compare / fix. Partial/stopped/limited scans must be refreshed first. Scans with recorded omissions remain limited to the readable standalone IFFs.
2. The application checks references and file snapshots. Select an ID group on the left, then choose two entries in the LEFT and RIGHT dropdowns. Compare their thumbnails, names, full paths, sizes, dates and definition details. View LEFT/RIGHT opens separate rotatable viewers.
3. Keep both: new ID for LEFT/RIGHT stages a new ID for that definition. Recognised local script references are included when one definition owns that ID in its file. Other files that own their own copy keep their references. Ambiguous references, unsupported scripts, saved-lot files, characters and internal/controller types need specialist review and are not reassigned automatically.
4. Recycle entire LEFT/RIGHT file stages removal of the WHOLE IFF, including every object it contains. It does not remove one tile or definition. Leave unchanged clears that group's choices and leaves an intentional replacement alone for this review.
5. Suggest all repairs prepares DRAFT ID changes for otherwise untouched, eligible groups in the FULL scanned scope, regardless of the scanner's search filter. It keeps the first entry in path/resource order. This is a suggestion, not a judgment about which object/version you should keep. Existing manual choices and Leave unchanged groups are retained. Groups with three or more entries can be compared using the dropdowns.
6. Inspect Review plan. Mark group reviewed approves the current group's queued choices; the review window can mark all listed choices reviewed. Drafts are not applied. You can Clear plan or close without writing anything.
7. If needed, opt in to read-only repairs; the read-only setting is preserved after ID changes. Read the acknowledgement, then choose Apply reviewed repairs. A final scrolling review lists every affected path and old/new ID. Confirmation starts a fresh scope/reference check before writes. Added/removed/changed files, attributes or conflicting replacement IDs abort the operation for a fresh review.
8. Each affected IFF is saved once with a verified backup outside the game folder. Whole-file removal uses the Recycle Bin without a permanent-delete fallback. Stop ends the remaining work; completed files remain changed. This is a per-file batch, not an all-or-nothing transaction.
9. Undo this batch restores available protected originals while this window is open, refusing externally changed files or occupied recycled paths. Manage backups offers later restores and manual cleanup. Session undo protection ends when the comparison window closes; normal backup retention then applies. Closing after changes automatically rescans the browser.

Important: duplicate IDs can be intentional replacements. Do not approve every suggestion simply because it is listed. New IDs are checked against scanned definitions, recognised reference IDs and queued replacements. This does not check FAR contents, omitted/out-of-scope files or all computed references, and it does not migrate saved houses. Already placed objects can reference old IDs; close the game and test on a copied neighbourhood or disposable lot before using regular saves.

Limits: at most 4,096 queued choices, 200,000 direct reference matches, 2,000,000 reserved reference IDs, 64 MB of non-graphic resources per checked IFF and 16 MB of displayed plan text. Unsupported cases remain listed for review; recycling an unwanted file or leaving a group unchanged may still be appropriate. Export plan saves the choices, blocked-case reasons and operation/backup results as text. No user choice or ignore rule is applied automatically to future scans.)"},
    {"readonly",
     "Read-only files and batches",
     R"(For one file: open Edit object, uncheck Read only, make your changes and Save object. Check it again when you want to protect that IFF from content changes.

For a folder: select the folder in the left-hand tree, choose Objects (.iff), Walls (.wll) or Floors (.flr), and set Include subfolders as needed. Use Tools > Set all .iff files in folder read-only (or the matching .wll/.flr command) or Clear read-only on all .iff files in folder. You do not need to select files or wait for the browser's scan/thumbnails.

The command runs its own fresh folder scan with progress and Cancel. Review the folder, file type, subfolder setting, skipped entries and total matching files, then confirm once for the entire batch. No leaves all attributes unchanged. An empty folder or a scan limit is reported; partial results from a limited scan are not applied. Cancel during preparation changes nothing. Cancel during application stops the remaining files; completed attribute changes stay applied.

Tips: The text filter and grid selection do not limit this batch. Only the current file type is included; other types and folder attributes remain unchanged. The file list is a scan snapshot, so files added afterward wait for the next invocation. These actions change a Windows file attribute, not object content, so no content backup is made. Folder permissions can still deny a save. Image export is available for a read-only IFF when a view can be rendered.)"},
    {"thumbnail",
     "Generate and save catalog thumbnails",
     R"(1. Select an IFF. A fresh preview is generated from its stored sprites when possible.
2. Choose Save thumbnail to embed the generated catalog bitmap into the IFF.
3. Reopen or refresh to verify the saved image.

Tips: Browsing alone does not write thumbnails. An embedded catalog image may be shown when a fresh render is unavailable. The grid keeps images in memory; Refresh reads the files again. Save thumbnail uses default stored state 0 and is separate from Export image. A read-only file must be made writable first. Multiple primary objects or conflicting active resource IDs can prevent safe embedding.)"},
    {"viewer",
     "Rotate, zoom and pan",
     R"(1. Choose View object from the main screen, object editor or interactions editor.
2. Rotate left/right through the four stored directions.
3. Select Far, Medium or Near. With the canvas focused, keys 1, 2 and 3 or the mouse wheel also change zoom.
4. Drag to pan a large object. Center resets its position.

Tips: The main viewer follows the main selection. Editor viewers keep their own object snapshot. These windows render stored sprites, not a running game simulation. Some wall objects have empty rear views; rotate to a visible angle.)"},
    {"states",
     "Stored graphic states",
     R"(Use Stored state in the viewer to browse complete graphic sets already in the IFF. A bed may contain made, sleeping and unmade graphics.

Changing state affects the viewer and image export only. Main-screen Save thumbnail always uses default state 0.

Tips: State labels come from stored resource data. The application does not run initialization scripts or decide which state the game would choose. Use Layers to show or hide individual dynamic sprites. A tile with one visible choice starts with it on. Multiple choices start off. Changes last through rotation and zoom and reset when you switch state, storey or object. Exports include your choices. Save thumbnail refuses estimated layer visibility.)"},
    {"export",
     "Export an object image",
     R"(1. Open View object and choose an angle, zoom and stored state.
2. Choose Export image, then a filename and PNG or BMP.
3. Confirm replacement only if you intend to replace an existing image.

PNG retains transparency. BMP uses the viewer's fixed grey background. The full object is exported at native pixel dimensions; panning and window size do not crop it. A typed .png or .bmp extension determines the format.

Tips: Export is available from every viewer, including rendered FAR entries and read-only IFFs. It does not write the IFF or create a content backup. Empty or unsupported views disable export. Cancel creates no image. PNG files favor exact pixels over compression efficiency.)"},
    {"interactions",
     "Edit interaction names and access",
     R"(1. Open Edit object > Edit interactions.
2. Select an existing interaction. In Menu and access, choose an existing language and edit its menu name.
3. Adjust access for adults, children or visitors, or allow repeated queuing.
4. Apply to object editor stages the changes. Save object in the parent editor writes interaction and catalog changes together.

Tips: Cancel in the popup discards that popup's changes. Cancel in the parent editor discards all unsaved changes, including applied interaction edits. Other translations and script references are preserved. Shared tables and previews with missing bits at the end are read-only. Enabling children does not supply missing animations or behavior.)"},
    {"autonomy",
     "Autonomy and motive scores",
     R"(The Advanced autonomy tab exposes stored interaction advertising settings: autonomy threshold, distance attenuation, Auto first select, motive scores and personality modifiers.

Select a motive to edit its base and base-plus-variation endpoint. These values advertise appeal to autonomous Sims; they do not set how much an action actually satisfies a need. The threshold is a stored integer, not a percentage. Custom attenuation must be finite and nonnegative.

Tips: Unknown flags and internal motives are preserved. Older tables expose only their stored fields. Existing scripts still govern execution and may reject a visible menu action. Test behavior in the game on copies.)"},
    {"backups", "Find and restore backups", R"(Manage backups lists recovery copies in %LOCALAPPDATA%\The Sims 1 Catalog Curator\Backups. Curator migrates recovery copies from the earlier SimCategorizer backup folder. Select a backup to inspect its capture date, original path and size.

Restore original restores the recorded path after confirmation. An existing IFF is first kept as the latest undo backup. Restore as lets you choose another .iff location. A changed backup or destination aborts the operation for a new review.

Tips: Close the game before restoring. Open folder shows the recovery copies. Automatic cleanup keeps the oldest available and newest copy for each path. Up to two intermediate copies are retained for 30 days when space permits. Protected copies can exceed the 256 MB budget.)"},
    {"cleanup", "Delete unwanted backup copies", R"(1. Open Manage backups.
2. Select rows with Ctrl/Shift, then choose Delete selected. Delete all uses the complete displayed managed listing.
3. Review the confirmation carefully: backup deletion is permanent.

Tips: This removes recovery copies, not game IFFs. Stop halts the remaining deletions. Completed deletions stay permanent. The manager reports failures and keeps unknown files. Empty managed folders are removed when their last backup is deleted.)"},
    {"delete",
     "Remove an unwanted IFF",
     R"(Select the IFF and choose Delete IFF. Review its full path and confirm Yes only when you intend to remove that file.

The operation applies to the entire IFF, including every object in it. No is the default. The app verifies a backup before requesting recycling on a fixed local drive. It reports success when Windows confirms the Recycle Bin item.

Tip: Restore a removed file through the Recycle Bin or Manage backups.)"},
    {"far",
     "Browse FAR archives",
     R"(Back and Forward (Alt+Left and Alt+Right) revisit folders and archives. Search all (Ctrl+Shift+F) scans selected folders recursively, including supported archives. Search for paths, names, descriptions and GUIDs. Open a result in the browser. Use Scan all after adding, moving or removing files.

Choose Open FAR to browse supported uncompressed FAR v1a/v1b entries. You can view rendered objects and export their images.

Use the Object dropdown to view different primary objects without extraction. Extraction includes the entire IFF. Ctrl or Shift selects several files. Ctrl+A selects all visible entries. Choose Extract, pick one folder and choose whether to number or skip duplicate names. Cancel keeps completed files.

Archive entries are read-only. The Show list selects objects, walls or floors. Choose Extract file to create a standalone file with its matching .iff, .wll or .flr extension, then edit the extracted copy. Extraction does not overwrite an existing file or change the FAR archive.

Tips: Folder scanning finds standalone IFFs. FAR entries with mismatched lengths show an error. Browsing and extracting require supported uncompressed v1 entries.)"},
    {"expansion",
     "Expansion indicator",
     R"(The single expansion indicator reports the highest recognizable expansion-pack check detected in the object's scripts.

It is evidence of a check, not proof of the object's minimum expansion requirement. If no recognized check is found, the requirement is shown as undetermined. The application does not execute scripts or guarantee compatibility from the banner.)"},
    {"trouble",
     "Preview and save problems",
     R"(No visible preview: try another angle or stored state. Empty rear views are normal for some wall objects. Try Layers if several sprites are available. Missing external sprites or unsupported formats can still prevent rendering.

Duplicate active resource ID: the file has an ambiguous resource mapping. This application preserves distinct opaque XXXX entries, but refuses conflicting active resources instead of guessing which one to change.

Cannot save: check Read only, folder permissions, whether the game or another program is using the file, and whether the file changed after opening it. Close the editor, refresh and reopen after an external change.

Windows warning: this preview is unsigned and has not been scanned by Defender here. Keep security enabled. If a threat is detected, leave it blocked and record the exact detection name, filename and hash.)"},
    {"keys",
     "Keyboard shortcuts",
     R"(Main screen: Ctrl+O opens a folder; F5 refreshes; F1 opens Help.

Help: type in Find a feature to filter topics. Use the left list to choose a feature; Tab moves to the instructions, where Page Up/Down and normal selection/copy controls work. Esc closes Help.

Viewer canvas: Left/Right rotate; 1/2/3 select zoom; mouse wheel changes zoom; C centers; Esc closes the viewer. Tab moves between ordinary controls where supported.

Tips: Help and About are separate windows. They do not commit changes. The main window remains resizable from its 800 x 600 logical-pixel starting size.)"}};
// clang-format on
inline std::string lower(std::string text) {
    for (auto& c : text)
        if (c >= 'A' && c <= 'Z')
            c = char(c - 'A' + 'a');
    return text;
}
inline std::vector<size_t> matches(std::string query) {
    std::vector<size_t> result;
    query = lower(query);
    for (size_t i = 0; i < topics.size(); i++)
        if (lower(std::string(topics[i].title) + " " + topics[i].text).find(query) !=
            std::string::npos)
            result.push_back(i);
    return result;
}
inline std::wstring about() {
    return std::wstring(CURATOR_NAME_W) +
           L"\r\n\r\nVersion: " CURATOR_VERSION_W L"\r\nLast updated: " CURATOR_UPDATED_W L"\r\nTar"
           L"get: "
           L"Windows"
           L" 11, "
           L"64-"
           L"bit\r\n"
           L"Project"
           L" by "
           L"funnyki"
           L"ddy\r\n"
           L"AI-"
           L"assiste"
           L"d "
           L"coding:"
           L" OpenAI"
           L" ChatGP"
           L"T / "
           L"Codex\r"
           L"\n\r\nA"
           L" separa"
           L"te, "
           L"indepen"
           L"dently "
           L"develop"
           L"ed "
           L"applica"
           L"tion "
           L"for "
           L"organiz"
           L"ing "
           L"The "
           L"Sims 1 "
           L"objects"
           L", "
           L"walls "
           L"and "
           L"floors."
           L"\r\n\r"
           L"\nInspi"
           L"ration "
           L"and "
           L"acknowl"
           L"edgemen"
           L"ts\r\n"
           L"\r\nSim"
           L"Categor"
           L"izer "
           L"and "
           L"SimWall"
           L"Cat — "
           L"James "
           L"A. "
           L"Sausvil"
           L"le\r\nb"
           L"lueprin"
           L"t "
           L"MenuEdi"
           L"tor "
           L"and "
           L"ObjectV"
           L"iewer "
           L"— Bil "
           L"Simser"
           L"\r\nSim"
           L"Organiz"
           L"er — "
           L"Millenn"
           L"ium "
           L"Sims\r"
           L"\nSims "
           L"Object "
           L"ID — "
           L"Antoine"
           L" Potten"
           L"\r\n\r"
           L"\nThese"
           L" applic"
           L"ations "
           L"inspire"
           L"d "
           L"useful "
           L"workflo"
           L"ws and "
           L"feature"
           L"s. "
           L"Their "
           L"origina"
           L"l "
           L"executa"
           L"bles "
           L"and "
           L"support"
           L" DLLs "
           L"are "
           L"not "
           L"include"
           L"d or "
           L"loaded "
           L"by "
           L"this "
           L"applica"
           L"tion."
           L"\r\n\r"
           L"\nFreeS"
           L"O was "
           L"consult"
           L"ed for "
           L"Sims "
           L"file-"
           L"format "
           L"documen"
           L"tation."
           L" Compil"
           L"er/"
           L"runtime"
           L" acknow"
           L"ledgeme"
           L"nts "
           L"and "
           L"their "
           L"license"
           L" texts "
           L"are "
           L"supplie"
           L"d in "
           L"THIRD_"
           L"PARTY_"
           L"NOTICES"
           L".md "
           L"and "
           L"license"
           L"s/. "
           L"The "
           L"applica"
           L"tion "
           L"source "
           L"is "
           L"availab"
           L"le "
           L"under "
           L"MPL-2."
           L"0."
           L"\r\n\r"
           L"\nThis "
           L"project"
           L" is "
           L"not "
           L"affilia"
           L"ted "
           L"with "
           L"or "
           L"endorse"
           L"d by "
           L"EA, "
           L"Maxis "
           L"or the "
           L"creator"
           L"s of "
           L"the "
           L"inspira"
           L"tion "
           L"applica"
           L"tions. "
           L"The "
           L"Sims "
           L"and "
           L"related"
           L" names "
           L"belong "
           L"to "
           L"their "
           L"respect"
           L"ive "
           L"owners."
           L"\r\n\r"
           L"\nPrere"
           L"lease "
           L"status"
           L"\r\n\r"
           L"\nThis "
           L"build "
           L"is "
           L"unsigne"
           L"d. "
           L"Portabl"
           L"e "
           L"data-"
           L"format "
           L"checks "
           L"and "
           L"Windows"
           L" cross-"
           L"compila"
           L"tion "
           L"do not "
           L"establi"
           L"sh "
           L"Windows"
           L" GUI "
           L"behavio"
           L"r, "
           L"in-"
           L"game "
           L"compati"
           L"bility "
           L"or an "
           L"antivir"
           L"us "
           L"verdict"
           L". Keep "
           L"Windows"
           L" Securi"
           L"ty "
           L"enabled"
           L".\r\n";
}
} // namespace sccuratorhelp
