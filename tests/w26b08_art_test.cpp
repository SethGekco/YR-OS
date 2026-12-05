// Wave 26, batch 08: the shell art's accessors and pieces beside their
// loaders (OwnerDraw, src/ui/ownerdrawart.cpp, ownerdrawframe.cpp,
// ownerdrawside.cpp) and PrintMessage's two constants. The 78 functions of
// the thirteen online screens (six each) are checked from one table; the
// rest one by one. Expected values by hand from the disassembly. The
// palette files are 768 bytes written here: byte 0 is a tag per file (the
// palette's entry 0 red is the tag times 4), the rest 0. The shape files
// are 16 bytes: Type 0, Width 7, Height 5, Frames 1; a loose file comes
// through the mix cache, so its block is not the loader's own.
// VERIFIES 0x72B040
// VERIFIES 0x72B060
// VERIFIES 0x72B0D0
// VERIFIES 0x72B330
// VERIFIES 0x72B350
// VERIFIES 0x72B370
// VERIFIES 0x72B4F0
// VERIFIES 0x72B510
// VERIFIES 0x72B8E0
// VERIFIES 0x72B930
// VERIFIES 0x72B9B0
// VERIFIES 0x72B9C0
// VERIFIES 0x72B9E0
// VERIFIES 0x72BA10
// VERIFIES 0x72BA30
// VERIFIES 0x72BA80
// VERIFIES 0x72BAC0
// VERIFIES 0x72BB10
// VERIFIES 0x72BB90
// VERIFIES 0x72BBA0
// VERIFIES 0x72BBC0
// VERIFIES 0x72BBF0
// VERIFIES 0x72BC10
// VERIFIES 0x72BC60
// VERIFIES 0x72BD70
// VERIFIES 0x72BD80
// VERIFIES 0x72BDA0
// VERIFIES 0x72BDD0
// VERIFIES 0x72BDF0
// VERIFIES 0x72BE40
// VERIFIES 0x72BF50
// VERIFIES 0x72BF60
// VERIFIES 0x72BF80
// VERIFIES 0x72BFB0
// VERIFIES 0x72BFD0
// VERIFIES 0x72C020
// VERIFIES 0x72C130
// VERIFIES 0x72C140
// VERIFIES 0x72C160
// VERIFIES 0x72C190
// VERIFIES 0x72C1B0
// VERIFIES 0x72C200
// VERIFIES 0x72C310
// VERIFIES 0x72C320
// VERIFIES 0x72C340
// VERIFIES 0x72C370
// VERIFIES 0x72C390
// VERIFIES 0x72C3E0
// VERIFIES 0x72C4F0
// VERIFIES 0x72C500
// VERIFIES 0x72C520
// VERIFIES 0x72C550
// VERIFIES 0x72C570
// VERIFIES 0x72C5C0
// VERIFIES 0x72C6D0
// VERIFIES 0x72C6E0
// VERIFIES 0x72C700
// VERIFIES 0x72C730
// VERIFIES 0x72C750
// VERIFIES 0x72C7A0
// VERIFIES 0x72C8B0
// VERIFIES 0x72C8C0
// VERIFIES 0x72C8E0
// VERIFIES 0x72C910
// VERIFIES 0x72C930
// VERIFIES 0x72C980
// VERIFIES 0x72CA90
// VERIFIES 0x72CAA0
// VERIFIES 0x72CAC0
// VERIFIES 0x72CAF0
// VERIFIES 0x72CB10
// VERIFIES 0x72CB60
// VERIFIES 0x72CBE0
// VERIFIES 0x72CC60
// VERIFIES 0x72CC70
// VERIFIES 0x72CC90
// VERIFIES 0x72CCB0
// VERIFIES 0x72CCD0
// VERIFIES 0x72CD20
// VERIFIES 0x72CE30
// VERIFIES 0x72CE40
// VERIFIES 0x72CE60
// VERIFIES 0x72CE90
// VERIFIES 0x72CEB0
// VERIFIES 0x72CF00
// VERIFIES 0x72D010
// VERIFIES 0x72D020
// VERIFIES 0x72D040
// VERIFIES 0x72D070
// VERIFIES 0x72D090
// VERIFIES 0x72D0E0
// VERIFIES 0x72D1F0
// VERIFIES 0x72D200
// VERIFIES 0x72D220
// VERIFIES 0x72D250
// VERIFIES 0x72D270
// VERIFIES 0x72D2C0
// VERIFIES 0x72D430
// VERIFIES 0x72D440
// VERIFIES 0x72D610
// VERIFIES 0x72D650
// VERIFIES 0x72D6F0
// VERIFIES 0x72D800
// VERIFIES 0x72D810
// VERIFIES 0x72D8D0
// VERIFIES 0x72D910
// VERIFIES 0x72D960
// VERIFIES 0x72DAB0
// VERIFIES 0x72DAF0
// VERIFIES 0x72DB00
// VERIFIES 0x72DBC0
// VERIFIES 0x72E270
// VERIFIES 0x72E290
// VERIFIES 0x72E2B0
// VERIFIES 0x72E990
// VERIFIES 0x72EA70
// VERIFIES 0x72EC30
// VERIFIES 0x72F1D0
// VERIFIES 0x72F270
// VERIFIES 0x72F330
// VERIFIES 0x72F4C0
// VERIFIES 0x72F4F0
// VERIFIES 0x72F500
// VERIFIES 0x72F520
// VERIFIES 0x72F530
// VERIFIES 0x730660
// VERIFIES 0x730670
// VERIFIES 0x730720
// VERIFIES 0x730740
// VERIFIES 0x730750
// VERIFIES 0x730AD0
// VERIFIES 0x730AE0
#include "w12u_shapespy.h"
#include "w18a_sideart.h"

