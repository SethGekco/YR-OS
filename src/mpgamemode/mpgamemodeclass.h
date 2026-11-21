#pragma once

#include "core/basicstructures.h"
#include "mpgamemode/mpteam.h"
#include "runtime/gamenew.h"
#include "runtime/vectorclass.h"
#include "runtime/wstring.h"

class CCINIClass;
class CoopCampaignClass;
class HouseClass;
class MultiMission;

// The base of the multiplayer game modes (YRpp MPGameModeClass.h; RTTI name
// MultiplayerGameMode, vtable 0x7EED60 with 52 slots). Slot names are
// YRpp's, most of them placeholders: the base answers are the constants
// below and the modes override a handful each. HWND parameters are void *.
//
// Slots still pure wait for members of other classes; each names its
// address and what it waits for. The constructor (0x5D5B60) reads the
// mode's INI file; the default constructor below stays for the tests'
// modes.
//
// A player's team number is NodeNameType::SpectatorFlag (+0x6B) of his
// entry in the lobby's list NodeNameType::Array (0xA8DA74): 0xFFFFFFFF for
// an observer, otherwise what the mode's slots 4 to 6 and the teams' slot 2
// put there.
class MPGameModeClass
{
public:
	// The makers of the modes (RTTI names MultiplayerGameMode::
	// InitializerBase, vtable 0x7EEE74, and MultiplayerGameMode::
	// Initializer<Mode>, six vtables 0x7EEE80 to 0x7EEEBC; YRpp shows only
	// a struct Initializer). Two slots each.
	class InitializerBase
	{
	public:
		// Slot 0 (+0x00): nothing to release.
		virtual ~InitializerBase();

		// Slot 1 (+0x04): the new mode; the base makes none (the vtable's
		// entry is the shared "return 0" at 0x4C9150).
		virtual MPGameModeClass * Allocate(WideWstring * name, WideWstring * tooltip,
			Wstring * iniFilename, Wstring * mapFilter, bool aiAllowed, int index)
		{
			(void)name; (void)tooltip; (void)iniFilename; (void)mapFilter; (void)aiAllowed; (void)index;
			return nullptr;
		}
	};

	// One per mode. Slot 1 (0x5D8170, 0x5D81B0, 0x5D81F0, 0x5D8230,
	// 0x5D8270, 0x5D82B0) is `new Mode(the six arguments)` (operator new
	// of 0x40 bytes, null without a block; the strings by address): the
	// body at the end of this header. The cooperative mode is still
	// abstract here (its constructor 0x5C1640 and most slots are not
	// converted), so its maker answers null, GameNew's out-of-memory
	// answer.
	template<class Mode>
	class Initializer : public InitializerBase
	{
	public:
		~Initializer() override;

		MPGameModeClass * Allocate(WideWstring * name, WideWstring * tooltip,
			Wstring * iniFilename, Wstring * mapFilter, bool aiAllowed, int index) override;
	};

	// Slot 0 (+0x00): deletes the teams and the INI.
	virtual ~MPGameModeClass();

	// (?) The list of the modes: a function-local static of the
	// executable (0xABFDA0; guard bit 1 of 0xABFD70), made empty with
	// growth step 10 on first use, its destructor (0x5D5B20) left to
	// atexit. Every accessor below makes it on first use. Named by
	// behavior.
	static DynamicVectorClass<MPGameModeClass *> * ModeList();
	// (?) The list's Count. Named by behavior.
	static int ModeCount();
	// (?) The first mode, null with none. Named by behavior.
	static MPGameModeClass * FirstMode();
	// The mode whose MPModeIndex (+0x28) is `modeIndex` (the executable
	// takes it in ECX), the first such; null with none. Deliberate guard:
	// a null entry (the original reads its +0x28) is passed over.
	static MPGameModeClass * Get(int modeIndex);

	// (?) Every mode of the list deleted (slot 0 with 1, null entries
	// passed over; the count read again each time). The list keeps its
	// entries (quirk kept: they point at freed modes). WinMain's shutdown
	// calls it. Named by behavior.
	static void DeleteModes();

	// (?) The lobby's list box of modes (`window`, an HWND in ECX) filled:
	// LB_RESETCONTENT (0x184), then each mode of the list (the count read
	// again each time) added (the owner-drawn list's add 0x4CD, its UIName)
	// unless it is left out: in an internet game (GameMode 4) a mode
	// without wolTourney when WOL::IsTournamentGame, and one without
	// wolClanTourney when WOL::IsTeamLockedGame; when NetShare::ObserverRow
	// is 0 and the first player row's node is an observer, a mode whose
	// slot 47 says false; in a game of GameMode 5 (read once) a mode whose
	// slot 16 says false. The mode numbered `modeIndex` (EDX) is selected
	// (LB_SETCURSEL 0x186) and each added mode is its item's data
	// (LB_SETITEMDATA 0x19A). Named by behavior.
	static void FillModeList(void * window, int modeIndex);

