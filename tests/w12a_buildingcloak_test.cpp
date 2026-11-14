// Whether a building must stay uncloaked (wave 12a).
// VERIFIES 0x4578C0 (BuildingClass::ShouldNotBeCloaked, slot 169)
//
// Expected values by hand from the disassembly. TechnoClass's own test
// (0x6FBC90) and the cell lookups (0x5657A0, 0x47C3D0, 0x47EC40) are
// converted and separately verified; the scan reads them as the game does.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "unittype/unittypeclass.h"

using namespace W10a;

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	static HouseClass house;
	static HouseClass enemy;
	house.ArrayIndex = 1;
	enemy.ArrayIndex = 2;
	static BuildingTypeClass type; // the default foundation: one cell
	static UnitTypeClass sensing;
	sensing.Sensors = true;
	static UnitTypeClass blind;
	static InfantryTypeClass scout;
	scout.Sensors = true;

	FakeBuilding building;
	building.Type = &type;
	building.Owner = &house;
	building.InLimbo = false;
	building.Location = CoordStruct{5 * 256, 5 * 256, 0};
	Check("the test building stands on one cell", type.GetFoundationWidth() == 1 && type.GetFoundationHeight(false) == 1);

	// Not cloakable and under no cloak generator: TechnoClass's answer.
	building.Cloakable = false;
	Check("TechnoClass's answer first", building.BuildingClass::ShouldNotBeCloaked());
	building.Cloakable = true;
	Check("cloakable, nobody around: may be cloaked", !building.BuildingClass::ShouldNotBeCloaked());

	{
		FakeUnit watcher;
		watcher.Type = &sensing;
		watcher.Owner = &enemy;
		// The ring's far corner: (6, 6), one past the one-cell foundation.
		watcher.Location = CoordStruct{6 * 256 + 128, 6 * 256 + 128, 0};
		world.At(6, 6).FirstObject = &watcher;
		Check("a sensing enemy on the ring: must not be cloaked", building.BuildingClass::ShouldNotBeCloaked());
		watcher.Owner = &house;
		Check("a sensing unit of the same house: may be", !building.BuildingClass::ShouldNotBeCloaked());
		watcher.Owner = &enemy;
		watcher.Type = &blind;
		Check("an enemy without sensors: may be", !building.BuildingClass::ShouldNotBeCloaked());
		watcher.Type = &sensing;
		world.At(6, 6).FirstObject = nullptr;
		// The ring's near corner, (4, 4), one before the building's cell.
		watcher.Location = CoordStruct{4 * 256 + 128, 4 * 256 + 128, 0};
		world.At(4, 4).FirstObject = &watcher;
		Check("a sensing enemy one cell before: must not be", building.BuildingClass::ShouldNotBeCloaked());
		world.At(4, 4).FirstObject = nullptr;
		watcher.Location = CoordStruct{7 * 256 + 128, 5 * 256 + 128, 0};
		world.At(7, 5).FirstObject = &watcher;
		Check("two cells away is out of reach", !building.BuildingClass::ShouldNotBeCloaked());
		world.At(7, 5).FirstObject = nullptr;
	}
	{
		// On its own cell the building is the nearest techno: the cell's
		// infantry is looked at instead.
		FakeInfantry soldier;
		soldier.Type = &scout;
		soldier.Owner = &enemy;
		soldier.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
		world.At(5, 5).FirstObject = &building;
		building.NextObject = &soldier;
		bool const savedActive = Game::IsActive;
		Game::IsActive = true;
		Check("sensing infantry inside the foundation: must not be", building.BuildingClass::ShouldNotBeCloaked());
		soldier.Owner = &house;
		Check("its own infantry: may be", !building.BuildingClass::ShouldNotBeCloaked());
		Game::IsActive = savedActive;
		world.At(5, 5).FirstObject = nullptr;
		building.NextObject = nullptr;
	}

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
