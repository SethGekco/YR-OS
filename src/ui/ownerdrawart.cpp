// The art of the shell's animated controls, the online screens'
// backgrounds, the dialogs and the loading screen (wave 17a, shell pass):
// the shapes and converts their loaders fill, the loaders, the releases
// and the getters.
#include "ui/ownerdraw.h"

#include "convert/convertclass.h"
#include "file/filesystem.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "mix/mixfileclass.h"
#include "sidebar/sidebarclass.h"

#include <new>

namespace OwnerDraw {

SHPStruct * FSAShape = nullptr;             // 0xB0FB48
SHPStruct * FSSShape = nullptr;             // 0xB0FB10
SHPStruct * ScreenAnimShape = nullptr;      // 0xB0FB30
SHPStruct * WaitCycloShape = nullptr;       // 0xB0FAD0
ConvertClass * FSAConvert = nullptr;        // 0xB0FCB4
ConvertClass * FSSConvert = nullptr;        // 0xB0FCBC
ConvertClass * ScreenAnimConvert = nullptr; // 0xB0FBA8
ConvertClass * WaitCycloConvert = nullptr;  // 0xB0FC78

char const * WarningAnimShapeName = "SDWRNANM.SHP"; // 0x833674 -> 0x833688

// gamemd 0x72DAC0 OwnerDraw::GetFSAConvert() (?)
ConvertClass * GetFSAConvert()
{
	return FSAConvert;
}

// gamemd 0x72DAD0 OwnerDraw::GetFSSConvert() (?)
ConvertClass * GetFSSConvert()
{
	return FSSConvert;
}

// gamemd 0x72D450 OwnerDraw::GetScreenAnimConvert() (?)
ConvertClass * GetScreenAnimConvert()
{
	return ScreenAnimConvert;
}

// gamemd 0x72CC80 OwnerDraw::GetWaitCycloConvert() (?)
ConvertClass * GetWaitCycloConvert()
{
	return WaitCycloConvert;
}

namespace {

// A shape freed when its loader allocated it (0x69E500, 0x7C8B3D), the
// flag cleared then; the pointer cleared either way.
void Free_Shape(SHPStruct *& shape, bool & allocated)
{
	if (allocated) {
		if (shape != nullptr) {
			shape->~SHPStruct();
			::operator delete(shape);
		}
		allocated = false;
	}
	shape = nullptr;
}

// A palette freed (0x7C8B3D) and cleared.
void Free_Palette(BytePalette *& palette)
{
	if (palette != nullptr) {
		::operator delete(palette);
		palette = nullptr;
	}
}

// A convert deleted through slot 0 and cleared.
void Delete_Convert(ConvertClass *& convert)
{
	if (convert != nullptr) {
		delete convert;
		convert = nullptr;
	}
}

// The loaders and unloaders of the screens' art, the same code in each
// (inline there; the globals differ).
void Load_Screen_Art(ScreenArt & art, char const * shapeName, char const * paletteName)
{
	if (art.Loaded) {
		return;
	}
	if (Drawing::RenderWidth == 800) { // 0x8A00A4
		art.Shape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(shapeName, art.ShapeAllocated)); // 0x4A38D0
	}
	ConvertClass::CreateFromFile(paletteName, art.Palette, art.Convert); // 0x72ADE0
	art.Loaded = true;
}

void Unload_Screen_Art(ScreenArt & art)
{
	if (art.Loaded) {
		Free_Shape(art.Shape, art.ShapeAllocated);
		Free_Palette(art.Palette);
		Delete_Convert(art.Convert);
	}
	art.Loaded = false;
}

} // namespace

ScreenArt AutoLoginQueryArt{}; // Shape 0xB0FA98, ShapeAllocated 0xB0FD44, Loaded 0xB0FD45, Palette 0xB0FD48, Convert 0xB0FD4C
ScreenArt QuickMatchArt{}; // Shape 0xB0FA9C, ShapeAllocated 0xB0FD38, Loaded 0xB0FD39, Palette 0xB0FD3C, Convert 0xB0FD40
ScreenArt BuddyListArt{}; // Shape 0xB0FA4C, ShapeAllocated 0xB0FD2C, Loaded 0xB0FD2D, Palette 0xB0FD30, Convert 0xB0FD34
ScreenArt NewNickArt{}; // Shape 0xB0FA30, ShapeAllocated 0xB0FD20, Loaded 0xB0FD21, Palette 0xB0FD24, Convert 0xB0FD28
ScreenArt RegistrationArt{}; // Shape 0xB0FA64, ShapeAllocated 0xB0FD14, Loaded 0xB0FD15, Palette 0xB0FD18, Convert 0xB0FD1C
ScreenArt LoginArt{}; // Shape 0xB0FB0C, ShapeAllocated 0xB0FD08, Loaded 0xB0FD09, Palette 0xB0FD0C, Convert 0xB0FD10
ScreenArt MultiplaySelectionArt{}; // Shape 0xB0F9E8, ShapeAllocated 0xB0FCFC, Loaded 0xB0FCFD, Palette 0xB0FD00, Convert 0xB0FD04
ScreenArt MyInformationArt{}; // Shape 0xB0FA60, ShapeAllocated 0xB0FCF0, Loaded 0xB0FCF1, Palette 0xB0FCF4, Convert 0xB0FCF8
ScreenArt CustomMatchLobbyArt{}; // Shape 0xB0FAAC, ShapeAllocated 0xB0FCE4, Loaded 0xB0FCE5, Palette 0xB0FCE8, Convert 0xB0FCEC
ScreenArt CoopGameSetupArt{}; // Shape 0xB0FA18, ShapeAllocated 0xB0FCD8, Loaded 0xB0FCD9, Palette 0xB0FCDC, Convert 0xB0FCE0
ScreenArt CustomizeBattleArt{}; // Shape 0xB0FAB8, ShapeAllocated 0xB0FCCD, Loaded 0xB0FCCE, Palette 0xB0FCD0, Convert 0xB0FCD4

