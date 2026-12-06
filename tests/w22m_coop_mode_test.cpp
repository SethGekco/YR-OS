// Wave 22b (middle range): the cooperative campaign's game mode
// (MPCooperativeClass): its constructor and destructor, the campaign list
// (slot 4), the campaign's map houses (slots 7, 10, 27, 28), the first
// map (slot 17), the host's lines (slots 22, 23, 25, 29), the computer
// players (slot 26), the lobby's controls (0x5C21D0, 0x5C23B0, 0x5C2500,
// slots 6, 8, 14, 31, 36, 37, 39) and the start point helper (0x5C2D00,
// slot 49) without houses.
//
// Expected values by hand from the disassembly. The campaign list is two
// campaigns of COOPCAMPMD.INI made here (loaded, so nothing is read): the
// first of two maps (map 0's players: Americans; map 1's: Russians, a name
// that is no country, Germans), the second of one map with no houses. The
// dialogs are stand-ins: GetDlgItem answers 0x10000 + the id for the
// controls the mode works with and null for the others; SendMessage,
// PostMessage, ShowWindow, EnableWindow and InvalidateRect are recorded.
// The slots the mode calls through its vtable are the test's where it
// says so.
// VERIFIES 0x5C1470
// VERIFIES 0x5C1640
// VERIFIES 0x5C4F10
// VERIFIES 0x5C18A0
// VERIFIES 0x5C17B0
// VERIFIES 0x5C1FA0
// VERIFIES 0x5C1CC0
// VERIFIES 0x5C2040
// VERIFIES 0x5C2100
// VERIFIES 0x5C2A60
// VERIFIES 0x5C2710
// VERIFIES 0x5C30C0
// VERIFIES 0x5C34F0
// VERIFIES 0x5C35F0
// VERIFIES 0x5C3F30
// VERIFIES 0x5C2D00
// VERIFIES 0x5C2DE0
// VERIFIES 0x5C21D0
// VERIFIES 0x5C23B0
// VERIFIES 0x5C2500
// VERIFIES 0x5C2640
// VERIFIES 0x5C2CB0
// VERIFIES 0x5C1DC0
// VERIFIES 0x5C1A10
// VERIFIES 0x5C3F80
// VERIFIES 0x5C4110
#include "w12a_typerules.h"
#include "w19n_fakechat.h"

#include "coopcamp/campscore.h"
#include "coopcamp/coopcampaignclass.h"
#include "coopcamp/coopcampaignini.h"
#include "file/rawfileclass.h"
#include "game/gameoptionsclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/postmessage.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/multimission.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"
#include "ui/ui.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// The slots still pure (wave 22b) answered; slot 24 counted.
struct Coop : MPCooperativeClass
{
	Coop() = default;
	Coop(WideWstring const & name, WideWstring const & tooltip, Wstring const & ini, Wstring const & filter,
		bool aiAllowed, int index)
		: MPCooperativeClass(name, tooltip, ini, filter, aiAllowed, index)
	{
	}
	bool vt_entry_60() override
	{
		++Sends;
		return false;
	}
	void vt_entry_A0(unsigned) override {}
	void vt_entry_A4(unsigned) override {}
	bool vt_entry_A8() override { return true; }
	void vt_entry_AC() override {}
	int Sends = 0;
};

// Slots 7, 27 and 28 answered by the test (the mode calls them through its
// vtable).
struct Scripted : Coop
{
	using Coop::Coop;
	bool vt_entry_1C(unsigned country) override
	{
		Asked.push_back(static_cast<int>(country));
		return Allow;
	}
	int RandomHumanCountryIndex() override { return 20 + Humans++; }
	int RandomAICountryIndex() override { return 40 + AIs++; }
	std::vector<int> Asked;
	bool Allow = false;
	int Humans = 0;
	int AIs = 0;
};

// --- The stand-in dialogs ----------------------------------------------------

char lobbyWindow = 0;   // pushed with 0xC2: NetShare::Lobby_Dialog's
char otherWindow = 0;   // pushed with 0xBC6
char mapWindow = 0;     // NetShare::MapDialog
void * const Lobby = &lobbyWindow;
void * const Other = &otherWindow;

std::vector<std::string> Log;
std::vector<int> AskedIds;
int NextItem = 0;
std::intptr_t ListCount = 0;
std::intptr_t ListSelection = 0;
bool Missing72F = false;

bool Tracked(int id)
{
	switch (id) {
	case 0x72F:
		return !Missing72F;
	case 0x732:
	case 0x78C:
	case 0x78D:
	case 0x78E:
	case 0x553:
	case 0x6A1: // ControlAId(0)
	case 0x510: // ControlAId(1)
		return true;
	default:
		return false;
	}
}

int IdOf(void * window)
{
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(window) - 0x10000);
}

std::string Line(char const * kind, std::vector<long long> const & values)
{
	std::string line = kind;
	for (long long const value : values) {
		line += " " + std::to_string(value);
	}
	return line;
}

long long Pointer(void const * pointer)
{
	return static_cast<long long>(reinterpret_cast<std::intptr_t>(pointer));
}

void Install()
{
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		AskedIds.push_back(id);
		if ((dialog != Lobby && dialog != Other && dialog != &mapWindow) || !Tracked(id)) {
			return nullptr;
		}
		return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam) -> std::intptr_t {
		if (window == nullptr) {
			return 0;
		}
		Log.push_back(Line("send", {IdOf(window), message, static_cast<long long>(wParam), lParam}));
		switch (message) {
		case 0x4C2:
			return NextItem++;
		case 0x18B:
			return ListCount;
		case 0x188:
			return ListSelection;
		default:
			return 0;
		}
	};
	Platform::PostMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam) {
		Log.push_back(Line("post", {IdOf(window), message, static_cast<long long>(wParam), lParam}));
		return 1;
	};
	Platform::ShowWindowHandler = [](void * window, int command) {
		if (window != nullptr) {
			Log.push_back(Line("show", {IdOf(window), command}));
		}
		return 1;
	};
	Platform::EnableWindowHandler = [](void * window, int enable) {
		Log.push_back(Line("enable", {IdOf(window), enable}));
		return 1;
	};
	Platform::InvalidateRectHandler = [](void * window, void const *, int erase) {
		if (window != nullptr) {
			Log.push_back(Line("inval", {IdOf(window), erase}));
		}
		return 1;
	};
	NetShare::MapDialog = &mapWindow;
	NetShare::ObserverRow = -1;
}

