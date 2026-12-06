// The art of the online screens, the dialogs and the loading screen
// (wave 17a, shell pass).
// VERIFIES 0x72BCA0
// VERIFIES 0x72BCF0
// VERIFIES 0x72BD90
// VERIFIES 0x72BE80
// VERIFIES 0x72BED0
// VERIFIES 0x72BF70
// VERIFIES 0x72C060
// VERIFIES 0x72C0B0
// VERIFIES 0x72C150
// VERIFIES 0x72C240
// VERIFIES 0x72C290
// VERIFIES 0x72C330
// VERIFIES 0x72C420
// VERIFIES 0x72C470
// VERIFIES 0x72C510
// VERIFIES 0x72C600
// VERIFIES 0x72C650
// VERIFIES 0x72C6F0
// VERIFIES 0x72C7E0
// VERIFIES 0x72C830
// VERIFIES 0x72C8D0
// VERIFIES 0x72C9C0
// VERIFIES 0x72CA10
// VERIFIES 0x72CAB0
// VERIFIES 0x72CD60
// VERIFIES 0x72CDB0
// VERIFIES 0x72CE50
// VERIFIES 0x72CF40
// VERIFIES 0x72CF90
// VERIFIES 0x72D030
// VERIFIES 0x72D120
// VERIFIES 0x72D170
// VERIFIES 0x72D210
// VERIFIES 0x72BBB0
// VERIFIES 0x72B9D0
// VERIFIES 0x72B130
// VERIFIES 0x72B230
// VERIFIES 0x72B010
// VERIFIES 0x72B030
// VERIFIES 0x72B2F0
// VERIFIES 0x72B310
// VERIFIES 0x72B340
// VERIFIES 0x72B360
// VERIFIES 0x72B380
// VERIFIES 0x72B390
// VERIFIES 0x72B3E0
// VERIFIES 0x72B460
// VERIFIES 0x72B500
// VERIFIES 0x72B520
// VERIFIES 0x72B820
// VERIFIES 0x72B870
//
// Expected values by hand from the disassembly. The palette files are 768
// bytes written here: byte 0 is a tag per file (the palette's entry 0 red
// is the tag times 4, CreateFromFile's six-bit widening), the rest 0. The
// shape files are 16 bytes: Type 0, Width 7, Height 5, Frames 1. The
// loaders of WOLOptions and WOLSoundOptions (0x72BAC0, 0x72BB10, 0x72B8E0,
// 0x72B930) and of the dialogs (0x72B060, 0x72B0D0), pinned by later
// waves' tests, are used here to set up their getters and releases.
#include "ui/ownerdraw.h"

#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"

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

class FakeSurface : public Surface
{
public:
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
};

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

struct Screen
{
	char const * Name;
	OwnerDraw::ScreenArt * Art;
	void (*Load)();
	void (*Unload)();
	ConvertClass * (*Get)();
	char const * ShapeFile;
	char const * PaletteFile;
};

