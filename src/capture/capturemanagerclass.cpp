#include "capture/capturemanagerclass.h"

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
