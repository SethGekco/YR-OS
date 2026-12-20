#include "capture/capturemanagerclass.h"

#include "library/beta4.h"
#include "library/delta2.h"
#include "library/delta6.h"
#include "library/gamma10.h"
#include "library/library.h"
#include "runtime/crc.h"

// gamemd 0x471750 CaptureManagerClass::Array initializer (?)
// gamemd 0x471790 CaptureManagerClass::Array exit routine (?)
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

// gamemd 0x4722E0 CaptureManagerClass::IsSingleControl() const (?)
bool CaptureManagerClass::IsSingleControl() const
{
	return MaxControlNodes == 1; // +0x3C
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
#include "saveload/classids.h"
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
	// LIBRARY Gamma10 PSIONICSIMMUNE (Ares 0.E).
	if (Library::Points ? Library::Gamma10::Immune(target, Library::Gamma10::PsionicsImmune, target->GetTechnoType()->ImmuneToPsionics)
						: target->GetTechnoType()->ImmuneToPsionics) {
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
	// LIBRARY Delta2 MultiMindControl.ReleaseVictim= (Phobos 0.2): the
	// first victim goes for a new one.
	if (!InfiniteMindControl && ControlNodes.Count >= MaxControlNodes && MaxControlNodes != 1
		&& !(Library::Points && Library::Delta2::Release_Victim(Owner))) {
		return false;
	}
	// LIBRARY Delta6 MindControlSize=, MindControl.IgnoreSize= (Phobos 0.5).
	if (Library::Points && !Library::Delta6::Control_Fits(this, target)) {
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
	if constexpr (Library::Points) {
		// LIBRARY Beta4 fix 63 (NPatch Extended): a carrier of the
		// transport.
		if (Library::Beta4::Carrier_Selected(owner)) {
			return true;
		}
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
long OPENYR_SYSTEM_CALL CaptureManagerClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x0679E982, 0x11D3AD9D, 0x100016BE, 0x6CA1624B.
	*id = ClassIds::CaptureManager;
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

#include "runtime/vectorclass.h"

// The vector functions the executable holds for CaptureManagerClass *: each is
// a template body of runtime/vectorclass.h again (tools/vectors.py compared
// its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4730A0 VectorClass<CaptureManagerClass *>::~VectorClass() (deleting)
// gamemd 0x4730F0 DynamicVectorClass<CaptureManagerClass *>::~DynamicVectorClass() (deleting)
template VectorClass<CaptureManagerClass *>::~VectorClass();
// gamemd 0x472DA0 VectorClass<CaptureManagerClass *>::operator==(VectorClass<CaptureManagerClass *> const &) const
template bool VectorClass<CaptureManagerClass *>::operator==(VectorClass<CaptureManagerClass *> const &) const;
// gamemd 0x472DE0 VectorClass<CaptureManagerClass *>::SetCapacity(int, CaptureManagerClass * *)
template bool VectorClass<CaptureManagerClass *>::SetCapacity(int, CaptureManagerClass * *);
// gamemd 0x472F20 DynamicVectorClass<CaptureManagerClass *>::SetCapacity(int, CaptureManagerClass * *)
template bool DynamicVectorClass<CaptureManagerClass *>::SetCapacity(int, CaptureManagerClass * *);
// gamemd 0x472E90 VectorClass<CaptureManagerClass *>::Clear()
template void VectorClass<CaptureManagerClass *>::Clear();
// gamemd 0x472AE0 DynamicVectorClass<CaptureManagerClass *>::Clear()
template void DynamicVectorClass<CaptureManagerClass *>::Clear();
// gamemd 0x472EC0 VectorClass<CaptureManagerClass *>::FindItemIndex(CaptureManagerClass * const &) const
template int VectorClass<CaptureManagerClass *>::FindItemIndex(CaptureManagerClass * const &) const;
// gamemd 0x472FD0 DynamicVectorClass<CaptureManagerClass *>::FindItemIndex(CaptureManagerClass * const &) const
template int DynamicVectorClass<CaptureManagerClass *>::FindItemIndex(CaptureManagerClass * const &) const;
// gamemd 0x472F00 VectorClass<CaptureManagerClass *>::GetItemIndex(CaptureManagerClass * const *) const
// gamemd 0x472B10 VectorClass<CaptureManagerClass *>::GetItemIndex(CaptureManagerClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<CaptureManagerClass *>::GetItemIndex(CaptureManagerClass * const *) const;
// gamemd 0x472B30 VectorClass<CaptureManagerClass *>::GetItem(int) const
template CaptureManagerClass * VectorClass<CaptureManagerClass *>::GetItem(int) const;

// The vector functions the executable holds for ControlNode *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x473000 VectorClass<ControlNode *>::~VectorClass() (deleting)
// gamemd 0x473050 DynamicVectorClass<ControlNode *>::~DynamicVectorClass() (deleting)
template VectorClass<ControlNode *>::~VectorClass();
// gamemd 0x472B40 VectorClass<ControlNode *>::operator==(VectorClass<ControlNode *> const &) const
template bool VectorClass<ControlNode *>::operator==(VectorClass<ControlNode *> const &) const;
// gamemd 0x472B80 VectorClass<ControlNode *>::SetCapacity(int, ControlNode * *)
template bool VectorClass<ControlNode *>::SetCapacity(int, ControlNode * *);
// gamemd 0x472CC0 DynamicVectorClass<ControlNode *>::SetCapacity(int, ControlNode * *)
template bool DynamicVectorClass<ControlNode *>::SetCapacity(int, ControlNode * *);
// gamemd 0x472C30 VectorClass<ControlNode *>::Clear()
template void VectorClass<ControlNode *>::Clear();
// gamemd 0x472A80 DynamicVectorClass<ControlNode *>::Clear()
template void DynamicVectorClass<ControlNode *>::Clear();
// gamemd 0x472C60 VectorClass<ControlNode *>::FindItemIndex(ControlNode * const &) const
template int VectorClass<ControlNode *>::FindItemIndex(ControlNode * const &) const;
// gamemd 0x472D70 DynamicVectorClass<ControlNode *>::FindItemIndex(ControlNode * const &) const
template int DynamicVectorClass<ControlNode *>::FindItemIndex(ControlNode * const &) const;
// gamemd 0x472CA0 VectorClass<ControlNode *>::GetItemIndex(ControlNode * const *) const
// gamemd 0x472AB0 VectorClass<ControlNode *>::GetItemIndex(ControlNode * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ControlNode *>::GetItemIndex(ControlNode * const *) const;
// gamemd 0x472AD0 VectorClass<ControlNode *>::GetItem(int) const
template ControlNode * VectorClass<ControlNode *>::GetItem(int) const;