// gamemd 0x72BCA0 OwnerDraw::LoadAutoLoginQueryArt() (?)
void LoadAutoLoginQueryArt()
{
	Load_Screen_Art(AutoLoginQueryArt, "AutoLoginQuery.shp", "AutoLoginQuery.PAL"); // 0x844DB4, 0x844DB8
}

// gamemd 0x72BCF0 OwnerDraw::UnloadAutoLoginQueryArt() (?)
void UnloadAutoLoginQueryArt()
{
	Unload_Screen_Art(AutoLoginQueryArt);
}

// gamemd 0x72BD90 OwnerDraw::GetAutoLoginQueryConvert() (?)
ConvertClass * GetAutoLoginQueryConvert()
{
	return AutoLoginQueryArt.Convert;
}

// gamemd 0x72BE80 OwnerDraw::LoadQuickMatchArt() (?)
void LoadQuickMatchArt()
{
	Load_Screen_Art(QuickMatchArt, "quickmatch.shp", "quickmatch.PAL"); // 0x844DAC, 0x844DB0
}

// gamemd 0x72BED0 OwnerDraw::UnloadQuickMatchArt() (?)
void UnloadQuickMatchArt()
{
	Unload_Screen_Art(QuickMatchArt);
}

// gamemd 0x72BF70 OwnerDraw::GetQuickMatchConvert() (?)
ConvertClass * GetQuickMatchConvert()
{
	return QuickMatchArt.Convert;
}

// gamemd 0x72C060 OwnerDraw::LoadBuddyListArt() (?)
void LoadBuddyListArt()
{
	Load_Screen_Art(BuddyListArt, "BuddyList.shp", "BuddyList.PAL"); // 0x844DA4, 0x844DA8
}

// gamemd 0x72C0B0 OwnerDraw::UnloadBuddyListArt() (?)
void UnloadBuddyListArt()
{
	Unload_Screen_Art(BuddyListArt);
}

// gamemd 0x72C150 OwnerDraw::GetBuddyListConvert() (?)
ConvertClass * GetBuddyListConvert()
{
	return BuddyListArt.Convert;
}

// gamemd 0x72C240 OwnerDraw::LoadNewNickArt() (?)
void LoadNewNickArt()
{
	Load_Screen_Art(NewNickArt, "NewNick2.shp", "NewNick2.PAL"); // 0x844D9C, 0x844DA0
}

// gamemd 0x72C290 OwnerDraw::UnloadNewNickArt() (?)
void UnloadNewNickArt()
{
	Unload_Screen_Art(NewNickArt);
}

// gamemd 0x72C330 OwnerDraw::GetNewNickConvert() (?)
ConvertClass * GetNewNickConvert()
{
	return NewNickArt.Convert;
}

// gamemd 0x72C420 OwnerDraw::LoadRegistrationArt() (?)
void LoadRegistrationArt()
{
	Load_Screen_Art(RegistrationArt, "RegistrationScreen.shp", "RegistrationScreen.PAL"); // 0x844D94, 0x844D98
}

// gamemd 0x72C470 OwnerDraw::UnloadRegistrationArt() (?)
void UnloadRegistrationArt()
{
	Unload_Screen_Art(RegistrationArt);
}

// gamemd 0x72C510 OwnerDraw::GetRegistrationConvert() (?)
ConvertClass * GetRegistrationConvert()
{
	return RegistrationArt.Convert;
}

// gamemd 0x72C600 OwnerDraw::LoadLoginArt() (?)
void LoadLoginArt()
{
	Load_Screen_Art(LoginArt, "LoginScreen.shp", "LoginScreen.PAL"); // 0x844D8C, 0x844D90
}

// gamemd 0x72C650 OwnerDraw::UnloadLoginArt() (?)
void UnloadLoginArt()
{
	Unload_Screen_Art(LoginArt);
}

// gamemd 0x72C6F0 OwnerDraw::GetLoginConvert() (?)
ConvertClass * GetLoginConvert()
{
	return LoginArt.Convert;
}

