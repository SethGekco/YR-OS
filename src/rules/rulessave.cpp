// RulesClass's part of a saved game (wave 16a): Save (0x674730), its image
// and the TypeList savers it calls that no other converted code had.

#include "rules/rulesclass.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "platform/com.h"
#include "smudge/smudgetypeclass.h"
#include "terraintype/terraintypeclass.h"
#include "trigger/triggerimage.h"
#include "types/savedlists.h"
#include "types/technotypeclass.h"
#include "unittype/unittypeclass.h"
#include "voxelanim/voxelanimtypeclass.h"

#include <cstring>
#include <vector>

// The TypeList<T>::Save bodies (thiscall, the stream the one argument, ret
// 4; 75 bytes each, the list's count then 4 bytes per entry, no answer
// looked at): one template body, SavedLists::Write. The int and
// AnimTypeClass ones (0x67A520, 0x67A4A0) are TechnoTypeClass::SaveIntList
// and SaveAnimList.
// gamemd 0x67A3C0 TypeList<VoxelAnimTypeClass *>::Save(IStream *) (?)
template void SavedLists::Write<VoxelAnimTypeClass *>(IStream *, DynamicVectorClass<VoxelAnimTypeClass *> const &);
// gamemd 0x67A630 TypeList<SmudgeTypeClass *>::Save(IStream *) (?)
template void SavedLists::Write<SmudgeTypeClass *>(IStream *, DynamicVectorClass<SmudgeTypeClass *> const &);
// gamemd 0x67A6E0 TypeList<BuildingTypeClass *>::Save(IStream *) (?)
template void SavedLists::Write<BuildingTypeClass *>(IStream *, DynamicVectorClass<BuildingTypeClass *> const &);
// gamemd 0x67A770 TypeList<UnitTypeClass *>::Save(IStream *) (?)
template void SavedLists::Write<UnitTypeClass *>(IStream *, DynamicVectorClass<UnitTypeClass *> const &);
// gamemd 0x67A7D0 TypeList<AircraftTypeClass *>::Save(IStream *) (?)
template void SavedLists::Write<AircraftTypeClass *>(IStream *, DynamicVectorClass<AircraftTypeClass *> const &);
// gamemd 0x67A850 TypeList<InfantryTypeClass *>::Save(IStream *) (?)
template void SavedLists::Write<InfantryTypeClass *>(IStream *, DynamicVectorClass<InfantryTypeClass *> const &);
// gamemd 0x67A8E0 TypeList<TerrainTypeClass *>::Save(IStream *) (?)
template void SavedLists::Write<TerrainTypeClass *>(IStream *, DynamicVectorClass<TerrainTypeClass *> const &);

// gamemd 0x674730 RulesClass::Save(IStream *) (?)
void RulesClass::Save(IStream * stream) const
{
	std::vector<unsigned char> image(ImageSize, 0);
	Pack_Image(image.data());
	stream->Write(image.data(), ImageSize, nullptr); // slot +0x10
	// The lists in the executable's order (the 28 int lists first, written
	// inline; then the savers).
	SavedLists::Write(stream, AIIonCannonConYardValue); // +0x1194  inline
	SavedLists::Write(stream, AIIonCannonWarFactoryValue); // +0x11B0  inline
	SavedLists::Write(stream, AIIonCannonPowerValue); // +0x11CC  inline
	SavedLists::Write(stream, AIIonCannonTechCenterValue); // +0x11E8  inline
	SavedLists::Write(stream, AIIonCannonEngineerValue); // +0x1204  inline
	SavedLists::Write(stream, AIIonCannonThiefValue); // +0x1220  inline
	SavedLists::Write(stream, AIIonCannonHarvesterValue); // +0x123C  inline
	SavedLists::Write(stream, AIIonCannonMCVValue); // +0x1258  inline
	SavedLists::Write(stream, AIIonCannonAPCValue); // +0x1274  inline
	SavedLists::Write(stream, AIIonCannonBaseDefenseValue); // +0x1290  inline
	SavedLists::Write(stream, AIIonCannonPlugValue); // +0x12AC  inline
	SavedLists::Write(stream, AIIonCannonHelipadValue); // +0x12C8  inline
	SavedLists::Write(stream, AIIonCannonTempleValue); // +0x12E4  inline
	SavedLists::Write(stream, FillEarliestTeamProbability); // +0x13F0  inline
	SavedLists::Write(stream, TeamDelays); // +0x1158  inline
	SavedLists::Write(stream, AIForcePredictionFudge); // +0x9A8  inline
	SavedLists::Write(stream, AlliedBaseDefenseCounts); // +0xD80  inline
	SavedLists::Write(stream, SovietBaseDefenseCounts); // +0xD9C  inline
	SavedLists::Write(stream, ThirdBaseDefenseCounts); // +0xDB8  inline
	SavedLists::Write(stream, OverloadCount); // +0xEE8  inline
	SavedLists::Write(stream, OverloadDamage); // +0xF04  inline
	SavedLists::Write(stream, OverloadFrames); // +0xF20  inline
	SavedLists::Write(stream, DisabledDisguiseDetectionPercent); // +0xE10  inline
	SavedLists::Write(stream, AISuperDefenseProbability); // +0xEC4  inline
	SavedLists::Write(stream, AIAutoDeployFrameDelay); // +0xE2C  inline
	SavedLists::Write(stream, AIPickWallDefensePercent); // +0xDD4  inline
	SavedLists::Write(stream, MinimumAIDefensiveTeams); // +0x1390  inline
	SavedLists::Write(stream, MaximumAIDefensiveTeams); // +0x13AC  inline
	TechnoTypeClass::SaveIntList(stream, AICaptureNormal); // +0xE4C; 0x67A520
	TechnoTypeClass::SaveIntList(stream, AICaptureWounded); // +0xE68; 0x67A520
	TechnoTypeClass::SaveIntList(stream, AICaptureLowPower); // +0xE84; 0x67A520
	TechnoTypeClass::SaveIntList(stream, AICaptureLowMoney); // +0xEA0; 0x67A520
	TechnoTypeClass::SaveIntList(stream, MultiplayerAICM); // +0x1304; 0x67A520
	TechnoTypeClass::SaveIntList(stream, AIVirtualPurifiers); // +0x1320; 0x67A520
	TechnoTypeClass::SaveIntList(stream, AISlaveMinerNumber); // +0x133C; 0x67A520
	TechnoTypeClass::SaveIntList(stream, HarvestersPerRefinery); // +0x1358; 0x67A520
	TechnoTypeClass::SaveIntList(stream, AIExtraRefineries); // +0x1374; 0x67A520
	TechnoTypeClass::SaveIntList(stream, TotalAITeamCap); // +0x13C8; 0x67A520
	TechnoTypeClass::SaveIntList(stream, AIHateDelays); // +0x1174; 0x67A520
	TechnoTypeClass::SaveIntList(stream, RadarEventSuppressionDistances); // +0x43C; 0x67A520
	TechnoTypeClass::SaveIntList(stream, RadarEventVisibilityDurations); // +0x458; 0x67A520
	TechnoTypeClass::SaveIntList(stream, RadarEventDurations); // +0x474; 0x67A520
	SavedLists::Write(stream, BarrelDebris); // +0x58; 0x67A3C0
	SavedLists::Write(stream, ExplosiveVoxelDebris); // +0x600; 0x67A3C0
	TechnoTypeClass::SaveIntList(stream, PrerequisitePower); // +0x358; 0x67A520
	TechnoTypeClass::SaveIntList(stream, PrerequisiteFactory); // +0x374; 0x67A520
	TechnoTypeClass::SaveIntList(stream, PrerequisiteBarracks); // +0x390; 0x67A520
	TechnoTypeClass::SaveIntList(stream, PrerequisiteRadar); // +0x3AC; 0x67A520
	TechnoTypeClass::SaveIntList(stream, PrerequisiteTech); // +0x3C8; 0x67A520
	TechnoTypeClass::SaveIntList(stream, PrerequisiteProc); // +0x3E4; 0x67A520
	TechnoTypeClass::SaveIntList(stream, CreditTicks); // +0x6CC; 0x67A520
	TechnoTypeClass::SaveIntList(stream, LightningSounds); // +0x734; 0x67A520
	SavedLists::Write(stream, Scorches); // +0x7C4; 0x67A630
	SavedLists::Write(stream, Scorches1); // +0x7E0; 0x67A630
	SavedLists::Write(stream, Scorches2); // +0x7FC; 0x67A630
	SavedLists::Write(stream, Scorches3); // +0x818; 0x67A630
	SavedLists::Write(stream, Scorches4); // +0x834; 0x67A630
	SavedLists::Write(stream, RepairBay); // +0x850; 0x67A6E0
	SavedLists::Write(stream, Shipyard); // +0x880; 0x67A6E0
	SavedLists::Write(stream, BuildConst); // +0x8AC; 0x67A6E0
	SavedLists::Write(stream, BuildPower); // +0x8C8; 0x67A6E0
	SavedLists::Write(stream, BuildRefinery); // +0x8E4; 0x67A6E0
	SavedLists::Write(stream, BuildBarracks); // +0x900; 0x67A6E0
	SavedLists::Write(stream, BuildTech); // +0x91C; 0x67A6E0
	SavedLists::Write(stream, BuildWeapons); // +0x938; 0x67A6E0
	SavedLists::Write(stream, AlliedBaseDefenses); // +0x954; 0x67A6E0
	SavedLists::Write(stream, SovietBaseDefenses); // +0x970; 0x67A6E0
	SavedLists::Write(stream, ThirdBaseDefenses); // +0x98C; 0x67A6E0
	SavedLists::Write(stream, BuildDefense); // +0x9C4; 0x67A6E0
	SavedLists::Write(stream, BuildPDefense); // +0x9E0; 0x67A6E0
	SavedLists::Write(stream, BuildAA); // +0x9FC; 0x67A6E0
	SavedLists::Write(stream, BuildHelipad); // +0xA18; 0x67A6E0
	SavedLists::Write(stream, BuildRadar); // +0xA34; 0x67A6E0
	SavedLists::Write(stream, ConcreteWalls); // +0xA50; 0x67A6E0
	SavedLists::Write(stream, NSGates); // +0xA6C; 0x67A6E0
	SavedLists::Write(stream, EWGates); // +0xA88; 0x67A6E0
	SavedLists::Write(stream, BuildNavalYard); // +0xAA4; 0x67A6E0
	SavedLists::Write(stream, BuildDummy); // +0xAC0; 0x67A6E0
	SavedLists::Write(stream, NeutralTechBuildings); // +0xADC; 0x67A6E0
	SavedLists::Write(stream, PadAircraft); // +0xB58; 0x67A7D0
	TechnoTypeClass::SaveAnimList(stream, OnFire); // +0xB74; 0x67A4A0
	TechnoTypeClass::SaveAnimList(stream, TreeFire); // +0xB90; 0x67A4A0
	TechnoTypeClass::SaveAnimList(stream, SplashList); // +0xBC0; 0x67A4A0
	SavedLists::Write(stream, BaseUnit); // +0xB20; 0x67A770
	SavedLists::Write(stream, DefaultMirageDisguises); // +0xFF8; 0x67A8E0
	SavedLists::Write(stream, HarvesterUnit); // +0xB3C; 0x67A770
	SavedLists::Write(stream, SecretInfantry); // +0xD00; 0x67A850
	SavedLists::Write(stream, SecretUnits); // +0xD1C; 0x67A770
	SavedLists::Write(stream, SecretBuildings); // +0xD38; 0x67A6E0
	TechnoTypeClass::SaveAnimList(stream, DeadBodies); // +0x120; 0x67A4A0
	TechnoTypeClass::SaveAnimList(stream, DropPod); // +0x104; 0x67A4A0
	TechnoTypeClass::SaveAnimList(stream, MetallicDebris); // +0x13C; 0x67A4A0
	TechnoTypeClass::SaveAnimList(stream, BridgeExplosions); // +0x158; 0x67A4A0
	TechnoTypeClass::SaveIntList(stream, IceCrackSounds); // +0x648; 0x67A520
	SavedLists::Write(stream, AmerParaDropInf); // +0xC04; 0x67A850
	TechnoTypeClass::SaveIntList(stream, AmerParaDropNum); // +0xC20; 0x67A520
	SavedLists::Write(stream, AllyParaDropInf); // +0xC3C; 0x67A850
	TechnoTypeClass::SaveIntList(stream, AllyParaDropNum); // +0xC58; 0x67A520
	SavedLists::Write(stream, SovParaDropInf); // +0xC74; 0x67A850
	TechnoTypeClass::SaveIntList(stream, SovParaDropNum); // +0xC90; 0x67A520
	SavedLists::Write(stream, YuriParaDropInf); // +0xCAC; 0x67A850
	TechnoTypeClass::SaveIntList(stream, YuriParaDropNum); // +0xCC8; 0x67A520
	SavedLists::Write(stream, AnimToInfantry); // +0xCE4; 0x67A850
	TechnoTypeClass::SaveAnimList(stream, DamageFireTypes); // +0x2A0; 0x67A4A0
	TechnoTypeClass::SaveAnimList(stream, WeatherConClouds); // +0x2BC; 0x67A4A0
	TechnoTypeClass::SaveAnimList(stream, WeatherConBolts); // +0x2D8; 0x67A4A0
	// The 16 colours at +0x1874, three bytes apart.
	for (ColorStruct const & color : ColorAdd) {
		Save_Color(stream, color); // 0x6614F0
	}
}

