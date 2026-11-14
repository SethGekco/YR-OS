// RulesClass's constructor (wave 14a): every field after `RulesClass
// rules;` against the constructor's stores. Expected values from a Python
// model (not in the repo): the constructor's stores read from its
// pseudocode, cross-checked byte for byte against a second reading of its
// disassembly (they agree on every store outside the type lists; the
// ColorAdd loop is the only one the second reading leaves out), laid over
// YRpp's RulesClass.h offsets. Floats and doubles are compared by their
// bits; the fields the constructor does not store are 0.
// VERIFIES 0x665650
#include "rules/rulesclass.h"

#include <cstdint>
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

std::uint32_t Bits32(float value)
{
	std::uint32_t bits;
	std::memcpy(&bits, &value, sizeof bits);
	return bits;
}

std::uint64_t Bits64(double value)
{
	std::uint64_t bits;
	std::memcpy(&bits, &value, sizeof bits);
	return bits;
}

template<typename T>
bool Empty(DynamicVectorClass<T> const & list)
{
	return list.Count == 0 && list.Capacity == 0 && list.Items == nullptr && list.CapacityIncrement == 10;
}

bool Zero(void const * data, std::size_t size)
{
	unsigned char const * const bytes = static_cast<unsigned char const *>(data);
	for (std::size_t i = 0; i < size; ++i) {
		if (bytes[i] != 0) {
			return false;
		}
	}
	return true;
}

bool ZeroDifficulty(DifficultyStruct const & d)
{
	return d.FirepowerBias == 0.0 && d.GroundspeedBias == 0.0 && d.AirspeedBias == 0.0 && d.ArmorBias == 0.0
		&& d.ROFBias == 0.0 && d.CostBias == 0.0 && d.BuildTimeBias == 0.0 && d.RepairDelay == 0.0 && d.BuildDelay == 0.0
		&& !d.BuildSlowdown && !d.DestroyWalls && !d.ContentScan;
}

