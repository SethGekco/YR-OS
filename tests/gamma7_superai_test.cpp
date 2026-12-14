// Library Gamma 7 (Ares 0.9): the AI's super weapon targeting: the
// MultiMissile, HunterSeeker and EnemyBase modes, SW.AIRequiresTarget=,
// SW.AIRequiresHouse= and their defaults, the favourite enemy a mode
// needs, and `none` for SW.AffectsTarget=. The hooks (Gamma 2's AI_Fire
// and AI_Target, HouseClass::PickIonCannonTarget, Fire_PsyDom,
// Fire_GenMutator and Fire_SW) are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

SuperWeaponTypeClass & Super(char const * id, int kind)
{
	SuperWeaponTypeClass & type = *new SuperWeaponTypeClass(id); // kept, as the other tests' types
	type.Type = kind;
	return type;
}

void TestTargeting()
{
	SuperWeaponTypeClass & multi = Super("G7AMULTI", -1);
	SuperWeaponTypeClass & hunter = Super("G7AHUNT", -1);
	SuperWeaponTypeClass & enemyBase = Super("G7AEBASE", -1);
	SuperWeaponTypeClass & nuke = Super("G7ANUKE", 0);
	SuperWeaponTypeClass & mutator = Super("G7AMUTATE", 9);
	SuperWeaponTypeClass & open = Super("G7AOPEN", -1);
	SuperWeaponTypeClass & sonar = Super("G7ASONAR", -1);
	CCINIClass ini;
	ini.WriteString("G7AMULTI", "SW.AITargeting", "MultiMissile");
	ini.WriteString("G7AHUNT", "SW.AITargeting", "HunterSeeker");
	ini.WriteString("G7AEBASE", "SW.AITargeting", "EnemyBase");
	ini.WriteString("G7ANUKE", "SW.AIRequiresTarget", "buildings");
	ini.WriteString("G7ANUKE", "SW.AIRequiresHouse", "others");
	ini.WriteString("G7AOPEN", "SW.AffectsTarget", "none");
	ini.WriteString("G7ASONAR", "Type", "SonarPulse");
	auto const read = [&]() {
		for (SuperWeaponTypeClass * type : {&multi, &hunter, &enemyBase, &nuke, &mutator, &open, &sonar}) {
			Library::Read_Super_Weapon_Type(type, &ini);
		}
	};
	HouseClass & house = *new HouseClass; // kept
	HouseClass & foe = *new HouseClass;   // kept
	house.ArrayIndex = 0;
	foe.ArrayIndex = 1;
	HouseClass * houses[2] = {&house, &foe};
	LentArray<HouseClass *> lentHouses(HouseClass::Array, houses, 2);
	BuildingTypeClass & hut = *new BuildingTypeClass("G7AHUT"); // kept
	FakeBuilding near;
	FakeBuilding far;
	FakeBuilding own;
	for (FakeBuilding * building : {&near, &far, &own}) {
		building->Type = &hut;
		building->IsAlive = true;
		building->InLimbo = false;
	}
	near.Owner = &foe;
	far.Owner = &foe;
	own.Owner = &house;
	Place(near, Centre(20, 20));
	Place(far, Centre(60, 20));
	Place(own, Centre(40, 40));
	TechnoClass * technos[3] = {&near, &far, &own};
	LentArray<TechnoClass *> lentTechnos(TechnoClass::Array, technos, 3);
	house.ThreatPosedEstimates[6][6] = 500;
	house.ThreatPosedEstimates[6][16] = 100;
	house.ThreatPosedEstimates[11][11] = 900;
	SuperClass super{};
	super.Owner = &house;
	CellStruct cell{};

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read();
	CheckIs("gamma6: no MultiMissile", Library::Gamma2::AI_Targeting(&multi), Library::Gamma2::Targeting_None);
	CheckIs("gamma6: none not read", Library::Gamma2::Target_Mask(&open, -1), -1);
	super.Type = &multi;
	house.EnemyHouseIndex = -1;
	Check("gamma6: no wait", !Library::Gamma7::AI_Holds(&house, &super));

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	read();
	CheckIs("gamma7: MultiMissile", Library::Gamma2::AI_Targeting(&multi), Library::Gamma7::Targeting_MultiMissile);
	CheckIs("gamma7: HunterSeeker", Library::Gamma2::AI_Targeting(&hunter), Library::Gamma7::Targeting_HunterSeeker);
	CheckIs("gamma7: none read", Library::Gamma2::Target_Mask(&open, -1), 0);
	CheckIs("gamma7: MultiMissile's buildings", Library::Gamma7::AI_Requires_Target(&multi, -1),
		Library::Gamma2::Target_Buildings);
	CheckIs("gamma7: the nuke's own", Library::Gamma7::AI_Requires_House(&nuke, -1),
		Library::Gamma2::Affects_Allies | Library::Gamma2::Affects_Enemies);
	CheckIs("gamma7: a sonar pulse's water", Library::Gamma7::AI_Requires_Target(&sonar, -1),
		Library::Gamma2::Target_Water);
	CheckIs("gamma7: the mutator's infantry", Library::Gamma7::AI_Requires_Target(&mutator, -1),
		Library::Gamma2::Target_Infantry);
	Check("gamma7: no favourite enemy, held", Library::Gamma7::AI_Holds(&house, &super));
	super.Type = &mutator;
	Check("gamma7: the mutator needs none", !Library::Gamma7::AI_Holds(&house, &super));

	house.EnemyHouseIndex = 1;
	super.Type = &hunter;
	Check("gamma7: HunterSeeker at no target", Library::Gamma7::AI_Cell(&house, &super, cell) == 1 && cell.X == 0
		&& cell.Y == 0);
	super.Type = &enemyBase;
	foe.BaseCenter = CellStruct{14, 15};
	Check("gamma7: EnemyBase", Library::Gamma7::AI_Cell(&house, &super, cell) == 1 && cell.X == 14 && cell.Y == 15);
	super.Type = &multi;
	Library::Gamma7::AI_Begin(&house, &super);
	Check("gamma7: MultiMissile, the most threat around an enemy's",
		Library::Gamma7::AI_Cell(&house, &super, cell) == 1 && cell.X == 20 && cell.Y == 20);
	Library::Gamma7::AI_End();
	super.Type = &nuke;
	CheckIs("gamma7: not ours", Library::Gamma7::AI_Cell(&house, &super, cell), -1);

	house.Supers.AddItem(&super);
	Library::Gamma7::AI_Begin(&house, &super);
	CellStruct const ownCell{40, 40};
	CellStruct const enemyCell{60, 20};
	// What stands in the cell (the test map answers one cell for all).
	CellClass * const spot = MapClass::Instance.GetCellAt(enemyCell);
	ObjectClass * const before = spot->FirstObject;
	spot->FirstObject = &own;
	Check("gamma7: never at its own", Library::Gamma7::AI_Refuses(&house, 0, ownCell));
	spot->FirstObject = &far;
	Check("gamma7: at an enemy's building", !Library::Gamma7::AI_Refuses(&house, 0, enemyCell));
	spot->FirstObject = nullptr;
	Check("gamma7: not at the empty ground", Library::Gamma7::AI_Refuses(&house, 0, enemyCell));
	Library::Gamma7::AI_End();
	Check("gamma7: a human's click", !Library::Gamma7::AI_Refuses(&house, 0, enemyCell));
	spot->FirstObject = before;
	house.Supers.RemoveItem(0);

	// Their destructors ask the owner for the weapons their types grant.
	super.Type = nullptr;
	super.Owner = nullptr;
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestTargeting();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
