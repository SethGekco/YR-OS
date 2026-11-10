// VERIFIES 0x5D8C90 (MPTeam::IsTeamIncluded)
// VERIFIES 0x5D8CB0 (MPTeam::SetPlayerTeam)
// VERIFIES 0x5C1090 (MPCombatTeam::IsTeamIncluded)
// VERIFIES 0x5C10B0 (MPCombatTeam::SetPlayerTeam)
// VERIFIES 0x5C9470 (MPObserverTeam::MPObserverTeam)
// VERIFIES 0x5C94C0 (MPObserverTeam::IsTeamIncluded)
// VERIFIES 0x5CAE70 (MPSiegeDefenderTeam::IsTeamIncluded)
// VERIFIES 0x5D7FD0 (MPGameModeClass::InitializerBase::~InitializerBase)
// VERIFIES 0x5D7FF0 (MPGameModeClass::Initializer<MPBattleClass>::~Initializer)
// VERIFIES 0x5D8010 (MPGameModeClass::Initializer<MPManBattleClass>::~Initializer)
// VERIFIES 0x5D8030 (MPGameModeClass::Initializer<MPSiegeClass>::~Initializer)
// VERIFIES 0x5D8050 (MPGameModeClass::Initializer<MPUnholyAllianceClass>::~Initializer)
// VERIFIES 0x5D8070 (MPGameModeClass::Initializer<MPFreeForAllClass>::~Initializer)
// VERIFIES 0x5D8090 (MPGameModeClass::Initializer<MPCooperativeClass>::~Initializer)
// VERIFIES 0x5D62C0 (MPGameModeClass::vt_entry_10)
// VERIFIES 0x5D6790 (MPGameModeClass::UnfixAlliances)
// VERIFIES 0x5C5D30 (MPFreeForAllClass::vt_entry_10)
// VERIFIES 0x5C5D40 (MPFreeForAllClass::vt_entry_14)
// VERIFIES 0x5C5D90 (MPFreeForAllClass::vt_entry_18)
// VERIFIES 0x5CB3F0 (MPUnholyAllianceClass::vt_entry_10)
// VERIFIES 0x5CB400 (MPUnholyAllianceClass::vt_entry_14)
// VERIFIES 0x5CB430 (MPUnholyAllianceClass::vt_entry_18)
// VERIFIES 0x5CA680 (MPSiegeClass::vt_entry_10)
// VERIFIES 0x5CA6D0 (MPSiegeClass::vt_entry_14)
// VERIFIES 0x5CA7F0 (MPSiegeClass::UnfixAlliances)
// VERIFIES 0x5CA9B0 (MPSiegeClass::CreateMPTeams)
// Expected values by hand: the team numbers each slot's disassembly writes
// (the player's index, 0xFFFFFFFF for an observer, 1 and 2 for the siege),
// the order of the siege's four complaints, bit 10 of the special flags.
#include "mpgamemode/mpgamemodeclass.h"
#include "mpgamemode/mpteam.h"
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

unsigned const Observer = 0xFFFFFFFFu;

bool WideEquals(WideChar const * text, char16_t const * expected)
{
	for (; *text == *expected; ++text, ++expected) {
		if (*text == 0) {
			return true;
		}
	}
	return false;
}

WideChar * WideCopy(char16_t const * text)
{
	std::size_t n = 0;
	while (text[n] != 0) {
		++n;
	}
	WideChar * copy = new WideChar[n + 1];
	for (std::size_t i = 0; i <= n; ++i) {
		copy[i] = text[i];
	}
	return copy;
}