void Reset_Log()
{
	Log.clear();
	AskedIds.clear();
	NextItem = 0;
}

bool Asked(int id)
{
	for (int const asked : AskedIds) {
		if (asked == id) {
			return true;
		}
	}
	return false;
}

// The dialog stack: the lobby (0xC2) when `lobby`, the dialog 0xBC6 when
// `other`; the top dialog's value `top`.
void Dialogs(bool lobby, bool other, int top)
{
	UI::DialogCount = 0;
	if (lobby) {
		UI::DialogStack[UI::DialogCount++] = UI::DialogStackEntry{Lobby, 0xC2};
	}
	if (other) {
		UI::DialogStack[UI::DialogCount++] = UI::DialogStackEntry{Other, 0xBC6};
	}
	UI::TopDialog = top == 0 ? nullptr : (lobby ? Lobby : Other);
	UI::TopDialogValue = top;
}

// --- The campaigns and the countries -------------------------------------------

WideChar const AmericaName[] = u"America";
WideChar const RussiaName[] = u"Russia";
WideChar const GermanyName[] = u"Germany";

struct Book
{
	Book()
	{
		for (int k = 0; k < 3; ++k) {
			std::strcpy(Maps0[0][k], "coopa1");
			std::strcpy(Maps0[1][k], "coopa2");
			std::strcpy(Maps1[0][k], "coopb1");
		}
		P00.AddItem(Americans);
		P01.AddItem(Russians);
		P01.AddItem(Narnia);
		P01.AddItem(Germans);
		E00.AddItem(Germans);
		E01.AddItem(Americans);
		E01.AddItem(Russians);
		Entries[0].MapCount = 2;
		Entries[0].Maps = Maps0;
		Entries[0].Players.AddItem(&P00);
		Entries[0].Players.AddItem(&P01);
		Entries[0].Enemies.AddItem(&E00);
		Entries[0].Enemies.AddItem(&E01);
		Entries[1].Index = 1;
		Entries[1].MapCount = 1;
		Entries[1].Maps = Maps1;
		Entries[1].Players.AddItem(&P10);
		Entries[1].Enemies.AddItem(&E10);
		CoopCampaignINIClass & list = CoopCampaignINIClass::Instance;
		list.Entries = Entries;
		list.Count = 2;
		list.Loaded = true;

		char const * const ids[3] = {"Americans", "Russians", "Germans"};
		WideChar const * const names[3] = {AmericaName, RussiaName, GermanyName};
		for (int i = 0; i < 3; ++i) {
			Countries[i] = new HouseTypeClass();
			std::strcpy(Countries[i]->ID, ids[i]);
			Countries[i]->UIName = names[i];
			HouseTypeClass::Array.AddItem(Countries[i]);
		}
	}
	~Book()
	{
		CoopCampaignINIClass & list = CoopCampaignINIClass::Instance;
		list.Entries = nullptr;
		list.Count = 0;
		list.Loaded = false;
		for (int i = 2; i >= 0; --i) {
			delete Countries[i]; // each leaves Array
		}
	}
	Book(Book const &) = delete;
	Book & operator=(Book const &) = delete;

	char Americans[16] = "Americans";
	char Russians[16] = "Russians";
	char Germans[16] = "Germans";
	char Narnia[16] = "Narnia";
	CoopCampaignINIClass::MapNames Maps0[2] = {};
	CoopCampaignINIClass::MapNames Maps1[1] = {};
	DynamicVectorClass<char *> P00, P01, E00, E01, P10, E10;
	CoopCampaignINIClass::Entry Entries[2];
	HouseTypeClass * Countries[3] = {};
};

// A campaign set to `index` at map `map` (of `count`), without names.
void Set(CoopCampaignClass & campaign, int index, int map, int count)
{
	campaign.IsSet = true;
	campaign.CampaignIndex = index;
	campaign.MapIndex = map;
	campaign.MapCount = count;
}

WideWstring const ModeName(u"Co-op");
WideWstring const ModeTip(u"tip");
Wstring const ModeINI("MPCOOP.INI");
Wstring const ModeFilter("cooperative");

// --- 0x5C1470, 0x5C1640, 0x5C18A0 ------------------------------------------------

int ScoresGone = 0;

struct Score : CampaignScoreClass
{
	~Score() override { ++ScoresGone; }
};

void TestLife()
{
	Book book;
	Coop mode(ModeName, ModeTip, ModeINI, ModeFilter, true, 7);
	bool sets = mode.Campaigns.Count == 2;
	for (int i = 0; sets && i < 2; ++i) {
		CoopCampaignClass const * const campaign = mode.Campaigns.Items[i];
		sets = campaign != nullptr && campaign->IsSet && campaign->CampaignIndex == i && campaign->MapIndex == 0
			&& campaign->MapCount == book.Entries[i].MapCount;
	}
	Check("construct: a campaign per campaign of the file, each set", sets);
	Check("construct: names, index, no computer players", mode.MPModeIndex == 7 && !mode.AIAllowed
		&& std::u16string(mode.UIName.PeekBuffer()) == u"Co-op");
	Check("construct: the fields", mode.Campaign == nullptr && mode.ScoreScreen == nullptr && mode.CampaignChoice == 0
		&& mode.Unknown_340 && !mode.ProgressLoaded && !mode.SavedGameListed && mode.ChosenCampaign == 0
		&& !mode.unknown_4 && mode.Nodes.Count == 0 && mode.Sides[7].Count == 0 && mode.Colors[0].CapacityIncrement == 10
		&& mode.Campaigns.CapacityIncrement == 10);

	// Slot 4: the list made afresh, its capacity kept.
	CoopCampaignClass * const first = mode.Campaigns.Items[0];
	int const capacity = mode.Campaigns.Capacity;
	first->CampaignIndex = 9; // the old campaigns go
	CoopCampaignINIClass::Instance.Count = 1;
	Check("slot 4: true", mode.vt_entry_10());
	Check("slot 4: one campaign per campaign, the capacity kept", mode.Campaigns.Count == 1
		&& mode.Campaigns.Capacity == capacity && mode.Campaigns.Items[0]->CampaignIndex == 0);
	CoopCampaignINIClass::Instance.Count = 0;
	Check("slot 4: none", mode.vt_entry_10() && mode.Campaigns.Count == 0 && mode.Campaigns.Capacity == capacity);
	CoopCampaignINIClass::Instance.Count = 2;

	// The destructor: the campaigns, the saved nodes and the score screen go.
	Coop * const heap = new Coop(ModeName, ModeTip, ModeINI, ModeFilter, false, 3);
	heap->Campaign = new CoopCampaignClass;
	heap->Nodes.AddItem(new NodeNameType());
	heap->Nodes.AddItem(new NodeNameType());
	heap->ScoreScreen = new Score;
	ScoresGone = 0;
	delete heap;
	Check("destroy: the score screen deleted", ScoresGone == 1);
}

