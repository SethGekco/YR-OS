#include "temporal/temporalclass.h"

#include "game/globals.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

DynamicVectorClass<TemporalClass *> TemporalClass::Array;

// gamemd 0x71A4E0 TemporalClass::TemporalClass(TechnoClass*)
TemporalClass::TemporalClass(TechnoClass * owner)
	: AbstractClass()
	, Owner(owner)
{
	// The original stores the four vtable pointers, starts the life timer
	// twice (StartTime = the current frame, TimeLeft = 0; its clock word
	// receives an uninitialized stack word, left alone here) and appends
	// the object to Array with DynamicVectorClass::AddItem inlined; the
	// other fields are zeroed, which the member initializers do.
	LifeTimer.StartTime = Unsorted::CurrentFrame;
	LifeTimer.TimeLeft = 0;
	Array.AddItem(this);
}

// gamemd 0x71ADE0 TemporalClass::Detach()
void TemporalClass::Detach()
{
	// The target is written through without a check in the original; a
	// weapon that has none skips the two stores here.
	if (Target != nullptr) {
		Target->BeingWarpedOut = false;
		Target->TemporalTargetingMe = nullptr;
	}
	TemporalClass * const previous = PrevTemporal;
	Target = nullptr;
	if (previous != nullptr) {
		if (previous->NextTemporal == this) {
			previous->NextTemporal = nullptr;
		}
		previous->Detach();
	}
	TemporalClass * const next = NextTemporal;
	if (next != nullptr) {
		if (next->PrevTemporal == this) {
			next->PrevTemporal = nullptr;
		}
		next->Detach();
	}
	PrevTemporal = nullptr;
	NextTemporal = nullptr;
	SourceSW = nullptr;
	unknown_pointer_38 = nullptr;
	if (Owner != nullptr) {
		Owner->EnterIdleMode(false, true); // slot 289
	}
}

// gamemd 0x71AB10 TemporalClass::GetWarpPerStep(int)
int TemporalClass::GetWarpPerStep(int helperCount)
{
	int helpers = 0;
	if (PrevTemporal != nullptr && helperCount < 0x33) {
		helpers = PrevTemporal->GetWarpPerStep(helperCount + 1);
	}
	// The owner's weapon against no target (slot 185), then that slot's
	// WeaponStruct (slot 254) and its type's Damage, all unchecked.
	WeaponStruct const * weapon = Owner->GetWeapon(Owner->SelectWeapon(nullptr));
	WarpPerStep = weapon->WeaponType->Damage;
	return WarpPerStep + helpers;
}
