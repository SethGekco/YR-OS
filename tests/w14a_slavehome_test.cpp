// The slave manager's home cell and its home question (wave 14a), on the
// wave 10a ground: a building owner's home is on its east edge half way
// down the foundation, any other owner's its own cell; the cell north of
// a building's home counts when the building covers it; the slave must be
// one of the manager's. Expected values by hand from the disassembly.
// VERIFIES 0x6B0690
// VERIFIES 0x6B0880
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/game.h"
#include "infantry/infantryclass.h"
#include "spawn/slavemanagerclass.h"

#include <cstdio>

using namespace W12n;

namespace {

World * world = nullptr;

unsigned char const TechnoFlags = static_cast<unsigned char>(AbstractFlag::Techno)
	| static_cast<unsigned char>(AbstractFlag::Object);

bool Is(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

void TestHomeCell()
{
	BuildingTypeClass & type = *new BuildingTypeClass; // never deleted
	FakeBuilding & building = *new FakeBuilding; // never deleted, as the other building tests
	building.Type = &type;
	building.AbstractFlags = TechnoFlags;
	Place(building, Centre(5, 5));
	SlaveManagerClass manager;
	manager.Owner = &building;
	CellStruct home{};

	type.Shape = Foundation::_3x3Refinery; // 3 by 3
	Check("refinery: (5 + 2, 5 + 1)", manager.HomeCell(&home) == &home && Is(home, 7, 6));
	type.Shape = Foundation::_2x2;
	manager.HomeCell(&home);
	Check("2x2: (6, 6)", Is(home, 6, 6));
	type.Shape = Foundation::_4x2;
	manager.HomeCell(&home);
	Check("4x2: (8, 6)", Is(home, 8, 6));
	type.Shape = Foundation::_1x3;
	manager.HomeCell(&home);
	Check("1x3: (5, 6)", Is(home, 5, 6));
	type.Bib = true;
	manager.HomeCell(&home);
	Check("the bib left out", Is(home, 5, 6));

	FakeUnit miner;
	miner.AbstractFlags = TechnoFlags;
	Place(miner, Centre(3, 4));
	manager.Owner = &miner;
	manager.HomeCell(&home);
	Check("a vehicle owner: its own cell", Is(home, 3, 4));
}

void TestIsHomeCell()
{
	world->Reset();
	BuildingTypeClass & type = *new BuildingTypeClass; // never deleted
	type.Shape = Foundation::_3x3Refinery;
	FakeBuilding & building = *new FakeBuilding; // never deleted, as the other building tests
	building.Type = &type;
	building.AbstractFlags = TechnoFlags;
	Place(building, Centre(5, 5));
	SlaveManagerClass manager;
	manager.Owner = &building;
	InfantryClass * const slave = reinterpret_cast<InfantryClass *>(0x1000);  // compared, never read
	InfantryClass * const other = reinterpret_cast<InfantryClass *>(0x2000);
	SlaveControl first;
	SlaveControl second;
	first.Slave = other;
	second.Slave = slave;
	manager.SlaveNodes.AddItem(&first);
	manager.SlaveNodes.AddItem(&second);

	bool const savedActive = Game::IsActive;
	Game::IsActive = true;
	CellClass * const home = &world->At(7, 6);
	CellClass * const north = &world->At(7, 5);
	Check("home, its slave: true", manager.IsHomeCell(slave, home));
	Check("home, the other slave: true", manager.IsHomeCell(other, home));
	InfantryClass * const stranger = reinterpret_cast<InfantryClass *>(0x3000);
	Check("home, not its slave: false", !manager.IsHomeCell(stranger, home));
	Check("elsewhere: false", !manager.IsHomeCell(slave, &world->At(6, 6)));
	// North of home: only when the building is found there.
	Check("north, the building not there: false", !manager.IsHomeCell(slave, north));
	north->FirstObject = &building;
	Check("north, the building there: true", manager.IsHomeCell(slave, north));
	Check("north, not its slave: false", !manager.IsHomeCell(stranger, north));
	// The game not running: no building is found in a cell.
	Game::IsActive = false;
	Check("north, game not running: false", !manager.IsHomeCell(slave, north));
	Check("home, game not running: true", manager.IsHomeCell(slave, home));
	Game::IsActive = true;
	// Another building there: false.
	FakeBuilding & neighbour = *new FakeBuilding; // never deleted
	neighbour.Type = &type;
	neighbour.AbstractFlags = TechnoFlags;
	north->FirstObject = &neighbour;
	Check("north, another building: false", !manager.IsHomeCell(slave, north));
	north->FirstObject = nullptr;
	// A node with no slave answers a null slave.
	first.Slave = nullptr;
	Check("null slave, an empty node: true", manager.IsHomeCell(nullptr, home));
	first.Slave = other;
	Check("null slave, no empty node: false", !manager.IsHomeCell(nullptr, home));

	// A vehicle owner: its own cell, no north.
	FakeUnit miner;
	miner.AbstractFlags = TechnoFlags;
	Place(miner, Centre(3, 4));
	manager.Owner = &miner;
	Check("vehicle owner: its cell", manager.IsHomeCell(slave, &world->At(3, 4)));
	world->At(3, 3).FirstObject = &miner;
	Check("vehicle owner: not north", !manager.IsHomeCell(slave, &world->At(3, 3)));
	world->At(3, 3).FirstObject = nullptr;

	Game::IsActive = savedActive;
	manager.SlaveNodes.Clear(); // the nodes are locals: the destructor would free them
	world->Reset();
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World w;
	world = &w;
	TestHomeCell();
	TestIsHomeCell();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
