// Library Delta 6 (Phobos 0.5): the earliest beacon makes way; delta6.h.
//
// [General] AutoRemoveEarliestBeacon= (no): yes, a house whose three
// beacon slots are full that places another (BeaconManagerClass::
// PlaceBeacon from this computer's placement, without a slot) loses its
// earliest-placed beacon first, and the new one takes that slot; the
// beacon cursor is offered while the slots are full (CanPlaceBeacon).
//
// Modelled: the order is the order PlaceBeacon placed them in (a beacon
// placed before the key was read counts as earliest). The removal goes
// through DeleteBeacon by slot, which tells no one; the other computers get
// the new beacon with the slot number and replace their copy of the old
// one there, as gamemd's PlaceBeacon with a slot does.
//
// Before Delta 6 the key is not read and gamemd's rules hold.

#include "library/delta6.h"

#include "beacon/beaconclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

bool autoRemove = false; // [General] AutoRemoveEarliestBeacon=
unsigned next = 1;       // the next placement's number
std::unordered_map<BeaconClass const *, unsigned> placed; // a beacon's placement number

} // namespace

void Read_Beacon_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	autoRemove = ini->ReadBool("General", "AutoRemoveEarliestBeacon", autoRemove);
}

bool Auto_Remove_Beacon()
{
	return autoRemove && In_Series();
}

void Beacon_Placed(BeaconClass const * beacon)
{
	if (beacon != nullptr && Auto_Remove_Beacon()) {
		placed[beacon] = next++;
	}
}

int Earliest_Beacon(BeaconClass * const * row, int slots)
{
	int earliest = -1;
	unsigned order = 0;
	for (int slot = 0; slot < slots; ++slot) {
		if (row[slot] == nullptr) {
			continue;
		}
		auto const found = placed.find(row[slot]);
		unsigned const at = found != placed.end() ? found->second : 0;
		if (earliest < 0 || at < order) {
			earliest = slot;
			order = at;
		}
	}
	return earliest;
}

void Reset_Beacons()
{
	autoRemove = false;
	next = 1;
	placed.clear();
}

} // namespace Delta6
} // namespace Library
