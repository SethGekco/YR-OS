// VERIFIES 0x509BD0 (HouseClass::FireAtEnemy (?))
// VERIFIES 0x508150 (HouseClass::UpdateEnemyPrediction (?))
// VERIFIES 0x505180 (HouseClass::PlanBaseOnDeploy (?))
//
// Wave 14b, middle range: three of the AI's house functions. Expected
// values by hand from the disassembly, except the prediction's three
// shares: those come from a small Python model (exact rationals, each
// product and the quotient truncated to 53 bits, the quotient then
// truncated to a float), and differ from round-to-nearest in the last
// bit. SuperClass::Launch (0x6CC390, converted in wave 15a) is seen by
// its effect, as in w12m_houseai_test: the weapons are chronospheres (kind
// 3), whose launch notes the cell in the weapon's ChronoMapCoords and, for
// the player, has the warp aimed next (Unsorted::CurrentSWType 4); the base planner
// (GenerateBaseNodes) and AllyAIHouses are real and seen by their effects.
#include "w10a_world.h"
#include "w12a_typerules.h"
#include "w15a_launchprobe.h"

#include "buildingtype/buildingtypeclass.h"
#include "housetype/housetypeclass.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

// Houses lent to HouseClass's array; the first is the player.
struct Houses
{
	Houses()
	{
		for (int i = 0; i < 3; ++i) {
			House[i].Type = &Country[i];
			House[i].ArrayIndex = i;
			Items[i] = &House[i];
		}
		SavedItems = HouseClass::ArrayItems;
		SavedCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = Items;
		HouseClass::ArrayCount = 3;
		HouseClass::CurrentPlayer = &House[0];
		House[0].IsHumanPlayer = true;
		SessionClass::Instance.GameMode = 0;
		Unsorted::ScenarioInit = 0;
	}
	~Houses()
	{
		HouseClass::CurrentPlayer = nullptr;
		HouseClass::ArrayItems = SavedItems;
		HouseClass::ArrayCount = SavedCount;
		SessionClass::Instance.GameMode = 0;
		Unsorted::ScenarioInit = 0;
		for (HouseClass & house : House) {
			house.Supers.Clear();
		}
	}
	HouseTypeClass Country[3];
	HouseClass House[3];
	HouseClass * Items[3];
	HouseClass ** SavedItems;
	int SavedCount;
};

unsigned Bits(float value)
{
	unsigned bits;
	std::memcpy(&bits, &value, sizeof bits);
	return bits;
}

// The weapon's chronosphere launched at (x, y).
bool SphereAt(SuperClass const & super, int x, int y)
{
	return super.ChronoMapCoords.X == x && super.ChronoMapCoords.Y == y;
}

void TestFireAtEnemy(World & world)
{
	world.Reset();
	Houses houses;
	HouseClass & player = houses.House[0];
	HouseClass & computer = houses.House[1];
	static SuperWeaponTypeClass types[3];
	static SuperClass supers[3];
	W15aLaunch::Anims anims;
	for (int i = 0; i < 3; ++i) {
		supers[i].Type = &types[i];
		supers[i].Owner = &computer;
		supers[i].CustomChargeTime = -1;
		supers[i].ChronoMapCoords = CellStruct{-9, -9}; // not launched
		types[i].RechargeTime = 900;
		types[i].Type = 3; // the chronosphere
		supers[i].IsPresent = true;
		supers[i].IsReady = true;
		supers[i].RechargeTimer.StartTime = 0;
		supers[i].RechargeTimer.TimeLeft = 0;
	}
	computer.Supers.AddItem(&supers[0]);
	computer.Supers.AddItem(&supers[1]);
	player.Supers.AddItem(&supers[2]);
	Unsorted::CurrentSWType = 99; // no warp aimed

	// No enemy: nothing.
	computer.EnemyHouseIndex = -1;
	computer.FireAtEnemy(&supers[1]);
	Check("fire at enemy: no enemy, nothing", SphereAt(supers[1], -9, -9));

	// An enemy: the weapon (found in Supers) at the zero cell.
	computer.EnemyHouseIndex = 0;
	computer.FireAtEnemy(&supers[1]);
	Check("fire at enemy: launched at (0, 0), not the player's", SphereAt(supers[1], 0, 0) && SphereAt(supers[0], -9, -9)
		&& Unsorted::CurrentSWType == 99);
	// A weapon the house does not have: the executable fires index -1
	// (reading before the list); with the fix nothing.
	if constexpr (Fixes::Enabled) {
		computer.FireAtEnemy(&supers[2]);
		Check("fire at enemy: not in Supers, nothing (fix)", SphereAt(supers[2], -9, -9));
	}
	// The player's house: the player's launch.
	player.EnemyHouseIndex = 1;
	supers[2].Owner = &player;
	player.FireAtEnemy(&supers[2]);
	Check("fire at enemy: the player's", SphereAt(supers[2], 0, 0) && Unsorted::CurrentSWType == 4);
	computer.EnemyHouseIndex = -1;
	player.EnemyHouseIndex = -1;
	for (SuperClass & super : supers) {
		W15aLaunch::Anims::Forget(super);
	}
	Unsorted::CurrentSWType = -1;
}

