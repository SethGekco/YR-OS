// VERIFIES 0x6EA870 (TeamClass::LiberateMember), VERIFIES 0x6E9050
// (AssignMissionTarget) and VERIFIES 0x6EF4D0
// (GetTaskForceMissingMemberTypes). Expected values worked out by hand
// from the pseudocode and the disassembly.
#include "fakes.h"
#include "w12a_typerules.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "ini/cciniclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "trigger/tagclass.h"
#include "unittype/unittypeclass.h"
#include "rules/rulesclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// Members that count their idle-mode entries.
class Rifleman : public FakeInfantry
{
public:
	bool EnterIdleMode(bool, bool) override { ++Idles; return false; }
	int Idles = 0;
};

class Tank : public FakeUnit
{
public:
	bool EnterIdleMode(bool, bool) override { ++Idles; return false; }
	int Idles = 0;
};

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	// The type destructors announce the death (wave 12t), and
	// RulesClass::PointerGotInvalid hears it: rules that outlive every
	// type, never deleted.
	RulesClass::Instance = new RulesClass;
	Unsorted::ScenarioInit = 0;
	InfantryTypeClass rifle;
	rifle.ThreatPosed = 20;
	UnitTypeClass tankType;
	tankType.ThreatPosed = 30;
	TaskForceClass force;
	force.CountEntries = 2;
	force.Entries[0] = TaskForceEntryStruct{2, &rifle};
	force.Entries[1] = TaskForceEntryStruct{1, &tankType};
	TeamTypeClass type;
	type.TaskForce = &force;
	HouseClass computer;
	HouseClass human;
	human.IsHumanPlayer = true;
	TagClass tag;

	// LiberateMember.
	{
		TeamClass team;
		team.Type = &type;
		team.Tag = &tag;
		CellClass cell;
		team.SpawnCell = &cell;
		team.CountObjects[0] = 2;
		team.CountObjects[1] = 1;
		team.TotalObjects = 3;
		team.TotalThreatValue = 100;
		Rifleman a;
		Rifleman b;
		Tank c;
		a.Type = &rifle;
		b.Type = &rifle;
		c.Type = &tankType;
		for (FootClass * member : {static_cast<FootClass *>(&a), static_cast<FootClass *>(&b), static_cast<FootClass *>(&c)}) {
			member->Team = &team;
			member->InLimbo = false;
			member->Owner = &computer;
		}
		team.FirstUnit = &a;
		a.NextTeamMember = &b;
		b.NextTeamMember = &c;
		a.IsInitiated = true;
		b.AttachedTag = &tag;
		tag.InstanceCount = 1;
		b.SuspendedMission = Mission::Guard;
		b.LastDestination = &cell;
		b.TechnoClass::LastTarget = &cell;

		Rifleman stranger;
		Check("another team's foot: flagged, nothing else", team.LiberateMember(&stranger, -1, false) && stranger.unknown_bool_6B8
			&& team.TotalObjects == 3 && stranger.Idles == 0);

		Check("the middle member leaves", team.LiberateMember(&b, -1, false));
		Check("its entry found and counted down", team.CountObjects[0] == 1 && team.CountObjects[1] == 1);
		Check("unlinked", a.NextTeamMember == &c && b.NextTeamMember == nullptr && b.Team == nullptr && team.FirstUnit == &a);
		Check("its state cleared", b.SuspendedMission == Mission::None && b.LastDestination == nullptr && b.TechnoClass::LastTarget == nullptr
			&& b.unknown_bool_6B8);
		Check("the team's totals", team.TotalObjects == 2 && team.TotalThreatValue == 80);
		Check("a computer house's tag comes off", b.AttachedTag == nullptr && tag.InstanceCount == 0);
		Check("it enters idle mode", b.Idles == 1);
		Check("an initiated member remains: the spawn cell stays", team.SpawnCell == &cell && !c.IsInitiated);
		Check("the disappear flags", team.NeedsToDisappear && team.JustDisappeared);

		team.NeedsToDisappear = false;
		Check("the head leaves with a given entry out of range", team.LiberateMember(&a, 5, true) && team.CountObjects[0] == 1);
		Check("the next becomes the head and is initiated, the spawn cell forgotten", team.FirstUnit == &c && c.IsInitiated
			&& team.SpawnCell == nullptr && team.TotalObjects == 1 && team.TotalThreatValue == 60);
		Check("told not to: no idle mode", a.Idles == 0 && team.NeedsToDisappear);

		c.AttachedTag = &tag;
		tag.InstanceCount = 1;
		c.Owner = &human;
		Unsorted::ScenarioInit = 1;
		Check("the last one leaves", team.LiberateMember(&c, 1, false) && team.FirstUnit == nullptr && team.TotalObjects == 0
			&& team.CountObjects[1] == 0);
		Check("a human's tag stays; a scenario being set up: no idle mode", c.AttachedTag == &tag && c.Idles == 0);
		Unsorted::ScenarioInit = 0;
		c.AttachedTag = nullptr;
	}

	// LIBRARY Delta6 SetRecruitableOnLiberate= (Phobos 0.5): the flag a
	// member leaves with; the TeamType's key read by LoadFromINI.
	{
		std::strcpy(type.ID, "TLIBTEAM");
		auto liberate = [&](Library::Id id, CCINIClass & ini, bool joined) {
			Library::Clear();
			Library::Select(id);
			Library::Read_General(&ini);
			type.LoadFromINI(&ini);
			type.TaskForce = &force;
			TeamClass team;
			team.Type = &type;
			Rifleman member;
			member.Type = &rifle;
			member.Team = &team;
			member.InLimbo = false;
			member.Owner = &computer;
			member.RecruitableB = joined;
			team.FirstUnit = &member;
			team.TotalObjects = 1;
			team.CountObjects[0] = 1;
			team.LiberateMember(&member, -1, true);
			team.FirstUnit = nullptr;
			return member.RecruitableB;
		};
		CCINIClass general;
		general.WriteString("General", "SetRecruitableOnLiberate", "1");
		Check("delta5 SetRecruitableOnLiberate=1: the team's value stays", !liberate(Library::Id::Delta5, general, false));
		Check("delta6 [General] 1: recruitable", liberate(Library::Id::Delta6, general, false));
		CCINIClass own;
		own.WriteString("General", "SetRecruitableOnLiberate", "1");
		own.WriteString("TLIBTEAM", "SetRecruitableOnLiberate", "0");
		Check("delta6 the TeamType's 0 over [General]'s: not recruitable", !liberate(Library::Id::Delta6, own, true));
		CCINIClass none;
		Check("delta6 not given (-1): the team's value stays", liberate(Library::Id::Delta6, none, true)
			&& !liberate(Library::Id::Delta6, none, false));
		Library::Clear();
		type.ID[0] = '\0';
	}

	// AssignMissionTarget.
	{
		TeamClass team;
		team.Type = &type;
		Rifleman a;
		Tank c;
		team.FirstUnit = &a;
		a.NextTeamMember = &c;
		// Foci that are no cells, so the usable-area test below stays out.
		FakeObject focus(AbstractType::Terrain);
		FakeObject other(AbstractType::Terrain);
		a.Target = &focus;
		c.Destination = &focus;
		team.QueuedFocus = &focus;
		team.Focus = &focus;
		team.AssignMissionTarget(&other);
		Check("members on the old focus guard", a.QueuedMission == Mission::Guard && c.QueuedMission == Mission::Guard);
		Check("the targeting one loses its target", a.TargetsSet == 1 && a.LastTargetSet == nullptr && a.DestinationsSet == 0);
		Check("the moving one its destination", c.DestinationsSet == 1 && c.LastDestinationSet == nullptr && c.TargetsSet == 0);
		Check("both foci follow", team.Focus == &other && team.QueuedFocus == &other);
		team.Focus = &focus;
		team.AssignMissionTarget(&focus);
		Check("another focus stays", team.Focus == &focus && team.QueuedFocus == &focus && a.TargetsSet == 1);

		// A cell target: inside or outside the usable map area. (The doubles
		// do not clear their fields, so the old focus is taken off them first
		// or the loop above would fire again.)
		a.Target = nullptr;
		c.Destination = nullptr;
		MapClass::Instance.VisibleRect = RectangleStruct{0, 0, 100, 100};
		MapClass::Instance.MapRect = RectangleStruct{0, 0, 100, 100};
		CellClass inside;
		inside.MapCoords = CellStruct{100, 100}; // x + y must exceed the width
		CellClass outside;
		outside.MapCoords = CellStruct{500, 500};
		team.IsLeavingMap = true;
		team.AssignMissionTarget(&inside);
		Check("a cell inside: not leaving", !team.IsLeavingMap && c.DestinationsSet == 1);
		team.AssignMissionTarget(&outside);
		Check("a cell outside: leaving, destinations dropped", team.IsLeavingMap && a.DestinationsSet == 1 && c.DestinationsSet == 2);
		team.AssignMissionTarget(nullptr);
		Check("no target: the foci cleared, the flag kept", team.QueuedFocus == nullptr && team.Focus == nullptr && team.IsLeavingMap);
		MapClass::Instance.VisibleRect = RectangleStruct{};
		MapClass::Instance.MapRect = RectangleStruct{};
	}

	// GetTaskForceMissingMemberTypes.
	{
		TeamClass team;
		team.Type = &type;
		DynamicVectorClass<TechnoTypeClass *> missing;
		team.GetTaskForceMissingMemberTypes(missing);
		Check("no members: everything is missing", missing.Count == 3 && missing.Items[0] == &rifle && missing.Items[1] == &rifle
			&& missing.Items[2] == &tankType);
		Rifleman a;
		a.Type = &rifle;
		Tank c;
		UnitTypeClass otherType;
		c.Type = &otherType;
		team.FirstUnit = &a;
		a.NextTeamMember = &c;
		missing.Clear();
		team.GetTaskForceMissingMemberTypes(missing);
		Check("one rifleman present, a stranger ignored", missing.Count == 2 && missing.Items[0] == &rifle && missing.Items[1] == &tankType);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
