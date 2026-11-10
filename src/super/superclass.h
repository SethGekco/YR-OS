#pragma once

#include "abstract/abstractclass.h"
#include "core/basicstructures.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"
#include "super/superweapontypeclass.h"

class AnimClass;
class HouseClass;

// One house's instance of a superweapon. Names from YRpp's SuperClass.h;
// only the fields the converted methods touch are declared. Converted from
// gamemd 0x6CB820 / 0x6CC1E0 / 0x6CC260 / 0x6CC280 / 0x6CC290 / 0x6CC360 /
// 0x6CDE90 / 0x6CE1A0 / 0x6CB4D0 / 0x6CB7B0 / 0x6CC2B0 / 0x6CBEE0. Reset
// (0x6CE0B0), StopPreclickAnim (0x6CB830) and ComputeCRC (0x6CE020) are not
// converted yet; the field they waited for (AnimClass::RemainingIterations,
// +0x195) is declared now.
// An AbstractClass (0x24 bytes): the vtable at 0x7F3FE8 has AbstractClass's
// 24 slots and shares its bodies at slots 0, 1, 2, 4, 7 and 9. The slots it
// overrides with unconverted code are not declared and answer
// AbstractClass's bodies meanwhile (MERGE): Load 0x6CDEF0 (slot 5), Save
// 0x6CDFD0 (slot 6), the destructor 0x6CE220 (slot 8) and ComputeCRC
// 0x6CE020 (slot 13, 140 bytes). The constructor (0x6CAF90) is not
// converted either: the implicit one runs AbstractClass's and leaves this
// class's fields alone, so a test value-initializes the object.
class SuperClass : public AbstractClass
{
public:
	// Slot 11 (+0x2C): 57, YRpp AbstractType::Super.
	// gamemd 0x6CE200 SuperClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Super; }

	// Slot 10 (+0x28): `object` has died. A dead owner or type is forgotten;
	// a dead Animation is forgotten and AnimationGotInvalid set. `removed`
	// is not read.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x6CE210 SuperClass::Size() const
	int Size() const override { return 0x80; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long GetClassID(ClassID * id) const override;

	// Frames a full recharge takes: the custom time when one is set (not -1),
	// else the type's.
	int GetRechargeTime() const;

	// Sets, or clears (-1), the custom recharge time.
	void SetRechargeTime(int frames);
	void ResetRechargeTime();

	void SetReadiness(bool ready);

	// Restarts the recharge timer at `percent` (0..100) of the recharge time
	// already elapsed, when the weapon is present; 100 percent also marks
	// it ready. The percentage is applied as percent * 0.01f * time,
	// truncated.
	void SetCharge(int percent);

	// Whether the sidebar should draw a charge bar: always for charge-drain
	// weapons, otherwise while not ready.
	bool ShouldDrawProgress() const;

	// Ready and not suspended; a charge-drain weapon counts as ready while
	// it is charging or draining.
	bool CanFire() const;

	// Whether the sidebar tab should flash: the weapon can fire and the
	// type's FlashSidebarTabFrames have not passed since it became ready
	// (-1 flashes forever, 0 never).
	bool ShouldFlashTab() const;

	// Suspends (or resumes) a weapon that is present, not one-time, not
	// already in that state and may be held. Resuming a weapon without
	// ManualControl whose timer is stopped restarts the timer; suspending
	// (or resuming a ManualControl one) freezes the frames left. True when
	// something changed.
	bool SetOnHold(bool hold);

	// The weapon is gone: no longer present or ready, and off ShowTimers.
	// False when it was not present.
	bool Lose();

	// The sidebar text of the weapon's state: TXT_HOLD while suspended;
	// for a charge-drain weapon TXT_CHARGING, TXT_READY or TXT_FIRESTORM_ON
	// by ChargeDrainState; else TXT_READY when ready; else null.
	WideChar const * NameReadiness() const;

	// The frame of the sidebar's clock overlay for this weapon: 0 when not
	// present, 54 when ready (not charge-drain), else the charged share of
	// the recharge time times 54, truncated and capped at 53. A charge-drain
	// weapon that is draining (state 2) counts down instead: 1 - (time *
	// ChargeToDrainRatio - left) / (time * ChargeToDrainRatio).
	int AnimStage() const;

	// The superweapons whose timers the sidebar shows: the
	// DynamicVectorClass<SuperClass*> at 0xA83D50.
	static DynamicVectorClass<SuperClass *> ShowTimers;

	// Every superweapon instance: the DynamicVectorClass<SuperClass*> at
	// 0xA83CB8 (the Items word a reader loads is 0xA83CBC), bound to the
	// generated initial value.
	static DynamicVectorClass<SuperClass *> & Array;

	int CustomChargeTime;          // +0x24 -1 for the type's
	SuperWeaponTypeClass * Type;   // +0x28
	HouseClass * Owner;            // +0x2C
	CDTimerClass RechargeTimer;    // +0x30
	bool CanHold;                  // +0x60
	AnimClass * Animation;         // +0x68
	bool AnimationGotInvalid;      // +0x6C
	bool IsPresent;                // +0x6D
	bool IsOneTime;                // +0x6E removed once fired
	bool IsReady;                  // +0x6F
	bool IsSuspended;              // +0x70
	int ReadyFrame;                // +0x74 frame it became ready
	int ChargeDrainState;          // +0x7C YRpp ChargeDrainState: 0 none, 1 charging, 2 draining
};
