// The small callees the other ranges waited on in wave 8b. Expected values
// are worked out by hand from the disassembly, except the table of
// Lighting::NormalizeTint, which comes from a small Python model of the
// x87 arithmetic (exact fractions, chopped), with its first rows checked
// by hand.
//
// VERIFIES 0x567DA0 (MapClass::RevealArea3)
// VERIFIES 0x5558E0 (Lighting::NormalizeTint, named by behavior)
// VERIFIES 0x5B40B0 (MixFileClass::Retrieve)
// VERIFIES 0x5FED00 (OverlayTypeClass::GetFrameColor, named by behavior)
// VERIFIES 0x5F6CB0 (ObjectClass::SetCustomSound, named by behavior)
// VERIFIES 0x517310 (SameXY, named by behavior)
// VERIFIES 0x48A620 (MapClass::FlashbangWarheadAt)
// VERIFIES 0x4FF700 (HouseClass::AddTracking)
// VERIFIES 0x501A20 (HouseClass::RedrawSelectedPowerPlants, named by behavior)
// VERIFIES 0x5018C0 (HouseClass::AdjustPowerDrain, named by behavior)
// VERIFIES 0x502A80 (HouseClass::RegisterGain)
// VERIFIES 0x510ED0 (HouseClass::FindByPlayerAt)
#include "fakes.h"
#include "w12a_typerules.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "animtype/animtypeclass.h"
#include "audio/audiocontroller.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "graphics/surface.h"
#include "game/fpscounter.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/library.h"
#include "lighting/lightsourceclass.h"
#include "map/cellspread.h"
#include "map/mapclass.h"
#include "mix/mixfileclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "spotlight/spotlightclass.h"
#include "tactical/tacticalclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <set>
#include <utility>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

struct World
{
	World()
	{
		ScenarioClass::Instance = &Scenario;
		RulesClass::Instance = &Rules;
		TacticalClass::Instance = &Tactical;
	}
	ScenarioClass Scenario;
	RulesClass Rules;
	TacticalClass Tactical;
};

World & TheWorld()
{
	static World world;
	return world;
}

struct TechnoArrayGuard
{
	int Count = TechnoClass::Array.Count;
	~TechnoArrayGuard()
	{
		while (TechnoClass::Array.Count > Count) {
			TechnoClass::Array.RemoveItem(TechnoClass::Array.Count - 1);
		}
	}
};

// A 512 x 512 map with a block of cells; every cell starts with the
// shroud picture 100, which no computation gives.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(1700)
	{
		World & world = TheWorld();
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
		SavedRedraw = MapClass::Instance.RedrawBitfield;
		MapClass::Instance.RedrawBitfield = 0;
		SavedRect = MapClass::Instance.MapRect;
		MapClass::Instance.MapRect = RectangleStruct{0, 0, 100, 100};
		MapClass::InvalidCell = CellClass{};
		SavedView = DSurface::ViewBounds;
		DSurface::ViewBounds = RectangleStruct{0, 0, 20000, 20000};
		world.Tactical.TacticalPos = Point2D{-10000, 0};
		world.Tactical.VisibleCellCount = 0;
		for (int y = 30; y < 70; ++y) {
			for (int x = 30; x < 70; ++x) {
				CellClass & cell = Storage[static_cast<std::size_t>(Used++)];
				cell.MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
				cell.IsoTileTypeIndex = 0xFFFF;
				cell.Visibility = 100;
				Cells[static_cast<std::size_t>(y * 0x200 + x)] = &cell;
			}
		}
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
		MapClass::Instance.RedrawBitfield = SavedRedraw;
		MapClass::Instance.MapRect = SavedRect;
		MapClass::InvalidCell = CellClass{};
		DSurface::ViewBounds = SavedView;
		TheWorld().Tactical.VisibleCellCount = 0;
	}
	// The cells whose picture is no longer 100, and all back to 100.
	std::set<std::pair<int, int>> Touched()
	{
		std::set<std::pair<int, int>> out;
		for (int i = 0; i < Used; ++i) {
			CellClass & cell = Storage[static_cast<std::size_t>(i)];
			if (cell.Visibility != 100) {
				out.insert({cell.MapCoords.X, cell.MapCoords.Y});
				cell.Visibility = 100;
			}
			cell.VisibilityChanged = false;
		}
		TheWorld().Tactical.VisibleCellCount = 0;
		return out;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
	int SavedRedraw = 0;
	RectangleStruct SavedRect;
	RectangleStruct SavedView;
};

// The table entries [first, last) laid at a centre.
std::set<std::pair<int, int>> Ring(int cx, int cy, int first, int last)
{
	std::set<std::pair<int, int>> out;
	for (int i = first; i < last; ++i) {
		out.insert({cx + Unsorted::CellSpreadTable[i].X, cy + Unsorted::CellSpreadTable[i].Y});
	}
	return out;
}

