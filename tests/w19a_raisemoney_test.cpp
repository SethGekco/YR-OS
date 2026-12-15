// A computer house raising money by selling its base (wave 19a, foundation,
// owed from 18b): HouseClass::AI_RaiseMoney 0x4FDD10 on the wave 10a ground
// in a campaign game, the base's buildings standing in their cells.
//
// Covered: the goal (the harvester with an economy, the refinery, the
// harvester without one, the war factory) and the two early exits (a war
// factory count with nothing to buy, a negative count); the walk from the
// last node: an unsellable building's node taken out through the wall path
// (quirk), a node still to build left, an upgrade refunded in full and
// removed (power and radar rechecked), a gate sold with its node, a wall
// node whose wall stays (SellWall answers a computer's own wall with
// nothing: quirk), an ordinary building sold with its node kept; the stop
// once the balance and the refunds pass the cost (the refunds are not
// paid in). Then: the house's factories deleted (another house's kept),
// nothing in production, the harvester produced (AIState_1E4 2) or the
// refinery or war factory put into the plan at the first node to build
// (AIState_1E4 1): the second place when every node stands, also past the
// count (quirk), none with a list of capacity 1 or the first node unbuilt
// (All_To_Hunt); the war factory's later nodes dropped when their type is
// BuildRefinery's first's (quirk, with a type sharing the factory's
// index); All_To_Hunt when the walk stops at the first node (quirk, money
// raised all the same) or runs out of nodes.
//
// Expected values by hand from the disassembly. The costs are the types'
// GetActualCost for the house and the upgrade's refund its GetRefund for
// the house in full (converted and tested elsewhere); each test checks the
// comparison it rests on. The buildings' slots 38 (CanBeSold), 104 (Sell)
// and 175 (GetRefund) are scripted. The building pick 0x4FE3E0 runs with
// no construction yard and answers at once (tested elsewhere).
// VERIFIES 0x4FDD10
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "base/baseclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "factory/factoryclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/fixes.h"
#include "library/delta4.h"
#include "library/library.h"
#include "session/sessionclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <vector>

using namespace W12n;

namespace {

World * worldPointer = nullptr;

enum : int { PLANT = 0, UPGRADE = 1, WALL = 2, GATE = 3, REFINERY = 4, FACTORY = 5 };

CellClass & CellAt(int x, int y)
{
	return *MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)});
}

BaseNodeClass Node(int type, int x, int y)
{
	return BaseNodeClass{type, CellStruct{static_cast<short>(x), static_cast<short>(y)}, false, 0};
}

bool NodeIs(BaseNodeClass const & node, int type, int x, int y)
{
	return node.BuildingTypeIndex == type && node.MapCoords.X == x && node.MapCoords.Y == y;
}

// A type the house may build (FirstBuildableFromArray): its country's
// bit, no required or forbidden houses, any side, no superweapon.
BuildingTypeClass * NewType(char const * id, int index, int cost)
{
	BuildingTypeClass * const type = new BuildingTypeClass; // kept: types outlive the arrays they are lent to
	std::strcpy(type->ID, id);
	type->OwnerFlags = 1u;
	type->RequiredHouses = 0xFFFFFFFFu;
	type->ForbiddenHouses = 0xFFFFFFFFu;
	type->AIBasePlanningSide = -1;
	type->TechLevel = 0;
	type->ArrayIndex = index;
	type->Cost = cost;
	return type;
}

