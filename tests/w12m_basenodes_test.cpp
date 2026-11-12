// HouseClass: the AI's base plan and giving up production (wave 12b,
// middle range).
// VERIFIES 0x5054B0 (HouseClass::GenerateBaseNodes (?))
// VERIFIES 0x4FAA10 (HouseClass::AbandonProduction (?))
//
// Expected values by hand from the pseudocode and the disassembly. The
// player's sidebar call of AbandonProduction (SidebarClass::AbandonCameo
// 0x6ABAD0, converted and verified in w12u_sidebarstart_test) is seen by
// its effect: the cameo of the kind's tab that listed the line forgets it.
// BuildingTypeClass::AIBuildThis (the lower range's) and the rules' base
// defence and refinery lists (the upper range's) are not declared yet:
// until they are the plan has no candidates and no extra entries, and the
// parts of the test that set them are compiled once they are.
#include "w10a_world.h"

#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "factory/factoryclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "sidebar/sidebarclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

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

template<class Type>
bool SetAIBuildThis(Type & type)
{
	if constexpr (requires { type.AIBuildThis; }) {
		type.AIBuildThis = true;
		return true;
	} else {
		(void)type;
		return false;
	}
}

bool NodesAre(HouseClass const & house, std::initializer_list<int> indices)
{
	DynamicVectorClass<BaseNodeClass> const & nodes = house.Base.BaseNodes;
	if (nodes.Count != static_cast<int>(indices.size())) {
		return false;
	}
	int i = 0;
	for (int index : indices) {
		BaseNodeClass const & node = nodes.Items[i++];
		if (node.BuildingTypeIndex != index || node.MapCoords.X != 0 || node.MapCoords.Y != 0 || node.Placed
			|| node.Attempts != 0) {
			return false;
		}
	}
	return true;
}

// --- 0x5054B0 ---------------------------------------------------------------

void TestBaseNodes()
{
	world.Reset();
	HouseTypeClass country;
	HouseClass house;
	house.Type = &country;
	house.TechLevel = 10;
	static BuildingTypeClass yard;
	static BuildingTypeClass power;
	static BuildingTypeClass barracks;
	static BuildingTypeClass factory;
	static BuildingTypeClass refinery;
	static BuildingTypeClass gaplug;
	static BuildingTypeClass foreign;
	static BuildingTypeClass advanced;
	Buildable(yard, "YARD", 10);
	Buildable(power, "POWER", 11);
	Buildable(barracks, "BARRACKS", 12);
	Buildable(factory, "FACTORY", 13);
	Buildable(refinery, "REFINERY", 14);
	Buildable(gaplug, "GAPLUG", 15);
	Buildable(foreign, "FOREIGN", 16);
	Buildable(advanced, "ADVANCED", 17);
	BuildingTypeClass * buildConst[1] = {&yard};
	BuildingTypeClass * buildPower[1] = {&power};
	BuildingTypeClass * buildBarracks[1] = {&barracks};
	BuildingTypeClass * buildWeapons[1] = {&factory};
	BuildingTypeClass * buildRefinery[1] = {&refinery};
	LentArray<BuildingTypeClass *> lentConst(world.Rules.BuildConst, buildConst, 1);
	LentArray<BuildingTypeClass *> lentPower(world.Rules.BuildPower, buildPower, 1);
	LentArray<BuildingTypeClass *> lentBarracks(world.Rules.BuildBarracks, buildBarracks, 1);
	LentArray<BuildingTypeClass *> lentWeapons(world.Rules.BuildWeapons, buildWeapons, 1);
	LentArray<BuildingTypeClass *> lentRefinery(world.Rules.BuildRefinery, buildRefinery, 1);
	BuildingTypeClass * all[8] = {&refinery, &gaplug, &power, &yard, &factory, &barracks, &foreign, &advanced};
	LentArray<BuildingTypeClass *> lentAll(BuildingTypeClass::Array, all, 8);

	// An old plan goes first. Without candidates: the power plant alone.
	house.Base.BaseNodes.AddItem(BaseNodeClass{3, CellStruct{4, 4}, true, 2});
	house.GenerateBaseNodes();
	bool const candidates = SetAIBuildThis(yard);
	if (!candidates) {
		Check("plan, no candidates: the power plant", NodesAre(house, {11}));
		// No power plant the house can build: nothing (the original
		// faults on the null entry).
		power.OwnerFlags = 0;
		house.GenerateBaseNodes();
		Check("plan, no power plant: empty", house.Base.BaseNodes.Count == 0);
		power.OwnerFlags = 0xFFFFFFFFu;
	} else {
		for (BuildingTypeClass * type : all) {
			SetAIBuildThis(*type);
		}
		// Of another side, above the house's tech level: left out.
		country.SideIndex = 0;
		foreign.AIBasePlanningSide = 1;
		advanced.TechLevel = 11;
		// The war factory needs a barracks (the generic -3).
		factory.Prerequisite.AddItem(-3);
		house.GenerateBaseNodes();
		// Candidates: refinery, GAPLUG, power, yard, factory, barracks;
		// the yard first, then the power plant; the barracks and the
		// factory swapped to the front. Pass 1 (two known): barracks,
		// power (again), refinery; the factory waits for its barracks.
		// Pass 2: the factory. Pass 3: nothing fits; the GAPLUG.
		Check("plan: the order", NodesAre(house, {10, 11, 12, 11, 14, 13, 15}));
		factory.Prerequisite.Clear();
	}
	house.Base.BaseNodes.Clear();
}