void TestRevealArea3()
{
	Board board;
	MapClass & map = MapClass::Instance;
	CoordStruct const at{50 * 256 + 10, 50 * 256 + 200, 0};

	// Nothing is mapped: every cell asked about turns from 100 to "covered
	// completely" (-2). The spreads hold 1, 9, 21, 37, 61, 89, 121, 161,
	// 205, 253, 309, 369 cells.
	map.RevealArea3(&at, 0, 3, false);
	std::set<std::pair<int, int>> touched = board.Touched();
	CheckIs("reveal3: radius 3 asks 37 cells", static_cast<long long>(touched.size()), 37);
	Check("reveal3: the first 37 entries around the cell of the position", touched == Ring(50, 50, 0, 37));
	Check("reveal3: the centre and a cell three away", touched.count({50, 50}) == 1 && touched.count({53, 50}) == 1
		&& touched.count({54, 50}) == 0);

	map.RevealArea3(&at, 0, 1, false);
	CheckIs("reveal3: a radius under 3 is 3", static_cast<long long>(board.Touched().size()), 37);
	map.RevealArea3(&at, 0, 7, false);
	CheckIs("reveal3: radius 7 asks 161 cells", static_cast<long long>(board.Touched().size()), 161);
	// The table names (-3, 11) twice (entries 319 and 322), so its 369
	// entries are 368 cells.
	map.RevealArea3(&at, 0, 11, false);
	CheckIs("reveal3: radius 11 asks all 369 entries", static_cast<long long>(board.Touched().size()), 368);
	map.RevealArea3(&at, 0, 40, false);
	CheckIs("reveal3: a radius over 11 is 11", static_cast<long long>(board.Touched().size()), 368);

	// The inner spread: the first NumCells[inner - 1] entries are left out.
	map.RevealArea3(&at, 2, 3, false);
	touched = board.Touched();
	CheckIs("reveal3: inner 2 leaves out 9 cells", static_cast<long long>(touched.size()), 28);
	Check("reveal3: entries 9 to 36", touched == Ring(50, 50, 9, 37) && touched.count({50, 50}) == 0);
	map.RevealArea3(&at, 1, 3, false);
	touched = board.Touched();
	Check("reveal3: inner 1 leaves out the centre only", touched == Ring(50, 50, 1, 37));
	map.RevealArea3(&at, 9, 11, false);
	CheckIs("reveal3: an inner spread over 8 is 8 (369 - 161 entries, one cell twice)",
		static_cast<long long>(board.Touched().size()), 207);
	map.RevealArea3(&at, -5, 3, false);
	CheckIs("reveal3: a negative inner spread is none", static_cast<long long>(board.Touched().size()), 37);

	map.RevealArea3(&at, 0, 11, true);
	CheckIs("reveal3: skipped", static_cast<long long>(board.Touched().size()), 0);

	// A raised position: 60 pixels of rise are two cells down the screen
	// in X and in Y (AdjustForZ / -30, toward zero).
	double const savedFactor = TacticalClass::HeightToPixelFactor;
	TacticalClass::HeightToPixelFactor = 0.5;
	CoordStruct const high{50 * 256, 50 * 256, 120}; // 120 * 0.5 + 0.5 -> 60
	map.RevealArea3(&high, 0, 3, false);
	touched = board.Touched();
	Check("reveal3: the centre follows the height", touched == Ring(48, 48, 0, 37));
	CoordStruct const low{50 * 256, 50 * 256, 58}; // 29 pixels: no cell
	map.RevealArea3(&low, 0, 3, false);
	Check("reveal3: under 30 pixels no shift", board.Touched() == Ring(50, 50, 0, 37));
	TacticalClass::HeightToPixelFactor = savedFactor;

	// A cell that is mapped with all its neighbours gets -1, and a picture
	// that already fits is left alone: nothing is flagged or noted.
	for (int y = 44; y <= 56; ++y) {
		for (int x = 44; x <= 56; ++x) {
			map.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)})->AltFlags
				= static_cast<unsigned>(AltCellFlag::Mapped);
		}
	}
	CellClass * const centre = map.GetCellAt(CellStruct{50, 50});
	++Unsorted::CurrentFrame; // a frame in which no cell has been noted yet
	map.RevealArea3(&at, 0, 3, false);
	CheckIs("reveal3: a clear cell's picture", centre->Visibility, -1);
	Check("reveal3: the changed cell was noted for the view", TheWorld().Tactical.VisibleCellCount > 0);
	board.Touched();
	for (int i = 0; i < board.Used; ++i) {
		board.Storage[static_cast<std::size_t>(i)].Visibility = -1;
	}
	// Every asked cell is inside the mapped block's interior: -1 already.
	++Unsorted::CurrentFrame;
	map.RevealArea3(&at, 0, 3, false);
	Check("reveal3: nothing changes, nothing is flagged", !centre->VisibilityChanged
		&& TheWorld().Tactical.VisibleCellCount == 0 && centre->Visibility == -1);

	// Off the map: the stand-in cell takes the position and the picture.
	CoordStruct const corner{0, 0, 0};
	MapClass::InvalidCell.Visibility = 100;
	map.RevealArea3(&corner, 0, 3, false);
	Check("reveal3: positions off the map use the stand-in cell", MapClass::InvalidCell.Visibility != 100);

	// Without a tactical view nothing is computed.
	TacticalClass::Instance = nullptr;
	for (int i = 0; i < board.Used; ++i) {
		board.Storage[static_cast<std::size_t>(i)].Visibility = 100;
	}
	map.RevealArea3(&at, 0, 3, false);
	CheckIs("reveal3: no view, nothing", static_cast<long long>(board.Touched().size()), 0);
	TacticalClass::Instance = &TheWorld().Tactical;
}

void TestNormalizeTint()
{
	// intensity, red, green, blue in; scale, intensity, red, green, blue
	// out, from the Python model (the function's branches over exact
	// fractions, each product and quotient chopped to a double, then
	// truncated). Row 4 by hand: 500 * 65536 / 1000 = 32768; 250 * 65536 /
	// 32768 = 500; 125 -> 250; 1000 * 32768 >> 16 = 500.
	static int const Cases[][9] = {
		{1000, 1000, 1000, 1000, 65536, 1000, 1000, 1000, 1000},
		{2500, 1000, 1000, 1000, 65536, 2000, 1000, 1000, 1000},
		{-7, 1000, 1000, 1000, 65536, -7, 1000, 1000, 1000},
		{1000, 500, 250, 125, 32768, 500, 1000, 500, 250},
		{1000, 250, 500, 125, 32768, 500, 500, 1000, 250},
		{1000, 125, 250, 500, 32768, 500, 250, 500, 1000},
		{1000, 1500, 750, 300, 98304, 1500, 1000, 500, 200},
		{1500, 2000, 2000, 2000, 131072, 2000, 1000, 1000, 1000},
		{800, 3000, -5, 999, 131072, 1600, 1000, 0, 499},
		{1000, 0, 0, 0, 65536, 0, 1000, 1000, 1000},
		{1000, 700, 700, 300, 45875, 699, 1000, 1000, 428},
		{1000, 300, 700, 700, 45875, 699, 428, 1000, 1000},
		{1000, 700, 300, 700, 45875, 699, 1000, 428, 1000},
		{1000, 1, 0, 0, 65536, 0, 1000, 1000, 1000},
		{1000, 0, 1, 0, 65536, 0, 1000, 1000, 1000},
		{900, 333, 1000, 999, 65536, 900, 333, 1000, 999},
		{1200, 1999, 1001, 7, 131006, 2000, 1000, 500, 3},
		{1000, 999, 1000, 1001, 65601, 1000, 998, 999, 1000},
		{-1000, 500, 400, 300, 32768, -500, 1000, 800, 600},
		{40000, 1100, 1000, 900, 72089, -21537, 1000, 909, 818},
		{1000, 1001, 1001, 1001, 65601, 1000, 1000, 1000, 1000},
	};
	int row = 0;
	for (int const * c : Cases) {
		int scale = -1;
		int intensity = c[0];
		int red = c[1];
		int green = c[2];
		int blue = c[3];
		Lighting::NormalizeTint(&scale, &intensity, &red, &green, &blue);
		if (scale != c[4] || intensity != c[5] || red != c[6] || green != c[7] || blue != c[8]) {
			std::printf("FAIL tint row %d: got %d %d %d %d %d\n", row, scale, intensity, red, green, blue);
			++failures;
		}
		++row;
	}
}