// gamemd 0x72C7E0 OwnerDraw::LoadMultiplaySelectionArt() (?)
void LoadMultiplaySelectionArt()
{
	Load_Screen_Art(MultiplaySelectionArt, "MultiplaySelection.shp", "MultiplaySelection.PAL"); // 0x844D84, 0x844D88
}

// gamemd 0x72C830 OwnerDraw::UnloadMultiplaySelectionArt() (?)
void UnloadMultiplaySelectionArt()
{
	Unload_Screen_Art(MultiplaySelectionArt);
}

// gamemd 0x72C8D0 OwnerDraw::GetMultiplaySelectionConvert() (?)
ConvertClass * GetMultiplaySelectionConvert()
{
	return MultiplaySelectionArt.Convert;
}

// gamemd 0x72C9C0 OwnerDraw::LoadMyInformationArt() (?)
void LoadMyInformationArt()
{
	Load_Screen_Art(MyInformationArt, "MnScrnLMyInformation.shp", "MnScrnLMyInformation.PAL"); // 0x844D7C, 0x844D80
}

// gamemd 0x72CA10 OwnerDraw::UnloadMyInformationArt() (?)
void UnloadMyInformationArt()
{
	Unload_Screen_Art(MyInformationArt);
}

// gamemd 0x72CAB0 OwnerDraw::GetMyInformationConvert() (?)
ConvertClass * GetMyInformationConvert()
{
	return MyInformationArt.Convert;
}

// gamemd 0x72CD60 OwnerDraw::LoadCustomMatchLobbyArt() (?)
void LoadCustomMatchLobbyArt()
{
	Load_Screen_Art(CustomMatchLobbyArt, "MnScrnLCustomMatchLobby.shp", "MnScrnLCustomMatchLobby.pal"); // 0x844D74, 0x844D78
}

// gamemd 0x72CDB0 OwnerDraw::UnloadCustomMatchLobbyArt() (?)
void UnloadCustomMatchLobbyArt()
{
	Unload_Screen_Art(CustomMatchLobbyArt);
}

// gamemd 0x72CE50 OwnerDraw::GetCustomMatchLobbyConvert() (?)
ConvertClass * GetCustomMatchLobbyConvert()
{
	return CustomMatchLobbyArt.Convert;
}

// gamemd 0x72CF40 OwnerDraw::LoadCoopGameSetupArt() (?)
void LoadCoopGameSetupArt()
{
	Load_Screen_Art(CoopGameSetupArt, "MnScrnLCoopGameSetup.shp", "MnScrnLCoopGameSetup.PAL"); // 0x844D6C, 0x844D70
}

// gamemd 0x72CF90 OwnerDraw::UnloadCoopGameSetupArt() (?)
void UnloadCoopGameSetupArt()
{
	Unload_Screen_Art(CoopGameSetupArt);
}

// gamemd 0x72D030 OwnerDraw::GetCoopGameSetupConvert() (?)
ConvertClass * GetCoopGameSetupConvert()
{
	return CoopGameSetupArt.Convert;
}

// gamemd 0x72D120 OwnerDraw::LoadCustomizeBattleArt() (?)
void LoadCustomizeBattleArt()
{
	Load_Screen_Art(CustomizeBattleArt, "MnScrnLCustomizeBattle.shp", "MnScrnLCustomizeBattle.PAL"); // 0x844D64, 0x844D68
}

// gamemd 0x72D170 OwnerDraw::UnloadCustomizeBattleArt() (?)
void UnloadCustomizeBattleArt()
{
	Unload_Screen_Art(CustomizeBattleArt);
}

// gamemd 0x72D210 OwnerDraw::GetCustomizeBattleConvert() (?)
ConvertClass * GetCustomizeBattleConvert()
{
	return CustomizeBattleArt.Convert;
}

ScreenArt WOLOptionsArt{};      // Shape 0xB0FB2C, ShapeAllocated 0xB0FD50, Loaded 0xB0FD51, Palette 0xB0FD54, Convert 0xB0FD58
ScreenArt WOLSoundOptionsArt{}; // Shape 0xB0FB54, ShapeAllocated 0xB0FD5C, Loaded 0xB0FD5D, Palette 0xB0FD60, Convert 0xB0FD64

// The function at 0x72BAC0 is not in the ledger's function list; it is
// converted here (the same code as the screens' loaders above) without a
// marker.
void LoadWOLOptionsArt()
{
	Load_Screen_Art(WOLOptionsArt, "WOLOptions.shp", "WOLOptions.PAL"); // 0x844DBC, 0x844DC0
}

// The function at 0x72BB10 is not in the ledger's function list; it is
// converted here (the same code as the screens' unloaders above) without
// a marker.
void UnloadWOLOptionsArt()
{
	Unload_Screen_Art(WOLOptionsArt);
}

// gamemd 0x72BBB0 OwnerDraw::GetWOLOptionsConvert() (?)
ConvertClass * GetWOLOptionsConvert()
{
	return WOLOptionsArt.Convert;
}

