// VERIFIES 0x464B30
// BuildingTypeClass::ComputeCRC (wave 14b, lower range). The expected sum
// is a twin engine fed by hand in the order of the disassembly: the
// TechnoTypeClass part (converted, asked again), then each of the
// building's 84 values with the overload the original calls (0x4A1D90
// double, 0x4A1D50 int, 0x4A1DB0 string, 0x4A1DE0 bytes, 0x4A1CA0 bool).
// Fields the original leaves out (ExtraLight, CloakRadiusInCells, the
// cost bonuses) must not change the sum; every field it reads must.
#include "buildingtype/buildingtypeclass.h"
#include "w12a_typerules.h"
#include "runtime/crc.h"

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

unsigned Sum(BuildingTypeClass const & type)
{
	CRCEngine crc;
	type.ComputeCRC(crc);
	return crc();
}

unsigned Twin(BuildingTypeClass const & t)
{
	CRCEngine e;
	t.TechnoTypeClass::ComputeCRC(e);
	e(t.GateCloseDelay);
	e(t.LightVisibility);
	e(t.LightIntensity);
	e(t.LightRedTint);
	e(t.LightGreenTint);
	e(t.LightBlueTint);
	e(static_cast<char const *>(t.BuildupFile));
	e(static_cast<char const *>(t.PowersUpBuilding));
	e(t.Adjacent);
	e(static_cast<int>(t.Factory));
	e(t.Power);
	e(t.Drain);
	e(t.ExtraPowerBonus);
	e(t.ExtraPowerDrain);
	e(static_cast<int>(t.Shape));
	e(t.Height);
	e(t.OccupyHeight);
	e(t.MidPoint);
	e(t.DoorStages);
	e(t.BuildingAnimFrame, 6 * 12);
	e(t.BuildingAnim, 21 * 0x44);
	e(t.Upgrades);
	e(t.SpecialZOverlayZAdjust);
	bool const flags1[] = {t.HoverPad, t.IsPlug, t.IsTemple, t.HasSpotlight, t.BaseNormal,
		t.EligibileForAllyBuilding, t.NeedsEngineer, t.Bib, t.Wall, t.Capturable, t.Powered, t.Unsellable, t.Radar,
		t.SpySat, t.ChargeAnim, t.IsAnimDelayedFire};
	for (bool flag : flags1) {
		e(flag);
	}
	e(t.DelayedFireDelay);
	bool const flags2[] = {t.SiloDamage, t.UnitRepair, t.UnitReload, t.Cloning, t.Grinding, t.UnitAbsorb,
		t.InfantryAbsorb, t.SecretLab, t.Flat, t.DockUnload, t.Recoilless, t.BridgeRepairHut, t.Gate, t.SAM,
		t.ConstructionYard, t.NukeSilo, t.Refinery, t.WeaponsFactory, t.LaserFencePost, t.LaserFence,
		t.FirestormWall, t.Helipad, t.OrePurifier, t.ExtraDamageStage, t.Hospital, t.Armory};
	for (bool flag : flags2) {
		e(flag);
	}
	e(t.GateStages);
	e(t.PowersUpToLevel);
	bool const flags3[] = {t.DamagedDoor, t.InvisibleInGame, t.TerrainPalette, t.TurretAnimIsVoxel,
		t.BarrelAnimIsVoxel};
	for (bool flag : flags3) {
		e(flag);
	}
	e(static_cast<char const *>(t.VoxelBarrelFile));
	e(t.VoxelBarrelScale);
	e(&t.VoxelBarrelOffsetToPitchPivotPoint, 12);
	e(&t.VoxelBarrelOffsetToRotatePivotPoint, 12);
	e(&t.VoxelBarrelOffsetToBuildingPivotPoint, 12);
	e(&t.VoxelBarrelOffsetToBarrelEnd, 12);
	e(t.CrateBeneath);
	e(t.LeaveRubble);
	e(t.CrateBeneathIsMoney);
	e(t.NumberOfDocks);
	e(t.BarrelStartPitch);
	e(t.ConcentricRadialIndicator);
	return e();
}

// Every field the sum reads: flipping it changes the sum.
template<class T, class U>
void Changes(BuildingTypeClass & type, char const * what, T & field, U value)
{
	unsigned const before = Sum(type);
	T const saved = field;
	field = static_cast<T>(value);
	bool const changed = Sum(type) != before;
	field = saved;
	if (!changed) {
		std::printf("FAIL %s does not change the sum\n", what);
		++failures;
	}
}

template<class T, class U>
void Ignored(BuildingTypeClass & type, char const * what, T & field, U value)
{
	unsigned const before = Sum(type);
	T const saved = field;
	field = static_cast<T>(value);
	bool const changed = Sum(type) != before;
	field = saved;
	if (changed) {
		std::printf("FAIL %s changes the sum\n", what);
		++failures;
	}
}

