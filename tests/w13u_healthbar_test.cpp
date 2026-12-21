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
#include "ini/cciniclass.h"
#include "library/delta2.h"
#include "library/delta6.h"
#include "library/library.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "tactical/tacticalclass.h"
#include "terraintype/terraintypeclass.h"
#include "types/warheadtypeclass.h"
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

// Library Delta 4 (Phobos 0.4): custom insignia frames (pips.shp here),
// per Gunner weapon mode, Insignia.ShowEnemy=, OnlyOnSelected=, the
// AdjustPos offsets and a building's bracket anchor.
void TestDelta4(HouseClass & house, HouseClass & other)
{
	RectangleStruct const bounds{0, 0, Side, Side};
	Point2D const at{30, 30};
	static UnitTypeClass * const type = new UnitTypeClass("D4INSIG");
	static InfantryTypeClass * const manType = new InfantryTypeClass("D4INSIGM");
	FakeUnit tank;
	tank.Type = type;
	tank.Owner = &house;
	tank.Health = 100;
	FakeInfantry man;
	man.Type = manType;
	man.Owner = &house;
	man.Health = 100;
	HouseClass::CurrentPlayer = &house;
	auto draw = [&](TechnoClass & techno, float veterancy) {
		techno.Veterancy = VeterancyStruct(veterancy);
		pips.clear();
		techno.TechnoClass::DrawVeterancyPips(&at, &bounds);
	};
	auto one = [&](int frame, int x, int y) {
		return pips.size() == 1 && Is(pips[0], 0, frame, x, y);
	};
	CCINIClass ini;
	auto read = [&]() {
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		Library::Read_General(&ini);
		Library::Read_Techno_Type(type, &ini);
		Library::Read_Techno_Type(manType, &ini);
	};
	read();
	draw(tank, 1.0f);
	Check("delta4: no keys, gamemd's veteran frame and place", one(14, 40, 36));
	draw(tank, 0.0f);
	Check("delta4: no keys, a rookie none", pips.empty());
	draw(man, -0.5f);
	Check("delta4: negative, frame 19", one(19, 35, 32));

	ini.WriteString("D4INSIG", "InsigniaFrame", "8");
	ini.WriteString("D4INSIG", "InsigniaFrames", "1,2,3");
	ini.WriteString("D4INSIG", "InsigniaFrame.Elite", "7");
	read();
	draw(tank, 0.0f);
	Check("InsigniaFrames: rookie 1", one(1, 40, 36));
	draw(tank, 1.0f);
	Check("InsigniaFrames: veteran 2", one(2, 40, 36));
	draw(tank, 2.0f);
	Check("InsigniaFrame.Elite over them: 7", one(7, 40, 36));
	ini.WriteString("D4INSIGM", "InsigniaFrame", "8");
	read();
	draw(man, 1.0f);
	Check("InsigniaFrame=: every level", one(8, 35, 32));

	// Weapon modes: Gunner, mode 2 (CurrentWeaponNumber 1).
	type->Gunner = true;
	type->WeaponCount = 2;
	ini.WriteString("D4INSIG", "InsigniaFrame.Weapon2.Veteran", "9");
	read();
	tank.CurrentWeaponNumber = 1;
	draw(tank, 1.0f);
	Check("Weapon2: its veteran frame", one(9, 40, 36));
	draw(tank, 2.0f);
	Check("Weapon2: not given for elite, the type's", one(7, 40, 36));
	tank.CurrentWeaponNumber = 0;
	draw(tank, 1.0f);
	Check("Weapon1: nothing of its own, the type's", one(2, 40, 36));
	type->Gunner = false;
	tank.CurrentWeaponNumber = 1;
	draw(tank, 1.0f);
	Check("not a Gunner: the type's", one(2, 40, 36));
	tank.CurrentWeaponNumber = 0;

	// An enemy's: EnemyInsignia= (yes), Insignia.ShowEnemy=.
	HouseClass::CurrentPlayer = &other;
	draw(tank, 1.0f);
	Check("enemy: shown by default", one(2, 40, 36));
	ini.WriteString("General", "EnemyInsignia", "no");
	read();
	draw(tank, 1.0f);
	Check("enemy: EnemyInsignia=no, none", pips.empty());
	ini.WriteString("D4INSIG", "Insignia.ShowEnemy", "yes");
	read();
	draw(tank, 1.0f);
	Check("enemy: Insignia.ShowEnemy=yes over it", one(2, 40, 36));
	HouseClass::CurrentPlayer = &house;

	// Only on selected ones; the offsets.
	ini.WriteString("AudioVisual", "DrawInsignia.OnlyOnSelected", "yes");
	ini.WriteString("AudioVisual", "DrawInsignia.AdjustPos.Units", "1,2");
	ini.WriteString("AudioVisual", "DrawInsignia.AdjustPos.Infantry", "-3,4");
	read();
	tank.IsSelected = false;
	draw(tank, 1.0f);
	Check("OnlyOnSelected: not selected, none", pips.empty());
	tank.IsSelected = true;
	man.IsSelected = true;
	draw(tank, 1.0f);
	Check("OnlyOnSelected: selected, AdjustPos.Units", one(2, 31, 32));
	draw(man, 1.0f);
	Check("AdjustPos.Infantry", one(8, 27, 34));

	// A building's: AdjustPos.Buildings from its location, or from a corner
	// of its bracket. Extent 512 x 256 x 160 about a centre at (0, 0, 0);
	// height factor 1/16. lefttop (-256, 128, 160) is (-45, -17); bottom
	// (256, 128, 0) is (15, 22).
	static ExtentType buildingType;
	buildingType.Extent = CoordStruct{512, 256, 160};
	buildingType.Strength = 100;
	FakeBuilding building;
	building.Type = &buildingType;
	building.Owner = &house;
	building.Health = 100;
	building.IsSelected = true;
	int const width = buildingType.GetFoundationWidth();
	int const height = buildingType.GetFoundationHeight(false);
	building.Location = CoordStruct{128 - width * 128, 128 - height * 128, 0};
	CoordStruct centre;
	building.GetCoords(&centre);
	Check("building: its centre at the origin", centre.X == 0 && centre.Y == 0 && centre.Z == 0);
	Point2D const place{60, 30};
	building.Veterancy = VeterancyStruct(1.0f);
	pips.clear();
	building.TechnoClass::DrawVeterancyPips(&place, &bounds);
	Check("building: (70, 36) lies past the bounds, nothing", pips.empty());
	Point2D const near{20, 30};
	pips.clear();
	building.TechnoClass::DrawVeterancyPips(&near, &bounds);
	Check("building: AdjustPos.Buildings (10,6) from its location", one(14, 30, 36));
	ini.WriteString("AudioVisual", "DrawInsignia.AdjustPos.BuildingsAnchor", "lefttop");
	read();
	pips.clear();
	building.TechnoClass::DrawVeterancyPips(&place, &bounds);
	Check("BuildingsAnchor=lefttop", one(14, 60 + 10 - 45, 30 + 6 - 17));
	ini.WriteString("AudioVisual", "DrawInsignia.AdjustPos.BuildingsAnchor", "Bottom");
	read();
	pips.clear();
	building.TechnoClass::DrawVeterancyPips(&near, &bounds);
	Check("BuildingsAnchor=Bottom (any case)", one(14, 20 + 10 + 15, 30 + 6 + 22));

	// A disguise the player sees (theirs, unsensed): the disguise type's
	// insignia, its house's for the enemy check (delta4disguise.cpp).
	ini.WriteString("AudioVisual", "DrawInsignia.OnlyOnSelected", "no");
	ini.WriteString("D4INSIGD", "InsigniaFrame.Veteran", "12");
	static UnitTypeClass * const guise = new UnitTypeClass("D4INSIGD");
	read();
	Library::Read_Techno_Type(guise, &ini);
	tank.Owner = &other;
	tank.Location = Centre(5, 5);
	tank.Disguised = true;
	tank.Disguise = guise;
	tank.DisguisedAsHouse = &house;
	draw(tank, 1.0f);
	Check("disguised: the disguise's frame", one(12, 31, 32));
	tank.DisguisedAsHouse = &other;
	draw(tank, 1.0f);
	Check("disguised as theirs, EnemyInsignia=no: none", pips.empty());
	static TerrainTypeClass * const tree = new TerrainTypeClass("D4INSIGT");
	tank.Disguise = tree;
	tank.DisguisedAsHouse = &house;
	draw(tank, 1.0f);
	Check("disguised as a tree: none", pips.empty());
	ini.WriteString("General", "DisguiseBlinkingVisibility", "all");
	read();
	Library::Read_Techno_Type(guise, &ini);
	tank.Disguise = guise;
	draw(tank, 1.0f);
	Check("blinking to the player: its own insignia (shown to enemies)", one(2, 31, 32));
	tank.Disguised = false;
	tank.Disguise = nullptr;
	tank.DisguisedAsHouse = nullptr;
	tank.Owner = &house;

	Library::Clear();
	draw(tank, 1.0f);
	Check("out of the series: gamemd's again", one(14, 40, 36));
	HouseClass::CurrentPlayer = nullptr;
}

} // namespace

