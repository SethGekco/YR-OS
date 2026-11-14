// The rules' [General] reader, its list and type readers, the vector
// functions of the type lists it keeps, the prerequisite reader and the
// terrain types' FindOrAllocate and [TerrainTypes] (wave 15a, rules
// agent). Expected values by hand from the pseudocode and the disassembly
// of 0x66D530 (the clamp constants are the doubles at 0x7ED8A0 and
// 0x7F0DC0, the float 1/60 at 0x7F0DB8). Floats in the INI are scanned as
// floats (ReadDouble's "%f"), so 3.9 is 3.900000095..., truncated to 3;
// TalkBubbleTime's default 300 times the float 1/60 is
// 5.000000260770321, exact in a double, times 60 is 300.0000156...,
// truncated to 300.
// VERIFIES 0x66D530
// VERIFIES 0x4770E0
// VERIFIES 0x71E2A0
// VERIFIES 0x6726D0
// VERIFIES 0x67B500
// VERIFIES 0x67BAC0
// VERIFIES 0x67BCE0
// VERIFIES 0x67BD30
// VERIFIES 0x67BD80
// VERIFIES 0x67B720
// VERIFIES 0x67B8F0
// VERIFIES 0x67BB10
// VERIFIES 0x67BDD0
// VERIFIES 0x67A730
// VERIFIES 0x67A7C0
// VERIFIES 0x67A8A0
// VERIFIES 0x67A090
// VERIFIES 0x4777B0
// VERIFIES 0x679F70
// VERIFIES 0x679FA0
// VERIFIES 0x679FD0
// VERIFIES 0x67A000
// VERIFIES 0x67A030
// VERIFIES 0x67A060
// VERIFIES 0x513190
// VERIFIES 0x5132F0
// VERIFIES 0x513740
// VERIFIES 0x512FA0
// VERIFIES 0x67A190
// VERIFIES 0x513370
// VERIFIES 0x67A210
// VERIFIES 0x512BD0
// VERIFIES 0x67A290
// VERIFIES 0x67BFA0
// VERIFIES 0x67A310
// VERIFIES 0x67C1F0
// VERIFIES 0x67AD80
// VERIFIES 0x67AA80
#include "aircrafttype/aircrafttypeclass.h"
#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "particle/particlesystemtypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "terraintype/terraintypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"
#include "voxelanim/voxelanimtypeclass.h"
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

template<typename T>
bool Named(T const * type, char const * id)
{
	return type != nullptr && std::strcmp(type->ID, id) == 0;
}

// The const * instantiations the executable has for each type list: the
// constructor with a capacity, AddItem, the copy, both assignments and
// VectorClass's destructor (a plain vector owning a copy goes out of scope).
template<typename T>
void CheckTypeVector(char const * what)
{
	T const * const a = reinterpret_cast<T const *>(0x1000);
	T const * const b = reinterpret_cast<T const *>(0x2000);
	DynamicVectorClass<T const *> list(0, nullptr);
	bool ok = list.Count == 0 && list.Capacity == 0 && list.CapacityIncrement == 10;
	ok = ok && list.AddItem(a) && list.AddItem(b) && list.Count == 2 && list.Capacity == 10 && list.Items[1] == b;
	DynamicVectorClass<T const *> copy(list);
	ok = ok && copy.Count == 2 && copy.Capacity == 10 && copy.Items != list.Items && copy.Items[0] == a;
	list.CapacityIncrement = 3;
	DynamicVectorClass<T const *> assigned;
	assigned = list;
	ok = ok && assigned.Count == 2 && assigned.CapacityIncrement == 3 && assigned.Items != list.Items
		&& assigned.Items[1] == b && assigned.IsAllocated;
	{
		VectorClass<T const *> plain;
		plain = list;
		ok = ok && plain.Capacity == 10 && plain.Items != list.Items && plain.Items[0] == a && plain.IsAllocated;
	}
	Check(what, ok);
}

