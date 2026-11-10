#include "beacon/beaconmanagerclass.h"

#include "beacon/beaconclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"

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

// gamemd 0x431060 BeaconManagerClass::DeselectAll() (?)
void BeaconManagerClass::DeselectAll()
{
	if (AllocatedCount != 0) {
		for (int house = 0; house < 8; ++house) {
			for (int slot = 0; slot < 3; ++slot) {
				if (Beacons[house][slot] != nullptr) {
					Beacons[house][slot]->Bitfield &= 0xFD;
				}
			}
		}
	}
}

// gamemd 0x431090 BeaconManagerClass::BeaconAt(int, int, int) const (?)
BeaconClass * BeaconManagerClass::BeaconAt(int x, int y, int z) const
{
	if (AllocatedCount != 0) {
		for (int house = 0; house < 8; ++house) {
			for (int slot = 0; slot < 3; ++slot) {
				BeaconClass const * const beacon = Beacons[house][slot];
				if (beacon != nullptr) {
					double const dy = static_cast<double>(y - beacon->Coord.Y);
					double const dz = static_cast<double>(z - beacon->Coord.Z);
					double const dx = static_cast<double>(x - beacon->Coord.X);
					double const sum = FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(dy, dy), FPU::Chop_Multiply(dz, dz)), FPU::Chop_Multiply(dx, dx));
					if (FPU::Ftol(Math::sqrt(sum)) < 0x80) {
						return Beacons[house][slot];
					}
				}
			}
		}
	}
	return nullptr;
}

// gamemd 0x431170 BeaconManagerClass::SelectedBeacon(int) const (?)
BeaconClass * BeaconManagerClass::SelectedBeacon(int houseIndex) const
{
	if (AllocatedCount != 0) {
		for (int house = 0; house < 8; ++house) {
			for (int slot = 0; slot < 3; ++slot) {
				BeaconClass * const beacon = Beacons[house][slot];
				if (beacon != nullptr && (beacon->Bitfield & 2) != 0) {
					if (houseIndex == -1 || houseIndex == beacon->HouseID) {
						return beacon;
					}
				}
			}
		}
	}
	return nullptr;
}
