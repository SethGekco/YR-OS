#pragma once

// Not a game function: what the tests of the trigger actions that send
// reinforcements (SpawnTeam, SpawnTeamAtWP; Reinforcements::Send, 0x65D8E0,
// converted in wave 14a) see of them. A team type wired here has one task
// force entry of one probe vehicle type, a one-action script and no
// waypoint (the zero cell). Send makes a team and asks the probe type for
// its vehicle (CreateObject, slot 35): the probe records the call and makes
// one when its answer says so. A vehicle made is one the team takes
// (healthy and alive: the executable clears the team's IsTransient through
// the first object's team unchecked, a fault when the team did not take
// it, see ReinforceSendNoGroup) and that Place (0x65E010) deletes at once
// (the zero cell), so Send answers true; none made, the executable faults
// the same way, and with the fixes Send deletes the team and answers
// false (a test asks for none only with the fixes). ChronoIn (0x65EC30)
// puts the vehicle down near the waypoint's cell; one that cannot be put
// down (PutDown false) is deleted.

#include "fakes.h"
#include "house/houseclass.h"
#include "team/scripttypeclass.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "unittype/unittypeclass.h"

#include <functional>

namespace W14a {

class ProbeType : public UnitTypeClass
{
public:
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		++Asked;
		LastOwner = owner;
		if (!Answer || !Answer(this)) {
			return nullptr;
		}
		FakeUnit * const unit = Make();
		unit->Type = this;
		unit->Owner = owner;
		unit->Health = 100;
		unit->IsAlive = true;
		unit->UnlimboResult = PutDown;
		return unit;
	}

	// The vehicle made: a plain one, or a test's own recorder.
	virtual FakeUnit * Make() { return new FakeUnit; }

	// Whether a vehicle is made; none without an answer.
	std::function<bool(ProbeType *)> Answer;
	// What the vehicle's Unlimbo (slot 54, the fake's recorder) answers.
	bool PutDown = true;
	int Asked = 0;
	HouseClass * LastOwner = nullptr;
};

// The probe parts of one team type; made with new and kept (a type's
// destructor announces it to the rules).
struct TeamProbe
{
	explicit TeamProbe(ProbeType * type = new ProbeType) : Type(type) {}

	ProbeType * Type;
	TaskForceClass * Force = new TaskForceClass;
	ScriptTypeClass * Script = new ScriptTypeClass;

	void Wire(TeamTypeClass & team)
	{
		Force->CountEntries = 1;
		Force->Entries[0] = TaskForceEntryStruct{1, Type};
		Script->ActionsCount = 1;
		Script->ScriptActions[0].Action = 5; // guard
		Script->ScriptActions[0].Argument = 0;
		team.TaskForce = Force;
		team.ScriptType = Script;
		team.Waypoint = -1;
	}
};

// Deletes the teams of `type` Send left behind (the team of a vehicle
// made stays, without members).
inline void DeleteTeams(TeamTypeClass const & type)
{
	while (TeamClass * const team = type.FindFirstInstance()) {
		delete team;
	}
}

} // namespace W14a
