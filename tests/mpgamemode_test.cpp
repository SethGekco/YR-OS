// VERIFIES 0x5D8C50 (MPTeam::MPTeam)
// VERIFIES 0x5D8C80 (MPTeam::~MPTeam)
// VERIFIES 0x5D8D50 (MPTeam::~MPTeam, deleting)
// VERIFIES 0x5C10D0 (MPCombatTeam::~MPCombatTeam)
// VERIFIES 0x5C94D0 (MPObserverTeam::~MPObserverTeam)
// VERIFIES 0x5CAE10 (MPSiegeDefenderTeam::MPSiegeDefenderTeam)
// VERIFIES 0x5CAF10 (MPSiegeDefenderTeam::~MPSiegeDefenderTeam)
// VERIFIES 0x5CAEB0 (MPSiegeAttackerTeam::MPSiegeAttackerTeam)
// VERIFIES 0x5CAF40 (MPSiegeAttackerTeam::~MPSiegeAttackerTeam)
// VERIFIES 0x5D7F20 (MPGameModeClass::~MPGameModeClass, deleting)
// VERIFIES 0x5D5D20 (MPGameModeClass::~MPGameModeClass)
// VERIFIES 0x5C0E30 (MPGameModeClass::vt_entry_04)
// VERIFIES 0x5C0E40 (MPGameModeClass::vt_entry_08)
// VERIFIES 0x5C0E50 (MPGameModeClass::vt_entry_0C)
// VERIFIES 0x5D6310 (MPGameModeClass::vt_entry_14)
// VERIFIES 0x5D6340 (MPGameModeClass::vt_entry_18)
// VERIFIES 0x5D67A0 (MPGameModeClass::vt_entry_1C)
// VERIFIES 0x5C0E60 (MPGameModeClass::vt_entry_20)
// VERIFIES 0x5C0E70 (MPGameModeClass::vt_entry_24)
// VERIFIES 0x5D5DB0 (MPGameModeClass::vt_entry_28)
// VERIFIES 0x5D5DC0 (MPGameModeClass::vt_entry_2C)
// VERIFIES 0x5D5DD0 (MPGameModeClass::vt_entry_30)
// VERIFIES 0x5D5DE0 (MPGameModeClass::CanAllyWith)
// VERIFIES 0x5C0E80 (MPGameModeClass::vt_entry_38)
// VERIFIES 0x5D6350 (MPGameModeClass::IsAIAllowed)
// VERIFIES 0x5D6360 (MPGameModeClass::vt_entry_40)
// VERIFIES 0x5C0EB0 (MPGameModeClass::vt_entry_54)
// VERIFIES 0x5C0E90 (MPGameModeClass::vt_entry_58)
// VERIFIES 0x5C0ED0 (MPGameModeClass::vt_entry_5C)
// VERIFIES 0x5D6320 (MPGameModeClass::vt_entry_60)
// VERIFIES 0x5D6330 (MPGameModeClass::vt_entry_64)
// VERIFIES 0x5C0EE0 (MPGameModeClass::vt_entry_68)
// VERIFIES 0x5D6440 (MPGameModeClass::RandomAICountryIndex)
// VERIFIES 0x5C0EF0 (MPGameModeClass::vt_entry_74)
// VERIFIES 0x5C0F00 (MPGameModeClass::vt_entry_78)
// VERIFIES 0x5D7570 (MPGameModeClass::vt_entry_8C)
// VERIFIES 0x5C0F10 (MPGameModeClass::vt_entry_90)
// VERIFIES 0x5C0F20 (MPGameModeClass::vt_entry_94)
// VERIFIES 0x5C0F30 (MPGameModeClass::vt_entry_98)
// VERIFIES 0x5C0F40 (MPGameModeClass::vt_entry_9C)
// VERIFIES 0x5C0F50 (MPGameModeClass::vt_entry_A0)
// VERIFIES 0x5C0F60 (MPGameModeClass::vt_entry_A4)
// VERIFIES 0x5C0F70 (MPGameModeClass::vt_entry_A8)
// VERIFIES 0x5C0F80 (MPGameModeClass::vt_entry_AC)
// VERIFIES 0x5C0F90 (MPGameModeClass::vt_entry_B0)
// VERIFIES 0x5C0FA0 (MPGameModeClass::vt_entry_B4)
// VERIFIES 0x5C0FC0 (MPGameModeClass::vt_entry_B8)
// VERIFIES 0x5C0FD0 (MPGameModeClass::vt_entry_BC)
// VERIFIES 0x5C0E20 (MPBattleClass::vt_entry_40)
// VERIFIES 0x5C0FE0 (MPBattleClass::~MPBattleClass)
// VERIFIES 0x5C61A0 (MPManBattleClass::~MPManBattleClass)
// VERIFIES 0x5C5E30 (MPFreeForAllClass::vt_entry_40)
// VERIFIES 0x5C5E40 (MPFreeForAllClass::~MPFreeForAllClass)
// VERIFIES 0x5C9440 (MPMegawealthClass::~MPMegawealthClass)
// VERIFIES 0x5CB540 (MPUnholyAllianceClass::~MPUnholyAllianceClass)
// VERIFIES 0x5CA7D0 (MPSiegeClass::vt_entry_18)
// VERIFIES 0x5CA7E0 (MPSiegeClass::IsAIAllowed)
// VERIFIES 0x5CABD0 (MPSiegeClass::~MPSiegeClass)
// VERIFIES 0x5C4EE0 (MPCooperativeClass::vt_entry_04)
// VERIFIES 0x5C4EF0 (MPCooperativeClass::vt_entry_08)
// VERIFIES 0x5C1CB0 (MPCooperativeClass::vt_entry_24)
// VERIFIES 0x5C3700 (MPCooperativeClass::IsAIAllowed)
// VERIFIES 0x5C36F0 (MPCooperativeClass::vt_entry_8C)
// VERIFIES 0x5C42C0 (MPCooperativeClass::vt_entry_98)
// VERIFIES 0x5C4F00 (MPCooperativeClass::vt_entry_BC)
// Expected values by hand: the constants each slot's disassembly returns,
// and the destructor's order read from 0x5D5D20.
#include "ini/cciniclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "mpgamemode/mpteam.h"
#include "text/stringtable.h"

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