void TestVectors()
{
	CheckTypeVector<UnitTypeClass>("unit vector");
	CheckTypeVector<AircraftTypeClass>("aircraft vector");
	CheckTypeVector<InfantryTypeClass>("infantry vector");
	CheckTypeVector<BuildingTypeClass>("building vector");
	CheckTypeVector<TerrainTypeClass>("terrain vector");
	CheckTypeVector<VoxelAnimTypeClass>("voxel animation vector");

	// The int ones (0x4777B0 copy, 0x67A090 assignment, 0x679F70).
	DynamicVectorClass<int> numbers;
	numbers.AddItem(7);
	numbers.AddItem(8);
	DynamicVectorClass<int> const copy(numbers);
	DynamicVectorClass<int> assigned;
	assigned = copy;
	Check("int vector: copy and assignment", copy.Count == 2 && copy.Items != numbers.Items && assigned.Count == 2
		&& assigned.Items[1] == 8 && assigned.Items != copy.Items);
	{
		VectorClass<int> plain;
		plain = numbers;
		Check("int vector: plain copy", plain.Capacity == numbers.Capacity && plain.Items[0] == 7);
	}
}

void TestPrerequisites()
{
	BuildingTypeClass * const power = BuildingTypeClass::FindOrAllocate("W15RGPOW");
	int const index = BuildingTypeClass::FindIndex("W15RGPOW");
	Check("prerequisites: the building exists", power != nullptr && index >= 0);

	CCINIClass ini;
	ini.WriteString("W15R", "List", "POWER,factory,W15RGPOW,W15RNOSUCH,Barracks,RADAR,tech,PROC");
	DynamicVectorClass<int> defaults;
	defaults.AddItem(42);
	DynamicVectorClass<int> result;
	DynamicVectorClass<int> * const answer = INIClass::GetPrerequisites(&result, &ini, "W15R", "List", defaults);
	// The generic names in any case, a building by its index, an unknown
	// name passed over.
	Check("prerequisites: read", answer == &result && result.Count == 7 && result.Items[0] == -1
		&& result.Items[1] == -2 && result.Items[2] == index && result.Items[3] == -3 && result.Items[4] == -4
		&& result.Items[5] == -5 && result.Items[6] == -6);
	DynamicVectorClass<int> missing;
	INIClass::GetPrerequisites(&missing, &ini, "W15R", "Missing", defaults);
	Check("prerequisites: the defaults without a value", missing.Count == 1 && missing.Items[0] == 42
		&& missing.Items != defaults.Items);
}

void TestTerrain()
{
	Check("terrain: <none> and none are no type", TerrainTypeClass::FindOrAllocate("<none>") == nullptr
		&& TerrainTypeClass::FindOrAllocate("NONE") == nullptr);
	if (!GameNewWorks<TerrainTypeClass>) {
		return;
	}
	TerrainTypeClass * const tree = TerrainTypeClass::FindOrAllocate("W15RTREE");
	Check("terrain: made", Named(tree, "W15RTREE"));
	Check("terrain: found again without case", TerrainTypeClass::FindOrAllocate("w15rtree") == tree);

	RulesClass & rules = *RulesClass::Instance;
	CCINIClass empty;
	Check("terrain types: no keys, false", !rules.Read_TerrainTypes(&empty));
	CCINIClass ini;
	ini.WriteString("TerrainTypes", "0", "W15RTT1");
	ini.WriteString("TerrainTypes", "1", "W15RTREE");
	int const before = TerrainTypeClass::Array.Count;
	Check("terrain types: true", rules.Read_TerrainTypes(&ini));
	// W15RTT1 is made, W15RTREE is found.
	Check("terrain types: one made", TerrainTypeClass::Array.Count == before + 1
		&& Named(TerrainTypeClass::Array.Items[before], "W15RTT1"));
}

