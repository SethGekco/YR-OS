// BuildingTypeClass's INI reader (wave 19b, lower range), on top of
// TechnoTypeClass's part (0x712170, converted by the upper range).
// Expected values by hand from the disassembly of 0x45FE50 (which INI each
// read goes to, the light's arithmetic, the order of the animations).
// VERIFIES 0x45FE50
#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "mix/mixfileclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "unittype/unittypeclass.h"
#include "w12a_typerules.h"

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

bool Named(AbstractTypeClass const * type, char const * id)
{
	return type != nullptr && std::strcmp(type->ID, id) == 0;
}

bool Is(Point2D const & point, int x, int y)
{
	return point.X == x && point.Y == y;
}

bool Is(CoordStruct const & coord, int x, int y, int z)
{
	return coord.X == x && coord.Y == y && coord.Z == z;
}

void TestRules()
{
	// Sound names are known only while the audio system is started.
	int const savedStarted = AudioController::SystemStarted;
	AudioController::SystemStarted = 1;
	AudioEventClassTag::List.InitHead();
	VocClass * const sound = new VocClass("W19LSND");
	int const soundIndex = VocClass::FindIndex("W19LSND");
	Check("rules: the sound is known", soundIndex >= 0);

	CCINIClass ini;
	CCINIClass & art = CCINIClass::INI_Art;
	char const * const keys[][2] = {
		{"BuildCat", "Combat"}, {"AntiAirValue", "17"}, {"HalfDamageSmokeLocation1", "1,2,3"},
		{"Power", "-50"}, {"ExtraPower", "5"}, {"MaxNumberOccupants", "2"}, {"FreeUnit", "W19LUNIT"},
		{"SecretBuilding", "W19LSECRET"}, {"InfantryCostBonus", "0.5"}, {"BuildupSound", "W19LSND"},
		{"PackupSound", "W19LNOSUCH"}, {"CloakRadiusInCells", "-3"}, {"BarrelStartPitch", "3"},
		{"LightIntensity", "0.25"}, {"InvisibleInGame", "yes"}, {"RadarVisible", "yes"},
		{"PowersUpBuilding", "W19LBASE"}, {"TargetCoordOffset", "4,5,6"}, {"Turret", "yes"},
		{"NumberOfDocks", "2"}, {"Upgrades", "2"}, {"TurretAnim", "W19LTUR"}, {"TurretAnimX", "4"},
		{"TurretAnimGarrisoned", "W19LWRONG"}, {"VoxelBarrelFile", "W19LBARL"}, {"WaterBound", "yes"},
		{"Height", "8"}, // an art key: not read from the rules
	};
	for (auto const & key : keys) {
		ini.WriteString("W19LBLD", key[0], key[1]);
	}
	// The turret's garrisoned name: the rules INI's section named after
	// ImageFile.
	ini.WriteString("W19LBLDART", "TurretAnimGarrisoned", "W19LTURG");

	char const * const artKeys[][2] = {
		{"MuzzleFlash0", "10,20"}, {"DamageFireOffset0", "5,6"}, {"DamageFireOffset2", "9,9"},
		{"Height", "3"}, {"Foundation", "2x2"}, {"AddOccupy1", "1,2"}, {"RemoveOccupy1", "3,4"},
		{"Buildup", "W19LBUP"}, {"AnimIdle", "1,2,3"}, {"AnimActive", "7"}, {"ActiveAnim", "W19LACT"},
		{"ActiveAnimX", "8"}, {"ActiveAnimPowered", "no"}, {"SuperAnimDamaged", "W19LSUPD"}, {"SuperAnimY", "9"},
		{"SpecialAnimX", "5"}, {"ProductionAnim", "W19LPROD"}, {"ProductionAnimPowered", "yes"},
		{"PowerUp1Anim", "W19LUP1"}, {"PowerUp1LocXX", "11"}, {"PowerUp2DamagedAnim", "W19LUP2D"},
		{"PowerUp2LocYY", "22"}, {"PowerUp3Anim", "W19LUP3"}, {"DockingOffset0", "1,2,3"},
		{"CanHideThings", "no"},
	};
	for (auto const & key : artKeys) {
		art.WriteString("W19LBLDART", key[0], key[1]);
	}
	// The art's section of the type's own ID: the second Foundation and
	// CanHideThings.
	art.WriteString("W19LBLD", "Foundation", "3x3");
	art.WriteString("W19LBLD", "CanHideThings", "yes");

	BuildingTypeClass type;
	std::strcpy(type.ID, "W19LBLD");
	std::strcpy(type.ImageFile, "W19LBLDART");
	type.Drain = 7;
	type.ExtraPowerDrain = 9;
	type.SpeedType = 2;
	type.PackupSound = 44;
	type.DeployFacing = 100;
	type.LightRedTint = 1500;
	type.OccupyHeight = 9;
	type.MuzzleFlash[1] = Point2D{5, 5};
	type.MuzzleFlash[2] = Point2D{7, 7};
	type.DamageFireOffset[1] = Point2D{4, 4};
	type.DamageFireOffset[2] = Point2D{3, 3};
	type.QueueingCell = Point2D{5, 5};
	type.BuildingAnimFrame[2] = {0, 5, 6};
	type.BuildingAnimFrame[4] = {1, 1, 1};
	type.BuildingAnim[3].Powered = true;
	type.BuildingAnim[8].Powered = false;
	Check("rules: true", type.LoadFromINI(&ini));

	Check("rules: BuildCat by name", type.BuildCat == 5);
	Check("rules: AntiAirValue", type.AntiAirValue == 17);
	Check("rules: a smoke location", Is(type.HalfDamageSmokeLocation1, 1, 2, 3));
	Check("rules: WaterBound, speed type 5", type.SpeedType == 5);
	Check("rules: a negative Power is a drain", type.Power == 0 && type.Drain == 50);
	Check("rules: a positive ExtraPower leaves the extra drain", type.ExtraPowerBonus == 5 && type.ExtraPowerDrain == 9);
	// Two occupants: MuzzleFlash0 read, MuzzleFlash1 none (0, 0), the third
	// slot not touched.
	Check("rules: muzzle flashes", Is(type.MuzzleFlash[0], 10, 20) && Is(type.MuzzleFlash[1], 0, 0)
		&& Is(type.MuzzleFlash[2], 7, 7));
	// DamageFireOffset1 is missing: zero, and DamageFireOffset2 not read.
	Check("rules: damage fire offsets", Is(type.DamageFireOffset[0], 5, 6) && Is(type.DamageFireOffset[1], 0, 0)
		&& Is(type.DamageFireOffset[2], 3, 3));
	Check("rules: the free unit by name", Named(type.FreeUnit, "W19LUNIT"));
	Check("rules: the secret building by name", Named(type.SecretBuilding, "W19LSECRET")
		&& type.SecretInfantry == nullptr && type.SecretUnit == nullptr);
	Check("rules: a cost bonus", type.InfantryCostBonus == 0.5f && type.UnitsCostBonus == 1.0f);
	Check("rules: a known sound, an unknown one kept", type.BuildupSound == soundIndex && type.PackupSound == 44);
	Check("rules: the cloak radius's low byte", type.CloakRadiusInCells == 0xFD);
	// In 32nds: 3 is 96; DeployFacing 100 is 3 by default, back to 96.
	Check("rules: pitch and facing in 32nds", type.BarrelStartPitch == 96 && type.DeployFacing == 96);
	// 0.25 * 1000 + 0.1, truncated; the default 1500 / 1000 is 1 (an int
	// division): 1000.
	Check("rules: the light in thousandths", type.LightIntensity == 250 && type.LightRedTint == 1000);
	Check("rules: InvisibleInGame hides it", type.InvisibleInGame && type.Invisible && !type.RadarVisible);
	Check("rules: PowersUpBuilding", std::strcmp(type.PowersUpBuilding, "W19LBASE") == 0);
	Check("rules: TargetCoordOffset", Is(type.TargetCoordOffset, 4, 5, 6));
	Check("rules: a turret's RotCount", type.Turret && type.RotCount == 32);

	// The art.
	Check("art: Height, OccupyHeight its default", type.Height == 3 && type.OccupyHeight == 3);
	Check("art: the own section's Foundation wins", type.Shape == Foundation::_3x3
		&& type.FoundationData == BuildingTypeClass::FoundationCells[6]
		&& type.FoundationOutside == BuildingTypeClass::FoundationOutsideCells[6]);
	Check("art: CanHideThings from the own section", type.CanHideThings);
	// AddOccupy keys fill RemoveOccupy and RemoveOccupy keys AddOccupy (as
	// the original reads them); none read is (0xFFFF, 0xFFFF).
	Check("art: occupy cells", Is(type.RemoveOccupy[0], 1, 2) && Is(type.AddOccupy[0], 3, 4)
		&& Is(type.RemoveOccupy[1], 0xFFFF, 0xFFFF) && Is(type.AddOccupy[7], 0xFFFF, 0xFFFF));
	Check("art: QueueingCell (0, 0) by default", Is(type.QueueingCell, 0, 0));
	Check("art: the build-up's name", std::strcmp(type.BuildupFile, "W19LBUP") == 0);
	Check("art: AnimIdle", type.BuildingAnimFrame[1].Start == 1 && type.BuildingAnimFrame[1].Count == 2
		&& type.BuildingAnimFrame[1].Duration == 3);
	Check("art: AnimActive, the start alone", type.BuildingAnimFrame[2].Start == 7
		&& type.BuildingAnimFrame[2].Count == 5 && type.BuildingAnimFrame[2].Duration == 6);
	Check("art: AnimAux1 kept", type.BuildingAnimFrame[4].Start == 1 && type.BuildingAnimFrame[4].Count == 1);

	BuildingTypeClass::BuildingAnimData const * const anims = type.BuildingAnim;
	Check("anims: ActiveAnim, its damaged and garrisoned names the same",
		std::strcmp(anims[3].Anim, "W19LACT") == 0 && std::strcmp(anims[3].Damaged, "W19LACT") == 0
		&& std::strcmp(anims[3].Garrisoned, "W19LACT") == 0);
	Check("anims: ActiveAnim's place and power", anims[3].Position.X == 8 && !anims[3].Powered);
	Check("anims: SuperAnim by its damaged name alone", anims[14].Anim[0] == '\0'
		&& std::strcmp(anims[14].Damaged, "W19LSUPD") == 0 && anims[14].Garrisoned[0] == '\0'
		&& anims[14].Position.Y == 9);
	Check("anims: SpecialAnim without a name, its place not read", anims[10].Position.X == 0);
	Check("anims: ProductionAnim without power flags", std::strcmp(anims[8].Anim, "W19LPROD") == 0
		&& !anims[8].Powered);
	Check("anims: the turret from the rules", std::strcmp(anims[9].Anim, "W19LTUR") == 0
		&& std::strcmp(anims[9].Damaged, "W19LTUR") == 0 && std::strcmp(anims[9].Garrisoned, "W19LTURG") == 0
		&& anims[9].Position.X == 4);
	Check("anims: the barrel's file", std::strcmp(type.VoxelBarrelFile, "W19LBARL") == 0);
	Check("anims: upgrade 1", type.Upgrades == 2 && std::strcmp(anims[0].Anim, "W19LUP1") == 0
		&& anims[0].Position.X == 11);
	Check("anims: upgrade 2", anims[1].Anim[0] == '\0' && std::strcmp(anims[1].Damaged, "W19LUP2D") == 0
		&& anims[1].Position.Y == 22);
	Check("anims: no upgrade 3", anims[2].Anim[0] == '\0');

	// Library Delta 4 (Phobos 0.4): the upgrade animations' Powered keys
	// from the art, for the Upgrades= read (PowerUp3 past them).
	art.WriteString("W19LBLDART", "PowerUp1Powered", "yes");
	art.WriteString("W19LBLDART", "PowerUp2PoweredLight", "yes");
	art.WriteString("W19LBLDART", "PowerUp2PoweredSpecial", "yes");
	art.WriteString("W19LBLDART", "PowerUp3PoweredEffect", "yes");
	Check("power-up Powered: out of the series, not read", type.LoadFromINI(&ini) && !anims[0].Powered
		&& !anims[1].PoweredLight);
	Library::Select(Library::Id::Delta4);
	Check("delta4 PowerUpNPowered=: read", type.LoadFromINI(&ini) && anims[0].Powered && !anims[0].PoweredLight
		&& anims[1].PoweredLight && anims[1].PoweredSpecial && !anims[1].Powered && !anims[1].PoweredEffect);
	Check("delta4: PowerUp3 past Upgrades=2, not read", !anims[2].PoweredEffect);
	Library::Clear();

	// Library Delta 6 (Phobos 0.5): the production pair's power flags,
	// only for a named one (PreProductionAnim has none here).
	art.WriteString("W19LBLDART", "ProductionAnimPowered", "yes");
	art.WriteString("W19LBLDART", "ProductionAnimPoweredSpecial", "yes");
	art.WriteString("W19LBLDART", "PreProductionAnimPoweredLight", "yes");
	Library::Select(Library::Id::Delta5);
	Check("delta5 ProductionAnimPowered=: not read", type.LoadFromINI(&ini) && !anims[8].Powered
		&& !anims[8].PoweredSpecial);
	Library::Clear();
	Library::Select(Library::Id::Delta6);
	Check("delta6 ProductionAnimPowered=: read", type.LoadFromINI(&ini) && anims[8].Powered && anims[8].PoweredSpecial
		&& !anims[8].PoweredLight && !anims[8].PoweredEffect);
	Check("delta6: an unnamed PreProductionAnim's not read", !anims[7].PoweredLight);
	Library::Clear();

	// Two docks: the vector grown, DockingOffset0 read, the second zero.
	Check("docks: grown", type.NumberOfDocks == 2 && type.DockingOffsets.Capacity >= 2);
	Check("docks: offsets", type.DockingOffsets.Capacity >= 2 && Is(type.DockingOffsets.Items[0], 1, 2, 3)
		&& Is(type.DockingOffsets.Items[1], 0, 0, 0));

	(void)sound;
	AudioController::SystemStarted = savedStarted;
}

