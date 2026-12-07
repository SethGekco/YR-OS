// VERIFIES 0x652CF0 (RadarClass::One_Time)
// VERIFIES 0x652DE0 (RadarClass::Init_Clear)
// VERIFIES 0x652D90 (RadarClass::DisposeOfArt)
// VERIFIES 0x652E90 (RadarClass::Init_For_House)
// VERIFIES 0x653F70 (RadarClass::CenterView)
// VERIFIES 0x63F7B0 (PowerClass::One_Time)
// VERIFIES 0x63F730 (PowerClass::Init_Clear)
// VERIFIES 0x63F7E0 (PowerClass::DisposeOfArt)
// VERIFIES 0x63F7C0 (PowerClass::Init_For_House)
// VERIFIES 0x6A5000 (SidebarClass::One_Time)
// VERIFIES 0x6A5030 (SidebarClass::Init_Clear)
// VERIFIES 0x6A5BF0 (SidebarClass::DisposeOfArt)
// VERIFIES 0x6A5840 (SidebarClass::Init_For_House)
// VERIFIES 0x6D0260 (TabClass::One_Time)
// VERIFIES 0x6D0270 (TabClass::DisposeOfArt)
// VERIFIES 0x6D02B0 (TabClass::Load_Command_Bar)
// VERIFIES 0x6ABC40 (TabClass::Special_Dialog)
// VERIFIES 0x6CFDB0 (TabClass::SetCommandBarSlotCount)
//
// The map object's layers between DisplayClass and MouseClass, wave 18g:
// One_Time, Init_Clear and the art (slots 50 and 53) from the tab layer
// down to the radar's. Expected values by hand from the disassembly. The
// two palettes of the side's art (0x72F4A0, 0x72F4E0, OwnerDraw's getters,
// real since wave 18a) are the test's, set in OwnerDraw's statics; the
// game's idle work
// (0x48D080, which MapClass::Init_Clear calls; real since wave 19a) is
// counted at its in-game movie question (tests/w19l_callbackprobe.h). The
// shapes are loose files in the test's own directory (found and kept by
// MixFileClass::Retrieve, so none is a block of its own); the blocks of
// their own are made here with operator new.
#include "w15a_videostage.h"
#include "w19l_callbackprobe.h"

#include "audio/voxclass.h"
#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "display/displayclass.h"
#include "file/filesystem.h"
#include "file/rawfileclass.h"
#include "game/initialvalues.h"
#include "game/mainloop.h"
#include "graphics/abuffer.h"
#include "graphics/shpstruct.h"
#include "graphics/sidebarpalette.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "mix/mixfileclass.h"
#include "power/powerclass.h"
#include "radar/radarclass.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "runtime/systemtimer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "tactical/tacticalclass.h"
#include "ui/ownerdraw.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstring>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

int IdOf(char const * name)
{
	CRCEngine crc;
	return static_cast<int>(crc(name, static_cast<int>(std::strlen(name))));
}

// A shape file: the header only (type 0, width, height, one frame).
void WriteShape(char const * name, short width, short height)
{
	short const header[4] = {0, width, height, 1};
	if (std::FILE * const file = std::fopen(name, "wb")) {
		std::fwrite(header, sizeof(header), 1, file);
		std::fclose(file);
	}
}

// A block of its own, as LoadWholeFileEx would have made it.
SHPStruct * OwnBlock()
{
	SHPStruct * const shape = static_cast<SHPStruct *>(::operator new(8));
	std::memset(static_cast<void *>(shape), 0, 8);
	return shape;
}

