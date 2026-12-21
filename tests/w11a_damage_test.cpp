// VERIFIES 0x489280 (MapClass::DamageArea)
// Expected values by hand from the disassembly. Distances that go through
// the game's inexact square root (Math::sqrt) are asked of it with the
// hand-computed sum; the rocking direction is worked out again here with
// the same chopped arithmetic (runtime/fpu.h); what depends on the
// scenario's random numbers is compared with a second generator on the
// same seed. ComputedLevelHeight (0x89E870) and the bridge height
// (0x89E864) are set to 100 and 400 here.
//
// Branches of DamageArea and where they are pinned:
//   early exits (no damage, Inert, no warhead)            TestBasics
//   reach, the cells of the spread, distances             TestBasics
//   the source, dead / limbo / off-map objects            TestBasics
//   HarvesterImmune                                       TestBasics
//   buildings (distance by cell, InvisibleInGame)         TestBuildings
//   aircraft from the tracker, half distance in the air   TestAir
//   what is on a bridge (AltObject)                       TestAir
//   the nullified blast (iron curtain)                    TestNullified
//   overlays: ore, walls, the untargetable cell           TestOverlays
//   the Rocker                                            TestRocker
//   bridges, high and low                                 TestBridges
//   the barrel and the warhead's particles                TestBarrel
// Library Alpha 2 (RockPatch 1.05, TrainBridgeSet): a middle piece of the
// rail set (here at 60) and the rail overlays 0x3B and 0x3C take hits as
// the concrete bridge's (TestBridges).
//
// Not pinned: the group the vector could not take (its AddItem does not
// fail here); a spread above 11 cells. The barrel's debris piece is made
// (VoxelAnimClass is concrete since wave 25a); so are the particle systems
// of the barrel (BarrelParticle, for nobody) and of the warhead (its
// Particle, for the source house), 0x62DC50 (concrete since wave 27c2):
// their types hold no particle type, so SpawnParticle adds none; the game
// is not running, so they stay in limbo; they are deleted again.
#include "alpha2_rail.h"
#include "w10a_world.h"
#include "w12a_typerules.h"
#include "w27c2_systems.h"

#include "aircraft/aircrafttrackerclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/initialvalues.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/math.h"
#include "runtime/priorityqueue.h"
#include "types/tiberiumclass.h"
#include "trigger/destroyedobjects.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"
#include "voxelanim/voxelanimclass.h"
#include "voxelanim/voxelanimtypeclass.h"
#include "w18a_testqueue.h"

#include <initializer_list>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

constexpr int OverlayCount = 0xF0;
constexpr int TileCount = 80;
constexpr int RailSet = 60;
constexpr int LevelHeight = 100;
constexpr int BridgeHeight = 400;

struct WideTile
{
	IsoTileFile Header;
	IsoTileCellImage * Cells[16];
	IsoTileCellImage Images[16];

	WideTile()
	{
		Header.CellsAcross = 16;
		Header.CellsDown = 1;
		Header.CellWidth = 60;
		Header.CellHeight = 30;
		for (int i = 0; i < 16; ++i) {
			Images[i] = IsoTileCellImage{};
			Images[i].Flags = 4;
			Cells[i] = &Images[i];
		}
	}
	SHPStruct * AsImage() { return reinterpret_cast<SHPStruct *>(&Header); }
};

struct Things
{
	OverlayTypeClass Overlays[OverlayCount];
	OverlayTypeClass * OverlayItems[OverlayCount];
	IsometricTileTypeClass Tiles[TileCount];
	IsometricTileTypeClass * TileItems[TileCount];
	WideTile Wide;
	WarheadTypeClass Warhead;
	WarheadTypeClass C4;
	UnitTypeClass UnitType;
	UnitTypeClass Harvester;
	BuildingTypeClass BuildingType;
	AnimTypeClass Explosion;
	HouseClass House;
};
Things * thingsPointer = nullptr;
#define things (*thingsPointer)

// One call of slot 91.
struct Blow
{
	ObjectClass * Target;
	int Damage;
	int Distance;
	WarheadTypeClass * Warhead;
	ObjectClass * Attacker;
	bool IgnoreDefenses;
	bool PreventEscape;
	HouseClass * House;
};
std::vector<Blow> blows;

// A techno that records the blows and whose iron curtain and flight the
// test sets.
struct Struck : FakeTechno
{
	using FakeTechno::FakeTechno;
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override
	{
		blows.push_back(Blow{this, *damage, distance, warhead, attacker, ignoreDefenses, preventPassengerEscape, attackingHouse});
		return DamageState::Unaffected;
	}
	bool IsIronCurtained() const override { return Curtained; }
	bool IsInAir() const override { return Flying; }
	// The cell the aircraft tracker last saw, remembered as a foot does
	// (Remove finds the list by it).
	CellStruct * GetLastFlightMapCoords(CellStruct * result) const override
	{
		*result = FlightCell;
		return result;
	}
	void SetLastFlightMapCoords(CellStruct cell) override { FlightCell = cell; }
	bool Curtained = false;
	bool Flying = false;
	CellStruct FlightCell{};
};

CoordStruct Centre(int x, int y, int z = 0)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, z};
}

// Puts `object` on the map at `where`, first in the cell's list (or the
// bridge list).
void Place(ObjectClass & object, CoordStruct const & where, bool onBridge = false)
{
	object.Location = where;
	object.InLimbo = false;
	object.IsOnMap = true;
	object.IsAlive = true;
	object.Health = 100;
	CellClass & cell = world.At(where.X / 256, where.Y / 256);
	ObjectClass *& list = onBridge ? cell.AltObject : cell.FirstObject;
	object.NextObject = list;
	list = &object;
}

void Clear()
{
	world.Reset();
	World::Forget();
	blows.clear();
	MapClass::Instance.CellStructs1.Clear();
	MapClass::Instance.ZoneConnections.Clear();
	things.Warhead.CellSpread = 0.0f;
	things.Warhead.Wall = false;
	things.Warhead.WallAbsoluteDestroyer = false;
	things.Warhead.Wood = false;
	things.Warhead.Tiberium = false;
	things.Warhead.Rocker = false;
	things.Warhead.Particle = nullptr;
	world.Scenario.SpecialFlags = 0;
	world.Rules.CrushWarhead = nullptr;
	world.Rules.IonCannonWarhead = nullptr;
}

int Hits(ObjectClass const & object)
{
	int count = 0;
	for (Blow const & blow : blows) {
		if (blow.Target == &object) {
			++count;
		}
	}
	return count;
}

Blow const * Last(ObjectClass const & object)
{
	for (std::size_t i = blows.size(); i > 0; --i) {
		if (blows[i - 1].Target == &object) {
			return &blows[i - 1];
		}
	}
	return nullptr;
}

DamageAreaResult Blast(CoordStruct const & at, int damage, TechnoClass * source = nullptr, bool affectsTiberium = true,
	HouseClass * house = nullptr)
{
	return MapClass::DamageArea(at, damage, source, &things.Warhead, affectsTiberium, house);
}

