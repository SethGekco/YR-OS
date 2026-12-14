// Library Gamma 6 (Ares 0.8): a building with [BuildingType]
// ForceShield.Modifier= of 0% or less is no target a Force Shield super
// weapon fires on (Shield_Refused: Gamma 1's Super_Action, the player's
// cursor, and Alpha 3's AI_Fire_As, the AI's shield). Self targeting's
// cell (the origin before 0.8) is in gamma2_superai_test.

#include "w12n_common.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "super/superweapontypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

void TestShield(World & world)
{
	SuperWeaponTypeClass & shield = *new SuperWeaponTypeClass("G6TSHIELD"); // kept
	SuperWeaponTypeClass & curtain = *new SuperWeaponTypeClass("G6TCURTAIN"); // kept
	shield.Type = 10;
	curtain.Type = 1;
	BuildingTypeClass & bare = *new BuildingTypeClass("G6TBARE"); // kept
	BuildingTypeClass & plain = *new BuildingTypeClass("G6TPLAIN"); // kept
	BuildingTypeClass & half = *new BuildingTypeClass("G6THALF"); // kept
	CCINIClass ini;
	ini.WriteString("G6TBARE", "ForceShield.Modifier", "0%");
	ini.WriteString("G6THALF", "ForceShield.Modifier", "50%");
	FakeBuilding refused;
	FakeBuilding usual;
	FakeBuilding halved;
	refused.Type = &bare;
	usual.Type = &plain;
	halved.Type = &half;
	CellClass & refusedCell = world.At(4, 4);
	CellClass & usualCell = world.At(5, 4);
	CellClass & halvedCell = world.At(6, 4);
	refusedCell.FirstObject = &refused;
	usualCell.FirstObject = &usual;
	halvedCell.FirstObject = &halved;
	CellStruct const at{4, 4};
	CellStruct const next{5, 4};
	CellStruct const far{6, 4};
	CellStruct const empty{7, 4};
	auto const read = [&]() {
		for (BuildingTypeClass * type : {&bare, &plain, &half}) {
			Library::Read_Techno_Type(type, &ini);
		}
	};

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	read();
	Check("gamma5: any building", !Library::Gamma6::Shield_Refused(&shield, at));
	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read();
	Check("gamma6: ForceShield.Modifier=0%, no target", Library::Gamma6::Shield_Refused(&shield, at));
	Check("gamma6: not given or above 0%, a target", !Library::Gamma6::Shield_Refused(&shield, next)
		&& !Library::Gamma6::Shield_Refused(&shield, far));
	Check("gamma6: no building, no refusal", !Library::Gamma6::Shield_Refused(&shield, empty));
	Check("gamma6: the Iron Curtain is not refused", !Library::Gamma6::Shield_Refused(&curtain, at));
	Library::Clear();
	refusedCell.FirstObject = nullptr;
	usualCell.FirstObject = nullptr;
	halvedCell.FirstObject = nullptr;
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestShield(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
