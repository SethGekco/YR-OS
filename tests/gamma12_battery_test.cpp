// Library Gamma 12 (Ares 3.0), the tenth batch: Type=Battery
// (Battery.Power=, Battery.Overpower=, Battery.KeepOnline=, its LowPower
// default) and the houses' auxiliary power (trigger action 146, team
// script 65), as the library reads and answers them. The hooks
// (SuperClass::Launch and ClickFire, HouseClass::Update and UpdatePower,
// BuildingClass::IsPowerOnline and Update, TActionClass::Execute,
// TeamClass's script) are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma12.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "team/scripttypeclass.h"
#include "team/teamclass.h"
#include "trigger/tactionclass.h"

#include <cstdio>

using namespace W12n;

namespace {

void TestBattery()
{
	LentRules rules;
	CCINIClass ini;
	ini.WriteString("G12BBATT", "Type", "Battery");
	ini.WriteString("G12BBATT", "Battery.Power", "250");
	ini.WriteString("G12BBATT", "Battery.Overpower", "G12BCOIL, G12BGUN");
	ini.WriteString("G12BBATT", "Battery.KeepOnline", "G12BRADAR,G12BCOIL");
	ini.WriteString("G12BBATT", "SW.ChargeToDrainRatio", "2.0");
	SuperWeaponTypeClass & battery = *new SuperWeaponTypeClass("G12BBATT"); // kept
	battery.RechargeTime = 900;
	battery.Type = 3;
	battery.Action = 1;
	BuildingTypeClass & coil = *new BuildingTypeClass("G12BCOIL");   // kept
	BuildingTypeClass & gun = *new BuildingTypeClass("G12BGUN");     // kept
	BuildingTypeClass & radar = *new BuildingTypeClass("G12BRADAR"); // kept
	BuildingTypeClass & other = *new BuildingTypeClass("G12BOTHER"); // kept
	coil.Overpowerable = true;
	gun.Overpowerable = false;

	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	Library::Read_Super_Weapon_Type(&battery, &ini);
	Check("gamma11: no battery", !Library::Gamma12::Is_Battery(&battery) && !Library::Gamma12::Launch_Battery(nullptr));

	Library::Clear();
	Library::Select(Library::Id::Gamma12);
	Library::Read_Super_Weapon_Type(&battery, &ini);
	Check("a battery", Library::Gamma12::Is_Battery(&battery));
	Check("no kind of gamemd's, charge/drain, one click", battery.Type == -1 && battery.UseChargeDrain
		&& battery.Action == 0);
	CheckIs("LowPower by default", Library::Gamma2::AI_Targeting(&battery), Library::Gamma12::Targeting_LowPower);

	HouseClass & house = *new HouseClass; // kept
	house.ArrayIndex = 0;
	SuperClass & super = *new SuperClass(&battery, &house); // kept
	super.IsPresent = true;
	super.IsSuspended = false;
	super.CustomChargeTime = -1;
	super.ChargeDrainState = 1;
	super.RechargeTimer.StartTime = Unsorted::CurrentFrame;
	super.RechargeTimer.TimeLeft = 0;
	house.Supers.AddItem(&super);

	FakeBuilding coiled;
	coiled.Type = &coil;
	coiled.Owner = &house;
	FakeBuilding gunned;
	gunned.Type = &gun;
	gunned.Owner = &house;
	FakeBuilding radared;
	radared.Type = &radar;
	radared.Owner = &house;
	FakeBuilding plain;
	plain.Type = &other;
	plain.Owner = &house;

	int output = 100;
	int drain = 50;
	Library::Gamma12::Add_Auxiliary_Power(&house, output, drain);
	Check("off: nothing", output == 100 && drain == 50);
	Check("off: not kept online", !Library::Gamma12::Kept_Online(&radared));

	// The computer's launch: on, the drain from the charge (900 x 2).
	house.RecheckPower = false;
	Check("launched", Library::Gamma12::Launch_Battery(&super));
	Check("draining", super.ChargeDrainState == 2 && super.RechargeTimer.TimeLeft == 1800);
	Check("power asked again", house.RecheckPower);
	Library::Gamma12::Add_Auxiliary_Power(&house, output, drain);
	Check("on: Battery.Power", output == 350 && drain == 50);
	Check("on: kept online", Library::Gamma12::Kept_Online(&radared) && Library::Gamma12::Kept_Online(&coiled)
		&& !Library::Gamma12::Kept_Online(&gunned) && !Library::Gamma12::Kept_Online(&plain));
	Library::Gamma12::Battery_Overpower(&gunned);
	Library::Gamma12::Battery_Overpower(&coiled);
	Library::Gamma12::Battery_Overpower(&plain);
	Check("on: overpowered, Overpowerable= or not", gunned.IsOverpowered && coiled.IsOverpowered
		&& !plain.IsOverpowered);

	// Drained out: released.
	super.ChargeDrainState = 0;
	house.RecheckPower = false;
	Library::Gamma12::Battery_Update(&house);
	Check("off again: power asked", house.RecheckPower);
	output = 100;
	Library::Gamma12::Add_Auxiliary_Power(&house, output, drain);
	Check("off again: nothing", output == 100 && drain == 50);
	Library::Gamma12::Battery_Overpower(&gunned);
	Check("off again: a plain type released", !gunned.IsOverpowered);
	coiled.IsOverpowered = true; // gamemd's UpdateOverpowered owns an Overpowerable= one
	Library::Gamma12::Battery_Overpower(&coiled);
	Check("off again: an Overpowerable= one left to gamemd", coiled.IsOverpowered);
	Check("off again: not kept online", !Library::Gamma12::Kept_Online(&radared));

	// A suspended or absent weapon gives nothing.
	super.ChargeDrainState = 2;
	super.IsPresent = false;
	Library::Gamma12::Battery_Update(&house);
	output = 100;
	Library::Gamma12::Add_Auxiliary_Power(&house, output, drain);
	Check("absent: nothing", output == 100);
	super.IsPresent = true;

	// Auxiliary power: team script 65, trigger action 146.
	TeamClass team;
	team.Owner = &house;
	team.StepCompleted = false;
	ScriptActionNode node{};
	node.Action = 65;
	node.Argument = 40;
	house.RecheckPower = false;
	Check("script 65 taken", Library::Gamma12::Script_Step(&team, node) && team.StepCompleted && house.RecheckPower);
	CheckIs("script 65: given", Library::Gamma12::Auxiliary_Power(&house), 40);
	node.Argument = -30;
	Library::Gamma12::Script_Step(&team, node);
	CheckIs("cumulative", Library::Gamma12::Auxiliary_Power(&house), 10);
	node.Action = 71;
	Check("script 71 not ours", !Library::Gamma12::Script_Step(&team, node));
	Library::Gamma12::Battery_Update(&house); // the battery on again
	output = 100;
	drain = 50;
	Library::Gamma12::Add_Auxiliary_Power(&house, output, drain);
	Check("battery and script summed", output == 360 && drain == 50);
	Library::Gamma12::Give_Auxiliary_Power(&house, -400); // action 146's own call
	output = 100;
	Library::Gamma12::Add_Auxiliary_Power(&house, output, drain);
	Check("a negative total: drain", output == 100 && drain == 190);

	TActionClass action;
	action.ActionKind = 146;
	action.Value = 0x2325;
	action.Value2 = 5;
	CheckIs("146 without a trigger: no house", Library::Gamma12::Trigger_Action(&action, nullptr, nullptr), 0);
	action.ActionKind = 147;
	CheckIs("147 without a trigger: nothing", Library::Gamma12::Trigger_Action(&action, nullptr, nullptr), 0);

	Library::Clear();
	Check("cleared", !Library::Gamma12::Is_Battery(&battery) && Library::Gamma12::Auxiliary_Power(&house) == 0);
	team.Owner = nullptr;
}

} // namespace

int main()
{
	TestBattery();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