void TestOneTime()
{
	// DisplayClass::One_Time (the layer at the bottom) lays the view out:
	// the stage and globals of tests/w17l_displayslots_test.cpp.
	W15aVideo::Stage stage;
	static ScenarioClass theScenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &theScenario;
	DSurface::Sidebar = new BSurface(168, 400);
	GadgetClass * const savedButtons = DisplayClass::Buttons;
	TacticalClass * const savedTactical = TacticalClass::Instance;
	TacticalClass::Instance = nullptr;
	RectangleStruct const savedBounds = DSurface::ViewBounds;
	RectangleStruct const savedWindow = DSurface::WindowBounds;
	DSurface::WindowBounds = RectangleStruct{0, 0, 800, 600};

	static int placeData = 1;
	static int shadowData = 2;
	static int darkenData = 3;
	MixFileClass::CacheNode * const savedRoot = MixFileClass::CacheRoot;
	MixFileClass::CacheRoot = nullptr;
	MixFileClass::CacheNode place{nullptr, nullptr, IdOf("PLACE.SHP"), &placeData};
	MixFileClass::CacheNode shadow{nullptr, nullptr, IdOf("SHADOW.SHP"), &shadowData};
	MixFileClass::CacheNode darken{nullptr, nullptr, IdOf("DARKEN.SHP"), &darkenData};
	MixFileClass::CacheInsert(&place, &MixFileClass::CacheRoot);
	MixFileClass::CacheInsert(&shadow, &MixFileClass::CacheRoot);
	MixFileClass::CacheInsert(&darken, &MixFileClass::CacheRoot);

	int const voices = VoxClass::Array.Count;
	VoxClass * const other = new VoxClass("EVA_Other");
	VoxClass * const incoming = new VoxClass("EVA_IncomingTransmission");

	RadarClass & radar = RadarClass::Instance;
	radar.unknown_11E4 = 9;
	radar.unknown_11E8 = 9;
	radar.unknown_11EC = 9;
	radar.unknown_11F4 = 9;
	radar.unknown_11F8 = 9;
	radar.unknown_11FC = 9;
	radar.unknown_1200 = 9;
	radar.unknown_1204 = 9;
	radar.unknown_int_14D4 = 9;
	RTacticalClass::Instance.Flags = 0;
	DisplayClass::PlaceShape = nullptr;
	FileSystem::DARKEN_SHP = nullptr;

	TabClass::Instance.One_Time();
	Check("one time: the display layer's first", DisplayClass::PlaceShape == &placeData
		&& DisplayClass::ShadowShape == &shadowData);
	Check("one time: the radar's corner", radar.unknown_11E4 == 0 && radar.unknown_11E8 == 0x10
		&& radar.unknown_11EC == 0x30 && radar.unknown_11F4 == 0x31);
	Check("one time: the radar's sizes", radar.unknown_11F8 == 0x8C && radar.unknown_1200 == 0x8C
		&& radar.unknown_11FC == 0x6C && radar.unknown_1204 == 0x6C);
	Check("one time: the radar's gadget", RTacticalClass::Instance.Y == 0x31 && RTacticalClass::Instance.Width == 0x8C
		&& RTacticalClass::Instance.Height == 0x6C && RTacticalClass::Instance.Flags == 0xDF);
	Check("one time: the incoming transmission's voice", radar.unknown_int_14D4 == voices + 1);
	Check("one time: DARKEN.SHP", FileSystem::DARKEN_SHP == reinterpret_cast<SHPStruct *>(&darkenData));

	// Without the voice: -1.
	delete incoming;
	radar.One_Time();
	Check("one time: no such voice", radar.unknown_int_14D4 == -1);
	delete other;

	MixFileClass::CacheRoot = savedRoot;
	DSurface::ViewBounds = savedBounds;
	DSurface::WindowBounds = savedWindow;
	TacticalClass::Instance = savedTactical;
	DisplayClass::Buttons = savedButtons;
	ScenarioClass::Instance = savedScenario;
}

