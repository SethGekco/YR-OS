// The list of multiplayer modes and a mode's teams (wave 11b, middle range).
// VERIFIES 0x5D5AC0 (MPGameModeClass::ModeList)
// VERIFIES 0x5D5ED0 (MPGameModeClass::ModeCount)
// VERIFIES 0x5D5E10 (MPGameModeClass::FirstMode)
// VERIFIES 0x5D5F30 (MPGameModeClass::Get)
// VERIFIES 0x5D6750 (MPGameModeClass::DeleteMPTeams)
// VERIFIES 0x5D6620 (MPGameModeClass::FindMPTeam)
//
// Expected values by hand from the disassembly. The test's CreateMPTeams
// (slot 48; the base's body, 0x5D6690, has its own test in
// w12a_mpteams_test) adds the teams the test asks for and counts its calls;
// the teams count their deletions.
#include "mpgamemode/mpgamemodeclass.h"
#include "mpgamemode/mpteam.h"
#include "runtime/fixes.h"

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

int deleted = 0;

class CountedTeam : public MPTeam
{
public:
	explicit CountedTeam(int index) : MPTeam(WideWstring(), index) {}
	~CountedTeam() override { ++deleted; }
};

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
	// Adds teams -1, 1, 2, ... up to `Make` of them (the shape of the
	// original: the observers, then one per player).
	void CreateMPTeams(DynamicVectorClass<MPTeam *> * teams) override
	{
		++Creates;
		LastList = teams;
		for (int i = 0; i < Make; ++i) {
			teams->AddItem(new CountedTeam(i == 0 ? -1 : i));
		}
	}
	CellStruct * AssignStartingPositionsToHouse(CellStruct * result, int, DynamicVectorClass<CellStruct> *,
		unsigned char *) override
	{
		return result;
	}
	bool SpawnBaseUnits(HouseClass *, unsigned) override { return false; }
	bool GenerateStartingUnits(HouseClass *, int &) override { return false; }

	int Creates = 0;
	int Make = 4;
	DynamicVectorClass<MPTeam *> * LastList = nullptr;
};

void TestModeList()
{
	DynamicVectorClass<MPGameModeClass *> * const list = MPGameModeClass::ModeList();
	Check("list: one list", list == MPGameModeClass::ModeList());
	Check("list: made empty", list->Count == 0 && list->Items == nullptr && list->Capacity == 0
		&& list->IsInitialized && !list->IsAllocated && list->CapacityIncrement == 10);
	Check("count: empty", MPGameModeClass::ModeCount() == 0);
	Check("first: none", MPGameModeClass::FirstMode() == nullptr);
	Check("get: none", MPGameModeClass::Get(0) == nullptr);

	Mode a;
	Mode b;
	Mode c;
	a.MPModeIndex = 3;
	b.MPModeIndex = 1;
	c.MPModeIndex = 3;
	list->AddItem(&a);
	list->AddItem(&b);
	list->AddItem(&c);
	Check("count: three", MPGameModeClass::ModeCount() == 3);
	Check("first: the first", MPGameModeClass::FirstMode() == &a);
	Check("get: by MPModeIndex, the first such", MPGameModeClass::Get(3) == &a);
	Check("get: the second", MPGameModeClass::Get(1) == &b);
	Check("get: missing", MPGameModeClass::Get(2) == nullptr && MPGameModeClass::Get(-1) == nullptr);
	// A null first entry is answered as it is.
	list->Items[0] = nullptr;
	Check("first: a null first entry", MPGameModeClass::FirstMode() == nullptr && MPGameModeClass::ModeCount() == 3);
	// Get reads the index of a null entry through null in the executable;
	// with the fix the entry is passed over.
	if constexpr (Fixes::Enabled) {
		Check("get: past a null entry (fix)", MPGameModeClass::Get(1) == &b && MPGameModeClass::Get(3) == &c
			&& MPGameModeClass::Get(2) == nullptr && MPGameModeClass::Get(-1) == nullptr);
	}
	list->Count = 0;
}

void TestTeams()
{
	Mode mode;
	// Three or more teams: no new list.
	CountedTeam * const t5 = new CountedTeam(5);
	CountedTeam * const t7 = new CountedTeam(7);
	CountedTeam * const t5b = new CountedTeam(5);
	mode.MPTeams.AddItem(t5);
	mode.MPTeams.AddItem(nullptr);
	mode.MPTeams.AddItem(t7);
	mode.MPTeams.AddItem(t5b);
	Check("find: by index", mode.FindMPTeam(7) == t7 && mode.Creates == 0);
	Check("find: the first such", mode.FindMPTeam(5) == t5);
	Check("find: missing", mode.FindMPTeam(6) == nullptr && mode.Creates == 0 && deleted == 0);

	// DeleteMPTeams: every team deleted, the list cleared.
	mode.DeleteMPTeams();
	Check("delete: three deleted", deleted == 3);
	Check("delete: list cleared", mode.MPTeams.Count == 0 && mode.MPTeams.Items == nullptr && mode.MPTeams.Capacity == 0);
	mode.DeleteMPTeams();
	Check("delete: again, nothing", deleted == 3);

	// Fewer than three: made afresh, then searched.
	deleted = 0;
	mode.MPTeams.AddItem(new CountedTeam(1));
	mode.MPTeams.AddItem(new CountedTeam(2));
	MPTeam * const found = mode.FindMPTeam(2);
	Check("find: two teams are made afresh", mode.Creates == 1 && deleted == 2 && mode.LastList == &mode.MPTeams);
	Check("find: in the new list", found != nullptr && found->Index == 2 && mode.MPTeams.Count == 4);
	Check("find: the observers' team", mode.FindMPTeam(-1) == mode.MPTeams.Items[0] && mode.Creates == 1);

	// A mode that makes too few teams makes them every time.
	mode.Make = 2;
	deleted = 0;
	mode.DeleteMPTeams();
	Check("find: four deleted", deleted == 4);
	deleted = 0;
	Check("find: empty list made, one team found", mode.FindMPTeam(1) != nullptr && mode.Creates == 2 && deleted == 0);
	Check("find: again made afresh", mode.FindMPTeam(1) != nullptr && mode.Creates == 3 && deleted == 2);
	mode.Make = 0;
	Check("find: none made, none found", mode.FindMPTeam(-1) == nullptr && mode.Creates == 4 && deleted == 4
		&& mode.MPTeams.Count == 0);
}

} // namespace

int main()
{
	TestModeList();
	TestTeams();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