	// (?) The mode's INI, made on first use when the constructor's is gone:
	// a new CCINIClass that reads INIFilename (+0x2C) when that file exists
	// (CCINIClass::ReadCCFile, no digest check). RulesClass::Init reads the
	// mode's rules from it. Named by behavior.
	CCINIClass * GetINI();

	// (?) The starting units of every house in the game (ScenarioClass::
	// Prepare_Houses, with a game mode). The budget: with a UnitCount
	// (SessionClass Config) above 0, the average cost, rounded to nearest
	// (half up), of the vehicle types (BaseUnit ones left out) and then the
	// infantry types that may start in multiplayer, that a country of a
	// non-passive house may own (the OwnerFlags bit of its TypeIndex,
	// modulo 32) and whose TechLevel the game's (Unsorted::TechLevel)
	// reaches, times UnitCount; else 0. Then each house that is not of a
	// MultiplayPassive country and not an observer gets its base unit
	// (slot 50) and starting units bought with the budget (slot 51); what
	// is left of the budget (above 0) is given to it, and its four
	// FactoryProduced counters are cleared. False at the first house
	// either slot fails for (the houses after it get nothing); else a debug
	// line with a random number (the scenario's generator, 0 to 0xFFFF)
	// and true. Named by behavior.
	bool CreateUnits();

	// (?) Deletes every team (each through its deleting destructor; the
	// count is read again each time) and clears the list through its
	// vtable. Named by behavior.
	void DeleteMPTeams();
	// (?) The team whose Index (+0x08) is `index`, the first such; null
	// with none. With fewer than three teams the list is made afresh
	// first: the teams deleted, the list cleared, then slot 48
	// (CreateMPTeams, through the vtable) fills it. Null entries are
	// passed over. Named by behavior.
	MPTeam * FindMPTeam(int index);

	// Slot 1 (+0x04).
	// gamemd 0x5C0E30 MPGameModeClass::vt_entry_04()
	virtual bool vt_entry_04() { return false; }

	// Slot 2 (+0x08).
	// gamemd 0x5C0E40 MPGameModeClass::vt_entry_08()
	virtual bool vt_entry_08() { return false; }

	// Slot 3 (+0x0C).
	// gamemd 0x5C0E50 MPGameModeClass::vt_entry_0C(DWORD)
	virtual bool vt_entry_0C(unsigned unknown) { (void)unknown; return true; }

	// Slot 4 (+0x10): gives every player his own team number, his index in
	// the lobby's list, and 0xFFFFFFFF to those whose country is -3 (the
	// observers). True.
	virtual bool vt_entry_10();

	// Slot 5 (+0x14): whether the teams as the players chose them make a
	// legal game. `message` is the string the siege mode's override writes
	// its complaint to (the object it calls WideWstring's assignment
	// 0x7B6880 on; YRpp's DWORD); the base accepts everything and leaves
	// it alone.
	// gamemd 0x5D6310 MPGameModeClass::vt_entry_14(DWORD)
	virtual bool vt_entry_14(WideWstring * message) { (void)message; return true; }

	// Slot 6 (+0x18).
	// gamemd 0x5D6340 MPGameModeClass::vt_entry_18()
	virtual bool vt_entry_18() { return true; }

	// Slot 7 (+0x1C).
	// gamemd 0x5D67A0 MPGameModeClass::vt_entry_1C(DWORD)
	virtual bool vt_entry_1C(unsigned unknown) { (void)unknown; return true; }

	// Slot 8 (+0x20).
	// gamemd 0x5C0E60 MPGameModeClass::vt_entry_20()
	virtual void vt_entry_20() {}

	// Slot 9 (+0x24).
	// gamemd 0x5C0E70 MPGameModeClass::vt_entry_24()
	virtual void vt_entry_24() {}

	// Slot 10 (+0x28).
	// gamemd 0x5D5DB0 MPGameModeClass::vt_entry_28()
	virtual int vt_entry_28() { return -2; }

	// Slot 11 (+0x2C): 0 when the mode forces alliances, else -2.
	// gamemd 0x5D5DC0 MPGameModeClass::vt_entry_2C()
	virtual int vt_entry_2C() { return MustAlly ? 0 : -2; }

	// Slot 12 (+0x30): 3 when the mode allows alliances, else -2.
	// gamemd 0x5D5DD0 MPGameModeClass::vt_entry_30()
	virtual int vt_entry_30() { return AlliesAllowed ? 3 : -2; }

	// Slot 13 (+0x34): whether team choice `index` may be taken: 0 to 3
	// always, and nothing else (-2, "no team", is turned down by its own
	// test first when the mode forces alliances).
	virtual bool CanAllyWith(int index);

	// Slot 14 (+0x38).
	// gamemd 0x5C0E80 MPGameModeClass::vt_entry_38(DWORD)
	virtual void vt_entry_38(unsigned unknown) { (void)unknown; }

	// Slot 15 (+0x3C).
	// gamemd 0x5D6350 MPGameModeClass::IsAIAllowed()
	virtual bool IsAIAllowed() { return AIAllowed; }

	// Slot 16 (+0x40).
	// gamemd 0x5D6360 MPGameModeClass::vt_entry_40()
	virtual bool vt_entry_40() { return false; }

