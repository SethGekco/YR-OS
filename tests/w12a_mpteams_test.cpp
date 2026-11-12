// The battle modes' teams (wave 12a).
// VERIFIES 0x5D6690 (MPGameModeClass::CreateMPTeams)
// VERIFIES 0x5C1030 (MPCombatTeam::Create)
// VERIFIES 0x7B7DD0 (WideWstring::FromInteger)
//
// Expected values by hand from the disassembly. No string table is loaded:
// the observers' title is StringTable::FatalText.
#include "mpgamemode/mpgamemodeclass.h"
#include "mpgamemode/mpteam.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"

#include <climits>
#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

bool WideEquals(WideChar const * text, char16_t const * expected)
{
	for (; *text == *expected; ++text, ++expected) {
		if (*text == 0) {
			return true;
		}
	}
	return false;
}

// A mode that can be made; slot 48 is the base's.
struct Mode : MPGameModeClass
{
	bool vt_entry_10() override { return false; }
	int FirstValidMapIndex() override { return 0; }
	void PopulateTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void DrawTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void PopulateTeamDropdownForPlayer(void *, int) override {}
	int RandomHumanCountryIndex() override { return 0; }
	bool UnfixAlliances() override { return false; }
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

void Test_FromInteger()
{
	struct Case
	{
		int Value;
		char16_t const * Text;
	};
	Case const cases[] = {
		{0, u"0"}, {7, u"7"}, {-45, u"-45"}, {INT_MAX, u"2147483647"}, {INT_MIN, u"-2147483648"},
	};
	for (Case const & one : cases) {
		WideWstring text;
		text.FromInteger(one.Value);
		char what[64];
		std::snprintf(what, sizeof what, "FromInteger %d", one.Value);
		Check(what, text.Buffer != nullptr && WideEquals(text.Buffer, one.Text));
	}
}

void Test_Create()
{
	MPCombatTeam * const team = MPCombatTeam::Create(12);
	Check("create: a combat team", team != nullptr && dynamic_cast<MPCombatTeam *>(team) != nullptr);
	if (team != nullptr) {
		Check("create: numbered and titled", team->Index == 12 && WideEquals(team->Title.PeekBuffer(), u"12"));
		delete team;
	}
}

void Test_CreateMPTeams()
{
	int const oldMax = SessionClass::Instance.MPlayerMax;
	Mode mode;

	// Three players: the observers, then teams 1 to 3, after what the list
	// holds; the mode's own list is not touched.
	SessionClass::Instance.MPlayerMax = 3;
	{
		DynamicVectorClass<MPTeam *> teams;
		MPTeam first(WideWstring(u"first"), 6);
		teams.AddItem(&first);
		mode.MPGameModeClass::CreateMPTeams(&teams);
		Check("teams: four appended", teams.Count == 5 && teams.Items[0] == &first);
		if (teams.Count == 5) {
			MPTeam * const observers = teams.Items[1];
			Check("teams: the observers first", dynamic_cast<MPObserverTeam *>(observers) != nullptr
				&& observers->Index == -1 && WideEquals(observers->Title.PeekBuffer(), StringTable::FatalText));
			bool combat = true;
			char16_t const * const titles[3] = {u"1", u"2", u"3"};
			for (int i = 0; i < 3; ++i) {
				MPTeam * const team = teams.Items[2 + i];
				combat = combat && dynamic_cast<MPCombatTeam *>(team) != nullptr && team->Index == i + 1
					&& WideEquals(team->Title.PeekBuffer(), titles[i]);
			}
			Check("teams: then one combat team per player, 1 to 3", combat);
			Check("teams: the mode's own list untouched", mode.MPTeams.Count == 0);
			for (int i = 1; i < 5; ++i) {
				delete teams.Items[i];
			}
		}
		teams.Clear();
	}

	// No players: the observers alone.
	SessionClass::Instance.MPlayerMax = 0;
	{
		DynamicVectorClass<MPTeam *> teams;
		mode.MPGameModeClass::CreateMPTeams(&teams);
		Check("no players: the observers alone", teams.Count == 1
			&& dynamic_cast<MPObserverTeam *>(teams.Items[0]) != nullptr);
		if (teams.Count == 1) {
			delete teams.Items[0];
		}
		teams.Clear();
	}

	// A full list that may not grow (a block of its caller's): nothing is
	// listed. The teams are made all the same and left (kept).
	SessionClass::Instance.MPlayerMax = 2;
	{
		MPTeam held(WideWstring(u"held"), 9);
		MPTeam * block[1] = {&held};
		DynamicVectorClass<MPTeam *> teams;
		teams.Items = block;
		teams.Capacity = 1;
		teams.Count = 1;
		teams.IsAllocated = false;
		mode.MPGameModeClass::CreateMPTeams(&teams);
		Check("full: nothing listed", teams.Count == 1 && teams.Items == block && block[0] == &held);
		teams.Items = nullptr;
		teams.Capacity = 0;
		teams.Count = 0;
	}
	SessionClass::Instance.MPlayerMax = oldMax;
}

} // namespace

int main()
{
	Test_FromInteger();
	Test_Create();
	Test_CreateMPTeams();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
