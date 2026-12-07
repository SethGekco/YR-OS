// TechnoClass slots 275 and 277 (wave 13b, upper range): the health bar
// (a building's diagonal bar along its extent, filled and empty pips; the
// infantry and other objects' selection bracket and filled pips; the
// pip-scale pips for the player's allies, for a house shown the
// production, for a building whose type draws them for all or can be
// occupied) and the veterancy chevron. Expected values by hand from the
// disassembly: the screen points from TacticalClass::CoordsToScreen's
// formula (converted, separately verified) at a height factor of 1/16.
// The draws go through the converted CC_Draw_Shape onto a byte surface
// with recorder blitters; each frame of the test shape is one pixel at
// its own place in the shape's data, so a run's source names the frame
// and its destination the point. The pip-scale pips (slot 276, 0x709A90,
// converted in wave 14b and verified by w14u_pipscale_test) are seen by
// a mark each call draws: a building's empty occupant place (frame 6,
// one place, ShowOccupantPips) or a unit's self-heal sign (frame 20, the
// owner's UnitsSelfHeal), counted apart from the health bar's pips.
// VERIFIES 0x6F64A0
// VERIFIES 0x70A990
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "convert/convertclass.h"
#include "graphics/blitters.h"
#include "graphics/pipshapes.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "tactical/tacticalclass.h"
#include "ui/shapebuttonclass.h"

#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

constexpr int Side = 64;
constexpr int Frames = 21;
constexpr int PixelBase = 0x200;

struct Pip
{
	int Shape; // 0 PIPS.SHP, 1 PIPBRD.SHP
	int Frame;
	int X;
	int Y;
	int Brightness;
};

std::vector<Pip> pips;

// A shape of 21 one-pixel frames, each frame's pixel at its own offset.
struct TestShape
{
	TestShape()
	{
		SHPStruct * const shape = Shape();
		shape->Type = 0;
		shape->Width = 1;
		shape->Height = 1;
		shape->Frames = Frames;
		for (int i = 0; i < Frames; ++i) {
			SHPFrame * const frame = SHPStruct::FrameHeader(shape, i);
			frame->Left = 0;
			frame->Top = 0;
			frame->Width = 1;
			frame->Height = 1;
			frame->Flags = 0;
			frame->Offset = PixelBase + i;
			Bytes[PixelBase + i] = static_cast<unsigned char>(i + 1);
		}
	}
	SHPStruct * Shape() { return reinterpret_cast<SHPStruct *>(Bytes); }
	alignas(8) unsigned char Bytes[PixelBase + Frames] = {};
};

TestShape pipShape;
TestShape bracketShape;
BSurface * screen = nullptr;
int marks = 0;
Point2D lastMark{};

struct Recorder final : Blitter
{
	void Note(void * dst, unsigned char * src, int alvl)
	{
		unsigned char * const base = static_cast<unsigned char *>(screen->Buffer.Block);
		int const at = static_cast<int>(static_cast<unsigned char *>(dst) - base);
		int shape = 0;
		int frame = static_cast<int>(src - pipShape.Bytes) - PixelBase;
		if (frame < 0 || frame >= Frames) {
			shape = 1;
			frame = static_cast<int>(src - bracketShape.Bytes) - PixelBase;
		}
		if (shape == 0 && (frame == 6 || frame == 20)) {
			++marks;
			lastMark = Point2D{at % Side, at / Side};
			return;
		}
		pips.push_back(Pip{shape, frame, at % Side, at / Side, alvl});
	}
	void Blit_Copy(void * dst, unsigned char * src, int, int, unsigned short *, unsigned short *, int alvl, int) override
	{
		Note(dst, src, alvl);
	}
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int, int, unsigned short *, unsigned short *, int alvl, int,
		unsigned short) override
	{
		Note(dst, src, alvl);
	}
	void Blit_Move(void * dst, unsigned char * src, int, int, unsigned short *, unsigned short *, int alvl) override
	{
		Note(dst, src, alvl);
	}
	void Blit_Move_Tinted(void * dst, unsigned char * src, int, int, unsigned short *, unsigned short *, int alvl,
		unsigned short) override
	{
		Note(dst, src, alvl);
	}
};