struct Types
{
	Types()
	{
		Upgrade->Cost = 600;
		std::strcpy(Upgrade->PowersUpBuilding, "W19APLNT");
		Wall->Wall = true;
		Wall->ToOverlay = &WallOverlay;
		Gate->Gate = true;
		// Listed first in BuildRefinery, shares the war factory's index,
		// and the house may not build it.
		Twin->OwnerFlags = 0u;
		Harvester->OwnerFlags = 1u;
		Harvester->ArrayIndex = 5;
		Harvester->Cost = 1000;
		Items[PLANT] = Plant;
		Items[UPGRADE] = Upgrade;
		Items[WALL] = Wall;
		Items[GATE] = Gate;
		Items[REFINERY] = Refinery;
		Items[FACTORY] = Factory;
	}
	OverlayTypeClass WallOverlay{"W19AWOVL"};
	BuildingTypeClass * Plant = NewType("W19APLNT", PLANT, 800);
	BuildingTypeClass * Upgrade = NewType("W19AUPGR", UPGRADE, 600);
	BuildingTypeClass * Wall = NewType("W19AWALL", WALL, 100);
	BuildingTypeClass * Gate = NewType("W19AGATE", GATE, 300);
	BuildingTypeClass * Refinery = NewType("W19AREFN", REFINERY, 2000);
	BuildingTypeClass * Factory = NewType("W19AWEAP", FACTORY, 1500);
	BuildingTypeClass * Twin = NewType("W19ATWIN", FACTORY, 1700);
	UnitTypeClass * Harvester = new UnitTypeClass; // kept
	BuildingTypeClass * Items[6] = {};
};

Types * types = nullptr;

// A country lent to HouseTypeClass's array and its computer house lent to
// HouseClass's (index 0: SellWall reads a wall's owner there).
struct Homeland
{
	Homeland()
	{
		std::strcpy(Type.ID, "Alpha");
		std::strcpy(Type.Name, "Alpha");
		std::strcpy(Type.ParentCountry, "Alpha");
		Type.ArrayIndex = 0;
		Type.TypeIndex = 0;
		Type.SideIndex = 0;
		TypeItems[0] = &Type;
		SavedTypeItems = HouseTypeClass::ArrayItems;
		SavedTypeCount = HouseTypeClass::ArrayCount;
		HouseTypeClass::ArrayItems = TypeItems;
		HouseTypeClass::ArrayCount = 1;
		House.Type = &Type;
		House.ArrayIndex = 0;
		House.Base.Owner = &House;
		House.Balance = 100;
		// Something in production everywhere, to see it stop.
		House.ProducingBuildingTypeIndex = 3;
		House.ProducingUnitTypeIndex = 7;
		House.ProducingInfantryTypeIndex = 4;
		House.ProducingAircraftTypeIndex = 6;
		HouseItems[0] = &House;
		SavedHouseItems = HouseClass::ArrayItems;
		SavedHouseCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = HouseItems;
		HouseClass::ArrayCount = 1;
		Rival.Type = &Type;
		Rival.ArrayIndex = 1;
	}
	~Homeland()
	{
		HouseClass::ArrayItems = SavedHouseItems;
		HouseClass::ArrayCount = SavedHouseCount;
		HouseTypeClass::ArrayItems = SavedTypeItems;
		HouseTypeClass::ArrayCount = SavedTypeCount;
	}
	HouseTypeClass Type;
	HouseTypeClass * TypeItems[1] = {};
	HouseTypeClass ** SavedTypeItems = nullptr;
	int SavedTypeCount = 0;
	HouseClass House;
	HouseClass Rival;
	HouseClass * HouseItems[1] = {};
	HouseClass ** SavedHouseItems = nullptr;
	int SavedHouseCount = 0;
};

// The rules' three lists for one run.
struct Lists
{
	Lists(bool harvester, BuildingTypeClass * refinery, BuildingTypeClass * factory)
		: HarvesterItems{types->Harvester}
		, RefineryItems{refinery}
		, FactoryItems{factory}
		, A(worldPointer->Rules.HarvesterUnit, HarvesterItems, harvester ? 1 : 0)
		, B(worldPointer->Rules.BuildRefinery, RefineryItems, refinery != nullptr ? 1 : 0)
		, C(worldPointer->Rules.BuildWeapons, FactoryItems, factory != nullptr ? 1 : 0)
	{
	}
	UnitTypeClass * HarvesterItems[1];
	BuildingTypeClass * RefineryItems[1];
	BuildingTypeClass * FactoryItems[1];
	LentArray<UnitTypeClass *> A;
	LentArray<BuildingTypeClass *> B;
	LentArray<BuildingTypeClass *> C;
};