void SetLabel(CSFLabel & label, char const * name, int index)
{
	std::memset(&label, 0, sizeof(label));
	std::strcpy(label.Name, name);
	label.NumValues = 1;
	label.FirstValueIndex = index;
}

// The slots that wait for other ranges, filled in so that a mode can be
// made. RandomHumanCountryIndex answers `Country`.
template <class Base>
struct Playable : Base
{
	bool vt_entry_10() override { return false; }
	int FirstValidMapIndex() override { return 0; }
	void PopulateTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void DrawTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void PopulateTeamDropdownForPlayer(void *, int) override {}
	int RandomHumanCountryIndex() override { return Country; }
	bool UnfixAlliances() override { return false; }
	bool StartingPositionsToHouseBaseCells(char) override { return false; }
	bool StartingPositionsToHouseBaseCells2(bool) override { return false; }
	bool AllyTeams() override { return false; }
	void CreateMPTeams(DynamicVectorClass<MPTeam *> *) override {}
	CellStruct * AssignStartingPositionsToHouse(CellStruct * result, int, DynamicVectorClass<CellStruct> *,
		unsigned char *) override
	{
		return result;
	}
	bool SpawnBaseUnits(HouseClass *, unsigned) override { return false; }
	bool GenerateStartingUnits(HouseClass *, int &) override { return false; }

	int Country = 7;
};

// The modes' own unconverted slots, answered with values the base never
// gives so that a converted slot falling through to them would show.
struct FreeForAll : Playable<MPFreeForAllClass>
{
	bool vt_entry_14(WideWstring *) override { return false; }
	bool vt_entry_18() override { return false; }
};

struct Megawealth : Playable<MPMegawealthClass>
{
	bool vt_entry_8C() override { return false; }
};

struct UnholyAlliance : Playable<MPUnholyAllianceClass>
{
	bool vt_entry_14(WideWstring *) override { return false; }
	bool vt_entry_18() override { return false; }
};

struct Siege : Playable<MPSiegeClass>
{
	bool vt_entry_14(WideWstring *) override { return false; }
};

struct Cooperative : Playable<MPCooperativeClass>
{
	bool vt_entry_14(WideWstring *) override { return false; }
	bool vt_entry_18() override { return false; }
	bool vt_entry_1C(unsigned) override { return false; }
	void vt_entry_20() override {}
	int vt_entry_28() override { return 0; }
	void vt_entry_38(unsigned) override {}
	bool vt_entry_58(int, DynamicVectorClass<int>, int, int) override { return true; }
	bool vt_entry_5C(unsigned, unsigned, unsigned) override { return false; }
	bool vt_entry_60() override { return false; }
	bool vt_entry_64() override { return false; }
	bool vt_entry_68() override { return false; }
	int RandomAICountryIndex() override { return 0; }
	void vt_entry_74(unsigned, unsigned) override {}
	void vt_entry_78(void *) override {}
	void vt_entry_90() override {}
	void vt_entry_94() override {}
	void vt_entry_9C() override {}
	void vt_entry_A0(unsigned) override {}
	void vt_entry_A4(unsigned) override {}
	bool vt_entry_A8() override { return true; }
	void vt_entry_AC() override {}
	void vt_entry_B0() override {}
	bool vt_entry_B4(DynamicVectorClass<int>, int *) override { return true; }
	int vt_entry_B8() override { return 1; }
};

