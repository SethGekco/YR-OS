// Library Gamma 2 (Ares 0.2): the AI respects BuildLimit= when it makes
// teams; [GlobalControls] AllowBypassBuildLimit= by difficulty.

#include "w10a_world.h"
#include "fakes.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "team/taskforceclass.h"
#include "team/teamtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <memory>

using namespace W10a;

namespace {

void TestLimits()
{
	UnitTypeClass & tank = *new UnitTypeClass("G2LIMTNK"); // kept: types outlive the arrays
	UnitTypeClass & jeep = *new UnitTypeClass("G2LIMJEP");
	tank.BuildLimit = 3;
	jeep.BuildLimit = -2; // what was ever built: not this check's
	HouseTypeClass country;
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	house->AIDifficulty = 0; // hard
	auto other = std::make_unique<HouseClass>();
	other->Type = &country;

	TaskForceClass & force = *new TaskForceClass("G2LIMTF");
	force.CountEntries = 2;
	force.Entries[0].Amount = 2;
	force.Entries[0].Type = &tank;
	force.Entries[1].Amount = 9;
	force.Entries[1].Type = &jeep;
	TeamTypeClass & team = *new TeamTypeClass("G2LIMTT");
	team.TaskForce = &force;

	FakeUnit units[4];
	TechnoClass * listed[4];
	for (int i = 0; i < 4; ++i) {
		units[i].Type = &tank;
		units[i].Owner = house.get();
		units[i].IsAlive = true;
		listed[i] = &units[i];
	}
	units[3].Owner = other.get();
	LentArray<TechnoClass *> lent(TechnoClass::Array, listed, 2); // two of the house's, free
	int busyMark = 0;
	TeamClass * const someTeam = reinterpret_cast<TeamClass *>(&busyMark); // compared only

	Library::Clear();
	force.Entries[0].Amount = 4;
	Check("gamemd: no check", !Library::Gamma2::Team_Over_Limit(house.get(), &team));
	Library::Select(Library::Id::Gamma2);
	Check("four tanks with a limit of three: none", Library::Gamma2::Team_Over_Limit(house.get(), &team));
	force.Entries[0].Amount = 3;
	Check("three, two free: one built, three in all", !Library::Gamma2::Team_Over_Limit(house.get(), &team));
	units[0].Team = someTeam;
	Check("one of them in a team: four in all", Library::Gamma2::Team_Over_Limit(house.get(), &team));
	force.Entries[0].Amount = 1;
	Check("one, a free one there: nothing built", !Library::Gamma2::Team_Over_Limit(house.get(), &team));
	force.Entries[0].Amount = 2;
	Check("two, one free and one busy: three in all", !Library::Gamma2::Team_Over_Limit(house.get(), &team));
	units[1].Team = someTeam;
	Check("two, both busy: four in all", Library::Gamma2::Team_Over_Limit(house.get(), &team));
	units[1].IsAlive = false;
	Check("a dead one is not counted", !Library::Gamma2::Team_Over_Limit(house.get(), &team));
	units[1].IsAlive = true;
	{
		LentArray<TechnoClass *> lentAll(TechnoClass::Array, listed, 4);
		units[2].Team = someTeam;
		Check("another house's tank is not counted", Library::Gamma2::Team_Over_Limit(house.get(), &team)
			&& !Library::Gamma2::Team_Over_Limit(other.get(), &team));
		units[2].Team = nullptr;
	}

	// The bypass, by difficulty (easy, medium, hard); only yes counts.
	CCINIClass rules;
	rules.WriteString("GlobalControls", "AllowBypassBuildLimit", "no, Yes ,true");
	CCINIClass map;
	map.WriteString("GlobalControls", "AllowBypassBuildLimit", "yes,yes,yes");
	CCINIClass * const oldRules = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	Library::Read_General(&map);
	Check("a map's list: not read", Library::Gamma2::Team_Over_Limit(house.get(), &team));
	Library::Read_General(&rules);
	Check("hard: true is not yes", Library::Gamma2::Team_Over_Limit(house.get(), &team));
	house->AIDifficulty = 1;
	Check("medium: Yes lets it through", !Library::Gamma2::Team_Over_Limit(house.get(), &team));
	house->AIDifficulty = 2;
	Check("easy: no", Library::Gamma2::Team_Over_Limit(house.get(), &team));
	rules.WriteString("GlobalControls", "AllowBypassBuildLimit", "yes");
	Library::Read_General(&rules);
	Check("a short list: easy yes", !Library::Gamma2::Team_Over_Limit(house.get(), &team));
	house->AIDifficulty = 1;
	Check("a short list: the rest no", Library::Gamma2::Team_Over_Limit(house.get(), &team));
	CCINIClass::INI_Rules = oldRules;

	Library::Clear();
	house->AIDifficulty = 2;
	Library::Select(Library::Id::Gamma2);
	Check("cleared: no bypass", Library::Gamma2::Team_Over_Limit(house.get(), &team));
	team.TaskForce = nullptr;
	Check("no task force: nothing to check", !Library::Gamma2::Team_Over_Limit(house.get(), &team));
	Library::Clear();

	for (FakeUnit & unit : units) {
		unit.Team = nullptr;
		unit.Owner = nullptr;
		unit.Type = nullptr;
	}
	TaskForceClass::Array.Clear();
	TeamTypeClass::Array.Clear();
}

} // namespace

int main()
{
	static World world;
	TestLimits();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