void TestBasics()
{
	WarheadTypeClass & warhead = things.Warhead;

	// The early exits.
	Clear();
	{
		Struck target(AbstractType::Infantry);
		Place(target, Centre(5, 5));
		Check("no damage: Missed", Blast(Centre(5, 5), 0) == DamageAreaResult::Missed && blows.empty());
		world.Scenario.SpecialFlags = static_cast<unsigned>(ScenarioFlag::Inert);
		Check("an Inert scenario: Missed", Blast(Centre(5, 5), 100) == DamageAreaResult::Missed && blows.empty());
		world.Scenario.SpecialFlags = 0;
		Check("no warhead: Missed", MapClass::DamageArea(Centre(5, 5), 100, nullptr, nullptr, true, nullptr)
			== DamageAreaResult::Missed && blows.empty());

		// A blast with no spread on a techno at its very place.
		Struck source(AbstractType::Infantry);
		Check("a hit: Hit", Blast(Centre(5, 5), 100, &source, true, &things.House) == DamageAreaResult::Hit);
		Check("a hit: the damage, distance 0, the warhead, the source and its house, both flags clear", blows.size() == 1
			&& blows[0].Target == &target && blows[0].Damage == 100 && blows[0].Distance == 0 && blows[0].Warhead == &warhead
			&& blows[0].Attacker == &source && !blows[0].IgnoreDefenses && !blows[0].PreventEscape
			&& blows[0].House == &things.House);
		// Out of reach (the reach is CellSpread x 256 leptons: 0 here).
		blows.clear();
		CoordStruct beside = Centre(5, 5);
		beside.X += 30;
		Check("out of reach: Missed", Blast(beside, 100) == DamageAreaResult::Missed && blows.empty());
		// A reach of 0.2 cells is 51 leptons: 30 and 40 off is 50 away.
		warhead.CellSpread = 0.2f;
		beside.Y += 40;
		Check("in reach by 1 lepton", Blast(beside, 100) == DamageAreaResult::Hit && blows.size() == 1
			&& blows[0].Distance == FPU::Ftol(Math::sqrt(2500.0)));
		blows.clear();
		warhead.CellSpread = 0.19f; // 48 leptons
		Check("out of reach by 2", Blast(beside, 100) == DamageAreaResult::Missed);
		world.At(5, 5).FirstObject = nullptr;
	}

	// The cells: CellSpread + 0.99, truncated, is the ring of the spread
	// table. With CellSpread 1 the eight cells around are in, and what
	// stands at their centres is 256 or 362 leptons away.
	Clear();
	{
		warhead.CellSpread = 1.0f;
		Struck east(AbstractType::Infantry);
		Struck corner(AbstractType::Infantry);
		Struck far(AbstractType::Infantry);
		Place(east, Centre(6, 5));
		Place(corner, Centre(6, 6));
		Place(far, Centre(7, 5));
		Check("spread 1: Hit", Blast(Centre(5, 5), 100) == DamageAreaResult::Hit);
		Check("spread 1: the cell beside, at 256", Hits(east) == 1 && Last(east)->Distance == FPU::Ftol(Math::sqrt(65536.0)));
		Check("spread 1: the corner cell is listed but out of reach; two cells away is not listed", Hits(corner) == 0
			&& Hits(far) == 0);
		// CellSpread 0.5: 1.49 truncates to ring 1, but the reach is 128.
		blows.clear();
		warhead.CellSpread = 0.5f;
		Check("spread 0.5: the cell beside is out of reach", Blast(Centre(5, 5), 100) == DamageAreaResult::Missed);
		// (The ring for small spreads is seen by a wall next door: see
		// TestOverlays.)
		// CellSpread 2: the cell two away, at 512.
		warhead.CellSpread = 2.0f;
		Blast(Centre(5, 5), 100);
		Check("spread 2: two cells away, and the corner now", Hits(far) == 1 && Hits(corner) == 1 && Hits(east) == 1);
		world.At(6, 5).FirstObject = nullptr;
		world.At(6, 6).FirstObject = nullptr;
		world.At(7, 5).FirstObject = nullptr;
	}

	// Every object of the cell's list takes it; the dead, those in limbo,
	// those off the map and those with no health do not.
	Clear();
	{
		Struck a(AbstractType::Infantry);
		Struck dead(AbstractType::Infantry);
		Struck limbo(AbstractType::Infantry);
		Struck offMap(AbstractType::Infantry);
		Struck spent(AbstractType::Infantry);
		Struck b(AbstractType::Infantry);
		for (Struck * each : {&a, &dead, &limbo, &offMap, &spent, &b}) {
			Place(*each, Centre(5, 5));
		}
		dead.IsAlive = false;
		limbo.InLimbo = true;
		offMap.IsOnMap = false;
		spent.Health = 0;
		Check("a list: Hit", Blast(Centre(5, 5), 100) == DamageAreaResult::Hit);
		Check("a list: only the live ones on the map", blows.size() == 2 && Hits(a) == 1 && Hits(b) == 1);
		// In the cell's order (b was placed last and is first in the list).
		Check("a list: in the list's order", blows.size() == 2 && blows[0].Target == &b && blows[1].Target == &a);
		// Each gets its own copy of the amount.
		Check("a list: the full amount each", blows.size() == 2 && blows[0].Damage == 100 && blows[1].Damage == 100);
		world.At(5, 5).FirstObject = nullptr;
	}

	// The source itself is spared, unless its type has DamageSelf, or the
	// warhead is the rules' crush warhead.
	Clear();
	{
		Struck source(AbstractType::Infantry);
		source.TypePtr = &things.UnitType;
		Place(source, Centre(5, 5));
		things.UnitType.DamageSelf = false;
		Check("the source is spared: Missed", Blast(Centre(5, 5), 100, &source) == DamageAreaResult::Missed);
		things.UnitType.DamageSelf = true;
		Check("unless its type has DamageSelf", Blast(Centre(5, 5), 100, &source) == DamageAreaResult::Hit && Hits(source) == 1);
		things.UnitType.DamageSelf = false;
		world.Rules.CrushWarhead = &warhead;
		Check("or for the crush warhead", Blast(Centre(5, 5), 100, &source) == DamageAreaResult::Hit && Hits(source) == 2);
		world.Rules.CrushWarhead = nullptr;
		world.At(5, 5).FirstObject = nullptr;
	}

	// HarvesterImmune: a unit whose type is one of the rules' harvesters
	// is spared.
	Clear();
	{
		Struck harvester(AbstractType::Unit);
		harvester.TypePtr = &things.Harvester;
		Struck tank(AbstractType::Unit);
		tank.TypePtr = &things.UnitType;
		Struck soldier(AbstractType::Infantry);
		soldier.TypePtr = &things.Harvester; // not a unit: the list is not asked
		Place(harvester, Centre(5, 5));
		Place(tank, Centre(5, 5));
		Place(soldier, Centre(5, 5));
		UnitTypeClass * harvesters[1] = {&things.Harvester};
		LentArray<UnitTypeClass *> lent(world.Rules.HarvesterUnit, harvesters, 1);
		Blast(Centre(5, 5), 100);
		Check("without the flag harvesters are hit", Hits(harvester) == 1 && Hits(tank) == 1 && Hits(soldier) == 1);
		blows.clear();
		world.Scenario.SpecialFlags = static_cast<unsigned>(ScenarioFlag::HarvesterImmune);
		Blast(Centre(5, 5), 100);
		Check("HarvesterImmune spares the harvester units only", Hits(harvester) == 0 && Hits(tank) == 1 && Hits(soldier) == 1);
		world.At(5, 5).FirstObject = nullptr;
	}
	Clear();
}

void TestBuildings()
{
	WarheadTypeClass & warhead = things.Warhead;
	Clear();
	warhead.CellSpread = 1.0f;
	FakeBuilding building;
	building.Type = &things.BuildingType;
	// The building's own position does not matter: it is as far away as
	// the cell of it that the blast reached.
	Place(building, CoordStruct{1, 1, 0});
	world.At(0, 0).FirstObject = nullptr;
	building.NextObject = nullptr;
	world.At(5, 5).FirstObject = &building;
	CoordStruct at = Centre(5, 5);
	at.X += 60; // off the cell's centre
	Check("building: in the blast's own cell", MapClass::DamageArea(at, 100, nullptr, &warhead, true, nullptr) == DamageAreaResult::Hit
		&& building.DamagesReceived == 1 && building.LastDamageDistance == 0 && building.LastDamage == 100);
	// More than two levels above the cell: the distance to the cell's
	// centre less two levels.
	at.Z = 2 * LevelHeight + 1;
	MapClass::DamageArea(at, 100, nullptr, &warhead, true, nullptr);
	int const high = FPU::Ftol(Math::sqrt(60.0 * 60.0 + static_cast<double>(at.Z) * at.Z)) - 2 * LevelHeight;
	Check("building: a blast more than two levels up", building.DamagesReceived == 2 && building.LastDamageDistance == high);
	at.Z = 2 * LevelHeight;
	MapClass::DamageArea(at, 100, nullptr, &warhead, true, nullptr);
	Check("building: exactly two levels up is still 0", building.DamagesReceived == 3 && building.LastDamageDistance == 0);
	// A cell of it beside the blast's cell: the distance to that cell's
	// centre.
	world.At(5, 5).FirstObject = nullptr;
	world.At(6, 5).FirstObject = &building;
	at = Centre(5, 5);
	MapClass::DamageArea(at, 100, nullptr, &warhead, true, nullptr);
	Check("building: through the cell beside, at 256", building.DamagesReceived == 4
		&& building.LastDamageDistance == FPU::Ftol(Math::sqrt(65536.0)));
	// Listed once per cell reached: two cells, two blows.
	world.At(5, 5).FirstObject = &building;
	MapClass::DamageArea(at, 100, nullptr, &warhead, true, nullptr);
	Check("building: once for each of its cells in reach", building.DamagesReceived == 6);
	// An InvisibleInGame type is passed over.
	things.BuildingType.InvisibleInGame = true;
	Check("building: InvisibleInGame: Missed", MapClass::DamageArea(at, 100, nullptr, &warhead, true, nullptr)
		== DamageAreaResult::Missed && building.DamagesReceived == 6);
	things.BuildingType.InvisibleInGame = false;
	world.At(5, 5).FirstObject = nullptr;
	world.At(6, 5).FirstObject = nullptr;
	building.InLimbo = true;
	building.IsOnMap = false;
	Clear();
}

