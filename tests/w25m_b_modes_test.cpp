// The multiplayer modes' functions no caller reaches (wave 25b, middle
// range): the modes' plain destructors (their vtable, then the base's
// 0x5D5D20: run here by modes on the stack), the siege teams' plain
// destructors (the vtable, then MPTeam's 0x5D8C80), the makers' base
// constructor and plain destructor, the combat team's constructor, a
// team's player count, a house's team number, the co-operative mode's
// picked colours and the MPLayer command procedure. Expected values by
// hand from the disassembly.
// VERIFIES 0x5C0E10
// VERIFIES 0x5C5D20
// VERIFIES 0x5C6190
// VERIFIES 0x5C9420
// VERIFIES 0x5CA670
// VERIFIES 0x5CB3E0
// VERIFIES 0x5CAE60
// VERIFIES 0x5CAF00
// VERIFIES 0x5D7580
// VERIFIES 0x5D7CD0
// VERIFIES 0x5C1010
// VERIFIES 0x5D8CE0
// VERIFIES 0x5D7550
// VERIFIES 0x5C26D0
// VERIFIES 0x5C6080
#include "w23d_stage.h"

#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "lobby/modemdialogs.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "mpgamemode/mpteam.h"
#include "session/nodenametype.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

int teamsDestroyed = 0;

template <class Base>
struct TeamOf : Base
{
	using Base::Base;
	~TeamOf() override { ++teamsDestroyed; }
};

int inisDestroyed = 0;

struct CountedINI : CCINIClass
{
	~CountedINI() override { ++inisDestroyed; }
};

// A mode on the stack, given two teams, a null and an INI: its plain
// destructor (the one these addresses are) deletes them.
template <class Mode>
void Destroys(char const * what)
{
	teamsDestroyed = 0;
	inisDestroyed = 0;
	{
		Mode mode;
		mode.MPTeams.AddItem(new TeamOf<MPCombatTeam>(WideWstring(u"one"), 0));
		mode.MPTeams.AddItem(nullptr);
		mode.MPTeams.AddItem(new TeamOf<MPObserverTeam>(WideWstring(u"three"), 2));
		mode.INI = new CountedINI;
		mode.UIName = u"name";
		mode.MapFilter = "standard";
	}
	Check(what, teamsDestroyed == 2 && inisDestroyed == 1);
}

void Destructors()
{
	Destroys<MPBattleClass>("battle: teams and INI deleted");
	Destroys<MPFreeForAllClass>("free for all: teams and INI deleted");
	Destroys<MPManBattleClass>("man battle: teams and INI deleted");
	Destroys<MPMegawealthClass>("megawealth: teams and INI deleted");
	Destroys<MPSiegeClass>("siege: teams and INI deleted");
	Destroys<MPUnholyAllianceClass>("unholy alliance: teams and INI deleted");

	// The siege teams on the stack (no string table: the fatal text).
	teamsDestroyed = 0;
	{
		TeamOf<MPSiegeDefenderTeam> defender;
		TeamOf<MPSiegeAttackerTeam> attacker;
		Check("siege teams: index 1", defender.Index == 1 && attacker.Index == 1);
	}
	Check("siege teams: both destroyed", teamsDestroyed == 2);

	// The makers' base: made and destroyed; it makes no mode.
	{
		MPGameModeClass::InitializerBase maker;
		Check("maker: no mode", maker.Allocate(nullptr, nullptr, nullptr, nullptr, true, 0) == nullptr);
	}
}

void CombatTeam()
{
	WideWstring const title(u"Team A");
	MPCombatTeam team(title, 3);
	Check("combat team: the title copied", team.Title == title && team.Title.Buffer != title.Buffer);
	Check("combat team: the index", team.Index == 3);
	MPTeam & base = team;
	Check("combat team: its own slot 1", !base.IsTeamIncluded(0));
}

NodeNameType Nodes[10];
NodeNameType * NodeList[10];

void Players(int count)
{
	for (int i = 0; i < count; ++i) {
		std::memset(&Nodes[i], 0, sizeof(NodeNameType));
		NodeList[i] = &Nodes[i];
	}
	NodeNameType::Array.Items = NodeList;
	NodeNameType::Array.Count = count;
}

void No_Players()
{
	NodeNameType::Array.Items = nullptr;
	NodeNameType::Array.Count = 0;
}

void PlayerCount()
{
	MPTeam team(WideWstring(u"B"), 2);
	Check("count: no players", team.Count_Players() == 0);
	Players(5);
	Nodes[0].SpectatorFlag = 2;
	Nodes[1].SpectatorFlag = 1;
	Nodes[2].SpectatorFlag = 2;
	Nodes[3].SpectatorFlag = 0xFFFFFFFFu;
	Nodes[4].SpectatorFlag = 2;
	Check("count: three in team 2", team.Count_Players() == 3);
	MPTeam observers(WideWstring(u"O"), -1);
	Check("count: -1 matches the observers' flag", observers.Count_Players() == 1);
	No_Players();
}

void HouseTeam()
{
	HouseClass first;
	HouseClass second;
	first.Team = 4;
	second.Team = -1;
	HouseClass * houses[2] = {&first, &second};
	HouseClass ** const items = HouseClass::ArrayItems;
	int const count = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;
	Check("house team: the first's", MPGameModeClass::House_Team(0) == 4);
	Check("house team: the second's", MPGameModeClass::House_Team(1) == -1);
	HouseClass::ArrayItems = items;
	HouseClass::ArrayCount = count;
}

void PickedColors()
{
	for (int & color : MPCooperativeClass::TakenColors) {
		color = 99;
	}
	No_Players();
	MPCooperativeClass::Take_Picked_Colors();
	bool cleared = true;
	for (int const color : MPCooperativeClass::TakenColors) {
		cleared = cleared && color == -2;
	}
	Check("colours: none picked, all -2", cleared);

	Players(3);
	Nodes[0].SetColor(5);
	Nodes[1].SetColor(NodeNameType::Random); // the placeholder -1, marked random: Random
	Nodes[2].SetColor(0);
	MPCooperativeClass::Take_Picked_Colors();
	int const * const taken = MPCooperativeClass::TakenColors;
	Check("colours: by row", taken[0] == 5 && taken[1] == NodeNameType::Random && taken[2] == 0);
	Check("colours: the rest -2", taken[3] == -2 && taken[7] == -2);
	No_Players();
}

void CommandProcedure()
{
	W23dStage::Install();
	void * const dialog = &W23dStage::Windows[0];
	int answer = 0x1234;
	W23dStage::Values[0] = reinterpret_cast<std::intptr_t>(&answer);
	Check("command: another message 0", MPLayer::Command_Dialog_Proc(dialog, 0x400, 7, 0) == 0 && answer == 0x1234);
	Check("command: 0", MPLayer::Command_Dialog_Proc(dialog, 0x111, 0x30005C4, 0) == 0);
	Check("command: the low word", answer == 0x5C4);
	Check("command: the standard procedure's answer", MPLayer::Command_Dialog_Proc(dialog, 0x14, 0, 0) == 1);
	W23dStage::Remove();
}

} // namespace

int main()
{
	Destructors();
	CombatTeam();
	PlayerCount();
	HouseTeam();
	PickedColors();
	CommandProcedure();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