void WriteFile(char const * name, char const * bytes, std::size_t count)
{
	std::FILE * const file = std::fopen(name, "wb");
	if (file != nullptr) {
		std::fwrite(bytes, 1, count, file);
		std::fclose(file);
	}
}

int NameId(char const * upper)
{
	CRCEngine crc;
	return static_cast<int>(crc(upper, static_cast<int>(std::strlen(upper))));
}

void TestRetrieve()
{
	MixFileClass::CacheNode * const savedRoot = MixFileClass::CacheRoot;
	MixFileClass::CacheRoot = nullptr;
	WriteFile("w8m_one.bin", "first file", 10);
	WriteFile("w8m_two.bin", "second", 6);
	WriteFile("w8m_pic.shp", "\0\0\4\0\3\0\2\0", 8);

	Check("retrieve: a file that is not there", MixFileClass::Retrieve("w8m_none.bin", false) == nullptr);
	Check("retrieve: and nothing is remembered for it", MixFileClass::CacheRoot == nullptr);

	void * const one = MixFileClass::Retrieve("w8m_one.bin", false);
	Check("retrieve: the file's bytes", one != nullptr && std::memcmp(one, "first file", 10) == 0);
	MixFileClass::CacheNode * const root = MixFileClass::CacheRoot;
	Check("retrieve: remembered at the root under the upper-cased name's CRC", root != nullptr
		&& root->ID == NameId("W8M_ONE.BIN") && root->Data == one && root->Left == nullptr && root->Right == nullptr);
	Check("retrieve: the second call answers the same block", MixFileClass::Retrieve("w8m_one.bin", false) == one);
	// The name's case does not matter to the cache; the file is not even
	// looked for again (no file of this spelling exists here).
	Check("retrieve: the cache folds the case", MixFileClass::Retrieve("W8M_ONE.BIN", false) == one);
	Check("retrieve: still one node", MixFileClass::CacheRoot == root && root->Left == nullptr && root->Right == nullptr);

	void * const two = MixFileClass::Retrieve("w8m_two.bin", false);
	Check("retrieve: a second file", two != nullptr && two != one && std::memcmp(two, "second", 6) == 0);
	int const idOne = NameId("W8M_ONE.BIN");
	int const idTwo = NameId("W8M_TWO.BIN");
	MixFileClass::CacheNode * const second = idOne < idTwo ? root->Right : root->Left;
	Check("retrieve: hung right of a smaller id, left otherwise", second != nullptr && second->ID == idTwo
		&& second->Data == two && (idOne < idTwo ? root->Left : root->Right) == nullptr);
	Check("retrieve: both are found again", MixFileClass::Retrieve("w8m_two.bin", false) == two
		&& MixFileClass::Retrieve("w8m_one.bin", false) == one);

	// A name with ".SHP" in it is not read: a reference to it is made.
	SHPReference * const before = SHPReference::First;
	SHPReference * const picture = static_cast<SHPReference *>(MixFileClass::Retrieve("w8m_pic.shp", false));
	Check("retrieve: a shape name gives a reference", picture != nullptr && picture->Type == -1
		&& picture->Filename != nullptr && std::strcmp(picture->Filename, "w8m_pic.shp") == 0 && !picture->Loaded);
	Check("retrieve: the reference took the file's header", picture != nullptr && picture->Width == 4
		&& picture->Height == 3 && picture->Frames == 2);
	Check("retrieve: the reference is remembered too", MixFileClass::Retrieve("W8M_PIC.SHP", false) == picture);
	// So does any name with the flag.
	std::remove("w8m_one.bin");
	MixFileClass::CacheRoot = nullptr; // forget, so the flag is what decides
	WriteFile("w8m_one.bin", "first file", 10);
	SHPReference * const forced = static_cast<SHPReference *>(MixFileClass::Retrieve("w8m_one.bin", true));
	Check("retrieve: the flag gives a reference for any file", forced != nullptr && forced->Type == -1
		&& forced->Filename != nullptr && std::strcmp(forced->Filename, "w8m_one.bin") == 0);
	Check("retrieve: the references joined the list", SHPReference::First == forced && forced != before);

	std::remove("w8m_one.bin");
	std::remove("w8m_two.bin");
	std::remove("w8m_pic.shp");
	MixFileClass::DestroyCache();
	MixFileClass::CacheRoot = savedRoot;
	::operator delete(one);
	::operator delete(two);
}

// A loaded shape of two frames with the given colours.
struct Picture
{
	Picture(ColorStruct first, ColorStruct second)
	{
		std::memset(Block, 0, sizeof Block);
		SHPStruct * const shape = Shape();
		shape->Type = 0;
		shape->Width = 4;
		shape->Height = 4;
		shape->Frames = 2;
		SHPStruct::FrameHeader(shape, 0)->Color = first;
		SHPStruct::FrameHeader(shape, 1)->Color = second;
	}
	SHPStruct * Shape() { return reinterpret_cast<SHPStruct *>(Block); }
	alignas(8) unsigned char Block[8 + 2 * 0x18];
};