namespace {

using namespace TriggerImage;

void PackColor(unsigned char * image, int at, ColorStruct const & color)
{
	image[at] = color.R;
	image[at + 1] = color.G;
	image[at + 2] = color.B;
}

void PackRocket(unsigned char * image, int at, RocketStruct const & rocket)
{
	Put32(image, at + 0x00, static_cast<unsigned>(rocket.PauseFrames));
	Put32(image, at + 0x04, static_cast<unsigned>(rocket.TiltFrames));
	std::memcpy(image + at + 0x08, &rocket.PitchInitial, 4);
	std::memcpy(image + at + 0x0C, &rocket.PitchFinal, 4);
	std::memcpy(image + at + 0x10, &rocket.TurnRate, 4);
	Put32(image, at + 0x14, static_cast<unsigned>(rocket.RaiseRate));
	std::memcpy(image + at + 0x18, &rocket.Acceleration, 4);
	Put32(image, at + 0x1C, static_cast<unsigned>(rocket.Altitude));
	Put32(image, at + 0x20, static_cast<unsigned>(rocket.Damage));
	Put32(image, at + 0x24, static_cast<unsigned>(rocket.EliteDamage));
	Put32(image, at + 0x28, static_cast<unsigned>(rocket.BodyLength));
	image[at + 0x2C] = rocket.LazyCurve ? 1 : 0;
	Put32(image, at + 0x30, IdOf(rocket.Type));
}

void PackDifficulty(unsigned char * image, int at, DifficultyStruct const & difficulty)
{
	double const doubles[9] = {difficulty.FirepowerBias, difficulty.GroundspeedBias, difficulty.AirspeedBias,
		difficulty.ArmorBias, difficulty.ROFBias, difficulty.CostBias, difficulty.BuildTimeBias,
		difficulty.RepairDelay, difficulty.BuildDelay};
	std::memcpy(image + at, doubles, sizeof doubles);
	image[at + 0x48] = difficulty.BuildSlowdown ? 1 : 0;
	image[at + 0x49] = difficulty.DestroyWalls ? 1 : 0;
	image[at + 0x4A] = difficulty.ContentScan ? 1 : 0;
}

static_assert(sizeof(double) == 8 && sizeof(float) == 4);

} // namespace

