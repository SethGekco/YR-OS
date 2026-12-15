// Library Delta 3 (Phobos 0.3 and 0.3.0.1), batch d-9a: the AI's team
// script actions (src/library/delta3scripts.cpp): the attacks on target
// groups and [AITargetTypes] lists (nearer, farther, kill and reward,
// waiting), a move to a friendly building (CloseEnough, 12001), the AI
// trigger weights, 14003, the timed jumps, 16003, 16004 and 16005, 10104, 10102's
// regroup and a team's state going with it. The hooks (TeamClass's step
// and update, ~TeamClass, ObjectClass::ReceiveDamage's death) are checked
// by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "aitrigger/aitriggertypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "side/sideclass.h"
#include "team/scriptclass.h"
#include "team/scripttypeclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <memory>

using namespace W12n;

namespace {

void Choose(Library::Id id)
{
	Library::Clear();
	Library::Select(id);
}

CoordStruct Cell(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

void Place(TechnoClass & techno, HouseClass * owner, int x, int y)
{
	techno.Owner = owner;
	techno.IsAlive = true;
	techno.IsOnMap = true;
	techno.InLimbo = false;
	techno.Health = 100;
	techno.Location = Cell(x, y);
}

// One script line run from its first pass; true when it is the library's.
bool Run(TeamClass & team, int action, int argument, bool firstPass = true)
{
	ScriptActionNode node{};
	node.Action = action;
	node.Argument = argument;
	if (firstPass) {
		team.StepCompleted = false;
	}
	return Library::Delta3::Script_Step(&team, node, firstPass);
}

void Read_Rules(CCINIClass & rules)
{
	CCINIClass * const saved = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	Library::Delta3::Read_Script_Rules(&rules);
	CCINIClass::INI_Rules = saved;
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	RulesClass::Instance->CloseEnough = 640;

	SideClass & side = *new SideClass("D3SCSIDE");       // kept
	SideClass & civilians = *new SideClass("Civilian");  // kept
	HouseTypeClass & country = *new HouseTypeClass("D3SCLAND"); // kept
	HouseTypeClass & town = *new HouseTypeClass("D3SCTOWN");    // kept
	country.SideIndex = SideClass::FindIndex(side.ID);
	town.SideIndex = SideClass::FindIndex(civilians.ID);
	auto ours = std::make_unique<HouseClass>();
	auto theirs = std::make_unique<HouseClass>();
	auto civil = std::make_unique<HouseClass>();
	ours->Type = theirs->Type = &country;
	civil->Type = &town;
	ours->ArrayIndex = 0;
	theirs->ArrayIndex = 1;
	civil->ArrayIndex = 2;

	BulletTypeClass & shell = *new BulletTypeClass("D3SCSHELL"); // kept
	shell.AG = true;
	WeaponTypeClass & gun = *new WeaponTypeClass("D3SCGUN"); // kept
	gun.Projectile = &shell;
	UnitTypeClass & tankType = *new UnitTypeClass("D3SCTANK"); // kept
	tankType.Strength = 100;
	tankType.Weapon[0].WeaponType = &gun;
	tankType.Sight = 5;
	InfantryTypeClass & gi = *new InfantryTypeClass("D3SCGI"); // kept
	gi.Strength = 100;
	BuildingTypeClass & plant = *new BuildingTypeClass("D3SCPLANT"); // kept
	plant.Strength = 100;
	plant.Power = 100;
	BuildingTypeClass & hut = *new BuildingTypeClass("D3SCHUT"); // kept
	hut.Strength = 100;
	BuildingTypeClass & hq = *new BuildingTypeClass("D3SCHQ"); // kept
	hq.Strength = 100;

	Vehicle a;
	Vehicle b;
	a.Type = b.Type = &tankType;
	Place(a, ours.get(), 2, 2);
	Place(b, ours.get(), 2, 4);
	FakeInfantry nearGI;
	FakeInfantry farGI;
	nearGI.Type = farGI.Type = &gi;
	Place(nearGI, theirs.get(), 5, 5);
	Place(farGI, theirs.get(), 12, 12);
	FakeBuilding power;
	power.Type = &plant;
	Place(power, theirs.get(), 8, 8);
	FakeBuilding village;
	village.Type = &hut;
	Place(village, civil.get(), 3, 9);
	FakeBuilding base;
	base.Type = &hq;
	Place(base, ours.get(), 4, 2);

	TeamTypeClass & teamType = *new TeamTypeClass("D3SCTEAM"); // kept
	ScriptTypeClass & script = *new ScriptTypeClass("D3SCSCRIPT"); // kept
	script.ActionsCount = 6;
	ScriptTypeClass & other = *new ScriptTypeClass("D3SCOTHER"); // kept
	other.ActionsCount = 2;
	AITriggerTypeClass & trigger = *new AITriggerTypeClass("D3SCAI"); // kept
	trigger.Team2 = &teamType;
	trigger.Weight_Current = 50.0;
	trigger.Weight_Minimum = 10.0;
	trigger.Weight_Maximum = 60.0;
	TeamClass & team = *new TeamClass; // deleted below
	team.Type = &teamType;
	team.Owner = ours.get();
	team.CurrentScript = new ScriptClass(&script);
	team.CurrentScript->CurrentMission = 1;
	team.FirstUnit = &a;
	a.NextTeamMember = &b;
	a.Team = b.Team = &team;

	// Not in Delta 2.
	Choose(Library::Id::Delta2);
	Check("Delta2: not ours", !Run(team, 10000, 4));

	Choose(Library::Id::Delta3);
	CCINIClass rules;
	rules.WriteString("AITargetTypes", "0", "D3SCGI");
	rules.WriteString("AITargetTypes", "3", "D3SCPLANT, D3SCHUT");
	rules.WriteString("AIScriptsList", "0", "D3SCOTHER");
	Read_Rules(rules);

	// Attacks on a Target Type#.
	Check("10000,4: the nearer infantry", Run(team, 10000, 4) && team.QueuedFocus == &nearGI
		&& a.LastTargetSet == &nearGI && b.LastTargetSet == &nearGI && !team.StepCompleted);
	team.AssignMissionTarget(nullptr);
	Check("10005,4: the farther", Run(team, 10005, 4) && team.QueuedFocus == &farGI);
	team.AssignMissionTarget(nullptr);
	Check("10000,9: the power plant", Run(team, 10000, 9) && team.QueuedFocus == &power);
	team.AssignMissionTarget(nullptr);
	Check("10000,2: an enemy structure, not the civilians'", Run(team, 10000, 2) && team.QueuedFocus == &power);
	team.AssignMissionTarget(nullptr);
	Check("10000,27: the civilians'", Run(team, 10000, 27) && team.QueuedFocus == &village);
	team.AssignMissionTarget(nullptr);
	Check("10002,0: the list's nearest", Run(team, 10002, 0) && team.QueuedFocus == &nearGI);
	team.AssignMissionTarget(nullptr);
	Check("10007,3: the list's farthest", Run(team, 10007, 3) && team.QueuedFocus == &power);
	team.AssignMissionTarget(nullptr);
	Check("10002,3: the list's nearest, the civilians' too", Run(team, 10002, 3) && team.QueuedFocus == &village);
	team.AssignMissionTarget(nullptr);
	Check("10002,9: no such list: done", Run(team, 10002, 9) && team.StepCompleted);
	Check("10000,13: no mind controller: done", Run(team, 10000, 13) && team.StepCompleted);

	// A kill by a member: the reward (14000), and 10001 ends.
	Check("14000,5", Run(team, 14000, 5) && team.StepCompleted);
	Check("10001,4: the nearer", Run(team, 10001, 4) && team.QueuedFocus == &nearGI);
	Library::Delta3::Note_Kill(&nearGI, &a);
	nearGI.IsAlive = false;
	Check("killed by a member: 5 more weight, done", Run(team, 10001, 4, false) && team.StepCompleted
		&& trigger.Weight_Current == 55.0);
	nearGI.IsAlive = true;
	team.AssignMissionTarget(nullptr);
	// 10000 goes on to the next.
	Check("10000,4: the nearer again", Run(team, 10000, 4) && team.QueuedFocus == &nearGI);
	Library::Delta3::Note_Kill(&nearGI, &a);
	nearGI.IsAlive = false;
	Check("killed: no reward unasked, the next target", Run(team, 10000, 4, false) && !team.StepCompleted
		&& team.QueuedFocus == &farGI && trigger.Weight_Current == 55.0);
	farGI.IsAlive = false;
	Check("killed by another: none left, done", Run(team, 10000, 4, false) && team.StepCompleted);
	nearGI.IsAlive = farGI.IsAlive = true;
	team.AssignMissionTarget(nullptr);

	// 12000: wait and look again.
	Check("12000,2", Run(team, 12000, 2) && team.StepCompleted);
	Check("no target: waits", Run(team, 10000, 13) && !team.StepCompleted);
	Check("within the second: still", Run(team, 10000, 13, false) && !team.StepCompleted);
	Unsorted::CurrentFrame += 15;
	Check("the last try: done", Run(team, 10000, 13, false) && team.StepCompleted);
	Check("12000 went with that attack", Run(team, 10000, 13) && team.StepCompleted);
	Check("12000,0", Run(team, 12000, 0));
	Run(team, 10000, 13);
	for (int i = 0; i < 5; ++i) {
		Unsorted::CurrentFrame += 15;
		Run(team, 10000, 13, false);
	}
	Check("for ever: still waiting", !team.StepCompleted);

	// Moves to a friendly building; CloseEnough and 12001.
	team.AssignMissionTarget(nullptr);
	Check("10053,2: our structure", Run(team, 10053, 2) && team.QueuedFocus == &base
		&& a.LastDestinationSet == &base && !team.StepCompleted);
	Check("the leader within CloseEnough: done", Run(team, 10053, 2, false) && team.StepCompleted);
	team.AssignMissionTarget(nullptr);
	Check("12001,1", Run(team, 12001, 1) && team.StepCompleted);
	Run(team, 10053, 2);
	Check("within a cell: not yet", Run(team, 10053, 2, false) && !team.StepCompleted);
	a.Location = Cell(4, 3);
	Check("the leader there: done", Run(team, 10053, 2, false) && team.StepCompleted);
	team.AssignMissionTarget(nullptr);
	Check("12002,2 and 12001,1", Run(team, 12002, 2) && Run(team, 12001, 1));
	Run(team, 10053, 2);
	Check("all members: not yet", Run(team, 10053, 2, false) && !team.StepCompleted);
	b.Location = Cell(4, 1);
	Check("all there: done", Run(team, 10053, 2, false) && team.StepCompleted);
	team.AssignMissionTarget(nullptr);
	a.Location = Cell(2, 2);
	b.Location = Cell(2, 4);

	// The weights, 14003.
	Check("14001,20: up to the maximum", Run(team, 14001, 20) && trigger.Weight_Current == 60.0);
	Check("14002,100: down to the minimum", Run(team, 14002, 100) && trigger.Weight_Current == 10.0);
	team.AchievedGreatSuccess = true;
	Check("14003: no great success", Run(team, 14003, 0) && !team.AchievedGreatSuccess && team.StepCompleted);

	// 16003 and 16004.
	team.CurrentScript->CurrentMission = 1;
	Check("16003,0: nothing skipped", Run(team, 16003, 0) && team.CurrentScript->CurrentMission == 1);
	Check("16003,100: the next skipped", Run(team, 16003, 100) && team.CurrentScript->CurrentMission == 2);
	Check("16004,0: another script", Run(team, 16004, 0) && team.StepCompleted
		&& team.CurrentScript->Type == &other && team.CurrentScript->CurrentMission == -1);
	Check("16004,5: no list, kept", Run(team, 16004, 5) && team.CurrentScript->Type == &other);
	team.CurrentScript->CurrentMission = 1;

	// The timed jumps.
	Check("16000,2", Run(team, 16000, 2) && team.StepCompleted);
	team.StepCompleted = false;
	Unsorted::CurrentFrame += 29;
	Library::Delta3::Team_Jumps(&team);
	Check("before the time: nothing", !team.StepCompleted && team.CurrentScript->CurrentMission == 1);
	Unsorted::CurrentFrame += 1;
	Library::Delta3::Team_Jumps(&team);
	Check("the time: the same line again", team.StepCompleted && team.CurrentScript->CurrentMission == 0);
	team.StepCompleted = false;
	team.CurrentScript->CurrentMission = 1;
	Unsorted::CurrentFrame += 30;
	Library::Delta3::Team_Jumps(&team);
	Check("and again", team.StepCompleted && team.CurrentScript->CurrentMission == 0);
	Check("16001,1", Run(team, 16001, 1));
	team.StepCompleted = false;
	team.CurrentScript->CurrentMission = 1;
	Unsorted::CurrentFrame += 15;
	Library::Delta3::Team_Jumps(&team);
	Check("the next line", team.StepCompleted && team.CurrentScript->CurrentMission == 1);
	Check("16002", Run(team, 16002, 0));
	team.StepCompleted = false;
	Unsorted::CurrentFrame += 100;
	Library::Delta3::Team_Jumps(&team);
	Check("stopped", !team.StepCompleted);

	// 10102: area guard around the leader.
	b.Location = Cell(9, 9);
	Check("10102,2: the far member comes back", Run(team, 10102, 2) && !team.StepCompleted
		&& b.LastDestinationSet == a.GetCell());
	Unsorted::CurrentFrame += 30;
	Check("after the time: done", Run(team, 10102, 2, false) && team.StepCompleted);
	b.Location = Cell(2, 4);

	// The Ares keys the groups ask about.
	CCINIClass types;
	types.WriteString("D3SCHUT", "InhibitorRange", "5");
	Library::Delta3::Read_Target_Keys(&hut, &types);
	team.AssignMissionTarget(nullptr);
	Check("10000,30: no enemy inhibitor (civilian)", Run(team, 10000, 30) && team.StepCompleted);
	village.Owner = theirs.get();
	Check("10000,30: the enemy's", Run(team, 10000, 30) && team.QueuedFocus == &village);
	village.Owner = civil.get();
	team.AssignMissionTarget(nullptr);

	// 16005 (Delta 4, Phobos 0.4): back to the script 16004 replaced.
	Check("Delta3: 16005 not ours", !Run(team, 16005, 0));
	Check("Delta3: 10104 not ours", !Run(team, 10104, 0));
	Choose(Library::Id::Delta4);
	Read_Rules(rules);
	{
		ScriptClass * const was = team.CurrentScript;
		team.CurrentScript = new ScriptClass(&script);
		delete was;
	}
	team.CurrentScript->CurrentMission = 3;
	Check("Delta4: 16004,0", Run(team, 16004, 0) && team.CurrentScript->Type == &other);
	team.CurrentScript->CurrentMission = 1;
	Check("16005: the previous script, after its 16004", Run(team, 16005, 0) && team.StepCompleted
		&& team.CurrentScript->Type == &script && team.CurrentScript->CurrentMission == 3);
	Check("16005: nothing more to go back to", Run(team, 16005, 0) && team.StepCompleted
		&& team.CurrentScript->Type == &script && team.CurrentScript->CurrentMission == 3);
	// 10104 (Delta 4): no chronosphere: the step is done.
	Check("10104: no sphere, done", Run(team, 10104, 2) && team.StepCompleted);
	// Delta 4: no InvisibleInGame=yes building is picked.
	team.AssignMissionTarget(nullptr);
	Check("Delta4: 10000,9: the power plant", Run(team, 10000, 9) && team.QueuedFocus == &power);
	team.AssignMissionTarget(nullptr);
	plant.InvisibleInGame = true;
	Check("Delta4: 10000,9: not when invisible in game", Run(team, 10000, 9) && team.QueuedFocus != &power);
	plant.InvisibleInGame = false;
	team.AssignMissionTarget(nullptr);
	// Delta 4: an attack asks the target's map zone; TargetZoneScanType=
	// any lets another zone be.
	{
		static unsigned short zones[2] = {5, 6};
		MapClass & map = MapClass::Instance;
		unsigned short * const savedZones = map.MovementZones[2];
		map.MovementZones[2] = zones;
		int const savedMovement = tankType.MovementZone;
		tankType.MovementZone = 2;
		// A passability table of its own: the plant's cell in zone 6, the
		// rest in 5.
		static CellLevelPassabilityStruct table[0x400] = {};
		CellLevelPassabilityStruct * const savedTable = map.LevelAndPassability;
		int const savedCount = map.ValidMapCellCount;
		map.LevelAndPassability = table;
		map.ValidMapCellCount = 0x400;
		CoordStruct where{};
		power.GetCoords(&where);
		table[map.GetLevelAndPassabilityIndex(CellStruct{static_cast<short>(where.X / 256),
			static_cast<short>(where.Y / 256)})].ZoneArrayIndex = 1;
		Check("Delta4: 10000,9: not in another zone", Run(team, 10000, 9) && team.QueuedFocus != &power);
		team.AssignMissionTarget(nullptr);
		CCINIClass zoneRules;
		zoneRules.WriteString("D3SCTANK", "TargetZoneScanType", "any");
		Library::Delta4::Read_Zone_Keys(&tankType, &zoneRules);
		Check("Delta4: TargetZoneScanType=any: another zone", Run(team, 10000, 9) && team.QueuedFocus == &power);
		team.AssignMissionTarget(nullptr);
		Library::Delta4::Reset_Zone_Keys();
		map.LevelAndPassability = savedTable;
		map.ValidMapCellCount = savedCount;
		tankType.MovementZone = savedMovement;
		map.MovementZones[2] = savedZones;
	}
	// Delta 4: a building counts with the vehicles (5, 17) and not the
	// structures (2) by ConsideredVehicle= (IsVehicle), no longer by
	// Artillary=.
	{
		plant.Artillary = true;
		Check("Delta4: 10000,5: an Artillary=yes building is no vehicle", Run(team, 10000, 5) && team.QueuedFocus != &power);
		team.AssignMissionTarget(nullptr);
		Check("Delta4: 10000,2: it is a structure", Run(team, 10000, 2) && team.QueuedFocus == &power);
		team.AssignMissionTarget(nullptr);
		CCINIClass vehicleRules;
		vehicleRules.WriteString("D3SCPLANT", "ConsideredVehicle", "yes");
		Library::Delta4::Read_Building_Type_Keys(&plant, &vehicleRules);
		Check("Delta4: 10000,5: ConsideredVehicle=yes is", Run(team, 10000, 5) && team.QueuedFocus == &power);
		team.AssignMissionTarget(nullptr);
		Check("Delta4: 10000,17: a ground vehicle too", Run(team, 10000, 17) && team.QueuedFocus == &power);
		team.AssignMissionTarget(nullptr);
		Check("Delta4: 10000,2: no structure then", Run(team, 10000, 2) && team.QueuedFocus != &power);
		team.AssignMissionTarget(nullptr);
		vehicleRules.WriteString("D3SCPLANT", "ConsideredVehicle", "no");
		Library::Delta4::Read_Building_Type_Keys(&plant, &vehicleRules);
		plant.Artillary = false;
	}

	// The state goes with the team.
	Check("a state kept", Library::Delta3::Team_States() == 1);
	a.Team = b.Team = nullptr;
	a.NextTeamMember = nullptr;
	team.FirstUnit = nullptr;
	delete &team;
	Check("gone with the team", Library::Delta3::Team_States() == 0);
	Library::Clear();
	Check("cleared: not ours", !Library::Delta3::Script_Step(nullptr, ScriptActionNode{}, true));

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
