#pragma once

#include "platform/systemcall.h"
#include "runtime/structures.h"
#include "runtime/wstring.h"

#include <cstddef>
#include <cstdint>

class BitFont;
class ConvertClass;
class MovieHandle;
class SHPStruct;
class Surface;
struct BytePalette;
namespace NetShare {
struct ListCell;
}

// The art of the owner-drawn shell dialogs (YRpp OwnerDraw.h). Only the
// frame the in-game dialogs are drawn in is declared so far: ten shapes,
// three palettes and the eight rectangles laid out from the shapes' sizes.
// YRpp names one of the shapes (SmallButtonAnimShape) and the getter of
// one palette (GetSmallButtonAnimConvert); the other names are chosen by
// the file each one holds and carry (?) at their functions.
namespace OwnerDraw {

// The frame's shapes, each with whether the loader allocated it (the
// flag FileSystem::LoadWholeFileEx sets; a shape read from a mix archive
// is not freed).
extern SHPStruct * SmallButtonAnimShape;  // 0xB0FAC4  SDBTNANM.SHP
extern SHPStruct * MapButtonShape;        // 0xB0F9DC  SDMPBTN.SHP
extern SHPStruct * WarningTemplateShape;  // 0xB0FAC0  SDWRNTMP.SHP
extern SHPStruct * MainScreenSmallShape;  // 0xB0FB50  MNSCRNS.SHP (640 wide)
extern SHPStruct * MainScreenLargeShape;  // 0xB0FA04  MNSCRNL.SHP
extern SHPStruct * SideTopShape;          // 0xB0FAF8  SDTP.SHP
extern SHPStruct * ButtonBackgroundShape; // 0xB0FA74  SDBTNBKGD.SHP
extern SHPStruct * SideBottomShape;       // 0xB0FA38  SDBTM.SHP
extern SHPStruct * LowerScreenSmallShape; // 0xB0FAE8  LWSCRNS.SHP
extern SHPStruct * LowerScreenLargeShape; // 0xB0FA54  LWSCRNL.SHP
extern bool FrameShapeAllocated[10];      // 0xB0FC95  in the order above

// The frame's palettes as ConvertClass::CreateFromFile makes them.
extern BytePalette * ShellPalette;           // 0xB0FBC8  SHELL.PAL
extern ConvertClass * ShellConvert;          // 0xB0FBCC
extern BytePalette * Shell2Palette;          // 0xB0FBD0  SHELL2.PAL
extern ConvertClass * Shell2Convert;         // 0xB0FBD4
extern BytePalette * SmallButtonAnimPalette; // 0xB0FBD8  SDBTNANM.PAL
extern ConvertClass * SmallButtonAnimConvert; // 0xB0FBDC

// Whether the frame is loaded.
extern bool FrameLoaded; // 0xB0FBE0

// The frame's rectangles (X, Y, Width, Height), each allocated by the
// layout: the small-button animation, the map button, the warning
// template, the main screen, the side top, the button background, the
// side bottom and the lower screen.
extern RectangleStruct * SmallButtonAnimRect;  // 0xB0FC10
extern RectangleStruct * MapButtonRect;        // 0xB0FC14
extern RectangleStruct * WarningTemplateRect;  // 0xB0FC18
extern RectangleStruct * MainScreenRect;       // 0xB0FC1C
extern RectangleStruct * SideTopRect;          // 0xB0FC20
extern RectangleStruct * ButtonBackgroundRect; // 0xB0FC24
extern RectangleStruct * SideBottomRect;       // 0xB0FC28
extern RectangleStruct * LowerScreenRect;      // 0xB0FC2C

// How many button backgrounds fit between the side top and the bottom of
// the screen.
extern int ButtonBackgroundCount; // 0xB0FA20

// YRpp's name: the in-game sidebar's side button (SIDEBTTN.SHP; the side
// art's loader LoadSideShapes reads it).
extern SHPStruct * SideButtonShape; // 0xB0F9EC

// (?) Three rectangles of the in-game sidebar the dialog layout reads:
// the first button slot (SIDE2.SHP's; its Height is one slot's), the
// piece below the slots (SIDE3.SHP's) and the one below that (ADDON.SHP's).
// The side art's layout (LayoutSideArt) allocates them. Named by
// behavior.
extern RectangleStruct * InGameButtonSlotRect; // 0xB0FC48
extern RectangleStruct * InGameSideBottomRect; // 0xB0FC4C
extern RectangleStruct * InGameSideBaseRect;   // 0xB0FC50

// ---- The in-game sidebar's art (wave 18a, foundation pass;
// src/ui/ownerdrawside.cpp). Named by behavior after the files, (?) each.
//
// The side art's sixteen shapes, each with whether the loader allocated
// it (FileSystem::LoadWholeFileEx's flag; a shape the mix cache answers
// is not). SideShapeAllocated's order is the flags' in memory: SIDEBTTN
// (SideButtonShape), BKGDSM, BKGDMD, BKGDLG, CREDITS
// (TabClass::unknown_B0FB08), TOP, RADAR (TabClass::unknown_B0FA68),
// SIDE1, SIDE2, SIDE2B, SIDE3, ADDON, LSPACER (TabClass::unknown_B0FA3C),
// LENDCAP (unknown_B0FA90), BTTNBKGD (unknown_B0FAA8) and RENDCAP
// (unknown_B0FABC). The Yuri side (the scenario's PlayerSideIndex 2) has
// its own RADARY, BKGDSMY, BKGDMDY and BKGDLGY.SHP.
enum SideShape : int
{
	SideShapeButton,
	SideShapeBackgroundSmall,
	SideShapeBackgroundMedium,
	SideShapeBackgroundLarge,
	SideShapeCredits,
	SideShapeTop,
	SideShapeRadar,
	SideShapeSide1,
	SideShapeSide2,
	SideShapeSide2B,
	SideShapeSide3,
	SideShapeAddon,
	SideShapeLeftSpacer,
	SideShapeLeftEndCap,
	SideShapeButtonBackground,
	SideShapeRightEndCap,
	SideShapeCount,
};
extern SHPStruct * SideBackgroundSmallShape;  // 0xB0FAD4  BKGDSM.SHP (640 wide)
extern SHPStruct * SideBackgroundMediumShape; // 0xB0FAC8  BKGDMD.SHP (800 wide)
extern SHPStruct * SideBackgroundLargeShape;  // 0xB0FA50  BKGDLG.SHP
extern SHPStruct * SideTopPieceShape;         // 0xB0F9E0  TOP.SHP
extern SHPStruct * Side1Shape;                // 0xB0FA70  SIDE1.SHP
extern SHPStruct * Side2Shape;                // 0xB0FAFC  SIDE2.SHP (one button slot)
extern SHPStruct * Side2BShape;               // 0xB0FA00  SIDE2B.SHP
extern SHPStruct * Side3Shape;                // 0xB0FA8C  SIDE3.SHP
extern SHPStruct * AddonShape;                // 0xB0FA48  ADDON.SHP
extern bool SideShapeAllocated[SideShapeCount]; // 0xB0FC9F

// The side art's palettes (ConvertClass::CreateFromFile). SideButtonConvert
// (0xB0FBE8, above) is SIDEBAR.PAL's and YuriFlagConvert (0xB0FC08)
// YRII.PAL's. The Yuri side reads UIBKGDY.PAL for the background and
// RADARYURI.PAL for the radar.
extern BytePalette * SidebarPalette;         // 0xB0FBE4  SIDEBAR.PAL
extern BytePalette * SideBackgroundPalette;  // 0xB0FBEC  UIBKGD.PAL
extern ConvertClass * SideBackgroundConvert; // 0xB0FBF0
extern BytePalette * RadarPalette;           // 0xB0FBF4  SIDEBAR.PAL
extern ConvertClass * RadarConvert;          // 0xB0FBF8
extern BytePalette * ObserverPalette;        // 0xB0FBFC  OBSERVER.PAL
extern ConvertClass * ObserverConvert;       // 0xB0FC00
extern BytePalette * YuriFlagPalette;        // 0xB0FC04  YRII.PAL

// The side art's rectangles (LayoutSideArt), with InGameButtonSlotRect,
// InGameSideBottomRect and InGameSideBaseRect (above),
// DisplayClass::BottomStripRect (0xB0FC58) and TabClass::unknown_B0FC60,
// B0FC64, B0FC68 and B0FC6C (the command bar's left end cap open and
// closed, one button background, the right end cap): the background, the
// credits counter, the top piece, the radar, the top piece and radar
// together, SIDE1, the column from SIDE1 to SIDE3 and the left spacer.
extern RectangleStruct * SideBackgroundRect; // 0xB0FC30
extern RectangleStruct * CreditsRect;        // 0xB0FC34
extern RectangleStruct * SideTopPieceRect;   // 0xB0FC38
extern RectangleStruct * RadarRect;          // 0xB0FC3C
extern RectangleStruct * TopAndRadarRect;    // 0xB0FC40
extern RectangleStruct * Side1Rect;          // 0xB0FC44
extern RectangleStruct * SideColumnRect;     // 0xB0FC54
extern RectangleStruct * LeftSpacerRect;     // 0xB0FC5C

// How many button slots (SIDE2.SHP) fit in the column (0xB0FADC), and the
// command bar's measures the layout keeps: the left end cap's X
// (0xB0FAD8), the closed end cap's X (0xB0FAA4) and the width from the
// left end cap's right edge to the right end cap (0xB0FA78).
extern int SideButtonSlotCount;  // 0xB0FADC
extern int CommandBarLeftX;      // 0xB0FAD8
extern int CommandBarClosedX;    // 0xB0FAA4
extern int CommandBarInnerWidth; // 0xB0FA78

// The text colours of the three sides (their initial values from 0x72A940,
// 0x72A960 and 0x72A980): Allied (side 0) light blue, Soviet (1) and the
// rest yellow.
extern ColorStruct AlliedTextColor; // 0xB0F9D8  {0xA4, 0xD2, 0xFF}
extern ColorStruct SovietTextColor; // 0xB0FB04  {0xFF, 0xFF, 0}
extern ColorStruct OtherTextColor;  // 0xB0FAA0  {0xFF, 0xFF, 0}

// (?) The side art freed (each a __fastcall without arguments): the
// sixteen shapes (each freed when allocated, its flag cleared, the pointer
// cleared either way; SIDEBTTN first, then the flag order); the five
// palettes (each palette freed, its name forgotten by the mix cache
// (MixFileClass::Forget_Cached: YRII, OBSERVER, SIDEBAR twice and UIBKGD.PAL;
// the Yuri names are not, quirk kept), its convert deleted through slot 0
// with 1, in the order YRII, OBSERVER, the radar's, SIDEBAR, the
// background's); the sixteen rectangles 0xB0FC30..0xB0FC6C (freed and
// cleared in address order).
void FreeSideShapes();
void FreeSidePalettes();
void FreeSideRects();

// (?) The sixteen shapes read (FileSystem::LoadWholeFileEx, each with its
// flag): the radar and the three backgrounds by side (the Yuri ones for
// PlayerSideIndex 2), then SIDEBTTN, CREDITS, TOP, SIDE1, SIDE2, SIDE2B,
// SIDE3, ADDON, LSPACER, LENDCAP, BTTNBKGD and RENDCAP.
void LoadSideShapes();

// (?) The side palettes read (ConvertClass::CreateFromFile): UIBKGDY.PAL
// and RADARYURI.PAL for the Yuri side, else SIDEBAR.PAL for the radar and
// UIBKGD.PAL; then SIDEBAR.PAL, OBSERVER.PAL and YRII.PAL. The old ones are
// not freed.
void LoadSidePalettes();

// (?) The side art laid out for a screen of `width` by `height` (a
// __fastcall: width in ECX, height in EDX; the art loaded): sixteen
// rectangles allocated (the old ones not freed). The background at 0, 0
// (the small shape at width 640, the medium one at 800, else the large
// one); the column at the right edge as wide as CREDITS: the credits, the
// top piece, the radar, SIDE1, the button slots, SIDE3 and ADDON stacked
// from the top, as many slots as fit in the height
// (SideButtonSlotCount); the bottom strip along the bottom (32 high,
// GameOptionsClass's ScreenWidth less 0xA8 wide) and the command bar's
// pieces on it, its button backgrounds as many as fit between the end
// caps and the credits column (TabClass::unknown_B0F9E4), laid out from
// the right end cap leftward. Every count is an integer division (a
// SIDE2 or BTTNBKGD of size 0 faults the executable, and here).
void LayoutSideArt(int width, int height);

// (?) The side art made again: freed (shapes, palettes, rectangles),
// TabClass::unknown_B0FC0C cleared, the shapes and palettes read
// (LoadSidePalettes inline), the layout for GameOptionsClass's screen size,
// then unknown_B0FC0C set. A missing shape faults the executable in the
// layout, and here.
void Load_Side_Art();

// (?) The tooltip and counter text colour (CCToolTip::ToolTipTextColor,
// which is TabClass::unknown_B0FA1C) set for `side` (ECX): the Allied
// colour for 0, the Soviet one for 1, the other one otherwise. MERGE: the
// two declarations of 0xB0FA1C are both written.
void Set_Side_Color(int side);

// (?) Getters: SIDEBAR.PAL's palette, OBSERVER.PAL's and the radar's
// convert.
BytePalette * GetSidebarPalette();
BytePalette * GetObserverPalette();
ConvertClass * GetRadarConvert();

// (?) Load_Side_Art's two halves, functions of their own (nothing calls
// them): the shapes, palettes and layout read (as Load_Side_Art after its
// frees) with TabClass::unknown_B0FC0C then set (0x72F270); the shapes,
// palettes and rectangles freed with unknown_B0FC0C cleared (0x72F330).
// The pieces made again: the shapes freed then read (0x730660), the
// palettes freed then read (0x730670, LoadSidePalettes inline), the
// rectangles freed then laid out for `width` by `height` (0x730720, a
// __fastcall: ECX, EDX). Getters of YRII.PAL's palette, OBSERVER.PAL's
// convert, the radar's palette, the background's palette and convert, and
// GameOptionsClass's ScreenWidth and ScreenHeight (0x730740, 0x730750).
// Named by behavior.
void LoadSideArtUnfreed();
void FreeSideArt();
void ReloadSideShapes();
void ReloadSidePalettes();
void RelayoutSideArt(int width, int height);
BytePalette * GetYuriFlagPalette();
ConvertClass * GetObserverConvert();
BytePalette * GetRadarPalette();
BytePalette * GetSideBackgroundPalette();
ConvertClass * GetSideBackgroundConvert();
int GetScreenWidth();
int GetScreenHeight();

// (?) The animated shapes of four shell controls with their palettes'
// converts, named by the files their loaders read (wave 17a, shell pass;
// the loader 0x72D9A0 is LoadFSArt, 0x72CBA0 is Load_Wait_Cyclo in
// wol/waitdialog.cpp; the third is LoadScoreShapes with LoadScoreArt):
// FSASM/FSALG.SHP and FSALG.PAL, FSSSM/FSSLG.SHP and FSSLG.PAL, the
// side's ?SCRA??.SHP (ASCRAMD.SHP and others) and WAITCYLO.SHP with
// WAITCYLO.PAL. Each getter answers its convert.
extern SHPStruct * FSAShape;              // 0xB0FB48
extern SHPStruct * FSSShape;              // 0xB0FB10
extern SHPStruct * ScreenAnimShape;       // 0xB0FB30
extern SHPStruct * WaitCycloShape;        // 0xB0FAD0
extern ConvertClass * FSAConvert;         // 0xB0FCB4
extern ConvertClass * FSSConvert;         // 0xB0FCBC
extern ConvertClass * ScreenAnimConvert;  // 0xB0FBA8
extern ConvertClass * WaitCycloConvert;   // 0xB0FC78
ConvertClass * GetFSAConvert();
ConvertClass * GetFSSConvert();
ConvertClass * GetScreenAnimConvert();
ConvertClass * GetWaitCycloConvert();

// (?) The name of the warning animation's shape, "SDWRNANM.SHP" (a
// pointer in the data, 0x833688). Named by behavior.
extern char const * WarningAnimShapeName; // 0x833674

// ---- The online screens' backgrounds (wave 17a, shell pass) ----------------
//
// (?) Each screen's art: a shape read only at a render width of exactly
// 800 (FileSystem::LoadWholeFileEx, with whether the block is the loader's
// own), the screen's palette and its ConvertClass
// (ConvertClass::CreateFromFile), and whether the art is loaded. The
// executable keeps the five as separate globals (the addresses at each).
// Named by behavior, after the files.
struct ScreenArt
{
	SHPStruct * Shape;
	bool ShapeAllocated;
	bool Loaded;
	BytePalette * Palette;
	ConvertClass * Convert;
};

extern ScreenArt AutoLoginQueryArt;     // AutoLoginQuery.shp, AutoLoginQuery.PAL: Shape 0xB0FA98, ShapeAllocated 0xB0FD44, Loaded 0xB0FD45, Palette 0xB0FD48, Convert 0xB0FD4C
extern ScreenArt QuickMatchArt;         // quickmatch.shp, quickmatch.PAL: Shape 0xB0FA9C, ShapeAllocated 0xB0FD38, Loaded 0xB0FD39, Palette 0xB0FD3C, Convert 0xB0FD40
extern ScreenArt BuddyListArt;          // BuddyList.shp, BuddyList.PAL: Shape 0xB0FA4C, ShapeAllocated 0xB0FD2C, Loaded 0xB0FD2D, Palette 0xB0FD30, Convert 0xB0FD34
extern ScreenArt NewNickArt;            // NewNick2.shp, NewNick2.PAL: Shape 0xB0FA30, ShapeAllocated 0xB0FD20, Loaded 0xB0FD21, Palette 0xB0FD24, Convert 0xB0FD28
extern ScreenArt RegistrationArt;       // RegistrationScreen.shp, RegistrationScreen.PAL: Shape 0xB0FA64, ShapeAllocated 0xB0FD14, Loaded 0xB0FD15, Palette 0xB0FD18, Convert 0xB0FD1C
extern ScreenArt LoginArt;              // LoginScreen.shp, LoginScreen.PAL: Shape 0xB0FB0C, ShapeAllocated 0xB0FD08, Loaded 0xB0FD09, Palette 0xB0FD0C, Convert 0xB0FD10
extern ScreenArt MultiplaySelectionArt; // MultiplaySelection.shp, MultiplaySelection.PAL: Shape 0xB0F9E8, ShapeAllocated 0xB0FCFC, Loaded 0xB0FCFD, Palette 0xB0FD00, Convert 0xB0FD04
extern ScreenArt MyInformationArt;      // MnScrnLMyInformation.shp, MnScrnLMyInformation.PAL: Shape 0xB0FA60, ShapeAllocated 0xB0FCF0, Loaded 0xB0FCF1, Palette 0xB0FCF4, Convert 0xB0FCF8
extern ScreenArt CustomMatchLobbyArt;   // MnScrnLCustomMatchLobby.shp, MnScrnLCustomMatchLobby.pal: Shape 0xB0FAAC, ShapeAllocated 0xB0FCE4, Loaded 0xB0FCE5, Palette 0xB0FCE8, Convert 0xB0FCEC
extern ScreenArt CoopGameSetupArt;      // MnScrnLCoopGameSetup.shp, MnScrnLCoopGameSetup.PAL: Shape 0xB0FA18, ShapeAllocated 0xB0FCD8, Loaded 0xB0FCD9, Palette 0xB0FCDC, Convert 0xB0FCE0
extern ScreenArt CustomizeBattleArt;    // MnScrnLCustomizeBattle.shp, MnScrnLCustomizeBattle.PAL: Shape 0xB0FAB8, ShapeAllocated 0xB0FCCD, Loaded 0xB0FCCE, Palette 0xB0FCD0, Convert 0xB0FCD4
extern ScreenArt WOLOptionsArt;         // WOLOptions.shp, WOLOptions.PAL: Shape 0xB0FB2C, ShapeAllocated 0xB0FD50, Loaded 0xB0FD51, Palette 0xB0FD54, Convert 0xB0FD58
extern ScreenArt WOLSoundOptionsArt;    // WOLSoundOptions.shp, WOLSoundOptions.PAL: Shape 0xB0FB54, ShapeAllocated 0xB0FD5C, Loaded 0xB0FD5D, Palette 0xB0FD60, Convert 0xB0FD64

// (?) Each screen's loader, unloader and convert getter. The loader does
// nothing when the art is loaded; otherwise the shape (at a render width
// of 800 only), then the palette and convert, then Loaded. The unloader,
// for loaded art: the shape freed when the loader allocated it (its flag
// cleared), the pointer cleared either way, the palette freed and the
// convert deleted (slot 0 with 1); Loaded cleared in any case.
void LoadAutoLoginQueryArt();
void UnloadAutoLoginQueryArt();
ConvertClass * GetAutoLoginQueryConvert();
void LoadQuickMatchArt();
void UnloadQuickMatchArt();
ConvertClass * GetQuickMatchConvert();
void LoadBuddyListArt();
void UnloadBuddyListArt();
ConvertClass * GetBuddyListConvert();
void LoadNewNickArt();
void UnloadNewNickArt();
ConvertClass * GetNewNickConvert();
void LoadRegistrationArt();
void UnloadRegistrationArt();
ConvertClass * GetRegistrationConvert();
void LoadLoginArt();
void UnloadLoginArt();
ConvertClass * GetLoginConvert();
void LoadMultiplaySelectionArt();
void UnloadMultiplaySelectionArt();
ConvertClass * GetMultiplaySelectionConvert();
void LoadMyInformationArt();
void UnloadMyInformationArt();
ConvertClass * GetMyInformationConvert();
void LoadCustomMatchLobbyArt();
void UnloadCustomMatchLobbyArt();
ConvertClass * GetCustomMatchLobbyConvert();
void LoadCoopGameSetupArt();
void UnloadCoopGameSetupArt();
ConvertClass * GetCoopGameSetupConvert();
void LoadCustomizeBattleArt();
void UnloadCustomizeBattleArt();
ConvertClass * GetCustomizeBattleConvert();
void LoadWOLOptionsArt();
void UnloadWOLOptionsArt();
ConvertClass * GetWOLOptionsConvert();
void LoadWOLSoundOptionsArt();
void UnloadWOLSoundOptionsArt();
ConvertClass * GetWOLSoundOptionsConvert();

// (?) Each screen's six functions beside its loader, unloader and convert
// getter (wave 26; nothing calls them): Is...ArtLoaded answers Loaded and
// Get...Palette the palette; the four pieces the loader and unloader
// inline: Load...Shape reads the shape at a render width of exactly 800
// only, Load...Palette the palette and its convert (neither frees what is
// there), Free...Shape frees the shape when the loader allocated it (its
// flag cleared) and clears the pointer either way, Free...Palette frees
// the palette and deletes the convert (slot 0 with 1), each pointer
// cleared. None of the pieces touches Loaded. Named by behavior.
bool IsWOLSoundOptionsArtLoaded();
BytePalette * GetWOLSoundOptionsPalette();
void LoadWOLSoundOptionsShape();
void LoadWOLSoundOptionsPalette();
void FreeWOLSoundOptionsShape();
void FreeWOLSoundOptionsPalette();
bool IsWOLOptionsArtLoaded();
BytePalette * GetWOLOptionsPalette();
void LoadWOLOptionsShape();
void LoadWOLOptionsPalette();
void FreeWOLOptionsShape();
void FreeWOLOptionsPalette();
bool IsAutoLoginQueryArtLoaded();
BytePalette * GetAutoLoginQueryPalette();
void LoadAutoLoginQueryShape();
void LoadAutoLoginQueryPalette();
void FreeAutoLoginQueryShape();
void FreeAutoLoginQueryPalette();
bool IsQuickMatchArtLoaded();
BytePalette * GetQuickMatchPalette();
void LoadQuickMatchShape();
void LoadQuickMatchPalette();
void FreeQuickMatchShape();
void FreeQuickMatchPalette();
bool IsBuddyListArtLoaded();
BytePalette * GetBuddyListPalette();
void LoadBuddyListShape();
void LoadBuddyListPalette();
void FreeBuddyListShape();
void FreeBuddyListPalette();
bool IsNewNickArtLoaded();
BytePalette * GetNewNickPalette();
void LoadNewNickShape();
void LoadNewNickPalette();
void FreeNewNickShape();
void FreeNewNickPalette();
bool IsRegistrationArtLoaded();
BytePalette * GetRegistrationPalette();
void LoadRegistrationShape();
void LoadRegistrationPalette();
void FreeRegistrationShape();
void FreeRegistrationPalette();
bool IsLoginArtLoaded();
BytePalette * GetLoginPalette();
void LoadLoginShape();
void LoadLoginPalette();
void FreeLoginShape();
void FreeLoginPalette();
bool IsMultiplaySelectionArtLoaded();
BytePalette * GetMultiplaySelectionPalette();
void LoadMultiplaySelectionShape();
void LoadMultiplaySelectionPalette();
void FreeMultiplaySelectionShape();
void FreeMultiplaySelectionPalette();
bool IsMyInformationArtLoaded();
BytePalette * GetMyInformationPalette();
void LoadMyInformationShape();
void LoadMyInformationPalette();
void FreeMyInformationShape();
void FreeMyInformationPalette();
bool IsCustomMatchLobbyArtLoaded();
BytePalette * GetCustomMatchLobbyPalette();
void LoadCustomMatchLobbyShape();
void LoadCustomMatchLobbyPalette();
void FreeCustomMatchLobbyShape();
void FreeCustomMatchLobbyPalette();
bool IsCoopGameSetupArtLoaded();
BytePalette * GetCoopGameSetupPalette();
void LoadCoopGameSetupShape();
void LoadCoopGameSetupPalette();
void FreeCoopGameSetupShape();
void FreeCoopGameSetupPalette();
bool IsCustomizeBattleArtLoaded();
BytePalette * GetCustomizeBattlePalette();
void LoadCustomizeBattleShape();
void LoadCustomizeBattlePalette();
void FreeCustomizeBattleShape();
void FreeCustomizeBattlePalette();

// ---- The shell dialogs' art (wave 17a, shell pass) --------------------------
//
// (?) The dialog backgrounds PUDLGBGN, PUDLGBGA, PUDLGBGS and PUDLGBGY.SHP
// and the main button MNBTTN.SHP, with whether the loader allocated each
// (the four backgrounds, then the button); the palettes DIALOG, DIALOGY,
// DIALOGN and MAINBTTN.PAL with their converts (MAINBTTN's convert is
// CloseButtonConvert, below). Named by behavior, after the files.
extern SHPStruct * DialogBackgroundShapes[4]; // 0xB0FC80  N, A, S, Y
extern SHPStruct * MainButtonShape;           // 0xB0FACC
extern bool DialogShapeAllocated[5];          // 0xB0FC90  the backgrounds, then the button
extern BytePalette * DialogPalette;           // 0xB0FB64  DIALOG.PAL
extern ConvertClass * DialogConvert;          // 0xB0FB68
extern BytePalette * DialogYPalette;          // 0xB0FB6C  DIALOGY.PAL
extern ConvertClass * DialogYConvert;         // 0xB0FB70
extern BytePalette * DialogNPalette;          // 0xB0FB5C  DIALOGN.PAL
extern ConvertClass * DialogNConvert;         // 0xB0FB60
extern BytePalette * MainButtonPalette;       // 0xB0FB74  MAINBTTN.PAL

// (?) The loaders (each shape with its flag; the palettes in the order
// DIALOG, DIALOGY, DIALOGN, MAINBTTN), the releases (each shape freed
// when allocated, its flag cleared, every pointer cleared; the palettes
// DIALOGY, DIALOG, DIALOGN, MAINBTTN, each palette freed and its convert
// deleted through slot 0 with 3) and two getters. Named by behavior.
void LoadDialogShapes();
void LoadDialogPalettes();
void ReleaseDialogShapes();
void ReleaseDialogPalettes();
ConvertClass * GetDialogYConvert();
ConvertClass * GetDialogNConvert();
// (?) The palettes' getters (0x72AFE0 DIALOG.PAL, 0x72B000 DIALOGY.PAL,
// 0x72B020 DIALOGN.PAL), the loaders together (0x72AF10: the shapes and
// the palettes, both in line) and the releases together (0x72AFD0:
// ReleaseDialogShapes, then a jump to ReleaseDialogPalettes). Nothing calls
// these. Named by behavior.
BytePalette * GetDialogPalette();
BytePalette * GetDialogYPalette();
BytePalette * GetDialogNPalette();
// (?) MAINBTTN.PAL's palette (0x72B040). Nothing calls it. Named by
// behavior.
BytePalette * GetMainButtonPalette();
void LoadDialogArt();
void ReleaseDialogArt();

// (?) Releases all the shell's art at the game's end (Game::FreeGameData):
// the dialog shapes and palettes, the frame (UnloadFrame, inlined: only
// when it is loaded), the in-game sidebar's shapes, palettes and
// rectangles, and clears TabClass's art-loaded flag (0xB0FC0C).
// Named by behavior.
void ReleaseAllArt();

// (?) Everything the shell's dialogs draw with loaded at the start
// (Game::Init_Game; 0x72AA40): the dialog shapes and palettes
// (LoadDialogShapes, LoadDialogPalettes), then, unless FrameLoaded, the
// frame as LoadFrame loads it (the neutral archives, the ten shapes, the
// three palettes, the layout for the render size, FrameLoaded set).
// Named by behavior (the counterpart of ReleaseAllArt).
void LoadAllArt();

// (?) The shell screens' FS art (Game::Select_Game loads it for the
// campaign choice and frees it after; 0x72D9A0, 0x72DAA0): FSASM,
// FSSSM (twice: FSSShape and FSSShapeCopy) and FSBKGDSM.SHP on a screen
// 640 wide (RenderWidth), else FSALG, FSSLG (twice) and FSBKGDLG.SHP,
// each with its flag in FSShapeAllocated (0, 2, 3 and 4; 1 is not used);
// then FSSCRN.PAL, FSALG.PAL, FSSLG.PAL and FSBKGDLG.PAL with their
// converts (FSScreenConvert, FSAConvert, FSSConvert,
// FSBackgroundConvert). Unloading frees the shapes (FreeFSShapes: each
// freed when allocated, its flag cleared, every pointer cleared), then
// the palettes and converts (FreeFSPalettes: FSA, FSS, FSBackground,
// FSScreen; the converts deleted through slot 0). Named by behavior.
extern SHPStruct * FSSShapeCopy;          // 0xB0F9F8
extern bool FSShapeAllocated[5];          // 0xB0FCC8
extern BytePalette * FSScreenPalette;     // 0xB0FBBC
extern ConvertClass * FSScreenConvert;    // 0xB0FBC0
extern BytePalette * FSAPalette;          // 0xB0FCB0
extern BytePalette * FSSPalette;          // 0xB0FCB8
extern BytePalette * FSBackgroundPalette; // 0xB0FCC0
void LoadFSArt();
void FreeFSShapes();
void FreeFSPalettes();
void UnloadFSArt();
// (?) LoadFSArt's two halves, functions of their own that it inlines
// (0x72DB00 the four shapes by render width, 0x72DBC0 the four palettes),
// and the getters of FSSCRN.PAL's palette and convert. Nothing calls
// them. Named by behavior.
void LoadFSShapes();
void LoadFSPalettes();
BytePalette * GetFSScreenPalette();
ConvertClass * GetFSScreenConvert();

// ---- The loading screen's palettes (wave 17a, shell pass) -------------------
//
// (?) LDSCRN.PAL, the side's (LDSCRNA.PAL or LDSCRNS.PAL, or one named by
// the caller), SPLDBR.PAL (the progress bar), the player's (MPLS*.PAL,
// LoadLoadScreenPlayerPalette) and one named by the caller, each with its
// convert. Named by behavior.
extern BytePalette * LoadScreenPalette;        // 0xB0FB7C
extern ConvertClass * LoadScreenConvert;       // 0xB0FB80
extern BytePalette * LoadScreenSidePalette;    // 0xB0FB84
extern ConvertClass * LoadScreenSideConvert;   // 0xB0FB88
extern BytePalette * SplashBarPalette;         // 0xB0FB8C
extern ConvertClass * SplashBarConvert;        // 0xB0FB90
extern BytePalette * LoadScreenPlayerPalette;  // 0xB0FB94
extern ConvertClass * LoadScreenPlayerConvert; // 0xB0FB98
extern BytePalette * LoadScreenCustomPalette;  // 0xB0FB9C
extern ConvertClass * LoadScreenCustomConvert; // 0xB0FBA0

// (?) The title bar's and the progress bar's shape names for a screen of
// `width` (a __fastcall; `height` in EDX and one stack argument are not
// read): TTLBR640.SHP / SPLDBRS.SHP at a width of 640, else TTLBR800.SHP /
// SPLDBRL.SHP. Named by behavior.
char const * TitleBarShapeName(int width, int height, int unused);
char const * SplashBarShapeName(int width, int height, int unused);

// (?) The loading screen's palettes that are not loaded yet (a convert
// still null): LDSCRN.PAL, the side's (LDSCRNA.PAL for `side` 0,
// LDSCRNS.PAL for any other) and SPLDBR.PAL. Named by behavior.
void LoadLoadScreenPalettes(int side);

// (?) The three palettes above freed and their converts deleted (slot 0
// with 1), each pair in turn. Named by behavior.
void ReleaseLoadScreenPalettes();

// (?) The side palette (or the custom one) made again from `fileName`:
// the old convert deleted, the old palette freed, then CreateFromFile.
// Named by behavior.
void ReloadLoadScreenSidePalette(char const * fileName);
void ReloadLoadScreenCustomPalette(char const * fileName);

// (?) The custom convert deleted and its palette freed, then the
// player's palette freed and its convert deleted. Named by behavior.
void ReleaseLoadScreenPlayerPalettes();

// (?) Which player's palette is loaded (0xB0FD68): 0 none, 1 a country's
// (or none, for a country without one), 2 the observers'. Named by
// behavior.
extern int LoadScreenPlayerPaletteKind;

// (?) The player's loading screen palette for `country` (a __fastcall):
// the observers' (MPLSOBS.PAL, kind 2) in observer mode (Game::
// ObserverMode), else the country's: MPLSU, MPLSK, MPLSF, MPLSG, MPLSUK,
// MPLSL, MPLSI, MPLSC, MPLSR and MPYLS.PAL for countries 0 to 9 (kind 1;
// another country loads nothing but is kind 1 all the same). When the
// other kind is loaded, the four player and custom palettes and converts
// go first (ReleaseLoadScreenPlayerPalettes' order); when this kind is
// (the convert there), nothing happens: another country keeps the first
// one's palette. With no convert the kind is 0 again and the palette is
// loaded; with a convert but kind 0 it is loaded over the old pair, which
// is not freed (quirk kept). Named by behavior.
void LoadLoadScreenPlayerPalette(int country);

// (?) `*from` copied into `*to` (a __fastcall: `to` in ECX, `from` in
// EDX); answers `to`. Named by behavior.
Point2D * CopyPoint(Point2D * to, Point2D const * from);

// (?) CopyPoint without the answer (0x72A9D0, a __fastcall: `to` in ECX,
// `from` in EDX): `*from` copied into `*to`. Nothing calls it. Named by
// behavior.
void AssignPoint(Point2D * to, Point2D const * from);

// (?) `rect` moved in by `amount` on every side (a __fastcall: `rect` in
// ECX, `amount` in EDX): X and Y up by it, Width and Height down by twice
// it; a negative amount grows it. Named by behavior.
void InsetRect(RectangleStruct * rect, int amount);

// (?) Getters of the converts above. Named by behavior.
ConvertClass * GetLoadScreenConvert();
ConvertClass * GetLoadScreenSideConvert();
ConvertClass * GetSplashBarConvert();
ConvertClass * GetLoadScreenPlayerConvert();
ConvertClass * GetLoadScreenCustomConvert();
// (?) Getters of the palettes above (nothing calls them). Named by
// behavior.
BytePalette * GetLoadScreenPalette();
BytePalette * GetLoadScreenSidePalette();
BytePalette * GetSplashBarPalette();
BytePalette * GetLoadScreenPlayerPalette();
BytePalette * GetLoadScreenCustomPalette();

// (?) Lays the frame out for a screen of `width` by `height` (a
// __fastcall: width in ECX, height in EDX): a screen wider than 1023 or
// taller than 767 centres an 800 by 600 frame; the main and lower screen
// shapes are the small ones at exactly 640 by 480. Allocates the eight
// rectangles (the old ones are not freed). Named by behavior.
void LayoutFrame(int width, int height);

// (?) Frees the eight rectangles, then lays the frame out again for
// `width` by `height` (a __fastcall). Named by behavior.
void RelayoutFrame(int width, int height);

// (?) Frees the shapes the loader allocated and clears all ten. Named by
// behavior.
void ReleaseFrameShapes();

// (?) Frees the three palettes and deletes their ConvertClasses. Named by
// behavior.
void ReleaseFramePalettes();

// (?) Loads the frame once (nothing when FrameLoaded is set): the neutral
// mix archives (MixFileClass::LoadNeutral), the ten shapes through
// FileSystem::LoadWholeFileEx (each with its allocated flag), the three
// palettes through ConvertClass::CreateFromFile, then the layout for the
// render size (RenderWidth x RenderHeight). Named by behavior
// (TActionClass::PlayMovie calls it before a movie).
void LoadFrame();

// (?) Unloads a loaded frame: its shapes, its palettes, its rectangles,
// then the neutral mix archives (MixFileClass::ReleaseNeutral). Named by
// behavior (TActionClass::PlayMovie calls it after a movie).
void UnloadFrame();

// (?) The frame loaded afresh: a loaded one unloaded first (UnloadFrame's
// body in line, then LoadFrame's whose own test then always passes), else
// just loaded. Named by behavior (Main_Game calls it, wave 23b).
void ReloadFrame();

// (?) Small accessors, named by behavior: whether the frame is loaded,
// the SHELL.PAL and SHELL2.PAL converts; GetSmallButtonAnimConvert is
// YRpp's.
bool IsFrameLoaded();
ConvertClass * GetShellConvert();
ConvertClass * GetShell2Convert();
ConvertClass * GetSmallButtonAnimConvert();
// (?) The palettes' getters (SHELL.PAL, SHELL2.PAL, SDBTNANM.PAL); the
// three palettes read with their converts (ConvertClass::CreateFromFile,
// the old ones not freed; what LoadFrame, DrawFrame and LoadAllArt
// inline); the eight rectangles freed (operator delete, null or not) and
// cleared in the order SmallButtonAnim, MapButton, WarningTemplate,
// MainScreen, SideTop, ButtonBackground, SideBottom, LowerScreen (what
// UnloadFrame and RelayoutFrame inline). Nothing calls them. Named by
// behavior.
BytePalette * GetShellPalette();
BytePalette * GetShell2Palette();
BytePalette * GetSmallButtonAnimPalette();
void LoadFramePalettes();
void FreeFrameRects();

// ---- Drawing the frame (wave 14b, upper). Each is a __fastcall (the
// surface in ECX, the bounds in EDX); `bounds` is the part of the surface
// the frame is drawn on. The shapes are drawn with flag 0x400 and
// brightness 1000 within `bounds` cut at the frame's right and bottom
// ends: a width above 800 becomes (width - 800) / 2 + 800, a height above
// 600 (height - 600) / 2 + 600, each half divided toward zero.

// (?) Loads the ten frame shapes as LoadFrame does (FileSystem::
// LoadWholeFileEx with each allocated flag). Named by behavior.
void LoadFrameShapes();

// (?) On a screen 1024 or more wide (RenderWidth; the height is not
// asked) fills the margins around the frame with colour 0, each within
// `bounds` (slot 4): the three strips above it, the right strip from the
// top and from the bottom (both 600 high), the two strips below it and the
// left strip from the top (600 high). The frame's edges are the main
// screen's corner, the side top's right end and the lower screen's bottom
// end; the right margins are as wide as the left one. Named by behavior.
void FillFrameMargins(Surface * surface, RectangleStruct const * bounds);

// (?) Loads the frame first when it is not loaded (the neutral archives,
// LoadFrameShapes, the three palettes, the layout, FrameLoaded) and
// fills its margins, then draws the side top (SHELL.PAL), one button
// background (SHELL2.PAL) per ButtonBackgroundCount down from the button
// background rectangle, unless `withoutButtons` frame 10 of the button
// animation shape (SDBTNANM.PAL) as many times down from its rectangle,
// the side bottom and the lower screen (the small shape at RenderWidth
// 640; SHELL.PAL). Named by behavior.
void DrawFrame(Surface * surface, RectangleStruct const * bounds, bool withoutButtons);

// (?) Draws `small` (at RenderWidth 640) or `large` with `convert` at
// the main screen rectangle's corner. Named by behavior.
void DrawMainScreen(Surface * surface, RectangleStruct const * bounds, ConvertClass * convert, SHPStruct * small,
	SHPStruct * large);

// (?) DrawFrame, then DrawMainScreen with SHELL.PAL and the two main
// screen shapes. Named by behavior.
void DrawFrameAndScreen(Surface * surface, RectangleStruct const * bounds, bool withoutButtons);

// (?) The margins filled, the frame drawn with its buttons, then frame 0
// of ScreenBackgroundShape in ScreenAnimConvert at the main screen
// rectangle's corner, clipped to `bounds` as given (not the frame's
// halved clip). A __fastcall (`surface` ECX, `bounds` EDX). Named by
// behavior (wave 23b).
void DrawBackgroundFrame(Surface * surface, RectangleStruct const * bounds);

// (?) The same with the multiplayer score screen's shape and convert
// (MPScreenShape, MPScreenConvert). Named by behavior (the middle range's
// Draw_Score_Frame seam; wave 23b).
void DrawScoreFrame(Surface * surface, RectangleStruct const * bounds);

// (?) DrawBackgroundFrame and DrawScoreFrame without the margins and the
// frame: frame 0 of ScreenBackgroundShape in ScreenAnimConvert (0x72E990),
// or of MPScreenShape in MPScreenConvert (0x72EA70), at the main screen
// rectangle's corner within `bounds`, flag 0x400, brightness 1000. A
// __fastcall (`surface` ECX, `bounds` EDX). Nothing calls them. Named by
// behavior.
void DrawBackgroundScreen(Surface * surface, RectangleStruct const * bounds);
void DrawScoreScreen(Surface * surface, RectangleStruct const * bounds);

// (?) One more piece of the frame drawn within `bounds` (as given: not
// cut at the frame's ends as DrawFrame's are) at its rectangle's corner,
// each a __fastcall (the surface in ECX, `bounds` in EDX): the map button
// (SDMPBTN.SHP, frame 0) at MapButtonRect, the side top's frame 1
// (SDTP.SHP) at SideTopRect, both with SHELL.PAL; the screen's top piece
// (ScreenTopShape) with ScreenAnimConvert at MainScreenRect, 0x50 pixels
// further right at a RenderWidth of 800 or more. Named by behavior.
void DrawMapButton(Surface * surface, RectangleStruct const * bounds);
void DrawSideTopLit(Surface * surface, RectangleStruct const * bounds);
void DrawScreenTop(Surface * surface, RectangleStruct const * bounds);

// (?) The in-game sidebar's art drawn on `surface` (a __fastcall: the
// surface in ECX, `bounds` in EDX; `commandBarOpen` on the stack), as
// Paint does on a dialog while the in-game frame is up. The side art is
// loaded first when it is not (TabClass::unknown_B0FC0C clear:
// LoadSideShapes, LoadSidePalettes and LayoutSideArt for
// GameOptionsClass's screen size, without freeing anything first, then
// the flag set). The surface is filled with 0 (slot 6), then each piece
// is drawn (frame 0, flag 0x400, brightness 1000) within `bounds` at its
// rectangle's corner: the background by RenderWidth (640, 800, else the
// large one) with its convert, the credits, the top piece, the radar's
// opening animation (RadarConvert), SIDE1, a SIDE2B per button slot
// (SideButtonSlotCount, read again each time) down from the first slot by
// its height, SIDE3 and ADDON, all but the background and the radar with
// SideButtonConvert; then the left spacer within `bounds` cut to
// WindowBounds' width less 0xA8; with `commandBarOpen` the left end cap's
// frame 2 at TabClass::unknown_B0FC60 and a button background per
// TabClass::unknown_B0F9E4 rightward from TabClass::unknown_B0FC68 by its
// width, otherwise the end cap's frame 2 at the closed place
// (unknown_B0FC64); last the right end cap. Named by behavior.
void DrawSideArt(Surface * surface, RectangleStruct const * bounds, bool commandBarOpen);

// ---- The owner-drawn dialogs' painting (wave 13a, surface pass;
// src/ui/ownerdrawpaint.cpp). Colours named COLORREF are Win32's
// 0x00BBGGRR; the bodies turn them into pixels with the Drawing shifts
// (0xFFFFFFFF stays as it is: "none").

// The masks of the three channels in a 16-bit pixel (YRpp's names,
// ColorShift*), set by InitUIColorShifts from the Drawing shifts.
extern unsigned short ColorShiftRed;   // 0xAC48B8
extern unsigned short ColorShiftGreen; // 0xAC48BA
extern unsigned short ColorShiftBlue;  // 0xAC48BC

// The weights of the last blended pixel (out of 255): the colour's and
// the old pixel's. The blending bodies store them for every pixel.
// MERGE: also written by 0x4C3E30 (not converted) and
// CopyDimmedBackground.
extern int BlendAlpha;   // 0xB78834
extern int BlendInverse; // 0xB78838

// COLORREFs of the dialog style (YRpp's names; zero until the style is
// set up: InitCommonDialogStuff, RegisterChildControlProc).
extern unsigned DefaultBorderColor; // 0xAC4624
extern unsigned BevelLightColor;    // 0xAC1B98
extern unsigned BevelShadowColor;   // 0xAC1B94

// The tooltip's saved background (YRpp OwnerDrawTooltipBlitState, 0x120
// bytes; all zero from its initializer 0x6107A0).
struct TooltipBlitStateStruct
{
	RectangleStruct Rect;        // +0x00  where the tooltip is on the screen
	Surface * BackingSurface;    // +0x10  what was under it
	WideChar Text[0x80];         // +0x14
	int Active;                  // +0x114
	int BackgroundRestored;      // +0x118
	void * OwnerHwnd;            // +0x11C  HWND

