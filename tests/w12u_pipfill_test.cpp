// How many of a techno's pips are filled (wave 12b, upper range).
// VERIFIES 0x708C30
//
// Expected values by hand from the disassembly: pips * (amount / full) +
// 0.5, each step rounded toward zero (the game's x87 mode), then
// truncated; one pip at least while anything is held. The tiberium case
// 30 of 100 with 5 pips is where the rounding shows: 5 * 0.3 comes out
// just under 1.5 when chopped (1 pip), exactly 1.5 under round-to-nearest
// (2 pips).
#include "w10a_world.h"

#include "capture/capturemanagerclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

void TestPips()
{
	UnitTypeClass type;
	FakeUnit unit;
	unit.Type = &type;

	// Ammo: the type's Ammo pips.
	type.PipScale = 1;
	type.Ammo = 6;
	unit.Ammo = 3;
	CheckIs("ammo 3 of 6", unit.GetPipFillLevel(), 3);
	unit.Ammo = 5;
	CheckIs("ammo 5 of 6: 5.5 truncated", unit.GetPipFillLevel(), 5);
	unit.Ammo = 1;
	CheckIs("ammo 1 of 6", unit.GetPipFillLevel(), 1);
	unit.Ammo = 0;
	CheckIs("ammo 0", unit.GetPipFillLevel(), 0);
	unit.Ammo = 6;
	CheckIs("ammo full", unit.GetPipFillLevel(), 6);
	// No pips and nothing to fill: an infinity times 0 is a NaN, which
	// _ftol makes 0; then one pip, as something is held.
	type.Ammo = 0;
	unit.Ammo = 2;
	CheckIs("ammo of a type with none: one pip", unit.GetPipFillLevel(), 1);
	unit.Ammo = 0;
	CheckIs("ammo 0 of 0: none", unit.GetPipFillLevel(), 0);

	// Tiberium: against Storage, on 5 pips (a vehicle type).
	type.PipScale = 2;
	type.Storage = 100;
	unit.Tiberium.AddAmount(30.0f, 0);
	CheckIs("tiberium 30 of 100: chopped to 1", unit.GetPipFillLevel(), 1);
	unit.Tiberium.AddAmount(20.0f, 1);
	CheckIs("tiberium 50 of 100: 3", unit.GetPipFillLevel(), 3);
	StorageClass little;
	little.AddAmount(5.0f, 0);
	unit.Tiberium = little;
	CheckIs("tiberium 5 of 100: 0.75 truncated, at least one", unit.GetPipFillLevel(), 1);
	unit.Tiberium = StorageClass{};
	CheckIs("no tiberium", unit.GetPipFillLevel(), 0);

	// Passengers: the type's Passengers pips.
	type.PipScale = 3;
	type.Passengers = 4;
	unit.Passengers.NumPassengers = 1;
	CheckIs("passengers 1 of 4", unit.GetPipFillLevel(), 1);
	unit.Passengers.NumPassengers = 3;
	CheckIs("passengers 3 of 4", unit.GetPipFillLevel(), 3);
	unit.Passengers.NumPassengers = 0;

	// Mind control: the primary weapon's Damage pips; none without a
	// capture manager.
	type.PipScale = 5;
	WeaponTypeClass weapon;
	weapon.Damage = 3;
	type.Weapon[0].WeaponType = &weapon;
	CheckIs("mind control without a manager", unit.GetPipFillLevel(), 0);
	CaptureManagerClass manager;
	manager.ControlNodes.AddItem(nullptr);
	manager.ControlNodes.AddItem(nullptr);
	unit.CaptureManager = &manager;
	CheckIs("mind control 2 of 3", unit.GetPipFillLevel(), 2);
	manager.ControlNodes.Clear();
	CheckIs("mind control none", unit.GetPipFillLevel(), 0);
	unit.CaptureManager = nullptr;
	type.Weapon[0].WeaponType = nullptr;

	// Power and none: 0.
	type.PipScale = 4;
	unit.Ammo = 3;
	CheckIs("power: 0", unit.GetPipFillLevel(), 0);
	type.PipScale = 0;
	CheckIs("none: 0", unit.GetPipFillLevel(), 0);
	unit.Type = nullptr;
}

} // namespace

int main()
{
	static World world;
	TestPips();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