void TestFrameColor()
{
	static OverlayTypeClass overlay;
	static AnimTypeClass anim;
	Picture own(ColorStruct{10, 20, 30}, ColorStruct{40, 50, 60});
	Picture animPicture(ColorStruct{1, 2, 3}, ColorStruct{4, 5, 6});
	ColorStruct color{9, 9, 9};

	overlay.ArrayIndex = 5;
	Check("frame colour: answers its argument", overlay.GetFrameColor(&color, 0) == &color);
	Check("frame colour: no picture at all is black", color.R == 0 && color.G == 0 && color.B == 0);

	anim.Image = animPicture.Shape();
	overlay.CellAnim = &anim;
	overlay.GetFrameColor(&color, 1);
	Check("frame colour: the cell animation's picture stands in", color.R == 4 && color.G == 5 && color.B == 6);

	overlay.Image = own.Shape();
	overlay.GetFrameColor(&color, 0);
	Check("frame colour: the overlay's own picture first", color.R == 10 && color.G == 20 && color.B == 30);
	overlay.GetFrameColor(&color, 1);
	Check("frame colour: the frame asked for", color.R == 40 && color.G == 50 && color.B == 60);

	// Types 127..138 and 147..158 swap green and blue.
	struct Case { int index; bool swapped; };
	static Case const cases[] = {{126, false}, {127, true}, {138, true}, {139, false}, {146, false}, {147, true},
		{158, true}, {159, false}, {-1, false}};
	for (Case const & c : cases) {
		overlay.ArrayIndex = c.index;
		overlay.GetFrameColor(&color, 0);
		bool const ok = c.swapped ? (color.R == 10 && color.G == 30 && color.B == 20)
			: (color.R == 10 && color.G == 20 && color.B == 30);
		if (!ok) {
			std::printf("FAIL frame colour: type %d\n", c.index);
			++failures;
		}
	}
	overlay.ArrayIndex = 127;
	overlay.Image = nullptr;
	overlay.GetFrameColor(&color, 0);
	Check("frame colour: the swap applies to the stand-in too", color.R == 1 && color.G == 3 && color.B == 2);
	overlay.CellAnim = nullptr;
	anim.Image = nullptr;
}

void TestSmall()
{
	// SetCustomSound: -1 also ends the controller (End clears its type).
	TechnoArrayGuard guard;
	FakeObject object;
	AudioEventClassTag * const playing = reinterpret_cast<AudioEventClassTag *>(&object);
	object.CustomSoundController.EventType = playing;
	object.SetCustomSound(42);
	Check("custom sound: set, the controller left alone", object.CustomSound == 42
		&& object.CustomSoundController.EventType == playing);
	object.SetCustomSound(-1);
	Check("custom sound: none ends the controller", object.CustomSound == -1
		&& object.CustomSoundController.EventType == nullptr);
	object.SetCustomSound(0);
	CheckIs("custom sound: zero is a sound", object.CustomSound, 0);

	// SameXY: the height does not count.
	Check("same xy: equal", SameXY(CoordStruct{5, -7, 1}, CoordStruct{5, -7, 900}));
	Check("same xy: other X", !SameXY(CoordStruct{5, -7, 1}, CoordStruct{6, -7, 1}));
	Check("same xy: other Y", !SameXY(CoordStruct{5, -7, 1}, CoordStruct{5, 7, 1}));
}

// Sets the two fields FlashbangWarheadAt reads (declared in wave 9a; the
// answer kept the checks off before that).
bool SetLight(WarheadTypeClass & warhead, bool bright, float size)
{
	warhead.Bright = bright;
	warhead.CombatLightSize = size;
	return true;
}

