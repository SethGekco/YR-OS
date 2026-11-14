// VERIFIES 0x75C240
// VERIFIES 0x6CE270
// The infantry locomotor's head-to step (Set_Head_To_Coord, wave 13b,
// middle range), on the wave 10a ground. Expected values by hand from the
// disassembly; the sub-position the cell gives
// (CellClass::FindInfantrySubposition, separately verified) is the one for
// the south-east quarter of a cell (sub-position 4, +192 on both axes).
// The crate pick-up (CellClass::CollectCrate 0x481A00, real since wave
// 14b) is seen through W14m::CrateProbe's crates (taken, or refused with
// the cell noted); the slave question (0x6B0880) is real.
#include "w12n_common.h"
#include "w12a_typerules.h"
#include "w14m_crateprobe.h"

#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "locomotion/walklocomotionclass.h"
#include "spawn/slavemanagerclass.h"

#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

CoordStruct const Zero{0, 0, 0};

// An infantry whose occupation marks are recorded (the unmarks are the
// fakes').
struct Soldier : FakeInfantry
{
	void MarkAllOccupationBits(CoordStruct const & coords) override
	{
		++Marks;
		LastMarked = coords;
	}
	int Marks = 0;
	CoordStruct LastMarked{};
};

// The south-east spot of a cell and the sub-position it gets.
CoordStruct Spot(int x, int y)
{
	return CoordStruct{x * 256 + 230, y * 256 + 230, 0};
}
CoordStruct Sub(int x, int y, int z = 0)
{
	return CoordStruct{x * 256 + 192, y * 256 + 192, z};
}

