// VERIFIES 0x430980 (BeaconManagerClass::Reset) and VERIFIES 0x430F30
// (BeaconManagerClass::CanPlaceBeacon). Expected states worked out by hand
// from the pseudocode. Beacons are raw blocks here, as the original frees
// them raw.
#include "beacon/beaconmanagerclass.h"

#include <cstdio>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

BeaconClass * Block()
{
	return static_cast<BeaconClass *>(::operator new(16));
}

} // namespace

int main()
{
	BeaconManagerClass manager;
	Check("empty: a house may place", manager.CanPlaceBeacon(0) && manager.CanPlaceBeacon(7));
	manager.Beacons[2][0] = Block();
	manager.Beacons[2][1] = Block();
	manager.AllocatedCount = 2;
	Check("two of three slots: may place", manager.CanPlaceBeacon(2));
	manager.Beacons[2][2] = Block();
	manager.AllocatedCount = 3;
	Check("all three slots: may not", !manager.CanPlaceBeacon(2));
	Check("another house still may", manager.CanPlaceBeacon(3));

	manager.Reset();
	Check("reset frees and clears", manager.Beacons[2][0] == nullptr && manager.Beacons[2][1] == nullptr
		&& manager.Beacons[2][2] == nullptr && manager.AllocatedCount == 0);
	Check("after reset: may place", manager.CanPlaceBeacon(2));

	// Quirk: with nothing counted as allocated, Reset leaves pointers alone.
	BeaconClass * stray = Block();
	manager.Beacons[5][1] = stray;
	manager.Reset();
	Check("reset with a zero count does nothing", manager.Beacons[5][1] == stray);
	manager.AllocatedCount = 1;
	manager.Reset();
	Check("counted: freed", manager.Beacons[5][1] == nullptr && manager.AllocatedCount == 0);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