// The function at 0x72B8E0 is not in the ledger's function list; it is
// converted here (the same code as the screens' loaders above) without a
// marker.
void LoadWOLSoundOptionsArt()
{
	Load_Screen_Art(WOLSoundOptionsArt, "WOLSoundOptions.shp", "WOLSoundOptions.PAL"); // 0x844DC4, 0x844DC8
}

// The function at 0x72B930 is not in the ledger's function list; it is
// converted here (the same code as the screens' unloaders above) without
// a marker.
void UnloadWOLSoundOptionsArt()
{
	Unload_Screen_Art(WOLSoundOptionsArt);
}

// gamemd 0x72B9D0 OwnerDraw::GetWOLSoundOptionsConvert() (?)
ConvertClass * GetWOLSoundOptionsConvert()
{
	return WOLSoundOptionsArt.Convert;
}

// ---- the dialogs' art ----------------------------------------------------------

SHPStruct * DialogBackgroundShapes[4] = {}; // 0xB0FC80
SHPStruct * MainButtonShape = nullptr;      // 0xB0FACC
bool DialogShapeAllocated[5] = {};          // 0xB0FC90
BytePalette * DialogPalette = nullptr;      // 0xB0FB64
ConvertClass * DialogConvert = nullptr;     // 0xB0FB68
BytePalette * DialogYPalette = nullptr;     // 0xB0FB6C
ConvertClass * DialogYConvert = nullptr;    // 0xB0FB70
BytePalette * DialogNPalette = nullptr;     // 0xB0FB5C
ConvertClass * DialogNConvert = nullptr;    // 0xB0FB60
BytePalette * MainButtonPalette = nullptr;  // 0xB0FB74

// gamemd 0x72B010 OwnerDraw::GetDialogYConvert() (?)
ConvertClass * GetDialogYConvert()
{
	return DialogYConvert;
}

// gamemd 0x72B030 OwnerDraw::GetDialogNConvert() (?)
ConvertClass * GetDialogNConvert()
{
	return DialogNConvert;
}

// The function at 0x72B060 is not in the ledger's function list; it is
// converted here without a marker. The names are the pointers at
// 0x844C44..0x844C54.
void LoadDialogShapes()
{
	char const * const names[4] = {"PUDLGBGN.SHP", "PUDLGBGA.SHP", "PUDLGBGS.SHP", "PUDLGBGY.SHP"};
	for (int i = 0; i < 4; ++i) {
		DialogBackgroundShapes[i] = static_cast<SHPStruct *>(
			FileSystem::LoadWholeFileEx(names[i], DialogShapeAllocated[i])); // 0x4A38D0
	}
	MainButtonShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("MNBTTN.SHP", DialogShapeAllocated[4]));
}

// The function at 0x72B0D0 is not in the ledger's function list; it is
// converted here without a marker. The names are the pointers at
// 0x844BA4, 0x844BA0, 0x844B9C and 0x844BA8.
void LoadDialogPalettes()
{
	ConvertClass::CreateFromFile("DIALOG.PAL", DialogPalette, DialogConvert); // 0x72ADE0
	ConvertClass::CreateFromFile("DIALOGY.PAL", DialogYPalette, DialogYConvert);
	ConvertClass::CreateFromFile("DIALOGN.PAL", DialogNPalette, DialogNConvert);
	ConvertClass::CreateFromFile("MAINBTTN.PAL", MainButtonPalette, CloseButtonConvert);
}

// gamemd 0x72AFE0 OwnerDraw::GetDialogPalette() (?)
BytePalette * GetDialogPalette()
{
	return DialogPalette;
}

// gamemd 0x72B000 OwnerDraw::GetDialogYPalette() (?)
BytePalette * GetDialogYPalette()
{
	return DialogYPalette;
}

// gamemd 0x72B020 OwnerDraw::GetDialogNPalette() (?)
BytePalette * GetDialogNPalette()
{
	return DialogNPalette;
}

// gamemd 0x72AF10 OwnerDraw::LoadDialogArt() (?)
void LoadDialogArt()
{
	LoadDialogShapes();   // 0x72B060's steps, in line
	LoadDialogPalettes(); // 0x72B0D0's steps, in line
}

// gamemd 0x72AFD0 OwnerDraw::ReleaseDialogArt() (?)
void ReleaseDialogArt()
{
	ReleaseDialogShapes();   // 0x72B130
	ReleaseDialogPalettes(); // 0x72B230, a jump
}

// gamemd 0x72B130 OwnerDraw::ReleaseDialogShapes() (?)
void ReleaseDialogShapes()
{
	for (int i = 0; i < 4; ++i) {
		Free_Shape(DialogBackgroundShapes[i], DialogShapeAllocated[i]);
	}
	Free_Shape(MainButtonShape, DialogShapeAllocated[4]);
}