void TestConstructor()
{
	static RulesClass rules;
	Check("DetailMinFrameRateNormal", rules.DetailMinFrameRateNormal == 15);
	Check("DetailMinFrameRateMovie", rules.DetailMinFrameRateMovie == 20);
	Check("DetailBufferZoneWidth", rules.DetailBufferZoneWidth == 5);
	Check("AmmoCrateDamage", rules.AmmoCrateDamage == 100);
	Check("LargeVisceroid", rules.LargeVisceroid == nullptr);
	Check("SmallVisceroid", rules.SmallVisceroid == nullptr);
	Check("AttackingAircraftSightRange", rules.AttackingAircraftSightRange == 5);
	Check("TunnelSpeed", Bits64(rules.TunnelSpeed) == 0x3FF0000000000000ULL); // 1.0
	Check("TiberiumHeal", Bits64(rules.TiberiumHeal) == 0x3F91111111111111ULL); // 0.016666666666666666
	Check("SelfHealInfantryFrames", rules.SelfHealInfantryFrames == 1000);
	Check("SelfHealInfantryAmount", rules.SelfHealInfantryAmount == 1);
	Check("SelfHealUnitFrames", rules.SelfHealUnitFrames == 1000);
	Check("SelfHealUnitAmount", rules.SelfHealUnitAmount == 1);
	Check("FreeMCV", rules.FreeMCV == false);
	Check("BerzerkAllowed", rules.BerzerkAllowed == false);
	Check("PoseDir", rules.PoseDir == 0);
	Check("DeployDir", rules.DeployDir == 0);
	Check("DropPodPuff", rules.DropPodPuff == nullptr);
	Check("WaypointAnimationSpeed", rules.WaypointAnimationSpeed == 12);
	Check("BarrelExplode", rules.BarrelExplode == nullptr);
	Check("BarrelDebris: an empty list", Empty(rules.BarrelDebris));
	Check("BarrelParticle", rules.BarrelParticle == nullptr);
	Check("RadarEventColorSpeed", Bits32(rules.RadarEventColorSpeed) == 0x3D4CCCCDu); // 0.05000000074505806
	Check("RadarEventMinRadius", rules.RadarEventMinRadius == 5);
	Check("RadarEventSpeed", Bits32(rules.RadarEventSpeed) == 0x3F800000u); // 1.0
	Check("RadarEventRotationSpeed", Bits32(rules.RadarEventRotationSpeed) == 0x3DCCCCCDu); // 0.10000000149011612
	Check("FlashFrameTime", rules.FlashFrameTime == 7);
	Check("RadarCombatFlashTime", rules.RadarCombatFlashTime == 21);
	Check("MaxWaypointPathLength", rules.MaxWaypointPathLength == 15);
	Check("Wake", rules.Wake == nullptr);
	Check("NukeTakeOff", rules.NukeTakeOff == nullptr);
	Check("InfantryExplode", rules.InfantryExplode == nullptr);
	Check("FlamingInfantry", rules.FlamingInfantry == nullptr);
	Check("InfantryHeadPop", rules.InfantryHeadPop == nullptr);
	Check("InfantryNuked", rules.InfantryNuked == nullptr);
	Check("InfantryVirus", rules.InfantryVirus == nullptr);
	Check("InfantryBrute", rules.InfantryBrute == nullptr);
	Check("InfantryMutate", rules.InfantryMutate == nullptr);
	Check("Behind", rules.Behind == nullptr);
	Check("AITriggerSuccessWeightDelta", Bits64(rules.AITriggerSuccessWeightDelta) == 0x3FF0000000000000ULL); // 1.0
	Check("AITriggerFailureWeightDelta", Bits64(rules.AITriggerFailureWeightDelta) == 0xBFF0000000000000ULL); // -1.0
	Check("AITriggerTrackRecordCoefficient", Bits64(rules.AITriggerTrackRecordCoefficient) == 0x3FF0000000000000ULL); // 1.0
	Check("VeinholeMonsterStrength", rules.VeinholeMonsterStrength == 10000);
	Check("MaxVeinholeGrowth", rules.MaxVeinholeGrowth == 1000);
	Check("VeinholeGrowthRate", rules.VeinholeGrowthRate == 100);
	Check("VeinholeShrinkRate", rules.VeinholeShrinkRate == 100);
	Check("VeinAttack", rules.VeinAttack == nullptr);
	Check("VeinDamage", rules.VeinDamage == 2);
	Check("MaximumQueuedObjects", rules.MaximumQueuedObjects == 5);
	Check("AircraftFogReveal", rules.AircraftFogReveal == 6);
	Check("WoodCrateImg", rules.WoodCrateImg == nullptr);
	Check("CrateImg", rules.CrateImg == nullptr);
	Check("WaterCrateImg", rules.WaterCrateImg == nullptr);
	Check("DropPod: an empty list", Empty(rules.DropPod));
	Check("DeadBodies: an empty list", Empty(rules.DeadBodies));
	Check("MetallicDebris: an empty list", Empty(rules.MetallicDebris));
	Check("BridgeExplosions: an empty list", Empty(rules.BridgeExplosions));
	Check("DigSound", rules.DigSound == -1);
	Check("CreateUnitSound", rules.CreateUnitSound == -1);
	Check("CreateInfantrySound", rules.CreateInfantrySound == -1);
	Check("CreateAircraftSound", rules.CreateAircraftSound == -1);
	Check("BaseUnderAttackSound", rules.BaseUnderAttackSound == -1);
	Check("GUIMainButtonSound", rules.GUIMainButtonSound == -1);
	Check("GUIBuildSound", rules.GUIBuildSound == -1);
	Check("GUITabSound", rules.GUITabSound == -1);
	Check("GUIOpenSound", rules.GUIOpenSound == -1);
	Check("GUICloseSound", rules.GUICloseSound == -1);
	Check("GUIMoveOutSound", rules.GUIMoveOutSound == -1);
	Check("GUIMoveInSound", rules.GUIMoveInSound == -1);
	Check("GUIComboOpenSound", rules.GUIComboOpenSound == -1);
	Check("GUIComboCloseSound", rules.GUIComboCloseSound == -1);
	Check("GUICheckboxSound", rules.GUICheckboxSound == -1);
	Check("ScoreAnimSound", rules.ScoreAnimSound == -1);
	Check("IFVTransformSound", rules.IFVTransformSound == -1);
	Check("PsychicSensorDetectSound", rules.PsychicSensorDetectSound == -1);
	Check("BuildingGarrisonedSound", rules.BuildingGarrisonedSound == -1);
	Check("BuildingAbandonedSound", rules.BuildingAbandonedSound == -1);
	Check("BuildingRepairedSound", rules.BuildingRepairedSound == -1);
	Check("CheerSound", rules.CheerSound == -1);
	Check("PlaceBeaconSound", rules.PlaceBeaconSound == -1);
	Check("DefaultChronoSound", rules.DefaultChronoSound == -1);
	Check("StartPlanningModeSound", rules.StartPlanningModeSound == -1);
	Check("AddPlanningModeCommandSound", rules.AddPlanningModeCommandSound == -1);
	Check("ExecutePlanSound", rules.ExecutePlanSound == -1);
	Check("EndPlanningModeSound", rules.EndPlanningModeSound == -1);
	Check("CrateMoneySound", rules.CrateMoneySound == -1);
	Check("CrateRevealSound", rules.CrateRevealSound == -1);
	Check("CrateFireSound", rules.CrateFireSound == -1);
	Check("CrateArmourSound", rules.CrateArmourSound == -1);
	Check("CrateSpeedSound", rules.CrateSpeedSound == -1);
	Check("CrateUnitSound", rules.CrateUnitSound == -1);
	Check("CratePromoteSound", rules.CratePromoteSound == -1);
	Check("ImpactWaterSound", rules.ImpactWaterSound == -1);
	Check("ImpactLandSound", rules.ImpactLandSound == -1);
	Check("SinkingSound", rules.SinkingSound == -1);
	Check("BombTickingSound", rules.BombTickingSound == -1);
	Check("BombAttachSound", rules.BombAttachSound == -1);
	Check("YuriMindControlSound (not stored: 0)", rules.YuriMindControlSound == 0);
	Check("ChronoInSound", rules.ChronoInSound == -1);
	Check("ChronoOutSound", rules.ChronoOutSound == -1);
	Check("SpySatActivationSound", rules.SpySatActivationSound == -1);
	Check("SpySatDeactivationSound", rules.SpySatDeactivationSound == -1);
	Check("UpgradeVeteranSound", rules.UpgradeVeteranSound == -1);
	Check("UpgradeEliteSound", rules.UpgradeEliteSound == -1);
	Check("VoiceIFVRepair", rules.VoiceIFVRepair == -1);
	Check("SlavesFreeSound", rules.SlavesFreeSound == -1);
	Check("SlaveMinerDeploySound", rules.SlaveMinerDeploySound == -1);
	Check("SlaveMinerUndeploySound", rules.SlaveMinerUndeploySound == -1);
	Check("BunkerWallsUpSound", rules.BunkerWallsUpSound == -1);
	Check("BunkerWallsDownSound", rules.BunkerWallsDownSound == -1);
	Check("RepairBridgeSound", rules.RepairBridgeSound == -1);
	Check("PsychicDominatorActivateSound", rules.PsychicDominatorActivateSound == -1);
	Check("GeneticMutatorActivateSound", rules.GeneticMutatorActivateSound == -1);
	Check("PsychicRevealActivateSound", rules.PsychicRevealActivateSound == -1);
	Check("MasterMindOverloadDeathSound", rules.MasterMindOverloadDeathSound == -1);
	Check("AirstrikeAbortSound", rules.AirstrikeAbortSound == -1);
	Check("AirstrikeAttackVoice", rules.AirstrikeAttackVoice == -1);
	Check("MindClearedSound", rules.MindClearedSound == -1);
	Check("EnterGrinderSound", rules.EnterGrinderSound == -1);
	Check("LeaveGrinderSound", rules.LeaveGrinderSound == -1);
	Check("EnterBioReactorSound", rules.EnterBioReactorSound == -1);
	Check("LeaveBioReactorSound", rules.LeaveBioReactorSound == -1);
	Check("ActivateSound", rules.ActivateSound == -1);
	Check("DeactivateSound", rules.DeactivateSound == -1);
	Check("SpyPlaneCamera", rules.SpyPlaneCamera == -1);
	Check("LetsDoTheTimeWarpOutAgain", rules.LetsDoTheTimeWarpOutAgain == -1);
	Check("LetsDoTheTimeWarpInAgain", rules.LetsDoTheTimeWarpInAgain == -1);
	Check("DiskLaserChargeUp", rules.DiskLaserChargeUp == -1);
	Check("SpyPlaneCameraFrames", rules.SpyPlaneCameraFrames == 16);
	Check("Dig", rules.Dig == nullptr);
	Check("IonBlast", rules.IonBlast == nullptr);
	Check("IonBeam", rules.IonBeam == nullptr);
	Check("DamageFireTypes: an empty list", Empty(rules.DamageFireTypes));
	Check("WeatherConClouds: an empty list", Empty(rules.WeatherConClouds));
	Check("WeatherConBolts: an empty list", Empty(rules.WeatherConBolts));
	Check("WeatherConBoltExplosion", rules.WeatherConBoltExplosion == nullptr);
	Check("DominatorWarhead", rules.DominatorWarhead == nullptr);
	Check("DominatorFirstAnim", rules.DominatorFirstAnim == nullptr);
	Check("DominatorSecondAnim", rules.DominatorSecondAnim == nullptr);
	Check("DominatorFireAtPercentage", rules.DominatorFireAtPercentage == 50);
	Check("DominatorCaptureRange", rules.DominatorCaptureRange == 2);
	Check("DominatorDamage", rules.DominatorDamage == 50);
	Check("MindControlAttackLineFrames", rules.MindControlAttackLineFrames == 15);
	Check("DrainMoneyFrameDelay", rules.DrainMoneyFrameDelay == 100);
	Check("DrainMoneyAmount", rules.DrainMoneyAmount == 0);
	Check("DrainAnimationType", rules.DrainAnimationType == nullptr);
	Check("ControlledAnimationType", rules.ControlledAnimationType == nullptr);
	Check("PermaControlledAnimationType", rules.PermaControlledAnimationType == nullptr);
	Check("ChronoBlast", rules.ChronoBlast == nullptr);
	Check("ChronoBlastDest", rules.ChronoBlastDest == nullptr);
	Check("ChronoPlacement", rules.ChronoPlacement == nullptr);
	Check("ChronoBeam", rules.ChronoBeam == nullptr);
	Check("WarpIn", rules.WarpIn == nullptr);
	Check("WarpOut", rules.WarpOut == nullptr);
	Check("WarpAway", rules.WarpAway == nullptr);
	Check("ChronoSparkle1", rules.ChronoSparkle1 == nullptr);
	Check("IronCurtainInvokeAnim", rules.IronCurtainInvokeAnim == nullptr);
	Check("ForceShieldInvokeAnim", rules.ForceShieldInvokeAnim == nullptr);
	Check("WeaponNullifyAnim", rules.WeaponNullifyAnim == nullptr);
	Check("AtmosphereEntry", rules.AtmosphereEntry == nullptr);
	Check("PrerequisitePower: an empty list", Empty(rules.PrerequisitePower));
	Check("PrerequisiteFactory: an empty list", Empty(rules.PrerequisiteFactory));
	Check("PrerequisiteBarracks: an empty list", Empty(rules.PrerequisiteBarracks));
	Check("PrerequisiteRadar: an empty list", Empty(rules.PrerequisiteRadar));
	Check("PrerequisiteTech: an empty list", Empty(rules.PrerequisiteTech));
	Check("PrerequisiteProc: an empty list", Empty(rules.PrerequisiteProc));
	Check("PrerequisiteProcAlternate", rules.PrerequisiteProcAlternate == nullptr);
	Check("GateUp", rules.GateUp == -1);
	Check("GateDown", rules.GateDown == -1);
	Check("TurnRate", rules.TurnRate == 3);
	Check("JumpjetSpeed", rules.JumpjetSpeed == 30);
	Check("JumpjetClimb", Bits64(rules.JumpjetClimb) == 0x4014000000000000ULL); // 5.0
	Check("JumpjetCruiseHeight", rules.JumpjetCruiseHeight == 400);
	Check("JumpjetAcceleration", Bits64(rules.JumpjetAcceleration) == 0x3FD0000000000000ULL); // 0.25
	Check("JumpjetWobblesPerSecond", Bits64(rules.JumpjetWobblesPerSecond) == 0x3FD0000000000000ULL); // 0.25
	Check("JumpjetWobbleDeviation", rules.JumpjetWobbleDeviation == 40);
	Check("RadarEventSuppressionDistances: an empty list", Empty(rules.RadarEventSuppressionDistances));
	Check("RadarEventVisibilityDurations: an empty list", Empty(rules.RadarEventVisibilityDurations));
	Check("RadarEventDurations: an empty list", Empty(rules.RadarEventDurations));
	Check("IonCannonDamage", rules.IonCannonDamage == 700);
	Check("RailgunDamageRadius", rules.RailgunDamageRadius == 128);
	Check("PrismType", rules.PrismType == nullptr);
	Check("PrismSupportModifier", rules.PrismSupportModifier == 100);
	Check("PrismSupportMax", rules.PrismSupportMax == 8);
	Check("PrismSupportDelay", rules.PrismSupportDelay == 100);
	Check("PrismSupportDuration", rules.PrismSupportDuration == 15);
	Check("PrismSupportHeight", rules.PrismSupportHeight == 300);
	Check("ParadropRadius", rules.ParadropRadius == 1024);
	Check("ZoomInFactor", Bits64(rules.ZoomInFactor) == 0x4000000000000000ULL); // 2.0
	Check("ConditionRedSparkingProbability", Bits64(rules.ConditionRedSparkingProbability) == 0x3F947AE147AE147BULL); // 0.02
	Check("ConditionYellowSparkingProbability", Bits64(rules.ConditionYellowSparkingProbability) == 0x3F847AE147AE147BULL); // 0.01
	Check("TiberiumExplosionDamage", rules.TiberiumExplosionDamage == 100);
	Check("TiberiumStrength", rules.TiberiumStrength == 10);
	Check("MinLowPowerProductionSpeed", Bits32(rules.MinLowPowerProductionSpeed) == 0x3F000000u); // 0.5
	Check("MaxLowPowerProductionSpeed", Bits32(rules.MaxLowPowerProductionSpeed) == 0x3F666666u); // 0.8999999761581421
	Check("LowPowerPenaltyModifier", Bits32(rules.LowPowerPenaltyModifier) == 0x3F800000u); // 1.0
	Check("MultipleFactory", Bits32(rules.MultipleFactory) == 0x3F800000u); // 1.0
	Check("MaximumCheerRate", rules.MaximumCheerRate == 1);
	Check("TreeFlammability", Bits64(rules.TreeFlammability) == 0x3FB999999999999AULL); // 0.1
	Check("MissileSpeedVar", Bits64(rules.MissileSpeedVar) == 0x3FD0000000000000ULL); // 0.25
	Check("MissileROTVar", Bits64(rules.MissileROTVar) == 0x3FD0000000000000ULL); // 0.25
	Check("MissileSafetyAltitude", rules.MissileSafetyAltitude == 500);
	Check("DropPodWeapon", rules.DropPodWeapon == nullptr);
	Check("DropPodHeight", rules.DropPodHeight == 1500);
	Check("DropPodSpeed", rules.DropPodSpeed == 40);
	Check("DropPodAngle", Bits64(rules.DropPodAngle) == 0x3FF921FB54442D18ULL); // 1.5707963267948966
	Check("ScrollMultiplier", Bits64(rules.ScrollMultiplier) == 0x3FF0000000000000ULL); // 1.0
	Check("CrewEscape", Bits64(rules.CrewEscape) == 0x3FE0000000000000ULL); // 0.5
	Check("ShakeScreen", rules.ShakeScreen == 400);
	Check("HoverHeight", rules.HoverHeight == 120);
	Check("HoverBob", Bits64(rules.HoverBob) == 0x403E000000000000ULL); // 30.0
	Check("HoverBoost", Bits64(rules.HoverBoost) == 0x3FF4CCCCCCCCCCCDULL); // 1.3
	Check("HoverAcceleration", Bits64(rules.HoverAcceleration) == 0x3F9EB851EB851EB8ULL); // 0.03
	Check("HoverBrake", Bits64(rules.HoverBrake) == 0x3F9EB851EB851EB8ULL); // 0.03
	Check("HoverDampen", Bits64(rules.HoverDampen) == 0x3FE999999999999AULL); // 0.8
	Check("PlacementDelay", Bits64(rules.PlacementDelay) == 0x3FA999999999999AULL); // 0.05
	Check("ExplosiveVoxelDebris: an empty list", Empty(rules.ExplosiveVoxelDebris));
	Check("TireVoxelDebris", rules.TireVoxelDebris == nullptr);
	Check("ScrapVoxelDebris", rules.ScrapVoxelDebris == nullptr);
	Check("BridgeVoxelMax", rules.BridgeVoxelMax == 3);
	Check("CloakingStages", rules.CloakingStages == 9);
	Check("RevealTriggerRadius", rules.RevealTriggerRadius == 5);
	Check("ShipSinkingWeight", Bits64(rules.ShipSinkingWeight) == 0x4008000000000000ULL); // 3.0
	Check("IceCrackingWeight", Bits64(rules.IceCrackingWeight) == 0x4000000000000000ULL); // 2.0
	Check("IceBreakingWeight", Bits64(rules.IceBreakingWeight) == 0x4010000000000000ULL); // 4.0
	Check("IceCrackSounds: an empty list", Empty(rules.IceCrackSounds));
	Check("CliffBackImpassability", rules.CliffBackImpassability == 0);
	Check("VeteranRatio", Bits64(rules.VeteranRatio) == 0x4024000000000000ULL); // 10.0
	Check("VeteranCombat", Bits64(rules.VeteranCombat) == 0x3FF0000000000000ULL); // 1.0
	Check("VeteranSpeed", Bits64(rules.VeteranSpeed) == 0x3FF0000000000000ULL); // 1.0
	Check("VeteranSight", Bits64(rules.VeteranSight) == 0x3FF0000000000000ULL); // 1.0
	Check("VeteranArmor", Bits64(rules.VeteranArmor) == 0x3FF0000000000000ULL); // 1.0
	Check("VeteranROF", Bits64(rules.VeteranROF) == 0x3FF0000000000000ULL); // 1.0
	Check("VeteranCap", Bits64(rules.VeteranCap) == 0x3FF0000000000000ULL); // 1.0
	Check("CloakSound", rules.CloakSound == -1);
	Check("SellSound", rules.SellSound == -1);
	Check("GameClosed", rules.GameClosed == -1);
	Check("IncomingMessage", rules.IncomingMessage == -1);
	Check("SystemError", rules.SystemError == -1);
	Check("OptionsChanged", rules.OptionsChanged == -1);
	Check("GameForming", rules.GameForming == -1);
	Check("PlayerLeft", rules.PlayerLeft == -1);
	Check("PlayerJoined", rules.PlayerJoined == -1);
	Check("MessageCharTyped", rules.MessageCharTyped == -1);
	Check("Construction", rules.Construction == -1);
	Check("CreditTicks: an empty list", Empty(rules.CreditTicks));
	Check("BuildingDieSound", rules.BuildingDieSound == -1);
	Check("BuildingSlam", rules.BuildingSlam == -1);
	Check("RadarOn", rules.RadarOn == -1);
	Check("RadarOff", rules.RadarOff == -1);
	Check("MovieOn", rules.MovieOn == -1);
	Check("MovieOff", rules.MovieOff == -1);
	Check("ScoldSound", rules.ScoldSound == -1);
	Check("TeslaCharge", rules.TeslaCharge == -1);
	Check("TeslaZap", rules.TeslaZap == -1);
	Check("GenericClick", rules.GenericClick == -1);
	Check("GenericBeep", rules.GenericBeep == -1);
	Check("BuildingDamageSound", rules.BuildingDamageSound == -1);
	Check("HealCrateSound", rules.HealCrateSound == -1);
	Check("ChuteSound", rules.ChuteSound == -1);
	Check("StopSound", rules.StopSound == -1);
	Check("GuardSound", rules.GuardSound == -1);
	Check("ScatterSound", rules.ScatterSound == -1);
	Check("DeploySound", rules.DeploySound == -1);
	Check("StormSound", rules.StormSound == -1);
	Check("LightningSounds: an empty list", Empty(rules.LightningSounds));
	Check("ShellButtonSlideSound", rules.ShellButtonSlideSound == -1);
	Check("WallBuildSpeedCoefficient", Bits64(rules.WallBuildSpeedCoefficient) == 0x3FE0000000000000ULL); // 0.5
	Check("ChargeToDrainRatio", Bits64(rules.ChargeToDrainRatio) == 0x4008000000000000ULL); // 3.0
	Check("TrackedUphill", Bits64(rules.TrackedUphill) == 0x3FF0000000000000ULL); // 1.0
	Check("TrackedDownhill", Bits64(rules.TrackedDownhill) == 0x3FF0000000000000ULL); // 1.0
	Check("WheeledUphill", Bits64(rules.WheeledUphill) == 0x3FF0000000000000ULL); // 1.0
	Check("WheeledDownhill", Bits64(rules.WheeledDownhill) == 0x3FF0000000000000ULL); // 1.0
	Check("SpotlightMovementRadius", rules.SpotlightMovementRadius == 2000);
	Check("SpotlightLocationRadius", rules.SpotlightLocationRadius == 1000);
	Check("SpotlightSpeed", Bits64(rules.SpotlightSpeed) == 0x3FA999999999999AULL); // 0.05
	Check("SpotlightAcceleration", Bits64(rules.SpotlightAcceleration) == 0x3F747AE147AE147BULL); // 0.005
	Check("SpotlightAngle", Bits64(rules.SpotlightAngle) == 0x4034000000000000ULL); // 20.0
	Check("SpotlightRadius", rules.SpotlightRadius == 175);
	Check("WindDirection", rules.WindDirection == -1);
	Check("CameraRange", rules.CameraRange == 2304);
	Check("FlightLevel", rules.FlightLevel == 500);
	Check("ParachuteMaxFallRate", rules.ParachuteMaxFallRate == -3);
	Check("NoParachuteMaxFallRate", rules.NoParachuteMaxFallRate == -100);
	Check("BuildingDrop", rules.BuildingDrop == -1);
	Check("Scorches: an empty list", Empty(rules.Scorches));
	Check("Scorches1: an empty list", Empty(rules.Scorches1));
	Check("Scorches2: an empty list", Empty(rules.Scorches2));
	Check("Scorches3: an empty list", Empty(rules.Scorches3));
	Check("Scorches4: an empty list", Empty(rules.Scorches4));
	Check("RepairBay: an empty list", Empty(rules.RepairBay));
	Check("GDIGateOne", rules.GDIGateOne == nullptr);
	Check("GDIGateTwo", rules.GDIGateTwo == nullptr);
	Check("NodGateOne", rules.NodGateOne == nullptr);
	Check("NodGateTwo", rules.NodGateTwo == nullptr);
	Check("WallTower", rules.WallTower == nullptr);
	Check("Shipyard: an empty list", Empty(rules.Shipyard));
	Check("GDIPowerPlant", rules.GDIPowerPlant == nullptr);
	Check("NodRegularPower", rules.NodRegularPower == nullptr);
	Check("NodAdvancedPower", rules.NodAdvancedPower == nullptr);
	Check("ThirdPowerPlant", rules.ThirdPowerPlant == nullptr);
	Check("BuildConst: an empty list", Empty(rules.BuildConst));
	Check("BuildPower: an empty list", Empty(rules.BuildPower));
	Check("BuildRefinery: an empty list", Empty(rules.BuildRefinery));
	Check("BuildBarracks: an empty list", Empty(rules.BuildBarracks));
	Check("BuildTech: an empty list", Empty(rules.BuildTech));
	Check("BuildWeapons: an empty list", Empty(rules.BuildWeapons));
	Check("AlliedBaseDefenses: an empty list", Empty(rules.AlliedBaseDefenses));
	Check("SovietBaseDefenses: an empty list", Empty(rules.SovietBaseDefenses));
	Check("ThirdBaseDefenses: an empty list", Empty(rules.ThirdBaseDefenses));
	Check("AIForcePredictionFudge: an empty list", Empty(rules.AIForcePredictionFudge));
	Check("BuildDefense: an empty list", Empty(rules.BuildDefense));
	Check("BuildPDefense: an empty list", Empty(rules.BuildPDefense));
	Check("BuildAA: an empty list", Empty(rules.BuildAA));
	Check("BuildHelipad: an empty list", Empty(rules.BuildHelipad));
	Check("BuildRadar: an empty list", Empty(rules.BuildRadar));
	Check("ConcreteWalls: an empty list", Empty(rules.ConcreteWalls));
	Check("NSGates: an empty list", Empty(rules.NSGates));
	Check("EWGates: an empty list", Empty(rules.EWGates));
	Check("BuildNavalYard: an empty list", Empty(rules.BuildNavalYard));
	Check("BuildDummy: an empty list", Empty(rules.BuildDummy));
	Check("NeutralTechBuildings: an empty list", Empty(rules.NeutralTechBuildings));
	Check("GDIWallDefense", Bits64(rules.GDIWallDefense) == 0x4018000000000000ULL); // 6.0
	Check("GDIWallDefenseCoefficient", Bits64(rules.GDIWallDefenseCoefficient) == 0x4008000000000000ULL); // 3.0
	Check("NodBaseDefenseCoefficient", Bits64(rules.NodBaseDefenseCoefficient) == 0x3FF0000000000000ULL); // 1.0
	Check("GDIBaseDefenseCoefficient", Bits64(rules.GDIBaseDefenseCoefficient) == 0x3FF0000000000000ULL); // 1.0
	Check("ComputerBaseDefenseResponse", rules.ComputerBaseDefenseResponse == 3);
	Check("MaximumBaseDefenseValue", rules.MaximumBaseDefenseValue == 60);
	Check("BaseUnit: an empty list", Empty(rules.BaseUnit));
	Check("HarvesterUnit: an empty list", Empty(rules.HarvesterUnit));
	Check("PadAircraft: an empty list", Empty(rules.PadAircraft));
	Check("OnFire: an empty list", Empty(rules.OnFire));
	Check("TreeFire: an empty list", Empty(rules.TreeFire));
	Check("Smoke", rules.Smoke == nullptr);
	Check("Smoke_", rules.Smoke_ == nullptr);
	Check("MoveFlash", rules.MoveFlash == nullptr);
	Check("BombParachute", rules.BombParachute == nullptr);
	Check("Parachute", rules.Parachute == nullptr);
	Check("SplashList: an empty list", Empty(rules.SplashList));
	Check("SmallFire", rules.SmallFire == nullptr);
	Check("LargeFire", rules.LargeFire == nullptr);
	Check("Paratrooper", rules.Paratrooper == nullptr);
	Check("EliteFlashTimer", rules.EliteFlashTimer == 100);
	Check("ChronoDelay", rules.ChronoDelay == 60);
	Check("ChronoReinfDelay", rules.ChronoReinfDelay == 60);
	Check("ChronoDistanceFactor", rules.ChronoDistanceFactor == 32);
	Check("ChronoTrigger", rules.ChronoTrigger == true);
	Check("ChronoMinimumDelay", rules.ChronoMinimumDelay == 0);
	Check("ChronoRangeMinimum", rules.ChronoRangeMinimum == 0);
	Check("AmerParaDropInf: an empty list", Empty(rules.AmerParaDropInf));
	Check("AmerParaDropNum: an empty list", Empty(rules.AmerParaDropNum));
	Check("AllyParaDropInf: an empty list", Empty(rules.AllyParaDropInf));
	Check("AllyParaDropNum: an empty list", Empty(rules.AllyParaDropNum));
	Check("SovParaDropInf: an empty list", Empty(rules.SovParaDropInf));
	Check("SovParaDropNum: an empty list", Empty(rules.SovParaDropNum));
	Check("YuriParaDropInf: an empty list", Empty(rules.YuriParaDropInf));
	Check("YuriParaDropNum: an empty list", Empty(rules.YuriParaDropNum));
	Check("AnimToInfantry: an empty list", Empty(rules.AnimToInfantry));
	Check("SecretInfantry: an empty list", Empty(rules.SecretInfantry));
	Check("SecretUnits: an empty list", Empty(rules.SecretUnits));
	Check("SecretBuildings: an empty list", Empty(rules.SecretBuildings));
	Check("SecretSum", rules.SecretSum == 0);
	Check("AlliedDisguise", rules.AlliedDisguise == nullptr);
	Check("SovietDisguise", rules.SovietDisguise == nullptr);
	Check("ThirdDisguise", rules.ThirdDisguise == nullptr);
	Check("SpyPowerBlackout", rules.SpyPowerBlackout == 0);
	Check("SpyMoneyStealPercent", Bits32(rules.SpyMoneyStealPercent) == 0x3F000000u); // 0.5
	Check("AttackCursorOnDisguise", rules.AttackCursorOnDisguise == false);
	Check("AIMinorSuperReadyPercent", Bits32(rules.AIMinorSuperReadyPercent) == 0x3F4CCCCDu); // 0.800000011920929
	Check("AISafeDistance", rules.AISafeDistance == 8);
	Check("HarvesterTooFarDistance", rules.HarvesterTooFarDistance == 5);
	Check("ChronoHarvTooFarDistance", rules.ChronoHarvTooFarDistance == 50);
	Check("AlliedBaseDefenseCounts: an empty list", Empty(rules.AlliedBaseDefenseCounts));
	Check("SovietBaseDefenseCounts: an empty list", Empty(rules.SovietBaseDefenseCounts));
	Check("ThirdBaseDefenseCounts: an empty list", Empty(rules.ThirdBaseDefenseCounts));
	Check("AIPickWallDefensePercent: an empty list", Empty(rules.AIPickWallDefensePercent));
	Check("AIRestrictReplaceTime", rules.AIRestrictReplaceTime == 500);
	Check("ThreatPerOccupant", rules.ThreatPerOccupant == 5);
	Check("ApproachTargetResetMultiplier", rules.ApproachTargetResetMultiplier == 1);
	Check("CampaignMoneyDeltaEasy", rules.CampaignMoneyDeltaEasy == 5000);
	Check("CampaignMoneyDeltaHard", rules.CampaignMoneyDeltaHard == -5000);
	Check("GuardAreaTargetingDelay", rules.GuardAreaTargetingDelay == 36);
	Check("NormalTargetingDelay", rules.NormalTargetingDelay == 27);
	Check("AINavalYardAdjacency", rules.AINavalYardAdjacency == 20);
	Check("DisabledDisguiseDetectionPercent: an empty list", Empty(rules.DisabledDisguiseDetectionPercent));
	Check("AIAutoDeployFrameDelay: an empty list", Empty(rules.AIAutoDeployFrameDelay));
	Check("MaximumBuildingPlacementFailures", rules.MaximumBuildingPlacementFailures == 5);
	Check("AICaptureNormal: an empty list", Empty(rules.AICaptureNormal));
	Check("AICaptureWounded: an empty list", Empty(rules.AICaptureWounded));
	Check("AICaptureLowPower: an empty list", Empty(rules.AICaptureLowPower));
	Check("AICaptureLowMoney: an empty list", Empty(rules.AICaptureLowMoney));
	Check("AICaptureLowMoneyMark (not stored: 0)", rules.AICaptureLowMoneyMark == 0);
	Check("AICaptureWoundedMark (not stored: 0)", Bits32(rules.AICaptureWoundedMark) == 0x00000000u); // 0.0
	Check("AISuperDefenseProbability: an empty list", Empty(rules.AISuperDefenseProbability));
	Check("AISuperDefenseFrames", rules.AISuperDefenseFrames == 25);
	Check("AISuperDefenseDistance", rules.AISuperDefenseDistance == 10);
	Check("OverloadCount: an empty list", Empty(rules.OverloadCount));
	Check("OverloadDamage: an empty list", Empty(rules.OverloadDamage));
	Check("OverloadFrames: an empty list", Empty(rules.OverloadFrames));
	Check("PurifierBonus", Bits32(rules.PurifierBonus) == 0x3E800000u); // 0.25
	Check("OccupyDamageMultiplier", Bits32(rules.OccupyDamageMultiplier) == 0x3F800000u); // 1.0
	Check("OccupyROFMultiplier", Bits32(rules.OccupyROFMultiplier) == 0x3F800000u); // 1.0
	Check("OccupyWeaponRange", rules.OccupyWeaponRange == 5);
	Check("BunkerDamageMultiplier", Bits32(rules.BunkerDamageMultiplier) == 0x3F800000u); // 1.0
	Check("BunkerROFMultiplier", Bits32(rules.BunkerROFMultiplier) == 0x3F800000u); // 1.0
	Check("BunkerWeaponRangeBonus", rules.BunkerWeaponRangeBonus == 2);
	Check("OpenToppedDamageMultiplier", Bits32(rules.OpenToppedDamageMultiplier) == 0x3F800000u); // 1.0
	Check("OpenToppedRangeBonus", rules.OpenToppedRangeBonus == 2);
	Check("OpenToppedWarpDistance", rules.OpenToppedWarpDistance == 5);
	Check("FallingDamageMultiplier", Bits32(rules.FallingDamageMultiplier) == 0x3F800000u); // 1.0
	Check("CurrentStrengthDamage", rules.CurrentStrengthDamage == true);
	Check("Technician", rules.Technician == nullptr);
	Check("Engineer", rules.Engineer == nullptr);
	Check("Pilot", rules.Pilot == nullptr);
	Check("AlliedCrew", rules.AlliedCrew == nullptr);
	Check("SovietCrew", rules.SovietCrew == nullptr);
	Check("ThirdCrew", rules.ThirdCrew == nullptr);
	Check("FlameDamage", rules.FlameDamage == nullptr);
	Check("FlameDamage2", rules.FlameDamage2 == nullptr);
	Check("NukeWarhead", rules.NukeWarhead == nullptr);
	Check("NukeProjectile", rules.NukeProjectile == nullptr);
	Check("NukeDown", rules.NukeDown == nullptr);
	Check("MutateWarhead", rules.MutateWarhead == nullptr);
	Check("MutateExplosionWarhead", rules.MutateExplosionWarhead == nullptr);
	Check("EMPulseWarhead", rules.EMPulseWarhead == nullptr);
	Check("EMPulseProjectile", rules.EMPulseProjectile == nullptr);
	Check("C4Warhead", rules.C4Warhead == nullptr);
	Check("CrushWarhead", rules.CrushWarhead == nullptr);
	Check("V3Warhead", rules.V3Warhead == nullptr);
	Check("DMislWarhead", rules.DMislWarhead == nullptr);
	Check("V3EliteWarhead", rules.V3EliteWarhead == nullptr);
	Check("DMislEliteWarhead", rules.DMislEliteWarhead == nullptr);
	Check("CMislWarhead", rules.CMislWarhead == nullptr);
	Check("CMislEliteWarhead", rules.CMislEliteWarhead == nullptr);
	Check("IvanWarhead", rules.IvanWarhead == nullptr);
	Check("IvanDamage", rules.IvanDamage == 100);
	Check("IvanTimedDelay", rules.IvanTimedDelay == 450);
	Check("CanDetonateTimeBomb", rules.CanDetonateTimeBomb == false);
	Check("CanDetonateDeathBomb", rules.CanDetonateDeathBomb == false);
	Check("IvanIconFlickerRate", rules.IvanIconFlickerRate == 8);
	Check("DeathWeapon", rules.DeathWeapon == nullptr);
	Check("BOMBCURS_SHP", rules.BOMBCURS_SHP == nullptr);
	Check("CHRONOSK_SHP", rules.CHRONOSK_SHP == nullptr);
	Check("IronCurtainDuration", rules.IronCurtainDuration == 0);
	Check("PsychicRevealRadius", rules.PsychicRevealRadius == 3);
	Check("IonCannonWarhead", rules.IonCannonWarhead == nullptr);
	Check("VeinholeTypeClass", rules.VeinholeTypeClass == nullptr);
	Check("DefaultMirageDisguises: an empty list", Empty(rules.DefaultMirageDisguises));
	Check("InfantryBlinkDisguiseTime", rules.InfantryBlinkDisguiseTime == 0);
	Check("DefaultLargeGreySmokeSystem", rules.DefaultLargeGreySmokeSystem == nullptr);
	Check("DefaultSmallGreySmokeSystem", rules.DefaultSmallGreySmokeSystem == nullptr);
	Check("DefaultSparkSystem", rules.DefaultSparkSystem == nullptr);
	Check("DefaultLargeRedSmokeSystem", rules.DefaultLargeRedSmokeSystem == nullptr);
	Check("DefaultSmallRedSmokeSystem", rules.DefaultSmallRedSmokeSystem == nullptr);
	Check("DefaultDebrisSmokeSystem", rules.DefaultDebrisSmokeSystem == nullptr);
	Check("DefaultFireStreamSystem", rules.DefaultFireStreamSystem == nullptr);
	Check("DefaultTestParticleSystem", rules.DefaultTestParticleSystem == nullptr);
	Check("DefaultRepairParticleSystem", rules.DefaultRepairParticleSystem == nullptr);
	Check("MyEffectivenessCoefficientDefault", Bits64(rules.MyEffectivenessCoefficientDefault) == 0x0000000000000000ULL); // 0.0
	Check("TargetEffectivenessCoefficientDefault", Bits64(rules.TargetEffectivenessCoefficientDefault) == 0x0000000000000000ULL); // 0.0
	Check("TargetSpecialThreatCoefficientDefault", Bits64(rules.TargetSpecialThreatCoefficientDefault) == 0x0000000000000000ULL); // 0.0
	Check("TargetStrengthCoefficientDefault", Bits64(rules.TargetStrengthCoefficientDefault) == 0x0000000000000000ULL); // 0.0
	Check("TargetDistanceCoefficientDefault", Bits64(rules.TargetDistanceCoefficientDefault) == 0x0000000000000000ULL); // 0.0
	Check("DumbMyEffectivenessCoefficient", Bits64(rules.DumbMyEffectivenessCoefficient) == 0x0000000000000000ULL); // 0.0
	Check("DumbTargetEffectivenessCoefficient", Bits64(rules.DumbTargetEffectivenessCoefficient) == 0x0000000000000000ULL); // 0.0
	Check("DumbTargetSpecialThreatCoefficient", Bits64(rules.DumbTargetSpecialThreatCoefficient) == 0x0000000000000000ULL); // 0.0
	Check("DumbTargetStrengthCoefficient", Bits64(rules.DumbTargetStrengthCoefficient) == 0x0000000000000000ULL); // 0.0
	Check("DumbTargetDistanceCoefficient", Bits64(rules.DumbTargetDistanceCoefficient) == 0x0000000000000000ULL); // 0.0
	Check("EnemyHouseThreatBonus", Bits64(rules.EnemyHouseThreatBonus) == 0x0000000000000000ULL); // 0.0
	Check("TurboBoost", Bits64(rules.TurboBoost) == 0x3FF8000000000000ULL); // 1.5
	Check("AttackInterval", Bits64(rules.AttackInterval) == 0x4008000000000000ULL); // 3.0
	Check("AttackDelay", Bits64(rules.AttackDelay) == 0x4014000000000000ULL); // 5.0
	Check("PowerEmergency", Bits64(rules.PowerEmergency) == 0x3FE8000000000000ULL); // 0.75
	Check("AirstripRatio", Bits64(rules.AirstripRatio) == 0x3FBEB851EB851EB8ULL); // 0.12
	Check("AirstripLimit", rules.AirstripLimit == 5);
	Check("HelipadRatio", Bits64(rules.HelipadRatio) == 0x3FBEB851EB851EB8ULL); // 0.12
	Check("HelipadLimit", rules.HelipadLimit == 5);
	Check("TeslaRatio", Bits64(rules.TeslaRatio) == 0x3FC47AE147AE147BULL); // 0.16
	Check("TeslaLimit", rules.TeslaLimit == 10);
	Check("AARatio", Bits64(rules.AARatio) == 0x3FC1EB851EB851ECULL); // 0.14
	Check("AALimit", rules.AALimit == 10);
	Check("DefenseRatio", Bits64(rules.DefenseRatio) == 0x3FE0000000000000ULL); // 0.5
	Check("DefenseLimit", rules.DefenseLimit == 40);
	Check("WarRatio", Bits64(rules.WarRatio) == 0x3FB999999999999AULL); // 0.1
	Check("WarLimit", rules.WarLimit == 2);
	Check("BarracksRatio", Bits64(rules.BarracksRatio) == 0x3FC47AE147AE147BULL); // 0.16
	Check("BarracksLimit", rules.BarracksLimit == 2);
	Check("RefineryLimit", rules.RefineryLimit == 4);
	Check("RefineryRatio", Bits64(rules.RefineryRatio) == 0x3FC47AE147AE147BULL); // 0.16
	Check("BaseSizeAdd", rules.BaseSizeAdd == 3);
	Check("PowerSurplus", rules.PowerSurplus == 50);
	Check("InfantryReserve", rules.InfantryReserve == 2000);
	Check("InfantryBaseMult", rules.InfantryBaseMult == 2);
	Check("SoloCrateMoney", rules.SoloCrateMoney == 2000);
	Check("TreeStrength", rules.TreeStrength == 25);
	Check("UnitCrateType", rules.UnitCrateType == nullptr);
	Check("PatrolScan", Bits64(rules.PatrolScan) == 0x3F90624DD2F1A9FCULL); // 0.016
	Check("TeamDelays: an empty list", Empty(rules.TeamDelays));
	Check("AIHateDelays: an empty list", Empty(rules.AIHateDelays));
	Check("DissolveUnfilledTeamDelay", rules.DissolveUnfilledTeamDelay == 5000);
	Check("AIIonCannonConYardValue: an empty list", Empty(rules.AIIonCannonConYardValue));
	Check("AIIonCannonWarFactoryValue: an empty list", Empty(rules.AIIonCannonWarFactoryValue));
	Check("AIIonCannonPowerValue: an empty list", Empty(rules.AIIonCannonPowerValue));
	Check("AIIonCannonTechCenterValue: an empty list", Empty(rules.AIIonCannonTechCenterValue));
	Check("AIIonCannonEngineerValue: an empty list", Empty(rules.AIIonCannonEngineerValue));
	Check("AIIonCannonThiefValue: an empty list", Empty(rules.AIIonCannonThiefValue));
	Check("AIIonCannonHarvesterValue: an empty list", Empty(rules.AIIonCannonHarvesterValue));
	Check("AIIonCannonMCVValue: an empty list", Empty(rules.AIIonCannonMCVValue));
	Check("AIIonCannonAPCValue: an empty list", Empty(rules.AIIonCannonAPCValue));
	Check("AIIonCannonBaseDefenseValue: an empty list", Empty(rules.AIIonCannonBaseDefenseValue));
	Check("AIIonCannonPlugValue: an empty list", Empty(rules.AIIonCannonPlugValue));
	Check("AIIonCannonHelipadValue: an empty list", Empty(rules.AIIonCannonHelipadValue));
	Check("AIIonCannonTempleValue: an empty list", Empty(rules.AIIonCannonTempleValue));
	Check("AIAlternateProductionCreditCutoff", rules.AIAlternateProductionCreditCutoff == 1000);
	Check("MultiplayerAICM: an empty list", Empty(rules.MultiplayerAICM));
	Check("AIVirtualPurifiers: an empty list", Empty(rules.AIVirtualPurifiers));
	Check("AISlaveMinerNumber: an empty list", Empty(rules.AISlaveMinerNumber));
	Check("HarvestersPerRefinery: an empty list", Empty(rules.HarvestersPerRefinery));
	Check("AIExtraRefineries: an empty list", Empty(rules.AIExtraRefineries));
	Check("MinimumAIDefensiveTeams: an empty list", Empty(rules.MinimumAIDefensiveTeams));
	Check("MaximumAIDefensiveTeams: an empty list", Empty(rules.MaximumAIDefensiveTeams));
	Check("TotalAITeamCap: an empty list", Empty(rules.TotalAITeamCap));
	Check("AIUseTurbineUpgradeProbability", Bits64(rules.AIUseTurbineUpgradeProbability) == 0x3FF0000000000000ULL); // 1.0
	Check("FillEarliestTeamProbability: an empty list", Empty(rules.FillEarliestTeamProbability));
	Check("CloakDelay", Bits64(rules.CloakDelay) == 0x0000000000000000ULL); // 0.0
	Check("GameSpeedBias", Bits64(rules.GameSpeedBias) == 0x3FF0000000000000ULL); // 1.0
	Check("BaseBias", Bits64(rules.BaseBias) == 0x3FF0000000000000ULL); // 1.0
	Check("ExpSpread", Bits64(rules.ExpSpread) == 0x3FE0000000000000ULL); // 0.5
	Check("FireSupress", rules.FireSupress == 256);
	Check("MaxIQLevels", rules.MaxIQLevels == 5);
	Check("IQSuperWeapons", rules.IQSuperWeapons == 4);
	Check("IQProduction", rules.IQProduction == 5);
	Check("IQGuardArea", rules.IQGuardArea == 4);
	Check("IQRepairSell", rules.IQRepairSell == 3);
	Check("AutoCrush", rules.AutoCrush == 2);
	Check("IQScatter", rules.IQScatter == 3);
	Check("IQContentScan", rules.IQContentScan == 4);
	Check("IQAircraft", rules.IQAircraft == 4);
	Check("IQHarvester", rules.IQHarvester == 3);
	Check("IQSellBack", rules.IQSellBack == 2);
	Check("AIBaseSpacing", rules.AIBaseSpacing == 1);
	Check("SilverCrate", rules.SilverCrate == 2);
	Check("WoodCrate", rules.WoodCrate == 0);
	Check("WaterCrate", rules.WaterCrate == 0);
	Check("CrateMinimum", rules.CrateMinimum == 1);
	Check("CrateMaximum", rules.CrateMaximum == 255);
	Check("LandingSearchRange", rules.LandingSearchRange == 8192);
	Check("DropZoneAnim", rules.DropZoneAnim == nullptr);
	Check("MinMoney", rules.MinMoney == 2500);
	Check("Money", rules.Money == 10000);
	Check("MaxMoney", rules.MaxMoney == 10000);
	Check("MoneyIncrement", rules.MoneyIncrement == 100);
	Check("MinUnitCount", rules.MinUnitCount == 1);
	Check("UnitCount", rules.UnitCount == 10);
	Check("MaxUnitCount", rules.MaxUnitCount == 20);
	Check("TechLevel", rules.TechLevel == 10);
	Check("GameSpeed", rules.GameSpeed == 6);
	Check("AIDifficulty", rules.AIDifficulty == 1);
	Check("AIPlayers", rules.AIPlayers == 1);
	Check("BridgeDestruction", rules.BridgeDestruction == true);
	Check("ShadowGrow", rules.ShadowGrow == false);
	Check("Shroud", rules.Shroud == true);
	Check("Bases", rules.Bases == true);
	Check("TiberiumGrows", rules.TiberiumGrows == true);
	Check("Crates", rules.Crates == true);
	Check("CaptureTheFlag", rules.CaptureTheFlag == false);
	Check("HarvesterTruce", rules.HarvesterTruce == false);
	Check("MultiEngineer", rules.MultiEngineer == false);
	Check("AlliesAllowed", rules.AlliesAllowed == false);
	Check("ShortGame", rules.ShortGame == false);
	Check("FogOfWar", rules.FogOfWar == false);
	Check("MCVRedeploys", rules.MCVRedeploys == true);
	Check("SuperWeaponsAllowed", rules.SuperWeaponsAllowed == true);
	Check("BuildOffAlly", rules.BuildOffAlly == true);
	Check("AllyChangeAllowed", rules.AllyChangeAllowed == true);
	Check("DropZoneRadius", rules.DropZoneRadius == 1024);
	Check("MessageDelay", Bits64(rules.MessageDelay) == 0x3FE3333333333333ULL); // 0.6
	Check("SavourDelay", Bits64(rules.SavourDelay) == 0x3F9EB851EB851EB8ULL); // 0.03
	Check("Players", rules.Players == 8);
	Check("BaseDefenseDelay", Bits64(rules.BaseDefenseDelay) == 0x3FD0000000000000ULL); // 0.25
	Check("SuspendPriority", rules.SuspendPriority == 20);
	Check("SuspendDelay", Bits64(rules.SuspendDelay) == 0x4000000000000000ULL); // 2.0
	Check("SurvivorRate", Bits64(rules.SurvivorRate) == 0x3FE0000000000000ULL); // 0.5
	Check("AlliedSurvivorDivisor", rules.AlliedSurvivorDivisor == 200);
	Check("SovietSurvivorDivisor", rules.SovietSurvivorDivisor == 100);
	Check("ThirdSurvivorDivisor", rules.ThirdSurvivorDivisor == 300);
	Check("ReloadRate", Bits64(rules.ReloadRate) == 0x3FA999999999999AULL); // 0.05
	Check("AutocreateTime", Bits64(rules.AutocreateTime) == 0x4014000000000000ULL); // 5.0
	Check("BuildupTime", Bits64(rules.BuildupTime) == 0x3FA999999999999AULL); // 0.05
	Check("HarvesterLoadRate", rules.HarvesterLoadRate == 2);
	Check("HarvesterDumpRate", Bits64(rules.HarvesterDumpRate) == 0x3F90624DD2F1A9FCULL); // 0.016
	Check("AtomDamage", rules.AtomDamage == 1000);
	Check("Difficulties: not stored, 0", ZeroDifficulty(rules.Difficulties[0]) && ZeroDifficulty(rules.Difficulties[1])
		&& ZeroDifficulty(rules.Difficulties[2]));
	Check("GrowthRate", Bits64(rules.GrowthRate) == 0x4000000000000000ULL); // 2.0
	Check("ShroudRate", Bits64(rules.ShroudRate) == 0x4010000000000000ULL); // 4.0
	Check("FogRate", Bits64(rules.FogRate) == 0x3FA999999999999AULL); // 0.05
	Check("IceGrowthRate", Bits64(rules.IceGrowthRate) == 0x3FF0000000000000ULL); // 1.0
	Check("VeinGrowthRate", Bits64(rules.VeinGrowthRate) == 0x3FF0000000000000ULL); // 1.0
	Check("IceSolidifyFrameTime", rules.IceSolidifyFrameTime == 500);
	Check("AmbientChangeRate", Bits64(rules.AmbientChangeRate) == 0x3FC999999999999AULL); // 0.2
	Check("AmbientChangeStep", Bits64(rules.AmbientChangeStep) == 0x3FB999999999999AULL); // 0.1
	Check("CrateRegen", Bits64(rules.CrateRegen) == 0x4024000000000000ULL); // 10.0
	Check("TimerWarning", Bits64(rules.TimerWarning) == 0x4000000000000000ULL); // 2.0
	Check("TiberiumTransmogrify (not stored: 0)", rules.TiberiumTransmogrify == 0);
	Check("unknown_double_1690", Bits64(rules.unknown_double_1690) == 0x402C000000000000ULL); // 14.0
	Check("unknown_double_1698", Bits64(rules.unknown_double_1698) == 0x4014000000000000ULL); // 5.0
	Check("unknown_double_16A0", Bits64(rules.unknown_double_16A0) == 0x4024000000000000ULL); // 10.0
	Check("SpeakDelay", Bits64(rules.SpeakDelay) == 0x4000000000000000ULL); // 2.0
	Check("DamageDelay", Bits64(rules.DamageDelay) == 0x3FF0000000000000ULL); // 1.0
	Check("Gravity", rules.Gravity == 3);
	Check("LeptonsPerSightIncrease", rules.LeptonsPerSightIncrease == 50);
	Check("Incoming", rules.Incoming == 0);
	Check("MinDamage", rules.MinDamage == 1);
	Check("MaxDamage", rules.MaxDamage == 1000);
	Check("RepairStep", rules.RepairStep == 5);
	Check("RepairPercent", Bits64(rules.RepairPercent) == 0x3FD0000000000000ULL); // 0.25
	Check("IRepairStep", rules.IRepairStep == 1);
	Check("RepairRate", Bits64(rules.RepairRate) == 0x3F90624DD2F1A9FCULL); // 0.016
	Check("URepairRate", Bits64(rules.URepairRate) == 0x3F90624DD2F1A9FCULL); // 0.016
	Check("IRepairRate", Bits64(rules.IRepairRate) == 0x3F90624DD2F1A9FCULL); // 0.016
	Check("unknown_double_16F8", Bits64(rules.unknown_double_16F8) == 0x3FF0000000000000ULL); // 1.0
	Check("ConditionYellow", Bits64(rules.ConditionYellow) == 0x3FE0000000000000ULL); // 0.5
	Check("ConditionRed", Bits64(rules.ConditionRed) == 0x3FE0000000000000ULL); // 0.5
	Check("IdleActionFrequency", Bits64(rules.IdleActionFrequency) == 0x3FB53F7CED916873ULL); // 0.083
	Check("CloseEnough", rules.CloseEnough == 640);
	Check("Stray", rules.Stray == 512);
	Check("RelaxedStray", rules.RelaxedStray == 512);
	Check("GuardModeStray (not stored: 0)", rules.GuardModeStray == 0);
	Check("Crush", rules.Crush == 384);
	Check("CrateRadius", rules.CrateRadius == 640);
	Check("HomingScatter", rules.HomingScatter == 512);
	Check("BallisticScatter", rules.BallisticScatter == 256);
	Check("RefundPercent", Bits64(rules.RefundPercent) == 0x3FE0000000000000ULL); // 0.5
	Check("BridgeStrength", rules.BridgeStrength == 1000);
	Check("BuildSpeed", Bits64(rules.BuildSpeed) == 0x3FF0000000000000ULL); // 1.0
	Check("C4Delay", Bits64(rules.C4Delay) == 0x3F9EB851EB851EB8ULL); // 0.03
	Check("CreditReserve", rules.CreditReserve == 1000);
	Check("PathDelay", Bits64(rules.PathDelay) == 0x3F90624DD2F1A9FCULL); // 0.016
	Check("BlockagePathDelay", rules.BlockagePathDelay == 60);
	Check("MovieTime", Bits64(rules.MovieTime) == 0x3FD0000000000000ULL); // 0.25
	Check("TiberiumShortScan", rules.TiberiumShortScan == 1536);
	Check("TiberiumLongScan", rules.TiberiumLongScan == 8192);
	Check("SlaveMinerShortScan", rules.SlaveMinerShortScan == 1280);
	Check("SlaveMinerSlaveScan", rules.SlaveMinerSlaveScan == 4096);
	Check("SlaveMinerLongScan", rules.SlaveMinerLongScan == 20480);
	Check("SlaveMinerScanCorrection", rules.SlaveMinerScanCorrection == 768);
	Check("SlaveMinerKickFrameDelay", rules.SlaveMinerKickFrameDelay == 2147483647);
	Check("LightningDeferment", rules.LightningDeferment == 250);
	Check("LightningDamage", rules.LightningDamage == 200);
	Check("LightningStormDuration", rules.LightningStormDuration == 900);
	Check("LightningHitDelay", rules.LightningHitDelay == 90);
	Check("LightningScatterDelay", rules.LightningScatterDelay == 10);
	Check("LightningCellSpread", rules.LightningCellSpread == 10);
	Check("LightningSeparation", rules.LightningSeparation == 3);
	Check("LightningPrintText", rules.LightningPrintText == true);
	Check("LightningWarhead", rules.LightningWarhead == nullptr);
	Check("ForceShieldRadius", rules.ForceShieldRadius == 10);
	Check("ForceShieldDuration", rules.ForceShieldDuration == 400);
	Check("ForceShieldBlackoutDuration", rules.ForceShieldBlackoutDuration == 800);
	Check("ForceShieldPlayFadeSoundTime", rules.ForceShieldPlayFadeSoundTime == 50);
	Check("MutateExplosion", rules.MutateExplosion == false);
	Check("CollapseChance", rules.CollapseChance == 100);
	Check("WeedCapacity", rules.WeedCapacity == 0);
	Check("ExtraUnitLight", Bits32(rules.ExtraUnitLight) == 0x00000000u); // 0.0
	Check("ExtraInfantryLight", Bits32(rules.ExtraInfantryLight) == 0x00000000u); // 0.0
	Check("ExtraAircraftLight", Bits32(rules.ExtraAircraftLight) == 0x00000000u); // 0.0
	Check("Paranoid", rules.Paranoid == true);
	Check("CurleyShuffle", rules.CurleyShuffle == false);
	Check("BlendedFog", rules.BlendedFog == true);
	Check("CompEasyBonus", rules.CompEasyBonus == true);
	Check("FineDiffControl", rules.FineDiffControl == false);
	Check("TiberiumExplosive", rules.TiberiumExplosive == false);
	Check("EnemyHealth", rules.EnemyHealth == true);
	Check("AllyReveal", rules.AllyReveal == true);
	Check("SeparateAircraft", rules.SeparateAircraft == false);
	Check("TreeTargeting", rules.TreeTargeting == false);
	Check("NamedCivilians", rules.NamedCivilians == false);
	Check("PlayerAutoCrush", rules.PlayerAutoCrush == false);
	Check("PlayerReturnFire", rules.PlayerReturnFire == false);
	Check("PlayerScatter", rules.PlayerScatter == false);
	Check("RevealByHeight", rules.RevealByHeight == true);
	Check("AllowShroudedSubteranneanMoves", rules.AllowShroudedSubteranneanMoves == false);
	Check("ShroudGrow", rules.ShroudGrow == false);
	Check("NodAIBuildsWalls", rules.NodAIBuildsWalls == true);
	Check("AIBuildsWalls", rules.AIBuildsWalls == true);
	Check("UseMinDefenseRule", rules.UseMinDefenseRule == true);
	Check("EMPulseSparkles", rules.EMPulseSparkles == nullptr);
	Check("EngineerCaptureLevel", Bits32(rules.EngineerCaptureLevel) == 0x3F800000u); // 1.0
	Check("EngineerCaptureLevel_", Bits32(rules.EngineerCaptureLevel_) == 0x00000000u); // 0.0
	Check("TalkBubbleTime", rules.TalkBubbleTime == 300);
	Check("RadDurationMultiple", rules.RadDurationMultiple == 0);
	Check("RadApplicationDelay", rules.RadApplicationDelay == 0);
	Check("RadLevelMax", rules.RadLevelMax == 0);
	Check("RadLevelDelay", rules.RadLevelDelay == 0);
	Check("RadLightDelay", rules.RadLightDelay == 0);
	Check("RadLevelFactor", Bits64(rules.RadLevelFactor) == 0x0000000000000000ULL); // 0.0
	Check("RadLightFactor", Bits64(rules.RadLightFactor) == 0x0000000000000000ULL); // 0.0
	Check("RadTintFactor", Bits64(rules.RadTintFactor) == 0x0000000000000000ULL); // 0.0
	Check("RadColor", rules.RadColor.R == 0 && rules.RadColor.G == 0 && rules.RadColor.B == 0);
	Check("RadSiteWarhead", rules.RadSiteWarhead == nullptr);
	Check("ElevationIncrement", rules.ElevationIncrement == 0);
	Check("ElevationIncrementBonus", Bits64(rules.ElevationIncrementBonus) == 0x3FF0000000000000ULL); // 1.0
	Check("ElevationBonusCap", Bits64(rules.ElevationBonusCap) == 0x0000000000000000ULL); // 0.0
	Check("AlliedWallTransparency", rules.AlliedWallTransparency == false);
	Check("WallPenetratorThreshold", Bits64(rules.WallPenetratorThreshold) == 0x3FE0000000000000ULL); // 0.5
	Check("LocalRadarColor", rules.LocalRadarColor.R == 255 && rules.LocalRadarColor.G == 255 && rules.LocalRadarColor.B == 255);
	Check("LineTrailColorOverride", rules.LineTrailColorOverride.R == 0 && rules.LineTrailColorOverride.G == 0 && rules.LineTrailColorOverride.B == 0);
	Check("ChronoBeamColor", rules.ChronoBeamColor.R == 0 && rules.ChronoBeamColor.G == 0 && rules.ChronoBeamColor.B == 0);
	Check("MagnaBeamColor", rules.MagnaBeamColor.R == 0 && rules.MagnaBeamColor.G == 0 && rules.MagnaBeamColor.B == 0);
	Check("OreTwinkleChance", rules.OreTwinkleChance == 50);
	Check("OreTwinkle", rules.OreTwinkle == nullptr);
	Check("ColorAdd: all black", Zero(rules.ColorAdd, sizeof rules.ColorAdd));
	Check("LaserTargetColor", rules.LaserTargetColor == 0);
	Check("IronCurtainColor", rules.IronCurtainColor == 0);
	Check("BerserkColor", rules.BerserkColor == 0);
	Check("ForceShieldColor", rules.ForceShieldColor == 0);
	Check("DirectRockingCoefficient", Bits32(rules.DirectRockingCoefficient) == 0x3F800000u); // 1.0
	Check("FallBackCoefficient", Bits32(rules.FallBackCoefficient) == 0x3F800000u); // 1.0
	{
		RocketStruct const & r = rules.V3Rocket;
		Check("V3Rocket", r.PauseFrames == 0
			&& r.TiltFrames == 60
			&& Bits32(r.PitchInitial) == 0x00000000u
			&& Bits32(r.PitchFinal) == 0x3F800000u
			&& Bits32(r.TurnRate) == 0x3D4CCCCDu
			&& r.RaiseRate == 1
			&& Bits32(r.Acceleration) == 0x3ECCCCCDu
			&& r.Altitude == 768
			&& r.Damage == 1000
			&& r.EliteDamage == 1000
			&& r.BodyLength == 256
			&& r.LazyCurve == true
			&& r.Type == nullptr);
	}
	{
		RocketStruct const & r = rules.DMisl;
		Check("DMisl", r.PauseFrames == 10
			&& r.TiltFrames == 60
			&& Bits32(r.PitchInitial) == 0x00000000u
			&& Bits32(r.PitchFinal) == 0x3F800000u
			&& Bits32(r.TurnRate) == 0x3D4CCCCDu
			&& r.RaiseRate == 1
			&& Bits32(r.Acceleration) == 0x3ECCCCCDu
			&& r.Altitude == 768
			&& r.Damage == 1000
			&& r.EliteDamage == 1000
			&& r.BodyLength == 128
			&& r.LazyCurve == false
			&& r.Type == nullptr);
	}
	{
		RocketStruct const & r = rules.CMisl;
		Check("CMisl", r.PauseFrames == 10
			&& r.TiltFrames == 30
			&& Bits32(r.PitchInitial) == 0x3F800000u
			&& Bits32(r.PitchFinal) == 0x3F800000u
			&& Bits32(r.TurnRate) == 0x3F800000u
			&& r.RaiseRate == 1
			&& Bits32(r.Acceleration) == 0x3F19999Au
			&& r.Altitude == 768
			&& r.Damage == 500
			&& r.EliteDamage == 500
			&& r.BodyLength == 128
			&& r.LazyCurve == false
			&& r.Type == nullptr);
	}
}

} // namespace

int main()
{
	TestConstructor();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
