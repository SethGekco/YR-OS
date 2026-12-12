// VERIFIES 0x710AF0 (TechnoTypeClass::TechnoTypeClass(const char*,
// SpeedType)). Expected values read off the pseudocode by hand: every
// non-zero default the constructor stores, a sample of the zero ones, the
// constants decoded from their bit patterns, and the two lists the type
// joins.
#include "object/pointerexpirednotification.h"
#include "types/technotypeclass.h"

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

// TechnoTypeClass is abstract (WhatAmI); a concrete kind for the test.
class PlainTechnoType : public TechnoTypeClass
{
public:
	PlainTechnoType(char const * id, int speedType) : TechnoTypeClass(id, speedType) {}
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
};

unsigned long long Bits(double value)
{
	unsigned long long bits = 0;
	std::memcpy(&bits, &value, sizeof(bits));
	return bits;
}

unsigned int Bits(float value)
{
	unsigned int bits = 0;
	std::memcpy(&bits, &value, sizeof(bits));
	return bits;
}

} // namespace

int main()
{
	int const technoTypesBefore = TechnoTypeClass::Array.Count;
	int const notifyBefore = PointerExpiredNotification::NotifyInvalidType.Array.Count;
	int const objectTypesBefore = ObjectTypeClass::Array.Count;

	PlainTechnoType type("HTNK", 3);

	Check("base constructor ran", std::strcmp(type.ID, "HTNK") == 0 && std::strcmp(type.ImageFile, "HTNK") == 0);
	Check("IsLogic set", type.IsLogic);
	Check("speed type is the parameter", type.SpeedType == 3);
	Check("rates", type.WalkRate == 1 && type.IdleRate == 0);
	bool abilitiesClear = true;
	for (int i = 0; i < 18; ++i) {
		abilitiesClear = abilitiesClear && !type.VeteranAbilities.Flags[i] && !type.EliteAbilities.Flags[i];
	}
	Check("abilities clear", abilitiesClear);
	Check("threat coefficients zero", type.SpecialThreatValue == 0.0 && type.MyEffectivenessCoefficient == 0.0
	    && type.TargetEffectivenessCoefficient == 0.0 && type.TargetSpecialThreatCoefficient == 0.0
	    && type.TargetStrengthCoefficient == 0.0 && type.TargetDistanceCoefficient == 0.0
	    && type.ThreatAvoidanceCoefficient == 0.0);
	Check("slowdown distance", type.SlowdownDistance == 500);
	Check("deceleration bits", Bits(type.DecelerationFactor) == 0x3F60624DD2F1A9FCull);
	Check("acceleration bits", Bits(type.AccelerationFactor) == 0x3F9EB851EB851EB8ull);
	Check("cloaking speed", type.CloakingSpeed == 7);
	Check("locomotor class id", type.Locomotor.Data1 == 0x4A582747u && type.Locomotor.Data2 == 0x9839
	    && type.Locomotor.Data3 == 0x11D1 && type.Locomotor.Data4[0] == 0xB7 && type.Locomotor.Data4[1] == 0x09
	    && type.Locomotor.Data4[2] == 0x00 && type.Locomotor.Data4[3] == 0xA0 && type.Locomotor.Data4[4] == 0x24
	    && type.Locomotor.Data4[5] == 0xDD && type.Locomotor.Data4[6] == 0xAF && type.Locomotor.Data4[7] == 0xD1);
	// The same id as the executable's four dwords.
	unsigned int words[4];
	std::memcpy(words, &type.Locomotor, sizeof(words));
	Check("locomotor dwords", words[0] == 0x4A582747u && words[1] == 0x11D19839u && words[2] == 0xA00009B7u
	    && words[3] == 0xD1AFDD24u);
	Check("sizes", type.VoxelScaleX == 0.0 && type.VoxelScaleY == 0.0 && type.Weight == 1.0
	    && type.PhysicalSize == 2.0 && type.Size == 1.0 && type.SizeLimit == 0.0);
	Check("unknown 398", type.unknown_int_398 == 15 && type.VHPScan == 0 && !type.HoverAttack);
	Check("roll angle bits", Bits(type.RollAngle) == 0x3FE0C152382D7365ull);
	Check("pitch speed", type.PitchSpeed == 0.25);
	Check("pitch angle bits", Bits(type.PitchAngle) == 0x3FD657184AE74487ull);
	Check("build limit and category", type.BuildLimit == 0x7FFFFFFF && type.Category == -1 && type.unknown_3C0 == 0);
	Check("fire angle and pips", type.DeployTime == 0.0 && type.FireAngle == 8 && type.PipScale == 0
	    && !type.PipsDrawForAll && type.LeptonMindControlOffset == 0x46 && type.PixelSelectionBracketDelta == 0
	    && type.PipWrap == 0);
	Check("deploy pointers null", type.DeploysInto == nullptr && type.UndeploysInto == nullptr
	    && type.PowersUnit == nullptr && !type.PoweredUnit);

	DynamicVectorClass<int> const * const intLists[] = {&type.DebrisMaximums, &type.VoiceSelect,
	    &type.VoiceSelectEnslaved, &type.VoiceSelectDeactivated, &type.VoiceMove, &type.VoiceAttack,
	    &type.VoiceSpecialAttack, &type.VoiceDie, &type.VoiceFeedback, &type.MoveSound, &type.DieSound,
	    &type.Prerequisite, &type.PrerequisiteOverride};
	bool listsEmpty = true;
	for (DynamicVectorClass<int> const * list : intLists) {
		listsEmpty = listsEmpty && list->Count == 0 && list->CapacityIncrement == 10 && list->Items == nullptr
		    && list->Capacity == 0;
	}
	Check("int lists empty, increment 10", listsEmpty);
	Check("pointer lists empty", type.DebrisTypes.Count == 0 && type.DebrisTypes.CapacityIncrement == 10
	    && type.Dock.Count == 0 && type.Dock.CapacityIncrement == 10 && type.DebrisAnims.Count == 0
	    && type.Explosion.Count == 0 && type.DestroyAnim.Count == 0 && type.DamageParticleSystems.Count == 0
	    && type.DestroyParticleSystems.Count == 0 && type.DestroyParticleSystems.CapacityIncrement == 10);

	int const * const sounds = &type.AuxSound1;
	bool soundsUnset = true;
	// The 34 sound indices from AuxSound1 (+0x52C) to MindClearedSound
	// (+0x5B0) are consecutive ints.
	Check("sound block is 34 ints", &type.MindClearedSound - &type.AuxSound1 == 33);
	for (int i = 0; i < 34; ++i) {
		soundsUnset = soundsUnset && sounds[i] == -1;
	}
	Check("sounds -1", soundsUnset);
	Check("movement and debris", type.MovementZone == 0 && type.GuardRange == 0 && type.MaxDebris == 0
	    && type.MinDebris == 0);
	Check("passengers and sight", type.Passengers == 0 && !type.OpenTopped && type.Sight == 0
	    && !type.ResourceGatherer && !type.ResourceDestination && !type.RevealToAll && !type.Drainable
	    && type.SensorsSight == 0 && type.DetectDisguiseRange == 0 && type.BombSight == 0);
	Check("leadership", type.LeadershipRating == 5 && type.NavalTargeting == 0 && type.LandTargeting == 0);
	Check("build time multiplier", Bits(type.BuildTimeMultiplier) == 0x3F800000u);
	Check("ring offset, cost, flight level", type.MindControlRingOffset == 0x8C && type.Cost == 0
	    && type.Soylent == 0 && type.FlightLevel == -1);
	Check("airstrike", type.AirstrikeTeam == 0 && type.EliteAirstrikeTeam == 0 && type.AirstrikeTeamType == nullptr
	    && type.EliteAirstrikeTeamType == nullptr && type.AirstrikeRechargeTime == 0
	    && type.EliteAirstrikeRechargeTime == 0);
	Check("tech level", type.TechLevel == 0xFF);
	Check("threat, points, speed", type.ThreatPosed == 0 && type.Points == 0 && type.Speed == 0);
	Check("ammo", type.InitialAmmo == -1 && type.Ammo == -1 && type.IFVMode == 0 && type.AirRangeBonus == 0);
	Check("attack flags", !type.BerserkFriendly && !type.SprayAttack && !type.Pushy && !type.Natural
	    && !type.Unnatural && !type.CloseRange);
	Check("reload", type.Reload == 0 && type.EmptyReload == -1 && type.ReloadIncrement == 0
	    && type.RadialFireSegments == 0);
	Check("deploy fire", type.DeployFireWeapon == 1 && !type.DeployFire && !type.DeployToLand && type.MobileFire
	    && !type.OpportunityFire && !type.DistributedFire && !type.DamageReducesReadiness
	    && type.ReadinessReductionMultiplier == 0);
	Check("unloading", type.UnloadingClass == nullptr && type.DeployingAnim == nullptr && !type.AttackFriendlies
	    && !type.AttackCursorOnFriendlies && type.UndeployDelay == -1 && !type.PreventAttackMove);
	Check("owner flags and side", type.OwnerFlags == 0 && type.AIBasePlanningSide == -1 && !type.StupidHunt
	    && type.AllowedToStartInMultiplayer);
	Check("cameos empty", type.CameoFile[0] == '\0' && type.CameoFile[0x18] == '\0' && type.Cameo == nullptr
	    && !type.CameoAllocated && type.AltCameoFile[0] == '\0' && type.AltCameoFile[0x18] == '\0'
	    && type.AltCameo == nullptr && !type.AltCameoAllocated);
	Check("rotation", type.RotCount == 0 && type.ROT == 0 && type.TurretOffset == 0 && type.CanBeHidden
	    && type.Points2 == 0);
	Check("particle systems", type.NaturalParticleSystem == nullptr && type.RefinerySmokeParticleSystem == nullptr
	    && type.NaturalParticleSystemLocation.X == 0 && type.DamageSmokeOffset.Z == 0 && !type.DamSmkOffScrnRel
	    && type.DestroySmokeOffset.Y == 0 && type.RefinerySmokeOffsetFour.Z == 0);
	Check("turret counts", type.ShadowIndex == 0 && type.Storage == 0 && !type.TurretNotExportedOnGround
	    && !type.Gunner && !type.HasTurretTooltips && type.TurretCount == 0 && !type.IsChargeTurret
	    && !type.ClearAllWeapons);

	bool weaponsClear = true;
	bool turretWeaponsUnset = true;
	for (int i = 0; i < TechnoTypeClass::MaxWeapons; ++i) {
		WeaponStruct const & primary = type.Weapon[i];
		WeaponStruct const & elite = type.EliteWeapon[i];
		weaponsClear = weaponsClear && primary.WeaponType == nullptr && primary.FLH.X == 0 && primary.FLH.Y == 0
		    && primary.FLH.Z == 0 && primary.BarrelLength == 0 && primary.BarrelThickness == 0
		    && !primary.TurretLocked && elite.WeaponType == nullptr && elite.FLH.X == 0 && elite.FLH.Y == 0
		    && elite.FLH.Z == 0 && elite.BarrelLength == 0 && elite.BarrelThickness == 0 && !elite.TurretLocked;
		turretWeaponsUnset = turretWeaponsUnset && type.TurretWeapon[i] == -1;
	}
	Check("weapons clear", weaponsClear);
	Check("turret weapons -1", turretWeaponsUnset);
	bool alternativesClear = true;
	for (CoordStruct const & flh : type.AlternativeFLH) {
		alternativesClear = alternativesClear && flh.X == 0 && flh.Y == 0 && flh.Z == 0;
	}
	Check("alternative FLHs clear", alternativesClear);
	bool stagesClear = true;
	for (int i = 0; i < 6; ++i) {
		stagesClear = stagesClear && type.WeaponStage[i] == 0 && type.EliteStage[i] == 0;
	}
	Check("gattling stages clear", stagesClear && type.WeaponStages == 0 && type.RateUp == 0 && type.RateDown == 0);

	Check("flag block one", !type.TypeImmune && type.MoveToShroud && type.Trainable && !type.DamageSparks
	    && !type.TargetLaser && !type.ImmuneToVeins && !type.TiberiumHeal && !type.CloakStop && !type.IsTrain
	    && !type.IsDropship && !type.ToProtect && type.Disableable && !type.Unbuildable && !type.DoubleOwned
	    && !type.Invisible && !type.RadarVisible && !type.HasPrimary && !type.Sensors && !type.Nominal
	    && !type.DontScore && !type.DamageSelf && !type.Turret && !type.TurretRecoil);
	Check("turret anim data", type.TurretAnimData.Travel == 2 && type.TurretAnimData.CompressFrames == 1
	    && type.TurretAnimData.RecoverFrames == 1 && type.TurretAnimData.HoldFrames == 1 && !type.TurretAnimData.unknown_10);
	Check("barrel anim data", type.BarrelAnimData.Travel == 2 && type.BarrelAnimData.CompressFrames == 1
	    && type.BarrelAnimData.RecoverFrames == 1 && type.BarrelAnimData.HoldFrames == 1 && !type.BarrelAnimData.unknown_10);
	Check("flag block two", type.Repairable && !type.Crewed && !type.Naval && !type.Remapable && !type.Cloakable
	    && !type.GapGenerator && type.GapRadiusInCells == 0 && type.SuperGapRadiusInCells == 0 && !type.Teleporter
	    && !type.IsGattling);
	Check("death weapon", !type.SelfHealing && !type.Explodes && type.DeathWeapon == nullptr
	    && Bits(type.DeathWeaponDamageModifier) == 0x3F800000u);
	Check("flag block three", !type.NoAutoFire && !type.TurretSpins && !type.TiltCrashJumpjet && !type.Normalized
	    && !type.ManualReload && !type.VisibleLoad && !type.LightningRod && !type.HunterSeeker && !type.Crusher
	    && !type.OmniCrusher && !type.OmniCrushResistant && type.TiltsWhenCrushes && !type.IsSubterranean
	    && !type.AutoCrush && !type.CanDisguise && !type.PermaDisguise && !type.DetectDisguise
	    && !type.DisguiseWhenStill && type.CanApproachTarget && type.CanRecalcApproachTarget
	    && !type.ImmuneToRadiation && !type.DefaultToGuardArea && type.Warpable && !type.ReselectIfLimboed
	    && !type.RejoinTeamIfLimboed && !type.Slaved);
	Check("slaves and spawns", type.Enslaves == nullptr && type.SlavesNumber == 0 && type.SlaveRegenRate == 0
	    && type.SlaveReloadRate == 0 && type.OpenTransportWeapon == -1 && !type.Spawned && type.Spawns == nullptr
	    && type.SpawnsNumber == 0 && type.SpawnRegenRate == 0 && type.SpawnReloadRate == 0 && !type.MissileSpawn
	    && !type.Underwater && !type.BalloonHover && type.SuppressionThreshold == 0);
	Check("jumpjet", type.JumpjetTurnRate == 4 && type.JumpjetSpeed == 14 && Bits(type.JumpjetClimb) == 0x40A00000u
	    && Bits(type.JumpjetCrash) == 0x40A00000u && type.JumpjetHeight == 500
	    && Bits(type.JumpjetAccel) == 0x40000000u && Bits(type.JumpjetWobbles) == 0x3E19999Au
	    && !type.JumpjetNoWobbles && type.JumpjetDeviation == 40 && !type.JumpJet && !type.Crashable);
	Check("acquire flags", !type.NoShadow && type.CanPassiveAquire && type.CanRetaliate
	    && !type.RequiresStolenThirdTech && !type.RequiresStolenSovietTech && !type.RequiresStolenAlliedTech);
	Check("house masks", type.RequiredHouses == 0xFFFFFFFFu && type.ForbiddenHouses == 0xFFFFFFFFu
	    && type.SecretHouses == 0xFFFFFFFFu);
	Check("buffer and caches", !type.UseBuffer && type.SecondSpawnOffset.X == 0 && type.SecondSpawnOffset.Z == 0
	    && !type.IsSelectableCombatant && type.Accelerates && !type.DisableVoxelCache && !type.DisableShadowCache);
	Check("z fudges", type.ZFudgeCliff == 10 && type.ZFudgeColumn == 5 && type.ZFudgeTunnel == 10
	    && type.ZFudgeBridge == 0);
	Check("palette", type.PaletteFile[0] == '\0' && type.Palette == nullptr);

	Check("joined TechnoTypeClass::Array", TechnoTypeClass::Array.Count == technoTypesBefore + 1
	    && TechnoTypeClass::Array.Items[technoTypesBefore] == &type);
	Check("joined NotifyInvalidType",
	    PointerExpiredNotification::NotifyInvalidType.Array.Count == notifyBefore + 1
	        && PointerExpiredNotification::NotifyInvalidType.Array.Items[notifyBefore] == &type);
	Check("joined ObjectTypeClass::Array once", ObjectTypeClass::Array.Count == objectTypesBefore + 1);

	// A second type lands behind the first, with its own speed type.
	PlainTechnoType second("E1", 0);
	Check("second appended", TechnoTypeClass::Array.Count == technoTypesBefore + 2
	    && TechnoTypeClass::Array.Items[technoTypesBefore + 1] == &second && second.SpeedType == 0);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
