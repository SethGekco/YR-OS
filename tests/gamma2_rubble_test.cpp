// Library Gamma 2 (Ares 0.2): Advanced Rubble as 0.2 changed it. The
// rubble at full Strength with ClickRepairable kept, always repairable by
// an engineer, the Intact building at 1%, the foundations compared.

#include "w12n_common.h"

#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/library.h"

#include <cstdio>
#include <vector>

using namespace W12n;

namespace {

std::vector<FakeBuilding *> Made;

class Rubble_Type : public BuildingTypeClass
{
public:
	using BuildingTypeClass::BuildingTypeClass;
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		FakeBuilding * const building = new FakeBuilding; // kept
		building->Type = this;
		building->Owner = owner;
		building->Health = Strength; // as the constructor gives it
		building->UnlimboResult = true;
		Made.push_back(building);
		return building;
	}
};

void TestRubble()
{
	Rubble_Type & segment = *new Rubble_Type("G2TRSEGMENT"); // kept: types outlive the arrays
	Rubble_Type & collapsed = *new Rubble_Type("G2TRCOLLAPSED");
	segment.Strength = 300;
	collapsed.Strength = 200;
	collapsed.ClickRepairable = true;
	collapsed.Capturable = true;
	CCINIClass ini;
	ini.WriteString("G2TRSEGMENT", "Rubble.Destroyed", "G2TRCOLLAPSED");
	ini.WriteString("G2TRCOLLAPSED", "Rubble.Intact", "g2trsegment");
	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Library::Read_Techno_Type(&segment, &ini);
	Library::Read_Techno_Type(&collapsed, &ini);
	HouseClass & house = *new HouseClass; // kept
	house.Type = new HouseTypeClass("G2TRHOME"); // kept
	house.ArrayIndex = 0;

	FakeBuilding trench;
	trench.Type = &segment;
	trench.Owner = &house;
	trench.Location = Centre(6, 7);
	Library::Gamma1::Leave_Rubble(&trench);
	Check("destroyed: the rubble type made", Made.size() == 1 && Made[0]->Type == &collapsed);
	FakeBuilding & rubble = *Made[0];
	Check("at its full Strength", rubble.Health == 200);
	Check("forced on the rubble's type, ClickRepairable kept", !collapsed.Capturable && collapsed.Unsellable
		&& collapsed.ClickRepairable && !collapsed.CanBeOccupied && !collapsed.TogglePower);
	Check("the rubble: always repairable", Library::Gamma1::Rubble_Repairable(&rubble));
	Check("the building itself: as gamemd", !Library::Gamma1::Rubble_Repairable(&trench)
		&& !Library::Gamma1::Rubble_Repairable(nullptr));

	rubble.Location = Centre(6, 7);
	Made.clear();
	BuildingClass * const rebuilt = Library::Gamma1::Rebuild_Rubble(&rubble);
	Check("repaired: the intact type", Made.size() == 1 && rebuilt == Made[0] && Made[0]->Type == &segment);
	Check("with 1% of its Strength", rebuilt != nullptr && rebuilt->Health == 3);

	Check("the same built-in shape", Library::Gamma1::Same_Foundation(&segment, &collapsed));
	collapsed.Shape = Foundation::_2x2;
	Check("another shape", !Library::Gamma1::Same_Foundation(&segment, &collapsed)
		&& !Library::Gamma1::Same_Foundation(&segment, nullptr));
	collapsed.Shape = segment.Shape;

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Read_Techno_Type(&segment, &ini);
	Library::Read_Techno_Type(&collapsed, &ini);
	Check("gamma1: not always repairable", !Library::Gamma1::Rubble_Repairable(&rubble));
	Made.clear();
	Library::Gamma1::Leave_Rubble(&trench);
	Check("gamma1: 99%, ClickRepairable forced off", Made.size() == 1 && Made[0]->Health == 198
		&& !collapsed.ClickRepairable);
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestRubble();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
