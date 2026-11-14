// RulesClass::Read_AudioVisual (wave 14b, upper range): every key of
// [AudioVisual] read into its field. The keys, their order and their
// fields (by offset) were taken from the disassembly of 0x6691E0 by a
// Python script (/tmp/w14u_tools/avparse.py); the table of values below is
// its output, each value distinct so a key read into the wrong field
// shows. The other expected values by hand: DeployDir 5 of 8 is 160 of
// 256; 3 cells are 768 leptons; the extra lights are kept in thousandths,
// a missing one rounded to whole units (2500 reads its default 2.0); the
// INI's ReadDouble answers 0.3 as the float 0x3E99999A widened, which the
// float store keeps; IceCrackSounds is emptied before it is read; Smoke is
// read twice; +0x16F8 becomes 1.0. The sound lists are read by
// INIClass::ReadSoundList (0x525430): the names found, in order, an
// unknown one passed over; a missing key keeps the field (its own copy is
// the default), IceCrackSounds' emptied first.
// VERIFIES 0x6691E0
#include "animtype/animtypeclass.h"
#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "ini/cciniclass.h"
#include "rules/rulesclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void Is(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

bool Named(AnimTypeClass const * type, char const * name)
{
	return type != nullptr && std::strcmp(type->ID, name) == 0;
}

std::uint32_t Bits(float value)
{
	std::uint32_t bits;
	std::memcpy(&bits, &value, sizeof(bits));
	return bits;
}

struct Key
{
	char const * Name;
	char const * Value;
};