Screen const Screens[] = {
	{"AutoLoginQuery", &OwnerDraw::AutoLoginQueryArt, &OwnerDraw::LoadAutoLoginQueryArt, &OwnerDraw::UnloadAutoLoginQueryArt, &OwnerDraw::GetAutoLoginQueryConvert, "AutoLoginQuery.shp", "AutoLoginQuery.PAL"},
	{"QuickMatch", &OwnerDraw::QuickMatchArt, &OwnerDraw::LoadQuickMatchArt, &OwnerDraw::UnloadQuickMatchArt, &OwnerDraw::GetQuickMatchConvert, "quickmatch.shp", "quickmatch.PAL"},
	{"BuddyList", &OwnerDraw::BuddyListArt, &OwnerDraw::LoadBuddyListArt, &OwnerDraw::UnloadBuddyListArt, &OwnerDraw::GetBuddyListConvert, "BuddyList.shp", "BuddyList.PAL"},
	{"NewNick", &OwnerDraw::NewNickArt, &OwnerDraw::LoadNewNickArt, &OwnerDraw::UnloadNewNickArt, &OwnerDraw::GetNewNickConvert, "NewNick2.shp", "NewNick2.PAL"},
	{"Registration", &OwnerDraw::RegistrationArt, &OwnerDraw::LoadRegistrationArt, &OwnerDraw::UnloadRegistrationArt, &OwnerDraw::GetRegistrationConvert, "RegistrationScreen.shp", "RegistrationScreen.PAL"},
	{"Login", &OwnerDraw::LoginArt, &OwnerDraw::LoadLoginArt, &OwnerDraw::UnloadLoginArt, &OwnerDraw::GetLoginConvert, "LoginScreen.shp", "LoginScreen.PAL"},
	{"MultiplaySelection", &OwnerDraw::MultiplaySelectionArt, &OwnerDraw::LoadMultiplaySelectionArt, &OwnerDraw::UnloadMultiplaySelectionArt, &OwnerDraw::GetMultiplaySelectionConvert, "MultiplaySelection.shp", "MultiplaySelection.PAL"},
	{"MyInformation", &OwnerDraw::MyInformationArt, &OwnerDraw::LoadMyInformationArt, &OwnerDraw::UnloadMyInformationArt, &OwnerDraw::GetMyInformationConvert, "MnScrnLMyInformation.shp", "MnScrnLMyInformation.PAL"},
	{"CustomMatchLobby", &OwnerDraw::CustomMatchLobbyArt, &OwnerDraw::LoadCustomMatchLobbyArt, &OwnerDraw::UnloadCustomMatchLobbyArt, &OwnerDraw::GetCustomMatchLobbyConvert, "MnScrnLCustomMatchLobby.shp", "MnScrnLCustomMatchLobby.pal"},
	{"CoopGameSetup", &OwnerDraw::CoopGameSetupArt, &OwnerDraw::LoadCoopGameSetupArt, &OwnerDraw::UnloadCoopGameSetupArt, &OwnerDraw::GetCoopGameSetupConvert, "MnScrnLCoopGameSetup.shp", "MnScrnLCoopGameSetup.PAL"},
	{"CustomizeBattle", &OwnerDraw::CustomizeBattleArt, &OwnerDraw::LoadCustomizeBattleArt, &OwnerDraw::UnloadCustomizeBattleArt, &OwnerDraw::GetCustomizeBattleConvert, "MnScrnLCustomizeBattle.shp", "MnScrnLCustomizeBattle.PAL"},
	{"WOLOptions", &OwnerDraw::WOLOptionsArt, &OwnerDraw::LoadWOLOptionsArt, &OwnerDraw::UnloadWOLOptionsArt, &OwnerDraw::GetWOLOptionsConvert, "WOLOptions.shp", "WOLOptions.PAL"},
	{"WOLSoundOptions", &OwnerDraw::WOLSoundOptionsArt, &OwnerDraw::LoadWOLSoundOptionsArt, &OwnerDraw::UnloadWOLSoundOptionsArt, &OwnerDraw::GetWOLSoundOptionsConvert, "WOLSoundOptions.shp", "WOLSoundOptions.PAL"},
};

bool Empty(OwnerDraw::ScreenArt const & art)
{
	return art.Shape == nullptr && !art.ShapeAllocated && !art.Loaded && art.Palette == nullptr && art.Convert == nullptr;
}

