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
//
// [AudioVisual] RemoveMindControl.Silent= (no),
// MindControl.Permanent.ReplaceSilent= (no) and a warhead's
// RemoveMindControl.Silent=: yes, a warhead's RemoveMindControl= (the
// first) or its MindControl.Permanent= taking a unit from its controller
// (the second) frees it without the MindClearedSound (Free_Controlled
// around CaptureManagerClass::FreeUnit, which asks Mind_Clear_Hushed).
//
// [AudioVisual] LeptonMindControlOffset= and MindControlRingOffset=: the
// default of every TechnoType that gives none of its own in any INI
// (gamemd's constructor: 70 and 140 leptons). Asked where gamemd reads
// them (Lepton_Offset: the controller's link drawn to the raised unit;
// Ring_Offset: the ring over a captured or dominated non-building).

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

bool removeSilent = false;  // [AudioVisual] RemoveMindControl.Silent=
bool replaceSilent = false; // [AudioVisual] MindControl.Permanent.ReplaceSilent=
std::unordered_map<WarheadTypeClass const *, bool> silents; // a warhead's RemoveMindControl.Silent=
bool hushed = false; // a silent FreeUnit under way

int leptonOffset = -1; // [AudioVisual] LeptonMindControlOffset= (-1 not given)
int ringOffset = -1;   // [AudioVisual] MindControlRingOffset=
std::unordered_map<TechnoTypeClass const *, unsigned> ownOffsets; // bit 0 lepton, 1 ring given by the type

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
	removeSilent = ini->ReadBool("AudioVisual", "RemoveMindControl.Silent", removeSilent);
	if (ini->Exists("AudioVisual", "LeptonMindControlOffset")) {
		leptonOffset = ini->ReadInteger("AudioVisual", "LeptonMindControlOffset", leptonOffset < 0 ? 70 : leptonOffset);
	}
	if (ini->Exists("AudioVisual", "MindControlRingOffset")) {
		ringOffset = ini->ReadInteger("AudioVisual", "MindControlRingOffset", ringOffset < 0 ? 140 : ringOffset);
	}
	replaceSilent = ini->ReadBool("AudioVisual", "MindControl.Permanent.ReplaceSilent", replaceSilent);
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
	unsigned const own = (ini->Exists(type->ID, "LeptonMindControlOffset") ? 1u : 0u)
		| (ini->Exists(type->ID, "MindControlRingOffset") ? 2u : 0u);
	if (own != 0) {
		ownOffsets[type] |= own;
	}
}

int Lepton_Offset(TechnoTypeClass const * type, int offset)
{
	if (!In_Series() || leptonOffset < 0) {
		return offset;
	}
	auto const found = ownOffsets.find(type);
	return found != ownOffsets.end() && (found->second & 1u) != 0 ? offset : leptonOffset;
}

int Ring_Offset(TechnoTypeClass const * type, int offset)
{
	if (!In_Series() || ringOffset < 0) {
		return offset;
	}
	auto const found = ownOffsets.find(type);
	return found != ownOffsets.end() && (found->second & 2u) != 0 ? offset : ringOffset;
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
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	if (ini->Exists(warhead->ID, "RemoveMindControl.Silent")) {
		auto const given = silents.find(warhead);
		silents[warhead] = ini->ReadBool(warhead->ID, "RemoveMindControl.Silent",
			given != silents.end() && given->second);
	}
	if (!ini->Exists(warhead->ID, "MindControl.ThreatDelay")) {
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

bool Clear_Silent(WarheadTypeClass const * warhead, bool permanent)
{
	if (!In_Series()) {
		return false;
	}
	auto const given = warhead != nullptr ? silents.find(warhead) : silents.end();
	return given != silents.end() ? given->second : permanent ? replaceSilent : removeSilent;
}

void Free_Controlled(TechnoClass * techno, WarheadTypeClass const * warhead, bool permanent)
{
	CaptureManagerClass * const manager = techno->MindControlledBy->CaptureManager;
	hushed = Clear_Silent(warhead, permanent);
	manager->FreeUnit(techno);
	hushed = false;
}

bool Mind_Clear_Hushed()
{
	return hushed;
}

void Reset_Control()
{
	generalDelay = 0;
	removeSilent = false;
	replaceSilent = false;
	silents.clear();
	hushed = false;
	leptonOffset = -1;
	ringOffset = -1;
	ownOffsets.clear();
	warheadDelays.clear();
	taken.clear();
	ignoreSize = true;
	ignoreSizes.clear();
	controlSizes.clear();
}

} // namespace Delta6
} // namespace Library
