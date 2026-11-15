// The lobby's team dropdowns (wave 17a, shell pass).
// VERIFIES 0x5D6450
// VERIFIES 0x5D64C0
// VERIFIES 0x5D6540
// VERIFIES 0x5D8D10
//
// Expected values by hand from the disassembly: the window messages each
// function sends, in order, recorded by a SendMessage handler that answers
// CB_GETCOUNT with a set count and each add with the next item number.
#include "mpgamemode/mpgamemodeclass.h"
#include "mpgamemode/mpteam.h"
#include "platform/window.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"

#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

struct Sent
{
	void * Window;
	unsigned Message;
	std::uintptr_t WParam;
	std::intptr_t LParam;

	bool operator==(Sent const & other) const
	{
		return Window == other.Window && Message == other.Message && WParam == other.WParam
			&& LParam == other.LParam;
	}
};

std::vector<Sent> sent;
std::intptr_t comboCount = 0;
std::intptr_t nextItem = 0;

std::intptr_t Recorder(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	sent.push_back(Sent{window, message, wParam, lParam});
	if (message == 0x146) { // CB_GETCOUNT
		return comboCount;
	}
	if (message == 0x143 || message == 0x4CD) { // CB_ADDSTRING, the owner-drawn list's add
		return nextItem++;
	}
	return 0;
}

void Start(std::intptr_t count, std::intptr_t firstItem)
{
	sent.clear();
	comboCount = count;
	nextItem = firstItem;
}

bool Sends(std::vector<Sent> const & expected)
{
	if (sent.size() != expected.size()) {
		std::printf("  %zu messages, %zu expected\n", sent.size(), expected.size());
		for (Sent const & one : sent) {
			std::printf("    %p %#x %#llx %#llx\n", one.Window, one.Message,
				static_cast<unsigned long long>(one.WParam), static_cast<unsigned long long>(one.LParam));
		}
		return false;
	}
	for (std::size_t i = 0; i < sent.size(); ++i) {
		if (!(sent[i] == expected[i])) {
			std::printf("  message %zu: %#x %#llx %#llx\n", i, sent[i].Message,
				static_cast<unsigned long long>(sent[i].WParam), static_cast<unsigned long long>(sent[i].LParam));
			return false;
		}
	}
	return true;
}

std::intptr_t P(void const * pointer)
{
	return reinterpret_cast<std::intptr_t>(pointer);
}

// The slots still pure; the dropdowns are the base's.
struct Mode : MPGameModeClass
{
	int FirstValidMapIndex() override { return 0; }
	int RandomHumanCountryIndex() override { return 0; }
	bool SpawnBaseUnits(HouseClass *, unsigned) override { return false; }
	bool GenerateStartingUnits(HouseClass *, int &) override { return false; }
};

// A team that counts its deletions.
int deleted = 0;

struct Counted : MPTeam
{
	Counted(int index)
		: MPTeam(WideWstring(u"old"), index)
	{
	}

	~Counted() override { ++deleted; }
};

void * const combo = reinterpret_cast<void *>(0x5150);

void Test_AddToList()
{
	MPTeam team(WideWstring(u"Team B"), 7);
	Start(0, 4);
	int const item = team.AddToList(combo);
	Check("add: the item's place", item == 4);
	Check("add: the title, then the index as its data",
		Sends({{combo, 0x143, 0, P(team.Title.PeekBuffer())}, {combo, 0x151, 4, 7}}));

	// CB_ERR from the add goes on as the item.
	MPTeam observers(WideWstring(u"Obs"), -1);
	Start(0, -1);
	Check("add: CB_ERR returned", observers.AddToList(combo) == -1);
	Check("add: CB_ERR as the item, -1 as the data",
		Sends({{combo, 0x143, 0, P(observers.Title.PeekBuffer())},
			{combo, 0x151, static_cast<std::uintptr_t>(std::intptr_t(-1)), -1}}));
}