	// (?) The struct's constructor in the executable (0x6107E0, a
	// __thiscall answering `this`; no caller, its initializer 0x6107A0
	// has it inline): the rectangle, the saved background, the text's
	// first character, Active, BackgroundRestored and OwnerHwnd zeroed;
	// the rest of the text is left as it is. Modelling: a member function
	// here, so the struct stays an aggregate the tests reset with {}.
	TooltipBlitStateStruct * Init();
};
extern TooltipBlitStateStruct TooltipBlitState; // 0xAC1CB8

// (?) When the tooltip was last shown (time(), 32 bits; ShowTooltip
// stores it). Named by behavior.
extern int TooltipShownTime; // 0xAC48D8

// Converts that the art loaders set (MAINBTTN.PAL's by the dialogs' art,
// SIDEBAR.PAL's by Load_Side_Art): YRpp's getters answer them.
extern ConvertClass * CloseButtonConvert; // 0xB0FB78
extern ConvertClass * SideButtonConvert;  // 0xB0FBE8
ConvertClass * GetCloseButtonConvert();
ConvertClass * GetSideButtonConvert();

// (?) The drawer the side art's loader (Load_Side_Art) makes from
// YRII.PAL, and its getter (0x72F4D0): the observer's strip draws the Yuri
// country's flag through it. Named by behavior.
extern ConvertClass * YuriFlagConvert; // 0xB0FC08
ConvertClass * GetYuriFlagConvert();

// What the IME's last composition answered (not converted), and its
// getter (YRpp's name).
extern int IMEResult; // 0xB73570
int GetIMEResult();

// ---- The input method's composition (wave 14a, dialog pass;
// src/ui/ownerdrawime.cpp). YRpp's names.
extern WideChar IMECompositionString[0x101]; // 0xB73318
extern int IMECompositionStringLength;       // 0xB73564
extern int IMECompositionCursorPos;          // 0xB73568
extern int IMEComposing;                     // 0xB7356C
// (?) The text of the last finished composition; ServiceIMEMessage
// empties it when a composition starts, CancelIMEComposition when one is
// dropped (nothing converted fills it). The size is not known: 0x116
// characters lie between it and IMECompositionString.
extern WideChar IMEResultString[0x116];      // 0xB730EC

// YRpp's name: an input method message of `window` handled (a
// __fastcall: `window` in ECX, `message` in EDX). WM_IME_STARTCOMPOSITION
// (0x10D): the composition string read again (UpdateIMECompositionString),
// IMEResultString emptied (its first unit), IMEComposing set;
// WM_IME_ENDCOMPOSITION (0x10E): read again, IMEComposing cleared;
// WM_IME_COMPOSITION (0x10F): read again. Those three and
// WM_IME_SETCONTEXT (0x281), WM_IME_NOTIFY (0x282), WM_IME_SELECT (0x285),
// WM_IME_KEYDOWN (0x290) and WM_IME_KEYUP (0x291) then go to
// DefWindowProcA, whose answer is kept in IMEResult, and answer true.
// Every other message: false, nothing done.
bool ServiceIMEMessage(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// The composition is dropped: the string, its length, the cursor, the
// composing flag and IMEResultString emptied, and the input method told to
// cancel (ImmNotifyIME NI_COMPOSITIONSTR, CPS_CANCEL) when there is a
// context (Unsorted::hIMC).
void CancelIMEComposition();

// The composition string is read again: emptied, then with a context and
// a composition (ImmGetCompositionStringA GCS_COMPSTR, at most 0x200
// bytes) widened into IMECompositionString (at most 0x100 units, then the
// length counted with wcslen) and the cursor (GCS_CURSORPOS, its low word)
// turned from bytes into characters (_mbsnbcnt; single-byte here) and kept
// between 0 and the length.
void UpdateIMECompositionString();

// (?) The input method follows the game window again: with a context
// (Unsorted::hIMC) it is associated with Game::hWnd (ImmAssociateContext).
// MessageListClass::AddEdit calls it once a typed line is up. Named by
// behavior.
void EnableIME();

// (?) The game window loses its input method (ImmAssociateContext with
// null). MessageListClass::RemoveEdit and Input call it when the typed
// line goes. Named by behavior.
void DisableIME();

// (?) An empty function (a lone `ret`) called right after the typed
// line's label is deleted; whatever it did is compiled out. Named by its
// place.
void IMEStub();

// (?) The selected candidate of the input method's candidate list
// `index` appended to `buffer` (0x777E40, a __fastcall: `context` ECX,
// `index` EDX, `buffer` and `size` on the stack; strncat of `size`, then
// buffer[size - 1] ended). With a context and a list (ImmGetCandidateListA
// asked only for its size) a block of that size is taken (malloc) but
// never filled: its count and selection are the heap's bytes, and the
// selected entry's offset is used as the text's address (quirks kept; FIX
// IMECandidateListRead fills the block and reads the text at the offset).
// The block is freed. Wave 26 (w26b13); named by behavior.
void AppendIMECandidate(void * context, unsigned index, char * buffer, std::size_t size);

// (?) The input method's result string sent to `window` (0x777F90, a
// __fastcall): with a context (Unsorted::hIMC) and a result
// (ImmGetCompositionStringA GCS_RESULTSTR, at most 0x200 bytes), the text
// ended, widened (MultiByteToWideChar, at most 0x100 units; a negative
// count taken as 0) and each unit sent as message 0x4D9 (WM_USER + 0xD9,
// the unit as both parameters). Wave 26 (w26b13); named by behavior.
void SendIMEResult(void * window);

// (?) The input method closed (0x778130) or opened (0x778150) when there
// is a context (ImmSetOpenStatus of Unsorted::hIMC). Wave 26 (w26b13);
// named by behavior.
void CloseIME();
void OpenIME();

// The character code `code` of a WM_CHAR / WM_IME_CHAR (a lead byte in its
// second byte when there is one) widened through the ANSI code page: the
// unit, or 0 when it does not give exactly one. `unused` (lParam) is not
// read. A __fastcall.
WideChar ConvertIMECharToWide(unsigned code, long unused);

// Whether the online lobby's web browser is up: WebBrowser::Instance with
// its browser object and IsShown set.
bool IsWebBrowserVisible();

// (?) The list CollectChildHwndProc appends to: a count, a capacity and
// the windows in storage from operator new. Named by behavior.
struct ChildWindowList
{
	int Count;      // +0x00
	int Capacity;   // +0x04
	void ** Items;  // +0x08
};

// An EnumChildWindows callback (stdcall): appends `window` to the
// ChildWindowList `list` points to (LPARAM), growing it to twice its
// count (at least 10) when full; TRUE (1) always, also for no list.
int OPENYR_CALLBACK CollectChildHwndProc(void * window, ChildWindowList * list);

// (?) Halves the pixels (each channel shifted down by one) of two bands
// of `rect` on `surface` (a __fastcall: `rect` in ECX, `surface` in EDX):
// the `left` columns from its left edge over its whole height, then the
// `top` rows from its top edge to the right of those columns. Nothing when
// the surface cannot be locked. Named by behavior.
void DimBands(RectangleStruct const * rect, Surface * surface, int left, int top);

// (?) Blends `color` (a pixel) into every pixel of `rect` on `surface` at
// `alpha` (its low byte) out of 255 (a __fastcall like DimBands). Named
// by behavior.
void BlendRect(RectangleStruct const * rect, Surface * surface, unsigned short color, int alpha);

// `color` (a pixel) over the first `widthScale` / 65536 of each row of
// `rect` on `surface` (at least one pixel; nothing for a negative share),
// a __fastcall like DimBands: the middle half of the rows plainly, the
// quarters above and below blended in from the left, pixel n (from 0) at
// 255 (n + 1) / Width (its low byte) out of 255. A blended pixel divides
// by the rectangle's width, a fault on 0 (see FIX
// BlendGradientZeroWidth).
void BlendGradientRect(RectangleStruct * rect, Surface * surface, unsigned short color, int widthScale);

// Copies the tooltip's saved background back onto DSurface::Primary when
// a tooltip is up, has a background and it was not restored yet; answers
// whether it did.
bool RestoreTooltipBackground();

// COLORREFs of the dialog style (YRpp's names; zero until the style is
// set up: InitCommonDialogStuff, RegisterChildControlProc): the text, and
// the tooltip's background
// (-1: the fill is given the pixel 0xFFFFFFFF as it is).
extern unsigned PrimaryTextColor;       // 0xAC18A4
extern unsigned TooltipBackgroundColor; // 0xAC48B0

// Draws the tooltip when one is up (TooltipBlitState.Active; false
// otherwise). With `captureBackground` (CL) the old saved background is
// deleted and what DSurface::Primary has under the tooltip's rectangle is
// copied into a new two-byte BSurface of its size. Then: not restored yet
// (BackgroundRestored 0), the rectangle filled with TooltipBackgroundColor
// (the primary locked at 0, 0 around it), its left 8 columns and top 4
// rows dimmed (DimBands), the text printed centred both ways in
// PrimaryTextColor and the default font, and a border of one pixel in the
// default colour just inside the rectangle. True. A __fastcall.
bool DrawTooltip(bool captureBackground);

// (?) Takes the tooltip down: nothing (false) when none is up; otherwise,
// unless its background was restored already, what was under it copied
// back onto DSurface::Primary (slot 2, as RestoreTooltipBackground; with
// no saved background nothing is copied or deleted), then the saved
// background deleted (slot 0 with 1), and the tooltip cleared (no saved
// background, not Active, not restored). True. Named by behavior.
bool HideTooltip();

// (?) Puts a tooltip up at `rect` (a __fastcall: `rect` in ECX, `text`
// in EDX, `owner` on the stack): the one up taken down (HideTooltip,
// inline), TooltipShownTime set to time(), the text the string table's
// "GUI:ToolTip" (used as a swprintf format, no arguments) replaced by
// `text` when there is one (wcscpy; both unbounded: see FIX
// TooltipTextBound), the rectangle and `owner` kept, Active set, and the
// tooltip drawn with its background captured (DrawTooltip). Named by
// behavior.
void ShowTooltip(RectangleStruct const * rect, WideChar const * text, void * owner);

// (?) DrawWideText without its options: `text` in `font` (BitFont::Instance
// when null) on `surface` in the box `rect` (left, top, right, bottom), a
// __fastcall (`surface` in ECX, `text` in EDX): the font's field_41 set,
// its bounds the box, its colour `color` (a COLORREF made a pixel), then
// BitText::DrawText from the box's top left with the box's size, no flags,
// no limit and no fade. Answers 0. It cleans a fourth stack argument it
// does not read (ret 0x10): its one caller, HotkeyHandlerProc (0x61EF4A),
// pushes 0x24 there. Named by behavior.
int DrawPlainText(Surface * surface, WideChar const * text, LTRBStruct * rect, BitFont * font, unsigned color);

// (?) A factor for `value` (ECX) that dips at 43, 128 and 213 (0x2B, 0x80,
// 0xD5, a third of 256 apart): within 16 of one (above mark - 16, up to
// mark + 16) it is 0.4 + 0.6 * distance / 16 (the float constants 0.4f
// and 0.6f, the x87 sums chopped), elsewhere 1.0; the marks are tested in
// turn and the last that matches wins (they do not overlap). Returned on
// the x87 stack (kept as a double here). Nothing in the ledger calls it.
// Named by behavior.
double Notch_Factor(int value);

// `text` in `font` on `surface` in the box `rect` (left, top, right,
// bottom), a __fastcall (`surface` in ECX, `text` in EDX): with style bit
// 4 its top is moved down to centre the text's height (GetTextDimension
// wrapped at the box's width; the half rounded toward zero); the font's
// field_41 set, its bounds the box, its colour `color` (a COLORREF made a
// pixel), then BitText::DrawText from the box's left and that top with the
// box's size, `style` (its low byte) for the flags, `backgroundMode` and
// `colorAdjust` for the last two. `verticalAlign` and `unused8` are not
// read. Answers 0.
int DrawWideText(Surface * surface, WideChar const * text, LTRBStruct * rect, BitFont * font, unsigned color,
	int style, int verticalAlign, int unused8, int backgroundMode, int colorAdjust);

// `text` in `font` (BitFont::Instance for null) within `rect` on `surface`
// (DSurface::Alternate for null), in `color` (a COLORREF), a __fastcall
// with `color` in ECX and `font` in EDX: placed by `horizontalAlign` (1
// centred, 2 centred on rect's left edge, 3 ending left of it, 4 ending at
// its right edge; else from its left) and `verticalAlign` (1 centred, 2
// centred on its top edge, 3 ending above it; else from its top), the
// font's bounds set to the rectangle's edges (right and bottom one past)
// and BitText::Print given `length` and `animPos`. Answers the width
// printed; 0 at once when the game window has not the focus.
int PrintTextFixedLength(unsigned color, BitFont * font, RectangleStruct * rect, WideChar const * text, int length,
	int horizontalAlign, int verticalAlign, Surface * surface, int animPos);

// A border `thickness` pixels wide around `rect` on `surface` (a
// __fastcall: `surface` in ECX, `rect` in EDX), drawn as `thickness`
// rectangles of four lines (slot 12) from the outside in. `color` is a
// pixel; -1 takes DefaultBorderColor (unless that is -1 too). A border two
// wide is bevelled instead: the outer ring light on its top and left and
// shadowed on its bottom and right, the inner ring the other way round,
// each ring's two remaining corners (slot 9) in the light and shadow
// colours' average.
void DrawBeveledBorder(Surface * surface, RectangleStruct * rect, int thickness, int color);

// (?) A COLORREF as a pixel (a __fastcall, `colorRef` in ECX): -1 stays
// -1; otherwise red, green and blue each shifted right and then left by
// the Drawing shifts (the counts modulo 32), the out-of-line copy of what
// the painting bodies inline. Named by behavior.
unsigned ColorRefToPixel(unsigned colorRef);

// (?) A 16-bit pixel as a PALETTERGB COLORREF (0x02BBGGRR; a __fastcall,
// `pixel` in CX): each channel the pixel shifted right by the channel's
// left shift (16 bits), its low byte shifted left by the channel's right
// shift (8 bits: what goes past bit 7 is lost). Named by behavior.
unsigned PixelToColorRef(unsigned short pixel);

// (?) A green frame `thickness` pixels wide around `rect` (a __fastcall:
// `surface` in ECX, `rect` in EDX, `thickness` on the stack): one ring a
// round (slot 12, DrawLine) from `thickness` + 1 pixels outside `rect`
// inward (one pixel left between the last and `rect`): the top row (but
// its last pixel) in light green (0x27, 0xF8, 0x74), the bottom row in
// dark green (0x13, 0x7B, 0x39), the left column below the top row in
// (0x1E, 0xBA, 0x57) and the right column (but its last pixel) in (0x18,
// 0x99, 0x47), each colour packed with the Drawing shifts. Nothing for a
// thickness of 0 or less. Named by behavior.
void DrawGreenFrame(Surface * surface, RectangleStruct const * rect, int thickness);

// (?) Tiles of bits_i.pcx (its palette warmed, PCX::Warm_Palette) through
// the mask bits_a.pcx along the top and the bottom of `rect` on `surface`
// (a __fastcall: `rect` in ECX, `surface` in EDX): 10 by 12 pixels each, at
// one row below the top and 16 rows above the bottom, every tile a random
// one of eight 10-pixel columns of the picture (CRT rand % 8, the top's
// drawn first); a gap of one tile after every sixth pair. Named by
// behavior.
void DrawBitsBorder(RectangleStruct const * rect, Surface * surface);

// (?) A line from `start` to `end` on `surface` (a __fastcall: `surface`
// in ECX, `start` in EDX), not clipped: drawn from its left end (`start`
// when both are in one column), the surface locked there (slot 23; false
// when it cannot be). On a surface of one byte a pixel the colour's low
// byte is written; on any other `color` (its low word, a pixel) is blended
// into each pixel at `alpha` (its low byte) out of 255, BlendAlpha and
// BlendInverse set for each. A level or upright line covers both ends; any
// other is stepped Bresenham-style along its longer axis and stops one
// pixel short of the right end (a run as long as that axis). True once
// drawn (the surface unlocked, slot 24). Named by behavior.
bool DrawBlendedLine(Surface * surface, Point2D const * start, Point2D const * end, unsigned color, int alpha);

// (?) A bevel `thickness` pixels wide just inside `rect` on `surface` (a
// __fastcall: `surface` in ECX, `rect` in EDX), ring by ring from the
// outside in, each ring four DrawBlendedLine lines: the top (to two short
// of the right edge), the bottom (to the right edge), the left (from one
// below the top) and the right (from the top to two above the bottom), in
// that order. Raised: the top and left white (0xFFFF), the bottom and
// right black; otherwise the other way round. Each side has its own
// alpha. Named by behavior.
void DrawBlendedBevel(Surface * surface, RectangleStruct const * rect, bool raised, int thickness, int leftAlpha,
	int topAlpha, int rightAlpha, int bottomAlpha);

// (?) Whether the next DrawEditText leaves its caret out: the edit
// control's painter copies its element's +0x4C into it just before the
// call (NewEditHandlerProc at 0x614FD6); DrawEditText clears it whatever
// it drew. Named by behavior.
extern int CaretHidden; // 0xAC48C8

// (?) An edit control's line of text in `font` in `rect` on `surface` (a
// __fastcall: `surface` in ECX, `rect` in EDX; nine more on the stack). A
// null `text` is empty; a `caret` outside 0 to its length is 0. With
// `focused` the input method's composition is read again
// (UpdateIMECompositionString) and its string put into the text at the
// caret (all in a buffer of 0x800 units, the last one always ended);
// `password` turns every character shown into '*'. The caret's place
// counts the composition's cursor while there is a composition or
// IMEComposing is set. `*scroll` (the first character shown) is brought to
// five before that place when the place is fewer than five past it (0 at
// least), then moved on one at a time while the characters from it that
// fit in the width less 5 (BitFont::FitTextLength) do not reach the place
// (not past the end). With `background` the box one pixel out from `rect`
// (its width the shown text's, plus 5) is filled with 0 (slot 5). Then
// PrintTextFixedLength prints, from `*scroll`: the text before the caret
// in `color`, the composition in ImeCompositionTextColor (split at its
// cursor when that falls in it) and the rest in `color`, each part moving
// `rect`'s left on by the width printed (its width less, not below 0) and
// `animPos` going through. The caret goes where the composition's cursor
// split it, or after the text before the caret when no composition is
// shown: with `focused`, a place right of 0 and CaretHidden clear, two
// upright DrawBlendedLine lines from `rect`'s top to two above its bottom
// in CaretColor (alpha 0xFF). CaretHidden is cleared in every case. Named
// by behavior.
void DrawEditText(Surface * surface, RectangleStruct * rect, WideChar const * text, int caret, BitFont * font,
	unsigned color, int * scroll, bool focused, bool password, bool background, int animPos);

} // namespace OwnerDraw

// Sets OwnerDraw's channel masks from the Drawing shifts: each mask is
// 0xFF shifted right by the channel's right shift and left by its left
// shift, in 16 bits.
void InitUIColorShifts();

class WideWstring;

// YRpp OwnerDrawLayoutSize: the screen size a dialog's controls were laid
// out for (Game::ChangeVideoMode hands the old one to
// UpdateControlPosition).
struct OwnerDrawLayoutSize
{
	int Width = 0;  // +0x00
	int Height = 0; // +0x04
};

// What the owner-drawn dialogs keep for each window (YRpp
// OwnerDrawDialogElement, 0x200 bytes; the value of the table at 0xAC1B00
// keyed by HWND). Only the fields the constructor and the destructor
// touch are named; the byte arrays stand for the rest of the layout
// (their names give the offset).
struct OwnerDrawDialogElement
{
	// A node of the type-specific list at +0x34: its next pointer, two
	// ints the control type keeps and its text, held in the node itself
	// right after the header (one block: the header, 0x10 bytes in the
	// executable, then the characters and their terminator; operator
	// new). Fields named by behavior (?).
	struct ListNode
	{
		ListNode * Next;  // +0x00
		int Value;        // +0x04 (?)
		WideChar * Text;  // +0x08 the node's own characters (+0x10)
		int Data;         // +0x0C (?)
	};