void TestAir()
{
	WarheadTypeClass & warhead = things.Warhead;

	// An aircraft in the air counts as half as far away.
	Clear();
	{
		warhead.CellSpread = 0.5f; // reach 128; the ring takes the cell beside
		Struck plane(AbstractType::Aircraft);
		plane.Flying = true;
		Struck parked(AbstractType::Aircraft);
		Struck walker(AbstractType::Infantry);
		walker.Flying = true; // only aircraft are asked
		Place(plane, Centre(6, 5));
		Place(parked, Centre(6, 5));
		Place(walker, Centre(6, 5));
		Check("half distance: Hit", Blast(Centre(5, 5), 100) == DamageAreaResult::Hit);
		Check("half distance: only the aircraft in the air, at 128", blows.size() == 1 && Hits(plane) == 1
			&& Last(plane)->Distance == FPU::Ftol(Math::sqrt(65536.0)) / 2);
		world.At(6, 5).FirstObject = nullptr;
	}

	// A blast above the ground asks the aircraft tracker for what flies
	// within CellSpread cells.
	Clear();
	{
		warhead.CellSpread = 1.0f;
		Struck flyer(AbstractType::Aircraft);
		flyer.Location = Centre(5, 5, 500);
		flyer.InLimbo = false;
		flyer.IsOnMap = true;
		flyer.Health = 100;
		AircraftTrackerClass::Instance.Add(&flyer);
		CoordStruct at = Centre(5, 5, 440);
		Check("tracker: an aircraft above the ground is found", Blast(at, 100) == DamageAreaResult::Hit && Hits(flyer) == 1
			&& Last(flyer)->Distance == 60);
		blows.clear();
		at.Z = 0;
		Check("tracker: not by a blast on the ground", Blast(at, 100) == DamageAreaResult::Missed);
		at.Z = 200; // 300 below it: out of reach
		Check("tracker: out of reach", Blast(at, 100) == DamageAreaResult::Missed);
		at.Z = 440;
		flyer.Health = 0;
		Check("tracker: no health", Blast(at, 100) == DamageAreaResult::Missed);
		flyer.Health = 100;
		flyer.IsOnMap = false;
		Check("tracker: off the map", Blast(at, 100) == DamageAreaResult::Missed);
		flyer.IsOnMap = true;
		flyer.IsAlive = false;
		Check("tracker: dead", Blast(at, 100) == DamageAreaResult::Missed);
		flyer.IsAlive = true;
		AircraftTrackerClass::Instance.Remove(&flyer);
		Check("tracker: no longer listed", Blast(at, 100) == DamageAreaResult::Missed);
		flyer.InLimbo = true;
	}

	// Taking off or landing, low in its cell and listed by the tracker:
	// gamemd hits it twice, once for each list. LIBRARY Delta6 (Phobos
	// 0.5's fix): once, from the tracker.
	for (Library::Id const id : {Library::Id::Delta5, Library::Id::Delta6}) {
		Clear();
		warhead.CellSpread = 1.0f;
		Struck lifting(AbstractType::Aircraft);
		Place(lifting, Centre(5, 5, 100));
		AircraftTrackerClass::Instance.Add(&lifting);
		Library::Select(id);
		Check(id == Library::Id::Delta6 ? "low in the air, delta6: hit once" : "low in the air, delta5: hit twice",
			Blast(Centre(5, 5, 40), 100) == DamageAreaResult::Hit
			&& Hits(lifting) == (id == Library::Id::Delta6 ? 1 : 2) && blows.front().Distance == 60);
		Library::Clear();
		AircraftTrackerClass::Instance.Remove(&lifting);
		world.At(5, 5).FirstObject = nullptr;
		lifting.InLimbo = true;
	}

	// On a bridge cell a blast more than half a bridge height above the
	// ground strikes what is on the bridge, not what is under it.
	Clear();
	{
		warhead.CellSpread = 1.0f;
		Struck under(AbstractType::Infantry);
		Struck above(AbstractType::Infantry);
		Place(under, Centre(5, 5));
		Place(above, Centre(5, 5, BridgeHeight), true);
		CoordStruct at = Centre(5, 5, BridgeHeight);
		Blast(at, 100);
		Check("bridge: no bridge at the cell: the ground list", Hits(under) == 0 && Hits(above) == 0);
		// (The ground object is 400 below the blast: out of reach.)
		at.Z = 0;
		Blast(at, 100);
		Check("bridge: a blast on the ground reaches what is under", Hits(under) == 1 && Hits(above) == 0);
		blows.clear();
		world.At(5, 5).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
		at.Z = BridgeHeight / 2;
		Blast(at, 100);
		Check("bridge: exactly half a bridge height up is still the ground list", Hits(under) == 1 && Hits(above) == 0);
		blows.clear();
		at.Z = BridgeHeight / 2 + 1;
		Blast(at, 100);
		Check("bridge: above that the bridge's list", Hits(under) == 0 && Hits(above) == 1);

		// LIBRARY Delta4 (Phobos 0.4): both levels of every cell, each at
		// its own distance. Two cells' spread (512) reaches 400 down, and
		// a cell beside at sqrt(256^2 + 400^2) = 474; one cell's does not.
		warhead.CellSpread = 2.0f;
		Struck beside(AbstractType::Infantry);
		Place(beside, Centre(6, 5));
		at.Z = BridgeHeight;
		Library::Clear();
		blows.clear();
		Blast(at, 100);
		Check("both levels: gamemd, a blast on the bridge spares the ground under it and beside it",
			Hits(under) == 0 && Hits(beside) == 0 && Hits(above) == 1);
		Library::Clear();
		Library::Select(Library::Id::Delta3);
		blows.clear();
		Blast(at, 100);
		Check("both levels: Delta3 as gamemd", Hits(under) == 0 && Hits(beside) == 0 && Hits(above) == 1);
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		blows.clear();
		Blast(at, 100);
		Check("both levels: Delta4, a blast on the bridge reaches the ground under it and beside it",
			Hits(under) == 1 && Hits(beside) == 1 && Hits(above) == 1);
		Check("both levels: Delta4, the ground under it at its distance",
			Last(under) != nullptr && Last(under)->Distance == BridgeHeight);
		at.Z = 0;
		blows.clear();
		Blast(at, 100);
		Check("both levels: Delta4, a blast on the ground reaches the bridge over it",
			Hits(under) == 1 && Hits(beside) == 1 && Hits(above) == 1);
		warhead.CellSpread = 1.0f;
		at.Z = BridgeHeight;
		blows.clear();
		Blast(at, 100);
		Check("both levels: Delta4, one cell's spread does not reach the ground",
			Hits(under) == 0 && Hits(beside) == 0 && Hits(above) == 1);
		Library::Clear();
		world.At(5, 5).FirstObject = nullptr;
		world.At(5, 5).AltObject = nullptr;
		world.At(6, 5).FirstObject = nullptr;
	}
	Clear();
}