// --- 0x5C17B0, 0x5C1FA0 ------------------------------------------------------------

void TestHouses()
{
	Book book;
	Coop mode;
	// Campaign 0, no campaign: map 0, one house (Americans, 0).
	Check("slot 7: map 0, its house", mode.vt_entry_1C(0));
	Check("slot 7: map 0, another", !mode.vt_entry_1C(1));
	Check("slot 7: map 0, random needs two houses", !mode.vt_entry_1C(static_cast<unsigned>(-2)));
	Check("slot 7: -3 always", mode.vt_entry_1C(static_cast<unsigned>(-3)));
	Check("slot 10: map 0, its one house", mode.vt_entry_28() == 0);
	CoopCampaignClass campaign;
	mode.Campaign = &campaign;
	// A campaign not set: map 0 too.
	Check("slot 10: a campaign not set, map 0", mode.vt_entry_28() == 0);
	Set(campaign, 0, 1, 2);
	Check("slot 7: map 1, random", mode.vt_entry_1C(static_cast<unsigned>(-2)));
	Check("slot 7: map 1, Germans", mode.vt_entry_1C(2) && mode.vt_entry_1C(1) && !mode.vt_entry_1C(0));
	Check("slot 10: map 1, several", mode.vt_entry_28() == -2);
	// Past the maps: anything goes, random.
	campaign.MapIndex = 2;
	Check("slot 7: past the maps", mode.vt_entry_1C(5));
	Check("slot 10: past the maps", mode.vt_entry_28() == -2);
	// Map -1: the executable reads the word before the entry's lists as
	// the map's houses; with the fix it is past the maps.
	if constexpr (Fixes::Enabled) {
		campaign.MapIndex = -1;
		Check("slot 7: map -1 as past (fix)", mode.vt_entry_1C(5) && mode.vt_entry_28() == -2);
	}
	// Campaign 1: a map without houses.
	campaign.MapIndex = 0;
	mode.CampaignChoice = 1;
	Check("slot 7: no houses", !mode.vt_entry_1C(0) && !mode.vt_entry_1C(static_cast<unsigned>(-2))
		&& mode.vt_entry_1C(static_cast<unsigned>(-3)));
	Check("slot 10: no houses", mode.vt_entry_28() == -2);
	// No such campaign.
	mode.CampaignChoice = 5;
	Check("slot 7: no entry", mode.vt_entry_1C(1));
	Check("slot 10: no entry", mode.vt_entry_28() == -2);
	mode.Campaign = nullptr;
}

// --- 0x5C34F0, 0x5C35F0 ------------------------------------------------------------

void TestRandomHouses()
{
	Book book;
	Coop mode;
	// Campaign 0, map 0: Americans only, enemy Germans only, whatever the
	// draws. (Without a campaign the executable asks a null one its index;
	// with the fix it is campaign 0's map 0.)
	CoopCampaignClass first;
	Set(first, 0, 0, 2);
	mode.Campaign = &first;
	bool always = true;
	for (int i = 0; i < 20; ++i) {
		always = always && mode.RandomHumanCountryIndex() == 0 && mode.RandomAICountryIndex() == 2;
	}
	Check("slots 27, 28: the map's one house", always);
	if constexpr (Fixes::Enabled) {
		mode.Campaign = nullptr;
		always = true;
		for (int i = 0; i < 20; ++i) {
			always = always && mode.RandomHumanCountryIndex() == 0 && mode.RandomAICountryIndex() == 2;
		}
		Check("slots 27, 28: no campaign, campaign 0's map 0 (fix)", always);
	}
	// Map 1: players Russians or Germans (Narnia is none), enemies Americans
	// or Russians; the draws are the scenario's.
	CoopCampaignClass campaign;
	Set(campaign, 0, 1, 2);
	mode.Campaign = &campaign;
	bool human = true;
	bool ai = true;
	for (int i = 0; i < 40; ++i) {
		int const h = mode.RandomHumanCountryIndex();
		int const a = mode.RandomAICountryIndex();
		human = human && (h == 1 || h == 2);
		ai = ai && (a == 0 || a == 1);
	}
	Check("slots 27, 28: map 1's houses", human && ai);
	// The campaign's index picks the entry, not CampaignChoice: campaign 1's
	// map has no houses (the executable draws forever; with the fix 0
	// after 0x1000 draws).
	if constexpr (Fixes::Enabled) {
		Set(campaign, 1, 0, 1);
		Check("slots 27, 28: no house to draw (fix)", mode.RandomHumanCountryIndex() == 0
			&& mode.RandomAICountryIndex() == 0);
	}
	// Past the maps, no entry: 0.
	Set(campaign, 0, 2, 2);
	Check("slots 27, 28: past the maps", mode.RandomHumanCountryIndex() == 0 && mode.RandomAICountryIndex() == 0);
	Set(campaign, 6, 0, 2);
	Check("slots 27, 28: no entry", mode.RandomHumanCountryIndex() == 0 && mode.RandomAICountryIndex() == 0);
	mode.Campaign = nullptr;
}

// --- 0x5C1CC0 ------------------------------------------------------------------------

void TestFirstMap()
{
	Book book;
	Coop mode;
	MultiMission other;
	MultiMission coop;
	std::strcpy(other.FileName, "other.map");
	std::strcpy(coop.FileName, "COOPA1_big.map");
	DynamicVectorClass<MultiMission *> & maps = SessionClass::Instance.MultiMission;
	maps.AddItem(&other);
	maps.AddItem(&coop);
	Check("slot 17: the map that starts with campaign 0's first", mode.FirstValidMapIndex() == 1);
	Check("slot 17: a campaign made and set to 0", mode.Campaign != nullptr && mode.Campaign->IsSet
		&& mode.Campaign->CampaignIndex == 0);
	// None: the campaigns made afresh (slot 4), -1.
	std::strcpy(coop.FileName, "coopb1.map");
	mode.Campaigns.Clear();
	CoopCampaignClass * const kept = mode.Campaign;
	Check("slot 17: none, -1", mode.FirstValidMapIndex() == -1);
	Check("slot 17: none, the list made afresh, the campaign kept", mode.Campaigns.Count == 2 && mode.Campaign == kept);
	// No campaigns: -1, no campaign made.
	Coop empty;
	CoopCampaignINIClass::Instance.Count = 0;
	Check("slot 17: no campaigns", empty.FirstValidMapIndex() == -1 && empty.Campaign == nullptr);
	CoopCampaignINIClass::Instance.Count = 2;
	maps.Clear();
}

