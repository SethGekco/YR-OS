// Library Delta 6 (Phobos 0.5): a unit just taken by mind control is
// left alone a while; delta6.h.
//
// [General] MindControl.ThreatDelay= (0 frames) and a warhead's own: for
// that many frames after a warhead's mind control takes a unit, the
// houses of its former owner's side (the former owner and its allies) do
// not pick it as a target of their own (TechnoClass::CanAutoTargetObject);
// an order to attack it still does. Not after a permanent capture (the
// unit held by no controller: Ares' MindControl.Permanent=, 1.08 SE's
// IsPermaControlled). The capture is noted in Delta 2's Capture (the
// bullet's mind control).

#include "library/delta6.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "techno/technoclass.h"
#include "types/warheadtypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

int generalDelay = 0; // [General] MindControl.ThreatDelay=
std::unordered_map<WarheadTypeClass const *, int> warheadDelays;

struct Taken
{
	int Until = 0;               // the frame the delay ends
	HouseClass const * Former = nullptr;
};

std::unordered_map<TechnoClass const *, Taken> taken;

} // namespace

void Read_Control_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	generalDelay = ini->ReadInteger("General", "MindControl.ThreatDelay", generalDelay);
}

void Read_Control_Warhead(WarheadTypeClass * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr || !ini->Exists(warhead->ID, "MindControl.ThreatDelay")) {
		return;
	}
	auto const found = warheadDelays.find(warhead);
	warheadDelays[warhead] = ini->ReadInteger(warhead->ID, "MindControl.ThreatDelay",
		found != warheadDelays.end() ? found->second : generalDelay);
}

void Note_Captured(TechnoClass * techno, WarheadTypeClass const * warhead, HouseClass const * former)
{
	if (!In_Series() || techno == nullptr || former == nullptr || techno->MindControlledBy == nullptr) {
		return;
	}
	auto const found = warheadDelays.find(warhead);
	int const delay = found != warheadDelays.end() ? found->second : generalDelay;
	if (delay <= 0) {
		taken.erase(techno);
		return;
	}
	taken[techno] = Taken{Unsorted::CurrentFrame + delay, former};
}

bool Threat_Delayed(TechnoClass const * seeker, TechnoClass const * target)
{
	if (taken.empty() || !In_Series() || seeker == nullptr || target == nullptr || seeker->Owner == nullptr) {
		return false;
	}
	auto const found = taken.find(target);
	if (found == taken.end()) {
		return false;
	}
	if (Unsorted::CurrentFrame >= found->second.Until) {
		taken.erase(found);
		return false;
	}
	HouseClass const * const former = found->second.Former;
	return seeker->Owner == former || seeker->Owner->IsAlliedWith(former);
}

void Reset_Control()
{
	generalDelay = 0;
	warheadDelays.clear();
	taken.clear();
}

} // namespace Delta6
} // namespace Library