#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "game/gameoptionsclass.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "scenario/scenarioclass.h"
#include "sidebar/sidebarclass.h"
#include "trigger/printmessage.h"
#include "ui/ownerdraw.h"
#include "wol/waitdialog.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

namespace {

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what.c_str());
		++failures;
	}
}

void Set565()
{
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
}

void WritePalette(char const * name, unsigned char tag)
{
	unsigned char data[768] = {};
	data[0] = tag;
	std::FILE * const out = std::fopen(name, "wb");
	Check(std::string("written ") + name, out != nullptr && std::fwrite(data, 1, sizeof(data), out) == sizeof(data));
	if (out != nullptr) {
		std::fclose(out);
	}
}

void WriteShape(char const * name)
{
	unsigned char data[16] = {0, 0, 7, 0, 5, 0, 1, 0};
	std::FILE * const out = std::fopen(name, "wb");
	Check(std::string("written ") + name, out != nullptr && std::fwrite(data, 1, sizeof(data), out) == sizeof(data));
	if (out != nullptr) {
		std::fclose(out);
	}
}

int Tag(BytePalette const * palette)
{
	return palette == nullptr ? -1 : palette->Entries[0].R / 4;
}

// A block of the loader's own (what LoadWholeFileEx allocates).
SHPStruct * OwnBlock()
{
	auto * const shape = static_cast<SHPStruct *>(::operator new(16));
	std::memset(static_cast<void *>(shape), 0, 16);
	return shape;
}

bool Shaped(SHPStruct const * shape)
{
	return shape != nullptr && shape->Width == 7 && shape->Height == 5 && shape->Frames == 1;
}

struct Screen
{
	char const * Name;
	OwnerDraw::ScreenArt * Art;
	bool (*IsLoaded)();
	BytePalette * (*GetPalette)();
	void (*LoadShape)();
	void (*LoadPalette)();
	void (*FreeShape)();
	void (*FreePalette)();
	char const * ShapeFile;
	char const * PaletteFile;
};