void TestPrediction(World & world)
{
	world.Reset();
	Houses houses;
	HouseClass & computer = houses.House[1];
	HouseClass & enemy = houses.House[2];
	for (int fudge : {10, 20, 30}) {
		world.Rules.AIForcePredictionFudge.AddItem(fudge); // +0x9A8
	}
	computer.AIDifficulty = 1; // fudge 20
	enemy.TotalOwnedAircraftCost = 0;
	enemy.TotalOwnedVehicleCost = 2000;
	enemy.TotalOwnedInfantryCost = 1000;

	// No enemy: 0.33 each, nothing drawn.
	computer.EnemyHouseIndex = -1;
	Randomizer before = ScenarioClass::Instance->Random;
	computer.UpdateEnemyPrediction();
	Check("prediction: no enemy, 0.33 each", computer.PredictionEnemyArmor == 0.33f && computer.PredictionEnemyAir == 0.33f
		&& computer.PredictionEnemyInfantry == 0.33f && Bits(computer.PredictionEnemyAir) == 0x3EA8F5C3u);
	Check("prediction: no enemy, nothing drawn", ScenarioClass::Instance->Random.Random() == before.Random());

	// The generator off: each draw its minimum, -r. r = 20 * 0.01f *
	// (worth + 3000) truncated: 599.99998... is 599 for the aircraft (0 +
	// 3000), 999 for the vehicles (5000), 799 for the infantry (4000).
	// 2401, 4001 and 3201 of 9603.
	computer.EnemyHouseIndex = 2;
	ScenarioClass::Instance->Random.Disabled = true;
	computer.UpdateEnemyPrediction();
	ScenarioClass::Instance->Random.Disabled = false;
	Check("prediction: vehicles 4001 / 9603, truncated", Bits(computer.PredictionEnemyArmor) == 0x3ED551EBu);
	Check("prediction: aircraft 2401 / 9603, truncated", Bits(computer.PredictionEnemyAir) == 0x3E800369u);
	Check("prediction: infantry 3201 / 9603, truncated", Bits(computer.PredictionEnemyInfantry) == 0x3EAAAAAAu);

	// Drawing: aircraft first, then vehicles, then infantry, each in
	// [-r, r]; the shares add up to (about) one.
	Randomizer copy = ScenarioClass::Instance->Random;
	int const aircraft = 3000 + copy.RandomRanged(-599, 599);
	int const vehicles = 5000 + copy.RandomRanged(-999, 999);
	int const infantry = 4000 + copy.RandomRanged(-799, 799);
	int const total = aircraft + vehicles + infantry;
	computer.UpdateEnemyPrediction();
	Check("prediction: three draws in order", ScenarioClass::Instance->Random.Random() == copy.Random());
	float const air = static_cast<float>(aircraft) / static_cast<float>(total);
	Check("prediction: the drawn shares", computer.PredictionEnemyAir > air - 1e-6f && computer.PredictionEnemyAir <= air
		&& computer.PredictionEnemyArmor > 0.3f && computer.PredictionEnemyArmor < 0.6f);

	// A total not above 0 (worth far below nothing, no fudge): 0.33.
	computer.AIDifficulty = 0;
	world.Rules.AIForcePredictionFudge.Items[0] = 0;
	enemy.TotalOwnedAircraftCost = -10000;
	enemy.TotalOwnedVehicleCost = -10000;
	enemy.TotalOwnedInfantryCost = -10000;
	computer.UpdateEnemyPrediction();
	Check("prediction: a total below 0, 0.33 each", computer.PredictionEnemyArmor == 0.33f
		&& computer.PredictionEnemyAir == 0.33f && computer.PredictionEnemyInfantry == 0.33f);
	world.Rules.AIForcePredictionFudge.Clear();
	enemy.TotalOwnedAircraftCost = enemy.TotalOwnedVehicleCost = enemy.TotalOwnedInfantryCost = 0;
	computer.EnemyHouseIndex = -1;
}