// --- 0x5C2040, 0x5C2100 -------------------------------------------------------------

void TestHostLines()
{
	Book book;
	Coop mode;
	mode.Unknown_340 = false;
	DynamicVectorClass<int> choices;
	choices.AddItem(1);
	choices.AddItem(2);
	char two[] = "Bo";
	char one[] = "Al";
	// No campaign: one made (MakeCampaign), the flag raised, the campaign
	// set to the choices with the names.
	Check("slot 22: true", mode.vt_entry_58(0, choices, two, one));
	CoopCampaignClass * campaign = mode.Campaign;
	Check("slot 22: the campaign set", campaign != nullptr && campaign->IsSet && campaign->CampaignIndex == 0
		&& campaign->MapCount == 2 && campaign->MapIndex == 0 && std::string(campaign->Player1Name) == "Al"
		&& std::string(campaign->Player2Name) == "Bo" && mode.CampaignChoice == 0 && mode.Unknown_340);
	Check("slot 22: the list untouched", choices.Count == 2 && choices.Items[0] == 1);
	// The same campaign: the flag left down.
	mode.Unknown_340 = false;
	Check("slot 22: the same campaign", mode.vt_entry_58(0, choices, two, one) && !mode.Unknown_340);
	// Another (campaign 1 has one map: SetCampaignInfo answers false, the
	// choice is taken all the same).
	Check("slot 22: another campaign", mode.vt_entry_58(1, choices, two, one) && mode.Unknown_340
		&& mode.CampaignChoice == 1);

	// Slot 23: the scores added at map 1.
	mode.CampaignChoice = 0;
	Set(*campaign, 0, 0, 2);
	CampaignScoreType scores[2];
	scores[0].Kills[0] = 3;
	scores[1].Kills[0] = 4;
	mode.Unknown_340 = false;
	Dialogs(false, false, 0);
	Check("slot 23: true", mode.vt_entry_5C(1, 77, scores));
	Check("slot 23: the campaign's map, time and scores", campaign->MapIndex == 1 && campaign->Unknown68 == 77
		&& campaign->Scores[0] == 3 && campaign->Scores[1] == 4);
	Check("slot 23: no lobby, the flag left", !mode.Unknown_340);
	// The same map with the flag up and the lobby open: the lobby
	// refreshed, the flag lowered.
	mode.Unknown_340 = true;
	Dialogs(true, false, 0xC2);
	SessionClass::Instance.ScenarioMaxPlayers = 0;
	Reset_Log();
	Check("slot 23: the same map", mode.vt_entry_5C(1, 78, scores) && !mode.Unknown_340);
	Check("slot 23: the lobby refreshed (its controls shown)", Asked(0x732) && Asked(0x78C));
	// Another map, the flag down: refreshed as well.
	Reset_Log();
	Check("slot 23: back at map 0", mode.vt_entry_5C(0, 1, scores) && Asked(0x732));
	// Past the maps: AddScores' false (the lobby refreshed: the map
	// differs).
	Reset_Log();
	Check("slot 23: past the maps", !mode.vt_entry_5C(5, 1, scores) && campaign->MapIndex == 0);
	Dialogs(false, false, 0);
	Reset_Log();
	mode.Campaign = nullptr;
	delete campaign;
	Check("slot 23: no campaign", !mode.vt_entry_5C(0, 1, scores));
}

// --- 0x5C2A60, 0x5C2710 --------------------------------------------------------------

std::vector<int> Items(DynamicVectorClass<int> const & list)
{
	return std::vector<int>(list.Items, list.Items + list.Count);
}

struct Chat : W19nFakeChat
{
	long OPENYR_SYSTEM_CALL RequestPublicGameOptions(char * options) override
	{
		Options.push_back(options);
		return 0;
	}
	std::vector<std::string> Options;
};

void TestComputerLines()
{
	Book book;
	Scripted mode;
	// Slot 29: other digits, no count: nothing.
	mode.Sides[3].AddItem(99);
	char other[] = "1,5,6";
	mode.vt_entry_74(2, other);
	char zero[] = "0,5,6";
	mode.vt_entry_74(1, zero);
	char empty[] = "";
	mode.vt_entry_74(1, empty);
	Check("slot 29: nothing", mode.Sides[3].Count == 1 && mode.Sides[0].Count == 0);
	// One map: row 0 (5, 6), row 1 (7, missing), the others missing.
	char line[] = "1,5,6,7";
	mode.vt_entry_74(1, line);
	Check("slot 29: rows 0 and 1", Items(mode.Sides[0]) == std::vector<int>{5} && Items(mode.Colors[0]) == std::vector<int>{6}
		&& Items(mode.Sides[1]) == std::vector<int>{7} && Items(mode.Colors[1]) == std::vector<int>{-1});
	Check("slot 29: the lists emptied first, the rest -1", Items(mode.Sides[3]) == std::vector<int>{-1}
		&& Items(mode.Colors[7]) == std::vector<int>{-1});
	// Two maps.
	char two[] = "2,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32";
	mode.vt_entry_74(1, two);
	Check("slot 29: two maps", Items(mode.Sides[0]) == (std::vector<int>{1, 17}) && Items(mode.Colors[0]) == (std::vector<int>{2, 18})
		&& Items(mode.Sides[7]) == (std::vector<int>{15, 31}) && Items(mode.Colors[7]) == (std::vector<int>{16, 32}));

	// Slot 25: two lobby players (colours 3 and 5), campaign 0's two maps.
	NodeNameType al{};
	NodeNameType bo{};
	al.SetColor(3);
	bo.SetColor(5);
	NodeNameType::Array.AddItem(&al);
	NodeNameType::Array.AddItem(&bo);
	Chat chat;
	WOL::Chat = &chat;
	Check("slot 25: true", mode.vt_entry_64());
	WOL::Chat = nullptr;
	Check("slot 25: the players' houses through slot 27, the others' through slot 28",
		Items(mode.Sides[0]) == (std::vector<int>{20, 22}) && Items(mode.Sides[1]) == (std::vector<int>{21, 23})
		&& Items(mode.Sides[2]) == (std::vector<int>{40, 46}) && Items(mode.Sides[7]) == (std::vector<int>{45, 51}));
	bool colours = Items(mode.Colors[0]) == (std::vector<int>{3, 3}) && Items(mode.Colors[1]) == (std::vector<int>{5, 5});
	for (int map = 0; colours && map < 2; ++map) {
		// The computer rows' colours: each 0 to 7, none another row's.
		std::vector<int> used{3, 5};
		for (int row = 2; colours && row < 8; ++row) {
			int const colour = mode.Colors[row].Count == 2 ? mode.Colors[row].Items[map] : -9;
			for (int const taken : used) {
				colours = colours && colour != taken;
			}
			colours = colours && colour >= 0 && colour <= 7;
			used.push_back(colour);
		}
	}
	Check("slot 25: the players' colours, free ones for the others", colours);
	std::string expected = "C1,2";
	for (int map = 0; map < 2; ++map) {
		for (int row = 0; row < 8; ++row) {
			expected += "," + std::to_string(mode.Sides[row].Items[map]) + "," + std::to_string(mode.Colors[row].Items[map]);
		}
	}
	Check("slot 25: the line sent", chat.Options.size() == 1 && chat.Options[0] == expected);
	// Campaign 1's one map; no players: every row a computer's.
	NodeNameType::Array.Clear();
	mode.CampaignChoice = 1;
	WOL::Chat = &chat;
	Check("slot 25: campaign 1", mode.vt_entry_64() && mode.Sides[0].Count == 1 && mode.Sides[0].Items[0] == 52
		&& chat.Options.size() == 2 && chat.Options[1].rfind("C1,1,52,", 0) == 0);
	// No entry: the executable reads the map count through null; with the
	// fix no maps.
	if constexpr (Fixes::Enabled) {
		mode.CampaignChoice = 4;
		Check("slot 25: no entry (fix)", mode.vt_entry_64() && chat.Options.size() == 3 && chat.Options[2] == "C1,0"
			&& mode.Sides[0].Count == 0);
	}
	WOL::Chat = nullptr;
}