	// All zero, then a control type of 0xB, the bit font
	// (BitFont::Instance), an empty wide string for the edit text (null
	// when it cannot be had) and no sound (-1).
	OwnerDrawDialogElement();

	// Frees the text buffer, every node of the list and the edit text.
	// Quirk: NewEditText is not cleared after it is deleted.
	~OwnerDrawDialogElement();

	OwnerDrawDialogElement(OwnerDrawDialogElement const &) = delete;

	// (?) The other element's 0x200 bytes copied over this one but for
	// its own text buffer, list and edit text, then its text buffer set
	// to a copy of the other's text (SetTextBuffer) and its list made a
	// copy of the other's (CopyList). Nothing for itself. Quirk kept: the
	// edit text is not copied. Inlined into the dictionary's Insert.
	OwnerDrawDialogElement & operator=(OwnerDrawDialogElement const & other);

	// (?) A second copy of operator= (wave 24d) without its test for the
	// element itself, so an element given itself frees its own text and
	// copies from the freed block (quirk kept). The executable shows no
	// caller. Named by behavior.
	void Assign_Unchecked(OwnerDrawDialogElement const & other);

	// (?) `node` unlinked from the list (+0x34) and freed when it is in it;
	// nothing otherwise. Named by behavior.
	void RemoveListNode(ListNode * node);