void Test_PopulateTeamDropdown()
{
	Mode mode;
	MPTeam a(WideWstring(u"A"), 1);
	MPTeam b(WideWstring(u"B"), 2);
	MPTeam c(WideWstring(u"C"), 3);
	DynamicVectorClass<MPTeam *> teams;
	teams.AddItem(&a);
	teams.AddItem(&b);
	teams.AddItem(&c);

	// Two old items deleted from the last; each team added as itself, the
	// chosen one selected between its add and its data.
	Start(2, 10);
	mode.PopulateTeamDropdown(combo, &teams, &b);
	Check("combo: emptied, added, b selected", Sends({
		{combo, 0x146, 0, 0}, {combo, 0x144, 1, 0}, {combo, 0x144, 0, 0},
		{combo, 0x143, 0, P(&a)}, {combo, 0x151, 10, P(&a)},
		{combo, 0x143, 0, P(&b)}, {combo, 0x14E, 11, 0}, {combo, 0x151, 11, P(&b)},
		{combo, 0x143, 0, P(&c)}, {combo, 0x151, 12, P(&c)}}));

	// A team not in the list: nothing selected.
	MPTeam other(WideWstring(u"X"), 9);
	Start(0, 0);
	mode.PopulateTeamDropdown(combo, &teams, &other);
	Check("combo: none selected", Sends({
		{combo, 0x146, 0, 0},
		{combo, 0x143, 0, P(&a)}, {combo, 0x151, 0, P(&a)},
		{combo, 0x143, 0, P(&b)}, {combo, 0x151, 1, P(&b)},
		{combo, 0x143, 0, P(&c)}, {combo, 0x151, 2, P(&c)}}));

	// A null team selects every null entry.
	DynamicVectorClass<MPTeam *> holes;
	holes.AddItem(nullptr);
	holes.AddItem(&a);
	Start(0, 5);
	mode.PopulateTeamDropdown(combo, &holes, nullptr);
	Check("combo: a null entry is chosen by null", Sends({
		{combo, 0x146, 0, 0},
		{combo, 0x143, 0, 0}, {combo, 0x14E, 5, 0}, {combo, 0x151, 5, 0},
		{combo, 0x143, 0, P(&a)}, {combo, 0x151, 6, P(&a)}}));
	holes.Clear();

	// An empty list: the clearing alone.
	DynamicVectorClass<MPTeam *> none;
	Start(1, 0);
	mode.PopulateTeamDropdown(combo, &none, &a);
	Check("combo: the clearing alone", Sends({{combo, 0x146, 0, 0}, {combo, 0x144, 0, 0}}));
	teams.Clear();
}

void Test_DrawTeamDropdown()
{
	Mode mode;
	MPTeam a(WideWstring(u"A"), 1);
	MPTeam b(WideWstring(u"B"), 2);
	DynamicVectorClass<MPTeam *> teams;
	teams.AddItem(&a);
	teams.AddItem(&b);
	void * const list = reinterpret_cast<void *>(0x7150);

	Start(5, 20);
	mode.DrawTeamDropdown(list, &teams, &a);
	Check("list: reset, added, a selected", Sends({
		{list, 0x184, 0, 0},
		{list, 0x4CD, 0, P(&a)}, {list, 0x186, 20, 0}, {list, 0x19A, 20, P(&a)},
		{list, 0x4CD, 0, P(&b)}, {list, 0x19A, 21, P(&b)}}));

	DynamicVectorClass<MPTeam *> none;
	Start(5, 0);
	mode.DrawTeamDropdown(list, &none, nullptr);
	Check("list: the reset alone", Sends({{list, 0x184, 0, 0}}));
	teams.Clear();
}

void Test_PopulateTeamDropdownForPlayer()
{
	int const oldMax = SessionClass::Instance.MPlayerMax;
	SessionClass::Instance.MPlayerMax = 2;
	std::vector<NodeNameType> nodes(2);
	NodeNameType::Array.Clear();
	nodes[0].SpectatorFlag = 2;
	nodes[1].SpectatorFlag = 0xFFFFFFFFu;
	NodeNameType::Array.AddItem(&nodes[0]);
	NodeNameType::Array.AddItem(&nodes[1]);

	struct Case
	{
		int Index;
		int Selected; // the item selected, -1 for none; -2: nothing sent past the clearing
	};
	Case const cases[] = {{0, 2}, {1, 0}, {2, -2}, {-1, -2}};
	for (Case const & one : cases) {
		Mode mode;
		deleted = 0;
		mode.MPTeams.AddItem(new Counted(5));
		mode.MPTeams.AddItem(nullptr);
		mode.MPTeams.AddItem(new Counted(6));
		Start(1, 0);
		mode.PopulateTeamDropdownForPlayer(combo, one.Index);

		char what[96];
		std::snprintf(what, sizeof what, "player %d: the old teams deleted", one.Index);
		Check(what, deleted == 2);
		std::snprintf(what, sizeof what, "player %d: the teams made afresh (observers, 1, 2)", one.Index);
		bool const made = mode.MPTeams.Count == 3 && mode.MPTeams.Items[0]->Index == -1
			&& mode.MPTeams.Items[1]->Index == 1 && mode.MPTeams.Items[2]->Index == 2;
		Check(what, made);
		if (!made) {
			continue;
		}
		std::vector<Sent> expected = {{combo, 0x146, 0, 0}, {combo, 0x144, 0, 0}};
		if (one.Selected != -2) {
			for (int i = 0; i < 3; ++i) {
				MPTeam * const team = mode.MPTeams.Items[i];
				expected.push_back({combo, 0x143, 0, P(team->Title.PeekBuffer())});
				if (i == one.Selected) {
					expected.push_back({combo, 0x14E, static_cast<std::uintptr_t>(i), 0});
				}
				expected.push_back({combo, 0x151, static_cast<std::uintptr_t>(i), P(team)});
			}
		}
		std::snprintf(what, sizeof what, "player %d: the messages", one.Index);
		Check(what, Sends(expected));
	}

	NodeNameType::Array.Clear();
	SessionClass::Instance.MPlayerMax = oldMax;
}

} // namespace

int main()
{
	Platform::SendMessageHandler = Recorder;
	Test_AddToList();
	Test_PopulateTeamDropdown();
	Test_DrawTeamDropdown();
	Test_PopulateTeamDropdownForPlayer();
	Platform::SendMessageHandler = nullptr;
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