	// Slot 17 (+0x44): the index of the first of the session's maps
	// (SessionClass::MultiMission, its count read once) Is_Valid_Map
	// accepts (inlined in the original), -1 with none.
	virtual int FirstValidMapIndex();

	// (?) Whether `mission` may be played in this mode: the random map when
	// the mode allows computer players (slot 15, through the vtable); a map
	// without TournamentMap not in a WOL tournament game
	// (WOL::IsTournamentGame); otherwise when the map lists this mode's
	// MapFilter (MultiMission::Allows_Mode). Named by behavior.
	bool Is_Valid_Map(::MultiMission const * mission);

	// Slot 18 (+0x48): the combo box `window` (an HWND) emptied
	// (UI::ClearComboBox), then each of `teams` added as an item whose
	// value is the team itself (CB_ADDSTRING 0x143, its lParam the team;
	// CB_SETITEMDATA 0x151 the same), `team`'s item selected
	// (CB_SETCURSEL 0x14E). `this` is not read.
	virtual void PopulateTeamDropdown(void * window, DynamicVectorClass<MPTeam *> * teams, MPTeam * team);
	// Slot 19 (+0x4C): the same for a list box: LB_RESETCONTENT (0x184),
	// then each team added with the owner-drawn list's own message 0x4CD
	// (its lParam the team), `team`'s item selected (LB_SETCURSEL 0x186)
	// and the team set as each item's data (LB_SETITEMDATA 0x19A). The
	// count is read again on every round.
	virtual void DrawTeamDropdown(void * window, DynamicVectorClass<MPTeam *> * teams, MPTeam * team);
	// Slot 20 (+0x50): the combo box emptied and the mode's teams made
	// afresh (every team deleted, the list cleared through its vtable, slot
	// 48 CreateMPTeams through the vtable); then, for player `index` of the
	// lobby's list (nothing for another index), each team added by its
	// title (CB_ADDSTRING) with the team as its data (CB_SETITEMDATA), the
	// one whose Index is the player's team number (SpectatorFlag) selected.
	virtual void PopulateTeamDropdownForPlayer(void * window, int index);

	// Slots 21 and 22 (+0x54, +0x58): false. The list arrives by value (the
	// seven and nine stack words YRpp shows are one int, the six words of a
	// DynamicVectorClass<int> and, for slot 22, two more ints); all the
	// original's body does is destroy that copy.
	virtual bool vt_entry_54(int unknown, DynamicVectorClass<int> list);
	virtual bool vt_entry_58(int unknown, DynamicVectorClass<int> list, int unknown8, int unknown9);

	// Slot 23 (+0x5C).
	// gamemd 0x5C0ED0 MPGameModeClass::vt_entry_5C(DWORD, DWORD, DWORD)
	virtual bool vt_entry_5C(unsigned unknown1, unsigned unknown2, unsigned unknown3)
	{
		(void)unknown1; (void)unknown2; (void)unknown3;
		return true;
	}

	// Slot 24 (+0x60).
	// gamemd 0x5D6320 MPGameModeClass::vt_entry_60()
	virtual bool vt_entry_60() { return true; }

	// Slot 25 (+0x64).
	// gamemd 0x5D6330 MPGameModeClass::vt_entry_64()
	virtual bool vt_entry_64() { return true; }

	// Slot 26 (+0x68).
	// gamemd 0x5C0EE0 MPGameModeClass::vt_entry_68()
	virtual bool vt_entry_68() { return true; }

	// Slot 27 (+0x6C): a random country 0 to 9 from the scenario's
	// generator (SessionClass::Random_Side).
	virtual int RandomHumanCountryIndex();

	// Slot 28 (+0x70): the same pick as a human's, through the vtable.
	// gamemd 0x5D6440 MPGameModeClass::RandomAICountryIndex()
	virtual int RandomAICountryIndex() { return RandomHumanCountryIndex(); }

	// Slot 29 (+0x74).
	// gamemd 0x5C0EF0 MPGameModeClass::vt_entry_74(DWORD, DWORD)
	virtual void vt_entry_74(unsigned unknown1, unsigned unknown2) { (void)unknown1; (void)unknown2; }

	// Slot 30 (+0x78): given the lobby's dialog (its HWND in the
	// executable; YRpp declares a DWORD). Nothing here.
	// gamemd 0x5C0F00 MPGameModeClass::vt_entry_78(DWORD)
	virtual void vt_entry_78(void * dialog) { (void)dialog; }

	// Slot 31 (+0x7C): clears bit 10 (0x400) of the scenario's special
	// flags. True.
	virtual bool UnfixAlliances();