void Fill(BuildingTypeClass & t)
{
	t.Cost = 1500;
	t.GateCloseDelay = 0.75;
	t.LightVisibility = 2000;
	t.LightIntensity = 51;
	t.LightRedTint = 102;
	t.LightGreenTint = 103;
	t.LightBlueTint = 104;
	std::strcpy(t.BuildupFile, "GAPOWRMK");
	std::strcpy(t.PowersUpBuilding, "GAPOWR");
	t.Adjacent = 3;
	t.Factory = AbstractType::UnitType;
	t.Power = 200;
	t.Drain = 50;
	t.ExtraPowerBonus = 7;
	t.ExtraPowerDrain = 9;
	t.Shape = Foundation::_2x2;
	t.Height = 4;
	t.OccupyHeight = 3;
	t.MidPoint = 12;
	t.DoorStages = 5;
	t.BuildingAnimFrame[2] = {4, 6, 8};
	std::strcpy(t.BuildingAnim[5].Anim, "GAPOWR_A");
	t.BuildingAnim[5].ZAdjust = -12;
	t.Upgrades = 1;
	t.SpecialZOverlayZAdjust = -3;
	t.HoverPad = true;
	t.HasSpotlight = true;
	t.Powered = true;
	t.SpySat = true;
	t.DelayedFireDelay = 33;
	t.Refinery = true;
	t.ExtraDamageStage = true;
	t.GateStages = 6;
	t.PowersUpToLevel = 2;
	t.TurretAnimIsVoxel = true;
	std::strcpy(t.VoxelBarrelFile, "GTBARL");
	t.VoxelBarrelScale = 1.25;
	t.VoxelBarrelOffsetToBarrelEnd = CoordStruct{10, -20, 30};
	t.LeaveRubble = true;
	t.NumberOfDocks = 2;
	t.BarrelStartPitch = 0x4000;
	t.ConcentricRadialIndicator = true;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	BuildingTypeClass plain;
	Check("defaults: the twin's sum", Sum(plain) == Twin(plain));

	BuildingTypeClass type;
	Fill(type);
	Check("filled: the twin's sum", Sum(type) == Twin(type));
	Check("filled: not the defaults' sum", Sum(type) != Sum(plain));

	// Each read field counts.
	Changes(type, "the base (Cost)", type.Cost, 1600);
	Changes(type, "GateCloseDelay", type.GateCloseDelay, 0.5);
	Changes(type, "LightBlueTint", type.LightBlueTint, 1);
	Changes(type, "BuildupFile", type.BuildupFile[2], 'X');
	Changes(type, "PowersUpBuilding", type.PowersUpBuilding[0], 'N');
	Changes(type, "Factory", type.Factory, AbstractType::InfantryType);
	Changes(type, "DoorStages", type.DoorStages, 1);
	Changes(type, "BuildingAnimFrame", type.BuildingAnimFrame[5].Duration, 99);
	Changes(type, "BuildingAnim (its last byte)", type.BuildingAnim[20].PoweredSpecial, true);
	Changes(type, "SpecialZOverlayZAdjust", type.SpecialZOverlayZAdjust, 8);
	Changes(type, "IsPlug", type.IsPlug, true);
	Changes(type, "IsTemple", type.IsTemple, true);
	Changes(type, "NeedsEngineer", type.NeedsEngineer, true);
	Changes(type, "Unsellable", type.Unsellable, true);
	Changes(type, "ChargeAnim", type.ChargeAnim, true);
	Changes(type, "DelayedFireDelay", type.DelayedFireDelay, 34);
	Changes(type, "Flat", type.Flat, true);
	Changes(type, "Recoilless", type.Recoilless, true);
	Changes(type, "SAM", type.SAM, true);
	Changes(type, "NukeSilo", type.NukeSilo, true);
	Changes(type, "Armory", type.Armory, true);
	Changes(type, "PowersUpToLevel", type.PowersUpToLevel, -1);
	Changes(type, "BarrelAnimIsVoxel", type.BarrelAnimIsVoxel, true);
	Changes(type, "VoxelBarrelFile", type.VoxelBarrelFile[1], 'Q');
	Changes(type, "VoxelBarrelScale", type.VoxelBarrelScale, 2.0);
	Changes(type, "VoxelBarrelOffsetToPitchPivotPoint", type.VoxelBarrelOffsetToPitchPivotPoint.Z, 5);
	Changes(type, "CrateBeneathIsMoney", type.CrateBeneathIsMoney, true);
	Changes(type, "NumberOfDocks", type.NumberOfDocks, 3);
	Changes(type, "BarrelStartPitch", type.BarrelStartPitch, 1);
	Changes(type, "ConcentricRadialIndicator", type.ConcentricRadialIndicator, false);

	// Fields it leaves out.
	Ignored(type, "ExtraLight", type.ExtraLight, 40);
	Ignored(type, "CloakRadiusInCells", type.CloakRadiusInCells, 5);
	Ignored(type, "InfantryCostBonus", type.InfantryCostBonus, 0.5f);
	Ignored(type, "TogglePower", type.TogglePower, true);
	Ignored(type, "EligibleForDelayKill", type.EligibleForDelayKill, true);
	Ignored(type, "BuildupFile past its end", type.BuildupFile[12], 'Z');
	Ignored(type, "the Weeder flag", type.Weeder, true);

	// The order: two flags swapped is another sum (the bytes are staged in
	// the order fed).
	BuildingTypeClass swapped;
	Fill(swapped);
	swapped.HoverPad = false;
	swapped.IsPlug = true;
	Check("order: HoverPad before IsPlug", Sum(swapped) == Twin(swapped) && Sum(swapped) != Sum(type));

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