// Library Delta 6 (Phobos 0.5): Pips.HideIfNoStrength= leaves out the
// bracket of a spent shield (a selected unit's), and a building's line of
// empty pips.
struct ShieldTank : FakeUnit {
	Layer InWhichLayer() const override { return Layer::Ground; }
};

void TestDelta6Shield(HouseClass & house)
{
	RectangleStruct const bounds{0, 0, Side, Side};
	Point2D const at{30, 30};
	static UnitTypeClass * const type = new UnitTypeClass("D6SHTANK");
	static WarheadTypeClass * const smash = new WarheadTypeClass("D6SHSMASH");
	ShieldTank tank;
	tank.Type = type;
	tank.Owner = &house;
	tank.Health = 100;
	tank.IsAlive = true;
	tank.IsOnMap = true;
	tank.InLimbo = false;
	tank.IsSelected = true;
	CCINIClass ini;
	ini.WriteString("ShieldTypes", "0", "D6SHIDE");
	ini.WriteString("D6SHIDE", "Strength", "100");
	ini.WriteString("D6SHIDE", "Pips.HideIfNoStrength", "yes");
	ini.WriteString("D6SHTANK", "ShieldType", "D6SHIDE");
	ini.WriteString("D6SHSMASH", "Shield.Break", "yes");
	auto spent = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Delta2::Read_Shield_Types(&ini);
		Library::Read_Techno_Type(type, &ini);
		Library::Read_Warhead_Type(smash, &ini);
		Library::Delta2::Update_Shield(&tank);
		int damage = 1;
		Library::Delta2::Shield_Takes(&tank, &damage, 0, smash, false);
		pips.clear();
	};
	auto brackets = [&]() {
		int count = 0;
		for (Pip const & pip : pips) {
			count += pip.Shape == 1 ? 1 : 0;
		}
		return count;
	};
	spent(Library::Id::Delta5);
	Library::Delta2::Draw_Shield(&tank, &at, &bounds, 0);
	Check("delta5 HideIfNoStrength: spent, the bracket alone",
		Library::Delta2::Shield_Strength(&tank) == 0 && brackets() == 1 && pips.size() == 1);
	pips.clear();
	Library::Delta2::Draw_Building_Shield(&tank, at, 5, &bounds);
	CheckIs("delta5: a building's five empty pips", static_cast<int>(pips.size()), 5);
	spent(Library::Id::Delta6);
	Library::Delta2::Draw_Shield(&tank, &at, &bounds, 0);
	Check("delta6 HideIfNoStrength: spent, nothing", Library::Delta2::Shield_Strength(&tank) == 0 && pips.empty());
	Library::Delta2::Draw_Building_Shield(&tank, at, 5, &bounds);
	Check("delta6: no building pips", pips.empty());
	Library::Delta2::Forget_Shield(&tank);
	Library::Clear();
}

