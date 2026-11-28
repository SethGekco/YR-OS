// The sidebar strip drawn (wave 15b, upper range): StripClass::Draw, the
// cameo name under a cameo (StripClass::DrawCameoName) and the Yuri flag's
// drawer getter, on the wave 10a world. Expected values by hand from the
// disassembly. The pictures are ShapeSpy sprites on a spied sidebar
// surface (each call one run, read back with its shape, frame, pixel and
// the palette entry its flags picked); the texts are read from the
// surface's pixels, in a made-up font: every letter glyph 1 (5 wide, 10
// pixels set), every digit glyph 2 (3 wide, 8 pixels), one pixel between
// glyphs, LineHeight 4. The pixel format is 5-6-5: the tab bar's text
// colour (0, 0, 255) packs as 0x001F, the DarkRed scheme (hue 0,
// saturation 255, value 255) as 0xF800 and the white scheme (value 255
// alone) as 0xFFFF. Not exercised: a cameo the player's CanBuild calls
// TemporarilyUnbuildable (the same darkening as the build limit's).
// VERIFIES 0x6A9540
// VERIFIES 0x6AC480
// VERIFIES 0x72F4D0
#include "w10a_world.h"
#include "runtime/fixes.h"
#include "w12u_shapespy.h"
#include "w15a_ownedfont.h"

#include "bitfont/bitfont.h"
#include "buildingtype/buildingtypeclass.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "graphics/sidebarpalette.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "text/stringtable.h"
#include "ui/ownerdraw.h"
#include "unittype/unittypeclass.h"

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace W10a;