// --- 0x4FAA10 ---------------------------------------------------------------

// Lists `factory` in the first cameo of tab `tab` (and nothing else).
void ListCameo(int tab, FactoryClass * factory)
{
	StripClass & strip = TabClass::Instance.Tabs[tab];
	strip.CameoCount = 1;
	strip.Cameos[0].CurrentFactory = factory;
	strip.Cameos[0].unknown_10 = 5;
	strip.NeedsRedraw = false;
	SidebarClass::CameosChanged = false;
}

bool CameoForgotten(int tab)
{
	StripClass const & strip = TabClass::Instance.Tabs[tab];
	return strip.Cameos[0].CurrentFactory == nullptr && strip.Cameos[0].unknown_10 == 0 && strip.NeedsRedraw
		&& SidebarClass::CameosChanged;
}

void ClearCameos()
{
	for (int tab = 0; tab < 4; ++tab) {
		TabClass::Instance.Tabs[tab].CameoCount = 0;
		TabClass::Instance.Tabs[tab].Cameos[0].CurrentFactory = nullptr;
	}
	SidebarClass::CameosChanged = false;
}

void TestAbandon()
{
	world.Reset();
	HouseTypeClass country;
	HouseClass house;
	HouseClass other;
	house.Type = &country;
	HouseClass::CurrentPlayer = &other;
	static InfantryTypeClass rifle;
	static InfantryTypeClass dog;
	rifle.ArrayIndex = 0;
	dog.ArrayIndex = 1;
	InfantryTypeClass * infantry[2] = {&rifle, &dog};
	LentArray<InfantryTypeClass *> lentInfantry(InfantryTypeClass::Array, infantry, 2);

	Check("abandon: another kind", house.AbandonProduction(AbstractType::Bullet, -1, false, false) == 3);
	Check("abandon: no line", house.AbandonProduction(AbstractType::InfantryType, -1, false, false) == 3);

	FactoryClass * const line = new FactoryClass;
	house.Primary_ForInfantry = line;
	// Listed on the infantry tab: only the player's calls touch it.
	ListCameo(2, line);
	line->QueuedObjects.AddItem(&rifle);
	line->QueuedObjects.AddItem(&dog);
	line->QueuedObjects.AddItem(&rifle);
	// One order of the type leaves the queue and the infantry tab (2) is
	// repainted, for any house; nothing else.
	TabClass::Instance.ActiveTabIndex = 2;
	TabClass::Instance.SidebarNeedsRedraw = false;
	TabClass::Instance.Tabs[2].NeedsRedraw = false;
	Check("abandon: one order", house.AbandonProduction(AbstractType::Infantry, 0, false, false) == 0
		&& line->QueuedObjects.Count == 2 && line->QueuedObjects.Items[0] == &dog
		&& house.Primary_ForInfantry == line);
	Check("abandon: the tab repainted", TabClass::Instance.SidebarNeedsRedraw && TabClass::Instance.Tabs[2].NeedsRedraw);
	TabClass::Instance.ActiveTabIndex = 0;
	// All of them; then the type in production is asked: no object.
	line->QueuedObjects.AddItem(&rifle);
	Check("abandon: all orders, then no object", house.AbandonProduction(AbstractType::InfantryType, 0, false, true) == 0
		&& line->QueuedObjects.Count == 1 && line->QueuedObjects.Items[0] == &dog && house.Primary_ForInfantry == line);
	// Not queued and the object is not of the type: nothing.
	static UnitTypeClass tankType;
	tankType.ArrayIndex = 4;
	FakeUnit tank;
	tank.Type = &tankType;
	line->Object = &tank;
	line->QueuedObjects.Clear();
	Check("abandon: another type in production", house.AbandonProduction(AbstractType::Infantry, 1, false, false) == 0
		&& house.Primary_ForInfantry == line && line->Object == &tank);
	line->Object = nullptr;
	Check("abandon: not the player's, no cameo", TabClass::Instance.Tabs[2].Cameos[0].CurrentFactory == line
		&& !SidebarClass::CameosChanged);
	ClearCameos();

	// Index -1, an empty queue, nothing in production: the line goes.
	int const lines = FactoryClass::Array.Count;
	Check("abandon: the line is deleted", house.AbandonProduction(AbstractType::Infantry, -1, false, false) == 0
		&& house.Primary_ForInfantry == nullptr && FactoryClass::Array.Count == lines - 1);

	// The player's building line: the cameo and the placement go too.
	HouseClass::CurrentPlayer = &house;
	FactoryClass * const yard = new FactoryClass;
	house.Primary_ForBuildings = yard;
	static BuildingTypeClass placing;
	DisplayClass::Instance.CurrentBuildingType = &placing;
	DisplayClass::Instance.CurrentBuildingOwnerArrayIndex = 3;
	// Index -1: not BuildCat 5, the buildings tab (0).
	ListCameo(0, yard);
	Check("abandon, player: the building line", house.AbandonProduction(AbstractType::BuildingType, -1, false, false) == 0
		&& house.Primary_ForBuildings == nullptr);
	Check("abandon, player: the cameo forgets the line", CameoForgotten(0));
	ClearCameos();
	Check("abandon, player: the placement is dropped", DisplayClass::Instance.CurrentBuildingType == nullptr
		&& DisplayClass::Instance.CurrentBuilding == nullptr && DisplayClass::Instance.CurrentBuildingOwnerArrayIndex == -1);

	// A defense (BuildCat 5) with nothing in production: the index is not
	// compared; the defense line goes.
	static BuildingTypeClass wall;
	wall.BuildCat = 5;
	BuildingTypeClass * buildings[1] = {&wall};
	LentArray<BuildingTypeClass *> lentBuildings(BuildingTypeClass::Array, buildings, 1);
	FactoryClass * const defenses = new FactoryClass;
	house.Primary_ForDefenses = defenses;
	// BuildCat 5: the defenses tab (1).
	ListCameo(1, defenses);
	Check("abandon: a defense, the index not compared", house.AbandonProduction(AbstractType::Building, 0, false, false) == 0
		&& house.Primary_ForDefenses == nullptr && CameoForgotten(1));
	ClearCameos();

	// The ship line with `naval`.
	FactoryClass * const ships = new FactoryClass;
	house.Primary_ForShips = ships;
	// A vehicle kind: the vehicles tab (3).
	ListCameo(3, ships);
	Check("abandon: the ship line", house.AbandonProduction(AbstractType::Unit, -1, true, false) == 0
		&& house.Primary_ForShips == nullptr && CameoForgotten(3));
	ClearCameos();
	HouseClass::CurrentPlayer = nullptr;
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	TestBaseNodes();
	TestAbandon();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
