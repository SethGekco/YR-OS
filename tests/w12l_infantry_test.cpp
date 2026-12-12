// VERIFIES 0x517A50
// VERIFIES 0x517D90
// VERIFIES 0x523350
// Expected values by hand from the disassembly: a soldier made and
// destroyed (InfantryClass's constructor, destructor and deleting
// destructor) on the wave 10a world. The locomotor class is a test class
// registered with the platform's COM table (a FakeLocomotion that counts
// the movement-animation stop, slot 43). HouseClass::CanBuild, AddTracking
// and RemoveTracking are real (separately verified): a type with a
// BuildLimit of 1 counts the soldier being destroyed, so its owner cannot
// build another one for now and rechecks the tech tree; with a limit of 2
// it can.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "platform/com.h"
#include "session/sessionclass.h"
#include "target/targetindex.h"

#include <cstdio>

using namespace W10a;

namespace {

World * world = nullptr;

struct Legs : FakeLocomotion
{
	void OPENYR_SYSTEM_CALL Stop_Movement_Animation() override { ++Stops; }
	int Stops = 0;
};

ClassID const LegsClass{0x51A50D90u, 0x1234, 0x5678, {9, 8, 7, 6, 5, 4, 3, 2}};
int legsMade = 0;
Legs * lastLegs = nullptr;

long MakeLegs(ClassID const & interfaceId, void ** out)
{
	Legs * const legs = new Legs;
	++legsMade;
	lastLegs = legs;
	long const result = legs->QueryInterface(interfaceId, out);
	if (static_cast<int>(result) < 0) {
		delete legs;
		lastLegs = nullptr;
	}
	return result;
}

bool Indexed(int id)
{
	for (int i = 0; i < TargetIndex.IndexCount; ++i) {
		if (TargetIndex.IndexTable[i].ID == id) {
			return true;
		}
	}
	return false;
}

bool Listed(InfantryClass const * soldier)
{
	for (int i = 0; i < InfantryClass::Array.Count; ++i) {
		if (InfantryClass::Array.Items[i] == soldier) {
			return true;
		}
	}
	return false;
}

void TestInfantry()
{
	world->Reset();
	bool const savedActive = Game::IsActive;
	int const savedMode = SessionClass::Instance.GameMode;
	Game::IsActive = false;
	Unsorted::CurrentFrame = 700;
	Platform_ClearComClasses();
	Platform_RegisterComClass(LegsClass, MakeLegs);

	static HouseTypeClass country;
	static HouseClass house;
	house.Type = &country;
	house.ArrayIndex = 0;
	house.IsHumanPlayer = true;
	house.TechLevel = 10;

	static InfantryTypeClass rifle;
	rifle.ArrayIndex = 0;
	rifle.Locomotor = LegsClass;
	rifle.Strength = 125;
	rifle.InitialAmmo = -1;
	rifle.Ammo = 3;
	rifle.Cloakable = true;
	rifle.TechLevel = 1;
	rifle.RequiredHouses = 0xFFFFFFFFu;
	rifle.ForbiddenHouses = 0;
	rifle.BuildLimit = 1;

	int const soldiers = InfantryClass::Array.Count;
	int const indexed = TargetIndex.IndexCount;

	// Made.
	legsMade = 0;
	FakeInfantry * const soldier = new FakeInfantry(&rifle, &house);
	Check("make: its own fields", soldier->Type == &rifle && soldier->SequenceAnim == Sequence::Nothing
		&& soldier->unknown_Timer_6C8.StartTime == 700 && soldier->unknown_Timer_6C8.TimeLeft == 0
		&& soldier->PanicDurationLeft == 0 && !soldier->PermanentBerzerk && !soldier->Technician
		&& !soldier->unknown_bool_6DA && !soldier->Crawling && !soldier->unknown_bool_6DC && !soldier->unknown_bool_6DD
		&& soldier->unknown_6E0 == 0 && !soldier->unknown_bool_6E4 && soldier->unknown_int_6E8 == 2);
	Check("make: the owner", soldier->Owner == &house);
	Check("make: listed last", InfantryClass::Array.Count == soldiers + 1 && InfantryClass::Array.Items[soldiers] == soldier);
	Check("make: indexed by its id", TargetIndex.IndexCount == indexed + 1 && Indexed(soldier->UniqueID));
	Check("make: Init ran (strength, ammunition, cloak)", soldier->Health == 125 && soldier->EstimatedHealth == 125
		&& soldier->Ammo == 3 && soldier->Cloakable);
	Check("make: the owner counts it", house.OwnedInfantryTypes.GetItemCount(0) == 1);
	Check("make: a locomotor of the type's class, linked, one reference", legsMade == 1 && soldier->Locomotor != nullptr
		&& LocomotionClass::Of(soldier->Locomotor)->LinkedTo == soldier && LocomotionClass::Of(soldier->Locomotor)->RefCount == 1);
	Check("make: the body turns at 127", soldier->PrimaryFacing.ROT.Raw == 0x7F00);

	// Without a type: no locomotor, nothing from Init (Health stays the
	// 255 ObjectClass's constructor gives).
	legsMade = 0;
	FakeInfantry * const bare = new FakeInfantry(nullptr, nullptr);
	Check("bare: no locomotor, the default strength", bare->Locomotor == nullptr && legsMade == 0 && bare->Health == 255
		&& bare->PrimaryFacing.ROT.Raw == 0x7F00 && Listed(bare));
	int const bareId = bare->UniqueID;
	// Outside a game: out of the lists, nothing else (deleting destructor).
	InfantryClass * const asInfantry = bare;
	delete asInfantry;
	Check("delete outside a game: unlisted, out of the index", !Listed(bare) && !Indexed(bareId));

	// During a game, at its BuildLimit (1, itself counted): the owner
	// rechecks the tech tree; it stops counting the soldier; the
	// locomotor's movement animation stops.
	Legs * const legs = lastLegs;
	legs->AddRef(); // kept for the check after the soldier goes
	int const id = soldier->UniqueID;
	house.RecheckTechTree = false;
	Game::IsActive = true;
	delete soldier;
	Game::IsActive = false;
	Check("delete in a game: the owner rechecks its tech tree", house.RecheckTechTree);
	Check("delete in a game: the owner no longer counts it", house.OwnedInfantryTypes.GetItemCount(0) == 0);
	Check("delete in a game: the movement animation stopped", legs->Stops == 1);
	Check("delete in a game: unlisted, out of the index", !Listed(soldier) && !Indexed(id)
		&& InfantryClass::Array.Count == soldiers && TargetIndex.IndexCount == indexed);
	legs->Release();

	// With a limit of 2 the owner can build another: no recheck.
	rifle.BuildLimit = 2;
	FakeInfantry * const second = new FakeInfantry(&rifle, &house);
	house.RecheckTechTree = false;
	Game::IsActive = true;
	delete second;
	Game::IsActive = false;
	Check("delete in a game, below the limit: no recheck", !house.RecheckTechTree);

	Platform_ClearComClasses();
	SessionClass::Instance.GameMode = savedMode;
	Game::IsActive = savedActive;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	TestInfantry();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
