// VERIFIES 0x6B1380
// VERIFIES 0x6B1370
// VERIFIES 0x6B1130
// VERIFIES 0x6B10F0
// VERIFIES 0x6AF650
// VERIFIES 0x6B0A20
// VERIFIES 0x6B0C80
// VERIFIES 0x6B0D60
// VERIFIES 0x6B1020
// SlaveManagerClass (the slave miner's manager): its small slots, a slave
// made and lost, the two orders that send every slave to guard, and
// whether a resting miner should look for ore. Expected values by hand
// from the pseudocode; the checksum is compared with an engine fed by hand
// in the order the pseudocode feeds it.
#include "fakes.h"
#include "w12a_typerules.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "spawn/slavemanagerclass.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Dwords(ClassID const & id, unsigned a, unsigned b, unsigned c, unsigned d)
{
	unsigned words[4];
	std::memcpy(words, &id, sizeof(words));
	return words[0] == a && words[1] == b && words[2] == c && words[3] == d;
}

class CountingSlave : public FakeInfantry
{
public:
	void Guard() override { ++Guards; }
	int Guards = 0;
};

class SlaveType : public InfantryTypeClass
{
public:
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		++Asked;
		LastOwner = owner;
		return Product;
	}
	int Asked = 0;
	HouseClass * LastOwner = nullptr;
	ObjectClass * Product = nullptr;
};

