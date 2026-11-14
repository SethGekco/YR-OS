// VERIFIES 0x4AA050
// VERIFIES 0x45EE70
// VERIFIES 0x4CBC40
// VERIFIES 0x4D97A0
// VERIFIES 0x580BC0
// Wave 13a: mapping a cell for a house (DisplayClass::MapCellVisibility),
// making room for a building (BuildingTypeClass::FlushForPlacement), the
// search for a cell past a place (FootClass::FindCellPast), a foot's worth
// against an attacker (FootClass::ValueAgainst) and a shrouded cell near
// an object (MapClass::ShroudedCellNear). Expected values by hand from the
// disassembly, on the wave 10a world (16 x 16 flat cells, every cell but
// (0, 0) in the usable area). The shroud pictures come from the occlusion
// table (TacticalClass::GetOcclusion, verified earlier) read by hand; the
// random pick of ShroudedCellNear is drawn again from a copy of the
// scenario's randomizer (a model). The objects are recorders: who
// discovered them (slot 102), whether they were scattered (slot 93), the
// cells a foot is asked about (slot 107), and a foot's threat, range and
// speed (slots 176, 90, 227) are scripted.
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

unsigned const Mapped = static_cast<unsigned>(AltCellFlag::Mapped);
unsigned const NoFog = static_cast<unsigned>(AltCellFlag::NoFog);

// Every cell unmapped, its shroud picture covered.
void Unmap()
{
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world->At(x, y).AltFlags = 0;
			world->At(x, y).Visibility = -2;
		}
	}
}

// A vehicle that records who discovered it and whether it was scattered.
struct Witness : FakeUnit
{
	bool DiscoveredBy(HouseClass * house) override
	{
		Finder = house;
		++Found;
		return true;
	}
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		ScatteredRight = coords.X == 0 && coords.Y == 0 && coords.Z == 0 && ignoreMission && ignoreDestination;
	}
	HouseClass * Finder = nullptr;
	int Found = 0;
	int Scatters = 0;
	bool ScatteredRight = false;
};

// --- 0x4AA050 ---------------------------------------------------------------

void TestMapCellVisibility()
{
	world->Reset();
	Unmap();
	HouseTypeClass country;
	HouseClass player;
	player.Type = &country;
	Witness witness;
	Place(witness, Centre(5, 5));
	world->At(5, 5).FirstObject = &witness;
	CellStruct const cell{5, 5};

	// A cell alone: mapped, its picture covered on every side (frame -2 of
	// the table), the neighbours untouched; the house discovers what
	// stands there. Asked again: nothing changed, nothing discovered.
	bool const first = DisplayClass::Instance.MapCellVisibility(&cell, &player);
	Check("visibility: a lone cell mapped", first && world->At(5, 5).AltFlags == Mapped && world->At(5, 5).Visibility == -2
		&& world->At(4, 4).AltFlags == 0 && world->At(6, 6).Visibility == -2);
	Check("visibility: discovered by the house", witness.Found == 1 && witness.Finder == &player);
	bool const again = DisplayClass::Instance.MapCellVisibility(&cell, &player);
	Check("visibility: again, nothing changed", !again && witness.Found == 1);

	// Its eight neighbours mapped already (pictures 99): the cell sees
	// nothing covered around it (frame -1, NoFog); each neighbour takes
	// its new edge: (4, 4) has (3, 3), (4, 3), (5, 3), (3, 4) and (3, 5)
	// covered (pattern 0xF1, frame 9), (6, 6) has (7, 5), (7, 6), (5, 7),
	// (6, 7) and (7, 7) (pattern 0x1F, frame 6).
	Unmap();
	for (int y = 4; y <= 6; ++y) {
		for (int x = 4; x <= 6; ++x) {
			if (x != 5 || y != 5) {
				world->At(x, y).AltFlags = Mapped;
				world->At(x, y).Visibility = 99;
			}
		}
	}
	witness.Found = 0;
	bool const surrounded = DisplayClass::Instance.MapCellVisibility(&cell, &player);
	Check("visibility: surrounded, nothing covered", surrounded && world->At(5, 5).AltFlags == (Mapped | NoFog)
		&& world->At(5, 5).Visibility == -1 && witness.Found == 1);
	Check("visibility: the neighbours' new edges", world->At(4, 4).Visibility == 9 && world->At(6, 6).Visibility == 6
		&& world->At(4, 4).AltFlags == Mapped);

	world->At(5, 5).FirstObject = nullptr;
	Unmap();
}

// --- 0x45EE70 ---------------------------------------------------------------