// The seven texts the teams and the siege ask for, labels in the order the
// table's binary search needs.
void LoadTable()
{
	static char const * const names[7] = {
		"MP:AttackerTeam", "MP:DefenderTeam", "MP:IllegalTeam", "MP:NoAttackers",
		"MP:NoDefender", "MP:ObserverTeam", "MP:OnlyOneBeseiged",
	};
	static char16_t const * const texts[7] = {
		u"Attackers", u"Defender", u"Illegal team", u"No attackers",
		u"No defender", u"Observers", u"Only one defender",
	};
	CSFLabel * const labels = new CSFLabel[7];
	WideChar ** const values = new WideChar *[7];
	char ** const extras = new char *[7];
	for (int i = 0; i < 7; ++i) {
		std::memset(&labels[i], 0, sizeof(labels[i]));
		std::strcpy(labels[i].Name, names[i]);
		labels[i].NumValues = 1;
		labels[i].FirstValueIndex = i;
		values[i] = WideCopy(texts[i]);
		extras[i] = nullptr;
	}
	StringTable::Labels = labels;
	StringTable::Values = values;
	StringTable::ExtraValues = extras;
	StringTable::LabelCount = 7;
	StringTable::ValueCount = 7;
	StringTable::MaxLabelLen = 18;
	StringTable::IsLoaded = true;
}

// The lobby's player list with `count` players, each with a definite
// country 0 and the team number 77.
struct Lobby
{
	explicit Lobby(int count)
	{
		NodeNameType::Array.Clear();
		for (int i = 0; i < count; ++i) {
			Nodes[i].SetCountry(0);
			Nodes[i].SpectatorFlag = 77;
			NodeNameType::Array.AddItem(&Nodes[i]);
		}
	}
	~Lobby() { NodeNameType::Array.Clear(); }

	void Set(std::initializer_list<unsigned> teams)
	{
		int i = 0;
		for (unsigned team : teams) {
			Nodes[i++].SpectatorFlag = team;
		}
	}

	bool Are(std::initializer_list<unsigned> teams) const
	{
		int i = 0;
		for (unsigned team : teams) {
			if (Nodes[i++].SpectatorFlag != team) {
				return false;
			}
		}
		return true;
	}

	NodeNameType Nodes[8] = {};
};

// The slots that wait for other ranges, filled in so that a mode can be
// made; the converted slots stay the classes' own.
template <class Base>
struct Rest : Base
{
	int FirstValidMapIndex() override { return 0; }
	void PopulateTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void DrawTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void PopulateTeamDropdownForPlayer(void *, int) override {}
	int RandomHumanCountryIndex() override { return 0; }
	bool StartingPositionsToHouseBaseCells(char) override { return false; }
	bool StartingPositionsToHouseBaseCells2(bool) override { return false; }
	bool AllyTeams() override { return false; }
	CellStruct * AssignStartingPositionsToHouse(CellStruct * result, int, DynamicVectorClass<CellStruct> *,
		unsigned char *) override
	{
		return result;
	}
	bool SpawnBaseUnits(HouseClass *, unsigned) override { return false; }
	bool GenerateStartingUnits(HouseClass *, int &) override { return false; }
};

template <class Base>
struct WithTeams : Rest<Base>
{
	void CreateMPTeams(DynamicVectorClass<MPTeam *> *) override {}
};

using Battle = WithTeams<MPBattleClass>;
using FreeForAll = WithTeams<MPFreeForAllClass>;
using UnholyAlliance = WithTeams<MPUnholyAllianceClass>;
using Siege = Rest<MPSiegeClass>;  // slot 48 is the siege's own

// Teams whose slot 1 turns everyone down.
struct ClosedTeam : MPTeam
{
	using MPTeam::MPTeam;
	bool IsTeamIncluded(int) override { return false; }
};

struct ClosedCombatTeam : MPCombatTeam
{
	using MPCombatTeam::MPCombatTeam;
	bool IsTeamIncluded(int) override { return false; }
};