void TestInitClear()
{
	W15aVideo::Stage stage;
	int idle = 0;
	CallBackProbe::Probe callBack([&]() { ++idle; });
	ZBuffer * const savedDepth = ZBuffer::Instance;
	ABuffer * const savedAlpha = ABuffer::Instance;
	// The depth and alpha buffers the game always has (MapClass::Init_Clear
	// fills them unchecked).
	ZBuffer depth(RectangleStruct{0, 0, 4, 2});
	ABuffer alpha(RectangleStruct{0, 0, 4, 2});
	ZBuffer::Instance = &depth;
	ABuffer::Instance = &alpha;

	RadarClass & radar = RadarClass::Instance;
	radar.unknown_14AC = 1;
	radar.unknown_14B0 = 2;
	radar.unknown_bool_14BC = true;
	radar.unknown_bool_14BD = true;
	radar.unknown_14FC = 5;
	radar.IsAvailableNow = true;
	radar.unknown_bool_14D9 = false;
	radar.unknown_cells_1224.AddItem(CellStruct{3, 4});
	radar.unknown_points_125C.AddItem(RadarClass::Pixel{});
	PowerClass & power = PowerClass::Instance;
	power.PowerOutput = 7;
	power.PowerDrain = 8;
	power.unknown_timer_1510 = CDTimerClass{1, 2, 3};
	power.unknown_timer_1520 = CDTimerClass{4, 5, 6};
	power.unknown_151C = 1;
	power.unknown_152C = 2;
	power.unknown_1530 = 3;
	power.unknown_1534 = 4;
	power.unknown_bool_1538 = true;
	TabClass & tab = TabClass::Instance;
	tab.SidebarNeedsRedraw = false;
	tab.unknown_bool_5514 = true;
	tab.unknown_bool_5515 = true;
	tab.ActiveTabIndex = 2;
	tab.unknown_53A0 = 7;
	for (StripClass & strip : tab.Tabs) {
		strip.TopRowIndex = 4;
		strip.CameoCount = 3;
	}
	tab.IsSidebarActive = true;
	tab.ThumbActive = false;

	unsigned const before = SystemTimer::GetTime();
	tab.Init_Clear();
	unsigned const after = SystemTimer::GetTime();
	Check("init clear: the display layer's first", idle == 3);
	Check("init clear: the radar's state", radar.unknown_14AC == 0 && radar.unknown_14B0 == 0
		&& !radar.unknown_bool_14BC && !radar.unknown_bool_14BD && radar.unknown_14FC == 0 && !radar.IsAvailableNow);
	Check("init clear: the radar's redraw", radar.unknown_bool_14D9 && radar.unknown_cells_1224.Count == 0
		&& radar.unknown_points_125C.Count == 0);
	Check("init clear: the power's", power.PowerOutput == -1 && power.PowerDrain == -1 && power.unknown_151C == 0
		&& power.unknown_152C == 0 && power.unknown_1530 == 0 && power.unknown_1534 == 0 && !power.unknown_bool_1538);
	auto const started = [&](CDTimerClass const & timer, int clock) {
		return static_cast<unsigned>(timer.StartTime) >= before && static_cast<unsigned>(timer.StartTime) <= after
			&& timer.TimeLeft == 0 && timer.Clock == clock;
	};
	Check("init clear: the power's timers (their clock words kept)", started(power.unknown_timer_1510, 2)
		&& started(power.unknown_timer_1520, 5));
	Check("init clear: the sidebar's", tab.SidebarNeedsRedraw && !tab.unknown_bool_5514 && !tab.unknown_bool_5515
		&& tab.ActiveTabIndex == 0 && tab.unknown_53A0 == 0);
	bool strips = true;
	for (StripClass & strip : tab.Tabs) {
		strips = strips && strip.TopRowIndex == 0 && strip.CameoCount == 0;
	}
	Check("init clear: every strip", strips);
	Check("init clear: the sidebar hidden (slot 54)", !tab.IsSidebarActive);

	ZBuffer::Instance = savedDepth;
	ABuffer::Instance = savedAlpha;
	depth.ReleaseSurface();
	alpha.ReleaseSurface();
}

void TestSlotCount()
{
	RectangleStruct * const savedPieces[3] = {TabClass::unknown_B0FC60, TabClass::unknown_B0FC68,
		TabClass::unknown_B0FC6C};
	RectangleStruct pieces[3] = {{80, 500, 20, 30}, {100, 500, 40, 30}, {700, 500, 10, 30}};
	TabClass::unknown_B0FC60 = &pieces[0];
	TabClass::unknown_B0FC68 = &pieces[1];
	TabClass::unknown_B0FC6C = &pieces[2];
	TabClass::SetCommandBarSlotCount(3);
	Check("slot count: three", TabClass::CommandBarSlotCount == 3 && TabClass::CommandBarStartX == 700 - 3 * 40);
	TabClass::SetCommandBarSlotCount(20);
	Check("slot count: not left of the thumb", TabClass::CommandBarSlotCount == 20 && TabClass::CommandBarStartX == 100);
	TabClass::unknown_B0FC60->X = 90;
	TabClass::SetCommandBarSlotCount(15); // 700 - 600 = 100 <= 110
	Check("slot count: the thumb's right edge", TabClass::CommandBarStartX == 110);
	TabClass::unknown_B0FC60 = savedPieces[0];
	TabClass::unknown_B0FC68 = savedPieces[1];
	TabClass::unknown_B0FC6C = savedPieces[2];
}