void TestFlushForPlacement()
{
	world->Reset();
	HouseTypeClass country;
	HouseClass me;
	HouseClass them;
	me.Type = &country;
	them.Type = &country;
	me.ArrayIndex = 0;
	them.ArrayIndex = 1;
	static CellStruct twoCells[3] = {{0, 0}, {1, 0}, {0x7FFF, 0x7FFF}};
	static BuildingTypeClass type;
	type.FoundationData = twoCells;
	CellStruct const at{5, 5};

	CellStruct const zero{0, 0};
	CheckIs("flush: the zero cell", type.FlushForPlacement(&zero, &me), 0);
	CheckIs("flush: nothing in the way", type.FlushForPlacement(&at, &me), 0);

	// An overlay on the second cell: in the way, but the wall tower's own
	// wall (overlay 2).
	world->At(6, 5).OverlayTypeIndex = 3;
	CheckIs("flush: an overlay", type.FlushForPlacement(&at, &me), 2);
	world->At(6, 5).OverlayTypeIndex = 2;
	CheckIs("flush: a wall, not the wall tower", type.FlushForPlacement(&at, &me), 2);
	BuildingTypeClass * const savedTower = RulesClass::Instance->WallTower;
	RulesClass::Instance->WallTower = &type;
	CheckIs("flush: the wall tower's wall", type.FlushForPlacement(&at, &me), 0);
	RulesClass::Instance->WallTower = savedTower;
	world->At(6, 5).OverlayTypeIndex = -1;

	// A tree: in the way.
	FakeTerrain tree;
	world->At(5, 5).FirstObject = &tree;
	CheckIs("flush: a tree", type.FlushForPlacement(&at, &me), 2);
	// Something that is no techno (an animation): left alone.
	FakeAnim anim;
	world->At(5, 5).FirstObject = &anim;
	CheckIs("flush: no techno", type.FlushForPlacement(&at, &me), 0);

	// An ally's vehicle: scattered toward the zero coordinate, ignoring
	// missions and destinations; 1.
	Witness ally;
	Place(ally, Centre(5, 5));
	ally.Owner = &me;
	world->At(5, 5).FirstObject = &ally;
	CheckIs("flush: an ally's vehicle", type.FlushForPlacement(&at, &me), 1);
	Check("flush: scattered", ally.Scatters == 1 && ally.ScatteredRight);
	// Heading elsewhere: found, not scattered; heading for its own cell:
	// scattered.
	ally.Destination = &world->At(9, 9);
	CheckIs("flush: an ally heading elsewhere", type.FlushForPlacement(&at, &me), 1);
	Check("flush: heading elsewhere, not scattered", ally.Scatters == 1);
	ally.Destination = &world->At(5, 5);
	type.FlushForPlacement(&at, &me);
	Check("flush: heading for its cell, scattered", ally.Scatters == 2);
	ally.Destination = nullptr;
	// Only the first object counts: an enemy behind the ally is not looked
	// at (but the cell's whole content is scattered).
	Witness enemy;
	Place(enemy, Centre(5, 5));
	enemy.Owner = &them;
	ally.NextObject = &enemy;
	CheckIs("flush: only the first object", type.FlushForPlacement(&at, &me), 1);
	Check("flush: the whole cell scattered", ally.Scatters == 3 && enemy.Scatters == 1);
	ally.NextObject = nullptr;
	// An enemy's vehicle first: in the way, nothing scattered.
	world->At(5, 5).FirstObject = &enemy;
	CheckIs("flush: an enemy's vehicle", type.FlushForPlacement(&at, &me), 2);
	Check("flush: the enemy not scattered", enemy.Scatters == 1);

	// A building: in the way unless it takes this type as an upgrade.
	static BuildingTypeClass baseType;
	std::strcpy(baseType.ID, "GAPOWR");
	baseType.Upgrades = 1;
	FakeBuilding base;
	base.Type = &baseType;
	base.Owner = &me;
	Place(base, Centre(6, 5));
	world->At(5, 5).FirstObject = nullptr;
	world->At(6, 5).FirstObject = &base;
	CheckIs("flush: a building, no upgrade", type.FlushForPlacement(&at, &me), 2);
	std::strcpy(type.PowersUpBuilding, "GAPOWR");
	type.PowersUpToLevel = -1;
	CheckIs("flush: a building taking the upgrade", type.FlushForPlacement(&at, &me), 0);
	CheckIs("flush: another house's building", type.FlushForPlacement(&at, &them), 2);
	type.PowersUpBuilding[0] = '\0';
	world->At(6, 5).FirstObject = nullptr;
	Retire(base);
	type.FoundationData = nullptr;
}

