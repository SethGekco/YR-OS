// Library Alpha 8's prerequisites (RockPatch 1.10,
// RockPatch_Docs_New_Prerequisite_System.htm): AlternatePrerequisite=,
// NegativePrerequisite=, RequiresTheater= and RequiresStolenTech= through
// HouseClass::CanBuild and the AI's AllPrerequisitesAvailable.

#include "w10a_world.h"

#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/alpha8.h"
#include "library/library.h"
#include "session/sessionclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <memory>

using namespace W10a;

namespace {

World * worldPointer = nullptr;

void Set(CounterClass & counter, int index, int value)
{
	counter.GetItemCount(index); // grows it
	counter.Items[index] = value;
}

void TestCanBuild()
{
	World & world = *worldPointer;
	int const oldMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 5; // a skirmish
	int const oldTheater = world.Scenario.Theater;
	world.Scenario.Theater = 0;

	char const * const names[5] = {"A8WEAP", "A8NWEAP", "A8NTECH", "A8TECH", "A8DEPT"};
	BuildingTypeClass * buildings[5];
	for (int index = 0; index < 5; ++index) {
		buildings[index] = new BuildingTypeClass; // kept: types outlive the arrays they are lent to
		std::strcpy(buildings[index]->ID, names[index]);
		buildings[index]->ArrayIndex = index;
	}
	LentArray<BuildingTypeClass *> lent(BuildingTypeClass::Array, buildings, 5);

	HouseTypeClass country;
	country.ArrayIndex = 0;
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	house->IsHumanPlayer = true;
	UnitTypeClass shad;
	std::strcpy(shad.ID, "A8SHAD");
	shad.Unbuildable = false;
	shad.TechLevel = 1;
	shad.RequiredHouses = 0xFFFFFFFFu;
	shad.ForbiddenHouses = 0xFFFFFFFFu;
	shad.BuildLimit = 0x7FFFFFFF;
	shad.ArrayIndex = 0;
	shad.Prerequisite.AddItem(0);

	CCINIClass ini;
	ini.WriteString("A8SHAD", "AlternatePrerequisite", "A8NWEAP,A8NTECH");
	ini.WriteString("A8SHAD", "NegativePrerequisite", "A8TECH,A8DEPT");
	CanBuildResult const yes = CanBuildResult::Buildable;
	CanBuildResult const no = CanBuildResult::Unbuildable;
	auto const active = [&](int weap, int nweap, int ntech, int tech, int dept) {
		Set(house->ActiveBuildingTypes, 0, weap);
		Set(house->ActiveBuildingTypes, 1, nweap);
		Set(house->ActiveBuildingTypes, 2, ntech);
		Set(house->ActiveBuildingTypes, 3, tech);
		Set(house->ActiveBuildingTypes, 4, dept);
	};

	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	Library::Read_Techno_Type(&shad, &ini);
	active(0, 1, 1, 0, 0);
	Check("alpha7: the alternate list not read", house->CanBuild(&shad, false, false) == no);
	active(1, 0, 0, 1, 0);
	Check("alpha7: the negative list not read", house->CanBuild(&shad, false, false) == yes);

	Library::Clear();
	Library::Select(Library::Id::Alpha8);
	Library::Read_Techno_Type(&shad, &ini);
	active(0, 0, 0, 0, 0);
	Check("alpha8: nothing: no", house->CanBuild(&shad, false, false) == no);
	active(1, 0, 0, 0, 0);
	Check("alpha8: Prerequisite= met", house->CanBuild(&shad, false, false) == yes);
	active(0, 1, 1, 0, 0);
	Check("alpha8: AlternatePrerequisite= met", house->CanBuild(&shad, false, false) == yes);
	active(0, 1, 0, 0, 0);
	Check("alpha8: half the alternate list: no", house->CanBuild(&shad, false, false) == no);
	active(1, 0, 0, 1, 0);
	Check("alpha8: a NegativePrerequisite= building: no", house->CanBuild(&shad, false, false) == no);
	active(0, 1, 1, 0, 1);
	Check("alpha8: the other negative one: no", house->CanBuild(&shad, false, false) == no);
	// Read as Prerequisite= is: a name after a space is not found.
	CCINIClass spaced;
	spaced.WriteString("A8SHAD", "NegativePrerequisite", "A8TECH, A8DEPT");
	Library::Read_Techno_Type(&shad, &spaced);
	Check("alpha8: \" A8DEPT\" is no building", house->CanBuild(&shad, false, false) == yes);
	Library::Read_Techno_Type(&shad, &ini);
	// The BuildLimit still counts after the alternate list.
	active(0, 1, 1, 0, 0);
	shad.BuildLimit = 1;
	Set(house->OwnedUnitTypes, 0, 1);
	Check("alpha8: the alternate list, then the BuildLimit", house->CanBuild(&shad, false, false) != yes);
	Set(house->OwnedUnitTypes, 0, 0);
	shad.BuildLimit = 0x7FFFFFFF;

	// The AI's check: the buildings it would have.
	DynamicVectorClass<BuildingTypeClass *> owned;
	owned.AddItem(buildings[1]);
	owned.AddItem(buildings[2]);
	Check("AI: the alternate list", house->AllPrerequisitesAvailable(&shad, owned, owned.Count));
	owned.AddItem(buildings[3]);
	Check("AI: a negative one", !house->AllPrerequisitesAvailable(&shad, owned, owned.Count));
	owned.Clear();
	owned.AddItem(buildings[0]);
	Check("AI: Prerequisite=", house->AllPrerequisitesAvailable(&shad, owned, owned.Count));
	owned.Clear();
	owned.AddItem(buildings[1]);
	Check("AI: half the alternate list", !house->AllPrerequisitesAvailable(&shad, owned, owned.Count));

	// RequiresTheater= and RequiresStolenTech=: for every house.
	CCINIClass theater;
	theater.WriteString("A8SHAD", "RequiresTheater", "snow");
	Library::Read_Techno_Type(&shad, &theater);
	active(1, 0, 0, 0, 0);
	Check("RequiresTheater=SNOW in a temperate map: no", house->CanBuild(&shad, false, false) == no);
	world.Scenario.Theater = 1;
	Check("in a snow map", house->CanBuild(&shad, false, false) == yes);
	house->IsHumanPlayer = false;
	world.Scenario.Theater = 5;
	Check("the AI in a lunar map: no", house->CanBuild(&shad, false, false) == no);
	world.Scenario.Theater = 1;
	Check("the AI in a snow map", house->CanBuild(&shad, false, false) == yes);
	house->IsHumanPlayer = true;

	CCINIClass stolen;
	stolen.WriteString("A8SHAD", "RequiresStolenTech", "A8DEPT");
	stolen.WriteString("A8DEPT", "IsStolenTech", "yes");
	Library::Read_Techno_Type(&shad, &stolen);
	Library::Read_Techno_Type(buildings[4], &stolen);
	Check("RequiresStolenTech=: not stolen, no", house->CanBuild(&shad, false, false) == no);
	Check("a building without IsStolenTech steals nothing",
		!Library::Alpha8::Steal_Tech(buildings[0], house.get()) && house->CanBuild(&shad, false, false) == no);
	Check("stolen", Library::Alpha8::Steal_Tech(buildings[4], house.get())
		&& Library::Alpha8::Has_Stolen_Tech(house.get(), 4) && house->CanBuild(&shad, false, false) == yes);
	auto rival = std::make_unique<HouseClass>();
	rival->Type = &country;
	rival->IsHumanPlayer = true;
	Set(rival->ActiveBuildingTypes, 0, 1);
	Check("another house has not stolen it", rival->CanBuild(&shad, false, false) == no);
	Library::Alpha8::Forget_House(house.get());
	Check("forgotten with its house", house->CanBuild(&shad, false, false) == no);
	Library::Alpha8::Steal_Tech(buildings[4], house.get());
	HouseClass const * const gone = house.get();
	house.reset();
	Check("a house deleted forgets its thefts", !Library::Alpha8::Has_Stolen_Tech(gone, 4));

	Library::Clear();
	world.Scenario.Theater = oldTheater;
	SessionClass::Instance.GameMode = oldMode;
}

} // namespace

int main()
{
	static World world;
	worldPointer = &world;
	TestCanBuild();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
