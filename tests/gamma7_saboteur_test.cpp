// Library Gamma 7 (Ares 0.A): Saboteur= and ImmuneToSaboteurs=, as the
// library reads and answers them. The hooks (InfantryClass's mouse
// action, SetTarget and entry) are checked by the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma7.h"
#include "library/library.h"

#include <cstdio>

using namespace W10a;

int main()
{
	static World world;
	world.Reset();
	static HouseTypeClass mineType;
	static HouseTypeClass theirType;
	HouseClass & mine = *new HouseClass;   // kept
	HouseClass & theirs = *new HouseClass; // kept
	mine.Type = &mineType;
	mine.ArrayIndex = 0;
	mine.Allies = 0;
	theirs.Type = &theirType;
	theirs.ArrayIndex = 1;
	theirs.Allies = 0;
	InfantryTypeClass & saboteur = *new InfantryTypeClass("G7SBSAB"); // kept
	InfantryTypeClass & engineer = *new InfantryTypeClass("G7SBENG"); // kept
	saboteur.Infiltrate = true;
	engineer.Infiltrate = true;
	BuildingTypeClass & plant = *new BuildingTypeClass("G7SBPLANT"); // kept
	BuildingTypeClass & wall = *new BuildingTypeClass("G7SBWALL");   // kept
	BuildingTypeClass & hut = *new BuildingTypeClass("G7SBHUT");     // kept
	BuildingTypeClass & vault = *new BuildingTypeClass("G7SBVAULT"); // kept
	plant.CanC4 = true;
	wall.CanC4 = false;
	plant.Capturable = true;
	hut.CanC4 = true;
	hut.CanBeOccupied = true;
	hut.TechLevel = -1;
	vault.CanC4 = true;
	CCINIClass rules;
	rules.WriteString("G7SBSAB", "Saboteur", "yes");
	rules.WriteString("G7SBVAULT", "ImmuneToSaboteurs", "yes");
	auto const read = [&]() {
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&saboteur, &engineer, &plant, &wall, &hut, &vault}) {
			Library::Read_Techno_Type(type, &rules);
		}
	};
	FakeInfantry sab;
	sab.Type = &saboteur;
	sab.Owner = &mine;
	FakeInfantry eng;
	eng.Type = &engineer;
	eng.Owner = &mine;
	auto const building = [&](BuildingTypeClass & type, HouseClass & owner) {
		FakeBuilding * const made = new FakeBuilding; // kept
		made->Type = &type;
		made->Owner = &owner;
		made->IsAlive = true;
		return made;
	};
	FakeBuilding * const theirPlant = building(plant, theirs);
	FakeBuilding * const myPlant = building(plant, mine);
	FakeBuilding * const theirWall = building(wall, theirs);
	FakeBuilding * const theirHut = building(hut, theirs);
	FakeBuilding * const theirVault = building(vault, theirs);

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read();
	Check("gamma6: no saboteurs", !Library::Gamma7::May_Sabotage(&sab, theirPlant));
	Check("gamma6: gamemd's capture target", Library::Gamma7::Infiltrator_Target(&sab, theirPlant));

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	read();
	Check("gamma7: an enemy building", Library::Gamma7::May_Sabotage(&sab, theirPlant));
	Check("gamma7: not its own", !Library::Gamma7::May_Sabotage(&sab, myPlant));
	Check("gamma7: CanC4=no immune", !Library::Gamma7::May_Sabotage(&sab, theirWall));
	Check("gamma7: an unbuildable occupiable one immune", !Library::Gamma7::May_Sabotage(&sab, theirHut));
	Check("gamma7: ImmuneToSaboteurs=yes", !Library::Gamma7::May_Sabotage(&sab, theirVault));
	Check("gamma7: no target for an immune one", !Library::Gamma7::Infiltrator_Target(&sab, theirVault));
	Check("gamma7: an engineer as before", Library::Gamma7::Infiltrator_Target(&eng, theirPlant));
	Check("gamma7: not an engineer's sabotage", !Library::Gamma7::Sabotage(&eng, theirPlant));
	// A charge already set keeps its fuse (a new one's flash needs the
	// map and the colour schemes; the code review checks it).
	Unsorted::CurrentFrame = 500;
	theirPlant->C4Applied = true;
	theirPlant->C4Timer.StartTime = 480;
	theirPlant->C4Timer.TimeLeft = 30;
	Check("gamma7: sabotaged", Library::Gamma7::Sabotage(&sab, theirPlant));
	Check("gamma7: the running fuse kept", theirPlant->C4Applied && theirPlant->C4Timer.TimeLeft == 30);
	Check("gamma7: an immune one not", !Library::Gamma7::Sabotage(&sab, theirVault) && !theirVault->C4Applied);

	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
