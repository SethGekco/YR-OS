// The rules' [CombatDamage] and [AI] readers, the vector functions they use
// for their smudge and building lists, and the particle systems' own
// sections (wave 15a, rules agent). Expected values by hand from the
// pseudocode and the disassembly; the chopped floats from a small Python
// model (a double cut toward zero to single precision: 0.1 and 0.2 give the
// float below 0.1f and 0.2f), the percentages in 256ths likewise (1 gives
// 2, 50 gives 128, 99 gives 253, 100 and more 255, 0 and less 0).
// VERIFIES 0x66BBB0
// VERIFIES 0x474810
// VERIFIES 0x67AE00
// VERIFIES 0x67AFF0
// VERIFIES 0x67B100
// VERIFIES 0x67C280
// VERIFIES 0x672AE0
// VERIFIES 0x67B550
// VERIFIES 0x5AC400
// VERIFIES 0x5AC430
// VERIFIES 0x5AC900
// VERIFIES 0x5AD660
// VERIFIES 0x5AD7D0
// VERIFIES 0x67B180
// VERIFIES 0x67A110
// VERIFIES 0x67A570
// VERIFIES 0x6442D0
// VERIFIES 0x476340
#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ini/cciniclass.h"
#include "particle/particlesystemtypeclass.h"
#include "particle/particletypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/gamenew.h"
#include "smudge/smudgetypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "w12a_typerules.h"

#include <cmath>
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

void TestPercent256()
{
	CCINIClass ini;
	ini.WriteString("W15R", "One", "1");
	ini.WriteString("W15R", "Half", "50");
	ini.WriteString("W15R", "Most", "99");
	ini.WriteString("W15R", "All", "100");
	ini.WriteString("W15R", "More", "150");
	ini.WriteString("W15R", "Zero", "0");
	ini.WriteString("W15R", "Below", "-5");
	ini.WriteString("W15R", "MinusOne", "-1");
	Check("percent256: 1, 50, 99", ini.ReadPercent256("W15R", "One", 7) == 2 && ini.ReadPercent256("W15R", "Half", 7) == 128
		&& ini.ReadPercent256("W15R", "Most", 7) == 253);
	Check("percent256: 100 and more is 255", ini.ReadPercent256("W15R", "All", 7) == 255
		&& ini.ReadPercent256("W15R", "More", 7) == 255);
	Check("percent256: 0 and less is 0", ini.ReadPercent256("W15R", "Zero", 7) == 0
		&& ini.ReadPercent256("W15R", "Below", 7) == 0);
	// -1 is the reader's own default: the caller's default comes back.
	Check("percent256: -1 and missing", ini.ReadPercent256("W15R", "MinusOne", 7) == 7
		&& ini.ReadPercent256("W15R", "Missing", 7) == 7);
}