Screen const Screens[] = {
	{"WOLSoundOptions", &OwnerDraw::WOLSoundOptionsArt, &OwnerDraw::IsWOLSoundOptionsArtLoaded, &OwnerDraw::GetWOLSoundOptionsPalette, &OwnerDraw::LoadWOLSoundOptionsShape, &OwnerDraw::LoadWOLSoundOptionsPalette, &OwnerDraw::FreeWOLSoundOptionsShape, &OwnerDraw::FreeWOLSoundOptionsPalette, "WOLSoundOptions.shp", "WOLSoundOptions.PAL"},
	{"WOLOptions", &OwnerDraw::WOLOptionsArt, &OwnerDraw::IsWOLOptionsArtLoaded, &OwnerDraw::GetWOLOptionsPalette, &OwnerDraw::LoadWOLOptionsShape, &OwnerDraw::LoadWOLOptionsPalette, &OwnerDraw::FreeWOLOptionsShape, &OwnerDraw::FreeWOLOptionsPalette, "WOLOptions.shp", "WOLOptions.PAL"},
	{"AutoLoginQuery", &OwnerDraw::AutoLoginQueryArt, &OwnerDraw::IsAutoLoginQueryArtLoaded, &OwnerDraw::GetAutoLoginQueryPalette, &OwnerDraw::LoadAutoLoginQueryShape, &OwnerDraw::LoadAutoLoginQueryPalette, &OwnerDraw::FreeAutoLoginQueryShape, &OwnerDraw::FreeAutoLoginQueryPalette, "AutoLoginQuery.shp", "AutoLoginQuery.PAL"},
	{"QuickMatch", &OwnerDraw::QuickMatchArt, &OwnerDraw::IsQuickMatchArtLoaded, &OwnerDraw::GetQuickMatchPalette, &OwnerDraw::LoadQuickMatchShape, &OwnerDraw::LoadQuickMatchPalette, &OwnerDraw::FreeQuickMatchShape, &OwnerDraw::FreeQuickMatchPalette, "quickmatch.shp", "quickmatch.PAL"},
	{"BuddyList", &OwnerDraw::BuddyListArt, &OwnerDraw::IsBuddyListArtLoaded, &OwnerDraw::GetBuddyListPalette, &OwnerDraw::LoadBuddyListShape, &OwnerDraw::LoadBuddyListPalette, &OwnerDraw::FreeBuddyListShape, &OwnerDraw::FreeBuddyListPalette, "BuddyList.shp", "BuddyList.PAL"},
	{"NewNick", &OwnerDraw::NewNickArt, &OwnerDraw::IsNewNickArtLoaded, &OwnerDraw::GetNewNickPalette, &OwnerDraw::LoadNewNickShape, &OwnerDraw::LoadNewNickPalette, &OwnerDraw::FreeNewNickShape, &OwnerDraw::FreeNewNickPalette, "NewNick2.shp", "NewNick2.PAL"},
	{"Registration", &OwnerDraw::RegistrationArt, &OwnerDraw::IsRegistrationArtLoaded, &OwnerDraw::GetRegistrationPalette, &OwnerDraw::LoadRegistrationShape, &OwnerDraw::LoadRegistrationPalette, &OwnerDraw::FreeRegistrationShape, &OwnerDraw::FreeRegistrationPalette, "RegistrationScreen.shp", "RegistrationScreen.PAL"},
	{"Login", &OwnerDraw::LoginArt, &OwnerDraw::IsLoginArtLoaded, &OwnerDraw::GetLoginPalette, &OwnerDraw::LoadLoginShape, &OwnerDraw::LoadLoginPalette, &OwnerDraw::FreeLoginShape, &OwnerDraw::FreeLoginPalette, "LoginScreen.shp", "LoginScreen.PAL"},
	{"MultiplaySelection", &OwnerDraw::MultiplaySelectionArt, &OwnerDraw::IsMultiplaySelectionArtLoaded, &OwnerDraw::GetMultiplaySelectionPalette, &OwnerDraw::LoadMultiplaySelectionShape, &OwnerDraw::LoadMultiplaySelectionPalette, &OwnerDraw::FreeMultiplaySelectionShape, &OwnerDraw::FreeMultiplaySelectionPalette, "MultiplaySelection.shp", "MultiplaySelection.PAL"},
	{"MyInformation", &OwnerDraw::MyInformationArt, &OwnerDraw::IsMyInformationArtLoaded, &OwnerDraw::GetMyInformationPalette, &OwnerDraw::LoadMyInformationShape, &OwnerDraw::LoadMyInformationPalette, &OwnerDraw::FreeMyInformationShape, &OwnerDraw::FreeMyInformationPalette, "MnScrnLMyInformation.shp", "MnScrnLMyInformation.PAL"},
	{"CustomMatchLobby", &OwnerDraw::CustomMatchLobbyArt, &OwnerDraw::IsCustomMatchLobbyArtLoaded, &OwnerDraw::GetCustomMatchLobbyPalette, &OwnerDraw::LoadCustomMatchLobbyShape, &OwnerDraw::LoadCustomMatchLobbyPalette, &OwnerDraw::FreeCustomMatchLobbyShape, &OwnerDraw::FreeCustomMatchLobbyPalette, "MnScrnLCustomMatchLobby.shp", "MnScrnLCustomMatchLobby.pal"},
	{"CoopGameSetup", &OwnerDraw::CoopGameSetupArt, &OwnerDraw::IsCoopGameSetupArtLoaded, &OwnerDraw::GetCoopGameSetupPalette, &OwnerDraw::LoadCoopGameSetupShape, &OwnerDraw::LoadCoopGameSetupPalette, &OwnerDraw::FreeCoopGameSetupShape, &OwnerDraw::FreeCoopGameSetupPalette, "MnScrnLCoopGameSetup.shp", "MnScrnLCoopGameSetup.PAL"},
	{"CustomizeBattle", &OwnerDraw::CustomizeBattleArt, &OwnerDraw::IsCustomizeBattleArtLoaded, &OwnerDraw::GetCustomizeBattlePalette, &OwnerDraw::LoadCustomizeBattleShape, &OwnerDraw::LoadCustomizeBattlePalette, &OwnerDraw::FreeCustomizeBattleShape, &OwnerDraw::FreeCustomizeBattlePalette, "MnScrnLCustomizeBattle.shp", "MnScrnLCustomizeBattle.PAL"},
};

