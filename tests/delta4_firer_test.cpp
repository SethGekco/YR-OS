// Library Delta 4 (Phobos 0.4): an object that only leaves the map for a
// while (cloaking, boarding: a pointer expiry without `removed`) stays the
// firer of its projectiles (BulletClass::PointerExpired) and the carrier
// of its spawns (TechnoClass::PointerExpired's SpawnOwner); its deletion
// still clears them, and before Delta 4 both go at once (gamemd). The
// third case, a C4 or Ivan bomb's planter (AbstractClass::
// AnnounceExpiredPointer's call of BombListClass::PointerGotInvalid), asks
// the same Keeps_Firer and is checked by the code review.
#include "w12n_common.h"
#include "fakes.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "bullet/bulletclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <memory>

using namespace W12n;

namespace {

void Choose(Library::Id id)
{
	Library::Clear();
	Library::Select(id);
}

} // namespace

int main()
{
	World * const world = new World; // never freed, as the other tests on this world
	world->Reset();
	HouseTypeClass & country = *new HouseTypeClass; // kept
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	static UnitTypeClass gunType;
	FakeUnit gun;
	gun.Type = &gunType;
	gun.Owner = house.get();
	static AircraftTypeClass hornetType;
	FakeAircraft spawn;
	spawn.Type = &hornetType;
	spawn.Owner = house.get();

	// The answer itself.
	Choose(Library::Id::Delta3);
	Check("delta3: not kept", !Library::Delta4::Keeps_Firer(&gun, false));
	Choose(Library::Id::Delta4);
	Check("delta4: kept while it only leaves", Library::Delta4::Keeps_Firer(&gun, false));
	Check("delta4: not once it is removed", !Library::Delta4::Keeps_Firer(&gun, true));
	Check("delta4: nothing for no object", !Library::Delta4::Keeps_Firer(nullptr, false));

	// A projectile in flight.
	Choose(Library::Id::Delta3);
	BulletClass & before = *new BulletClass; // kept
	before.Owner = &gun;
	before.PointerExpired(&gun, false);
	Check("delta3: a projectile loses a firer that boards", before.Owner == nullptr);
	Choose(Library::Id::Delta4);
	BulletClass & shell = *new BulletClass; // kept
	shell.Owner = &gun;
	shell.PointerExpired(&gun, false);
	Check("delta4: a projectile keeps a firer that boards or cloaks", shell.Owner == &gun);
	shell.PointerExpired(&gun, true);
	Check("delta4: and loses it when it is removed", shell.Owner == nullptr);

	// A spawn's carrier.
	Choose(Library::Id::Delta3);
	spawn.SpawnOwner = &gun;
	spawn.TechnoClass::PointerExpired(&gun, false);
	Check("delta3: a spawn loses a carrier that boards", spawn.SpawnOwner == nullptr);
	Choose(Library::Id::Delta4);
	spawn.SpawnOwner = &gun;
	spawn.TechnoClass::PointerExpired(&gun, false);
	Check("delta4: a spawn keeps a carrier that boards or cloaks", spawn.SpawnOwner == &gun);
	spawn.TechnoClass::PointerExpired(&gun, true);
	Check("delta4: and loses it when it is removed", spawn.SpawnOwner == nullptr);

	Library::Clear();
	spawn.SpawnOwner = nullptr;
	world->Reset();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