// The Python model's keys, each with a distinct value (sounds AVS<n> in
// the order read, animations AVA<n>).
Key const Keys[] = {
	{"DetailMinFrameRateNormal", "1000"}, {"DetailMinFrameRateMovie", "1001"},
	{"DetailBufferZoneWidth", "1002"}, {"PoseDir", "1003"}, {"DeployDir", "5"}, {"DropPodPuff", "AVA0"},
	{"WaypointAnimationSpeed", "1004"}, {"VeinAttack", "AVA1"}, {"DigSound", "AVS0"},
	{"GUIMainButtonSound", "AVS1"}, {"GUIBuildSound", "AVS2"}, {"GUITabSound", "AVS3"},
	{"GUIOpenSound", "AVS4"}, {"GUICloseSound", "AVS5"}, {"GUIMoveOutSound", "AVS6"},
	{"GUIMoveInSound", "AVS7"}, {"GUIComboOpenSound", "AVS8"}, {"GUIComboCloseSound", "AVS9"},
	{"GUICheckboxSound", "AVS10"}, {"ScoreAnimSound", "AVS11"}, {"CheerSound", "AVS12"},
	{"DefaultChronoSound", "AVS13"}, {"StartPlanningModeSound", "AVS14"}, {"EndPlanningModeSound", "AVS15"},
	{"CrateMoneySound", "AVS16"}, {"CrateRevealSound", "AVS17"}, {"CrateFireSound", "AVS18"},
	{"CrateArmourSound", "AVS19"}, {"CrateSpeedSound", "AVS20"}, {"CrateUnitSound", "AVS21"},
	{"CratePromoteSound", "AVS22"}, {"ImpactWaterSound", "AVS23"}, {"ImpactLandSound", "AVS24"},
	{"SinkingSound", "AVS25"}, {"ChronoInSound", "AVS26"}, {"ChronoOutSound", "AVS27"},
	{"BombTickingSound", "AVS28"}, {"BombAttachSound", "AVS29"}, {"YuriMindControlSound", "AVS30"},
	{"AddPlanningModeCommandSound", "AVS31"}, {"ExecutePlanSound", "AVS32"}, {"PlaceBeaconSound", "AVS33"},
	{"BuildingGarrisonedSound", "AVS34"}, {"BuildingAbandonedSound", "AVS35"},
	{"BuildingRepairedSound", "AVS36"}, {"BaseUnderAttackSound", "AVS37"}, {"UpgradeVeteranSound", "AVS38"},
	{"UpgradeEliteSound", "AVS39"}, {"VoiceIFVRepair", "AVS40"}, {"SlavesFreeSound", "AVS41"},
	{"SlaveMinerDeploySound", "AVS42"}, {"SlaveMinerUndeploySound", "AVS43"}, {"BunkerWallsUpSound", "AVS44"},
	{"BunkerWallsDownSound", "AVS45"}, {"RepairBridgeSound", "AVS46"},
	{"PsychicDominatorActivateSound", "AVS47"}, {"GeneticMutatorActivateSound", "AVS48"},
	{"PsychicRevealActivateSound", "AVS49"}, {"MasterMindOverloadDeathSound", "AVS50"},
	{"AirstrikeAbortSound", "AVS51"}, {"AirstrikeAttackVoice", "AVS52"}, {"MindClearedSound", "AVS53"},
	{"EnterGrinderSound", "AVS54"}, {"LeaveGrinderSound", "AVS55"}, {"EnterBioReactorSound", "AVS56"},
	{"LeaveBioReactorSound", "AVS57"}, {"ActivateSound", "AVS58"}, {"DeactivateSound", "AVS59"},
	{"SpyPlaneCamera", "AVS60"}, {"LetsDoTheTimeWarpOutAgain", "AVS61"}, {"LetsDoTheTimeWarpInAgain", "AVS62"},
	{"DiskLaserChargeUp", "AVS63"}, {"SpyPlaneCameraFrames", "1005"}, {"CreateUnitSound", "AVS64"},
	{"CreateInfantrySound", "AVS65"}, {"CreateAircraftSound", "AVS66"}, {"IFVTransformSound", "AVS67"},
	{"PsychicSensorDetectSound", "AVS68"}, {"SpySatActivationSound", "AVS69"},
	{"SpySatDeactivationSound", "AVS70"}, {"Dig", "AVA2"}, {"AtmosphereEntry", "AVA3"}, {"GateUp", "AVS71"},
	{"GateDown", "AVS72"}, {"ShroudGrow", "yes"}, {"ScrollMultiplier", "2.5"}, {"ShakeScreen", "1006"},
	{"CloakSound", "AVS73"}, {"SellSound", "AVS74"}, {"GameClosed", "AVS75"}, {"IncomingMessage", "AVS76"},
	{"MessageCharTyped", "AVS77"}, {"SystemError", "AVS78"}, {"OptionsChanged", "AVS79"},
	{"GameForming", "AVS80"}, {"PlayerLeft", "AVS81"}, {"PlayerJoined", "AVS82"}, {"Construction", "AVS83"},
	{"BuildingDieSound", "AVS84"}, {"BuildingSlam", "AVS85"}, {"RadarOn", "AVS86"}, {"RadarOff", "AVS87"},
	{"MovieOn", "AVS88"}, {"MovieOff", "AVS89"}, {"ScoldSound", "AVS90"}, {"TeslaCharge", "AVS91"},
	{"TeslaZap", "AVS92"}, {"BuildingDamageSound", "AVS93"}, {"ChuteSound", "AVS94"}, {"GenericClick", "AVS95"},
	{"GenericBeep", "AVS96"}, {"BuildingDrop", "AVS97"}, {"StopSound", "AVS98"}, {"GuardSound", "AVS99"},
	{"ScatterSound", "AVS100"}, {"StormSound", "AVS101"}, {"ShellButtonSlideSound", "AVS102"},
	{"Smoke", "AVA4"}, {"EliteFlashTimer", "1007"}, {"SmallFire", "AVA5"}, {"LargeFire", "AVA6"},
	{"AllyReveal", "no"}, {"ConditionRed", "3.5"}, {"ConditionYellow", "4.5"}, {"DropZoneRadius", "3"},
	{"EnemyHealth", "yes"}, {"Gravity", "1008"}, {"IdleActionFrequency", "5.5"}, {"MessageDelay", "6.5"},
	{"MovieTime", "7.5"}, {"NamedCivilians", "no"}, {"SavourDelay", "8.5"}, {"ShroudRate", "9.5"},
	{"FogRate", "10.5"}, {"VeinGrowthRate", "11.5"}, {"IceGrowthRate", "12.5"},
	{"IceSolidifyFrameTime", "1009"}, {"AmbientChangeRate", "13.5"}, {"AmbientChangeStep", "14.5"},
	{"SpeakDelay", "15.5"}, {"TimerWarning", "16.5"}, {"ExtraUnitLight", "0.25"}, {"ExtraInfantryLight", "0.5"},
	{"ExtraAircraftLight", "1.75"}, {"LocalRadarColor", "10,20,30"}, {"LineTrailColorOverride", "40,50,60"},
	{"ChronoBeamColor", "70,80,90"}, {"MagnaBeamColor", "100,110,120"}, {"OreTwinkleChance", "1010"},
	{"LaserTargetColor", "1011"}, {"IronCurtainColor", "1012"}, {"BerserkColor", "1013"},
	{"ForceShieldColor", "1014"},
};