// A building whose selling is scripted.
struct Sold : FakeBuilding
{
	bool CanBeSold() const override { return Sellable; } // slot 38
	void Sell(int control) override                       // slot 104
	{
		++Sells;
		LastControl = control;
	}
	int GetRefund() const override { return Refund; } // slot 175
	bool Sellable = true;
	int Refund = 0;
	int Sells = 0;
	int LastControl = 0;
};

// One run's ground: fresh cells, the buildings standing at their nodes'
// cells, the plan, one factory of the house and one of another.
struct Ground
{
	Ground() { worldPointer->Reset(); }
	~Ground()
	{
		for (Sold * building : Placed) {
			Retire(*building);
		}
		if (Own != nullptr && OwnAlive()) {
			delete Own;
		}
		delete Other;
		worldPointer->Reset();
	}
	Sold & New(int refund = 0)
	{
		Sold & building = Pool[Used++];
		building.Refund = refund;
		return building;
	}
	void Stand(Sold & building, int type, int x, int y)
	{
		building.Type = types->Items[type];
		building.Owner = &Country.House;
		building.Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
		building.NextObject = nullptr;
		CellAt(x, y).FirstObject = &building;
		Placed.push_back(&building);
	}
	// A wall of the house's (its owner index 0) at the cell.
	void Wall(int x, int y)
	{
		CellAt(x, y).OverlayTypeIndex = types->WallOverlay.ArrayIndex;
		CellAt(x, y).WallOwnerIndex = 0;
	}
	void Plan(std::initializer_list<BaseNodeClass> nodes)
	{
		Country.House.Base.BaseNodes.Clear();
		for (BaseNodeClass const & node : nodes) {
			Country.House.Base.BaseNodes.AddItem(node);
		}
	}
	void Factories()
	{
		Before = FactoryClass::Array.Count;
		Own = new FactoryClass;
		Own->Owner = &Country.House;
		Other = new FactoryClass;
		Other->Owner = &Country.Rival;
	}
	bool OwnAlive() const
	{
		return FactoryClass::Array.Count == Before + 2;
	}
	// The house's factory deleted, the other house's kept.
	bool OwnGone() const
	{
		return FactoryClass::Array.Count == Before + 1 && FactoryClass::Array.Items[Before] == Other;
	}
	bool NothingMade() const
	{
		HouseClass const & house = Country.House;
		return house.ProducingBuildingTypeIndex == -1 && house.ProducingInfantryTypeIndex == -1
			&& house.ProducingAircraftTypeIndex == -1;
	}
	bool ProductionKept() const
	{
		HouseClass const & house = Country.House;
		return house.ProducingBuildingTypeIndex == 3 && house.ProducingUnitTypeIndex == 7
			&& house.ProducingInfantryTypeIndex == 4 && house.ProducingAircraftTypeIndex == 6;
	}
	DynamicVectorClass<BaseNodeClass> & Nodes() { return Country.House.Base.BaseNodes; }

	Homeland Country;
	// The buildings, retired before they go (the Ground's members outlive its
	// destructor's body).
	Sold Pool[5];
	int Used = 0;
	std::vector<Sold *> Placed;
	FactoryClass * Own = nullptr;
	FactoryClass * Other = nullptr;
	int Before = 0;
};

// ---- the walk, for a harvester -----------------------------------------------------------

