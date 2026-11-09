// VERIFIES 0x4C2BD0 (EBolt::SetOwner) and VERIFIES 0x4C1E50 (ClearOwner).
// Expected states worked out by hand from the pseudocode.
#include "fakes.h"
#include "ebolt/ebolt.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	EBolt bolt;
	FakeUnit tank;
	tank.IsAlive = true;
	tank.InLimbo = false;    // ObjectClass() starts every object in limbo, as the executable does
	Check("fresh", bolt.Owner == nullptr && bolt.WeaponSlot == 0 && bolt.Lifetime == 0x10000);

	bolt.SetOwner(nullptr, 3);
	Check("null: ignored", bolt.Owner == nullptr && bolt.WeaponSlot == 0);
	FakeUnit dead;
	bolt.SetOwner(&dead, 3);
	Check("a dead vehicle: ignored", bolt.Owner == nullptr);
	FakeUnit stored;
	stored.IsAlive = true;
	stored.InLimbo = true;
	bolt.SetOwner(&stored, 3);
	Check("a vehicle off the map: ignored", bolt.Owner == nullptr);
	bolt.SetOwner(&tank, 2);
	Check("a live vehicle on the map: taken", bolt.Owner == &tank && bolt.WeaponSlot == 2);

	tank.ElectricBolt = &bolt;
	bolt.ClearOwner();
	Check("ClearOwner clears both sides", bolt.Owner == nullptr && tank.ElectricBolt == nullptr && bolt.WeaponSlot == 2);
	bolt.ClearOwner();
	Check("ClearOwner twice", bolt.Owner == nullptr);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