std::vector<int> Items(DynamicVectorClass<int> const & list)
{
	return std::vector<int>(list.Items, list.Items + list.Count);
}

} // namespace

int main()
{
	// Never freed: the rules' destructor tidies the game's lists.
	RulesClass & rules = *new RulesClass;

	// The sounds: descriptions need the sound system started.
	AudioController::SystemStarted = 1;
	AudioEventClassTag::List.InitHead();
	int const sounds = VocClass::Array.Count;
	char name[16];
	for (int i = 0; i < 103; ++i) {
		std::snprintf(name, sizeof(name), "AVS%d", i);
		new VocClass(name);
	}

	// No section: false, nothing read.
	CCINIClass empty;
	rules.DigSound = -5;
	Check("no section: false", !rules.Read_AudioVisual(&empty) && rules.DigSound == -5);

	CCINIClass ini;
	for (Key const & key : Keys) {
		ini.WriteString("AudioVisual", key.Name, key.Value);
	}
	ini.WriteString("AudioVisual", "TreeFire", "AVT1,none,AVT2");
	ini.WriteString("AudioVisual", "DirectRockingCoefficient", "0.3");
	ini.WriteString("AudioVisual", "FallBackCoefficient", "0.75");
	ini.WriteString("AudioVisual", "CreditTicks", "AVS5,AVS6");
	ini.WriteString("AudioVisual", "LightningSounds", "AVS7,NoSuchSound,AVS8");
	// Before: the bools the other way, the lists filled.
	rules.ShroudGrow = false;
	rules.AllyReveal = true;
	rules.EnemyHealth = false;
	rules.NamedCivilians = true;
	rules.CreditTicks.AddItem(11);
	rules.CreditTicks.AddItem(12);
	rules.IceCrackSounds.AddItem(13);
	AnimTypeClass * const ember = AnimTypeClass::FindOrAllocate("AVEMBER");
	rules.OnFire.AddItem(ember);
	rules.unknown_double_16F8 = 0.5;

	Check("read: true", rules.Read_AudioVisual(&ini));

	Is("DetailMinFrameRateNormal", rules.DetailMinFrameRateNormal, 1000);
	Is("DetailMinFrameRateMovie", rules.DetailMinFrameRateMovie, 1001);
	Is("DetailBufferZoneWidth", rules.DetailBufferZoneWidth, 1002);
	Is("PoseDir", rules.PoseDir, 1003);
	Is("DeployDir: facing 5 of 8", rules.DeployDir, 160);
	Check("DropPodPuff (DropPodPuff)", Named(rules.DropPodPuff, "AVA0"));
	Is("WaypointAnimationSpeed", rules.WaypointAnimationSpeed, 1004);
	Check("VeinAttack (VeinAttack)", Named(rules.VeinAttack, "AVA1"));
	Is("DigSound", rules.DigSound, sounds + 0);
	Is("GUIMainButtonSound", rules.GUIMainButtonSound, sounds + 1);
	Is("GUIBuildSound", rules.GUIBuildSound, sounds + 2);
	Is("GUITabSound", rules.GUITabSound, sounds + 3);
	Is("GUIOpenSound", rules.GUIOpenSound, sounds + 4);
	Is("GUICloseSound", rules.GUICloseSound, sounds + 5);
	Is("GUIMoveOutSound", rules.GUIMoveOutSound, sounds + 6);
	Is("GUIMoveInSound", rules.GUIMoveInSound, sounds + 7);
	Is("GUIComboOpenSound", rules.GUIComboOpenSound, sounds + 8);
	Is("GUIComboCloseSound", rules.GUIComboCloseSound, sounds + 9);
	Is("GUICheckboxSound", rules.GUICheckboxSound, sounds + 10);
	Is("ScoreAnimSound", rules.ScoreAnimSound, sounds + 11);
	Is("CheerSound", rules.CheerSound, sounds + 12);
	Is("DefaultChronoSound", rules.DefaultChronoSound, sounds + 13);
	Is("StartPlanningModeSound", rules.StartPlanningModeSound, sounds + 14);
	Is("EndPlanningModeSound", rules.EndPlanningModeSound, sounds + 15);
	Is("CrateMoneySound", rules.CrateMoneySound, sounds + 16);
	Is("CrateRevealSound", rules.CrateRevealSound, sounds + 17);
	Is("CrateFireSound", rules.CrateFireSound, sounds + 18);
	Is("CrateArmourSound", rules.CrateArmourSound, sounds + 19);
	Is("CrateSpeedSound", rules.CrateSpeedSound, sounds + 20);
	Is("CrateUnitSound", rules.CrateUnitSound, sounds + 21);
	Is("CratePromoteSound", rules.CratePromoteSound, sounds + 22);
	Is("ImpactWaterSound", rules.ImpactWaterSound, sounds + 23);
	Is("ImpactLandSound", rules.ImpactLandSound, sounds + 24);
	Is("SinkingSound", rules.SinkingSound, sounds + 25);
	Is("ChronoInSound", rules.ChronoInSound, sounds + 26);
	Is("ChronoOutSound", rules.ChronoOutSound, sounds + 27);
	Is("BombTickingSound", rules.BombTickingSound, sounds + 28);
	Is("BombAttachSound", rules.BombAttachSound, sounds + 29);
	Is("YuriMindControlSound", rules.YuriMindControlSound, sounds + 30);
	Is("AddPlanningModeCommandSound", rules.AddPlanningModeCommandSound, sounds + 31);
	Is("ExecutePlanSound", rules.ExecutePlanSound, sounds + 32);
	Is("PlaceBeaconSound", rules.PlaceBeaconSound, sounds + 33);
	Is("BuildingGarrisonedSound", rules.BuildingGarrisonedSound, sounds + 34);
	Is("BuildingAbandonedSound", rules.BuildingAbandonedSound, sounds + 35);
	Is("BuildingRepairedSound", rules.BuildingRepairedSound, sounds + 36);
	Is("BaseUnderAttackSound", rules.BaseUnderAttackSound, sounds + 37);
	Is("UpgradeVeteranSound", rules.UpgradeVeteranSound, sounds + 38);
	Is("UpgradeEliteSound", rules.UpgradeEliteSound, sounds + 39);
	Is("VoiceIFVRepair", rules.VoiceIFVRepair, sounds + 40);
	Is("SlavesFreeSound", rules.SlavesFreeSound, sounds + 41);
	Is("SlaveMinerDeploySound", rules.SlaveMinerDeploySound, sounds + 42);
	Is("SlaveMinerUndeploySound", rules.SlaveMinerUndeploySound, sounds + 43);
	Is("BunkerWallsUpSound", rules.BunkerWallsUpSound, sounds + 44);
	Is("BunkerWallsDownSound", rules.BunkerWallsDownSound, sounds + 45);
	Is("RepairBridgeSound", rules.RepairBridgeSound, sounds + 46);
	Is("PsychicDominatorActivateSound", rules.PsychicDominatorActivateSound, sounds + 47);
	Is("GeneticMutatorActivateSound", rules.GeneticMutatorActivateSound, sounds + 48);
	Is("PsychicRevealActivateSound", rules.PsychicRevealActivateSound, sounds + 49);
	Is("MasterMindOverloadDeathSound", rules.MasterMindOverloadDeathSound, sounds + 50);
	Is("AirstrikeAbortSound", rules.AirstrikeAbortSound, sounds + 51);
	Is("AirstrikeAttackVoice", rules.AirstrikeAttackVoice, sounds + 52);
	Is("MindClearedSound", rules.MindClearedSound, sounds + 53);
	Is("EnterGrinderSound", rules.EnterGrinderSound, sounds + 54);
	Is("LeaveGrinderSound", rules.LeaveGrinderSound, sounds + 55);
	Is("EnterBioReactorSound", rules.EnterBioReactorSound, sounds + 56);
	Is("LeaveBioReactorSound", rules.LeaveBioReactorSound, sounds + 57);
	Is("ActivateSound", rules.ActivateSound, sounds + 58);
	Is("DeactivateSound", rules.DeactivateSound, sounds + 59);
	Is("SpyPlaneCamera", rules.SpyPlaneCamera, sounds + 60);
	Is("LetsDoTheTimeWarpOutAgain", rules.LetsDoTheTimeWarpOutAgain, sounds + 61);
	Is("LetsDoTheTimeWarpInAgain", rules.LetsDoTheTimeWarpInAgain, sounds + 62);
	Is("DiskLaserChargeUp", rules.DiskLaserChargeUp, sounds + 63);
	Is("SpyPlaneCameraFrames", rules.SpyPlaneCameraFrames, 1005);
	Is("CreateUnitSound", rules.CreateUnitSound, sounds + 64);
	Is("CreateInfantrySound", rules.CreateInfantrySound, sounds + 65);
	Is("CreateAircraftSound", rules.CreateAircraftSound, sounds + 66);
	Is("IFVTransformSound", rules.IFVTransformSound, sounds + 67);
	Is("PsychicSensorDetectSound", rules.PsychicSensorDetectSound, sounds + 68);
	Is("SpySatActivationSound", rules.SpySatActivationSound, sounds + 69);
	Is("SpySatDeactivationSound", rules.SpySatDeactivationSound, sounds + 70);
	Check("Dig (Dig)", Named(rules.Dig, "AVA2"));
	Check("AtmosphereEntry (AtmosphereEntry)", Named(rules.AtmosphereEntry, "AVA3"));
	Is("GateUp", rules.GateUp, sounds + 71);
	Is("GateDown", rules.GateDown, sounds + 72);
	Check("ShroudGrow", rules.ShroudGrow == true);
	Check("ScrollMultiplier", rules.ScrollMultiplier == 2.5);
	Is("ShakeScreen", rules.ShakeScreen, 1006);
	Is("CloakSound", rules.CloakSound, sounds + 73);
	Is("SellSound", rules.SellSound, sounds + 74);
	Is("GameClosed", rules.GameClosed, sounds + 75);
	Is("IncomingMessage", rules.IncomingMessage, sounds + 76);
	Is("MessageCharTyped", rules.MessageCharTyped, sounds + 77);
	Is("SystemError", rules.SystemError, sounds + 78);
	Is("OptionsChanged", rules.OptionsChanged, sounds + 79);
	Is("GameForming", rules.GameForming, sounds + 80);
	Is("PlayerLeft", rules.PlayerLeft, sounds + 81);
	Is("PlayerJoined", rules.PlayerJoined, sounds + 82);
	Is("Construction", rules.Construction, sounds + 83);
	Is("BuildingDieSound", rules.BuildingDieSound, sounds + 84);
	Is("BuildingSlam", rules.BuildingSlam, sounds + 85);
	Is("RadarOn", rules.RadarOn, sounds + 86);
	Is("RadarOff", rules.RadarOff, sounds + 87);
	Is("MovieOn", rules.MovieOn, sounds + 88);
	Is("MovieOff", rules.MovieOff, sounds + 89);
	Is("ScoldSound", rules.ScoldSound, sounds + 90);
	Is("TeslaCharge", rules.TeslaCharge, sounds + 91);
	Is("TeslaZap", rules.TeslaZap, sounds + 92);
	Is("BuildingDamageSound", rules.BuildingDamageSound, sounds + 93);
	Is("ChuteSound", rules.ChuteSound, sounds + 94);
	Is("GenericClick", rules.GenericClick, sounds + 95);
	Is("GenericBeep", rules.GenericBeep, sounds + 96);
	Is("BuildingDrop", rules.BuildingDrop, sounds + 97);
	Is("StopSound", rules.StopSound, sounds + 98);
	Is("GuardSound", rules.GuardSound, sounds + 99);
	Is("ScatterSound", rules.ScatterSound, sounds + 100);
	Is("StormSound", rules.StormSound, sounds + 101);
	Is("ShellButtonSlideSound", rules.ShellButtonSlideSound, sounds + 102);
	Check("Smoke (Smoke)", Named(rules.Smoke, "AVA4"));
	Check("Smoke (Smoke_)", Named(rules.Smoke_, "AVA4"));
	Is("EliteFlashTimer", rules.EliteFlashTimer, 1007);
	Check("SmallFire (SmallFire)", Named(rules.SmallFire, "AVA5"));
	Check("LargeFire (LargeFire)", Named(rules.LargeFire, "AVA6"));
	Check("AllyReveal", rules.AllyReveal == false);
	Check("ConditionRed", rules.ConditionRed == 3.5);
	Check("ConditionYellow", rules.ConditionYellow == 4.5);
	Is("DropZoneRadius: 3 cells", rules.DropZoneRadius, 768);
	Check("EnemyHealth", rules.EnemyHealth == true);
	Is("Gravity", rules.Gravity, 1008);
	Check("IdleActionFrequency", rules.IdleActionFrequency == 5.5);
	Check("MessageDelay", rules.MessageDelay == 6.5);
	Check("MovieTime", rules.MovieTime == 7.5);
	Check("NamedCivilians", rules.NamedCivilians == false);
	Check("SavourDelay", rules.SavourDelay == 8.5);
	Check("ShroudRate", rules.ShroudRate == 9.5);
	Check("FogRate", rules.FogRate == 10.5);
	Check("VeinGrowthRate", rules.VeinGrowthRate == 11.5);
	Check("IceGrowthRate", rules.IceGrowthRate == 12.5);
	Is("IceSolidifyFrameTime", rules.IceSolidifyFrameTime, 1009);
	Check("AmbientChangeRate", rules.AmbientChangeRate == 13.5);
	Check("AmbientChangeStep", rules.AmbientChangeStep == 14.5);
	Check("SpeakDelay", rules.SpeakDelay == 15.5);
	Check("TimerWarning", rules.TimerWarning == 16.5);
	Is("ExtraUnitLight", rules.ExtraUnitLight, 250);
	Is("ExtraInfantryLight", rules.ExtraInfantryLight, 500);
	Is("ExtraAircraftLight", rules.ExtraAircraftLight, 1750);
	Check("LocalRadarColor", rules.LocalRadarColor.R == 10 && rules.LocalRadarColor.G == 20 && rules.LocalRadarColor.B == 30);
	Check("LineTrailColorOverride", rules.LineTrailColorOverride.R == 40 && rules.LineTrailColorOverride.G == 50 && rules.LineTrailColorOverride.B == 60);
	Check("ChronoBeamColor", rules.ChronoBeamColor.R == 70 && rules.ChronoBeamColor.G == 80 && rules.ChronoBeamColor.B == 90);
	Check("MagnaBeamColor", rules.MagnaBeamColor.R == 100 && rules.MagnaBeamColor.G == 110 && rules.MagnaBeamColor.B == 120);
	Is("OreTwinkleChance", rules.OreTwinkleChance, 1010);
	Is("LaserTargetColor", rules.LaserTargetColor, 1011);
	Is("IronCurtainColor", rules.IronCurtainColor, 1012);
	Is("BerserkColor", rules.BerserkColor, 1013);
	Is("ForceShieldColor", rules.ForceShieldColor, 1014);

	// The floats.
	Is("DirectRockingCoefficient 0.3", Bits(rules.DirectRockingCoefficient), 0x3E99999A);
	Check("FallBackCoefficient", rules.FallBackCoefficient == 0.75f);
	Check("+0x16F8 is 1.0", rules.unknown_double_16F8 == 1.0);

	// The animation lists: the names that give a type, in order; OnFire's
	// key missing: kept.
	Check("TreeFire", rules.TreeFire.Count == 2 && Named(rules.TreeFire.Items[0], "AVT1")
		&& Named(rules.TreeFire.Items[1], "AVT2"));
	Check("OnFire kept", rules.OnFire.Count == 1 && rules.OnFire.Items[0] == ember);

	// The sound lists: the sounds named, in order, an unknown name passed
	// over; IceCrackSounds' key is missing, and its field was emptied
	// before it became the default.
	Check("CreditTicks", Items(rules.CreditTicks) == std::vector<int>{sounds + 5, sounds + 6});
	Check("LightningSounds", Items(rules.LightningSounds) == std::vector<int>{sounds + 7, sounds + 8});
	Check("IceCrackSounds emptied", rules.IceCrackSounds.Count == 0);

	// Missing, empty or unknown values leave the fields; a missing light
	// is rounded to whole units; the TreeFire list empty when no name gives
	// a type.
	CCINIClass second;
	second.WriteString("AudioVisual", "DigSound", "NoSuchSound");
	second.WriteString("AudioVisual", "GUITabSound", "");
	second.WriteString("AudioVisual", "TreeFire", "none");
	second.WriteString("AudioVisual", "ShakeScreen", "77");
	rules.ExtraUnitLight = 2500;
	rules.ExtraInfantryLight = -1500;
	int const dig = rules.DigSound;
	int const tab = rules.GUITabSound;
	AnimTypeClass * const puff = rules.DropPodPuff;
	rules.IceCrackSounds.AddItem(13);
	Check("again: true", rules.Read_AudioVisual(&second));
	Is("unknown sound: kept", rules.DigSound, dig);
	Is("empty sound: kept", rules.GUITabSound, tab);
	Check("missing animation: kept", rules.DropPodPuff == puff);
	Is("ShakeScreen", rules.ShakeScreen, 77);
	Is("missing light: whole units", rules.ExtraUnitLight, 2000);
	Is("missing negative light: toward zero", rules.ExtraInfantryLight, -1000);
	Check("TreeFire: none gives an empty list", rules.TreeFire.Count == 0);
	Check("missing sound lists: kept", Items(rules.CreditTicks) == std::vector<int>{sounds + 5, sounds + 6}
		&& Items(rules.LightningSounds) == std::vector<int>{sounds + 7, sounds + 8});
	Check("IceCrackSounds emptied again", rules.IceCrackSounds.Count == 0);

	AudioController::SystemStarted = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
