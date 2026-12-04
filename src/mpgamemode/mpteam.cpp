#include "mpgamemode/mpteam.h"

#include "platform/window.h"
#include "session/nodenametype.h"
#include "text/stringtable.h"

#include <cstdint>
#include <new>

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

// gamemd 0x5D8D10 MPTeam::AddToList(HWND)
int MPTeam::AddToList(void * window)
{
	int const item = static_cast<int>(Platform::Send_Message(window, 0x143, 0,
		reinterpret_cast<std::intptr_t>(Title.PeekBuffer()))); // CB_ADDSTRING; 0x7B7140, SendMessageA 0x7E14A4
	Platform::Send_Message(window, 0x151, static_cast<std::uintptr_t>(item), Index); // CB_SETITEMDATA, +0x08
	return item;
}

// gamemd 0x5D8CE0 MPTeam::Count_Players() const (?)
int MPTeam::Count_Players() const
{
	int const count = NodeNameType::Array.Count; // 0xA8DA84, read once
	int players = 0;
	for (int i = 0; i < count; ++i) {
		if (NodeNameType::Array.Items[i]->SpectatorFlag == static_cast<unsigned>(Index)) { // +0x6B against +0x08
			++players;
		}
	}
	return players;
}

// gamemd 0x5C1010 MPCombatTeam::MPCombatTeam(wchar_t**, int) (?)
MPCombatTeam::MPCombatTeam(WideWstring const & title, int index)
	: MPTeam(title, index)
{
}

// The block is new'ed first and the title made only when there is one;
// the title's temporary goes after the constructor has copied it.
// gamemd 0x5C1030 MPCombatTeam::Create(int) (?)
MPCombatTeam * MPCombatTeam::Create(int index)
{
	void * const block = ::operator new(sizeof(MPCombatTeam), std::nothrow);
	if (block == nullptr) {
		return nullptr;
	}
	WideWstring title;
	title.FromInteger(index); // 0x7B7DD0
	return new (block) MPCombatTeam(title, index); // 0x5D8C50, then the vtable 0x7EE258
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
// gamemd 0x5CAE60 MPSiegeDefenderTeam::~MPSiegeDefenderTeam()
MPSiegeDefenderTeam::~MPSiegeDefenderTeam()
{
}

// gamemd 0x5CAEB0 MPSiegeAttackerTeam::MPSiegeAttackerTeam()
MPSiegeAttackerTeam::MPSiegeAttackerTeam()
	: MPTeam(WideWstring(StringTable::LoadString("MP:AttackerTeam", nullptr, "D:\\ra2mdpost\\MPSiegeTeam.cpp", 0x16)), 1)
{
}

// gamemd 0x5CAF40 MPSiegeAttackerTeam::~MPSiegeAttackerTeam()
// gamemd 0x5CAF00 MPSiegeAttackerTeam::~MPSiegeAttackerTeam()
MPSiegeAttackerTeam::~MPSiegeAttackerTeam()
{
}

// w7b vector instantiations. The executable holds these members of the
// vector templates as functions of their own next to MPTeam; each
// is, instruction for instruction after renaming, the template body
// converted in runtime/vectorclass.h (SetCapacity 0x40B9A0 / 0x477E10,
// Clear 0x477D20 / 0x40B640, FindItemIndex 0x40BB90, the constructor
// 0x477BE0), compared mechanically on the pseudocode.
// gamemd 0x5D8330 VectorClass<MPTeam *>::SetCapacity(int, MPTeam * *)
template bool VectorClass<MPTeam *>::SetCapacity(int, MPTeam * *);
// gamemd 0x5D83E0 VectorClass<MPTeam *>::Clear()
template void VectorClass<MPTeam *>::Clear();
// gamemd 0x5D8470 DynamicVectorClass<MPTeam *>::SetCapacity(int, MPTeam * *)
template bool DynamicVectorClass<MPTeam *>::SetCapacity(int, MPTeam * *);
// gamemd 0x5D80B0 DynamicVectorClass<MPTeam *>::Clear()
template void DynamicVectorClass<MPTeam *>::Clear();
// gamemd 0x5D8520 DynamicVectorClass<MPTeam *>::FindItemIndex(MPTeam * const &) const
template int DynamicVectorClass<MPTeam *>::FindItemIndex(MPTeam * const &) const;

#include "runtime/vectorclass.h"

// The vector functions the executable holds for MPTeam *: each is a template
// body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x5D8810 VectorClass<MPTeam *>::~VectorClass() (deleting)
// gamemd 0x5D8860 DynamicVectorClass<MPTeam *>::~DynamicVectorClass() (deleting)
template VectorClass<MPTeam *>::~VectorClass();
// gamemd 0x5D82F0 VectorClass<MPTeam *>::operator==(VectorClass<MPTeam *> const &) const
template bool VectorClass<MPTeam *>::operator==(VectorClass<MPTeam *> const &) const;
// gamemd 0x5D8410 VectorClass<MPTeam *>::FindItemIndex(MPTeam * const &) const
template int VectorClass<MPTeam *>::FindItemIndex(MPTeam * const &) const;
// gamemd 0x5D8450 VectorClass<MPTeam *>::GetItemIndex(MPTeam * const *) const
// gamemd 0x5D80E0 VectorClass<MPTeam *>::GetItemIndex(MPTeam * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<MPTeam *>::GetItemIndex(MPTeam * const *) const;
// gamemd 0x5D8100 VectorClass<MPTeam *>::GetItem(int) const
template MPTeam * VectorClass<MPTeam *>::GetItem(int) const;