// Generated from the field list of rules/rulesclass.h (each declared field
// at its `// +0x` offset, in offset order); regenerate when fields are
// added.
void RulesClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	Put32(image, 0x0, static_cast<unsigned>(DetailMinFrameRateNormal));
	Put32(image, 0x4, static_cast<unsigned>(DetailMinFrameRateMovie));
	Put32(image, 0x8, static_cast<unsigned>(DetailBufferZoneWidth));
	Put32(image, 0xC, static_cast<unsigned>(AmmoCrateDamage));
	Put32(image, 0x10, IdOf(LargeVisceroid));
	Put32(image, 0x14, IdOf(SmallVisceroid));
	Put32(image, 0x18, static_cast<unsigned>(AttackingAircraftSightRange));
	std::memcpy(image + 0x20, &TunnelSpeed, 8);
	std::memcpy(image + 0x28, &TiberiumHeal, 8);
	Put32(image, 0x30, static_cast<unsigned>(SelfHealInfantryFrames));
	Put32(image, 0x34, static_cast<unsigned>(SelfHealInfantryAmount));
	Put32(image, 0x38, static_cast<unsigned>(SelfHealUnitFrames));
	Put32(image, 0x3C, static_cast<unsigned>(SelfHealUnitAmount));
	image[0x40] = FreeMCV ? 1 : 0;
	image[0x41] = BerzerkAllowed ? 1 : 0;
	Put32(image, 0x44, static_cast<unsigned>(PoseDir));
	Put32(image, 0x48, static_cast<unsigned>(DeployDir));
	Put32(image, 0x4C, IdOf(DropPodPuff));
	Put32(image, 0x50, static_cast<unsigned>(WaypointAnimationSpeed));
	Put32(image, 0x54, IdOf(BarrelExplode));
	// +0x58 BarrelDebris: a list, written after the image
	Put32(image, 0x74, IdOf(BarrelParticle));
	std::memcpy(image + 0x78, &RadarEventColorSpeed, 4);
	Put32(image, 0x7C, static_cast<unsigned>(RadarEventMinRadius));
	std::memcpy(image + 0x80, &RadarEventSpeed, 4);
	std::memcpy(image + 0x84, &RadarEventRotationSpeed, 4);
	Put32(image, 0x88, static_cast<unsigned>(FlashFrameTime));
	Put32(image, 0x8C, static_cast<unsigned>(RadarCombatFlashTime));
	Put32(image, 0x90, static_cast<unsigned>(MaxWaypointPathLength));
	Put32(image, 0x94, IdOf(Wake));
	Put32(image, 0x98, IdOf(NukeTakeOff));
	Put32(image, 0x9C, IdOf(InfantryExplode));
	Put32(image, 0xA0, IdOf(FlamingInfantry));
	Put32(image, 0xA4, IdOf(InfantryHeadPop));
	Put32(image, 0xA8, IdOf(InfantryNuked));
	Put32(image, 0xAC, IdOf(InfantryVirus));
	Put32(image, 0xB0, IdOf(InfantryBrute));
	Put32(image, 0xB4, IdOf(InfantryMutate));
	Put32(image, 0xB8, IdOf(Behind));
	std::memcpy(image + 0xC0, &AITriggerSuccessWeightDelta, 8);
	std::memcpy(image + 0xC8, &AITriggerFailureWeightDelta, 8);
	std::memcpy(image + 0xD0, &AITriggerTrackRecordCoefficient, 8);
	Put32(image, 0xD8, static_cast<unsigned>(VeinholeMonsterStrength));
	Put32(image, 0xDC, static_cast<unsigned>(MaxVeinholeGrowth));
	Put32(image, 0xE0, static_cast<unsigned>(VeinholeGrowthRate));
	Put32(image, 0xE4, static_cast<unsigned>(VeinholeShrinkRate));
	Put32(image, 0xE8, IdOf(VeinAttack));
	Put32(image, 0xEC, static_cast<unsigned>(VeinDamage));
	Put32(image, 0xF0, static_cast<unsigned>(MaximumQueuedObjects));
	Put32(image, 0xF4, static_cast<unsigned>(AircraftFogReveal));
	Put32(image, 0xF8, IdOf(WoodCrateImg));
	Put32(image, 0xFC, IdOf(CrateImg));
	Put32(image, 0x100, IdOf(WaterCrateImg));
	// +0x104 DropPod: a list, written after the image
	// +0x120 DeadBodies: a list, written after the image
	// +0x13C MetallicDebris: a list, written after the image
	// +0x158 BridgeExplosions: a list, written after the image
	Put32(image, 0x174, static_cast<unsigned>(DigSound));
	Put32(image, 0x178, static_cast<unsigned>(CreateUnitSound));
	Put32(image, 0x17C, static_cast<unsigned>(CreateInfantrySound));
	Put32(image, 0x180, static_cast<unsigned>(CreateAircraftSound));
	Put32(image, 0x184, static_cast<unsigned>(BaseUnderAttackSound));
	Put32(image, 0x188, static_cast<unsigned>(GUIMainButtonSound));
	Put32(image, 0x18C, static_cast<unsigned>(GUIBuildSound));
	Put32(image, 0x190, static_cast<unsigned>(GUITabSound));
	Put32(image, 0x194, static_cast<unsigned>(GUIOpenSound));
	Put32(image, 0x198, static_cast<unsigned>(GUICloseSound));
	Put32(image, 0x19C, static_cast<unsigned>(GUIMoveOutSound));
	Put32(image, 0x1A0, static_cast<unsigned>(GUIMoveInSound));
	Put32(image, 0x1A4, static_cast<unsigned>(GUIComboOpenSound));
	Put32(image, 0x1A8, static_cast<unsigned>(GUIComboCloseSound));
	Put32(image, 0x1AC, static_cast<unsigned>(GUICheckboxSound));
	Put32(image, 0x1B0, static_cast<unsigned>(ScoreAnimSound));
	Put32(image, 0x1B4, static_cast<unsigned>(IFVTransformSound));
	Put32(image, 0x1B8, static_cast<unsigned>(PsychicSensorDetectSound));
	Put32(image, 0x1BC, static_cast<unsigned>(BuildingGarrisonedSound));
	Put32(image, 0x1C0, static_cast<unsigned>(BuildingAbandonedSound));
	Put32(image, 0x1C4, static_cast<unsigned>(BuildingRepairedSound));
	Put32(image, 0x1C8, static_cast<unsigned>(CheerSound));
	Put32(image, 0x1CC, static_cast<unsigned>(PlaceBeaconSound));
	Put32(image, 0x1D0, static_cast<unsigned>(DefaultChronoSound));
	Put32(image, 0x1D4, static_cast<unsigned>(StartPlanningModeSound));
	Put32(image, 0x1D8, static_cast<unsigned>(AddPlanningModeCommandSound));
	Put32(image, 0x1DC, static_cast<unsigned>(ExecutePlanSound));
	Put32(image, 0x1E0, static_cast<unsigned>(EndPlanningModeSound));
	Put32(image, 0x1E4, static_cast<unsigned>(CrateMoneySound));
	Put32(image, 0x1E8, static_cast<unsigned>(CrateRevealSound));
	Put32(image, 0x1EC, static_cast<unsigned>(CrateFireSound));
	Put32(image, 0x1F0, static_cast<unsigned>(CrateArmourSound));
	Put32(image, 0x1F4, static_cast<unsigned>(CrateSpeedSound));
	Put32(image, 0x1F8, static_cast<unsigned>(CrateUnitSound));
	Put32(image, 0x1FC, static_cast<unsigned>(CratePromoteSound));
	Put32(image, 0x200, static_cast<unsigned>(ImpactWaterSound));
	Put32(image, 0x204, static_cast<unsigned>(ImpactLandSound));
	Put32(image, 0x208, static_cast<unsigned>(SinkingSound));
	Put32(image, 0x20C, static_cast<unsigned>(BombTickingSound));
	Put32(image, 0x210, static_cast<unsigned>(BombAttachSound));
	Put32(image, 0x214, static_cast<unsigned>(YuriMindControlSound));
	Put32(image, 0x218, static_cast<unsigned>(ChronoInSound));
	Put32(image, 0x21C, static_cast<unsigned>(ChronoOutSound));
	Put32(image, 0x220, static_cast<unsigned>(SpySatActivationSound));
	Put32(image, 0x224, static_cast<unsigned>(SpySatDeactivationSound));
	Put32(image, 0x228, static_cast<unsigned>(UpgradeVeteranSound));
	Put32(image, 0x22C, static_cast<unsigned>(UpgradeEliteSound));
	Put32(image, 0x230, static_cast<unsigned>(VoiceIFVRepair));
	Put32(image, 0x234, static_cast<unsigned>(SlavesFreeSound));
	Put32(image, 0x238, static_cast<unsigned>(SlaveMinerDeploySound));
	Put32(image, 0x23C, static_cast<unsigned>(SlaveMinerUndeploySound));
	Put32(image, 0x240, static_cast<unsigned>(BunkerWallsUpSound));
	Put32(image, 0x244, static_cast<unsigned>(BunkerWallsDownSound));
	Put32(image, 0x248, static_cast<unsigned>(RepairBridgeSound));
	Put32(image, 0x24C, static_cast<unsigned>(PsychicDominatorActivateSound));
	Put32(image, 0x250, static_cast<unsigned>(GeneticMutatorActivateSound));
	Put32(image, 0x254, static_cast<unsigned>(PsychicRevealActivateSound));
	Put32(image, 0x258, static_cast<unsigned>(MasterMindOverloadDeathSound));
	Put32(image, 0x25C, static_cast<unsigned>(AirstrikeAbortSound));
	Put32(image, 0x260, static_cast<unsigned>(AirstrikeAttackVoice));
	Put32(image, 0x264, static_cast<unsigned>(MindClearedSound));
	Put32(image, 0x268, static_cast<unsigned>(EnterGrinderSound));
	Put32(image, 0x26C, static_cast<unsigned>(LeaveGrinderSound));
	Put32(image, 0x270, static_cast<unsigned>(EnterBioReactorSound));
	Put32(image, 0x274, static_cast<unsigned>(LeaveBioReactorSound));
	Put32(image, 0x278, static_cast<unsigned>(ActivateSound));
	Put32(image, 0x27C, static_cast<unsigned>(DeactivateSound));
	Put32(image, 0x280, static_cast<unsigned>(SpyPlaneCamera));
	Put32(image, 0x284, static_cast<unsigned>(LetsDoTheTimeWarpOutAgain));
	Put32(image, 0x288, static_cast<unsigned>(LetsDoTheTimeWarpInAgain));
	Put32(image, 0x28C, static_cast<unsigned>(DiskLaserChargeUp));
	Put32(image, 0x290, static_cast<unsigned>(SpyPlaneCameraFrames));
	Put32(image, 0x294, IdOf(Dig));
	Put32(image, 0x298, IdOf(IonBlast));
	Put32(image, 0x29C, IdOf(IonBeam));
	// +0x2A0 DamageFireTypes: a list, written after the image
	// +0x2BC WeatherConClouds: a list, written after the image
	// +0x2D8 WeatherConBolts: a list, written after the image
	Put32(image, 0x2F4, IdOf(WeatherConBoltExplosion));
	Put32(image, 0x2F8, IdOf(DominatorWarhead));
	Put32(image, 0x2FC, IdOf(DominatorFirstAnim));
	Put32(image, 0x300, IdOf(DominatorSecondAnim));
	Put32(image, 0x304, static_cast<unsigned>(DominatorFireAtPercentage));
	Put32(image, 0x308, static_cast<unsigned>(DominatorCaptureRange));
	Put32(image, 0x30C, static_cast<unsigned>(DominatorDamage));
	Put32(image, 0x310, static_cast<unsigned>(MindControlAttackLineFrames));
	Put32(image, 0x314, static_cast<unsigned>(DrainMoneyFrameDelay));
	Put32(image, 0x318, static_cast<unsigned>(DrainMoneyAmount));
	Put32(image, 0x31C, IdOf(DrainAnimationType));
	Put32(image, 0x320, IdOf(ControlledAnimationType));
	Put32(image, 0x324, IdOf(PermaControlledAnimationType));
	Put32(image, 0x328, IdOf(ChronoBlast));
	Put32(image, 0x32C, IdOf(ChronoBlastDest));
	Put32(image, 0x330, IdOf(ChronoPlacement));
	Put32(image, 0x334, IdOf(ChronoBeam));
	Put32(image, 0x338, IdOf(WarpIn));
	Put32(image, 0x33C, IdOf(WarpOut));
	Put32(image, 0x340, IdOf(WarpAway));
	Put32(image, 0x344, IdOf(ChronoSparkle1));
	Put32(image, 0x348, IdOf(IronCurtainInvokeAnim));
	Put32(image, 0x34C, IdOf(ForceShieldInvokeAnim));
	Put32(image, 0x350, IdOf(WeaponNullifyAnim));
	Put32(image, 0x354, IdOf(AtmosphereEntry));
	// +0x358 PrerequisitePower: a list, written after the image
	// +0x374 PrerequisiteFactory: a list, written after the image
	// +0x390 PrerequisiteBarracks: a list, written after the image
	// +0x3AC PrerequisiteRadar: a list, written after the image
	// +0x3C8 PrerequisiteTech: a list, written after the image
	// +0x3E4 PrerequisiteProc: a list, written after the image
	Put32(image, 0x400, IdOf(PrerequisiteProcAlternate));
	Put32(image, 0x404, static_cast<unsigned>(GateUp));
	Put32(image, 0x408, static_cast<unsigned>(GateDown));
	Put32(image, 0x40C, static_cast<unsigned>(TurnRate));
	Put32(image, 0x410, static_cast<unsigned>(JumpjetSpeed));
	std::memcpy(image + 0x418, &JumpjetClimb, 8);
	Put32(image, 0x420, static_cast<unsigned>(JumpjetCruiseHeight));
	std::memcpy(image + 0x428, &JumpjetAcceleration, 8);
	std::memcpy(image + 0x430, &JumpjetWobblesPerSecond, 8);
	Put32(image, 0x438, static_cast<unsigned>(JumpjetWobbleDeviation));
	// +0x43C RadarEventSuppressionDistances: a list, written after the image
	// +0x458 RadarEventVisibilityDurations: a list, written after the image
	// +0x474 RadarEventDurations: a list, written after the image
	Put32(image, 0x490, static_cast<unsigned>(IonCannonDamage));
	Put32(image, 0x494, static_cast<unsigned>(RailgunDamageRadius));
	Put32(image, 0x498, IdOf(PrismType));
	Put32(image, 0x49C, static_cast<unsigned>(PrismSupportModifier));
	Put32(image, 0x4A0, static_cast<unsigned>(PrismSupportMax));
	Put32(image, 0x4A4, static_cast<unsigned>(PrismSupportDelay));
	Put32(image, 0x4A8, static_cast<unsigned>(PrismSupportDuration));
	Put32(image, 0x4AC, static_cast<unsigned>(PrismSupportHeight));
	PackRocket(image, 0x4B0, V3Rocket);
	PackRocket(image, 0x4E4, DMisl);
	PackRocket(image, 0x518, CMisl);
	Put32(image, 0x54C, static_cast<unsigned>(ParadropRadius));
	std::memcpy(image + 0x550, &ZoomInFactor, 8);
	std::memcpy(image + 0x558, &ConditionRedSparkingProbability, 8);
	std::memcpy(image + 0x560, &ConditionYellowSparkingProbability, 8);
	Put32(image, 0x568, static_cast<unsigned>(TiberiumExplosionDamage));
	Put32(image, 0x56C, static_cast<unsigned>(TiberiumStrength));
	std::memcpy(image + 0x570, &MinLowPowerProductionSpeed, 4);
	std::memcpy(image + 0x574, &MaxLowPowerProductionSpeed, 4);
	std::memcpy(image + 0x578, &LowPowerPenaltyModifier, 4);
	std::memcpy(image + 0x57C, &MultipleFactory, 4);
	Put32(image, 0x580, static_cast<unsigned>(MaximumCheerRate));
	std::memcpy(image + 0x588, &TreeFlammability, 8);
	std::memcpy(image + 0x590, &MissileSpeedVar, 8);
	std::memcpy(image + 0x598, &MissileROTVar, 8);
	Put32(image, 0x5A0, static_cast<unsigned>(MissileSafetyAltitude));
	Put32(image, 0x5A4, IdOf(DropPodWeapon));
	Put32(image, 0x5A8, static_cast<unsigned>(DropPodHeight));
	Put32(image, 0x5AC, static_cast<unsigned>(DropPodSpeed));
	std::memcpy(image + 0x5B0, &DropPodAngle, 8);
	std::memcpy(image + 0x5B8, &ScrollMultiplier, 8);
	std::memcpy(image + 0x5C0, &CrewEscape, 8);
	Put32(image, 0x5C8, static_cast<unsigned>(ShakeScreen));
	Put32(image, 0x5CC, static_cast<unsigned>(HoverHeight));
	std::memcpy(image + 0x5D0, &HoverBob, 8);
	std::memcpy(image + 0x5D8, &HoverBoost, 8);
	std::memcpy(image + 0x5E0, &HoverAcceleration, 8);
	std::memcpy(image + 0x5E8, &HoverBrake, 8);
	std::memcpy(image + 0x5F0, &HoverDampen, 8);
	std::memcpy(image + 0x5F8, &PlacementDelay, 8);
	// +0x600 ExplosiveVoxelDebris: a list, written after the image
	Put32(image, 0x61C, IdOf(TireVoxelDebris));
	Put32(image, 0x620, IdOf(ScrapVoxelDebris));
	Put32(image, 0x624, static_cast<unsigned>(BridgeVoxelMax));
	Put32(image, 0x628, static_cast<unsigned>(CloakingStages));
	Put32(image, 0x62C, static_cast<unsigned>(RevealTriggerRadius));
	std::memcpy(image + 0x630, &ShipSinkingWeight, 8);
	std::memcpy(image + 0x638, &IceCrackingWeight, 8);
	std::memcpy(image + 0x640, &IceBreakingWeight, 8);
	// +0x648 IceCrackSounds: a list, written after the image
	image[0x664] = static_cast<unsigned char>(CliffBackImpassability);
	std::memcpy(image + 0x668, &VeteranRatio, 8);
	std::memcpy(image + 0x670, &VeteranCombat, 8);
	std::memcpy(image + 0x678, &VeteranSpeed, 8);
	std::memcpy(image + 0x680, &VeteranSight, 8);
	std::memcpy(image + 0x688, &VeteranArmor, 8);
	std::memcpy(image + 0x690, &VeteranROF, 8);
	std::memcpy(image + 0x698, &VeteranCap, 8);
	Put32(image, 0x6A0, static_cast<unsigned>(CloakSound));
	Put32(image, 0x6A4, static_cast<unsigned>(SellSound));
	Put32(image, 0x6A8, static_cast<unsigned>(GameClosed));
	Put32(image, 0x6AC, static_cast<unsigned>(IncomingMessage));
	Put32(image, 0x6B0, static_cast<unsigned>(SystemError));
	Put32(image, 0x6B4, static_cast<unsigned>(OptionsChanged));
	Put32(image, 0x6B8, static_cast<unsigned>(GameForming));
	Put32(image, 0x6BC, static_cast<unsigned>(PlayerLeft));
	Put32(image, 0x6C0, static_cast<unsigned>(PlayerJoined));
	Put32(image, 0x6C4, static_cast<unsigned>(MessageCharTyped));
	Put32(image, 0x6C8, static_cast<unsigned>(Construction));
	// +0x6CC CreditTicks: a list, written after the image
	Put32(image, 0x6E8, static_cast<unsigned>(BuildingDieSound));
	Put32(image, 0x6EC, static_cast<unsigned>(BuildingSlam));
	Put32(image, 0x6F0, static_cast<unsigned>(RadarOn));
	Put32(image, 0x6F4, static_cast<unsigned>(RadarOff));
	Put32(image, 0x6F8, static_cast<unsigned>(MovieOn));
	Put32(image, 0x6FC, static_cast<unsigned>(MovieOff));
	Put32(image, 0x700, static_cast<unsigned>(ScoldSound));
	Put32(image, 0x704, static_cast<unsigned>(TeslaCharge));
	Put32(image, 0x708, static_cast<unsigned>(TeslaZap));
	Put32(image, 0x70C, static_cast<unsigned>(GenericClick));
	Put32(image, 0x710, static_cast<unsigned>(GenericBeep));
	Put32(image, 0x714, static_cast<unsigned>(BuildingDamageSound));
	Put32(image, 0x718, static_cast<unsigned>(HealCrateSound));
	Put32(image, 0x71C, static_cast<unsigned>(ChuteSound));
	Put32(image, 0x720, static_cast<unsigned>(StopSound));
	Put32(image, 0x724, static_cast<unsigned>(GuardSound));
	Put32(image, 0x728, static_cast<unsigned>(ScatterSound));
	Put32(image, 0x72C, static_cast<unsigned>(DeploySound));
	Put32(image, 0x730, static_cast<unsigned>(StormSound));
	// +0x734 LightningSounds: a list, written after the image
	Put32(image, 0x750, static_cast<unsigned>(ShellButtonSlideSound));
	std::memcpy(image + 0x758, &WallBuildSpeedCoefficient, 8);
	std::memcpy(image + 0x760, &ChargeToDrainRatio, 8);
	std::memcpy(image + 0x768, &TrackedUphill, 8);
	std::memcpy(image + 0x770, &TrackedDownhill, 8);
	std::memcpy(image + 0x778, &WheeledUphill, 8);
	std::memcpy(image + 0x780, &WheeledDownhill, 8);
	Put32(image, 0x788, static_cast<unsigned>(SpotlightMovementRadius));
	Put32(image, 0x78C, static_cast<unsigned>(SpotlightLocationRadius));
	std::memcpy(image + 0x790, &SpotlightSpeed, 8);
	std::memcpy(image + 0x798, &SpotlightAcceleration, 8);
	std::memcpy(image + 0x7A0, &SpotlightAngle, 8);
	Put32(image, 0x7A8, static_cast<unsigned>(SpotlightRadius));
	Put32(image, 0x7AC, static_cast<unsigned>(WindDirection));
	Put32(image, 0x7B0, static_cast<unsigned>(CameraRange));
	Put32(image, 0x7B4, static_cast<unsigned>(FlightLevel));
	Put32(image, 0x7B8, static_cast<unsigned>(ParachuteMaxFallRate));
	Put32(image, 0x7BC, static_cast<unsigned>(NoParachuteMaxFallRate));
	Put32(image, 0x7C0, static_cast<unsigned>(BuildingDrop));
	// +0x7C4 Scorches: a list, written after the image
	// +0x7E0 Scorches1: a list, written after the image
	// +0x7FC Scorches2: a list, written after the image
	// +0x818 Scorches3: a list, written after the image
	// +0x834 Scorches4: a list, written after the image
	// +0x850 RepairBay: a list, written after the image
	Put32(image, 0x86C, IdOf(GDIGateOne));
	Put32(image, 0x870, IdOf(GDIGateTwo));
	Put32(image, 0x874, IdOf(NodGateOne));
	Put32(image, 0x878, IdOf(NodGateTwo));
	Put32(image, 0x87C, IdOf(WallTower));
	// +0x880 Shipyard: a list, written after the image
	Put32(image, 0x89C, IdOf(GDIPowerPlant));
	Put32(image, 0x8A0, IdOf(NodRegularPower));
	Put32(image, 0x8A4, IdOf(NodAdvancedPower));
	Put32(image, 0x8A8, IdOf(ThirdPowerPlant));
	// +0x8AC BuildConst: a list, written after the image
	// +0x8C8 BuildPower: a list, written after the image
	// +0x8E4 BuildRefinery: a list, written after the image
	// +0x900 BuildBarracks: a list, written after the image
	// +0x91C BuildTech: a list, written after the image
	// +0x938 BuildWeapons: a list, written after the image
	// +0x954 AlliedBaseDefenses: a list, written after the image
	// +0x970 SovietBaseDefenses: a list, written after the image
	// +0x98C ThirdBaseDefenses: a list, written after the image
	// +0x9A8 AIForcePredictionFudge: a list, written after the image
	// +0x9C4 BuildDefense: a list, written after the image
	// +0x9E0 BuildPDefense: a list, written after the image
	// +0x9FC BuildAA: a list, written after the image
	// +0xA18 BuildHelipad: a list, written after the image
	// +0xA34 BuildRadar: a list, written after the image
	// +0xA50 ConcreteWalls: a list, written after the image
	// +0xA6C NSGates: a list, written after the image
	// +0xA88 EWGates: a list, written after the image
	// +0xAA4 BuildNavalYard: a list, written after the image
	// +0xAC0 BuildDummy: a list, written after the image
	// +0xADC NeutralTechBuildings: a list, written after the image
	std::memcpy(image + 0xAF8, &GDIWallDefense, 8);
	std::memcpy(image + 0xB00, &GDIWallDefenseCoefficient, 8);
	std::memcpy(image + 0xB08, &NodBaseDefenseCoefficient, 8);
	std::memcpy(image + 0xB10, &GDIBaseDefenseCoefficient, 8);
	Put32(image, 0xB18, static_cast<unsigned>(ComputerBaseDefenseResponse));
	Put32(image, 0xB1C, static_cast<unsigned>(MaximumBaseDefenseValue));
	// +0xB20 BaseUnit: a list, written after the image
	// +0xB3C HarvesterUnit: a list, written after the image
	// +0xB58 PadAircraft: a list, written after the image
	// +0xB74 OnFire: a list, written after the image
	// +0xB90 TreeFire: a list, written after the image
	Put32(image, 0xBAC, IdOf(Smoke));
	Put32(image, 0xBB0, IdOf(Smoke_));
	Put32(image, 0xBB4, IdOf(MoveFlash));
	Put32(image, 0xBB8, IdOf(BombParachute));
	Put32(image, 0xBBC, IdOf(Parachute));
	// +0xBC0 SplashList: a list, written after the image
	Put32(image, 0xBDC, IdOf(SmallFire));
	Put32(image, 0xBE0, IdOf(LargeFire));
	Put32(image, 0xBE4, IdOf(Paratrooper));
	Put32(image, 0xBE8, static_cast<unsigned>(EliteFlashTimer));
	Put32(image, 0xBEC, static_cast<unsigned>(ChronoDelay));
	Put32(image, 0xBF0, static_cast<unsigned>(ChronoReinfDelay));
	Put32(image, 0xBF4, static_cast<unsigned>(ChronoDistanceFactor));
	image[0xBF8] = ChronoTrigger ? 1 : 0;
	Put32(image, 0xBFC, static_cast<unsigned>(ChronoMinimumDelay));
	Put32(image, 0xC00, static_cast<unsigned>(ChronoRangeMinimum));
	// +0xC04 AmerParaDropInf: a list, written after the image
	// +0xC20 AmerParaDropNum: a list, written after the image
	// +0xC3C AllyParaDropInf: a list, written after the image
	// +0xC58 AllyParaDropNum: a list, written after the image
	// +0xC74 SovParaDropInf: a list, written after the image
	// +0xC90 SovParaDropNum: a list, written after the image
	// +0xCAC YuriParaDropInf: a list, written after the image
	// +0xCC8 YuriParaDropNum: a list, written after the image
	// +0xCE4 AnimToInfantry: a list, written after the image
	// +0xD00 SecretInfantry: a list, written after the image
	// +0xD1C SecretUnits: a list, written after the image
	// +0xD38 SecretBuildings: a list, written after the image
	Put32(image, 0xD54, static_cast<unsigned>(SecretSum));
	Put32(image, 0xD58, IdOf(AlliedDisguise));
	Put32(image, 0xD5C, IdOf(SovietDisguise));
	Put32(image, 0xD60, IdOf(ThirdDisguise));
	Put32(image, 0xD64, static_cast<unsigned>(SpyPowerBlackout));
	std::memcpy(image + 0xD68, &SpyMoneyStealPercent, 4);
	image[0xD6C] = AttackCursorOnDisguise ? 1 : 0;
	std::memcpy(image + 0xD70, &AIMinorSuperReadyPercent, 4);
	Put32(image, 0xD74, static_cast<unsigned>(AISafeDistance));
	Put32(image, 0xD78, static_cast<unsigned>(HarvesterTooFarDistance));
	Put32(image, 0xD7C, static_cast<unsigned>(ChronoHarvTooFarDistance));
	// +0xD80 AlliedBaseDefenseCounts: a list, written after the image
	// +0xD9C SovietBaseDefenseCounts: a list, written after the image
	// +0xDB8 ThirdBaseDefenseCounts: a list, written after the image
	// +0xDD4 AIPickWallDefensePercent: a list, written after the image
	Put32(image, 0xDF0, static_cast<unsigned>(AIRestrictReplaceTime));
	Put32(image, 0xDF4, static_cast<unsigned>(ThreatPerOccupant));
	Put32(image, 0xDF8, static_cast<unsigned>(ApproachTargetResetMultiplier));
	Put32(image, 0xDFC, static_cast<unsigned>(CampaignMoneyDeltaEasy));
	Put32(image, 0xE00, static_cast<unsigned>(CampaignMoneyDeltaHard));
	Put32(image, 0xE04, static_cast<unsigned>(GuardAreaTargetingDelay));
	Put32(image, 0xE08, static_cast<unsigned>(NormalTargetingDelay));
	Put32(image, 0xE0C, static_cast<unsigned>(AINavalYardAdjacency));
	// +0xE10 DisabledDisguiseDetectionPercent: a list, written after the image
	// +0xE2C AIAutoDeployFrameDelay: a list, written after the image
	Put32(image, 0xE48, static_cast<unsigned>(MaximumBuildingPlacementFailures));
	// +0xE4C AICaptureNormal: a list, written after the image
	// +0xE68 AICaptureWounded: a list, written after the image
	// +0xE84 AICaptureLowPower: a list, written after the image
	// +0xEA0 AICaptureLowMoney: a list, written after the image
	Put32(image, 0xEBC, static_cast<unsigned>(AICaptureLowMoneyMark));
	std::memcpy(image + 0xEC0, &AICaptureWoundedMark, 4);
	// +0xEC4 AISuperDefenseProbability: a list, written after the image
	Put32(image, 0xEE0, static_cast<unsigned>(AISuperDefenseFrames));
	Put32(image, 0xEE4, static_cast<unsigned>(AISuperDefenseDistance));
	// +0xEE8 OverloadCount: a list, written after the image
	// +0xF04 OverloadDamage: a list, written after the image
	// +0xF20 OverloadFrames: a list, written after the image
	std::memcpy(image + 0xF3C, &PurifierBonus, 4);
	std::memcpy(image + 0xF40, &OccupyDamageMultiplier, 4);
	std::memcpy(image + 0xF44, &OccupyROFMultiplier, 4);
	Put32(image, 0xF48, static_cast<unsigned>(OccupyWeaponRange));
	std::memcpy(image + 0xF4C, &BunkerDamageMultiplier, 4);
	std::memcpy(image + 0xF50, &BunkerROFMultiplier, 4);
	Put32(image, 0xF54, static_cast<unsigned>(BunkerWeaponRangeBonus));
	std::memcpy(image + 0xF58, &OpenToppedDamageMultiplier, 4);
	Put32(image, 0xF5C, static_cast<unsigned>(OpenToppedRangeBonus));
	Put32(image, 0xF60, static_cast<unsigned>(OpenToppedWarpDistance));
	std::memcpy(image + 0xF64, &FallingDamageMultiplier, 4);
	image[0xF68] = CurrentStrengthDamage ? 1 : 0;
	Put32(image, 0xF6C, IdOf(Technician));
	Put32(image, 0xF70, IdOf(Engineer));
	Put32(image, 0xF74, IdOf(Pilot));
	Put32(image, 0xF78, IdOf(AlliedCrew));
	Put32(image, 0xF7C, IdOf(SovietCrew));
	Put32(image, 0xF80, IdOf(ThirdCrew));
	Put32(image, 0xF84, IdOf(FlameDamage));
	Put32(image, 0xF88, IdOf(FlameDamage2));
	Put32(image, 0xF8C, IdOf(NukeWarhead));
	Put32(image, 0xF90, IdOf(NukeProjectile));
	Put32(image, 0xF94, IdOf(NukeDown));
	Put32(image, 0xF98, IdOf(MutateWarhead));
	Put32(image, 0xF9C, IdOf(MutateExplosionWarhead));
	Put32(image, 0xFA0, IdOf(EMPulseWarhead));
	Put32(image, 0xFA4, IdOf(EMPulseProjectile));
	Put32(image, 0xFA8, IdOf(C4Warhead));
	Put32(image, 0xFAC, IdOf(CrushWarhead));
	Put32(image, 0xFB0, IdOf(V3Warhead));
	Put32(image, 0xFB4, IdOf(DMislWarhead));
	Put32(image, 0xFB8, IdOf(V3EliteWarhead));
	Put32(image, 0xFBC, IdOf(DMislEliteWarhead));
	Put32(image, 0xFC0, IdOf(CMislWarhead));
	Put32(image, 0xFC4, IdOf(CMislEliteWarhead));
	Put32(image, 0xFC8, IdOf(IvanWarhead));
	Put32(image, 0xFCC, static_cast<unsigned>(IvanDamage));
	Put32(image, 0xFD0, static_cast<unsigned>(IvanTimedDelay));
	image[0xFD4] = CanDetonateTimeBomb ? 1 : 0;
	image[0xFD5] = CanDetonateDeathBomb ? 1 : 0;
	Put32(image, 0xFD8, static_cast<unsigned>(IvanIconFlickerRate));
	Put32(image, 0xFDC, IdOf(DeathWeapon));
	Put32(image, 0xFE0, IdOf(BOMBCURS_SHP));
	Put32(image, 0xFE4, IdOf(CHRONOSK_SHP));
	Put32(image, 0xFE8, static_cast<unsigned>(IronCurtainDuration));
	Put32(image, 0xFEC, static_cast<unsigned>(PsychicRevealRadius));
	Put32(image, 0xFF0, IdOf(IonCannonWarhead));
	Put32(image, 0xFF4, IdOf(VeinholeTypeClass));
	// +0xFF8 DefaultMirageDisguises: a list, written after the image
	Put32(image, 0x1014, static_cast<unsigned>(InfantryBlinkDisguiseTime));
	Put32(image, 0x1018, IdOf(DefaultLargeGreySmokeSystem));
	Put32(image, 0x101C, IdOf(DefaultSmallGreySmokeSystem));
	Put32(image, 0x1020, IdOf(DefaultSparkSystem));
	Put32(image, 0x1024, IdOf(DefaultLargeRedSmokeSystem));
	Put32(image, 0x1028, IdOf(DefaultSmallRedSmokeSystem));
	Put32(image, 0x102C, IdOf(DefaultDebrisSmokeSystem));
	Put32(image, 0x1030, IdOf(DefaultFireStreamSystem));
	Put32(image, 0x1034, IdOf(DefaultTestParticleSystem));
	Put32(image, 0x1038, IdOf(DefaultRepairParticleSystem));
	std::memcpy(image + 0x1040, &MyEffectivenessCoefficientDefault, 8);
	std::memcpy(image + 0x1048, &TargetEffectivenessCoefficientDefault, 8);
	std::memcpy(image + 0x1050, &TargetSpecialThreatCoefficientDefault, 8);
	std::memcpy(image + 0x1058, &TargetStrengthCoefficientDefault, 8);
	std::memcpy(image + 0x1060, &TargetDistanceCoefficientDefault, 8);
	std::memcpy(image + 0x1068, &DumbMyEffectivenessCoefficient, 8);
	std::memcpy(image + 0x1070, &DumbTargetEffectivenessCoefficient, 8);
	std::memcpy(image + 0x1078, &DumbTargetSpecialThreatCoefficient, 8);
	std::memcpy(image + 0x1080, &DumbTargetStrengthCoefficient, 8);
	std::memcpy(image + 0x1088, &DumbTargetDistanceCoefficient, 8);
	std::memcpy(image + 0x1090, &EnemyHouseThreatBonus, 8);
	std::memcpy(image + 0x1098, &TurboBoost, 8);
	std::memcpy(image + 0x10A0, &AttackInterval, 8);
	std::memcpy(image + 0x10A8, &AttackDelay, 8);
	std::memcpy(image + 0x10B0, &PowerEmergency, 8);
	std::memcpy(image + 0x10B8, &AirstripRatio, 8);
	Put32(image, 0x10C0, static_cast<unsigned>(AirstripLimit));
	std::memcpy(image + 0x10C8, &HelipadRatio, 8);
	Put32(image, 0x10D0, static_cast<unsigned>(HelipadLimit));
	std::memcpy(image + 0x10D8, &TeslaRatio, 8);
	Put32(image, 0x10E0, static_cast<unsigned>(TeslaLimit));
	std::memcpy(image + 0x10E8, &AARatio, 8);
	Put32(image, 0x10F0, static_cast<unsigned>(AALimit));
	std::memcpy(image + 0x10F8, &DefenseRatio, 8);
	Put32(image, 0x1100, static_cast<unsigned>(DefenseLimit));
	std::memcpy(image + 0x1108, &WarRatio, 8);
	Put32(image, 0x1110, static_cast<unsigned>(WarLimit));
	std::memcpy(image + 0x1118, &BarracksRatio, 8);
	Put32(image, 0x1120, static_cast<unsigned>(BarracksLimit));
	Put32(image, 0x1124, static_cast<unsigned>(RefineryLimit));
	std::memcpy(image + 0x1128, &RefineryRatio, 8);
	Put32(image, 0x1130, static_cast<unsigned>(BaseSizeAdd));
	Put32(image, 0x1134, static_cast<unsigned>(PowerSurplus));
	Put32(image, 0x1138, static_cast<unsigned>(InfantryReserve));
	Put32(image, 0x113C, static_cast<unsigned>(InfantryBaseMult));
	Put32(image, 0x1140, static_cast<unsigned>(SoloCrateMoney));
	Put32(image, 0x1144, static_cast<unsigned>(TreeStrength));
	Put32(image, 0x1148, IdOf(UnitCrateType));
	std::memcpy(image + 0x1150, &PatrolScan, 8);
	// +0x1158 TeamDelays: a list, written after the image
	// +0x1174 AIHateDelays: a list, written after the image
	Put32(image, 0x1190, static_cast<unsigned>(DissolveUnfilledTeamDelay));
	// +0x1194 AIIonCannonConYardValue: a list, written after the image
	// +0x11B0 AIIonCannonWarFactoryValue: a list, written after the image
	// +0x11CC AIIonCannonPowerValue: a list, written after the image
	// +0x11E8 AIIonCannonTechCenterValue: a list, written after the image
	// +0x1204 AIIonCannonEngineerValue: a list, written after the image
	// +0x1220 AIIonCannonThiefValue: a list, written after the image
	// +0x123C AIIonCannonHarvesterValue: a list, written after the image
	// +0x1258 AIIonCannonMCVValue: a list, written after the image
	// +0x1274 AIIonCannonAPCValue: a list, written after the image
	// +0x1290 AIIonCannonBaseDefenseValue: a list, written after the image
	// +0x12AC AIIonCannonPlugValue: a list, written after the image
	// +0x12C8 AIIonCannonHelipadValue: a list, written after the image
	// +0x12E4 AIIonCannonTempleValue: a list, written after the image
	Put32(image, 0x1300, static_cast<unsigned>(AIAlternateProductionCreditCutoff));
	// +0x1304 MultiplayerAICM: a list, written after the image
	// +0x1320 AIVirtualPurifiers: a list, written after the image
	// +0x133C AISlaveMinerNumber: a list, written after the image
	// +0x1358 HarvestersPerRefinery: a list, written after the image
	// +0x1374 AIExtraRefineries: a list, written after the image
	// +0x1390 MinimumAIDefensiveTeams: a list, written after the image
	// +0x13AC MaximumAIDefensiveTeams: a list, written after the image
	// +0x13C8 TotalAITeamCap: a list, written after the image
	std::memcpy(image + 0x13E8, &AIUseTurbineUpgradeProbability, 8);
	// +0x13F0 FillEarliestTeamProbability: a list, written after the image
	std::memcpy(image + 0x1410, &CloakDelay, 8);
	std::memcpy(image + 0x1418, &GameSpeedBias, 8);
	std::memcpy(image + 0x1420, &BaseBias, 8);
	std::memcpy(image + 0x1428, &ExpSpread, 8);
	Put32(image, 0x1430, static_cast<unsigned>(FireSupress));
	Put32(image, 0x1434, static_cast<unsigned>(MaxIQLevels));
	Put32(image, 0x1438, static_cast<unsigned>(IQSuperWeapons));
	Put32(image, 0x143C, static_cast<unsigned>(IQProduction));
	Put32(image, 0x1440, static_cast<unsigned>(IQGuardArea));
	Put32(image, 0x1444, static_cast<unsigned>(IQRepairSell));
	Put32(image, 0x1448, static_cast<unsigned>(AutoCrush));
	Put32(image, 0x144C, static_cast<unsigned>(IQScatter));
	Put32(image, 0x1450, static_cast<unsigned>(IQContentScan));
	Put32(image, 0x1454, static_cast<unsigned>(IQAircraft));
	Put32(image, 0x1458, static_cast<unsigned>(IQHarvester));
	Put32(image, 0x145C, static_cast<unsigned>(IQSellBack));
	Put32(image, 0x1460, static_cast<unsigned>(AIBaseSpacing));
	Put32(image, 0x1464, static_cast<unsigned>(SilverCrate));
	Put32(image, 0x1468, static_cast<unsigned>(WoodCrate));
	Put32(image, 0x146C, static_cast<unsigned>(WaterCrate));
	Put32(image, 0x1470, static_cast<unsigned>(CrateMinimum));
	Put32(image, 0x1474, static_cast<unsigned>(CrateMaximum));
	Put32(image, 0x1478, static_cast<unsigned>(LandingSearchRange));
	Put32(image, 0x147C, IdOf(DropZoneAnim));
	Put32(image, 0x1480, static_cast<unsigned>(MinMoney));
	Put32(image, 0x1484, static_cast<unsigned>(Money));
	Put32(image, 0x1488, static_cast<unsigned>(MaxMoney));
	Put32(image, 0x148C, static_cast<unsigned>(MoneyIncrement));
	Put32(image, 0x1490, static_cast<unsigned>(MinUnitCount));
	Put32(image, 0x1494, static_cast<unsigned>(UnitCount));
	Put32(image, 0x1498, static_cast<unsigned>(MaxUnitCount));
	Put32(image, 0x149C, static_cast<unsigned>(TechLevel));
	Put32(image, 0x14A0, static_cast<unsigned>(GameSpeed));
	Put32(image, 0x14A4, static_cast<unsigned>(AIDifficulty));
	Put32(image, 0x14A8, static_cast<unsigned>(AIPlayers));
	image[0x14AC] = BridgeDestruction ? 1 : 0;
	image[0x14AD] = ShadowGrow ? 1 : 0;
	image[0x14AE] = Shroud ? 1 : 0;
	image[0x14AF] = Bases ? 1 : 0;
	image[0x14B0] = TiberiumGrows ? 1 : 0;
	image[0x14B1] = Crates ? 1 : 0;
	image[0x14B2] = CaptureTheFlag ? 1 : 0;
	image[0x14B3] = HarvesterTruce ? 1 : 0;
	image[0x14B4] = MultiEngineer ? 1 : 0;
	image[0x14B5] = AlliesAllowed ? 1 : 0;
	image[0x14B6] = ShortGame ? 1 : 0;
	image[0x14B7] = FogOfWar ? 1 : 0;
	image[0x14B8] = MCVRedeploys ? 1 : 0;
	image[0x14B9] = SuperWeaponsAllowed ? 1 : 0;
	image[0x14BA] = BuildOffAlly ? 1 : 0;
	image[0x14BB] = AllyChangeAllowed ? 1 : 0;
	Put32(image, 0x14BC, static_cast<unsigned>(DropZoneRadius));
	std::memcpy(image + 0x14C0, &MessageDelay, 8);
	std::memcpy(image + 0x14C8, &SavourDelay, 8);
	Put32(image, 0x14D0, static_cast<unsigned>(Players));
	std::memcpy(image + 0x14D8, &BaseDefenseDelay, 8);
	Put32(image, 0x14E0, static_cast<unsigned>(SuspendPriority));
	std::memcpy(image + 0x14E8, &SuspendDelay, 8);
	std::memcpy(image + 0x14F0, &SurvivorRate, 8);
	Put32(image, 0x14F8, static_cast<unsigned>(AlliedSurvivorDivisor));
	Put32(image, 0x14FC, static_cast<unsigned>(SovietSurvivorDivisor));
	Put32(image, 0x1500, static_cast<unsigned>(ThirdSurvivorDivisor));
	std::memcpy(image + 0x1508, &ReloadRate, 8);
	std::memcpy(image + 0x1510, &AutocreateTime, 8);
	std::memcpy(image + 0x1518, &BuildupTime, 8);
	Put32(image, 0x1520, static_cast<unsigned>(HarvesterLoadRate));
	std::memcpy(image + 0x1528, &HarvesterDumpRate, 8);
	Put32(image, 0x1530, static_cast<unsigned>(AtomDamage));
	for (int i = 0; i < 3; ++i) {
		PackDifficulty(image, 0x1538 + 0x50 * i, Difficulties[i]);
	}
	std::memcpy(image + 0x1638, &GrowthRate, 8);
	std::memcpy(image + 0x1640, &ShroudRate, 8);
	std::memcpy(image + 0x1648, &FogRate, 8);
	std::memcpy(image + 0x1650, &IceGrowthRate, 8);
	std::memcpy(image + 0x1658, &VeinGrowthRate, 8);
	Put32(image, 0x1660, static_cast<unsigned>(IceSolidifyFrameTime));
	std::memcpy(image + 0x1668, &AmbientChangeRate, 8);
	std::memcpy(image + 0x1670, &AmbientChangeStep, 8);
	std::memcpy(image + 0x1678, &CrateRegen, 8);
	std::memcpy(image + 0x1680, &TimerWarning, 8);
	Put32(image, 0x1688, static_cast<unsigned>(TiberiumTransmogrify));
	std::memcpy(image + 0x1690, &unknown_double_1690, 8);
	std::memcpy(image + 0x1698, &unknown_double_1698, 8);
	std::memcpy(image + 0x16A0, &unknown_double_16A0, 8);
	std::memcpy(image + 0x16A8, &SpeakDelay, 8);
	std::memcpy(image + 0x16B0, &DamageDelay, 8);
	Put32(image, 0x16B8, static_cast<unsigned>(Gravity));
	Put32(image, 0x16BC, static_cast<unsigned>(LeptonsPerSightIncrease));
	Put32(image, 0x16C0, static_cast<unsigned>(Incoming));
	Put32(image, 0x16C4, static_cast<unsigned>(MinDamage));
	Put32(image, 0x16C8, static_cast<unsigned>(MaxDamage));
	Put32(image, 0x16CC, static_cast<unsigned>(RepairStep));
	std::memcpy(image + 0x16D0, &RepairPercent, 8);
	Put32(image, 0x16D8, static_cast<unsigned>(IRepairStep));
	std::memcpy(image + 0x16E0, &RepairRate, 8);
	std::memcpy(image + 0x16E8, &URepairRate, 8);
	std::memcpy(image + 0x16F0, &IRepairRate, 8);
	std::memcpy(image + 0x16F8, &unknown_double_16F8, 8);
	std::memcpy(image + 0x1700, &ConditionYellow, 8);
	std::memcpy(image + 0x1708, &ConditionRed, 8);
	std::memcpy(image + 0x1710, &IdleActionFrequency, 8);
	Put32(image, 0x1718, static_cast<unsigned>(CloseEnough));
	Put32(image, 0x171C, static_cast<unsigned>(Stray));
	Put32(image, 0x1720, static_cast<unsigned>(RelaxedStray));
	Put32(image, 0x1724, static_cast<unsigned>(GuardModeStray));
	Put32(image, 0x1728, static_cast<unsigned>(Crush));
	Put32(image, 0x172C, static_cast<unsigned>(CrateRadius));
	Put32(image, 0x1730, static_cast<unsigned>(HomingScatter));
	Put32(image, 0x1734, static_cast<unsigned>(BallisticScatter));
	std::memcpy(image + 0x1738, &RefundPercent, 8);
	Put32(image, 0x1740, static_cast<unsigned>(BridgeStrength));
	std::memcpy(image + 0x1748, &BuildSpeed, 8);
	std::memcpy(image + 0x1750, &C4Delay, 8);
	Put32(image, 0x1758, static_cast<unsigned>(CreditReserve));
	std::memcpy(image + 0x1760, &PathDelay, 8);
	Put32(image, 0x1768, static_cast<unsigned>(BlockagePathDelay));
	std::memcpy(image + 0x1770, &MovieTime, 8);
	Put32(image, 0x1778, static_cast<unsigned>(TiberiumShortScan));
	Put32(image, 0x177C, static_cast<unsigned>(TiberiumLongScan));
	Put32(image, 0x1780, static_cast<unsigned>(SlaveMinerShortScan));
	Put32(image, 0x1784, static_cast<unsigned>(SlaveMinerSlaveScan));
	Put32(image, 0x1788, static_cast<unsigned>(SlaveMinerLongScan));
	Put32(image, 0x178C, static_cast<unsigned>(SlaveMinerScanCorrection));
	Put32(image, 0x1790, static_cast<unsigned>(SlaveMinerKickFrameDelay));
	Put32(image, 0x1794, static_cast<unsigned>(LightningDeferment));
	Put32(image, 0x1798, static_cast<unsigned>(LightningDamage));
	Put32(image, 0x179C, static_cast<unsigned>(LightningStormDuration));
	Put32(image, 0x17A0, static_cast<unsigned>(LightningHitDelay));
	Put32(image, 0x17A4, static_cast<unsigned>(LightningScatterDelay));
	Put32(image, 0x17A8, static_cast<unsigned>(LightningCellSpread));
	Put32(image, 0x17AC, static_cast<unsigned>(LightningSeparation));
	image[0x17B0] = LightningPrintText ? 1 : 0;
	Put32(image, 0x17B4, IdOf(LightningWarhead));
	Put32(image, 0x17B8, static_cast<unsigned>(ForceShieldRadius));
	Put32(image, 0x17BC, static_cast<unsigned>(ForceShieldDuration));
	Put32(image, 0x17C0, static_cast<unsigned>(ForceShieldBlackoutDuration));
	Put32(image, 0x17C4, static_cast<unsigned>(ForceShieldPlayFadeSoundTime));
	image[0x17C8] = MutateExplosion ? 1 : 0;
	Put32(image, 0x17CC, static_cast<unsigned>(CollapseChance));
	Put32(image, 0x17D0, static_cast<unsigned>(WeedCapacity));
	Put32(image, 0x17D4, static_cast<unsigned>(ExtraUnitLight));
	Put32(image, 0x17D8, static_cast<unsigned>(ExtraInfantryLight));
	Put32(image, 0x17DC, static_cast<unsigned>(ExtraAircraftLight));
	image[0x17E0] = Paranoid ? 1 : 0;
	image[0x17E1] = CurleyShuffle ? 1 : 0;
	image[0x17E2] = BlendedFog ? 1 : 0;
	image[0x17E3] = CompEasyBonus ? 1 : 0;
	image[0x17E4] = FineDiffControl ? 1 : 0;
	image[0x17E5] = TiberiumExplosive ? 1 : 0;
	image[0x17E6] = EnemyHealth ? 1 : 0;
	image[0x17E7] = AllyReveal ? 1 : 0;
	image[0x17E8] = SeparateAircraft ? 1 : 0;
	image[0x17E9] = TreeTargeting ? 1 : 0;
	image[0x17EA] = NamedCivilians ? 1 : 0;
	image[0x17EB] = PlayerAutoCrush ? 1 : 0;
	image[0x17EC] = PlayerReturnFire ? 1 : 0;
	image[0x17ED] = PlayerScatter ? 1 : 0;
	image[0x17EE] = RevealByHeight ? 1 : 0;
	image[0x17EF] = AllowShroudedSubteranneanMoves ? 1 : 0;
	image[0x17F0] = ShroudGrow ? 1 : 0;
	image[0x17F1] = NodAIBuildsWalls ? 1 : 0;
	image[0x17F2] = AIBuildsWalls ? 1 : 0;
	image[0x17F3] = UseMinDefenseRule ? 1 : 0;
	Put32(image, 0x17F4, IdOf(EMPulseSparkles));
	std::memcpy(image + 0x17F8, &EngineerCaptureLevel, 4);
	std::memcpy(image + 0x17FC, &EngineerCaptureLevel_, 4);
	Put32(image, 0x1800, static_cast<unsigned>(TalkBubbleTime));
	Put32(image, 0x1804, static_cast<unsigned>(RadDurationMultiple));
	Put32(image, 0x1808, static_cast<unsigned>(RadApplicationDelay));
	Put32(image, 0x180C, static_cast<unsigned>(RadLevelMax));
	Put32(image, 0x1810, static_cast<unsigned>(RadLevelDelay));
	Put32(image, 0x1814, static_cast<unsigned>(RadLightDelay));
	std::memcpy(image + 0x1818, &RadLevelFactor, 8);
	std::memcpy(image + 0x1820, &RadLightFactor, 8);
	std::memcpy(image + 0x1828, &RadTintFactor, 8);
	PackColor(image, 0x1830, RadColor);
	Put32(image, 0x1834, IdOf(RadSiteWarhead));
	Put32(image, 0x1838, static_cast<unsigned>(ElevationIncrement));
	std::memcpy(image + 0x1840, &ElevationIncrementBonus, 8);
	std::memcpy(image + 0x1848, &ElevationBonusCap, 8);
	image[0x1850] = AlliedWallTransparency ? 1 : 0;
	std::memcpy(image + 0x1858, &WallPenetratorThreshold, 8);
	PackColor(image, 0x1860, LocalRadarColor);
	PackColor(image, 0x1863, LineTrailColorOverride);
	PackColor(image, 0x1866, ChronoBeamColor);
	PackColor(image, 0x1869, MagnaBeamColor);
	Put32(image, 0x186C, static_cast<unsigned>(OreTwinkleChance));
	Put32(image, 0x1870, IdOf(OreTwinkle));
	for (int i = 0; i < 16; ++i) {
		PackColor(image, 0x1874 + 3 * i, ColorAdd[i]);
	}
	Put32(image, 0x18A4, static_cast<unsigned>(LaserTargetColor));
	Put32(image, 0x18A8, static_cast<unsigned>(IronCurtainColor));
	Put32(image, 0x18AC, static_cast<unsigned>(BerserkColor));
	Put32(image, 0x18B0, static_cast<unsigned>(ForceShieldColor));
	std::memcpy(image + 0x18B4, &DirectRockingCoefficient, 4);
	std::memcpy(image + 0x18B8, &FallBackCoefficient, 4);
}