// LIBRARY Delta6 CellSpread.Cylinder=, AffectsAir=, AffectsGround= (Phobos 0.5).
void TestSpread()
{
	WarheadTypeClass & warhead = *new WarheadTypeClass("W11ASPREAD"); // kept
	CCINIClass ini;
	ini.WriteString("W11ASPREAD", "CellSpread.Cylinder", "yes");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_Warhead_Type(&warhead, &ini);
	};
	Clear();
	warhead.CellSpread = 1.0f; // 256
	Struck walker(AbstractType::Infantry);
	Place(walker, Centre(6, 5));
	Struck flyer(AbstractType::Aircraft);
	flyer.Location = Centre(5, 5, 600);
	flyer.Height = 600;
	flyer.InLimbo = false;
	flyer.IsOnMap = true;
	flyer.IsAlive = true;
	flyer.Health = 100;
	AircraftTrackerClass::Instance.Add(&flyer);
	FakeBuilding building;
	building.Type = &things.BuildingType;
	Place(building, CoordStruct{1, 1, 0});
	world.At(0, 0).FirstObject = nullptr;
	building.NextObject = nullptr;
	world.At(5, 5).FirstObject = &building;
	CoordStruct const at = Centre(5, 5, 300); // 300 under the aircraft, 300 over the ground
	auto blast = [&]() {
		blows.clear();
		building.DamagesReceived = 0;
		building.LastDamageDistance = -1;
		MapClass::DamageArea(at, 100, nullptr, &warhead, true, nullptr);
	};

	read(Library::Id::Delta5);
	blast();
	Check("delta5 Cylinder=yes: a sphere, the soldier (394) and the aircraft (300) out of reach",
		Hits(walker) == 0 && Hits(flyer) == 0);
	Check("delta5: the building's own cell, three levels up, 300 - 200",
		building.DamagesReceived == 1 && building.LastDamageDistance == 300 - 2 * LevelHeight);
	read(Library::Id::Delta6);
	blast();
	Check("delta6 Cylinder: the soldier across the ground, 256", Hits(walker) == 1 && Last(walker)->Distance == 256);
	Check("delta6 Cylinder: the aircraft straight over, 0", Hits(flyer) == 1 && Last(flyer)->Distance == 0);
	Check("delta6 Cylinder: the building's own cell, 0", building.DamagesReceived == 1 && building.LastDamageDistance == 0);

	ini.WriteString("W11ASPREAD", "AffectsAir", "no");
	read(Library::Id::Delta6);
	blast();
	Check("delta6 AffectsAir=no: not the aircraft (600 up), the ground's",
		Hits(flyer) == 0 && Hits(walker) == 1 && building.DamagesReceived == 1);
	ini.WriteString("W11ASPREAD", "AffectsAir", "yes");
	ini.WriteString("W11ASPREAD", "AffectsGround", "no");
	read(Library::Id::Delta6);
	blast();
	Check("delta6 AffectsGround=no: only the aircraft", Hits(flyer) == 1 && Hits(walker) == 0 && building.DamagesReceived == 0);
	walker.Height = 208;
	ini.WriteString("W11ASPREAD", "AffectsGround", "yes");
	ini.WriteString("W11ASPREAD", "AffectsAir", "no");
	read(Library::Id::Delta6);
	blast();
	Check("delta6 AffectsAir=no: 208 up is on the ground", Hits(walker) == 1);
	walker.Height = 209;
	blast();
	Check("delta6 AffectsAir=no: 209 up is in the air", Hits(walker) == 0);

	Library::Clear();
	AircraftTrackerClass::Instance.Remove(&flyer);
	flyer.InLimbo = true;
	world.At(5, 5).FirstObject = nullptr;
	world.At(6, 5).FirstObject = nullptr;
	building.InLimbo = true;
	building.IsOnMap = false;
	Clear();
}

// LIBRARY Delta6 AffectsInvokerOnly=, .Reverse=, .IgnoreInvokerState= (Phobos 0.5).
void TestInvoker()
{
	WarheadTypeClass & warhead = *new WarheadTypeClass("W11AINVOKE"); // kept
	CCINIClass ini;
	ini.WriteString("W11AINVOKE", "AffectsInvokerOnly", "yes");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&ini);
		Library::Read_Warhead_Type(&warhead, &ini);
	};
	Clear();
	warhead.CellSpread = 1.0f;
	Struck source(AbstractType::Unit);
	source.TypePtr = &things.UnitType;
	Place(source, Centre(5, 5));
	Struck other(AbstractType::Infantry);
	Place(other, Centre(6, 5));
	things.UnitType.DamageSelf = true;
	auto blast = [&](TechnoClass * by) {
		blows.clear();
		MapClass::DamageArea(Centre(5, 5), 100, by, &warhead, true, nullptr);
	};

	read(Library::Id::Delta5);
	blast(&source);
	Check("delta5 AffectsInvokerOnly=yes: both", Hits(source) == 1 && Hits(other) == 1);
	read(Library::Id::Delta6);
	blast(&source);
	Check("delta6 AffectsInvokerOnly: only the firer", Hits(source) == 1 && Hits(other) == 0);
	things.UnitType.DamageSelf = false;
	blast(&source);
	Check("delta6: without DamageSelf, nobody (the docs' hint)", blows.empty());
	things.UnitType.DamageSelf = true;
	blast(nullptr);
	Check("delta6 IgnoreInvokerState (yes): no invoker, nobody", blows.empty());
	source.IsAlive = false;
	blast(&source);
	source.IsAlive = true;
	Check("delta6: a dead invoker, nobody", Hits(other) == 0);
	ini.WriteString("CombatDamage", "AffectsInvokerOnly.IgnoreInvokerState", "no");
	read(Library::Id::Delta6);
	blast(nullptr);
	Check("delta6 [CombatDamage] IgnoreInvokerState=no: no invoker, as without the key", Hits(source) == 1 && Hits(other) == 1);
	ini.WriteString("W11AINVOKE", "AffectsInvokerOnly.IgnoreInvokerState", "yes");
	read(Library::Id::Delta6);
	blast(nullptr);
	Check("delta6 the warhead's yes over it: nobody", blows.empty());
	ini.WriteString("W11AINVOKE", "AffectsInvokerOnly.Reverse", "yes");
	read(Library::Id::Delta6);
	blast(&source);
	Check("delta6 Reverse: all but the firer", Hits(source) == 0 && Hits(other) == 1);

	Library::Clear();
	things.UnitType.DamageSelf = false;
	world.At(5, 5).FirstObject = nullptr;
	world.At(6, 5).FirstObject = nullptr;
	Clear();
}

void TestNullified()
{
	WarheadTypeClass & warhead = things.Warhead;
	Clear();
	warhead.CellSpread = 0.5f; // at most half a cell: a pinpoint blast
	Struck shielded(AbstractType::Infantry);
	shielded.Curtained = true;
	Struck plain(AbstractType::Infantry);
	Place(shielded, Centre(5, 5));
	Place(plain, Centre(5, 5));
	Check("iron curtain: Nullified", Blast(Centre(5, 5), 100) == DamageAreaResult::Nullified);
	Check("iron curtain: only the curtained object takes it", Hits(shielded) == 1 && Hits(plain) == 0);
	// Not under a force shield.
	blows.clear();
	shielded.ForceShielded = 1;
	Check("force shield: not nullified", Blast(Centre(5, 5), 100) == DamageAreaResult::Hit && Hits(shielded) == 1
		&& Hits(plain) == 1);
	shielded.ForceShielded = 0;
	// Not for a wider blast.
	blows.clear();
	warhead.CellSpread = 0.51f;
	Check("a blast of more than half a cell is not nullified", Blast(Centre(5, 5), 100) == DamageAreaResult::Hit
		&& Hits(plain) == 1);
	warhead.CellSpread = 0.5f;
	// Not from 0x55 leptons or more.
	blows.clear();
	CoordStruct at = Centre(5, 5);
	at.X += 0x55;
	Check("from 0x55 leptons away it is not", Blast(at, 100) == DamageAreaResult::Hit && Hits(plain) == 1);
	blows.clear();
	at.X -= 1;
	Check("from 0x54 it is", Blast(at, 100) == DamageAreaResult::Nullified && Hits(plain) == 0);
	// Only in the blast's own cell.
	blows.clear();
	world.At(5, 5).FirstObject = nullptr;
	shielded.NextObject = nullptr;
	plain.NextObject = nullptr;
	world.At(6, 5).FirstObject = &shielded;
	shielded.Location = Centre(6, 5);
	shielded.Location.X -= 100; // 28 into the next cell
	at = Centre(5, 5);
	at.X += 100;
	Check("a curtained object in the next cell does not nullify", Blast(at, 100) == DamageAreaResult::Hit && Hits(shielded) == 1);
	world.At(6, 5).FirstObject = nullptr;

	// In the air: an iron-curtained aircraft from the tracker.
	blows.clear();
	Struck flyer(AbstractType::Aircraft);
	flyer.Curtained = true;
	flyer.Location = Centre(5, 5, 500);
	flyer.InLimbo = false;
	flyer.IsOnMap = true;
	flyer.Health = 100;
	AircraftTrackerClass::Instance.Add(&flyer);
	Check("a curtained aircraft nullifies too", Blast(Centre(5, 5, 480), 100) == DamageAreaResult::Nullified && Hits(flyer) == 1);
	AircraftTrackerClass::Instance.Remove(&flyer);
	flyer.InLimbo = true;
	Clear();
}