void TestHarvesterStopsAtTheGate()
{
	Ground g;
	HouseClass & house = g.Country.House;
	Lists lists(true, types->Refinery, types->Factory);
	house.CountResourceDestinations = 1;
	house.CountWarfactories = 1;
	int const cost = types->Harvester->GetActualCost(&house);
	int const upgradeRefund = types->Upgrade->GetRefund(&house, true);
	Check("harvester: the upgrade's refund alone is short", 100 + upgradeRefund <= cost);
	Check("harvester: with the gate's refund it is enough", 100 + upgradeRefund + 2000 > cost);

	Sold & plant = g.New();
	Sold & gate = g.New();
	Sold & upgraded = g.New();
	Sold & fixed = g.New();
	plant.Refund = 250;
	gate.Refund = 2000;
	fixed.Sellable = false;
	upgraded.UpgradeLevel = 1;
	upgraded.Upgrades[0] = types->Upgrade;
	g.Stand(plant, PLANT, 6, 6);
	g.Stand(gate, GATE, 7, 5);
	g.Stand(upgraded, PLANT, 5, 7);
	g.Stand(fixed, PLANT, 4, 8);
	g.Wall(8, 8);
	g.Plan({Node(PLANT, 6, 6), Node(WALL, 8, 8), Node(GATE, 7, 5), Node(PLANT, 5, 7), Node(REFINERY, 9, 9),
		Node(PLANT, 4, 8)});
	g.Factories();

	bool const answer = house.AI_RaiseMoney(3);
	Check("harvester: false", !answer);
	Check("harvester: the unsellable building kept", fixed.Sells == 0 && fixed.Type == types->Plant);
	Check("harvester: its cell left alone", CellAt(4, 8).OverlayTypeIndex == -1);
	Check("harvester: the upgrade taken off", upgraded.UpgradeLevel == 0 && upgraded.Upgrades[0] == nullptr
		&& upgraded.Sells == 0);
	CheckIs("harvester: the upgrade refunded in full into the balance", house.Balance, 100 + upgradeRefund);
	Check("harvester: power and radar rechecked", house.RecheckPower && house.RecheckRadar);
	Check("harvester: the gate sold", gate.Sells == 1 && gate.LastControl == 1);
	Check("harvester: stopped before the wall and the plant", plant.Sells == 0
		&& CellAt(8, 8).OverlayTypeIndex == types->WallOverlay.ArrayIndex);
	DynamicVectorClass<BaseNodeClass> & nodes = g.Nodes();
	Check("harvester: the unsellable building's node and the gate's taken out", nodes.Count == 4
		&& NodeIs(nodes.Items[0], PLANT, 6, 6) && NodeIs(nodes.Items[1], WALL, 8, 8)
		&& NodeIs(nodes.Items[2], PLANT, 5, 7) && NodeIs(nodes.Items[3], REFINERY, 9, 9));
	Check("harvester: the house's factory deleted, the other's kept", g.OwnGone());
	Check("harvester: nothing else in production", g.NothingMade());
	CheckIs("harvester: the harvester in production", house.ProducingUnitTypeIndex, 5);
	CheckIs("harvester: AIState_1E4 2", house.AIState_1E4, 2);
	Check("harvester: stopped past the first node, no hunt", !house.AllToHunt);
}

void TestHarvesterRunsOut()
{
	Ground g;
	HouseClass & house = g.Country.House;
	Lists lists(true, nullptr, nullptr);
	house.CountResourceDestinations = 1;
	house.CountWarfactories = 1;
	int const cost = types->Harvester->GetActualCost(&house);
	int const upgradeRefund = types->Upgrade->GetRefund(&house, true);
	Check("runs out: all of it is short", 100 + upgradeRefund + 20 <= cost);

	Sold & plant = g.New();
	Sold & gate = g.New();
	Sold & upgraded = g.New();
	plant.Refund = 10;
	gate.Refund = 10;
	upgraded.UpgradeLevel = 1;
	upgraded.Upgrades[0] = types->Upgrade;
	g.Stand(plant, PLANT, 6, 6);
	g.Stand(gate, GATE, 7, 5);
	g.Stand(upgraded, PLANT, 5, 7);
	g.Wall(8, 8);
	g.Plan({Node(PLANT, 6, 6), Node(WALL, 8, 8), Node(GATE, 7, 5), Node(PLANT, 5, 7), Node(REFINERY, 9, 9)});
	g.Factories();

	house.AI_RaiseMoney(0);
	Check("runs out: every building sold or stripped", plant.Sells == 1 && gate.Sells == 1
		&& upgraded.UpgradeLevel == 0 && upgraded.Sells == 0);
	CheckIs("runs out: only the upgrade paid in", house.Balance, 100 + upgradeRefund);
	Check("runs out: the computer's own wall stays (quirk)", CellAt(8, 8).OverlayTypeIndex
		== types->WallOverlay.ArrayIndex && CellAt(8, 8).WallOwnerIndex == 0);
	DynamicVectorClass<BaseNodeClass> & nodes = g.Nodes();
	Check("runs out: the wall's and the gate's nodes gone", nodes.Count == 3 && NodeIs(nodes.Items[0], PLANT, 6, 6)
		&& NodeIs(nodes.Items[1], PLANT, 5, 7) && NodeIs(nodes.Items[2], REFINERY, 9, 9));
	Check("runs out: the factories kept", g.OwnAlive());
	Check("runs out: production kept", g.ProductionKept());
	CheckIs("runs out: AIState_1E4 kept", house.AIState_1E4, 0);
	Check("runs out: all to hunt", house.AllToHunt);
}

