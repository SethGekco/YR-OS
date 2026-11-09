// VERIFIES 0x6CB4D0 (SuperClass::SetOnHold), VERIFIES 0x6CB7B0 (Lose),
// VERIFIES 0x6CC2B0 (NameReadiness), VERIFIES 0x6CE8F0
// (SuperWeaponTypeClass::WhatAmI) and VERIFIES 0x6CEA10 (GetArrayIndex).
// Expected values worked out by hand from the pseudocode and the
// disassembly (the label strings).
#include "game/globals.h"
#include "super/superclass.h"
#include "text/stringtable.h"

#include <cstdio>
#include <cstring>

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
	Unsorted::CurrentFrame = 1000;
	SuperWeaponTypeClass type;
	type.ArrayIndex = 3;
	Check("type kind and index", type.WhatAmI() == AbstractType::SuperWeaponType && type.GetArrayIndex() == 3);

	SuperClass super{};
	super.Type = &type;
	super.CustomChargeTime = -1;
	super.RechargeTimer.StartTime = -1;
	super.RechargeTimer.TimeLeft = 0;

	// SetOnHold.
	Check("not present: no", !super.SetOnHold(true));
	super.IsPresent = true;
	super.IsOneTime = true;
	Check("one-time: no", !super.SetOnHold(true));
	super.IsOneTime = false;
	Check("cannot hold: no", !super.SetOnHold(true));
	super.CanHold = true;
	Check("already resumed: no", !super.SetOnHold(false));
	super.RechargeTimer.StartTime = 940;
	super.RechargeTimer.TimeLeft = 100;
	Check("hold freezes the frames left", super.SetOnHold(true) && super.IsSuspended
		&& super.RechargeTimer.StartTime == -1 && super.RechargeTimer.TimeLeft == 40);
	Check("resume restarts a stopped timer", super.SetOnHold(false) && !super.IsSuspended
		&& super.RechargeTimer.StartTime == 1000 && super.RechargeTimer.TimeLeft == 40);
	super.IsSuspended = true;
	Check("resume with the timer running leaves it", super.SetOnHold(false) && !super.IsSuspended
		&& super.RechargeTimer.StartTime == 1000);
	type.ManualControl = true;
	super.IsSuspended = true;
	super.RechargeTimer.StartTime = 990;
	super.RechargeTimer.TimeLeft = 100;
	Check("manual control: resuming freezes too", super.SetOnHold(false) && !super.IsSuspended
		&& super.RechargeTimer.StartTime == -1 && super.RechargeTimer.TimeLeft == 90);
	super.RechargeTimer.StartTime = 800;
	super.RechargeTimer.TimeLeft = 100;
	Check("overdue timer freezes at 0", super.SetOnHold(true) && super.RechargeTimer.TimeLeft == 0);
	type.ManualControl = false;
	super.IsSuspended = false;

	// Lose.
	SuperClass other{};
	SuperClass::ShowTimers.Clear();
	SuperClass::ShowTimers.AddItem(&other);
	SuperClass::ShowTimers.AddItem(&super);
	super.IsReady = true;
	Check("Lose", super.Lose() && !super.IsPresent && !super.IsReady
		&& SuperClass::ShowTimers.Count == 1 && SuperClass::ShowTimers.Items[0] == &other);
	Check("Lose when not present", !super.Lose());
	SuperClass::ShowTimers.Clear();

	// NameReadiness with a small string table.
	static CSFLabel labels[4] = {};
	std::strcpy(labels[0].Name, "TXT_CHARGING");
	std::strcpy(labels[1].Name, "TXT_FIRESTORM_ON");
	std::strcpy(labels[2].Name, "TXT_HOLD");
	std::strcpy(labels[3].Name, "TXT_READY");
	for (int i = 0; i < 4; ++i) {
		labels[i].NumValues = 1;
		labels[i].FirstValueIndex = i;
	}
	static WideChar charging[] = u"Charging";
	static WideChar on[] = u"On";
	static WideChar hold[] = u"Hold";
	static WideChar ready[] = u"Ready";
	static WideChar * values[4] = {charging, on, hold, ready};
	static char * extras[4] = {nullptr, nullptr, nullptr, nullptr};
	StringTable::Labels = labels;
	StringTable::LabelCount = 4;
	StringTable::Values = values;
	StringTable::ExtraValues = extras;

	super.IsPresent = true;
	Check("not ready: nothing", super.NameReadiness() == nullptr);
	super.IsReady = true;
	Check("ready", super.NameReadiness() == ready);
	super.IsSuspended = true;
	Check("on hold", super.NameReadiness() == hold);
	super.IsSuspended = false;
	type.UseChargeDrain = true;
	super.ChargeDrainState = 0;
	Check("charge-drain: charging", super.NameReadiness() == charging);
	super.ChargeDrainState = 1;
	Check("charge-drain: ready", super.NameReadiness() == ready);
	super.ChargeDrainState = 2;
	Check("charge-drain: on", super.NameReadiness() == on);
	super.ChargeDrainState = 3;
	Check("charge-drain: another state nothing", super.NameReadiness() == nullptr);

	StringTable::Labels = nullptr;
	StringTable::LabelCount = 0;
	StringTable::Values = nullptr;
	StringTable::ExtraValues = nullptr;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
