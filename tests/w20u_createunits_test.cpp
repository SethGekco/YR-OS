// The multiplayer starting units (wave 20b, upper range), on the wave 10a
// world: ScenarioClass::Create_Units (0x6886B0).
//
// Two start waypoints, (3, 3) and (12, 12), and no lobby players: two
// start cells. Three houses (countries 0 .. 2); the third is
// MultiplayPassive and gets nothing. UnitCount 4, no bases. The types (all
// owned by every country): a tank (cost 100), a heavy tank (150, TechLevel
// 11, above the houses' 10: counted in the average, never given), an MCV
// (999, the rules' BaseUnit: left out of both), and an infantry type (50);
// one vehicle type not AllowedToStartInMultiplayer (cost 5000) counts for
// nothing. The average is (100 + 150 + 50) / 3 = 100, the budget 400 per
// house: vehicles while less than 266 is spent (three tanks, 300), then
// infantry up to 400 (two). Each object comes from its type's CreateObject
// (slot 35; a recording unit here, which every type makes) and is placed
// on the house's start cell (PlaceNear; the units unlimbo anywhere). The
// first house's cell is drawn (RandomRanged(0, 1) on Scenario's
// randomizer), the second takes the other (the free cell farthest from the
// taken one); each house's BaseSpawnCell is its cell. The human house's
// objects guard (Mission 5), the computer's area-guard (11); with
// InitialVeteran (0x200) they are elite. The draws (a copy of the
// randomizer as the model): the cell, per object the type (over one
// entry: no draw) and the recording unit's own constructor word, then the
// final RandomRanged(0, 0xFFFF).
//
// Without any type allowed to start, nothing is made (the executable
// divides by zero there; deliberate guard).
// Expected values by hand from the disassembly; the draws from the model.
// VERIFIES 0x6886B0
#include "w10a_world.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace W10a;

namespace {

struct Made
{
	FakeUnit * Unit;
	TechnoTypeClass * Type;
	HouseClass * Owner;
};

std::vector<Made> made;

template<class Base>
class Maker : public Base
{
public:
	explicit Maker(char const * id) : Base(id) {}
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		FakeUnit * const unit = new FakeUnit();
		unit->Owner = owner;
		made.push_back(Made{unit, this, owner});
		return unit;
	}
};

using TankType = Maker<UnitTypeClass>;
using RifleType = Maker<InfantryTypeClass>;