// A building type any house can build, of no side.
void Buildable(BuildingTypeClass & type, char const * id, int index)
{
	std::strcpy(type.ID, id);
	type.OwnerFlags = 0xFFFFFFFFu;
	type.RequiredHouses = 0xFFFFFFFFu;
	type.ForbiddenHouses = 0xFFFFFFFFu;
	type.AIBasePlanningSide = -1;
	type.ArrayIndex = index;
}

void TestPlanBase(World & world)
{
	world.Reset();
	Houses houses;
	HouseClass & human = houses.House[0];
	HouseClass & first = houses.House[1];
	HouseClass & second = houses.House[2];
	for (HouseClass & house : houses.House) {
		house.TechLevel = 10;
	}
	// The planner's one candidate: a power plant (as in
	// w12m_basenodes_test: no type AIBuildThis, the power plant alone).
	static BuildingTypeClass power;
	Buildable(power, "POWER", 11);
	BuildingTypeClass * buildPower[1] = {&power};
	BuildingTypeClass * all[1] = {&power};
	LentArray<BuildingTypeClass *> lentPower(world.Rules.BuildPower, buildPower, 1);
	LentArray<BuildingTypeClass *> lentAll(BuildingTypeClass::Array, all, 1);
	world.Rules.AlliesAllowed = true; // AllyAIHouses would act

	// (An order of one entry: the executable copies three words of it,
	// garbage past the first; the plan is made only with the fix
	// HouseBaseOrderFirstThree, and put there first without it.)
	auto seed = [](HouseClass & house) {
		if constexpr (!Fixes::Enabled) {
			house.Base.BaseNodes.AddItem(BaseNodeClass{11, CellStruct{0, 0}, false, 0});
		}
	};

	// The campaign: no alliances; the plan made; ScenarioInit put back.
	Unsorted::ScenarioInit = 3;
	seed(first);
	first.PlanBaseOnDeploy();
	if constexpr (Fixes::Enabled) {
		Check("plan on deploy, campaign: the plan made (fix)", first.Base.BaseNodes.Count == 1
			&& first.Base.BaseNodes.Items[0].BuildingTypeIndex == 11);
	}
	Check("plan on deploy, campaign: no alliances", !first.IsParanoid && !second.IsParanoid);
	Check("plan on deploy: ScenarioInit back", Unsorted::ScenarioInit == 3);

	// A plan there already: kept.
	first.Base.BaseNodes.Items[0].BuildingTypeIndex = 4;
	first.PlanBaseOnDeploy();
	Check("plan on deploy: a plan kept", first.Base.BaseNodes.Count == 1
		&& first.Base.BaseNodes.Items[0].BuildingTypeIndex == 4);

	// Skirmish, the human: no alliances (a human), the plan made. The
	// countries are of side 0: with no sides loaded "Civilian" is -1, the
	// default side, and CanAlly refuses civilians outside the campaign.
	for (HouseTypeClass & country : houses.Country) {
		country.SideIndex = 0;
	}
	SessionClass::Instance.GameMode = 5;
	Unsorted::ScenarioInit = 1;
	seed(human);
	human.PlanBaseOnDeploy();
	Check("plan on deploy, skirmish human: no alliances", !first.IsParanoid && !second.IsParanoid);
	if constexpr (Fixes::Enabled) {
		Check("plan on deploy, skirmish human: the plan made (fix)", human.Base.BaseNodes.Count == 1);
	}

	// Skirmish, a computer: the computer houses allied, paranoid.
	first.PlanBaseOnDeploy();
	Check("plan on deploy, skirmish computer: the computers allied", first.IsParanoid && second.IsParanoid
		&& !human.IsParanoid && (first.Allies & (1u << 2)) != 0 && (second.Allies & (1u << 1)) != 0);
	Check("plan on deploy, skirmish computer: its plan kept", first.Base.BaseNodes.Items[0].BuildingTypeIndex == 4);

	world.Rules.AlliesAllowed = false;
	for (HouseClass & house : houses.House) {
		house.Base.BaseNodes.Clear();
		house.IsParanoid = false;
		house.Allies = 0;
		house.AltAllies = 0;
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	TestFireAtEnemy(world);
	TestPrediction(world);
	TestPlanBase(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