// --- 0x5C30C0 -------------------------------------------------------------------------

void WriteText(char const * name, char const * text)
{
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(text, static_cast<int>(std::strlen(text)));
	file.Close();
}

void TestComputerPlayers()
{
	Book book;
	Coop mode;
	WriteText("w22m_coop4.map", "[RandomMap]\nNumPlayers=4\n");
	MultiMission map;
	std::strcpy(map.FileName, "w22m_coop4.map");
	SessionClass & session = SessionClass::Instance;
	session.MultiMission.AddItem(&map);
	session.Config.ScenarioIndex = 0;
	ScenarioClass & scenario = *ScenarioClass::Instance;
	AISlotsStruct & slots = session.Config.AISlots;
	for (int i = 0; i < 8; ++i) {
		slots.Difficulties[i] = slots.Countries[i] = slots.Colors[i] = slots.Starts[i] = slots.Allies[i] = 9;
	}
	// Four players, two human spots: two computer players from slot 2.
	scenario.NumCoopHumanStartSpots = 2;
	GameOptionsClass::Instance.CampDifficulty = 0;
	session.Config.AIPlayers = 0;
	Check("slot 26: true", mode.vt_entry_68());
	Check("slot 26: two computer players", session.Config.AIPlayers == 2);
	Check("slot 26: slots 2 and 3, difficulty 2 for campaign difficulty 0", slots.Difficulties[2] == 2
		&& slots.Difficulties[3] == 2 && slots.Countries[3] == -2 && slots.Colors[2] == -2 && slots.Starts[2] == -2
		&& slots.Allies[3] == -2);
	Check("slot 26: the later slots emptied, the earlier untouched", slots.Difficulties[4] == -1 && slots.Allies[7] == -1
		&& slots.Countries[5] == -1 && slots.Difficulties[1] == 9);
	GameOptionsClass::Instance.CampDifficulty = 1;
	scenario.NumCoopHumanStartSpots = 3;
	Check("slot 26: difficulty 1 gives 1", mode.vt_entry_68() && slots.Difficulties[3] == 1 && slots.Difficulties[4] == -1
		&& session.Config.AIPlayers == 1);
	GameOptionsClass::Instance.CampDifficulty = 2;
	scenario.NumCoopHumanStartSpots = 1;
	Check("slot 26: difficulty 2 gives 0", mode.vt_entry_68() && slots.Difficulties[1] == 0 && slots.Difficulties[3] == 0
		&& slots.Difficulties[4] == -1);
	// As many spots as players: false, nothing set.
	scenario.NumCoopHumanStartSpots = 4;
	session.Config.AIPlayers = 0;
	Check("slot 26: none to add", !mode.vt_entry_68() && session.Config.AIPlayers == 0);
	// The count is set before the entry is asked; no entry: false.
	scenario.NumCoopHumanStartSpots = 2;
	mode.CampaignChoice = 3;
	Check("slot 26: no entry, the count set", !mode.vt_entry_68() && session.Config.AIPlayers == 2);
	mode.CampaignChoice = 0;
	CoopCampaignClass campaign;
	Set(campaign, 0, 2, 2);
	mode.Campaign = &campaign;
	Check("slot 26: past the enemy lists", !mode.vt_entry_68());
	mode.Campaign = nullptr;
	session.MultiMission.Clear();
	RawFileClass("w22m_coop4.map").DeleteFile();
}

// --- 0x5C2D00, 0x5C2DE0 ---------------------------------------------------------------