// A team that can be made (slots 1 and 2 wait for the player list) and
// counts its destruction.
int teamsDestroyed = 0;

template <class Base>
struct TeamOf : Base
{
	using Base::Base;
	~TeamOf() override { ++teamsDestroyed; }
	bool IsTeamIncluded(int) override { return false; }
	bool SetPlayerTeam(int) override { return false; }
};

int inisDestroyed = 0;

struct CountedINI : CCINIClass
{
	~CountedINI() override { ++inisDestroyed; }
};

// Every field the constant slots could disturb, in one comparison.
bool SameState(MPGameModeClass const & mode, bool ai, bool allies, bool mustAlly)
{
	return !mode.unknown_4 && mode.MPTeams.Count == 0 && mode.MPModeIndex == 0 && mode.AIAllowed == ai
		&& mode.INI == nullptr && mode.AlliesAllowed == allies && !mode.wolTourney && !mode.wolClanTourney
		&& mode.MustAlly == mustAlly;
}

void BaseSlots()
{
	Playable<MPBattleClass> battle;
	MPGameModeClass & mode = battle;

	Check("slot 1 is false", !mode.vt_entry_04());
	Check("slot 2 is false", !mode.vt_entry_08());
	Check("slot 3 is true", mode.vt_entry_0C(0) && mode.vt_entry_0C(0xFFFFFFFFu));
	WideWstring slot5Message(u"untouched");
	Check("slot 5 is true", mode.vt_entry_14(nullptr) && mode.vt_entry_14(&slot5Message));
	Check("slot 5 leaves the message alone", slot5Message == u"untouched");
	Check("slot 6 is true", mode.vt_entry_18());
	Check("slot 7 is true", mode.vt_entry_1C(0) && mode.vt_entry_1C(3));
	mode.vt_entry_20();
	mode.vt_entry_24();
	Check("slot 10 is -2", mode.vt_entry_28() == -2);

	// Slots 11 and 12 read one flag each.
	Check("slot 11 without MustAlly is -2", mode.vt_entry_2C() == -2);
	Check("slot 12 without AlliesAllowed is -2", mode.vt_entry_30() == -2);
	mode.MustAlly = true;
	Check("slot 11 with MustAlly is 0", mode.vt_entry_2C() == 0);
	Check("slot 12 does not read MustAlly", mode.vt_entry_30() == -2);
	mode.MustAlly = false;
	mode.AlliesAllowed = true;
	Check("slot 12 with AlliesAllowed is 3", mode.vt_entry_30() == 3);
	Check("slot 11 does not read AlliesAllowed", mode.vt_entry_2C() == -2);
	mode.AlliesAllowed = false;

	// Slot 13: 0 to 3 only; -2 fails either way, by the range test without
	// MustAlly and by its own test with it.
	Check("CanAllyWith 0", mode.CanAllyWith(0));
	Check("CanAllyWith 1", mode.CanAllyWith(1));
	Check("CanAllyWith 3", mode.CanAllyWith(3));
	Check("CanAllyWith 4 is false", !mode.CanAllyWith(4));
	Check("CanAllyWith -1 is false", !mode.CanAllyWith(-1));
	Check("CanAllyWith -2 is false", !mode.CanAllyWith(-2));
	mode.MustAlly = true;
	Check("MustAlly: CanAllyWith -2 is false", !mode.CanAllyWith(-2));
	Check("MustAlly: CanAllyWith 2", mode.CanAllyWith(2));
	Check("MustAlly: CanAllyWith 4 is false", !mode.CanAllyWith(4));
	Check("MustAlly: CanAllyWith -1 is false", !mode.CanAllyWith(-1));
	mode.MustAlly = false;

	mode.vt_entry_38(5);
	Check("IsAIAllowed false", !mode.IsAIAllowed());
	mode.AIAllowed = true;
	Check("IsAIAllowed true", mode.IsAIAllowed());
	mode.AIAllowed = false;

	// The list slots answer false and leave the caller's list and the out
	// word alone.
	DynamicVectorClass<int> list;
	list.AddItem(5);
	list.AddItem(6);
	Check("slot 21 is false", !mode.vt_entry_54(1, list));
	Check("slot 22 is false", !mode.vt_entry_58(1, list, 2, 3));
	int out = 77;
	Check("slot 45 is false", !mode.vt_entry_B4(list, &out));
	Check("slot 45 leaves the out word", out == 77);
	Check("slot 45 takes a null out", !mode.vt_entry_B4(list, nullptr));
	Check("the caller's list survives", list.Count == 2 && list.Items[0] == 5 && list.Items[1] == 6);
	list.Clear();

	Check("slot 23 is true", mode.vt_entry_5C(0, 0, 0) && mode.vt_entry_5C(1, 2, 3));
	Check("slot 24 is true", mode.vt_entry_60());
	Check("slot 25 is true", mode.vt_entry_64());
	Check("slot 26 is true", mode.vt_entry_68());

	// Slot 28 is slot 27 through the vtable.
	Check("AI country is the human pick", mode.RandomAICountryIndex() == 7);
	battle.Country = 3;
	Check("AI country follows the override", mode.RandomAICountryIndex() == 3);

	mode.vt_entry_74(1, 2);
	mode.vt_entry_78(nullptr);
	Check("slot 35 is true", mode.vt_entry_8C());
	mode.vt_entry_90();
	mode.vt_entry_94();
	Check("slot 38 is -1", mode.vt_entry_98() == -1);
	mode.vt_entry_9C();
	mode.vt_entry_A0(1);
	mode.vt_entry_A4(1);
	Check("slot 42 is false", !mode.vt_entry_A8());
	mode.vt_entry_AC();
	mode.vt_entry_B0();
	Check("slot 46 is 0", mode.vt_entry_B8() == 0);
	Check("slot 47 is true", mode.vt_entry_BC());

	Check("no slot wrote the mode", SameState(mode, false, false, false));
}

