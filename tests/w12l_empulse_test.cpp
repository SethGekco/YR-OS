// VERIFIES 0x4C52B0
// VERIFIES 0x4C5370
// VERIFIES 0x4C5AC0
// VERIFIES 0x4C53E0 (EMPulseClass::~EMPulseClass, the plain destructor: the same body)
// VERIFIES 0x4C59F0
// VERIFIES 0x4C5AB0
// VERIFIES 0x4C5AA0
// VERIFIES 0x4C59A0
// VERIFIES 0x4C5470
// VERIFIES 0x4C54A0
// VERIFIES 0x4C54E0
// VERIFIES 0x4C58C0
// VERIFIES 0x4C5A30
// VERIFIES 0x4C5A80
// Expected values by hand from the pseudocode and the disassembly: the
// electromagnetic pulse's own functions. The pulse acts on the wave 10a
// ground (16 x 16 cells): a building standing there (its centre cell under
// the pulse, Game::IsActive so the cell answers its building), a vehicle
// (a real unit with a motor that records the stop) and two aircraft
// (recorders for the crash, slot 247) lent to AircraftClass::Array. The
// sparkles are a real animation (AnimClass's constructor, separately
// verified); its owner is read back. Load and Save go through
// AbstractClass's parts with a byte stream: the pulse's fields at their
// offsets come back.
#include "w12n_common.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "empulse/empulseclass.h"
#include "house/houseclass.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"

#include <cstdio>

using namespace W12n;

namespace {

World * world = nullptr;

struct StopMotor : Motor
{
	void OPENYR_SYSTEM_CALL Stop_Moving() override { ++Stops; }
	int Stops = 0;
};

bool Listed(EMPulseClass const * pulse)
{
	for (int i = 0; i < EMPulseClass::Array.Count; ++i) {
		if (EMPulseClass::Array.Items[i] == pulse) {
			return true;
		}
	}
	return false;
}

void TestBasics()
{
	world->Reset();
	Unsorted::CurrentFrame = 300;
	EMPulseClass * const pulse = new EMPulseClass(CellStruct{4, 6}, 2, 50, nullptr);
	Check("make: listed", Listed(pulse));
	Check("make: the fields", pulse->BaseCoords.X == 4 && pulse->BaseCoords.Y == 6 && pulse->Spread == 2
		&& pulse->CreationTime == 300 && pulse->Duration == 50);
	Check("make: an id", pulse->UniqueID != -1 || ScenarioClass::Instance == nullptr);
	CheckIs("kind", static_cast<int>(pulse->WhatAmI()), 0x37);
	CheckIs("size", pulse->Size(), 0x34);
	ClassID id{};
	Check("class id", pulse->GetClassID(&id) == 0 && id.Data1 == 0xB825CB22u && id.Data2 == 0x200E && id.Data3 == 0x11D2
		&& id.Data4[0] == 0x9F && id.Data4[1] == 0xA9 && id.Data4[2] == 0x00 && id.Data4[3] == 0x60
		&& id.Data4[4] == 0x08 && id.Data4[5] == 0x9A && id.Data4[6] == 0xD4 && id.Data4[7] == 0x58);
	Check("class id: null", pulse->GetClassID(nullptr) == static_cast<long>(0x80004003u));

	// The checksum: AbstractClass's part, then X, Y as shorts and the three
	// words.
	CRCEngine got;
	pulse->ComputeCRC(got);
	CRCEngine expected;
	pulse->AbstractClass::ComputeCRC(expected);
	expected(static_cast<short>(4));
	expected(static_cast<short>(6));
	expected(2);
	expected(300);
	expected(50);
	CheckIs("checksum", got(), expected());

	// Saved and loaded into a blank pulse: the fields come back; the
	// blank one starts at the zero cell, unlisted.
	ByteStream stream;
	Check("save", pulse->Save(&stream, 1) == 0);
	EMPulseClass * const blank = new EMPulseClass();
	Check("blank: zero cell, nothing, unlisted", blank->BaseCoords.X == 0 && blank->BaseCoords.Y == 0
		&& blank->Spread == 0 && blank->CreationTime == 0 && blank->Duration == 0 && !Listed(blank));
	stream.Position = 0;
	Check("load", blank->Load(&stream) == 0);
	Check("load: the fields", blank->BaseCoords.X == 4 && blank->BaseCoords.Y == 6 && blank->Spread == 2
		&& blank->CreationTime == 300 && blank->Duration == 50);
	ClearSwizzles();
	delete blank;

	// Gone: out of Array; during a game the circle's EMPPresent flags go
	// (within two cells of (4, 6): (4, 4) and (6, 6) yes, (6, 7) no).
	Game::IsActive = true;
	unsigned const flag = static_cast<unsigned>(CellFlag::EMPPresent);
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world->At(x, y).Flags = flag | 1u;
		}
	}
	delete pulse;
	Game::IsActive = false;
	Check("delete: unlisted", !Listed(pulse));
	Check("delete: the centre and the circle cleared", world->At(4, 6).Flags == 1u && world->At(4, 4).Flags == 1u
		&& world->At(6, 6).Flags == 1u && world->At(2, 6).Flags == 1u);
	Check("delete: outside the circle kept", world->At(6, 7).Flags == (flag | 1u) && world->At(4, 9).Flags == (flag | 1u)
		&& world->At(7, 6).Flags == (flag | 1u));
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world->At(x, y).Flags = 0;
		}
	}
	// Outside a game the flags stay.
	EMPulseClass * const quiet = new EMPulseClass(CellStruct{4, 6}, 1, 50, nullptr);
	world->At(4, 6).Flags = flag;
	delete quiet;
	Check("delete outside a game: flags kept", world->At(4, 6).Flags == flag);
	world->At(4, 6).Flags = 0;
}

