// Library Gamma 12 (Ares 3.0), the ninth batch: the super weapons' AI
// targeting (SW.AITargeting.Constraints=, .Preference=, the modes
// DropPod, LightningRandom, Attack, LowPower, LowPowerAttack,
// SW.UseAITargeting=), as the library reads and answers them. The hooks
// (Gamma 2's AI fire and targeting, Gamma 7's refusals, HouseClass::
// Fire_SW, the launch event, the cameo click and drawing) are checked by
// the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma12.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

void TestTargeting()
{
	SuperWeaponTypeClass & nuke = *new SuperWeaponTypeClass("G12ANUKE");     // kept
	SuperWeaponTypeClass & aimed = *new SuperWeaponTypeClass("G12AAIMED");   // kept
	SuperWeaponTypeClass & pod = *new SuperWeaponTypeClass("G12APOD");       // kept
	SuperWeaponTypeClass & attack = *new SuperWeaponTypeClass("G12AATTACK"); // kept
	SuperWeaponTypeClass & low = *new SuperWeaponTypeClass("G12ALOW");       // kept
	SuperWeaponTypeClass & both = *new SuperWeaponTypeClass("G12ABOTH");     // kept
	SuperWeaponTypeClass & storm = *new SuperWeaponTypeClass("G12ASTORM");   // kept
	SuperWeaponTypeClass & dropper = *new SuperWeaponTypeClass("G12ADROP");  // kept
	nuke.Type = 0;
	storm.Type = 2;
	HouseClass & house = *new HouseClass; // kept
	house.ArrayIndex = 0;
	SuperClass & ready = *new SuperClass(&aimed, &house); // kept
	SuperClass & nuked = *new SuperClass(&nuke, &house);  // kept

	CCINIClass ini;
	ini.WriteString("G12AAIMED", "SW.AITargeting", "Offensive");
	ini.WriteString("G12AAIMED", "SW.AITargeting.Constraints", "Offensive_Cell_Set, LowPower");
	ini.WriteString("G12AAIMED", "SW.AITargeting.Preference", "Offensive");
	ini.WriteString("G12AAIMED", "SW.UseAITargeting", "yes");
	ini.WriteString("G12APOD", "SW.AITargeting", "DropPod");
	ini.WriteString("G12AATTACK", "SW.AITargeting", "Attack");
	ini.WriteString("G12ALOW", "SW.AITargeting", "LowPower");
	ini.WriteString("G12ABOTH", "SW.AITargeting", "LowPowerAttack");
	ini.WriteString("G12ADROP", "Type", "DropPod");
	auto const read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		for (SuperWeaponTypeClass * type : {&nuke, &aimed, &pod, &attack, &low, &both, &storm, &dropper}) {
			Library::Read_Super_Weapon_Type(type, &ini);
		}
	};

	read(Library::Id::Gamma11);
	Check("gamma11: no new modes", Library::Gamma2::AI_Targeting(&pod) != Library::Gamma12::Targeting_DropPod
		&& Library::Gamma12::AI_Mode(&attack) == -1);
	Check("gamma11: no AI aim", !Library::Gamma12::Uses_AI_Targeting(&aimed));
	CheckIs("gamma11: a Drop Pod aims as a paradrop", Library::Gamma2::AI_Targeting(&dropper),
		Library::Gamma2::Targeting_ParaDrop);

	read(Library::Id::Gamma12);
	CheckIs("DropPod", Library::Gamma2::AI_Targeting(&pod), Library::Gamma12::Targeting_DropPod);
	CheckIs("Type=DropPod's default", Library::Gamma2::AI_Targeting(&dropper), Library::Gamma12::Targeting_DropPod);
	CheckIs("Attack", Library::Gamma2::AI_Targeting(&attack), Library::Gamma12::Targeting_Attack);
	CheckIs("LowPower", Library::Gamma2::AI_Targeting(&low), Library::Gamma12::Targeting_LowPower);
	CheckIs("LowPowerAttack", Library::Gamma2::AI_Targeting(&both), Library::Gamma12::Targeting_LowPowerAttack);
	Check("the three fire at no target", Library::Gamma12::No_Target_Like(Library::Gamma12::Targeting_Attack)
		&& !Library::Gamma12::No_Target_Like(Library::Gamma12::Targeting_DropPod));

	// The defaults by the mode.
	CheckIs("Nuke: enemy", Library::Gamma12::Constraints_Of(&nuke), Library::Gamma12::Constraint_Enemy);
	CheckIs("LightningStorm: enemy, no storm", Library::Gamma12::Constraints_Of(&storm),
		Library::Gamma12::Constraint_Enemy | Library::Gamma12::Constraint_Storm_Inactive);
	CheckIs("DropPod: enemy", Library::Gamma12::Constraints_Of(&pod), Library::Gamma12::Constraint_Enemy);
	CheckIs("Nuke: offensive", Library::Gamma12::Preference_Of(&nuke), Library::Gamma12::Preference_Offensive);
	CheckIs("given", Library::Gamma12::Constraints_Of(&aimed),
		Library::Gamma12::Constraint_Offensive_Set | Library::Gamma12::Constraint_Low_Power);

	// The constraints.
	house.EnemyHouseIndex = -1;
	Check("Nuke without an enemy: held", !Library::Gamma12::Constraints_Met(&house, &nuke, false));
	house.EnemyHouseIndex = 3;
	Check("Nuke with one: free", Library::Gamma12::Constraints_Met(&house, &nuke, false));
	house.PowerOutput = 100;
	house.PowerDrain = 50;
	Check("no offensive cell: held", !Library::Gamma12::Constraints_Met(&house, &aimed, true));
	house.PreferredTargetCell = CellStruct{20, 30};
	Check("cell set, power full: the AI holds", !Library::Gamma12::Constraints_Met(&house, &aimed, false));
	Check("a player's click: low power does not bind", Library::Gamma12::Constraints_Met(&house, &aimed, true));
	house.PowerDrain = 150;
	Check("cell set, power low: free", Library::Gamma12::Constraints_Met(&house, &aimed, false));

	// The preference.
	CellStruct cell{0, 0};
	Check("Offensive: the offensive cell", Library::Gamma12::Preferred_Cell(&house, &ready, cell) && cell.X == 20
		&& cell.Y == 30);
	Check("gamemd's own nuke pick keeps its own", !Library::Gamma12::Preferred_Cell(&house, &nuked, cell));

	// Attack, LowPower, LowPowerAttack.
	SuperClass & attacker = *new SuperClass(&attack, &house); // kept
	SuperClass & lower = *new SuperClass(&low, &house);       // kept
	SuperClass & bother = *new SuperClass(&both, &house);     // kept
	Unsorted::CurrentFrame = 5000;
	house.LATime = 3000;
	CheckIs("Attack: not recently", Library::Gamma12::AI_Cell(&house, &attacker, cell), 0);
	house.LATime = 4500;
	CheckIs("Attack: recently", Library::Gamma12::AI_Cell(&house, &attacker, cell), 1);
	Check("at no target", cell.X == 0 && cell.Y == 0);
	CheckIs("LowPower: low", Library::Gamma12::AI_Cell(&house, &lower, cell), 1);
	CheckIs("LowPowerAttack: both", Library::Gamma12::AI_Cell(&house, &bother, cell), 1);
	house.PowerDrain = 50;
	CheckIs("LowPower: full power", Library::Gamma12::AI_Cell(&house, &lower, cell), 0);
	CheckIs("LowPowerAttack: one only", Library::Gamma12::AI_Cell(&house, &bother, cell), 0);
	CheckIs("another mode: not ours", Library::Gamma12::AI_Cell(&house, &nuked, cell), -1);

	// SW.UseAITargeting=: the aim noted only while aiming; the cameo.
	Check("not aiming: Fire_SW goes on", !Library::Gamma12::Aim_Taken(&house, CellStruct{1, 2}));
	Check("uses the AI's aim", Library::Gamma12::Uses_AI_Targeting(&aimed)
		&& !Library::Gamma12::Uses_AI_Targeting(&nuke));
	ready.IsReady = true;
	ready.IsPresent = true;
	house.PreferredTargetCell = CellStruct{0, 0};
	Check("greyed while its constraints fail", Library::Gamma12::Cameo_Held(&ready));
	house.PreferredTargetCell = CellStruct{20, 30};
	Check("bright once they are met", !Library::Gamma12::Cameo_Held(&ready));
	Library::Clear();
}

} // namespace

int main()
{
	TestTargeting();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