	// Slot 32 (+0x80): each house that takes part (its country not
	// MultiplayPassive) and was given a start point (HouseClass::StartPoint
	// not -2) gets that start cell as its base spawn cell, and the
	// scenario's HouseIndices records it at that start point. The argument
	// is only handed on to the start-cell builder, which does not read it.
	// True.
	virtual bool StartingPositionsToHouseBaseCells(char unused);
	// Slot 33 (+0x84): the start points the scenario's HouseIndices hold
	// (not -1) are taken; then each house that takes part gets the start
	// cell recorded for it (the last start point whose HouseIndices entry
	// is the house's index), or else, logged, the one
	// AssignStartingPositionsToHouse picks, as its base spawn cell. The
	// argument is not read. True.
	virtual bool StartingPositionsToHouseBaseCells2(bool arg);
	// Slot 34 (+0x88): every two houses on the same team (HouseClass::Team,
	// not -1 or -2), neither of whose countries is MultiplayPassive, become
	// allies of each other, silently. True.
	virtual bool AllyTeams();

	// Slot 35 (+0x8C).
	// gamemd 0x5D7570 MPGameModeClass::vt_entry_8C()
	virtual bool vt_entry_8C() { return true; }

	// Slot 36 (+0x90).
	// gamemd 0x5C0F10 MPGameModeClass::vt_entry_90()
	virtual void vt_entry_90() {}

	// Slot 37 (+0x94).
	// gamemd 0x5C0F20 MPGameModeClass::vt_entry_94()
	virtual void vt_entry_94() {}

	// Slot 38 (+0x98).
	// gamemd 0x5C0F30 MPGameModeClass::vt_entry_98()
	virtual int vt_entry_98() { return -1; }

	// Slot 39 (+0x9C).
	// gamemd 0x5C0F40 MPGameModeClass::vt_entry_9C()
	virtual void vt_entry_9C() {}

	// Slot 40 (+0xA0).
	// gamemd 0x5C0F50 MPGameModeClass::vt_entry_A0(DWORD)
	virtual void vt_entry_A0(unsigned unknown) { (void)unknown; }

	// Slot 41 (+0xA4).
	// gamemd 0x5C0F60 MPGameModeClass::vt_entry_A4(DWORD)
	virtual void vt_entry_A4(unsigned unknown) { (void)unknown; }

	// Slot 42 (+0xA8).
	// gamemd 0x5C0F70 MPGameModeClass::vt_entry_A8()
	virtual bool vt_entry_A8() { return false; }

	// Slot 43 (+0xAC).
	// gamemd 0x5C0F80 MPGameModeClass::vt_entry_AC()
	virtual void vt_entry_AC() {}

	// Slot 44 (+0xB0).
	// gamemd 0x5C0F90 MPGameModeClass::vt_entry_B0()
	virtual void vt_entry_B0() {}

	// Slot 45 (+0xB4): false, and `result` is left alone. As slots 21 and
	// 22: the seven stack words are a by-value DynamicVectorClass<int> and
	// one pointer (the cooperative mode's override writes an int through
	// it).
	virtual bool vt_entry_B4(DynamicVectorClass<int> list, int * result);

	// Slot 46 (+0xB8).
	// gamemd 0x5C0FC0 MPGameModeClass::vt_entry_B8()
	virtual int vt_entry_B8() { return 0; }

	// Slot 47 (+0xBC).
	// gamemd 0x5C0FD0 MPGameModeClass::vt_entry_BC()
	virtual bool vt_entry_BC() { return true; }

	// Slot 48 (+0xC0): the mode's teams appended to `teams`: the observers,
	// then one combat team per possible player, numbered 1 to
	// SessionClass::MPlayerMax. MPSiegeClass has its own (0x5CA9B0).
	virtual void CreateMPTeams(DynamicVectorClass<MPTeam *> * teams);
	// Slot 49 (+0xC4): the starting cell of house `houseIndex` (an index
	// into HouseClass::Array) among `cells`; `taken` has one flag per cell.
	// ScenarioClass::HouseIndices records which house got which cell.
	//  - No cell given out yet: a random one (the scenario's generator).
	//    For an observer (a human house whose UIName is the name of a node
	//    with SpectatorFlag -1) ObserverHoldsCell is set as well.
	//  - Otherwise, when an observer holds a cell that was not handed on
	//    yet (ObserverHoldsCell without ObserverCellHandedOn), this house
	//    takes the first given cell over: the entry of HouseIndices is
	//    overwritten and the flags are left as they are.
	//  - An observer coming later gets the first given cell too, without
	//    being recorded; both statics are set.
	//  - Any other house gets the free cell whose distances to the taken
	//    cells add up to the most (each distance the game's square root,
	//    truncated to a short), the first such on a tie, and is recorded.
	// With every cell taken the original reads and writes entry -1 of the
	// three arrays; here `result` is then left alone. YRpp's name; `this`
	// is not read.
	virtual CellStruct * AssignStartingPositionsToHouse(CellStruct * result, int houseIndex,
		DynamicVectorClass<CellStruct> * cells, unsigned char * taken);

	// (?) Set when an observer was given the first cell of a round; and
	// set when that cell went on to a player, or when an observer was
	// shown a taken cell. Named by behavior.
	static bool ObserverHoldsCell;    // 0xABFDD4
	static bool ObserverCellHandedOn; // 0xABFDD5

