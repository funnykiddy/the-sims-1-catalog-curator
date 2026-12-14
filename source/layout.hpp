/* SPDX-License-Identifier: MPL-2.0
 * Logical-pixel layouts shared by the Windows UI and portable geometry checks.
 */
#pragma once
#include <array>
#include <algorithm>
namespace sclayout {
struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
};
enum IdScanner {
    IdScope,
    IdChoose,
    IdRecursive,
    IdScan,
    IdStop,
    IdSummary,
    IdSearchLabel,
    IdSearch,
    IdMatches,
    IdList,
    IdPreview,
    IdDetails,
    IdStatus,
    IdView,
    IdCsv,
    IdText,
    IdWarnings,
    IdHelp,
    IdClose,
    IdRepair,
    IdScannerCount
};
inline std::array<Rect, IdScannerCount> ids(int w, int h) {
    std::array<Rect, IdScannerCount> r{};
    r[IdScope] = {12, 12, w - 166, 28};
    r[IdChoose] = {w - 146, 12, 134, 28};
    r[IdRecursive] = {12, 48, 180, 28};
    r[IdScan] = {204, 48, 106, 28};
    r[IdStop] = {318, 48, 106, 28};
    r[IdRepair] = {436, 48, 166, 28};
    r[IdSummary] = {12, 84, w - 24, 60};
    r[IdSearchLabel] = {12, 156, 56, 20};
    r[IdSearch] = {72, 152, w - 338, 27};
    r[IdMatches] = {w - 254, 152, 242, 27};
    r[IdList] = {12, 190, w - 24, h - 440};
    r[IdPreview] = {12, h - 238, 180, 146};
    r[IdDetails] = {204, h - 238, w - 216, 146};
    r[IdStatus] = {12, h - 84, w - 24, 34};
    r[IdView] = {12, h - 40, 132, 28};
    r[IdCsv] = {152, h - 40, 118, 28};
    r[IdText] = {278, h - 40, 118, 28};
    r[IdWarnings] = {404, h - 40, 126, 28};
    r[IdHelp] = {538, h - 40, 80, 28};
    r[IdClose] = {w - 104, h - 40, 92, 28};
    return r;
}
enum IdRepair {
    RepairNote,
    RepairGroupsLabel,
    RepairGroups,
    RepairLeftLabel,
    RepairLeftChoice,
    RepairLeftPreview,
    RepairLeftView,
    RepairLeftDetails,
    RepairRightLabel,
    RepairRightChoice,
    RepairRightPreview,
    RepairRightView,
    RepairRightDetails,
    RepairReviewed,
    RepairLeave,
    RepairNewLeft,
    RepairNewRight,
    RepairRecycleLeft,
    RepairRecycleRight,
    RepairSuggest,
    RepairClear,
    RepairReview,
    RepairExport,
    RepairReadOnly,
    RepairAcknowledge,
    RepairBackups,
    RepairUndo,
    RepairStop,
    RepairHelp,
    RepairApply,
    RepairClose,
    IdRepairCount
};
inline std::array<Rect, IdRepairCount> repair(int w, int h) {
    std::array<Rect, IdRepairCount> r{};
    int left = 208, gap = 16, width = (w - left - 12 - gap) / 2, right = left + width + gap;
    int previewHeight = h < 641 ? 72 : 110, viewY = 132 + previewHeight, detailsY = viewY + 36;
    r[RepairNote] = {12, 12, w - 24, 42};
    r[RepairGroupsLabel] = {12, 64, 180, 20};
    r[RepairGroups] = {12, 90, 180, h - 332};
    int choice[] = {RepairLeftChoice, RepairRightChoice},
        label[] = {RepairLeftLabel, RepairRightLabel},
        image[] = {RepairLeftPreview, RepairRightPreview},
        view[] = {RepairLeftView, RepairRightView},
        details[] = {RepairLeftDetails, RepairRightDetails},
        change[] = {RepairNewLeft, RepairNewRight},
        remove[] = {RepairRecycleLeft, RepairRecycleRight};
    for (int i = 0; i < 2; i++) {
        int x = i ? right : left;
        r[label[i]] = {x, 64, width, 20};
        r[choice[i]] = {x, 88, width, 28};
        r[image[i]] = {x, 124, width, previewHeight};
        r[view[i]] = {x, viewY, width, 28};
        r[details[i]] = {x, detailsY, width, h - 242 - detailsY};
        r[change[i]] = {x, h - 230, width, 28};
        r[remove[i]] = {x, h - 194, width, 28};
    }
    r[RepairReviewed] = {12, h - 230, 180, 28};
    r[RepairLeave] = {12, h - 194, 180, 28};
    r[RepairSuggest] = {12, h - 158, 190, 28};
    r[RepairClear] = {210, h - 158, 116, 28};
    r[RepairReview] = {334, h - 158, 130, 28};
    r[RepairExport] = {472, h - 158, 126, 28};
    r[RepairReadOnly] = {12, h - 122, w - 24, 24};
    r[RepairAcknowledge] = {12, h - 88, w - 24, 26};
    r[RepairBackups] = {12, h - 40, 124, 28};
    r[RepairUndo] = {144, h - 40, 110, 28};
    r[RepairStop] = {262, h - 40, 68, 28};
    r[RepairHelp] = {338, h - 40, 64, 28};
    r[RepairApply] = {w - 330, h - 40, 214, 28};
    r[RepairClose] = {w - 104, h - 40, 92, 28};
    return r;
}
enum Assistance {
    AssistSearchLabel,
    AssistSearch,
    AssistListLabel,
    AssistList,
    AssistTitle,
    AssistBody,
    AssistClose,
    AssistanceCount
};
inline std::array<Rect, AssistanceCount> help(int w, int h) {
    std::array<Rect, AssistanceCount> r{};
    r[AssistSearchLabel] = {12, 12, 230, 20};
    r[AssistSearch] = {12, 36, 230, 27};
    r[AssistListLabel] = {12, 76, 230, 20};
    r[AssistList] = {12, 100, 230, h - 154};
    r[AssistTitle] = {258, 12, w - 270, 28};
    r[AssistBody] = {258, 48, w - 270, h - 102};
    r[AssistClose] = {w - 112, h - 40, 100, 28};
    return r;
}
inline std::array<Rect, AssistanceCount> about(int w, int h) {
    std::array<Rect, AssistanceCount> r{};
    r[AssistTitle] = {12, 12, w - 24, 28};
    r[AssistBody] = {12, 48, w - 24, h - 102};
    r[AssistClose] = {w - 112, h - 40, 100, 28};
    return r;
}
enum Viewer {
    ViewerRotateLeft,
    ViewerRotateRight,
    ViewerFar,
    ViewerMedium,
    ViewerNear,
    ViewerCenter,
    ViewerClose,
    ViewerStateLabel,
    ViewerState,
    ViewerName,
    ViewerExport,
    ViewerStatus,
    ViewerCanvas,
    ViewerLevelLabel,
    ViewerLevel,
    ViewerGrid,
    ViewerWalls,
    ViewerAdult,
    ViewerReset,
    ViewerLayers,
    ViewerCount
};
inline std::array<Rect, ViewerCount> viewer(int w, int h, bool storeys = false) {
    std::array<Rect, ViewerCount> r{};
    r[ViewerRotateLeft] = {12, 10, 100, 28};
    r[ViewerRotateRight] = {120, 10, 100, 28};
    r[ViewerFar] = {232, 10, 60, 28};
    r[ViewerMedium] = {300, 10, 80, 28};
    r[ViewerNear] = {388, 10, 60, 28};
    r[ViewerCenter] = {460, 10, 82, 28};
    r[ViewerClose] = {w - 90, 10, 78, 28};
    r[ViewerStateLabel] = {12, 48, 82, 20};
    r[ViewerState] = {100, 44, 210, 28};
    r[ViewerName] = {322, 46, w - 468, 22};
    r[ViewerExport] = {w - 134, 44, 122, 28};
    r[ViewerStatus] = {12, h - 26, w - 24, 22};
    r[ViewerCanvas] = {0, 112, w, h - 146};
    r[ViewerLayers] = {230, 80, 80, 26};
    r[ViewerGrid] = {318, 80, 68, 26};
    r[ViewerWalls] = {388, 80, 72, 26};
    r[ViewerAdult] = {462, 80, 96, 26};
    r[ViewerReset] = {w - 90, 80, 78, 26};
    if (storeys) {
        r[ViewerLevelLabel] = {12, 84, 82, 20};
        r[ViewerLevel] = {100, 80, 122, 28};
    }
    return r;
}
enum Main {
    OpenFolder,
    OpenFar,
    Path,
    Refresh,
    FoldersLabel,
    FilterLabel,
    Filter,
    Tree,
    Files,
    Preview,
    ObjectLabel,
    Object,
    Details,
    Description,
    Badge,
    Status,
    Edit,
    View,
    Save,
    Delete,
    Backups,
    ModeLabel,
    Mode,
    BackNav,
    ForwardNav,
    GlobalSearch,
    MainCount
};
inline std::array<Rect, MainCount> main(int w, int h) {
    std::array<Rect, MainCount> r{};
    int tree = std::min(280, std::max(170, w / 4)), bodyTop = 82, details = h - 224,
        bodyHeight = std::max(80, details - bodyTop - 10);
    r[BackNav] = {10, 10, 34, 28};
    r[ForwardNav] = {48, 10, 34, 28};
    r[GlobalSearch] = {w - 202, 10, 102, 28};
    r[OpenFolder] = {90, 10, 108, 28};
    r[OpenFar] = {206, 10, 96, 28};
    r[Path] = {310, 10, w - 520, 28};
    r[Refresh] = {w - 94, 10, 84, 28};
    r[ModeLabel] = {10, 53, 44, 20};
    r[Mode] = {60, 48, tree - 50, 26};
    r[FoldersLabel] = {tree + 22, 48, 174, 26};
    r[FilterLabel] = {tree + 204, 53, 132, 20};
    r[Filter] = {tree + 348, 48, w - tree - 358, 26};
    r[Tree] = {10, bodyTop, tree, bodyHeight};
    r[Files] = {tree + 22, bodyTop, w - tree - 32, bodyHeight};
    r[Preview] = {10, details, 128, 133};
    r[ObjectLabel] = {150, details, w - 160, 20};
    r[Object] = {150, details + 22, w - 160, 26};
    r[Details] = {150, details + 53, w - 160, 20};
    r[Description] = {150, details + 76, w - 160, 57};
    r[Badge] = {10, h - 45, w - 20, 20};
    r[Status] = {10, h - 23, w - 20, 22};
    int button = (w - 60) / 5;
    for (int i = 0; i < 5; i++)
        r[Edit + i] = {10 + i * (button + 10), h - 81, button, 29};
    return r;
}
enum SurfaceEditor {
    SurfaceNameLabel,
    SurfaceName,
    SurfacePriceLabel,
    SurfacePrice,
    SurfaceLanguageLabel,
    SurfaceLanguage,
    SurfaceReadOnly,
    SurfaceAllText,
    SurfaceAllPrice,
    SurfacePriceNote,
    SurfaceDescriptionLabel,
    SurfaceDescription,
    SurfacePreviewLabel,
    SurfacePreview,
    SurfaceNote,
    SurfaceView,
    SurfaceExport,
    SurfaceSave,
    SurfaceCancel,
    SurfaceEditorCount
};
enum SelectionReview {
    SelectionNote,
    SelectionProgress,
    SelectionBody,
    SelectionStatus,
    SelectionHelp,
    SelectionRun,
    SelectionStop,
    SelectionReviewCount
};
inline std::array<Rect, SelectionReviewCount> selectionReview(int w, int h) {
    return {{{12, 12, w - 24, 62},
             {12, 82, w - 24, 22},
             {12, 116, w - 24, h - 216},
             {12, h - 86, w - 24, 34},
             {12, h - 40, 84, 28},
             {w - 342, h - 40, 210, 28},
             {w - 120, h - 40, 108, 28}}};
}
inline std::array<Rect, SurfaceEditorCount> surfaceEditor(int w, int h) {
    std::array<Rect, SurfaceEditorCount> r{};
    int desc = (w - 24) * 60 / 100;
    r[SurfaceNameLabel] = {12, 10, w - 320, 20};
    r[SurfaceName] = {12, 32, w - 320, 27};
    r[SurfacePriceLabel] = {w - 296, 10, 100, 20};
    r[SurfacePrice] = {w - 296, 32, 100, 27};
    r[SurfaceLanguageLabel] = {w - 184, 10, 172, 20};
    r[SurfaceLanguage] = {w - 184, 32, 172, 27};
    r[SurfaceReadOnly] = {12, 72, 112, 25};
    r[SurfaceAllText] = {138, 72, w - 150, 25};
    r[SurfaceAllPrice] = {138, 106, w - 150, 25};
    r[SurfacePriceNote] = {12, 140, w - 24, 24};
    r[SurfaceDescriptionLabel] = {12, 174, desc, 20};
    r[SurfaceDescription] = {12, 198, desc, h - 298};
    r[SurfacePreviewLabel] = {desc + 28, 174, w - desc - 40, 20};
    r[SurfacePreview] = {desc + 28, 198, w - desc - 40, h - 298};
    r[SurfaceNote] = {12, h - 84, w - 24, 30};
    r[SurfaceView] = {12, h - 40, 136, 28};
    r[SurfaceExport] = {156, h - 40, 132, 28};
    r[SurfaceSave] = {w - 238, h - 40, 108, 28};
    r[SurfaceCancel] = {w - 118, h - 40, 106, 28};
    return r;
}
enum SurfaceViewer {
    SurfaceFar,
    SurfaceMedium,
    SurfaceNear,
    SurfaceCenter,
    SurfaceExportImage,
    SurfaceClose,
    SurfaceFrameLabel,
    SurfaceFrame,
    SurfaceTitle,
    SurfaceStatus,
    SurfaceRegenerate,
    SurfaceImportAngle,
    SurfaceImportScaled,
    SurfaceSaveAngles,
    SurfaceDiscardAngles,
    SurfaceCanvas,
    SurfaceViewerCount
};
inline std::array<Rect, SurfaceViewerCount>
surfaceViewer(int w, int h, bool editable = false, bool wall = true) {
    std::array<Rect, SurfaceViewerCount> r{};
    r[SurfaceFar] = {12, 10, 60, 28};
    r[SurfaceMedium] = {80, 10, 80, 28};
    r[SurfaceNear] = {168, 10, 60, 28};
    r[SurfaceCenter] = {244, 10, 80, 28};
    r[SurfaceExportImage] = {336, 10, 132, 28};
    r[SurfaceClose] = {w - 102, 10, 90, 28};
    r[SurfaceFrameLabel] = {12, 50, 60, 20};
    r[SurfaceFrame] = {80, 44, 242, 28};
    r[SurfaceTitle] = {338, 48, w - 350, 22};
    r[SurfaceStatus] = {12, h - 28, w - 24, 22};
    int top = 84;
    if (editable) {
        r[SurfaceRegenerate] = {12, 80, 154, 28};
        if (wall) {
            r[SurfaceImportAngle] = {174, 80, 143, 28};
            r[SurfaceImportScaled] = {325, 80, 114, 28};
        }
        r[SurfaceSaveAngles] = {wall ? 447 : 174, 80, 101, 28};
        r[SurfaceDiscardAngles] = {wall ? 556 : 283, 80, 66, 28};
        top = 118;
    }
    r[SurfaceCanvas] = {0, top, w, h - top - 40};
    return r;
}
enum Editor {
    NameLabel,
    Name,
    PriceLabel,
    Price,
    LanguageLabel,
    Language,
    ReadOnly,
    Disabled,
    AllLanguages,
    DescriptionLabel,
    DescriptionBox,
    EditorPreview,
    Note,
    Tab,
    Help,
    EditorView,
    EditorInteractions,
    EditorPresets,
    SaveButton,
    CancelButton,
    EditorCount
};
inline std::array<Rect, EditorCount> editor(int w, int h) {
    std::array<Rect, EditorCount> r{};
    int content = w - 24, desc = content * 62 / 100, descHeight = std::max(164, (h - 238) / 2),
        price = 12 + content * 60 / 100, language = price + 100;
    r[NameLabel] = {12, 10, content * 60 / 100 - 12, 20};
    r[Name] = {12, 32, content * 60 / 100 - 12, 27};
    r[PriceLabel] = {price, 10, 92, 20};
    r[Price] = {price, 32, 84, 27};
    r[LanguageLabel] = {language, 10, w - language - 12, 20};
    r[Language] = {language, 32, w - language - 12, 27};
    r[ReadOnly] = {12, 71, 112, 25};
    r[Disabled] = {134, 71, 115, 25};
    r[AllLanguages] = {260, 71, w - 272, 25};
    r[DescriptionLabel] = {12, 104, desc, 20};
    r[DescriptionBox] = {12, 126, desc, descHeight};
    r[EditorPreview] = {28 + desc, 126, w - desc - 40, descHeight};
    r[Note] = {12, 126 + descHeight + 4, content, 20};
    int top = 126 + descHeight + 30;
    r[Tab] = {12, top, content, h - top - 55};
    r[Help] = {24, top + 30, content - 24, 20};
    r[EditorView] = {12, h - 41, 132, 29};
    r[EditorInteractions] = {152, h - 41, 156, 29};
    r[EditorPresets] = {316, h - 41, 112, 29};
    r[SaveButton] = {w - 238, h - 41, 108, 29};
    r[CancelButton] = {w - 118, h - 41, 106, 29};
    return r;
}
enum Presets {
    PresetNote,
    PresetLabel,
    PresetList,
    PresetGroupsLabel,
    PresetGroups,
    PresetValuesLabel,
    PresetPreviewLabel,
    PresetPreview,
    PresetStatus,
    PresetSaveDraft,
    PresetSaveCurrent,
    PresetUpdate,
    PresetRename,
    PresetDelete,
    PresetHelp,
    PresetUse,
    PresetClose,
    PresetCount
};
inline std::array<Rect, PresetCount> presets(int w, int h) {
    std::array<Rect, PresetCount> r{};
    r[PresetNote] = {12, 12, w - 24, 42};
    r[PresetLabel] = {12, 68, 220, 20};
    r[PresetList] = {12, 94, 220, h - 326};
    r[PresetGroupsLabel] = {248, 68, 220, 20};
    r[PresetGroups] = {248, 94, 220, 218};
    r[PresetValuesLabel] = {484, 68, w - 496, 20};
    r[PresetPreviewLabel] = {248, 330, w - 260, 20};
    r[PresetPreview] = {248, 358, w - 260, h - 450};
    r[PresetStatus] = {248, h - 82, w - 260, 32};
    r[PresetSaveDraft] = {12, h - 214, 220, 28};
    r[PresetSaveCurrent] = {12, h - 178, 220, 28};
    r[PresetUpdate] = {12, h - 142, 220, 28};
    r[PresetRename] = {12, h - 106, 104, 28};
    r[PresetDelete] = {128, h - 106, 104, 28};
    r[PresetHelp] = {12, h - 40, 132, 28};
    r[PresetUse] = {w - 318, h - 40, 194, 28};
    r[PresetClose] = {w - 112, h - 40, 100, 28};
    return r;
}
inline Rect presetCategory(int w, int columns, int index, bool label) {
    int width = (w - 496 - (columns - 1) * 12) / columns;
    return {484 + index * (width + 12), label ? 94 : 118, width, label ? 20 : 194};
}
inline Rect category(const Rect& tab, int columns, int index, bool label) {
    int gap = 12, width = (tab.w - 24 - (columns - 1) * gap) / std::max(1, columns);
    return {tab.x + 12 + index * (width + gap),
            tab.y + (label ? 55 : 77),
            width,
            label ? 20 : std::max(40, tab.h - 89)};
}
enum BackupManager {
    BackupSummary,
    BackupRefresh,
    BackupFolder,
    BackupList,
    BackupDetails,
    BackupStatus,
    RestoreOriginal,
    RestoreAs,
    DeleteSelected,
    DeleteAll,
    BackupClose,
    BackupManagerCount
};
inline std::array<Rect, BackupManagerCount> backups(int w, int h) {
    std::array<Rect, BackupManagerCount> r{};
    r[BackupSummary] = {12, 12, w - 244, 48};
    r[BackupRefresh] = {w - 228, 14, 92, 28};
    r[BackupFolder] = {w - 128, 14, 116, 28};
    r[BackupList] = {12, 70, w - 24, h - 258};
    r[BackupDetails] = {12, h - 178, w - 24, 90};
    r[BackupStatus] = {12, h - 78, w - 24, 24};
    r[RestoreOriginal] = {12, h - 40, 136, 28};
    r[RestoreAs] = {156, h - 40, 108, 28};
    r[DeleteSelected] = {272, h - 40, 132, 28};
    r[DeleteAll] = {412, h - 40, 112, 28};
    r[BackupClose] = {w - 104, h - 40, 92, 28};
    return r;
}
enum InteractionEditor {
    InteractionSummary,
    InteractionListLabel,
    InteractionList,
    InteractionTab,
    InteractionStatus,
    InteractionView,
    InteractionApply,
    InteractionCancel,
    InteractionEditorCount
};
inline std::array<Rect, InteractionEditorCount> interactions(int w, int h) {
    std::array<Rect, InteractionEditorCount> r{};
    r[InteractionSummary] = {12, 12, w - 24, 42};
    r[InteractionListLabel] = {12, 66, 224, 20};
    r[InteractionList] = {12, 90, 224, h - 188};
    r[InteractionTab] = {248, 66, w - 260, h - 164};
    r[InteractionStatus] = {12, h - 86, w - 24, 34};
    r[InteractionView] = {12, h - 40, 132, 28};
    r[InteractionApply] = {w - 318, h - 40, 194, 28};
    r[InteractionCancel] = {w - 112, h - 40, 100, 28};
    return r;
}
enum InteractionGeneral {
    InteractionNameLabel,
    InteractionName,
    InteractionLanguageLabel,
    InteractionLanguage,
    InteractionAvailability,
    InteractionAdults,
    InteractionChildren,
    InteractionVisitors,
    InteractionConsecutive,
    InteractionAccessNote,
    InteractionGeneralCount
};
inline std::array<Rect, InteractionGeneralCount> interactionGeneral(int w, int) {
    std::array<Rect, InteractionGeneralCount> r{};
    r[InteractionNameLabel] = {264, 108, w - 292, 20};
    r[InteractionName] = {264, 132, w - 292, 27};
    r[InteractionLanguageLabel] = {264, 174, 140, 20};
    r[InteractionLanguage] = {412, 170, w - 436, 27};
    r[InteractionAvailability] = {264, 214, w - 292, 20};
    r[InteractionAdults] = {264, 240, 145, 25};
    r[InteractionChildren] = {424, 240, 145, 25};
    r[InteractionVisitors] = {584, 240, w - 608, 25};
    r[InteractionConsecutive] = {264, 276, w - 292, 25};
    r[InteractionAccessNote] = {264, 318, w - 292, 90};
    return r;
}
enum InteractionAdvanced {
    AttenuationLabel,
    Attenuation,
    CustomAttenuationLabel,
    CustomAttenuation,
    AutonomyLabel,
    Autonomy,
    InteractionAutoFirst,
    MotiveLabel,
    MotiveList,
    MotiveMinimumLabel,
    MotiveMinimum,
    MotiveMaximumLabel,
    MotiveMaximum,
    PersonalityLabel,
    Personality,
    MotiveNote,
    InteractionAdvancedCount
};
inline std::array<Rect, InteractionAdvancedCount> interactionAdvanced(int w, int h) {
    std::array<Rect, InteractionAdvancedCount> r{};
    r[AttenuationLabel] = {264, 108, 142, 20};
    r[Attenuation] = {410, 104, w - 434, 27};
    r[CustomAttenuationLabel] = {264, 144, 142, 20};
    r[CustomAttenuation] = {410, 140, w - 434, 27};
    r[AutonomyLabel] = {264, 180, 142, 20};
    r[Autonomy] = {410, 176, 144, 27};
    r[InteractionAutoFirst] = {566, 178, w - 590, 25};
    r[MotiveLabel] = {264, 214, w - 292, 20};
    r[MotiveList] = {264, 238, w - 292, h - 424};
    r[MotiveMinimumLabel] = {264, h - 180, 130, 20};
    r[MotiveMinimum] = {264, h - 158, 130, 26};
    r[MotiveMaximumLabel] = {406, h - 180, 130, 20};
    r[MotiveMaximum] = {406, h - 158, 130, 26};
    r[PersonalityLabel] = {548, h - 180, w - 572, 20};
    r[Personality] = {548, h - 158, w - 572, 26};
    r[MotiveNote] = {264, h - 126, w - 292, 20};
    return r;
}
} // namespace sclayout
