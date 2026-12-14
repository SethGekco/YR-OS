#include "mpgamemode/mpgamemodeclass.h"

#include "ini/cciniclass.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "platform/window.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/multimission.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/stringtable.h"
#include "ui/ui.h"

#include <cstdint>
#include <new>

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

// gamemd 0x5D5AC0 MPGameModeClass::ModeList() (?)
DynamicVectorClass<MPGameModeClass *> * MPGameModeClass::ModeList()
{
	// The default list: no storage, IsInitialized set, growth step 10.
	// gamemd 0x5D5B20 MPGameModeClass::ModeList() modes exit routine (?)
	static DynamicVectorClass<MPGameModeClass *> modes; // 0xABFDA0
	return &modes;
}

// gamemd 0x5D5ED0 MPGameModeClass::ModeCount() (?)
int MPGameModeClass::ModeCount()
{
	return ModeList()->Count; // 0xABFDB0
}

// gamemd 0x5D5E10 MPGameModeClass::FirstMode() (?)
MPGameModeClass * MPGameModeClass::FirstMode()
{
	if (ModeList()->Count == 0) {
		return nullptr;
	}
	return ModeList()->Items[0]; // 0xABFDA4
}

// gamemd 0x5D5F30 MPGameModeClass::Get(int)
MPGameModeClass * MPGameModeClass::Get(int modeIndex)
{
	// The count is read again each time round.
	for (int i = 0; i < ModeList()->Count; ++i) {
		MPGameModeClass * const mode = ModeList()->Items[i];
		if constexpr (Fixes::Enabled) {
			// FIX MPModeGetNullEntry: the executable reads the index
			// (+0x28) of a null entry (a mode list Init_Modes nulled); this
			// passes it over.
			if (mode == nullptr) {
				continue;
			}
		}
		if (mode->MPModeIndex == modeIndex) { // +0x28, through null for a null entry
			return mode;
		}
	}
	return nullptr;
}

// gamemd 0x5D6750 MPGameModeClass::DeleteMPTeams() (?)
void MPGameModeClass::DeleteMPTeams()
{
	for (int i = 0; i < MPTeams.Count; ++i) { // +0x18
		MPTeam * const team = MPTeams.Items[i]; // +0x0C
		if (team != nullptr) {
			delete team; // slot 0 with 1
		}
	}
	MPTeams.Clear(); // the list's slot 3
}

// gamemd 0x5D6620 MPGameModeClass::FindMPTeam(int) (?)
MPTeam * MPGameModeClass::FindMPTeam(int index)
{
	if (MPTeams.Count < 3) {
		// The body of DeleteMPTeams, inlined.
		for (int i = 0; i < MPTeams.Count; ++i) {
			MPTeam * const team = MPTeams.Items[i];
			if (team != nullptr) {
				delete team;
			}
		}
		MPTeams.Clear();
		CreateMPTeams(&MPTeams); // slot 48
	}
	// The count is read once.
	int const count = MPTeams.Count;
	for (int i = 0; i < count; ++i) {
		MPTeam * const team = MPTeams.Items[i];
		if (team != nullptr && team->Index == index) { // +0x08
			return team;
		}
	}
	return nullptr;
}

// gamemd 0x5D6450 MPGameModeClass::PopulateTeamDropdown(HWND, DynamicVectorClass<MPTeam*>*, MPTeam*)
void MPGameModeClass::PopulateTeamDropdown(void * window, DynamicVectorClass<MPTeam *> * teams, MPTeam * team)
{
	UI::ClearComboBox(window); // 0x623840
	for (int i = 0; i < teams->Count; ++i) { // the count read again each round
		MPTeam * const entry = teams->Items[i];
		std::intptr_t const value = reinterpret_cast<std::intptr_t>(entry);
		std::uintptr_t const item = static_cast<std::uintptr_t>(Platform::Send_Message(window, 0x143, 0, value)); // CB_ADDSTRING
		if (entry == team) {
			Platform::Send_Message(window, 0x14E, item, 0); // CB_SETCURSEL
		}
		Platform::Send_Message(window, 0x151, item, value); // CB_SETITEMDATA
	}
}

// gamemd 0x5D64C0 MPGameModeClass::DrawTeamDropdown(HWND, DynamicVectorClass<MPTeam*>*, MPTeam*)
void MPGameModeClass::DrawTeamDropdown(void * window, DynamicVectorClass<MPTeam *> * teams, MPTeam * team)
{
	Platform::Send_Message(window, 0x184, 0, 0); // LB_RESETCONTENT
	for (int i = 0; i < teams->Count; ++i) {
		MPTeam * const entry = teams->Items[i];
		std::intptr_t const value = reinterpret_cast<std::intptr_t>(entry);
		std::uintptr_t const item = static_cast<std::uintptr_t>(Platform::Send_Message(window, 0x4CD, 0, value));
		if (entry == team) {
			Platform::Send_Message(window, 0x186, item, 0); // LB_SETCURSEL
		}
		Platform::Send_Message(window, 0x19A, item, value); // LB_SETITEMDATA
	}
}

// gamemd 0x5D6540 MPGameModeClass::PopulateTeamDropdownForPlayer(HWND, int)
void MPGameModeClass::PopulateTeamDropdownForPlayer(void * window, int index)
{
	UI::ClearComboBox(window); // 0x623840
	// DeleteMPTeams' body, inlined: the count read again each round.
	for (int i = 0; i < MPTeams.Count; ++i) { // +0x18
		MPTeam * const team = MPTeams.Items[i]; // +0x0C
		if (team != nullptr) {
			delete team; // slot 0 with 1
		}
	}
	MPTeams.Clear(); // the list's slot 3
	CreateMPTeams(&MPTeams); // slot 48
	if (index < 0 || index >= NodeNameType::Array.Count) { // 0xA8DA84
		return;
	}
	int const teamNumber = static_cast<int>(NodeNameType::Array.Items[index]->SpectatorFlag); // +0x6B
	for (int i = 0; i < MPTeams.Count; ++i) {
		MPTeam * const team = MPTeams.Items[i];
		std::uintptr_t const item = static_cast<std::uintptr_t>(Platform::Send_Message(window, 0x143, 0,
			reinterpret_cast<std::intptr_t>(team->Title.PeekBuffer()))); // CB_ADDSTRING; +0x04, 0x7B7140
		if (team->Index == teamNumber) { // +0x08
			Platform::Send_Message(window, 0x14E, item, 0); // CB_SETCURSEL
		}
		Platform::Send_Message(window, 0x151, item, reinterpret_cast<std::intptr_t>(team)); // CB_SETITEMDATA
	}
}

// gamemd 0x5D7580 MPGameModeClass::InitializerBase::InitializerBase() (?)
MPGameModeClass::InitializerBase::InitializerBase()
{
}

// gamemd 0x5D7FD0 MPGameModeClass::InitializerBase::~InitializerBase() (?)
// gamemd 0x5D7CD0 MPGameModeClass::InitializerBase::~InitializerBase() (?)
MPGameModeClass::InitializerBase::~InitializerBase()
{
}

// gamemd 0x5D62C0 MPGameModeClass::vt_entry_10()
bool MPGameModeClass::vt_entry_10()
{
	for (int i = 0; i < NodeNameType::Array.Count; ++i) {
		NodeNameType * const node = NodeNameType::Array.Items[i];
		// Country -3 is the observer's choice.
		node->SpectatorFlag = node->GetCountry() == -3 ? 0xFFFFFFFFu : static_cast<unsigned>(i);
	}
	return true;
}