	// Slot 50 (+0xC8): with the session's Bases option on (0xA8B258), the
	// first of RulesClass::BaseUnit the house's country may own (its
	// construction vehicle) made for `house` and unlimboed at the centre of
	// its base cell (GetBaseCenterCoords, facing 0), else placed near that
	// cell (ScenarioClass::PlaceNear, distance 1); a unit that fits nowhere
	// is deleted. True without bases or once the unit is down; false when
	// no type is owned, nothing could be made or it fit nowhere. `unused`
	// is not read, nor is `this`. Siege and Unholy Alliance have their own
	// (0x5CAAC0, 0x5CB440; converted below).
	virtual bool SpawnBaseUnits(HouseClass * house, unsigned unused);
	// Slot 51 (+0xCC): the starting units of `house` bought with
	// `amountToSpend`. The candidates are the unit types (other than the
	// rules' BaseUnit) and then the infantry types that may start in
	// multiplayer, that the house's country may own (OwnerFlags, the bit
	// of HouseTypeClass::TypeIndex) and whose TechLevel the house's
	// reaches. None: false. Otherwise, while money is left (above 0) and
	// fewer than 20 placements failed: above a third of the starting
	// amount a random unit type (when there are any), else a random
	// infantry type (the scenario's generator, RandomRanged(0, count -
	// 1)), is made for the house (slot 35) and placed near the house's
	// base centre (ScenarioClass::PlaceNear, distance 4). Placed, its
	// cost (slot 43) is spent, it turns elite with the scenario's
	// InitialVeteran flag and gets Guard (a human's house) or Area_Guard
	// at once (slot 124); not placed, it is deleted and counts as a
	// failure. True. `this` is not read.
	virtual bool GenerateStartingUnits(HouseClass * house, int & amountToSpend);

	bool unknown_4 = false;                // +0x04
	DynamicVectorClass<MPTeam *> MPTeams;  // +0x08  owned: the destructor deletes them
	WideWstring UIName;                    // +0x20
	WideWstring CSFTooltip;                // +0x24
	int MPModeIndex = 0;                   // +0x28
	Wstring INIFilename;                   // +0x2C
	Wstring MapFilter;                     // +0x30
	bool AIAllowed = false;                // +0x34
	CCINIClass * INI = nullptr;            // +0x38  owned
	bool AlliesAllowed = false;            // +0x3C
	bool wolTourney = false;               // +0x3D
	bool wolClanTourney = false;           // +0x3E
	bool MustAlly = false;                 // +0x3F

protected:
	// A mode named `name` with the tooltip `tooltip`, number `index`, its
	// INI file `iniFilename` and the maps' filter `mapFilter`: no teams
	// (growth 10), allies allowed, both WOL tournaments allowed, no
	// forced alliance; the INI (a new CCINIClass) reads the file when it
	// exists, and its [MultiplayerDialogSettings], when there is one,
	// may change WonlineTournamentAllowed, WonlineClanTournamentAllowed,
	// AlliesAllowed and MustAlly (MustAlly only with allies allowed). The
	// executable takes the strings by address.
	MPGameModeClass(WideWstring const & name, WideWstring const & tooltip, Wstring const & iniFilename,
		Wstring const & mapFilter, bool aiAllowed, int index);

	// The tests' modes: default members, no INI.
	MPGameModeClass() = default;
};

// Battle (RTTI name MultiplayerBattle, vtable 0x7EE184).
class MPBattleClass : public MPGameModeClass
{
public:
	// The base's constructor, then this class's vtable (the strings by
	// address); the default one for the tests.
	MPBattleClass(WideWstring const & name, WideWstring const & tooltip, Wstring const & iniFilename,
		Wstring const & mapFilter, bool aiAllowed, int index);
	MPBattleClass() = default;

	~MPBattleClass() override;

	// Slot 16 (+0x40).
	// gamemd 0x5C0E20 MPBattleClass::vt_entry_40()
	bool vt_entry_40() override { return true; }
};

// Land rush (RTTI name MultiplayerManBattle, vtable 0x7EE50C): the base's
// slots throughout.
class MPManBattleClass : public MPGameModeClass
{
public:
	// The base's constructor, then this class's vtable (the strings by
	// address); the default one for the tests.
	MPManBattleClass(WideWstring const & name, WideWstring const & tooltip, Wstring const & iniFilename,
		Wstring const & mapFilter, bool aiAllowed, int index);
	MPManBattleClass() = default;

	~MPManBattleClass() override;
};

// Free for all (RTTI name FreeForAll, vtable 0x7EE424).
class MPFreeForAllClass : public MPGameModeClass
{
public:
	// The base's constructor, then this class's vtable (the strings by
	// address); the default one for the tests.
	MPFreeForAllClass(WideWstring const & name, WideWstring const & tooltip, Wstring const & iniFilename,
		Wstring const & mapFilter, bool aiAllowed, int index);
	MPFreeForAllClass() = default;

	~MPFreeForAllClass() override;

	// Slot 4 (+0x10): the base's, as a function of its own (a jump to
	// 0x5D62C0).
	// gamemd 0x5C5D30 MPFreeForAllClass::vt_entry_10()
	bool vt_entry_10() override { return MPGameModeClass::vt_entry_10(); }

