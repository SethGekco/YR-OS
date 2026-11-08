#include "beacon/beaconmanagerclass.h"

#include <new>

BeaconManagerClass BeaconManagerClass::Instance;

// gamemd 0x430910 BeaconManagerClass::BeaconManagerClass()
BeaconManagerClass::BeaconManagerClass()
{
	for (int house = 0; house < 8; ++house) {
		for (int slot = 0; slot < 3; ++slot) {
			Beacons[house][slot] = nullptr;
		}
	}
	AllocatedCount = 0;
	RadarBeaconAnimPeriod = 0;
}

// gamemd 0x430930 BeaconManagerClass::~BeaconManagerClass()
BeaconManagerClass::~BeaconManagerClass()
{
	// The body is Reset's, inlined.
	Reset();
}

// gamemd 0x430980 BeaconManagerClass::Reset()
void BeaconManagerClass::Reset()
{
	if (AllocatedCount != 0) {
		for (int house = 0; house < 8; ++house) {
			for (int slot = 0; slot < 3; ++slot) {
				if (Beacons[house][slot] != nullptr) {
					::operator delete(static_cast<void *>(Beacons[house][slot]));
					Beacons[house][slot] = nullptr;
				}
			}
		}
		AllocatedCount = 0;
	}
}

// gamemd 0x430F30 BeaconManagerClass::CanPlaceBeacon(int)
bool BeaconManagerClass::CanPlaceBeacon(int houseIndex) const
{
	for (int slot = 0; slot < 3; ++slot) {
		if (Beacons[houseIndex][slot] == nullptr) {
			return true;
		}
	}
	return false;
}
