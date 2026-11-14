// RulesClass's part of a saved game (wave 16a): Save (0x674730), its image
// and the TypeList savers it calls that no other converted code had; the
// reader (wave 16b): Load (0x675210), its image and the loading
// constructor (0x664D20).

#include "rules/rulesclass.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "mix/mixfileclass.h"
#include "platform/com.h"
#include "runtime/structures.h"
#include "smudge/smudgetypeclass.h"
#include "swizzle/swizzlemanagerclass.h"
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

namespace {

using namespace TriggerImage;

// A four-byte field of the image (an int, an enum or an unsigned word).
template<class T>
void GetValue(T & field, unsigned char const * image, int at)
{
	field = static_cast<T>(static_cast<int>(Get32(image, at)));
}

// A pointer field: its saved 32-bit id, which the swizzle manager replaces
// (or, for a field Load does not hand to it, the stale address the
// executable keeps).
template<class T>
void GetPointer(T *& field, unsigned char const * image, int at)
{
	field = FromId<T>(Get32(image, at));
}

void UnpackColor(unsigned char const * image, int at, ColorStruct & color)
{
	color.R = image[at];
	color.G = image[at + 1];
	color.B = image[at + 2];
}

void UnpackRocket(unsigned char const * image, int at, RocketStruct & rocket)
{
	GetValue(rocket.PauseFrames, image, at + 0x00);
	GetValue(rocket.TiltFrames, image, at + 0x04);
	std::memcpy(&rocket.PitchInitial, image + at + 0x08, 4);
	std::memcpy(&rocket.PitchFinal, image + at + 0x0C, 4);
	std::memcpy(&rocket.TurnRate, image + at + 0x10, 4);
	GetValue(rocket.RaiseRate, image, at + 0x14);
	std::memcpy(&rocket.Acceleration, image + at + 0x18, 4);
	GetValue(rocket.Altitude, image, at + 0x1C);
	GetValue(rocket.Damage, image, at + 0x20);
	GetValue(rocket.EliteDamage, image, at + 0x24);
	GetValue(rocket.BodyLength, image, at + 0x28);
	rocket.LazyCurve = image[at + 0x2C] != 0;
	GetPointer(rocket.Type, image, at + 0x30);
}

void UnpackDifficulty(unsigned char const * image, int at, DifficultyStruct & difficulty)
{
	double doubles[9];
	std::memcpy(doubles, image + at, sizeof doubles);
	difficulty.FirepowerBias = doubles[0];
	difficulty.GroundspeedBias = doubles[1];
	difficulty.AirspeedBias = doubles[2];
	difficulty.ArmorBias = doubles[3];
	difficulty.ROFBias = doubles[4];
	difficulty.CostBias = doubles[5];
	difficulty.BuildTimeBias = doubles[6];
	difficulty.RepairDelay = doubles[7];
	difficulty.BuildDelay = doubles[8];
	difficulty.BuildSlowdown = image[at + 0x48] != 0;
	difficulty.DestroyWalls = image[at + 0x49] != 0;
	difficulty.ContentScan = image[at + 0x4A] != 0;
}

// Every entry of a type list handed to the swizzle manager (0x6CF240 on
// 0xB0C110), Load's loops over Items +0x04 and Count +0x10.
template<class T>
void Swizzle_List(DynamicVectorClass<T *> & list)
{
	for (int i = 0; i < list.Count; ++i) {
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&list.Items[i]));
	}
}

} // namespace