// --- 0x4CBC40 ---------------------------------------------------------------

// A foot that records the cells it is asked about with a facing (slot 107)
// and could enter only those listed in Free.
struct Seeker : FakeUnit
{
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override
	{
		Asked.push_back(destination->MapCoords);
		Facings.push_back(static_cast<int>(facing));
		Right = Right && level == -1 && source == nullptr && alt;
		for (CellStruct const & cell : Free) {
			if (cell.X == destination->MapCoords.X && cell.Y == destination->MapCoords.Y) {
				return 0;
			}
		}
		return 1;
	}
	void Clear()
	{
		Asked.clear();
		Facings.clear();
	}
	mutable std::vector<CellStruct> Asked;
	mutable std::vector<int> Facings;
	mutable bool Right = true;
	std::vector<CellStruct> Free;
};

bool Is(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

bool AskedAre(Seeker const & seeker, std::vector<CellStruct> const & cells, std::vector<int> const & facings)
{
	if (seeker.Asked.size() != cells.size() || seeker.Facings != facings) {
		return false;
	}
	for (std::size_t i = 0; i < cells.size(); ++i) {
		if (!Is(seeker.Asked[i], cells[i].X, cells[i].Y)) {
			return false;
		}
	}
	return true;
}

void TestFindCellPast()
{
	world->Reset();
	Seeker seeker;
	CellStruct result{-1, -1};

	// From (5, 5) to (5, 2), due north: eighth 0, the start three eighths
	// round (3, south-east), diagonal: from (6, 3) two steps west (6).
	CellStruct const from{5, 5};
	CellStruct const north{5, 2};
	CellStruct * const returned = seeker.FindCellPast(&result, &from, &north, 1, 2);
	Check("past: due north, ring 1", returned == &result && Is(result, 0, 0)
		&& AskedAre(seeker, {{5, 3}, {4, 3}}, {6, 6}) && seeker.Right);

	// To (8, 2), north-east: eighth 1, the start 4 (south), straight: one
	// ring of 1 then one of 2, each west (6) then north (0): from (8, 3):
	// (7, 3), (7, 2); from (8, 4): (7, 4), (6, 4), (6, 3), (6, 2).
	seeker.Clear();
	CellStruct const northEast{8, 2};
	seeker.FindCellPast(&result, &from, &northEast, 1, 3);
	Check("past: north-east, two rings, nothing", Is(result, 0, 0)
		&& AskedAre(seeker, {{7, 3}, {7, 2}, {7, 4}, {6, 4}, {6, 3}, {6, 2}}, {6, 0, 6, 6, 0, 0}));
	// The first that answers is taken.
	seeker.Clear();
	seeker.Free = {CellStruct{6, 3}, CellStruct{6, 2}};
	seeker.FindCellPast(&result, &from, &northEast, 1, 3);
	Check("past: the first free cell", Is(result, 6, 3) && seeker.Asked.size() == 5);

	// Ring 0 asks nothing; no rings, nothing at all.
	seeker.Clear();
	seeker.Free.clear();
	seeker.FindCellPast(&result, &from, &north, 0, 1);
	Check("past: ring 0 asks nothing", seeker.Asked.empty() && Is(result, 0, 0));
	result = CellStruct{-1, -1};
	seeker.FindCellPast(&result, &from, &north, 3, 3);
	Check("past: no rings, the zero cell", seeker.Asked.empty() && Is(result, 0, 0));
}

// --- 0x4D97A0 ---------------------------------------------------------------

struct Responder : FakeUnit
{
	int GetThreatValue() const override { return Threat; }
	int GetWeaponRange(int weaponIndex) const override
	{
		RangeWeapon = weaponIndex;
		return Range;
	}
	int GetDefaultSpeed() const override { return Speed; }
	bool IsArmed() const override { return Armed; }
	int Threat = 10;
	int Range = 560;
	int Speed = 4;
	bool Armed = false;
	mutable int RangeWeapon = -1;
};

void TestValueAgainst()
{
	world->Reset();
	Responder foot;
	Place(foot, Centre(5, 5));
	foot.CurrentMission = Mission::Guard;
	Responder attacker;
	Place(attacker, Centre(15, 5)); // 2,560 leptons east

	CheckIs("value: no attacker", foot.ValueAgainst(nullptr), 0);
	// Out of range by 2,000 at Speed 4: 500 frames; 10 x 1,024 / 500.
	CheckIs("value: out of range", foot.ValueAgainst(&attacker), 20);
	CheckIs("value: weapon 0's range", foot.RangeWeapon, 0);
	foot.Range = 3000;
	CheckIs("value: in range", foot.ValueAgainst(&attacker), 10240);
	foot.Range = 560;
	// Speed 1 or 0: the whole gap; a negative Speed: 1 frame.
	foot.Speed = 1;
	CheckIs("value: Speed 1", foot.ValueAgainst(&attacker), 5);
	foot.Speed = 0;
	CheckIs("value: Speed 0", foot.ValueAgainst(&attacker), 5);
	foot.Speed = -3;
	CheckIs("value: a negative Speed", foot.ValueAgainst(&attacker), 10240);
	// At least 1.
	foot.Speed = 1;
	foot.Range = -20000;
	CheckIs("value: at least 1", foot.ValueAgainst(&attacker), 1);
	foot.Range = 560;
	foot.Speed = 4;

	// Targeting the attacker already: minus its threat.
	foot.Target = &attacker;
	CheckIs("value: after it already", foot.ValueAgainst(&attacker), -10);
	// Targeting an armed techno: nothing; an unarmed one: valued.
	Responder other;
	Place(other, Centre(9, 9));
	other.Armed = true;
	foot.Target = &other;
	CheckIs("value: busy with an armed one", foot.ValueAgainst(&attacker), 0);
	other.Armed = false;
	CheckIs("value: an unarmed target", foot.ValueAgainst(&attacker), 20);
	foot.Target = &world->At(3, 3);
	CheckIs("value: a cell target", foot.ValueAgainst(&attacker), 20);
	foot.Target = nullptr;

	// A team that is no base defense: nothing; a base defense: valued.
	TeamTypeClass plainType;
	TeamTypeClass baseType;
	baseType.IsBaseDefense = true;
	TeamClass team;
	team.Type = &plainType;
	foot.Team = &team;
	CheckIs("value: another team's", foot.ValueAgainst(&attacker), 0);
	team.Type = &baseType;
	CheckIs("value: a base defense", foot.ValueAgainst(&attacker), 20);
	foot.Team = nullptr;

	// Harvesting, or no threat: nothing.
	foot.CurrentMission = Mission::Harvest;
	CheckIs("value: harvesting", foot.ValueAgainst(&attacker), 0);
	foot.CurrentMission = Mission::Guard;
	foot.Threat = 0;
	CheckIs("value: no threat", foot.ValueAgainst(&attacker), 0);
}

// --- 0x580BC0 ---------------------------------------------------------------

void TestShroudedCellNear()
{
	world->Reset();
	MapClass & map = MapClass::Instance;
	// Every cell mapped (and the cell off the map).
	unsigned const invalidFlags = MapClass::InvalidCell.AltFlags;
	MapClass::InvalidCell.AltFlags |= Mapped;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world->At(x, y).AltFlags = Mapped;
		}
	}
	FakeUnit object;
	Place(object, Centre(5, 5));

	// Nothing shrouded: the object's own cell.
	Check("shrouded: none, its own cell", map.ShroudedCellNear(&object) == &world->At(5, 5));
	// One shrouded cell three rings out: that one.
	world->At(8, 3).AltFlags = 0;
	Check("shrouded: the one", map.ShroudedCellNear(&object) == &world->At(8, 3));
	world->At(8, 3).AltFlags = Mapped;

	// Everything shrouded: the list stops at 24. Ring 0 lists the centre
	// twice; each ring's top and bottom rows go west to east (the top cell
	// first), then its sides north to south (the west cell first).
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world->At(x, y).AltFlags = 0;
		}
	}
	int const listed[24][2] = {
		{5, 5}, {5, 5},
		{4, 4}, {4, 6}, {5, 4}, {5, 6}, {6, 4}, {6, 6}, {4, 5}, {6, 5},
		{3, 3}, {3, 7}, {4, 3}, {4, 7}, {5, 3}, {5, 7}, {6, 3}, {6, 7}, {7, 3}, {7, 7},
		{3, 4}, {7, 4}, {3, 5}, {7, 5},
	};
	bool all = true;
	for (int round = 0; round < 6; ++round) {
		Randomizer copy = ScenarioClass::Instance->Random;
		int const pick = copy.RandomRanged(0, 23);
		CellClass * const got = map.ShroudedCellNear(&object);
		all = all && got == &world->At(listed[pick][0], listed[pick][1]);
	}
	Check("shrouded: one of the first 24, at random", all);

	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world->At(x, y).AltFlags = 0;
		}
	}
	MapClass::InvalidCell.AltFlags = invalidFlags;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	world = &theWorld;
	TestMapCellVisibility();
	TestFlushForPlacement();
	TestFindCellPast();
	TestValueAgainst();
	TestShroudedCellNear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