struct Palette
{
	explicit Palette(Blitter * blitter) : Convert(BytePalette{}, BytePalette{}, &Screen, 1, true)
	{
		for (Blitter *& entry : Convert.Blitters) {
			entry = blitter;
		}
		for (RLEBlitter *& entry : Convert.RLEBlitters) {
			entry = nullptr;
		}
	}
	~Palette()
	{
		for (Blitter *& entry : Convert.Blitters) {
			entry = nullptr;
		}
	}
	BSurface Screen{1, 1, 1, nullptr};
	ConvertClass Convert;
};

// A building type whose extent the test chooses.
struct ExtentType : BuildingTypeClass
{
	CoordStruct * Dimension2(CoordStruct * result) const override
	{
		*result = Extent;
		return result;
	}
	CoordStruct Extent{};
};

bool Is(Pip const & pip, int shape, int frame, int x, int y)
{
	return pip.Shape == shape && pip.Frame == frame && pip.X == x && pip.Y == y && pip.Brightness == 1000;
}

void TestBuilding(HouseClass & house, HouseClass & other)
{
	// Extent 512 x 256 x 160: half (256, 128, 80), far (256, 128). Height
	// factor 1/16: 160 rises 10. The far corner (-256, 128, 160) is
	// (-45, -17); the near side (-256, -128, 160) is (-15, -32); the
	// ground corner (-256, 128, 0) is (-45, -7). The bar: (-17 + 32) / 2 =
	// 7 pips; half health fills 3 of them (3.5 truncated).
	static ExtentType type;
	type.Extent = CoordStruct{512, 256, 160};
	type.Strength = 100;
	type.PipsDrawForAll = false;
	type.CanBeOccupied = false;
	type.MaxNumberOccupants = 1;  // the mark: an empty place, frame 6 at
	type.ShowOccupantPips = true; // the pip location + (6, -1)
	FakeBuilding building;
	building.Type = &type;
	building.Owner = &house;
	building.Health = 50;
	HouseClass::CurrentPlayer = &house;
	Point2D const location{60, 30};
	RectangleStruct const bounds{0, 0, Side, Side};
	pips.clear();
	marks = 0;
	building.TechnoClass::DrawHealthBar(&location, &bounds, true);
	// The first pip at (60 - 45 + 3 + 28, 30 - 17 + 2 + 2 - 14) = (46, 3),
	// each next 4 left and 2 down; yellow health: frame 2, empty: 0.
	Check("building: seven pips", pips.size() == 7);
	if (pips.size() == 7) {
		for (int i = 0; i < 7; ++i) {
			Check("building: pip", Is(pips[i], 0, i < 3 ? 2 : 0, 46 - 4 * i, 3 + 2 * i));
		}
	}
	// The pip-scale pips at the ground corner (15, 23): the mark at (21, 22).
	Check("building: the player's own pip-scale pips at the ground corner", marks == 1
		&& lastMark == Point2D{21, 22});

	// Red health (25): one pip of frame 4 (1.75 truncated), six empty.
	building.Health = 25;
	pips.clear();
	building.TechnoClass::DrawHealthBar(&location, &bounds, false);
	Check("building red: frame 4 then empty", pips.size() == 7 && Is(pips[0], 0, 4, 46, 3) && Is(pips[1], 0, 0, 42, 5));
	// Full health: all seven in frame 1.
	building.Health = 100;
	pips.clear();
	building.TechnoClass::DrawHealthBar(&location, &bounds, false);
	Check("building full: frame 1", pips.size() == 7 && Is(pips[6], 0, 1, 22, 15));
	// Almost nothing left still shows one pip.
	building.Health = 1;
	pips.clear();
	building.TechnoClass::DrawHealthBar(&location, &bounds, false);
	Check("building nearly dead: one red pip", pips.size() == 7 && Is(pips[0], 0, 4, 46, 3) && Is(pips[1], 0, 0, 42, 5));

	// Another house's: pip-scale pips only when the type draws them for
	// all, it can be occupied, or the player is shown the production.
	building.Health = 100;
	HouseClass::CurrentPlayer = &other;
	marks = 0;
	building.TechnoClass::DrawHealthBar(&location, &bounds, false);
	Check("building of another: no pip-scale pips", marks == 0);
	type.PipsDrawForAll = true;
	building.TechnoClass::DrawHealthBar(&location, &bounds, false);
	Check("building of another: PipsDrawForAll", marks == 1);
	type.PipsDrawForAll = false;
	type.CanBeOccupied = true;
	building.TechnoClass::DrawHealthBar(&location, &bounds, false);
	Check("building of another: CanBeOccupied", marks == 2);
	type.CanBeOccupied = false;
	building.DisplayProductionTo = 1u << 3; // the other house's type index
	building.TechnoClass::DrawHealthBar(&location, &bounds, false);
	Check("building of another: shown the production", marks == 3);
	building.DisplayProductionTo = 1u << 4;
	building.TechnoClass::DrawHealthBar(&location, &bounds, false);
	Check("building of another: another house's bit", marks == 3);
	building.DisplayProductionTo = 0;

	// A flat building (a bar of 0 pips): nothing drawn.
	type.Extent = CoordStruct{512, 0, 0};
	pips.clear();
	building.TechnoClass::DrawHealthBar(&location, &bounds, false);
	Check("building flat: no pips", pips.empty());
	Retire(building);
	HouseClass::CurrentPlayer = &house;
}

