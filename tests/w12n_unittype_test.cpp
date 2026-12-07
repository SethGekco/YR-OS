// VERIFIES 0x7470D0
// VERIFIES 0x747370
// VERIFIES 0x7480D0
// VERIFIES 0x747F30
// VERIFIES 0x747EB0
// VERIFIES 0x7474B0
// Expected values by hand from the pseudocode and the disassembly: the
// vehicle type's INI constructor (0x7470D0) and its defaults, the search by
// name (0x747370) and find-or-make (0x7480D0), the class id (0x747F30), the
// position on the ground (0x747EB0, against MapClass::GetZPos, converted)
// and SpawnAtMapCoords (0x7474B0), whose vehicle (UnitClass is concrete
// since wave 21a) is made and listed but not put down outside a game (the
// false path). The types stay allocated
// (their destructor, 0x748190, is not converted) and the list is shortened
// again.
#include "w10a_world.h"
#include "w24l_standinlocomotor.h"

#include "cell/cellclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>

using namespace W10a;

namespace {

void TestConstructor()
{
	int const before = UnitTypeClass::Array.Count;
	UnitTypeClass * const type = new UnitTypeClass("W12NMTNK");
	Check("ctor: listed at the end", UnitTypeClass::Array.Count == before + 1 && UnitTypeClass::Array.Items[before] == type);
	CheckIs("ctor: its index", type->ArrayIndex, before);
	Check("ctor: the ID", std::strcmp(type->ID, "W12NMTNK") == 0);
	CheckIs("ctor: no movement restriction", static_cast<int>(type->MovementRestrictedTo), -1);
	Check("ctor: smoke at the centre", type->HalfDamageSmokeLocation.X == 0 && type->HalfDamageSmokeLocation.Y == 0
		&& type->HalfDamageSmokeLocation.Z == 0);
	Check("ctor: flags off", !type->Passive && !type->CrateGoodie && !type->Harvester && !type->Weeder && !type->unknown_E10
		&& !type->HasTurret && !type->DeployToFire && !type->IsSimpleDeployer && !type->UseTurretShadow
		&& !type->TooBigToFitUnderBridge && !type->CanBeach && !type->SmallVisceroid && !type->LargeVisceroid
		&& !type->CarriesCrate && !type->NonVehicle);
	Check("ctor: a tilter", type->IsTilter);
	CheckIs("ctor: standing frames", type->StandingFrames, 0);
	CheckIs("ctor: death frames", type->DeathFrames, 0);
	CheckIs("ctor: death frame rate", type->DeathFrameRate, 1);
	Check("ctor: start frames unset", type->StartStandFrame == -1 && type->StartWalkFrame == -1
		&& type->StartFiringFrame == -1 && type->StartDeathFrame == -1 && type->MaxDeathCounter == -1);
	CheckIs("ctor: facings", type->Facings, 8);
	Check("ctor: sync frames unset", type->FiringSyncFrame[0] == -1 && type->FiringSyncFrame[1] == -1);
	Check("ctor: burst delays unset", type->BurstDelay[0] == -1 && type->BurstDelay[1] == -1 && type->BurstDelay[2] == -1
		&& type->BurstDelay[3] == -1);
	Check("ctor: no alternate image", type->AltImage == nullptr && type->AltImageFile[0] == '\0');
	CheckIs("ctor: walk frames", type->WalkFrames, 12);
	CheckIs("ctor: firing frames", type->FiringFrames, 0);
	CheckIs("ctor: rate of turn", type->RotCount, 0x20);
	Check("ctor: psionics", !type->ImmuneToPsionics && !type->ImmuneToPsionicWeapons && !type->ImmuneToPoison);
	Check("ctor: parasiteable, bunkerable", type->Parasiteable && type->Bunkerable);
	Check("ctor: not organic, not an aircraft", !type->Organic && !type->ConsideredAircraft);
	UnitTypeClass::Array.Count = before;
}

void TestFind()
{
	int const before = UnitTypeClass::Array.Count;
	UnitTypeClass * const tank = new UnitTypeClass("W12NHTNK");
	UnitTypeClass * const harv = new UnitTypeClass("W12NHARV");
	CheckIs("find index: by ID", UnitTypeClass::FindIndex("W12NHARV"), before + 1);
	CheckIs("find index: any case", UnitTypeClass::FindIndex("w12nhtnk"), before);
	CheckIs("find index: missing", UnitTypeClass::FindIndex("W12NNONE"), -1);
	CheckIs("find index: null", UnitTypeClass::FindIndex(nullptr), -1);

	Check("find or make: found, any case", UnitTypeClass::FindOrAllocate("w12nharv") == harv);
	Check("find or make: <none>", UnitTypeClass::FindOrAllocate("<None>") == nullptr);
	Check("find or make: none", UnitTypeClass::FindOrAllocate("NONE") == nullptr);
	Check("find or make: nothing added for those", UnitTypeClass::Array.Count == before + 2);
	UnitTypeClass * const made = UnitTypeClass::FindOrAllocate("W12NNEW");
	Check("find or make: a new type", made != nullptr && made != tank && made != harv
		&& std::strcmp(made->ID, "W12NNEW") == 0);
	Check("find or make: listed", UnitTypeClass::Array.Count == before + 3 && UnitTypeClass::Array.Items[before + 2] == made);
	UnitTypeClass::Array.Count = before;
}

void TestClassID()
{
	UnitTypeClass type;
	ClassID id{};
	CheckIs("class id: S_OK", type.GetClassID(&id), 0);
	unsigned char bytes[16];
	std::memcpy(bytes, &id, 16);
	// {DCBD42EA-0546-11D2-ACA4-006008055BB5} as the executable's four
	// dwords DCBD42EA, 11D20546, 6000A4AC, B55B0508.
	unsigned char const expected[16] = {0xEA, 0x42, 0xBD, 0xDC, 0x46, 0x05, 0xD2, 0x11,
		0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5};
	Check("class id: the bytes", std::memcmp(bytes, expected, 16) == 0);
	CheckIs("class id: E_POINTER", type.GetClassID(nullptr), static_cast<long>(0x80004003u));
}

void TestGroundPosition(World & world)
{
	UnitTypeClass type;
	world.At(5, 5).Level = 2;
	CoordStruct const below{5 * 256 + 128, 5 * 256 + 128, -50};
	int const ground = MapClass::Instance.GetZPos(below);
	CoordStruct result{1, 2, 3};
	CoordStruct * const answer = type.vt_entry_6C(&result, const_cast<CoordStruct *>(&below));
	Check("ground: the buffer", answer == &result);
	Check("ground: raised to the ground", result.X == below.X && result.Y == below.Y && result.Z == ground && ground > 0);
	CoordStruct const above{5 * 256 + 128, 5 * 256 + 128, ground + 300};
	type.vt_entry_6C(&result, const_cast<CoordStruct *>(&above));
	CheckIs("ground: above it kept", result.Z, ground + 300);
	world.At(5, 5).Level = 0;
}

void TestSpawn()
{
	static UnitTypeClass type; // outlives the vehicle made below
	// The game registers its locomotor classes at start-up; the vehicle's
	// constructor makes the type's and raises a COM error without one, as
	// the executable does (FIX UnitNewNoLocomotor).
	Platform_RegisterComClass(type.Locomotor, MakeStandInLocomotor);
	CellStruct cell{5, 5};
	int const units = UnitClass::Array.Count;
	// The vehicle is made (UnitClass is concrete since wave 21a) and
	// listed; outside a game (Game::IsActive false) ObjectClass::Unlimbo
	// refuses to put it down: false. It stays allocated, as in the
	// executable.
	Check("spawn: not put down outside a game", !type.SpawnAtMapCoords(&cell, nullptr));
	CheckIs("spawn: made and listed", UnitClass::Array.Count, units + 1);
	Check("spawn: the vehicle is of the type, in limbo", UnitClass::Array.Items[units]->Type == &type
		&& UnitClass::Array.Items[units]->InLimbo);
}

} // namespace

int main()
{
	World * const world = new World;
	TestConstructor();
	TestFind();
	TestClassID();
	TestGroundPosition(*world);
	TestSpawn();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