	// Slots 5 and 6 (+0x14, +0x18): after the base's answer (false is
	// passed on), every player who is not an observer is alone in his team
	// again: his team number is his index. True.
	bool vt_entry_14(WideWstring * message) override;
	bool vt_entry_18() override;

	// Slot 20 (+0x50): the combo box `window` (an HWND) emptied
	// (UI::ClearComboBox), then given two teams only: the one numbered
	// `index` (the player's index is his team number in this mode) and the
	// observers' (-1), each found by FindMPTeam (the teams made afresh when
	// fewer than three) and added by MPTeam::AddToList when there is one;
	// the first item selected (CB_SETCURSEL 0x14E with 0).
	void PopulateTeamDropdownForPlayer(void * window, int index) override;

	// Slot 16 (+0x40).
	// gamemd 0x5C5E30 MPFreeForAllClass::vt_entry_40()
	bool vt_entry_40() override { return true; }
};

// Megawealth (RTTI name Megawealth, vtable 0x7EE5F4).
class MPMegawealthClass : public MPGameModeClass
{
public:
	// The base's constructor, then this class's vtable (the strings by
	// address); the default one for the tests.
	MPMegawealthClass(WideWstring const & name, WideWstring const & tooltip, Wstring const & iniFilename,
		Wstring const & mapFilter, bool aiAllowed, int index);
	MPMegawealthClass() = default;

	~MPMegawealthClass() override;

	// Slot 35 (+0x8C): the whole map is mapped for the player
	// (MapClass::ClearShroud with no house, on the global map). True.
	bool vt_entry_8C() override;
};

// Unholy alliance (RTTI name UnholyAlliance, vtable 0x7EE814): the mode is
// played with bases.
class MPUnholyAllianceClass : public MPGameModeClass
{
public:
	// The base's constructor, then this class's vtable (the strings by
	// address); the default one for the tests.
	MPUnholyAllianceClass(WideWstring const & name, WideWstring const & tooltip, Wstring const & iniFilename,
		Wstring const & mapFilter, bool aiAllowed, int index);
	MPUnholyAllianceClass() = default;

	~MPUnholyAllianceClass() override;

	// Slot 50 (+0xC8): every entry of RulesClass::BaseUnit made for
	// `house`, the last first: the first entry (only) is unlimboed first at
	// the centre of the cell three cells right and down of the house's
	// base cell (facing 0); each other, and the first when that fails, is
	// placed near the base cell (ScenarioClass::PlaceNear, distance 3). A
	// null entry, a unit that could not be made and one deleted for
	// fitting nowhere each count as a failure; the others are still made.
	// True without a failure. The bases option is not read; `unused` and
	// `this` are not either.
	bool SpawnBaseUnits(HouseClass * house, unsigned unused) override;

	// Slots 4 and 6 (+0x10, +0x18): turn the session's Bases option
	// (0xA8B258) on, nothing else: the base's slot 4 is not called, so the
	// players' team numbers stay as they are. The original returns with
	// AL = 1, the byte it stored.
	bool vt_entry_10() override;
	bool vt_entry_18() override;

	// Slot 5 (+0x14): legal only with bases on (and when the base agrees).
	bool vt_entry_14(WideWstring * message) override;
};

// Siege (RTTI name MultiplayerSiege, vtable 0x7EE6FC): one defender (team
// number 1) against the attackers (team number 2); team number 0 is the
// observers' as the mode reads it (in each player's SpectatorFlag).
class MPSiegeClass : public MPGameModeClass
{
public:
	// The base's constructor, then this class's vtable (the strings by
	// address); the default one for the tests.
	MPSiegeClass(WideWstring const & name, WideWstring const & tooltip, Wstring const & iniFilename,
		Wstring const & mapFilter, bool aiAllowed, int index);
	MPSiegeClass() = default;

	~MPSiegeClass() override;

	// Slot 50 (+0xC8): the defender (the player node whose HouseIndex is
	// the house's, with team number 1) starts with a construction yard: the
	// first of RulesClass::BuildConst the house may build
	// (FirstBuildableFromArray) made for it and unlimboed at the centre of
	// its base cell (facing 0), else placed near that cell (PlaceNear,
	// distance 1), else deleted; true once it is down, false otherwise.
	// Any other player gets the base's (MPGameModeClass::SpawnBaseUnits,
	// called directly) and its answer; a house without a node gets it as
	// well, but the answer is false whatever it did (quirk kept).
	bool SpawnBaseUnits(HouseClass * house, unsigned unused) override;

	// Slot 4 (+0x10): after the base's numbering, the first player is the
	// defender and the second an attacker. The loop meant for "everyone
	// else attacks" writes the second player's entry every time, so the
	// third and later players keep the numbers the base gave them (their
	// indices, 2 and up).
	bool vt_entry_10() override;

