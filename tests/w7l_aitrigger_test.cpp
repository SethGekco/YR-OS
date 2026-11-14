// VERIFIES 0x41F230 (AITriggerTypeClass::HouseCredits)
// VERIFIES 0x41F0D0 (AITriggerTypeClass::IronCurtainCharged)
// VERIFIES 0x41F180 (AITriggerTypeClass::ChronoSphereCharged)
//
// Expected values worked out by hand: with AIMinorSuperReadyPercent 0.25
// the limit is 0.75, and a weapon that recharges in 400 frames is "charged"
// with 300 frames or fewer left (300 / 400 = 0.75 exactly; 301 / 400 is
// above it). All the numbers are exact in binary.
#include "aitrigger/aitriggertypeclass.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "rules/rulesclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"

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
	static RulesClass rules;
	rules.AIMinorSuperReadyPercent = 0.25f;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 1000;

	// Never freed: its destructor (0x512760, converted in wave 15b) tells
	// the rules, put back to none at the end.
	static HouseTypeClass & country = *new HouseTypeClass;
	static HouseClass owner;
	owner.Type = &country;
	static HouseClass enemy;
	enemy.Type = &country;
	static AITriggerTypeClass trigger;

	// HouseCredits: the enemy's money against the first comparator.
	owner.Balance = 111;
	enemy.Balance = 5000;
	trigger.Conditions[0] = 5000;
	trigger.Conditions[1] = 2; // equal
	Check("HouseCredits: equal", trigger.HouseCredits(&owner, &enemy));
	trigger.Conditions[1] = 0; // less
	Check("HouseCredits: not less", !trigger.HouseCredits(&owner, &enemy));
	trigger.Conditions[0] = 4999;
	trigger.Conditions[1] = 4; // greater
	Check("HouseCredits: greater", trigger.HouseCredits(&owner, &enemy));
	trigger.Conditions[0] = 111;
	trigger.Conditions[1] = 2;
	Check("HouseCredits: the owner's money is not looked at", !trigger.HouseCredits(&owner, &enemy));
	Check("HouseCredits: no enemy", !trigger.HouseCredits(&owner, nullptr));
	trigger.Conditions[1] = 9;
	enemy.Balance = 111;
	Check("HouseCredits: an unknown comparator", !trigger.HouseCredits(&owner, &enemy));

	// The charged tests.
	static SuperWeaponTypeClass curtainType{};
	curtainType.Type = 1;
	curtainType.RechargeTime = 400;
	static SuperWeaponTypeClass sphereType{};
	sphereType.Type = 3;
	sphereType.RechargeTime = 400;
	static SuperWeaponTypeClass otherType{};
	otherType.Type = 7;
	otherType.RechargeTime = 400;
	static SuperClass other{};
	other.Type = &otherType;
	other.CustomChargeTime = -1;
	other.IsPresent = true;
	other.RechargeTimer.StartTime = -1;
	other.RechargeTimer.TimeLeft = 0;
	static SuperClass curtain{};
	curtain.Type = &curtainType;
	curtain.CustomChargeTime = -1;
	curtain.IsPresent = true;
	curtain.RechargeTimer.StartTime = -1;
	curtain.RechargeTimer.TimeLeft = 300;
	static SuperClass sphere{};
	sphere.Type = &sphereType;
	sphere.CustomChargeTime = -1;
	sphere.IsPresent = true;
	sphere.RechargeTimer.StartTime = -1;
	sphere.RechargeTimer.TimeLeft = 301;

	Check("IronCurtainCharged: a house without superweapons", !trigger.IronCurtainCharged(&owner, &enemy));
	owner.Supers.AddItem(&other);
	Check("IronCurtainCharged: no weapon of the kind", !trigger.IronCurtainCharged(&owner, &enemy));
	owner.Supers.AddItem(&curtain);
	owner.Supers.AddItem(&sphere);
	Check("IronCurtainCharged: 300 of 400 left is at the limit", trigger.IronCurtainCharged(&owner, &enemy));
	Check("ChronoSphereCharged: 301 of 400 left is over it", !trigger.ChronoSphereCharged(&owner, &enemy));
	Check("IronCurtainCharged: the enemy's weapons are not looked at", !trigger.IronCurtainCharged(&enemy, &owner));
	Check("IronCurtainCharged: no owner", !trigger.IronCurtainCharged(nullptr, &enemy));
	Check("ChronoSphereCharged: no owner", !trigger.ChronoSphereCharged(nullptr, &enemy));

	// A running timer: the frames since its start come off.
	sphere.RechargeTimer.StartTime = 900; // 100 frames ago
	sphere.RechargeTimer.TimeLeft = 400;
	Check("ChronoSphereCharged: a running timer, 300 left", trigger.ChronoSphereCharged(&owner, &enemy));
	sphere.RechargeTimer.TimeLeft = 401;
	Check("ChronoSphereCharged: a running timer, 301 left", !trigger.ChronoSphereCharged(&owner, &enemy));
	sphere.RechargeTimer.TimeLeft = 50;
	Check("ChronoSphereCharged: a timer that ran out", trigger.ChronoSphereCharged(&owner, &enemy));

	// The weapon's own recharge time goes before the type's.
	curtain.CustomChargeTime = 200;
	curtain.RechargeTimer.TimeLeft = 150;
	Check("IronCurtainCharged: 150 of a custom 200", trigger.IronCurtainCharged(&owner, &enemy));
	curtain.RechargeTimer.TimeLeft = 151;
	Check("IronCurtainCharged: 151 of a custom 200", !trigger.IronCurtainCharged(&owner, &enemy));

	// A weapon the house does not have yet.
	curtain.RechargeTimer.TimeLeft = 0;
	curtain.IsPresent = false;
	Check("IronCurtainCharged: a weapon not present", !trigger.IronCurtainCharged(&owner, &enemy));
	// Only the first weapon of the kind is asked.
	static SuperClass spare{};
	spare.Type = &curtainType;
	spare.CustomChargeTime = -1;
	spare.IsPresent = true;
	spare.RechargeTimer.StartTime = -1;
	spare.RechargeTimer.TimeLeft = 0;
	owner.Supers.AddItem(&spare);
	Check("IronCurtainCharged: only the first of the kind counts", !trigger.IronCurtainCharged(&owner, &enemy));
	curtain.IsPresent = true;

	// The percentage moves the limit: at 1.0 only a full charge passes.
	rules.AIMinorSuperReadyPercent = 1.0f;
	curtain.CustomChargeTime = -1;
	curtain.RechargeTimer.TimeLeft = 1;
	Check("IronCurtainCharged: one frame short of a limit of 0", !trigger.IronCurtainCharged(&owner, &enemy));
	curtain.RechargeTimer.TimeLeft = 0;
	Check("IronCurtainCharged: fully charged", trigger.IronCurtainCharged(&owner, &enemy));

	// A recharge time of 0 divides by zero on the x87: 0 / 0 is not a
	// number and a positive time over 0 is infinite, both "not charged".
	curtain.CustomChargeTime = 0;
	Check("IronCurtainCharged: 0 of 0", !trigger.IronCurtainCharged(&owner, &enemy));
	curtain.RechargeTimer.TimeLeft = 5;
	Check("IronCurtainCharged: 5 of 0", !trigger.IronCurtainCharged(&owner, &enemy));

	owner.Supers.Count = 0;
	Unsorted::CurrentFrame = savedFrame;
	RulesClass::Instance = savedRules;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