void TestStartPoints()
{
	ScenarioClass & scenario = *ScenarioClass::Instance;
	HouseClass ** const items = HouseClass::ArrayItems;
	int const count = HouseClass::ArrayCount;
	HouseClass::ArrayCount = 0; // no human houses: the free points from the human spots on
	scenario.NumCoopHumanStartSpots = 2;
	for (int k = 0; k < 16; ++k) {
		scenario.HouseIndices[k] = -1;
	}
	DynamicVectorClass<CellStruct> cells;
	for (short i = 0; i < 4; ++i) {
		cells.AddItem(CellStruct{static_cast<short>(10 + i), static_cast<short>(20 + i)});
	}
	unsigned char taken[16] = {};
	taken[2] = 1;
	Check("0x5C2D00: the first free point from the spots on", MPCooperativeClass::Pick_Start_Point(5, &cells, taken) == 3
		&& taken[3] == 1 && scenario.HouseIndices[3] == 5);
	// Every point taken: the count (quirk kept), marked past the list.
	Coop mode;
	CellStruct cell{0, 0};
	CellStruct * const answer = mode.AssignStartingPositionsToHouse(&cell, 6, &cells, taken);
	// The executable reads the cell past the list (inside the vector's
	// storage here, a value never written); with the fix the last cell.
	Check("slot 49: past the list", answer == &cell && taken[4] == 1 && scenario.HouseIndices[4] == 6);
	if constexpr (Fixes::Enabled) {
		Check("slot 49: past the list, the last cell (fix)", cell.X == 13 && cell.Y == 23);
	}
	// A free point after the spots.
	taken[3] = 0;
	Check("slot 49: the free cell", mode.AssignStartingPositionsToHouse(&cell, 7, &cells, taken) == &cell
		&& cell.X == 13 && cell.Y == 23 && scenario.HouseIndices[3] == 7);
	taken[3] = 0;
	taken[2] = 0;
	Check("slot 49: the first spot's cell", mode.AssignStartingPositionsToHouse(&cell, 1, &cells, taken) == &cell
		&& cell.X == 12 && cell.Y == 22 && scenario.HouseIndices[2] == 1);
	HouseClass::ArrayItems = items;
	HouseClass::ArrayCount = count;
	for (int k = 0; k < 16; ++k) {
		scenario.HouseIndices[k] = 0;
	}
	scenario.NumCoopHumanStartSpots = 0;
}

// --- 0x5C21D0 ----------------------------------------------------------------------------

std::vector<std::string> Bar(bool show)
{
	return {
		Line("post", {0x732, 0x4AC, 0, 0}),
		Line("post", {0x732, 0x406, 1, 0x20000}),
		Line("post", {0x732, 0x405, 1, GameOptionsClass::Instance.CampDifficulty}),
		Line("show", {0x732, show ? 5 : 0}),
		Line("enable", {0x732, NetShare::IsHandleNetworkName() ? 1 : 0}),
		Line("inval", {0x732, 1}),
		Line("show", {0x78E, show ? 5 : 0}),
		Line("show", {0x78D, show ? 5 : 0}),
		Line("show", {0x78C, show ? 5 : 0}),
	};
}

std::vector<std::string> Joined(std::vector<std::string> first, std::vector<std::string> const & second)
{
	first.insert(first.end(), second.begin(), second.end());
	return first;
}

void TestCampaignControls()
{
	Coop mode;
	GameOptionsClass::Instance.CampDifficulty = 1;
	// No campaign: the bar and the three controls; the rows from 2 hidden.
	Reset_Log();
	mode.Show_Campaign_Controls(Lobby, true);
	Check("controls: no campaign", Log == Bar(true));
	Check("controls: the rows from 2 hidden first", Asked(0x513) && !Asked(0x6A1) && AskedIds.front() != 0x72F);
	Reset_Log();
	mode.Show_Campaign_Controls(Lobby, false);
	Check("controls: hidden", Log == Bar(false) && !Asked(0x513));
	// A set campaign: its description first ("NAME:COOPDESC" campaign + 1,
	// map + 1).
	CoopCampaignClass campaign;
	Set(campaign, 2, 0, 3);
	mode.Campaign = &campaign;
	long long const text = Pointer(StringTable::LoadString("NAME:COOPDESC31", nullptr, "x", 0));
	Reset_Log();
	mode.Show_Campaign_Controls(Lobby, true);
	Check("controls: the description", Log == Joined({Line("send", {0x72F, 0x4B2, 0, text}), Line("show", {0x72F, 5}),
		Line("inval", {0x72F, 0})}, Bar(true)));
	// No description control: nothing more.
	Missing72F = true;
	Reset_Log();
	mode.Show_Campaign_Controls(Lobby, true);
	Check("controls: no description control, nothing more", Log.empty() && Asked(0x72F) && !Asked(0x732));
	Missing72F = false;
	// A campaign not set: no description.
	campaign.IsSet = false;
	Reset_Log();
	mode.Show_Campaign_Controls(Lobby, true);
	Check("controls: a campaign not set", Log == Bar(true));
	mode.Campaign = nullptr;
}

// --- 0x5C23B0, 0x5C2640 -----------------------------------------------------------------

void TestSideCombo()
{
	Book book;
	Coop mode;
	Reset_Log();
	mode.Fill_Side_Combo(Lobby, 0x6A1);
	long long const america = Pointer(AmericaName);
	Check("side combo: map 0's house", Log == (std::vector<std::string>{Line("show", {0x6A1, 0}),
		Line("send", {0x6A1, 0x14B, 0, 0}), Line("send", {0x6A1, 0x4C2, 0, america}), Line("send", {0x6A1, 0x151, 0, 0}),
		Line("send", {0x6A1, 0x14E, 0, 0}), Line("show", {0x6A1, 5})}));
	CoopCampaignClass campaign;
	Set(campaign, 0, 1, 2);
	mode.Campaign = &campaign;
	long long const random = Pointer(StringTable::LoadString("GUI:Random", nullptr, "x", 0));
	Reset_Log();
	mode.Fill_Side_Combo(Lobby, 0x510);
	Check("side combo: map 1, random first, Narnia passed over", Log == (std::vector<std::string>{Line("show", {0x510, 0}),
		Line("send", {0x510, 0x14B, 0, 0}), Line("send", {0x510, 0x4C2, 0, random}), Line("send", {0x510, 0x151, 0, -2}),
		Line("send", {0x510, 0x4C2, 0, Pointer(RussiaName)}), Line("send", {0x510, 0x151, 1, 1}),
		Line("send", {0x510, 0x4C2, 0, Pointer(GermanyName)}), Line("send", {0x510, 0x151, 2, 2}),
		Line("send", {0x510, 0x14E, 0, 0}), Line("show", {0x510, 5})}));
	// Past the maps, no entry: hidden and emptied only.
	campaign.MapIndex = 2;
	Reset_Log();
	mode.Fill_Side_Combo(Lobby, 0x510);
	Check("side combo: past the maps", Log == (std::vector<std::string>{Line("show", {0x510, 0}),
		Line("send", {0x510, 0x14B, 0, 0})}));
	mode.CampaignChoice = 7;
	Reset_Log();
	mode.Fill_Side_Combo(Lobby, 0x510);
	Check("side combo: no entry", Log.size() == 2);
	mode.CampaignChoice = 0;
	mode.Campaign = nullptr;

	// Slot 14: each lobby player's row, then the controls.
	NodeNameType al{};
	NodeNameType bo{};
	NodeNameType::Array.AddItem(&al);
	NodeNameType::Array.AddItem(&bo);
	Reset_Log();
	mode.vt_entry_38(Lobby);
	std::vector<std::string> const rows{Line("show", {0x6A1, 0}), Line("send", {0x6A1, 0x14B, 0, 0}),
		Line("send", {0x6A1, 0x4C2, 0, america}), Line("send", {0x6A1, 0x151, 0, 0}), Line("send", {0x6A1, 0x14E, 0, 0}),
		Line("show", {0x6A1, 5}), Line("show", {0x510, 0}), Line("send", {0x510, 0x14B, 0, 0}),
		Line("send", {0x510, 0x4C2, 0, america}), Line("send", {0x510, 0x151, 1, 0}), Line("send", {0x510, 0x14E, 0, 0}),
		Line("show", {0x510, 5})};
	Check("slot 14: the rows' combos, then the controls", Log == Joined(rows, Bar(true)));
	Reset_Log();
	mode.vt_entry_38(nullptr);
	Check("slot 14: no dialog", Log.empty() && AskedIds.empty());
	NodeNameType::Array.Clear();

	// No countries: nothing at all.
	HouseTypeClass ** const types = HouseTypeClass::Array.Items;
	int const typeCount = HouseTypeClass::Array.Count;
	HouseTypeClass::Array.Count = 0;
	Reset_Log();
	mode.Fill_Side_Combo(Lobby, 0x6A1);
	Check("side combo: no countries", Log.empty() && AskedIds.empty());
	HouseTypeClass::Array.Items = types;
	HouseTypeClass::Array.Count = typeCount;
}