void TestHarvesterAtTheFirstNode()
{
	Ground g;
	HouseClass & house = g.Country.House;
	// No refinery owned: the harvester with a war factory.
	Lists lists(true, nullptr, types->Factory);
	house.CountResourceDestinations = 0;
	house.CountWarfactories = 2;
	Check("first node: the refund is enough", 100 + 5000 > types->Harvester->GetActualCost(&house));
	Sold & plant = g.New();
	plant.Refund = 5000;
	g.Stand(plant, PLANT, 6, 6);
	g.Plan({Node(PLANT, 6, 6)});
	g.Factories();

	house.AI_RaiseMoney(0);
	Check("first node: sold", plant.Sells == 1);
	Check("first node: the house's factory deleted", g.OwnGone());
	CheckIs("first node: the harvester in production", house.ProducingUnitTypeIndex, 5);
	CheckIs("first node: AIState_1E4 2", house.AIState_1E4, 2);
	Check("first node: all to hunt all the same (quirk)", house.AllToHunt);
}

// ---- the plan, for a refinery or a war factory ----------------------------------------------

void TestRefineryAtTheFirstUnbuilt()
{
	Ground g;
	HouseClass & house = g.Country.House;
	// A harvester to buy but no refinery owned: the refinery first.
	Lists lists(true, types->Refinery, types->Factory);
	house.CountResourceDestinations = 0;
	house.CountWarfactories = 1;
	int const cost = types->Refinery->GetActualCost(&house);
	Check("refinery: the gate's refund is enough", 100 + cost > cost);
	Sold & plant = g.New();
	Sold & gate = g.New();
	gate.Refund = cost;
	g.Stand(plant, PLANT, 6, 6);
	g.Stand(gate, GATE, 7, 5);
	g.Plan({Node(PLANT, 6, 6), Node(PLANT, 9, 9), Node(GATE, 7, 5)});
	g.Factories();
	// Library Delta 4 (Phobos 0.4): the naval choice cleared with the rest.
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	Library::Delta4::Set_Naval_Pick(&house, 2);

	house.AI_RaiseMoney(0);
	CheckIs("delta4 refinery: the naval choice cleared", Library::Delta4::Naval_Pick(&house), -1);
	Library::Clear();
	Check("refinery: the gate sold", gate.Sells == 1 && plant.Sells == 0);
	DynamicVectorClass<BaseNodeClass> & nodes = g.Nodes();
	Check("refinery: put in before the first node to build", nodes.Count == 3 && NodeIs(nodes.Items[0], PLANT, 6, 6)
		&& NodeIs(nodes.Items[1], REFINERY, 0, 0) && !nodes.Items[1].Placed && nodes.Items[1].Attempts == 0
		&& NodeIs(nodes.Items[2], PLANT, 9, 9));
	Check("refinery: the house's factory deleted", g.OwnGone());
	Check("refinery: nothing in production", g.NothingMade() && house.ProducingUnitTypeIndex == -1);
	CheckIs("refinery: AIState_1E4 1", house.AIState_1E4, 1);
	Check("refinery: no hunt", !house.AllToHunt);
}