void TestScreens()
{
	int index = 0;
	for (Screen const & screen : Screens) {
		std::string const name = screen.Name;
		OwnerDraw::ScreenArt & art = *screen.Art;
		unsigned char const tag = static_cast<unsigned char>(10 + index++);

		// The getters.
		art.Loaded = true;
		Check(name + ": loaded", screen.IsLoaded());
		art.Loaded = false;
		Check(name + ": not loaded", !screen.IsLoaded());
		auto * const marker = reinterpret_cast<BytePalette *>(&art);
		art.Palette = marker;
		Check(name + ": the palette", screen.GetPalette() == marker);
		art.Palette = nullptr;
		Check(name + ": no palette", screen.GetPalette() == nullptr);

		// The shape at a render width of exactly 800 only.
		WriteShape(screen.ShapeFile);
		for (int width : {640, 1024}) {
			Drawing::RenderWidth = width;
			screen.LoadShape();
			Check(name + ": no shape at " + std::to_string(width), art.Shape == nullptr && !art.ShapeAllocated);
		}
		Drawing::RenderWidth = 800;
		screen.LoadShape();
		Check(name + ": the shape at 800", Shaped(art.Shape) && !art.ShapeAllocated && !art.Loaded);
		// The cache's block: the pointer cleared, nothing freed.
		screen.FreeShape();
		Check(name + ": shape cleared", art.Shape == nullptr && !art.ShapeAllocated);
		// A block of the loader's own: freed, the flag cleared.
		art.Shape = OwnBlock();
		art.ShapeAllocated = true;
		screen.FreeShape();
		Check(name + ": own shape freed", art.Shape == nullptr && !art.ShapeAllocated);
		// A flag without a block: cleared.
		art.ShapeAllocated = true;
		screen.FreeShape();
		Check(name + ": flag cleared", art.Shape == nullptr && !art.ShapeAllocated);

		// The palette and its convert.
		WritePalette(screen.PaletteFile, tag);
		int const converts = ConvertClass::Array.Count;
		screen.LoadPalette();
		Check(name + ": the palette read", Tag(art.Palette) == tag && art.Convert != nullptr
			&& ConvertClass::Array.Count == converts + 1 && screen.GetPalette() == art.Palette);
		Check(name + ": nothing else", art.Shape == nullptr && !art.Loaded);
		screen.FreePalette();
		Check(name + ": palette freed", art.Palette == nullptr && art.Convert == nullptr
			&& ConvertClass::Array.Count == converts);
		screen.FreePalette();
		Check(name + ": second free", art.Palette == nullptr && art.Convert == nullptr);
		std::remove(screen.PaletteFile);
		screen.LoadPalette();
		Check(name + ": no palette file", art.Palette == nullptr && art.Convert == nullptr);
		std::remove(screen.ShapeFile);
	}
}