	// (?) The text buffer (+0x28) freed and nulled, then a copy of `text`
	// made when it is not null or empty. Named by behavior.
	void SetTextBuffer(WideChar const * text);

	// (?) Every node of the list freed (each looked up from the head and
	// unlinked), then a copy of each node of `from`'s chain put at the
	// head of the list (so the copy runs in the reverse order): its two
	// ints and its text. Named by behavior.
	void CopyList(ListNode const * from);

	// (?) A node for a text of `length` characters put at the head of the
	// list (+0x34): one block (operator new, the header and length * 2 + 2
	// bytes), its text pointer at its own characters, its Value 0; nothing
	// when the block cannot be had. Quirk kept: its Data and its
	// characters are left as they are. Named by behavior.
	void AddListNode(int length);

	// (?) The text buffer (+0x28) freed and nulled, then a copy of the
	// narrow `text` made when it is not null or empty (swprintf with
	// "%hs" into a block of twice its length with the NUL). HasText is not
	// touched. Named by behavior.
	void SetTextFromAnsi(char const * text);

	// YRpp TooltipVariant (+0xC0): which of its tooltips a control with
	// several gives. Kept in the bytes of Unknown_094 (it lies inside
	// them), read and written as the int there.
	int TooltipVariant() const;
	void SetTooltipVariant(int variant);

	// YRpp's names for more of the bytes of Unknown_094, read and written
	// as TooltipVariant is (wave 14a): LayoutBand (+0xB0, an int: which
	// band of the screen the dialog is laid out in, 1 or 2) and five flags
	// (one byte each): HasOpenAnimation (+0xBD), HasTopPanelAnimation
	// (+0xD5), HasButtonAnimation (+0xD6), HasMainScreenAnimation (+0xD7)
	// and FlagD8 (+0xD8).
	int LayoutBand() const;
	void SetLayoutBand(int band);
	bool HasOpenAnimation() const { return Unknown_094[0xBD - 0x94] != 0; }
	void SetHasOpenAnimation(bool value) { Unknown_094[0xBD - 0x94] = value ? 1 : 0; }
	bool HasTopPanelAnimation() const { return Unknown_094[0xD5 - 0x94] != 0; }
	void SetHasTopPanelAnimation(bool value) { Unknown_094[0xD5 - 0x94] = value ? 1 : 0; }
	bool HasButtonAnimation() const { return Unknown_094[0xD6 - 0x94] != 0; }
	void SetHasButtonAnimation(bool value) { Unknown_094[0xD6 - 0x94] = value ? 1 : 0; }
	bool HasMainScreenAnimation() const { return Unknown_094[0xD7 - 0x94] != 0; }
	void SetHasMainScreenAnimation(bool value) { Unknown_094[0xD7 - 0x94] = value ? 1 : 0; }
	bool FlagD8() const { return Unknown_094[0xD8 - 0x94] != 0; }
	void SetFlagD8(bool value) { Unknown_094[0xD8 - 0x94] = value ? 1 : 0; }

	// YRpp's name (wave 19a): the parameter RegisterChildControlProc was
	// given for the control (0 for a dialog's own entry unless the dialog
	// was set up with one).
	int EnumParam = 0;                        // +0x00
	unsigned char Unknown_004[0x0C] = {};     // +0x04
	// YRpp's name: the picture the painting code keeps of a dialog (a
	// 16-bit BSurface of its client area, made by 0x6214B0 and 0x621E90,
	// each counted in OwnerDraw::CacheSurfaceCount).
	Surface * CacheSurface = nullptr;         // +0x10
	// YRpp's name: the picture a static control in PCX mode shows
	// (SetStaticPCX stores it).
	Surface * ControlImage = nullptr;         // +0x14
	unsigned char Unknown_018[0x08] = {};     // +0x18
	// YRpp's name (wave 19a): set on a dialog and its controls while the
	// dialog's controls are set up (SetNeedsControlImage, 1 then 0).
	int NeedsControlImage = 0;                // +0x20
	unsigned char Unknown_024[0x04] = {};     // +0x24
	WideChar * TextBuffer = nullptr;          // +0x28  operator new
	int HasText = 0;                          // +0x2C
	int NewEditAsciiOnly = 0;                 // +0x30
	ListNode * List = nullptr;                // +0x34  (?) YRpp: TypeSpecific_034
	int HasFocus = 0;                         // +0x38
	WideWstring * NewEditText = nullptr;      // +0x3C
	int NewEditCaretIndex = 0;                // +0x40
	// YRpp's names (wave 26, w26c10, NewEditHandlerProc): the first
	// character the NewEdit shows (DrawEditText's scroll), its text limit
	// (EM_LIMITTEXT; 0 none) and its caret's blink (WM_TIMER flips it,
	// each paint hands it to CaretHidden). The word at +0x50 (YRpp
	// NewEditRejectChars) is Value050 below.
	int EditTextScrollStart = 0;              // +0x44
	int NewEditTextLimit = 0;                 // +0x48
	int NewEditCaretBlinkState = 0;           // +0x4C
	unsigned char Unknown_050[0x04] = {};     // +0x50 (the word is Value050)
	// YRpp's name (wave 19a): the style (GWL_STYLE) of the edit control a
	// list box stands in for (ReplaceEditWithListboxProc), taken over by
	// RegisterChildControlProc.
	int NewEditStyleFlags = 0;                // +0x54
	unsigned char Unknown_058[0x04] = {};     // +0x58
	int StaticLoopMovie = 0;                  // +0x5C
	// (?) A second movie a static control may keep: StaticHandlerProc deletes
	// it (slot 0 with 1) with the movie at +0x58 and nothing in the
	// executable's owner-draw code sets it (a MovieHandle here since wave
	// 25b, a void pointer before).
	MovieHandle * StaticMovieAuxHandle = nullptr; // +0x60
	BitFont * Font = nullptr;                 // +0x64
	int ControlType = 0;                      // +0x68
	int DialogID = 0;                         // +0x6C
	// YRpp's name: how a static control draws itself (YRpp
	// WWUIStaticDrawMode: 0 text, 1 typewriter text, 2 PCX picture, 3
	// shape, 4 animated shape).
	int StaticDrawMode = 0;                   // +0x70
	// YRpp's names (wave 17a, shell pass): the shape a static control in
	// mode 4 animates, its drawer and whether the loader allocated it
	// (YRpp declares StaticShapeFlags an int; ResetControlDrawModeAndTimerProc
	// stores one byte, so it is a byte here and the next three stay
	// unknown), then the typewriter text's state (mode 1): how far it is
	// revealed, its delay and step, and its colour adjustment.
	ConvertClass * StaticShapeDrawer = nullptr; // +0x74
	SHPStruct * StaticShape = nullptr;          // +0x78
	unsigned char StaticShapeFlags = 0;         // +0x7C
	unsigned char Unknown_07D[3] = {};          // +0x7D
	int StaticTextRevealCount = 0;              // +0x80
	int StaticTextRevealDelay = 0;              // +0x84
	int StaticTextRevealStep = 0;               // +0x88
	int StaticColorAdjust = 0;                  // +0x8C
	int StaticSoundIndex = 0;                 // +0x90
	unsigned char Unknown_094[0x16C] = {};    // +0x94  (TooltipVariant at +0xC0)

	// YRpp's names for more of the bytes of Unknown_094 (wave 17a, shell
	// pass), read and written as LayoutBand is: the animated shape's frame
	// count (+0x94), current frame (+0x98), the tick of its last frame
	// (+0x9C, GetTickCount), its frame delay in milliseconds (+0xA0), whether
	// it runs (+0xA8, one byte) and the width a side-column control keeps
	// from the frame's right end (+0xDC; 0 centres it in 0xA8 pixels).
	int StaticFrameCount() const { return IntAt(0x94); }
	void SetStaticFrameCount(int value) { SetIntAt(0x94, value); }
	int StaticCurrentFrame() const { return IntAt(0x98); }
	void SetStaticCurrentFrame(int value) { SetIntAt(0x98, value); }
	int StaticLastFrameTick() const { return IntAt(0x9C); }
	void SetStaticLastFrameTick(int value) { SetIntAt(0x9C, value); }
	int StaticFrameDelayMs() const { return IntAt(0xA0); }
	void SetStaticFrameDelayMs(int value) { SetIntAt(0xA0, value); }
	bool StaticAnimationRunning() const { return Unknown_094[0xA8 - 0x94] != 0; }
	void SetStaticAnimationRunning(bool value) { Unknown_094[0xA8 - 0x94] = value ? 1 : 0; }
	int ExtraWidth() const { return IntAt(0xDC); }
	void SetExtraWidth(int value) { SetIntAt(0xDC, value); }

	// YRpp's names (wave 17a, shell pass), one byte each: SkipDraw (+0xBC),
	// set on a dialog's animating controls while it fades out
	// (SkipAnimatedControlDrawProc), and HasFadeAnimation (+0xBE), set while
	// the fade-out runs (FadeDialog waits for it to clear).
	bool SkipDraw() const { return Unknown_094[0xBC - 0x94] != 0; }
	void SetSkipDraw(bool value) { Unknown_094[0xBC - 0x94] = value ? 1 : 0; }
	bool HasFadeAnimation() const { return Unknown_094[0xBE - 0x94] != 0; }
	void SetHasFadeAnimation(bool value) { Unknown_094[0xBE - 0x94] = value ? 1 : 0; }

	// YRpp Unknown_0D4 (wave 17a, shell pass), one byte: set on the
	// dialog's element when a SimpleDialogControl ends it (End).
	bool Unknown0D4() const { return Unknown_094[0xD4 - 0x94] != 0; }
	void SetUnknown0D4(bool value) { Unknown_094[0xD4 - 0x94] = value ? 1 : 0; }

	// YRpp Alpha (+0xC8, an int; wave 17a, shell pass): 0xC0 for a text
	// input on a compact dialog, 0 for the other controls
	// (InitCompactDialogControlsProc).
	int Alpha() const { return IntAt(0xC8); }
	void SetAlpha(int value) { SetIntAt(0xC8, value); }

	// (?) An owner-drawn button's last DRAWITEMSTRUCT itemState (+0xE8, an
	// int in Unknown_094; DrawItem stores it). YRpp leaves +0xE8 to each
	// control type (TypeSpecific_0E8). Named by behavior.
	int DrawItemState() const { return IntAt(0xE8); }
	void SetDrawItemState(int value) { SetIntAt(0xE8, value); }

	// The words and bytes of Unknown_094 each control type keeps for itself
	// (wave 25b): the owner-draw window procedures (ui/ownerdraw*.cpp) read
	// and write them by offset, each naming its own fields where it uses
	// them (`offset` from the element's start, 0x94 to 0x1FC).
	int Word(int offset) const { return IntAt(offset); }
	void SetWord(int offset, int value) { SetIntAt(offset, value); }
	unsigned char Byte(int offset) const { return Unknown_094[offset - 0x94]; }
	void SetByte(int offset, unsigned char value) { Unknown_094[offset - 0x94] = value; }

	// YRpp's names (wave 19a): the dialog's background shapes
	// (LoadNotInGameResources stores them; YRpp declares them Surface *,
	// the code stores shapes). In the executable they are the words at
	// +0xE0 and +0xE4 (inside Unknown_094, whose bytes there are unused
	// here); pointers do not fit there on the host, so they are members of
	// their own, copied with the rest by operator=.
	SHPStruct * DialogBackground = nullptr;   // +0xE0
	SHPStruct * DialogBackgroundEx = nullptr; // +0xE4

	// (?) The window an owner-drawn scroll bar reports to (WM_VSCROLL) and
	// hands the mouse capture back to (wave 25b, ScrollBarHandlerProc): the
	// word at +0x08 in the executable (inside Unknown_004, whose bytes there
	// are unused here), a member of its own as the two above. Named by
	// behavior.
	void * ScrollOwner = nullptr;             // +0x08
	// (?) The movie a static control plays (wave 25b, StaticHandlerProc:
	// messages 0x4DF and 0x4E4 make it, its timer 0x65 steps it): the word
	// at +0x58 in the executable (Unknown_058 here, unused). Named by
	// behavior.
	MovieHandle * StaticMovie = nullptr;      // +0x58
	// (?) The window an animated static control (mode 4) tells of each
	// frame it shows (message 0x4D8, the frame and the control; set by
	// message 0x4D7): the word at +0xA4 in the executable. Named by
	// behavior.
	void * StaticFrameListener = nullptr;     // +0xA4

	// The words DefaultHandlerProc keeps (wave 26), members of their own
	// as the three above (the executable's words lie in the byte arrays,
	// whose bytes there are unused here):
	// (?) A window whose element shares NeedsControlImage: message 0x49D
	// sets the +0x20 of this window's element too, and message 0x4A0
	// answers whether there is one. Only code not converted sets it (the
	// combo box's drop window clears it). Named by behavior.
	void * LinkedWindow = nullptr;            // +0x0C
	// (?) The values messages 0x4AA and 0x4EB set (lParam; 0x4AA answers
	// the old one). Nothing DefaultHandlerProc does reads them. Named by
	// behavior. NewEditHandlerProc reads Value050 as the characters a
	// NewEdit refuses (YRpp NewEditRejectChars: a WideChar string, none
	// when null).
	std::intptr_t Value018 = 0;               // +0x18
	std::intptr_t Value050 = 0;               // +0x50
	// (?) Set by message 0x49A (lParam; the old value answered): while it
	// is set, WM_TIMER and the mouse messages (0x200 to 0x209) ask
	// WindowFromPoint at the window's corner, the answer not used. Named
	// by behavior.
	std::intptr_t PointProbe = 0;             // +0x24
	// (?) The object a device context had selected when message 0x49F
	// saved its state (with its background mode +0x1EC, background colour
	// +0x1F0 and text colour +0x1F4, Word()); message 0x49E puts them back.
	// Named by behavior.
	void * SavedObject = nullptr;             // +0x1E8