// --- 0x5C2500, 0x5C2CB0, 0x5C3F30 --------------------------------------------------------

void TestRefresh()
{
	Book book;
	Coop mode;
	SessionClass & session = SessionClass::Instance;
	NodeNameType row0{};
	NodeNameType row1{};
	row0.SetCountry(4);
	row1.SetCountry(4);
	session.PlayerRowNodes[0] = &row0;
	session.PlayerRowNodes[1] = &row1;
	session.ScenarioMaxPlayers = 2;
	Dialogs(true, false, 0xC2);
	Reset_Log();
	mode.Refresh_Lobby(nullptr);
	Check("refresh: no dialog", Log.empty() && AskedIds.empty());
	// Map 0's one house for each row's player.
	mode.Refresh_Lobby(Lobby);
	Check("refresh: the rows' players get the house", row0.GetCountry() == 0 && row0.Country == 0
		&& row1.GetCountry() == 0);
	// An empty row: the executable sets a null node's country; with the
	// fix it is passed over.
	if constexpr (Fixes::Enabled) {
		session.PlayerRowNodes[1] = nullptr;
		row0.SetCountry(4);
		mode.Refresh_Lobby(Lobby);
		Check("refresh: an empty row passed over (fix)", row0.GetCountry() == 0);
		session.PlayerRowNodes[1] = &row1;
	}
	Check("refresh: both rows' combos, rows from 2 hidden, the controls shown", Asked(0x6A1) && Asked(0x510)
		&& Asked(0x513) && Asked(0x732));
	// Map 1: random.
	CoopCampaignClass campaign;
	Set(campaign, 0, 1, 2);
	mode.Campaign = &campaign;
	mode.Refresh_Lobby(Lobby);
	Check("refresh: random", row0.GetCountry() == -2);
	// Past the maps: nothing.
	campaign.MapIndex = 3;
	row0.SetCountry(4);
	Reset_Log();
	mode.Refresh_Lobby(Lobby);
	Check("refresh: past the maps", row0.GetCountry() == 4 && Log.empty());
	mode.Campaign = nullptr;
	session.PlayerRowNodes[0] = nullptr;
	session.PlayerRowNodes[1] = nullptr;
	session.ScenarioMaxPlayers = 0;

	// Slot 31: the lobby's controls, else dialog 0xBC6's.
	Reset_Log();
	Check("slot 31: true", mode.UnfixAlliances());
	Check("slot 31: the lobby", Log == Bar(true));
	Dialogs(false, true, 0xBC6);
	Reset_Log();
	Check("slot 31: dialog 0xBC6", mode.UnfixAlliances() && Log == Bar(true));
	Dialogs(false, false, 0);
	Reset_Log();
	Check("slot 31: none", mode.UnfixAlliances() && Log.empty());

	// Slot 39: every player his own team (no lobby).
	NodeNameType al{};
	NodeNameType bo{};
	al.SpectatorFlag = 7;
	bo.SpectatorFlag = 0xFFFFFFFFu;
	NodeNameType::Array.AddItem(&al);
	NodeNameType::Array.AddItem(&bo);
	mode.vt_entry_9C();
	Check("slot 39: the players' flags", al.SpectatorFlag == 0 && bo.SpectatorFlag == 1 && Log.empty());
	NodeNameType::Array.Clear();
}

// --- 0x5C1DC0 ----------------------------------------------------------------------------

void TestTakeMap()
{
	Book book;
	Scripted mode(ModeName, ModeTip, ModeINI, ModeFilter, false, 0);
	NodeNameType al{};
	NodeNameType bo{};
	al.Name[0] = u'A';
	bo.Name[0] = u'B';
	al.SetCountry(1);
	bo.SetCountry(2);
	NodeNameType::Array.AddItem(&al);
	NodeNameType::Array.AddItem(&bo);
	Dialogs(false, false, 0x6B);
	Check("slot 6: no campaign", !mode.vt_entry_18());
	// Item 1 of the map list with dialog 0x6B on top: campaign 1 taken from
	// the list, a fresh one in its place.
	mode.Campaign = new CoopCampaignClass;
	CoopCampaignClass * const listed = mode.Campaigns.Items[1];
	ListSelection = 1;
	Check("slot 6: true", mode.vt_entry_18());
	Check("slot 6: the list's campaign taken", mode.Campaign == listed && mode.Campaigns.Items[1] != listed
		&& mode.Campaigns.Items[1]->IsSet && mode.Campaigns.Items[1]->CampaignIndex == 1 && mode.ChosenCampaign == 1);
	Check("slot 6: the players named", std::string(listed->Player1Name) == "A" && std::string(listed->Player2Name) == "B");
	// CampaignChoice is still 0: campaign 0's entry at the campaign's map
	// (0): one house. Each player's country asked (slot 7) and, turned
	// down, set to it.
	Check("slot 6: slot 7 asked", mode.Asked == (std::vector<int>{1, 2}));
	Check("slot 6: the house given", al.GetCountry() == 0 && bo.GetCountry() == 0);
	// Allowed: left alone.
	mode.Allow = true;
	al.SetCountry(1);
	mode.Asked.clear();
	Check("slot 6: allowed", mode.vt_entry_18() && al.GetCountry() == 1 && mode.Asked.size() == 2);
	// Another dialog on top: the campaign kept.
	Dialogs(false, false, 0xC2);
	CoopCampaignClass * const current = mode.Campaign;
	Check("slot 6: not dialog 0x6B", mode.vt_entry_18() && mode.Campaign == current);
	// The saved game (an item past the campaigns): no save here, false.
	ListSelection = 2;
	Check("slot 6: no saved progress", !mode.vt_entry_18() && !mode.ProgressLoaded);
	// No entry: false.
	ListSelection = 0;
	mode.CampaignChoice = 6;
	Check("slot 6: no entry", !mode.vt_entry_18());
	NodeNameType::Array.Clear();
	Dialogs(false, false, 0);
}