	// Slot 5 (+0x14): the base's answer first; then exactly one defender
	// and at least one attacker are required, and nobody may be in another
	// team but 0. Each failure puts its string table text in `*message`
	// (MP:OnlyOneBeseiged, MP:IllegalTeam, MP:NoDefender, MP:NoAttackers)
	// and answers false.
	bool vt_entry_14(WideWstring * message) override;

	// Slot 6 (+0x18): the base's answer, coded as its own function (a jump
	// to 0x5D6340).
	// gamemd 0x5CA7D0 MPSiegeClass::vt_entry_18()
	bool vt_entry_18() override { return MPGameModeClass::vt_entry_18(); }

	// Slot 15 (+0x3C): no computer players, whatever the INI says.
	// gamemd 0x5CA7E0 MPSiegeClass::IsAIAllowed()
	bool IsAIAllowed() override { return false; }

	// Slot 31 (+0x7C): the base's, as a function of its own (a jump to
	// 0x5D6790).
	// gamemd 0x5CA7F0 MPSiegeClass::UnfixAlliances() (?)
	bool UnfixAlliances() override { return MPGameModeClass::UnfixAlliances(); }

	// Slot 33 (+0x84): the start points (ScenarioClass::StartingCells) go
	// to the defender first: the house of the first player node with team
	// number 1 takes point 0 (marked taken); every other house that takes
	// part (its country not MultiplayPassive) takes the cell slot 49
	// (AssignStartingPositionsToHouse, through the vtable) picks for it,
	// in house order. False, nothing set, without such a node, with its
	// HouseIndex outside the houses, or with a passive defender; true
	// otherwise. The argument is not read.
	bool StartingPositionsToHouseBaseCells2(bool arg) override;

	// Slot 48 (+0xC0): the mode's three teams appended to `teams`, in the
	// order observers, defender, attackers. A team the list cannot take
	// (full and unable to grow) is neither listed nor freed.
	void CreateMPTeams(DynamicVectorClass<MPTeam *> * teams) override;
};

// (?) Cooperative campaign (RTTI name MPCooperative, vtable 0x7EE27C; YRpp
// has no class for it, the name follows its siblings). The mode overrides
// most slots; only the constant ones are converted, and its constructor and
// destructor (0x5C1640, behind the vtable's 0x5C4F10) are not.
class MPCooperativeClass : public MPGameModeClass
{
public:
	// Slot 1 (+0x04).
	// gamemd 0x5C4EE0 MPCooperativeClass::vt_entry_04()
	bool vt_entry_04() override { return true; }

	// Slot 2 (+0x08).
	// gamemd 0x5C4EF0 MPCooperativeClass::vt_entry_08()
	bool vt_entry_08() override { return true; }

	// Slot 9 (+0x24): raises the flag at +0x340.
	// gamemd 0x5C1CB0 MPCooperativeClass::vt_entry_24()
	void vt_entry_24() override { Unknown_340 = true; }

	// Slot 15 (+0x3C).
	// gamemd 0x5C3700 MPCooperativeClass::IsAIAllowed()
	bool IsAIAllowed() override { return false; }

	// Slot 35 (+0x8C): the base's answer (a jump to 0x5D7570).
	// gamemd 0x5C36F0 MPCooperativeClass::vt_entry_8C()
	bool vt_entry_8C() override { return MPGameModeClass::vt_entry_8C(); }

	// Slot 38 (+0x98).
	// gamemd 0x5C42C0 MPCooperativeClass::vt_entry_98()
	int vt_entry_98() override { return 2; }

	// Slot 47 (+0xBC).
	// gamemd 0x5C4F00 MPCooperativeClass::vt_entry_BC()
	bool vt_entry_BC() override { return false; }

	// Slot 5 (+0x14): with exactly two players in the lobby and a
	// campaign, the campaign gets their names (CoopCampaignClass::
	// SetPlayerNames, the nodes' names); then the base's answer (true).
	bool vt_entry_14(WideWstring * message) override;

	// Slot 20 (+0x50): the base's body (0x5D6540), called directly.
	void PopulateTeamDropdownForPlayer(void * window, int index) override;

	// Slot 30 (+0x78): the dialog's difficulty bar (0x732) set
	// (TBM_SETPOS, 0x405, redrawn) to GameOptionsClass::CampDifficulty
	// through PostMessage.
	void vt_entry_78(void * dialog) override;

	// Slot 45 (+0xB4): `result` 0; whether there is a campaign. The list
	// is not read (destroyed on the way out, as every by-value list).
	bool vt_entry_B4(DynamicVectorClass<int> list, int * result) override;

	// Slot 46 (+0xB8): with a campaign at its last map (the map index
	// equal to the map count, both asked of the campaign), the bit of its
	// campaign index (1 << index); 0 otherwise.
	int vt_entry_B8() override;

	// (?) A fresh campaign: the one there deleted, a new one made, set to
	// campaign 0 (SetCampaign) and, with exactly two players
	// (NodeNameType::Array), given their names (SetPlayerNames). Answers
	// whether there is a campaign. Called by slot 10 (0x5C1FA0). Named by
	// behavior.
	bool MakeCampaign();