void TestScreens()
{
	int index = 0;
	for (Screen const & screen : Screens) {
		std::string const name = screen.Name;
		unsigned char const tag = static_cast<unsigned char>(10 + index++);
		WritePalette(screen.PaletteFile, tag);
		OwnerDraw::ScreenArt & art = *screen.Art;
		Check(name + ": starts empty", Empty(art) && screen.Get() == nullptr);

		// Not 800 wide: no shape.
		Drawing::RenderWidth = 640;
		screen.Load();
		Check(name + ": 640 loaded", art.Loaded);
		Check(name + ": 640 no shape", art.Shape == nullptr && !art.ShapeAllocated);
		Check(name + ": 640 its palette", Tag(art.Palette) == tag);
		Check(name + ": 640 a convert", art.Convert != nullptr && screen.Get() == art.Convert);

		// Loaded: a second load changes nothing, also at 800.
		Drawing::RenderWidth = 800;
		BytePalette * const palette = art.Palette;
		ConvertClass * const convert = art.Convert;
		screen.Load();
		Check(name + ": reload keeps", art.Palette == palette && art.Convert == convert && art.Shape == nullptr);

		int const converts = ConvertClass::Array.Count;
		screen.Unload();
		Check(name + ": unloaded", Empty(art) && screen.Get() == nullptr);
		Check(name + ": convert deleted", ConvertClass::Array.Count == converts - 1);
		screen.Unload();
		Check(name + ": second unload", Empty(art));

		// 800 wide without the shape file: no shape.
		screen.Load();
		Check(name + ": 800 no shape file", art.Loaded && art.Shape == nullptr && !art.ShapeAllocated
			&& Tag(art.Palette) == tag);
		screen.Unload();

		// 800 wide: the shape. A loose file is found by the mix cache
		// (MixFileClass::Retrieve reads and keeps it), so the block is not
		// the loader's own.
		WriteShape(screen.ShapeFile);
		screen.Load();
		Check(name + ": 800 shape", art.Shape != nullptr && !art.ShapeAllocated);
		Check(name + ": 800 shape read", art.Shape != nullptr && art.Shape->Width == 7 && art.Shape->Height == 5
			&& art.Shape->Frames == 1);
		Check(name + ": 800 its palette", Tag(art.Palette) == tag && art.Convert != nullptr);
		screen.Unload();
		Check(name + ": 800 unloaded", Empty(art));

		// A block of the loader's own is freed, its flag cleared.
		screen.Load();
		art.Shape = static_cast<SHPStruct *>(::operator new(16));
		std::memset(static_cast<void *>(art.Shape), 0, 16);
		art.ShapeAllocated = true;
		screen.Unload();
		Check(name + ": own block freed", Empty(art));

		// No palette file: loaded, no palette or convert.
		std::remove(screen.PaletteFile);
		std::remove(screen.ShapeFile);
		Drawing::RenderWidth = 640;
		screen.Load();
		Check(name + ": missing loaded", art.Loaded);
		Check(name + ": missing nothing", art.Shape == nullptr && !art.ShapeAllocated && art.Palette == nullptr
			&& art.Convert == nullptr);
		screen.Unload();
		Check(name + ": missing unloaded", Empty(art));

		// Unload of art not loaded leaves its pointers (the executable
		// clears Loaded only).
		auto * const marker = reinterpret_cast<BytePalette *>(&art);
		art.Palette = marker;
		art.ShapeAllocated = true;
		screen.Unload();
		Check(name + ": not loaded keeps", art.Palette == marker && art.ShapeAllocated && !art.Loaded);
		art.Palette = nullptr;
		art.ShapeAllocated = false;
	}
}