// The converts are deleted through slot 0 with 3 (ConvertClass's scalar
// deleting destructor frees on bit 0; the array bit is not read).
// gamemd 0x72B230 OwnerDraw::ReleaseDialogPalettes() (?)
void ReleaseDialogPalettes()
{
	Free_Palette(DialogYPalette);
	Delete_Convert(DialogYConvert);
	Free_Palette(DialogPalette);
	Delete_Convert(DialogConvert);
	Free_Palette(DialogNPalette);
	Delete_Convert(DialogNConvert);
	Free_Palette(MainButtonPalette);
	Delete_Convert(CloseButtonConvert);
}

// gamemd 0x72AC40 OwnerDraw::ReleaseAllArt() (?)
void ReleaseAllArt()
{
	ReleaseDialogShapes();   // 0x72B130
	ReleaseDialogPalettes(); // 0x72B230
	// UnloadFrame (0x72DEF0) inlined: the same steps, the eight
	// rectangles freed in their order.
	UnloadFrame();
	FreeSideShapes();   // 0x730100
	FreeSidePalettes(); // 0x730400
	FreeSideRects();    // 0x730530
	TabClass::unknown_B0FC0C = false; // 0xB0FC0C
}

// gamemd 0x72AA40 OwnerDraw::LoadAllArt() (?)
void LoadAllArt()
{
	// The dialogs' shapes and palettes (0x72B060 and 0x72B0D0, inline
	// here: the same names, flags and globals).
	LoadDialogArt(); // inlined: 0x72AF10
	// The frame unless loaded: LoadFrame's steps (0x72DDB0) inline, the
	// same files in the same order.
	if (!FrameLoaded) { // 0xB0FBE0
		MixFileClass::LoadNeutral(); // 0x534E50; the answer is not looked at
		LoadFrameShapes();           // the ten shapes (0x844CD4..0x844CF8), as 0x72EB50 does
		ConvertClass::CreateFromFile("SHELL.PAL", ShellPalette, ShellConvert); // 0x72ADE0; 0x844BE4
		ConvertClass::CreateFromFile("SHELL2.PAL", Shell2Palette, Shell2Convert);               // 0x844BE8
		ConvertClass::CreateFromFile("SDBTNANM.PAL", SmallButtonAnimPalette, SmallButtonAnimConvert); // 0x844BEC
		// The layout reads the shapes' sizes unchecked, as LoadFrame's.
		LayoutFrame(Drawing::RenderWidth, Drawing::RenderHeight); // 0x72EC70; 0x8A00A4, 0x8A00A8
		FrameLoaded = true;
	}
}

// ---- the shell screens' FS art (0x72D9A0) ---------------------------------------

SHPStruct * FSSShapeCopy = nullptr;           // 0xB0F9F8
bool FSShapeAllocated[5] = {};                // 0xB0FCC8 (+1 is not used)
BytePalette * FSScreenPalette = nullptr;      // 0xB0FBBC
ConvertClass * FSScreenConvert = nullptr;     // 0xB0FBC0
BytePalette * FSAPalette = nullptr;           // 0xB0FCB0
BytePalette * FSSPalette = nullptr;           // 0xB0FCB8
BytePalette * FSBackgroundPalette = nullptr;  // 0xB0FCC0

// gamemd 0x72D9A0 OwnerDraw::LoadFSArt() (?)
void LoadFSArt()
{
	// The names are the pointers at 0x844CB8, 0x844CC4, 0x844CC8 and
	// 0x844CD0 on a screen 640 wide (RenderWidth), else 0x844D4C,
	// 0x844D54, 0x844CCC and 0x844D5C. Quirk kept: the third shape is the
	// second's file again (FSSSM or FSSLG.SHP, loaded twice). The flags
	// are 0xB0FCC8, 0xB0FCCA, 0xB0FCCB and 0xB0FCCC (0xB0FCC9 is skipped).
	bool const small = Drawing::RenderWidth == 0x280; // 0x8A00A4
	FSAShape = static_cast<SHPStruct *>(
		FileSystem::LoadWholeFileEx(small ? "FSASM.SHP" : "FSALG.SHP", FSShapeAllocated[0])); // 0x4A38D0
	FSSShape = static_cast<SHPStruct *>(
		FileSystem::LoadWholeFileEx(small ? "FSSSM.SHP" : "FSSLG.SHP", FSShapeAllocated[2]));
	FSSShapeCopy = static_cast<SHPStruct *>(
		FileSystem::LoadWholeFileEx(small ? "FSSSM.SHP" : "FSSLG.SHP", FSShapeAllocated[3]));
	FSBackgroundShape = static_cast<SHPStruct *>(
		FileSystem::LoadWholeFileEx(small ? "FSBKGDSM.SHP" : "FSBKGDLG.SHP", FSShapeAllocated[4]));
	// The palettes whatever the size: 0x844BE0, 0x844D50, 0x844D58,
	// 0x844D60.
	ConvertClass::CreateFromFile("FSSCRN.PAL", FSScreenPalette, FSScreenConvert); // 0x72ADE0
	ConvertClass::CreateFromFile("FSALG.PAL", FSAPalette, FSAConvert);
	ConvertClass::CreateFromFile("FSSLG.PAL", FSSPalette, FSSConvert);
	ConvertClass::CreateFromFile("FSBKGDLG.PAL", FSBackgroundPalette, FSBackgroundConvert);
}