void TestFlashbang()
{
	static WarheadTypeClass warhead;
	int const savedDetail = GameOptionsClass::Instance.DetailLevel;
	unsigned const savedRate = FPSCounter::CurrentFrameRate;
	unsigned const savedMin = Detail::MinFrameRate;
	unsigned const savedZone = Detail::BufferZoneWidth;
	bool const savedReduced = FPSCounter::ReducedEffects;
	Detail::MinFrameRate = 20;
	Detail::BufferZoneWidth = 0;
	FPSCounter::ReducedEffects = false;
	FPSCounter::CurrentFrameRate = 30;
	GameOptionsClass::Instance.DetailLevel = 2;
	int const before = SpotlightClass::Array.Count;
	CoordStruct const at{1000, 2000, 30};

	auto Last = []() { return SpotlightClass::Array.Items[SpotlightClass::Array.Count - 1]; };
	auto DropNew = [before]() {
		while (SpotlightClass::Array.Count > before) {
			delete SpotlightClass::Array.Items[SpotlightClass::Array.Count - 1];
		}
	};

	// Forced, by damage: damage * 64 / 256, within 21..63.
	MapClass::FlashbangWarheadAt(100, &warhead, at, true, 0);
	Check("flash: forced makes a spotlight", SpotlightClass::Array.Count == before + 1);
	if (SpotlightClass::Array.Count == before + 1) {
		SpotlightClass * const spot = Last();
		Check("flash: at the position", spot->Coords.X == 1000 && spot->Coords.Y == 2000 && spot->Coords.Z == 30);
		CheckIs("flash: 100 damage is size 25", spot->Size, 25);
		CheckIs("flash: no flags", spot->DisableFlags, 0);
	}
	DropNew();
	struct Case { int damage; int size; };
	static Case const cases[] = {{0, 21}, {84, 21}, {87, 21}, {88, 22}, {251, 62}, {252, 63}, {4000, 63}, {-100, 21}};
	for (Case const & c : cases) {
		MapClass::FlashbangWarheadAt(c.damage, &warhead, at, true, 0);
		if (SpotlightClass::Array.Count != before + 1 || Last()->Size != c.size) {
			std::printf("FAIL flash: damage %d\n", c.damage);
			++failures;
		}
		DropNew();
	}
	if constexpr (Fixes::Enabled) {
		// The executable reads the size of the null warhead (a fault); FIX
		// CombatLightNoWarhead goes by the damage.
		MapClass::FlashbangWarheadAt(100, nullptr, at, true, 0x30);
		Check("flash: forced without a warhead goes by damage (fixed)", SpotlightClass::Array.Count == before + 1
			&& Last()->Size == 25 && Last()->DisableFlags == 0x30);
		DropNew();
	}

	// Not forced: only a bright warhead.
	MapClass::FlashbangWarheadAt(100, nullptr, at, false, 0);
	Check("flash: no warhead, not forced", SpotlightClass::Array.Count == before);
	if (SetLight(warhead, false, 0.0f)) {
		MapClass::FlashbangWarheadAt(100, &warhead, at, false, 0);
		Check("flash: a warhead that is not bright", SpotlightClass::Array.Count == before);
		SetLight(warhead, true, 0.0f);
		MapClass::FlashbangWarheadAt(100, &warhead, at, false, 0);
		Check("flash: a bright warhead", SpotlightClass::Array.Count == before + 1);
		DropNew();
		// Its own light size: 63 times the size, the size at most 1.
		SetLight(warhead, true, 0.5f);
		MapClass::FlashbangWarheadAt(4000, &warhead, at, false, 0);
		Check("flash: half size is 31", SpotlightClass::Array.Count == before + 1 && Last()->Size == 31);
		DropNew();
		SetLight(warhead, true, 7.0f);
		MapClass::FlashbangWarheadAt(0, &warhead, at, false, 0);
		Check("flash: a size over one is 63", SpotlightClass::Array.Count == before + 1 && Last()->Size == 63);
		DropNew();
		SetLight(warhead, true, 0.01f);
		MapClass::FlashbangWarheadAt(0, &warhead, at, false, 0);
		Check("flash: a tiny size is not raised to 21", SpotlightClass::Array.Count == before + 1 && Last()->Size == 0);
		DropNew();
		SetLight(warhead, false, 0.0f);
	} else {
		MapClass::FlashbangWarheadAt(100, &warhead, at, false, 0);
		Check("flash: a warhead is not bright while the header lacks the field", SpotlightClass::Array.Count == before);
		std::printf("note: WarheadTypeClass::Bright / CombatLightSize are not declared; those checks are off\n");
	}

	// The detail gate: detail level 0, or a frame rate under the minimum,
	// lets only calls with one of the low four flag bits through.
	GameOptionsClass::Instance.DetailLevel = 0;
	MapClass::FlashbangWarheadAt(100, &warhead, at, true, 0);
	Check("flash: detail 0, no flags", SpotlightClass::Array.Count == before);
	MapClass::FlashbangWarheadAt(100, &warhead, at, true, 0x10);
	Check("flash: detail 0, a high flag does not count", SpotlightClass::Array.Count == before);
	MapClass::FlashbangWarheadAt(100, &warhead, at, true, 0x4);
	Check("flash: detail 0, a low flag does", SpotlightClass::Array.Count == before + 1 && Last()->DisableFlags == 0x4);
	DropNew();
	GameOptionsClass::Instance.DetailLevel = 1;
	FPSCounter::CurrentFrameRate = 19;
	MapClass::FlashbangWarheadAt(100, &warhead, at, true, 0);
	Check("flash: frame rate under the minimum", SpotlightClass::Array.Count == before);
	FPSCounter::ReducedEffects = false;
	FPSCounter::CurrentFrameRate = 20;
	MapClass::FlashbangWarheadAt(100, &warhead, at, true, 0);
	Check("flash: frame rate at the minimum", SpotlightClass::Array.Count == before + 1);
	DropNew();

	// Library Delta 4 (Phobos 0.4): CombatLightDetailLevel= (rules and
	// warhead), CombatLightChance=, CLIsBlack=.
	{
		static WarheadTypeClass * const lit = new WarheadTypeClass("D4LIGHT");
		CCINIClass ini;
		auto read = [&]() {
			Library::Clear();
			Library::Select(Library::Id::Delta4);
			Library::Read_General(&ini);
			Library::Read_Warhead_Type(lit, &ini);
		};
		ini.WriteString("AudioVisual", "CombatLightDetailLevel", "2");
		read();
		GameOptionsClass::Instance.DetailLevel = 1;
		MapClass::FlashbangWarheadAt(100, lit, at, true, 0);
		Check("delta4: detail 1 under the rules' 2, none", SpotlightClass::Array.Count == before);
		GameOptionsClass::Instance.DetailLevel = 2;
		MapClass::FlashbangWarheadAt(100, lit, at, true, 0);
		Check("delta4: detail 2, made", SpotlightClass::Array.Count == before + 1 && Last()->DisableFlags == 0);
		DropNew();
		ini.WriteString("D4LIGHT", "CombatLightDetailLevel", "1");
		ini.WriteString("D4LIGHT", "CLIsBlack", "yes");
		read();
		GameOptionsClass::Instance.DetailLevel = 1;
		MapClass::FlashbangWarheadAt(100, lit, at, true, 0x4 | 0x8);
		Check("delta4: the warhead's level 1; CLIsBlack: flag 1 alone", SpotlightClass::Array.Count == before + 1
			&& Last()->DisableFlags == 1);
		DropNew();
		ini.WriteString("D4LIGHT", "CombatLightChance", "0%");
		read();
		MapClass::FlashbangWarheadAt(100, lit, at, true, 0);
		Check("delta4: chance 0%, none", SpotlightClass::Array.Count == before);
		ini.WriteString("D4LIGHT", "CombatLightChance", "50%");
		read();
		ScenarioClass::Instance->Random = Randomizer(7u);
		Randomizer const scenario = ScenarioClass::Instance->Random;
		int made = 0;
		for (int i = 0; i < 200; ++i) {
			MapClass::FlashbangWarheadAt(100, lit, at, true, 0);
			made += SpotlightClass::Array.Count - before;
			DropNew();
		}
		Check("delta4: chance 50%, some of 200 (between 60 and 140)", made > 60 && made < 140);
		Check("delta4: the game's own generator untouched",
			std::memcmp(&scenario, &ScenarioClass::Instance->Random, sizeof(Randomizer)) == 0);

		// A coloured light (a CLDisable flag): gamemd makes it whatever the
		// detail; 0.4's level skipped it (kept in Delta 4 and 5); Phobos
		// 0.5 (Delta 6) leaves it unless CombatLightDetailLevel.CheckColored=.
		auto readAs = [&](Library::Id id) {
			Library::Clear();
			Library::Select(id);
			Library::Read_General(&ini);
			Library::Read_Warhead_Type(lit, &ini);
		};
		ini.WriteString("D4LIGHT", "CombatLightChance", "100%");
		ini.WriteString("D4LIGHT", "CLIsBlack", "no");
		GameOptionsClass::Instance.DetailLevel = 0;
		readAs(Library::Id::Delta5);
		MapClass::FlashbangWarheadAt(100, lit, at, true, 0x4);
		Check("delta5: coloured, under the level: none", SpotlightClass::Array.Count == before);
		readAs(Library::Id::Delta6);
		MapClass::FlashbangWarheadAt(100, lit, at, true, 0x4);
		Check("delta6: coloured: made", SpotlightClass::Array.Count == before + 1 && Last()->DisableFlags == 0x4);
		DropNew();
		GameOptionsClass::Instance.DetailLevel = 0;
		FPSCounter::CurrentFrameRate = 1000;
		ini.WriteString("D4LIGHT", "CombatLightDetailLevel.CheckColored", "yes");
		readAs(Library::Id::Delta6);
		MapClass::FlashbangWarheadAt(100, lit, at, true, 0x4);
		Check("delta6: the warhead's CheckColored=yes: none", SpotlightClass::Array.Count == before);
		ini.WriteString("D4LIGHT", "CombatLightDetailLevel.CheckColored", "no");
		ini.WriteString("AudioVisual", "CombatLightDetailLevel.CheckColored", "yes");
		readAs(Library::Id::Delta6);
		MapClass::FlashbangWarheadAt(100, lit, at, true, 0x4);
		Check("delta6: the warhead's no over the rules' yes: made", SpotlightClass::Array.Count == before + 1);
		DropNew();
		CCINIClass rulesOnly;
		rulesOnly.WriteString("AudioVisual", "CombatLightDetailLevel", "2");
		rulesOnly.WriteString("AudioVisual", "CombatLightDetailLevel.CheckColored", "yes");
		Library::Clear();
		Library::Select(Library::Id::Delta6);
		Library::Read_General(&rulesOnly);
		MapClass::FlashbangWarheadAt(100, lit, at, true, 0x4);
		Check("delta6: the rules' CheckColored=yes: none", SpotlightClass::Array.Count == before);
		FPSCounter::CurrentFrameRate = savedRate;
		Library::Clear();
		GameOptionsClass::Instance.DetailLevel = 2;
		MapClass::FlashbangWarheadAt(100, lit, at, true, 0x4);
		Check("out of the series: gamemd's", SpotlightClass::Array.Count == before + 1 && Last()->DisableFlags == 0x4);
		DropNew();
	}

	GameOptionsClass::Instance.DetailLevel = savedDetail;
	FPSCounter::CurrentFrameRate = savedRate;
	Detail::MinFrameRate = savedMin;
	Detail::BufferZoneWidth = savedZone;
	FPSCounter::ReducedEffects = savedReduced;
}