void TestWaitCyclo()
{
	using namespace OwnerDraw;
	WriteShape("WAITCYLO.SHP");
	WritePalette("WAITCYLO.PAL", 40);
	WaitCycloLoaded = true;
	Check("wait: loaded", IsWaitCycloLoaded());
	WaitCycloLoaded = false;
	Check("wait: not loaded", !IsWaitCycloLoaded());
	// The shape whatever the render width.
	Drawing::RenderWidth = 640;
	LoadWaitCycloShape();
	Check("wait: the shape at 640", Shaped(WaitCycloShape) && !WaitCycloAllocated);
	int const converts = ConvertClass::Array.Count;
	LoadWaitCycloPalette();
	Check("wait: the palette", Tag(WaitCycloPalette) == 40 && GetWaitCycloPalette() == WaitCycloPalette
		&& WaitCycloConvert != nullptr && ConvertClass::Array.Count == converts + 1 && !WaitCycloLoaded);
	FreeWaitCycloShape();
	Check("wait: shape cleared", WaitCycloShape == nullptr && !WaitCycloAllocated);
	WaitCycloShape = OwnBlock();
	WaitCycloAllocated = true;
	FreeWaitCycloShape();
	Check("wait: own shape freed", WaitCycloShape == nullptr && !WaitCycloAllocated);
	FreeWaitCycloPalette();
	Check("wait: palette freed", WaitCycloPalette == nullptr && WaitCycloConvert == nullptr
		&& ConvertClass::Array.Count == converts);

	// The unloader: not loaded, the pointers stay; loaded, all let go.
	LoadWaitCycloPalette();
	WaitCycloShape = OwnBlock();
	WaitCycloAllocated = true;
	Unload_Wait_Cyclo();
	Check("wait unload, not loaded: kept", WaitCycloShape != nullptr && WaitCycloAllocated
		&& WaitCycloPalette != nullptr && WaitCycloConvert != nullptr && !WaitCycloLoaded);
	WaitCycloLoaded = true;
	Unload_Wait_Cyclo();
	Check("wait unload: let go", WaitCycloShape == nullptr && !WaitCycloAllocated && WaitCycloPalette == nullptr
		&& WaitCycloConvert == nullptr && !WaitCycloLoaded && ConvertClass::Array.Count == converts);
	std::remove("WAITCYLO.SHP");
	std::remove("WAITCYLO.PAL");
}

void TestScore()
{
	using namespace OwnerDraw;
	ScoreArtLoaded = true;
	EndScoreArtLoaded = false;
	Check("score: loaded", IsScoreArtLoaded() && !IsEndScoreArtLoaded());
	ScoreArtLoaded = false;
	EndScoreArtLoaded = true;
	Check("end score: loaded", !IsScoreArtLoaded() && IsEndScoreArtLoaded());
	EndScoreArtLoaded = false;

	WritePalette("ASCORE.PAL", 41);
	WritePalette("SSCORE.PAL", 42);
	WritePalette("YSCORE.PAL", 43);
	WritePalette("MPASCRN.PAL", 44);
	WritePalette("MPSSCRN.PAL", 45);
	WritePalette("MPYSCRN.PAL", 46);
	int const converts = ConvertClass::Array.Count;
	int const sides[4] = {0, 1, 2, -1};
	int const score[4] = {41, 42, 43, 43};
	int const end[4] = {44, 45, 46, 46};
	for (int i = 0; i < 4; ++i) {
		std::string const side = std::to_string(sides[i]);
		LoadScorePalette(sides[i]);
		Check("score palette, side " + side, Tag(ScorePalette) == score[i] && GetScorePalette() == ScorePalette
			&& ScreenAnimConvert != nullptr && GetScreenAnimConvert() == ScreenAnimConvert && !ScoreArtLoaded);
		FreeScorePalette();
		Check("score palette freed, side " + side, ScorePalette == nullptr && ScreenAnimConvert == nullptr
			&& ConvertClass::Array.Count == converts);
		LoadEndScorePalette(sides[i]);
		Check("end score palette, side " + side, Tag(EndScorePalette) == end[i]
			&& GetEndScorePalette() == EndScorePalette && MPScreenConvert != nullptr && !EndScoreArtLoaded);
		FreeEndScorePalette();
		Check("end score palette freed, side " + side, EndScorePalette == nullptr && MPScreenConvert == nullptr
			&& ConvertClass::Array.Count == converts);
	}

	// The shapes: own blocks freed, the cache's (here a stack shape) only
	// cleared, every flag cleared.
	SHPStruct stray{};
	ScreenBackgroundShape = OwnBlock();
	ScreenBackgroundAllocated = true;
	ScreenTopShape = &stray;
	ScreenTopAllocated = false;
	ScreenAnimShape = nullptr;
	ScreenAnimAllocated = true;
	FreeScoreShapes();
	Check("score shapes freed", ScreenBackgroundShape == nullptr && ScreenTopShape == nullptr
		&& ScreenAnimShape == nullptr && !ScreenBackgroundAllocated && !ScreenTopAllocated && !ScreenAnimAllocated);
	MPScreenShape = OwnBlock();
	MPScreenAllocated = true;
	FreeEndScoreShape();
	Check("end score shape freed", MPScreenShape == nullptr && !MPScreenAllocated);
	MPScreenShape = &stray;
	FreeEndScoreShape();
	Check("end score shape cleared", MPScreenShape == nullptr && !MPScreenAllocated);
	for (char const * name : {"ASCORE.PAL", "SSCORE.PAL", "YSCORE.PAL", "MPASCRN.PAL", "MPSSCRN.PAL", "MPYSCRN.PAL"}) {
		std::remove(name);
	}
}

