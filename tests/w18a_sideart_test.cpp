// The in-game sidebar's art (wave 18a, foundation pass): the shapes and
// palettes Load_Side_Art reads from files the test writes into its own
// directory (each shape an 8-byte SHP header: the mix cache's Retrieve
// answers a reference that read it, so none counts as allocated; each
// palette with entry 1 = (k, 0, 0), k telling the file), the layout for a
// screen of 800 by 600 and others, the releases (an allocated shape seen
// by the reference it unlinks; a palette's name seen forgotten by the
// cache, the Yuri names not), the side colour, the getters and the mix
// cache's Forget_Cached on trees built by hand (the ids from the CRC of the
// upper-cased name). Expected values by hand from the disassembly.
// VERIFIES 0x72F350
// VERIFIES 0x72F440
// VERIFIES 0x72F4A0
// VERIFIES 0x72F4E0
// VERIFIES 0x72F510
// VERIFIES 0x72FA10
// VERIFIES 0x72FBC0
// VERIFIES 0x72FC60
// VERIFIES 0x730100
// VERIFIES 0x730400
// VERIFIES 0x730530
// VERIFIES 0x5B4270
#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "display/displayclass.h"
#include "file/rawfileclass.h"
#include "game/gameoptionsclass.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "ini/iniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "mix/mixfileclass.h"
#include "runtime/crc.h"
#include "scenario/scenarioclass.h"
#include "sidebar/sidebarclass.h"
#include "ui/cctooltip.h"
#include "ui/ownerdraw.h"
#include "w18a_sideart.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cctype>
#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Is(RectangleStruct const * rect, int x, int y, int width, int height)
{
	return rect != nullptr && rect->X == x && rect->Y == y && rect->Width == width && rect->Height == height;
}

bool Sized(void const * shape, int width, int height)
{
	SHPStruct const * const s = static_cast<SHPStruct const *>(shape);
	return s != nullptr && s->Width == width && s->Height == height;
}

struct ShapeFile
{
	char const * Name;
	int Width;
	int Height;
};

ShapeFile const shapes[] = {
	{"SIDEBTTN.SHP", 12, 13}, {"BKGDSM.SHP", 11, 12}, {"BKGDMD.SHP", 21, 22}, {"BKGDLG.SHP", 31, 32},
	{"CREDITS.SHP", 168, 16}, {"TOP.SHP", 168, 8}, {"RADAR.SHP", 168, 110}, {"SIDE1.SHP", 168, 30},
	{"SIDE2.SHP", 168, 50}, {"SIDE2B.SHP", 168, 51}, {"SIDE3.SHP", 168, 20}, {"ADDON.SHP", 168, 25},
	{"LSPACER.SHP", 40, 32}, {"LENDCAP.SHP", 30, 32}, {"BTTNBKGD.SHP", 50, 32}, {"RENDCAP.SHP", 20, 32},
	{"BKGDSMY.SHP", 13, 14}, {"BKGDMDY.SHP", 23, 24}, {"BKGDLGY.SHP", 33, 34}, {"RADARY.SHP", 168, 120}};

struct PaletteFile
{
	char const * Name;
	int Mark;
};

PaletteFile const palettes[] = {{"SIDEBAR.PAL", 1}, {"UIBKGD.PAL", 2}, {"UIBKGDY.PAL", 3}, {"RADARYURI.PAL", 4},
	{"OBSERVER.PAL", 5}, {"YRII.PAL", 6}};

void WriteFiles()
{
	for (ShapeFile const & shape : shapes) {
		W18aSideArt::WriteShape(shape.Name, shape.Width, shape.Height);
	}
	for (PaletteFile const & palette : palettes) {
		unsigned char bytes[768] = {};
		bytes[3] = static_cast<unsigned char>(palette.Mark);
		RawFileClass file(palette.Name);
		file.Open(FileAccessMode::Write);
		file.WriteBytes(bytes, sizeof(bytes));
		file.Close();
	}
}

void RemoveFiles()
{
	for (ShapeFile const & shape : shapes) {
		RawFileClass file(shape.Name);
		file.DeleteFile();
	}
	for (PaletteFile const & palette : palettes) {
		RawFileClass file(palette.Name);
		file.DeleteFile();
	}
}

// The palette read from the file marked `mark` (entry 1's red, shifted up
// by two).
bool From(BytePalette const * palette, int mark)
{
	return palette != nullptr && palette->Entries[1].R == mark * 4;
}