// gamemd 0x5D6790 MPGameModeClass::UnfixAlliances()
bool MPGameModeClass::UnfixAlliances()
{
	ScenarioClass::Instance->SpecialFlags &= 0xFFFFFBFFu;
	return true;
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
bool MPGameModeClass::vt_entry_58(int index, DynamicVectorClass<int> list, char * player2, char * player1)
{
	(void)index; (void)list; (void)player2; (void)player1;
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
// gamemd 0x5C0E10 MPBattleClass::~MPBattleClass()
MPBattleClass::~MPBattleClass()
{
}

// gamemd 0x5C61A0 MPManBattleClass::~MPManBattleClass()
// gamemd 0x5C6190 MPManBattleClass::~MPManBattleClass()
MPManBattleClass::~MPManBattleClass()
{
}

// gamemd 0x5C5E40 MPFreeForAllClass::~MPFreeForAllClass()
// gamemd 0x5C5D20 MPFreeForAllClass::~MPFreeForAllClass()
MPFreeForAllClass::~MPFreeForAllClass()
{
}

// gamemd 0x5C5D40 MPFreeForAllClass::vt_entry_14(DWORD)
bool MPFreeForAllClass::vt_entry_14(WideWstring * message)
{
	if (!MPGameModeClass::vt_entry_14(message)) {
		return false;
	}
	for (int i = 0; i < NodeNameType::Array.Count; ++i) {
		NodeNameType * const node = NodeNameType::Array.Items[i];
		if (node->SpectatorFlag != 0xFFFFFFFFu) {
			node->SpectatorFlag = static_cast<unsigned>(i);
		}
	}
	return true;
}

// gamemd 0x5C5D90 MPFreeForAllClass::vt_entry_18()
bool MPFreeForAllClass::vt_entry_18()
{
	if (!MPGameModeClass::vt_entry_18()) {
		return false;
	}
	for (int i = 0; i < NodeNameType::Array.Count; ++i) {
		NodeNameType * const node = NodeNameType::Array.Items[i];
		if (node->SpectatorFlag != 0xFFFFFFFFu) {
			node->SpectatorFlag = static_cast<unsigned>(i);
		}
	}
	return true;
}

// gamemd 0x5C9440 MPMegawealthClass::~MPMegawealthClass()
// gamemd 0x5C9420 MPMegawealthClass::~MPMegawealthClass()
MPMegawealthClass::~MPMegawealthClass()
{
}

// gamemd 0x5C9430 MPMegawealthClass::vt_entry_8C()
bool MPMegawealthClass::vt_entry_8C()
{
	MapClass::Instance.ClearShroud(nullptr); // on 0x87F7E8
	return true;
}

// gamemd 0x5CB540 MPUnholyAllianceClass::~MPUnholyAllianceClass()
// gamemd 0x5CB3E0 MPUnholyAllianceClass::~MPUnholyAllianceClass()
MPUnholyAllianceClass::~MPUnholyAllianceClass()
{
}

// gamemd 0x5CB3F0 MPUnholyAllianceClass::vt_entry_10()
bool MPUnholyAllianceClass::vt_entry_10()
{
	SessionClass::Instance.Config.Bases = true;
	return true;
}

// gamemd 0x5CB400 MPUnholyAllianceClass::vt_entry_14(DWORD)
bool MPUnholyAllianceClass::vt_entry_14(WideWstring * message)
{
	return SessionClass::Instance.Config.Bases && MPGameModeClass::vt_entry_14(message);
}

// gamemd 0x5CB430 MPUnholyAllianceClass::vt_entry_18()
bool MPUnholyAllianceClass::vt_entry_18()
{
	SessionClass::Instance.Config.Bases = true;
	return true;
}

// gamemd 0x5CA680 MPSiegeClass::vt_entry_10()
bool MPSiegeClass::vt_entry_10()
{
	if (!MPGameModeClass::vt_entry_10()) {
		return false;
	}
	if (NodeNameType::Array.Count > 0) {
		NodeNameType::Array.Items[0]->SpectatorFlag = 1;
		// Quirk: the counter runs over the remaining players, but the
		// entry written is Items[1] on every pass.
		for (int i = 1; i < NodeNameType::Array.Count; ++i) {
			NodeNameType::Array.Items[1]->SpectatorFlag = 2;
		}
	}
	return true;
}

// gamemd 0x5CA6D0 MPSiegeClass::vt_entry_14(DWORD)
bool MPSiegeClass::vt_entry_14(WideWstring * message)
{
	if (!MPGameModeClass::vt_entry_14(message)) {
		return false;
	}
	bool defender = false;
	int attackers = 0;
	for (int i = 0; i < NodeNameType::Array.Count; ++i) {
		unsigned const team = NodeNameType::Array.Items[i]->SpectatorFlag;
		if (team == 0) {
			continue;
		}
		if (team == 1) {
			if (defender) {
				*message = StringTable::LoadString("MP:OnlyOneBeseiged", nullptr, "D:\\ra2mdpost\\MPSiege.cpp", 0x33);
				return false;
			}
			defender = true;
		} else if (team == 2) {
			++attackers;
		} else {
			// An observer (0xFFFFFFFF) lands here as well.
			*message = StringTable::LoadString("MP:IllegalTeam", nullptr, "D:\\ra2mdpost\\MPSiege.cpp", 0x3C);
			return false;
		}
	}
	if (!defender) {
		*message = StringTable::LoadString("MP:NoDefender", nullptr, "D:\\ra2mdpost\\MPSiege.cpp", 0x41);
		return false;
	}
	if (attackers < 1) {
		*message = StringTable::LoadString("MP:NoAttackers", nullptr, "D:\\ra2mdpost\\MPSiege.cpp", 0x46);
		return false;
	}
	return true;
}

// The appends are DynamicVectorClass::AddItem inlined; a team the vector
// cannot take is left made and unlisted (kept).
// gamemd 0x5D6690 MPGameModeClass::CreateMPTeams(DynamicVectorClass<MPTeam>*)
void MPGameModeClass::CreateMPTeams(DynamicVectorClass<MPTeam *> * teams)
{
	MPTeam * const observers = new (std::nothrow) MPObserverTeam; // 0x5C9470
	teams->AddItem(observers);
	for (int i = 1; i <= SessionClass::Instance.MPlayerMax; ++i) { // 0xA8B548
		teams->AddItem(MPCombatTeam::Create(i)); // 0x5C1030
	}
}

// The three appends are DynamicVectorClass::AddItem inlined. The ledger
// cuts the body in two: 0x5CAA50 (its "MPSiegeClass::SpawnBaseUnits", the
// bytes from inside an instruction on) is the attackers' team made and
// appended, through the closing ret 4.
// gamemd 0x5CA9B0 MPSiegeClass::CreateMPTeams(DynamicVectorClass<MPTeam>*)
// gamemd 0x5CAA50 MPSiegeClass::CreateMPTeams(DynamicVectorClass<MPTeam>*) (no function starts there: the tail of the one above)
void MPSiegeClass::CreateMPTeams(DynamicVectorClass<MPTeam *> * teams)
{
	MPTeam * team = new MPObserverTeam;
	teams->AddItem(team);
	team = new MPSiegeDefenderTeam;
	teams->AddItem(team);
	team = new MPSiegeAttackerTeam;
	teams->AddItem(team);
}

// gamemd 0x5CABD0 MPSiegeClass::~MPSiegeClass()
// gamemd 0x5CA670 MPSiegeClass::~MPSiegeClass()
MPSiegeClass::~MPSiegeClass()
{
}

// w7b vector instantiations. The executable holds these members of the
// vector templates as functions of their own next to MPGameModeClass; each
// is, instruction for instruction after renaming, the template body
// converted in runtime/vectorclass.h (SetCapacity 0x40B9A0 / 0x477E10,
// Clear 0x477D20 / 0x40B640, FindItemIndex 0x40BB90, the constructor
// 0x477BE0), compared mechanically on the pseudocode.
// gamemd 0x5D8590 VectorClass<MPGameModeClass *>::SetCapacity(int, MPGameModeClass * *)
template bool VectorClass<MPGameModeClass *>::SetCapacity(int, MPGameModeClass * *);
// gamemd 0x5D8640 VectorClass<MPGameModeClass *>::Clear()
template void VectorClass<MPGameModeClass *>::Clear();
// gamemd 0x5D8730 DynamicVectorClass<MPGameModeClass *>::SetCapacity(int, MPGameModeClass * *)
template bool DynamicVectorClass<MPGameModeClass *>::SetCapacity(int, MPGameModeClass * *);
// gamemd 0x5D8110 DynamicVectorClass<MPGameModeClass *>::Clear()
template void DynamicVectorClass<MPGameModeClass *>::Clear();
// gamemd 0x5D87E0 DynamicVectorClass<MPGameModeClass *>::FindItemIndex(MPGameModeClass * const &) const
template int DynamicVectorClass<MPGameModeClass *>::FindItemIndex(MPGameModeClass * const &) const;

#include "runtime/vectorclass.h"

// The vector functions the executable holds for MPGameModeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x5D88B0 VectorClass<MPGameModeClass *>::~VectorClass() (deleting)
// gamemd 0x5D8900 DynamicVectorClass<MPGameModeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<MPGameModeClass *>::~VectorClass();
// gamemd 0x5D8550 VectorClass<MPGameModeClass *>::operator==(VectorClass<MPGameModeClass *> const &) const
template bool VectorClass<MPGameModeClass *>::operator==(VectorClass<MPGameModeClass *> const &) const;
// gamemd 0x5D8670 VectorClass<MPGameModeClass *>::FindItemIndex(MPGameModeClass * const &) const
template int VectorClass<MPGameModeClass *>::FindItemIndex(MPGameModeClass * const &) const;
// gamemd 0x5D86B0 VectorClass<MPGameModeClass *>::GetItemIndex(MPGameModeClass * const *) const
// gamemd 0x5D8140 VectorClass<MPGameModeClass *>::GetItemIndex(MPGameModeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<MPGameModeClass *>::GetItemIndex(MPGameModeClass * const *) const;
// gamemd 0x5D8160 VectorClass<MPGameModeClass *>::GetItem(int) const
template MPGameModeClass * VectorClass<MPGameModeClass *>::GetItem(int) const;

// Wave 17b: the (capacity, items) constructors the executable holds here,
// each the template's body again (runtime/vectorclass.h; the vtable each
// stores is its instantiation's): MPGameModeClass * (0x7EED40; Get,
// 0x5D6130 and 0x5D7590 build one), UnitTypeClass * and InfantryTypeClass *
// (0x7EA2C4, 0x7EA344; GenerateStartingUnits builds them) and
// DynamicVectorClass<MPGameModeClass *> (0x7EED20).
class InfantryTypeClass;
class UnitTypeClass;

// gamemd 0x5D89F0 VectorClass<MPGameModeClass *>::VectorClass(int, MPGameModeClass * *)
template VectorClass<MPGameModeClass *>::VectorClass(int, MPGameModeClass * *);
// gamemd 0x5D8950 VectorClass<UnitTypeClass *>::VectorClass(int, UnitTypeClass * *)
template VectorClass<UnitTypeClass *>::VectorClass(int, UnitTypeClass * *);
// gamemd 0x5D89A0 VectorClass<InfantryTypeClass *>::VectorClass(int, InfantryTypeClass * *)
template VectorClass<InfantryTypeClass *>::VectorClass(int, InfantryTypeClass * *);
// VectorClass's, then no items counted and a growth of 10.
// gamemd 0x5D86D0 DynamicVectorClass<MPGameModeClass *>::DynamicVectorClass(int, MPGameModeClass * *)
template DynamicVectorClass<MPGameModeClass *>::DynamicVectorClass(int, MPGameModeClass * *);

#include "house/houseclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"

bool MPGameModeClass::ObserverHoldsCell = false;    // 0xABFDD4
bool MPGameModeClass::ObserverCellHandedOn = false; // 0xABFDD5

namespace {

// The C runtime's wcscmp (0x7CA5D3) on the game's 16-bit characters: only
// equality is asked here.
bool SameWide(WideChar const * a, WideChar const * b)
{
	while (*a == *b) {
		if (*a == 0) {
			return true;
		}
		++a;
		++b;
	}
	return false;
}

// Whether the house is an observer: a human's house whose display name is
// that of a session node marked as spectator (SpectatorFlag -1). The first
// node with the name decides. The same loop stands twice in the function.
bool Is_Observer(HouseClass const * house)
{
	if (house == nullptr) {
		return false;
	}
	for (int i = 0; i < NodeNameType::Array.Count; ++i) {
		NodeNameType const * const node = NodeNameType::Array.Items[i];
		if (house->IsControlledByHuman() && SameWide(house->UIName, node->Name)) { // house +0x1602A
			return node->SpectatorFlag == 0xFFFFFFFFu; // +0x6B
		}
	}
	return false;
}

} // namespace

// gamemd 0x5D6890 MPGameModeClass::AssignStartingPositionsToHouse(CellStruct*, int, DynamicVectorClass<CellStruct>*, byte*)
CellStruct * MPGameModeClass::AssignStartingPositionsToHouse(CellStruct * result, int houseIndex,
	DynamicVectorClass<CellStruct> * cells, unsigned char * taken)
{
	ScenarioClass * const scenario = ScenarioClass::Instance;
	// The first cell that has a house already (HouseIndices, +0x1180).
	int given = 0;
	while (given < cells->Count && scenario->HouseIndices[given] == -1) {
		++given;
	}
	HouseClass const * const house = HouseClass::ArrayItems[houseIndex]; // unchecked

	if (given == cells->Count) {
		// The first house of the round: a random cell. (The debug print of
		// the choice is compiled out.)
		ObserverHoldsCell = false;
		ObserverCellHandedOn = false;
		bool const observer = Is_Observer(house);
		int const pick = scenario->Random.RandomRanged(0, cells->Count - 1); // +0x218
		taken[pick] = 1;
		scenario->HouseIndices[pick] = houseIndex;
		if (observer) {
			ObserverHoldsCell = true;
		}
		*result = cells->Items[pick];
		return result;
	}

	if (ObserverHoldsCell && !ObserverCellHandedOn) {
		// The observer's cell goes to this house.
		ObserverCellHandedOn = true;
		scenario->HouseIndices[given] = houseIndex;
		*result = cells->Items[given];
		return result;
	}
	if (Is_Observer(house)) {
		// An observer coming later watches the first given cell.
		ObserverCellHandedOn = true;
		ObserverHoldsCell = true;
		*result = cells->Items[given];
		return result;
	}

	// The free cell farthest from the taken ones: the sum of its distances
	// to them, each the game's square root truncated to a short.
	int best = -1;
	int bestSum = -1;
	for (int i = 0; i < cells->Count; ++i) {
		if (taken[i] != 0) {
			continue;
		}
		int sum = 0;
		for (int k = 0; k < cells->Count; ++k) {
			if (taken[k] == 0) {
				continue;
			}
			// The differences as shorts, squared and summed as doubles.
			double const dx = static_cast<short>(cells->Items[i].X - cells->Items[k].X);
			double const dy = static_cast<short>(cells->Items[i].Y - cells->Items[k].Y);
			sum += static_cast<short>(FPU::Ftol(Math::sqrt(dx * dx + dy * dy))); // 0x4CAC40, 0x7C5F00
		}
		if (bestSum < sum) {
			best = i;
			bestSum = sum;
		}
	}
	if constexpr (Fixes::Enabled) {
		// FIX MPModeNoFreeStartCell: with no free cell the executable marks
		// taken[-1] and HouseIndices[-1] (the words before them) and
		// answers the cell before the list's storage; this leaves the
		// result as it was.
		if (best < 0) {
			return result;
		}
	}
	taken[best] = 1; // taken[-1] with no free cell
	scenario->HouseIndices[best] = houseIndex;
	*result = cells->Items[best];
	return result;
}

#include "housetype/housetypeclass.h"

// gamemd 0x5D6BE0 MPGameModeClass::StartingPositionsToHouseBaseCells(char)
bool MPGameModeClass::StartingPositionsToHouseBaseCells(char unused)
{
	(void)unused; // loaded into DL for 0x688380, which does not read it
	DynamicVectorClass<CellStruct> cells;
	ScenarioClass::StartingCells(&cells); // 0x688380
	for (int i = 0; i < HouseClass::ArrayCount; ++i) {
		HouseClass * const house = HouseClass::ArrayItems[i];
		if (house->Type->MultiplayPassive) { // +0x34 -> +0x1A6
			continue;
		}
		int const point = house->StartPoint; // +0x16058
		if (point == -2) {
			continue;
		}
		if constexpr (Fixes::Enabled) {
			// FIX StartPointIndexBound: the executable indexes the starting
			// cells and the 16 HouseIndices with the start point unchecked
			// (a read past the list, a write past the array into the
			// scenario's next fields); this skips each part for a point
			// outside them.
			if (point >= 0 && point < cells.Count) {
				house->SetBaseSpawnCell(cells.Items[point]);
			}
			if (point >= 0 && point < 16) {
				ScenarioClass::Instance->HouseIndices[point] = i; // +0x1180
			}
			continue;
		}
		house->SetBaseSpawnCell(cells.Items[point]); // unchecked
		ScenarioClass::Instance->HouseIndices[point] = i; // +0x1180, unchecked
	}
	return true;
}

// gamemd 0x5D6C70 MPGameModeClass::StartingPositionsToHouseBaseCells2(bool)
bool MPGameModeClass::StartingPositionsToHouseBaseCells2(bool arg)
{
	(void)arg; // loaded into DL for 0x688380, which does not read it
	DynamicVectorClass<CellStruct> cells;
	ScenarioClass::StartingCells(&cells); // 0x688380
	unsigned char taken[16];
	for (int k = 0; k < 16; ++k) {
		taken[k] = ScenarioClass::Instance->HouseIndices[k] == -1 ? 0 : 1; // +0x1180
	}
	for (int i = 0; i < HouseClass::ArrayCount; ++i) {
		HouseClass * const house = HouseClass::ArrayItems[i];
		if (house->Type->MultiplayPassive) {
			continue;
		}
		// The last start point recorded for this house.
		bool found = false;
		int point = -1;
		for (int k = 0; k < 16; ++k) {
			if (ScenarioClass::Instance->HouseIndices[k] == i) {
				found = true;
				point = k;
			}
		}
		if (found) {
			if constexpr (Fixes::Enabled) {
				// FIX StartPointCellBound: the executable reads the starting
				// cell of the recorded point unchecked (past the list for a
				// map with fewer cells than points); this leaves the spawn
				// cell alone then.
				if (point >= cells.Count) {
					continue;
				}
			}
			house->SetBaseSpawnCell(cells.Items[point]); // unchecked
		} else {
			// (The compiled-out debug print 0x4068E0, "Assigning Starting
			// Points for house %d (%s)".) The executable's result buffer is
			// its own argument's stack word, which AssignStartingPositions-
			// ToHouse leaves alone only when every cell is taken (where the
			// executable reads entry -1); here it starts as cell 0,0.
			CellStruct cell{0, 0};
			house->SetBaseSpawnCell(*AssignStartingPositionsToHouse(&cell, i, &cells, taken)); // slot +0xC4
		}
	}
	return true;
}

// gamemd 0x5D74A0 MPGameModeClass::AllyTeams()
bool MPGameModeClass::AllyTeams()
{
	for (int i = 0; i < HouseClass::ArrayCount; ++i) {
		HouseClass * const house = HouseClass::ArrayItems[i];
		if (house->Type->MultiplayPassive) { // +0x34 -> +0x1A6
			continue;
		}
		if (house->Team == -2 || house->Team == -1) { // +0x1605C
			continue;
		}
		// Only the houses after this one; the count is read again after
		// each, and this house's team again from the list.
		for (int j = i + 1; j < HouseClass::ArrayCount; ++j) {
			HouseClass * const other = HouseClass::ArrayItems[j];
			if (other->Type->MultiplayPassive) {
				continue;
			}
			if (HouseClass::ArrayItems[i]->Team != other->Team) {
				continue;
			}
			house->MakeAlly(other, false);
			other->MakeAlly(house, false);
		}
	}
	return true;
}

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

// gamemd 0x5D7550 MPGameModeClass::House_Team(int) (?)
int MPGameModeClass::House_Team(int index)
{
	return HouseClass::Array.Items[index]->Team; // 0xA8022C; +0x1605C
}

// gamemd 0x5D7030 MPGameModeClass::SpawnBaseUnits(HouseClass*, DWORD)
bool MPGameModeClass::SpawnBaseUnits(HouseClass * house, unsigned)
{
	if (!SessionClass::Instance.Config.Bases) { // 0xA8B258
		return true;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma9 StartInMultiplayer.WithConst= (Ares 0.D).
		if (Library::Gamma9::Start_With_Yard(house)) {
			return true;
		}
	}
	// HouseClass::FirstOwnedFromArray (0x505310) takes any list of techno
	// types in the executable (it reads OwnerFlags only); the tree declares
	// it for building lists (MERGE: HouseClass), so the rules' unit list
	// goes through it as it is (as in src/cell/cellcrate.cpp).
	DynamicVectorClass<UnitTypeClass *> const & units = RulesClass::Instance->BaseUnit; // 0x8871E0 +0xB20
	TechnoTypeClass * const found =
		house->FirstOwnedFromArray(reinterpret_cast<DynamicVectorClass<BuildingTypeClass *> const &>(units));
	if (found == nullptr) {
		return false;
	}
	// operator new(0x8E8) (0x7C8E17), then the constructor (0x7353C0);
	// GameNew answers null when nothing could be made.
	UnitClass * const unit = GameNew<UnitClass>(static_cast<UnitTypeClass *>(found), house);
	if (unit == nullptr) {
		return false;
	}
	CoordStruct centre;
	if (unit->Unlimbo(*house->GetBaseCenterCoords(&centre), static_cast<DirType>(0))) { // 0x50DF30; slot 54
		return true;
	}
	CellStruct cell;
	if (ScenarioClass::PlaceNear(unit, *house->GetBaseCenter(&cell), 1)) { // 0x50DEF0; 0x688ED0
		return true;
	}
	delete unit; // slot 8 with 1
	return false;
}

// gamemd 0x5CB440 MPUnholyAllianceClass::SpawnBaseUnits(HouseClass*, DWORD)
bool MPUnholyAllianceClass::SpawnBaseUnits(HouseClass * house, unsigned)
{
	bool failed = false;
	for (int i = RulesClass::Instance->BaseUnit.Count - 1; i >= 0; --i) { // 0x8871E0 +0xB30
		// The list is read again on each pass.
		UnitTypeClass * const type = RulesClass::Instance->BaseUnit.Items[i]; // +0xB24
		if (type == nullptr) {
			failed = true;
			continue;
		}
		// operator new(0x8E8) (0x7C8E17), then the constructor (0x7353C0);
		// GameNew answers null when nothing could be made.
		UnitClass * const unit = GameNew<UnitClass>(type, house);
		if (unit == nullptr) {
			failed = true;
			continue;
		}
		CellStruct centre;
		CellStruct const base = *house->GetBaseCenter(&centre); // 0x50DEF0; asked for every entry
		short const x = static_cast<short>(base.X + 3);
		short const y = static_cast<short>(base.Y + 3);
		if (i == 0) {
			CoordStruct const at{x * 256 + 128, y * 256 + 128, 0};
			if (unit->Unlimbo(at, static_cast<DirType>(0))) { // slot 54
				continue;
			}
		}
		CellStruct cell;
		if (ScenarioClass::PlaceNear(unit, *house->GetBaseCenter(&cell), 3)) { // 0x688ED0
			continue;
		}
		failed = true;
		delete unit; // slot 8 with 1
	}
	return !failed;
}

// The function at 0x5CAAC0 is in the ledger's function list as FUN_005CAAC0;
// it is the siege's slot 50 (vtable 0x7EE6FC +0xC8), so it takes the slot's
// name. YRpp names 0x5CAA50 so, which is no function start (it falls inside
// an instruction of the code after MPSiegeClass::CreateMPTeams).
// gamemd 0x5CAAC0 MPSiegeClass::SpawnBaseUnits(HouseClass*, DWORD)
bool MPSiegeClass::SpawnBaseUnits(HouseClass * house, unsigned unused)
{
	int index = 0;
	while (index < NodeNameType::Array.Count && NodeNameType::Array.Items[index]->HouseIndex != house->ArrayIndex) {
		++index; // +0x6F; +0x30
	}
	if (index >= NodeNameType::Array.Count) {
		MPGameModeClass::SpawnBaseUnits(house, unused); // 0x5D7030, not through the vtable
		return false;
	}
	if (NodeNameType::Array.Items[index]->SpectatorFlag != 1) { // +0x6B: the siege's team number
		return MPGameModeClass::SpawnBaseUnits(house, unused);
	}
	BuildingTypeClass * const type = house->FirstBuildableFromArray(RulesClass::Instance->BuildConst); // 0x5051E0; +0x8AC
	if (type == nullptr) {
		return false;
	}
	// operator new(0x720) (0x7C8E17), then the constructor (0x43B740);
	// GameNew answers null (nothing made) while BuildingClass is abstract.
	BuildingClass * const yard = GameNew<BuildingClass>(type, house);
	if (yard == nullptr) {
		return false;
	}
	CoordStruct centre;
	if (yard->Unlimbo(*house->GetBaseCenterCoords(&centre), static_cast<DirType>(0))) { // 0x50DF30; slot 54
		return true;
	}
	CellStruct cell;
	if (ScenarioClass::PlaceNear(yard, *house->GetBaseCenter(&cell), 1)) { // 0x50DEF0; 0x688ED0
		return true;
	}
	delete yard; // slot 8 with 1
	return false;
}

// ---- the constructors and the starting units (wave 18b, middle range) ----

#include "file/ccfileclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "mission/missioncontrolclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"


// gamemd 0x5D5B60 MPGameModeClass::MPGameModeClass(wchar_t**, wchar_t**, char**, char**, bool, int)
MPGameModeClass::MPGameModeClass(WideWstring const & name, WideWstring const & tooltip, Wstring const & iniFilename,
	Wstring const & mapFilter, bool aiAllowed, int index)
	: UIName(name), CSFTooltip(tooltip), MPModeIndex(index), INIFilename(iniFilename), MapFilter(mapFilter),
	  AIAllowed(aiAllowed)
{
	// MPTeams: empty, growth 10 (its vtable 0x7EEE34 and the fields set
	// inline). 0x7B6720 and 0x7B4690 copy the strings.
	INI = nullptr;            // +0x38
	unknown_4 = false;        // +0x04
	wolTourney = true;        // +0x3D
	wolClanTourney = true;    // +0x3E
	AlliesAllowed = true;     // +0x3C
	MustAlly = false;         // +0x3F
	INI = new CCINIClass;     // operator new(0x58), the INIClass fields and the vtable 0x7E1AF4 inline
	{
		CCFileClass file(INIFilename); // 0x473A30
		if (file.Exists(false)) {      // 0x473C50
			INI->ReadCCFile(&file, false, false); // 0x4741F0
		}
	}
	// The section's name through the pointer at 0x7EED18.
	char const * const section = "MultiplayerDialogSettings"; // 0x83079C
	if (INI != nullptr && INI->GetSection(section) != nullptr) { // 0x526810
		wolTourney = INI->ReadBool(section, "WonlineTournamentAllowed", wolTourney);         // 0x5295F0
		wolClanTourney = INI->ReadBool(section, "WonlineClanTournamentAllowed", wolClanTourney);
		AlliesAllowed = INI->ReadBool(section, "AlliesAllowed", AlliesAllowed);
		MustAlly = INI->ReadBool(section, "MustAlly", MustAlly);
		if (MustAlly && !AlliesAllowed) {
			MustAlly = false;
		}
	}
}

// gamemd 0x5C0DD0 MPBattleClass::MPBattleClass(wchar_t**, wchar_t**, char**, char**, bool, int)
MPBattleClass::MPBattleClass(WideWstring const & name, WideWstring const & tooltip, Wstring const & iniFilename,
	Wstring const & mapFilter, bool aiAllowed, int index)
	: MPGameModeClass(name, tooltip, iniFilename, mapFilter, aiAllowed, index)
{
}

// gamemd 0x5C5CE0 MPFreeForAllClass::MPFreeForAllClass(wchar_t**, wchar_t**, char**, char**, bool, int)
MPFreeForAllClass::MPFreeForAllClass(WideWstring const & name, WideWstring const & tooltip,
	Wstring const & iniFilename, Wstring const & mapFilter, bool aiAllowed, int index)
	: MPGameModeClass(name, tooltip, iniFilename, mapFilter, aiAllowed, index)
{
}

// gamemd 0x5C6150 MPManBattleClass::MPManBattleClass(wchar_t**, wchar_t**, char**, char**, bool, int)
MPManBattleClass::MPManBattleClass(WideWstring const & name, WideWstring const & tooltip,
	Wstring const & iniFilename, Wstring const & mapFilter, bool aiAllowed, int index)
	: MPGameModeClass(name, tooltip, iniFilename, mapFilter, aiAllowed, index)
{
}

// gamemd 0x5C93E0 MPMegawealthClass::MPMegawealthClass(wchar_t**, wchar_t**, char**, char**, bool, int)
MPMegawealthClass::MPMegawealthClass(WideWstring const & name, WideWstring const & tooltip,
	Wstring const & iniFilename, Wstring const & mapFilter, bool aiAllowed, int index)
	: MPGameModeClass(name, tooltip, iniFilename, mapFilter, aiAllowed, index)
{
}

// gamemd 0x5CA630 MPSiegeClass::MPSiegeClass(wchar_t**, wchar_t**, char**, char**, bool, int)
MPSiegeClass::MPSiegeClass(WideWstring const & name, WideWstring const & tooltip, Wstring const & iniFilename,
	Wstring const & mapFilter, bool aiAllowed, int index)
	: MPGameModeClass(name, tooltip, iniFilename, mapFilter, aiAllowed, index)
{
}

// gamemd 0x5CB3A0 MPUnholyAllianceClass::MPUnholyAllianceClass(wchar_t**, wchar_t**, char**, char**, bool, int)
MPUnholyAllianceClass::MPUnholyAllianceClass(WideWstring const & name, WideWstring const & tooltip,
	Wstring const & iniFilename, Wstring const & mapFilter, bool aiAllowed, int index)
	: MPGameModeClass(name, tooltip, iniFilename, mapFilter, aiAllowed, index)
{
}

// gamemd 0x5D6370 MPGameModeClass::FirstValidMapIndex()
int MPGameModeClass::FirstValidMapIndex()
{
	DynamicVectorClass< ::MultiMission *> const & missions = SessionClass::Instance.MultiMission; // 0xA8B8C8
	int const count = missions.Count; // 0xA8B8D8, read once
	for (int i = 0; i < count; ++i) {
		if (Is_Valid_Map(missions.Items[i])) { // 0xA8B8CC, read each time; 0x5D63E0 inlined
			return i;
		}
	}
	return -1;
}

// gamemd 0x5D63E0 MPGameModeClass::Is_Valid_Map(MultiMission const *) (?)
bool MPGameModeClass::Is_Valid_Map(::MultiMission const * mission)
{
	if (mission->Is_Random_Map()) { // 0x69ADF0
		return IsAIAllowed();       // slot 15 (+0x3C)
	}
	if (!mission->TournamentMap && WOL::IsTournamentGame()) { // +0x17C; 0x77D940
		return false;
	}
	return mission->Allows_Mode(MapFilter); // 0x69AE10; +0x30
}

// gamemd 0x5D6430 MPGameModeClass::RandomHumanCountryIndex()
int MPGameModeClass::RandomHumanCountryIndex()
{
	return SessionClass::Random_Side(); // 0x69B670
}

// gamemd 0x5D70F0 MPGameModeClass::GenerateStartingUnits(HouseClass*, int&)
bool MPGameModeClass::GenerateStartingUnits(HouseClass * house, int & amountToSpend)
{
	int const starting = amountToSpend;
	if (starting <= 0) {
		return true;
	}
	// VectorClass<UnitTypeClass *> / <InfantryTypeClass *> built empty
	// (0x5D8950, 0x5D89A0) and grown by 10.
	DynamicVectorClass<UnitTypeClass *> units;
	DynamicVectorClass<InfantryTypeClass *> infantry;
	unsigned const ownerBit = 1u << (house->Type->TypeIndex & 31); // +0x34, +0xB4
	for (int i = 0; i < UnitTypeClass::Array.Count; ++i) { // 0xA83CF0, read anew each time
		UnitTypeClass * const type = UnitTypeClass::Array.Items[i]; // 0xA83CE4
		if (!type->AllowedToStartInMultiplayer || (type->OwnerFlags & ownerBit) == 0 // +0x6D5, +0x6CC
			|| type->TechLevel > house->TechLevel) { // +0x634, +0x1D4
			continue;
		}
		DynamicVectorClass<UnitTypeClass *> const & baseUnits = RulesClass::Instance->BaseUnit; // +0xB20
		bool isBaseUnit = false;
		for (int j = 0; j < baseUnits.Count; ++j) {
			if (baseUnits.Items[j] == type) {
				isBaseUnit = true;
				break;
			}
		}
		if (!isBaseUnit) {
			units.AddItem(type);
		}
	}
	for (int i = 0; i < InfantryTypeClass::Array.Count; ++i) { // 0xA8E358
		InfantryTypeClass * const type = InfantryTypeClass::Array.Items[i]; // 0xA8E34C
		if (type->AllowedToStartInMultiplayer && (type->OwnerFlags & ownerBit) != 0
			&& type->TechLevel <= house->TechLevel) {
			infantry.AddItem(type);
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma9 StartInMultiplayer.Types= (Ares 0.D).
		Library::Gamma9::Start_Types(house, units, infantry);
	}
	if (units.Count == 0 && infantry.Count == 0) {
		// LIBRARY Gamma9 (Ares 0.D): none is no failure.
		return Library::Points ? Library::Gamma9::In_Series() : false;
	}

	int attemptsLeft = 20;
	while (amountToSpend > 0 && attemptsLeft > 0) {
		TechnoTypeClass * type;
		if (amountToSpend > starting / 3 && units.Count != 0) {
			type = units.Items[ScenarioClass::Instance->Random.RandomRanged(0, units.Count - 1)]; // +0x218; 0x65C7E0
		} else {
			if constexpr (Library::Points) {
				// LIBRARY Gamma9 (Ares 0.D): no starting infantry, no crash.
				if (infantry.Count == 0 && Library::Gamma9::In_Series()) {
					break;
				}
			}
			if constexpr (Fixes::Enabled) {
				// FIX StartingUnitsNoInfantry: the executable draws
				// RandomRanged(0, -1) and reads the empty list's null storage
				// (a fault); this stops the spending.
				if (infantry.Count == 0) {
					break;
				}
			}
			type = infantry.Items[ScenarioClass::Instance->Random.RandomRanged(0, infantry.Count - 1)];
		}
		// __RTDynamicCast (0x7CAAE4) of what slot 35 makes to TechnoClass.
		TechnoClass * const techno = dynamic_cast<TechnoClass *>(type->CreateObject(house)); // +0x8C
		CellStruct centre;
		if (!ScenarioClass::PlaceNear(techno, *house->GetBaseCenter(&centre), 4)) { // 0x50DEF0; 0x688ED0
			if (techno != nullptr) {
				delete techno; // slot 8 with 1
			}
			--attemptsLeft;
			continue;
		}
		amountToSpend -= type->GetCost(); // slot 43 (+0xAC)
		if ((ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::InitialVeteran)) != 0) { // +0x00, 0x200
			techno->Veterancy.SetElite(true); // +0x150; 0x7500B0
		}
		techno->ForceMission(house->IsControlledByHuman() ? Mission::Guard : Mission::Area_Guard); // 0x50B730; slot 124
	}
	return true;
}

// Wave 19b (middle range): the mode list's helpers, the free-for-all
// dropdown and the siege's start points.

#include "game/globals.h"
#include "runtime/debuglog.h"

// gamemd 0x5D6D80 MPGameModeClass::CreateUnits() (?)
bool MPGameModeClass::CreateUnits()
{
	SessionClass & session = SessionClass::Instance;
	int budget = 0;
	if (session.Config.UnitCount > 0) { // 0xA8B270
		// The countries in the game: each house's country bit, the shift
		// count taken modulo 32 by `shl` (quirk kept), passive countries
		// left out.
		unsigned countries = 0;
		for (int i = 0; i < HouseClass::ArrayCount; ++i) { // 0xA80238
			HouseTypeClass const * const country = HouseClass::ArrayItems[i]->Type; // 0xA8022C; +0x34
			if (!country->MultiplayPassive) { // +0x1A6
				countries |= 1u << (static_cast<unsigned>(country->TypeIndex) & 31u); // +0xB4
			}
		}
		int total = 0;
		int kinds = 0;
		for (int i = 0; i < UnitTypeClass::Array.Count; ++i) { // 0xA83CF0
			UnitTypeClass * const type = UnitTypeClass::Array.Items[i]; // 0xA83CE4
			if (!type->AllowedToStartInMultiplayer || (countries & type->OwnerFlags) == 0 // +0x6D5; +0x6CC
				|| type->TechLevel > Unsorted::TechLevel) { // +0x634; 0x822CF4
				continue;
			}
			// The rules' BaseUnit list (RulesClass::Instance read again
			// after each cost).
			DynamicVectorClass<UnitTypeClass *> const & base = RulesClass::Instance->BaseUnit; // +0xB20
			bool isBase = false;
			for (int j = 0; j < base.Count; ++j) {
				if (base.Items[j] == type) {
					isBase = true;
					break;
				}
			}
			if (isBase) {
				continue;
			}
			++kinds;
			total += type->GetCost(); // slot 43
		}
		for (int i = 0; i < InfantryTypeClass::Array.Count; ++i) { // 0xA8E358
			InfantryTypeClass * const type = InfantryTypeClass::Array.Items[i]; // 0xA8E34C
			if (type->AllowedToStartInMultiplayer && (countries & type->OwnerFlags) != 0
				&& type->TechLevel <= Unsorted::TechLevel) {
				++kinds;
				total += type->GetCost();
			}
		}
		if (kinds == 0) {
			kinds = 1;
		}
		budget = (kinds / 2 + total) / kinds * session.Config.UnitCount;
		if constexpr (Library::Points) {
			// LIBRARY Gamma9 StartInMultiplayerUnitCost= (Ares 0.D).
			budget = Library::Gamma9::Start_Budget((kinds / 2 + total) / kinds, session.Config.UnitCount, budget);
		}
	}
	for (int i = 0; i < HouseClass::ArrayCount; ++i) {
		HouseClass * const house = HouseClass::ArrayItems[i];
		if (house->Type->MultiplayPassive || Is_Observer(house)) { // +0x34, +0x1A6
			continue;
		}
		int amount = budget;
		// The executable pushes the amount's address as the second
		// argument, which no SpawnBaseUnits reads; 0 here.
		if (!SpawnBaseUnits(house, 0)) { // slot 50
			return false;
		}
		if (!GenerateStartingUnits(house, amount)) { // slot 51
			return false;
		}
		if (amount > 0) {
			house->GiveMoney(amount); // 0x4F9950
		}
		house->FactoryProducedBuildingTypes.Clear(); // +0x55A0, slot 3
		house->FactoryProducedAircraftTypes.Clear(); // +0x55DC
		house->FactoryProducedInfantryTypes.Clear(); // +0x55C8
		house->FactoryProducedUnitTypes.Clear();     // +0x55B4
	}
	Debug::Log("Finished unit generation. Random number is %d\n",
		ScenarioClass::Instance->Random.RandomRanged(0, 0xFFFF)); // 0x830990; 0xA8B230 +0x218; 0x65C7E0
	return true;
}

#include "ui/netshare.h"

// gamemd 0x5D7E50 MPGameModeClass::DeleteModes() (?)
void MPGameModeClass::DeleteModes()
{
	// The list is made on first use (the function-local static's guard,
	// 0xABFD70, tested before each read).
	for (int i = 0; i < ModeList()->Count; ++i) { // 0xABFDB0
		MPGameModeClass * const mode = ModeList()->Items[i]; // 0xABFDA4
		if (mode != nullptr) {
			delete mode; // slot 0 with 1
		}
	}
}

// gamemd 0x5D6000 MPGameModeClass::FillModeCombo(HWND, int) (?)
void MPGameModeClass::FillModeCombo(void * window, int modeIndex)
{
	UI::ClearComboBox(window); // 0x623840
	bool const mode5 = SessionClass::Instance.GameMode == 5; // 0xA8B238, read once
	// ModeList() makes the list on first use (the guard bit 0xABFD70),
	// tested again before the count and before each item.
	for (int i = 0; i < ModeList()->Count; ++i) { // 0xABFDB0
		MPGameModeClass * const mode = ModeList()->Items[i]; // 0xABFDA4
		if (mode5 && !mode->vt_entry_40()) { // slot 16
			continue;
		}
		// The wParam of CB_ADDSTRING is the register the item went into,
		// 0 each time.
		std::intptr_t const item = Platform::Send_Message(window, 0x143, 0,
			reinterpret_cast<std::intptr_t>(mode->UIName.PeekBuffer())); // +0x20; 0x7B7140; SendMessageA 0x7E14A4
		if (mode->MPModeIndex == modeIndex) { // +0x28
			Platform::Send_Message(window, 0x14E, static_cast<std::uintptr_t>(item), 0); // CB_SETCURSEL
		}
		Platform::Send_Message(window, 0x151, static_cast<std::uintptr_t>(item), reinterpret_cast<std::intptr_t>(mode)); // CB_SETITEMDATA
	}
}

// gamemd 0x5D6130 MPGameModeClass::FillModeList(HWND, int) (?)
void MPGameModeClass::FillModeList(void * window, int modeIndex)
{
	Platform::Send_Message(window, 0x184, 0, 0); // LB_RESETCONTENT; SendMessageA (0x7E14A4)
	bool const mode5 = SessionClass::Instance.GameMode == 5; // 0xA8B238, read once
	for (int i = 0; i < ModeList()->Count; ++i) { // the count read again each time
		MPGameModeClass * const mode = ModeList()->Items[i];
		if (!mode->wolTourney && SessionClass::Instance.GameMode == 4 && WOL::IsTournamentGame()) { // +0x3D; 0x77D940
			continue;
		}
		if (!mode->wolClanTourney && SessionClass::Instance.GameMode == 4 && WOL::IsTeamLockedGame()) { // +0x3E; 0x77D970
			continue;
		}
		// The first player row's node is read unchecked.
		NodeNameType const * const self = SessionClass::Instance.PlayerRowNodes[0]; // 0xA8DA90
		bool hasSelf = true;
		if constexpr (Fixes::Enabled) {
			// FIX MPModeListNullFirstRow: the executable reads SpectatorFlag
			// (+0x6B) of an empty first row's null node when the observer
			// row is 0; this takes no node for no observer.
			hasSelf = self != nullptr;
		}
		if (NetShare::ObserverRow == 0 && hasSelf && self->SpectatorFlag == 0xFFFFFFFFu // 0x8316A4; +0x6B
			&& !mode->vt_entry_BC()) { // slot 47
			continue;
		}
		if (mode5 && !mode->vt_entry_40()) { // slot 16
			continue;
		}
		std::intptr_t const item = Platform::Send_Message(window, 0x4CD, 0,
			reinterpret_cast<std::intptr_t>(mode->UIName.PeekBuffer())); // +0x20; 0x7B7140
		if (mode->MPModeIndex == modeIndex) { // +0x28
			Platform::Send_Message(window, 0x186, static_cast<std::uintptr_t>(item), 0); // LB_SETCURSEL
		}
		Platform::Send_Message(window, 0x19A, static_cast<std::uintptr_t>(item), reinterpret_cast<std::intptr_t>(mode)); // LB_SETITEMDATA
	}
}

// gamemd 0x5D67B0 MPGameModeClass::GetINI() (?)
CCINIClass * MPGameModeClass::GetINI()
{
	if (INI == nullptr) { // +0x38
		INI = new CCINIClass; // operator new(0x58), the INIClass fields and the vtable 0x7E1AF4 inline
		CCFileClass file(INIFilename); // +0x2C; 0x473A30
		if (file.Exists(false)) {      // 0x473C50
			INI->ReadCCFile(&file, false, false); // 0x4741F0
		}
	} // ~CCFileClass in line (0x43AE50, 0x431B80)
	return INI;
}

// gamemd 0x5C5DD0 MPFreeForAllClass::PopulateTeamDropdownForPlayer(HWND, int)
void MPFreeForAllClass::PopulateTeamDropdownForPlayer(void * window, int index)
{
	UI::ClearComboBox(window); // 0x623840
	if (MPTeam * const team = FindMPTeam(index)) { // 0x5D6620
		team->AddToList(window); // 0x5D8D10
	}
	if (MPTeam * const observers = FindMPTeam(-1)) {
		observers->AddToList(window);
	}
	Platform::Send_Message(window, 0x14E, 0, 0); // CB_SETCURSEL
}

// gamemd 0x5CA800 MPSiegeClass::StartingPositionsToHouseBaseCells2(bool)
bool MPSiegeClass::StartingPositionsToHouseBaseCells2(bool arg)
{
	(void)arg; // loaded into DL for 0x688380, which does not read it
	DynamicVectorClass<CellStruct> cells;
	ScenarioClass::StartingCells(&cells); // 0x688380
	unsigned char taken[16] = {};
	int node = 0;
	while (node < NodeNameType::Array.Count && NodeNameType::Array.Items[node]->SpectatorFlag != 1) { // 0xA8DA84; +0x6B
		++node;
	}
	if (node >= NodeNameType::Array.Count) {
		return false;
	}
	int const index = NodeNameType::Array.Items[node]->HouseIndex; // +0x6F
	if (index < 0 || index >= HouseClass::ArrayCount) { // 0xA80238
		return false;
	}
	HouseClass * const defender = HouseClass::ArrayItems[index]; // 0xA8022C
	if (defender->Type->MultiplayPassive) { // +0x34 -> +0x1A6
		return false;
	}
	// (The compiled-out debug print 0x4068E0, "Assigning Starting Points
	// for Defender %d (%s)".)
	taken[0] = 1;
	// The first point is read whatever the count.
	bool first = true;
	if constexpr (Fixes::Enabled) {
		// FIX MPSiegeNoStartCell: the executable reads the first starting
		// cell of an empty list (no storage: a read through null); this
		// leaves the defender's spawn cell alone then.
		first = cells.Count > 0;
	}
	if (first) {
		defender->SetBaseSpawnCell(cells.Items[0]); // 0x50E000
	}
	for (int i = 0; i < HouseClass::ArrayCount; ++i) { // the count read again each time
		HouseClass * const house = HouseClass::ArrayItems[i];
		if (house->Type->MultiplayPassive || house == defender) {
			continue;
		}
		// ("Assigning Starting Points for Attacker %d (%s)".) The
		// executable's result buffer is its own argument's stack word, as
		// in the base's slot; here it starts as cell 0,0.
		CellStruct cell{0, 0};
		house->SetBaseSpawnCell(*AssignStartingPositionsToHouse(&cell, i, &cells, taken)); // slot 49 (+0xC4)
	}
	return true;
}

// --- MPCooperativeClass (wave 21b) -------------------------------------------

#include "coopcamp/coopcampaignclass.h"
#include "game/gameoptionsclass.h"
#include "platform/postmessage.h"

// gamemd 0x5C1D80 MPCooperativeClass::vt_entry_14(DWORD)
bool MPCooperativeClass::vt_entry_14(WideWstring * message)
{
	if (NodeNameType::Array.Count == 2 && Campaign != nullptr) { // 0xA8DA84; +0x40
		Campaign->SetPlayerNames(NodeNameType::Array.Items[0]->Name, NodeNameType::Array.Items[1]->Name); // 0x49B760
	}
	return MPGameModeClass::vt_entry_14(message); // 0x5D6310
}

// gamemd 0x5C2CE0 MPCooperativeClass::PopulateTeamDropdownForPlayer(HWND, int)
void MPCooperativeClass::PopulateTeamDropdownForPlayer(void * window, int index)
{
	MPGameModeClass::PopulateTeamDropdownForPlayer(window, index); // 0x5D6540
}

// gamemd 0x5C21A0 MPCooperativeClass::vt_entry_78(DWORD)
void MPCooperativeClass::vt_entry_78(void * dialog)
{
	if (void * const bar = Platform::Get_Dialog_Item(dialog, 0x732)) { // GetDlgItem 0x7E14A8
		Platform::Post_Message(bar, 0x405, 1, GameOptionsClass::Instance.CampDifficulty); // TBM_SETPOS; 0xA8EB68
	}
}

// gamemd 0x5C4E90 MPCooperativeClass::vt_entry_B4(DynamicVectorClass<int>, int*)
bool MPCooperativeClass::vt_entry_B4(DynamicVectorClass<int> list, int * result)
{
	static_cast<void>(list);
	*result = 0;
	return Campaign != nullptr; // +0x40
}

// gamemd 0x5C4670 MPCooperativeClass::vt_entry_B8()
int MPCooperativeClass::vt_entry_B8()
{
	if (Campaign == nullptr) { // +0x40
		return 0;
	}
	// The answers are read whether the getters answered or not: for a
	// campaign not yet set the executable compares two stack words it
	// never wrote (garbage).
	int count;
	int index;
	if constexpr (Fixes::Enabled) {
		// FIX MPCoopCampaignCountsUnset: the executable compares two stack
		// words a campaign not set leaves unwritten; this starts them
		// different (0 and -1), so such a campaign answers 0.
		count = 0;
		index = -1;
	}
	Campaign->GetMapCount(count); // 0x49BCA0
	Campaign->GetMapIndex(index); // 0x49BCC0
	if (count != index) {
		return 0;
	}
	int campaign = 0;
	Campaign->GetCampaignIndex(campaign); // 0x49BC80
	// The shift is the processor's (shl by the low five bits); logged
	// (0x4068E0, 0x82DFDC, dropped).
	return static_cast<int>(1u << (static_cast<unsigned>(campaign) & 31u));
}

// gamemd 0x5C3EC0 MPCooperativeClass::MakeCampaign() (?)
bool MPCooperativeClass::MakeCampaign()
{
	delete Campaign; // 0x49B720, 0x7C8B3D; +0x40
	Campaign = nullptr;
	// 0x70 bytes (0x7C8E17), 0x49B610. The executable goes on with a null
	// campaign when the allocation fails; it does not fail here.
	Campaign = new CoopCampaignClass;
	Campaign->SetCampaign(0); // 0x49CAF0, its answer dropped
	if (NodeNameType::Array.Count == 2) { // 0xA8DA84
		Campaign->SetPlayerNames(NodeNameType::Array.Items[0]->Name, NodeNameType::Array.Items[1]->Name); // 0x49B760
	}
	return Campaign != nullptr;
}

#include "coopcamp/coopcampaignini.h"
#include "text/stricmp.h"

#include <cstring>

// gamemd 0x5C1980 MPCooperativeClass::CampaignOfChosenMap() (?)
int MPCooperativeClass::CampaignOfChosenMap()
{
	CoopCampaignINIClass & list = CoopCampaignINIClass::Instance; // 0x89F518
	int found = -1;
	// The count (+0x5C, 0x89F574) is read again after each campaign.
	for (int i = 0; i < list.Count; ++i) {
		CoopCampaignINIClass::Entry * entry = nullptr;
		list.GetEntry(i, &entry); // 0x49E3B0
		for (int part = 0; part < 3; ++part) {
			int const index = SessionClass::Instance.Config.ScenarioIndex; // 0xA8B254
			if (index == 0) {
				continue;
			}
			if constexpr (Fixes::Enabled) {
				// FIX MPCoopChosenMapNoMaps: the executable reads the first
				// map's names of an entry without a map list (or of a null
				// entry) through null; this passes such a campaign over.
				if (entry == nullptr || entry->Maps == nullptr) {
					continue;
				}
			}
			char const * const fileName = SessionClass::Instance.MultiMission.Items[index]->FileName; // 0xA8B8CC; +0x58
			char const * const mapName = entry->Maps[0][part]; // +0x0C, 0x104 bytes a name
			if (Game_strnicmp(fileName, mapName, std::strlen(mapName)) == 0) { // 0x7CD680
				found = i;
			}
		}
	}
	return found;
}

// Wave 22b: reading the modes from MPModesMD.ini.

namespace {

char const MultiplayerFile[] = "D:\\ra2mdpost\\Multiplayer.cpp"; // 0x8309F4

// The next comma-separated piece of `value` from `start` into `piece`,
// the blanks (0x830A14) cut from both its ends; answers where the next
// piece starts (Wstring::GetToken 0x7B5F10, TrimToFirstDifference
// 0x7B51D0, TrimTrailingCharacters 0x7B5230).
int Next_Piece(Wstring const & value, int start, Wstring & piece)
{
	int const next = value.GetToken(start, ",", piece); // 0x817F70
	piece.TrimToFirstDifference(Wstring(" "));
	piece.TrimTrailingCharacters(Wstring(" "));
	return next;
}

} // namespace

// gamemd 0x5D7590 MPGameModeClass::Load_Modes(Wstring &, MPGameModeClass::InitializerBase *) (?)
void MPGameModeClass::Load_Modes(Wstring & section, InitializerBase * maker)
{
	CCFileClass file("MPModesMD.ini"); // 0x4739F0; 0x830A18
	if (!file.Exists(false)) { // 0x473C50
		return;
	}
	INIClass ini; // vtable 0x7EA5F4
	if (!ini.Load(file, false)) { // 0x525A10
		return;
	}
	int const keys = ini.GetKeyCount(section); // 0x526A30
	for (int k = 0; k < keys; ++k) {
		Wstring key = ini.GetKeyName(section, k); // 0x526D90
		int const index = key.ToInteger();        // 0x7B6280
		Wstring value;
		Wstring empty(""); // 0x889F64
		if (ini.ReadString(section, key, empty, value) <= 0) { // 0x528C00
			continue;
		}
		// The first two pieces are checked before they are trimmed.
		Wstring label;
		int at = value.GetToken(0, ",", label);
		if (label.Length() == 0) {
			continue;
		}
		label.TrimToFirstDifference(Wstring(" "));
		label.TrimTrailingCharacters(Wstring(" "));
		WideWstring name(StringTable::LoadString(label.PeekBuffer(), nullptr, MultiplayerFile, 0x406)); // 0x734E60, 0x7B66D0
		Wstring tipLabel;
		at = value.GetToken(at, ",", tipLabel);
		if (tipLabel.Length() == 0) {
			continue;
		}
		tipLabel.TrimToFirstDifference(Wstring(" "));
		tipLabel.TrimTrailingCharacters(Wstring(" "));
		WideWstring tooltip(StringTable::LoadString(tipLabel.PeekBuffer(), nullptr, MultiplayerFile, 0x411));
		Wstring iniName;
		at = value.GetToken(at, ",", iniName);
		if (iniName.Length() == 0) {
			continue;
		}
		iniName.TrimToFirstDifference(Wstring(" "));
		iniName.TrimTrailingCharacters(Wstring(" "));
		Wstring filter;
		at = Next_Piece(value, at, filter);
		Wstring computers;
		Next_Piece(value, at, computers);
		bool aiAllowed = true;
		if (computers.Length() != 0) {
			aiAllowed = Game_stricmp(computers.PeekBuffer(), "false") != 0; // 0x7C8D20; 0x81C5E8
		}
		if (name.Length() == 0 || iniName.Length() == 0 || filter.Length() == 0) { // 0x7B71B0, 0x7B54B0
			continue;
		}
		MPGameModeClass * const mode = maker->Allocate(&name, &tooltip, &iniName, &filter, aiAllowed, index); // slot 1
		// Modelling: a maker makes no mode only when its allocation fails,
		// which it does not here; such a null mode adds nothing (the
		// executable would read its index).
		if (mode == nullptr) {
			continue;
		}
		// After every mode whose index is not above this one's.
		DynamicVectorClass<MPGameModeClass *> & modes = *ModeList(); // 0xABFDA0
		int place = 0;
		while (place < modes.Count && modes.Items[place]->MPModeIndex <= mode->MPModeIndex) { // +0x28
			++place;
		}
		// Modelling: a mode the list cannot take (its growth failing, an
		// allocation that does not fail here) is freed; the executable
		// drops it, a leak no mod can see.
		if (!modes.InsertAfter(mode, place - 1)) {
			delete mode;
		}
	}
}

// gamemd 0x5D7CE0 MPGameModeClass::Init_Modes() (?)
void MPGameModeClass::Init_Modes()
{
	DynamicVectorClass<MPGameModeClass *> & modes = *ModeList();
	for (int i = 0; i < modes.Count; ++i) {
		delete modes.Items[i]; // slot 0 (1); a null entry passed over
		modes.Items[i] = nullptr;
	}
	// Modelling: the list is emptied so that a test can run this again;
	// the executable leaves the deleted modes counted in it, which no game
	// sees (it runs once at startup, on an empty list).
	modes.Count = 0;
	// Each maker on the stack (vtables 0x7EEEBC to 0x7EEE80).
	struct Section
	{
		char const * Name;
		InitializerBase * Maker;
	};
	Initializer<MPBattleClass> battle;
	Initializer<MPManBattleClass> manBattle;
	Initializer<MPSiegeClass> siege;
	Initializer<MPUnholyAllianceClass> unholy;
	Initializer<MPFreeForAllClass> freeForAll;
	Initializer<MPCooperativeClass> cooperative;
	Section const sections[6] = {
		{"Battle", &battle},           // 0x830C00
		{"ManBattle", &manBattle},     // 0x830BF4
		{"Siege", &siege},             // 0x830BEC
		{"Unholy", &unholy},           // 0x830BE4
		{"FreeForAll", &freeForAll},   // 0x830BD8
		{"Cooperative", &cooperative}, // 0x830BCC
	};
	for (Section const & entry : sections) {
		Wstring name(entry.Name); // 0x7B4630
		Load_Modes(name, entry.Maker);
	}
}
