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
//
// [General] MindControl.IgnoreSize= (yes) and a controller's own: no, the
// controller's MaxControlNodes= is a room its victims fill by their
// MindControlSize= (1), as passengers fill a transport. A target is taken
// only when its size fits what is left (CaptureManagerClass::CanCapture);
// with Delta 2's MultiMindControl.ReleaseVictim= the first victims go
// until it fits (CaptureUnit). A size above the whole room is never
// taken. The number of victims still limits as in gamemd, and the
// Mastermind's overload still counts victims (modelled).

#include "library/delta6.h"

#include "capture/capturemanagerclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "techno/technoclass.h"
#include "library/delta2.h"
#include "types/technotypeclass.h"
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

bool ignoreSize = true; // [General] MindControl.IgnoreSize=
std::unordered_map<TechnoTypeClass const *, bool> ignoreSizes; // the controller's
std::unordered_map<TechnoTypeClass const *, int> controlSizes;  // MindControlSize=

bool Sizes_Count(CaptureManagerClass const * manager)
{
	if (!In_Series() || manager == nullptr || manager->Owner == nullptr || manager->InfiniteMindControl) {
		return false;
	}
	auto const found = ignoreSizes.find(manager->Owner->GetTechnoType());
	return !(found != ignoreSizes.end() ? found->second : ignoreSize);
}

int Control_Size(TechnoClass const * techno)
{
	auto const found = controlSizes.find(techno->GetTechnoType());
	return found != controlSizes.end() ? found->second : 1;
}

int Used(CaptureManagerClass const * manager)
{
	int used = 0;
	for (int i = 0; i < manager->ControlNodes.Count; ++i) {
		TechnoClass const * const unit = manager->ControlNodes.Items[i]->Unit;
		if (unit != nullptr) {
			used += Control_Size(unit);
		}
	}
	return used;
}

} // namespace

void Read_Control_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	generalDelay = ini->ReadInteger("General", "MindControl.ThreatDelay", generalDelay);
	ignoreSize = ini->ReadBool("General", "MindControl.IgnoreSize", ignoreSize);
}

void Read_Control_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini->Exists(type->ID, "MindControl.IgnoreSize")) {
		auto const found = ignoreSizes.find(type);
		ignoreSizes[type] = ini->ReadBool(type->ID, "MindControl.IgnoreSize",
			found != ignoreSizes.end() ? found->second : ignoreSize);
	}
	if (ini->Exists(type->ID, "MindControlSize")) {
		auto const found = controlSizes.find(type);
		controlSizes[type] = ini->ReadInteger(type->ID, "MindControlSize", found != controlSizes.end() ? found->second : 1);
	}
}

bool Control_Fits(CaptureManagerClass const * manager, TechnoClass const * target)
{
	if (target == nullptr || !Sizes_Count(manager)) {
		return true;
	}
	int const size = Control_Size(target);
	if (size > manager->MaxControlNodes) {
		return false;
	}
	// A controller of one frees its victim first; a releasing one frees
	// as many as it must (Make_Room).
	if (manager->MaxControlNodes == 1 || Delta2::Release_Victim(manager->Owner)) {
		return true;
	}
	return Used(manager) + size <= manager->MaxControlNodes;
}

void Make_Room(CaptureManagerClass * manager, TechnoClass const * target)
{
	if (target == nullptr || !Sizes_Count(manager) || manager->MaxControlNodes <= 1
		|| !Delta2::Release_Victim(manager->Owner)) {
		return;
	}
	int const size = Control_Size(target);
	while (manager->ControlNodes.Count > 0 && Used(manager) + size > manager->MaxControlNodes) {
		manager->FreeUnit(manager->ControlNodes.Items[0]->Unit);
	}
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
	ignoreSize = true;
	ignoreSizes.clear();
	controlSizes.clear();
}

} // namespace Delta6
} // namespace Library