namespace {

using ShapeSpy::Drawn;
using ShapeSpy::Sprite;

unsigned short const Bar = 0x001F;
unsigned short const Red = 0xF800;
unsigned short const White = 0xFFFF;

// A unit type whose factory building (slot 37) is given, the questions
// recorded.
struct TestUnitType : UnitTypeClass
{
	BuildingClass * FindFactory(bool allowOccupied, bool requirePower, bool requireCanBuild,
		HouseClass const * house) const override
	{
		++Asked;
		LastFlags = (allowOccupied ? 1 : 0) | (requirePower ? 2 : 0) | (requireCanBuild ? 4 : 0);
		LastHouse = house;
		return Factory;
	}
	BuildingClass * Factory = nullptr;
	mutable int Asked = 0;
	mutable int LastFlags = 0;
	mutable HouseClass const * LastHouse = nullptr;
};

struct TestBuildingType : BuildingTypeClass
{
	BuildingClass * FindFactory(bool, bool, bool, HouseClass const *) const override
	{
		++Asked;
		return nullptr;
	}
	mutable int Asked = 0;
};

// The labels the strip asks for, in the table's (case-blind) order.
struct Strings
{
	Strings()
	{
		static char const * const names[7] = {"GUI:ObsCredits", "GUI:ObsKills", "GUI:ObsRank", "GUI:ObsUnits",
			"TXT_HOLD", "TXT_READY", "TXT_UNRANKED"};
		static WideChar credits[] = u"C%s";
		static WideChar kills[] = u"K%s";
		static WideChar rank[] = u"R%s";
		static WideChar units[] = u"U%s";
		static WideChar hold[] = u"HOLD";
		static WideChar ready[] = u"READY";
		static WideChar unranked[] = u"UNRANKED";
		static WideChar * values[7] = {credits, kills, rank, units, hold, ready, unranked};
		static char * extras[7] = {};
		for (int i = 0; i < 7; ++i) {
			std::strcpy(Labels[i].Name, names[i]);
			Labels[i].NumValues = 1;
			Labels[i].FirstValueIndex = i;
		}
		StringTable::Labels = Labels;
		StringTable::LabelCount = 7;
		StringTable::Values = values;
		StringTable::ExtraValues = extras;
	}
	~Strings()
	{
		StringTable::Labels = nullptr;
		StringTable::LabelCount = 0;
		StringTable::Values = nullptr;
		StringTable::ExtraValues = nullptr;
	}
	CSFLabel Labels[7] = {};
};

// The font: glyph 1 (5 wide, 10 pixels), glyph 2 (3 wide, 8).
unsigned char bitmaps[2 * 4] = {
	5, 0xA8, 0x50, 0xF8,
	3, 0xE0, 0xA0, 0xE0,
};
std::vector<unsigned short> symbols(0x10000, 0);
BitFont::InternalData fontData{};

void Make_Font(BitFont & font)
{
	fontData.SymbolDataSize = 4;
	fontData.FontHeight = 3;
	fontData.SymbolTable = symbols.data();
	fontData.Bitmaps = bitmaps;
	for (int c = u'A'; c <= u'Z'; ++c) {
		symbols[static_cast<std::size_t>(c)] = 1;
	}
	for (int c = u'0'; c <= u'9'; ++c) {
		symbols[static_cast<std::size_t>(c)] = 2;
	}
	W15aFont::Own(font, fontData, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.GlyphRowBytes = 1;
	font.LineHeight = 4;
	font.TabWidth = 8;
	font.CharSpacing = 1;
	font.Color = 0x1234;
}

// The runs drawn on the spy's screen, in order.
std::vector<Drawn> On(ShapeSpy::Spy & spy)
{
	std::vector<Drawn> on;
	for (Drawn const & drawn : spy.Draws()) {
		if (drawn.Target != nullptr) {
			on.push_back(drawn);
		}
	}
	return on;
}

// A run of `sprite`'s frame `frame` from pixel (x, y) (every piece is
// drawn from its corner), through `palette` with the entry `flags` pick.
bool Is(Drawn const & drawn, Sprite & sprite, int frame, int x, int y, ShapeSpy::Palette & palette, unsigned flags)
{
	return drawn.Shape == sprite.Get() && drawn.Frame == frame && drawn.Pixel.X == x && drawn.Pixel.Y == y
		&& drawn.Convert == palette.Get() && drawn.Entry == palette.EntryFor(flags);
}

unsigned short * Pixels(ShapeSpy::Spy & spy)
{
	return static_cast<unsigned short *>(spy.Screen.Buffer.Block);
}

void Blank(ShapeSpy::Spy & spy)
{
	std::memset(spy.Screen.Buffer.Block, 0, ShapeSpy::Spy::Width * ShapeSpy::Spy::Height * 2);
}

// The pixels of `colour` within (x, y, width, height).
int Count(ShapeSpy::Spy & spy, unsigned short colour, int x, int y, int width, int height)
{
	int n = 0;
	for (int row = y; row < y + height; ++row) {
		for (int column = x; column < x + width; ++column) {
			n += Pixels(spy)[row * ShapeSpy::Spy::Width + column] == colour;
		}
	}
	return n;
}

int CountAll(ShapeSpy::Spy & spy, unsigned short colour)
{
	return Count(spy, colour, 0, 0, ShapeSpy::Spy::Width, ShapeSpy::Spy::Height);
}

unsigned short At(ShapeSpy::Spy & spy, int x, int y)
{
	return Pixels(spy)[y * ShapeSpy::Spy::Width + x];
}

void SetCameo(BuildType & slot, AbstractType kind, int index, unsigned state, FactoryClass * factory = nullptr)
{
	slot = BuildType{};
	slot.ItemType = kind;
	slot.ItemIndex = index;
	slot.unknown_10 = state;
	slot.CurrentFactory = factory;
}

struct Fixture
{
	ShapeSpy::Spy side;
	ShapeSpy::Palette cameoPal;
	ShapeSpy::Palette sidebarPal;
	ShapeSpy::Palette observerPal;
	ShapeSpy::Palette yuriPal;
	Sprite tankArt{60, 48, 1, 2};
	Sprite wallArt{60, 48, 1, 3};
	Sprite nukeArt{60, 48, 1, 4};
	Sprite darken{60, 48, 1, 5};
	Sprite clock{60, 48, 60, 1};
	Sprite sovietBack{160, 100, 1, 6};
	Sprite yuriFlag{30, 20, 1, 7};
	Sprite usaFlag{30, 20, 1, 8};
	BitFont font;
	Strings strings;
};

void TestCameos(World & world, Fixture & f)
{
	ShapeSpy::Spy & side = f.side;
	// The layout: two rows ((133 - 0 - 0x1A - 7 + 0) / 50) of two cameos,
	// 70 apart, 50 down; the strip at (100, 200) shows (100, 201),
	// (170, 201), (100, 251), (170, 251).
	DSurface::SidebarBounds = RectangleStruct{0, 0, 168, 133};
	SidebarClass::StripTop = 0;
	world.Scenario.PlayerSideIndex = 0;
	SidebarClass::CameoColumnSpacing = 70;
	SidebarClass::CameoRowSpacing = 50;
	StripClass::HideName = false;
	static StripClass strip;
	strip.Location = Point2D{100, 200};
	strip.Index = 1;
	strip.TopRowIndex = 0;
	strip.unknown_4C = 77;
	strip.unknown_50 = 0;

	// The types: a tank, a null unit type after it, a wall (a building)
	// and a nuke.
	TestUnitType * const tank = new TestUnitType;
	tank->UIName = u"T";
	tank->Cameo = f.tankArt.Get();
	tank->Unbuildable = true; // CanBuild answers Unbuildable, not "for now"
	tank->BuildLimit = 10;
	int const tankIndex = UnitTypeClass::Array.Count;
	tank->ArrayIndex = tankIndex; // the build limit counts by it
	UnitTypeClass::Array.AddItem(tank);
	UnitTypeClass::Array.AddItem(nullptr);
	TestBuildingType * const wall = new TestBuildingType;
	wall->UIName = u"W";
	wall->Cameo = f.wallArt.Get();
	int const wallIndex = BuildingTypeClass::Array.Count;
	BuildingTypeClass::Array.AddItem(wall);
	SuperWeaponTypeClass * const nuke = new SuperWeaponTypeClass;
	nuke->UIName = u"N";
	nuke->SidebarImage = f.nukeArt.Get();
	nuke->RechargeTime = 100;
	int const nukeIndex = SuperWeaponTypeClass::Array.Count;
	SuperWeaponTypeClass::Array.AddItem(nuke);

	static HouseClass player;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass * const savedObserver = HouseClass::Observer;
	HouseClass::CurrentPlayer = &player;
	HouseClass::Observer = nullptr;
	SuperClass weapon{};
	weapon.CustomChargeTime = -1;
	weapon.Type = nuke;
	weapon.Owner = &player;
	weapon.IsPresent = true;
	weapon.IsReady = true;
	for (int i = 0; i <= nukeIndex; ++i) {
		player.Supers.AddItem(&weapon);
	}

	FactoryClass factory;
	factory.Production.Value = 10;
	factory.Production.Rate = 0;
	factory.QueuedObjects.AddItem(tank);
	factory.QueuedObjects.AddItem(tank);
	player.Primary_ForVehicles = &factory;
	int fakeBuilding = 0;
	tank->Factory = reinterpret_cast<BuildingClass *>(&fakeBuilding);

	// Slot 0: the tank, its factory not done (10 of the way; the slot's
	// own 30 in state 1: the clock halfway, frame (10 + 30) / 2 + 1); the
	// factory has no rate: on hold. The primary factory holds two tanks.
	SetCameo(strip.Cameos[0], AbstractType::UnitType, tankIndex, 1, &factory);
	strip.Cameos[0].Progress.Value = 30;
	// Slot 1: the wall, no factory, state 0: a building while a cameo is
	// being built: darkened (its factory building is not asked).
	SetCameo(strip.Cameos[1], AbstractType::BuildingType, wallIndex, 0);
	// Slot 2: the nuke, ready: no clock, "READY".
	SetCameo(strip.Cameos[2], AbstractType::Special, nukeIndex, 0);
	strip.Cameos[3] = BuildType{};
	strip.CameoCount = 3;

	// The guards: not allowed, or nothing to redraw and not forced.
	strip.AllowedToDraw = false;
	strip.NeedsRedraw = true;
	side.Clear();
	strip.Draw(true);
	Check("guard: not allowed", On(side).empty() && strip.NeedsRedraw && strip.unknown_50 == 0);
	strip.AllowedToDraw = true;
	strip.NeedsRedraw = false;
	SidebarClass::ActiveStripChanged = false;
	strip.Draw(false);
	Check("guard: nothing to redraw", On(side).empty() && strip.unknown_50 == 0 && !SidebarClass::ActiveStripChanged);

	// Forced, the names off.
	Blank(side);
	side.Clear();
	strip.Draw(true);
	std::vector<Drawn> drawn = On(side);
	Check("forced: five pictures", drawn.size() == 5);
	if (drawn.size() == 5) {
		Check("forced: the tank", Is(drawn[0], f.tankArt, 0, 100, 201, f.cameoPal, 0x400));
		Check("forced: the tank's clock, halfway to the slot's progress", Is(drawn[1], f.clock, 21, 100, 201, f.sidebarPal, 0x404));
		Check("forced: the wall", Is(drawn[2], f.wallArt, 0, 170, 201, f.cameoPal, 0x400));
		Check("forced: the wall darkened", Is(drawn[3], f.darken, 0, 170, 201, f.sidebarPal, 0x401));
		Check("forced: the nuke, no clock", Is(drawn[4], f.nukeArt, 0, 100, 251, f.cameoPal, 0x400));
	}
	Check("forced: the redraw done", !strip.NeedsRedraw && SidebarClass::ActiveStripChanged && strip.unknown_50 == 77);
	Check("forced: the tank's factory building asked (1, 1, 1, the player)", tank->Asked == 1 && tank->LastFlags == 7
		&& tank->LastHouse == &player && wall->Asked == 0);
	// The count "2" (one digit) right-aligned at (160, 202); "HOLD" left
	// at (102, 202) beside it; "READY" centred at (130, 252).
	Check("forced: the count", Count(side, Bar, 150, 202, 10, 4) == 8);
	Check("forced: on hold, beside the count", Count(side, Bar, 100, 202, 40, 4) == 40);
	Check("forced: the nuke ready", Count(side, Bar, 100, 252, 60, 4) == 50);
	Check("forced: no other text", CountAll(side, Bar) == 98 && CountAll(side, Red) == 0);

	// Not forced, asked for: the tank (being built) and the nuke draw, the
	// wall (state 0) does not.
	strip.NeedsRedraw = true;
	side.Clear();
	strip.Draw(false);
	drawn = On(side);
	Check("asked: the tank and the nuke", drawn.size() == 3 && Is(drawn[0], f.tankArt, 0, 100, 201, f.cameoPal, 0x400)
		&& Is(drawn[2], f.nukeArt, 0, 100, 251, f.cameoPal, 0x400));

	// The names on: in DarkRed under each cameo drawn (one line: at the
	// cameo's Y plus 36).
	alignas(ColorScheme) static unsigned char redStorage[sizeof(ColorScheme)];
	alignas(ColorScheme) static unsigned char whiteStorage[sizeof(ColorScheme)];
	ColorScheme * const darkRed = reinterpret_cast<ColorScheme *>(redStorage);
	ColorScheme * const white = reinterpret_cast<ColorScheme *>(whiteStorage);
	static char redName[] = "DarkRed";
	static char whiteName[] = "White";
	darkRed->ID = redName;
	darkRed->ShadeCount = 1;
	darkRed->BaseColor = ColorStruct{0, 255, 255};
	white->ID = whiteName;
	white->ShadeCount = 1;
	white->BaseColor = ColorStruct{0, 0, 255};
	ColorScheme * lent[1] = {white};
	StripClass::HideName = true;
	if constexpr (Fixes::Enabled) {
		// FIX CameoNameNoScheme (the executable reads the null scheme).
		LentArray<ColorScheme *> schemes(ColorScheme::Array, lent, 1);
		Blank(side);
		strip.Draw(true);
		Check("names: no DarkRed scheme, none (FIX)", CountAll(side, Red) == 0);
	}
	ColorScheme * lent2[2] = {white, darkRed};
	LentArray<ColorScheme *> schemes(ColorScheme::Array, lent2, 2);
	Blank(side);
	strip.Draw(true);
	Check("names: under the tank", Count(side, Red, 100, 237, 60, 4) == 10);
	Check("names: under the wall", Count(side, Red, 170, 237, 60, 4) == 10);
	Check("names: under the nuke", Count(side, Red, 100, 287, 60, 4) == 10 && CountAll(side, Red) == 30);
	// DrawCameoName directly: a null name, or the names hidden: nothing.
	Blank(side);
	RectangleStruct const whole{0, 0, 1024, 768};
	Point2D const there{10, 10};
	StripClass::DrawCameoName(nullptr, &there, &whole, 60);
	StripClass::HideName = false;
	StripClass::DrawCameoName(u"T", &there, &whole, 60);
	Check("name: none", CountAll(side, Red) == 0);
	// Wrapped at the width: two lines that end where one would (the first
	// from Y - 4).
	StripClass::HideName = true;
	StripClass::DrawCameoName(u"T T", &there, &whole, 6);
	Check("name: two lines up from the bottom", Count(side, Red, 10, 6, 10, 4) == 10 && Count(side, Red, 10, 10, 10, 4) == 10
		&& CountAll(side, Red) == 20);
	StripClass::HideName = false;

	// The mouse over the tank's button (strip 1's first: 60): its frame in
	// the bar's colour; not while input is locked.
	SelectClass::Buttons[60].IsMouseOver = true;
	Blank(side);
	strip.Draw(true);
	// The top corners are under the count's and the hold text's boxes,
	// dimmed after the frame was drawn.
	Check("hover: the frame", At(side, 140, 201) == Bar && At(side, 100, 248) == Bar && At(side, 159, 248) == Bar
		&& At(side, 100, 230) == Bar && At(side, 159, 230) == Bar);
	Check("hover: the boxes over its top corners", At(side, 100, 201) != Bar && At(side, 159, 201) != Bar);
	Unsorted::UserInputLocked = true;
	Blank(side);
	strip.Draw(true);
	Check("hover: input locked, none", At(side, 140, 201) == 0 && At(side, 159, 248) == 0);
	Unsorted::UserInputLocked = false;
	SelectClass::Buttons[60].IsMouseOver = false;

	// Flashing: frames 9 to 15 of every 16 until FlashEndFrame, over an
	// empty slot too (slot 3).
	strip.Cameos[3].FlashEndFrame = 200;
	Unsorted::CurrentFrame = 105;
	side.Clear();
	strip.Draw(true);
	drawn = On(side);
	Check("flash: over the empty slot", drawn.size() == 6 && Is(drawn[5], f.darken, 0, 170, 251, f.sidebarPal, 0x404));
	Unsorted::CurrentFrame = 104;
	side.Clear();
	strip.Draw(true);
	Check("flash: frame 8 of 16, none", On(side).size() == 5);
	Unsorted::CurrentFrame = 200;
	side.Clear();
	strip.Draw(true);
	Check("flash: over", On(side).size() == 5);
	Unsorted::CurrentFrame = 100;
	strip.Cameos[3].FlashEndFrame = 0;

	// The nuke charging: its clock at its stage (half of 54 charged, frame
	// 28), no text; the factory done: "READY", no clock, no hold.
	weapon.IsReady = false;
	weapon.RechargeTimer.StartTime = 50;
	weapon.RechargeTimer.TimeLeft = 100;
	factory.SpecialItem = 3;
	factory.Production.Value = FactoryClass::StepCount;
	Blank(side);
	side.Clear();
	strip.Draw(true);
	drawn = On(side);
	Check("charging: the nuke's clock", drawn.size() == 5 && Is(drawn[4], f.clock, 28, 100, 251, f.sidebarPal, 0x404));
	Check("done: no tank clock", drawn.size() == 5 && Is(drawn[1], f.wallArt, 0, 170, 201, f.cameoPal, 0x400));
	Check("done: READY centred, the count", Count(side, Bar, 100, 252, 60, 4) == 0
		&& Count(side, Bar, 100, 202, 50, 4) == 50 && Count(side, Bar, 150, 202, 10, 4) == 8 && CountAll(side, Bar) == 58);
	factory.SpecialItem = -1;
	factory.Production.Value = 10;
	weapon.IsReady = true;

	// Without factories: the slot's own state, no primary factory (no
	// count). Forced: state 1 the clock at half the slot's progress, state
	// 2 darkened with an empty clock and on hold (centred), state 3 the
	// picture alone, state 0 the picture.
	player.Primary_ForVehicles = nullptr;
	SetCameo(strip.Cameos[0], AbstractType::UnitType, tankIndex, 1);
	strip.Cameos[0].Progress.Value = 7;
	SetCameo(strip.Cameos[1], AbstractType::UnitType, tankIndex, 2);
	SetCameo(strip.Cameos[2], AbstractType::UnitType, tankIndex, 3);
	SetCameo(strip.Cameos[3], AbstractType::UnitType, tankIndex, 0);
	strip.CameoCount = 4;
	Blank(side);
	side.Clear();
	strip.Draw(true);
	drawn = On(side);
	Check("states: seven pictures", drawn.size() == 7);
	if (drawn.size() == 7) {
		Check("state 1: the clock at half its own progress, not darkened", Is(drawn[0], f.tankArt, 0, 100, 201, f.cameoPal, 0x400)
			&& Is(drawn[1], f.clock, 4, 100, 201, f.sidebarPal, 0x404));
		Check("state 2: darkened, an empty clock", Is(drawn[2], f.tankArt, 0, 170, 201, f.cameoPal, 0x400)
			&& Is(drawn[3], f.darken, 0, 170, 201, f.sidebarPal, 0x401) && Is(drawn[4], f.clock, 1, 170, 201, f.sidebarPal, 0x404));
		Check("state 3: no clock", Is(drawn[5], f.tankArt, 0, 100, 251, f.cameoPal, 0x400));
		Check("state 0: the picture", Is(drawn[6], f.tankArt, 0, 170, 251, f.cameoPal, 0x400));
	}
	Check("state 2: on hold, centred", Count(side, Bar, 170, 202, 60, 4) == 40 && CountAll(side, Bar) == 40);
	// Not forced: only state 1 sets the cameo to be drawn.
	strip.NeedsRedraw = true;
	side.Clear();
	strip.Draw(false);
	drawn = On(side);
	Check("states, not forced: state 1 alone", drawn.size() == 2 && Is(drawn[0], f.tankArt, 0, 100, 201, f.cameoPal, 0x400));
	// The tank's factory building is gone: darkened (state 0 keeps it,
	// states 1 and 3 clear it).
	tank->Factory = nullptr;
	side.Clear();
	strip.Draw(true);
	drawn = On(side);
	Check("state 0, no factory building: darkened", drawn.size() == 8 && Is(drawn[6], f.tankArt, 0, 170, 251, f.cameoPal, 0x400)
		&& Is(drawn[7], f.darken, 0, 170, 251, f.sidebarPal, 0x401));
	// At its build limit (two queued at the primary factory, limit 2):
	// darkened as well; the count shows for each.
	tank->Factory = reinterpret_cast<BuildingClass *>(&fakeBuilding);
	tank->BuildLimit = 2;
	player.Primary_ForVehicles = &factory;
	Blank(side);
	side.Clear();
	strip.Draw(true);
	drawn = On(side);
	Check("build limit: darkened", drawn.size() == 8 && Is(drawn[7], f.darken, 0, 170, 251, f.sidebarPal, 0x401));
	Check("build limit: the count", Count(side, Bar, 220, 252, 10, 4) == 8);
	Check("build limit: on hold beside the count", Count(side, Bar, 170, 202, 50, 4) == 40);
	tank->BuildLimit = 10;
	// A null type: the slot draws nothing of it.
	SetCameo(strip.Cameos[3], AbstractType::UnitType, tankIndex + 1, 0);
	side.Clear();
	strip.Draw(true);
	Check("no type: nothing", On(side).size() == 6);

	// unknown_3F: one row more, unknown_4C less CameoRowSpacing (77 - 50)
	// further down.
	strip.unknown_3F = 1;
	SetCameo(strip.Cameos[3], AbstractType::UnitType, tankIndex, 3);
	SetCameo(strip.Cameos[4], AbstractType::UnitType, tankIndex, 3);
	strip.CameoCount = 5;
	side.Clear();
	strip.Draw(true);
	drawn = On(side);
	Check("3F: moved down, a third row", drawn.size() == 8 && Is(drawn[0], f.tankArt, 0, 100, 228, f.cameoPal, 0x400)
		&& Is(drawn[7], f.tankArt, 0, 100, 328, f.cameoPal, 0x400));
	strip.unknown_3F = 0;

	strip.CameoCount = 0;
	HouseClass::CurrentPlayer = savedPlayer;
	HouseClass::Observer = savedObserver;
	player.Primary_ForVehicles = nullptr;
	player.Supers.Clear();
	UnitTypeClass::Array.Count = tankIndex;
	BuildingTypeClass::Array.Count = wallIndex;
	SuperWeaponTypeClass::Array.Count = nukeIndex;
}

void TestObserver(World & world, Fixture & f)
{
	ShapeSpy::Spy & side = f.side;
	DSurface::SidebarBounds = RectangleStruct{0, 0, 168, 133};
	SidebarClass::StripTop = 0;
	world.Scenario.PlayerSideIndex = 0;
	SidebarClass::CameoRowSpacing = 50;
	static StripClass strip;
	strip.Location = Point2D{100, 200};
	strip.AllowedToDraw = true;
	strip.TopRowIndex = 0;
	strip.unknown_4C = 99;
	static HouseClass watcher;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass * const savedObserver = HouseClass::Observer;
	HouseClass::CurrentPlayer = &watcher;
	HouseClass::Observer = &watcher;

	alignas(ColorScheme) static unsigned char whiteStorage[sizeof(ColorScheme)];
	ColorScheme * const white = reinterpret_cast<ColorScheme *>(whiteStorage);
	white->BaseColor = ColorStruct{0, 0, 255};

	static HouseTypeClass yuri;
	yuri.SideIndex = 1;
	yuri.ArrayIndex = 9;
	static HouseClass player;
	player.Type = &yuri;
	std::memset(player.UIName, 0, sizeof player.UIName);
	player.UIName[0] = u'P';
	SidebarClass::ObserverHouses[0] = &player;
	SidebarClass::ObserverHouses[1] = nullptr;
	SidebarClass::ObserverKills[0] = 12;
	SidebarClass::ObserverUnits[0] = 3;
	SidebarClass::ObserverCredits[0] = 4500;
	SidebarClass::ObserverRanks[0] = 0;
	SidebarClass::ObserverColors[0] = white;
	SidebarClass::ObserverRowCount = 2;
	SidebarClass::ObserverShapes[1] = f.sovietBack.Get();
	SidebarClass::ObserverShapes[14] = f.yuriFlag.Get();
	SidebarClass::ObserverShapes[5] = f.usaFlag.Get();
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Internet);
	// The Yuri flag's drawer through its getter.
	OwnerDraw::YuriFlagConvert = f.yuriPal.Get();
	Check("getter: the Yuri flag's drawer", OwnerDraw::GetYuriFlagConvert() == f.yuriPal.Get());

	// One row (two cameo rows): the side's background at (100, 201), the
	// flag 70 right and down through the Yuri drawer, the name at (108,
	// 205) and the four lines 17 apart below it, in white.
	Blank(side);
	side.Clear();
	strip.NeedsRedraw = true;
	strip.Draw(false);
	std::vector<Drawn> drawn = On(side);
	Check("observer: two pictures", drawn.size() == 2);
	if (drawn.size() == 2) {
		Check("observer: the side's background", Is(drawn[0], f.sovietBack, 0, 100, 201, f.observerPal, 0x400));
		Check("observer: the Yuri flag", Is(drawn[1], f.yuriFlag, 0, 170, 271, f.yuriPal, 0x400));
	}
	Check("observer: the name", Count(side, White, 100, 205, 60, 4) == 10
		&& SidebarClass::ObserverName[0] == u'P' && SidebarClass::ObserverName[1] == 0);
	Check("observer: unranked", Count(side, White, 100, 222, 100, 4) == 80);
	Check("observer: kills", Count(side, White, 100, 239, 60, 4) == 26);
	Check("observer: units", Count(side, White, 100, 256, 60, 4) == 18);
	Check("observer: credits", Count(side, White, 100, 273, 60, 4) == 42);
	Check("observer: the end", strip.unknown_50 == 99 && CountAll(side, White) == 176);

	// Ranked; then another country (USA, 0) through the observer drawer,
	// outside internet games no rank line; unknown_3F moves the texts (99
	// - 50 down) but not the pictures.
	SidebarClass::ObserverRanks[0] = 4;
	Blank(side);
	strip.Draw(true);
	Check("observer: ranked", Count(side, White, 100, 222, 60, 4) == 18);
	yuri.ArrayIndex = 0;
	SessionClass::Instance.GameMode = 0;
	strip.unknown_3F = 1;
	Blank(side);
	side.Clear();
	strip.Draw(true);
	drawn = On(side);
	Check("observer, 3F: the pictures where they were", drawn.size() == 2
		&& Is(drawn[0], f.sovietBack, 0, 100, 201, f.observerPal, 0x400)
		&& Is(drawn[1], f.usaFlag, 0, 170, 271, f.observerPal, 0x400));
	Check("observer, 3F: the texts moved, no rank line", Count(side, White, 100, 254, 60, 4) == 10
		&& Count(side, White, 100, 271, 60, 4) == 26 && CountAll(side, White) == 96);
	strip.unknown_3F = 0;
	// No rows to show.
	SidebarClass::ObserverRowCount = 0;
	side.Clear();
	strip.unknown_50 = 0;
	strip.Draw(true);
	Check("observer: no rows", On(side).empty() && strip.unknown_50 == 99);

	SessionClass::Instance.GameMode = savedMode;
	SidebarClass::ObserverHouses[0] = nullptr;
	SidebarClass::ObserverColors[0] = nullptr;
	for (SHPStruct *& shape : SidebarClass::ObserverShapes) {
		shape = nullptr;
	}
	OwnerDraw::YuriFlagConvert = nullptr;
	HouseClass::CurrentPlayer = savedPlayer;
	HouseClass::Observer = savedObserver;
}

} // namespace

