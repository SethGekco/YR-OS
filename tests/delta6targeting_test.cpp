// Library Delta 6 (Phobos 0.5): delta6targeting.cpp. The iron-curtained
// target keys (Curtain_Blocks, Curtain_Skipped), FixRepairStepCost=
// through TechnoTypeClass::GetRepairStepCost, the per-vehicle mirage
// list, RemoveParasite.Allow= and .Disallow=, and
// DisableOveroptimizationInTargeting= (Full_Scan; the hooks in
// GetFireError, CanAutoTargetObject, GreatestThreat, UnitClass's mirage
// and FootClass::ReceiveDamage are checked by the code review).

#include "w12n_common.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "terraintype/terraintypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <initializer_list>

using namespace W12n;

namespace {

void Read(Library::Id id, CCINIClass & ini, std::initializer_list<TechnoTypeClass *> types,
	std::initializer_list<WeaponTypeClass *> weapons = {}, std::initializer_list<WarheadTypeClass *> warheads = {})
{
	Library::Clear();
	Library::Select(id);
	Library::Read_General(&ini);
	for (WarheadTypeClass * warhead : warheads) {
		Library::Read_Warhead_Type(warhead, &ini);
	}
	for (WeaponTypeClass * weapon : weapons) {
		Library::Read_Weapon_Type(weapon, &ini);
	}
	for (TechnoTypeClass * type : types) {
		Library::Read_Techno_Type(type, &ini);
	}
}

void TestCurtain()
{
	WeaponTypeClass & gun = *new WeaponTypeClass("D6TGUN");     // kept
	WeaponTypeClass & sure = *new WeaponTypeClass("D6TSURE");   // kept
	UnitTypeClass & tank = *new UnitTypeClass("D6TTANK");       // kept
	tank.Weapon[0].WeaponType = &gun;
	tank.Weapon[1].WeaponType = &sure;
	HouseClass & player = *new HouseClass; // kept
	player.IsHumanPlayer = true;
	HouseClass & computer = *new HouseClass; // kept
	computer.IsHumanPlayer = false;
	FakeUnit mine;
	mine.Type = &tank;
	mine.Owner = &player;
	FakeUnit theirs;
	theirs.Type = &tank;
	theirs.Owner = &computer;
	FakeUnit shielded;
	shielded.Type = &tank;
	shielded.Owner = &computer;
	FakeUnit plain;
	plain.Type = &tank;
	plain.Owner = &computer;
	shielded.IronCurtainTimer.StartTime = Unsorted::CurrentFrame;
	shielded.IronCurtainTimer.TimeLeft = 100;
	auto const types = {static_cast<TechnoTypeClass *>(&tank)};
	auto const weapons = {&gun, &sure};
	CCINIClass ini;

	Read(Library::Id::Delta5, ini, types, weapons);
	Check("Delta5: gamemd's answer", Library::Delta6::Curtain_Blocks(&mine, 0, true)
		&& !Library::Delta6::Curtain_Blocks(&theirs, 0, false));
	Check("Delta5: picked by itself", !Library::Delta6::Curtain_Skipped(&mine, 0, &shielded));

	Read(Library::Id::Delta6, ini, types, weapons);
	Check("defaults: a human player's may", !Library::Delta6::Curtain_Blocks(&mine, 0, true));
	Check("defaults: the computer's may not", Library::Delta6::Curtain_Blocks(&theirs, 0, false));
	Check("defaults: a human player's picks one by itself", !Library::Delta6::Curtain_Skipped(&mine, 0, &shielded));

	ini.WriteString("CombatDamage", "CanTarget.IronCurtained", "no");
	ini.WriteString("CombatDamage", "CanTargetAI.IronCurtained", "yes");
	ini.WriteString("CombatDamage", "AutoTarget.IronCurtained", "no");
	ini.WriteString("D6TSURE", "CanTarget.IronCurtained", "yes");
	ini.WriteString("D6TSURE", "AutoTarget.IronCurtained", "yes");
	Read(Library::Id::Delta6, ini, types, weapons);
	Check("[CombatDamage] no: a human player's may not", Library::Delta6::Curtain_Blocks(&mine, 0, false));
	Check("CanTargetAI yes: the computer's may", !Library::Delta6::Curtain_Blocks(&theirs, 0, false));
	Check("the weapon's own yes wins", !Library::Delta6::Curtain_Blocks(&mine, 1, false));
	Check("AutoTarget no: a human player's leaves it", Library::Delta6::Curtain_Skipped(&mine, 0, &shielded));
	Check("... not one without the curtain", !Library::Delta6::Curtain_Skipped(&mine, 0, &plain));
	Check("... the weapon's own yes picks it", !Library::Delta6::Curtain_Skipped(&mine, 1, &shielded));
	Check("the computer is not asked", !Library::Delta6::Curtain_Skipped(&theirs, 0, &shielded));
	Library::Clear();
}

void TestRepairCost()
{
	RulesClass & rules = *RulesClass::Instance;
	int const step = rules.RepairStep;
	double const percent = rules.RepairPercent;
	rules.RepairStep = 8;
	rules.RepairPercent = 1.0;
	BuildingTypeClass & hall = *new BuildingTypeClass("D6THALL"); // kept
	hall.Cost = 1000;
	hall.Strength = 150;
	TechnoTypeClass const & type = hall;
	CCINIClass ini;
	ini.WriteString("General", "FixRepairStepCost", "yes");
	Read(Library::Id::Delta5, ini, {&hall});
	// 150 / 8 = 18 steps; 1000 / 18 = 55.
	CheckIs("Delta5: gamemd's cut steps", type.GetRepairStepCost(), 55);
	Read(Library::Id::Delta6, ini, {&hall});
	// 1000 x 8 / 150 = 53.3.
	CheckIs("FixRepairStepCost=yes: 53", type.GetRepairStepCost(), 53);
	hall.Cost = 10;
	CheckIs("at least 1", type.GetRepairStepCost(), 1);
	hall.Cost = 1000;
	ini.WriteString("General", "FixRepairStepCost", "no");
	Read(Library::Id::Delta6, ini, {&hall});
	CheckIs("no: gamemd's", type.GetRepairStepCost(), 55);
	Library::Clear();
	rules.RepairStep = step;
	rules.RepairPercent = percent;
}

void TestMirage()
{
	TerrainTypeClass & oak = *TerrainTypeClass::FindOrAllocate("D6TOAK");
	TerrainTypeClass & pine = *TerrainTypeClass::FindOrAllocate("D6TPINE");
	TerrainTypeClass & elm = *TerrainTypeClass::FindOrAllocate("D6TELM");
	TerrainTypeClass * const stock[] = {&oak, &pine};
	UnitTypeClass & mirage = *new UnitTypeClass("D6TMIRAGE"); // kept
	UnitTypeClass & other = *new UnitTypeClass("D6TOTHER");   // kept
	CCINIClass ini;
	ini.WriteString("D6TMIRAGE", "DefaultMirageDisguises", "D6TELM");
	auto const types = {static_cast<TechnoTypeClass *>(&mirage), static_cast<TechnoTypeClass *>(&other)};
	Read(Library::Id::Delta5, ini, types);
	Check("Delta5: [General]'s list", Library::Delta6::Mirage_Count(&mirage, 2) == 2
		&& Library::Delta6::Mirage_Disguise(&mirage, 1, stock) == &pine);
	Read(Library::Id::Delta6, ini, types);
	Check("its own list", Library::Delta6::Mirage_Count(&mirage, 2) == 1
		&& Library::Delta6::Mirage_Disguise(&mirage, 0, stock) == &elm);
	Check("another vehicle: [General]'s", Library::Delta6::Mirage_Count(&other, 2) == 2
		&& Library::Delta6::Mirage_Disguise(&other, 0, stock) == &oak);
	ini.WriteString("D6TMIRAGE", "DefaultMirageDisguises", "");
	Read(Library::Id::Delta6, ini, types);
	Check("given empty: [General]'s", Library::Delta6::Mirage_Count(&mirage, 2) == 2);
	Library::Clear();
}

void TestParasites()
{
	UnitTypeClass & squid = *new UnitTypeClass("D6TSQUID"); // kept
	UnitTypeClass & bug = *new UnitTypeClass("D6TBUG");     // kept
	WarheadTypeClass & picky = *new WarheadTypeClass("D6TPICKY"); // kept
	WarheadTypeClass & loose = *new WarheadTypeClass("D6TLOOSE"); // kept
	WarheadTypeClass & plainHead = *new WarheadTypeClass("D6TPLAINWH"); // kept
	FakeUnit squidOne;
	squidOne.Type = &squid;
	FakeUnit bugOne;
	bugOne.Type = &bug;
	CCINIClass ini;
	ini.WriteString("D6TPICKY", "RemoveParasite.Allow", "D6TSQUID");
	ini.WriteString("D6TLOOSE", "RemoveParasite.Disallow", "d6tsquid");
	auto const types = {static_cast<TechnoTypeClass *>(&squid), static_cast<TechnoTypeClass *>(&bug)};
	auto const warheads = {&picky, &loose, &plainHead};
	Read(Library::Id::Delta5, ini, types, {}, warheads);
	Check("Delta5: any", Library::Delta6::Parasite_Removable(&picky, &bugOne));
	Read(Library::Id::Delta6, ini, types, {}, warheads);
	Check("Allow=: the listed", Library::Delta6::Parasite_Removable(&picky, &squidOne));
	Check("Allow=: not the rest", !Library::Delta6::Parasite_Removable(&picky, &bugOne));
	Check("Disallow=: not the listed", !Library::Delta6::Parasite_Removable(&loose, &squidOne));
	Check("Disallow=: the rest", Library::Delta6::Parasite_Removable(&loose, &bugOne));
	Check("neither: any", Library::Delta6::Parasite_Removable(&plainHead, &squidOne));
	Library::Clear();
}

void TestFullScan()
{
	CCINIClass ini;
	ini.WriteString("General", "DisableOveroptimizationInTargeting", "yes");
	Read(Library::Id::Delta5, ini, {});
	Check("Delta5: gamemd's shortcut", !Library::Delta6::Full_Scan());
	Read(Library::Id::Delta6, ini, {});
	Check("yes: the whole search", Library::Delta6::Full_Scan());
	Library::Clear();
	Check("cleared: the shortcut", !Library::Delta6::Full_Scan());
}

} // namespace

int main()
{
	static World world;
	TestCurtain();
	TestRepairCost();
	TestMirage();
	TestParasites();
	TestFullScan();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