void Teams()
{
	WideWstring const title(u"Team");

	// Nobody in the lobby: nobody may join.
	{
		Lobby lobby(0);
		MPTeam team(title, 4);
		MPCombatTeam combat(title, 2);
		Check("team: an empty lobby", !team.IsTeamIncluded(0) && !team.SetPlayerTeam(0));
		Check("combat team: an empty lobby", !combat.IsTeamIncluded(0) && !combat.SetPlayerTeam(0));
	}

	{
		Lobby lobby(3);
		MPTeam team(title, 4);
		Check("team: the players of the list", team.IsTeamIncluded(0) && team.IsTeamIncluded(1) && team.IsTeamIncluded(2));
		Check("team: nobody else", !team.IsTeamIncluded(3) && !team.IsTeamIncluded(-1) && !team.IsTeamIncluded(100));
		Check("team: a player joins", team.SetPlayerTeam(1) && lobby.Are({77, 4, 77}));
		Check("team: nobody else joins", !team.SetPlayerTeam(3) && !team.SetPlayerTeam(-1) && lobby.Are({77, 4, 77}));

		// Slot 2 asks slot 1 through the vtable.
		ClosedTeam closed(title, 9);
		Check("team: a closed team takes nobody", !closed.SetPlayerTeam(0) && lobby.Are({77, 4, 77}));

		MPCombatTeam combat(title, 2);
		Check("combat team: the players of the list", combat.IsTeamIncluded(0) && combat.IsTeamIncluded(2)
			&& !combat.IsTeamIncluded(3) && !combat.IsTeamIncluded(-1));
		Check("combat team: a player joins", combat.SetPlayerTeam(2) && lobby.Are({77, 4, 2}));
		Check("combat team: nobody else joins", !combat.SetPlayerTeam(3) && lobby.Are({77, 4, 2}));
		ClosedCombatTeam closedCombat(title, 9);
		Check("combat team: a closed team takes nobody", !closedCombat.SetPlayerTeam(0) && lobby.Are({77, 4, 2}));

		// The observers: the fatal text while no table is loaded, index -1.
		MPObserverTeam observers;
		Check("observers: no table gives the fatal text", WideEquals(observers.Title.PeekBuffer(), StringTable::FatalText));
		Check("observers: index -1", observers.Index == -1);
		Check("observers: the players of the list", observers.IsTeamIncluded(0) && observers.IsTeamIncluded(2)
			&& !observers.IsTeamIncluded(3) && !observers.IsTeamIncluded(-1));
		Check("observers: a player becomes one", observers.SetPlayerTeam(0) && lobby.Are({Observer, 4, 2}));
	}

	LoadTable();
	{
		MPObserverTeam observers;
		Check("observers: MP:ObserverTeam", WideEquals(observers.Title.PeekBuffer(), u"Observers") && observers.Index == -1);
		Check("observers: a copy of the text", observers.Title.PeekBuffer() != StringTable::Values[5]);
	}

	// The siege has one defender.
	{
		Lobby lobby(0);
		MPSiegeDefenderTeam defender;
		Check("defender: an empty lobby has room", defender.IsTeamIncluded(0));
	}
	{
		Lobby lobby(3);
		MPSiegeDefenderTeam defender;
		lobby.Set({0, 2, 2});
		Check("defender: nobody defends yet", defender.IsTeamIncluded(0) && defender.IsTeamIncluded(1)
			&& defender.IsTeamIncluded(2));
		// The player himself is not looked up.
		Check("defender: the index is not checked against the list", defender.IsTeamIncluded(-1) && defender.IsTeamIncluded(9));
		Check("defender: the first to ask gets the place", defender.SetPlayerTeam(1) && lobby.Are({0, 1, 2}));
		Check("defender: the defender may stay", defender.IsTeamIncluded(1) && defender.SetPlayerTeam(1));
		Check("defender: nobody else", !defender.IsTeamIncluded(0) && !defender.IsTeamIncluded(2)
			&& !defender.IsTeamIncluded(-1) && !defender.IsTeamIncluded(9));
		Check("defender: a second one is turned down", !defender.SetPlayerTeam(0) && !defender.SetPlayerTeam(2)
			&& lobby.Are({0, 1, 2}));
		// Two defenders already: neither may ask again.
		lobby.Set({1, 1, 2});
		Check("defender: two already", !defender.IsTeamIncluded(0) && !defender.IsTeamIncluded(1));
	}
	StringTable::Unload();
}