// A building whose slot 32 is the test's.
class StrangeBuilding : public FakeBuilding
{
public:
	bool IsStrange() const override { return Strange; }
	bool Strange = false;
};

void TestTracking()
{
	TechnoArrayGuard guard;
	static UnitTypeClass unitType;
	static UnitTypeClass harvesterType;
	static AircraftTypeClass aircraftType;
	static InfantryTypeClass infantryType;
	static BuildingTypeClass buildingType;
	static HouseTypeClass country;
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	unitType.ArrayIndex = 3;
	aircraftType.ArrayIndex = 4;
	infantryType.ArrayIndex = 12; // beyond a fresh counter: it grows to 22
	buildingType.ArrayIndex = 6;
	harvesterType.ResourceGatherer = true;

	// A vehicle.
	FakeUnit unit;
	unit.Type = &unitType;
	house->AddTracking(&unit);
	Check("track: the flag", unit.CountedAsOwned);
	Check("track: a vehicle", house->OwnedUnits == 1 && house->OwnedNavy == 0
		&& house->OwnedUnitTypes.GetItemCount(3) == 1 && house->OwnedUnitTypes.Total == 1
		&& house->BuiltUnitTypes.GetArray()[3] == 1);
	unitType.Naval = true;
	house->AddTracking(&unit);
	Check("track: a naval vehicle without passengers is navy", house->OwnedUnits == 2 && house->OwnedNavy == 1);
	unitType.Passengers = 4;
	house->AddTracking(&unit);
	Check("track: a naval transport is not", house->OwnedUnits == 3 && house->OwnedNavy == 1
		&& house->OwnedUnitTypes.GetItemCount(3) == 3 && house->BuiltUnitTypes.GetArray()[3] == 3);
	unitType.Naval = false;
	unitType.Passengers = 0;

	// Insignificant or DontScore: only the flag.
	FakeUnit ghost;
	ghost.Type = &unitType;
	unitType.Insignificant = true;
	house->AddTracking(&ghost);
	Check("track: insignificant counts nowhere", ghost.CountedAsOwned && house->OwnedUnits == 3
		&& house->OwnedUnitTypes.Total == 3);
	unitType.Insignificant = false;
	unitType.DontScore = true;
	ghost.CountedAsOwned = false;
	house->AddTracking(&ghost);
	Check("track: neither does DontScore", ghost.CountedAsOwned && house->OwnedUnits == 3);
	unitType.DontScore = false;

	// An aircraft.
	FakeAircraft aircraft;
	aircraft.Type = &aircraftType;
	house->AddTracking(&aircraft);
	Check("track: an aircraft", house->OwnedAircraft == 1 && house->OwnedAircraftTypes.GetItemCount(4) == 1
		&& house->BuiltAircraftTypes.GetArray()[4] == 1 && house->OwnedUnits == 3);

	// An infantry counts once in OwnedInfantry, every time in the types.
	FakeInfantry infantry;
	infantry.Type = &infantryType;
	house->AddTracking(&infantry);
	Check("track: an infantry", house->OwnedInfantry == 1 && infantry.CountedAsOwnedSpecial
		&& house->OwnedInfantryTypes.GetItemCount(12) == 1 && house->BuiltInfantryTypes.GetArray()[12] == 1);
	CheckIs("track: the counter grew to index + 10", house->OwnedInfantryTypes.Capacity, 22);
	house->AddTracking(&infantry);
	Check("track: the same infantry again", house->OwnedInfantry == 1 && house->OwnedInfantryTypes.GetItemCount(12) == 2
		&& house->BuiltInfantryTypes.GetArray()[12] == 2);
	FakeInfantry absorbed;
	absorbed.Type = &infantryType;
	absorbed.Absorbed = true;
	house->AddTracking(&absorbed);
	Check("track: an absorbed infantry", house->OwnedInfantry == 1 && !absorbed.CountedAsOwnedSpecial
		&& house->OwnedInfantryTypes.GetItemCount(12) == 3);

	// A building: a building, or a unit when strange or a packed harvester.
	StrangeBuilding building;
	building.Type = &buildingType;
	house->AddTracking(&building);
	Check("track: a building", house->OwnedBuildings == 1 && house->OwnedUnits == 3
		&& house->OwnedBuildingTypes.GetItemCount(6) == 1 && house->BuiltBuildingTypes.GetArray()[6] == 1);
	building.Strange = true;
	house->AddTracking(&building);
	Check("track: a strange building counts as a unit", house->OwnedBuildings == 1 && house->OwnedUnits == 4);
	building.Strange = false;
	buildingType.UndeploysInto = &unitType;
	house->AddTracking(&building);
	Check("track: undeploying into a plain vehicle is a building", house->OwnedBuildings == 2 && house->OwnedUnits == 4);
	buildingType.UndeploysInto = &harvesterType;
	house->AddTracking(&building);
	Check("track: undeploying into a gatherer is a unit", house->OwnedBuildings == 2 && house->OwnedUnits == 5
		&& house->OwnedBuildingTypes.GetItemCount(6) == 4);
	buildingType.UndeploysInto = nullptr;

	// Another kind of techno: the flag only.
	FakeTechno other(AbstractType::Bullet);
	other.TypePtr = &unitType;
	house->AddTracking(&other);
	Check("track: another kind", other.CountedAsOwned && house->OwnedUnits == 5 && house->OwnedUnitTypes.Total == 3);
}