void TestDialogArt()
{
	char const * const shapes[5] = {"PUDLGBGN.SHP", "PUDLGBGA.SHP", "PUDLGBGS.SHP", "PUDLGBGY.SHP", "MNBTTN.SHP"};
	// PUDLGBGS.SHP left out: its pointer stays clear. Loose files come
	// through the mix cache: not the loader's own blocks.
	for (int i = 0; i < 5; ++i) {
		if (i != 2) {
			WriteShape(shapes[i]);
		}
	}
	OwnerDraw::LoadDialogShapes();
	for (int i = 0; i < 4; ++i) {
		bool const there = i != 2;
		Check("dialog shape " + std::to_string(i),
			(OwnerDraw::DialogBackgroundShapes[i] != nullptr) == there && !OwnerDraw::DialogShapeAllocated[i]);
	}
	Check("main button shape", OwnerDraw::MainButtonShape != nullptr && !OwnerDraw::DialogShapeAllocated[4]);
	Check("dialog shape read", OwnerDraw::DialogBackgroundShapes[0] != nullptr
		&& OwnerDraw::DialogBackgroundShapes[0]->Width == 7 && OwnerDraw::MainButtonShape->Frames == 1);
	// Blocks of the loader's own (flag set) are freed; a pointer whose flag
	// is clear is not freed, only cleared.
	OwnerDraw::DialogBackgroundShapes[1] = static_cast<SHPStruct *>(::operator new(16));
	std::memset(static_cast<void *>(OwnerDraw::DialogBackgroundShapes[1]), 0, 16);
	OwnerDraw::DialogShapeAllocated[1] = true;
	OwnerDraw::MainButtonShape = static_cast<SHPStruct *>(::operator new(16));
	std::memset(static_cast<void *>(OwnerDraw::MainButtonShape), 0, 16);
	OwnerDraw::DialogShapeAllocated[4] = true;
	// A set flag with no block: cleared.
	OwnerDraw::DialogShapeAllocated[2] = true;
	SHPStruct stray{};
	OwnerDraw::DialogBackgroundShapes[3] = &stray;
	OwnerDraw::ReleaseDialogShapes();
	for (int i = 0; i < 4; ++i) {
		Check("dialog shape released " + std::to_string(i),
			OwnerDraw::DialogBackgroundShapes[i] == nullptr && !OwnerDraw::DialogShapeAllocated[i]);
	}
	Check("main button released", OwnerDraw::MainButtonShape == nullptr && !OwnerDraw::DialogShapeAllocated[4]);
	for (char const * shape : shapes) {
		std::remove(shape);
	}

	WritePalette("DIALOG.PAL", 1);
	WritePalette("DIALOGY.PAL", 2);
	WritePalette("DIALOGN.PAL", 3);
	WritePalette("MAINBTTN.PAL", 4);
	int const converts = ConvertClass::Array.Count;
	OwnerDraw::LoadDialogPalettes();
	Check("dialog palette", Tag(OwnerDraw::DialogPalette) == 1 && OwnerDraw::DialogConvert != nullptr);
	Check("dialog Y palette", Tag(OwnerDraw::DialogYPalette) == 2 && OwnerDraw::DialogYConvert != nullptr);
	Check("dialog N palette", Tag(OwnerDraw::DialogNPalette) == 3 && OwnerDraw::DialogNConvert != nullptr);
	Check("main button palette", Tag(OwnerDraw::MainButtonPalette) == 4 && OwnerDraw::CloseButtonConvert != nullptr);
	Check("dialog Y getter", OwnerDraw::GetDialogYConvert() == OwnerDraw::DialogYConvert);
	Check("dialog N getter", OwnerDraw::GetDialogNConvert() == OwnerDraw::DialogNConvert);
	Check("dialog converts made", ConvertClass::Array.Count == converts + 4);
	OwnerDraw::ReleaseDialogPalettes();
	Check("dialog palettes released", OwnerDraw::DialogPalette == nullptr && OwnerDraw::DialogConvert == nullptr
		&& OwnerDraw::DialogYPalette == nullptr && OwnerDraw::DialogYConvert == nullptr
		&& OwnerDraw::DialogNPalette == nullptr && OwnerDraw::DialogNConvert == nullptr
		&& OwnerDraw::MainButtonPalette == nullptr && OwnerDraw::CloseButtonConvert == nullptr);
	Check("dialog converts deleted", ConvertClass::Array.Count == converts);
	Check("dialog getters cleared", OwnerDraw::GetDialogYConvert() == nullptr && OwnerDraw::GetDialogNConvert() == nullptr);
	OwnerDraw::ReleaseDialogPalettes();
	Check("dialog second release", OwnerDraw::DialogPalette == nullptr);
	for (char const * name : {"DIALOG.PAL", "DIALOGY.PAL", "DIALOGN.PAL", "MAINBTTN.PAL"}) {
		std::remove(name);
	}
}

