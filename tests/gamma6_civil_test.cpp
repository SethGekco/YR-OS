// Library Gamma 6 (Ares 0.7): civilian enemies and team retaliation. A
// CivilianEnemy=yes type is never neutral to auto-targeting; with
// AutoRepel= (computer players) or PlayerAutoRepel= (human players) a
// civilian attacking an allied object is not either. With TeamRetaliate=
// the members of a team without a target take the offender who hurt one of
// them. The hooks (TechnoClass::CanAutoTargetObject's neutral tests,
// TeamClass::TookDamage's end) are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

void Own(TechnoClass & techno, HouseClass & house)
{
	techno.Owner = &house;
	techno.IsAlive = true;
	techno.InLimbo = false;
}

void TestCivilians()
{
	static HouseTypeClass playerType;
	static HouseTypeClass civilianType;
	civilianType.MultiplayPassive = true;
	HouseClass & player = *new HouseClass; // kept
	HouseClass & civilians = *new HouseClass; // kept
	player.Type = &playerType;
	player.ArrayIndex = 0;
	player.Allies = 0;
	civilians.Type = &civilianType;
	civilians.ArrayIndex = 1;
	civilians.Allies = 0;

	WeaponTypeClass & gun = *new WeaponTypeClass("G6CIVGUN"); // kept
	UnitTypeClass & tank = *new UnitTypeClass("G6CIVTANK"); // kept
	tank.Weapon[0].WeaponType = &gun;
	UnitTypeClass & viscType = *new UnitTypeClass("G6VISC"); // kept
	UnitTypeClass & cowType = *new UnitTypeClass("G6COW"); // kept
	FakeUnit guard;
	guard.Type = &tank;
	Own(guard, player);
	FakeUnit plant;
	plant.Type = &tank;
	Own(plant, player);
	FakeUnit visc;
	visc.Type = &viscType;
	Own(visc, civilians);
	visc.Target = &plant;
	FakeUnit cow;
	cow.Type = &cowType;
	Own(cow, civilians);

	CCINIClass ini;
	ini.WriteString("CombatDamage", "AutoRepel", "yes");
	ini.WriteString("G6COW", "CivilianEnemy", "yes");

	Library::Clear();
	Library::Read_General(&ini);
	Library::Read_Techno_Type(&cowType, &ini);
	Check("gamemd: a civilian stays neutral", !Library::Gamma6::Civilian_Enemy(&guard, &visc)
		&& !Library::Gamma6::Civilian_Enemy(&guard, &cow));

	Library::Select(Library::Id::Gamma6);
	CCINIClass empty;
	Library::Read_General(&empty);
	Check("gamma6: no keys, neutral", !Library::Gamma6::Civilian_Enemy(&guard, &visc));
	Library::Read_General(&ini);
	Library::Read_Techno_Type(&cowType, &ini);
	Library::Read_Techno_Type(&viscType, &ini);
	Check("gamma6: AutoRepel, a civilian attacking an ally", Library::Gamma6::Civilian_Enemy(&guard, &visc));
	visc.Target = nullptr;
	Check("gamma6: AutoRepel, an idle civilian stays neutral", !Library::Gamma6::Civilian_Enemy(&guard, &visc));
	visc.Target = &guard;
	Check("gamma6: AutoRepel, attacking the searcher itself", Library::Gamma6::Civilian_Enemy(&guard, &visc));
	player.IsHumanPlayer = true;
	Check("gamma6: a human player needs PlayerAutoRepel", !Library::Gamma6::Civilian_Enemy(&guard, &visc));
	ini.WriteString("CombatDamage", "PlayerAutoRepel", "yes");
	Library::Read_General(&ini);
	Check("gamma6: PlayerAutoRepel", Library::Gamma6::Civilian_Enemy(&guard, &visc));
	player.IsHumanPlayer = false;
	Check("gamma6: CivilianEnemy=yes, idle", Library::Gamma6::Civilian_Enemy(&guard, &cow));
	Library::Clear();
}

void TestTeam()
{
	static HouseTypeClass plainType;
	HouseClass & team = *new HouseClass; // kept
	HouseClass & enemy = *new HouseClass; // kept
	team.Type = &plainType;
	team.ArrayIndex = 0;
	team.Allies = 0;
	enemy.Type = &plainType;
	enemy.ArrayIndex = 2;
	enemy.Allies = 0;
	WeaponTypeClass & gun = *new WeaponTypeClass("G6TEAMGUN"); // kept
	UnitTypeClass & armed = *new UnitTypeClass("G6TEAMTANK"); // kept
	armed.Weapon[0].WeaponType = &gun;
	UnitTypeClass & bare = *new UnitTypeClass("G6TEAMTRUCK"); // kept
	UnitTypeClass & hover = *new UnitTypeClass("G6TEAMHOVER"); // kept
	hover.Weapon[0].WeaponType = &gun;
	hover.ConsideredAircraft = true;

	FakeUnit first;
	FakeUnit busy;
	FakeUnit truck;
	FakeUnit flier;
	first.Type = &armed;
	busy.Type = &armed;
	truck.Type = &bare;
	flier.Type = &hover;
	for (FakeUnit * member : {&first, &busy, &truck, &flier}) {
		Own(*member, team);
	}
	first.NextTeamMember = &busy;
	busy.NextTeamMember = &truck;
	truck.NextTeamMember = &flier;
	FakeUnit earlier;
	earlier.Type = &armed;
	Own(earlier, enemy);
	busy.Target = &earlier;
	FakeUnit offender;
	offender.Type = &armed;
	Own(offender, enemy);

	CCINIClass ini;
	ini.WriteString("General", "TeamRetaliate", "yes");
	Library::Clear();
	Library::Read_General(&ini);
	Library::Gamma6::Team_Retaliate(&first, &team, &offender);
	Check("gamemd: no retaliation", first.TargetsSet == 0);

	Library::Select(Library::Id::Gamma6);
	CCINIClass empty;
	Library::Read_General(&empty);
	Library::Gamma6::Team_Retaliate(&first, &team, &offender);
	Check("gamma6: TeamRetaliate not given, none", first.TargetsSet == 0);
	Library::Read_General(&ini);
	FakeUnit friendly;
	friendly.Type = &armed;
	Own(friendly, team);
	Library::Gamma6::Team_Retaliate(&first, &team, &friendly);
	Check("gamma6: an allied offender, none", first.TargetsSet == 0);
	FakeUnit floater;
	floater.Type = &hover;
	Own(floater, enemy);
	Library::Gamma6::Team_Retaliate(&first, &team, &floater);
	Check("gamma6: a ConsideredAircraft offender, none", first.TargetsSet == 0);
	Library::Gamma6::Team_Retaliate(&first, &team, &offender);
	// (The fake records SetTarget: LastTargetSet.)
	Check("gamma6: an idle armed member takes the offender", first.TargetsSet == 1 && first.LastTargetSet == &offender);
	Check("gamma6: a member's own target stands", busy.TargetsSet == 0 && busy.Target == &earlier);
	Check("gamma6: unarmed and ConsideredAircraft members stay", truck.TargetsSet == 0 && flier.TargetsSet == 0);
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestCivilians();
	TestTeam();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