void TestVectors()
{
	// The smudge instantiation (0x67AFF0, 0x67B100, 0x67C280, 0x67AE00).
	SmudgeTypeClass const * const a = reinterpret_cast<SmudgeTypeClass const *>(0x1000);
	SmudgeTypeClass const * const b = reinterpret_cast<SmudgeTypeClass const *>(0x2000);
	DynamicVectorClass<SmudgeTypeClass const *> smudges(0, nullptr);
	Check("smudge vector: empty, growth 10", smudges.Count == 0 && smudges.Capacity == 0 && smudges.CapacityIncrement == 10);
	Check("smudge vector: add", smudges.AddItem(a) && smudges.AddItem(b) && smudges.Count == 2
		&& smudges.Capacity == 10 && smudges.Items[1] == b);
	DynamicVectorClass<SmudgeTypeClass const *> copy(smudges);
	Check("smudge vector: copy", copy.Count == 2 && copy.Capacity == 10 && copy.Items != smudges.Items
		&& copy.Items[0] == a);
	VectorClass<SmudgeTypeClass const *> plain;
	plain = smudges;
	Check("smudge vector: assignment copies the storage", plain.Capacity == 10 && plain.Items[1] == b);

	// The building instantiation (0x5AC400, 0x5AC900, 0x5AD7D0, 0x5AD660,
	// 0x5AC430, 0x67B180; 0x67A110 is the same assignment).
	BuildingTypeClass const * const c = reinterpret_cast<BuildingTypeClass const *>(0x3000);
	DynamicVectorClass<BuildingTypeClass const *> made;
	Check("building vector: default", made.Items == nullptr && made.Capacity == 0 && made.IsInitialized
		&& !made.IsAllocated && made.Count == 0 && made.CapacityIncrement == 10);
	DynamicVectorClass<BuildingTypeClass const *> buildings(0, nullptr);
	Check("building vector: add", buildings.AddItem(c) && buildings.Count == 1 && buildings.Capacity == 10);
	DynamicVectorClass<BuildingTypeClass const *> copied(buildings);
	Check("building vector: copy", copied.Count == 1 && copied.Items[0] == c && copied.Items != buildings.Items);
	buildings.CapacityIncrement = 4;
	made = buildings;
	Check("building vector: assignment", made.Count == 1 && made.CapacityIncrement == 4 && made.Items[0] == c
		&& made.IsAllocated);
	VectorClass<BuildingTypeClass const *> base;
	base = buildings;
	Check("building vector: VectorClass's assignment", base.Capacity == 10 && base.Items[0] == c);

	// The int assignment 0x67A570.
	DynamicVectorClass<int> numbers;
	numbers.AddItem(3);
	numbers.AddItem(4);
	DynamicVectorClass<int> other;
	other = numbers;
	Check("int vector: assignment", other.Count == 2 && other.Items[1] == 4 && other.Items != numbers.Items);
}

void TestCombatDamage()
{
	RulesClass & rules = *RulesClass::Instance;
	CCINIClass empty;
	rules.IvanDamage = 77;
	Check("combat damage: no section, false", !rules.Read_CombatDamage(&empty) && rules.IvanDamage == 77);

	SmudgeTypeClass * const kept = SmudgeTypeClass::FindOrAllocate("W15RCR1");
	rules.Scorches1.Clear();
	if (kept != nullptr) {
		rules.Scorches1.AddItem(kept);
	}
	WarheadTypeClass * const keptHead = WarheadTypeClass::FindOrAllocate("W15RKEEP");
	rules.C4Warhead = keptHead;
	rules.Incoming = 9;
	rules.TurboBoost = 1.5;
	rules.OverloadCount.Clear();
	rules.OverloadCount.AddItem(50);

	CCINIClass ini;
	ini.WriteString("CombatDamage", "IvanDamage", "300");
	ini.WriteString("CombatDamage", "TiberiumStrength", "12");
	ini.WriteString("CombatDamage", "Scorches", "W15RSC1,W15RSC2");
	ini.WriteString("CombatDamage", "SplashList", "W15RSPL1,W15RSPL2,W15RSPL3");
	ini.WriteString("CombatDamage", "FlameDamage", "W15RFLAME");
	ini.WriteString("CombatDamage", "DeathWeapon", "W15RDEATH");
	ini.WriteString("CombatDamage", "OccupyDamageMultiplier", "0.1");
	ini.WriteString("CombatDamage", "OverloadDamage", "10,20,30");
	ini.WriteString("CombatDamage", "DrainAnimationType", "W15RDRAIN");
	ini.WriteString("CombatDamage", "DefaultSparkSystem", "W15RSPARK");
	ini.WriteString("CombatDamage", "CanDetonateTimeBomb", "yes");
	ini.WriteString("CombatDamage", "TurboBoost", "2.5");
	ini.WriteString("CombatDamage", "BallisticScatter", "1.5");
	ini.WriteString("CombatDamage", "Incoming", "50");
	ini.WriteString("CombatDamage", "TreeTargeting", "true");
	ini.WriteString("CombatDamage", "CollapseChance", "40");
	Check("combat damage: true", rules.Read_CombatDamage(&ini));
	Check("combat damage: integers", rules.IvanDamage == 300 && rules.TiberiumStrength == 12 && rules.CollapseChance == 40);
	if (GameNewWorks<SmudgeTypeClass>) {
		Check("combat damage: Scorches rebuilt", rules.Scorches.Count == 2 && Named(rules.Scorches.Items[0], "W15RSC1")
			&& Named(rules.Scorches.Items[1], "W15RSC2"));
	}
	// Scorches1 has no value: the list is copied over itself.
	Check("combat damage: Scorches1 kept", rules.Scorches1.Count == (kept != nullptr ? 1 : 0)
		&& (kept == nullptr || rules.Scorches1.Items[0] == kept));
	if (GameNewWorks<AnimTypeClass>) {
		Check("combat damage: SplashList", rules.SplashList.Count == 3 && Named(rules.SplashList.Items[2], "W15RSPL3"));
		Check("combat damage: DrainAnimationType", Named(rules.DrainAnimationType, "W15RDRAIN"));
	}
	Check("combat damage: warheads", Named(rules.FlameDamage, "W15RFLAME") && rules.C4Warhead == keptHead);
	if (GameNewWorks<WeaponTypeClass>) {
		Check("combat damage: DeathWeapon", Named(rules.DeathWeapon, "W15RDEATH"));
	}
	if (GameNewWorks<ParticleSystemTypeClass>) {
		Check("combat damage: DefaultSparkSystem", Named(rules.DefaultSparkSystem, "W15RSPARK"));
	}
	// 0.1 read as the float 0.1f (ReadDouble scans a float), then chopped:
	// 0.1f itself.
	Check("combat damage: float", rules.OccupyDamageMultiplier == 0.1f);
	Check("combat damage: OverloadDamage read, OverloadCount kept", rules.OverloadDamage.Count == 3
		&& rules.OverloadDamage.Items[2] == 30 && rules.OverloadCount.Count == 1 && rules.OverloadCount.Items[0] == 50);
	Check("combat damage: bools", rules.CanDetonateTimeBomb && rules.TreeTargeting);
	Check("combat damage: doubles and leptons", rules.TurboBoost == 2.5 && rules.BallisticScatter == 384);
	Check("combat damage: Incoming in 256ths", rules.Incoming == 128);
	Check("combat damage: no shapes without files", rules.BOMBCURS_SHP == nullptr && rules.CHRONOSK_SHP == nullptr);
}