void TestRefineryEverythingStands()
{
	Ground g;
	HouseClass & house = g.Country.House;
	Lists lists(false, types->Refinery, nullptr);
	Sold & plant = g.New();
	plant.Refund = 5000;
	g.Stand(plant, PLANT, 6, 6);
	g.Plan({Node(PLANT, 6, 6)});
	g.Factories();

	house.AI_RaiseMoney(0);
	DynamicVectorClass<BaseNodeClass> & nodes = g.Nodes();
	Check("every node stands: the second place", nodes.Count == 2 && NodeIs(nodes.Items[0], PLANT, 6, 6)
		&& NodeIs(nodes.Items[1], REFINERY, 0, 0));
	CheckIs("every node stands: AIState_1E4 1", house.AIState_1E4, 1);
	Check("every node stands: all to hunt (stopped at the first node)", house.AllToHunt);
}

void TestRefineryPastTheCount()
{
	Ground g;
	HouseClass & house = g.Country.House;
	Lists lists(false, types->Refinery, nullptr);
	Sold & gate = g.New();
	gate.Refund = 5000;
	g.Stand(gate, GATE, 7, 5);
	g.Plan({Node(GATE, 7, 5)});
	g.Factories();

	house.AI_RaiseMoney(0);
	DynamicVectorClass<BaseNodeClass> & nodes = g.Nodes();
	Check("past the count: the gate sold", gate.Sells == 1);
	Check("past the count: one counted, the gate's old record", nodes.Count == 1
		&& NodeIs(nodes.Items[0], GATE, 7, 5));
	Check("past the count: the refinery at the second place, unseen (quirk)", nodes.Capacity >= 2
		&& NodeIs(nodes.Items[1], REFINERY, 0, 0));
	CheckIs("past the count: AIState_1E4 1", house.AIState_1E4, 1);
	Check("past the count: all to hunt", house.AllToHunt);
}

void TestRefineryNoRoom()
{
	Ground g;
	HouseClass & house = g.Country.House;
	Lists lists(false, types->Refinery, nullptr);
	Sold & plant = g.New();
	plant.Refund = 5000;
	g.Stand(plant, PLANT, 6, 6);
	g.Factories();
	BaseNodeClass storage[1] = {Node(PLANT, 6, 6)};
	LentArray<BaseNodeClass> lent(house.Base.BaseNodes, storage, 1);

	house.AI_RaiseMoney(0);
	Check("capacity 1: sold", plant.Sells == 1);
	Check("capacity 1: no node put in", house.Base.BaseNodes.Count == 1 && NodeIs(storage[0], PLANT, 6, 6));
	Check("capacity 1: the house's factory deleted, nothing in production", g.OwnGone() && g.NothingMade()
		&& house.ProducingUnitTypeIndex == -1);
	CheckIs("capacity 1: AIState_1E4 kept", house.AIState_1E4, 0);
	Check("capacity 1: all to hunt", house.AllToHunt);
}

void TestRefineryFirstNodeUnbuilt()
{
	Ground g;
	HouseClass & house = g.Country.House;
	Lists lists(false, types->Refinery, nullptr);
	Sold & gate = g.New();
	gate.Refund = 5000;
	g.Stand(gate, GATE, 7, 5);
	g.Plan({Node(PLANT, 9, 9), Node(GATE, 7, 5)});
	g.Factories();

	house.AI_RaiseMoney(0);
	DynamicVectorClass<BaseNodeClass> & nodes = g.Nodes();
	Check("first unbuilt: the gate sold, nothing put in", gate.Sells == 1 && nodes.Count == 1
		&& NodeIs(nodes.Items[0], PLANT, 9, 9));
	Check("first unbuilt: the house's factory deleted", g.OwnGone());
	CheckIs("first unbuilt: AIState_1E4 kept", house.AIState_1E4, 0);
	Check("first unbuilt: all to hunt", house.AllToHunt);
}