	// The words the combo box keeps outside Unknown_094 (wave 26,
	// ComboBoxHandlerProc), members of their own as the ones above:
	// (?) Set (1) once message 0x497 gave the combo box its item heights
	// from its font; read by the next 0x497 (+0x1C, inside Unknown_018).
	// Named by behavior.
	int ComboHeightsSet = 0;                  // +0x1C
	// (?) The combo box's open drop window (the "ComboDropWin"
	// CB_SHOWDROPDOWN makes; null while it is closed): the word at +0xF4
	// in the executable. Named by behavior.
	void * ComboDropWindow = nullptr;         // +0xF4

private:
	// The int at `offset` (from the element's start) within Unknown_094.
	int IntAt(int offset) const;
	void SetIntAt(int offset, int value);
};

#include "runtime/dictionary.h"

namespace OwnerDraw {

// YRpp OwnerDraw::Dialogs: what the owner-drawn dialogs keep for each
// window, keyed by its HWND. Built by its start-up constructor (0x600A50:
// 128 buckets and HashWindow, declared below) and destroyed by its atexit
// destructor (0x600AF0); tests put tables of their own in and take them
// out before exit.
extern Dictionary<void *, OwnerDrawDialogElement> Dialogs; // 0xAC1B00

// (?) The executable's out-of-line shrink of the dialogs' dictionary
// (0x625830, a __thiscall on the table): the template's Shrink with its two
// conditions inside (TableSize above MinTableSize, compared unsigned, and
// KeepSize clear). The dictionary's Remove (0x624CA0) and two callers that
// make their own load test (0x60EE84, 0x61C187; not converted) call it;
// the template's Remove makes the same test in line. Named by behavior.
void Shrink_Dialogs(Dictionary<void *, OwnerDrawDialogElement> & table);

// (?) How many dialog pictures (OwnerDrawDialogElement::CacheSurface) the
// painting code has made and not freed. Named by behavior.
extern int CacheSurfaceCount; // 0xAC48B4

// YRpp OwnerDraw::UpdateControlPosition (a __fastcall, the window in ECX,
// `baseSize` in EDX): `window` moved to (0, 0) and sized to
// Drawing::RenderWidth x RenderHeight (MoveWindow, no repaint), noted in
// PositionedDialog, and each of its child windows laid out again from
// `baseSize`, the screen size it was laid out for (EnumChildWindows with
// UpdateControlPositionProc and `baseSize` as the parameter).
// Game::ChangeVideoMode calls it for every dialog on the dialog stack.
void UpdateControlPosition(void * window, OwnerDrawLayoutSize * baseSize);

// (?) UpdateControlPosition's EnumChildWindows callback (0x60C0C0,
// __stdcall): a child `control` of PositionedDialog laid out again
// for the new screen size from the OwnerDrawLayoutSize `baseSize` points
// at; 1 (go on), also for a window of another parent, which is left alone.
// The first of these that applies places it, then NudgeControl: a fixed
// place (GetFixedControlRect, through PlaceControlAt); a side button
// (owner-drawn, type 0, IsLayoutButtonA: PlaceSideButton) or another
// IsLayoutButtonA control (PlaceSideColumnControl); the same for
// IsLayoutButtonB (PlaceBottomSideButton, PlaceSideBottomControl); control
// 0x695 of an IsListedDialogID dialog (PlaceBottomLeftControl); 0xE2's
// 0x71D (PlaceSideBottomControlLow); any control of twelve dialogs
// (CenterControlInGame); otherwise its window rectangle again, measured
// from the parent's window rectangle (MoveWindow, no repaint). Named by
// behavior.
int OPENYR_CALLBACK UpdateControlPositionProc(void * control, std::intptr_t baseSize);

// (?) Whether `control` belongs to one of the twelve dialogs whose every
// control CenterControlInGame places (0x60B880, __fastcall, the dialog in
// ECX): 0xB7, 0x2B4, 0xBBB, 0xF5, 0x2B5, 0xB8, 0xA3, 0xB6, 0x10C, 0x73,
// 0xFF and 0xEA (the DialogID 0 when the dialog is not in Dialogs); the
// control's id is asked and not read. UpdateControlPositionProc's last
// test, in line there. Named by behavior.
bool IsCenteredDialogControl(void * dialog, void * control);

// ---- The pieces of UpdateControlPositionProc (wave 17a, shell pass;
// src/ui/ownerdrawposition.cpp). Each is a __fastcall; `control` is a
// child window of an owner-drawn dialog. "The margin" is how far an 800 by
// 600 frame sits from the parent's corner: (width - 800) / 2 and (height -
// 600) / 2 of the parent's rectangle, each divided toward zero and 0 when
// negative, and 0 both while the in-game frame is up
// (SessionClass::IsInGameFrameActive). All moves are MoveWindow without a
// repaint.

// (?) The fixed place (X, Y, Width, Height) into `rect` of `control` on
// `dialog` (its DialogID from Dialogs, 0 when it is not there, and the
// control's id): seven controls of 0x94 on a screen at least 800 wide;
// 0x72B of 0x103 and 0xBC7 by the player's side and the screen width;
// 0x72F, 0x732, 0x78C, 0x78D and 0x78E of 0xBC, 0xBD, 0xC2 and 0xC9 at a
// render width of 640, 800 or 1024 only. False (`rect` untouched)
// otherwise. Named by behavior.
bool GetFixedControlRect(void * dialog, void * control, RectangleStruct * rect);

// (?) `control` moved to `rect` plus the margin (from its parent's window
// rectangle), then its whole client area invalidated (no erase). Named by
// behavior.
void PlaceControlAt(void * control, RectangleStruct const * rect);

// (?) A side button placed for a screen laid out for `baseSize`: out of
// game 0x9C left of the parent's right end (the margin kept) at the
// button-background row nearest to it, as big as SmallButtonAnimShape;
// in game 0x93 left of the right end at its row of 0x2C pixels below the
// sidebar's first (InGameButtonSlotRect), as big as SideButtonShape.
// Named by behavior.
void PlaceSideButton(void * control, OwnerDrawLayoutSize * baseSize);

// (?) A side-column control kept its size and moved to the right end of
// its parent (less the margin and its ExtraWidth, or centred in 0xA8
// pixels without one), its Y shifted by the change of the vertical margin
// from `baseSize`'s. Named by behavior.
void PlaceSideColumnControl(void * control, OwnerDrawLayoutSize * baseSize);

// (?) The bottom side button: as PlaceSideButton's X and size; out of game
// on the last button-background row above the side bottom, in game on top
// of InGameSideBottomRect. Named by behavior.
void PlaceBottomSideButton(void * control);

// (?) A control kept its size and moved to the parent's client right end
// as PlaceSideColumnControl does, its bottom at the side bottom's top (in
// game InGameSideBaseRect's). Named by behavior.
void PlaceSideBottomControl(void * control);

// (?) A control kept its size and moved 10 pixels right of the margin at
// the bottom of the parent's client area (less the margin, 1 pixel up).
// Named by behavior.
void PlaceBottomLeftControl(void * control);

// (?) As PlaceSideBottomControl with its bottom at the side bottom's
// bottom end (in game InGameSideBaseRect's). Named by behavior.
void PlaceSideBottomControlLow(void * control);

// (?) In game only: `control`'s window rectangle (screen coordinates, not
// from the parent) moved by the parent's margin, which is negative for a
// parent narrower or lower than the frame; each coordinate at least 0.
// Nothing out of game. Named by behavior.
void CenterControlInGame(void * control);

// (?) A pixel or two of correction for some controls, by their parent's
// DialogID and their id: 0x694 on the 49 dialogs IsLayoutButtonA lists it
// for one or seven pixels down (out of game only) or two down; a few
// controls of 0x102, 0xBB, 0xBC, 0xBD, 0x103 (50 up on a screen at least
// 800 wide), 0x108, 0x113 and 0x10E a pixel across, down or wider. Moves
// only when something changed. Named by behavior.
void NudgeControl(void * control);

// (?) Whether `dialogID` (ECX) is one of 18 dialogs (0x125, 0xE7, 0x116,
// 0xC2, 0xC9, 0x11D, 0x11C, 0x114, 0x2BC, 0x113, 0x109, 0x10F, 0x117, 0xE6,
// 0xF3, 0xF4, 0x10E, 0x112). Named by behavior.
bool IsListedDialogID2(int dialogID);

// (?) The dialog UpdateControlPosition is laying out, which its callback
// compares each child's parent with. Named by behavior.
extern void * PositionedDialog; // 0xAC48A8

// (?) Frees the picture `dialog` keeps (its CacheSurface, deleted through
// its deleting destructor, slot 0) and counts it off CacheSurfaceCount;
// nothing for a dialog not in Dialogs or without one. The dictionary
// lookup is inline. A __fastcall. Named by behavior.
void FreeCacheSurface(void * dialog);

// YRpp's name: `dialog` painted (WM_PAINT's work for the owner-drawn
// dialogs; a __fastcall, the window in ECX). Nothing for a window not in
// Dialogs or whose element has NeedsControlImage set. The dialog's place
// is its display rectangle's corner (UI::GetDisplayRect; zero when that
// fails, where the executable reads the stack), as wide and as high as
// the display rectangle or the client area, whichever is larger. Its
// picture (CacheSurface) is made the first time: 16-bit, the client
// area's size (CacheSurfaceCount one more). Then by LayoutBand: 1, while
// the in-game frame is up the in-game sidebar's art (DrawSideArt, the
// command bar closed); otherwise, when the frame is loaded, the frame
// (DrawFrame, its buttons only when Unknown0D4 is set), the main screen
// (DrawMainScreen with the element's StaticShapeDrawer, DialogBackground
// and DialogBackgroundEx, each looked up again: null when not there),
// DrawSideTopLit when HasTopPanelAnimation, DrawMapButton when
// HasButtonAnimation and DrawScreenTop when the element (looked up again)
// has HasMainScreenAnimation, each within the dialog's place. 2: the
// screen (DSurface::Alternate) under the dialog copied into the picture
// (slot 2), then the dialog background of the player's side drawn at the
// picture's corner when it and its convert are there (in game: Allied and
// Soviet with GetDialogConvert, the rest the Yuri one; out of game the
// neutral one). Any other band: the PCX picture DialogBackgroundPicture
// copied in, its corner moved left and up by half of what the screen
// (RenderWidth, RenderHeight) is larger than it. Last the picture is
// copied onto the screen at the dialog's place. Every copy is of the
// dialog's size.
void Paint(void * dialog);

// YRpp's name: the part `rect` of `window`'s picture copied onto the screen
// (DSurface::Alternate, slot 2: to `rect`, from `rect` less the window's
// display corner, UI::GetDisplayRect), the picture made the first time and
// dimmed (a __fastcall: `rect` in ECX, `window` in EDX, `alpha` on the
// stack). The client and display rectangles are asked first. Made: a
// 16-bit BSurface one pixel wider and higher than the client area
// (CacheSurfaceCount one more), filled from the parent window's picture
// (GetParent; its CacheSurface, from the window's display corner less the
// parent's) or, when the parent has none, from DSurface::Primary (from
// the display corner; nothing without Primary), the display rectangle's
// size plus one, at the picture's corner; then every pixel (Lock(0, 0);
// nothing without pixels) dimmed: each channel (ColorShiftRed, Green,
// Blue) times 255 less the low byte of `alpha`, over 256, the red and
// green results masked again (blue is not: quirk kept, the same with the
// real masks), BlendAlpha and BlendInverse stored for every pixel; the
// count of pixels asked again each time (GetHeight times GetWidth).
// Already made: only the copy onto the screen. A window or parent not in
// Dialogs is read through null (see FIX DimmedBackgroundNoElement), the
// screen copied onto unchecked (see FIX DimmedBackgroundNoScreen), and the
// rectangles are what the stack held when the window calls fail (see FIX
// DimmedBackgroundRectsUnset).
void CopyDimmedBackground(RectangleStruct const * rect, void * window, unsigned alpha);

// The shell's slide of the menu buttons, the top panel, the map button
// and the main screen's top piece, in (`opening`) or out, on the screen
// (DSurface::Alternate, copied to Primary every tick); a __fastcall, the
// window in ECX, `opening` in DL. Each piece waits for its own entry in a
// table (button row i: i + 1; the map button and the screen 0; the top
// panel the row count + 3), then plays six frames; the table's largest
// entry plus 6 ticks in all, each followed by the sound serviced
// (0x406F70) and a 30 ms sleep. Opening ends with ShellButtonSlideSound,
// the cursor shown until its count is 0 and message 0x4EC to the dialog;
// closing with message 0x4ED. Named by behavior (StandardWndProc's
// WM_PAINT slides it out while the element has HasFadeAnimation).
void DrawCampaignMenuTransition(void * dialog, bool opening);

// The string table label of the tooltip of control `control` (its id from
// GetDlgCtrlID) on dialog `dialog` (its DialogID from Dialogs, 0 when the
// dialog is not there): null for a control without an id (0 or -1) and
// for a pair the game has no tooltip for. A __fastcall (`dialog` in ECX,
// `control` in EDX). Five pairs depend on more: the exit confirmation's
// (dialog 0xB6) two buttons on the control's own TooltipVariant (0x6C9:
// 3 leave-ex, 2 leave, otherwise STT:Empty; 0x712: 4 observe, 5 restart,
// otherwise STT:Empty; a control not in Dialogs STT:Empty), two lobby
// buttons (0xBB's 0x6CD, 0x113's 0x62D) on Game::ObserverMode (observe or
// join) and 0x117's 0x5C0 on an internet game (SessionClass GameMode 4)
// whose unknown_0C is 3 (WOL:WDTMatchBack, otherwise STT:WOLMatchCancel).
char const * GetTooltipStringLabel(void * dialog, void * control);

// (?) Makes the static control `window` show `picture` (a PCX surface):
// when the window is in Dialogs, its StaticDrawMode becomes 2 (PCX) and
// its ControlImage `picture`, and the whole window is invalidated
// (InvalidateRect with erase); nothing otherwise. A __fastcall (`window`
// in ECX, `picture` in EDX). Named by behavior.
void SetStaticPCX(void * window, Surface * picture);

// (?) `window`'s entry in Dialogs gets its HasOpenAnimation flag (+0xBD)
// set; nothing for a window not in Dialogs. The dictionary lookup is
// inline (0xAC1B00, hash 0xAC1B18). A __fastcall. Named by behavior.
void EnableOpenAnimation(void * window);

// (?) The same lookup; the flag is cleared. Named by behavior.
void DisableOpenAnimation(void * window);

// (?) The same lookup; the entry's byte at +0xD4 (YRpp Unknown_0D4) is
// set. Named by behavior (WOL's game-start dialog calls it on its window).
void MarkDialog(void * window);

// (?) A cell of an owner-drawn list's row (NetShare::ListCell, 0x18 bytes
// in the executable) made in the storage at `self`: kind 0, both texts
// empty wide strings, Color -1, Image null, Extra -1 (a __thiscall; the
// cell answered). The lobby's player list and the online channel list
// fill their cells from it (wave 21b, upper range). Named by behavior.
NetShare::ListCell * Construct_List_Cell(void * self);

// (?) The text of item `index` of the owner-drawn list `list` into `*out`
// (a __fastcall: `list` in ECX, `index` in EDX; ret 4): the length asked
// (LB_GETTEXTLEN 0x18A) and, when it is not above 0, `out` released
// first (Wstring::ReleaseBuffer); then a block of length + 2 bytes takes
// the narrow text (message 0x4B7), which `out` is set to before the
// block is freed. Answers 0x4B7's answer. Named by behavior.
std::intptr_t Get_List_Item_Text(void * list, int index, Wstring * out);

// (?) Get_List_Item_Text for the wide text (wave 22u): the same length
// asked (LB_GETTEXTLEN 0x18A) and `out` released when it is not above 0;
// then a block of 2 length + 4 bytes takes the wide text (message 0x4B6)
// and `out` is set to it (WideWstring::operator=) before the block is
// freed. Answers 0x4B6's answer. A __fastcall (`list` ECX, `index` EDX).
// Named by behavior.
std::intptr_t Get_List_Item_Wide_Text(void * list, int index, WideWstring * out);

// (?) The same two for item `index` of an owner-drawn combo box (wave
// 22u): the length from CB_GETLBTEXTLEN (0x149), then message 0x4BD
// (narrow, length + 2 bytes) or 0x4C3 (wide, 2 length + 4 bytes). Named
// by behavior.
std::intptr_t Get_Combo_Item_Text(void * combo, int index, Wstring * out);
std::intptr_t Get_Combo_Item_Wide_Text(void * combo, int index, WideWstring * out);

// (?) The text of the owner-drawn control `window` into `*out` (wave 22u;
// a __fastcall, `window` ECX, `out` EDX): the length from
// WM_GETTEXTLENGTH (0x0E); when it is not above 0, `out` is released and
// 0 answered. Else a block of length + 2 bytes takes the narrow text
// (message 0x4B5 with length + 1), or for the wide text 2 length + 4
// bytes (message 0x4B3 with length + 1); `out` is set to it, the block
// freed and the message's answer answered. Named by behavior.
std::intptr_t Get_Window_Text(void * window, Wstring * out);
std::intptr_t Get_Window_Wide_Text(void * window, WideWstring * out);

// (?) Sends the control `window` the owner-draw message 0x4E6 (WM_USER +
// 0xE6) with `flag` (0 or 1) as lParam and wParam 0; the window
// procedure that handles it is not converted. The diplomacy dialog's row
// (RadarClass::Refresh_Diplomacy_Row) sends it to a house's alliance check
// box with whether that house is allied with the player. A __fastcall
// (`window` in ECX, `flag` in DL). Named by behavior.
void SendFlag4E6(void * window, bool flag);
// (?) The same with message 0x4E5 (wave 22u). A __fastcall (`window` in
// ECX, `flag` in DL). Named by behavior.
void SendFlag4E5(void * window, bool flag);

// (?) `window`'s entry in Dialogs gets TooltipVariant (+0xC0) `variant`;
// nothing for a window not in Dialogs (wave 22u; the lookup of 0xAC1B00
// inline). A __fastcall (`window` ECX, `variant` EDX). Named by behavior.
void SetTooltipVariant(void * window, int variant);
// (?) The same lookup; the entry's HasTopPanelAnimation (+0xD5) set or
// cleared (wave 22u). Named by behavior.
void EnableTopPanelAnimation(void * window);
void DisableTopPanelAnimation(void * window);

// (?) What message 0x4E9 asks a dialog for: the tooltip of `Control`, the
// dialog's own text for it put in Text (Value is sent as -1; the window
// procedure that answers it is not converted). Named by behavior.
struct TooltipQuery
{
	void * Control;   // +0x00
	int Value;        // +0x04
	WideWstring Text; // +0x08
};

// (?) The tooltip text the dialog `dialog` gives its control `control`
// (wave 22u): a TooltipQuery {control, -1, empty} sent with message 0x4E9
// (wParam 0) and its Text answered (a copy). A __fastcall with the result
// in ECX, `dialog` in EDX and `control` on the stack. The online dialogs'
// tooltip code asks it first and GetTooltipString when it is empty. Named
// by behavior.
WideWstring GetDialogTooltip(void * dialog, void * control);

// (?) The string table's text for GetTooltipStringLabel(dialog, control)
// (StringTable::LoadString), an empty text when there is no label (wave
// 22u). A __fastcall with the result in ECX, `dialog` in EDX and
// `control` on the stack. Named by behavior.
WideWstring GetTooltipString(void * dialog, void * control);

// (?) A copy of `other` made in the storage at `self` (a __thiscall; the
// cell answered): Kind, both texts (WideWstring's copy constructor), then
// Color, Image and Extra (wave 22u). Named by behavior.
NetShare::ListCell * Copy_List_Cell(void * self, NetShare::ListCell const & other);
// (?) The cell's two texts destroyed, Text (+0x08) then Label (+0x04)
// (wave 22u). Named by behavior.
void Destroy_List_Cell(NetShare::ListCell * cell);

// (?) The cells of an owner-drawn list's row (0xC bytes; the row's copy
// constructor 0x6255F0 and the list code around 0x6149B0, not converted,
// keep one): a block of Capacity cells of which the first Count are made.
// Named by behavior (wave 22u); it may be a template instance whose name
// no source gives.
struct ListCellArray
{
	int Count;                 // +0x00
	int Capacity;              // +0x04
	NetShare::ListCell * Items; // +0x08