bool Is(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

void TestCreate(World & world)
{
	world.Reset();
	ScenarioClass & scenario = *ScenarioClass::Instance;
	SessionClass & session = SessionClass::Instance;
	RulesClass & rules = world.Rules;

	HouseTypeClass country[3];
	HouseTypeClass * countryItems[3];
	for (int i = 0; i < 3; ++i) {
		country[i].ArrayIndex = i;
		country[i].TypeIndex = i;
		countryItems[i] = &country[i];
	}
	std::strcpy(country[0].ID, "W20UA");
	std::strcpy(country[1].ID, "W20UB");
	std::strcpy(country[2].ID, "W20UC");
	country[2].MultiplayPassive = true;
	LentArray<HouseTypeClass *> lentCountries(HouseTypeClass::Array, countryItems, 3);
	HouseClass house[3];
	HouseClass * houseItems[3];
	for (int i = 0; i < 3; ++i) {
		house[i].Type = &country[i];
		house[i].ArrayIndex = i;
		house[i].TechLevel = 10;
		houseItems[i] = &house[i];
	}
	house[0].IsHumanPlayer = true;
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houseItems;
	HouseClass::ArrayCount = 3;

	int const unitsBefore = UnitTypeClass::Array.Count;
	int const infantryBefore = InfantryTypeClass::Array.Count;
	TankType * const tank = new TankType("W20UTANK");
	TankType * const heavy = new TankType("W20UHEAVY");
	TankType * const mcv = new TankType("W20UMCV");
	TankType * const barred = new TankType("W20UBARRED");
	RifleType * const rifle = new RifleType("W20URIFLE");
	TechnoTypeClass * const types[5] = {tank, heavy, mcv, barred, rifle};
	int const costs[5] = {100, 150, 999, 5000, 50};
	for (int i = 0; i < 5; ++i) {
		types[i]->Cost = costs[i];
		types[i]->TechLevel = 1;
		types[i]->OwnerFlags = 0xFFFFFFFFu;
		types[i]->AllowedToStartInMultiplayer = true;
	}
	heavy->TechLevel = 11;
	barred->AllowedToStartInMultiplayer = false;
	rules.BaseUnit.Clear();
	rules.BaseUnit.AddItem(mcv);

	for (CellStruct & waypoint : scenario.Waypoints) {
		waypoint = CellStruct{0, 0};
	}
	scenario.Waypoints[0] = CellStruct{3, 3};
	scenario.Waypoints[1] = CellStruct{12, 12};
	MapClass::Instance.MapCoordBounds = LTRBStruct{0, 0, 16, 16};
	session.GameMode = 3;
	session.Config.Bases = false;
	session.Config.UnitCount = 4;
	session.Config.AIPlayers = 0;
	scenario.SpecialFlags = 0x200; // InitialVeteran
	scenario.Random = Randomizer(77u);
	Randomizer model = scenario.Random;
	made.clear();

	ScenarioClass::Create_Units(true);

	// The model: the cell; per object the type over one entry (no draw)
	// and the recording unit's TechnoClass constructor (one word); the
	// last number.
	int const first = model.RandomRanged(0, 1);
	for (int i = 0; i < 10; ++i) {
		model.RandomRanged(0, 0);
		model.Random();
	}
	int const last = model.RandomRanged(0, 0xFFFF);
	CellStruct const cells[2] = {{3, 3}, {12, 12}};
	CellStruct const & cell0 = cells[first];
	CellStruct const & cell1 = cells[1 - first];
	Check("start cells: the first drawn, the second the other one", house[0].BaseSpawnCell.X == cell0.X
		&& house[0].BaseSpawnCell.Y == cell0.Y && house[1].BaseSpawnCell.X == cell1.X && house[1].BaseSpawnCell.Y == cell1.Y);
	CheckIs("ten objects", static_cast<int>(made.size()), 10);
	if (made.size() == 10) {
		bool order = true;
		for (int h = 0; h < 2; ++h) {
			for (int i = 0; i < 5; ++i) {
				Made const & one = made[static_cast<std::size_t>(h * 5 + i)];
				order = order && one.Owner == &house[h] && one.Type == (i < 3 ? static_cast<TechnoTypeClass *>(tank) : rifle);
			}
		}
		Check("per house three tanks, then two riflemen", order);
		bool placed = true;
		bool missions = true;
		bool elite = true;
		for (std::size_t i = 0; i < made.size(); ++i) {
			FakeUnit const & unit = *made[i].Unit;
			CellStruct const & cell = i < 5 ? cell0 : cell1;
			placed = placed && unit.Unlimbos == 1 && unit.LastUnlimboCoords.X == cell.X * 256 + 128
				&& unit.LastUnlimboCoords.Y == cell.Y * 256 + 128;
			missions = missions && unit.CurrentMission == (i < 5 ? Mission::Guard : Mission::Area_Guard);
			elite = elite && unit.Veterancy.IsElite();
		}
		Check("each on its house's cell", placed);
		Check("the human's guard, the computer's area-guard", missions);
		Check("InitialVeteran: elite", elite);
	}
	Check("the passive house: no cell", Is(house[2].BaseSpawnCell, 0, 0));
	Check("the draws: the cell, one per object, the last", scenario.Random.Random() == model.Random());
	(void)last;

	// Nothing allowed to start: the executable divides by the count of 0
	// (a divide fault); with the fixes no budget, nothing made, the cells
	// still handed out.
	for (TechnoTypeClass * type : types) {
		type->AllowedToStartInMultiplayer = false;
	}
	made.clear();
	scenario.SpecialFlags = 0;
	if constexpr (Fixes::Enabled) {
		ScenarioClass::Create_Units(false);
		Check("none allowed: nothing made", made.empty());
	}

	// The units and types are left alive (the types out of the arrays).
	rules.BaseUnit.Clear();
	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	UnitTypeClass::Array.Count = unitsBefore;
	InfantryTypeClass::Array.Count = infantryBefore;
	for (CellStruct & waypoint : scenario.Waypoints) {
		waypoint = CellStruct{0, 0};
	}
	session.Config.UnitCount = 0;
	session.GameMode = 0;
	scenario.SpecialFlags = 0;
}

} // namespace

int main()
{
	static World theWorld;
	TestCreate(theWorld);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