void TestFactoryPrunes()
{
	Ground g;
	HouseClass & house = g.Country.House;
	// No harvester, BuildRefinery's only type not buildable: the war
	// factory, with no war factory counted.
	Lists lists(false, types->Twin, types->Factory);
	house.CountWarfactories = 0;
	int const cost = types->Factory->GetActualCost(&house);
	Sold & plant = g.New();
	Sold & gate = g.New();
	gate.Refund = cost;
	g.Stand(plant, PLANT, 6, 6);
	g.Stand(gate, GATE, 7, 5);
	g.Plan({Node(PLANT, 6, 6), Node(FACTORY, 10, 10), Node(PLANT, 9, 9), Node(FACTORY, 3, 3), Node(GATE, 7, 5)});
	g.Factories();

	house.AI_RaiseMoney(0);
	DynamicVectorClass<BaseNodeClass> & nodes = g.Nodes();
	Check("war factory: the gate sold", gate.Sells == 1 && plant.Sells == 0);
	Check("war factory: put in, the later nodes of its type dropped (quirk)", nodes.Count == 3
		&& NodeIs(nodes.Items[0], PLANT, 6, 6) && NodeIs(nodes.Items[1], FACTORY, 0, 0)
		&& NodeIs(nodes.Items[2], PLANT, 9, 9));
	CheckIs("war factory: AIState_1E4 1", house.AIState_1E4, 1);
	Check("war factory: no hunt", !house.AllToHunt);
}

void TestFactoryNoneBuildable()
{
	Ground g;
	HouseClass & house = g.Country.House;
	Lists lists(false, nullptr, nullptr);
	house.CountWarfactories = 0;
	Sold & gate = g.New();
	gate.Refund = 5000;
	g.Stand(gate, GATE, 7, 5);
	g.Plan({Node(GATE, 7, 5)});
	g.Factories();
	Check("no war factory to build: false (fixed)", !house.AI_RaiseMoney(0));
	Check("no war factory to build: nothing sold (fixed)", gate.Sells == 0 && g.Nodes().Count == 1
		&& g.OwnAlive() && g.ProductionKept() && !house.AllToHunt);
}

// ---- the early exits ---------------------------------------------------------------------------

void TestEarlyExits()
{
	{
		Ground g;
		HouseClass & house = g.Country.House;
		Lists lists(false, nullptr, types->Factory);
		house.CountWarfactories = 1;
		Sold & gate = g.New();
		gate.Refund = 5000;
		g.Stand(gate, GATE, 7, 5);
		g.Plan({Node(GATE, 7, 5)});
		Check("a war factory, nothing to buy: false", !house.AI_RaiseMoney(0));
		Check("a war factory, nothing to buy: nothing done", gate.Sells == 0 && g.Nodes().Count == 1
			&& g.ProductionKept() && !house.AllToHunt);
	}
	{
		Ground g;
		HouseClass & house = g.Country.House;
		Lists lists(true, nullptr, types->Factory);
		house.CountResourceDestinations = 1;
		house.CountWarfactories = -1;
		Sold & gate = g.New();
		gate.Refund = 5000;
		g.Stand(gate, GATE, 7, 5);
		g.Plan({Node(GATE, 7, 5)});
		Check("a negative war factory count: false", !house.AI_RaiseMoney(0));
		Check("a negative war factory count: nothing done", gate.Sells == 0 && g.ProductionKept()
			&& house.AIState_1E4 == 0 && !house.AllToHunt);
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // the types die announcing themselves to the rules
	static World w;
	worldPointer = &w;
	static Types theTypes;
	types = &theTypes;
	LentArray<BuildingTypeClass *> lent(BuildingTypeClass::Array, theTypes.Items, 6);
	bool const savedActive = Game::IsActive;
	Game::IsActive = true; // buildings are found in their cells
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;

	TestHarvesterStopsAtTheGate();
	TestHarvesterRunsOut();
	TestHarvesterAtTheFirstNode();
	TestRefineryAtTheFirstUnbuilt();
	TestRefineryEverythingStands();
	TestRefineryPastTheCount();
	TestRefineryNoRoom();
	TestRefineryFirstNodeUnbuilt();
	TestFactoryPrunes();
	if constexpr (Fixes::Enabled) {
		// The executable asks the cost of the null war factory (a fault).
		TestFactoryNoneBuildable();
	}
	TestEarlyExits();

	Game::IsActive = savedActive;
	SessionClass::Instance.GameMode = savedMode;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
