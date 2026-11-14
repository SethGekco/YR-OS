// VERIFIES 0x524C70
// VERIFIES 0x524D40
// VERIFIES 0x524D50
// VERIFIES 0x5247D0
// VERIFIES 0x524760
// VERIFIES 0x5247B0
// VERIFIES 0x5247C0
// VERIFIES 0x5247A0
// Expected values by hand from the disassembly: InfantryTypeClass's small
// vtable slots on the wave 10a world (flat cells, a level 104 leptons
// high: a cell of level 2 has its ground at 208).
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "game/initialvalues.h"
#include "infantrytype/infantrytypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

World * world = nullptr;

void TestType()
{
	world->Reset();
	InfantryTypeClass * const type = new InfantryTypeClass();

	ClassID id{};
	Check("class id", type->GetClassID(&id) == 0 && id.Data1 == 0xAE8B33D8u && id.Data2 == 0x061C && id.Data3 == 0x11D2
		&& id.Data4[0] == 0xAC && id.Data4[1] == 0xA4 && id.Data4[2] == 0x00 && id.Data4[3] == 0x60
		&& id.Data4[4] == 0x08 && id.Data4[5] == 0x05 && id.Data4[6] == 0x5B && id.Data4[7] == 0xB5);
	Check("class id: no buffer is E_POINTER", type->GetClassID(nullptr) == static_cast<long>(0x80004003u));
	Check("kind and size", type->WhatAmI() == AbstractType::InfantryType && type->Size() == 0xED0);

	// Standing at a position: raised to the ground.
	world->At(5, 5).Level = 2;
	CoordStruct source{5 * 256 + 128, 5 * 256 + 128, 0};
	CoordStruct got{0, 0, 0};
	Check("stand: returns the buffer", type->vt_entry_6C(&got, &source) == &got);
	Check("stand: below the ground: raised to it", got.X == source.X && got.Y == source.Y && got.Z == 208);
	source.Z = 300;
	type->vt_entry_6C(&got, &source);
	Check("stand: above the ground: unchanged", got.Z == 300);
	source.Z = 208;
	type->vt_entry_6C(&got, &source);
	Check("stand: on the ground: unchanged", got.Z == 208);
	world->At(5, 5).Level = 0;

	CoordStruct extent{0, 0, 0};
	Check("extent: returns the buffer", type->Dimension2(&extent) == &extent);
	Check("extent: 0x55 square, two of the infantry code's levels", extent.X == 0x55 && extent.Y == 0x55
		&& extent.Z == InitialValues::g_a8f2cc * 2);

	Check("waypoints: TechnoTypeClass's (true)", type->CanUseWaypoint() && type->TechnoTypeClass::CanUseWaypoint());
	static WeaponTypeClass gun;
	type->Weapon[0].WeaponType = &gun;
	type->PreventAttackMove = false;
	Check("attack move: TechnoTypeClass's (a weapon)", type->CanAttackMove() && type->TechnoTypeClass::CanAttackMove());
	type->PreventAttackMove = true;
	Check("attack move: TechnoTypeClass's (prevented)", !type->CanAttackMove());
	type->Weapon[0].WeaponType = nullptr;

	type->Strength = 100;
	type->Cost = 500;
	Check("repair step: costs nothing", type->GetRepairStepCost() == 0);
	delete type;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	TestType();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