void TestAI()
{
	RulesClass & rules = *RulesClass::Instance;
	CCINIClass empty;
	rules.WarLimit = 9;
	Check("ai: no section, false", !rules.Read_AI(&empty) && rules.WarLimit == 9);

	BuildingTypeClass * const yard = BuildingTypeClass::FindOrAllocate("W15RGAYARD");
	rules.BuildPower.Clear();
	rules.BuildPower.AddItem(yard);
	rules.EWGates.Clear();
	rules.EWGates.AddItem(yard);
	rules.AIForcePredictionFudge.Clear();
	rules.AIForcePredictionFudge.AddItem(5);

	CCINIClass ini;
	ini.WriteString("AI", "BuildConst", "W15RGACNST,W15RNACNST");
	ini.WriteString("AI", "BuildRadar", "w15rgayard");
	ini.WriteString("AI", "NSGates", "W15RGAGATE_A,,W15RLATER");
	ini.WriteString("AI", "AIForcePredictionFudge", "1,2");
	ini.WriteString("AI", "AttackInterval", "1.5");
	ini.WriteString("AI", "WarLimit", "3");
	ini.WriteString("AI", "Paranoid", "no");
	ini.WriteString("AI", "ComputerBaseDefenseResponse", "6");
	Check("ai: true", rules.Read_AI(&ini));
	Check("ai: BuildConst rebuilt", rules.BuildConst.Count == 2 && Named(rules.BuildConst.Items[0], "W15RGACNST")
		&& Named(rules.BuildConst.Items[1], "W15RNACNST"));
	Check("ai: BuildPower kept", rules.BuildPower.Count == 1 && rules.BuildPower.Items[0] == yard);
	Check("ai: BuildRadar found without case", rules.BuildRadar.Count == 1 && rules.BuildRadar.Items[0] == yard);
	// The gates' reader (0x67B550): strtok skips the empty piece, so both
	// names are read; EWGates has no value and is kept.
	Check("ai: NSGates", rules.NSGates.Count == 2 && Named(rules.NSGates.Items[0], "W15RGAGATE_A")
		&& Named(rules.NSGates.Items[1], "W15RLATER"));
	Check("ai: EWGates kept", rules.EWGates.Count == 1 && rules.EWGates.Items[0] == yard);
	Check("ai: fudge", rules.AIForcePredictionFudge.Count == 2 && rules.AIForcePredictionFudge.Items[1] == 2);
	Check("ai: numbers", rules.AttackInterval == 1.5 && rules.WarLimit == 3 && !rules.Paranoid
		&& rules.ComputerBaseDefenseResponse == 6);
}