void TestFS()
{
	using namespace OwnerDraw;
	// 640 wide: the small names; FSSSM.SHP twice (quirk kept); no
	// FSBKGDSM.SHP written.
	WriteShape("FSASM.SHP");
	WriteShape("FSSSM.SHP");
	Drawing::RenderWidth = 640;
	LoadFSShapes();
	Check("FS shapes at 640", Shaped(FSAShape) && Shaped(FSSShape) && FSSShapeCopy == FSSShape
		&& FSBackgroundShape == nullptr);
	Check("FS shapes: the cache's", !FSShapeAllocated[0] && !FSShapeAllocated[2] && !FSShapeAllocated[3]
		&& !FSShapeAllocated[4]);
	// Any other width: the large names (none written).
	Drawing::RenderWidth = 800;
	LoadFSShapes();
	Check("FS shapes at 800", FSAShape == nullptr && FSSShape == nullptr && FSSShapeCopy == nullptr
		&& FSBackgroundShape == nullptr);
	WriteShape("FSBKGDLG.SHP");
	LoadFSShapes();
	Check("FS background at 800", Shaped(FSBackgroundShape) && FSAShape == nullptr);
	FreeFSShapes();

	WritePalette("FSSCRN.PAL", 51);
	WritePalette("FSALG.PAL", 52);
	WritePalette("FSSLG.PAL", 53);
	WritePalette("FSBKGDLG.PAL", 54);
	int const converts = ConvertClass::Array.Count;
	LoadFSPalettes();
	Check("FS palettes", Tag(FSScreenPalette) == 51 && Tag(FSAPalette) == 52 && Tag(FSSPalette) == 53
		&& Tag(FSBackgroundPalette) == 54 && ConvertClass::Array.Count == converts + 4);
	Check("FS getters", GetFSScreenPalette() == FSScreenPalette && GetFSScreenConvert() == FSScreenConvert
		&& FSScreenConvert != nullptr && GetFSAConvert() == FSAConvert && FSAConvert != nullptr);
	FreeFSPalettes();
	Check("FS palettes freed", GetFSScreenPalette() == nullptr && GetFSScreenConvert() == nullptr
		&& ConvertClass::Array.Count == converts);
	for (char const * name : {"FSASM.SHP", "FSSSM.SHP", "FSBKGDLG.SHP", "FSSCRN.PAL", "FSALG.PAL", "FSSLG.PAL",
			 "FSBKGDLG.PAL"}) {
		std::remove(name);
	}
}

void TestGetters()
{
	using namespace OwnerDraw;
	BytePalette * const palettes[] = {reinterpret_cast<BytePalette *>(0x1000), reinterpret_cast<BytePalette *>(0x2000),
		reinterpret_cast<BytePalette *>(0x3000), reinterpret_cast<BytePalette *>(0x4000),
		reinterpret_cast<BytePalette *>(0x5000), reinterpret_cast<BytePalette *>(0x6000)};
	MainButtonPalette = palettes[0];
	Check("main button palette", GetMainButtonPalette() == palettes[0]);
	MainButtonPalette = nullptr;

	LoadScreenPalette = palettes[1];
	LoadScreenSidePalette = palettes[2];
	SplashBarPalette = palettes[3];
	LoadScreenPlayerPalette = palettes[4];
	LoadScreenCustomPalette = palettes[5];
	Check("load screen palettes", GetLoadScreenPalette() == palettes[1] && GetLoadScreenSidePalette() == palettes[2]
		&& GetSplashBarPalette() == palettes[3] && GetLoadScreenPlayerPalette() == palettes[4]
		&& GetLoadScreenCustomPalette() == palettes[5]);
	LoadScreenPalette = LoadScreenSidePalette = SplashBarPalette = LoadScreenPlayerPalette = LoadScreenCustomPalette
		= nullptr;

	ShellPalette = palettes[0];
	Shell2Palette = palettes[1];
	SmallButtonAnimPalette = palettes[2];
	Check("frame palettes", GetShellPalette() == palettes[0] && GetShell2Palette() == palettes[1]
		&& GetSmallButtonAnimPalette() == palettes[2]);
	ShellPalette = Shell2Palette = SmallButtonAnimPalette = nullptr;

	auto * const convert = reinterpret_cast<ConvertClass *>(0x7000);
	auto * const other = reinterpret_cast<ConvertClass *>(0x8000);
	YuriFlagPalette = palettes[3];
	RadarPalette = palettes[4];
	SideBackgroundPalette = palettes[5];
	ObserverConvert = convert;
	SideBackgroundConvert = other;
	Check("side getters", GetYuriFlagPalette() == palettes[3] && GetRadarPalette() == palettes[4]
		&& GetSideBackgroundPalette() == palettes[5] && GetObserverConvert() == convert
		&& GetSideBackgroundConvert() == other);
	YuriFlagPalette = RadarPalette = SideBackgroundPalette = nullptr;
	ObserverConvert = SideBackgroundConvert = nullptr;

	GameOptionsClass::Instance.ScreenWidth = 1280;
	GameOptionsClass::Instance.ScreenHeight = 1024;
	Check("screen size", GetScreenWidth() == 1280 && GetScreenHeight() == 1024);
	GameOptionsClass::Instance.ScreenWidth = 0;
	GameOptionsClass::Instance.ScreenHeight = 0;

	Check("message style", PrintMessageStyle() == 0x4046);
	Check("message timeout", PrintMessageTimeout() == 0xF0);
}