void DerivedSlots()
{
	{
		Playable<MPBattleClass> battle;
		MPGameModeClass & mode = battle;
		Check("battle: slot 16 is true", mode.vt_entry_40());
		Playable<MPManBattleClass> manBattle;
		MPGameModeClass & base = manBattle;
		Check("man battle: slot 16 is the base's false", !base.vt_entry_40());
		Check("man battle: slot 6 is the base's true", base.vt_entry_18());
	}
	{
		FreeForAll freeForAll;
		MPGameModeClass & mode = freeForAll;
		Check("free for all: slot 16 is true", mode.vt_entry_40());
	}
	{
		Megawealth megawealth;
		MPGameModeClass & mode = megawealth;
		Check("megawealth: slot 16 is the base's false", !mode.vt_entry_40());
		UnholyAlliance unholy;
		MPGameModeClass & other = unholy;
		Check("unholy alliance: slot 16 is the base's false", !other.vt_entry_40());
	}
	{
		Siege siege;
		MPGameModeClass & mode = siege;
		Check("siege: slot 6 is the base's true", mode.vt_entry_18());
		mode.AIAllowed = true;
		Check("siege: no AI whatever the flag", !mode.IsAIAllowed());
		Check("siege: the flag is not written", mode.AIAllowed);
		Check("siege: slot 16 is the base's false", !mode.vt_entry_40());
	}
	{
		Cooperative cooperative;
		MPGameModeClass & mode = cooperative;
		Check("cooperative: slot 1 is true", mode.vt_entry_04());
		Check("cooperative: slot 2 is true", mode.vt_entry_08());
		Check("cooperative: the flag starts clear", !cooperative.Unknown_340);
		mode.vt_entry_24();
		Check("cooperative: slot 9 raises +0x340", cooperative.Unknown_340);
		mode.vt_entry_24();
		Check("cooperative: slot 9 again keeps it", cooperative.Unknown_340);
		mode.AIAllowed = true;
		Check("cooperative: no AI whatever the flag", !mode.IsAIAllowed());
		Check("cooperative: slot 35 is the base's true", mode.vt_entry_8C());
		Check("cooperative: slot 38 is 2", mode.vt_entry_98() == 2);
		Check("cooperative: slot 47 is false", !mode.vt_entry_BC());
		Check("cooperative: slot 3 is the base's true", mode.vt_entry_0C(0));
	}
}