class CountingBuilding : public FakeBuilding
{
public:
	bool Mark(MarkType mark) override
	{
		++Marked;
		LastMarked = mark;
		return true;
	}
	int Marked = 0;
	MarkType LastMarked = MarkType::Up;
};

void TestPower()
{
	TechnoArrayGuard guard;
	static BuildingTypeClass plantType;
	static HouseTypeClass playerCountry;
	auto house = std::make_unique<HouseClass>();
	auto player = std::make_unique<HouseClass>();
	player->Type = &playerCountry;
	playerCountry.ArrayIndex = 35; // bit 3: five bits of the index
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = player.get();
	int const savedCount = ObjectClass::CurrentObjects.Count;
	int const savedInit = Unsorted::ScenarioInit;
	Unsorted::ScenarioInit = 0;

	CountingBuilding shown;
	CountingBuilding hidden;
	CountingBuilding own;
	CountingBuilding consumer;
	static BuildingTypeClass consumerType;
	plantType.Power = 150;
	consumerType.Power = 0;
	shown.Type = &plantType;
	hidden.Type = &plantType;
	own.Type = &plantType;
	consumer.Type = &consumerType;
	shown.DisplayProductionTo = 1u << 3;
	hidden.DisplayProductionTo = ~(1u << 3);
	own.DisplayProductionTo = 1u << 3;
	own.IsOwnedByCurrentPlayer = true;
	consumer.DisplayProductionTo = 1u << 3;
	FakeUnit unit;
	static UnitTypeClass unitType;
	unit.Type = &unitType;
	ObjectClass::CurrentObjects.AddItem(&shown);
	ObjectClass::CurrentObjects.AddItem(&hidden);
	ObjectClass::CurrentObjects.AddItem(&own);
	ObjectClass::CurrentObjects.AddItem(&consumer);
	ObjectClass::CurrentObjects.AddItem(&unit);

	house->RedrawSelectedPowerPlants();
	Check("plants: a selected plant shown to the player is redrawn", shown.Marked == 1 && shown.LastMarked == MarkType::Change);
	Check("plants: not one whose production the player does not see", hidden.Marked == 0);
	Check("plants: not one flagged as the player's own", own.Marked == 0);
	Check("plants: not a building without power output", consumer.Marked == 0);

	// AdjustPowerDrain: the drain moves and the plants are redrawn.
	house->PowerOutput = 100;
	house->PowerDrain = 60;
	house->AdjustPowerDrain(30);
	Check("drain: added", house->PowerDrain == 90 && house->PowerOutput == 100 && shown.Marked == 2);
	house->AdjustPowerDrain(20);
	Check("drain: into low power", house->PowerDrain == 110 && shown.Marked == 3);
	house->AdjustPowerDrain(-200);
	Check("drain: a negative amount", house->PowerDrain == -90 && shown.Marked == 4);

	// Without a player the executable reads through null (a fault): only
	// the fix redraws nothing then (FIX HouseRedrawPlantsNoPlayer).
	if constexpr (Fixes::Enabled) {
		HouseClass::CurrentPlayer = nullptr;
		house->AdjustPowerDrain(1);
		Check("drain: no player", house->PowerDrain == -89 && shown.Marked == 4);
	}

	while (ObjectClass::CurrentObjects.Count > savedCount) {
		ObjectClass::CurrentObjects.RemoveItem(ObjectClass::CurrentObjects.Count - 1);
	}
	HouseClass::CurrentPlayer = savedPlayer;
	Unsorted::ScenarioInit = savedInit;
}

// Sets Technician (declared in wave 9a; the answer kept the checks off
// before that).
template <typename Infantry>
bool SetTechnician(Infantry & infantry, bool value)
{
	infantry.Technician = value;
	return true;
}

