// VERIFIES 0x6CC280
// VERIFIES 0x6CC290
// VERIFIES 0x6CB820
// VERIFIES 0x6CC1E0
// VERIFIES 0x6CDE90
// VERIFIES 0x6CC360
// VERIFIES 0x6CE1A0
// VERIFIES 0x6CEEB0
// VERIFIES 0x6CC280 (SuperClass::SetRechargeTime), 0x6CC290
// (ResetRechargeTime), 0x6CB820 (SetReadiness), 0x6CC1E0 (SetCharge),
// 0x6CDE90 (ShouldDrawProgress), 0x6CC360 (CanFire), 0x6CE1A0
// (ShouldFlashTab) and 0x6CEEB0 (SuperWeaponTypeClass::FindFirstOfAction).
// Expected values worked out by hand from the pseudocode; the SetCharge
// products are exact in double (see the source), so the rounding mode does
// not matter.
#include "game/globals.h"
#include "super/superclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	SuperWeaponTypeClass type{};
	type.RechargeTime = 1000;
	SuperClass super{};
	super.Type = &type;
	super.CustomChargeTime = -1;

	super.SetRechargeTime(500);
	Check("SetRechargeTime", super.CustomChargeTime == 500);
	super.ResetRechargeTime();
	Check("ResetRechargeTime", super.CustomChargeTime == -1);
	super.SetReadiness(true);
	Check("SetReadiness", super.IsReady);
	super.SetReadiness(false);
	Check("SetReadiness off", !super.IsReady);

	// SetCharge.
	Unsorted::CurrentFrame = 77;
	super.RechargeTimer.StartTime = -1;
	super.IsPresent = false;
	super.SetCharge(50);
	Check("absent weapon ignores SetCharge", super.RechargeTimer.StartTime == -1);
	super.IsPresent = true;
	super.SetCharge(-1);
	super.SetCharge(101);
	Check("out-of-range percent ignored", super.RechargeTimer.StartTime == -1);
	// 50 * 0.01f * 1000 = 499.99998 -> 499; 1000 - 499 = 501.
	super.SetCharge(50);
	Check("half charged", super.RechargeTimer.StartTime == 77 && super.RechargeTimer.TimeLeft == 501 && !super.IsReady);
	// 100 * 0.01f * 1000 = 999.99998 -> 999; one frame left, not ready.
	super.SetCharge(100);
	Check("fully charged leaves a frame", super.RechargeTimer.TimeLeft == 1 && !super.IsReady);
	super.SetCharge(0);
	Check("uncharged", super.RechargeTimer.TimeLeft == 1000);
	super.CustomChargeTime = 0;
	super.SetCharge(50);
	Check("zero recharge time is ready", super.RechargeTimer.TimeLeft == 0 && super.IsReady);
	super.CustomChargeTime = 200;
	super.IsReady = false;
	super.SetCharge(25);  // 25 * 0.01f * 200 = 49.99999 -> 49; 151 left
	Check("custom time", super.RechargeTimer.TimeLeft == 151);

	// ShouldDrawProgress, CanFire, ShouldFlashTab.
	type.UseChargeDrain = false;
	super.IsReady = false;
	super.IsSuspended = false;
	Check("draw progress while charging", super.ShouldDrawProgress());
	super.IsReady = true;
	Check("no progress when ready", !super.ShouldDrawProgress());
	type.UseChargeDrain = true;
	Check("charge drain always draws", super.ShouldDrawProgress());
	type.UseChargeDrain = false;

	Check("can fire when ready", super.CanFire());
	super.IsSuspended = true;
	Check("suspended cannot fire", !super.CanFire());
	super.IsSuspended = false;
	super.IsReady = false;
	Check("not ready cannot fire", !super.CanFire());
	type.UseChargeDrain = true;
	super.ChargeDrainState = 0;
	Check("charge drain idle cannot fire", !super.CanFire());
	super.ChargeDrainState = 2;
	Check("charge drain draining can fire", super.CanFire());
	type.UseChargeDrain = false;

	super.IsReady = true;
	super.ReadyFrame = 50;
	type.FlashSidebarTabFrames = -1;
	Check("flash forever", super.ShouldFlashTab());
	type.FlashSidebarTabFrames = 0;
	Check("never flash", !super.ShouldFlashTab());
	type.FlashSidebarTabFrames = 100;
	Unsorted::CurrentFrame = 100;
	Check("flash within the frames", super.ShouldFlashTab());
	Unsorted::CurrentFrame = 149;
	Check("flash on the last frame", super.ShouldFlashTab());
	Unsorted::CurrentFrame = 150;
	Check("flash over", !super.ShouldFlashTab());
	type.FlashSidebarTabFrames = -1;
	super.IsReady = false;
	Check("not ready does not flash", !super.ShouldFlashTab());
	super.IsReady = true;
	super.IsSuspended = true;
	Check("suspended does not flash", !super.ShouldFlashTab());
	super.IsSuspended = false;
	type.UseChargeDrain = true;
	super.ChargeDrainState = 0;
	super.IsReady = true;
	Check("charge drain idle does not flash", !super.ShouldFlashTab());
	super.ChargeDrainState = 1;
	Check("charge drain charging flashes", super.ShouldFlashTab());

	// FindFirstOfAction.
	SuperWeaponTypeClass types[3]{};
	types[0].Action = 5;
	types[1].Action = 7;
	types[2].Action = 7;
	SuperWeaponTypeClass * items[3] = {&types[0], &types[1], &types[2]};
	SuperWeaponTypeClass::ArrayItems = items;
	SuperWeaponTypeClass::ArrayCount = 3;
	Check("first of action 7", SuperWeaponTypeClass::FindFirstOfAction(7) == &types[1]);
	Check("first of action 5", SuperWeaponTypeClass::FindFirstOfAction(5) == &types[0]);
	Check("no such action", SuperWeaponTypeClass::FindFirstOfAction(9) == nullptr);
	SuperWeaponTypeClass::ArrayCount = 0;
	Check("empty array", SuperWeaponTypeClass::FindFirstOfAction(5) == nullptr);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
