// Library Gamma 1 (Ares 0.1), part l4: rubble ([BuildingType]
// Rubble.Destroyed=, Rubble.Intact=) and trench traversal (IsTrench=).

#include "w12n_common.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/library.h"

#include <cstdio>
#include <vector>

using namespace W12n;

namespace {

CellStruct One_Cell[] = {{0, 0}, {0x7FFF, 0x7FFF}};

// A building the rubble types make: counts its deletion.
int Deleted = 0;
class Made_Building : public FakeBuilding
{
public:
	~Made_Building() override { ++Deleted; }
};

std::vector<Made_Building *> Made;

class Rubble_Type : public BuildingTypeClass
{
public:
	using BuildingTypeClass::BuildingTypeClass;
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		Made_Building * const building = new Made_Building;
		building->Type = this;
		building->Owner = owner;
		building->UnlimboResult = Fits;
		Made.push_back(building);
		return building;
	}
	bool Fits = true;
};

HouseClass & House(int index)
{
	HouseClass & house = *new HouseClass; // kept
	house.Type = new HouseTypeClass(index == 0 ? "G1TRHOME" : "G1TRAWAY"); // kept
	house.ArrayIndex = index;
	return house;
}

void TestRubble()
{
	Rubble_Type & segment = *new Rubble_Type("G1TRSEGMENT"); // kept: types outlive the arrays
	Rubble_Type & collapsed = *new Rubble_Type("G1TRCOLLAPSED");
	segment.Strength = 300;
	collapsed.Strength = 200;
	collapsed.Capturable = true;
	collapsed.TogglePower = true;
	collapsed.ClickRepairable = true;
	collapsed.CanBeOccupied = true;
	CCINIClass ini;
	ini.WriteString("G1TRSEGMENT", "Rubble.Destroyed", "G1TRCOLLAPSED");
	ini.WriteString("G1TRCOLLAPSED", "Rubble.Intact", "g1trsegment");
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Read_Techno_Type(&segment, &ini);
	Library::Read_Techno_Type(&collapsed, &ini);
	HouseClass & house = House(0);

	FakeBuilding trench;
	trench.Type = &segment;
	trench.Owner = &house;
	trench.Location = Centre(6, 7);
	Library::Gamma1::Leave_Rubble(&trench);
	Check("destroyed: the rubble type made for the house", Made.size() == 1 && Made[0]->Type == &collapsed
		&& Made[0]->Owner == &house);
	Made_Building & rubble = *Made[0];
	Check("in its place, standing at once", rubble.Unlimbos == 1 && rubble.LastUnlimboCoords.X == 6 * 256 + 128
		&& rubble.LastUnlimboCoords.Y == 7 * 256 + 128 && rubble.EnterIdles == 1 && !rubble.LastEnterIdleInitial);
	Check("99% of its Strength", rubble.Health == 198);
	Check("forced on the rubble's type", !collapsed.Capturable && !collapsed.TogglePower && collapsed.Unsellable
		&& !collapsed.ClickRepairable && !collapsed.CanBeOccupied);

	collapsed.Fits = false;
	Library::Gamma1::Leave_Rubble(&trench);
	Check("no room: none left behind", Made.size() == 2 && Deleted == 1);

	// The engineer's repair.
	rubble.UniqueID = 9100;
	rubble.Location = Centre(6, 7); // where the fake's Unlimbo would have put it
	Made.clear();
	BuildingClass * const rebuilt = Library::Gamma1::Rebuild_Rubble(&rubble);
	Check("repaired: the intact type in its place", Made.size() == 1 && rebuilt == Made[0] && Made[0]->Type == &segment
		&& Made[0]->Owner == &house && Made[0]->LastUnlimboCoords.X == 6 * 256 + 128
		&& Made[0]->LastUnlimboCoords.Y == 7 * 256 + 128);
	Check("the rubble gone (limbo, then UnInit's own)", rubble.Limbos == 2 && rubble.UnInits == 1);
	segment.Fits = false;
	Made.clear();
	Check("no room: the rubble stands again", Library::Gamma1::Rebuild_Rubble(&rubble) == nullptr && rubble.Limbos == 3
		&& rubble.Unlimbos == 2 && rubble.EnterIdles == 2 && rubble.UnInits == 1 && Deleted == 2);
	Check("no Rubble.Intact: repaired as before", Library::Gamma1::Rebuild_Rubble(&trench) == nullptr
		&& trench.Limbos == 0);

	Library::Clear();
	segment.Fits = true;
	Made.clear();
	Library::Gamma1::Leave_Rubble(&trench);
	Check("not chosen: nothing", Made.empty());
}