void TestFrame()
{
	using namespace OwnerDraw;
	WritePalette("SHELL.PAL", 61);
	WritePalette("SHELL2.PAL", 62);
	WritePalette("SDBTNANM.PAL", 63);
	int const converts = ConvertClass::Array.Count;
	LoadFramePalettes();
	Check("frame palettes read", Tag(ShellPalette) == 61 && Tag(Shell2Palette) == 62 && Tag(SmallButtonAnimPalette) == 63
		&& GetShellConvert() == ShellConvert && ShellConvert != nullptr && Shell2Convert != nullptr
		&& GetSmallButtonAnimConvert() == SmallButtonAnimConvert && SmallButtonAnimConvert != nullptr
		&& ConvertClass::Array.Count == converts + 3);
	ReleaseFramePalettes();
	Check("frame palettes released", ShellPalette == nullptr && ConvertClass::Array.Count == converts);
	for (char const * name : {"SHELL.PAL", "SHELL2.PAL", "SDBTNANM.PAL"}) {
		std::remove(name);
	}

	// The eight rectangles; a null one too.
	RectangleStruct ** const rects[] = {&SmallButtonAnimRect, &MapButtonRect, &WarningTemplateRect, &MainScreenRect,
		&SideTopRect, &ButtonBackgroundRect, &SideBottomRect, &LowerScreenRect};
	for (RectangleStruct ** rect : rects) {
		*rect = new RectangleStruct{1, 2, 3, 4};
	}
	delete SideTopRect;
	SideTopRect = nullptr;
	FreeFrameRects();
	bool cleared = true;
	for (RectangleStruct ** rect : rects) {
		cleared = cleared && *rect == nullptr;
	}
	Check("frame rectangles freed", cleared);
}

void TestDrawScreens()
{
	using namespace OwnerDraw;
	ShapeSpy::Spy spy;
	ShapeSpy::Palette background;
	ShapeSpy::Palette score;
	ShapeSpy::Sprite backgroundShape(4, 2, 2);
	ShapeSpy::Sprite scoreShape(4, 2, 2);
	spy.Watch(backgroundShape);
	spy.Watch(scoreShape);
	RectangleStruct main{30, 40, 100, 100};
	MainScreenRect = &main;
	ScreenAnimConvert = background.Get();
	ScreenBackgroundShape = backgroundShape.Get();
	MPScreenConvert = score.Get();
	MPScreenShape = scoreShape.Get();
	RectangleStruct const bounds{0, 0, ShapeSpy::Spy::Width, ShapeSpy::Spy::Height};

	DrawBackgroundScreen(DSurface::Temp, &bounds);
	std::vector<ShapeSpy::Drawn> draws = spy.Draws();
	Check("background screen: one draw", draws.size() == 1);
	if (draws.size() == 1) {
		ShapeSpy::Drawn const & d = draws[0];
		Check("background screen: its shape, frame 0", d.Shape == backgroundShape.Get() && d.Frame == 0);
		Check("background screen: its convert", d.Convert == background.Get());
		Check("background screen: at the main screen", d.Pixel.X == 30 && d.Pixel.Y == 40);
	}
	spy.Clear();
	DrawScoreScreen(DSurface::Temp, &bounds);
	draws = spy.Draws();
	Check("score screen: one draw", draws.size() == 1);
	if (draws.size() == 1) {
		ShapeSpy::Drawn const & d = draws[0];
		Check("score screen: its shape, frame 0", d.Shape == scoreShape.Get() && d.Frame == 0);
		Check("score screen: its convert", d.Convert == score.Get());
		Check("score screen: at the main screen", d.Pixel.X == 30 && d.Pixel.Y == 40);
	}
	// Bounds without area: nothing.
	spy.Clear();
	RectangleStruct const none{0, 0, 0, 0};
	DrawBackgroundScreen(DSurface::Temp, &none);
	Check("background screen: no area, nothing", spy.Count() == 0);
	MainScreenRect = nullptr;
	ScreenAnimConvert = nullptr;
	ScreenBackgroundShape = nullptr;
	MPScreenConvert = nullptr;
	MPScreenShape = nullptr;
}