void TestRegisterGain()
{
	TechnoArrayGuard guard;
	static UnitTypeClass unitType;
	static AircraftTypeClass aircraftType;
	static AircraftTypeClass spawnType;
	static InfantryTypeClass infantryType;
	static BuildingTypeClass buildingType;
	static HouseTypeClass country; // every cost multiplier 1
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = nullptr;
	unitType.ArrayIndex = 2;
	unitType.Cost = 700;
	aircraftType.ArrayIndex = 1;
	aircraftType.Cost = 1200;
	infantryType.ArrayIndex = 5;
	infantryType.Cost = 200;
	buildingType.ArrayIndex = 7;

	FakeUnit unit;
	unit.Type = &unitType;
	house->RegisterGain(&unit, false);
	Check("gain: a vehicle", house->TotalOwnedVehicleCost == 700 && house->TotalOwnedAircraftCost == 0
		&& house->ActiveUnitTypes.GetItemCount(2) == 1 && house->CountResourceGatherers == 0
		&& house->CountResourceDestinations == 0);
	unitType.ResourceGatherer = true;
	unitType.DontScore = true;
	house->RegisterGain(&unit, true);
	Check("gain: a gatherer; vehicles count even with DontScore", house->CountResourceGatherers == 1
		&& house->TotalOwnedVehicleCost == 1400 && house->ActiveUnitTypes.GetItemCount(2) == 2);
	unitType.ResourceGatherer = false;
	unitType.DontScore = false;
	unitType.ResourceDestination = true;
	unitType.ConsideredAircraft = true;
	house->RegisterGain(&unit, false);
	Check("gain: a vehicle considered an aircraft", house->CountResourceDestinations == 1
		&& house->TotalOwnedVehicleCost == 1400 && house->TotalOwnedAircraftCost == 700);
	unitType.ResourceDestination = false;
	unitType.ConsideredAircraft = false;
	unitType.Spawns = &spawnType;
	house->RegisterGain(&unit, false);
	Check("gain: a vehicle that spawns counts with the aircraft", house->TotalOwnedVehicleCost == 1400
		&& house->TotalOwnedAircraftCost == 1400 && house->ActiveUnitTypes.GetItemCount(2) == 4);
	unitType.Spawns = nullptr;

	FakeAircraft aircraft;
	aircraft.Type = &aircraftType;
	house->RegisterGain(&aircraft, false);
	Check("gain: an aircraft", house->TotalOwnedAircraftCost == 2600 && house->ActiveAircraftTypes.GetItemCount(1) == 1);
	aircraftType.DontScore = true;
	house->RegisterGain(&aircraft, false);
	Check("gain: a DontScore aircraft costs but is not counted", house->TotalOwnedAircraftCost == 3800
		&& house->ActiveAircraftTypes.GetItemCount(1) == 1);
	aircraftType.DontScore = false;

	FakeInfantry infantry;
	infantry.Type = &infantryType;
	house->RegisterGain(&infantry, false);
	Check("gain: an infantry", house->TotalOwnedInfantryCost == 200 && house->ActiveInfantryTypes.GetItemCount(5) == 1);
	infantryType.ConsideredAircraft = true;
	house->RegisterGain(&infantry, false);
	Check("gain: an infantry considered an aircraft", house->TotalOwnedInfantryCost == 200
		&& house->TotalOwnedAircraftCost == 4000 && house->ActiveInfantryTypes.GetItemCount(5) == 2);
	infantryType.ConsideredAircraft = false;
	infantryType.DontScore = true;
	house->RegisterGain(&infantry, false);
	Check("gain: a DontScore infantry", house->TotalOwnedInfantryCost == 400 && house->ActiveInfantryTypes.GetItemCount(5) == 2);
	infantryType.DontScore = false;
	if (SetTechnician(infantry, true)) {
		house->RegisterGain(&infantry, false);
		Check("gain: a technician is not counted", house->TotalOwnedInfantryCost == 600
			&& house->ActiveInfantryTypes.GetItemCount(5) == 2);
		SetTechnician(infantry, false);
	} else {
		std::printf("note: InfantryClass::Technician is not declared; that check is off\n");
	}

	// A building: the counter, the war factory count, the drain, the
	// storage and the ore it holds.
	FakeBuilding building;
	building.Type = &buildingType;
	building.HasPower = true;
	buildingType.Drain = 40;
	buildingType.Storage = 250;
	buildingType.WeaponsFactory = true;
	building.Tiberium.AddAmount(3.0f, 0);
	building.Tiberium.AddAmount(1.5f, 2);
	house->OwnedTiberium.AddAmount(1.0f, 0);
	house->PowerDrain = 10;
	house->TotalStorage = 1000;
	house->RegisterGain(&building, false);
	Check("gain: a building is counted", house->ActiveBuildingTypes.GetItemCount(7) == 1);
	Check("gain: a war factory", house->CountWarfactories == 1);
	CheckIs("gain: its drain", house->PowerDrain, 50);
	CheckIs("gain: its storage", house->TotalStorage, 1250);
	Check("gain: its ore", house->OwnedTiberium.GetAmount(0) == 4.0f && house->OwnedTiberium.GetAmount(2) == 1.5f);
	buildingType.Naval = true;
	buildingType.DontScore = true;
	house->RegisterGain(&building, false);
	Check("gain: a shipyard is no war factory; DontScore is not counted", house->CountWarfactories == 1
		&& house->ActiveBuildingTypes.GetItemCount(7) == 1 && house->PowerDrain == 90 && house->TotalStorage == 1500);
	buildingType.Naval = false;
	buildingType.DontScore = false;

	// Another kind: only the two gatherer counts.
	FakeTechno other(AbstractType::Bullet);
	other.TypePtr = &unitType;
	unitType.ResourceGatherer = true;
	int const vehicles = house->TotalOwnedVehicleCost;
	house->RegisterGain(&other, false);
	Check("gain: another kind", house->CountResourceGatherers == 2 && house->TotalOwnedVehicleCost == vehicles);
	unitType.ResourceGatherer = false;
	HouseClass::CurrentPlayer = savedPlayer;
}

void TestFindByPlayerAt()
{
	World & world = TheWorld();
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	auto first = std::make_unique<HouseClass>();
	auto second = std::make_unique<HouseClass>();
	auto third = std::make_unique<HouseClass>();
	HouseClass * houses[3] = {first.get(), second.get(), third.get()};
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 3;
	for (int & index : world.Scenario.HouseIndices) {
		index = -1;
	}
	world.Scenario.HouseIndices[0] = 2;
	world.Scenario.HouseIndices[1] = 0;
	world.Scenario.HouseIndices[7] = 1;
	world.Scenario.HouseIndices[3] = 3; // outside the house array
	world.Scenario.HouseIndices[8] = 1; // never asked: only eight slots

	Check("player at: A", HouseClass::FindByPlayerAt(4475) == third.get());
	Check("player at: B", HouseClass::FindByPlayerAt(4476) == first.get());
	Check("player at: H", HouseClass::FindByPlayerAt(4482) == second.get());
	Check("player at: a position without a house", HouseClass::FindByPlayerAt(4477) == nullptr);
	Check("player at: an index outside the houses", HouseClass::FindByPlayerAt(4478) == nullptr);
	Check("player at: below the slots", HouseClass::FindByPlayerAt(4474) == nullptr);
	Check("player at: above the slots", HouseClass::FindByPlayerAt(4483) == nullptr);
	Check("player at: plain indices are not slots", HouseClass::FindByPlayerAt(0) == nullptr
		&& HouseClass::FindByPlayerAt(1) == nullptr && HouseClass::FindByPlayerAt(-1) == nullptr);
	if constexpr (Fixes::Enabled) {
		// The executable reads through the null scenario (a fault; FIX
		// HouseByPlayerAtNoScenario).
		ScenarioClass::Instance = nullptr;
		Check("player at: no scenario", HouseClass::FindByPlayerAt(4475) == nullptr);
		ScenarioClass::Instance = &world.Scenario;
	}

	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	TheWorld();
	TestRevealArea3();
	TestNormalizeTint();
	TestRetrieve();
	TestFrameColor();
	TestSmall();
	TestFlashbang();
	TestTracking();
	TestPower();
	TestRegisterGain();
	TestFindByPlayerAt();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