int main()
{
	World world;
	{
		Fixture f;
		for (Sprite * sprite : {&f.tankArt, &f.wallArt, &f.nukeArt, &f.darken, &f.clock, &f.sovietBack, &f.yuriFlag,
				 &f.usaFlag}) {
			f.side.Watch(*sprite);
		}
		Make_Font(f.font);
		BitFont * const savedFont = BitFont::Instance;
		BitFont::Instance = &f.font;
		int const savedShifts[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
			Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
		Drawing::RedShiftLeft = 11;
		Drawing::RedShiftRight = 3;
		Drawing::GreenShiftLeft = 5;
		Drawing::GreenShiftRight = 2;
		Drawing::BlueShiftLeft = 0;
		Drawing::BlueShiftRight = 3;
		TabClass::unknown_B0FA1C = ColorStruct{0, 0, 255};
		Surface * const savedSidebar = DSurface::Sidebar;
		DSurface::Sidebar = &f.side.Screen;
		FileSystem::CAMEO_PAL = f.cameoPal.Get();
		FileSystem::SIDEBAR_PAL = f.sidebarPal.Get();
		FileSystem::OBSERVER_PAL = f.observerPal.Get();
		FileSystem::DARKEN_SHP = f.darken.Get();
		FileSystem::GCLOCK2_SHP = f.clock.Get();

		TestCameos(world, f);
		TestObserver(world, f);

		FileSystem::CAMEO_PAL = nullptr;
		FileSystem::SIDEBAR_PAL = nullptr;
		FileSystem::OBSERVER_PAL = nullptr;
		FileSystem::DARKEN_SHP = nullptr;
		FileSystem::GCLOCK2_SHP = nullptr;
		DSurface::Sidebar = savedSidebar;
		TabClass::unknown_B0FA1C = ColorStruct{};
		Drawing::RedShiftLeft = savedShifts[0];
		Drawing::RedShiftRight = savedShifts[1];
		Drawing::GreenShiftLeft = savedShifts[2];
		Drawing::GreenShiftRight = savedShifts[3];
		Drawing::BlueShiftLeft = savedShifts[4];
		Drawing::BlueShiftRight = savedShifts[5];
		BitFont::Instance = savedFont;
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
