# Security scope

The Sims 1 Catalog Curator is a separate, independently developed native application. The inspiration applications and game executable are not build/runtime inputs. Their executables and support DLLs are not bundled, restored or loaded.

## Application architecture

- Native C++/Win32 x64 application built from the included source.
- No original executable or game executable is a build/runtime input.
- No injected support DLL, imported VB6 runtime, application code-patching, custom process hooks or remote-process access.
- No application networking, updater, downloader, telemetry, autostart registration or scheduled task.
- Runs at normal user privileges. The manifest requests `asInvoker`.
- Reads the object folder or archive the user selects. Content writes occur through explicit editor save, confirmed wall angle save, thumbnail save, image/report export, extraction, confirmed guided ID repairs or confirmed backup restore actions. PNG angle import uses the built-in Windows PNG decoder on the selected file. Attribute batches use metadata-only handles. File changes check parent folders for links and junctions. Confirmed Delete verifies an external backup, requests recycling on a fixed local drive and checks the Shell's returned item before reporting success.
- Local settings/maintenance consist of per-user backups and automatic retention. Backup cleanup can delete the application's own expired/superseded backup files; the backup manager also offers confirmed permanent deletion of selected/listed application-owned backups. Manual deletion uses a handle to the exact reviewed backup and refuses changed file identities or linked paths. Temporary-file cleanup uses DeleteFile. These are distinct from deleting a selected game object, which uses the Recycle Bin operation.
- Shell integration consists of Windows file/folder pickers, the Recycle Bin, and opening the backups directory in File Explorer. The application does not launch a command shell or run downloaded commands.

Before replacing file content, the writer verifies a durable external backup and temporary replacement, rejects an unexpectedly changed source, and uses Windows ReplaceFile. This reduces the chance of damaged files; it does not replace end-to-end Windows testing or a separate personal backup.

## Folder read-only preparation in v1.0.0-prerelease1

Folder-wide attribute commands collect a fresh, bounded path list independently of browser results or thumbnail generation. Discovery itself changes no attributes. One explicit confirmation follows a completed scan and shows the current file type, folder, subfolder choice, count and skipped entries. Limited, empty or cancelled discovery plans cannot be applied. The text filter and grid selections do not reduce this scope. Other file types and folder attributes are excluded. The existing metadata-only, handle-based adapter applies and verifies each approved READONLY change; file data is not rewritten and no content backup is created. Later file arrivals wait for the next invocation. Stop leaves completed changes applied and cancels remaining files. Native Windows runtime verification is still required.

## Read-only object-ID scanner

Version 1.11 adds an optional folder/subfolder GUID inventory under Tools. It opens regular local IFFs with read access and no write sharing, reads/hashes them in bounded chunks, checks final normalized paths and rechecks file identity before accepting a result. Linked/reparse files or parent paths are refused. All supported OBJD definitions are indexed, including tile parts; no behavior script is executed. Zero is unassigned, not a collision. Matching nonzero GUIDs are potential conflicts because intentional replacements can share them. Full-file size and SHA-256 distinguish identical content, including copy subsets in a mixed group.

Scanning and inventory export have no IFF/attribute mutation commands. Version 1.12 adds a separate, explicitly reviewed Compare / fix workflow described below. Viewers use verified in-memory snapshots; a source hash changed since scanning requires a rescan. Traversal, file/definition size limits, skipped inputs and cancellation are visible in scope/status/warnings. These results do not establish uniqueness outside the chosen scope or when omissions were reported. Scanning does not inspect FAR entries or saved lots.

Explicit export writes only CSV/TXT reports at the user's chosen local destination. CSV quotes/escapes values and prefixes potentially formula-like text for spreadsheet use. Reports contain all indexed definitions, scope, status and recorded warnings. Existing regular writable destinations require confirmation. A flushed temporary report is read back and compared byte-for-byte, and the destination identity is rechecked before commit; a new destination uses a move without replacement. Failed writes attempt to clean up only their own temporary file. Report replacements do not create recovery backups. Native Windows dialog, file-sharing and commit behavior remain unverified here.

Vacation Island and Old Town are display-label changes. The binary field offsets, category bits, preset group ordering, preset version/path and backup format/path remain unchanged.

## Guided object-ID repairs in 1.12

Comparison and reference auditing are read-only. No plan, ignore choice or repair is applied automatically. Two independent panes/viewers compare matching entries. ID changes, whole-file recycling and Leave unchanged are queued separately; suggestions use path/resource order as a stated keeper rule and remain drafts until reviewed. At least one original-ID entry remains, kept files cannot also be removed, ignored groups are protected from whole-file deletion, and replacement IDs cannot duplicate scanned or pending IDs. Only reviewed choices are grouped into per-file jobs.

