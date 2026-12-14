// Library Gamma 5 (Ares 0.5), part F: the other tags. Type selection
// groups, the unit lost report, enemy insignia, a building's crew and
// AttachEffect.ForceDecloak= and .DiscardOnEntry=. The hooks (the T key's
// lists, FootClass::Destroyed, the chevron's drawing, GetCrew, Limbo) and
// the [Side] keys are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma4.h"
#include "library/gamma5.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

void TestTags(World & world)
{
	world.Reset();
	LentRules lent;
	CCINIClass * const savedIni = CCINIClass::INI_Rules;
	CCINIClass rulesmd;
	CCINIClass::INI_Rules = &rulesmd;

	static UnitTypeClass dog;
	static UnitTypeClass wolf;
	static UnitTypeClass tank;
	static UnitTypeClass hider;
	std::strcpy(dog.ID, "G5DOG");
	std::strcpy(wolf.ID, "G5WOLF");
	std::strcpy(tank.ID, "G5TANK");
	std::strcpy(hider.ID, "G5HIDER");
	static InfantryTypeClass engineer;
	static InfantryTypeClass technician;
	static InfantryTypeClass crew;
	static InfantryTypeClass pilot;
	std::strcpy(engineer.ID, "G5ENGINEER");
	std::strcpy(technician.ID, "G5TECH");
	std::strcpy(crew.ID, "G5CREW");
	std::strcpy(pilot.ID, "G5PILOT");
	InfantryTypeClass * infantry[1] = {&pilot};
	LentArray<InfantryTypeClass *> lentInfantry(InfantryTypeClass::Array, infantry, 1);
	lent.Rules.Engineer = &engineer;
	lent.Rules.Technician = &technician;
	lent.Rules.AlliedCrew = &crew;
	static BuildingTypeClass factory;
	static BuildingTypeClass hut;
	std::strcpy(factory.ID, "G5FACTORY");
	std::strcpy(hut.ID, "G5HUT");
	factory.Factory = AbstractType::BuildingType;
	factory.Crewed = true;
	hut.Crewed = true;

	rulesmd.WriteString("G5DOG", "GroupAs", "dogs");
	rulesmd.WriteString("G5WOLF", "GroupAs", "DOGS");
	rulesmd.WriteString("G5TANK", "EVA.Lost", "EVA_TankLost");
	rulesmd.WriteString("G5WOLF", "EVA.Lost", "none");
	rulesmd.WriteString("G5TANK", "Insignia.ShowEnemy", "yes");
	rulesmd.WriteString("G5HUT", "Survivor.Side0", "G5PILOT");
	rulesmd.WriteString("G5HIDER", "AttachEffect.Duration", "-1");
	rulesmd.WriteString("G5HIDER", "AttachEffect.ForceDecloak", "yes");
	rulesmd.WriteString("G5HIDER", "AttachEffect.DiscardOnEntry", "yes");
	rulesmd.WriteString("General", "TypeSelectUseDeploy", "no");
	rulesmd.WriteString("General", "EnemyInsignia", "no");
	auto const readAll = [&]() {
		Library::Read_Techno_Type(&dog, &rulesmd);
		Library::Read_Techno_Type(&wolf, &rulesmd);
		Library::Read_Techno_Type(&tank, &rulesmd);
		Library::Read_Techno_Type(&hider, &rulesmd);
		Library::Read_Techno_Type(&factory, &rulesmd);
		Library::Read_Techno_Type(&hut, &rulesmd);
		Library::Read_General(&rulesmd);
	};

	static HouseTypeClass country;
	country.SideIndex = 0;
	HouseClass & mine = *new HouseClass; // kept
	mine.ArrayIndex = 3;
	mine.Type = &country;
	mine.SideIndex = 0;
	HouseClass & theirs = *new HouseClass; // kept
	theirs.ArrayIndex = 4;
	theirs.Type = &country;
	theirs.SideIndex = 0;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &mine;

	FakeUnit puppy;
	puppy.Type = &dog;
	FakeUnit wolfling;
	wolfling.Type = &wolf;
	FakeUnit enemyTank;
	enemyTank.Type = &tank;
	enemyTank.Owner = &theirs;
	FakeUnit enemyWolf;
	enemyWolf.Type = &wolf;
	enemyWolf.Owner = &theirs;
	FakeUnit ownWolf;
	ownWolf.Type = &wolf;
	ownWolf.Owner = &mine;
	FakeUnit hiding;
	hiding.Type = &hider;
	Place(hiding, Centre(5, 5));
	FakeBuilding & works = *new FakeBuilding; // kept
	works.Type = &factory;
	works.Owner = &mine;
	FakeBuilding & shack = *new FakeBuilding; // kept
	shack.Type = &hut;
	shack.Owner = &mine;

	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	readAll();
	Check("gamma4: the ID", std::strcmp(Library::Gamma5::Group_Name(&dog), "G5DOG") == 0
		&& !Library::Gamma5::Group_Named(&wolfling, "G5DOG") && Library::Gamma5::Type_Select_Use_Deploy());
	Check("gamma4: EVA_UnitLost", std::strcmp(Library::Gamma5::Unit_Lost_Eva(&tank), "EVA_UnitLost") == 0
		&& !Library::Gamma5::Unit_Lost_Silent(&wolf));
	Check("gamma4: every rank shown", !Library::Gamma5::Insignia_Hidden(&enemyWolf));
	Library::Gamma4::Update_Effects(&hiding);
	Check("gamma4: no AttachEffect keys of 0.5", hiding.Uncloaks == 0 && Library::Gamma4::Effect_Count(&hiding) == 1);
	Library::Gamma4::Discard_On_Entry(&hiding);
	Check("gamma4: not discarded", Library::Gamma4::Effect_Count(&hiding) == 1);
	Library::Gamma4::Forget_Effects(&hiding);

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	readAll();
	Check("group: GroupAs=", std::strcmp(Library::Gamma5::Group_Name(&dog), "dogs") == 0);
	Check("group: two types as one", Library::Gamma5::Group_Named(&wolfling, Library::Gamma5::Group_Name(&dog))
		&& Library::Gamma5::Group_Named(&puppy, "DOGS"));
	Check("group: not by the ID any more", !Library::Gamma5::Group_Named(&puppy, "G5DOG"));
	Check("group: TypeSelectUseDeploy=no", !Library::Gamma5::Type_Select_Use_Deploy());
	Check("eva: the type's line", std::strcmp(Library::Gamma5::Unit_Lost_Eva(&tank), "EVA_TankLost") == 0
		&& std::strcmp(Library::Gamma5::Unit_Lost_Eva(&dog), "EVA_UnitLost") == 0);
	Check("eva: none", Library::Gamma5::Unit_Lost_Silent(&wolf) && !Library::Gamma5::Unit_Lost_Silent(&dog));
	dog.Insignificant = true;
	Check("eva: Insignificant=yes", Library::Gamma5::Unit_Lost_Silent(&dog));
	dog.Insignificant = false;
	Check("insignia: an enemy's hidden", Library::Gamma5::Insignia_Hidden(&enemyWolf));
	Check("insignia: Insignia.ShowEnemy=yes", !Library::Gamma5::Insignia_Hidden(&enemyTank));
	Check("insignia: the player's own", !Library::Gamma5::Insignia_Hidden(&ownWolf));
	HouseClass::Observer = &mine;
	Check("insignia: an observer sees all", !Library::Gamma5::Insignia_Hidden(&enemyWolf));
	HouseClass::Observer = nullptr;

	Check("crew: the engineer chance's defaults", Library::Gamma5::Engineer_Chance(&works) == 25
		&& Library::Gamma5::Engineer_Chance(&shack) == 0 && Library::Gamma5::Technician_Chance(&shack) == 0);
	Check("crew: Survivor.Side#= on a building", Library::Gamma5::Building_Crew(&shack) == &pilot);
	rulesmd.WriteString("G5FACTORY", "Crew.EngineerChance", "100");
	readAll();
	Check("crew: Crew.EngineerChance=100", Library::Gamma5::Building_Crew(&works) == &engineer);
	works.HasBeenCaptured = true;
	Check("crew: no engineer once captured", Library::Gamma5::Building_Crew(&works) == &crew);
	rulesmd.WriteString("G5FACTORY", "Crew.TechnicianChance", "100");
	readAll();
	Check("crew: Crew.TechnicianChance=100", Library::Gamma5::Building_Crew(&works) == &technician);
	works.HasBeenCaptured = false;
	Check("crew: the engineer first", Library::Gamma5::Building_Crew(&works) == &engineer);
	Check("crew: a vehicle's pilot", Library::Gamma5::Technician_Instead(&ownWolf, &pilot) == &pilot);

	Library::Gamma4::Update_Effects(&hiding);
	Check("attach: ForceDecloak=yes", hiding.Uncloaks == 1 && Library::Gamma4::Effect_Count(&hiding) == 1);
	Library::Gamma4::Discard_On_Entry(&hiding);
	Check("attach: DiscardOnEntry=yes", Library::Gamma4::Effect_Count(&hiding) == 0);
	Library::Gamma4::Forget_Effects(&hiding);

	Library::Clear();
	HouseClass::CurrentPlayer = savedPlayer;
	CCINIClass::INI_Rules = savedIni;
}

} // namespace

int main()
{
	World & world = *new World; // kept
	TestTags(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