// Slot 4 as the base, the free for all and (first) the siege run it.
template <class Mode>
void Numbering(char const * name)
{
	Mode mode;
	{
		Lobby lobby(0);
		Check(name, mode.vt_entry_10());
	}
	Lobby lobby(4);
	// Player 1 chose to observe; player 2 asked for a random country;
	// player 3's pair says random although the stored country is -3.
	lobby.Nodes[0].SetCountry(3);
	lobby.Nodes[1].SetCountry(-3);
	lobby.Nodes[2].SetCountry(NodeNameType::Random);
	lobby.Nodes[3].Country = -3;
	lobby.Nodes[3].InitialCountry = NodeNameType::Random;
	Check(name, mode.vt_entry_10());
	Check(name, lobby.Are({0, Observer, 2, 3}));
}

void BaseSlots()
{
	Numbering<Battle>("base slot 4: everyone his own team, observers -1");

	static ScenarioClass scenario;
	ScenarioClass * const before = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	Battle battle;
	scenario.SpecialFlags = 0xFFFFFFFFu;
	Check("base slot 31: bit 10 cleared", battle.UnfixAlliances() && scenario.SpecialFlags == 0xFFFFFBFFu);
	scenario.SpecialFlags = 0x400;
	Check("base slot 31: only bit 10", battle.UnfixAlliances() && scenario.SpecialFlags == 0);
	scenario.SpecialFlags = 0x123;
	Check("base slot 31: nothing to clear", battle.UnfixAlliances() && scenario.SpecialFlags == 0x123);

	// The siege's slot 31 is the base's.
	Siege siege;
	scenario.SpecialFlags = 0xFFFFFFFFu;
	Check("siege slot 31: bit 10 cleared", siege.UnfixAlliances() && scenario.SpecialFlags == 0xFFFFFBFFu);
	scenario.SpecialFlags = 0x123;
	Check("siege slot 31: nothing to clear", siege.UnfixAlliances() && scenario.SpecialFlags == 0x123);
	scenario.SpecialFlags = 0;
	ScenarioClass::Instance = before;
}

void FreeForAllSlots()
{
	Numbering<FreeForAll>("free for all slot 4: the base's");

	FreeForAll mode;
	WideWstring message(u"untouched");
	{
		Lobby lobby(0);
		Check("free for all slots 5 and 6: an empty lobby", mode.vt_entry_14(&message) && mode.vt_entry_18());
	}
	Lobby lobby(4);
	lobby.Set({5, Observer, 9, 0});
	Check("free for all slot 5: true", mode.vt_entry_14(&message));
	Check("free for all slot 5: everyone alone again, observers stay", lobby.Are({0, Observer, 2, 3}));
	Check("free for all slot 5: no complaint", message == u"untouched");
	Check("free for all slot 5: no message needed", mode.vt_entry_14(nullptr));

	lobby.Set({Observer, 0, 0, 1});
	Check("free for all slot 6: true", mode.vt_entry_18());
	Check("free for all slot 6: everyone alone again, observers stay", lobby.Are({Observer, 1, 2, 3}));
	// The countries are not read: an observer by country who has a team
	// number gets his index.
	lobby.Nodes[2].SetCountry(-3);
	lobby.Set({7, 7, 7, 7});
	Check("free for all slot 6: only the team number counts", mode.vt_entry_18() && lobby.Are({0, 1, 2, 3}));
}

