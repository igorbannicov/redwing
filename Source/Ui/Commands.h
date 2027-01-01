#pragma once

namespace daw
{
// Everything the user can do from the menus or with a key. The values are the menu item ids.
enum Command
{
    miNewSession = 1, miOpenSession, miSave, miRestoreBackup, miImport, miRender, miOptions, miQuit,
    miUndo = 20, miRedo, miCopy, miPaste, miDuplicate, miDelete, miSplit, miSelectAll, miNewTrack, miCut, miRemoveTrack, miGlue, miHeal, miNewDrumKit,
    miMixer = 40, miRoll, miHideDock, miZoomIn, miZoomOut, miZoomFit, miFollow, miSnap, miMetronome, miLoop, miToggleMixer, miRouting,
    miPlay = 60, miStop, miRecord, miToStart, miToEnd, miPlayPause,
    miShortcuts = 80, miAbout,
    miSavePackage = 100, miAddStretchMarker, miAutoStretch, miReverseTake, miNextTake, miNormalize, miTempoMarker, miInsertMarker, miInsertRegion, miNextMarker, miPrevMarker, miDarkTheme, miItemProperties, miRippleCycle, miDuplicateTrack, miPunch, miMarkerList, miSmartTempo, miPrevTake, miMixDoctor, miCompareReference, miRenameSession, miSaveAs, miMasterTrack, miThemeLight, miThemeDark, miThemeSystem, miTroubleSpot, miKeyboard, miDetachPanel, miThemeVatra, miThemeLumen, miThemeLinen, miThemeEmber, miThemePorcelain, miThemeClassicLight, miThemeClassicDark, miPitchEditor, miSpectrogram, miBackToSong
};
}