void TestUpdateAll()
{
	world->Reset();
	int const before = EMPulseClass::Array.Count;
	Unsorted::CurrentFrame = 100;
	EMPulseClass * const brief = new EMPulseClass(CellStruct{3, 3}, 0, 10, nullptr);
	EMPulseClass * const lasting = new EMPulseClass(CellStruct{3, 3}, 0, 30, nullptr);
	Unsorted::CurrentFrame = 109;
	EMPulseClass::UpdateAll();
	Check("update: none expired yet", Listed(brief) && Listed(lasting));
	Unsorted::CurrentFrame = 110;
	EMPulseClass::UpdateAll();
	Check("update: the one at its end goes", !Listed(brief) && Listed(lasting)
		&& EMPulseClass::Array.Count == before + 1);
	EMPulseClass::DeleteAll();
	Check("delete all", EMPulseClass::Array.Count == 0);
	Unsorted::CurrentFrame = 100;
}

void TestPulse()
{
	world->Reset();
	Unsorted::CurrentFrame = 500;
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	AnimTypeClass sparkleType;
	sparkleType.End = 10;
	sparkleType.Rate = 1;
	world->Rules.EMPulseSparkles = &sparkleType;

	HouseClass * const house = new HouseClass();
	BuildingTypeClass * const radarType = new BuildingTypeClass();
	radarType->Strength = 100;
	radarType->Radar = true;
	FakeBuilding * const radar = new FakeBuilding();
	radar->Type = radarType;
	radar->Owner = house;
	Place(*radar, Centre(5, 5));
	radar->StuffEnabled = true;
	world->At(5, 5).FirstObject = radar;

	UnitTypeClass * const carType = new UnitTypeClass();
	carType->Strength = 100;
	Vehicle * const car = new Vehicle();
	StopMotor * const motor = new StopMotor();
	car->Type = carType;
	car->Owner = house;
	car->Locomotor = motor;
	motor->Link_To_Object(car);
	motor->Moving = true;
	motor->LocomotionClass::Powered = true;
	Place(*car, Centre(6, 5));
	world->At(6, 5).FirstObject = car;

	FakeAircraft * const near = new FakeAircraft();
	FakeAircraft * const far = new FakeAircraft();
	FakeAircraft * const flying = new FakeAircraft();
	Place(*near, Centre(5, 6));
	Place(*far, Centre(5, 8));
	Place(*flying, Centre(4, 5, 2000));
	LentLocomotor lent(*near, *far, *flying); // no type: missiles that ask their locomotors whether in the air
	int const aircraftCount = AircraftClass::Array.Count;
	AircraftClass::Array.AddItem(near);
	AircraftClass::Array.AddItem(far);
	AircraftClass::Array.AddItem(flying);

	FakeTechno generator(AbstractType::Building);
	Game::IsActive = true;
	EMPulseClass * const pulse = new EMPulseClass(CellStruct{5, 5}, 2, 40, &generator);
	Game::IsActive = false;

	Check("pulse: the near aircraft on the ground crashes, the generator its killer", near->Crashes == 1
		&& near->LastCrashKiller == &generator);
	Check("pulse: the far one and the flying one do not", far->Crashes == 0 && flying->Crashes == 0);
	Check("pulse: the radar is disabled and locked", !radar->StuffEnabled && radar->EMPLockRemaining == 40u);
	Check("pulse: its owner rechecks the radar", house->RecheckRadar);
	// (Motor's own Powered only scripts Is_Powered; the base's field is
	// the one Power_Off clears.)
	Check("pulse: the vehicle's motor off and stopped", !motor->LocomotionClass::Powered && motor->Stops == 1);
	Check("pulse: the vehicle locked", car->EMPLockRemaining == 40u);
	AnimClass * const sparkles = AnimClass::Array.Count == anims + 1 ? AnimClass::Array.Items[anims] : nullptr;
	Check("pulse: one sparkle animation on the vehicle", sparkles != nullptr && sparkles->Type == &sparkleType
		&& sparkles->OwnerObject == car);

	// Its time up (made with no duration left): nothing happens.
	house->RecheckRadar = false;
	radar->StuffEnabled = true;
	radar->EMPLockRemaining = 0;
	Game::IsActive = true;
	EMPulseClass * const spent = new EMPulseClass(CellStruct{5, 5}, 2, 0, &generator);
	Game::IsActive = false;
	Check("spent pulse: nothing", radar->StuffEnabled && radar->EMPLockRemaining == 0 && near->Crashes == 1
		&& AnimClass::Array.Count == anims + 1);

	if constexpr (Fixes::Enabled) {
		// Fixed (EMPulseDeleteAllNullSpin): a null entry is dropped (the
		// executable goes round forever on it).
		EMPulseClass::Array.AddItem(nullptr);
		EMPulseClass::Array.AddItem(nullptr);
	}
	EMPulseClass::DeleteAll();
	Check("deleted all", EMPulseClass::Array.Count == 0);
	(void)pulse;
	(void)spent;
	AircraftClass::Array.Count = aircraftCount;
	world->At(5, 5).FirstObject = nullptr;
	world->At(6, 5).FirstObject = nullptr;
	DropAnims(anims, destroyed);
	world->Rules.EMPulseSparkles = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	TestBasics();
	TestUpdateAll();
	TestPulse();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
