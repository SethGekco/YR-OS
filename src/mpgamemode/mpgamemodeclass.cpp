#include "mpgamemode/mpgamemodeclass.h"

#include "ini/cciniclass.h"

// The deleting destructor of the vtable and the plain one the modes'
// destructors call (the same body twice): every team is deleted, the list
// cleared through its vtable, the INI deleted; the strings and the list's
// storage go with the members.
// gamemd 0x5D7F20 MPGameModeClass::~MPGameModeClass()
// gamemd 0x5D5D20 MPGameModeClass::~MPGameModeClass()
MPGameModeClass::~MPGameModeClass()
{
	for (int i = 0; i < MPTeams.Count; ++i) {
		MPTeam * const team = MPTeams.Items[i];
		if (team != nullptr) {
			delete team;
		}
	}
	MPTeams.Clear();
	if (INI != nullptr) {
		delete INI;
	}
}

// gamemd 0x5D5DE0 MPGameModeClass::CanAllyWith(int)
bool MPGameModeClass::CanAllyWith(int index)
{
	if (MustAlly && index == -2) {
		return false;
	}
	return index >= 0 && index <= 3;
}

// The original's whole body is the destructor of the by-value list (the
// inlined VectorClass<int> one: storage it owns is freed). Here that is the
// parameter's own destructor; runtime/vectorclass.h converts neither the
// copy nor the destructor yet, so the argument stays a shallow copy and
// nothing is freed twice.
// gamemd 0x5C0EB0 MPGameModeClass::vt_entry_54(int, int, void*, int, __int16, int, int)
bool MPGameModeClass::vt_entry_54(int unknown, DynamicVectorClass<int> list)
{
	(void)unknown; (void)list;
	return false;
}

// gamemd 0x5C0E90 MPGameModeClass::vt_entry_58(int, int, void*, int, __int16, int, int, int, int)
bool MPGameModeClass::vt_entry_58(int unknown, DynamicVectorClass<int> list, int unknown8, int unknown9)
{
	(void)unknown; (void)list; (void)unknown8; (void)unknown9;
	return false;
}

// gamemd 0x5C0FA0 MPGameModeClass::vt_entry_B4(int, void*, int, __int16, int, int, int)
bool MPGameModeClass::vt_entry_B4(DynamicVectorClass<int> list, int * result)
{
	(void)list; (void)result;
	return false;
}

// The modes' destructors add nothing to the base's (each restores its
// vtable and calls 0x5D5D20).
// gamemd 0x5C0FE0 MPBattleClass::~MPBattleClass()
MPBattleClass::~MPBattleClass()
{
}

// gamemd 0x5C61A0 MPManBattleClass::~MPManBattleClass()
MPManBattleClass::~MPManBattleClass()
{
}

// gamemd 0x5C5E40 MPFreeForAllClass::~MPFreeForAllClass()
MPFreeForAllClass::~MPFreeForAllClass()
{
}

// gamemd 0x5C9440 MPMegawealthClass::~MPMegawealthClass()
MPMegawealthClass::~MPMegawealthClass()
{
}

// gamemd 0x5CB540 MPUnholyAllianceClass::~MPUnholyAllianceClass()
MPUnholyAllianceClass::~MPUnholyAllianceClass()
{
}

// gamemd 0x5CABD0 MPSiegeClass::~MPSiegeClass()
MPSiegeClass::~MPSiegeClass()
{
}