struct Occupant
{
	Occupant(InfantryTypeClass & type, HouseClass & house)
	{
		soldier.Type = &type;
		soldier.Owner = &house;
		soldier.Health = 100;
		soldier.InLimbo = true; // inside
		legs.Link_To_Object(&soldier);
		soldier.Locomotor = &legs;
	}
	FakeInfantry soldier;
	FakeLocomotion legs;
};

BuildingTypeClass & Segment(char const * id, int room)
{
	BuildingTypeClass & type = *new BuildingTypeClass(id); // kept
	type.CanBeOccupied = true;
	type.MaxNumberOccupants = room;
	type.Strength = 100;
	type.FoundationData = One_Cell;
	return type;
}

void TestTraversal()
{
	BuildingTypeClass & allied = Segment("G1TRALLIED", 3);
	BuildingTypeClass & narrow = Segment("G1TRNARROW", 1);
	BuildingTypeClass & soviet = Segment("G1TRSOVIET", 3);
	BuildingTypeClass & plain = Segment("G1TRPLAIN", 3);
	InfantryTypeClass & gi = *new InfantryTypeClass("G1TRGI"); // kept
	gi.Occupier = true;
	CCINIClass ini;
	ini.WriteString("G1TRALLIED", "IsTrench", "Modern");
	ini.WriteString("G1TRNARROW", "IsTrench", "modern");
	ini.WriteString("G1TRSOVIET", "IsTrench", "Old");
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	for (BuildingTypeClass * type : {&allied, &narrow, &soviet, &plain}) {
		Library::Read_Techno_Type(type, &ini);
	}
	HouseClass & house = House(0);

	FakeBuilding here;
	here.Type = &allied;
	here.Owner = &house;
	here.Health = 100;
	here.Location = Centre(5, 5);
	FakeBuilding next;
	next.Type = &allied;
	next.Owner = &house;
	next.Health = 100;
	next.Location = Centre(6, 6); // diagonal: touching
	FakeBuilding far;
	far.Type = &allied;
	far.Owner = &house;
	far.Health = 100;
	far.Location = Centre(8, 5);

	Check("empty: no traversal", !Library::Gamma1::Trench_Neighbour(&here, &next));
	Occupant first(gi, house);
	Occupant second(gi, house);
	here.Occupants.AddItem(&first.soldier);
	here.Occupants.AddItem(&second.soldier);
	Check("the same trench, touching: enter", Library::Gamma1::Trench_Neighbour(&here, &next)
		&& here.BuildingClass::MouseOverObject(&next, true) == 3);
	Check("not touching: no", !Library::Gamma1::Trench_Neighbour(&here, &far));
	Check("itself: no", !Library::Gamma1::Trench_Neighbour(&here, &here));
	next.Type = &soviet;
	Check("another trench: no", !Library::Gamma1::Trench_Neighbour(&here, &next));
	next.Type = &plain;
	Check("not a trench: no", !Library::Gamma1::Trench_Neighbour(&here, &next));
	next.Type = &narrow;
	Check("names match in either case", Library::Gamma1::Trench_Neighbour(&here, &next));

	Check("moved: as many as fit", Library::Gamma1::Traverse_Trench(&here, &next) && next.Occupants.Count == 1
		&& next.Occupants.Items[0] == &first.soldier && here.Occupants.Count == 1
		&& here.Occupants.Items[0] == &second.soldier);
	Check("full: no more", !Library::Gamma1::Trench_Neighbour(&here, &next));
	next.Type = &allied;
	Check("room again: the rest", Library::Gamma1::Traverse_Trench(&here, &next) && next.Occupants.Count == 2
		&& here.Occupants.Count == 0);
	Check("a foot: not this", !Library::Gamma1::Traverse_Trench(&first.soldier, &next));

	next.Occupants.Clear();
	Library::Clear();
	here.Occupants.AddItem(&first.soldier);
	Check("not chosen: no", !Library::Gamma1::Trench_Neighbour(&here, &next));
	here.Occupants.Clear();
}

} // namespace

int main()
{
	static World world;
	TestRubble();
	TestTraversal();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
