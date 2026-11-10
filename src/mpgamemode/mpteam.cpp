#include "mpgamemode/mpteam.h"

#include "session/nodenametype.h"
#include "text/stringtable.h"

// gamemd 0x5D8C50 MPTeam::MPTeam(wchar_t**, int)
MPTeam::MPTeam(WideWstring const & title, int index)
	: Title(title)
	, Index(index)
{
}

// The plain destructor and its deleting form (vtable slot 0): the title is
// released.
// gamemd 0x5D8C80 MPTeam::~MPTeam()
// gamemd 0x5D8D50 MPTeam::~MPTeam()
MPTeam::~MPTeam()
{
}

// gamemd 0x5D8C90 MPTeam::IsTeamIncluded(int)
bool MPTeam::IsTeamIncluded(int index)
{
	return index >= 0 && index < NodeNameType::Array.Count;
}

// gamemd 0x5D8CB0 MPTeam::SetPlayerTeam(int)
bool MPTeam::SetPlayerTeam(int playerIndex)
{
	if (!IsTeamIncluded(playerIndex)) {
		return false;
	}
	NodeNameType::Array.Items[playerIndex]->SpectatorFlag = static_cast<unsigned>(Index);
	return true;
}

// gamemd 0x5C10D0 MPCombatTeam::~MPCombatTeam()
MPCombatTeam::~MPCombatTeam()
{
}

// gamemd 0x5C9470 MPObserverTeam::MPObserverTeam()
MPObserverTeam::MPObserverTeam()
	: MPTeam(WideWstring(StringTable::LoadString("MP:ObserverTeam", nullptr, "D:\\ra2mdpost\\MPObserver.cpp", 5)), -1)
{
}

// gamemd 0x5C94D0 MPObserverTeam::~MPObserverTeam()
MPObserverTeam::~MPObserverTeam()
{
}

// gamemd 0x5CAE10 MPSiegeDefenderTeam::MPSiegeDefenderTeam()
MPSiegeDefenderTeam::MPSiegeDefenderTeam()
	: MPTeam(WideWstring(StringTable::LoadString("MP:DefenderTeam", nullptr, "D:\\ra2mdpost\\MPSiegeTeam.cpp", 6)), 1)
{
}

// gamemd 0x5CAE70 MPSiegeDefenderTeam::IsTeamIncluded(int) (?)
bool MPSiegeDefenderTeam::IsTeamIncluded(int index)
{
	for (int i = 0; i < NodeNameType::Array.Count; ++i) {
		if (i != index && NodeNameType::Array.Items[i]->SpectatorFlag == 1) {
			return false;
		}
	}
	return true;
}

// gamemd 0x5CAF10 MPSiegeDefenderTeam::~MPSiegeDefenderTeam()
MPSiegeDefenderTeam::~MPSiegeDefenderTeam()
{
}

// gamemd 0x5CAEB0 MPSiegeAttackerTeam::MPSiegeAttackerTeam()
MPSiegeAttackerTeam::MPSiegeAttackerTeam()
	: MPTeam(WideWstring(StringTable::LoadString("MP:AttackerTeam", nullptr, "D:\\ra2mdpost\\MPSiegeTeam.cpp", 0x16)), 1)
{
}

// gamemd 0x5CAF40 MPSiegeAttackerTeam::~MPSiegeAttackerTeam()
MPSiegeAttackerTeam::~MPSiegeAttackerTeam()
{
}
