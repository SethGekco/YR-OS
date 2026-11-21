// VERIFIES 0x7099D0 (TechnoClass::KickOutUnit)
// VERIFIES 0x7013A0 (TechnoClass::Override_Mission)
// VERIFIES 0x7013E0 (TechnoClass::Mission_Revert)
// VERIFIES 0x70C5A0 (TechnoClass::IsCloakable)
// VERIFIES 0x6F3280 (TechnoClass::CanScatter)
// VERIFIES 0x6F9E10 (TechnoClass::IsVoxel)
// VERIFIES 0x708BC0 (TechnoClass::GetStoragePercentage)
// VERIFIES 0x6F3950 (TechnoClass::GetCrewCount)
// VERIFIES 0x70D980 (TechnoClass::GotHijacked)
// VERIFIES 0x708D70 (TechnoClass::GetRealFacing)
// VERIFIES 0x701190 (TechnoClass::IsPowerOnline)
// VERIFIES 0x708D90 (TechnoClass::QueueVoice)
// VERIFIES 0x70EFD0 (TechnoClass::IsUnderEMP)
// VERIFIES 0x70D670 (TechnoClass::DecreaseAmmo)
// VERIFIES 0x70DD50 (TechnoClass::IsAreaFire)
// VERIFIES 0x70DD70 (TechnoClass::IsNotSprayAttack)
// VERIFIES 0x70DD90 (TechnoClass::GetSecondaryWeaponIndex)
// VERIFIES 0x70DDA0 (TechnoClass::IsNotSprayAttack2)
// VERIFIES 0x70E120 (TechnoClass::GetDeployWeapon)
// VERIFIES 0x6F60C0 (TechnoClass::vt_entry_448)
// VERIFIES 0x70D190 (TechnoClass::GetFlashingIntensity)
// VERIFIES 0x7099E0 (TechnoClass::IsItTimeForIdleActionYet)
// VERIFIES 0x709A20 (TechnoClass::vt_entry_47C)
// VERIFIES 0x70F000 (TechnoClass::RespondMegaEventMission)
// VERIFIES 0x70F010 (TechnoClass::ClearMegaMissionData)
// VERIFIES 0x70F020 (TechnoClass::HaveMegaMission)
// VERIFIES 0x70F030 (TechnoClass::HaveAttackMoveTarget)
// VERIFIES 0x70F040 (TechnoClass::GetMegaMission)
// VERIFIES 0x70F050 (TechnoClass::GetAttackMoveCoords)
// VERIFIES 0x70F070 (TechnoClass::CanUseWaypoint)
// VERIFIES 0x70F090 (TechnoClass::CanAttackOnTheMove)
// VERIFIES 0x70F0E0 (TechnoClass::MegaMissionIsAttackMove)
// VERIFIES 0x70F0F0 (TechnoClass::ContinueMegaMission)
// VERIFIES 0x70F100 (TechnoClass::UpdateAttackMove)
// VERIFIES 0x711E80 (TechnoTypeClass::CanUseWaypoint)
// VERIFIES 0x711E90 (TechnoTypeClass::CanAttackMove)
// VERIFIES 0x711EC0 (TechnoTypeClass::GetOwners)
// Expected values by hand from the pseudocode and the disassembly (the
// storage fraction 300 / 700 is the chopped double quotient, compared
// with the one FPU::Chop_Divide gives and bracketed by hand).
#include "fakes.h"
#include "w13a_lastingrules.h"
#include "event/eventclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "runtime/fpu.h"
#include "session/sessionclass.h"
#include "team/scriptclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// TechnoTypeClass is abstract (WhatAmI); a concrete kind for the test,
// default constructed (no array membership).
class PlainTechnoType : public TechnoTypeClass
{
public:
	PlainTechnoType() = default;
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
};

} // namespace