void TestHead()
{
	world->Reset();
	InfantryTypeClass type;
	Soldier soldier;
	soldier.Type = &type;
	Place(soldier, Centre(5, 5));
	soldier.CurrentMission = Mission::Guard;
	WalkLocomotionClass loco;
	loco.Owner = &soldier;
	loco.LinkedTo = &soldier;
	W14m::CrateProbe probe;
	HouseClass house; // a refused crate's unit is made for the collector's house

	// The zero coordinate: heads nowhere; lifted and marked where it stands.
	probe.Put(world->At(0, 0), true);
	probe.Put(world->At(5, 5), true);
	Check("zero: false", !loco.Set_Head_To_Coord(Zero));
	Check("zero: nowhere, lifted and marked where it stands", Same(loco.HeadToCoord, Zero) && soldier.Unmarks == 1
		&& Same(soldier.LastUnmarked, soldier.Location) && soldier.Marks == 1 && Same(soldier.LastMarked, soldier.Location)
		&& probe.HasCrate(world->At(0, 0)) && probe.HasCrate(world->At(5, 5)));
	W14m::CrateProbe::Clear(world->At(0, 0));
	W14m::CrateProbe::Clear(world->At(5, 5));
	// A free cell: the sub-position, its crate collected, marked there.
	probe.Put(world->At(7, 7), true);
	Check("free: true", loco.Set_Head_To_Coord(Spot(7, 7)));
	Check("free: the sub-position", Same(loco.HeadToCoord, Sub(7, 7)));
	Check("free: the crate of its cell", !probe.HasCrate(world->At(7, 7)) && probe.Refused.empty());
	Check("free: marked there", soldier.Marks == 2 && Same(soldier.LastMarked, Sub(7, 7)));
	// The next cell: lifted where it headed.
	Check("next: true", loco.Set_Head_To_Coord(Spot(8, 7)));
	Check("next: lifted at the old one", soldier.Unmarks == 3 && Same(soldier.LastUnmarked, Sub(7, 7))
		&& Same(loco.HeadToCoord, Sub(8, 7)));
	// Refused by the cell (no crate pick-up): nowhere, marked where it
	// stands.
	soldier.Owner = &house;
	probe.Put(world->At(9, 7), false);
	Check("refused: false", !loco.Set_Head_To_Coord(Spot(9, 7)));
	Check("refused: the crate of that cell", probe.Refused.size() == 1 && probe.Refused[0].X == 9
		&& probe.Refused[0].Y == 7 && probe.Houses.size() == 1 && probe.Houses[0] == &house);
	Check("refused: nowhere, marked where it stands", Same(loco.HeadToCoord, Zero) && soldier.Marks == 4
		&& Same(soldier.LastMarked, soldier.Location));
	// Refused and dead: false at once, nothing marked.
	soldier.IsAlive = false;
	probe.Put(world->At(9, 7), false);
	Check("refused, dead: false", !loco.Set_Head_To_Coord(Spot(9, 7)) && probe.Refused.size() == 2);
	Check("refused, dead: nothing marked", soldier.Marks == 4 && Same(loco.HeadToCoord, Zero));
	soldier.IsAlive = true;
	// Refused in limbo: the sub-position kept (unlike the mech's), true.
	soldier.InLimbo = true;
	probe.Put(world->At(9, 7), false);
	Check("refused in limbo: true", loco.Set_Head_To_Coord(Spot(9, 7)) && probe.Refused.size() == 3);
	Check("refused in limbo: kept, marked there", Same(loco.HeadToCoord, Sub(9, 7)) && soldier.Marks == 5
		&& Same(soldier.LastMarked, Sub(9, 7)));
	soldier.InLimbo = false;
	soldier.Owner = nullptr;

	// A vehicle in the cell: no room (the crate asked of cell (0, 0), the
	// zero coordinate's).
	Vehicle tank;
	Place(tank, Centre(7, 7));
	world->At(7, 7).OccupationFlags |= 0x20u;
	probe.Put(world->At(0, 0), true);
	probe.Put(world->At(7, 7), true);
	Check("vehicle there: false", !loco.Set_Head_To_Coord(Spot(7, 7)));
	Check("vehicle there: nowhere; the zero cell's crate", Same(loco.HeadToCoord, Zero)
		&& !probe.HasCrate(world->At(0, 0)) && probe.HasCrate(world->At(7, 7)));
	W14m::CrateProbe::Clear(world->At(7, 7));
	// Going into that vehicle (Area_Guard counts here, unlike the warp):
	// its spot is not refused.
	soldier.Destination = &tank;
	soldier.CurrentMission = Mission::Area_Guard;
	Check("into the vehicle: true", loco.Set_Head_To_Coord(Spot(7, 7)) && Same(loco.HeadToCoord, Sub(7, 7)));
	soldier.CurrentMission = Mission::Move;
	Check("moving to the vehicle: refused", !loco.Set_Head_To_Coord(Spot(7, 7)));
	soldier.Destination = nullptr;

	// A slave going home: the cell holds its master (the only techno
	// there) and the master's slave manager says it is home (0x6B0880,
	// converted in wave 14a: the master's own cell, and the infantry one
	// of its slaves).
	SlaveManagerClass manager;
	manager.Owner = &tank;
	SlaveControl node;
	node.Slave = &soldier;
	manager.SlaveNodes.AddItem(&node);
	tank.SlaveManager = &manager;
	soldier.SlaveOwner = &tank;
	world->At(7, 7).FirstObject = &tank;
	Check("slave home: true", loco.Set_Head_To_Coord(Spot(7, 7)) && Same(loco.HeadToCoord, Sub(7, 7)));
	// Not one of the manager's slaves: not home.
	node.Slave = nullptr;
	Check("slave not home: refused", !loco.Set_Head_To_Coord(Spot(7, 7)));
	node.Slave = &soldier;
	// No manager: refused.
	tank.SlaveManager = nullptr;
	Check("master without a manager: refused", !loco.Set_Head_To_Coord(Spot(7, 7)));
	tank.SlaveManager = &manager;
	// Another techno nearer the cell's corner: refused.
	world->At(7, 7).FirstObject = nullptr;
	Check("master not there: refused", !loco.Set_Head_To_Coord(Spot(7, 7)));
	soldier.SlaveOwner = nullptr;
	tank.SlaveManager = nullptr;
	manager.SlaveNodes.Clear(); // the node is a local: the destructor would free it
	world->At(7, 7).OccupationFlags &= ~0x20u;

	// A bridge head more than three levels below the walker: the bridge's
	// bits (a vehicle on the deck: no room) and the deck's height.
	int const level = InitialValues::g_b45c28;
	world->At(8, 8).Flags |= 0x100u;
	int const ground = MapClass::Instance.GetZPos(Spot(8, 8));
	soldier.Location.Z = ground + 3 * level + 1;
	CoordStruct deck;
	world->At(8, 8).FindInfantrySubposition(&deck, Spot(8, 8), false, true, false);
	Check("bridge: the deck's sub-position higher", deck.X == 8 * 256 + 192 && deck.Z > ground);
	Check("bridge: on the deck", loco.Set_Head_To_Coord(Spot(8, 8)) && Same(loco.HeadToCoord, deck));
	world->At(8, 8).AltOccupationFlags |= 0x20u;
	Check("bridge: a vehicle on the deck", !loco.Set_Head_To_Coord(Spot(8, 8)));
	// Just three levels up: under it, the ground's bits.
	soldier.Location.Z = ground + 3 * level;
	Check("bridge: under it", loco.Set_Head_To_Coord(Spot(8, 8)) && Same(loco.HeadToCoord, Sub(8, 8, ground)));
	world->At(8, 8).AltOccupationFlags &= ~0x20u;
	world->At(8, 8).Flags &= ~0x100u;
	soldier.Location.Z = 0;

	soldier.Type = nullptr;
	loco.Owner = nullptr;
	loco.LinkedTo = nullptr;
}

// 0x6CE270, the second copy of the holder's AddRef (LocomotionClass::AddRef1
// is the one body): one more reference on the held locomotor, none
// without one.
void TestAddRef()
{
	WalkLocomotionClass loco;
	int const before = loco.RefCount;
	LocomotionClass * holder = &loco;
	LocomotionClass::AddRef1(&holder);
	Check("addref: one more reference", loco.RefCount == before + 1);
	holder = nullptr;
	LocomotionClass::AddRef1(&holder);
	Check("addref: nothing held, nothing done", loco.RefCount == before + 1 && holder == nullptr);
	loco.RefCount = before;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World w;
	world = &w;
	TestHead();
	TestAddRef();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