A second incremental audit re-enumerates the complete selected standalone-IFF scope after confirmation, checks source hashes/identities/attributes against the review and detects additions/removals, then rechecks the reference/ID pool. Omitted files remain disclosed, not implicitly verified. Non-graphic data are bounded to 64 MB per file. Literal reference hits are limited to 200,000, reserved IDs to 2,000,000, queued choices to 4,096 and displayed plans to 16 MB. Large/unsupported or ambiguous cases are not automatically reassigned.

Only supported normal/portal/food definitions are candidates. The writer changes the selected 32-bit OBJD GUID and documented literal-GUID fields in recognised local BHAV operands (Test Object Type, Create Object Instance, and Set To Next object/neighbor-of-type). Local references are associated with their file's single owning definition; other files owning their own copies retain their references. Unknown matches, ambiguous owners, ownerless foreign references, unsupported scripts, character/controller/internal types and saved-lot files are refused for reassignment. Saved-lot matches are warnings, not migration targets. Graphics, maps, strings, unrelated resources and every byte outside the reviewed fields are preserved and checked.

Windows CoCreateGuid supplies a 128-bit candidate seed which is hashed/truncated to a 32-bit object-ID candidate. The 32-bit value is explicitly checked/retried; this does not inherit a 128-bit global-uniqueness guarantee. FAR contents, omitted/out-of-scope files and computed/unsupported references remain outside the proof. Intentional replacements and existing saved-house IDs require user review and game testing.

The existing verified external-backup/temporary-replacement writer commits each changed IFF once. Read-only writes require explicit opt-in and restore the setting afterward. Recycling revalidates and guards its kept counterpart (including any earlier reviewed repair to that file), stores an original recovery copy, then uses the existing exact-file Recycle Bin guard with no permanent fallback. Jobs stop on a failure or user stop; earlier successful operations remain applied and reported. Results distinguish confirmed commits and uncertain outcomes; unknown target contents are not silently overwritten by retry/undo.

Session undo keeps original recovery files open against writes/deletion and checks their bytes before restoration. ID-repair undo requires the repaired file's complete reviewed post-write identity/attributes/hash; recycled-path undo uses exclusive creation and refuses an occupied path. Existing repaired content is backed up before undo. Backup management releases/reacquires available session protection to permit deliberate cleanup; closing the comparison window releases it and normal retention resumes. Later restores use the existing backup manager. No saved-house file is migrated or automatically restored. New code does not execute behavior scripts or game binaries.

## Standalone preset manager

Version 1.10 adds Tools → Manage presets before the main command handler requires a selected IFF. It constructs an independent, blank preset-editing state and reads/writes only the existing user preset library. Applying values to an object is hidden, disabled and guarded against in this mode. Stored-group checkboxes describe recipe metadata; they are separate from the opt-in application scopes in an object editor. The manager does not read object bytes, save IFFs or touch backup storage. The custom recipe format/path remain compatible with version 1.9.

## Optional presets and assistance

Version 1.9 adds optional catalog recipes. There is no default recipe, automatic application, auto-save or saved game-folder list. Category changes are previewed for explicit groups and staged in the object editor. Only Save object invokes IFF replacement/backups. Names, descriptions, price, disabled/read-only state, scripts, images and interaction data are outside preset scope.

Custom recipes use a bounded, versioned data format (256 records, 384 UTF-8 bytes per name, 128 KB maximum library). The reader validates names, IDs, group masks, lengths and supported build-mode values. Opening Presets reads preferences but does not create files. Explicit preset-management commands use a per-user application folder, a write lock, expected-byte conflict checks and a flushed/verified temporary replacement. Damaged libraries remain unchanged and disable management; starter recipes are still available. No legacy preset file or original application binary is loaded.

Help/About use local embedded text and standard native controls. They do not execute code from documentation, load remote pages or change IFFs. Help includes task search; About separates project/AI/inspiration acknowledgements from compiler/runtime license notices. Both preserve unsaved editor state. The application name and executable have changed; the existing backup storage path and schema are intentionally retained so existing recovery copies remain available.

## Image export

Version 1.8 exports a snapshot of already-rendered pixels as PNG or BMP, without reading the screen or clipboard. It does not modify the selected IFF, write embedded thumbnails or create/prune backups. The independent PNG encoder emits bounded 8-bit straight-RGBA data using standard stored DEFLATE blocks; BMP reuses the viewer's fixed-background bitmap encoder. No additional codec DLL or downloaded component is used.

The save dialog accepts only PNG/BMP destinations on a local drive. Existing regular images require replacement confirmation; linked destination files, folders and read-only destinations are refused. A reviewed destination is rechecked for existence/identity/size/last-write time/attributes before committing a flushed, byte-verified temporary file with MoveFileEx. Missing destinations use a move without replacement. Failed exports attempt to delete only the temporary file created for that export. No recovery backup is made for an image replacement. Actual Windows dialog and filesystem integration remain unverified here.

## Interaction editing

