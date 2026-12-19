// Library Delta 4 (Phobos 0.4): [BuildingType] IsDestroyableObstacle=.
// The cells of such a building are Destroyable (2) to the path finder's
// zones (CellClass::RecalcPassability); a vehicle (UnitClass::
// IsCellOccupied) or a soldier (InfantryClass's) whose movement zone does
// not cross walls is stopped there even where gamemd lets it by (an open
// laser fence post) or would shoot its way through (an enemy's building);
// the zones that cross walls meet it as gamemd's own buildings. Before
// Delta 4 the key means nothing. BuildingClass::Mark's recalculation of
// the zones is checked by the code review.

#include "w12n_common.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "session/sessionclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

// A soldier whose level step (slot 108) answers "free".
struct Soldier : FakeInfantry
{
	int vt_entry_1B0(CellClass *, FacingType, int *, bool *, CellClass *) const override { return 0; }
};

constexpr int Normal = 0;
constexpr int Destroyer = 2;
constexpr int Infantry = 7;
constexpr int InfantryDestroyer = 8;

} // namespace

int main()
{
	World * const world = new World; // never freed, as the other tests on this world
	world->Reset();
	SessionClass::Instance.GameMode = 0;
	Game::IsActive = true; // CellClass::GetBuilding finds nothing outside a game
	float const savedCost = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0];
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0] = 1.0f;

	HouseTypeClass * const country = new HouseTypeClass; // never deleted
	static HouseClass house;
	house.Type = country;
	house.ArrayIndex = 0;
	house.IsHumanPlayer = true;
	static HouseClass enemy;
	enemy.Type = country;
	enemy.ArrayIndex = 1;

	BuildingTypeClass * const block = new BuildingTypeClass("D4OBBLOCK"); // kept
	BuildingTypeClass * const hut = new BuildingTypeClass("D4OBHUT");     // kept
	static CellStruct one[] = {{0, 0}, {0x7FFF, 0x7FFF}};
	block->FoundationData = one;
	hut->FoundationData = one;
	block->NumberImpassableRows = -1;
	hut->NumberImpassableRows = -1;
	CCINIClass rules;
	rules.WriteString("D4OBBLOCK", "IsDestroyableObstacle", "yes");
	auto const read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_Techno_Type(block, &rules);
		Library::Read_Techno_Type(hut, &rules);
	};

	WeaponTypeClass * const gun = new WeaponTypeClass("D4OBGUN"); // kept
	static UnitTypeClass tankType;
	tankType.Weapon[0].WeaponType = gun;
	FakeUnit tank;
	tank.Type = &tankType;
	tank.Owner = &house;
	Place(tank, Centre(5, 5));
	tank.PrimaryFacing.SetCurrent(Dir(0x4000));
	InfantryTypeClass * const soldierType = new InfantryTypeClass; // never deleted
	soldierType->Strength = 100;
	Soldier * const soldier = new Soldier; // never deleted
	soldier->Type = soldierType;
	soldier->Owner = &house;
	Place(*soldier, Centre(5, 6));
	soldier->CurrentMission = Mission::Guard;

	CellClass & cell = world->At(6, 5);
	Concrete<BuildingClass> building;
	auto const put = [&](BuildingTypeClass * type, HouseClass * owner) {
		building.Type = type;
		building.Owner = owner;
		Place(building, Centre(6, 5));
		building.NextObject = nullptr;
		cell.OccupationFlags = 0;
		cell.InfantryOwnerIndex = -1;
		cell.FirstObject = &building;
	};
	auto const tankAsks = [&](int zone) {
		tankType.MovementZone = zone;
		return tank.UnitClass::IsCellOccupied(&cell, static_cast<FacingType>(2), 0, nullptr, false);
	};
	auto const soldierAsks = [&](int zone) {
		soldierType->MovementZone = zone;
		return soldier->InfantryClass::IsCellOccupied(&cell, static_cast<FacingType>(1), 0, nullptr, false);
	};
	auto const passability = [&]() {
		cell.RecalcPassability();
		return static_cast<int>(cell.Passability);
	};

	// Before Delta 4: gamemd's.
	read(Library::Id::Delta3);
	put(block, &enemy);
	Check("delta3: not an obstacle", !Library::Delta4::Obstacle_Cell(&building, &cell));
	CheckIs("delta3: the ground's passability", passability(), 0);
	CheckIs("delta3: an armed tank would shoot through an enemy's", tankAsks(Normal), 5);
	block->LaserFence = true;
	building.LaserFenceFrame = 12;
	CheckIs("delta3: an open fence post lets the tank by", tankAsks(Normal), 0);
	CheckIs("delta3: and the soldier", soldierAsks(Infantry), 0);
	block->LaserFence = false;

	read(Library::Id::Delta4);
	put(block, &enemy);
	Check("delta4: IsDestroyableObstacle=yes", Library::Delta4::Obstacle_Cell(&building, &cell));
	CheckIs("delta4: Destroyable to the zones", passability(), 2);
	CheckIs("delta4: a Normal tank is stopped", tankAsks(Normal), 7);
	CheckIs("delta4: a Destroyer tank shoots through", tankAsks(Destroyer), 5);
	Check("delta4: Obstacle_Blocks by zone",
		Library::Delta4::Obstacle_Blocks(&tank, &building, &cell) == false); // Destroyer, set above
	put(block, &house);
	CheckIs("delta4: a friend's stops a Destroyer tank (gamemd's building)", tankAsks(Destroyer), 7);
	CheckIs("delta4: and a Normal one", tankAsks(Normal), 7);
	block->LaserFence = true;
	building.LaserFenceFrame = 12;
	CheckIs("delta4: an open obstacle post stops a Normal tank", tankAsks(Normal), 7);
	CheckIs("delta4: not a Destroyer one", tankAsks(Destroyer), 0);
	CheckIs("delta4: it stops an Infantry soldier", soldierAsks(Infantry), 7);
	CheckIs("delta4: not an InfantryDestroyer one", soldierAsks(InfantryDestroyer), 0);
	block->LaserFence = false;
	building.LaserFenceFrame = 0;

	put(hut, &enemy);
	Check("delta4: another building is not", !Library::Delta4::Obstacle_Cell(&building, &cell));
	CheckIs("delta4: its cell keeps the ground's", passability(), 0);
	CheckIs("delta4: a Normal tank as in gamemd", tankAsks(Normal), 5);

	// A cell the building does not block (a repair bay's free rows).
	put(block, &enemy);
	block->NumberImpassableRows = 0;
	Check("delta4: a free row is not", !Library::Delta4::Obstacle_Cell(&building, &cell));
	CheckIs("delta4: its passability the ground's", passability(), 0);
	block->NumberImpassableRows = -1;

	Library::Clear();
	put(block, &enemy);
	Check("cleared: none", !Library::Delta4::Obstacle_Cell(&building, &cell));

	cell.FirstObject = nullptr;
	cell.Passability = 0;
	building.InLimbo = true;
	tankType.Weapon[0].WeaponType = nullptr;
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0] = savedCost;
	Game::IsActive = false; // the units go without telling their houses
	world->Reset();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