	// (?) Every made cell destroyed (Destroy_List_Cell inline), Count 0.
	void Clear();
	// (?) False while Count is below Capacity. Else a new zeroed block of
	// twice Count cells (at least 10) takes the cells moved bytewise (no
	// constructor or destructor runs), the old block is freed (operator
	// delete, also when null) and true is answered. The block is not checked
	// after operator new (a failure would crash; not guarded here either).
	bool Grow();
	// (?) False while Count * 3 is above Capacity; else half the capacity
	// (at least 10), and when that is below Capacity a new block (not
	// zeroed) takes the cells moved bytewise, the old one is freed and true
	// is answered; false when it is not below.
	bool Shrink();
};

// ---- The dialogs' layout flags (wave 14a, dialog pass;
// src/ui/ownerdrawlayout.cpp). Each is a __fastcall with the dialog's
// window in ECX and looks its entry up in Dialogs; nothing (false) for a
// window that is not there.

// The dialogs laid out in band 1: their LayoutBand becomes 1 and
// HasOpenAnimation is set (true); false for any other DialogID, which
// keeps its fields.
bool TrySetDialogLayoutBand1(void * window);
// The dialogs laid out in band 2: their LayoutBand becomes 2 (true);
// false for any other DialogID.
bool TrySetDialogLayoutBand2(void * window);
// HasButtonAnimation, HasTopPanelAnimation, HasMainScreenAnimation and
// FlagD8 become whether the dialog's DialogID is one of those that have
// it; the answer is the new value.
bool UpdateButtonAnimationFlag(void * window);
bool UpdateTopPanelAnimationFlag(void * window);
bool UpdateMainScreenAnimationFlag(void * window);
bool UpdateFlagD8FromDialogID(void * window);
// Stores `dialogID` (EDX) as the window's DialogID.
void SetDialogID(void * window, int dialogID);
// (?) The window's DialogID (+0x6C of its entry in Dialogs), 0 for a
// window not in Dialogs (`window` in ECX). Named by behavior (YRpp leaves
// it unnamed).
int GetDialogID(void * window);

// ---- The owner-drawn buttons the layout code picks out (wave 14b,
// upper; src/ui/ownerdrawlayout.cpp). Each of the three is a __fastcall
// with the dialog's window in ECX and the button in EDX: whether the
// button's control id (GetDlgCtrlID) is one of those listed for the
// dialog's DialogID (0 for a dialog not in Dialogs, which lists none).
// ClassifyLayoutBand puts the buttons of A and B in group 1 (2 in game)
// and those of C in group 3.

// (?) Group A: control 0x694 on 49 dialogs, 0x71C on 30, 0x468 on the
// nine with a top panel animation, and a list of its own for 39 dialogs.
// Named by behavior.
bool IsLayoutButtonA(void * dialog, void * control);
// (?) Group B: one control per dialog (0x686 on 26 of them). Named by
// behavior.
bool IsLayoutButtonB(void * dialog, void * control);
// (?) Group C: one to eight controls on each of 22 dialogs (most of
// those laid out in band 2). Named by behavior.
bool IsLayoutButtonC(void * dialog, void * control);

// (?) Whether `dialogID` (ECX) is one of 58 dialogs the frame code
// treats alike (0x6015E0 and three more callers, not converted). Named by
// behavior.
bool IsListedDialogID(int dialogID);

// (?) EnumChildWindows callbacks (__stdcall): a child `control` of
// its parent window counts (LayoutButtonCountA, LayoutButtonCountB one
// more) when its style's low bits are BS_OWNERDRAW (0xB, GetWindowLongA
// GWL_STYLE), it is in Dialogs as a control of type 0, IsLayoutButtonA
// (IsLayoutButtonB) answers true for it on its parent (GetParent) and it
// is visible (IsWindowVisible). Always 1 (go on). Named by behavior.
int OPENYR_CALLBACK CountLayoutButtonA(void * control, std::intptr_t param);
int OPENYR_CALLBACK CountLayoutButtonB(void * control, std::intptr_t param);

// (?) EnumChildWindows callback (__stdcall): the layout band of a child
// `control` that is in Dialogs. An owner-drawn button (style BS_OWNERDRAW)
// of control type 0 that IsLayoutButtonA or IsLayoutButtonB picks out on
// its parent (GetParent) gets band 1, or 2 while the in-game frame is up
// (SessionClass::IsInGameFrameActive); otherwise one IsLayoutButtonC
// picks out (any style or type) gets band 3; the rest keep theirs. Always
// 1 (go on). Named by behavior.
int OPENYR_CALLBACK ClassifyLayoutBand(void * control, std::intptr_t param);
extern int LayoutButtonCountA; // 0xAC1CAC
extern int LayoutButtonCountB; // 0xAC4894

// (?) The text-reveal settings of an owner-drawn static `control` on
// `dialog` (__fastcall, the dialog in ECX): what
// ResetControlDrawModeAndTimerProc (0x60A5B0) stores in the element's
// TextRevealDelay (+0x84), TextRevealStep (+0x88) and ColorAdjust (+0x8C)
// (YRpp's names for those fields). Each looks at the dialog's DialogID (0
// when it is not in Dialogs) and the control's id (GetDlgCtrlID) only:
// the delay is 15, 30 or 60, the step 1 or 3, the colour adjustment 8,
// 0x10, 0x20 or 0x40. Named by behavior.
int GetTextRevealDelay(void * dialog, void * control);
int GetTextRevealStep(void * dialog, void * control);
int GetColorAdjust(void * dialog, void * control);

// (?) The typing sound of an owner-drawn static `control` on `dialog`
// (0x6023F0, __fastcall, the dialog in ECX): RulesClass::Instance's
// MessageCharTyped (+0x6C4) for control 0x6F4 of 0x103 and 0xBC7, -1
// otherwise (the dialog's DialogID 0 when it is not in Dialogs; the
// control's id asked either way). ResetControlDrawModeAndTimerProc
// (0x60A5B0) holds the same test in line for the element's
// StaticSoundIndex (+0x90); no call reaches this copy. Named by behavior.
int GetTextRevealSound(void * dialog, void * control);

// ---- How the static controls draw (wave 17a, shell pass;
// src/ui/ownerdrawdrawmode.cpp). The four pickers are __fastcalls with the
// dialog in ECX and the control in EDX; each looks at the dialog's
// DialogID (0 when it is not in Dialogs) and the control's id
// (GetDlgCtrlID) only. "The 0x71C dialogs" are the 30 whose control 0x71C
// animates the warning shape: 0x94, 0xD8, 0xF5, 0xE2, 0xD5, 0x101, 0x129,
// 0xD7, 0xBB, 0x100, 0xD6, 0x125, 0x122, 0x112, 0xE7, 0x116, 0x11D, 0x11C,
// 0xFE, 0x10F, 0x117, 0x114, 0xE6, 0xF3, 0xF4, 0x2BC, 0x10E, 0x108, 0xBC6
// and 0xBC7.

// (?) Whether the static `control` shows typewriter text (mode 1): 0x694
// on the 49 dialogs IsLayoutButtonA lists it for; 0x6EC and 0x5A8 on
// 0xBC, 0xBD, 0x102, 0xC2, 0xC9 and 0xBC6; 33 controls of 0x103 and 0xBC7;
// 60 of 0x108 and 0xBC6; 0x695 of an IsListedDialogID dialog out of game
// (the controls the text-reveal pickers know). Named by behavior.
bool IsTypewriterControl(void * dialog, void * control);

// (?) Whether the static `control` shows a PCX picture (mode 2): eight
// controls each of 0xBC, 0xBD, 0xC2, 0xC9 and 0xBC6 (0x6D2 to 0x6D9), of
// 0x102, 0xBC, 0xBD, 0xC2 and 0xC9 (0x6DA to 0x6E1), of 0xC2 and 0xC9
// (0x754 to 0x75B), and 0x77F and 0x6DB of 0xBC6. Named by behavior.
bool IsPictureControl(void * dialog, void * control);

// (?) The frame delay of the static `control`: 1 for control 0x71C of the
// 0x71C dialogs, 0 otherwise. Named by behavior.
int GetFrameDelay(void * dialog, void * control);

// (?) Whether the static `control` shows an animated shape (mode 4;
// 0x602DD0): 0x71C of the 0x71C dialogs, 0x6EA, 0x6EC and 0x6EB of 0x94,
// 0x72B of 0x103 and 0xBC7, 0x7A9 of 0xC4 (the answer in AL only).
// ResetControlDrawModeAndTimerProc holds the same test in line; no call
// reaches this copy. Named by behavior.
bool IsAnimatedControl(void * dialog, void * control);

// (?) The extra width of the static `control` (0x603040): 0x25 for 0x71C
// of the 0x71C dialogs, 0xE for 0x6EC and 0x5A8 of 0xBC, 0xBD, 0xC2, 0xC9,
// 0x102 and 0xBC6, 0 otherwise. InitCompactDialogControlsProc holds the
// same test in line for ExtraWidth (+0xDC); no call reaches this copy.
// Named by behavior.
int GetExtraWidth(void * dialog, void * control);

// (?) The drawer of the static `control`'s animated shape: GetShellConvert,
// GetShell2Convert for 0x71C of the 0x71C dialogs, GetFSAConvert for
// 0x94's 0x6EA, GetFSSConvert for its 0x6EC, GetScreenAnimConvert for
// 0x72B of 0x103 and 0xBC7, GetWaitCycloConvert for 0xC4's 0x7A9. Named by
// behavior.
ConvertClass * GetAnimationDrawer(void * dialog, void * control);

// (?) The animated shape of the static `control` (`allocated` set when it
// was loaded for it): for 0x71C of the 0x71C dialogs
// FileSystem::LoadWholeFileEx of WarningAnimShapeName (`allocated` from
// it); FSAShape for 0x94's 0x6EA, FSSShape for its 0x6EC, ScreenAnimShape
// for 0x72B of 0x103 and 0xBC7, WaitCycloShape for 0xC4's 0x7A9; null
// otherwise (`allocated` untouched without a load). Named by behavior.
SHPStruct * GetAnimationShape(void * dialog, void * control, bool * allocated);

// YRpp OwnerDraw::ResetControlDrawModeAndTimerProc, an EnumChildWindows
// callback (__stdcall): the owner-drawn static `control` (one in Dialogs;
// nothing for another) set up to draw as its parent (GetParent) wants:
// typewriter text (mode 1: reveal count 1, the delay, step and colour
// adjustment of the pickers, not running, the typewriter sound
// RulesClass::MessageCharTyped for 0x6F4 of 0x103 and 0xBC7, -1
// otherwise); a PCX picture (mode 2; its ControlImage kept, cleared again
// when null); or an animated shape (mode 4: the shape and its drawer once,
// when it has none). Modes 2 and 4 restart the animation: frame 0, the
// tick now (GetTickCount), the frame delay. Then a positive frame delay
// (also one the control kept from before) sets timer 0 of the control
// (SetTimer) and a mode-4 control runs; a mode-4 control without one
// stops with its shape's frame count. Always 1 (go on).
int OPENYR_CALLBACK ResetControlDrawModeAndTimerProc(void * control, std::intptr_t param);

// YRpp OwnerDraw::SendTransitionCompleteToCustomTextChildProc, an
// EnumChildWindows callback (__stdcall): message 0x4EE (wParam and lParam
// 0) sent to `control` when IsTypewriterControl answers true for it on
// its parent (GetParent). Always 1 (go on).
int OPENYR_CALLBACK SendTransitionCompleteToCustomTextChildProc(void * control, std::intptr_t param);

// (?) SendTransitionCompleteToCustomTextChildProc for each child window of
// `dialog` (EnumChildWindows, parameter 0; a __fastcall). Named by
// behavior.
void SendTransitionComplete(void * dialog);

// YRpp OwnerDraw::InitCompactDialogControlsProc, an EnumChildWindows
// callback (__stdcall): for a `control` in Dialogs (nothing for another),
// its ExtraWidth (+0xDC) from its parent's (GetParent) DialogID (0 when
// the parent is not in Dialogs) and its id (GetDlgCtrlID): 0x25 for 0x71C
// of the 0x71C dialogs, else 0xE for 0x6EC or 0x5A8 of 0xBC, 0xBD, 0xC2,
// 0xC9, 0x102 and 0xBC6, else 0. When the parent is one of the 19 compact
// dialogs (0x10D, 0xD9, 0xF0, 0xCE, 0x120, 0x121, 0x115, 0xD3, 0xCF,
// 0x11F, 0xC3, 0x11B, 0xE1, 0x11E, 0xC4, 0x130, 0xD0, 0xFC and 0x126) the
// parent's element gets LayoutBand 2 and the control Alpha 0xC0 when it
// is a text input (IsTextInputControl's test, inline); every other
// control gets Alpha 0. Always 1 (go on).
int OPENYR_CALLBACK InitCompactDialogControlsProc(void * control, std::intptr_t param);

// (?) The alpha of `control` on a compact `dialog` (0x603AA0, __fastcall,
// the dialog in ECX): 0 for a dialog not in Dialogs or not one of the 19
// compact ones; otherwise the dialog's element gets LayoutBand 2 (+0xB0)
// and the answer is 0xC0 for a text input (IsTextInputControl's test
// inline), 0 for anything else. InitCompactDialogControlsProc holds the
// same steps in line; no call reaches this copy. Named by behavior.
int GetCompactAlpha(void * dialog, void * control);

// (?) An EnumChildWindows callback (__stdcall): the owner-drawn `control`
// (one in Dialogs; nothing for another) told whether to skip its drawing
// (SkipDraw set to `skip` != 0) when it animates on its parent
// (GetParent; the DialogID 0 when the parent is not in Dialogs): 0x694 of
// the typewriter dialogs or an IsListedDialogID2 one; 0x695 of an
// IsListedDialogID dialog (in game too); 0x71C of the 0x71C dialogs; 0x468
// of 0xBC, 0xBD, 0x102, 0xC2, 0xC9, 0xBC6, 0x105, 0x6B and 0x113; 0x6EC
// and 0x5A8 of the first six; the 33 typewriter controls of 0x103 and
// 0xBC7 and their 0x72B; the 60 of 0x108 and 0xBC6; an owner-drawn button
// (style & 0xB == 0xB) of control type 0 that IsLayoutButtonA or
// IsLayoutButtonB picks out on its parent. Always 1 (go on). Named by
// behavior.
int OPENYR_CALLBACK SkipAnimatedControlDrawProc(void * control, std::intptr_t skip);

// (?) The owner-drawn `dialog` played out before it closes (a
// __fastcall): nothing (false) in the in-game frame
// (SessionClass::IsInGameFrameActive), for a window not in Dialogs, or
// unless it opened animated in band 1 (HasOpenAnimation, LayoutBand 1) and
// is visible (IsWindowVisible, asked either way). Otherwise
// RulesClass::GUIMoveOutSound plays, the dialog is disabled (EnableWindow)
// and its animating controls skip drawing (SkipAnimatedControlDrawProc,
// 1), HasFadeAnimation is set and the dialog repainted (InvalidateRect);
// then, until the painting code clears HasFadeAnimation or more than 5000
// ms pass (GetTickCount), the messages are pumped (Message_Pump) and the
// game's callback runs (Game::CallBack) in a campaign or skirmish
// (GameMode 0 or 5), in the lobby or while the session is suspended, the
// main loop (Game::MainLoop) otherwise unless it already runs, its true
// ending the wait at once. The controls draw again
// (SkipAnimatedControlDrawProc, 0), the dialog is enabled as it was;
// true. When the dialog is gone from Dialogs after the controls were
// told, false at once: it stays disabled.
bool FadeDialog(void * dialog);

// The opening counterpart (wave 20b; YRpp's name, a __fastcall with the
// dialog in ECX): false while the in-game frame is up, for a dialog not
// in Dialogs, or unless it has an open animation in layout band 1
// (HasOpenAnimation, LayoutBand) and is visible (IsWindowVisible, asked
// before the test). Otherwise RulesClass::GUIMoveInSound plays (panning
// 0x2000, volume 1), the dialog is disabled while its animating controls
// skip drawing (SkipAnimatedControlDrawProc 1) and the transition runs
// (DrawCampaignMenuTransition, opening), then the controls draw again
// (SkipAnimatedControlDrawProc 0), the dialog is enabled as it was and
// repainted (InvalidateRect, no erase); true.
bool RunOpenAnimationIfNeeded(void * dialog);

// (?) A window's SkipDraw (+0xBC) by its handle (wave 20b; __fastcall, the
// window in ECX, the value in DL): SetWindowSkipDraw writes it into the
// window's element in Dialogs, nothing for a window not there;
// WindowSkipDraw reads it, false for a window not there.
void SetWindowSkipDraw(void * window, bool skip);
bool WindowSkipDraw(void * window);

// (?) The slide-out a dialog's WM_PAINT runs (UI::StandardWndProc), out of
// line (wave 20b; __fastcall, the dialog in ECX): when the dialog's element
// has HasFadeAnimation (+0xBE) set, its control 0x71A (when there is one) is
// sent 0x4E2, the menu slides out (DrawCampaignMenuTransition, closing) and
// the flag is cleared; nothing otherwise.
void RunPendingFadeOut(void * dialog);

// ---- The dialogs' set-up (wave 19a, foundation;
// src/ui/ownerdrawcontrols.cpp). Window procedures the executable names
// are code addresses (std::uintptr_t): they are not converted.

// (?) The hash of a window handle in the dictionaries keyed by HWND
// (0x600660, `mov eax, [ecx]`): the handle's value (its low 32 bits on
// the host).
unsigned HashWindow(void * const & window);

// YRpp's names: the original window procedure of every control and
// dialog the owner-draw code subclassed (DialogProcs: what SetWindowLongA
// answered when DefaultHandler went in) and the owner-draw procedure of
// each control (SubclassProcs), keyed by window. Each built by its
// start-up constructor (128 buckets, HashWindow) and destroyed by its
// atexit destructor (0x600750, 0x600920: the Dictionary destructor).
using WindowProcDict = Dictionary<void *, std::uintptr_t>;
extern WindowProcDict DialogProcs;   // 0xAC1B48
extern WindowProcDict SubclassProcs; // 0xAC18C0

// (?) The executable's out-of-line shrink of a window procedure dictionary
// (0x625780, a __thiscall on the table): as Shrink_Dialogs, the template's
// Shrink with its two conditions inside (TableSize above MinTableSize,
// compared unsigned, and KeepSize clear). Called after their own load test
// by 0x610521, 0x610744, 0x61BFF9 and 0x61C364 (not converted); the
// dictionaries' Remove (0x6249A0) makes the same test in line. Named by
// behavior.
void Shrink_Window_Procs(WindowProcDict & table);

// YRpp's names: the owner-draw window procedures (not converted), by the
// control types RegisterChildControlProc gives them (YRpp WWControlType).
enum : std::uintptr_t
{
	DefaultHandler = 0x610CA0,          // every subclassed window's (DefaultHandlerProc)
	ScrollBarHandler = 0x61C690,        // type 8
	ListBoxHandler = 0x618D40,          // type 4
	ComboBoxHandler = 0x617250,         // type 3
	TrackBarHandler = 0x61D950,         // type 7
	ProgressHandler = 0x61D6D0,         // type 6
	NewEditHandler = 0x614B30,          // type 1
	EditHandler = 0x614190,             // type 1
	StaticHandler = 0x6153E0,           // type 2
	SysTabHandler = 0x6137D0,           // type 0xA
	GroupBoxButtonHandler = 0x61E700,   // type 0
	OwnerDrawButtonHandler = 0x612B70,  // type 0
	CheckBoxButtonHandler = 0x6163A0,   // type 0
	AutoRadioButtonHandler = 0x616980,  // type 0
	HotkeyHandler = 0x61ECA0,           // type 9
	SysListViewHandler = 0x612A60,      // type 0xB (any other class)
	ComboDropWindowHandler = 0x60D540,  // the ComboDropWin class's
	NewEditDefaultHandler = 0x60D520,   // the NewEdit class's (DefWindowProcA)
};

// (?) Whether the ComboDropWin and NewEdit classes are registered. Named
// by behavior.
extern int ExtraClassesRegistered; // 0xAC48CC

// ---- The owner-draw window procedures themselves (wave 25b,
// ui/ownerdraw*.cpp), each a __stdcall WNDPROC: converted under the names
// of the enum above with "Proc" added. The dictionaries and the
// subclassing keep the executable's addresses (the enum); a test calls the
// procedure directly. Each looks the window's element up in Dialogs first.

// The progress bar's (type 6): nothing (0) for a window not in Dialogs.
// PBM_SETRANGE (0x401) keeps the low and high words of lParam as the
// range (+0xE8, +0xEC); PBM_SETPOS (0x402) keeps wParam within the range
// (+0xF0, the range's low end first) and invalidates the window (no
// erase); message 0x497 (RegisterChildControlProc's) makes the range's
// top 100. WM_PAINT: the display rectangle (UI::GetDisplayRect, asked for
// every message first) as wide and high as its ends plus one; the
// screen (DSurface::Alternate) under it saved into the picture
// (CacheSurface, made the first time: 16-bit, CacheSurfaceCount one more)
// once, the picture copied back onto the screen, then red blended over
// position * 65536 / (top - bottom of the range) sixty-five-thousandths of
// it (BlendGradientRect; the position is not taken from the range's low
// end: quirk kept), and the window validated. Every other message: 0 (the
// control's own procedure is never called).
std::intptr_t OPENYR_CALLBACK ProgressHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// The NewEdit class's (0x60D520): DefWindowProcA with the four arguments,
// its answer returned.
std::intptr_t OPENYR_CALLBACK NewEditDefaultHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// The ComboDropWin class's (0x60D540, wave 26, w26c11; ui/ownerdrawcombodrop.cpp):
// the list a combo box drops (ComboBoxHandlerProc's CB_SHOWDROPDOWN makes
// it). Every message first notes the window and the combo box's dialog
// (ComboDropActiveDropHwnd, ComboDropActiveParentHwnd), and every message
// but CB_GETCOUNT, CB_GETITEMHEIGHT and WM_VSCROLL measures whether the
// combo box's items (ComboDropComboBox) overflow the client area and
// hands the open scroll bar (its element's LinkedWindow, +0x0C) the range
// and position (SBM_SETSCROLLINFO) and the top of the Z order. Its
// element keeps the first item shown (+0xF0), the item under the cursor
// (+0xE8) and the scroll bar's width (+0x04). The messages:
// - WM_CREATE: the combo box from lpCreateParams, the capture, timer 0
//   (20 ms); WM_TIMER takes the capture again; WM_NCDESTROY lets it go
//   and forgets the two windows; WM_DESTROY leaves SessionIpb.
// - WM_PAINT: the dialog's picture under the list kept darkened
//   (CacheSurface), copied to the screen, framed (the frame widened over
//   the scroll bar when there is one), then each whole row from +0xF0
//   down: the hovered one filled, the item's colour filled when the combo
//   box shows them, the text cut with "..." to the client width less
//   0x14; the screen copied to the Primary; 0.
// - WM_LBUTTONDOWN and WM_LBUTTONDBLCLK: on the scroll bar beside the list
//   the bar gets it; otherwise GUIComboCloseSound and, inside the list,
//   the item picked (CB_SETCURSEL), the drop closed (CB_SHOWDROPDOWN 0)
//   and CBN_SELCHANGE posted to the dialog; outside, the drop closed; 0.
// - WM_MOUSEMOVE: the hovered item (0x4E8) kept and its tooltip text (or
//   the combo box's) given to the dialog's tooltip control (0x695).
// - 0x15B answers +0xF0, 0x15C sets it (within the items), WM_VSCROLL
//   follows the scroll bar; 0x4E8 answers the item at a point (-1
//   outside), 0x4EA the combo box, 0x7E8 takes its selection as +0xE8;
//   WM_ERASEBKGND answers 0.
// The rest (and the messages above that do not answer) then make the
// scroll bar ("Scrollbar", the list made narrower) when the items
// overflow and there is none, or destroy it and its entries when they fit
// and the element's NeedsControlImage is clear, and go to DefWindowProcA.
std::intptr_t OPENYR_CALLBACK ComboDropWindowHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// The scroll bar's (type 8; upright only): 0 for a window not in Dialogs.
// Its state (+0xE8 the button held, +0xEC the thumb dragged, +0xF0 the
// range's top, 100 for 0, +0xF4 the position, +0xF8 and +0xFC the up and
// down arrows pressed) is read first and written back at the end, where a
// change of position or range sends WM_VSCROLL (the position in the high
// word, the scroll code in the low) to the ScrollOwner with the window,
// and invalidates it. Inside its client rectangle less ControlInsetPx on
// each side, the arrows are 0x16 pixels high and the thumb
// trunc(track - track * ln(range + 1) * 0.2) pixels (at least 0xE; the
// track is the height less 0x2C, the rest of it at least 1). Messages
// below 0x400 and 0x4A5 place the thumb first: from the position, or
// while it is dragged at the cursor (the position from it, SB_THUMBTRACK).
// WM_PAINT draws the parent's picture under the control onto the screen,
// a dimmed copy of it (Alpha's low byte) as the control's own picture, the
// border, the thumb's three grip pictures and the two arrows; WM_LBUTTON*
// and WM_TIMER step the position by the arrows or move the thumb; WM_*
// 0x4D2 and 0x4F1 set the capture return (+0x100) and the alternate look
// (+0xCD); SBM_SETPOS, SBM_GETPOS, SBM_SETRANGE and SBM_SETSCROLLINFO as
// the code says; WM_NCHITTEST and WM_GETDLGCODE go to the control's own
// procedure (DialogProcs).
std::intptr_t OPENYR_CALLBACK ScrollBarHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// The static control's (OwnerDraw::StaticHandler): 0 for a window not in
// Dialogs. 0x497 sets it up (mode 0, +0xAC 0xC, the colour +0xEC
// PrimaryTextColor); WM_PAINT draws by StaticDrawMode on the screen: the
// background fill of 0x4B1 first, then mode 0 (and 1 while it runs, a
// typewriter revealing StaticTextRevealStep more characters each paint)
// the text (DrawWideText, aligned by SS_CENTER or SS_RIGHT, the disabled
// colour for WS_DISABLED) and its sound; modes 2 to 4, once their frame
// delay has passed, the control's saved picture of the screen under it
// put back and the PCX picture (mode 2, keyed magenta) or shape (3, 4;
// mode 4 steps its frame and tells StaticFrameListener) centred on it; a
// movie (0x4DF by MovieInfo index, 0x4E4 by name) plays on its timer 0x65
// (0x4E0 and 0x4E1 pause and go on, 0x4E2 stops it, 0x4E3 sets looping,
// 0x4F0 blits it) and paints nothing itself. WM_DESTROY frees the
// picture, the shape the control loaded, the timers and the movies, then
// goes with every message not handled to the control's own procedure
// (DialogProcs).
std::intptr_t OPENYR_CALLBACK StaticHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// The track bar's (type 7; across only): 0 for a window not in Dialogs.
// Its state (+0xE8 the button held, +0xEC the thumb dragged, +0xF0 the
// range's width, +0xF4 the position from its bottom, +0xF8 the bottom,
// +0xFC the thumb's place, +0x100 the step, +0x104 the value box shown,
// +0x108 silent) is read first and written back at the end, where a
// change of position or range invalidates the control, sends its parent
// WM_HSCROLL (the value in the high word, TB_THUMBTRACK low) with the
// window and plays GenericClick (not for TBM_SETPOS, TBM_SETRANGE or
// when silent). A range of 0 is asked of the control's own procedure
// (DialogProcs: TBM_GETRANGEMAX, TBM_GETRANGEMIN, TBM_GETPOS; 100 for an
// empty one) and a step of 0 makes the step 1 and shows the value. The
// track is the client width less the value box (0x32 wide when shown)
// and 13; the thumb 12 pixels wide at the position's share of it, while
// dragged at the cursor. WM_PAINT draws the control's dimmed picture of
// the screen under it (CacheSurface, made the first time) back, the value
// box (trofm, trofl, trofr), the grip (trakgrip; blended for WS_DISABLED),
// the two frames and the value (DrawWideText, rounded down to the step);
// a click in the bottom 18 rows drags the thumb or moves it there;
// TBM_GETPOS, TBM_SETPOS and TBM_SETRANGE as the code says; 0x4AB and
// 0x4AC set the step and the value box, 0x4AE the clicks; WM_NCHITTEST
// and WM_GETDLGCODE go to the control's own procedure.
std::intptr_t OPENYR_CALLBACK TrackBarHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// The list view's: WM_CTLCOLORSTATIC sets the context's (wParam) text
// colour to PrimaryTextColor and its background mode to TRANSPARENT and
// answers the hollow stock brush (GetStockObject 5); every other message
// goes to the control's own procedure (DialogProcs; 0 without one), the
// window in Dialogs or not.
std::intptr_t OPENYR_CALLBACK SysListViewHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// The owner-drawn push button's (type 0, BS_OWNERDRAW; wave 26, w26c08):
// for a window not in Dialogs every message goes to the control's own
// procedure (DialogProcs; 0 without one). WM_ACTIVATE, WM_KILLFOCUS and
// WM_MOUSEACTIVATE answer 0. WM_TIMER flips the flash's other look
// (+0xC5) and invalidates the window (erased); WM_LBUTTONDOWN and
// WM_LBUTTONDBLCLK answer 0 while SkipDraw is set, else play
// GUIMainButtonSound; WW_BUTTON_SETANIMATED (0x4DC) with lParam 1 starts
// the flash (+0xC4, timer 0 every 1,000 ms), any other lParam stops it
// (the other look off, the timer killed, the window invalidated); those
// and every other message then go to the control's own procedure.
// WM_PAINT (0 after ValidateRect; only that while SkipDraw is set): the
// screen under the display rectangle saved into the control's picture
// (CacheSurface, made the first time), then by the look at +0xB0: 1, 2
// and 3 a frame of SDBTNANM, the sidebar's button or MNBTTN (pressed,
// flashing or plain; with WS_DISABLED the text in the disabled colour of
// the side, ButtonDisabled*Color) at the display rectangle's corner; 0
// the control's image (ControlImage, +0x18's when pressed and set) over
// the display rectangle, or without one the picture put back and three
// PCX pieces, b?e_li, b?e_mi and b?e_ri ('d' pressed, 'u' up or
// disabled; 24 or 30 high by the rectangle, centred, 2 lower pressed),
// a click (GenericClick) when the button goes down after a button was
// drawn up (ButtonSliceVariant). Without ControlImage the text
// (TextBuffer, the element's font) is drawn in the box (2 right and 4
// down pressed), and look 0 with WS_DISABLED is blended 0x80 dark.
std::intptr_t OPENYR_CALLBACK OwnerDrawButtonHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// YRpp ButtonSliceVariant: the letter of the PCX pieces the last
// owner-drawn button drew ('u' up, 'd' down; one for every button, .data
// 'u'). OwnerDrawButtonHandlerProc clicks when a button goes from 'u' to
// 'd'.
extern char ButtonSliceVariant; // 0x833684

// The colour of a disabled shape button's text (OwnerDrawButtonHandlerProc;
// their initial values from 0x72A8C0, 0x72A8E0, 0x72A900 and 0x72A920):
// outside the game's frame, and in it by the player's side. YRpp's names
// (ButtonDisabledSide0Red and the rest name their bytes); the first
// (?) by behavior.
extern ColorStruct ButtonDisabledColor;          // 0xB0FA94  {0x48, 0, 0}
extern ColorStruct ButtonDisabledSide0Color;     // 0xB0F9FC  {0, 0x52, 0x75}
extern ColorStruct ButtonDisabledSide1Color;     // 0xB0FB14  {0x48, 0, 0}
extern ColorStruct ButtonDisabledSideOtherColor; // 0xB0FB19  {0x48, 0, 0}

// The owner-drawn auto radio button's (type 0, BS_AUTORADIOBUTTON; wave
// 26, w26c15). The element's state (DrawItemState, +0xE8) is its check;
// it is read for every message without a check (a fault for a window not
// in Dialogs, see FIX AutoRadioButtonNoElement). BM_GETCHECK (0xF0)
// answers the state; BM_SETCHECK (0xF1) keeps wParam as the state and
// invalidates the window (erased); WM_LBUTTONDOWN and WM_LBUTTONDBLCLK
// answer 0 on a checked button, else check it, invalidate it (erased) and
// play GenericClick; WM_LBUTTONUP goes to the control's own procedure
// (DialogProcs; 0 without one) between LockWindowUpdate of the parent and
// LockWindowUpdate(null), its answer answered; 0x497 takes the state from
// the control's own BM_GETCHECK. BM_SETCHECK, a click that checks, 0x497
// and every other message then go on to the control's own procedure.
// WM_PAINT (0 after ValidateRect): the screen under the display rectangle
// saved into the control's picture (CacheSurface, made the first time),
// then the control's image (ControlImage, +0x18's when checked and set)
// over the display rectangle, or without one the picture put back and the
// push button's three PCX pieces, b?e_li, b?e_mi and b?e_ri ('d' checked,
// 'u' not or disabled; 24 or 30 high by the rectangle, centred, 2 lower
// checked; a missing piece is a fault, see FIX AutoRadioButtonNoPicture)
// and the text (TextBuffer, the element's font, PrimaryTextColor) from
// one below the pieces' top to 2 short of the right end and of their top
// plus the left piece's height (2 right and 4 down checked). With
// WS_DISABLED the display rectangle is blended 0x80 dark, whatever was
// drawn.
std::intptr_t OPENYR_CALLBACK AutoRadioButtonHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// The check box's (type 0, BS_AUTOCHECKBOX; wave 26, w26c17,
// ui/ownerdrawcheckbox.cpp): 0 for every message to a window not in
// Dialogs. Its element keeps the check (+0xE8, YRpp CheckState) and two
// bytes choosing the picture (+0xD9 CheckboxUseExtendedArt, +0xDA
// CheckboxArtVariant). BM_GETCHECK answers the check; BM_SETCHECK keeps
// wParam and invalidates the window (not erased), 0. WM_LBUTTONDOWN and
// WM_LBUTTONDBLCLK inside the 18 by 18 box at the client corner turn a
// check of 1 into 0 and anything else into 1, invalidate the window, play
// GUICheckboxSound and send the parent WM_COMMAND (the id low, the new
// check high, the window as lParam), 0; outside it 0. WM_SETFOCUS and
// WM_KILLFOCUS invalidate the window first; 0x497 takes the check from
// the control's own BM_GETCHECK; 0x4E5 sets +0xD9 and 0x4E6 +0xDA from
// lParam (invalidating the window when the new byte differs from +0xDA:
// for 0x4E5 a quirk); 0x4E7 answers +0xDA. WM_PAINT (unless
// NeedsControlImage is set) draws the PCX picture c?e_i.pcx (c checked, u
// not; with +0xD9 cce_i, cce_il, cce_ir or cue_i by the check and +0xDA)
// at the display rectangle's corner, 18 by 18 (a missing picture is a
// fault, see FIX CheckBoxNoPicture), blended DisabledOverlayAlpha dark
// with WS_DISABLED, the text (TextBuffer, the element's font,
// DisabledTextColor or PrimaryTextColor, style 4) from 0x1A right of the
// corner to the rectangle's right and bottom, then validates the window,
// 0. The rest goes to the control's own procedure (DialogProcs; 0
// without one), its answer answered.
std::intptr_t OPENYR_CALLBACK CheckBoxButtonHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// The group box's (type 0, BS_GROUPBOX; wave 26, w26c17,
// ui/ownerdrawgroupbox.cpp): WM_ERASEBKGND answers 1 and WM_NCPAINT 0;
// every message but WM_PAINT goes to the control's own procedure
// (DialogProcs; 0 without one). WM_PAINT (0; nothing for a window not in
// Dialogs): the title (TextBuffer, the empty string without one) in
// BitFont::Instance and PrimaryTextColor from 10 right of the display
// rectangle's corner, then two rings of lines: the top through the middle
// of the element's font's line (LineHeight halved), left and top in
// BevelLightColor outside and BevelShadowColor inside, bottom and right
// the other way round, the top broken from 8 right of the corner to the
// title's width (GetTextDimension in the element's font) and 12 more
// right of it, the two corners where they meet in the colours' average;
// the window validated.
std::intptr_t OPENYR_CALLBACK GroupBoxButtonHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// Win32's TCITEMA (0x1C bytes in the executable), TCM_GETITEMA's lParam
// as SysTabHandlerProc fills it: Mask 1 (TCIF_TEXT), Text and TextMax
// set, the rest zero.
struct TabItemA
{
	unsigned Mask = 0;        // +0x00
	unsigned State = 0;       // +0x04 dwState
	unsigned StateMask = 0;   // +0x08 dwStateMask
	char * Text = nullptr;    // +0x0C pszText
	int TextMax = 0;          // +0x10 cchTextMax
	int Image = 0;            // +0x14 iImage
	std::intptr_t Param = 0;  // +0x18 lParam
};

// The owner-drawn tab control's (type 0xA, SysTabControl32; wave 26,
// w26c10). The element (Dialogs) and the control's own procedure
// (DialogProcs) are looked up first. WM_ERASEBKGND answers 1 and
// WM_NCPAINT 0. Message 0x497 sets the tabs' size (TCM_SETITEMSIZE: 0x59
// wide, tab_tlu's height less 1 high; tab_tlu is not checked: a fault
// without it, see FIX SysTabNoCorner) and goes on like every other
// message to the control's own procedure (DialogProcs; nothing and 0
// without one). WM_PAINT (0): the panel below the tabs' row (tab 0's
// height and 3 under the display rectangle's top) dimmed (alpha 0), the
// window validated, the panel's frame (tab_fml, tab_fmr down its sides,
// tab_ftm, tab_fbm along its top and bottom, tiled; tab_ftl, tab_ftr,
// tab_fbl, tab_fbr in its corners) each piece that loads; then every tab
// from the one after the selected (TCM_GETCURSEL) on, wrapping to tab 0
// at the first without a rectangle, the selected one last: its rectangle
// moved left by its left end up to 6 (that much wider) into the display
// rectangle, tab_tm? tiled between two widths of tab_tlu, tab_tl? and
// tab_tr? at its ends keyed magenta ('u' for the selected tab, 'd' for
// the others), its text (TCM_GETITEMA into SysTabItemText, at most 0x40
// characters, "Title" before the call) widened into SysTabItemWideText
// and drawn 6 below its top in the element's font (PrimaryTextColor for
// the selected tab, SelectedTabTextColor for the others), its rectangle
// validated; after the selected tab the window validated. Quirks kept: a
// control with no tab or no selection never leaves its WM_PAINT (see FIX
// SysTabPaintLoop); tab 0's rectangle is the stack's words without a tab
// 0; the element is read without a check (every subclassed control has
// one).
std::intptr_t OPENYR_CALLBACK SysTabHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The tab control's text buffers (SysTabHandlerProc's only): the
// narrow text TCM_GETITEMA writes (0x100 bytes to the next global) and
// its wide copy (swprintf "%hs"). Named by behavior.
extern char SysTabItemText[0x100];           // 0xAC1BA0
extern WideChar SysTabItemWideText[0x100];   // 0xAC462C

// The NewEdit control's (type 1, the owner-draw code's own one-line
// edit; wave 26, w26c10). Its text is the element's NewEditText, its
// caret NewEditCaretIndex; the element and the control's own procedure
// (DialogProcs) are looked up and the parent asked for (GetParent) first.
// WM_GETDLGCODE answers 4 (DLGC_WANTALLKEYS) before all that. The Tab key
// (WM_KEYDOWN and WM_KEYUP) answers 0, the key going down first telling
// the parent (0x4DB, wParam Shift held) with the window. 0x497 moves the
// window one pixel in from where it is in its parent and makes it its
// client size less 2 (SWP_SHOWWINDOW): 0. EM_LIMITTEXT keeps the limit
// (+0x48) and cuts the text to it (when not 0). 0x4B3 and 0x4B5 copy the
// text into lParam (wcsncpy, or made narrow, wParam units), clear the
// last unit of wParam and answer its length; WM_GETTEXTLENGTH answers
// the text's length. 0x4B2 and 0x4B4 set the text from the element's
// TextBuffer, cut to the limit, the caret at its end, the scroll 0. The
// Enter key tells the parent (0x4DA) and, for ES_MULTILINE, appends CR
// LF and sends it WM_COMMAND 0x501: 0. WM_SETFOCUS (the blink 0, timer 0
// every 1,000 ms), WM_KILLFOCUS (the timer killed), WM_KEYDOWN, WM_KEYUP,
// 0x104 to 0x107 and WM_LBUTTONDOWN invalidate the window (and a
// ComboBox parent, not erased). WM_TIMER flips the blink and invalidates.
// WM_PAINT and WM_ERASEBKGND draw: the display rectangle (one more each
// way) dimmed by the element's Alpha, a bevelled border 2 wide but in a
// ComboBox, then the text 2 in (DrawEditText: PrimaryTextColor, the
// element's font and scroll, focused by HasFocus, '*' for ES_PASSWORD,
// the caret hidden by the blink), the window validated. WM_CONTEXTMENU
// and WM_MOUSEMOVE answer 1. Keys: Backspace and Delete take out the
// character before and at the caret, Left, Right, Home and End move it
// (0). A character (WM_CHAR above 0x1F, WM_IME_CHAR converted, 0x4D9's
// wParam) is put in at the caret unless it is in the reject list
// (Value050), the text is at its limit, it is below 0x20, or the control
// is ASCII-only and it is 0x100 or more; a change sends the parent
// WM_COMMAND EN_CHANGE then EN_UPDATE: 0. Every other message, and all
// the ones not answered above, go to the control's own procedure
// (DialogProcs; 0 without one). The element is read without a check
// (every subclassed control has one).
std::intptr_t OPENYR_CALLBACK NewEditHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// The Edit control's (EditHandler, 0x614190; wave 26, w26c13): a window
// without an element goes to its own procedure (DialogProcs; 0 without
// one). Until message 0x4AF comes, an edit that has the focus hands it to
// the game's window (Game::hWnd) on every message and remembers it
// (+0xF0); 0x4AF marks it activated (+0xF4), gives the focus back when it
// was handed on and puts back a WS_TABSTOP 0x497 took (+0xF8): 0. The Tab
// key (WM_KEYDOWN, WM_KEYUP): 0. 0x497 moves the window one pixel in from
// where it is in its parent, its client size less 2 (not repainted),
// hands the focus on when it has it, and takes WS_TABSTOP off: 0.
// WM_SETFOCUS selects all (EM_SETSEL) and, before 0x4AF, posts itself
// 0x4B0. 0x4B3 and 0x4B5 copy the text as Edit_Text gives it (0x800
// units) into lParam (wcsncpy, or made narrow, wParam units), clear the
// last unit of wParam and answer its length; WM_GETTEXTLENGTH answers its
// length. 0x4B2 and 0x4B4 set the element's TextBuffer, made narrow,
// through the own procedure (WM_SETTEXT) and answer what it answers.
// WM_CHAR: Enter in an ES_MULTILINE edit appends CR LF to the text
// (through the own procedure) and sends the parent WM_COMMAND 0x501: 0;
// Tab moves the focus to the parent's next tab stop (the edit itself
// without one): 0. WM_PAINT and WM_ERASEBKGND draw: the display rectangle
// (one more each way) dimmed by the element's Alpha, a bevelled border 2
// wide but in a ComboBox, then the text and caret Edit_Text gives
// (EditPaintText) over the same rectangle (DrawEditText: PrimaryTextColor,
// the element's font and scroll, focused by HasFocus, '*' for
// ES_PASSWORD), the window validated. WM_CONTEXTMENU and WM_MOUSEMOVE
// answer 1. WM_SETFOCUS, WM_KILLFOCUS, WM_KEYDOWN, WM_KEYUP, 0x104 to
// 0x107 and WM_LBUTTONDOWN invalidate the window (and a ComboBox parent,
// not erased). Every other message, and those not answered above, go to
// the own procedure.
std::intptr_t OPENYR_CALLBACK EditHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);
// (?) The text EditHandlerProc paints (0xAC1E04, 0x1400 units; Edit_Text
// writes it). Named by behavior.
extern WideChar EditPaintText[0x1400];