void TestOthers(HouseClass & house, HouseClass & other)
{
	RectangleStruct const bounds{0, 0, Side, Side};
	Point2D const location{20, 40};

	// A unit: 17 pips from (location.X - 15, location.Y + delta - 25),
	// 2 apart; the bracket (PIPBRD frame 0) at (+1, delta - 26).
	static UnitTypeClass unitType;
	unitType.Strength = 170;
	unitType.PixelSelectionBracketDelta = 4;
	FakeUnit unit;
	unit.Type = &unitType;
	unit.Owner = &house;
	unit.Health = 170;
	unit.IsSelected = false;
	pips.clear();
	marks = 0;
	unit.TechnoClass::DrawHealthBar(&location, &bounds, false);
	Check("unit: 17 pips of frame 16", pips.size() == 17 && Is(pips[0], 0, 16, 5, 19) && Is(pips[16], 0, 16, 37, 19));
	// The pip-scale pips at (10, 50): the self-heal mark at (10 - 5 + 38,
	// 50 - 32).
	Check("unit: the pip-scale pips 10 left and 10 down", marks == 1 && lastMark == Point2D{43, 18});
	unit.IsSelected = true;
	unit.Health = 85; // 8.5 of 17
	pips.clear();
	unit.TechnoClass::DrawHealthBar(&location, &bounds, false);
	Check("unit selected: the bracket, then 8 pips", pips.size() == 9 && Is(pips[0], 1, 0, 21, 18)
		&& Is(pips[1], 0, 17, 5, 19) && Is(pips[8], 0, 17, 19, 19));
	unit.IsSelected = false;
	unit.Health = 42; // 4.2: red (0.247 <= 0.25)
	pips.clear();
	unit.TechnoClass::DrawHealthBar(&location, &bounds, false);
	Check("unit red: 4 pips of frame 18", pips.size() == 4 && Is(pips[3], 0, 18, 11, 19));
	// Another house's unit: no pip-scale pips unless shown the production.
	HouseClass::CurrentPlayer = &other;
	marks = 0;
	unit.TechnoClass::DrawHealthBar(&location, &bounds, false);
	Check("unit of another: none", marks == 0);
	unit.DisplayProductionTo = 1u << 3;
	unit.TechnoClass::DrawHealthBar(&location, &bounds, false);
	Check("unit of another: shown the production", marks == 1);
	unit.DisplayProductionTo = 0;
	// No player: the executable reads its house type (a fault), so only
	// with the fixes.
	if constexpr (Fixes::Enabled) {
		HouseClass::CurrentPlayer = nullptr;
		unit.TechnoClass::DrawHealthBar(&location, &bounds, false);
		Check("unit without a player: none (fix)", marks == 1);
	}
	HouseClass::CurrentPlayer = &house;

	// Infantry: 8 pips from (location.X - 5, location.Y + delta - 24);
	// the bracket (PIPBRD frame 1) at (+11, delta - 25).
	static InfantryTypeClass infantryType;
	infantryType.Strength = 80;
	infantryType.PixelSelectionBracketDelta = 2;
	FakeInfantry soldier;
	soldier.Type = &infantryType;
	soldier.Owner = &house;
	soldier.Health = 80;
	soldier.IsSelected = true;
	pips.clear();
	soldier.TechnoClass::DrawHealthBar(&location, &bounds, false);
	Check("infantry: the bracket, then 8 pips", pips.size() == 9 && Is(pips[0], 1, 1, 31, 17)
		&& Is(pips[1], 0, 16, 15, 18) && Is(pips[8], 0, 16, 29, 18));
	soldier.Health = 40; // 4 of 8, at yellow
	soldier.IsSelected = false;
	pips.clear();
	soldier.TechnoClass::DrawHealthBar(&location, &bounds, false);
	Check("infantry yellow: 4 pips of frame 17", pips.size() == 4 && Is(pips[0], 0, 17, 15, 18));

	// Veterancy: frame 14, 15 or 19 at location + (5, 2), + (5, 4) more
	// for anything but infantry; nothing for a rookie.
	Point2D const at{30, 30};
	struct Case
	{
		char const * what;
		float veterancy;
		int frame;
	};
	Case const cases[] = {
		{"veterancy: rookie", 0.0f, -1},
		{"veterancy: veteran", 1.0f, 14},
		{"veterancy: elite", 2.0f, 15},
		{"veterancy: negative", -0.5f, 19},
	};
	for (Case const & c : cases) {
		unit.Veterancy = VeterancyStruct(c.veterancy);
		soldier.Veterancy = VeterancyStruct(c.veterancy);
		pips.clear();
		unit.TechnoClass::DrawVeterancyPips(&at, &bounds);
		soldier.TechnoClass::DrawVeterancyPips(&at, &bounds);
		if (c.frame < 0) {
			Check(c.what, pips.empty());
		} else {
			Check(c.what, pips.size() == 2 && Is(pips[0], 0, c.frame, 40, 36) && Is(pips[1], 0, c.frame, 35, 32));
		}
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	static BSurface surface(Side, Side, 1, nullptr);
	screen = &surface;
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &surface;
	static Recorder recorder;
	static Palette palette(&recorder);
	ShapeButtonClass::PalettePal = &palette.Convert;
	FileSystem::PIPS_SHP = pipShape.Shape();
	FileSystem::PIPBRD_SHP = bracketShape.Shape();
	TacticalClass::HeightToPixelFactor = 1.0 / 16.0;
	RulesClass::Instance->ConditionYellow = 0.5;
	RulesClass::Instance->ConditionRed = 0.25;

	static HouseTypeClass houseType;
	static HouseTypeClass otherType;
	houseType.ArrayIndex = 2;
	otherType.ArrayIndex = 3;
	static HouseClass house;
	static HouseClass other;
	house.ArrayIndex = 1;
	house.Type = &houseType;
	other.ArrayIndex = 6;
	other.Type = &otherType;

	house.UnitsSelfHeal = 1; // the units' mark

	TestBuilding(house, other);
	TestOthers(house, other);
	house.UnitsSelfHeal = 0;

	HouseClass::CurrentPlayer = nullptr;
	house.Type = nullptr;
	other.Type = nullptr;
	FileSystem::PIPS_SHP = nullptr;
	FileSystem::PIPBRD_SHP = nullptr;
	ShapeButtonClass::PalettePal = nullptr;
	DSurface::Temp = savedTemp;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