void TestOverlays()
{
	WarheadTypeClass & warhead = things.Warhead;
	OverlayTypeClass & wall = things.Overlays[2];
	OverlayTypeClass & ore = things.Overlays[0x66];
	CellClass & cell = world.At(5, 5);
	CellClass & twin = world.At(9, 9);

	// What a call leaves of a wall, against a direct CellClass::DamageWall
	// on a twin cell; -2 for "untouched".
	auto const wallCase = [&](int expectedArgument) {
		int const overlayAfter = cell.OverlayTypeIndex;
		int const frameAfter = cell.OverlayData;
		if (expectedArgument == -2) {
			return overlayAfter == 2 && frameAfter == 0;
		}
		twin.OverlayTypeIndex = 2;
		twin.OverlayData = 0;
		twin.DamageWall(expectedArgument);
		bool const same = twin.OverlayTypeIndex == overlayAfter && twin.OverlayData == frameAfter;
		twin.OverlayTypeIndex = -1;
		twin.OverlayData = 0;
		return same;
	};
	auto const setWall = [&]() {
		Clear();
		wall.Wall = true;
		wall.Armor = 6;
		wall.DamageLevels = 3;
		cell.OverlayTypeIndex = 2;
		cell.OverlayData = 0;
	};

	setWall();
	Blast(Centre(5, 5), 150);
	Check("wall: a warhead with no wall flag leaves it", wallCase(-2));
	setWall();
	warhead.Wall = true;
	Blast(Centre(5, 5), 150);
	Check("wall: a Wall warhead damages it by the damage", wallCase(150) && !wallCase(-2));
	setWall();
	warhead.Wood = true;
	Blast(Centre(5, 5), 150);
	Check("wall: a Wood warhead damages a wall of armor 6", wallCase(150));
	setWall();
	warhead.Wood = true;
	wall.Armor = 5;
	Blast(Centre(5, 5), 150);
	Check("wall: but no other armor", wallCase(-2));
	setWall();
	warhead.WallAbsoluteDestroyer = true;
	Blast(Centre(5, 5), 150);
	Check("wall: a WallAbsoluteDestroyer passes -1", wallCase(-1));
	// The ring: CellSpread 0 reaches only the blast's cell, 0.02 the
	// eight around as well (1.01 truncates to 1).
	setWall();
	warhead.Wall = true;
	Blast(Centre(6, 5), 150);
	Check("ring: no spread, the wall next door is out", wallCase(-2));
	// The float 0.01 is just below 0.01: with 0.99 it stays under 1.
	warhead.CellSpread = 0.01f;
	Blast(Centre(6, 5), 150);
	Check("ring: a spread of 0.01f is still ring 0", wallCase(-2));
	warhead.CellSpread = 0.02f;
	Blast(Centre(6, 5), 150);
	Check("ring: a spread of 0.02 takes the cells around", wallCase(150));
	// A cell whose overlay went is announced as no target any more.
	{
		setWall();
		warhead.WallAbsoluteDestroyer = true;
		FakeTechno shooter(AbstractType::Infantry);
		shooter.Target = &cell;
		Blast(Centre(5, 5), 150);
		Check("wall: when the overlay is gone, who aimed at the cell lets go",
			(cell.OverlayTypeIndex == -1) == (shooter.TargetsSet == 1));
		Check("wall: the destroyer removes the wall", cell.OverlayTypeIndex == -1);
		shooter.Target = nullptr;
	}
	// LIBRARY Delta6 (Phobos 0.6): a wall that goes another way (a direct
	// DamageWall: crushed, a wave, the hit from the wall beside it) lets
	// go too; before Delta 6 only the blast's own cell does.
	{
		setWall();
		FakeTechno shooter(AbstractType::Infantry);
		shooter.Target = &cell;
		cell.DamageWall(-1);
		Check("wall: knocked down directly, before Delta 6 the aim stays", cell.OverlayTypeIndex == -1
			&& shooter.TargetsSet == 0 && shooter.Target == &cell);
		Library::Select(Library::Id::Delta6);
		setWall();
		shooter.Target = &cell;
		shooter.TargetsSet = 0;
		cell.DamageWall(-1);
		Check("delta6 wall: knocked down directly, who aimed at it lets go", shooter.TargetsSet == 1
			&& shooter.LastTargetSet == nullptr);
		setWall();
		warhead.WallAbsoluteDestroyer = true;
		shooter.Target = &cell;
		shooter.TargetsSet = 0;
		Blast(Centre(5, 5), 150);
		// Told twice: DamageWall's and DamageArea's own (this stand-in
		// keeps its Target; a real techno's is cleared by the first, so the
		// second finds it no longer aiming there).
		Check("delta6 wall: by a blast, let go", cell.OverlayTypeIndex == -1 && shooter.TargetsSet == 2
			&& shooter.LastTargetSet == nullptr);
		Library::Clear();
		shooter.Target = nullptr;
	}
	wall.Wall = false;

	// Ore that reacts: a tenth of the damage, with affectsTiberium; an
	// overlay that is Tiberium needs a Tiberium warhead. Seen through the
	// frame a direct ReduceTiberium leaves on a twin cell.
	auto const oreCase = [&](bool reduced, int damage) {
		int const overlayAfter = cell.OverlayTypeIndex;
		int const frameAfter = cell.OverlayData;
		if (!reduced) {
			return overlayAfter == 0x66 && frameAfter == 9;
		}
		twin.OverlayTypeIndex = 0x66;
		twin.OverlayData = 9;
		twin.Land = LandType::Tiberium;
		twin.ReduceTiberium(damage / 10);
		bool const same = twin.OverlayTypeIndex == overlayAfter && twin.OverlayData == frameAfter;
		twin.OverlayTypeIndex = -1;
		twin.OverlayData = 0;
		twin.Land = LandType::Clear;
		return same && !(overlayAfter == 0x66 && frameAfter == 9);
	};
	// A Tiberium overlay needs its TiberiumClass (the fixture of
	// w10a_anim_test): every kind of ore is this one here.
	static TiberiumClass tiberium;
	tiberium.ArrayIndex = 0;
	tiberium.Image = &ore;
	tiberium.NumImages = 1;
	TiberiumClass * tiberiumItems[4] = {&tiberium, &tiberium, &tiberium, &tiberium};
	TiberiumClass ** const savedTiberium = TiberiumClass::Array.Items;
	int const savedTiberiumCount = TiberiumClass::Array.Count;
	TiberiumClass::Array.Items = tiberiumItems;
	TiberiumClass::Array.Count = 4;
	std::vector<char> spreadBytes(static_cast<std::size_t>(SurfaceDataCount()), 0);
	std::vector<PriorityQueueNode> spreadNodes(static_cast<std::size_t>(SurfaceDataCount() + 8));
	TestQueue spreadQueue{};
	PriorityQueueNode * spreadHeap[32] = {};
	spreadQueue.Capacity = 32;
	spreadQueue.Nodes = spreadHeap;
	tiberium.SpreadLogic.Queue = &spreadQueue;
	tiberium.SpreadLogic.Nodes = spreadNodes.data();
	tiberium.SpreadLogic.CellIndexesWithTiberium = reinterpret_cast<bool *>(spreadBytes.data());
	auto const setOre = [&]() {
		Clear();
		ore.ChainReaction = true;
		ore.Tiberium = false;
		cell.OverlayTypeIndex = 0x66;
		cell.OverlayData = 9;
		cell.Land = LandType::Tiberium;
	};
	// (A reacting overlay that is not Tiberium is handed to
	// ReduceTiberium whatever the warhead, but that function leaves such
	// an overlay alone: the call is not seen here.)
	setOre();
	ore.Tiberium = true;
	warhead.Tiberium = true;
	Blast(Centre(5, 5), 37, nullptr, true);
	Check("ore: a reacting overlay loses a tenth of the damage (3 of 37)", oreCase(true, 37));
	setOre();
	ore.Tiberium = true;
	warhead.Tiberium = true;
	Blast(Centre(5, 5), 37, nullptr, false);
	Check("ore: not without affectsTiberium", oreCase(false, 37));
	setOre();
	ore.Tiberium = true;
	warhead.Tiberium = true;
	ore.ChainReaction = false;
	Blast(Centre(5, 5), 37, nullptr, true);
	Check("ore: not an overlay that does not react", oreCase(false, 37));
	setOre();
	ore.Tiberium = true;
	Blast(Centre(5, 5), 37, nullptr, true);
	Check("ore: a Tiberium overlay needs a Tiberium warhead", oreCase(false, 37));
	setOre();
	Blast(Centre(5, 5), 37, nullptr, true);
	Check("ore: a reacting overlay that is not Tiberium ends as ReduceTiberium leaves it", oreCase(false, 37));
	ore.ChainReaction = false;
	ore.Tiberium = false;
	TiberiumClass::Array.Items = savedTiberium;
	// The blocks were this test's own: nulled before the (static) type
	// dies, whose destructor frees them (wave 18b).
	tiberium.SpreadLogic = TiberiumLogic{};
	TiberiumClass::Array.Count = savedTiberiumCount;
	Clear();
}