// The miner: what its ore scan answers is the test's.
class Miner : public FakeTechno
{
public:
	using FakeTechno::FakeTechno;
	CellStruct * ScanForTiberium(CellStruct * result, int radius, int unknown) const override
	{
		++Scans;
		LastRadius = radius;
		LastUnknown = unknown;
		*result = ScanAnswer;
		return result;
	}
	mutable int Scans = 0;
	mutable int LastRadius = -99;
	mutable int LastUnknown = -99;
	CellStruct ScanAnswer{0, 0};
};

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	int const savedFrame = Unsorted::CurrentFrame;
	RulesClass * const savedRules = RulesClass::Instance;
	CellClass ** const savedCells = MapClass::Instance.Cells.Items;
	int const savedCapacity = MapClass::Instance.Cells.Capacity;

	auto rulesPtr = std::make_unique<RulesClass>();
	RulesClass & rules = *rulesPtr;
	RulesClass::Instance = &rules;

	std::vector<CellClass> storage(512 * 8);
	std::vector<CellClass *> cells(storage.size());
	for (std::size_t i = 0; i < storage.size(); ++i) {
		storage[i].MapCoords = CellStruct{static_cast<short>(i % 512), static_cast<short>(i / 512)};
		cells[i] = &storage[i];
	}
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
	auto at = [&](int x, int y) -> CellClass & { return storage[static_cast<std::size_t>(y * 512 + x)]; };

	static HouseClass house;
	Miner miner(AbstractType::Unit);
	miner.Owner = &house;
	miner.Location = CoordStruct{3 * 256 + 128, 2 * 256 + 128, 0};

	SlaveControl n0{};
	SlaveControl n1{};
	SlaveControl n2{};
	SlaveControl * nodes[3] = {&n0, &n1, &n2};

	// The small slots.
	{
		SlaveManagerClass manager{};
		LentNodes lentManager(manager.SlaveNodes);
		Check("kind", manager.WhatAmI() == AbstractType::SlaveManager);
		Check("size", manager.Size() == 0x64);
		ClassID id{};
		Check("no room for the class id", manager.GetClassID(nullptr) == static_cast<long>(0x80004003u));
		Check("the class id", manager.GetClassID(&id) == 0 && Dwords(id, 0x335AAFE4u, 0x11D52DA6u, 0x100022BEu, 0x6CA1624Bu));
	}

	// ComputeCRC: the base's part, the manager's state, then every node's
	// state from the last node to the first.
	{
		SlaveManagerClass manager{};
		LentNodes lentManager(manager.SlaveNodes);
		manager.SlaveNodes.Items = nodes;
		manager.SlaveNodes.Count = 3;
		manager.State = SlaveManagerClass::Working;
		n0.State = SlaveControl::Harvesting;
		n1.State = SlaveControl::Dead;
		n2.State = SlaveControl::ScanningForTiberium;

		CRCEngine own;
		manager.ComputeCRC(own);
		CRCEngine model;
		manager.AbstractClass::ComputeCRC(model);
		model(4);
		model(1);
		model(6);
		model(3);
		unsigned const expected = model();
		Check("base, state, nodes backward", own() == expected);

		CRCEngine forward;
		manager.AbstractClass::ComputeCRC(forward);
		forward(4);
		forward(3);
		forward(6);
		forward(1);
		Check("not forward", forward() != expected);

		manager.SlaveNodes.Count = 0;
		CRCEngine none;
		manager.ComputeCRC(none);
		CRCEngine noneModel;
		manager.AbstractClass::ComputeCRC(noneModel);
		noneModel(4);
		Check("no nodes: base and state", none() == noneModel());
		n0 = SlaveControl{};
		n1 = SlaveControl{};
		n2 = SlaveControl{};
	}

	// CreateSlave.
	{
		SlaveType type;
		CountingSlave slave;
		SlaveManagerClass manager{};
		LentNodes lentManager(manager.SlaveNodes);
		manager.Owner = &miner;
		manager.SlaveType = &type;

		SlaveControl node{};
		node.Slave = &slave;
		node.State = SlaveControl::Harvesting;
		node.RespawnTimer.StartTime = 5;
		node.RespawnTimer.TimeLeft = 9;
		Unsorted::CurrentFrame = 77;
		manager.CreateSlave(&node);
		Check("the type is asked for one of the owner's house", type.Asked == 1 && type.LastOwner == &house);
		Check("nothing made: the node holds nobody, the rest stays", node.Slave == nullptr && node.State == SlaveControl::Harvesting
			&& node.RespawnTimer.StartTime == 5 && node.RespawnTimer.TimeLeft == 9);

		type.Product = &slave;
		manager.CreateSlave(&node);
		Check("the slave made", type.Asked == 2 && node.Slave == &slave);
		Check("taken off the map and tied to the miner", slave.Limbos == 1 && slave.SlaveOwner == &miner);
		Check("the node starts over", node.State == SlaveControl::Unknown && node.RespawnTimer.StartTime == 77 && node.RespawnTimer.TimeLeft == 0);
	}

	// LostSlave: the last node holding the slave is emptied and counts
	// RegenRate frames down.
	{
		CountingSlave a;
		CountingSlave b;
		CountingSlave stranger;
		SlaveManagerClass manager{};
		LentNodes lentManager(manager.SlaveNodes);
		manager.Owner = &miner;
		manager.SlaveNodes.Items = nodes;
		manager.SlaveNodes.Count = 3;
		manager.RegenRate = 30;
		a.SlaveOwner = &miner;
		b.SlaveOwner = &miner;
		n0.Slave = &a;
		n0.State = SlaveControl::Harvesting;
		n1.Slave = &b;
		n1.State = SlaveControl::MovingToTiberium;
		n2.Slave = &a;
		n2.State = SlaveControl::BringingItBack;

		Unsorted::CurrentFrame = 200;
		manager.LostSlave(&stranger);
		Check("not one of them: nothing", n0.Slave == &a && n1.Slave == &b && n2.Slave == &a && n2.State == SlaveControl::BringingItBack);
		manager.LostSlave(&a);
		Check("the last node with it is emptied", n2.Slave == nullptr && n2.State == SlaveControl::Dead);
		Check("and counts RegenRate down from now", n2.RespawnTimer.StartTime == 200 && n2.RespawnTimer.TimeLeft == 30);
		Check("the slave is cut loose", a.SlaveOwner == nullptr);
		Check("an earlier node with it stays", n0.Slave == &a && n0.State == SlaveControl::Harvesting && n0.RespawnTimer.StartTime == -1);
		Check("the others too", n1.Slave == &b && n1.State == SlaveControl::MovingToTiberium && b.SlaveOwner == &miner);

		// Quirk: asked about nobody, the last empty node starts over.
		Unsorted::CurrentFrame = 250;
		manager.RegenRate = 12;
		manager.LostSlave(nullptr);
		Check("a null slave restarts the last empty node", n2.Slave == nullptr && n2.State == SlaveControl::Dead
			&& n2.RespawnTimer.StartTime == 250 && n2.RespawnTimer.TimeLeft == 12);
		Check("and no other", n0.Slave == &a && n1.Slave == &b && n1.RespawnTimer.StartTime == -1);
		n0 = SlaveControl{};
		n1 = SlaveControl{};
		n2 = SlaveControl{};
	}

	// AllGuard and Deploy2.
	{
		CountingSlave a;
		CountingSlave b;
		SlaveManagerClass manager{};
		LentNodes lentManager(manager.SlaveNodes);
		manager.SlaveNodes.Items = nodes;
		manager.SlaveNodes.Count = 3;
		n0.Slave = &a;
		n0.State = SlaveControl::Harvesting;
		n1.Slave = &b;
		n1.State = SlaveControl::Dead;
		n2.Slave = nullptr;
		n2.State = SlaveControl::Unknown;

		manager.State = SlaveManagerClass::Working;
		manager.LastScanFrame = 0;
		Unsorted::CurrentFrame = 300;
		manager.Deploy2();
		Check("Deploy2 only from rest", manager.State == SlaveManagerClass::Working && manager.LastScanFrame == 0 && a.Guards == 0);

		manager.AllGuard();
		Check("AllGuard: at rest, the scan clock set", manager.State == SlaveManagerClass::Ready && manager.LastScanFrame == 300);
		Check("every live slave guards", a.Guards == 1);
		Check("not one in a dead node", b.Guards == 0);

		manager.Deploy2();
		Check("Deploy2: working, no more scans", manager.State == SlaveManagerClass::Working && manager.LastScanFrame == 0x7FFFFFFF);
		Check("the live slaves guard again", a.Guards == 2 && b.Guards == 0);
		n0 = SlaveControl{};
		n1 = SlaveControl{};
		n2 = SlaveControl{};
	}

	// ShouldWakeUpNow.
	{
		SlaveManagerClass manager{};
		manager.State = SlaveManagerClass::Ready;
		rules.SlaveMinerKickFrameDelay = 100;
		rules.SlaveMinerShortScan = 1500;
		manager.LastScanFrame = 50;
		Unsorted::CurrentFrame = 1000;
		house.IsHumanPlayer = false;

		Check("no owner", !manager.ShouldWakeUpNow());
		manager.Owner = &miner;
		manager.State = SlaveManagerClass::Working;
		Check("not at rest", !manager.ShouldWakeUpNow());
		manager.State = SlaveManagerClass::Ready;
		Check("a computer's miner: always", manager.ShouldWakeUpNow() && miner.Scans == 0);

		house.IsHumanPlayer = true;
		at(3, 2).Land = LandType::Tiberium;
		Check("standing on ore", manager.ShouldWakeUpNow() && miner.Scans == 0);
		at(3, 2).Land = LandType::Clear;

		Unsorted::CurrentFrame = 150;
		Check("the kick delay is not over (100 + 50 < 150 is false)", !manager.ShouldWakeUpNow() && miner.Scans == 0);
		Unsorted::CurrentFrame = 151;
		Check("over, but no ore near", !manager.ShouldWakeUpNow() && miner.Scans == 1);
		Check("the scan reaches SlaveMinerShortScan / 256 cells", miner.LastRadius == 5 && miner.LastUnknown == 0);
		miner.ScanAnswer = CellStruct{5, 0};
		Check("ore found (column)", manager.ShouldWakeUpNow() && miner.Scans == 2);
		miner.ScanAnswer = CellStruct{0, 7};
		Check("ore found (row)", manager.ShouldWakeUpNow() && miner.Scans == 3);
		rules.SlaveMinerShortScan = -300;
		manager.ShouldWakeUpNow();
		Check("a negative reach divides toward zero", miner.LastRadius == -1);
		house.IsHumanPlayer = false;
	}

	MapClass::Instance.Cells.Items = savedCells;
	MapClass::Instance.Cells.Capacity = savedCapacity;
	RulesClass::Instance = savedRules;
	Unsorted::CurrentFrame = savedFrame;

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