	// (?) The campaign (COOPCAMPMD.INI's list, CoopCampaignINIClass) whose
	// first map has, among its three names, one the session's chosen map's
	// file name starts with (case folded, the length of the campaign's
	// name): the last such campaign, -1 for none. With the first map of
	// the list chosen (Config.ScenarioIndex 0) nothing is compared. The list
	// is not loaded here. Called by slot 8 (0x5C1A10). Named by behavior.
	static int CampaignOfChosenMap();

	// The mode's other overrides, not converted (slots 6 to 8, 10, 14, 22
	// to 26, 28, 29, 36, 37, 39 to 44: 0x5C1DC0, 0x5C17B0, 0x5C1A10,
	// 0x5C1FA0, 0x5C2640, 0x5C2040, 0x5C2100, 0x5C2680, 0x5C2710, 0x5C30C0,
	// 0x5C35F0, 0x5C2A60, 0x5C3F80, 0x5C4110, 0x5C3F30, 0x5C3710, 0x5C44E0,
	// 0x5C42D0, 0x5C46E0, 0x5C4CA0). Pure again here so that the base's
	// answers do not stand in for them.
	bool vt_entry_18() override = 0;
	bool vt_entry_1C(unsigned unknown) override = 0;
	void vt_entry_20() override = 0;
	int vt_entry_28() override = 0;
	void vt_entry_38(unsigned unknown) override = 0;
	bool vt_entry_58(int unknown, DynamicVectorClass<int> list, int unknown8, int unknown9) override = 0;
	bool vt_entry_5C(unsigned unknown1, unsigned unknown2, unsigned unknown3) override = 0;
	bool vt_entry_60() override = 0;
	bool vt_entry_64() override = 0;
	bool vt_entry_68() override = 0;
	int RandomAICountryIndex() override = 0;
	void vt_entry_74(unsigned unknown1, unsigned unknown2) override = 0;
	void vt_entry_90() override = 0;
	void vt_entry_94() override = 0;
	void vt_entry_9C() override = 0;
	void vt_entry_A0(unsigned unknown) override = 0;
	void vt_entry_A4(unsigned unknown) override = 0;
	bool vt_entry_A8() override = 0;
	void vt_entry_AC() override = 0;
	void vt_entry_B0() override = 0;
	// (?) The campaign being played (made and deleted by the mode; the
	// destructor 0x5C1640 deletes it). Named by behavior.
	CoopCampaignClass * Campaign = nullptr; // +0x40
	bool Unknown_340 = false;  // +0x340  (?) raised by slot 9 and by slot 22 (0x5C2040) when the list changed
};

// The seven deleting destructors (the ledger's "Deallocate" names) restore
// the base's vtable and free the object when asked: nothing of their own.
// gamemd 0x5D7FF0 MPGameModeClass::Initializer<MPBattleClass>::~Initializer() (?)
// gamemd 0x5D8010 MPGameModeClass::Initializer<MPManBattleClass>::~Initializer() (?)
// gamemd 0x5D8030 MPGameModeClass::Initializer<MPSiegeClass>::~Initializer() (?)
// gamemd 0x5D8050 MPGameModeClass::Initializer<MPUnholyAllianceClass>::~Initializer() (?)
// gamemd 0x5D8070 MPGameModeClass::Initializer<MPFreeForAllClass>::~Initializer() (?)
// gamemd 0x5D8090 MPGameModeClass::Initializer<MPCooperativeClass>::~Initializer() (?)
template<class Mode>
MPGameModeClass::Initializer<Mode>::~Initializer()
{
}

// gamemd 0x5D8170 MPGameModeClass::Initializer<MPBattleClass>::Allocate(WideWstring *, WideWstring *, Wstring *, Wstring *, bool, int) (?)
// gamemd 0x5D81B0 MPGameModeClass::Initializer<MPManBattleClass>::Allocate(WideWstring *, WideWstring *, Wstring *, Wstring *, bool, int) (?)
// gamemd 0x5D81F0 MPGameModeClass::Initializer<MPSiegeClass>::Allocate(WideWstring *, WideWstring *, Wstring *, Wstring *, bool, int) (?)
// gamemd 0x5D8230 MPGameModeClass::Initializer<MPUnholyAllianceClass>::Allocate(WideWstring *, WideWstring *, Wstring *, Wstring *, bool, int) (?)
// gamemd 0x5D8270 MPGameModeClass::Initializer<MPFreeForAllClass>::Allocate(WideWstring *, WideWstring *, Wstring *, Wstring *, bool, int) (?)
// gamemd 0x5D82B0 MPGameModeClass::Initializer<MPCooperativeClass>::Allocate(WideWstring *, WideWstring *, Wstring *, Wstring *, bool, int) (?)
template<class Mode>
MPGameModeClass * MPGameModeClass::Initializer<Mode>::Allocate(WideWstring * name, WideWstring * tooltip,
	Wstring * iniFilename, Wstring * mapFilter, bool aiAllowed, int index)
{
	return GameNew<Mode>(*name, *tooltip, *iniFilename, *mapFilter, aiAllowed, index); // 0x7C8E17 (0x40)
}