void TestRocker()
{
	WarheadTypeClass & warhead = things.Warhead;
	Clear();
	warhead.Rocker = true;
	warhead.CellSpread = 1.0f;
	FakeTechno here(AbstractType::Unit);
	here.TypePtr = &things.UnitType;
	FakeTechno three(AbstractType::Unit);
	three.TypePtr = &things.UnitType;
	FakeTechno four(AbstractType::Unit);
	four.TypePtr = &things.UnitType;
	FakeObject thing(AbstractType::Terrain);
	Place(here, Centre(5, 5));
	Place(three, Centre(8, 8));
	Place(four, Centre(9, 5));
	Place(thing, Centre(6, 6));
	CoordStruct const at = Centre(5, 5, 7);

	// No source: every techno within three cells is rocked from the
	// blast's place with damage / 100.
	Blast(at, 250);
	Check("rocker: the techno in the cell, from the blast, 2.5", here.Rocks == 1 && here.LastRockFrom.X == at.X
		&& here.LastRockFrom.Y == at.Y && here.LastRockFrom.Z == 7 && here.LastRockForce == 2.5f && !here.LastRockUnknown);
	Check("rocker: three cells away too, four not", three.Rocks == 1 && three.LastRockForce == 2.5f && four.Rocks == 0);
	// At most 4.
	Blast(at, 900);
	Check("rocker: at most 4", here.Rocks == 2 && here.LastRockForce == 4.0f);
	Blast(at, 400);
	Check("rocker: 400 is 4 exactly", here.Rocks == 3 && here.LastRockForce == 4.0f);
	// Only above 0.3 (30 x 0.01 chops to just the double 0.3).
	Blast(at, 30);
	Check("rocker: not for a damage of 30", here.Rocks == 3);
	Blast(at, 31);
	Check("rocker: but for 31", here.Rocks == 4 && here.LastRockForce == FPU::Chop_To_Float(FPU::Chop_Multiply(31.0, 0.01)));
	// Not without the flag.
	warhead.Rocker = false;
	Blast(at, 250);
	Check("rocker: not without Rocker", here.Rocks == 4);
	warhead.Rocker = true;
	// With no spread only the blast's own cell with a source is rocked.
	warhead.CellSpread = 0.0f;
	Blast(at, 250);
	Check("rocker: a blast with no spread and no source rocks nothing", here.Rocks == 4 && three.Rocks == 4);

	// With a source the techno in the blast's own cell is rocked from a
	// point ten leptons toward the source.
	FakeTechno source(AbstractType::Unit);
	source.TypePtr = &things.UnitType;
	source.Location = CoordStruct{here.Location.X + 300, here.Location.Y - 400, here.Location.Z};
	int const rocksBefore = three.Rocks;
	Blast(at, 250, &source);
	{
		float const dx = FPU::Chop_To_Float(300);
		float const dy = FPU::Chop_To_Float(-400);
		float const dz = FPU::Chop_To_Float(0);
		double const length = Math::sqrt(FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(dx, dx), FPU::Chop_Multiply(dy, dy)),
			FPU::Chop_Multiply(dz, dz)));
		int const ix = FPU::Ftol(FPU::Chop_To_Float(FPU::Chop_Multiply(FPU::Chop_To_Float(FPU::Chop_Divide(dx, length)), 10.0)));
		int const iy = FPU::Ftol(FPU::Chop_To_Float(FPU::Chop_Multiply(FPU::Chop_To_Float(FPU::Chop_Divide(dy, length)), 10.0)));
		Check("rocker: the model's offsets are about (6, -8)", (ix == 6 || ix == 5) && (iy == -8 || iy == -7));
		Check("rocker: with a source, from ten leptons toward it", here.Rocks == 5 && here.LastRockFrom.X == here.Location.X + ix
			&& here.LastRockFrom.Y == here.Location.Y + iy && here.LastRockFrom.Z == here.Location.Z);
	}
	Check("rocker: the others not (no spread)", three.Rocks == rocksBefore);
	// A source at the techno's own place: no direction, rocked from its
	// own position.
	source.Location = here.Location;
	Blast(at, 250, &source);
	Check("rocker: a source at the same place", here.Rocks == 6 && here.LastRockFrom.X == here.Location.X
		&& here.LastRockFrom.Y == here.Location.Y && here.LastRockFrom.Z == here.Location.Z);
	// With a spread the others are rocked from the blast as before.
	warhead.CellSpread = 1.0f;
	Blast(at, 250, &source);
	Check("rocker: with a source and a spread the others from the blast", three.Rocks == rocksBefore + 1
		&& three.LastRockFrom.X == at.X && three.LastRockFrom.Z == 7);
	for (CellStruct const where : {CellStruct{5, 5}, CellStruct{8, 8}, CellStruct{9, 5}, CellStruct{6, 6}}) {
		world.At(where.X, where.Y).FirstObject = nullptr;
	}
	Clear();
}

