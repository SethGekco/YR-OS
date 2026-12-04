#pragma once

#include "runtime/wstring.h"

// One alliance choice of the multiplayer lobby ("Team A" ... in the
// dropdown): YRpp MPTeams.h, RTTI name MultiplayerTeam, vtable 0x7EEEDC with
// three slots. The title is one WideWstring (YRpp shows its single pointer
// as wchar_t *).
class MPTeam
{
public:
	// Copies the title.
	MPTeam(WideWstring const & title, int index);

	// Slot 0 (+0x00).
	virtual ~MPTeam();

	// Slot 1 (+0x04): whether the player may take this team: here, whether
	// `index` is a player of the lobby's list (NodeNameType::Array).
	virtual bool IsTeamIncluded(int index);

	// Slot 2 (+0x08): puts the player in this team when slot 1 (through
	// the vtable) allows it: the player's team number (NodeNameType +0x6B)
	// becomes this team's index. False and nothing done otherwise.
	virtual bool SetPlayerTeam(int playerIndex);

	// The team added to the combo box `window` (an HWND): its title as the
	// item (CB_ADDSTRING, 0x143), its Index as the item's data
	// (CB_SETITEMDATA, 0x151); the item's place.
	int AddToList(void * window);

	// (?) How many players of the lobby's list (NodeNameType::Array, its
	// count read once) have this team's index as their team number
	// (NodeNameType +0x6B). No caller reaches it (0x5D8CE0). Named by
	// behavior.
	int Count_Players() const;

	WideWstring Title;  // +0x04
	int Index;          // +0x08
};

// The "everyone for himself" style teams of the battle modes (RTTI name
// MultiplayerBattleTeam, vtable 0x7EE258; YRpp MPCombatTeam). Slots 1 and 2
// are functions of their own that only call MPTeam's.
class MPCombatTeam : public MPTeam
{
public:
	// MPTeam's, then this class's vtable (0x5C1010; Create makes its own
	// copy of it inline, no caller reaches this one).
	MPCombatTeam(WideWstring const & title, int index);
	~MPCombatTeam() override;

	// (?) A new team numbered `index` and titled with that number in
	// decimal ("1", "2", ...); null when no memory could be had. Named by
	// behavior (0x5C1030, `index` in ECX).
	static MPCombatTeam * Create(int index);

	// gamemd 0x5C1090 MPCombatTeam::IsTeamIncluded(int) (?)
	bool IsTeamIncluded(int index) override { return MPTeam::IsTeamIncluded(index); }
	// The call is direct, but MPTeam's body asks slot 1 through the vtable,
	// so it is this class's.
	// gamemd 0x5C10B0 MPCombatTeam::SetPlayerTeam(int) (?)
	bool SetPlayerTeam(int playerIndex) override { return MPTeam::SetPlayerTeam(playerIndex); }
};

// The observers' team (RTTI name MultiplayerObserverTeam, vtable 0x7EE6C8):
// index -1, the team number an observer has, titled by the string table's
// MP:ObserverTeam.
class MPObserverTeam : public MPTeam
{
public:
	using MPTeam::MPTeam;
	MPObserverTeam();
	~MPObserverTeam() override;

	// Slot 1: MPTeam's answer, as a function of its own.
	// gamemd 0x5C94C0 MPObserverTeam::IsTeamIncluded(int) (?)
	bool IsTeamIncluded(int index) override { return MPTeam::IsTeamIncluded(index); }
};

// The two sides of the siege mode (RTTI names MultiplayerSiegeDefenderTeam
// and MultiplayerSiegeAttackerTeam, vtables 0x7EE7E4 and 0x7EE7F4): team
// index 1 both, titled by the string table's MP:DefenderTeam and
// MP:AttackerTeam. The attackers use MPTeam's slots.
class MPSiegeDefenderTeam : public MPTeam
{
public:
	MPSiegeDefenderTeam();
	~MPSiegeDefenderTeam() override;

	// Slot 1: there is one defender. False when a player other than
	// `index` has team number 1 already; `index` itself is not checked
	// against the list.
	bool IsTeamIncluded(int index) override;
};

class MPSiegeAttackerTeam : public MPTeam
{
public:
	MPSiegeAttackerTeam();
	~MPSiegeAttackerTeam() override;
};
