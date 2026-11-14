// VERIFIES 0x70D0D0
// VERIFIES 0x70E1A0
// VERIFIES 0x6F3970
// VERIFIES 0x6339B0
// VERIFIES 0x7105E0
// VERIFIES 0x70F7E0
// VERIFIES 0x70DDD0
// VERIFIES 0x70DE00
// VERIFIES 0x70E380
// VERIFIES 0x70E4B0
// VERIFIES 0x70FEC0
// VERIFIES 0x70FBD0
// VERIFIES 0x70ECE0
// VERIFIES 0x70ED10
// VERIFIES 0x70D0D0 (TechnoClass::HasAbility), 0x70E1A0 (GetTurretWeapon),
// 0x6F3970 (CombatDamage), 0x6339B0 (GetControllingHouse), 0x7105E0
// (IsMindControlled), 0x70F7E0 (TargetingTimerFinished), 0x70DDD0
// (SetCurrentWeaponStage), 0x70DE00 (SetGattlingValue), 0x70E380
// (GetInvulnerabilityTintIntensity), 0x70E4B0 (GetAirstrikeTintIntensity),
// 0x70FEC0 (IsBeingDrained), 0x70FBD0 (IsDeactivated), 0x70ECE0
// (RecoilData::Fire), 0x70ED10 (RecoilData::Update). Expected values worked
// out by hand from the pseudocode (the tint curves in the comments).
#include "game/globals.h"
#include "w12a_typerules.h"
#include "w13a_lastingrules.h"
#include "fakes.h"
#include "house/houseclass.h"
#include "techno/technoclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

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

