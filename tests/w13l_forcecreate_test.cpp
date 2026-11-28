// FootClass: a foot forced onto the map (wave 13b, lower range), and
// AircraftClass's look for a cell beside it.
// VERIFIES 0x4DF510
// VERIFIES 0x4195A0
//
// Expected values by hand from the disassembly. The foot's own Unlimbo
// (slot 54) is the recorder of tests/fakes.h, so it occupies no cell; the
// tests mark cells occupied themselves where the free cell the moved
// objects look for matters.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ground/groundtype.h"
#include "runtime/fixes.h"
#include "runtime/structures.h"
#include "trigger/destroyedobjects.h"
#include "unittype/unittypeclass.h"

#include <vector>

using namespace W10a;

namespace {

std::vector<ObjectClass *> unlimboed; // in order

// A unit standing on a cell: Limbo takes it off the cell's list, Unlimbo
// records (and answers UnlimboResult).
class Mover : public FakeUnit
{
public:
	bool Limbo() override
	{
		++Limbos;
		if (Cell != nullptr && Cell->FirstObject == this) {
			Cell->FirstObject = NextObject;
			NextObject = nullptr;
		}
		InLimbo = true;
		return true;
	}
	bool Unlimbo(CoordStruct const & coords, DirType facing) override
	{
		unlimboed.push_back(this);
		return FakeUnit::Unlimbo(coords, facing);
	}
	CellClass * Cell = nullptr;
};

// Puts `object` first on the cell (x, y).
void Stand(World & world, Mover & object, int x, int y)
{
	CellClass & cell = world.At(x, y);
	object.Cell = &cell;
	object.NextObject = cell.FirstObject;
	cell.FirstObject = &object;
	object.InLimbo = false;
	object.Location = CoordStruct{x * 256 + 100, y * 256 + 60, 0};
}

void ClearOccupation(World & world)
{
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).OccupationFlags = 0;
		}
	}
}

struct Site
{
	explicit Site(World & world) : World_(world)
	{
		world.Reset();
		ClearOccupation(world);
		UnitType.SpeedType = 2; // the world lets speed type 2 walk on clear ground
		Unit(Foot);
		unlimboed.clear();
	}
	~Site()
	{
		World_.Reset();
		ClearOccupation(World_);
		DestroyedObjects.Count = Destroyed;
	}
	Mover & Unit(Mover & unit)
	{
		unit.Type = &UnitType;
		unit.Owner = &House;
		return unit;
	}
	World & World_;
	int Destroyed = DestroyedObjects.Count;
	HouseClass House;
	UnitTypeClass UnitType;
	Mover Foot;
};

// The position asked: inside the cell (6, 6).
CoordStruct const At{6 * 256 + 10, 6 * 256 + 20, 0};

bool Same(CoordStruct const & a, int x, int y, int z)
{
	return a.X == x && a.Y == y && a.Z == z;
}

void Test_Success(World & world)
{
	Site site(world);
	Mover unit;
	site.Unit(unit);
	Stand(world, unit, 6, 6);
	// The cell asked and all but one of its neighbours taken: the unit has
	// (5, 6) left.
	int const taken[8][2] = {{6, 6}, {5, 5}, {6, 5}, {7, 5}, {7, 6}, {5, 7}, {6, 7}, {7, 7}};
	for (auto const & cell : taken) {
		world.At(cell[0], cell[1]).OccupationFlags = 0x20;
	}
	CoordStruct coord = At;
	Check("force: placed", site.Foot.FootClass::ForceCreate(coord, 0x40));
	Check("force: the foot unlimboed where asked, facing east", site.Foot.Unlimbos == 1
		&& Same(site.Foot.LastUnlimboCoords, At.X, At.Y, At.Z) && site.Foot.LastUnlimboFacing == DirType::East);
	Check("force: the unit taken off", unit.Limbos == 1 && world.At(6, 6).FirstObject == nullptr);
	Check("force: the unit on the free cell's centre, facing north", unit.Unlimbos == 1
		&& Same(unit.LastUnlimboCoords, 5 * 256 + 128, 6 * 256 + 128, 0) && unit.LastUnlimboFacing == DirType::North);
	Check("force: nothing removed", site.Foot.UnInits == 0 && unit.UnInits == 0);
	Check("force: the foot first, then the unit", unlimboed.size() == 2 && unlimboed[0] == &site.Foot
		&& unlimboed[1] == &unit);
}

