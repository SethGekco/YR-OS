// Library Delta 6 (Phobos 0.5): "Allow techno type considered as other
// type when recruiting techno for teams"; delta6.h.
//
// [TechnoType] TeamMember.ConsideredAs= (a list of TechnoTypes, empty): a
// techno of this type may fill a task force entry of any listed type when a
// team recruits (TeamClass::Recruit, which the AI's teams and the Create
// Team trigger action use; TeamClass::CanAddMember). Only technos already
// on the map: what the AI builds for a team is unchanged.
//
// - Recruit's vehicle search (Recruit_Match): a vehicle of a type that
//   lists the entry's type is a candidate too (gamemd's: that type only),
//   for that entry: CanAddMember answers it (its search reads the entry
//   CanAddMember writes back), and so does AddMember's when it joins.
// - Otherwise CanAddMember (Considered_Entry): the entry of the techno's
//   own type first, as gamemd's; when it has none or that one is full, the
//   first entry of a listed type with room.
//   The soldier and aircraft searches ask CanAddMember alone. Modelled: a
//   techno is looked for only among its entry's kind (a soldier listing a
//   vehicle type is not looked for by the vehicle search, though it may
//   join that entry when soldiers are being recruited).
// - The entry a listing techno joined under is kept (Joined, from
//   AddMember) and its count given back when it leaves (Member_Entry, in
//   LiberateMember; gamemd looks for the entry of its own type). Modelled:
//   that record is not in a saved game: after a load such a member leaving
//   gives back the count of its own type's entry, if any, as gamemd's.
//
// Phobos 0.6, "Fixed the bug that crashing or sinking unit can be recruit
// into taskforce team": Recruit_Refused, in each of gamemd's three checks
// (TeamClass::CanAddMember, TeamTypeClass::CanRecruitUnit,
// FootClass::CanBeRecruited), refuses a unit falling as it crashes
// (TechnoClass::IsCrashing) or sinking (IsSinking).

#include "library/delta6.h"

#include "foot/footclass.h"
#include "ini/iniclass.h"
#include "platform/stricmp.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "types/technotypeclass.h"

#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta6 {

namespace {

std::unordered_map<TechnoTypeClass const *, std::vector<std::string>> consideredAs;

struct Joined_Entry
{
	TeamClass const * Team;
	int Entry; // -1: forced in, no entry counted
};
std::unordered_map<FootClass const *, Joined_Entry> joined;
// The vehicles Recruit's vehicle search matched for its entry (`search`):
// CanAddMember answers each of them that entry. A new search (another team
// or entry) starts the list over; joining takes a vehicle off it.
Joined_Entry search{nullptr, -1};
std::unordered_map<FootClass const *, Joined_Entry> matched;

TaskForceClass const * Task_Force(TeamClass const * team)
{
	return team != nullptr && team->Type != nullptr ? team->Type->TaskForce : nullptr;
}

} // namespace

void Read_Recruit_Techno(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "TeamMember.ConsideredAs")) {
		return;
	}
	char value[0x800];
	ini->ReadString(type->ID, "TeamMember.ConsideredAs", "", value, sizeof(value));
	std::vector<std::string> names;
	for (char * piece = std::strtok(value, ","); piece != nullptr; piece = std::strtok(nullptr, ",")) {
		while (*piece == ' ' || *piece == '\t') {
			++piece;
		}
		char * end = piece + std::strlen(piece);
		while (end > piece && (end[-1] == ' ' || end[-1] == '\t')) {
			*--end = '\0';
		}
		if (*piece != '\0' && Platform_Stricmp(piece, "none") != 0) {
			names.push_back(piece);
		}
	}
	if (names.empty()) {
		consideredAs.erase(type);
	} else {
		consideredAs[type] = std::move(names);
	}
}

bool Considered_As(TechnoTypeClass const * type, TechnoTypeClass const * as)
{
	if (consideredAs.empty() || !In_Series() || type == nullptr || as == nullptr) {
		return false;
	}
	auto const found = consideredAs.find(type);
	if (found == consideredAs.end()) {
		return false;
	}
	for (std::string const & name : found->second) {
		if (Platform_Stricmp(name.c_str(), as->ID) == 0) {
			return true;
		}
	}
	return false;
}

bool Recruit_Refused(FootClass const * foot)
{
	return In_Series() && foot != nullptr && (foot->IsCrashing || foot->IsSinking);
}

bool Recruit_Match(TeamClass const * team, FootClass const * foot, int entry)
{
	TaskForceClass const * const taskForce = Task_Force(team);
	if (consideredAs.empty() || taskForce == nullptr || foot == nullptr || entry < 0 || entry >= taskForce->CountEntries
		|| !Considered_As(foot->GetTechnoType(), taskForce->Entries[entry].Type)) {
		return false;
	}
	if (search.Team != team || search.Entry != entry) {
		matched.clear();
		search = Joined_Entry{team, entry};
	}
	matched[foot] = search;
	return true;
}

int Considered_Entry(TeamClass const * team, FootClass const * foot, int index)
{
	TaskForceClass const * const taskForce = Task_Force(team);
	if (consideredAs.empty() || !In_Series() || taskForce == nullptr || foot == nullptr) {
		return index;
	}
	TechnoTypeClass const * const own = foot->GetTechnoType();
	auto const found = matched.find(foot);
	if (found != matched.end() && found->second.Team == team && found->second.Entry < taskForce->CountEntries
		&& Considered_As(own, taskForce->Entries[found->second.Entry].Type)) {
		return found->second.Entry; // the entry being recruited for, room or not (as gamemd's own)
	}
	if (index >= 0 && index < taskForce->CountEntries && team->CountObjects[index] < taskForce->Entries[index].Amount) {
		return index; // its own type's, with room
	}
	for (int i = 0; i < taskForce->CountEntries; ++i) {
		if (i != index && Considered_As(own, taskForce->Entries[i].Type)
			&& team->CountObjects[i] < taskForce->Entries[i].Amount) {
			return i;
		}
	}
	return index;
}

void Joined(TeamClass const * team, FootClass const * foot, int entry, bool force)
{
	if (consideredAs.empty() || !In_Series() || foot == nullptr) {
		return;
	}
	matched.erase(foot);
	if (consideredAs.count(foot->GetTechnoType()) == 0) {
		joined.erase(foot);
		return;
	}
	joined[foot] = Joined_Entry{team, force ? -1 : entry};
}

int Member_Entry(TeamClass const * team, FootClass const * member, int index)
{
	if (joined.empty()) {
		return index;
	}
	auto const found = joined.find(member);
	if (found == joined.end()) {
		return index;
	}
	Joined_Entry const entry = found->second;
	joined.erase(found);
	return entry.Team == team ? entry.Entry : index;
}

void Reset_Recruit()
{
	consideredAs.clear();
	joined.clear();
	matched.clear();
	search = Joined_Entry{nullptr, -1};
}

} // namespace Delta6
} // namespace Library