// Library Delta 6 (Phobos 0.5): passenger-based insignias
// (InsigniaFrame.PassengersN= and the rest, by the passengers' sizes added
// up) and InsigniaTypes (InsigniaType=, InsigniaType.PassengersN=) over
// the type's own keys, key by key.
void TestDelta6Insignia(HouseClass & house)
{
	RectangleStruct const bounds{0, 0, Side, Side};
	Point2D const at{30, 30};
	static UnitTypeClass * const type = new UnitTypeClass("D6INSIG");
	static InfantryTypeClass * const riderType = new InfantryTypeClass("D6INSIGR");
	type->Passengers = 2;
	riderType->TechnoTypeClass::Size = 1.0;
	FakeUnit tank;
	tank.Type = type;
	tank.Owner = &house;
	tank.Health = 100;
	FakeInfantry first;
	first.Type = riderType;
	FakeInfantry second;
	second.Type = riderType;
	HouseClass::CurrentPlayer = &house;
	auto carry = [&](int count) {
		first.NextObject = count > 1 ? &second : nullptr;
		second.NextObject = nullptr;
		tank.Passengers.FirstPassenger = count > 0 ? &first : nullptr;
		tank.Passengers.NumPassengers = count;
	};
	auto frame = [&](int count, float veterancy) {
		carry(count);
		tank.Veterancy = VeterancyStruct(veterancy);
		pips.clear();
		tank.TechnoClass::DrawVeterancyPips(&at, &bounds);
		return pips.size() == 1 ? pips[0].Frame : pips.empty() ? -1 : -2;
	};
	CCINIClass ini;
	ini.WriteString("D6INSIG", "InsigniaFrame.Passengers0", "3");
	ini.WriteString("D6INSIG", "InsigniaFrame.Passengers2.Veteran", "5");
	ini.WriteString("D6INSIG", "InsigniaType.Passengers1", "D6ITYPE");
	ini.WriteString("D6INSIG", "InsigniaType", "D6IBASE");
	ini.WriteString("InsigniaTypes", "0", "D6ITYPE");
	ini.WriteString("InsigniaTypes", "1", "D6IBASE");
	ini.WriteString("D6ITYPE", "InsigniaFrame.Veteran", "4"); // (6 is the occupant mark)
	ini.WriteString("D6IBASE", "InsigniaFrame.Elite", "11");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&ini);
		Library::Read_Techno_Type(type, &ini);
	};
	read(Library::Id::Delta5);
	CheckIs("delta5 Passengers0: gamemd's veteran", frame(0, 1.0f), 14);
	CheckIs("delta5 InsigniaType: gamemd's elite", frame(2, 2.0f), 15);
	read(Library::Id::Delta6);
	CheckIs("delta6 empty: Passengers0's frame", frame(0, 1.0f), 3);
	CheckIs("delta6 empty, elite: Passengers0's InsigniaFrame= for every level", frame(0, 2.0f), 3);
	CheckIs("delta6 two aboard: Passengers2.Veteran", frame(2, 1.0f), 5);
	CheckIs("delta6 two aboard, elite: the InsigniaType's elite", frame(2, 2.0f), 11);
	CheckIs("delta6 one aboard: InsigniaType.Passengers1's veteran", frame(1, 1.0f), 4);
	CheckIs("delta6 one aboard, rookie: none given, gamemd's none", frame(1, 0.0f), -1);
	carry(0);
	Library::Clear();
	type->Passengers = 0;
}