void Test_Empty(World & world)
{
	Site site(world);
	Mover beside;
	site.Unit(beside);
	Stand(world, beside, 7, 6); // another cell: untouched
	CoordStruct coord = At;
	Check("empty: placed", site.Foot.FootClass::ForceCreate(coord, 0));
	Check("empty: only the foot", site.Foot.Unlimbos == 1 && beside.Limbos == 0 && beside.Unlimbos == 0);
}

void Test_Order(World & world)
{
	Site site(world);
	Mover first;
	Mover second;
	site.Unit(first);
	site.Unit(second);
	Stand(world, first, 6, 6);
	Stand(world, second, 6, 6); // now first on the cell: taken off first
	CoordStruct coord = At;
	Check("order: placed", site.Foot.FootClass::ForceCreate(coord, 0));
	Check("order: both taken off", first.Limbos == 1 && second.Limbos == 1);
	Check("order: the last taken off is put down first", unlimboed.size() == 3 && unlimboed[1] == &first
		&& unlimboed[2] == &second);
}

void Test_Blocked(World & world)
{
	// A building under the unit: the unit taken off goes back where it
	// stood; the foot is not put down.
	{
		Site site(world);
		BuildingTypeClass otherType;
		otherType.Strength = 100;
		FakeBuilding wall;
		wall.Type = &otherType;
		world.At(6, 6).FirstObject = &wall;
		Mover unit;
		site.Unit(unit);
		Stand(world, unit, 6, 6); // first, the building after it
		CoordStruct const stood = unit.Location;
		CoordStruct coord = At;
		Check("blocked: refused", !site.Foot.FootClass::ForceCreate(coord, 0));
		Check("blocked: the foot not placed", site.Foot.Unlimbos == 0 && site.Foot.UnInits == 0);
		Check("blocked: the unit back where it stood", unit.Limbos == 1 && unit.Unlimbos == 1
			&& Same(unit.LastUnlimboCoords, stood.X, stood.Y, stood.Z) && unit.LastUnlimboFacing == DirType::North);
		Check("blocked: the building left alone", wall.Limbos == 0);
		world.At(6, 6).FirstObject = nullptr;
	}
	// Something that is no techno (the flag is what is asked).
	{
		Site site(world);
		Mover thing;
		site.Unit(thing);
		thing.AbstractFlags = static_cast<unsigned char>(AbstractFlag::Object);
		Stand(world, thing, 6, 6);
		Mover unit;
		site.Unit(unit);
		Stand(world, unit, 6, 6);
		CoordStruct coord = At;
		Check("no techno: refused", !site.Foot.FootClass::ForceCreate(coord, 0));
		Check("no techno: the unit back, the thing untouched", unit.Unlimbos == 1 && thing.Limbos == 0
			&& thing.Unlimbos == 0 && site.Foot.Unlimbos == 0);
		world.At(6, 6).FirstObject = nullptr;
	}
	// The foot cannot be put down: it is removed, the units go back; one
	// that cannot go back is removed too.
	{
		Site site(world);
		Mover unit;
		site.Unit(unit);
		Stand(world, unit, 6, 6);
		Mover stuck;
		site.Unit(stuck);
		Stand(world, stuck, 6, 6);
		stuck.UnlimboResult = false;
		site.Foot.UnlimboResult = false;
		CoordStruct coord = At;
		Check("unplaceable: refused", !site.Foot.FootClass::ForceCreate(coord, 0));
		Check("unplaceable: the foot removed", site.Foot.Unlimbos == 1 && site.Foot.UnInits == 1);
		Check("unplaceable: the unit back where it stood", unit.Unlimbos == 1 && unit.UnInits == 0
			&& Same(unit.LastUnlimboCoords, 6 * 256 + 100, 6 * 256 + 60, 0));
		Check("unplaceable: one that cannot go back removed", stuck.Unlimbos == 1 && stuck.UnInits == 1);
		Check("unplaceable: put back the last first", unlimboed.size() == 3 && unlimboed[1] == &unit
			&& unlimboed[2] == &stuck);
	}
	// Placed, but a moved unit fits nowhere: removed.
	{
		Site site(world);
		Mover stuck;
		site.Unit(stuck);
		Stand(world, stuck, 6, 6);
		stuck.UnlimboResult = false;
		CoordStruct coord = At;
		Check("no room: placed", site.Foot.FootClass::ForceCreate(coord, 0));
		Check("no room: the unit removed", stuck.Unlimbos == 1 && stuck.UnInits == 1);
	}
}

