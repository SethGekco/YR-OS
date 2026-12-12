// HouseClass: the AI's base plan and giving up production (wave 12b,
// middle range).
// VERIFIES 0x5054B0 (HouseClass::GenerateBaseNodes (?))
// VERIFIES 0x4FAA10 (HouseClass::AbandonProduction (?))
//
// Expected values by hand from the pseudocode and the disassembly. The
// player's sidebar call of AbandonProduction (SidebarClass::AbandonCameo
// 0x6ABAD0, converted and verified in w12u_sidebarstart_test) is seen by
// its effect: the cameo of the kind's tab that listed the line forgets it.
// BuildingTypeClass::AIBuildThis and the rules' base defence and refinery
// lists are declared since wave 13a: where random places decide, the test
// checks what holds for any roll (counts, the entries kept in order, no
// gap among the first four).
#include "alpha3_side.h"
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "factory/factoryclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "runtime/fixes.h"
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

// `count` nodes, `copies` of them of type index `index` (-1: a gap).
bool NodesHave(HouseClass const & house, int count, int index, int copies)
{
	DynamicVectorClass<BaseNodeClass> const & nodes = house.Base.BaseNodes;
	int found = 0;
	for (int i = 0; i < nodes.Count; ++i) {
		found += nodes.Items[i].BuildingTypeIndex == index ? 1 : 0;
	}
	return nodes.Count == count && found == copies;
}

bool NodesStartWith(HouseClass const & house, std::initializer_list<int> indices)
{
	DynamicVectorClass<BaseNodeClass> const & nodes = house.Base.BaseNodes;
	int i = 0;
	for (int index : indices) {
		if (i >= nodes.Count || nodes.Items[i++].BuildingTypeIndex != index) {
			return false;
		}
	}
	return true;
}

// The nodes other than those of `inserted`, after the first
// static_cast<int>(rest.size()) .. : the entries `rest` follow in order at
// the end of the plan once the inserted copies are skipped.
bool NodesKeepOrder(HouseClass const & house, int inserted, std::initializer_list<int> rest)
{
	DynamicVectorClass<BaseNodeClass> const & nodes = house.Base.BaseNodes;
	int skipped = 0;
	int i = nodes.Count - 1;
	for (auto it = rest.end(); it != rest.begin();) {
		--it;
		while (i >= 0 && nodes.Items[i].BuildingTypeIndex == inserted) {
			--i;
			++skipped;
		}
		if (i < 0 || nodes.Items[i].BuildingTypeIndex != *it) {
			return false;
		}
		--i;
	}
	(void)skipped;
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

	// An old plan goes first. Without candidates (no type AIBuildThis):
	// the power plant alone.
	// (An order of fewer than three entries: the executable copies three
	// words of it, garbage past its end, and reads the index of a null
	// entry; these plans only with the fixes HouseBaseOrderFirstThree and
	// HouseBaseNodeNullType.)
	if constexpr (Fixes::Enabled) {
		house.Base.BaseNodes.AddItem(BaseNodeClass{3, CellStruct{4, 4}, true, 2});
		house.GenerateBaseNodes();
		Check("plan, no candidates: the power plant (fix)", NodesAre(house, {11}));
		// No power plant the house can build: nothing.
		power.OwnerFlags = 0;
		house.GenerateBaseNodes();
		Check("plan, no power plant: empty (fix)", house.Base.BaseNodes.Count == 0);
		power.OwnerFlags = 0xFFFFFFFFu;
	}

	for (BuildingTypeClass * type : all) {
		type->AIBuildThis = true; // +0x1705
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

	// Difficulty 1, a country that can build no harvester: the
	// AISlaveMinerNumber of 3 less one, two refineries more, each after an
	// entry from the first refinery (index 4) on.
	world.Rules.AISlaveMinerNumber.Items[1] = 3;
	house.AIDifficulty = 1; // +0x184
	house.GenerateBaseNodes();
	Check("plan, slave miners: two refineries more", NodesHave(house, 9, 14, 3)
		&& NodesStartWith(house, {10, 11, 12, 11, 14}) && NodesKeepOrder(house, 14, {13, 15}));

	// One of the rules' harvesters the country can build: AIExtraRefineries.
	static UnitTypeClass harvester;
	harvester.OwnerFlags = 0xFFFFFFFFu;
	UnitTypeClass * harvesters[1] = {&harvester};
	LentArray<UnitTypeClass *> lentHarvesters(world.Rules.HarvesterUnit, harvesters, 1);
	world.Rules.AIExtraRefineries.Items[1] = 1;
	house.GenerateBaseNodes();
	Check("plan, harvester: AIExtraRefineries", NodesHave(house, 8, 14, 2)
		&& NodesStartWith(house, {10, 11, 12, 11, 14}) && NodesKeepOrder(house, 14, {13, 15}));
	world.Rules.AIExtraRefineries.Items[1] = 0;
	world.Rules.AISlaveMinerNumber.Items[1] = 1;

	// The house's side 0: AlliedBaseDefenseCounts, a gap (-1) after a
	// random entry from the fourth on; side 1 Soviet, 2 Third; another
	// side none.
	world.Rules.AlliedBaseDefenseCounts.Items[1] = 2;
	world.Rules.SovietBaseDefenseCounts.Items[1] = 1;
	world.Rules.ThirdBaseDefenseCounts.Items[1] = 3;
	house.GenerateBaseNodes();
	Check("plan, Allied: two defence gaps", NodesHave(house, 9, -1, 2) && NodesStartWith(house, {10, 11, 12, 11})
		&& NodesKeepOrder(house, -1, {14, 13, 15}));
	foreign.AIBasePlanningSide = -1;
	country.SideIndex = 1;
	house.GenerateBaseNodes();
	Check("plan, Soviet: one defence gap", NodesHave(house, 9, -1, 1) && NodesHave(house, 9, 16, 1));
	country.SideIndex = 2;
	house.GenerateBaseNodes();
	Check("plan, Third: three defence gaps", NodesHave(house, 11, -1, 3));
	country.SideIndex = 3;
	house.GenerateBaseNodes();
	Check("plan, another side: no gap", NodesHave(house, 8, -1, 0));
	// LIBRARY Alpha3 FourthBaseDefenseCounts (1.06): side 3's gaps by
	// difficulty; side 2 as before; no key, none.
	Alpha3Side::Choose(nullptr, nullptr, "0,2,5", nullptr);
	house.GenerateBaseNodes();
	Check("plan, alpha3 fourth side: two defence gaps", NodesHave(house, 10, -1, 2));
	country.SideIndex = 2;
	house.GenerateBaseNodes();
	Check("plan, alpha3 third side: three gaps as before", NodesHave(house, 11, -1, 3));
	country.SideIndex = 3;
	Alpha3Side::Choose(nullptr, nullptr, nullptr, nullptr);
	house.GenerateBaseNodes();
	Check("plan, alpha3 without the key: no gap", NodesHave(house, 8, -1, 0));
	Library::Clear();
	world.Rules.AlliedBaseDefenseCounts.Items[1] = 0;
	world.Rules.SovietBaseDefenseCounts.Items[1] = 0;
	world.Rules.ThirdBaseDefenseCounts.Items[1] = 0;
	house.AIDifficulty = 0;
	factory.Prerequisite.Clear();
	for (BuildingTypeClass * type : all) {
		type->AIBuildThis = false;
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
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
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