// One mode with three teams (the middle slot null) and an INI: the
// destructor deletes both teams and the INI.
template <class Mode>
void Destroys(char const * what)
{
	teamsDestroyed = 0;
	inisDestroyed = 0;
	MPGameModeClass * const mode = new Mode;
	mode->MPTeams.AddItem(new TeamOf<MPCombatTeam>(WideWstring(u"one"), 0));
	mode->MPTeams.AddItem(nullptr);
	mode->MPTeams.AddItem(new TeamOf<MPObserverTeam>(WideWstring(u"three"), 2));
	mode->INI = new CountedINI;
	mode->UIName = u"name";
	mode->CSFTooltip = u"tip";
	mode->INIFilename = "mode.ini";
	mode->MapFilter = "standard";
	delete mode;
	Check(what, teamsDestroyed == 2 && inisDestroyed == 1);
}

void Destructors()
{
	Destroys<Playable<MPBattleClass>>("battle: teams and INI deleted");
	Destroys<Playable<MPManBattleClass>>("man battle: teams and INI deleted");
	Destroys<FreeForAll>("free for all: teams and INI deleted");
	Destroys<Megawealth>("megawealth: teams and INI deleted");
	Destroys<UnholyAlliance>("unholy alliance: teams and INI deleted");
	Destroys<Siege>("siege: teams and INI deleted");

	// Nothing to delete: no teams, no INI.
	teamsDestroyed = 0;
	inisDestroyed = 0;
	{
		Playable<MPBattleClass> empty;
	}
	Check("an empty mode deletes nothing", teamsDestroyed == 0 && inisDestroyed == 0);
}

void Teams()
{
	teamsDestroyed = 0;
	{
		WideWstring const title(u"Allies");
		TeamOf<MPTeam> team(title, 4);
		Check("team: the title is copied", team.Title == title && team.Title.Buffer != title.Buffer);
		Check("team: the index", team.Index == 4);
		TeamOf<MPCombatTeam> combat(title, 2);
		Check("combat team: title and index", combat.Title == title && combat.Index == 2);
		TeamOf<MPObserverTeam> observer(WideWstring(u"Observers"), -1);
		Check("observer team: title and index", WideEquals(observer.Title.PeekBuffer(), u"Observers") && observer.Index == -1);
	}
	Check("team: three destroyed", teamsDestroyed == 3);

	// A null title stays null.
	{
		WideWstring const none;
		TeamOf<MPTeam> team(none, 0);
		Check("team: a null title stays null", team.Title.Buffer == nullptr);
	}

	// Deleting through the base runs the derived destructor once.
	teamsDestroyed = 0;
	MPTeam * const heap = new TeamOf<MPSiegeAttackerTeam>;
	delete heap;
	Check("team: deleted through the base", teamsDestroyed == 1);

	// The siege teams take their names from the string table: the fatal
	// text while none is loaded, then the labels' values.
	{
		TeamOf<MPSiegeDefenderTeam> defender;
		TeamOf<MPSiegeAttackerTeam> attacker;
		Check("defender: no table gives the fatal text", WideEquals(defender.Title.PeekBuffer(), StringTable::FatalText));
		Check("attacker: no table gives the fatal text", WideEquals(attacker.Title.PeekBuffer(), StringTable::FatalText));
		Check("siege teams: index 1", defender.Index == 1 && attacker.Index == 1);
	}
	CSFLabel * const labels = new CSFLabel[2];
	SetLabel(labels[0], "MP:AttackerTeam", 0);
	SetLabel(labels[1], "MP:DefenderTeam", 1);
	WideChar ** const values = new WideChar *[2];
	values[0] = WideCopy(u"Attackers");
	values[1] = WideCopy(u"Defenders");
	char ** const extras = new char *[2];
	extras[0] = nullptr;
	extras[1] = nullptr;
	StringTable::Labels = labels;
	StringTable::Values = values;
	StringTable::ExtraValues = extras;
	StringTable::LabelCount = 2;
	StringTable::ValueCount = 2;
	StringTable::MaxLabelLen = 15;
	StringTable::IsLoaded = true;
	{
		TeamOf<MPSiegeDefenderTeam> defender;
		TeamOf<MPSiegeAttackerTeam> attacker;
		Check("defender: MP:DefenderTeam", WideEquals(defender.Title.PeekBuffer(), u"Defenders"));
		Check("defender: its own copy", defender.Title.Buffer != values[1]);
		Check("attacker: MP:AttackerTeam", WideEquals(attacker.Title.PeekBuffer(), u"Attackers"));
		Check("siege teams: index 1 with a table", defender.Index == 1 && attacker.Index == 1);
	}
	StringTable::Unload();
}

} // namespace

int main()
{
	BaseSlots();
	DerivedSlots();
	Destructors();
	Teams();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