// gamemd 0x72DC20 OwnerDraw::FreeFSShapes() (?)
void FreeFSShapes()
{
	Free_Shape(FSAShape, FSShapeAllocated[0]);
	Free_Shape(FSSShape, FSShapeAllocated[2]);
	Free_Shape(FSSShapeCopy, FSShapeAllocated[3]);
	Free_Shape(FSBackgroundShape, FSShapeAllocated[4]);
}

// The converts are deleted through slot 0 with 1.
// gamemd 0x72DCF0 OwnerDraw::FreeFSPalettes() (?)
void FreeFSPalettes()
{
	Free_Palette(FSAPalette);
	Delete_Convert(FSAConvert);
	Free_Palette(FSSPalette);
	Delete_Convert(FSSConvert);
	Free_Palette(FSBackgroundPalette);
	Delete_Convert(FSBackgroundConvert);
	Free_Palette(FSScreenPalette);
	Delete_Convert(FSScreenConvert);
}

// gamemd 0x72DAA0 OwnerDraw::UnloadFSArt() (?)
void UnloadFSArt()
{
	FreeFSShapes();   // 0x72DC20
	FreeFSPalettes(); // 0x72DCF0 (a jump)
}

// ---- the loading screen's palettes -------------------------------------------

BytePalette * LoadScreenPalette = nullptr;        // 0xB0FB7C
ConvertClass * LoadScreenConvert = nullptr;       // 0xB0FB80
BytePalette * LoadScreenSidePalette = nullptr;    // 0xB0FB84
ConvertClass * LoadScreenSideConvert = nullptr;   // 0xB0FB88
BytePalette * SplashBarPalette = nullptr;         // 0xB0FB8C
ConvertClass * SplashBarConvert = nullptr;        // 0xB0FB90
BytePalette * LoadScreenPlayerPalette = nullptr;  // 0xB0FB94
ConvertClass * LoadScreenPlayerConvert = nullptr; // 0xB0FB98
BytePalette * LoadScreenCustomPalette = nullptr;  // 0xB0FB9C
ConvertClass * LoadScreenCustomConvert = nullptr; // 0xB0FBA0

// gamemd 0x72B2F0 OwnerDraw::TitleBarShapeName(int, int, int) (?)
char const * TitleBarShapeName(int width, int, int)
{
	return width == 640 ? "TTLBR640.SHP" : "TTLBR800.SHP"; // 0x844C34, 0x844C38
}

// gamemd 0x72B310 OwnerDraw::SplashBarShapeName(int, int, int) (?)
char const * SplashBarShapeName(int width, int, int)
{
	return width == 640 ? "SPLDBRS.SHP" : "SPLDBRL.SHP"; // 0x844C3C, 0x844C40
}

// gamemd 0x72B340 OwnerDraw::GetLoadScreenConvert() (?)
ConvertClass * GetLoadScreenConvert()
{
	return LoadScreenConvert;
}

// gamemd 0x72B360 OwnerDraw::GetLoadScreenSideConvert() (?)
ConvertClass * GetLoadScreenSideConvert()
{
	return LoadScreenSideConvert;
}

// gamemd 0x72B380 OwnerDraw::GetSplashBarConvert() (?)
ConvertClass * GetSplashBarConvert()
{
	return SplashBarConvert;
}

// gamemd 0x72B390 OwnerDraw::ReloadLoadScreenSidePalette(char const *) (?)
void ReloadLoadScreenSidePalette(char const * fileName)
{
	Delete_Convert(LoadScreenSideConvert);
	Free_Palette(LoadScreenSidePalette);
	ConvertClass::CreateFromFile(fileName, LoadScreenSidePalette, LoadScreenSideConvert); // 0x72ADE0
}

// Quirk kept: every side but 0 reads LDSCRNS.PAL (two pointers, 0x844BB4
// and 0x844BB8, to the same name).
// gamemd 0x72B3E0 OwnerDraw::LoadLoadScreenPalettes(int) (?)
void LoadLoadScreenPalettes(int side)
{
	if (LoadScreenConvert == nullptr) {
		ConvertClass::CreateFromFile("LDSCRN.PAL", LoadScreenPalette, LoadScreenConvert); // 0x844BAC
	}
	if (LoadScreenSideConvert == nullptr) {
		char const * const name = side == 0 ? "LDSCRNA.PAL" : "LDSCRNS.PAL"; // 0x844BB0, 0x844BB4 / 0x844BB8
		ConvertClass::CreateFromFile(name, LoadScreenSidePalette, LoadScreenSideConvert);
	}
	if (SplashBarConvert == nullptr) {
		ConvertClass::CreateFromFile("SPLDBR.PAL", SplashBarPalette, SplashBarConvert); // 0x844BBC
	}
}