// --- 0x5C1A10 ----------------------------------------------------------------------------

void TestChooseCampaign()
{
	Book book;
	Coop mode;
	MultiMission first;
	MultiMission coop;
	std::strcpy(first.FileName, "first.map");
	std::strcpy(coop.FileName, "coopa1.map");
	SessionClass & session = SessionClass::Instance;
	session.MultiMission.AddItem(&first);
	session.MultiMission.AddItem(&coop);
	session.Config.ScenarioIndex = 1;
	NetShare::ObserverRow = 3;
	Chat chat;
	WOL::Chat = &chat;
	Dialogs(false, false, 0);
	mode.Unknown_340 = false;
	mode.CampaignChoice = 1;
	// No campaign: one made for the campaign whose first map is the chosen
	// one (campaign 0).
	mode.vt_entry_20();
	Check("slot 8: the observer slot sent", NetShare::ObserverRow == -1 && chat.Options.size() == 1
		&& chat.Options[0] == "O8");
	Check("slot 8: the campaign", mode.Campaign != nullptr && mode.Campaign->IsSet && mode.Campaign->CampaignIndex == 0
		&& mode.CampaignChoice == 0 && mode.Unknown_340 && session.Config.ScenarioIndex == 1);
	// The lobby open, dialog 0x6B on top, the same campaign: kept and named
	// (empty names without two players); the lobby refreshed.
	CoopCampaignClass * const kept = mode.Campaign;
	std::strcpy(kept->Player1Name, "X");
	Dialogs(true, false, 0x6B);
	Reset_Log();
	mode.vt_entry_20();
	Check("slot 8: kept and named", mode.Campaign == kept && kept->Player1Name[0] == 0);
	Check("slot 8: the lobby's controls", Asked(0x732) && Asked(0x6A1));
	// Another dialog on top: the campaign made again.
	Dialogs(true, false, 0xC2);
	kept->CampaignIndex = 1;
	mode.vt_entry_20();
	Check("slot 8: made again", mode.Campaign != nullptr && mode.Campaign->CampaignIndex == 0);
	WOL::Chat = nullptr;
	Dialogs(false, false, 0);
	session.MultiMission.Clear();
	session.Config.ScenarioIndex = 0;
	NetShare::ObserverRow = -1;
}

// --- 0x5C3F80, 0x5C4110 ------------------------------------------------------------------

void TestSavedGame()
{
	Book book;
	Coop mode;
	Dialogs(true, false, 0x6B);
	UI::TopDialog = &mapWindow;
	// The saved game's item taken out of the map list (the last item, the
	// one selected: the one before it selected).
	mode.SavedGameListed = true;
	ListCount = 5;
	ListSelection = 4;
	CoopCampaignClass campaign;
	std::strcpy(campaign.Player1Name, "A");
	mode.Campaign = &campaign;
	Reset_Log();
	mode.vt_entry_90();
	Check("slot 36: the item taken out", Log == (std::vector<std::string>{Line("send", {0x553, 0x18B, 0, 0}),
		Line("send", {0x553, 0x188, 0, 0}), Line("send", {0x553, 0x186, 3, 0}), Line("send", {0x553, 0x182, 4, 0})}));
	Check("slot 36: listed no more, the names emptied", !mode.SavedGameListed && campaign.Player1Name[0] == 0);
	// Another item selected: only deleted.
	mode.SavedGameListed = true;
	ListSelection = 1;
	Reset_Log();
	mode.vt_entry_90();
	Check("slot 36: another selected", Log == (std::vector<std::string>{Line("send", {0x553, 0x18B, 0, 0}),
		Line("send", {0x553, 0x188, 0, 0}), Line("send", {0x553, 0x182, 4, 0})}));
	// LB_ERR: nothing; the flag kept.
	mode.SavedGameListed = true;
	ListCount = -1;
	Reset_Log();
	mode.vt_entry_90();
	Check("slot 36: no list", Log.size() == 1 && mode.SavedGameListed);
	mode.SavedGameListed = false;
	Reset_Log();
	mode.vt_entry_90();
	Check("slot 36: not listed", Log.empty());
	mode.Campaign = nullptr;

	// Slot 37: a campaign made (campaign 0), slot 24 called; no names, no
	// saved progress.
	Reset_Log();
	mode.vt_entry_94();
	Check("slot 37: a campaign made, slot 24", mode.Campaign != nullptr && mode.Campaign->IsSet
		&& mode.Campaign->CampaignIndex == 0 && mode.Sends == 1 && Log.empty() && !mode.SavedGameListed);
	CoopCampaignClass * const made = mode.Campaign;
	mode.vt_entry_94();
	Check("slot 37: the campaign kept", mode.Campaign == made && mode.Sends == 2);
	ListCount = 0;
	ListSelection = 0;
	Dialogs(false, false, 0);
}

} // namespace

int main()
{
	RulesToTheEnd();
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	Install();
	TestLife();
	TestHouses();
	TestRandomHouses();
	TestFirstMap();
	TestHostLines();
	TestComputerLines();
	TestComputerPlayers();
	TestStartPoints();
	TestCampaignControls();
	TestSideCombo();
	TestRefresh();
	TestTakeMap();
	TestChooseCampaign();
	TestSavedGame();
	ScenarioClass::Instance = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