// Generated from Pack_Image (tools: each Put32 / byte / memcpy / IdOf line
// read back from the same offset); regenerate with it.
void RulesClass::Unpack_Image(unsigned char const * image)
{

	using namespace TriggerImage;
	GetValue(DetailMinFrameRateNormal, image, 0x0);
	GetValue(DetailMinFrameRateMovie, image, 0x4);
	GetValue(DetailBufferZoneWidth, image, 0x8);
	GetValue(AmmoCrateDamage, image, 0xC);
	GetPointer(LargeVisceroid, image, 0x10);
	GetPointer(SmallVisceroid, image, 0x14);
	GetValue(AttackingAircraftSightRange, image, 0x18);
	std::memcpy(&TunnelSpeed, image + 0x20, 8);
	std::memcpy(&TiberiumHeal, image + 0x28, 8);
	GetValue(SelfHealInfantryFrames, image, 0x30);
	GetValue(SelfHealInfantryAmount, image, 0x34);
	GetValue(SelfHealUnitFrames, image, 0x38);
	GetValue(SelfHealUnitAmount, image, 0x3C);
	FreeMCV = image[0x40] != 0;
	BerzerkAllowed = image[0x41] != 0;
	GetValue(PoseDir, image, 0x44);
	GetValue(DeployDir, image, 0x48);
	GetPointer(DropPodPuff, image, 0x4C);
	GetValue(WaypointAnimationSpeed, image, 0x50);
	GetPointer(BarrelExplode, image, 0x54);
	// +0x58 BarrelDebris: a list, written after the image
	GetPointer(BarrelParticle, image, 0x74);
	std::memcpy(&RadarEventColorSpeed, image + 0x78, 4);
	GetValue(RadarEventMinRadius, image, 0x7C);
	std::memcpy(&RadarEventSpeed, image + 0x80, 4);
	std::memcpy(&RadarEventRotationSpeed, image + 0x84, 4);
	GetValue(FlashFrameTime, image, 0x88);
	GetValue(RadarCombatFlashTime, image, 0x8C);
	GetValue(MaxWaypointPathLength, image, 0x90);
	GetPointer(Wake, image, 0x94);
	GetPointer(NukeTakeOff, image, 0x98);
	GetPointer(InfantryExplode, image, 0x9C);
	GetPointer(FlamingInfantry, image, 0xA0);
	GetPointer(InfantryHeadPop, image, 0xA4);
	GetPointer(InfantryNuked, image, 0xA8);
	GetPointer(InfantryVirus, image, 0xAC);
	GetPointer(InfantryBrute, image, 0xB0);
	GetPointer(InfantryMutate, image, 0xB4);
	GetPointer(Behind, image, 0xB8);
	std::memcpy(&AITriggerSuccessWeightDelta, image + 0xC0, 8);
	std::memcpy(&AITriggerFailureWeightDelta, image + 0xC8, 8);
	std::memcpy(&AITriggerTrackRecordCoefficient, image + 0xD0, 8);
	GetValue(VeinholeMonsterStrength, image, 0xD8);
	GetValue(MaxVeinholeGrowth, image, 0xDC);
	GetValue(VeinholeGrowthRate, image, 0xE0);
	GetValue(VeinholeShrinkRate, image, 0xE4);
	GetPointer(VeinAttack, image, 0xE8);
	GetValue(VeinDamage, image, 0xEC);
	GetValue(MaximumQueuedObjects, image, 0xF0);
	GetValue(AircraftFogReveal, image, 0xF4);
	GetPointer(WoodCrateImg, image, 0xF8);
	GetPointer(CrateImg, image, 0xFC);
	GetPointer(WaterCrateImg, image, 0x100);
	// +0x104 DropPod: a list, written after the image
	// +0x120 DeadBodies: a list, written after the image
	// +0x13C MetallicDebris: a list, written after the image
	// +0x158 BridgeExplosions: a list, written after the image
	GetValue(DigSound, image, 0x174);
	GetValue(CreateUnitSound, image, 0x178);
	GetValue(CreateInfantrySound, image, 0x17C);
	GetValue(CreateAircraftSound, image, 0x180);
	GetValue(BaseUnderAttackSound, image, 0x184);
	GetValue(GUIMainButtonSound, image, 0x188);
	GetValue(GUIBuildSound, image, 0x18C);
	GetValue(GUITabSound, image, 0x190);
	GetValue(GUIOpenSound, image, 0x194);
	GetValue(GUICloseSound, image, 0x198);
	GetValue(GUIMoveOutSound, image, 0x19C);
	GetValue(GUIMoveInSound, image, 0x1A0);
	GetValue(GUIComboOpenSound, image, 0x1A4);
	GetValue(GUIComboCloseSound, image, 0x1A8);
	GetValue(GUICheckboxSound, image, 0x1AC);
	GetValue(ScoreAnimSound, image, 0x1B0);
	GetValue(IFVTransformSound, image, 0x1B4);
	GetValue(PsychicSensorDetectSound, image, 0x1B8);
	GetValue(BuildingGarrisonedSound, image, 0x1BC);
	GetValue(BuildingAbandonedSound, image, 0x1C0);
	GetValue(BuildingRepairedSound, image, 0x1C4);
	GetValue(CheerSound, image, 0x1C8);
	GetValue(PlaceBeaconSound, image, 0x1CC);
	GetValue(DefaultChronoSound, image, 0x1D0);
	GetValue(StartPlanningModeSound, image, 0x1D4);
	GetValue(AddPlanningModeCommandSound, image, 0x1D8);
	GetValue(ExecutePlanSound, image, 0x1DC);
	GetValue(EndPlanningModeSound, image, 0x1E0);
	GetValue(CrateMoneySound, image, 0x1E4);
	GetValue(CrateRevealSound, image, 0x1E8);
	GetValue(CrateFireSound, image, 0x1EC);
	GetValue(CrateArmourSound, image, 0x1F0);
	GetValue(CrateSpeedSound, image, 0x1F4);
	GetValue(CrateUnitSound, image, 0x1F8);
	GetValue(CratePromoteSound, image, 0x1FC);
	GetValue(ImpactWaterSound, image, 0x200);
	GetValue(ImpactLandSound, image, 0x204);
	GetValue(SinkingSound, image, 0x208);
	GetValue(BombTickingSound, image, 0x20C);
	GetValue(BombAttachSound, image, 0x210);
	GetValue(YuriMindControlSound, image, 0x214);
	GetValue(ChronoInSound, image, 0x218);
	GetValue(ChronoOutSound, image, 0x21C);
	GetValue(SpySatActivationSound, image, 0x220);
	GetValue(SpySatDeactivationSound, image, 0x224);
	GetValue(UpgradeVeteranSound, image, 0x228);
	GetValue(UpgradeEliteSound, image, 0x22C);
	GetValue(VoiceIFVRepair, image, 0x230);
	GetValue(SlavesFreeSound, image, 0x234);
	GetValue(SlaveMinerDeploySound, image, 0x238);
	GetValue(SlaveMinerUndeploySound, image, 0x23C);
	GetValue(BunkerWallsUpSound, image, 0x240);
	GetValue(BunkerWallsDownSound, image, 0x244);
	GetValue(RepairBridgeSound, image, 0x248);
	GetValue(PsychicDominatorActivateSound, image, 0x24C);
	GetValue(GeneticMutatorActivateSound, image, 0x250);
	GetValue(PsychicRevealActivateSound, image, 0x254);
	GetValue(MasterMindOverloadDeathSound, image, 0x258);
	GetValue(AirstrikeAbortSound, image, 0x25C);
	GetValue(AirstrikeAttackVoice, image, 0x260);
	GetValue(MindClearedSound, image, 0x264);
	GetValue(EnterGrinderSound, image, 0x268);
	GetValue(LeaveGrinderSound, image, 0x26C);
	GetValue(EnterBioReactorSound, image, 0x270);
	GetValue(LeaveBioReactorSound, image, 0x274);
	GetValue(ActivateSound, image, 0x278);
	GetValue(DeactivateSound, image, 0x27C);
	GetValue(SpyPlaneCamera, image, 0x280);
	GetValue(LetsDoTheTimeWarpOutAgain, image, 0x284);
	GetValue(LetsDoTheTimeWarpInAgain, image, 0x288);
	GetValue(DiskLaserChargeUp, image, 0x28C);
	GetValue(SpyPlaneCameraFrames, image, 0x290);
	GetPointer(Dig, image, 0x294);
	GetPointer(IonBlast, image, 0x298);
	GetPointer(IonBeam, image, 0x29C);
	// +0x2A0 DamageFireTypes: a list, written after the image
	// +0x2BC WeatherConClouds: a list, written after the image
	// +0x2D8 WeatherConBolts: a list, written after the image
	GetPointer(WeatherConBoltExplosion, image, 0x2F4);
	GetPointer(DominatorWarhead, image, 0x2F8);
	GetPointer(DominatorFirstAnim, image, 0x2FC);
	GetPointer(DominatorSecondAnim, image, 0x300);
	GetValue(DominatorFireAtPercentage, image, 0x304);
	GetValue(DominatorCaptureRange, image, 0x308);
	GetValue(DominatorDamage, image, 0x30C);
	GetValue(MindControlAttackLineFrames, image, 0x310);
	GetValue(DrainMoneyFrameDelay, image, 0x314);
	GetValue(DrainMoneyAmount, image, 0x318);
	GetPointer(DrainAnimationType, image, 0x31C);
	GetPointer(ControlledAnimationType, image, 0x320);
	GetPointer(PermaControlledAnimationType, image, 0x324);
	GetPointer(ChronoBlast, image, 0x328);
	GetPointer(ChronoBlastDest, image, 0x32C);
	GetPointer(ChronoPlacement, image, 0x330);
	GetPointer(ChronoBeam, image, 0x334);
	GetPointer(WarpIn, image, 0x338);
	GetPointer(WarpOut, image, 0x33C);
	GetPointer(WarpAway, image, 0x340);
	GetPointer(ChronoSparkle1, image, 0x344);
	GetPointer(IronCurtainInvokeAnim, image, 0x348);
	GetPointer(ForceShieldInvokeAnim, image, 0x34C);
	GetPointer(WeaponNullifyAnim, image, 0x350);
	GetPointer(AtmosphereEntry, image, 0x354);
	// +0x358 PrerequisitePower: a list, written after the image
	// +0x374 PrerequisiteFactory: a list, written after the image
	// +0x390 PrerequisiteBarracks: a list, written after the image
	// +0x3AC PrerequisiteRadar: a list, written after the image
	// +0x3C8 PrerequisiteTech: a list, written after the image
	// +0x3E4 PrerequisiteProc: a list, written after the image
	GetPointer(PrerequisiteProcAlternate, image, 0x400);
	GetValue(GateUp, image, 0x404);
	GetValue(GateDown, image, 0x408);
	GetValue(TurnRate, image, 0x40C);
	GetValue(JumpjetSpeed, image, 0x410);
	std::memcpy(&JumpjetClimb, image + 0x418, 8);
	GetValue(JumpjetCruiseHeight, image, 0x420);
	std::memcpy(&JumpjetAcceleration, image + 0x428, 8);
	std::memcpy(&JumpjetWobblesPerSecond, image + 0x430, 8);
	GetValue(JumpjetWobbleDeviation, image, 0x438);
	// +0x43C RadarEventSuppressionDistances: a list, written after the image
	// +0x458 RadarEventVisibilityDurations: a list, written after the image
	// +0x474 RadarEventDurations: a list, written after the image
	GetValue(IonCannonDamage, image, 0x490);
	GetValue(RailgunDamageRadius, image, 0x494);
	GetPointer(PrismType, image, 0x498);
	GetValue(PrismSupportModifier, image, 0x49C);
	GetValue(PrismSupportMax, image, 0x4A0);
	GetValue(PrismSupportDelay, image, 0x4A4);
	GetValue(PrismSupportDuration, image, 0x4A8);
	GetValue(PrismSupportHeight, image, 0x4AC);
	UnpackRocket(image, 0x4B0, V3Rocket);
	UnpackRocket(image, 0x4E4, DMisl);
	UnpackRocket(image, 0x518, CMisl);
	GetValue(ParadropRadius, image, 0x54C);
	std::memcpy(&ZoomInFactor, image + 0x550, 8);
	std::memcpy(&ConditionRedSparkingProbability, image + 0x558, 8);
	std::memcpy(&ConditionYellowSparkingProbability, image + 0x560, 8);
	GetValue(TiberiumExplosionDamage, image, 0x568);
	GetValue(TiberiumStrength, image, 0x56C);
	std::memcpy(&MinLowPowerProductionSpeed, image + 0x570, 4);
	std::memcpy(&MaxLowPowerProductionSpeed, image + 0x574, 4);
	std::memcpy(&LowPowerPenaltyModifier, image + 0x578, 4);
	std::memcpy(&MultipleFactory, image + 0x57C, 4);
	GetValue(MaximumCheerRate, image, 0x580);
	std::memcpy(&TreeFlammability, image + 0x588, 8);
	std::memcpy(&MissileSpeedVar, image + 0x590, 8);
	std::memcpy(&MissileROTVar, image + 0x598, 8);
	GetValue(MissileSafetyAltitude, image, 0x5A0);
	GetPointer(DropPodWeapon, image, 0x5A4);
	GetValue(DropPodHeight, image, 0x5A8);
	GetValue(DropPodSpeed, image, 0x5AC);
	std::memcpy(&DropPodAngle, image + 0x5B0, 8);
	std::memcpy(&ScrollMultiplier, image + 0x5B8, 8);
	std::memcpy(&CrewEscape, image + 0x5C0, 8);
	GetValue(ShakeScreen, image, 0x5C8);
	GetValue(HoverHeight, image, 0x5CC);
	std::memcpy(&HoverBob, image + 0x5D0, 8);
	std::memcpy(&HoverBoost, image + 0x5D8, 8);
	std::memcpy(&HoverAcceleration, image + 0x5E0, 8);
	std::memcpy(&HoverBrake, image + 0x5E8, 8);
	std::memcpy(&HoverDampen, image + 0x5F0, 8);
	std::memcpy(&PlacementDelay, image + 0x5F8, 8);
	// +0x600 ExplosiveVoxelDebris: a list, written after the image
	GetPointer(TireVoxelDebris, image, 0x61C);
	GetPointer(ScrapVoxelDebris, image, 0x620);
	GetValue(BridgeVoxelMax, image, 0x624);
	GetValue(CloakingStages, image, 0x628);
	GetValue(RevealTriggerRadius, image, 0x62C);
	std::memcpy(&ShipSinkingWeight, image + 0x630, 8);
	std::memcpy(&IceCrackingWeight, image + 0x638, 8);
	std::memcpy(&IceBreakingWeight, image + 0x640, 8);
	// +0x648 IceCrackSounds: a list, written after the image
	CliffBackImpassability = static_cast<signed char>(image[0x664]);
	std::memcpy(&VeteranRatio, image + 0x668, 8);
	std::memcpy(&VeteranCombat, image + 0x670, 8);
	std::memcpy(&VeteranSpeed, image + 0x678, 8);
	std::memcpy(&VeteranSight, image + 0x680, 8);
	std::memcpy(&VeteranArmor, image + 0x688, 8);
	std::memcpy(&VeteranROF, image + 0x690, 8);
	std::memcpy(&VeteranCap, image + 0x698, 8);
	GetValue(CloakSound, image, 0x6A0);
	GetValue(SellSound, image, 0x6A4);
	GetValue(GameClosed, image, 0x6A8);
	GetValue(IncomingMessage, image, 0x6AC);
	GetValue(SystemError, image, 0x6B0);
	GetValue(OptionsChanged, image, 0x6B4);
	GetValue(GameForming, image, 0x6B8);
	GetValue(PlayerLeft, image, 0x6BC);
	GetValue(PlayerJoined, image, 0x6C0);
	GetValue(MessageCharTyped, image, 0x6C4);
	GetValue(Construction, image, 0x6C8);
	// +0x6CC CreditTicks: a list, written after the image
	GetValue(BuildingDieSound, image, 0x6E8);
	GetValue(BuildingSlam, image, 0x6EC);
	GetValue(RadarOn, image, 0x6F0);
	GetValue(RadarOff, image, 0x6F4);
	GetValue(MovieOn, image, 0x6F8);
	GetValue(MovieOff, image, 0x6FC);
	GetValue(ScoldSound, image, 0x700);
	GetValue(TeslaCharge, image, 0x704);
	GetValue(TeslaZap, image, 0x708);
	GetValue(GenericClick, image, 0x70C);
	GetValue(GenericBeep, image, 0x710);
	GetValue(BuildingDamageSound, image, 0x714);
	GetValue(HealCrateSound, image, 0x718);
	GetValue(ChuteSound, image, 0x71C);
	GetValue(StopSound, image, 0x720);
	GetValue(GuardSound, image, 0x724);
	GetValue(ScatterSound, image, 0x728);
	GetValue(DeploySound, image, 0x72C);
	GetValue(StormSound, image, 0x730);
	// +0x734 LightningSounds: a list, written after the image
	GetValue(ShellButtonSlideSound, image, 0x750);
	std::memcpy(&WallBuildSpeedCoefficient, image + 0x758, 8);
	std::memcpy(&ChargeToDrainRatio, image + 0x760, 8);
	std::memcpy(&TrackedUphill, image + 0x768, 8);
	std::memcpy(&TrackedDownhill, image + 0x770, 8);
	std::memcpy(&WheeledUphill, image + 0x778, 8);
	std::memcpy(&WheeledDownhill, image + 0x780, 8);
	GetValue(SpotlightMovementRadius, image, 0x788);
	GetValue(SpotlightLocationRadius, image, 0x78C);
	std::memcpy(&SpotlightSpeed, image + 0x790, 8);
	std::memcpy(&SpotlightAcceleration, image + 0x798, 8);
	std::memcpy(&SpotlightAngle, image + 0x7A0, 8);
	GetValue(SpotlightRadius, image, 0x7A8);
	GetValue(WindDirection, image, 0x7AC);
	GetValue(CameraRange, image, 0x7B0);
	GetValue(FlightLevel, image, 0x7B4);
	GetValue(ParachuteMaxFallRate, image, 0x7B8);
	GetValue(NoParachuteMaxFallRate, image, 0x7BC);
	GetValue(BuildingDrop, image, 0x7C0);
	// +0x7C4 Scorches: a list, written after the image
	// +0x7E0 Scorches1: a list, written after the image
	// +0x7FC Scorches2: a list, written after the image
	// +0x818 Scorches3: a list, written after the image
	// +0x834 Scorches4: a list, written after the image
	// +0x850 RepairBay: a list, written after the image
	GetPointer(GDIGateOne, image, 0x86C);
	GetPointer(GDIGateTwo, image, 0x870);
	GetPointer(NodGateOne, image, 0x874);
	GetPointer(NodGateTwo, image, 0x878);
	GetPointer(WallTower, image, 0x87C);
	// +0x880 Shipyard: a list, written after the image
	GetPointer(GDIPowerPlant, image, 0x89C);
	GetPointer(NodRegularPower, image, 0x8A0);
	GetPointer(NodAdvancedPower, image, 0x8A4);
	GetPointer(ThirdPowerPlant, image, 0x8A8);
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
	std::memcpy(&GDIWallDefense, image + 0xAF8, 8);
	std::memcpy(&GDIWallDefenseCoefficient, image + 0xB00, 8);
	std::memcpy(&NodBaseDefenseCoefficient, image + 0xB08, 8);
	std::memcpy(&GDIBaseDefenseCoefficient, image + 0xB10, 8);
	GetValue(ComputerBaseDefenseResponse, image, 0xB18);
	GetValue(MaximumBaseDefenseValue, image, 0xB1C);
	// +0xB20 BaseUnit: a list, written after the image
	// +0xB3C HarvesterUnit: a list, written after the image
	// +0xB58 PadAircraft: a list, written after the image
	// +0xB74 OnFire: a list, written after the image
	// +0xB90 TreeFire: a list, written after the image
	GetPointer(Smoke, image, 0xBAC);
	GetPointer(Smoke_, image, 0xBB0);
	GetPointer(MoveFlash, image, 0xBB4);
	GetPointer(BombParachute, image, 0xBB8);
	GetPointer(Parachute, image, 0xBBC);
	// +0xBC0 SplashList: a list, written after the image
	GetPointer(SmallFire, image, 0xBDC);
	GetPointer(LargeFire, image, 0xBE0);
	GetPointer(Paratrooper, image, 0xBE4);
	GetValue(EliteFlashTimer, image, 0xBE8);
	GetValue(ChronoDelay, image, 0xBEC);
	GetValue(ChronoReinfDelay, image, 0xBF0);
	GetValue(ChronoDistanceFactor, image, 0xBF4);
	ChronoTrigger = image[0xBF8] != 0;
	GetValue(ChronoMinimumDelay, image, 0xBFC);
	GetValue(ChronoRangeMinimum, image, 0xC00);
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
	GetValue(SecretSum, image, 0xD54);
	GetPointer(AlliedDisguise, image, 0xD58);
	GetPointer(SovietDisguise, image, 0xD5C);
	GetPointer(ThirdDisguise, image, 0xD60);
	GetValue(SpyPowerBlackout, image, 0xD64);
	std::memcpy(&SpyMoneyStealPercent, image + 0xD68, 4);
	AttackCursorOnDisguise = image[0xD6C] != 0;
	std::memcpy(&AIMinorSuperReadyPercent, image + 0xD70, 4);
	GetValue(AISafeDistance, image, 0xD74);
	GetValue(HarvesterTooFarDistance, image, 0xD78);
	GetValue(ChronoHarvTooFarDistance, image, 0xD7C);
	// +0xD80 AlliedBaseDefenseCounts: a list, written after the image
	// +0xD9C SovietBaseDefenseCounts: a list, written after the image
	// +0xDB8 ThirdBaseDefenseCounts: a list, written after the image
	// +0xDD4 AIPickWallDefensePercent: a list, written after the image
	GetValue(AIRestrictReplaceTime, image, 0xDF0);
	GetValue(ThreatPerOccupant, image, 0xDF4);
	GetValue(ApproachTargetResetMultiplier, image, 0xDF8);
	GetValue(CampaignMoneyDeltaEasy, image, 0xDFC);
	GetValue(CampaignMoneyDeltaHard, image, 0xE00);
	GetValue(GuardAreaTargetingDelay, image, 0xE04);
	GetValue(NormalTargetingDelay, image, 0xE08);
	GetValue(AINavalYardAdjacency, image, 0xE0C);
	// +0xE10 DisabledDisguiseDetectionPercent: a list, written after the image
	// +0xE2C AIAutoDeployFrameDelay: a list, written after the image
	GetValue(MaximumBuildingPlacementFailures, image, 0xE48);
	// +0xE4C AICaptureNormal: a list, written after the image
	// +0xE68 AICaptureWounded: a list, written after the image
	// +0xE84 AICaptureLowPower: a list, written after the image
	// +0xEA0 AICaptureLowMoney: a list, written after the image
	GetValue(AICaptureLowMoneyMark, image, 0xEBC);
	std::memcpy(&AICaptureWoundedMark, image + 0xEC0, 4);
	// +0xEC4 AISuperDefenseProbability: a list, written after the image
	GetValue(AISuperDefenseFrames, image, 0xEE0);
	GetValue(AISuperDefenseDistance, image, 0xEE4);
	// +0xEE8 OverloadCount: a list, written after the image
	// +0xF04 OverloadDamage: a list, written after the image
	// +0xF20 OverloadFrames: a list, written after the image
	std::memcpy(&PurifierBonus, image + 0xF3C, 4);
	std::memcpy(&OccupyDamageMultiplier, image + 0xF40, 4);
	std::memcpy(&OccupyROFMultiplier, image + 0xF44, 4);
	GetValue(OccupyWeaponRange, image, 0xF48);
	std::memcpy(&BunkerDamageMultiplier, image + 0xF4C, 4);
	std::memcpy(&BunkerROFMultiplier, image + 0xF50, 4);
	GetValue(BunkerWeaponRangeBonus, image, 0xF54);
	std::memcpy(&OpenToppedDamageMultiplier, image + 0xF58, 4);
	GetValue(OpenToppedRangeBonus, image, 0xF5C);
	GetValue(OpenToppedWarpDistance, image, 0xF60);
	std::memcpy(&FallingDamageMultiplier, image + 0xF64, 4);
	CurrentStrengthDamage = image[0xF68] != 0;
	GetPointer(Technician, image, 0xF6C);
	GetPointer(Engineer, image, 0xF70);
	GetPointer(Pilot, image, 0xF74);
	GetPointer(AlliedCrew, image, 0xF78);
	GetPointer(SovietCrew, image, 0xF7C);
	GetPointer(ThirdCrew, image, 0xF80);
	GetPointer(FlameDamage, image, 0xF84);
	GetPointer(FlameDamage2, image, 0xF88);
	GetPointer(NukeWarhead, image, 0xF8C);
	GetPointer(NukeProjectile, image, 0xF90);
	GetPointer(NukeDown, image, 0xF94);
	GetPointer(MutateWarhead, image, 0xF98);
	GetPointer(MutateExplosionWarhead, image, 0xF9C);
	GetPointer(EMPulseWarhead, image, 0xFA0);
	GetPointer(EMPulseProjectile, image, 0xFA4);
	GetPointer(C4Warhead, image, 0xFA8);
	GetPointer(CrushWarhead, image, 0xFAC);
	GetPointer(V3Warhead, image, 0xFB0);
	GetPointer(DMislWarhead, image, 0xFB4);
	GetPointer(V3EliteWarhead, image, 0xFB8);
	GetPointer(DMislEliteWarhead, image, 0xFBC);
	GetPointer(CMislWarhead, image, 0xFC0);
	GetPointer(CMislEliteWarhead, image, 0xFC4);
	GetPointer(IvanWarhead, image, 0xFC8);
	GetValue(IvanDamage, image, 0xFCC);
	GetValue(IvanTimedDelay, image, 0xFD0);
	CanDetonateTimeBomb = image[0xFD4] != 0;
	CanDetonateDeathBomb = image[0xFD5] != 0;
	GetValue(IvanIconFlickerRate, image, 0xFD8);
	GetPointer(DeathWeapon, image, 0xFDC);
	GetPointer(BOMBCURS_SHP, image, 0xFE0);
	GetPointer(CHRONOSK_SHP, image, 0xFE4);
	GetValue(IronCurtainDuration, image, 0xFE8);
	GetValue(PsychicRevealRadius, image, 0xFEC);
	GetPointer(IonCannonWarhead, image, 0xFF0);
	GetPointer(VeinholeTypeClass, image, 0xFF4);
	// +0xFF8 DefaultMirageDisguises: a list, written after the image
	GetValue(InfantryBlinkDisguiseTime, image, 0x1014);
	GetPointer(DefaultLargeGreySmokeSystem, image, 0x1018);
	GetPointer(DefaultSmallGreySmokeSystem, image, 0x101C);
	GetPointer(DefaultSparkSystem, image, 0x1020);
	GetPointer(DefaultLargeRedSmokeSystem, image, 0x1024);
	GetPointer(DefaultSmallRedSmokeSystem, image, 0x1028);
	GetPointer(DefaultDebrisSmokeSystem, image, 0x102C);
	GetPointer(DefaultFireStreamSystem, image, 0x1030);
	GetPointer(DefaultTestParticleSystem, image, 0x1034);
	GetPointer(DefaultRepairParticleSystem, image, 0x1038);
	std::memcpy(&MyEffectivenessCoefficientDefault, image + 0x1040, 8);
	std::memcpy(&TargetEffectivenessCoefficientDefault, image + 0x1048, 8);
	std::memcpy(&TargetSpecialThreatCoefficientDefault, image + 0x1050, 8);
	std::memcpy(&TargetStrengthCoefficientDefault, image + 0x1058, 8);
	std::memcpy(&TargetDistanceCoefficientDefault, image + 0x1060, 8);
	std::memcpy(&DumbMyEffectivenessCoefficient, image + 0x1068, 8);
	std::memcpy(&DumbTargetEffectivenessCoefficient, image + 0x1070, 8);
	std::memcpy(&DumbTargetSpecialThreatCoefficient, image + 0x1078, 8);
	std::memcpy(&DumbTargetStrengthCoefficient, image + 0x1080, 8);
	std::memcpy(&DumbTargetDistanceCoefficient, image + 0x1088, 8);
	std::memcpy(&EnemyHouseThreatBonus, image + 0x1090, 8);
	std::memcpy(&TurboBoost, image + 0x1098, 8);
	std::memcpy(&AttackInterval, image + 0x10A0, 8);
	std::memcpy(&AttackDelay, image + 0x10A8, 8);
	std::memcpy(&PowerEmergency, image + 0x10B0, 8);
	std::memcpy(&AirstripRatio, image + 0x10B8, 8);
	GetValue(AirstripLimit, image, 0x10C0);
	std::memcpy(&HelipadRatio, image + 0x10C8, 8);
	GetValue(HelipadLimit, image, 0x10D0);
	std::memcpy(&TeslaRatio, image + 0x10D8, 8);
	GetValue(TeslaLimit, image, 0x10E0);
	std::memcpy(&AARatio, image + 0x10E8, 8);
	GetValue(AALimit, image, 0x10F0);
	std::memcpy(&DefenseRatio, image + 0x10F8, 8);
	GetValue(DefenseLimit, image, 0x1100);
	std::memcpy(&WarRatio, image + 0x1108, 8);
	GetValue(WarLimit, image, 0x1110);
	std::memcpy(&BarracksRatio, image + 0x1118, 8);
	GetValue(BarracksLimit, image, 0x1120);
	GetValue(RefineryLimit, image, 0x1124);
	std::memcpy(&RefineryRatio, image + 0x1128, 8);
	GetValue(BaseSizeAdd, image, 0x1130);
	GetValue(PowerSurplus, image, 0x1134);
	GetValue(InfantryReserve, image, 0x1138);
	GetValue(InfantryBaseMult, image, 0x113C);
	GetValue(SoloCrateMoney, image, 0x1140);
	GetValue(TreeStrength, image, 0x1144);
	GetPointer(UnitCrateType, image, 0x1148);
	std::memcpy(&PatrolScan, image + 0x1150, 8);
	// +0x1158 TeamDelays: a list, written after the image
	// +0x1174 AIHateDelays: a list, written after the image
	GetValue(DissolveUnfilledTeamDelay, image, 0x1190);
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
	GetValue(AIAlternateProductionCreditCutoff, image, 0x1300);
	// +0x1304 MultiplayerAICM: a list, written after the image
	// +0x1320 AIVirtualPurifiers: a list, written after the image
	// +0x133C AISlaveMinerNumber: a list, written after the image
	// +0x1358 HarvestersPerRefinery: a list, written after the image
	// +0x1374 AIExtraRefineries: a list, written after the image
	// +0x1390 MinimumAIDefensiveTeams: a list, written after the image
	// +0x13AC MaximumAIDefensiveTeams: a list, written after the image
	// +0x13C8 TotalAITeamCap: a list, written after the image
	std::memcpy(&AIUseTurbineUpgradeProbability, image + 0x13E8, 8);
	// +0x13F0 FillEarliestTeamProbability: a list, written after the image
	std::memcpy(&CloakDelay, image + 0x1410, 8);
	std::memcpy(&GameSpeedBias, image + 0x1418, 8);
	std::memcpy(&BaseBias, image + 0x1420, 8);
	std::memcpy(&ExpSpread, image + 0x1428, 8);
	GetValue(FireSupress, image, 0x1430);
	GetValue(MaxIQLevels, image, 0x1434);
	GetValue(IQSuperWeapons, image, 0x1438);
	GetValue(IQProduction, image, 0x143C);
	GetValue(IQGuardArea, image, 0x1440);
	GetValue(IQRepairSell, image, 0x1444);
	GetValue(AutoCrush, image, 0x1448);
	GetValue(IQScatter, image, 0x144C);
	GetValue(IQContentScan, image, 0x1450);
	GetValue(IQAircraft, image, 0x1454);
	GetValue(IQHarvester, image, 0x1458);
	GetValue(IQSellBack, image, 0x145C);
	GetValue(AIBaseSpacing, image, 0x1460);
	GetValue(SilverCrate, image, 0x1464);
	GetValue(WoodCrate, image, 0x1468);
	GetValue(WaterCrate, image, 0x146C);
	GetValue(CrateMinimum, image, 0x1470);
	GetValue(CrateMaximum, image, 0x1474);
	GetValue(LandingSearchRange, image, 0x1478);
	GetPointer(DropZoneAnim, image, 0x147C);
	GetValue(MinMoney, image, 0x1480);
	GetValue(Money, image, 0x1484);
	GetValue(MaxMoney, image, 0x1488);
	GetValue(MoneyIncrement, image, 0x148C);
	GetValue(MinUnitCount, image, 0x1490);
	GetValue(UnitCount, image, 0x1494);
	GetValue(MaxUnitCount, image, 0x1498);
	GetValue(TechLevel, image, 0x149C);
	GetValue(GameSpeed, image, 0x14A0);
	GetValue(AIDifficulty, image, 0x14A4);
	GetValue(AIPlayers, image, 0x14A8);
	BridgeDestruction = image[0x14AC] != 0;
	ShadowGrow = image[0x14AD] != 0;
	Shroud = image[0x14AE] != 0;
	Bases = image[0x14AF] != 0;
	TiberiumGrows = image[0x14B0] != 0;
	Crates = image[0x14B1] != 0;
	CaptureTheFlag = image[0x14B2] != 0;
	HarvesterTruce = image[0x14B3] != 0;
	MultiEngineer = image[0x14B4] != 0;
	AlliesAllowed = image[0x14B5] != 0;
	ShortGame = image[0x14B6] != 0;
	FogOfWar = image[0x14B7] != 0;
	MCVRedeploys = image[0x14B8] != 0;
	SuperWeaponsAllowed = image[0x14B9] != 0;
	BuildOffAlly = image[0x14BA] != 0;
	AllyChangeAllowed = image[0x14BB] != 0;
	GetValue(DropZoneRadius, image, 0x14BC);
	std::memcpy(&MessageDelay, image + 0x14C0, 8);
	std::memcpy(&SavourDelay, image + 0x14C8, 8);
	GetValue(Players, image, 0x14D0);
	std::memcpy(&BaseDefenseDelay, image + 0x14D8, 8);
	GetValue(SuspendPriority, image, 0x14E0);
	std::memcpy(&SuspendDelay, image + 0x14E8, 8);
	std::memcpy(&SurvivorRate, image + 0x14F0, 8);
	GetValue(AlliedSurvivorDivisor, image, 0x14F8);
	GetValue(SovietSurvivorDivisor, image, 0x14FC);
	GetValue(ThirdSurvivorDivisor, image, 0x1500);
	std::memcpy(&ReloadRate, image + 0x1508, 8);
	std::memcpy(&AutocreateTime, image + 0x1510, 8);
	std::memcpy(&BuildupTime, image + 0x1518, 8);
	GetValue(HarvesterLoadRate, image, 0x1520);
	std::memcpy(&HarvesterDumpRate, image + 0x1528, 8);
	GetValue(AtomDamage, image, 0x1530);
	for (int i = 0; i < 3; ++i) {
		UnpackDifficulty(image, 0x1538 + 0x50 * i, Difficulties[i]);
	}
	std::memcpy(&GrowthRate, image + 0x1638, 8);
	std::memcpy(&ShroudRate, image + 0x1640, 8);
	std::memcpy(&FogRate, image + 0x1648, 8);
	std::memcpy(&IceGrowthRate, image + 0x1650, 8);
	std::memcpy(&VeinGrowthRate, image + 0x1658, 8);
	GetValue(IceSolidifyFrameTime, image, 0x1660);
	std::memcpy(&AmbientChangeRate, image + 0x1668, 8);
	std::memcpy(&AmbientChangeStep, image + 0x1670, 8);
	std::memcpy(&CrateRegen, image + 0x1678, 8);
	std::memcpy(&TimerWarning, image + 0x1680, 8);
	GetValue(TiberiumTransmogrify, image, 0x1688);
	std::memcpy(&unknown_double_1690, image + 0x1690, 8);
	std::memcpy(&unknown_double_1698, image + 0x1698, 8);
	std::memcpy(&unknown_double_16A0, image + 0x16A0, 8);
	std::memcpy(&SpeakDelay, image + 0x16A8, 8);
	std::memcpy(&DamageDelay, image + 0x16B0, 8);
	GetValue(Gravity, image, 0x16B8);
	GetValue(LeptonsPerSightIncrease, image, 0x16BC);
	GetValue(Incoming, image, 0x16C0);
	GetValue(MinDamage, image, 0x16C4);
	GetValue(MaxDamage, image, 0x16C8);
	GetValue(RepairStep, image, 0x16CC);
	std::memcpy(&RepairPercent, image + 0x16D0, 8);
	GetValue(IRepairStep, image, 0x16D8);
	std::memcpy(&RepairRate, image + 0x16E0, 8);
	std::memcpy(&URepairRate, image + 0x16E8, 8);
	std::memcpy(&IRepairRate, image + 0x16F0, 8);
	std::memcpy(&unknown_double_16F8, image + 0x16F8, 8);
	std::memcpy(&ConditionYellow, image + 0x1700, 8);
	std::memcpy(&ConditionRed, image + 0x1708, 8);
	std::memcpy(&IdleActionFrequency, image + 0x1710, 8);
	GetValue(CloseEnough, image, 0x1718);
	GetValue(Stray, image, 0x171C);
	GetValue(RelaxedStray, image, 0x1720);
	GetValue(GuardModeStray, image, 0x1724);
	GetValue(Crush, image, 0x1728);
	GetValue(CrateRadius, image, 0x172C);
	GetValue(HomingScatter, image, 0x1730);
	GetValue(BallisticScatter, image, 0x1734);
	std::memcpy(&RefundPercent, image + 0x1738, 8);
	GetValue(BridgeStrength, image, 0x1740);
	std::memcpy(&BuildSpeed, image + 0x1748, 8);
	std::memcpy(&C4Delay, image + 0x1750, 8);
	GetValue(CreditReserve, image, 0x1758);
	std::memcpy(&PathDelay, image + 0x1760, 8);
	GetValue(BlockagePathDelay, image, 0x1768);
	std::memcpy(&MovieTime, image + 0x1770, 8);
	GetValue(TiberiumShortScan, image, 0x1778);
	GetValue(TiberiumLongScan, image, 0x177C);
	GetValue(SlaveMinerShortScan, image, 0x1780);
	GetValue(SlaveMinerSlaveScan, image, 0x1784);
	GetValue(SlaveMinerLongScan, image, 0x1788);
	GetValue(SlaveMinerScanCorrection, image, 0x178C);
	GetValue(SlaveMinerKickFrameDelay, image, 0x1790);
	GetValue(LightningDeferment, image, 0x1794);
	GetValue(LightningDamage, image, 0x1798);
	GetValue(LightningStormDuration, image, 0x179C);
	GetValue(LightningHitDelay, image, 0x17A0);
	GetValue(LightningScatterDelay, image, 0x17A4);
	GetValue(LightningCellSpread, image, 0x17A8);
	GetValue(LightningSeparation, image, 0x17AC);
	LightningPrintText = image[0x17B0] != 0;
	GetPointer(LightningWarhead, image, 0x17B4);
	GetValue(ForceShieldRadius, image, 0x17B8);
	GetValue(ForceShieldDuration, image, 0x17BC);
	GetValue(ForceShieldBlackoutDuration, image, 0x17C0);
	GetValue(ForceShieldPlayFadeSoundTime, image, 0x17C4);
	MutateExplosion = image[0x17C8] != 0;
	GetValue(CollapseChance, image, 0x17CC);
	GetValue(WeedCapacity, image, 0x17D0);
	GetValue(ExtraUnitLight, image, 0x17D4);
	GetValue(ExtraInfantryLight, image, 0x17D8);
	GetValue(ExtraAircraftLight, image, 0x17DC);
	Paranoid = image[0x17E0] != 0;
	CurleyShuffle = image[0x17E1] != 0;
	BlendedFog = image[0x17E2] != 0;
	CompEasyBonus = image[0x17E3] != 0;
	FineDiffControl = image[0x17E4] != 0;
	TiberiumExplosive = image[0x17E5] != 0;
	EnemyHealth = image[0x17E6] != 0;
	AllyReveal = image[0x17E7] != 0;
	SeparateAircraft = image[0x17E8] != 0;
	TreeTargeting = image[0x17E9] != 0;
	NamedCivilians = image[0x17EA] != 0;
	PlayerAutoCrush = image[0x17EB] != 0;
	PlayerReturnFire = image[0x17EC] != 0;
	PlayerScatter = image[0x17ED] != 0;
	RevealByHeight = image[0x17EE] != 0;
	AllowShroudedSubteranneanMoves = image[0x17EF] != 0;
	ShroudGrow = image[0x17F0] != 0;
	NodAIBuildsWalls = image[0x17F1] != 0;
	AIBuildsWalls = image[0x17F2] != 0;
	UseMinDefenseRule = image[0x17F3] != 0;
	GetPointer(EMPulseSparkles, image, 0x17F4);
	std::memcpy(&EngineerCaptureLevel, image + 0x17F8, 4);
	std::memcpy(&EngineerCaptureLevel_, image + 0x17FC, 4);
	GetValue(TalkBubbleTime, image, 0x1800);
	GetValue(RadDurationMultiple, image, 0x1804);
	GetValue(RadApplicationDelay, image, 0x1808);
	GetValue(RadLevelMax, image, 0x180C);
	GetValue(RadLevelDelay, image, 0x1810);
	GetValue(RadLightDelay, image, 0x1814);
	std::memcpy(&RadLevelFactor, image + 0x1818, 8);
	std::memcpy(&RadLightFactor, image + 0x1820, 8);
	std::memcpy(&RadTintFactor, image + 0x1828, 8);
	UnpackColor(image, 0x1830, RadColor);
	GetPointer(RadSiteWarhead, image, 0x1834);
	GetValue(ElevationIncrement, image, 0x1838);
	std::memcpy(&ElevationIncrementBonus, image + 0x1840, 8);
	std::memcpy(&ElevationBonusCap, image + 0x1848, 8);
	AlliedWallTransparency = image[0x1850] != 0;
	std::memcpy(&WallPenetratorThreshold, image + 0x1858, 8);
	UnpackColor(image, 0x1860, LocalRadarColor);
	UnpackColor(image, 0x1863, LineTrailColorOverride);
	UnpackColor(image, 0x1866, ChronoBeamColor);
	UnpackColor(image, 0x1869, MagnaBeamColor);
	GetValue(OreTwinkleChance, image, 0x186C);
	GetPointer(OreTwinkle, image, 0x1870);
	for (int i = 0; i < 16; ++i) {
		UnpackColor(image, 0x1874 + 3 * i, ColorAdd[i]);
	}
	GetValue(LaserTargetColor, image, 0x18A4);
	GetValue(IronCurtainColor, image, 0x18A8);
	GetValue(BerserkColor, image, 0x18AC);
	GetValue(ForceShieldColor, image, 0x18B0);
	std::memcpy(&DirectRockingCoefficient, image + 0x18B4, 4);
	std::memcpy(&FallBackCoefficient, image + 0x18B8, 4);
}

