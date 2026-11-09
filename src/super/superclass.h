#pragma once

#include "core/basicstructures.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"
#include "super/superweapontypeclass.h"

class HouseClass;

// One house's instance of a superweapon. Names from YRpp's SuperClass.h;
// only the fields the converted methods touch are declared. Converted from
// gamemd 0x6CB820 / 0x6CC1E0 / 0x6CC260 / 0x6CC280 / 0x6CC290 / 0x6CC360 /
// 0x6CDE90 / 0x6CE1A0 / 0x6CB4D0 / 0x6CB7B0 / 0x6CC2B0. AnimStage (0x6CBEE0)
// waits for RulesClass::ChargeToDrainRatio (+0x760); Reset (0x6CE0B0) and
// StopPreclickAnim (0x6CB830) for an AnimClass field (+0x195).
// MERGE: the AbstractClass base (0x24 bytes) belongs to the
// 0x401000-0x5fffff conversion.
class SuperClass
{
public:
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

	// The superweapons whose timers the sidebar shows: the
	// DynamicVectorClass<SuperClass*> at 0xA83D50.
	static DynamicVectorClass<SuperClass *> ShowTimers;

	int CustomChargeTime;          // +0x24 -1 for the type's
	SuperWeaponTypeClass * Type;   // +0x28
	HouseClass * Owner;            // +0x2C
	CDTimerClass RechargeTimer;    // +0x30
	bool CanHold;                  // +0x60
	bool IsPresent;                // +0x6D
	bool IsOneTime;                // +0x6E removed once fired
	bool IsReady;                  // +0x6F
	bool IsSuspended;              // +0x70
	int ReadyFrame;                // +0x74 frame it became ready
	int ChargeDrainState;          // +0x7C YRpp ChargeDrainState: 0 none, 1 charging, 2 draining
};