void TestLoadScreen()
{
	using namespace OwnerDraw;
	Check("title 640", std::strcmp(TitleBarShapeName(640, 0, 0), "TTLBR640.SHP") == 0);
	Check("title 800", std::strcmp(TitleBarShapeName(800, 640, 640), "TTLBR800.SHP") == 0);
	Check("title 1024", std::strcmp(TitleBarShapeName(1024, 0, 0), "TTLBR800.SHP") == 0);
	Check("splash 640", std::strcmp(SplashBarShapeName(640, 0, 0), "SPLDBRS.SHP") == 0);
	Check("splash 639", std::strcmp(SplashBarShapeName(639, 0, 0), "SPLDBRL.SHP") == 0);

	WritePalette("LDSCRN.PAL", 21);
	WritePalette("LDSCRNA.PAL", 22);
	WritePalette("LDSCRNS.PAL", 23);
	WritePalette("SPLDBR.PAL", 24);
	int const converts = ConvertClass::Array.Count;
	LoadLoadScreenPalettes(0);
	Check("screen palette", Tag(LoadScreenPalette) == 21 && GetLoadScreenConvert() == LoadScreenConvert
		&& LoadScreenConvert != nullptr);
	Check("side 0 palette", Tag(LoadScreenSidePalette) == 22 && GetLoadScreenSideConvert() == LoadScreenSideConvert
		&& LoadScreenSideConvert != nullptr);
	Check("splash palette", Tag(SplashBarPalette) == 24 && GetSplashBarConvert() == SplashBarConvert
		&& SplashBarConvert != nullptr);
	Check("three converts", ConvertClass::Array.Count == converts + 3);

	// Converts there: nothing read again, whatever the side.
	ConvertClass * const side = LoadScreenSideConvert;
	LoadLoadScreenPalettes(1);
	Check("loaded kept", LoadScreenSideConvert == side && Tag(LoadScreenSidePalette) == 22
		&& ConvertClass::Array.Count == converts + 3);

	ReleaseLoadScreenPalettes();
	Check("screen released", LoadScreenPalette == nullptr && LoadScreenConvert == nullptr
		&& LoadScreenSidePalette == nullptr && LoadScreenSideConvert == nullptr && SplashBarPalette == nullptr
		&& SplashBarConvert == nullptr);
	Check("screen converts deleted", ConvertClass::Array.Count == converts);

	// Sides 1 and 2 both read LDSCRNS.PAL.
	for (int s : {1, 2, -1}) {
		LoadLoadScreenPalettes(s);
		Check("side " + std::to_string(s) + " palette", Tag(LoadScreenSidePalette) == 23);
		ReleaseLoadScreenPalettes();
	}

	// A convert there and its palette not: the palette is not read.
	LoadLoadScreenPalettes(0);
	{
		::operator delete(LoadScreenPalette);
		LoadScreenPalette = nullptr;
		WritePalette("LDSCRN.PAL", 30);
		LoadLoadScreenPalettes(0);
		Check("convert gates the palette", LoadScreenPalette == nullptr);
	}

	// The side palette reloaded by name: the old pair gone.
	WritePalette("W17SSIDE.PAL", 31);
	int const before = ConvertClass::Array.Count;
	ReloadLoadScreenSidePalette("W17SSIDE.PAL");
	Check("side reloaded", Tag(LoadScreenSidePalette) == 31 && LoadScreenSideConvert != nullptr
		&& ConvertClass::Array.Count == before);
	ReloadLoadScreenSidePalette("W17SNONE.PAL");
	Check("side reloaded missing", LoadScreenSidePalette == nullptr && LoadScreenSideConvert == nullptr
		&& ConvertClass::Array.Count == before - 1);
	ReleaseLoadScreenPalettes();

	// The custom palette, the player's pair and their release.
	WritePalette("W17SCUST.PAL", 32);
	ReloadLoadScreenCustomPalette("W17SCUST.PAL");
	Check("custom loaded", Tag(LoadScreenCustomPalette) == 32 && GetLoadScreenCustomConvert() == LoadScreenCustomConvert
		&& LoadScreenCustomConvert != nullptr);
	WritePalette("W17SCUS2.PAL", 33);
	int const custom = ConvertClass::Array.Count;
	ReloadLoadScreenCustomPalette("W17SCUS2.PAL");
	Check("custom replaced", Tag(LoadScreenCustomPalette) == 33 && ConvertClass::Array.Count == custom);
	WritePalette("W17SPLYR.PAL", 34);
	ConvertClass::CreateFromFile("W17SPLYR.PAL", LoadScreenPlayerPalette, LoadScreenPlayerConvert);
	Check("player getter", GetLoadScreenPlayerConvert() == LoadScreenPlayerConvert && LoadScreenPlayerConvert != nullptr);
	ReleaseLoadScreenPlayerPalettes();
	Check("player released", LoadScreenCustomPalette == nullptr && LoadScreenCustomConvert == nullptr
		&& LoadScreenPlayerPalette == nullptr && LoadScreenPlayerConvert == nullptr);
	Check("player converts deleted", ConvertClass::Array.Count == custom - 1);
	Check("player getters cleared", GetLoadScreenPlayerConvert() == nullptr && GetLoadScreenCustomConvert() == nullptr);

	for (char const * name : {"LDSCRN.PAL", "LDSCRNA.PAL", "LDSCRNS.PAL", "SPLDBR.PAL", "W17SSIDE.PAL", "W17SCUST.PAL",
			 "W17SCUS2.PAL", "W17SPLYR.PAL"}) {
		std::remove(name);
	}
}

} // namespace

int main()
{
	// The palettes and shapes have fixed names that other tests write too:
	// the test works in a directory of its own.
	mkdir("w17s_art.d", 0755);
	if (chdir("w17s_art.d") != 0) {
		std::printf("FAIL cannot enter w17s_art.d\n");
		return 1;
	}
	static FakeSurface alternate;
	Set565();
	ScreenSurface::Alternate = &alternate;
	TestScreens();
	TestDialogArt();
	TestLoadScreen();
	ScreenSurface::Alternate = nullptr;
	if (chdir("..") != 0) {
		std::printf("FAIL cannot leave w17s_art.d\n");
		return 1;
	}
	if (failures == 0) {
		std::printf("w17s_art_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