// gamemd 0x664D20 RulesClass::RulesClass(noinit_t) (?)
void RulesClass::ConstructNoInit()
{
	// Each list made empty over the image's stale words: DynamicVectorClass
	// (0, null) and the list's TypeList vtable, or TypeList<int>'s own
	// constructor for the last eleven. Here the storage a list still held
	// is freed (SavedLists::Reset); Load emptied all but eight of them
	// already.
	SavedLists::Reset(BarrelDebris); // +0x58; 0x67AC70, vtable 0x7F0D3C
	SavedLists::Reset(DropPod); // +0x104; 0x525250, vtable 0x7EB6D4
	SavedLists::Reset(DeadBodies); // +0x120; 0x525250, vtable 0x7EB6D4
	SavedLists::Reset(MetallicDebris); // +0x13C; 0x525250, vtable 0x7EB6D4
	SavedLists::Reset(BridgeExplosions); // +0x158; 0x525250, vtable 0x7EB6D4
	SavedLists::Reset(DamageFireTypes); // +0x2A0; 0x525250, vtable 0x7EB6D4
	SavedLists::Reset(WeatherConClouds); // +0x2BC; 0x525250, vtable 0x7EB6D4
	SavedLists::Reset(WeatherConBolts); // +0x2D8; 0x525250, vtable 0x7EB6D4
	SavedLists::Reset(PrerequisitePower); // +0x358; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(PrerequisiteFactory); // +0x374; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(PrerequisiteBarracks); // +0x390; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(PrerequisiteRadar); // +0x3AC; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(PrerequisiteTech); // +0x3C8; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(PrerequisiteProc); // +0x3E4; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(RadarEventSuppressionDistances); // +0x43C; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(RadarEventVisibilityDurations); // +0x458; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(RadarEventDurations); // +0x474; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(ExplosiveVoxelDebris); // +0x600; 0x67AC70, vtable 0x7F0D3C
	SavedLists::Reset(IceCrackSounds); // +0x648; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(CreditTicks); // +0x6CC; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(LightningSounds); // +0x734; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(Scorches); // +0x7C4; 0x67AFF0, vtable 0x7F0D1C
	SavedLists::Reset(Scorches1); // +0x7E0; 0x67AFF0, vtable 0x7F0D1C
	SavedLists::Reset(Scorches2); // +0x7FC; 0x67AFF0, vtable 0x7F0D1C
	SavedLists::Reset(Scorches3); // +0x818; 0x67AFF0, vtable 0x7F0D1C
	SavedLists::Reset(Scorches4); // +0x834; 0x67AFF0, vtable 0x7F0D1C
	SavedLists::Reset(RepairBay); // +0x850; 0x5AC900, vtable 0x7ED90C
	SavedLists::Reset(Shipyard); // +0x880; 0x5AC900, vtable 0x7ED90C
	SavedLists::Reset(BuildConst); // +0x8AC; 0x5AC900, vtable 0x7ED90C
	SavedLists::Reset(BuildPower); // +0x8C8; 0x5AC900, vtable 0x7ED90C
	SavedLists::Reset(BuildRefinery); // +0x8E4; 0x5AC900, vtable 0x7ED90C
	SavedLists::Reset(BuildBarracks); // +0x900; 0x5AC900, vtable 0x7ED90C
	SavedLists::Reset(BuildTech); // +0x91C; 0x5AC900, vtable 0x7ED90C
	SavedLists::Reset(BuildWeapons); // +0x938; 0x5AC900, vtable 0x7ED90C
	SavedLists::Reset(AlliedBaseDefenses); // +0x954; 0x5AC900, vtable 0x7ED90C
	SavedLists::Reset(SovietBaseDefenses); // +0x970; 0x5AC900, vtable 0x7ED90C
	SavedLists::Reset(ThirdBaseDefenses); // +0x98C; 0x5AC900, vtable 0x7ED90C
	SavedLists::Reset(AIForcePredictionFudge); // +0x9A8; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(BuildDefense); // +0x9C4; 0x5AC900, vtable 0x7ED90C
	SavedLists::Reset(BuildPDefense); // +0x9E0; 0x5AC900, vtable 0x7ED90C
	SavedLists::Reset(BuildAA); // +0x9FC; 0x5AC900, vtable 0x7ED90C
	SavedLists::Reset(BuildHelipad); // +0xA18; 0x5AC900, vtable 0x7ED90C
	SavedLists::Reset(BuildRadar); // +0xA34; 0x5AC900, vtable 0x7ED90C
	SavedLists::Reset(ConcreteWalls); // +0xA50; 0x5AC900, vtable 0x7ED90C
	SavedLists::Reset(NSGates); // +0xA6C; 0x5AC900, vtable 0x7ED90C
	SavedLists::Reset(EWGates); // +0xA88; 0x5AC900, vtable 0x7ED90C
	SavedLists::Reset(BuildNavalYard); // +0xAA4; 0x5AC900, vtable 0x7ED90C
	SavedLists::Reset(BuildDummy); // +0xAC0; 0x5AC900, vtable 0x7ED90C
	SavedLists::Reset(NeutralTechBuildings); // +0xADC; 0x5AC900, vtable 0x7ED90C
	SavedLists::Reset(BaseUnit); // +0xB20; 0x513190, vtable 0x7EABE8
	SavedLists::Reset(HarvesterUnit); // +0xB3C; 0x513190, vtable 0x7EABE8
	SavedLists::Reset(PadAircraft); // +0xB58; 0x513560, vtable 0x7EABC8
	SavedLists::Reset(OnFire); // +0xB74; 0x525250, vtable 0x7EB6D4
	SavedLists::Reset(TreeFire); // +0xB90; 0x525250, vtable 0x7EB6D4
	SavedLists::Reset(SplashList); // +0xBC0; 0x525250, vtable 0x7EB6D4
	SavedLists::Reset(AmerParaDropInf); // +0xC04; 0x512DC0, vtable 0x7EAC08
	SavedLists::Reset(AmerParaDropNum); // +0xC20; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(AllyParaDropInf); // +0xC3C; 0x512DC0, vtable 0x7EAC08
	SavedLists::Reset(AllyParaDropNum); // +0xC58; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(SovParaDropInf); // +0xC74; 0x512DC0, vtable 0x7EAC08
	SavedLists::Reset(SovParaDropNum); // +0xC90; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(YuriParaDropInf); // +0xCAC; 0x512DC0, vtable 0x7EAC08
	SavedLists::Reset(YuriParaDropNum); // +0xCC8; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(AnimToInfantry); // +0xCE4; 0x512DC0, vtable 0x7EAC08
	SavedLists::Reset(SecretInfantry); // +0xD00; 0x512DC0, vtable 0x7EAC08
	SavedLists::Reset(SecretUnits); // +0xD1C; 0x513190, vtable 0x7EABE8
	SavedLists::Reset(SecretBuildings); // +0xD38; 0x5AC900, vtable 0x7ED90C
	SavedLists::Reset(AlliedBaseDefenseCounts); // +0xD80; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(SovietBaseDefenseCounts); // +0xD9C; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(ThirdBaseDefenseCounts); // +0xDB8; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(AIPickWallDefensePercent); // +0xDD4; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(DisabledDisguiseDetectionPercent); // +0xE10; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(AIAutoDeployFrameDelay); // +0xE2C; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(AICaptureNormal); // +0xE4C; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(AICaptureWounded); // +0xE68; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(AICaptureLowPower); // +0xE84; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(AICaptureLowMoney); // +0xEA0; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(AISuperDefenseProbability); // +0xEC4; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(OverloadCount); // +0xEE8; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(OverloadDamage); // +0xF04; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(OverloadFrames); // +0xF20; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(DefaultMirageDisguises); // +0xFF8; 0x67B370, vtable 0x7F0CFC
	SavedLists::Reset(TeamDelays); // +0x1158; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(AIHateDelays); // +0x1174; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(AIIonCannonConYardValue); // +0x1194; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(AIIonCannonWarFactoryValue); // +0x11B0; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(AIIonCannonPowerValue); // +0x11CC; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(AIIonCannonTechCenterValue); // +0x11E8; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(AIIonCannonEngineerValue); // +0x1204; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(AIIonCannonThiefValue); // +0x1220; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(AIIonCannonHarvesterValue); // +0x123C; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(AIIonCannonMCVValue); // +0x1258; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(AIIonCannonAPCValue); // +0x1274; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(AIIonCannonBaseDefenseValue); // +0x1290; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(AIIonCannonPlugValue); // +0x12AC; 0x477DB0, vtable 0x7E4DD8
	SavedLists::Reset(AIIonCannonHelipadValue); // +0x12C8; 0x67A4F0
	SavedLists::Reset(AIIonCannonTempleValue); // +0x12E4; 0x67A4F0
	SavedLists::Reset(MultiplayerAICM); // +0x1304; 0x67A4F0
	SavedLists::Reset(AIVirtualPurifiers); // +0x1320; 0x67A4F0
	SavedLists::Reset(AISlaveMinerNumber); // +0x133C; 0x67A4F0
	SavedLists::Reset(HarvestersPerRefinery); // +0x1358; 0x67A4F0
	SavedLists::Reset(AIExtraRefineries); // +0x1374; 0x67A4F0
	SavedLists::Reset(MinimumAIDefensiveTeams); // +0x1390; 0x67A4F0
	SavedLists::Reset(MaximumAIDefensiveTeams); // +0x13AC; 0x67A4F0
	SavedLists::Reset(TotalAITeamCap); // +0x13C8; 0x67A4F0
	SavedLists::Reset(FillEarliestTeamProbability); // +0x13F0; 0x67A4F0
	// The ColorStruct constructor (0x4B9BD0) zeroes LocalRadarColor, which
	// Load does not read again (quirk kept: a loaded game's is black), and
	// the 16 ColorAdd colours through the array constructor iterator
	// (0x4068F0; 16 of 3 bytes), which Load reads after the lists.
	LocalRadarColor = ColorStruct{0, 0, 0}; // +0x1860
	for (ColorStruct & color : ColorAdd) {  // +0x1874
		color = ColorStruct{0, 0, 0};
	}
}