void TestParticleSystemType()
{
	float result[3] = {9.0f, 9.0f, 9.0f};
	float const defaults[3] = {1.0f, 2.0f, 3.0f};
	CCINIClass ini;
	ini.WriteString("W15R", "Three", "0.1,-1.25,0.2");
	ini.WriteString("W15R", "Two", "4,5");
	ini.Read3Floats(result, "W15R", "Three", defaults);
	Check("3 floats: chopped", result[0] == std::nextafter(0.1f, 0.0f) && result[1] == -1.25f
		&& result[2] == std::nextafter(0.2f, 0.0f));
	ini.Read3Floats(result, "W15R", "Missing", defaults);
	Check("3 floats: the defaults", result[0] == 1.0f && result[1] == 2.0f && result[2] == 3.0f);
	if constexpr (Fixes::Enabled) {
		// Fixed (ReadThreeFloatsMissingPiece): a missing third piece reads
		// 0 (the executable hands atof null).
		ini.Read3Floats(result, "W15R", "Two", defaults);
		Check("3 floats: two pieces (fixed)", result[0] == 4.0f && result[1] == 5.0f && result[2] == 0.0f);
	}

	if (!GameNewWorks<ParticleSystemTypeClass>) {
		return;
	}
	ParticleSystemTypeClass * const type = ParticleSystemTypeClass::FindOrAllocate("W15RPSYS");
	Check("particle system: made", type != nullptr);
	if (type == nullptr) {
		return;
	}
	CCINIClass sections;
	sections.WriteString("W15RPSYS", "HoldsWhat", "W15RPART");
	sections.WriteString("W15RPSYS", "Spawns", "yes");
	sections.WriteString("W15RPSYS", "SpawnFrames", "4");
	sections.WriteString("W15RPSYS", "Slowdown", "0.1");
	sections.WriteString("W15RPSYS", "BehavesLike", "Fire");
	sections.WriteString("W15RPSYS", "SpawnDirection", "0,0.5,-1");
	sections.WriteString("W15RPSYS", "SpiralRadius", "2.5");
	sections.WriteString("W15RPSYS", "Laser", "yes");
	sections.WriteString("W15RPSYS", "LaserColor", "10,20,30");
	sections.WriteString("W15RPSYS", "LightSize", "6");
	Check("particle system: true", type->LoadFromINI(&sections));
	Check("particle system: holds", GameNewWorks<ParticleTypeClass> ? type->HoldsWhat >= 0 : true);
	Check("particle system: numbers", type->Spawns && type->SpawnFrames == 4 && type->LightSize == 6
		&& type->Slowdown == 0.1f && type->SpiralRadius == 2.5);
	Check("particle system: behaves like fire", type->BehavesLike == 2);
	Check("particle system: direction", type->SpawnDirection[0] == 0.0f && type->SpawnDirection[1] == 0.5f
		&& type->SpawnDirection[2] == -1.0f);
	Check("particle system: laser", type->Laser && type->LaserColor.R == 10 && type->LaserColor.G == 20
		&& type->LaserColor.B == 30);
	// A second read without BehavesLike: -1.
	CCINIClass bare;
	bare.WriteString("W15RPSYS", "Spawns", "no");
	Check("particle system: missing BehavesLike is -1", type->LoadFromINI(&bare) && type->BehavesLike == -1
		&& !type->Spawns && type->SpawnFrames == 4);
}

} // namespace

int main()
{
	RulesToTheEnd(); // the types made here die announcing themselves to the rules
	TestPercent256();
	TestVectors();
	TestCombatDamage();
	TestAI();
	TestParticleSystemType();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
