#include "super/superclass.h"

#include "types/technotypeclass.h"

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

#include "text/stringtable.h"

DynamicVectorClass<SuperClass *> SuperClass::ShowTimers;

// gamemd 0x6CB4D0 SuperClass::SetOnHold(bool)
bool SuperClass::SetOnHold(bool hold)
{
	if (!IsPresent || IsOneTime || hold == IsSuspended || !CanHold) {
		return false;
	}
	if (!hold && !Type->ManualControl) {
		if (RechargeTimer.StartTime == -1) {
			RechargeTimer.StartTime = Unsorted::CurrentFrame;
			IsSuspended = false;
			return true;
		}
		// A running timer keeps running.
	} else if (RechargeTimer.StartTime != -1) {
		// The frames left are frozen into TimeLeft and the timer stopped.
		int left = RechargeTimer.TimeLeft;
		int const elapsed = Unsorted::CurrentFrame - RechargeTimer.StartTime;
		left = elapsed < left ? left - elapsed : 0;
		RechargeTimer.TimeLeft = left;
		RechargeTimer.StartTime = -1;
	}
	IsSuspended = hold;
	return true;
}

// gamemd 0x6CB7B0 SuperClass::Lose()
bool SuperClass::Lose()
{
	if (!IsPresent) {
		return false;
	}
	IsReady = false;
	IsPresent = false;
	// FindItemIndex through the vector's vtable, RemoveItem inlined.
	int const index = ShowTimers.FindItemIndex(this);
	if (index != -1) {
		ShowTimers.RemoveItem(index);
	}
	return true;
}

// gamemd 0x6CC2B0 SuperClass::NameReadiness()
WideChar const * SuperClass::NameReadiness() const
{
	// The labels are the strings at 0x83FB2C, 0x8424EC, 0x81B454 and
	// 0x8424FC; the file name and line only feed the compiled-out debug
	// print.
	char const * const file = "D:\\ra2mdpost\\Super.CPP";
	if (IsSuspended) {
		return StringTable::LoadString("TXT_HOLD", nullptr, file, 0x3B6);
	}
	if (Type->UseChargeDrain) {
		switch (ChargeDrainState) {
		case 0: // none: charging up
			return StringTable::LoadString("TXT_CHARGING", nullptr, file, 0x397);
		case 1: // charging: ready to turn on
			return StringTable::LoadString("TXT_READY", nullptr, file, 0x39A);
		case 2: // draining: on
			return StringTable::LoadString("TXT_FIRESTORM_ON", nullptr, file, 0x39D);
		default:
			return nullptr;
		}
	}
	if (IsReady) {
		return StringTable::LoadString("TXT_READY", nullptr, file, 0x3B0);
	}
	return nullptr;
}

// gamemd 0x6CDEB0 SuperClass::GetClassID(ClassID *) const
long SuperClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xD7F754C6, 0x11D2391C, 0x1000649B, 0xE82F974B.
	*id = ClassID{0xD7F754C6, 0x391C, 0x11D2, {0x9B, 0x64, 0x00, 0x10, 0x4B, 0x97, 0x2F, 0xE8}};
	return 0;
}

// gamemd 0x6CDFF0 SuperClass::PointerExpired(AbstractClass *, bool)
void SuperClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed;
	// The executable compares the raw addresses; the kinds are not asked.
	void const * const address = object;
	if (address == static_cast<void const *>(Owner)) {
		Owner = nullptr;
	}
	if (address == static_cast<void const *>(Type)) {
		Type = nullptr;
	}
	if (address == static_cast<void const *>(Animation)) {
		// Quirk kept: a null `object` with no animation also sets the flag.
		Animation = nullptr;
		AnimationGotInvalid = true;
	}
}