bool Sized(RectangleStruct const * rect, int x, int y, int width, int height)
{
	return rect != nullptr && rect->X == x && rect->Y == y && rect->Width == width && rect->Height == height;
}

void TestSide()
{
	using namespace OwnerDraw;
	W18aSideArt::WriteAll(20, 10);
	W18aSideArt::WritePalettes();
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	scenario.PlayerSideIndex = 0;
	GameOptionsClass::Instance.ScreenWidth = 800;
	GameOptionsClass::Instance.ScreenHeight = 600;

	TabClass::unknown_B0FC0C = false;
	int const converts = ConvertClass::Array.Count;
	LoadSideArtUnfreed();
	Check("side: loaded", TabClass::unknown_B0FC0C);
	Check("side: the shapes", SideButtonShape != nullptr && Side1Shape != nullptr && AddonShape != nullptr);
	Check("side: the palettes", SidebarPalette != nullptr && ObserverPalette != nullptr && RadarPalette != nullptr
		&& SideButtonConvert != nullptr && ObserverConvert != nullptr && RadarConvert != nullptr
		&& ConvertClass::Array.Count == converts + 3);
	// The column at the right edge, as wide as CREDITS.
	Check("side: laid out for the options' size", Sized(CreditsRect, 780, 0, 20, 10));

	// The rectangles again for another size.
	RelayoutSideArt(640, 480);
	Check("side: laid out again", Sized(CreditsRect, 620, 0, 20, 10));

	// The shapes again: new blocks of the cache, the palettes kept.
	BytePalette * const sidebar = SidebarPalette;
	ReloadSideShapes();
	Check("side: shapes again", SideButtonShape != nullptr && SidebarPalette == sidebar);
	// The palettes again: as many converts (SIDEBAR.PAL for the radar and
	// the buttons, OBSERVER.PAL; UIBKGD.PAL and YRII.PAL are not written).
	ReloadSidePalettes();
	Check("side: palettes again", SidebarPalette != nullptr && SideButtonConvert != nullptr
		&& ConvertClass::Array.Count == converts + 3);

	FreeSideArt();
	Check("side: freed", !TabClass::unknown_B0FC0C && SideButtonShape == nullptr && Side1Shape == nullptr
		&& SidebarPalette == nullptr && SideButtonConvert == nullptr && CreditsRect == nullptr
		&& ConvertClass::Array.Count == converts);

	W18aSideArt::RemoveAll();
	GameOptionsClass::Instance.ScreenWidth = 0;
	GameOptionsClass::Instance.ScreenHeight = 0;
	ScenarioClass::Instance = savedScenario;
}

} // namespace

int main()
{
	mkdir("w26b08_art.d", 0755);
	if (chdir("w26b08_art.d") != 0) {
		std::printf("FAIL cannot enter w26b08_art.d\n");
		return 1;
	}
	BSurface alternate(8, 8);
	Surface * const savedAlternate = ScreenSurface::Alternate;
	ScreenSurface::Alternate = &alternate;
	Set565();
	TestScreens();
	TestWaitCyclo();
	TestScore();
	TestFS();
	TestGetters();
	TestFrame();
	TestDrawScreens();
	TestSide();
	ScreenSurface::Alternate = savedAlternate;
	Drawing::RenderWidth = 0;
	if (chdir("..") == 0) {
		rmdir("w26b08_art.d");
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w26b08_art_test: all passed\n");
	return 0;
}
