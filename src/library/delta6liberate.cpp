// Library Delta 6 (Phobos 0.5): a team member's recruitable flag when the
// team lets it go; delta6.h.
//
// [General] SetRecruitableOnLiberate= (-1) and a TeamType's own (over it):
// when TeamClass::LiberateMember lets a member go, above 0 sets its
// recruitable flag (FootClass +0x422, RecruitableB, which AddMember set
// to the team's AreTeamMembersRecruitable=), 0 clears it, below 0 leaves
// gamemd's (the team's value stays).
//
// Modelled: the TeamType's key is read with the rest of the type
// (TeamTypeClass::LoadFromINI: the map's teams and the AI's); a type
// copied without being read (a transient team) takes [General]'s.
//
// Before Delta 6 the keys are not read and gamemd's rules hold.

#include "library/delta6.h"

#include "foot/footclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

int general = -1; // [General] SetRecruitableOnLiberate=
std::unordered_map<TeamTypeClass const *, int> teams; // a TeamType's own when given

} // namespace

void Read_Liberate_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	general = ini->ReadInteger("General", "SetRecruitableOnLiberate", general);
}

void Read_Liberate_Team(TeamTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "SetRecruitableOnLiberate")) {
		return;
	}
	// A later INI (the map after the AI's) keeps an earlier value it does
	// not give, as gamemd's own keys do.
	auto const found = teams.find(type);
	teams[type] = ini->ReadInteger(type->ID, "SetRecruitableOnLiberate", found != teams.end() ? found->second : general);
}

void Liberated(TeamClass const * team, FootClass * member)
{
	if (!In_Series() || team == nullptr || member == nullptr) {
		return;
	}
	int value = general;
	if (!teams.empty() && team->Type != nullptr) {
		auto const found = teams.find(team->Type);
		if (found != teams.end()) {
			value = found->second;
		}
	}
	if (value >= 0) {
		member->RecruitableB = value > 0;
	}
}

void Reset_Liberate()
{
	general = -1;
	teams.clear();
}

} // namespace Delta6
} // namespace Library