void TestBridges()
{
	WarheadTypeClass & warhead = things.Warhead;
	ScenarioClass & scenario = world.Scenario;
	CellClass & cell = world.At(6, 6);
	CellStruct const where{6, 6};
	int const middle = IsometricTileTypeClass::BridgeMiddle1;
	int const concrete = IsometricTileTypeClass::BridgeSet;
	int const wood = IsometricTileTypeClass::WoodBridgeSet;

	// A middle piece of the concrete set under the blast: with
	// DestroyableBridges and a Wall warhead it takes a hit when the hit
	// counts. The ion cannon's warhead always counts, and tries up to
	// three more times while no span comes down: four hits on a bare
	// piece (damaged, destroyed, then two on the gap).
	auto const piece = [&](int set) {
		Clear();
		cell.IsoTileTypeIndex = set + middle - 1;
		cell.SubTileIndex = 4;
		warhead.Wall = true;
		scenario.SpecialFlags = static_cast<unsigned>(ScenarioFlag::DestroyableBridges);
	};
	for (int set : {concrete, wood, RailSet}) {
		// Library Alpha 2: the rail set's middle piece, as the concrete
		// one; without the library it takes no hit.
		if (set == RailSet) {
			piece(set);
			world.Rules.IonCannonWarhead = &warhead;
			Blast(Centre(6, 6), 5);
			Check("bridge: a rail piece without the library", cell.IsoTileTypeIndex == set + middle - 1);
			Alpha2Rail::Choose(RailSet);
		}
		piece(set);
		world.Rules.IonCannonWarhead = &warhead;
		int const dirtyBefore = World::DirtyCount();
		Blast(Centre(6, 6), 5);
		Check("bridge: the ion cannon's warhead hits until the piece is gone", cell.IsoTileTypeIndex == set + middle + 3);
		Check("bridge: the place is registered for a redraw", World::DirtyCount() > dirtyBefore);

		// Any other warhead: one hit, when a number drawn from 1 to
		// BridgeStrength is below the damage.
		for (unsigned seed = 1; seed <= 12; ++seed) {
			piece(set);
			world.Rules.BridgeStrength = 1000;
			scenario.Random = Randomizer(seed);
			Randomizer model(seed);
			bool const counts = model.RandomRanged(1, 1000) < 500;
			Blast(Centre(6, 6), 500);
			Check("bridge: one hit when the draw is below the damage",
				cell.IsoTileTypeIndex == set + middle - 1 + (counts ? 3 : 0));
			Check("bridge: one draw", scenario.Random.Random() == model.Random());
		}
		// Not without DestroyableBridges, nor without a Wall warhead.
		piece(set);
		world.Rules.IonCannonWarhead = &warhead;
		scenario.SpecialFlags = 0;
		Blast(Centre(6, 6), 5);
		Check("bridge: not without DestroyableBridges", cell.IsoTileTypeIndex == set + middle - 1);
		piece(set);
		world.Rules.IonCannonWarhead = &warhead;
		warhead.Wall = false;
		Blast(Centre(6, 6), 5);
		Check("bridge: not without a Wall warhead", cell.IsoTileTypeIndex == set + middle - 1);
		Library::Clear();
	}

	// Under a bridge overlay the blast must be level with the bridge:
	// above (level - 2) levels plus a bridge height, and not above
	// (level + 1) levels plus a bridge height. Overlay 0x18 is the
	// concrete bridge, 0xED the wooden one.
	for (int overlay : {0x18, 0xED, 0x3B, 0x3C}) {
		// Library Alpha 2: the rail overlays as the concrete ones; without
		// the library no hit.
		bool const rail = overlay == 0x3B || overlay == 0x3C;
		auto const span = [&]() {
			Clear();
			cell.Flags = static_cast<unsigned>(CellFlag::BridgeOwner) | static_cast<unsigned>(CellFlag::BridgeHead);
			cell.OverlayTypeIndex = overlay;
			cell.OverlayData = 0;
			cell.Level = 3;
			warhead.Wall = true;
			scenario.SpecialFlags = static_cast<unsigned>(ScenarioFlag::DestroyableBridges);
			world.Rules.BridgeStrength = 1;
		};
		int const low = (3 - 2) * LevelHeight + BridgeHeight;
		int const top = (3 + 1) * LevelHeight + BridgeHeight;
		if (rail) {
			span();
			Blast(Centre(6, 6, top), 50);
			Check("overlay bridge: a rail overlay without the library: no hit", cell.OverlayData == 0);
			Alpha2Rail::Choose(RailSet);
		}
		// BridgeStrength 1: the draw is 1, below any damage above 1.
		span();
		Blast(Centre(6, 6, low), 50);
		Check("overlay bridge: at the lower bound: no hit", cell.OverlayData == 0);
		span();
		Blast(Centre(6, 6, low + 1), 50);
		Check("overlay bridge: just above it: one hit", cell.OverlayData == 6);
		span();
		Blast(Centre(6, 6, top), 50);
		Check("overlay bridge: at the upper bound: one hit", cell.OverlayData == 6);
		span();
		Blast(Centre(6, 6, top + 1), 50);
		Check("overlay bridge: above it: no hit", cell.OverlayData == 0);
		// The draw is 1: a damage of 1 does not count.
		span();
		Blast(Centre(6, 6, top), 1);
		Check("overlay bridge: the draw must be below the damage", cell.OverlayData == 0);
		// The ion cannon: the first hit damages, the second brings the
		// span down, and then it stops.
		span();
		world.Rules.IonCannonWarhead = &warhead;
		FakeTechno shooter(AbstractType::Infantry);
		shooter.Target = &cell;
		Blast(Centre(6, 6, top), 1);
		Check("overlay bridge: the ion cannon brings the span down", cell.OverlayTypeIndex == -1 && cell.OverlayData == 0);
		Check("overlay bridge: who aimed at the cell lets go", shooter.TargetsSet == 1);
		shooter.Target = nullptr;
		Library::Clear();
	}

	// The low bridges, by their overlay: the same cell afterwards as a
	// direct call of their functions.
	for (int overlay : {0x4A, 0x63, 0xCD, 0xE6}) {
		Clear();
		warhead.Wall = true;
		scenario.SpecialFlags = static_cast<unsigned>(ScenarioFlag::DestroyableBridges);
		world.Rules.IonCannonWarhead = &warhead;
		cell.OverlayTypeIndex = overlay;
		cell.OverlayData = 0;
		Blast(Centre(6, 6), 5);
		int const overlayAfter = cell.OverlayTypeIndex;
		int const frameAfter = cell.OverlayData;
		Clear();
		cell.OverlayTypeIndex = overlay;
		cell.OverlayData = 0;
		if (overlay < 0xCD) {
			MapClass::Instance.DamageWoodBridge(&where);
		} else {
			MapClass::Instance.DamageConcreteBridge(&where);
		}
		Check("low bridge: what its own function leaves", cell.OverlayTypeIndex == overlayAfter && cell.OverlayData == frameAfter);
	}

	// A cell under a bridge overlay that is not the overlay's own cell and
	// has no owner cell: the executable reads the owner cell's coordinates
	// through null (a fault); FIX MapDamageBridgeNoOwnerCell takes no
	// owner cell, as for an owner cell without a bridge overlay.
	if constexpr (Fixes::Enabled) {
		auto const underBridge = [&](CellClass * ownerCell) {
			piece(concrete);
			cell.Flags = static_cast<unsigned>(CellFlag::BridgeHead);
			cell.BridgeOwnerCell = ownerCell;
			cell.Level = 0;
			world.Rules.IonCannonWarhead = &warhead;
			Blast(Centre(6, 6, BridgeHeight), 5);
			int const after = cell.IsoTileTypeIndex;
			cell.BridgeOwnerCell = nullptr;
			return after;
		};
		int const plain = underBridge(&world.At(8, 8));
		int const none = underBridge(nullptr);
		Check("bridge: no owner cell, as an owner cell without a bridge (fix)", none == plain);
	}
	world.Rules.BridgeStrength = 0;
	Clear();
}