void TestSpecialDialog()
{
	int const savedMode = SessionClass::Instance.GameMode;
	int const savedDialog = Game::SpecialDialog;
	Game::SpecialDialog = 0;
	SessionClass::Instance.GameMode = 0;
	TabClass::Instance.Special_Dialog();
	Check("special dialog: not in a campaign", Game::SpecialDialog == 0);
	SessionClass::Instance.GameMode = 3;
	TabClass::Instance.Special_Dialog();
	Check("special dialog: 8", Game::SpecialDialog == 8);
	SessionClass::Instance.GameMode = savedMode;
	Game::SpecialDialog = savedDialog;
}

void TestArt()
{
	W15aVideo::Stage stage;
	static ScenarioClass theScenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &theScenario;
	Surface * const savedPrimary = DSurface::Primary;
	static BSurface primary(16, 16);
	DSurface::Primary = &primary;
	static BytePalette sidebarPalette;
	static BytePalette observerPalette;
	BytePalette * const savedSidebarPalette = OwnerDraw::SidebarPalette;
	BytePalette * const savedObserverPalette = OwnerDraw::ObserverPalette;
	OwnerDraw::SidebarPalette = &sidebarPalette;   // 0xB0FBE4, which 0x72F4A0 answers
	OwnerDraw::ObserverPalette = &observerPalette; // 0xB0FBFC, which 0x72F4E0 answers
	RectangleStruct * const savedPieces[3] = {TabClass::unknown_B0FC60, TabClass::unknown_B0FC68,
		TabClass::unknown_B0FC6C};
	RectangleStruct pieces[3] = {{80, 500, 20, 30}, {100, 500, 40, 30}, {700, 500, 10, 30}};
	TabClass::unknown_B0FC60 = &pieces[0];
	TabClass::unknown_B0FC68 = &pieces[1];
	TabClass::unknown_B0FC6C = &pieces[2];
	RectangleStruct * const savedStrip = DisplayClass::BottomStripRect;
	RectangleStruct strip{0, 568, 632, 32};
	DisplayClass::BottomStripRect = &strip;
	int animation = 0;
	void * const savedAnimation = TabClass::unknown_B0FA68;
	TabClass::unknown_B0FA68 = &animation;
	ColorStruct const savedColor = TabClass::unknown_B0FA1C;
	TabClass::unknown_B0FA1C = ColorStruct{0x40, 0x80, 0xC0};

	// The art the first dispose finds: blocks of their own and borrowed.
	SHPStruct * const powerBar = OwnBlock();
	PowerClass::PowerBarShape = powerBar;
	PowerClass::PowerBarShapeOwned = true;
	RadarClass::DiplomacyButtonShape = OwnBlock();
	RadarClass::DiplomacyButtonShapeOwned = true;
	static SHPStruct borrowed{};
	RadarClass::OptionsButtonShape = &borrowed;
	RadarClass::OptionsButtonShapeOwned = false;
	void * const side2 = OwnBlock();
	SidebarClass::GDIShapes[1] = side2;
	SidebarClass::ArtOwned[1] = true;
	SidebarClass::unknown_B0B480 = OwnBlock();
	SidebarClass::ArtOwned[6] = true;
	SidebarClass::ObserverShapes[4] = OwnBlock();
	SidebarClass::ObserverShapeOwned[4] = true;
	SidebarClass::ObserverShapes[9] = &borrowed;
	SidebarClass::ObserverShapeOwned[9] = false;
	TabClass::CommandButtonShapes[5] = OwnBlock();
	TabClass::CommandButtonShapeOwned[5] = true;
	TabClass::CommandButtonShapes[6] = &borrowed;
	TabClass::CommandButtonShapeOwned[6] = false;
	InitialValues::g_b07df8.ShapeButtonClass::SetShape(OwnBlock(), 0, 0);
	InitialValues::g_b07df8.SetLoadedStatus(true);
	SidebarClass::TabButtons[1].ShapeButtonClass::SetShape(&borrowed, 0, 0);
	SidebarClass::TabButtons[1].SetLoadedStatus(false);

	TabClass::Instance.DisposeOfArt();
	Check("dispose: the command buttons forgotten", TabClass::CommandButtonShapes[5] == nullptr
		&& !TabClass::CommandButtonShapeOwned[5] && TabClass::CommandButtonShapes[6] == nullptr);
	Check("dispose: the sidebar's art (the pointers kept)", SidebarClass::GDIShapes[1] == side2 && !SidebarClass::ArtOwned[1]
		&& !SidebarClass::ArtOwned[6] && !SidebarClass::ObserverShapeOwned[4]
		&& SidebarClass::ObserverShapes[9] == &borrowed);
	Check("dispose: the sidebar's buttons (a borrowed shape kept)", InitialValues::g_b07df8.ShapeData == nullptr
		&& !InitialValues::g_b07df8.IsShapeLoaded && SidebarClass::TabButtons[1].ShapeData == &borrowed);
	Check("dispose: the power bar (the pointer kept)", PowerClass::PowerBarShape == powerBar
		&& !PowerClass::PowerBarShapeOwned);
	Check("dispose: the radar's buttons forgotten", RadarClass::DiplomacyButtonShape == nullptr
		&& !RadarClass::DiplomacyButtonShapeOwned && RadarClass::OptionsButtonShape == nullptr);
	Check("dispose: the shapes not owned untouched", borrowed.Width == 0);

	// The loose files: some of the art, the rest missing.
	mkdir("w18g_layerart.d", 0755);
	if (chdir("w18g_layerart.d") != 0) {
		Check("cannot enter w18g_layerart.d", false);
		return;
	}
	WriteShape("DIPLOBTN.SHP", 40, 20);
	WriteShape("OPTBTN.SHP", 30, 10);
	WriteShape("POWERP.SHP", 12, 300);
	WriteShape("GCLOCK2.SHP", 60, 48);
	WriteShape("SELL.SHP", 25, 15);
	WriteShape("TAB02.SHP", 26, 16);
	WriteShape("R-UP.SHP", 27, 17);
	WriteShape("SIDE2.SHP", 168, 100);
	WriteShape("ADDON.SHP", 168, 20);
	WriteShape("OBSYURI.SHP", 120, 30);
	WriteShape("YRII.SHP", 20, 14);
	WriteShape("Button00.SHP", 32, 24);
	WriteShape("Button07.SHP", 33, 25);

	// An owned block left from before: the dispose first frees it.
	TabClass::CommandButtonShapes[5] = OwnBlock();
	TabClass::CommandButtonShapeOwned[5] = true;
	ConvertClass * const oldSidebarDrawer = FileSystem::SIDEBAR_PAL;
	ConvertClass * const oldObserverDrawer = FileSystem::OBSERVER_PAL;
	theScenario.PlayerSideIndex = 0;
	RadarClass & radar = RadarClass::Instance;
	radar.unknown_11E4 = 0;
	radar.unknown_11E8 = 0x10;
	radar.unknown_1208 = 0;
	TabClass::SetCommandBarSlotCount(20); // the start then not held right of the thumb
	TabClass::Instance.TabData.LastValue = 77;
	TabClass::Instance.Load_Command_Bar();

	// The radar's layout for side 0 and its buttons.
	Check("house: the radar's left edge", radar.unknown_11F0 == (0xA8 - 0x90) / 2 + 4
		&& RTacticalClass::Instance.X == 16);
	Check("house: the button places (side 0)", RadarClass::DiplomacyButtonPlace.X == 11
		&& RadarClass::DiplomacyButtonPlace.Y == 20 && RadarClass::OptionsButtonPlace.X == 0x53
		&& RadarClass::OptionsButtonPlace.Y == 20);
	Check("house: the radar's buttons", RadarClass::DiplomacyButtonShape != nullptr
		&& RadarClass::DiplomacyButtonShape->Width == 40 && !RadarClass::DiplomacyButtonShapeOwned
		&& RadarClass::DiplomacyButtonSize.X == 40 && RadarClass::DiplomacyButtonSize.Y == 20
		&& RadarClass::OptionsButtonSize.X == 30 && RadarClass::OptionsButtonSize.Y == 10);
	Check("house: the radar's animation and colour", RadarClass::AnimationShape == &animation
		&& radar.unknown_1208 == Drawing::RGB_To_Int(0x40, 0x80, 0xC0));
	Check("house: the power bar", PowerClass::PowerBarShape != nullptr && PowerClass::PowerBarShape->Height == 300
		&& !PowerClass::PowerBarShapeOwned);
	// The sidebar's.
	Check("house: the drawers made anew", FileSystem::SIDEBAR_PAL != nullptr && FileSystem::SIDEBAR_PAL != oldSidebarDrawer
		&& FileSystem::OBSERVER_PAL != nullptr && FileSystem::OBSERVER_PAL != oldObserverDrawer);
	Check("house: the clock", FileSystem::GCLOCK2_SHP != nullptr && FileSystem::GCLOCK2_SHP->Width == 60);
	ShapeButtonClass const & sell = InitialValues::g_b07df8;
	Check("house: the sell button", sell.ShapeData != nullptr && sell.ShapeData->Width == 25 && !sell.IsShapeLoaded
		&& sell.Drawer == FileSystem::SIDEBAR_PAL);
	Check("house: the repair button without its file", InitialValues::SidebarClass_ToggleRepairButton.ShapeData == nullptr
		&& InitialValues::SidebarClass_ToggleRepairButton.Drawer == FileSystem::SIDEBAR_PAL);
	Check("house: the third tab", SidebarClass::TabButtons[2].ShapeData != nullptr
		&& SidebarClass::TabButtons[2].ShapeData->Width == 26 && SidebarClass::TabButtons[0].ShapeData == nullptr
		&& SidebarClass::TabButtons[2].Drawer == FileSystem::SIDEBAR_PAL);
	Check("house: the scroll buttons", InitialValues::g_b0b328.ShapeData == nullptr
		&& InitialValues::g_b0b408.ShapeData != nullptr && InitialValues::g_b0b408.ShapeData->Width == 27);
	Check("house: the side pieces", SidebarClass::GDIShapes[0] == nullptr && SidebarClass::GDIShapes[1] != nullptr
		&& static_cast<SHPStruct *>(SidebarClass::GDIShapes[1])->Width == 168 && SidebarClass::GDIShapes[2] == nullptr
		&& SidebarClass::unknown_B0B474 != nullptr && !SidebarClass::ArtOwned[1]);
	Check("house: the observer's pictures", SidebarClass::ObserverShapes[2] != nullptr
		&& SidebarClass::ObserverShapes[2]->Width == 120 && SidebarClass::ObserverShapes[14] != nullptr
		&& SidebarClass::ObserverShapes[14]->Width == 20 && SidebarClass::ObserverShapes[0] == nullptr
		&& SidebarClass::ObserverShapes[4] == nullptr);
	// The command bar's.
	Check("house: the command buttons", TabClass::CommandButtonShapes[0] != nullptr
		&& TabClass::CommandButtonShapes[7] != nullptr && TabClass::CommandButtonShapes[7]->Width == 33
		&& TabClass::CommandButtonShapes[1] == nullptr && TabClass::CommandButtonShapes[5] == nullptr
		&& !TabClass::CommandButtonShapeOwned[5]);
	Check("house: the first button's size", TabClass::CommandButtonWidth == 32 && TabClass::CommandButtonHeight == 24);
	Check("house: the bar's start (not held right of the thumb)", TabClass::CommandBarStartX == 700 - 20 * 40);
	Check("house: the steps", TabClass::unknown_B0CD10 == 8 && TabClass::CommandButtonStep == 40
		&& TabClass::CommandButtonY == 568);
	Check("house: the credits counter", TabClass::Instance.TabData.LastValue == 0);

	// Another side: the second layout.
	theScenario.PlayerSideIndex = 2;
	radar.unknown_11E4 = 100;
	radar.unknown_11E8 = 200;
	PowerClass::Instance.Init_For_House();
	Check("house: the radar's left edge (side 2)", radar.unknown_11F0 == (0xA8 - 0x91) / 2 + 5);
	Check("house: the button places (side 2)", RadarClass::DiplomacyButtonPlace.X == 114
		&& RadarClass::DiplomacyButtonPlace.Y == 205 && RadarClass::OptionsButtonPlace.X == 100 + 0x56
		&& RadarClass::OptionsButtonPlace.Y == 205);
	// The radar's dispose went through the whole map object first: the
	// command buttons are gone.
	Check("house: the whole art disposed first", TabClass::CommandButtonShapes[0] == nullptr);

	// Without the files (and an empty cache): no shapes, the sizes 0. The
	// executable reads the missing button shapes' sizes (a fault), so only
	// with the fixes.
	MixFileClass::DestroyCache();
	for (char const * name : {"DIPLOBTN.SHP", "OPTBTN.SHP", "POWERP.SHP", "GCLOCK2.SHP", "SELL.SHP", "TAB02.SHP",
			 "R-UP.SHP", "SIDE2.SHP", "ADDON.SHP", "OBSYURI.SHP", "YRII.SHP", "Button00.SHP", "Button07.SHP"}) {
		RawFileClass(name).DeleteFile();
	}
	if constexpr (Fixes::Enabled) {
		TabClass::Instance.Load_Command_Bar();
		Check("house: no files", RadarClass::DiplomacyButtonShape == nullptr && RadarClass::DiplomacyButtonSize.X == 0
			&& RadarClass::OptionsButtonSize.Y == 0 && TabClass::CommandButtonShapes[0] == nullptr
			&& TabClass::CommandButtonWidth == 0 && TabClass::CommandButtonHeight == 0
			&& TabClass::unknown_B0CD10 == 40 && TabClass::CommandButtonStep == 40);
	}
	if (chdir("..") == 0) {
		rmdir("w18g_layerart.d");
	}

	TabClass::Instance.DisposeOfArt();
	TabClass::unknown_B0FA1C = savedColor;
	TabClass::unknown_B0FA68 = savedAnimation;
	DisplayClass::BottomStripRect = savedStrip;
	TabClass::unknown_B0FC60 = savedPieces[0];
	TabClass::unknown_B0FC68 = savedPieces[1];
	TabClass::unknown_B0FC6C = savedPieces[2];
	DSurface::Primary = savedPrimary;
	OwnerDraw::SidebarPalette = savedSidebarPalette;
	OwnerDraw::ObserverPalette = savedObserverPalette;
	ScenarioClass::Instance = savedScenario;
}

void TestCenterView()
{
	// SetTacticalPosition (0x6D6070, separately verified) on a twin of the
	// view is what the slot must have done.
	static TacticalClass tactical{};
	static TacticalClass twin{};
	TacticalClass * const savedTactical = TacticalClass::Instance;
	TacticalClass::Instance = &tactical;
	CoordStruct const where{256 * 20, 256 * 30, 0};
	RadarClass::Instance.CenterView(&where);
	twin.SetTacticalPosition(&where);
	Check("center view: the view's place", tactical.TacticalCoord1.X == twin.TacticalCoord1.X
		&& tactical.TacticalCoord1.Y == twin.TacticalCoord1.Y && tactical.TacticalCoord2.X == twin.TacticalCoord2.X
		&& tactical.TacticalCoord2.Y == twin.TacticalCoord2.Y && tactical.Redrawing);
	TacticalClass::Instance = savedTactical;
}

} // namespace

int main()
{
	TestOneTime();
	TestInitClear();
	TestSlotCount();
	TestSpecialDialog();
	TestArt();
	TestCenterView();
	if (failures == 0) {
		std::printf("w18g_layerart: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
