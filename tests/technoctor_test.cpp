// VERIFIES 0x65A750 (RadioClass::RadioClass), VERIFIES 0x6F2B40
// (TechnoClass::TechnoClass(HouseClass*)) and VERIFIES 0x74FF30
// (VeterancyStruct::VeterancyStruct). Expected values read by hand from
// the constructors' stores (pseudocode and disassembly), field names from
// YRpp's layout.
#include "fakes.h"

#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "scenario/scenarioclass.h"

#include <cstdio>
#include <cstring>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A techno with an owner handed to the real constructor.
class OwnedTechno : public Concrete<TechnoClass>
{
public:
	explicit OwnedTechno(HouseClass * owner) : Concrete<TechnoClass>(owner) {}
	AbstractType WhatAmI() const override { return AbstractType::Unit; }
	ObjectTypeClass * GetType() const override { return nullptr; }
};

bool Started(CDTimerClass const & timer, int frame, int left)
{
	return timer.StartTime == frame && timer.TimeLeft == left;
}

unsigned long long Bits(double value)
{
	unsigned long long bits = 0;
	std::memcpy(&bits, &value, sizeof bits);
	return bits;
}

} // namespace

int main()
{
	// VeterancyStruct.
	{
		VeterancyStruct fresh;
		Check("a fresh veterancy is a rookie's", fresh.Veterancy == 0.0f && !fresh.IsVeteran() && !fresh.IsElite());
	}

	// RadioClass.
	{
		FakeRadio radio;
		Check("one link slot of its own", radio.RadioLinks.Capacity == 1 && radio.RadioLinks.Items != nullptr
			&& radio.RadioLinks.IsAllocated && radio.RadioLinks.IsInitialized);
		Check("the slot is empty", radio.RadioLinks.Items[0] == nullptr && !radio.HasAnyLink() && radio.HasFreeLink());
		Check("no commands heard", radio.LastCommands[0] == 0 && radio.LastCommands[1] == 0 && radio.LastCommands[2] == 0);
		Check("the mission layer was built first", radio.InLimbo && radio.IsAlive && radio.Health == 0xFF);
	}

	// TechnoClass without a scenario: the random word stays 0.
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = nullptr;
	Unsorted::CurrentFrame = 1234;
	int const before = TechnoClass::Array.Count;
	int const beforeHouse = TechnoClass::NotifyInvalidHouse.Count;
	HouseClass * const owner = reinterpret_cast<HouseClass *>(0x1230);
	{
		OwnedTechno t(owner);
		Check("flagged as a techno", (t.AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0);
		Check("owner and initial owner", t.Owner == owner && t.InitialOwner == owner && t.GetOwningHouse() == owner);
		Check("joined TechnoClass::Array", TechnoClass::Array.Count == before + 1 && TechnoClass::Array.Items[before] == &t
			&& &TechnoClass::Array == &InitialValues::TechnoClass_Array);
		Check("joined the house-expiry list", TechnoClass::NotifyInvalidHouse.Count == beforeHouse + 1
			&& TechnoClass::NotifyInvalidHouse.Items[beforeHouse] == &t);
		Check("no scenario: the random word is 0", t.unknown_short_3C8 == 0);

		Check("flashing off", t.Flashing.DurationRemaining == 0 && !t.Flashing.FlashingNow);
		Check("animation stage", t.Animation.Value == 0 && !t.Animation.HasChanged && Started(t.Animation.Timer, 1234, 0)
			&& t.Animation.Rate == 0 && t.Animation.Step == 1);
		Check("no passengers", t.Passengers.NumPassengers == 0 && t.Passengers.FirstPassenger == nullptr && t.Transporter == nullptr);
		Check("last fire frame -100", t.LastFireBulletFrame == -100);
		Check("turret numbers -1", t.CurrentTurretNumber == -1 && t.unknown_int_128 == -1);
		Check("weapon and ranking", t.CurrentWeaponNumber == 0 && t.CurrentRanking == -1 && t.CurrentGattlingStage == 0
			&& t.GattlingValue == 0 && t.TurretAnimFrame == 0);
		Check("rookie", t.Veterancy.Veterancy == 0.0f);
		Check("multipliers 1.0", Bits(t.ArmorMultiplier) == 0x3FF0000000000000ull && Bits(t.FirepowerMultiplier) == 0x3FF0000000000000ull);
		Check("timers started at the frame", Started(t.IdleActionTimer, 1234, 0) && Started(t.RadarFlashTimer, 1234, 0)
			&& Started(t.IronCurtainTimer, 1234, 0) && Started(t.IronTintTimer, 1234, 0) && Started(t.AirstrikeTimer, 1234, 0)
			&& Started(t.AirstrikeTintTimer, 1234, 0) && Started(t.InfantryBlinkTimer, 1234, 0)
			&& Started(t.DisguiseBlinkTimer, 1234, 0) && Started(t.ReloadTimer, 1234, 0) && Started(t.CloakDelayTimer, 1234, 0)
			&& Started(t.RearmTimer, 1234, 0) && Started(t.TargetLaserTimer, 1234, 0));
		Check("targeting timer: 45 frames", Started(t.TargetingTimer, 1234, 45) && !t.TargetingTimerFinished());
		Check("iron tint stage 10", t.IronTintStage == 10);
		Check("group -1", t.Group == -1 && t.DisplayProductionTo == 0);
		Check("cloak stage", t.CloakState == 0 && t.CloakProgress.Value == 0 && Started(t.CloakProgress.Timer, 1234, 0)
			&& t.CloakProgress.Rate == 0 && t.CloakProgress.Step == 1);
		Check("sight memory empty", t.LastSightCoords.X == 0 && t.LastSightCoords.Y == 0 && t.LastSightCoords.Z == 0
			&& t.LastSightRange == 0 && t.LastSightHeight == 0);
		Check("chrono destination empty", t.ChronoDestCoords.X == 0 && t.ChronoDestCoords.Y == 0 && t.ChronoDestCoords.Z == 0);
		Check("no targets or controllers", t.Target == nullptr && t.LastTarget == nullptr && t.CaptureManager == nullptr
			&& t.MindControlledBy == nullptr && !t.MindControlledByAUnit && t.MindControlledByHouse == nullptr
			&& t.SpawnManager == nullptr && t.SpawnOwner == nullptr && t.SlaveManager == nullptr && t.SlaveOwner == nullptr
			&& t.OriginallyOwnedByHouse == nullptr && t.BunkerLinkedItem == nullptr);
		Check("ammo -1", t.Ammo == -1 && t.Value == 0 && t.ChargeTurretDelay == 0);
		Check("no hijacker", t.HijackerInfantryType == -1);
		Check("no ore", t.Tiberium.GetTotalAmount() == 0.0f);
		Check("unload timer", Started(t.UnloadTimer.ActionTimer, 1234, 0) && t.UnloadTimer.Rate2 == 0 && !t.UnloadTimer.State1
			&& !t.UnloadTimer.State2);
		// 3 << 8.
		Check("barrel facing turns at 3", t.BarrelFacing.DesiredFacing.Raw == 0 && t.BarrelFacing.StartFacing.Raw == 0
			&& Started(t.BarrelFacing.RotationTimer, 1234, 0) && t.BarrelFacing.ROT.Raw == 0x300);
		Check("body and turret facings have no rate", t.PrimaryFacing.ROT.Raw == 0 && t.SecondaryFacing.ROT.Raw == 0
			&& Started(t.PrimaryFacing.RotationTimer, 1234, 0) && Started(t.SecondaryFacing.RotationTimer, 1234, 0)
			&& t.PrimaryFacing.DesiredFacing.Raw == 0 && t.SecondaryFacing.StartFacing.Raw == 0);
		Check("state flags clear", !t.CountedAsOwned && !t.IsSinking && !t.WasSinkingAlready && !t.IsUseless && !t.HasBeenAttacked
			&& !t.Cloakable && !t.IsPrimaryFactory && !t.Spawned && !t.IsInPlayfield);
		Check("turret recoil 2/1/1/1", t.TurretRecoil.Travel == 2 && t.TurretRecoil.CompressFrames == 1
			&& t.TurretRecoil.RecoverFrames == 1 && t.TurretRecoil.HoldFrames == 1 && t.TurretRecoil.TravelSoFar == 0.0f
			&& t.TurretRecoil.State == RecoilData::Inactive);
		Check("barrel recoil 2/1/1/1", t.BarrelRecoil.Travel == 2 && t.BarrelRecoil.CompressFrames == 1
			&& t.BarrelRecoil.RecoverFrames == 1 && t.BarrelRecoil.HoldFrames == 1 && t.BarrelRecoil.TravelSoFar == 0.0f
			&& t.BarrelRecoil.State == RecoilData::Inactive);
		Check("recruitable both ways", t.RecruitableA && t.RecruitableB && t.SightIncrease == 0 && !t.IsRadarTracked
			&& !t.IsOnCarryall && !t.IsTether && !t.IsAlternativeTether);
		Check("target vectors empty", t.CurrentTargetThreatValues.Count == 0 && t.CurrentTargetThreatValues.Items == nullptr
			&& t.CurrentTargetThreatValues.CapacityIncrement == 10 && t.CurrentTargets.Count == 0
			&& t.CurrentTargets.CapacityIncrement == 10 && t.AttackedTargets.Count == 0 && t.AttackedTargets.Capacity == 0
			&& t.AttackedTargets.CapacityIncrement == 10 && t.AttackedTargets.IsInitialized && !t.AttackedTargets.IsAllocated);
		Check("quirk: the turret sound counts as playing", t.IsTurretRotateSoundPlaying == 1 && t.TurretIsRotating == 0
			&& !t.IsGattlingSoundPlaying && !t.IsUnusedGattlingSoundPlaying);
		Check("sound controllers idle", t.TurretRotateSoundController.Event == nullptr && t.GattlingSoundController.Stamp == 0
			&& t.UnusedGattlingSoundController.EventType == nullptr && t.QueuedVoiceSoundController.Event == nullptr);
		Check("no queued voice", t.QueuedVoiceIndex == 0xFFFFFFFFu && t.unknown_4F4 == 0xFFFFFFFFu && !t.unknown_bool_4F8
			&& t.unknown_4FC == 1234u);
		Check("tail pointers null", t.QueueUpToEnter == nullptr && t.EMPLockRemaining == 0 && t.FiringRadBeam == nullptr
			&& t.PlanningToken == nullptr && t.Disguise == nullptr && t.DisguisedAsHouse == nullptr);
		Check("no particle systems", t.FireParticleSystem == nullptr && t.SparkParticleSystem == nullptr
			&& t.NaturalParticleSystem == nullptr && t.DamageParticleSystem == nullptr && t.RailgunParticleSystem == nullptr
			&& t.unk1ParticleSystem == nullptr && t.unk2ParticleSystem == nullptr && t.FiringParticleSystem == nullptr
			&& t.Wave == nullptr);
		Check("the radio layer was built first", t.RadioLinks.Capacity == 1 && t.RadioLinks.Items[0] == nullptr);

		// A second techno goes after the first.
		FakeTechno second;
		Check("a default-built techno has no owner", second.Owner == nullptr && second.InitialOwner == nullptr
			&& (second.AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0);
		Check("appended after the first", TechnoClass::Array.Count == before + 2 && TechnoClass::Array.Items[before + 1] == &second);
	}

	// With a scenario: the low word of the next draw of its generator. The
	// expected value comes from a twin generator with the same seed.
	{
		static ScenarioClass scenario;
		scenario.Random = Randomizer(4321u);
		Randomizer twin(4321u);
		ScenarioClass::Instance = &scenario;
		OwnedTechno t(owner);
		short const expected = static_cast<short>(twin.Random());
		Check("the random word is the low word of one draw", t.unknown_short_3C8 == expected);
		Check("exactly one draw was made", scenario.Random.Random() == twin.Random());
	}
	ScenarioClass::Instance = savedScenario;

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