// Library Delta 6 (Phobos 0.5): HealthBar.HidePips= leaves out the
// health pips (the pip-scale pips stay); HealthBar.Permanent= and
// .PipScale= draw the bar of one neither selected nor hovered
// (Draw_Permanent_Bar, from DrawExtras): the health with Permanent=, the
// pip-scale pips with PipScale=.
void TestDelta6(HouseClass & house)
{
	RectangleStruct const bounds{0, 0, Side, Side};
	Point2D const location{20, 40};
	static UnitTypeClass * const type = new UnitTypeClass("D6BAR");
	type->Strength = 170;
	type->PixelSelectionBracketDelta = 4;
	FakeUnit unit;
	unit.Type = type;
	unit.Owner = &house;
	unit.Health = 170;
	unit.IsSelected = false;
	HouseClass::CurrentPlayer = &house;
	auto keys = [&](Library::Id id, char const * key) {
		CCINIClass ini;
		if (key != nullptr) {
			ini.WriteString("D6BAR", key, "yes");
		}
		Library::Clear();
		Library::Select(id);
		Library::Read_Techno_Type(type, &ini);
		pips.clear();
		marks = 0;
	};
	keys(Library::Id::Delta5, "HealthBar.HidePips");
	unit.TechnoClass::DrawHealthBar(&location, &bounds, false);
	Check("delta5 HidePips: 17 pips", pips.size() == 17 && marks == 1);
	keys(Library::Id::Delta6, "HealthBar.HidePips");
	unit.TechnoClass::DrawHealthBar(&location, &bounds, false);
	Check("delta6 HidePips: no health pips, the pip-scale pips", pips.empty() && marks == 1);
	keys(Library::Id::Delta6, nullptr);
	Library::Delta6::Draw_Permanent_Bar(&unit, &location, &bounds);
	Check("delta6 no keys: no permanent bar", !Library::Delta6::Permanent_Bar(&unit) && pips.empty() && marks == 0);
	keys(Library::Id::Delta5, "HealthBar.Permanent");
	Check("delta5 Permanent: not read", !Library::Delta6::Permanent_Bar(&unit));
	keys(Library::Id::Delta6, "HealthBar.Permanent");
	Library::Delta6::Draw_Permanent_Bar(&unit, &location, &bounds);
	Check("delta6 Permanent: 17 pips, no pip-scale pips", pips.size() == 17 && Is(pips[0], 0, 16, 5, 19) && marks == 0);
	pips.clear();
	unit.TechnoClass::DrawHealthBar(&location, &bounds, false);
	Check("delta6 Permanent: the selected bar as before", pips.size() == 17 && marks == 1);
	keys(Library::Id::Delta6, "HealthBar.Permanent.PipScale");
	Library::Delta6::Draw_Permanent_Bar(&unit, &location, &bounds);
	Check("delta6 PipScale: the pip-scale pips alone", pips.empty() && marks == 1);
	Library::Clear();
}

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
	TestDelta4(house, other);
	TestDelta6(house);
	TestDelta6Insignia(house);
	TestDelta6Shield(house);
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