// The hot key control's: WM_ERASEBKGND answers 1, WM_NCPAINT 0, and every
// message but WM_PAINT goes to the control's own procedure (DialogProcs).
// WM_PAINT (0 for a window not in Dialogs): the display rectangle as wide
// and high as its ends plus one; the screen under it saved into the
// control's picture (CacheSurface, made the first time) and put back, a
// bevelled border in DefaultBorderColor, the key's name (HKM_GETHOTKEY,
// UI::GetKeyboardKeyString) 4 pixels in from the display rectangle's
// edges in PrimaryTextColor (DrawPlainText) when it has one, the window
// validated; 0.
std::intptr_t OPENYR_CALLBACK HotkeyHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// Win32's WINDOWPOS (0x1C bytes in the executable), WM_WINDOWPOSCHANGING's
// lParam.
struct WindowPos
{
	void * Window = nullptr;      // +0x00 hwnd
	void * InsertAfter = nullptr; // +0x04 hwndInsertAfter
	int X = 0;                    // +0x08
	int Y = 0;                    // +0x0C
	int Width = 0;                // +0x10 cx
	int Height = 0;               // +0x14 cy
	unsigned Flags = 0;           // +0x18 SWP_*
};

// YRpp's names (wave 26, DefaultHandlerProc's): how deep WM_PAINTs nest
// (PaintDepth) and the display rectangle they painted, grown by each
// (PaintLeft and PaintTop start at 0xFFFFFF, PaintRight and PaintBottom
// at 0; put back when the outermost paint ends).
extern int PaintDepth;  // 0xAC48DC
extern int PaintLeft;   // 0x83367C
extern int PaintTop;    // 0x833680
extern int PaintRight;  // 0xAC48E0
extern int PaintBottom; // 0xAC48E4
// YRpp AboutToCallSetWindowPos (an int there; the code writes and reads
// one byte): set while message 0x4A9 brings a window to the top.
extern bool AboutToCallSetWindowPos; // 0xAC48E8
// YRpp's names: the combo box's open drop window and the dialog it is
// open in (set by the drop window's procedure, not converted).
extern void * ComboDropActiveDropHwnd;   // 0xAC48C0
extern void * ComboDropActiveParentHwnd; // 0xAC48C4
// (?) The combo box whose list the drop window shows (WM_CREATE's
// lpCreateParams; ComboDropWindowHandlerProc). Named by behavior.
extern void * ComboDropComboBox; // 0xAC48D0
// (?) DSurface::IsFocused as the last message found it (a byte, 1 in the
// executable's data). Named by behavior.
extern bool LastFocused; // 0x833678

// YRpp OwnerDraw::DefaultHandler: the window procedure every owner-drawn
// dialog and control is subclassed with (RegisterChildControlProc);
// it answers WM_SETCURSOR 1 and an input method message what the IME
// answered (ServiceIMEMessage, GetIMEResult), and hands the rest to the
// window's owner-draw procedure (SubclassProcs; "the procedure" below)
// after its own work:
// - While windows are on the active window stack (a function-local
//   static, YRpp ActiveWindowStack: message 0x4A9 takes `wParam`, or the
//   window, off it and with a nonzero lParam puts it back on top, then
//   SetWindowPos with SWP_NOSIZE | SWP_NOMOVE, answering the old top;
//   WM_DESTROY takes the window off), a mouse or key message (0x200 to
//   0x209, 0xA0 to 0xA9, 0x100 to 0x108 but WM_SYSKEYDOWN, WM_SYSKEYUP
//   and WM_SYSCHAR; also 0x49B, WM_TIMER and 0x4AD) for a window outside
//   the top one with a parent and an id above 0 is dropped (0), and a
//   window on the stack keeps WM_WINDOWPOSCHANGING from moving it in the
//   Z order (the top one only to HWND_TOP).
// - A message that is already being handled for the window is dropped
//   (0) unless it is WM_COMMAND, WM_SYSKEYDOWN, WM_SYSKEYUP,
//   WM_SYSCOMMAND or WM_SYSCHAR (a function-local static table, YRpp
//   MessageProcessedGuard).
// - WM_PAINT while the game window has no focus is validated (0).
// - Messages 0x49A to 0x4AA, 0x4B2 to 0x4B5, 0x4CE, 0x4D1 and 0x4EB read
//   and write the window's element (Dialogs; the text, the state of a
//   device context, the words above); WM_SETFOCUS and WM_KILLFOCUS keep
//   HasFocus; WM_ERASEBKGND answers 1; the text messages of the edit, list
//   and combo boxes are not handed on (0 or -1).
// - WM_MOUSEMOVE gives the dialog's tooltip control (0x695) the tooltip
//   text of the window (0x4E8, 0x4E9, the string table).
// - WM_PAINT of a window in Dialogs: the procedure called only for a
//   dialog or a control of a dialog that painted (+0x1FC), its children
//   and the dialogs over it repainted, and when the outermost paint ends
//   the painted rectangle copied from DSurface::Alternate onto the
//   Primary (with the open animation the first time, +0x1FC 1).
// - WM_NCDESTROY frees the window's picture and its entries in the three
//   dictionaries and its GWL_USERDATA.
// WM_INITDIALOG answers 0.
std::intptr_t OPENYR_CALLBACK DefaultHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// The colours and measures of the dialogs' controls (YRpp's names; each
// set by InitCommonDialogStuff and by RegisterChildControlProc, COLORREFs
// unless said otherwise; the others are declared above).
extern unsigned DisabledTextColor;        // 0xAC1CB4
extern unsigned DisabledBorderColor;      // 0xAC1CA8
extern int ControlInsetPx;                // 0xAC1DF0
extern int ScrollButtonBevelAlpha;        // 0xAC1890
extern unsigned AltComboTextColor;        // 0xAC1CB0
extern unsigned ImeCompositionTextColor;  // 0xAC4618
extern unsigned CaretColor;               // 0xAC184C
extern unsigned UnusedMidGrayColor;       // 0xAC4628
extern unsigned ListSelectionFillColor;   // 0xAC4604
extern unsigned AltSelectionFillColor;    // 0xAC4880
extern unsigned AltBorderColor;           // 0xAC1DD8
extern unsigned AltDisabledTextColor;     // 0xAC1AF8
extern unsigned AltDisabledBorderColor;   // 0xAC4620
extern int DisabledOverlayAlpha;          // 0xAC4898
extern unsigned SelectedTabTextColor;     // 0xAC4608
extern unsigned UnusedDarkAccentColor;    // 0xAC1B90

// (?) The tooltip text request a dialog is sent (message 0x4E9, WM_USER +
// 0xE9; the dialog procedure fills Text): the control, a value (the
// control's own answer to message 0x4E8, or -1) and the text. Named by
// behavior.
struct TooltipTextRequest
{
	void * Control = nullptr; // +0x00
	int Value = 0;            // +0x04
	WideWstring Text;         // +0x08
};

// (?) The tooltip text of `control` on `dialog` for `value`: a
// TooltipTextRequest sent to `dialog` (message 0x4E9, wParam 0) with an
// empty text, and a copy of the text it holds after. A __fastcall (the
// result in ECX, `dialog` in EDX). Named by behavior.
WideWstring GetTooltipText(void * dialog, void * control, int value);

// (?) The tooltip text of `control` on `dialog` at a point (0x603FC0, a
// __fastcall: the result in ECX, `dialog` in EDX, `control`, `low` and
// `high` on the stack): message 0x4E8 sent to `control` with `high` above
// `low` (each cut to a word; Send4E8 in line), then GetTooltipText in line
// with its answer as the value: a TooltipTextRequest sent to `dialog`
// (0x4E9) and its text copied out (through a copy in the third argument's
// slot). No call reaches it. Named by behavior.
WideWstring GetTooltipTextAt(void * dialog, void * control, unsigned low, int high);

// The owner-drawn item `drawItem` (a DRAWITEMSTRUCT, WM_DRAWITEM's
// lParam) noted, while there are a primary and an alternate surface
// (DSurface::Primary and Alternate): its control's display rectangle, its
// client rectangle and style are asked (the answers are not used; a
// bordered one, WS_BORDER, asks the border's size from GetSystemMetrics 5
// and 6 too); an owner-drawn button (CtlType 4) in Dialogs keeps its
// itemState (DrawItemState) and its item rectangle is repainted
// (InvalidateRect without erase, UpdateWindow). A __fastcall.
struct DrawItemStruct
{
	unsigned CtlType = 0;   // +0x00
	unsigned CtlID = 0;     // +0x04
	unsigned ItemID = 0;    // +0x08
	unsigned ItemAction = 0; // +0x0C
	unsigned ItemState = 0; // +0x10
	void * HwndItem = nullptr; // +0x14
	void * Hdc = nullptr;   // +0x18
	LTRBStruct RcItem{};    // +0x1C
	std::uintptr_t ItemData = 0; // +0x2C
};
void DrawItem(DrawItemStruct const * drawItem);

// The edit control's stand-in: what ReplaceEditWithListboxProc puts in
// the list box's GWL_USERDATA (operator new, never freed): the class name
// RegisterChildControlProc treats the list box as ("NewEdit") and the edit
// control's style. Named by behavior (?).
struct EditStandIn
{
	char const * ClassName = nullptr; // +0x00
	int Style = 0;                    // +0x04
};

// YRpp's name, an EnumChildWindows callback (__stdcall): `control`'s
// GWL_USERDATA cleared; a visible (WS_VISIBLE), enabled edit control
// (class "Edit") gets a list box in its place: one of the parent's (its
// display rectangle measured from the parent's), style 0x40000110
// (WS_CHILD, LBS_NOTIFY, LBS_OWNERDRAWFIXED) with WS_TABSTOP when the
// edit has it, its GWL_USERDATA an EditStandIn; the edit is disabled and
// hidden, the list box enabled and shown, and the two swap their ids
// (GWL_ID). Always 1 (go on).
int OPENYR_CALLBACK ReplaceEditWithListboxProc(void * control, std::intptr_t param);

// YRpp's name, an EnumChildWindows callback (__stdcall; also called for
// the dialog itself): `window`'s NeedsControlImage set to `value`, its
// entry made first (a default element, Insert) when it is not in Dialogs.
// Always 1 (go on).
int OPENYR_CALLBACK SetNeedsControlImage(void * window, std::intptr_t value);