void TestBarrel()
{
	WarheadTypeClass & warhead = things.Warhead;
	ScenarioClass & scenario = world.Scenario;
	RulesClass & rules = world.Rules;
	OverlayTypeClass & barrel = things.Overlays[0x30];
	CellClass & cell = world.At(5, 5);
	int const animsBefore = AnimClass::Array.Count;
	int const destroyedBefore = DestroyedObjects.Count;
	auto const dropAnims = [&]() {
		while (AnimClass::Array.Count > animsBefore) {
			AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
			--AnimClass::Array.Count;
			delete anim;
		}
		DestroyedObjects.Count = destroyedBefore;
	};

	Clear();
	barrel.Explodes = true;
	cell.OverlayTypeIndex = 0x30;
	rules.BarrelExplode = &things.Explosion;
	rules.AmmoCrateDamage = 77;
	rules.C4Warhead = &things.C4;
	ParticleSystemTypeClass * const rising = W27c2::SystemType();
	rules.BarrelParticle = rising;
	int const systemsBefore = ParticleSystemClass::Array.Count;
	Struck witness(AbstractType::Infantry);
	Place(witness, Centre(5, 5));
	FakeTechno shooter(AbstractType::Infantry);
	shooter.Target = &cell;
	scenario.Random = Randomizer(99u);
	Randomizer model(99u);
	Check("barrel: Hit", Blast(Centre(5, 5), 10, nullptr, false, &things.House) == DamageAreaResult::Hit);
	Check("barrel: the overlay is gone", cell.OverlayTypeIndex == -1);
	Check("barrel: who aimed at the cell lets go", shooter.TargetsSet == 1);
	Check("barrel: its explosion is made at the blast", AnimClass::Array.Count == animsBefore + 1
		&& AnimClass::Array.Items[animsBefore]->Type == &things.Explosion);
	// The blast that follows: AmmoCrateDamage with the C4 warhead, no
	// source, the same house.
	Check("barrel: the witness takes the blast, then the barrel's", blows.size() == 2 && blows[0].Damage == 10
		&& blows[0].Warhead == &warhead && blows[1].Damage == 77 && blows[1].Warhead == &things.C4
		&& blows[1].Attacker == nullptr && blows[1].House == &things.House);
	// No debris types: one draw, for the particles (below 25: a system of
	// BarrelParticle at the blast, for nobody).
	bool const rose = model.RandomRanged(0, 99) < 25;
	Check("barrel: one draw without debris types", scenario.Random.Random() == model.Random());
	Check("barrel: the particles by the draw", W27c2::MadeSystems(systemsBefore, rose ? 1 : 0, rising, nullptr, nullptr, nullptr));
	W27c2::DropSystems(systemsBefore);
	dropAnims();
	shooter.Target = nullptr;

	// With debris types: a draw for each until one is below 15, which
	// makes a piece of that type at the blast (its constructor's four
	// draws, a piece that is not a meteor, and BounceClass::Initialize's
	// three for the spin's axis), then the particles' draw. The
	// types fly at most 15 leptons a frame across (the executable divides
	// by twice that: a type of 0 there is a fault, not run here) and play
	// no start sound.
	static VoxelAnimTypeClass debrisA;
	static VoxelAnimTypeClass debrisB;
	static VoxelAnimTypeClass debrisC;
	VoxelAnimTypeClass * debris[3] = {&debrisA, &debrisB, &debrisC};
	for (VoxelAnimTypeClass * type : debris) {
		type->MaxXYVel = 15.0;
		type->MinZVel = 3.5;
		type->MaxZVel = 5.0;
		type->StartSound = -1;
	}
	LentArray<VoxelAnimTypeClass *> lentDebris(rules.BarrelDebris, debris, 3);
	int const piecesBefore = VoxelAnimClass::Array.Count;
	int made = 0;
	int risen = 0;
	for (unsigned seed = 1; seed <= 20; ++seed) {
		blows.clear();
		cell.OverlayTypeIndex = 0x30;
		scenario.Random = Randomizer(seed);
		Randomizer twin(seed);
		Blast(Centre(5, 5), 10);
		VoxelAnimTypeClass * flying = nullptr;
		for (int i = 0; i < 3; ++i) {
			if (twin.RandomRanged(0, 99) < 15) {
				flying = debris[i];
				for (int draw = 0; draw < 4; ++draw) {
					(void)twin.Random();
				}
				for (int draw = 0; draw < 3; ++draw) {
					(void)twin.RandomRanged(-0xFFFF, 0xFFFF); // BounceClass::Initialize's axis
				}
				break;
			}
		}
		bool const rises = twin.RandomRanged(0, 99) < 25;
		Check("barrel: the draws with debris types", scenario.Random.Random() == twin.Random());
		Check("barrel: the particles by the last draw", W27c2::MadeSystems(systemsBefore, rises ? 1 : 0, rising, nullptr,
			nullptr, nullptr));
		risen += rises ? 1 : 0;
		W27c2::DropSystems(systemsBefore);
		if (flying == nullptr) {
			Check("barrel: no debris piece", VoxelAnimClass::Array.Count == piecesBefore);
		} else {
			++made;
			Check("barrel: one debris piece of the type drawn", VoxelAnimClass::Array.Count == piecesBefore + 1
				&& VoxelAnimClass::Array.Items[piecesBefore]->Type == flying
				&& VoxelAnimClass::Array.Items[piecesBefore]->Duration == flying->Duration
				&& VoxelAnimClass::Array.Items[piecesBefore]->OwnerHouse == nullptr);
		}
		while (VoxelAnimClass::Array.Count > piecesBefore) {
			delete VoxelAnimClass::Array.Items[VoxelAnimClass::Array.Count - 1];
		}
		dropAnims();
	}
	Check("barrel: some seed makes a piece", made > 0);
	Check("barrel: some seed makes particles", risen > 0);
	// An overlay that does not explode stays.
	barrel.Explodes = false;
	cell.OverlayTypeIndex = 0x30;
	Blast(Centre(5, 5), 10);
	Check("barrel: an overlay that does not explode stays", cell.OverlayTypeIndex == 0x30 && AnimClass::Array.Count == animsBefore);
	cell.OverlayTypeIndex = -1;

	// The warhead's own particle system at the blast, for the source's
	// house; the blast goes through.
	ParticleSystemTypeClass * const puff = W27c2::SystemType();
	warhead.Particle = puff;
	Check("particles: the blast goes through", Blast(Centre(5, 5), 10, nullptr, true, &things.House) == DamageAreaResult::Hit);
	Check("particles: a system of the warhead's Particle, for the house", W27c2::MadeSystems(systemsBefore, 1, puff, nullptr,
		nullptr, &things.House));
	W27c2::DropSystems(systemsBefore);
	warhead.Particle = nullptr;
	rules.BarrelParticle = nullptr;
	cell.FirstObject = nullptr;
	rules.BarrelExplode = nullptr;
	rules.C4Warhead = nullptr;
	Clear();
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;
	static Things theThings;
	thingsPointer = &theThings;
	for (int i = 0; i < OverlayCount; ++i) {
		things.Overlays[i].ArrayIndex = i;
		things.Overlays[i].Land = LandType::Clear;
		things.OverlayItems[i] = &things.Overlays[i];
	}
	for (int i = 0; i < TileCount; ++i) {
		things.Tiles[i].ArrayIndex = i;
		things.TileItems[i] = &things.Tiles[i];
		things.Tiles[i].Image = things.Wide.AsImage();
	}
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, things.OverlayItems, OverlayCount);
	LentArray<IsometricTileTypeClass *> lentTiles(IsometricTileTypeClass::Array, things.TileItems, TileCount);
	things.Explosion.End = 10;
	things.Explosion.LoopEnd = 8;
	things.Explosion.LoopCount = 2;
	things.Explosion.Rate = 3;
	things.Explosion.MiddleFrameIndex = 5;
	int const savedLevel = InitialValues::g_89e870;
	int const savedBridge = InitialValues::g_89e864;
	InitialValues::g_89e870 = LevelHeight;
	InitialValues::g_89e864 = BridgeHeight;
	IsometricTileTypeClass::WoodBridgeSet = 20;
	IsometricTileTypeClass::BridgeSet = 40;
	IsometricTileTypeClass::BridgeMiddle1 = 3;
	IsometricTileTypeClass::BridgeMiddle2 = 8;
	IsometricTileTypeClass::BridgeBottomRight1 = 13;
	IsometricTileTypeClass::BridgeBottomRight2 = 14;
	IsometricTileTypeClass::BridgeTopLeft1 = 15;
	IsometricTileTypeClass::BridgeTopLeft2 = 16;
	IsometricTileTypeClass::BridgeBottomLeft1 = 17;
	IsometricTileTypeClass::BridgeBottomLeft2 = 18;
	IsometricTileTypeClass::BridgeTopRight1 = 19;
	IsometricTileTypeClass::BridgeTopRight2 = 20;
	world.Rules.C4Warhead = &things.C4;

	TestBasics();
	TestBuildings();
	TestAir();
	TestSpread();
	TestInvoker();
	TestNullified();
	TestOverlays();
	TestRocker();
	TestBridges();
	TestBarrel();

	InitialValues::g_89e870 = savedLevel;
	InitialValues::g_89e864 = savedBridge;
	IsometricTileTypeClass::WoodBridgeSet = -1;
	IsometricTileTypeClass::BridgeSet = -1;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
