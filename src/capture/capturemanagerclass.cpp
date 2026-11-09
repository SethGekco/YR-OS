#include "capture/capturemanagerclass.h"

#include "runtime/crc.h"

DynamicVectorClass<CaptureManagerClass *> CaptureManagerClass::Array;

// gamemd 0x4717D0 CaptureManagerClass::CaptureManagerClass(TechnoClass*, int, bool)
CaptureManagerClass::CaptureManagerClass(TechnoClass * owner, int maxNodes, bool infinite)
	: AbstractClass()
	, ControlNodes()
	, MaxControlNodes(maxNodes)
	, InfiniteMindControl(infinite)
	, OverloadDeathSoundPlayed(false)
	, OverloadPipState(0)
	, Owner(owner)
	, OverloadDamageDelay(0x1E)
{
	// The vector's constructor is inlined (no items, increment 10), then
	// DynamicVectorClass::AddItem.
	Array.AddItem(this);
}

// gamemd 0x4722A0 CaptureManagerClass::CannotControlAnyMore() const
bool CaptureManagerClass::CannotControlAnyMore() const
{
	if (InfiniteMindControl) {
		return false;
	}
	return MaxControlNodes <= ControlNodes.Count;
}

// gamemd 0x4722C0 CaptureManagerClass::IsControllingSomething() const
bool CaptureManagerClass::IsControllingSomething() const
{
	return ControlNodes.Count > 0;
}

// gamemd 0x4722D0 CaptureManagerClass::GetControlledCount()
int CaptureManagerClass::GetControlledCount() const
{
	return ControlNodes.Count;
}

// gamemd 0x4722F0 CaptureManagerClass::GetOriginalOwner(TechnoClass *) const
HouseClass * CaptureManagerClass::GetOriginalOwner(TechnoClass const * unit) const
{
	// Searched from the last node to the first.
	for (int i = ControlNodes.Count - 1; i >= 0; --i) {
		if (ControlNodes.Items[i]->Unit == unit) {
			return ControlNodes.Items[i]->OriginalOwner;
		}
	}
	return nullptr;
}

// gamemd 0x4726C0 CaptureManagerClass::IsOverloading(bool*)
bool CaptureManagerClass::IsOverloading(bool * pipState) const
{
	if (InfiniteMindControl && MaxControlNodes < ControlNodes.Count) {
		*pipState = OverloadPipState > 0;
		return true;
	}
	return false;
}

#include "game/globals.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

// gamemd 0x471C90 CaptureManagerClass::CanCapture(TechnoClass*)
bool CaptureManagerClass::CanCapture(TechnoClass * target) const
{
	if (target == nullptr) {
		return false;
	}
	// Not one's own, not psionic-immune, not a vehicle in a bunker, not
	// already controlled (by an object or a house), not iron-curtained.
	if (target->GetOwningHouse() == Owner->GetOwningHouse()) {
		return false;
	}
	if (target->GetTechnoType()->ImmuneToPsionics) {
		return false;
	}
	if (target->BunkerLinkedItem != nullptr && target->WhatAmI() == AbstractType::Unit) {
		return false;
	}
	if (target->IsMindControlled()) {
		return false;
	}
	if (target->MindControlledByHouse != nullptr) {
		return false;
	}
	if (target->IsIronCurtained()) {
		return false;
	}
	// Room for one more: infinite control, a free node, or (quirk) a
	// controller whose maximum is exactly one, which may always capture.
	if (!InfiniteMindControl && ControlNodes.Count >= MaxControlNodes && MaxControlNodes != 1) {
		return false;
	}
	// Not while the target is being sold or built.
	if (target->CurrentMission == Mission::Selling || target->CurrentMission == Mission::Construction) {
		return false;
	}
	return true;
}

// gamemd 0x472640 CaptureManagerClass::NeedsToDrawLinks()
bool CaptureManagerClass::NeedsToDrawLinks() const
{
	// The links show while the controller, its transport or a controlled
	// unit is selected, or while a node's link timer still runs.
	TechnoClass const * const owner = Owner;
	if (owner->IsSelected) {
		return true;
	}
	TechnoClass const * const transport = owner->Transporter;
	if (transport != nullptr && transport->IsSelected) {
		return true;
	}
	for (int i = ControlNodes.Count - 1; i >= 0; --i) {
		ControlNode const * node = ControlNodes.Items[i];
		if (node->Unit->IsSelected) {
			return true;
		}
		// The timer's frames left, inlined: a stopped timer (StartTime -1)
		// counts its TimeLeft as is.
		int left = node->LinkDrawTimer.TimeLeft;
		if (node->LinkDrawTimer.StartTime == -1) {
			if (left > 0) {
				return true;
			}
		} else {
			int const elapsed = Unsorted::CurrentFrame - node->LinkDrawTimer.StartTime;
			if (elapsed < left) {
				left -= elapsed;
				if (left > 0) {
					return true;
				}
			}
		}
	}
	return false;
}

// gamemd 0x472960 CaptureManagerClass::GetClassID(ClassID *) const
long CaptureManagerClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x0679E982, 0x11D3AD9D, 0x100016BE, 0x6CA1624B.
	*id = ClassID{0x0679E982, 0xAD9D, 0x11D3, {0xBE, 0x16, 0x00, 0x10, 0x4B, 0x62, 0xA1, 0x6C}};
	return 0;
}

// gamemd 0x4726F0 CaptureManagerClass::ComputeCRC(CRCEngine &) const
void CaptureManagerClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
	if (Owner != nullptr) {
		crc(Owner->Fetch_ID());
	}
}
