// VERIFIES 0x6FBC90 (TechnoClass::ShouldNotBeCloaked)
// Expected values worked out by hand from the disassembly: false for an
// object that can cloak and is not held by EMP, paralysis or a warp; false
// too for a veteran or elite with the CLOAK ability of its rank, and on a
// cell under its owner's cloak generator; true otherwise. (Paralysis is
// FootClass's slot 224; the techno here answers TechnoClass's false.)
#include "w10a_world.h"

#include "house/houseclass.h"
#include "unittype/unittypeclass.h"

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

void TestCloak()
{
	world.Reset();
	static UnitTypeClass type;
	static HouseClass owner;
	owner.ArrayIndex = 3;
	FakeTechno techno;
	techno.TypePtr = &type;
	techno.Owner = &owner;
	techno.Location = CoordStruct{6 * 256 + 255, 5 * 256 + 1, 0};
	CellClass & cell = world.At(6, 5);
	cell.CloakedByHouses = 0;
	int const cloak = 6;

	Check("cloak: neither cloakable nor helped: should not be cloaked", techno.ShouldNotBeCloaked());

	techno.Cloakable = true;
	Check("cloak: cloakable and free: may be", !techno.ShouldNotBeCloaked());
	techno.EMPLockRemaining = 5;
	Check("cloak: cloakable under EMP: should not be", techno.ShouldNotBeCloaked());
	techno.EMPLockRemaining = 0;
	techno.BeingWarpedOut = true;
	Check("cloak: cloakable while warped out: should not be", techno.ShouldNotBeCloaked());
	techno.BeingWarpedOut = false;
	techno.WarpingOut = true;
	Check("cloak: cloakable while warping in: should not be", techno.ShouldNotBeCloaked());
	techno.WarpingOut = false;
	techno.Cloakable = false;

	// The rank's CLOAK ability.
	techno.Veterancy.SetVeteran(true);
	type.EliteAbilities.Flags[cloak] = true;
	Check("cloak: a veteran with only the elite ability: should not be", techno.ShouldNotBeCloaked());
	type.VeteranAbilities.Flags[cloak] = true;
	Check("cloak: a veteran with the veteran ability: may be", !techno.ShouldNotBeCloaked());
	type.VeteranAbilities.Flags[cloak] = false;
	techno.Veterancy.SetElite(true);
	Check("cloak: an elite with the elite ability: may be", !techno.ShouldNotBeCloaked());
	type.EliteAbilities.Flags[cloak] = false;
	type.VeteranAbilities.Flags[cloak] = true;
	Check("cloak: an elite with the veteran ability: may be", !techno.ShouldNotBeCloaked());
	type.VeteranAbilities.Flags[cloak] = false;
	Check("cloak: an elite without either: should not be", techno.ShouldNotBeCloaked());
	techno.Veterancy.SetElite(false);
	techno.Veterancy.SetVeteran(false);
	type.EliteAbilities.Flags[cloak] = true;
	Check("cloak: a rookie gets no ability", techno.ShouldNotBeCloaked());
	type.EliteAbilities.Flags[cloak] = false;

	// The owner's cloak generator over the cell (only its own bit counts).
	cell.CloakedByHouses = 1u << 2;
	Check("cloak: another house's generator does not help", techno.ShouldNotBeCloaked());
	cell.CloakedByHouses = 1u << 3;
	Check("cloak: under the owner's generator: may be", !techno.ShouldNotBeCloaked());
	world.At(7, 5).CloakedByHouses = 0;
	techno.Location = CoordStruct{7 * 256, 5 * 256, 0};
	Check("cloak: the cell under the coordinates", techno.ShouldNotBeCloaked());
	cell.CloakedByHouses = 0;
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;

	TestCloak();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