Version 1.7 parses local TTAB/TTAs resources without executing scripts. It follows the selected primary OBJD's table reference and refuses writes to a table known to be shared with another primary/object family in that IFF. It never searches for or writes external/shared game tables. Script/action/check references, interaction ordering/indexes, joining data, unknown bits and internal motives are protected. Unsupported table formats remain unavailable for editing.

The parser bounds the table to 4 MB, 4,096 entries, 64 motives per entry, 65,536 total motives and 262,144 decoded fields. Changed tables are reparsed and every field is checked against the intended changes; unrelated resource headers/payloads are verified after serialization. The popup's Apply operation modifies only the parent editor's working bytes. The parent Save object operation uses the initial on-disk snapshot and existing verified backup/replacement path. Cancel creates no content write or backup. Changes to menu access/autonomy can still cause unsuitable behavior in the game; this editor does not validate supporting animations or behavior scripts.

## Backup manager scope

Backup listings are confined to the per-user vault and exact `SCB1-*.bak` filenames in owned hash folders. Invalid source-path markers disable Restore original while retaining Restore as and backup deletion. Original markers are bounded, decoded as strict UTF-8 and checked against their folder identity. The manager never executes IFF scripts or files from the backup folder.

Restore rechecks the reviewed backup bytes plus destination existence, identity, attributes and full contents. Existing files use the normal verified backup/temporary-replacement path. A confirmed restore may temporarily clear read-only to replace an IFF, then restores the reviewed attributes. Missing destinations use verified temporary files and a same-directory move without overwrite. Restore as uses a local-drive `.iff` path chosen by the user. The previous current file is retained as the latest undo backup after successful replacement.

Deletion snapshots the exact listed paths/identities and opens them against writes/renames before marking them for deletion by handle. New backups created after review are not added to that deletion batch. The confirmation says deletion is permanent. Unknown files are retained, and failure details remain visible. File-operation integration tests are provided but have only been cross-compiled here, not executed.

## Static executable checks

`source/verify_binary.py` checks the AMD64 GUI format, expected Windows-only dependencies, manifest privilege level, ASLR/NX and section permissions. It also checks application source for the legacy patch/injection API calls. These checks do not prove that a file is malware-free.

The linked MinGW compiler runtime imports **VirtualProtect** and **VirtualQuery** for its normal runtime machinery. The application source does not call those functions. An import by itself is not a finding of a custom hook or a malicious action.

## What has not been verified

The program is **unsigned**. No code-signing certificate or Microsoft certification is supplied. It has not been scanned by Microsoft Defender, VirusTotal or another antivirus service in this workspace, and no files have been submitted to an external scanning service. Its Windows UI, editor-owned viewer popup, file replacement, backup restore/deletion, single-file and batch read-only attribute changes, backup migration and Recycle Bin behaviour still require tests on Windows 11.

The source-only archive contains no executable or compiled code. The full preview archive contains a newly built executable and the same source. Building from source provides transparency and a way to compare outputs; it does not guarantee that Defender will accept the result.

Keep security protection enabled. If Windows Security flags this application, do not add exclusions or override the warning merely because it was generated here. Preserve the exact threat family, affected filename and SHA-256 so the cause can be investigated. This package does not contain scripts or instructions to disable antivirus, clear detection history or unblock quarantined files.


Version 1.13 adds standalone .wll/.flr parsing and explicit file/folder organization. Wall/floor catalog saves use the same verified external backup and temporary replacement path as IFF saves; image export is separate. Moves require confirmation, revalidate reviewed source snapshots, refuse occupied destinations, record a recovery copy and verify destination bytes/source disappearance. Windows cross-volume moves can have partial outcomes, which are reported with paths rather than retried silently. Folder actions refuse linked directory components. No texture/script creation, installation detection, network access or background file writes are added. Cross-compilation and static checks are not Windows runtime, gameplay or malware-scan results.


Version 1.14 supports Ctrl/Shift selection and explicitly reviewed selected-file batches. It snapshots identities, attributes, modification dates, lengths and hashes, refuses a changed preview or changed source at application, reports duplicate/occupied move destinations and requires final Yes/No confirmation. Only frozen visible selected paths enter the queue. File-level operations keep the existing backup/no-overwrite/Recycle Bin guards; attribute changes do not rewrite content. One failure does not roll back or silently retry other files; Stop leaves prior completed operations applied and reports remaining paths. Windows runtime behavior remains unverified here.


Version 1.15 adds explicitly labeled read-only graphics viewing for IFFs without any active object definition, plus per-storey static rendering. Inactive XXXX data is never activated as an OBJD, and catalog editing/thumbnail embedding are not enabled for definition-less files. Stored groups still use bounded parsers/render budgets; unsupported active definitions, missing palettes/external resources and visible dynamic layers retain their protections. Uploaded assets are not modified during inspection or bundled with releases. This is not in-game functionality verification or script execution.