void TestDefaults()
{
	// A section of a name alone (without the section the reader is false
	// at AbstractTypeClass's part): Power and the drain re-split, the
	// speed type -1 unless 5, RotCount 1 without a turret, the first
	// Foundation alone, a 1x1 in the own section ignored.
	CCINIClass ini;
	CCINIClass & art = CCINIClass::INI_Art;
	ini.WriteString("W19LBARE1", "Name", "Bare");
	ini.WriteString("W19LBARE2", "Name", "Bare");
	BuildingTypeClass none;
	std::strcpy(none.ID, "W19LNONE");
	Check("bare: no section, false", !none.LoadFromINI(&ini));
	art.WriteString("W19LBARE2ART", "Foundation", "2x2");
	art.WriteString("W19LBARE2", "Foundation", "1x1");

	BuildingTypeClass produced;
	std::strcpy(produced.ID, "W19LBARE1");
	std::strcpy(produced.ImageFile, "W19LBARE1ART");
	produced.Power = 20;
	produced.Drain = 4;
	produced.SpeedType = 5;
	std::strcpy(produced.VoxelBarrelFile, "W19LKEEP");
	Check("bare: true", produced.LoadFromINI(&ini));
	Check("bare: Power kept, the drain cleared", produced.Power == 20 && produced.Drain == 0);
	Check("bare: speed type 5 stays", produced.SpeedType == 5);
	Check("bare: RotCount 1", produced.RotCount == 1);
	Check("bare: the barrel's file kept", std::strcmp(produced.VoxelBarrelFile, "W19LKEEP") == 0);
	Check("bare: no docks", produced.NumberOfDocks == 0 && produced.DockingOffsets.Capacity == 0);

	BuildingTypeClass drained;
	std::strcpy(drained.ID, "W19LBARE2");
	std::strcpy(drained.ImageFile, "W19LBARE2ART");
	drained.Drain = 9;
	drained.SpeedType = 2;
	Check("bare 2: true", drained.LoadFromINI(&ini));
	Check("bare 2: the drain kept", drained.Power == 0 && drained.Drain == 9);
	Check("bare 2: speed type -1", drained.SpeedType == -1);
	Check("bare 2: the ImageFile's Foundation", drained.Shape == Foundation::_2x2
		&& drained.FoundationData == BuildingTypeClass::FoundationCells[3]);
}

} // namespace

int main()
{
	RulesToTheEnd();
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	scenario.Theater = 0;
	ScenarioClass::Instance = &scenario;
	MixFileClass::CacheNode * const savedRoot = MixFileClass::CacheRoot;
	MixFileClass::CacheRoot = nullptr;

	TestRules();
	TestDefaults();

	MixFileClass::CacheRoot = savedRoot;
	ScenarioClass::Instance = savedScenario;
	if (failures == 0) {
		std::printf("w19l_buildingini: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