// gamemd 0x72B460 OwnerDraw::ReleaseLoadScreenPalettes() (?)
void ReleaseLoadScreenPalettes()
{
	Free_Palette(LoadScreenPalette);
	Delete_Convert(LoadScreenConvert);
	Free_Palette(LoadScreenSidePalette);
	Delete_Convert(LoadScreenSideConvert);
	Free_Palette(SplashBarPalette);
	Delete_Convert(SplashBarConvert);
}

// gamemd 0x72B500 OwnerDraw::GetLoadScreenPlayerConvert() (?)
ConvertClass * GetLoadScreenPlayerConvert()
{
	return LoadScreenPlayerConvert;
}

// gamemd 0x72B520 OwnerDraw::GetLoadScreenCustomConvert() (?)
ConvertClass * GetLoadScreenCustomConvert()
{
	return LoadScreenCustomConvert;
}

// gamemd 0x72B820 OwnerDraw::ReloadLoadScreenCustomPalette(char const *) (?)
void ReloadLoadScreenCustomPalette(char const * fileName)
{
	Delete_Convert(LoadScreenCustomConvert);
	Free_Palette(LoadScreenCustomPalette);
	ConvertClass::CreateFromFile(fileName, LoadScreenCustomPalette, LoadScreenCustomConvert); // 0x72ADE0
}

// gamemd 0x72B870 OwnerDraw::ReleaseLoadScreenPlayerPalettes() (?)
void ReleaseLoadScreenPlayerPalettes()
{
	Delete_Convert(LoadScreenCustomConvert);
	Free_Palette(LoadScreenCustomPalette);
	Free_Palette(LoadScreenPlayerPalette);
	Delete_Convert(LoadScreenPlayerConvert);
}

int LoadScreenPlayerPaletteKind = 0; // 0xB0FD68

// gamemd 0x72B530 OwnerDraw::LoadLoadScreenPlayerPalette(int) (?)
void LoadLoadScreenPlayerPalette(int country)
{
	int const kind = LoadScreenPlayerPaletteKind;
	bool const observer = Game::ObserverMode != 0; // 0xAC10C8
	if ((kind == 1 && observer) || (kind == 2 && !observer)) {
		// ReleaseLoadScreenPlayerPalettes' body, inline (twice).
		ReleaseLoadScreenPlayerPalettes();
		LoadScreenPlayerPaletteKind = 0;
	} else if (LoadScreenPlayerConvert == nullptr) { // 0xB0FB98
		LoadScreenPlayerPaletteKind = 0;
	} else if (kind != 0) {
		return;
	}
	if (observer) {
		ConvertClass::CreateFromFile("MPLSOBS.PAL", LoadScreenPlayerPalette, LoadScreenPlayerConvert); // 0x844BC4; 0x72ADE0
		LoadScreenPlayerPaletteKind = 2;
		return;
	}
	// The names by country (pointers at 0x844C0C to 0x844C30, read in
	// this order by the comparisons).
	static char const * const names[10] = {
		"MPLSU.PAL",  // 0x844C0C
		"MPLSK.PAL",  // 0x844C1C
		"MPLSF.PAL",  // 0x844C10
		"MPLSG.PAL",  // 0x844C14
		"MPLSUK.PAL", // 0x844C28
		"MPLSL.PAL",  // 0x844C20
		"MPLSI.PAL",  // 0x844C18
		"MPLSC.PAL",  // 0x844C2C
		"MPLSR.PAL",  // 0x844C24
		"MPYLS.PAL",  // 0x844C30
	};
	if (country >= 0 && country < 10) {
		ConvertClass::CreateFromFile(names[country], LoadScreenPlayerPalette, LoadScreenPlayerConvert);
	}
	LoadScreenPlayerPaletteKind = 1;
}

bool ScreenBackgroundAllocated = false; // 0xB0FC70
bool ScreenTopAllocated = false;        // 0xB0FC71
bool ScreenAnimAllocated = false;       // 0xB0FC72
bool MPScreenAllocated = false;         // 0xB0FC7D
BytePalette * ScorePalette = nullptr;    // 0xB0FBA4
BytePalette * EndScorePalette = nullptr; // 0xB0FBB0
bool ScoreArtLoaded = false;            // 0xB0FBAC
bool EndScoreArtLoaded = false;         // 0xB0FBB8