// gamemd 0x675210 RulesClass::Load(IStream *) (?)
void RulesClass::Load(IStream * stream)
{
	// Slot 3 (Clear) on 98 of the lists, in this order; BarrelDebris and
	// the seven animation lists are left as they are (their storage is
	// lost under the image in the original; here ConstructNoInit frees it).
	AIIonCannonConYardValue.Clear(); // +0x1194
	AIIonCannonWarFactoryValue.Clear(); // +0x11B0
	AIIonCannonPowerValue.Clear(); // +0x11CC
	AIIonCannonTechCenterValue.Clear(); // +0x11E8
	AIIonCannonEngineerValue.Clear(); // +0x1204
	AIIonCannonThiefValue.Clear(); // +0x1220
	AIIonCannonHarvesterValue.Clear(); // +0x123C
	AIIonCannonMCVValue.Clear(); // +0x1258
	AIIonCannonAPCValue.Clear(); // +0x1274
	AIIonCannonBaseDefenseValue.Clear(); // +0x1290
	AIIonCannonPlugValue.Clear(); // +0x12AC
	AIIonCannonHelipadValue.Clear(); // +0x12C8
	AIIonCannonTempleValue.Clear(); // +0x12E4
	FillEarliestTeamProbability.Clear(); // +0x13F0
	TeamDelays.Clear(); // +0x1158
	AIForcePredictionFudge.Clear(); // +0x9A8
	AlliedBaseDefenseCounts.Clear(); // +0xD80
	SovietBaseDefenseCounts.Clear(); // +0xD9C
	ThirdBaseDefenseCounts.Clear(); // +0xDB8
	OverloadCount.Clear(); // +0xEE8
	OverloadDamage.Clear(); // +0xF04
	OverloadFrames.Clear(); // +0xF20
	DisabledDisguiseDetectionPercent.Clear(); // +0xE10
	AISuperDefenseProbability.Clear(); // +0xEC4
	AIAutoDeployFrameDelay.Clear(); // +0xE2C
	AIPickWallDefensePercent.Clear(); // +0xDD4
	MinimumAIDefensiveTeams.Clear(); // +0x1390
	MaximumAIDefensiveTeams.Clear(); // +0x13AC
	AICaptureNormal.Clear(); // +0xE4C
	AICaptureWounded.Clear(); // +0xE68
	AICaptureLowPower.Clear(); // +0xE84
	AICaptureLowMoney.Clear(); // +0xEA0
	MultiplayerAICM.Clear(); // +0x1304
	AIVirtualPurifiers.Clear(); // +0x1320
	AISlaveMinerNumber.Clear(); // +0x133C
	HarvestersPerRefinery.Clear(); // +0x1358
	AIExtraRefineries.Clear(); // +0x1374
	TotalAITeamCap.Clear(); // +0x13C8
	AIHateDelays.Clear(); // +0x1174
	RadarEventSuppressionDistances.Clear(); // +0x43C
	RadarEventVisibilityDurations.Clear(); // +0x458
	RadarEventDurations.Clear(); // +0x474
	ExplosiveVoxelDebris.Clear(); // +0x600
	PrerequisitePower.Clear(); // +0x358
	PrerequisiteFactory.Clear(); // +0x374
	PrerequisiteBarracks.Clear(); // +0x390
	PrerequisiteRadar.Clear(); // +0x3AC
	PrerequisiteTech.Clear(); // +0x3C8
	PrerequisiteProc.Clear(); // +0x3E4
	CreditTicks.Clear(); // +0x6CC
	LightningSounds.Clear(); // +0x734
	Scorches.Clear(); // +0x7C4
	Scorches1.Clear(); // +0x7E0
	Scorches2.Clear(); // +0x7FC
	Scorches3.Clear(); // +0x818
	Scorches4.Clear(); // +0x834
	RepairBay.Clear(); // +0x850
	Shipyard.Clear(); // +0x880
	BuildConst.Clear(); // +0x8AC
	BuildPower.Clear(); // +0x8C8
	BuildRefinery.Clear(); // +0x8E4
	BuildBarracks.Clear(); // +0x900
	BuildTech.Clear(); // +0x91C
	BuildWeapons.Clear(); // +0x938
	AlliedBaseDefenses.Clear(); // +0x954
	SovietBaseDefenses.Clear(); // +0x970
	ThirdBaseDefenses.Clear(); // +0x98C
	BuildDefense.Clear(); // +0x9C4
	BuildPDefense.Clear(); // +0x9E0
	BuildAA.Clear(); // +0x9FC
	BuildHelipad.Clear(); // +0xA18
	BuildRadar.Clear(); // +0xA34
	ConcreteWalls.Clear(); // +0xA50
	NSGates.Clear(); // +0xA6C
	EWGates.Clear(); // +0xA88
	BuildNavalYard.Clear(); // +0xAA4
	BuildDummy.Clear(); // +0xAC0
	NeutralTechBuildings.Clear(); // +0xADC
	PadAircraft.Clear(); // +0xB58
	OnFire.Clear(); // +0xB74
	TreeFire.Clear(); // +0xB90
	SplashList.Clear(); // +0xBC0
	BaseUnit.Clear(); // +0xB20
	DefaultMirageDisguises.Clear(); // +0xFF8
	HarvesterUnit.Clear(); // +0xB3C
	SecretInfantry.Clear(); // +0xD00
	SecretUnits.Clear(); // +0xD1C
	SecretBuildings.Clear(); // +0xD38
	IceCrackSounds.Clear(); // +0x648
	AmerParaDropInf.Clear(); // +0xC04
	AmerParaDropNum.Clear(); // +0xC20
	AllyParaDropInf.Clear(); // +0xC3C
	AllyParaDropNum.Clear(); // +0xC58
	SovParaDropInf.Clear(); // +0xC74
	SovParaDropNum.Clear(); // +0xC90
	YuriParaDropInf.Clear(); // +0xCAC
	YuriParaDropNum.Clear(); // +0xCC8
	AnimToInfantry.Clear(); // +0xCE4

	// The image over the object; its answer is not looked at. After a
	// failed read the fields keep what they had (the image starts as the
	// object's own).
	std::vector<unsigned char> image(ImageSize, 0);
	Pack_Image(image.data());
	stream->Read(image.data(), ImageSize, nullptr); // slot +0x0C
	Unpack_Image(image.data());
	ConstructNoInit(); // 0x664D20

	// Each list made again (its TypeList constructor) and read; the
	// entries go in through the list's AddItem.
	SavedLists::Reader reader(stream);
	SavedLists::Reset(AIIonCannonConYardValue); // +0x1194; 0x67A4F0
	reader.Read(AIIonCannonConYardValue); // 0x477EC0
	SavedLists::Reset(AIIonCannonWarFactoryValue); // +0x11B0; 0x67A4F0
	reader.Read(AIIonCannonWarFactoryValue); // 0x477EC0
	SavedLists::Reset(AIIonCannonPowerValue); // +0x11CC; 0x67A4F0
	reader.Read(AIIonCannonPowerValue); // 0x477EC0
	SavedLists::Reset(AIIonCannonTechCenterValue); // +0x11E8; 0x67A4F0
	reader.Read(AIIonCannonTechCenterValue); // 0x477EC0
	SavedLists::Reset(AIIonCannonEngineerValue); // +0x1204; 0x67A4F0
	reader.Read(AIIonCannonEngineerValue); // 0x477EC0
	SavedLists::Reset(AIIonCannonThiefValue); // +0x1220; 0x67A4F0
	reader.Read(AIIonCannonThiefValue); // 0x477EC0
	SavedLists::Reset(AIIonCannonHarvesterValue); // +0x123C; 0x67A4F0
	reader.Read(AIIonCannonHarvesterValue); // 0x477EC0
	SavedLists::Reset(AIIonCannonMCVValue); // +0x1258; 0x67A4F0
	reader.Read(AIIonCannonMCVValue); // 0x477EC0
	SavedLists::Reset(AIIonCannonAPCValue); // +0x1274; 0x67A4F0
	reader.Read(AIIonCannonAPCValue); // 0x477EC0
	SavedLists::Reset(AIIonCannonBaseDefenseValue); // +0x1290; 0x67A4F0
	reader.Read(AIIonCannonBaseDefenseValue); // 0x477EC0
	SavedLists::Reset(AIIonCannonPlugValue); // +0x12AC; 0x67A4F0
	reader.Read(AIIonCannonPlugValue); // 0x477EC0
	SavedLists::Reset(AIIonCannonHelipadValue); // +0x12C8; 0x67A4F0
	reader.Read(AIIonCannonHelipadValue); // 0x477EC0
	SavedLists::Reset(AIIonCannonTempleValue); // +0x12E4; 0x67A4F0
	reader.Read(AIIonCannonTempleValue); // 0x477EC0
	SavedLists::Reset(FillEarliestTeamProbability); // +0x13F0; 0x67A4F0
	reader.Read(FillEarliestTeamProbability); // 0x477EC0
	SavedLists::Reset(TeamDelays); // +0x1158; 0x67A4F0
	reader.Read(TeamDelays); // 0x477EC0
	SavedLists::Reset(AIForcePredictionFudge); // +0x9A8; 0x67A4F0
	reader.Read(AIForcePredictionFudge); // 0x477EC0
	SavedLists::Reset(AlliedBaseDefenseCounts); // +0xD80; 0x67A4F0
	reader.Read(AlliedBaseDefenseCounts); // 0x477EC0
	SavedLists::Reset(SovietBaseDefenseCounts); // +0xD9C; 0x67A4F0
	reader.Read(SovietBaseDefenseCounts); // 0x477EC0
	SavedLists::Reset(ThirdBaseDefenseCounts); // +0xDB8; 0x67A4F0
	reader.Read(ThirdBaseDefenseCounts); // 0x477EC0
	SavedLists::Reset(OverloadCount); // +0xEE8; 0x67A4F0
	reader.Read(OverloadCount); // 0x477EC0
	SavedLists::Reset(OverloadDamage); // +0xF04; 0x67A4F0
	reader.Read(OverloadDamage); // 0x477EC0
	SavedLists::Reset(OverloadFrames); // +0xF20; 0x67A4F0
	reader.Read(OverloadFrames); // 0x477EC0
	SavedLists::Reset(DisabledDisguiseDetectionPercent); // +0xE10; 0x67A4F0
	reader.Read(DisabledDisguiseDetectionPercent); // 0x477EC0
	SavedLists::Reset(AISuperDefenseProbability); // +0xEC4; 0x67A4F0
	reader.Read(AISuperDefenseProbability); // 0x477EC0
	SavedLists::Reset(AIAutoDeployFrameDelay); // +0xE2C; 0x67A4F0
	reader.Read(AIAutoDeployFrameDelay); // 0x477EC0
	SavedLists::Reset(AIPickWallDefensePercent); // +0xDD4; 0x67A4F0
	reader.Read(AIPickWallDefensePercent); // 0x477EC0
	SavedLists::Reset(MinimumAIDefensiveTeams); // +0x1390; 0x67A4F0
	reader.Read(MinimumAIDefensiveTeams); // 0x477EC0
	SavedLists::Reset(MaximumAIDefensiveTeams); // +0x13AC; 0x67A4F0
	reader.Read(MaximumAIDefensiveTeams); // 0x477EC0
	SavedLists::Reset(AICaptureNormal); // +0xE4C; 0x67A4F0
	reader.Read(AICaptureNormal); // 0x477EC0
	SavedLists::Reset(AICaptureWounded); // +0xE68; 0x67A4F0
	reader.Read(AICaptureWounded); // 0x477EC0
	SavedLists::Reset(AICaptureLowPower); // +0xE84; 0x67A4F0
	reader.Read(AICaptureLowPower); // 0x477EC0
	SavedLists::Reset(AICaptureLowMoney); // +0xEA0; 0x67A4F0
	reader.Read(AICaptureLowMoney); // 0x477EC0
	SavedLists::Reset(MultiplayerAICM); // +0x1304; 0x67A4F0
	reader.Read(MultiplayerAICM); // 0x477EC0
	SavedLists::Reset(AIVirtualPurifiers); // +0x1320; 0x67A4F0
	reader.Read(AIVirtualPurifiers); // 0x477EC0
	SavedLists::Reset(AISlaveMinerNumber); // +0x133C; 0x67A4F0
	reader.Read(AISlaveMinerNumber); // 0x477EC0
	SavedLists::Reset(HarvestersPerRefinery); // +0x1358; 0x67A4F0
	reader.Read(HarvestersPerRefinery); // 0x477EC0
	SavedLists::Reset(AIExtraRefineries); // +0x1374; 0x67A4F0
	reader.Read(AIExtraRefineries); // 0x477EC0
	SavedLists::Reset(TotalAITeamCap); // +0x13C8; 0x67A4F0
	reader.Read(TotalAITeamCap); // 0x477EC0
	SavedLists::Reset(AIHateDelays); // +0x1174; 0x67A4F0
	reader.Read(AIHateDelays); // 0x477EC0
	SavedLists::Reset(RadarEventSuppressionDistances); // +0x43C; 0x67A4F0
	reader.Read(RadarEventSuppressionDistances); // 0x477EC0
	SavedLists::Reset(RadarEventVisibilityDurations); // +0x458; 0x67A4F0
	reader.Read(RadarEventVisibilityDurations); // 0x477EC0
	SavedLists::Reset(RadarEventDurations); // +0x474; 0x67A4F0
	reader.Read(RadarEventDurations); // 0x477EC0
	SavedLists::Reset(BarrelDebris); // +0x58; 0x67A390
	reader.Read(BarrelDebris); // 0x67AD80
	SavedLists::Reset(ExplosiveVoxelDebris); // +0x600; 0x67A390
	reader.Read(ExplosiveVoxelDebris); // 0x67AD80
	SavedLists::Reset(PrerequisitePower); // +0x358; 0x67A4F0
	reader.Read(PrerequisitePower); // 0x477EC0
	SavedLists::Reset(PrerequisiteFactory); // +0x374; 0x67A4F0
	reader.Read(PrerequisiteFactory); // 0x477EC0
	SavedLists::Reset(PrerequisiteBarracks); // +0x390; 0x67A4F0
	reader.Read(PrerequisiteBarracks); // 0x477EC0
	SavedLists::Reset(PrerequisiteRadar); // +0x3AC; 0x67A4F0
	reader.Read(PrerequisiteRadar); // 0x477EC0
	SavedLists::Reset(PrerequisiteTech); // +0x3C8; 0x67A4F0
	reader.Read(PrerequisiteTech); // 0x477EC0
	SavedLists::Reset(PrerequisiteProc); // +0x3E4; 0x67A4F0
	reader.Read(PrerequisiteProc); // 0x477EC0
	SavedLists::Reset(CreditTicks); // +0x6CC; 0x67A4F0
	reader.Read(CreditTicks); // 0x477EC0
	SavedLists::Reset(LightningSounds); // +0x734; 0x67A4F0
	reader.Read(LightningSounds); // 0x477EC0
	SavedLists::Reset(Scorches); // +0x7C4; 0x67A600
	reader.Read(Scorches); // 0x67B100
	SavedLists::Reset(Scorches1); // +0x7E0; 0x67A600
	reader.Read(Scorches1); // 0x67B100
	SavedLists::Reset(Scorches2); // +0x7FC; 0x67A600
	reader.Read(Scorches2); // 0x67B100
	SavedLists::Reset(Scorches3); // +0x818; 0x67A600
	reader.Read(Scorches3); // 0x67B100
	SavedLists::Reset(Scorches4); // +0x834; 0x67A600
	reader.Read(Scorches4); // 0x67B100
	SavedLists::Reset(RepairBay); // +0x850; 0x5AC400
	reader.Read(RepairBay); // 0x5AD7D0
	SavedLists::Reset(Shipyard); // +0x880; 0x5AC400
	reader.Read(Shipyard); // 0x5AD7D0
	SavedLists::Reset(BuildConst); // +0x8AC; 0x5AC400
	reader.Read(BuildConst); // 0x5AD7D0
	SavedLists::Reset(BuildPower); // +0x8C8; 0x5AC400
	reader.Read(BuildPower); // 0x5AD7D0
	SavedLists::Reset(BuildRefinery); // +0x8E4; 0x5AC400
	reader.Read(BuildRefinery); // 0x5AD7D0
	SavedLists::Reset(BuildBarracks); // +0x900; 0x5AC400
	reader.Read(BuildBarracks); // 0x5AD7D0
	SavedLists::Reset(BuildTech); // +0x91C; 0x5AC400
	reader.Read(BuildTech); // 0x5AD7D0
	SavedLists::Reset(BuildWeapons); // +0x938; 0x5AC400
	reader.Read(BuildWeapons); // 0x5AD7D0
	SavedLists::Reset(AlliedBaseDefenses); // +0x954; 0x5AC400
	reader.Read(AlliedBaseDefenses); // 0x5AD7D0
	SavedLists::Reset(SovietBaseDefenses); // +0x970; 0x5AC400
	reader.Read(SovietBaseDefenses); // 0x5AD7D0
	SavedLists::Reset(ThirdBaseDefenses); // +0x98C; 0x5AC400
	reader.Read(ThirdBaseDefenses); // 0x5AD7D0
	SavedLists::Reset(BuildDefense); // +0x9C4; 0x5AC400
	reader.Read(BuildDefense); // 0x5AD7D0
	SavedLists::Reset(BuildPDefense); // +0x9E0; 0x5AC400
	reader.Read(BuildPDefense); // 0x5AD7D0
	SavedLists::Reset(BuildAA); // +0x9FC; 0x5AC400
	reader.Read(BuildAA); // 0x5AD7D0
	SavedLists::Reset(BuildHelipad); // +0xA18; 0x5AC400
	reader.Read(BuildHelipad); // 0x5AD7D0
	SavedLists::Reset(BuildRadar); // +0xA34; 0x5AC400
	reader.Read(BuildRadar); // 0x5AD7D0
	SavedLists::Reset(ConcreteWalls); // +0xA50; 0x5AC400
	reader.Read(ConcreteWalls); // 0x5AD7D0
	SavedLists::Reset(NSGates); // +0xA6C; 0x5AC400
	reader.Read(NSGates); // 0x5AD7D0
	SavedLists::Reset(EWGates); // +0xA88; 0x5AC400
	reader.Read(EWGates); // 0x5AD7D0
	SavedLists::Reset(BuildNavalYard); // +0xAA4; 0x5AC400
	reader.Read(BuildNavalYard); // 0x5AD7D0
	SavedLists::Reset(BuildDummy); // +0xAC0; 0x5AC400
	reader.Read(BuildDummy); // 0x5AD7D0
	SavedLists::Reset(NeutralTechBuildings); // +0xADC; 0x5AC400
	reader.Read(NeutralTechBuildings); // 0x5AD7D0
	SavedLists::Reset(PadAircraft); // +0xB58; 0x512960
	reader.Read(PadAircraft); // 0x5136C0
	SavedLists::Reset(OnFire); // +0xB74; 0x67A470
	reader.Read(OnFire); // 0x5253B0
	SavedLists::Reset(TreeFire); // +0xB90; 0x67A470
	reader.Read(TreeFire); // 0x5253B0
	SavedLists::Reset(SplashList); // +0xBC0; 0x67A470
	reader.Read(SplashList); // 0x5253B0
	SavedLists::Reset(BaseUnit); // +0xB20; 0x67A740
	reader.Read(BaseUnit); // 0x5132F0
	SavedLists::Reset(DefaultMirageDisguises); // +0xFF8; 0x67A8B0
	reader.Read(DefaultMirageDisguises); // 0x67B480
	SavedLists::Reset(HarvesterUnit); // +0xB3C; 0x67A740
	reader.Read(HarvesterUnit); // 0x5132F0
	SavedLists::Reset(SecretInfantry); // +0xD00; 0x67A820
	reader.Read(SecretInfantry); // 0x512F20
	SavedLists::Reset(SecretUnits); // +0xD1C; 0x67A740
	reader.Read(SecretUnits); // 0x5132F0
	SavedLists::Reset(SecretBuildings); // +0xD38; 0x5AC400
	reader.Read(SecretBuildings); // 0x5AD7D0
	SavedLists::Reset(DeadBodies); // +0x120; 0x67A470
	reader.Read(DeadBodies); // 0x5253B0
	SavedLists::Reset(DropPod); // +0x104; 0x67A470
	reader.Read(DropPod); // 0x5253B0
	SavedLists::Reset(MetallicDebris); // +0x13C; 0x67A470
	reader.Read(MetallicDebris); // 0x5253B0
	SavedLists::Reset(BridgeExplosions); // +0x158; 0x67A470
	reader.Read(BridgeExplosions); // 0x5253B0
	SavedLists::Reset(IceCrackSounds); // +0x648; 0x67A4F0
	reader.Read(IceCrackSounds); // 0x477EC0
	SavedLists::Reset(AmerParaDropInf); // +0xC04; 0x67A820
	reader.Read(AmerParaDropInf); // 0x512F20
	SavedLists::Reset(AmerParaDropNum); // +0xC20; 0x67A4F0
	reader.Read(AmerParaDropNum); // 0x477EC0
	SavedLists::Reset(AllyParaDropInf); // +0xC3C; 0x67A820
	reader.Read(AllyParaDropInf); // 0x512F20
	SavedLists::Reset(AllyParaDropNum); // +0xC58; 0x67A4F0
	reader.Read(AllyParaDropNum); // 0x477EC0
	SavedLists::Reset(SovParaDropInf); // +0xC74; 0x67A820
	reader.Read(SovParaDropInf); // 0x512F20
	SavedLists::Reset(SovParaDropNum); // +0xC90; 0x67A4F0
	reader.Read(SovParaDropNum); // 0x477EC0
	SavedLists::Reset(YuriParaDropInf); // +0xCAC; 0x67A820
	reader.Read(YuriParaDropInf); // 0x512F20
	SavedLists::Reset(YuriParaDropNum); // +0xCC8; 0x67A4F0
	reader.Read(YuriParaDropNum); // 0x477EC0
	SavedLists::Reset(AnimToInfantry); // +0xCE4; 0x67A820
	reader.Read(AnimToInfantry); // 0x512F20
	SavedLists::Reset(DamageFireTypes); // +0x2A0; 0x67A470
	reader.Read(DamageFireTypes); // 0x5253B0
	SavedLists::Reset(WeatherConClouds); // +0x2BC; 0x67A470
	reader.Read(WeatherConClouds); // 0x5253B0
	SavedLists::Reset(WeatherConBolts); // +0x2D8; 0x67A470
	reader.Read(WeatherConBolts); // 0x5253B0

	// The 16 colours at +0x1874, three bytes apart.
	for (ColorStruct & color : ColorAdd) {
		Load_Color(stream, color); // 0x661510
	}

	// The pointer fields, in this order, then the shapes and the lists'
	// entries.
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&NukeWarhead)); // +0xF8C
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&MutateWarhead)); // +0xF98
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&MutateExplosionWarhead)); // +0xF9C
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&FlameDamage)); // +0xF84
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&FlameDamage2)); // +0xF88
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&LargeVisceroid)); // +0x10
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&SmallVisceroid)); // +0x14
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&DropPodWeapon)); // +0x5A4
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&EMPulseWarhead)); // +0xFA0
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&C4Warhead)); // +0xFA8
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&CrushWarhead)); // +0xFAC
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&V3Warhead)); // +0xFB0
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&DMislWarhead)); // +0xFB4
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&V3EliteWarhead)); // +0xFB8
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&DMislEliteWarhead)); // +0xFBC
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&CMislWarhead)); // +0xFC0
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&CMislEliteWarhead)); // +0xFC4
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&V3Rocket.Type)); // +0x4E0
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&DMisl.Type)); // +0x514
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&CMisl.Type)); // +0x548
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&PrismType)); // +0x498
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&IvanWarhead)); // +0xFC8
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&DeathWeapon)); // +0xFDC
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&IonCannonWarhead)); // +0xFF0
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&DefaultLargeGreySmokeSystem)); // +0x1018
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&DefaultSmallGreySmokeSystem)); // +0x101C
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&DefaultSparkSystem)); // +0x1020
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&DefaultLargeRedSmokeSystem)); // +0x1024
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&DefaultSmallRedSmokeSystem)); // +0x1028
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&DefaultDebrisSmokeSystem)); // +0x102C
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&DefaultFireStreamSystem)); // +0x1030
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&DefaultTestParticleSystem)); // +0x1034
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&DefaultRepairParticleSystem)); // +0x1038
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&VeinholeTypeClass)); // +0xFF4
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&WeatherConBoltExplosion)); // +0x2F4
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&DominatorFirstAnim)); // +0x2FC
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&DominatorSecondAnim)); // +0x300
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&DrainAnimationType)); // +0x31C
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&ControlledAnimationType)); // +0x320
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&PermaControlledAnimationType)); // +0x324
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Smoke)); // +0xBAC
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Smoke_)); // +0xBB0
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&MoveFlash)); // +0xBB4
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&BombParachute)); // +0xBB8
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Parachute)); // +0xBBC
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&SmallFire)); // +0xBDC
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&LargeFire)); // +0xBE0
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&DropZoneAnim)); // +0x147C
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&UnitCrateType)); // +0x1148
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Paratrooper)); // +0xBE4
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&AlliedDisguise)); // +0xD58
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&SovietDisguise)); // +0xD5C
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&ThirdDisguise)); // +0xD60
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Technician)); // +0xF6C
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Engineer)); // +0xF70
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Pilot)); // +0xF74
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&AlliedCrew)); // +0xF78
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&SovietCrew)); // +0xF7C
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&ThirdCrew)); // +0xF80
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&GDIGateOne)); // +0x86C
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&GDIGateTwo)); // +0x870
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&NodGateOne)); // +0x874
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&NodGateTwo)); // +0x878
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&WallTower)); // +0x87C
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&GDIPowerPlant)); // +0x89C
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&NodRegularPower)); // +0x8A0
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&NodAdvancedPower)); // +0x8A4
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&ThirdPowerPlant)); // +0x8A8
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&PrerequisiteProcAlternate)); // +0x400
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&NukeProjectile)); // +0xF90
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&NukeDown)); // +0xF94
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&EMPulseProjectile)); // +0xFA4
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&TireVoxelDebris)); // +0x61C
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&ScrapVoxelDebris)); // +0x620
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&AtmosphereEntry)); // +0x354
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&InfantryExplode)); // +0x9C
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&IonBlast)); // +0x298
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&ChronoBeam)); // +0x334
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&ChronoBlast)); // +0x328
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&ChronoBlastDest)); // +0x32C
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&ChronoPlacement)); // +0x330
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&IonBeam)); // +0x29C
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&WarpIn)); // +0x338
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&WarpOut)); // +0x33C
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&WarpAway)); // +0x340
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&ChronoSparkle1)); // +0x344
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&IronCurtainInvokeAnim)); // +0x348
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&ForceShieldInvokeAnim)); // +0x34C
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&WeaponNullifyAnim)); // +0x350
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Dig)); // +0x294
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&EMPulseSparkles)); // +0x17F4
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Wake)); // +0x94
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&OreTwinkle)); // +0x1870
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&FlamingInfantry)); // +0xA0
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&NukeTakeOff)); // +0x98
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&InfantryHeadPop)); // +0xA4
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&InfantryNuked)); // +0xA8
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&InfantryVirus)); // +0xAC
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&InfantryBrute)); // +0xB0
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&InfantryMutate)); // +0xB4
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Behind)); // +0xB8
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&VeinAttack)); // +0xE8
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&BarrelExplode)); // +0x54
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&BarrelParticle)); // +0x74
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&DropPodPuff)); // +0x4C
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&LightningWarhead)); // +0x17B4
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&DominatorWarhead)); // +0x2F8
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&RadSiteWarhead)); // +0x1834
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&WoodCrateImg)); // +0xF8
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&CrateImg)); // +0xFC
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&WaterCrateImg)); // +0x100
	BOMBCURS_SHP = static_cast<SHPStruct *>(MixFileClass::Retrieve("BOMBCURS.SHP", false)); // 0x5B40B0; 0x83B0F0; +0xFE0
	CHRONOSK_SHP = static_cast<SHPStruct *>(MixFileClass::Retrieve("CHRONOSK.SHP", false)); // 0x83B0E0; +0xFE4
	Swizzle_List(BarrelDebris); // +0x58
	Swizzle_List(OnFire); // +0xB74
	Swizzle_List(TreeFire); // +0xB90
	Swizzle_List(SplashList); // +0xBC0
	Swizzle_List(Scorches); // +0x7C4
	Swizzle_List(Scorches1); // +0x7E0
	Swizzle_List(Scorches2); // +0x7FC
	Swizzle_List(Scorches3); // +0x818
	Swizzle_List(Scorches4); // +0x834
	Swizzle_List(BaseUnit); // +0xB20
	Swizzle_List(DefaultMirageDisguises); // +0xFF8
	Swizzle_List(HarvesterUnit); // +0xB3C
	Swizzle_List(SecretInfantry); // +0xD00
	Swizzle_List(SecretUnits); // +0xD1C
	Swizzle_List(SecretBuildings); // +0xD38
	Swizzle_List(RepairBay); // +0x850
	Swizzle_List(Shipyard); // +0x880
	Swizzle_List(BuildConst); // +0x8AC
	Swizzle_List(BuildPower); // +0x8C8
	Swizzle_List(BuildRefinery); // +0x8E4
	Swizzle_List(BuildBarracks); // +0x900
	Swizzle_List(BuildTech); // +0x91C
	Swizzle_List(BuildWeapons); // +0x938
	Swizzle_List(AlliedBaseDefenses); // +0x954
	Swizzle_List(SovietBaseDefenses); // +0x970
	Swizzle_List(ThirdBaseDefenses); // +0x98C
	Swizzle_List(BuildDefense); // +0x9C4
	Swizzle_List(BuildPDefense); // +0x9E0
	Swizzle_List(BuildAA); // +0x9FC
	Swizzle_List(BuildHelipad); // +0xA18
	Swizzle_List(BuildRadar); // +0xA34
	Swizzle_List(ConcreteWalls); // +0xA50
	Swizzle_List(NSGates); // +0xA6C
	Swizzle_List(EWGates); // +0xA88
	Swizzle_List(BuildNavalYard); // +0xAA4
	Swizzle_List(BuildDummy); // +0xAC0
	Swizzle_List(NeutralTechBuildings); // +0xADC
	Swizzle_List(PadAircraft); // +0xB58
	Swizzle_List(ExplosiveVoxelDebris); // +0x600
	Swizzle_List(DeadBodies); // +0x120
	Swizzle_List(DropPod); // +0x104
	Swizzle_List(MetallicDebris); // +0x13C
	Swizzle_List(BridgeExplosions); // +0x158
	Swizzle_List(WeatherConClouds); // +0x2BC
	Swizzle_List(WeatherConBolts); // +0x2D8
	Swizzle_List(AmerParaDropInf); // +0xC04
	Swizzle_List(AllyParaDropInf); // +0xC3C
	Swizzle_List(SovParaDropInf); // +0xC74
	Swizzle_List(YuriParaDropInf); // +0xCAC
	Swizzle_List(AnimToInfantry); // +0xCE4
	Swizzle_List(DamageFireTypes); // +0x2A0
}

// The vector functions the loaders hold for TerrainTypeClass const *
// (RulesClass::DefaultMirageDisguises): template bodies of
// runtime/vectorclass.h again.
// gamemd 0x67B370 DynamicVectorClass<TerrainTypeClass const *>::DynamicVectorClass(int, TerrainTypeClass const * *) (as 0x477DB0)
template DynamicVectorClass<TerrainTypeClass const *>::DynamicVectorClass(int, TerrainTypeClass const * *);
// gamemd 0x67B480 DynamicVectorClass<TerrainTypeClass const *>::AddItem(TerrainTypeClass const * const &) (as 0x477EC0)
template bool DynamicVectorClass<TerrainTypeClass const *>::AddItem(TerrainTypeClass const * const &);