int main()
{
	// Type destructors tell the rules (w13a_lastingrules.h).
	W13a::UseLastingRules();
	int const savedMode = SessionClass::Instance.GameMode;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	int const savedFrame = Unsorted::CurrentFrame;

	static PlainTechnoType type;
	static HouseClass house;
	static ScriptClass bystander, other;
	FakeTechno techno;
	techno.TypePtr = &type;
	techno.Owner = &house;

	// Slot 64.
	Check("KickOutUnit lets nothing out", techno.KickOutUnit(&techno, CellStruct{3, 4}) == 0);

	// Slots 125 and 126: the target is parked in LastTarget and handed
	// back by the revert; the fake records what SetTarget (slot 242) got.
	{
		AbstractClass * const first = reinterpret_cast<AbstractClass *>(&bystander);
		AbstractClass * const second = reinterpret_cast<AbstractClass *>(&other);
		techno.Target = first;
		techno.CurrentMission = Mission::Guard;
		techno.QueuedMission = Mission::None;
		techno.SuspendedMission = Mission::None;
		techno.Override_Mission(Mission::Attack, second, nullptr);
		Check("Override_Mission keeps the old target", techno.LastTarget == first);
		Check("Override_Mission suspends through MissionClass",
			techno.CurrentMission == Mission::Attack && techno.SuspendedMission == Mission::Guard);
		Check("Override_Mission sets the target", techno.TargetsSet == 1 && techno.LastTargetSet == second);
		Check("Mission_Revert succeeds", techno.Mission_Revert());
		Check("Mission_Revert restores the mission",
			techno.CurrentMission == Mission::Guard && techno.SuspendedMission == Mission::None);
		Check("Mission_Revert hands LastTarget back", techno.TargetsSet == 2 && techno.LastTargetSet == first);
		Check("Mission_Revert with nothing suspended", !techno.Mission_Revert() && techno.TargetsSet == 2);
		techno.Target = nullptr;
		techno.LastTarget = nullptr;
	}

	// Slot 162.
	techno.Cloakable = false;
	Check("not cloakable", !techno.IsCloakable());
	techno.Cloakable = true;
	Check("cloakable", techno.IsCloakable());

	// Slot 163: Sleep (0), Sticky (6) and Unload (16) refuse; so does a train.
	type.IsTrain = false;
	techno.QueuedMission = Mission::None;
	techno.CurrentMission = Mission::Guard;
	Check("guarding object scatters", techno.CanScatter());
	techno.CurrentMission = Mission::Sleep;
	Check("sleeping object stays", !techno.CanScatter());
	techno.CurrentMission = Mission::Sticky;
	Check("sticky object stays", !techno.CanScatter());
	techno.CurrentMission = Mission::Unload;
	Check("unloading object stays", !techno.CanScatter());
	techno.CurrentMission = Mission::Move;
	type.IsTrain = true;
	Check("train stays", !techno.CanScatter());
	type.IsTrain = false;
	Check("moving object scatters", techno.CanScatter());

	// Slot 166: the first byte of the VoxLib decides.
	{
		alignas(4) char library[16] = {};
		type.MainVoxel.VXL = nullptr;
		Check("no voxel", !techno.IsVoxel());
		type.MainVoxel.VXL = reinterpret_cast<VoxLib *>(library);
		Check("loaded voxel", techno.IsVoxel());
		library[0] = 1;
		Check("voxel that failed to load", !techno.IsVoxel());
		type.MainVoxel.VXL = nullptr;
	}

	// Slot 173: 300 of 700; 300 / 700 = 0.428571..., between 3/7 - 1e-15
	// and 3/7 + 1e-15 and equal to the chopped quotient.
	{
		type.Storage = 0;
		techno.Tiberium.Tiberiums[0] = 100.0f;
		Check("no storage, no fraction", techno.GetStoragePercentage() == 0.0);
		type.Storage = 700;
		techno.Tiberium.Tiberiums[0] = 100.0f;
		techno.Tiberium.Tiberiums[1] = 200.0f;
		techno.Tiberium.Tiberiums[2] = 0.0f;
		techno.Tiberium.Tiberiums[3] = 0.0f;
		double const fraction = techno.GetStoragePercentage();
		Check("storage fraction", fraction == FPU::Chop_Divide(300.0, 700.0));
		Check("storage fraction bracket", fraction > 0.428571428571427 && fraction < 0.428571428571430);
		type.Storage = 300;
		Check("full storage", techno.GetStoragePercentage() == 1.0);
		type.Storage = 0;
	}

	// Slot 180.
	type.Crewed = false;
	Check("no crew", techno.GetCrewCount() == 0);
	type.Crewed = true;
	Check("one crew", techno.GetCrewCount() == 1);

	// Slots 184, 274, 287, 298, 307: nothing happens.
	techno.GotHijacked();
	techno.vt_entry_448(nullptr, nullptr);
	techno.vt_entry_47C(reinterpret_cast<AbstractClass *>(&bystander));
	techno.ClearMegaMissionData();
	techno.UpdateAttackMove();

	// Slots 170 and 194: a facing that is not turning answers the desired
	// direction, padding word and all.
	{
		techno.PrimaryFacing.DesiredFacing = DirStruct{0x4000, 0x1234};
		techno.PrimaryFacing.ROT = DirStruct{0, 0};
		DirStruct result{1, 1};
		DirStruct * const returned = techno.GetRealFacing(&result);
		Check("GetRealFacing returns the buffer", returned == &result);
		Check("GetRealFacing is the primary facing", result.Raw == 0x4000 && result.Padding == 0x1234);
	}

	// Slot 212.
	Check("no power to be online", !techno.IsPowerOnline());

	// Slot 213: needs move feedback, a real index and the local player.
	{
		Check("move feedback starts on", TechnoClass::MoveFeedback);
		SessionClass::Instance.GameMode = 1;
		HouseClass::CurrentPlayer = &house;
		techno.QueuedVoiceIndex = 7;
		techno.QueueVoice(-1);
		Check("index -1 is not queued", techno.QueuedVoiceIndex == 7);
		techno.QueueVoice(12);
		Check("voice queued", techno.QueuedVoiceIndex == 12);
		TechnoClass::MoveFeedback = false;
		techno.QueueVoice(13);
		Check("no feedback, nothing queued", techno.QueuedVoiceIndex == 12);
		TechnoClass::MoveFeedback = true;
		HouseClass::CurrentPlayer = nullptr;
		techno.QueueVoice(14);
		Check("another player's object queues nothing", techno.QueuedVoiceIndex == 12);
		HouseClass::CurrentPlayer = savedPlayer;
		SessionClass::Instance.GameMode = savedMode;
	}

	// Slot 223: a signed comparison.
	techno.EMPLockRemaining = 0;
	Check("no EMP", !techno.IsUnderEMP());
	techno.EMPLockRemaining = 1;
	Check("EMP", techno.IsUnderEMP());
	techno.EMPLockRemaining = 0x80000000u;
	Check("negative count is no EMP", !techno.IsUnderEMP());
	techno.EMPLockRemaining = 0;

	// Slot 228.
	techno.Ammo = 2;
	techno.DecreaseAmmo();
	techno.DecreaseAmmo();
	Check("ammo runs out", techno.Ammo == 0);
	techno.DecreaseAmmo();
	Check("ammo stays at zero", techno.Ammo == 0);
	techno.Ammo = -1;
	techno.DecreaseAmmo();
	Check("unlimited ammo stays", techno.Ammo == -1);

	// Slots 248 to 252: the deploy weapon is slot 1, or slot 0 of a
	// SprayAttack type.
	{
		static WeaponTypeClass primary, secondary;
		type.Weapon[0].WeaponType = &primary;
		type.Weapon[1].WeaponType = &secondary;
		type.SprayAttack = false;
		primary.AreaFire = false;
		secondary.AreaFire = true;
		Check("secondary weapon index", techno.GetSecondaryWeaponIndex() == 1);
		Check("not a spray attack", techno.IsNotSprayAttack() == 1 && techno.IsNotSprayAttack2() == 1);
		Check("deploy weapon is the secondary", techno.GetDeployWeapon() == &type.Weapon[1]);
		Check("area fire from the secondary", techno.IsAreaFire());
		type.SprayAttack = true;
		Check("spray attack", techno.IsNotSprayAttack() == 0 && techno.IsNotSprayAttack2() == 0);
		Check("deploy weapon is the primary", techno.GetDeployWeapon() == &type.Weapon[0]);
		Check("no area fire from the primary", !techno.IsAreaFire());
		type.Weapon[0].WeaponType = nullptr;
		Check("no weapon type, no area fire", !techno.IsAreaFire());
		type.SprayAttack = false;
		type.Weapon[1].WeaponType = nullptr;
	}

	// Slot 281: bit 1 of the flash count switches 2000 / 500 at 1500.
	techno.Flashing.DurationRemaining = 4;
	Check("not flashing keeps the brightness", techno.GetFlashingIntensity(1234) == 1234);
	techno.Flashing.DurationRemaining = 6;
	Check("flash brightens", techno.GetFlashingIntensity(1500) == 2000);
	Check("flash darkens", techno.GetFlashingIntensity(1501) == 500);
	Check("flash of a negative brightness", techno.GetFlashingIntensity(-5) == 2000);
	techno.Flashing.DurationRemaining = 3;
	Check("bit 1 of an odd count", techno.GetFlashingIntensity(100) == 2000);
	techno.Flashing.DurationRemaining = 0;

	// Slot 285: the timer's time left is zero.
	{
		Unsorted::CurrentFrame = 1000;
		techno.IdleActionTimer.StartTime = -1;
		techno.IdleActionTimer.TimeLeft = 0;
		Check("stopped timer with nothing left", techno.IsItTimeForIdleActionYet());
		techno.IdleActionTimer.TimeLeft = 5;
		Check("stopped timer with time left", !techno.IsItTimeForIdleActionYet());
		techno.IdleActionTimer.StartTime = 990;
		techno.IdleActionTimer.TimeLeft = 11;
		Check("one frame to go", !techno.IsItTimeForIdleActionYet());
		techno.IdleActionTimer.TimeLeft = 10;
		Check("ran out this frame", techno.IsItTimeForIdleActionYet());
		techno.IdleActionTimer.TimeLeft = 3;
		Check("ran out long ago", techno.IsItTimeForIdleActionYet());
		techno.IdleActionTimer.StartTime = -1;
		techno.IdleActionTimer.TimeLeft = 0;
		Unsorted::CurrentFrame = savedFrame;
	}

	// Slot 297: the event's mission byte, read signed.
	{
		EventClass event(0, EventType::MegaMission);
		event.MegaMission.Mission = 5;
		Check("mega mission 5", techno.RespondMegaEventMission(&event) == Mission::Guard);
		event.MegaMission.Mission = 0xFF;
		Check("mega mission -1", techno.RespondMegaEventMission(&event) == Mission::None);
	}

	// Slots 299 to 306.
	Check("no mega mission", !techno.HaveMegaMission());
	Check("no attack-move target", !techno.HaveAttackMoveTarget());
	Check("mega mission is None", techno.GetMegaMission() == Mission::None);
	{
		CoordStruct coords{1, 2, 3};
		CoordStruct * const returned = techno.GetAttackMoveCoords(&coords);
		Check("attack-move coordinates", returned == &coords && coords.X == -1 && coords.Y == -1 && coords.Z == -1);
	}
	Check("mega mission is not an attack move", !techno.MegaMissionIsAttackMove());
	Check("nothing to continue", !techno.ContinueMegaMission());

	// Slots 303 and 304 with the type's slots 40 and 41.
	{
		static WeaponTypeClass gun;
		Check("type can use waypoints", type.CanUseWaypoint());
		Check("object can use waypoints", techno.CanUseWaypoint());
		type.Weapon[0].WeaponType = nullptr;
		type.PreventAttackMove = false;
		Check("unarmed type cannot attack-move", !type.CanAttackMove() && !techno.CanAttackOnTheMove());
		type.Weapon[0].WeaponType = &gun;
		Check("armed type can attack-move", type.CanAttackMove() && techno.CanAttackOnTheMove());
		type.PreventAttackMove = true;
		Check("PreventAttackMove", !type.CanAttackMove() && !techno.CanAttackOnTheMove());
		type.PreventAttackMove = false;
		type.Weapon[0].WeaponType = nullptr;
	}

	// TechnoTypeClass slot 28.
	{
		ObjectTypeClass const & asObjectType = type;
		type.OwnerFlags = 0x15;
		type.DoubleOwned = false;
		SessionClass::Instance.GameMode = 1;
		Check("owners of a plain type", asObjectType.GetOwners() == 0x15);
		type.DoubleOwned = true;
		Check("double owned in a skirmish", asObjectType.GetOwners() == 0x7FFFFFFFu);
		SessionClass::Instance.GameMode = 0;
		Check("double owned in the campaign", asObjectType.GetOwners() == 0x15);
		type.DoubleOwned = false;
		SessionClass::Instance.GameMode = savedMode;
	}

	W13a::UseLastingRules();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
