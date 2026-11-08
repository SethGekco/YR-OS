#include "super/superclass.h"

#include "game/globals.h"

// gamemd 0x6CC260 SuperClass::GetRechargeTime() const
int SuperClass::GetRechargeTime() const
{
	if (CustomChargeTime != -1) {
		return CustomChargeTime;
	}
	return Type->RechargeTime;
}

// gamemd 0x6CC280 SuperClass::SetRechargeTime(int frames)
void SuperClass::SetRechargeTime(int frames)
{
	CustomChargeTime = frames;
}

// gamemd 0x6CC290 SuperClass::ResetRechargeTime()
void SuperClass::ResetRechargeTime()
{
	CustomChargeTime = -1;
}

// gamemd 0x6CB820 SuperClass::SetReadiness(bool ready)
void SuperClass::SetReadiness(bool ready)
{
	IsReady = ready;
}

// gamemd 0x6CC1E0 SuperClass::SetCharge(int percent)
void SuperClass::SetCharge(int percent)
{
	if (!IsPresent || percent < 0 || percent > 100) {
		return;
	}
	int total = CustomChargeTime;
	if (total == -1) {
		total = Type->RechargeTime;
	}
	// percent * 0.01f * total on the x87, truncated toward zero. 0.01f is a
	// little below 1/100, so the product never lands on a whole number and
	// the rounding mode cannot change the truncation.
	int elapsed = static_cast<int>(static_cast<double>(percent) * static_cast<double>(0.01f) * static_cast<double>(total));
	int left = total - elapsed;
	if (left == 0) {
		IsReady = true;
	}
	// The original stores CurrentFrame twice (once under a redundant test)
	// and an uninitialized stack word in the timer's clock slot (+0x04),
	// which carries no data; left alone here.
	RechargeTimer.StartTime = Unsorted::CurrentFrame;
	RechargeTimer.TimeLeft = left;
}

// gamemd 0x6CDE90 SuperClass::ShouldDrawProgress() const
bool SuperClass::ShouldDrawProgress() const
{
	if (Type->UseChargeDrain) {
		return true;
	}
	return !IsReady;
}

// gamemd 0x6CC360 SuperClass::CanFire() const
bool SuperClass::CanFire() const
{
	if (IsSuspended) {
		return false;
	}
	if (Type->UseChargeDrain) {
		return ChargeDrainState != 0;
	}
	return IsReady;
}

// gamemd 0x6CE1A0 SuperClass::ShouldFlashTab() const
bool SuperClass::ShouldFlashTab() const
{
	if (IsSuspended) {
		return false;
	}
	bool armed = Type->UseChargeDrain ? ChargeDrainState != 0 : IsReady;
	if (!armed) {
		return false;
	}
	int frames = Type->FlashSidebarTabFrames;
	if (frames == -1) {
		return true;
	}
	return frames != 0 && Unsorted::CurrentFrame < ReadyFrame + frames;
}