// AircraftClass slot 193: the eight neighbours of the aircraft's cell,
// south first (S, SW, SE, W, E, NW, NE, N), each written to the answer;
// the first legal one that is the object's cell or clear to move to (speed
// type 0) ends the search.
void Test_Beside(World & world)
{
	world.Reset();
	ClearOccupation(world);
	float & cost = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0];
	float const saved = cost;
	cost = 1.0f;
	AircraftTypeClass type;
	FakeAircraft plane;
	plane.Type = &type;
	plane.Location = CoordStruct{6 * 256 + 128, 6 * 256 + 128, 300};
	CellStruct cell{-5, -5};
	// The object asked about: one far away (the executable asks a null one
	// for its coordinates; FIX AircraftNeighbourNoObject takes null).
	FakeUnit far;
	far.Location = CoordStruct{30 * 256 + 128, 30 * 256 + 128, 0};
	ObjectClass * const none = Fixes::Enabled ? nullptr : &far;

	CheckIs("beside: answers 0", plane.AircraftClass::vt_entry_304(none, &cell), 0);
	Check("beside: the cell south first", cell == CellStruct{6, 7});

	// South, south-west and south-east taken: west.
	world.At(6, 7).OccupationFlags = 0x20;
	world.At(5, 7).OccupationFlags = 0x40;
	world.At(7, 7).OccupationFlags = 0x01;
	plane.AircraftClass::vt_entry_304(none, &cell);
	Check("beside: then west", cell == CellStruct{5, 6});

	// The object's own cell is taken even when occupied.
	FakeUnit object;
	object.Location = CoordStruct{7 * 256 + 1, 7 * 256 + 255, 0};
	plane.AircraftClass::vt_entry_304(&object, &cell);
	Check("beside: the object's own cell", cell == CellStruct{7, 7});

	// Everything taken: the last one tried (north) is left.
	int const around[8][2] = {{6, 7}, {5, 7}, {7, 7}, {5, 6}, {7, 6}, {5, 5}, {7, 5}, {6, 5}};
	for (auto const & at : around) {
		world.At(at[0], at[1]).OccupationFlags = 0x20;
	}
	plane.AircraftClass::vt_entry_304(none, &cell);
	Check("beside: none clear, the last tried", cell == CellStruct{6, 5});

	// Illegal cells are passed over: beside (2, 3) the west (1, 3) is not
	// legal (x + y not above 4); with the south three taken, the east.
	ClearOccupation(world);
	plane.Location = CoordStruct{2 * 256 + 128, 3 * 256 + 128, 300};
	world.At(2, 4).OccupationFlags = 0x20;
	world.At(1, 4).OccupationFlags = 0x20;
	world.At(3, 4).OccupationFlags = 0x20;
	plane.AircraftClass::vt_entry_304(none, &cell);
	Check("beside: the illegal cells skipped", cell == CellStruct{3, 3});

	cost = saved;
	ClearOccupation(world);
	plane.Type = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	Test_Success(world);
	Test_Empty(world);
	Test_Order(world);
	Test_Blocked(world);
	Test_Beside(world);
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