// YRpp's name: the dialog's controls made owner-drawn (a __fastcall:
// `dialog` in ECX, `param` in EDX): the classes registered
// (UI::RegisterComboDropAndNewEditClasses), the dialog noted (PositionedDialog),
// NeedsControlImage set on its controls and on itself, its edit controls
// replaced (ReplaceEditWithListboxProc), each control and then the dialog
// registered with `param` (RegisterChildControlProc), NeedsControlImage
// cleared on its controls and on itself. 1.
int PrepareDialogChildControls(void * dialog, std::intptr_t param);

// YRpp's name, an EnumChildWindows callback (__stdcall; also called for
// the dialog itself): `window` subclassed for the owner-draw code. Its
// class name (GetClassNameA; an EditStandIn's in GWL_USERDATA takes its
// place), style, display and client rectangles are asked (the
// rectangles are not used), it is registered with the session's window
// list (SessionIpb::RegisterHwnd) and the control style set (the colours
// above, PrimaryTextColor, TooltipBackgroundColor, DefaultBorderColor and
// the bevel's); the first time also the colour masks (InitUIColorShifts,
// inline) and the PCX pictures (LoadPCXFiles; Unsorted::PCXInitialized).
// The class picks the owner-draw procedure and control type (unknown
// classes SysListViewHandler and type 0xB; a "Button" by its style: group
// box, owner-drawn, check box, radio button, or no procedure). Its
// window procedure becomes DefaultHandler (SetWindowLongA GWLP_WNDPROC);
// the owner-draw procedure goes into SubclassProcs and the old one into
// DialogProcs, each only when the window is not there yet. Its element
// (made when missing) gets the control type, EnumParam `param` and, for
// a stand-in, NewEditStyleFlags. Its text (WM_GETTEXT through its old
// procedure, CallWindowProcA, at most 0x800 bytes) is a string table label
// (StringTable::LoadString) for the element's text (SetTextBuffer; none
// for an empty text), HasText cleared; then message 0x497 is sent to it.
// Always 1 (go on).
int OPENYR_CALLBACK RegisterChildControlProc(void * window, std::intptr_t param);

// (?) The undoing of RegisterChildControlProc for one window (an
// EnumChildWindows callback, __stdcall; `param` unused): its entries in
// DialogProcs, Dialogs (into an element destroyed at once) and
// SubclassProcs removed (each Remove, the last two inline; the
// dictionaries' load test and Shrink as Remove makes them), its user data
// (GWL_USERDATA) freed when set and cleared, and its slot in the session
// IPB freed (SessionIpb::UnregisterHwnd). Always 1 (go on). Named by
// behavior.
int OPENYR_CALLBACK ReleaseChildWindowProc(void * window, std::intptr_t param);

// (?) The same for a dialog and its controls (a __fastcall, `dialog` in
// ECX): first each child window (EnumChildWindows with
// ReleaseChildWindowProc, 0), then the dialog itself the same way. 1.
// The executable shows no caller. Named by behavior.
int ReleaseWindow(void * dialog);

// YRpp's name: the dialog's controls (EnumChildWindows) and then the
// dialog itself scaled from the dialog units of template 0xC6 to 300 by
// 163 (ScaleControl). A __fastcall.
void ScaleControls(void * dialog);

// (?) ScaleControls' EnumChildWindows callback (__stdcall; `child` 0 for
// the dialog itself): `window`'s rectangle (GetWindowRect; a combo box's
// from CB_GETDROPPEDCONTROLRECT, 0x152), for a child measured from its
// owner's (GetWindowLongA GWL_HWNDPARENT, GetWindowRect), scaled by 300 /
// ScaleBaseWidth across and 163 / ScaleBaseHeight down (the size from
// the rectangle plus one, each product divided toward zero) and moved
// there (MoveWindow, repainted). The base size is template 0xC6's client
// size, measured once (CreateDialogParamA with NullDialogProc,
// GetClientRect, DestroyWindow) while ScaleBaseWidth is 0. Always 1.
// A base of 0 (no measure) is divided by, a fault (see FIX
// ScaleControlZeroBase). Named by behavior.
int OPENYR_CALLBACK ScaleControl(void * window, std::intptr_t child);

// (?) The dialog procedure of ScaleControl's measuring dialog (0x775B40,
// marked since wave 26): 0 for every message. Named by behavior.
std::intptr_t OPENYR_CALLBACK NullDialogProc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The client size of dialog template `id` (0x775B50, a __fastcall:
// `id` ECX, `proc` EDX, then two stack words; no caller): the dialog made
// with no owner (CreateDialogParamA of Game::hInstance, the template's
// low 16 bits, `proc`, 0), its client rectangle read (GetClientRect, the
// answer not looked at), the dialog destroyed; `size` its right and
// bottom. `unused` is not read. Always 1. ScaleControl's measure, out of
// line. Wave 26 (w26b11); named by behavior.
int MeasureDialog(int id, std::intptr_t (*proc)(void *, unsigned, std::uintptr_t, std::intptr_t), int unused,
	OwnerDrawLayoutSize * size);

// (?) The client size of dialog template 0xC6, ScaleControl's base
// (0xB72F54, 0xB72F58), and the size it scales to (0x849DE0, 0x849DE4:
// 300 by 163). Named by behavior.
extern int ScaleBaseWidth;   // 0xB72F54
extern int ScaleBaseHeight;  // 0xB72F58
extern int ScaleTargetWidth;  // 0x849DE0
extern int ScaleTargetHeight; // 0x849DE4

// (?) A growable list of 0x90-byte records at 0xB72F38 (a name of up to
// 0x80 bytes, three words compared with it, and what 0x7760B0 made for
// them): its count, its capacity and its block, the capacity doubled (10
// at least) when full. Its initializer (0x775D70) clears the three words;
// its exit routine (0x775D90, marked on Instance since wave 26) clears the
// count and frees the block. The code that searches and fills it is
// Find_Font (0x775DB0) and Make_Font (0x7760B0), wave 26 (w26b13): a font
// cache; no caller in the executable reaches it. Items holds FontRecords.
// Named by behavior.
struct RecordList
{
	RecordList();
	~RecordList();

	static RecordList Instance; // 0xB72F38

	int Count;    // +0x00
	int Capacity; // +0x04
	void * Items; // +0x08  0x90 bytes a record (FontRecord)
};

// (?) One of RecordList's records: a face name (0x80 bytes), the size and
// style asked for and the font (an HFONT) made for them. Named by
// behavior.
struct FontRecord
{
	char Name[0x80]; // +0x00
	int Width;       // +0x80
	int Height;      // +0x84
	unsigned Style;  // +0x88  bit 0 bold, 1 italic, 2 underline, 3 strike-out
	void * Font;     // +0x8C
};

// (?) The font for face `name`, `width` by `height` (device units) and
// `style` (a __fastcall: `dc` ECX, `name` EDX, three stack words): the
// Font of the first record of RecordList whose Name (strcmp) and three
// words match; otherwise, with a device context, one made (Make_Font) and
// added at the end (the block grown to twice the count, 10 at least, when
// full: zeroed, the records copied as bytes, the old block freed); null
// without a device context or when none is made. The name is copied into
// the record unbounded (strcpy): a name of 0x80 characters or more runs
// into the three words, which are written after it (quirk kept as far as
// the record goes; FIX FontRecordNameBound cuts it at 0x7F). Named by
// behavior.
void * Find_Font(void * dc, char const * name, int width, int height, unsigned style);

// (?) The font Find_Font adds (a __fastcall like it): the device
// context's state saved (SaveDC), advanced graphics mode (2), the world
// transform reset (MWT_IDENTITY), both origins at (0, 0), the point
// (width, height) taken to logical units (DPtoLP); a LOGFONT of height -y,
// weight 700 for style bit 0 (else 0), italic, underline and strike-out
// from bits 1, 2 and 3, the rest 0, the face `name` copied unbounded
// (strcpy into 32 bytes, the end of the stack frame: a name of 32
// characters or more overwrites the return address, see FIX
// FontFaceBound), made (CreateFontIndirectA). With a nonzero `width` the
// font is selected, its metrics read (GetTextMetricsA), the font before
// selected back and the new one deleted, and the font made again
// |x| * AveCharWidth / |y| + 0.5 wide (x87, chopped). The state restored
// (RestoreDC -1); the font answered (null on failure). Named by behavior.
void * Make_Font(void * dc, char const * name, int width, int height, unsigned style);

// (?) The art behind the shell screens out of game, named by behavior
// after the files their loaders read: FSBKGDSM or FSBKGDLG.SHP with
// FSBKGDLG.PAL's convert (0x72D9A0, LoadFSArt), the multiplayer
// screen's MP?SCRN?.SHP with MPASCRN.PAL's convert (LoadEndScoreShape,
// LoadEndScoreArt) and the side's ?SCRBK??.SHP (LoadScoreShapes, beside
// ScreenAnimShape).
extern SHPStruct * FSBackgroundShape;      // 0xB0FA6C
extern ConvertClass * FSBackgroundConvert; // 0xB0FCC4
extern SHPStruct * MPScreenShape;          // 0xB0FB1C
extern ConvertClass * MPScreenConvert;     // 0xB0FBB4
extern SHPStruct * ScreenBackgroundShape;  // 0xB0FB34
// (?) The same loader's ?SCRTSM or ?SCRTMD.SHP (the screen's top piece,
// DrawScreenTop's). Named by behavior.
extern SHPStruct * ScreenTopShape;         // 0xB0FB00

// ---- The score screens' art (wave 19a, foundation pass) -------------------
//
// (?) Whether each shape's block is the loader's own (FileSystem::
// LoadWholeFileEx's flag), the two palettes CreateFromFile made for the
// score screens' converts (ScreenAnimConvert, MPScreenConvert), and
// whether each screen's art is loaded. Named by behavior.
extern bool ScreenBackgroundAllocated; // 0xB0FC70
extern bool ScreenTopAllocated;        // 0xB0FC71
extern bool ScreenAnimAllocated;       // 0xB0FC72
extern bool MPScreenAllocated;         // 0xB0FC7D
extern BytePalette * ScorePalette;     // 0xB0FBA4
extern BytePalette * EndScorePalette;  // 0xB0FBB0
extern bool ScoreArtLoaded;            // 0xB0FBAC
extern bool EndScoreArtLoaded;         // 0xB0FBB8

// (?) The side's score screen shapes read (a __fastcall, `side` in ECX):
// ScreenBackgroundShape, ScreenTopShape and ScreenAnimShape (with their
// Allocated flags) from ?SCRBK, ?SCRT and ?SCRA + SM.SHP at a render
// width of exactly 640, else + MD.SHP; ? is A for side 0, S for side 1.
// Any other side: quirk kept, at 640 the Soviet files (SSCRBKSM, SSCRTSM,
// SSCRASM), else SYCRBKMD, SYCRTMD and SYCRAMD (sic). Named by behavior.
void LoadScoreShapes(int side);

// (?) The closing score screen's shape read (a __fastcall, `side` in
// ECX): MPScreenShape (with MPScreenAllocated) from MPASCRN (side 0) or
// MPSSCRN (side 1) + S.SHP at a render width of exactly 640, else + L.SHP;
// any other side MPYSCRNL.SHP, at 640 MPSSCRNS.SHP (quirk kept). Named by
// behavior.
void LoadEndScoreShape(int side);

// (?) The score screen's art for `side` (a __fastcall, `side` in ECX):
// nothing when ScoreArtLoaded; else LoadScoreShapes, then ASCORE.PAL (side
// 0), SSCORE.PAL (1) or YSCORE.PAL (any other) into ScorePalette and
// ScreenAnimConvert (ConvertClass::CreateFromFile), and ScoreArtLoaded
// set. CampaignScoreClass::Show and CampaignEndScoreClass::Show load it
// with the player's side. Named by behavior.
void LoadScoreArt(int side);

// (?) The score screen's art let go when loaded: ScoreArtLoaded cleared;
// ScreenBackgroundShape, ScreenTopShape and ScreenAnimShape each freed
// when its block is the loader's own (its flag cleared) and cleared
// either way; ScorePalette freed and ScreenAnimConvert deleted (slot 0),
// both cleared. Not loaded: nothing. Named by behavior.
void UnloadScoreArt();

// (?) As LoadScoreArt for the closing score screen: EndScoreArtLoaded,
// LoadEndScoreShape, MPASCRN.PAL, MPSSCRN.PAL or MPYSCRN.PAL into
// EndScorePalette and MPScreenConvert. Named by behavior.
void LoadEndScoreArt(int side);

// (?) As UnloadScoreArt for the closing score screen: MPScreenShape,
// EndScorePalette and MPScreenConvert. Named by behavior.
void UnloadEndScoreArt();

// (?) The score art's pieces, functions of their own that the loaders and
// unloaders above inline (nothing calls them): whether each is loaded and
// its palette; the palette by side (ASCORE, SSCORE or YSCORE.PAL; MPASCRN,
// MPSSCRN or MPYSCRN.PAL; side in ECX: 0, 1, any other) with its convert,
// nothing freed first; the shapes freed (each when its block is the
// loader's own, its flag cleared, the pointer cleared either way); the
// palette freed and the convert deleted (slot 0 with 1), both cleared.
// None touches the loaded flags. Named by behavior.
bool IsScoreArtLoaded();
BytePalette * GetScorePalette();
void LoadScorePalette(int side);
void FreeScoreShapes();
void FreeScorePalette();
bool IsEndScoreArtLoaded();
BytePalette * GetEndScorePalette();
void LoadEndScorePalette(int side);
void FreeEndScoreShape();
void FreeEndScorePalette();

// (?) Getters: MPASCRN.PAL's and FSBKGDLG.PAL's converts and DialogConvert
// (DIALOG.PAL's). Named by behavior.
ConvertClass * GetMPScreenConvert();
ConvertClass * GetFSBackgroundConvert();
ConvertClass * GetDialogConvert();

// YRpp's name: the art of `dialog` out of game (a __fastcall; nothing for
// a window not in Dialogs) by its DialogID: its StaticShapeDrawer, its
// DialogBackground and DialogBackgroundEx. 0x94: FSBackgroundConvert and
// FSBackgroundShape twice; 0x108: MPScreenConvert and MPScreenShape twice;
// 0x103, 0xBC6 and 0xBC7: GetScreenAnimConvert and ScreenBackgroundShape
// twice; the rest MainScreenSmallShape and a screen's own shape with its
// convert: 0x6B CustomizeBattle; 0x102, 0xBC, 0xBD, 0xC2 and 0xC9
// CoopGameSetup; 0x113 CustomMatchLobby; 0x114 MyInformation; 0x10E and
// 0x11C MultiplaySelection; 0x10F and 0x11D Login; 0xE6, 0xF3 and 0xF4
// Registration; 0xE7 NewNick; 0x116 BuddyList; 0x117 QuickMatch; 0x112
// AutoLoginQuery; 0x2BC WOLOptions; 0xD6 WOLSoundOptions; any other
// GetShellConvert and MainScreenLargeShape.
void LoadNotInGameResources(void * dialog);

// ---- Wave 24d (dialogs): the subclassed controls' helpers
// (src/ui/ownerdrawhelpers.cpp). Their callers, the window procedures of
// the enum below, are not converted (not in the ledger).

// (?) The focus moved from `control` (ECX) to the control before
// (`previous`, DL, nonzero) or after it in its parent's tab order
// (GetNextDlgTabItem): true when that is another control (SetFocus on
// it), false when it is `control` itself. A __fastcall; the LAN lobby's
// procedure answers message 0x4DB with it (the control in lParam, wParam
// nonzero for backwards), as do the online dialogs. Named by behavior.
bool Focus_Next_Tab_Item(void * control, bool previous);

// (?) The key of the table DefaultHandler keeps to see a message it is
// already handling for a window (a function-local static at 0xAC1858,
// built at 0x610DD0 with 0.2 and 0.8, a bool for each key): the message
// (+0x00) and the window (+0x04). Named by behavior.
struct MessageKey
{
	unsigned Message = 0;   // +0x00
	void * Window = nullptr; // +0x04

	// (?) The window, then the message, compared (a __thiscall on the
	// key). Named by behavior.
	bool operator==(MessageKey const & other) const;
};

// (?) The table's hash: the window (its low 32 bits) times the message.
// A __fastcall with the key in ECX. Named by behavior.
unsigned Hash_Message_Key(MessageKey const & key);

// (?) Dictionary<MessageKey, bool>'s shrink (0x6258E0, a __thiscall on
// the table): as Shrink_Window_Procs. Named by behavior.
void Shrink_Message_Keys(Dictionary<MessageKey, bool> & table);

// (?) How often a static control's animated shape steps (the elapse its
// SetTimer is given when the animation starts), from its dialog's
// DialogID (Dialogs; 0 for a dialog not there) and the control's id: 100
// for control 0x71C in the dialogs 0x94, 0xD8, 0xF5, 0xE2, 0xD5, 0x101,
// 0x129, 0xD7, 0xBB, 0x100, 0xD6, 0x125, 0x122, 0x112, 0xE7, 0x116,
// 0x11D, 0x11C, 0xFE, 0x10F, 0x117, 0x114, 0xE6, 0xF3, 0xF4, 0x2BC,
// 0x10E, 0x108, 0xBC6 and 0xBC7; 100 for 0x6EA, 0x6EB and 0x6EC in 0x94
// and for 0x72B in 0x103 and 0xBC7; 0x32 for 0x7A9 in 0xC4; 0 for any
// other. A __fastcall (`dialog` in ECX, `control` in EDX). Named by
// behavior.
int Static_Animation_Interval(void * dialog, void * control);

// (?) An edit control's text as the owner-drawn edit shows it, its
// length answered: the control's own procedure (its entry in
// DialogProcs, none when it has none) asked for at most 0x400 bytes of
// narrow text (WM_GETTEXT) and, when `caret` is not null, for the end of
// the selection (EM_GETSEL, its high word); the text widened into `out`
// (MultiByteToWideChar, at most `size` units; `out` emptied first), the
// caret, when asked, stored as the bytes of that many characters of the
// narrow text (_mbsnbcnt); `out[size - 1]` cleared for a size above 0.
// Then every CR and LF taken out and, when any was, one CR LF put at the
// end (L"\r\n", 0x835950) (quirk kept). A __fastcall: the edit in ECX,
// `out` in EDX, `size` and `caret` on the stack. Named by behavior.
int Edit_Text(void * edit, WideChar * out, int size, int * caret);

// (?) A scroll arrow's picture drawn on `surface` (ECX) at `rect`'s
// corner (EDX; its size is not read): "guparrow" (`up`) or "gdnarrow",
// then 'p' (`pressed`) or 'r', ".pcx" (sprintf), without its leading g
// when `framed` is false; the picture from PCX::Instance (GetSurface, no
// palette) copied whole (CopyFromPart, slot 2, 0 and 1). Nothing without
// a surface or a picture. Named by behavior.
void Draw_Scroll_Arrow(Surface * surface, RectangleStruct const * rect, bool up, bool pressed, bool framed);

// (?) A list box row (0x14 bytes in the executable): the item it is the
// row of (the list looks rows up by it), a value kept with it and its
// cells. The list box's procedure (not converted) keeps an array of them
// (CountedArray<ListRow>). Named by behavior.
struct ListRow
{
	int Item;             // +0x00 (?)
	int Data;             // +0x04 (?)
	ListCellArray Cells;  // +0x08
};

// (?) A copy of `other` made in the storage at `self` (a __thiscall; the
// row answered): Item and Data, then the cells one by one at the end of
// an empty array (Grow when it is full, twice as the executable checks,
// each cell copied through a local cell first: Kind 0, two empty texts,
// Color -1, Image null and Extra -1, then the fields assigned). Named by
// behavior.
ListRow * Copy_List_Row(void * self, ListRow const & other);

// (?) The small growable arrays the subclassed controls keep (Count,
// Capacity and a block of Capacity items; each a separate copy in the
// executable). Grow: false while Count is below Capacity; else a new
// zeroed block of twice Count items (at least 10) takes the items
// (moved bytewise), the old block is freed (also when null) and true is
// answered. Shrink: false while Count * 3 is above Capacity; else half the
// capacity (at least 10), and when that is below Capacity a new block
// (not zeroed) takes the items, the old one is freed and true is
// answered; false when it is not below. The list box's ints and rows,
// DefaultHandler's window stack (0xAC1DE0). The destructor: Count 0 and
// the block freed (0x7C8B3D, also when null; no item's destructor, Items
// and Capacity left as they were), inline in DefaultHandler's exit
// routine for its window stack (0x612910) and where the list box frees
// its arrays. Named by behavior.
template<class T>
struct CountedArray
{
	int Count;    // +0x00
	int Capacity; // +0x04
	T * Items;    // +0x08

	~CountedArray()
	{
		Count = 0;
		::operator delete(static_cast<void *>(Items)); // 0x7C8B3D
	}

	bool Grow();
	bool Shrink();
};

// (?) The deleting destructor of a node of Dialogs (a __thiscall; `flags`
// on the stack): the element's destructor inline (its text buffer, every
// node of its list, its edit text), then the node freed when `flags` has
// bit 0. Named by behavior.
void Delete_Dialog_Node(Dictionary<void *, OwnerDrawDialogElement>::Node * node, unsigned flags);

// (?) A rectangle made smaller on each side (a __fastcall: the rectangle
// in ECX, `dx` in EDX, `dy` on the stack): X and Y moved in by `dx` and
// `dy`, Width and Height `2 * dx` and `2 * dy` less. Named by behavior.
void Inset_Rect(RectangleStruct * rect, int dx, int dy);

} // namespace OwnerDraw

namespace Unsorted {

// Stand-in, MERGE: YRpp Unsorted::hIMC, the game window's input method
// context (HIMC); null until the IME code (not converted) sets it.
// Declared here until the game globals declare it.
extern void * hIMC; // 0xB7355C

// YRpp Unsorted::PCXInitialized (a bool there; the code compares the
// dword): set once RegisterChildControlProc has loaded the PCX pictures.
extern int PCXInitialized; // 0xAC48D4

} // namespace Unsorted

namespace Game {

// Stand-in, MERGE: YRpp Game::ObserverMode (a bool there; the code reads
// the dword), set while the player only watches. Declared here until the
// game globals declare it; zero until the lobby code sets it.
extern int ObserverMode; // 0xAC10C8

} // namespace Game

// YRpp's name (a comment in Unsorted.h's InitUIStuff): the dialog style's
// 21 colours and measures (the OwnerDraw globals above) set to the values
// RegisterChildControlProc also gives them, before the PCX pictures are
// loaded. The executable shows no direct caller of it.
void InitCommonDialogStuff();
