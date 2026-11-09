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

	// Slot 1 (+0x04): 0x5D8C90, whether `index` is a player slot. Waits for
	// NodeNameType::Array (0xA8DA74) in src/session.
	virtual bool IsTeamIncluded(int index) = 0;

	// Slot 2 (+0x08): 0x5D8CB0, puts the player in this team. Waits for
	// NodeNameType::Array and NodeNameType +0x6B.
	virtual bool SetPlayerTeam(int playerIndex) = 0;

	WideWstring Title;  // +0x04
	int Index;          // +0x08
};

// The "everyone for himself" style teams of the battle modes (RTTI name
// MultiplayerBattleTeam, vtable 0x7EE258; YRpp MPCombatTeam). Slots 1 and 2
// (0x5C1090, 0x5C10B0) forward to MPTeam's and wait with them.
class MPCombatTeam : public MPTeam
{
public:
	using MPTeam::MPTeam;
	~MPCombatTeam() override;
};

// The observers' team (RTTI name MultiplayerObserverTeam, vtable 0x7EE6C8).
// Slot 1 (0x5C94C0) forwards to MPTeam's and waits with it.
class MPObserverTeam : public MPTeam
{
public:
	using MPTeam::MPTeam;
	~MPObserverTeam() override;
};

// The two sides of the siege mode (RTTI names MultiplayerSiegeDefenderTeam
// and MultiplayerSiegeAttackerTeam, vtables 0x7EE7E4 and 0x7EE7F4): team
// index 1 both, titled by the string table's MP:DefenderTeam and
// MP:AttackerTeam. The defenders' slot 1 (0x5CAE70) waits for
// NodeNameType::Array.
class MPSiegeDefenderTeam : public MPTeam
{
public:
	MPSiegeDefenderTeam();
	~MPSiegeDefenderTeam() override;
};

class MPSiegeAttackerTeam : public MPTeam
{
public:
	MPSiegeAttackerTeam();
	~MPSiegeAttackerTeam() override;
};