// A techno whose two virtuals answer from one type.
class TypedTechno : public FakeTechno
{
public:
	TechnoTypeClass * TypePtr = nullptr;
	TechnoTypeClass * GetTechnoType() const override { return TypePtr; }
	WeaponStruct * GetWeapon(int index) override { return TypePtr->GetWeapon(index); }
};

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	// Type destructors tell the rules (w13a_lastingrules.h).
	W13a::UseLastingRules();
	static BuildingTypeClass type;  // TechnoTypeClass is abstract; a type is not copyable (its voxel caches)
	TypedTechno techno{};  // value-initialized: every field starts at zero
	techno.TypePtr = &type;

	// HasAbility.
	type.VeteranAbilities.Flags[2] = true;
	type.EliteAbilities.Flags[5] = true;
	techno.Veterancy.Veterancy = 0.0f;
	Check("rookie has no ability", !techno.HasAbility(2) && !techno.HasAbility(5));
	techno.Veterancy.Veterancy = 1.0f;
	Check("veteran has veteran ability", techno.HasAbility(2));
	Check("veteran lacks elite ability", !techno.HasAbility(5));
	techno.Veterancy.Veterancy = 2.0f;
	Check("elite has both", techno.HasAbility(2) && techno.HasAbility(5));
	Check("elite lacks an unset one", !techno.HasAbility(0));

	// GetTurretWeapon.
	type.TurretCount = 0;
	techno.CurrentWeaponNumber = 1;
	Check("single turret -> weapon 0", techno.GetTurretWeapon() == &type.Weapon[0]);
	type.TurretCount = 2;
	Check("multi turret -> current weapon", techno.GetTurretWeapon() == &type.Weapon[1]);

	// CombatDamage.
	WeaponTypeClass primary;
	primary.AmbientDamage = 10;
	primary.Damage = 100;
	WeaponTypeClass secondary;
	secondary.AmbientDamage = 0;
	secondary.Damage = 50;
	type.Weapon[0].WeaponType = &primary;
	type.Weapon[1].WeaponType = &secondary;
	Check("damage of slot 0", techno.CombatDamage(0) == 110);
	Check("damage of slot 1", techno.CombatDamage(1) == 50);
	Check("damage of an empty slot", techno.CombatDamage(2) == 0);
	type.TurretCount = 0;
	Check("average of both on one turret", techno.CombatDamage(-1) == 80);
	type.Weapon[1].WeaponType = nullptr;
	Check("average of the one that exists", techno.CombatDamage(-1) == 110);
	type.Weapon[0].WeaponType = nullptr;
	Check("no weapons", techno.CombatDamage(-1) == 0);
	type.Weapon[0].WeaponType = &primary;
	type.Weapon[1].WeaponType = &secondary;
	type.TurretCount = 2;
	type.IsGattling = false;
	techno.CurrentWeaponNumber = 1;
	Check("multi turret -> current weapon's damage", techno.CombatDamage(-1) == 50);
	techno.CurrentWeaponNumber = 0;
	Check("multi turret -> weapon 0's damage", techno.CombatDamage(-1) == 110);
	type.IsGattling = true;
	Check("gattling averages again", techno.CombatDamage(-1) == 80);

	// GetControllingHouse: in a skirmish, control is being the current
	// player; the house test reads SessionClass::Instance.GameMode.
	HouseClass owner{};
	owner.ArrayIndex = 3;
	HouseClass player{};
	player.ArrayIndex = 0;
	techno.Owner = &owner;
	SessionClass::Instance.GameMode = 1;
	HouseClass::CurrentPlayer = &player;
	Check("not controlled -> owner's index", techno.GetControllingHouse() == 3);
	HouseClass::CurrentPlayer = &owner;
	Check("controlled -> current player's index", techno.GetControllingHouse() == 3);
	player.ArrayIndex = 6;
	SessionClass::Instance.GameMode = 0;  // campaign: control is a flag
	owner.IsInPlayerControl = true;
	HouseClass::CurrentPlayer = &player;
	Check("campaign control -> current player's index", techno.GetControllingHouse() == 6);
	HouseClass::CurrentPlayer = nullptr;
	Check("no current player -> owner's index", techno.GetControllingHouse() == 3);

	// IsMindControlled.
	Check("not mind controlled", !techno.IsMindControlled());
	techno.MindControlledByAUnit = true;
	Check("flag alone", techno.IsMindControlled());
	techno.MindControlledByAUnit = false;
	techno.MindControlledBy = &techno;
	Check("controller alone", techno.IsMindControlled());
	techno.MindControlledBy = nullptr;

	// TargetingTimerFinished.
	techno.TargetingTimer = CDTimerClass{};
	Check("never started, nothing left", techno.TargetingTimerFinished());
	techno.TargetingTimer.TimeLeft = 45;
	Check("never started, time left", !techno.TargetingTimerFinished());
	techno.TargetingTimer.StartTime = 100;
	Unsorted::CurrentFrame = 120;
	Check("running", !techno.TargetingTimerFinished());
	Unsorted::CurrentFrame = 145;
	Check("ran out", techno.TargetingTimerFinished());
	Unsorted::CurrentFrame = 1000;
	Check("long over", techno.TargetingTimerFinished());

	// Gattling setters.
	techno.CurrentGattlingStage = 7;
	techno.SetCurrentWeaponStage(-1);
	Check("negative stage ignored", techno.CurrentGattlingStage == 7);
	techno.SetCurrentWeaponStage(3);
	Check("stage set", techno.CurrentGattlingStage == 3);
	techno.GattlingValue = 9;
	techno.SetGattlingValue(-2);
	Check("negative value ignored", techno.GattlingValue == 9);
	techno.SetGattlingValue(0);
	Check("value set", techno.GattlingValue == 0);

	// Invulnerability tint. Timer never started: left = TimeLeft.
	techno.IronTintTimer = CDTimerClass{};
	techno.IronTintStage = 0;
	Check("tint stage 0 unchanged", techno.GetInvulnerabilityTintIntensity(1000) == 1000);
	techno.IronTintStage = 2;
	Check("tint stage 2: 512 * 1000 / 256", techno.GetInvulnerabilityTintIntensity(1000) == 2000);
	Check("tint stage 2 capped", techno.GetInvulnerabilityTintIntensity(1500) == 2000);
	techno.IronTintStage = 6;
	Check("tint stage 6: 51 * 1000 / 256", techno.GetInvulnerabilityTintIntensity(1000) == 199);
	techno.IronTintStage = 1;
	techno.IronTintTimer.TimeLeft = 12;
	Check("tint stage 1 with 12 left", techno.GetInvulnerabilityTintIntensity(1000) == 0);
	techno.IronTintTimer.StartTime = 0;
	Unsorted::CurrentFrame = 6;
	Check("tint stage 1 with 6 left", techno.GetInvulnerabilityTintIntensity(1000) == 1000);
	techno.IronTintTimer = CDTimerClass{};
	techno.IronTintStage = 3;
	Check("tint stage 3 at 0: 1020 / 20 = 51", techno.GetInvulnerabilityTintIntensity(1000) == 199);
	techno.IronTintStage = 4;
	Check("tint stage 4 at 0: 1024 / 8", techno.GetInvulnerabilityTintIntensity(1000) == 500);
	techno.IronTintTimer.TimeLeft = 20;
	// 20 * -77 + 1024 = -516; / 8 toward zero = -64; * 1000 >> 8 = -250.
	Check("tint stage 4 at 20 goes negative", techno.GetInvulnerabilityTintIntensity(1000) == -250);
	techno.IronTintTimer.TimeLeft = 0;
	techno.IronTintStage = 5;
	Check("tint stage 5 at 0: 816 / 16 = 51", techno.GetInvulnerabilityTintIntensity(1000) == 199);
	techno.IronTintStage = 7;
	Check("tint stage 7 at 0: 3072 / 6 = 512", techno.GetInvulnerabilityTintIntensity(1000) == 2000);
	techno.IronTintStage = 8;
	Check("tint stage 8", techno.GetInvulnerabilityTintIntensity(100) == 200);
	techno.IronTintStage = 9;
	Check("tint stage 9 at 0: 20 * 256 / 20", techno.GetInvulnerabilityTintIntensity(1000) == 1000);
	techno.IronTintStage = 10;
	Check("tint stage 10 unchanged", techno.GetInvulnerabilityTintIntensity(1000) == 1000);

	// Airstrike tint.
	techno.AirstrikeTintTimer = CDTimerClass{};
	techno.AirstrikeTintStage = 0;
	Check("airstrike stage 0 unchanged", techno.GetAirstrikeTintIntensity(700) == 700);
	techno.AirstrikeTintStage = 6;
	Check("airstrike stage 6: 256 * 700 / 256", techno.GetAirstrikeTintIntensity(700) == 700);
	techno.AirstrikeTintStage = 4;
	Check("airstrike stage 4 at 0: 128 * 256 / 64 = 512", techno.GetAirstrikeTintIntensity(1000) == 2000);
	techno.AirstrikeTintStage = 5;
	Check("airstrike stage 5 at 0: 64 * 256 / 64 = 256", techno.GetAirstrikeTintIntensity(1000) == 1000);
	techno.AirstrikeTintStage = 3;
	Check("airstrike stage 3 at 0", techno.GetAirstrikeTintIntensity(1000) == 1000);
	techno.AirstrikeTintStage = 7;
	techno.AirstrikeTintTimer.TimeLeft = 12;
	Check("airstrike stage 7 with 12 left", techno.GetAirstrikeTintIntensity(1000) == 0);
	techno.AirstrikeTintStage = 2;
	Check("airstrike stage 2 capped", techno.GetAirstrikeTintIntensity(1500) == 2000);

	// Drain and deactivation flags.
	Check("not drained", !techno.IsBeingDrained());
	techno.DrainingMe = &techno;
	Check("drained", techno.IsBeingDrained());
	Check("active", !techno.IsDeactivated());
	techno.Deactivated = true;
	Check("deactivated", techno.IsDeactivated());

	// RecoilData: travel 6 over 3 frames, hold 2, recover 3.
	RecoilData recoil{};
	recoil.Travel = 6;
	recoil.CompressFrames = 3;
	recoil.HoldFrames = 2;
	recoil.RecoverFrames = 3;
	recoil.Fire();
	Check("fire compresses", recoil.State == RecoilData::Compressing && recoil.TravelFramesLeft == 3 && recoil.TravelPerFrame == 2.0f);
	recoil.Update();
	Check("frame 1", recoil.TravelSoFar == 2.0f && recoil.TravelFramesLeft == 2 && recoil.State == RecoilData::Compressing);
	recoil.Update();
	recoil.Update();
	Check("compressed -> holding", recoil.TravelSoFar == 6.0f && recoil.State == RecoilData::Holding
		&& recoil.TravelFramesLeft == 2 && recoil.TravelPerFrame == 0.0f);
	recoil.Update();
	Check("holding", recoil.State == RecoilData::Holding && recoil.TravelFramesLeft == 1 && recoil.TravelSoFar == 6.0f);
	recoil.Update();
	Check("held -> recovering", recoil.State == RecoilData::Recovering && recoil.TravelFramesLeft == 3 && recoil.TravelPerFrame == -2.0f);
	recoil.Update();
	recoil.Update();
	Check("recovering", recoil.State == RecoilData::Recovering && recoil.TravelSoFar == 2.0f && recoil.TravelFramesLeft == 1);
	recoil.Update();
	Check("recovered -> inactive", recoil.State == RecoilData::Inactive && recoil.TravelSoFar == 0.0f);
	recoil.Update();
	Check("inactive stays", recoil.State == RecoilData::Inactive && recoil.TravelSoFar == 0.0f);

	// No travel: nothing starts. Compress frames below 1 count as 1; a hold
	// of one frame goes straight on to recovering.
	RecoilData still{};
	still.Fire();
	Check("no travel, no recoil", still.State == RecoilData::Inactive);
	RecoilData quick{};
	quick.Travel = 6;
	quick.CompressFrames = 0;
	quick.HoldFrames = 1;
	quick.RecoverFrames = 0;
	quick.Fire();
	Check("compress frames at least 1", quick.TravelFramesLeft == 1 && quick.TravelPerFrame == 6.0f);
	quick.Update();
	Check("one-frame hold skipped", quick.State == RecoilData::Recovering && quick.TravelFramesLeft == 1 && quick.TravelPerFrame == -6.0f);
	quick.Update();
	Check("quick recoil over", quick.State == RecoilData::Inactive && quick.TravelSoFar == 0.0f);

	W13a::UseLastingRules();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