// gamemd 0x72D460 OwnerDraw::LoadScoreShapes(int) (?)
void LoadScoreShapes(int side)
{
	// The name table at 0x844C58: per side the small and the medium name
	// of each shape. The third side's small names are the Soviet ones (the
	// same strings, 0x84528C, 0x845270, 0x845258).
	static char const * const names[3][3][2] = {
		{{"ASCRBKSM.SHP", "ASCRBKMD.SHP"}, {"ASCRTSM.SHP", "ASCRTMD.SHP"}, {"ASCRASM.SHP", "ASCRAMD.SHP"}},
		{{"SSCRBKSM.SHP", "SSCRBKMD.SHP"}, {"SSCRTSM.SHP", "SSCRTMD.SHP"}, {"SSCRASM.SHP", "SSCRAMD.SHP"}},
		{{"SSCRBKSM.SHP", "SYCRBKMD.SHP"}, {"SSCRTSM.SHP", "SYCRTMD.SHP"}, {"SSCRASM.SHP", "SYCRAMD.SHP"}},
	};
	int const row = side == 0 ? 0 : side == 1 ? 1 : 2;
	int const size = Drawing::RenderWidth == 640 ? 0 : 1; // 0x8A00A4
	ScreenBackgroundShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(names[row][0][size],
		ScreenBackgroundAllocated)); // 0x4A38D0; 0xB0FB34
	ScreenTopShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(names[row][1][size],
		ScreenTopAllocated)); // 0xB0FB00
	ScreenAnimShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(names[row][2][size],
		ScreenAnimAllocated)); // 0xB0FB30
}

// gamemd 0x72D830 OwnerDraw::LoadEndScoreShape(int) (?)
void LoadEndScoreShape(int side)
{
	// 0x844CA0: per side the small and the large name; the third side's
	// small name is the Soviet one (0x8451F4).
	static char const * const names[3][2] = {
		{"MPASCRNS.SHP", "MPASCRNL.SHP"},
		{"MPSSCRNS.SHP", "MPSSCRNL.SHP"},
		{"MPSSCRNS.SHP", "MPYSCRNL.SHP"},
	};
	int const row = side == 0 ? 0 : side == 1 ? 1 : 2;
	int const size = Drawing::RenderWidth == 640 ? 0 : 1; // 0x8A00A4
	MPScreenShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(names[row][size],
		MPScreenAllocated)); // 0x4A38D0; 0xB0FB1C
}

// gamemd 0x72D300 OwnerDraw::LoadScoreArt(int) (?)
void LoadScoreArt(int side)
{
	if (ScoreArtLoaded) { // 0xB0FBAC
		return;
	}
	LoadScoreShapes(side); // 0x72D460
	// 0x844BC8: ASCORE.PAL, SSCORE.PAL, YSCORE.PAL.
	char const * const name = side == 0 ? "ASCORE.PAL" : side == 1 ? "SSCORE.PAL" : "YSCORE.PAL";
	ConvertClass::CreateFromFile(name, ScorePalette, ScreenAnimConvert); // 0x72ADE0; 0xB0FBA4, 0xB0FBA8
	ScoreArtLoaded = true;
}

// gamemd 0x72D350 OwnerDraw::UnloadScoreArt() (?)
void UnloadScoreArt()
{
	if (!ScoreArtLoaded) {
		return;
	}
	ScoreArtLoaded = false;
	Free_Shape(ScreenBackgroundShape, ScreenBackgroundAllocated); // 0x69E500, 0x7C8B3D
	Free_Shape(ScreenTopShape, ScreenTopAllocated);
	Free_Shape(ScreenAnimShape, ScreenAnimAllocated);
	Free_Palette(ScorePalette);
	Delete_Convert(ScreenAnimConvert); // slot 0 with 1
}

// gamemd 0x72D730 OwnerDraw::LoadEndScoreArt(int) (?)
void LoadEndScoreArt(int side)
{
	if (EndScoreArtLoaded) { // 0xB0FBB8
		return;
	}
	LoadEndScoreShape(side); // 0x72D830
	// 0x844BD4: MPASCRN.PAL, MPSSCRN.PAL, MPYSCRN.PAL.
	char const * const name = side == 0 ? "MPASCRN.PAL" : side == 1 ? "MPSSCRN.PAL" : "MPYSCRN.PAL";
	ConvertClass::CreateFromFile(name, EndScorePalette, MPScreenConvert); // 0x72ADE0; 0xB0FBB0, 0xB0FBB4
	EndScoreArtLoaded = true;
}

// gamemd 0x72D780 OwnerDraw::UnloadEndScoreArt() (?)
void UnloadEndScoreArt()
{
	if (!EndScoreArtLoaded) {
		return;
	}
	EndScoreArtLoaded = false;
	Free_Shape(MPScreenShape, MPScreenAllocated); // 0x69E500, 0x7C8B3D
	Free_Palette(EndScorePalette);
	Delete_Convert(MPScreenConvert);
}

// gamemd 0x72A9C0 OwnerDraw::CopyPoint(Point2D*, Point2D const*) (?)
Point2D * CopyPoint(Point2D * to, Point2D const * from)
{
	*to = *from;
	return to;
}

// gamemd 0x72A9D0 OwnerDraw::AssignPoint(Point2D*, Point2D const*) (?)
void AssignPoint(Point2D * to, Point2D const * from)
{
	*to = *from;
}

// gamemd 0x72A9E0 OwnerDraw::InsetRect(RectangleStruct*, int) (?)
void InsetRect(RectangleStruct * rect, int amount)
{
	rect->X += amount;
	rect->Y += amount;
	rect->Width -= amount * 2;
	rect->Height -= amount * 2;
}

} // namespace OwnerDraw
