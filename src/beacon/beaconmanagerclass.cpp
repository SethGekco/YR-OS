#include "beacon/beaconmanagerclass.h"

#include "beacon/beaconclass.h"
#include "map/mapclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/pending.h"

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

// gamemd 0x430F70 BeaconManagerClass::SelectBeaconAt(int, int, int) (?)
bool BeaconManagerClass::SelectBeaconAt(int x, int y, int z)
{
	if (AllocatedCount != 0) { // +0x60
		for (int house = 0; house < 8; ++house) {
			for (int slot = 0; slot < 3; ++slot) {
				BeaconClass * const beacon = Beacons[house][slot];
				if (beacon != nullptr) {
					// The x87 sums x, then z, then y squared.
					double const dy = static_cast<double>(y - beacon->Coord.Y);
					double const dz = static_cast<double>(z - beacon->Coord.Z);
					double const dx = static_cast<double>(x - beacon->Coord.X);
					double const sum = FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(dx, dx), FPU::Chop_Multiply(dz, dz)),
						FPU::Chop_Multiply(dy, dy));
					if (FPU::Ftol(Math::sqrt(sum)) < 0x80) { // 0x4CAC40, 0x7C5F00
						// The slot is read again (house * 3 + slot): the
						// same beacon, so its null test cannot fail.
						MapClass::UnselectAll(); // 0x48DC90
						beacon->Bitfield |= 2; // +0x0C
						return true;
					}
				}
			}
		}
	}
	return false;
}

// pending 0x430BA0 BeaconManagerClass::PlaceBeacon(int, CoordStruct, int)
void BeaconManagerClass::PlaceBeacon(int houseIndex, CoordStruct coords, int houseBeaconId)
{
	Pending::Call<void>(0x430BA0, this, houseIndex, coords, houseBeaconId);
}