int IdOf(char const * name)
{
	std::string upper(name);
	for (char & c : upper) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	CRCEngine crc;
	return static_cast<int>(crc(upper.c_str(), static_cast<int>(upper.size())));
}

// What the cache holds for `name` (the first node of its id with data, as
// Retrieve walks), or null.
void * Cached(char const * name)
{
	int const id = IdOf(name);
	for (MixFileClass::CacheNode * node = MixFileClass::CacheRoot; node != nullptr;
		node = node->ID < id ? node->Right : node->Left) {
		if (node->ID == id && node->Data != nullptr) {
			return node->Data;
		}
	}
	return nullptr;
}

bool Linked(SHPReference const * reference)
{
	for (SHPReference const * item = SHPReference::First; item != nullptr; item = item->Next) {
		if (item == reference) {
			return true;
		}
	}
	return false;
}

void TestForget()
{
	MixFileClass::CacheNode * const savedRoot = MixFileClass::CacheRoot;
	int const id = IdOf("ABC.PAL");
	int blocks[4] = {};

	// No tree: nothing.
	MixFileClass::CacheRoot = nullptr;
	MixFileClass::Forget_Cached("abc.pal");
	Check("forget, no tree: nothing", MixFileClass::CacheRoot == nullptr);

	// A node of the id without data, then (left of it) one with data: the
	// second loses its data and keeps its place; the first is untouched.
	MixFileClass::CacheNode second{nullptr, nullptr, id, &blocks[1]};
	MixFileClass::CacheNode first{&second, nullptr, id, nullptr};
	MixFileClass::CacheRoot = &first;
	MixFileClass::Forget_Cached("abc.pal");
	Check("forget: the first node with data cleared, upper-cased", second.Data == nullptr && first.Left == &second
		&& first.Data == nullptr && MixFileClass::CacheRoot == &first);

	// The walk compares signed: a root whose id differs in sign is passed
	// on the side the signed order gives; the node there is cleared, a
	// decoy of the same id on the other side keeps its data.
	MixFileClass::CacheNode target{nullptr, nullptr, id, &blocks[2]};
	MixFileClass::CacheNode decoy{nullptr, nullptr, id, &blocks[3]};
	MixFileClass::CacheNode root{nullptr, nullptr, id >= 0 ? -5 : 5, &blocks[0]};
	if (id >= 0) {
		root.Right = &target; // -5 < id
		root.Left = &decoy;
	} else {
		root.Left = &target; // 5 > id
		root.Right = &decoy;
	}
	MixFileClass::CacheRoot = &root;
	MixFileClass::Forget_Cached("ABC.PAL");
	Check("forget: signed order", target.Data == nullptr && decoy.Data == &blocks[3] && root.Data == &blocks[0]);

	// Another name: nothing.
	target.Data = &blocks[2];
	MixFileClass::Forget_Cached("OTHER.PAL");
	Check("forget, another name: nothing", target.Data == &blocks[2] && decoy.Data == &blocks[3]
		&& root.Data == &blocks[0]);

	MixFileClass::CacheRoot = savedRoot;
}

void TestColor()
{
	using namespace OwnerDraw;
	Check("colours: the initial values", AlliedTextColor.R == 0xA4 && AlliedTextColor.G == 0xD2
		&& AlliedTextColor.B == 0xFF && SovietTextColor.R == 0xFF && SovietTextColor.G == 0xFF
		&& SovietTextColor.B == 0 && OtherTextColor.R == 0xFF && OtherTextColor.G == 0xFF && OtherTextColor.B == 0);
	ColorStruct const savedAllied = AlliedTextColor;
	ColorStruct const savedSoviet = SovietTextColor;
	ColorStruct const savedOther = OtherTextColor;
	W18aSideArt::MarkColors();
	int const sides[5] = {0, 1, 2, 5, -1};
	int const expected[5] = {0, 1, 2, 2, 2};
	for (int i = 0; i < 5; ++i) {
		CCToolTip::ToolTipTextColor = ColorStruct{9, 9, 9};
		TabClass::unknown_B0FA1C = ColorStruct{9, 9, 9};
		Set_Side_Color(sides[i]);
		char what[64];
		std::snprintf(what, sizeof(what), "colour: side %d, both copies", sides[i]);
		Check(what, W18aSideArt::ColorSide() == expected[i]);
	}
	AlliedTextColor = savedAllied;
	SovietTextColor = savedSoviet;
	OtherTextColor = savedOther;
	Set_Side_Color(0);
	Check("colour: the Allied one", CCToolTip::ToolTipTextColor.R == 0xA4 && TabClass::unknown_B0FA1C.G == 0xD2);
	CCToolTip::ToolTipTextColor = ColorStruct{};
	TabClass::unknown_B0FA1C = ColorStruct{};
}