void UnholySlots()
{
	bool const before = SessionClass::Instance.Config.Bases;
	UnholyAlliance mode;
	WideWstring message(u"untouched");
	Lobby lobby(3);
	lobby.Nodes[1].SetCountry(-3);

	SessionClass::Instance.Config.Bases = false;
	Check("unholy slot 5: not without bases", !mode.vt_entry_14(&message) && !SessionClass::Instance.Config.Bases);
	Check("unholy slot 4: bases on", mode.vt_entry_10() && SessionClass::Instance.Config.Bases);
	// The base's numbering is not run.
	Check("unholy slot 4: the team numbers stay", lobby.Are({77, 77, 77}));
	Check("unholy slot 5: legal with bases", mode.vt_entry_14(&message) && mode.vt_entry_14(nullptr));
	Check("unholy slot 4: bases stay on", mode.vt_entry_10() && SessionClass::Instance.Config.Bases);

	SessionClass::Instance.Config.Bases = false;
	Check("unholy slot 6: bases on", mode.vt_entry_18() && SessionClass::Instance.Config.Bases);
	Check("unholy slot 6: the team numbers stay", lobby.Are({77, 77, 77}));
	Check("unholy slot 6: bases stay on", mode.vt_entry_18() && SessionClass::Instance.Config.Bases);
	Check("unholy: no complaint", message == u"untouched");
	SessionClass::Instance.Config.Bases = before;
}

// What slot 5 answers and says for the team numbers given.
bool Complains(Siege & mode, Lobby & lobby, std::initializer_list<unsigned> teams, char16_t const * expected)
{
	lobby.Set(teams);
	WideWstring message(u"untouched");
	bool const legal = mode.vt_entry_14(&message);
	return !legal && WideEquals(message.PeekBuffer(), expected) && lobby.Are(teams);
}

void SiegeSlots()
{
	Siege mode;

	// Slot 4: the base's numbering, then defender and attacker.
	{
		Lobby lobby(0);
		Check("siege slot 4: an empty lobby", mode.vt_entry_10());
	}
	{
		Lobby lobby(1);
		Check("siege slot 4: one player defends", mode.vt_entry_10() && lobby.Are({1}));
	}
	{
		Lobby lobby(2);
		Check("siege slot 4: the second attacks", mode.vt_entry_10() && lobby.Are({1, 2}));
	}
	{
		// Quirk: the third and later players keep the base's numbers.
		Lobby lobby(5);
		Check("siege slot 4: five players", mode.vt_entry_10());
		Check("siege slot 4: only the second becomes an attacker", lobby.Are({1, 2, 2, 3, 4}));
	}
	{
		// Observers in the first two places are numbered over; a later one
		// stays an observer.
		Lobby lobby(4);
		lobby.Nodes[0].SetCountry(-3);
		lobby.Nodes[1].SetCountry(-3);
		lobby.Nodes[3].SetCountry(-3);
		Check("siege slot 4: observers", mode.vt_entry_10() && lobby.Are({1, 2, 2, Observer}));
	}

	// Slot 5.
	LoadTable();
	{
		Lobby lobby(3);
		WideWstring message(u"untouched");
		lobby.Set({1, 2, 2});
		Check("siege slot 5: one defender, two attackers", mode.vt_entry_14(&message) && message == u"untouched");
		lobby.Set({2, 2, 1});
		Check("siege slot 5: the defender may come last", mode.vt_entry_14(&message) && message == u"untouched");
		lobby.Set({0, 1, 2});
		Check("siege slot 5: team 0 does not count", mode.vt_entry_14(&message) && message == u"untouched"
			&& lobby.Are({0, 1, 2}));

		Check("siege slot 5: two defenders", Complains(mode, lobby, {1, 1, 2}, u"Only one defender"));
		Check("siege slot 5: another team", Complains(mode, lobby, {1, 2, 3}, u"Illegal team"));
		Check("siege slot 5: an observer is another team", Complains(mode, lobby, {1, 2, Observer}, u"Illegal team"));
		Check("siege slot 5: no defender", Complains(mode, lobby, {0, 2, 2}, u"No defender"));
		Check("siege slot 5: no attackers", Complains(mode, lobby, {1, 0, 0}, u"No attackers"));
		Check("siege slot 5: nobody plays", Complains(mode, lobby, {0, 0, 0}, u"No defender"));
		// The players are read in order: the first fault is the one said.
		Check("siege slot 5: the other team first", Complains(mode, lobby, {3, 1, 1}, u"Illegal team"));
		Check("siege slot 5: the other team before the second defender",
			Complains(mode, lobby, {1, 3, 1}, u"Illegal team"));
		Check("siege slot 5: the second defender first", Complains(mode, lobby, {1, 1, 3}, u"Only one defender"));
	}
	{
		Lobby lobby(0);
		WideWstring message(u"untouched");
		Check("siege slot 5: an empty lobby has no defender", !mode.vt_entry_14(&message)
			&& WideEquals(message.PeekBuffer(), u"No defender"));
	}

	// Slot 48: observers, defender, attackers, after what the list holds.
	{
		DynamicVectorClass<MPTeam *> teams;
		MPTeam first(WideWstring(u"first"), 6);
		teams.AddItem(&first);
		mode.CreateMPTeams(&teams);
		Check("siege teams: three appended", teams.Count == 4 && teams.Items[0] == &first);
		if (teams.Count == 4) {
			MPTeam * const observers = teams.Items[1];
			MPTeam * const defender = teams.Items[2];
			MPTeam * const attackers = teams.Items[3];
			Check("siege teams: the observers", dynamic_cast<MPObserverTeam *>(observers) != nullptr
				&& observers->Index == -1 && WideEquals(observers->Title.PeekBuffer(), u"Observers"));
			Check("siege teams: the defender", dynamic_cast<MPSiegeDefenderTeam *>(defender) != nullptr
				&& defender->Index == 1 && WideEquals(defender->Title.PeekBuffer(), u"Defender"));
			Check("siege teams: the attackers", dynamic_cast<MPSiegeAttackerTeam *>(attackers) != nullptr
				&& attackers->Index == 1 && WideEquals(attackers->Title.PeekBuffer(), u"Attackers"));
			Check("siege teams: nothing put in the mode's own list", mode.MPTeams.Count == 0);
			delete observers;
			delete defender;
			delete attackers;
		}
		teams.Clear();
	}
	StringTable::Unload();
}