void TestGeneral()
{
	RulesClass & rules = *RulesClass::Instance;
	CCINIClass empty;
	rules.SelfHealUnitAmount = 77;
	Check("general: no section, false", !rules.Read_General(&empty) && rules.SelfHealUnitAmount == 77);

	UnitTypeClass * const harvester = UnitTypeClass::FindOrAllocate("W15RHARV");
	rules.HarvesterUnit.Clear();
	rules.HarvesterUnit.AddItem(harvester);
	InfantryTypeClass * const flamer = InfantryTypeClass::FindOrAllocate("W15RFLAMER");
	rules.AnimToInfantry.Clear();
	rules.AnimToInfantry.AddItem(flamer);
	InfantryTypeClass * const tech = InfantryTypeClass::FindOrAllocate("W15RTECH");
	rules.Technician = tech;
	rules.PrerequisiteRadar.Clear();
	rules.PrerequisiteRadar.AddItem(-4);
	rules.PrismSupportModifier = 100;
	rules.DMisl.RaiseRate = 7;
	rules.CMisl.Acceleration = 9.0f;
	rules.CliffBackImpassability = -3;
	rules.TalkBubbleTime = 300;
	rules.ChronoTrigger = true;
	BuildingTypeClass * const power = BuildingTypeClass::FindOrAllocate("W15RGPOW");
	int const powerIndex = BuildingTypeClass::FindIndex("W15RGPOW");

	CCINIClass ini;
	ini.WriteString("General", "DamageFireTypes", "W15RFIRE1,W15RFIRE2");
	ini.WriteString("General", "OreTwinkle", "W15RTWINKLE");
	ini.WriteString("General", "BarrelDebris", "W15RVOX1");
	ini.WriteString("General", "BarrelParticle", "W15RBARRELPS");
	ini.WriteString("General", "DominatorWarhead", "W15RDOMWH");
	ini.WriteString("General", "LargeVisceroid", "W15RVISC");
	ini.WriteString("General", "SelfHealUnitAmount", "4");
	ini.WriteString("General", "PrerequisitePower", "POWER,W15RGPOW");
	ini.WriteString("General", "PrerequisiteProc", "PROC,TECH");
	ini.WriteString("General", "DropPodWeapon", "W15RPODGUN");
	ini.WriteString("General", "DropPodAngle", "2");
	ini.WriteString("General", "TireVoxelDebris", "W15RTIRE");
	ini.WriteString("General", "CliffBackImpassability", "200");
	ini.WriteString("General", "CameraRange", "5");
	ini.WriteString("General", "RepairBay", "W15RDEPOT");
	ini.WriteString("General", "GDIGateOne", "W15RGATE");
	ini.WriteString("General", "BaseUnit", "W15RMCV");
	ini.WriteString("General", "PadAircraft", "W15RORCA,W15RHARP");
	ini.WriteString("General", "Paratrooper", "W15RPARA");
	ini.WriteString("General", "SecretInfantry", "W15RSI1,W15RSI2");
	ini.WriteString("General", "SecretUnits", "W15RSU1");
	ini.WriteString("General", "SecretBuildings", "W15RSB1,W15RSB2,W15RSB3");
	ini.WriteString("General", "ChronoTrigger", "no");
	ini.WriteString("General", "SpyMoneyStealPercent", "0.5");
	ini.WriteString("General", "TeamDelays", "10,20,30");
	ini.WriteString("General", "VeteranRatio", "3");
	ini.WriteString("General", "LightningWarhead", "W15RLIGHT");
	ini.WriteString("General", "PrismType", "W15RPRISM");
	ini.WriteString("General", "V3RocketRaiseRate", "3.9");
	ini.WriteString("General", "V3RocketType", "W15RV3");
	ini.WriteString("General", "DMislAcceleration", "0.75");
	ini.WriteString("General", "VeinholeTypeClass", "W15RVEIN");
	ini.WriteString("General", "DefaultMirageDisguises", "W15RMTREE1,W15RMTREE2");
	ini.WriteString("General", "EngineerCaptureLevel", "0.25");
	Check("general: true", rules.Read_General(&ini));

	if (GameNewWorks<AnimTypeClass>) {
		Check("general: animation list", rules.DamageFireTypes.Count == 2 && Named(rules.DamageFireTypes.Items[1], "W15RFIRE2"));
		Check("general: animation", Named(rules.OreTwinkle, "W15RTWINKLE"));
	}
	if (GameNewWorks<VoxelAnimTypeClass>) {
		Check("general: voxel animations", rules.BarrelDebris.Count == 1 && Named(rules.BarrelDebris.Items[0], "W15RVOX1")
			&& Named(rules.TireVoxelDebris, "W15RTIRE"));
	}
	if (GameNewWorks<ParticleSystemTypeClass>) {
		Check("general: particle system", Named(rules.BarrelParticle, "W15RBARRELPS"));
	}
	Check("general: warheads", Named(rules.DominatorWarhead, "W15RDOMWH") && Named(rules.LightningWarhead, "W15RLIGHT"));
	if (GameNewWorks<WeaponTypeClass>) {
		Check("general: weapon", Named(rules.DropPodWeapon, "W15RPODGUN"));
	}
	Check("general: units", Named(rules.LargeVisceroid, "W15RVISC") && rules.BaseUnit.Count == 1
		&& Named(rules.BaseUnit.Items[0], "W15RMCV"));
	Check("general: HarvesterUnit kept", rules.HarvesterUnit.Count == 1 && rules.HarvesterUnit.Items[0] == harvester);
	Check("general: buildings", rules.RepairBay.Count == 1 && Named(rules.RepairBay.Items[0], "W15RDEPOT")
		&& Named(rules.GDIGateOne, "W15RGATE") && Named(rules.PrismType, "W15RPRISM"));
	Check("general: aircraft", rules.PadAircraft.Count == 2 && Named(rules.PadAircraft.Items[0], "W15RORCA")
		&& Named(rules.PadAircraft.Items[1], "W15RHARP") && Named(rules.V3Rocket.Type, "W15RV3"));
	Check("general: infantry", Named(rules.Paratrooper, "W15RPARA") && rules.Technician == tech
		&& rules.AnimToInfantry.Count == 1 && rules.AnimToInfantry.Items[0] == flamer);
	Check("general: terrain", Named(rules.VeinholeTypeClass, "W15RVEIN") && rules.DefaultMirageDisguises.Count == 2
		&& Named(rules.DefaultMirageDisguises.Items[1], "W15RMTREE2"));
	Check("general: secrets and their sum", rules.SecretInfantry.Count == 2 && rules.SecretUnits.Count == 1
		&& rules.SecretBuildings.Count == 3 && Named(rules.SecretBuildings.Items[2], "W15RSB3") && rules.SecretSum == 6);
	Check("general: prerequisites", power != nullptr && rules.PrerequisitePower.Count == 2
		&& rules.PrerequisitePower.Items[0] == -1 && rules.PrerequisitePower.Items[1] == powerIndex
		&& rules.PrerequisiteProc.Count == 2 && rules.PrerequisiteProc.Items[0] == -6 && rules.PrerequisiteProc.Items[1] == -5
		&& rules.PrerequisiteRadar.Count == 1 && rules.PrerequisiteRadar.Items[0] == -4);
	Check("general: integers, bools, leptons", rules.SelfHealUnitAmount == 4 && !rules.ChronoTrigger
		&& rules.CameraRange == 1280 && rules.VeteranRatio == 3.0);
	Check("general: integer list", rules.TeamDelays.Count == 3 && rules.TeamDelays.Items[2] == 30);
	Check("general: floats", rules.SpyMoneyStealPercent == 0.5f);
	Check("general: DropPodAngle clamped to 3 pi/8", rules.DropPodAngle == 1.1780972450961724);
	Check("general: CliffBackImpassability keeps the low byte", rules.CliffBackImpassability == -56);
	// No key: the field times 100 (the kept quirk).
	Check("general: PrismSupportModifier without a key", rules.PrismSupportModifier == 10000);
	Check("general: RaiseRates truncated, kept without a key", rules.V3Rocket.RaiseRate == 3 && rules.DMisl.RaiseRate == 7);
	Check("general: CMislAcceleration defaults to DMislAcceleration", rules.DMisl.Acceleration == 0.75f
		&& rules.CMisl.Acceleration == 0.75f);
	Check("general: EngineerCaptureLevel twice", rules.EngineerCaptureLevel == 0.25f && rules.EngineerCaptureLevel_ == 0.25f);
	Check("general: TalkBubbleTime kept without a key", rules.TalkBubbleTime == 300);

	// A second read: the other clamp, a percentage, the bubble in units of
	// 60 and the default sign-extended.
	CCINIClass again;
	again.WriteString("General", "DropPodAngle", "0.1");
	again.WriteString("General", "PrismSupportModifier", "150%");
	again.WriteString("General", "TalkBubbleTime", "2");
	rules.CliffBackImpassability = -3;
	Check("general: second read", rules.Read_General(&again));
	Check("general: DropPodAngle clamped to pi/8", rules.DropPodAngle == 0.39269908169872414);
	Check("general: PrismSupportModifier 150%", rules.PrismSupportModifier == 150);
	Check("general: TalkBubbleTime times 60", rules.TalkBubbleTime == 120);
	Check("general: CliffBackImpassability default", rules.CliffBackImpassability == -3);
	Check("general: lists kept", rules.PadAircraft.Count == 2 && rules.SecretSum == 6 && rules.TeamDelays.Count == 3);

	CCINIClass middle;
	middle.WriteString("General", "DropPodAngle", "1");
	Check("general: DropPodAngle within the range", rules.Read_General(&middle) && rules.DropPodAngle == 1.0);
}

} // namespace

int main()
{
	RulesToTheEnd(); // the types made here die announcing themselves to the rules
	TestVectors();
	TestPrerequisites();
	TestTerrain();
	TestGeneral();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
