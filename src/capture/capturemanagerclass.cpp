#include "capture/capturemanagerclass.h"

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