int makersDestroyed = 0;

// A maker that can be made: slot 1 waits for the modes' constructors.
template <class Mode>
struct Maker : MPGameModeClass::Initializer<Mode>
{
	~Maker() override { ++makersDestroyed; }
	MPGameModeClass * Allocate(WideWstring *, WideWstring *, Wstring *, Wstring *, bool, int) override
	{
		return nullptr;
	}
};

// Deleting through the base runs the whole chain once.
template <class Mode>
bool DeletedOnce()
{
	makersDestroyed = 0;
	MPGameModeClass::InitializerBase * const maker = new Maker<Mode>;
	delete maker;
	return makersDestroyed == 1;
}

void Initializers()
{
	{
		MPGameModeClass::InitializerBase base;
		WideWstring name(u"name");
		Wstring file("file.ini");
		Check("initializer base: makes no mode", base.Allocate(&name, &name, &file, &file, true, 3) == nullptr);
		Check("initializer base: reads nothing", base.Allocate(nullptr, nullptr, nullptr, nullptr, false, 0) == nullptr
			&& name == u"name" && file == "file.ini");
	}
	MPGameModeClass::InitializerBase * const heap = new MPGameModeClass::InitializerBase;
	delete heap;

	Check("initializer: battle", DeletedOnce<MPBattleClass>());
	Check("initializer: land rush", DeletedOnce<MPManBattleClass>());
	Check("initializer: siege", DeletedOnce<MPSiegeClass>());
	Check("initializer: unholy alliance", DeletedOnce<MPUnholyAllianceClass>());
	Check("initializer: free for all", DeletedOnce<MPFreeForAllClass>());
	Check("initializer: cooperative", DeletedOnce<MPCooperativeClass>());
}

} // namespace

int main()
{
	Teams();
	BaseSlots();
	FreeForAllSlots();
	UnholySlots();
	SiegeSlots();
	Initializers();

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
