// BuildingClass: a building forced onto the map (wave 11b, lower range).
// VERIFIES 0x458A80 (BuildingClass::ForceCreate)
//
// Expected values by hand from the disassembly. The building's own
// Unlimbo (slot 54) is the recorder of tests/fakes.h, so it occupies no
// cells; the tests mark the footprint occupied themselves where the free
// cell the moved objects look for matters.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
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

CellStruct Footprint[5] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}, {0x7FFF, 0x7FFF}};

struct Site
{
	explicit Site(World & world) : World_(world)
	{
		world.Reset();
		for (int y = 0; y < World::Side; ++y) {
			for (int x = 0; x < World::Side; ++x) {
				world.At(x, y).OccupationFlags = 0;
			}
		}
		Type.Strength = 100;
		Type.FoundationData = Footprint;
		Building.Type = &Type;
		Building.Owner = &House;
		Building.Health = 100;
		UnitType.SpeedType = 2; // the world lets speed type 2 walk on clear ground
		unlimboed.clear();
	}
	~Site()
	{
		World_.Reset();
		for (int y = 0; y < World::Side; ++y) {
			for (int x = 0; x < World::Side; ++x) {
				World_.At(x, y).OccupationFlags = 0;
			}
		}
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
	BuildingTypeClass Type;
	UnitTypeClass UnitType;
	FakeBuilding Building;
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
	static BuildingTypeClass rubble;
	CellClass & overlaid = world.At(7, 6);
	overlaid.OverlayTypeIndex = 5;
	overlaid.OverlayData = 3;
	overlaid.Rubble = &rubble;
	CellClass & other = world.At(9, 9); // off the footprint: kept
	other.OverlayTypeIndex = 5;
	other.OverlayData = 3;
	Mover unit;
	site.Unit(unit);
	Stand(world, unit, 6, 7);
	// The building's cells and all but one neighbour of (6, 7) taken: the
	// unit has (5, 7) left.
	int const taken[8][2] = {{6, 6}, {7, 6}, {6, 7}, {7, 7}, {5, 6}, {5, 8}, {6, 8}, {7, 8}};
	for (auto const & cell : taken) {
		world.At(cell[0], cell[1]).OccupationFlags = 0x20;
	}
	CoordStruct coord = At;
	Check("force: placed", site.Building.BuildingClass::ForceCreate(coord, 0x40));
	Check("force: the building unlimboed where asked, facing east", site.Building.Unlimbos == 1
		&& Same(site.Building.LastUnlimboCoords, At.X, At.Y, At.Z) && site.Building.LastUnlimboFacing == DirType::East);
	Check("force: the overlay under it goes, with its data and rubble", overlaid.OverlayTypeIndex == -1
		&& overlaid.OverlayData == 0 && overlaid.Rubble == nullptr);
	Check("force: an overlay elsewhere stays", other.OverlayTypeIndex == 5 && other.OverlayData == 3);
	Check("force: the unit taken off", unit.Limbos == 1 && world.At(6, 7).FirstObject == nullptr);
	Check("force: the unit on the free cell's centre, facing north", unit.Unlimbos == 1
		&& Same(unit.LastUnlimboCoords, 5 * 256 + 128, 7 * 256 + 128, 0) && unit.LastUnlimboFacing == DirType::North);
	Check("force: nothing removed", site.Building.UnInits == 0 && unit.UnInits == 0);
	other.OverlayTypeIndex = -1;
	other.OverlayData = 0;
}

void Test_Order(World & world)
{
	Site site(world);
	Mover first;
	Mover second;
	site.Unit(first);
	site.Unit(second);
	Stand(world, first, 7, 7);
	Stand(world, second, 7, 7); // now first on the cell: taken off first
	CoordStruct coord = At;
	Check("order: placed", site.Building.BuildingClass::ForceCreate(coord, 0));
	Check("order: both taken off", first.Limbos == 1 && second.Limbos == 1);
	Check("order: the last taken off is put down first", unlimboed.size() == 2 && unlimboed[0] == &first
		&& unlimboed[1] == &second);
}

void Test_Blocked(World & world)
{
	// A building in the way: the unit taken off goes back where it stood,
	// the overlay removed before stays removed.
	{
		Site site(world);
		CellClass & overlaid = world.At(6, 6);
		overlaid.OverlayTypeIndex = 5;
		Mover unit;
		site.Unit(unit);
		Stand(world, unit, 6, 7);
		CoordStruct const stood = unit.Location;
		BuildingTypeClass otherType;
		otherType.Strength = 100;
		FakeBuilding wall;
		wall.Type = &otherType;
		world.At(7, 7).FirstObject = &wall;
		CoordStruct coord = At;
		Check("blocked: refused", !site.Building.BuildingClass::ForceCreate(coord, 0));
		Check("blocked: the building not placed", site.Building.Unlimbos == 0 && site.Building.UnInits == 0);
		Check("blocked: the unit back where it stood", unit.Limbos == 1 && unit.Unlimbos == 1
			&& Same(unit.LastUnlimboCoords, stood.X, stood.Y, stood.Z) && unit.LastUnlimboFacing == DirType::North);
		Check("blocked: the other building left alone", wall.Limbos == 0);
		CheckIs("blocked: the overlay stays removed", overlaid.OverlayTypeIndex, -1);
		world.At(7, 7).FirstObject = nullptr;
	}
	// Something that is no techno (the flag is what is asked).
	{
		Site site(world);
		Mover unit;
		site.Unit(unit);
		Stand(world, unit, 6, 6);
		Mover thing;
		site.Unit(thing);
		thing.AbstractFlags = static_cast<unsigned char>(AbstractFlag::Object);
		Stand(world, thing, 7, 6);
		CoordStruct coord = At;
		Check("no techno: refused", !site.Building.BuildingClass::ForceCreate(coord, 0));
		Check("no techno: the unit back, the thing untouched", unit.Unlimbos == 1 && thing.Limbos == 0
			&& thing.Unlimbos == 0 && site.Building.Unlimbos == 0);
	}
	// The building cannot be put down: it is removed, the unit goes back;
	// one that cannot go back is removed too.
	{
		Site site(world);
		Mover unit;
		site.Unit(unit);
		Stand(world, unit, 6, 6);
		Mover stuck;
		site.Unit(stuck);
		Stand(world, stuck, 7, 6);
		stuck.UnlimboResult = false;
		site.Building.UnlimboResult = false;
		CoordStruct coord = At;
		Check("unplaceable: refused", !site.Building.BuildingClass::ForceCreate(coord, 0));
		Check("unplaceable: the building removed", site.Building.Unlimbos == 1 && site.Building.UnInits == 1);
		Check("unplaceable: the unit back where it stood", unit.Unlimbos == 1 && unit.UnInits == 0
			&& Same(unit.LastUnlimboCoords, 6 * 256 + 100, 6 * 256 + 60, 0));
		Check("unplaceable: one that cannot go back removed", stuck.Unlimbos == 1 && stuck.UnInits == 1);
		Check("unplaceable: put back the last first", unlimboed.size() == 2 && unlimboed[0] == &stuck
			&& unlimboed[1] == &unit);
	}
	// Placed, but a moved unit fits nowhere: removed.
	{
		Site site(world);
		Mover stuck;
		site.Unit(stuck);
		Stand(world, stuck, 6, 6);
		stuck.UnlimboResult = false;
		CoordStruct coord = At;
		Check("no room: placed", site.Building.BuildingClass::ForceCreate(coord, 0));
		Check("no room: the unit removed", stuck.Unlimbos == 1 && stuck.UnInits == 1);
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	Test_Success(world);
	Test_Order(world);
	Test_Blocked(world);
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