void TestArt()
{
	using namespace OwnerDraw;
	WriteFiles();
	BSurface alternate(8, 8);
	Surface * const savedAlternate = ScreenSurface::Alternate;
	ScreenSurface::Alternate = &alternate;
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	scenario.PlayerSideIndex = 0;
	GameOptionsClass::Instance.ScreenWidth = 800;
	GameOptionsClass::Instance.ScreenHeight = 600;

	// Loaded for side 0 at 800 by 600.
	TabClass::unknown_B0FC0C = false;
	Load_Side_Art();
	Check("load: loaded", TabClass::IsArtLoaded());
	Check("load: the shapes", Sized(SideButtonShape, 12, 13) && Sized(SideBackgroundSmallShape, 11, 12)
		&& Sized(SideBackgroundMediumShape, 21, 22) && Sized(SideBackgroundLargeShape, 31, 32)
		&& Sized(TabClass::unknown_B0FB08, 168, 16) && Sized(SideTopPieceShape, 168, 8)
		&& Sized(TabClass::unknown_B0FA68, 168, 110) && Sized(Side1Shape, 168, 30) && Sized(Side2Shape, 168, 50)
		&& Sized(Side2BShape, 168, 51) && Sized(Side3Shape, 168, 20) && Sized(AddonShape, 168, 25)
		&& Sized(TabClass::unknown_B0FA3C, 40, 32) && Sized(TabClass::unknown_B0FA90, 30, 32)
		&& Sized(TabClass::unknown_B0FAA8, 50, 32) && Sized(TabClass::unknown_B0FABC, 20, 32));
	bool none = true;
	for (bool allocated : SideShapeAllocated) {
		none = none && !allocated;
	}
	Check("load: none allocated (the cache's)", none);
	Check("load: the palettes", From(SidebarPalette, 1) && From(RadarPalette, 1) && From(SideBackgroundPalette, 2)
		&& From(ObserverPalette, 5) && From(YuriFlagPalette, 6));
	Check("load: the converts", SideButtonConvert != nullptr && RadarConvert != nullptr
		&& SideBackgroundConvert != nullptr && ObserverConvert != nullptr && YuriFlagConvert != nullptr);
	Check("load: the getters", GetSidebarPalette() == SidebarPalette && GetObserverPalette() == ObserverPalette
		&& GetRadarConvert() == RadarConvert);

	// The layout (by hand): the column at 800 - 168 = 632; the slots
	// (600 - 20 - 30 - 110 - 8 - 16) / 50 = 8; the strip at 568; the bar's
	// backgrounds (800 - 30 - 168 - 20) / 50 = 11 from the right end cap at
	// 632 - 20 = 612 leftward.
	Check("layout: the background (800: the medium one)", Is(SideBackgroundRect, 0, 0, 21, 22));
	Check("layout: the column", Is(CreditsRect, 632, 0, 168, 16) && Is(SideTopPieceRect, 632, 16, 168, 8)
		&& Is(RadarRect, 632, 24, 168, 110) && Is(Side1Rect, 632, 134, 168, 30)
		&& Is(InGameButtonSlotRect, 632, 164, 168, 50) && SideButtonSlotCount == 8
		&& Is(InGameSideBottomRect, 632, 564, 168, 20) && Is(InGameSideBaseRect, 632, 584, 168, 25));
	Check("layout: the joined rectangles", Is(TopAndRadarRect, 632, 16, 168, 118)
		&& Is(SideColumnRect, 632, 134, 168, 450));
	Check("layout: the strip", Is(DisplayClass::BottomStripRect, 0, 568, 632, 32) && Is(LeftSpacerRect, 0, 568, 40, 32));
	Check("layout: the command bar", TabClass::unknown_B0F9E4 == 11 && Is(TabClass::unknown_B0FC6C, 612, 568, 20, 32)
		&& Is(TabClass::unknown_B0FC68, 62, 568, 50, 32) && Is(TabClass::unknown_B0FC60, 32, 568, 30, 32)
		&& Is(TabClass::unknown_B0FC64, 582, 568, 30, 32) && CommandBarLeftX == 32 && CommandBarClosedX == 582
		&& CommandBarInnerWidth == 550);

	// 640 by 100: the small background; the slots (100 - 184) / 50 toward
	// zero, -1, so the bottom piece one slot up; the strip's width from the
	// options' screen width (still 800), not the argument.
	FreeSideRects();
	LayoutSideArt(640, 100);
	Check("640 by 100: the background", Is(SideBackgroundRect, 0, 0, 11, 12));
	Check("640 by 100: the column", Is(CreditsRect, 472, 0, 168, 16) && SideButtonSlotCount == -1
		&& Is(InGameButtonSlotRect, 472, 164, 168, 50) && Is(InGameSideBottomRect, 472, 114, 168, 20)
		&& Is(InGameSideBaseRect, 472, 134, 168, 25) && Is(SideColumnRect, 472, 134, 168, 0));
	Check("640 by 100: the bar", Is(DisplayClass::BottomStripRect, 0, 68, 632, 32) && TabClass::unknown_B0F9E4 == 8
		&& TabClass::unknown_B0FC6C->X == 452 && TabClass::unknown_B0FC68->X == 52 && TabClass::unknown_B0FC60->X == 22
		&& TabClass::unknown_B0FC64->X == 422 && CommandBarInnerWidth == 400);
	FreeSideRects();
	LayoutSideArt(1024, 768);
	Check("1024: the large background", Is(SideBackgroundRect, 0, 0, 31, 32) && Is(CreditsRect, 856, 0, 168, 16));

	// Library Delta 4: uimd.ini [Sidebar] CenterPauseMenuBackground=yes
	// centres it in the 856 by 768 left of the credits column.
	{
		INIClass ui;
		ui.WriteString("Sidebar", "CenterPauseMenuBackground", "yes");
		Library::Delta4::Read_Pause_Keys(&ui);
		FreeSideRects();
		LayoutSideArt(1024, 768);
		Check("gamemd: not centred", Is(SideBackgroundRect, 0, 0, 31, 32));
		Library::Select(Library::Id::Delta4);
		FreeSideRects();
		LayoutSideArt(1024, 768);
		Check("delta4: centred", Is(SideBackgroundRect, (856 - 31) / 2, (768 - 32) / 2, 31, 32)
			&& Is(CreditsRect, 856, 0, 168, 16));
		ui.WriteString("Sidebar", "CenterPauseMenuBackground", "no");
		Library::Delta4::Read_Pause_Keys(&ui);
		FreeSideRects();
		LayoutSideArt(1024, 768);
		Check("delta4 CenterPauseMenuBackground=no: the corner", Is(SideBackgroundRect, 0, 0, 31, 32));
		Library::Clear();
	}

	// The palettes' release: each name the loader read for side 0 is
	// forgotten by the cache, the Yuri ones are not (quirk).
	void * const yuri = MixFileClass::Retrieve("YRII.PAL", false);
	void * const yuriBackground = MixFileClass::Retrieve("UIBKGDY.PAL", false);
	void * const observer = MixFileClass::Retrieve("OBSERVER.PAL", false);
	Check("cache: filled", yuri != nullptr && Cached("YRII.PAL") == yuri && Cached("UIBKGDY.PAL") == yuriBackground
		&& Cached("OBSERVER.PAL") == observer);
	FreeSidePalettes();
	Check("palettes freed", SidebarPalette == nullptr && SideButtonConvert == nullptr && RadarPalette == nullptr
		&& RadarConvert == nullptr && SideBackgroundPalette == nullptr && SideBackgroundConvert == nullptr
		&& ObserverPalette == nullptr && ObserverConvert == nullptr && YuriFlagPalette == nullptr
		&& YuriFlagConvert == nullptr && GetSidebarPalette() == nullptr);
	Check("palettes freed: YRII and OBSERVER forgotten, UIBKGDY not", Cached("YRII.PAL") == nullptr
		&& Cached("OBSERVER.PAL") == nullptr && Cached("UIBKGDY.PAL") == yuriBackground);

	// The rectangles' release: all sixteen.
	FreeSideRects();
	Check("rectangles freed", SideBackgroundRect == nullptr && CreditsRect == nullptr && SideTopPieceRect == nullptr
		&& RadarRect == nullptr && TopAndRadarRect == nullptr && Side1Rect == nullptr && InGameButtonSlotRect == nullptr
		&& InGameSideBottomRect == nullptr && InGameSideBaseRect == nullptr && SideColumnRect == nullptr
		&& DisplayClass::BottomStripRect == nullptr && LeftSpacerRect == nullptr && TabClass::unknown_B0FC60 == nullptr
		&& TabClass::unknown_B0FC64 == nullptr && TabClass::unknown_B0FC68 == nullptr
		&& TabClass::unknown_B0FC6C == nullptr);

	// The shapes' release: a shape the loader allocated is destroyed and
	// freed (a reference made for the test, unlinked from the references
	// by its destructor) and its flag cleared; one it did not is only
	// forgotten.
	SHPStruct * const cached = Side1Shape;
	SHPReference * const own = new SHPReference("W18AOWN.SHP");
	Check("own reference linked", Linked(own));
	Side3Shape = own;
	SideShapeAllocated[SideShapeSide3] = true;
	SideShapeAllocated[SideShapeSide1] = false;
	FreeSideShapes();
	Check("shapes freed: the allocated one destroyed, its flag cleared", !Linked(own)
		&& !SideShapeAllocated[SideShapeSide3]);
	Check("shapes freed: the cache's kept", Linked(static_cast<SHPReference *>(cached)) && cached->Width == 168);
	Check("shapes freed: all cleared", SideButtonShape == nullptr && SideBackgroundSmallShape == nullptr
		&& SideBackgroundMediumShape == nullptr && SideBackgroundLargeShape == nullptr
		&& TabClass::unknown_B0FB08 == nullptr && SideTopPieceShape == nullptr && TabClass::unknown_B0FA68 == nullptr
		&& Side1Shape == nullptr && Side2Shape == nullptr && Side2BShape == nullptr && Side3Shape == nullptr
		&& AddonShape == nullptr && TabClass::unknown_B0FA3C == nullptr && TabClass::unknown_B0FA90 == nullptr
		&& TabClass::unknown_B0FAA8 == nullptr && TabClass::unknown_B0FABC == nullptr);

	// The Yuri side: its radar and backgrounds, UIBKGDY and RADARYURI.PAL;
	// the radar 120 high: (600 - 20 - 30 - 120 - 8 - 16) / 50 = 8 slots.
	scenario.PlayerSideIndex = 2;
	TabClass::unknown_B0FC0C = false;
	Load_Side_Art();
	Check("Yuri: the shapes", Sized(TabClass::unknown_B0FA68, 168, 120) && Sized(SideBackgroundSmallShape, 13, 14)
		&& Sized(SideBackgroundMediumShape, 23, 24) && Sized(SideBackgroundLargeShape, 33, 34)
		&& Sized(Side1Shape, 168, 30));
	Check("Yuri: the palettes", From(SideBackgroundPalette, 3) && From(RadarPalette, 4) && From(SidebarPalette, 1)
		&& From(ObserverPalette, 5) && From(YuriFlagPalette, 6) && TabClass::IsArtLoaded());
	Check("Yuri: the layout", Is(SideBackgroundRect, 0, 0, 23, 24) && Is(RadarRect, 632, 24, 168, 120)
		&& Is(Side1Rect, 632, 144, 168, 30) && SideButtonSlotCount == 8 && Is(InGameSideBottomRect, 632, 574, 168, 20)
		&& Is(InGameSideBaseRect, 632, 594, 168, 25) && Is(TopAndRadarRect, 632, 16, 168, 128));

	// Loaded again for side 0: the old art freed first (the Yuri palettes
	// replaced; the cache's shapes are the same references as before).
	BytePalette * const yuriPalette = SideBackgroundPalette;
	scenario.PlayerSideIndex = 0;
	Load_Side_Art();
	Check("again: side 0's", From(SideBackgroundPalette, 2) && From(RadarPalette, 1)
		&& Sized(TabClass::unknown_B0FA68, 168, 110) && Side1Shape == cached && SideBackgroundPalette != nullptr
		&& yuriPalette != nullptr);

	FreeSideShapes();
	FreeSidePalettes();
	FreeSideRects();
	TabClass::unknown_B0FC0C = false;
	TabClass::unknown_B0F9E4 = 0;
	W18aSideArt::Forget();
	RemoveFiles();
	GameOptionsClass::Instance.ScreenWidth = 0;
	GameOptionsClass::Instance.ScreenHeight = 0;
	ScenarioClass::Instance = savedScenario;
	ScreenSurface::Alternate = savedAlternate;
}

} // namespace

int main()
{
	mkdir("w18a_sideart.d", 0755);
	if (chdir("w18a_sideart.d") != 0) {
		std::printf("FAIL cannot enter w18a_sideart.d\n");
		return 1;
	}
	TestForget();
	TestColor();
	TestArt();
	if (chdir("..") == 0) {
		rmdir("w18a_sideart.d");
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
