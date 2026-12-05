#include "mpgamemode/mpgamemodeclass.h"

#include "coopcamp/campscore.h"
#include "file/ccfileclass.h"
#include "coopcamp/coopcampaignclass.h"
#include "coopcamp/coopcampaignini.h"
#include "game/gameoptionsclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/iniclass.h"
#include "ipx/ipxaddressclass.h"
#include "lobby/lobby.h"
#include "platform/postmessage.h"
#include "platform/wcsicmp.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/systemtimer.h"
#include "scenario/scenarioclass.h"
#include "session/multimission.h"
#include "session/netsharechat.h"
#include "session/netsharelobby.h"
#include "session/netsharequery.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/convert.h"
#include "text/stricmp.h"
#include "text/stringtable.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"
#include "ui/ui.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

// The rest of the co-operative mode (wave 22b); slots 5, 20, 30, 45, 46
// and the helpers 0x5C3EC0 and 0x5C1980 are in mpgamemodeclass.cpp.

namespace {

// The empty wide string at 0x887734.
WideChar const EmptyName[1] = {0};

char const SourceFile[] = "D:\\ra2mdpost\\MPCoop.cpp"; // 0x82DC4C

// Campaign `index` of COOPCAMPMD.INI, null when there is none
// (CoopCampaignINIClass::GetEntry 0x49E3B0).
CoopCampaignINIClass::Entry * Entry_Of(int index)
{
	CoopCampaignINIClass::Entry * entry = nullptr;
	CoopCampaignINIClass::Instance.GetEntry(index, &entry);
	return entry;
}

// The map the campaign plays: its map index (0x49BCC0), 0 without a
// campaign or for one not set.
int Current_Map(CoopCampaignClass const * campaign)
{
	int map = 0;
	if (campaign == nullptr || !campaign->GetMapIndex(map)) {
		map = 0;
	}
	return map;
}

// The house list of map `map` (one of an entry's two lists of lists): null
// past the maps. A negative map (a campaign set but not yet at a map
// answers -1) reads the word before the list's storage as the executable
// does (FIX MPCoopNegativeMap: no list; see vt_entry_18).
DynamicVectorClass<char *> * Map_List(DynamicVectorClass<DynamicVectorClass<char *> *> const & lists, int map)
{
	if constexpr (Fixes::Enabled) {
		if (map < 0) { // FIX MPCoopNegativeMap
			return nullptr;
		}
	}
	if (map >= lists.Count) {
		return nullptr;
	}
	return lists.Items[map]; // the word before the storage for a negative map
}

// _strnicmp over the length of `name` (0x7CD680): whether the map's file
// name starts with it. A null name (a campaign that gave none) is measured
// (strlen) through null as in the executable (FIX MPCoopNullMapName: it
// matches nothing; see vt_entry_20).
bool Starts_With(char const * fileName, char const * name)
{
	if constexpr (Fixes::Enabled) {
		if (name == nullptr) { // FIX MPCoopNullMapName
			return false;
		}
	}
	return Game_strnicmp(fileName, name, std::strlen(name)) == 0;
}

// The two lobby players' names for the campaign: theirs with exactly two
// players, else none (0x49B760 is not called).
void Name_Players(CoopCampaignClass * campaign)
{
	if (NodeNameType::Array.Count == 2) { // 0xA8DA84
		campaign->SetPlayerNames(NodeNameType::Array.Items[0]->Name, NodeNameType::Array.Items[1]->Name); // 0x49B760
	}
}

// ShowWindow's command for `show`.
int Show_Command(bool show)
{
	return show ? 5 : 0; // SW_SHOW, SW_HIDE
}

} // namespace

// The tests' mode: no campaigns read.
MPCooperativeClass::MPCooperativeClass()
{
}

// gamemd 0x5C1300 MPCooperativeClass::MapPlayerCount(char const *) (?)
int MPCooperativeClass::MapPlayerCount(char const * name)
{
	if (name == nullptr) {
		return 0;
	}
	CCFileClass file(name); // 0x4739F0
	INIClass ini;           // in line
	if (!ini.Load(file, false)) { // 0x525A10
		return 0;
	}
	int count = 0;
	for (int i = 0; i < 8; ++i) {
		char key[32];
		std::sprintf(key, "%d", i); // 0x7C8EF4, 0x817F6C
		if (ini.ReadInteger("Waypoints", key, -1) != -1) { // 0x5276D0, 0x82DB0C
			++count;
		}
	}
	if (count == 0) {
		count = ini.ReadInteger("RandomMap", "NumPlayers", 0); // 0x82BB24, 0x82BBD8
	}
	return count; // ~INIClass 0x5256F0, then the file's destructor
}

// gamemd 0x5C1470 MPCooperativeClass::MPCooperativeClass(wchar_t**, wchar_t**, char**, char**, bool, int)
MPCooperativeClass::MPCooperativeClass(WideWstring const & name, WideWstring const & tooltip,
	Wstring const & iniFilename, Wstring const & mapFilter, bool aiAllowed, int index)
	: MPGameModeClass(name, tooltip, iniFilename, mapFilter, false, index) // 0x5D5B60
{
	// The executable pushes 0 for the base's `aiAllowed`.
	static_cast<void>(aiAllowed);
	// The lists (Nodes 0x5C5A30, the 8 addresses 0x53ECB0, Sides and Colors
	// 0x477BE0, Campaigns 0x5C5A80; growth 10) and the fields are the
	// members' initializers; unknown_4 is cleared again.
	unknown_4 = false; // +0x04
	Add_Campaigns();
}

// The plain destructor and the deleting one of the vtable (0x5C4F10, which
// calls it and frees the object when asked).
// gamemd 0x5C1640 MPCooperativeClass::~MPCooperativeClass()
// gamemd 0x5C4F10 MPCooperativeClass::~MPCooperativeClass() (?)
MPCooperativeClass::~MPCooperativeClass()
{
	delete Campaign; // 0x49B720, 0x7C8B3D; +0x40
	Campaign = nullptr;
	for (int i = 0; i < Campaigns.Count; ++i) { // +0x334
		delete Campaigns.Items[i];
	}
	Campaigns.Clear(); // slot 3
	for (int i = 0; i < Nodes.Count; ++i) { // +0x68
		delete Nodes.Items[i]; // 0x7C8B3D (a node has no destructor)
	}
	int const capacity = Nodes.Capacity; // +0x60
	Nodes.Clear();                       // slot 3
	Nodes.SetCapacity(capacity, nullptr); // slot 2
	delete ScoreScreen; // its slot 0 with 1; +0x50
	ScoreScreen = nullptr;
	unknown_4 = false; // +0x04
	// Then the lists' destructors (Campaigns, Colors, Sides, Nodes) and the
	// base's (0x5D5D20).
}

// The constructor's tail (0x5C1555 on) and slot 4's body.
void MPCooperativeClass::Add_Campaigns()
{
	for (int i = Campaigns.Count - 1; i >= 0; --i) { // +0x334, from the last
		delete Campaigns.Items[i]; // 0x49B720, 0x7C8B3D
	}
	int const capacity = Campaigns.Capacity; // +0x32C
	Campaigns.Clear();                       // slot 3
	Campaigns.SetCapacity(capacity, nullptr); // slot 2
	int count = 0;
	CoopCampaignINIClass::Instance.GetCount(&count); // 0x49E4F0, its answer dropped
	for (int i = 0; i < count; ++i) {
		// 0x70 bytes (0x7C8E17), 0x49B610. The executable calls SetCampaign
		// on a null campaign when the allocation fails; it does not fail here.
		CoopCampaignClass * const campaign = new CoopCampaignClass;
		campaign->SetCampaign(i); // 0x49CAF0, its answer dropped
		// AddItem inlined. Modelling: a campaign the list cannot take (its
		// growth failing, an allocation that does not fail here) is freed;
		// the executable drops it, a leak no mod can see.
		if (!Campaigns.AddItem(campaign)) {
			delete campaign;
		}
	}
}

// gamemd 0x5C18A0 MPCooperativeClass::vt_entry_10()
bool MPCooperativeClass::vt_entry_10()
{
	Add_Campaigns();
	return true;
}

// gamemd 0x5C1DC0 MPCooperativeClass::vt_entry_18()
bool MPCooperativeClass::vt_entry_18()
{
	if (Campaign == nullptr) { // +0x40
		return false;
	}
	int count = 0;
	CoopCampaignINIClass::Instance.GetCount(&count); // 0x49E4F0
	std::intptr_t const item = NetShare::SelectedMapItem(); // 0x5E66D0
	if (item < count) {
		// An item outside the campaign list (none chosen, -1) takes (and
		// replaces) the word before the list's storage, as the executable
		// does.
		bool inList = true;
		if constexpr (Fixes::Enabled) {
			// FIX MPCoopCampaignItemBound: the executable takes and
			// replaces Campaigns.Items[item] for any item below the INI's
			// count, -1 (none chosen) among them; this changes nothing for
			// one outside the list.
			inList = item >= 0 && item < Campaigns.Count;
		}
		if (UI::GetTopDialogValue() == 0x6B && inList) { // 0x775B20
			int const index = static_cast<int>(item);
			delete Campaign; // 0x49B720, 0x7C8B3D
			Campaign = Campaigns.Items[index]; // +0x328
			// 0x70 bytes, 0x49B610 (null when the allocation fails in the
			// executable, which then sets a null campaign).
			Campaigns.Items[index] = new CoopCampaignClass;
			Campaigns.Items[index]->SetCampaign(index); // 0x49CAF0
			ChosenCampaign = index; // +0x4C
			Name_Players(Campaign);
		}
	} else {
		Name_Players(Campaign);
		if (!Campaign->LoadProgress()) { // 0x49C0D0
			return false;
		}
		ProgressLoaded = true; // +0x48
	}
	CoopCampaignINIClass::Entry * const entry = Entry_Of(CampaignChoice); // +0x33C
	if (entry == nullptr) {
		return false;
	}
	// FIX MPCoopNegativeMap: the executable takes the word before the
	// entry's lists of maps for a negative map (a campaign set but not yet
	// at a map) as the map's house list; this takes no list (Map_List,
	// every caller).
	DynamicVectorClass<char *> const * const list = Map_List(entry->Players, Current_Map(Campaign)); // +0x10
	if (list == nullptr) {
		return false; // also for an entry without maps
	}
	int const houses = list->Count; // +0x10
	Refresh_Lobby(NetShare::Lobby_Dialog()); // 0x5C2500, 0x5E26C0
	// The count is read again each time round.
	for (int i = 0; i < NodeNameType::Array.Count; ++i) {
		NodeNameType * const node = NodeNameType::Array.Items[i]; // 0xA8DA78
		if (!vt_entry_1C(static_cast<unsigned>(node->GetCountry()))) { // 0x696F10; slot 7 (+0x1C)
			int side = -2;
			if (houses < 2) {
				if constexpr (Fixes::Enabled) {
					// FIX MPCoopNoHouseName: the executable reads the first
					// name of a map without houses (past the list's count,
					// its storage maybe none); this gives -1
					// (FindHouseIndex of no name, FIX CoopFindHouseNullName).
					side = CoopCampaignClass::FindHouseIndex(houses > 0 ? list->Items[0] : nullptr); // 0x49D9F0
				} else {
					side = CoopCampaignClass::FindHouseIndex(list->Items[0]); // past the count without houses
				}
			}
			node->SetCountry(side); // 0x696F90
		}
	}
	return true;
}

// gamemd 0x5C17B0 MPCooperativeClass::vt_entry_1C(DWORD)
bool MPCooperativeClass::vt_entry_1C(unsigned country)
{
	int const wanted = static_cast<int>(country);
	CoopCampaignINIClass::Entry * const entry = Entry_Of(CampaignChoice); // +0x33C
	if (entry == nullptr) {
		return true;
	}
	DynamicVectorClass<char *> const * const list = Map_List(entry->Players, Current_Map(Campaign));
	if (list == nullptr) {
		return true;
	}
	if (wanted == -2) {
		if (list->Count > 1) {
			return true;
		}
	} else if (wanted == -3) {
		return true;
	}
	// The count is read again each time round.
	for (int i = 0; i < list->Count; ++i) {
		if (CoopCampaignClass::FindHouseIndex(list->Items[i]) == wanted) { // 0x49D9F0
			return true;
		}
	}
	return false;
}

// gamemd 0x5C1A10 MPCooperativeClass::vt_entry_20()
void MPCooperativeClass::vt_entry_20()
{
	NetShare::ObserverRow = -1; // 0x8316A4
	Debug::Log("Sending observer slot of 8"); // 0x4068E0, 0x82DC30
	NetShare::Send_Public_Game_Options("O8"); // 0x5E3720, 0x82DC2C
	if (UI::FindDialog(0xC2) != nullptr || UI::FindDialog(0xBC) != nullptr) { // 0x775940
		if (Campaign != nullptr) { // +0x40
			// The campaign's index is read only for a set campaign; the
			// executable then compares a stack word it never wrote (here:
			// one that differs from any campaign).
			int index = -1;
			bool const set = Campaign->GetCampaignIndex(index); // 0x49BC80
			int const chosen = CampaignOfChosenMap(); // 0x5C1980
			bool const differs = !set || chosen != index;
			if ((differs && UI::GetTopDialogValue() == 0x6B) || UI::GetTopDialogValue() != 0x6B) { // 0x775B20
				delete Campaign; // 0x49B720, 0x7C8B3D
				Campaign = nullptr;
			}
		}
		if (Campaign != nullptr) {
			if (NodeNameType::Array.Count == 2) {
				Campaign->SetPlayerNames(NodeNameType::Array.Items[0]->Name, NodeNameType::Array.Items[1]->Name); // 0x49B760
			} else {
				Campaign->SetPlayerNames(EmptyName, EmptyName); // 0x887734
			}
		}
	}
	if (Campaign == nullptr) {
		// 0x70 bytes (0x7C8E17), 0x49B610; the executable returns here when
		// the allocation fails.
		Campaign = new CoopCampaignClass;
		Campaign->SetCampaign(0); // 0x49CAF0
		int const chosen = CampaignOfChosenMap(); // 0x5C1980
		SessionClass & session = SessionClass::Instance;
		if (chosen < 0) {
			CampaignChoice = 0; // +0x33C
			char * name = nullptr;
			Campaign->GetMapName(name, 0); // 0x49D070
			// FIX MPCoopNullMapName: the executable measures (strlen) a
			// null map name (a campaign that gave none) through null; this
			// matches nothing with it (Starts_With, every caller).
			int i = 0;
			for (; i < session.MultiMission.Count; ++i) { // 0xA8B8D8
				if (Starts_With(session.MultiMission.Items[i]->FileName, name)) { // +0x58; 0x7CD680
					session.Config.ScenarioIndex = i; // 0xA8B254
					NetShare::Choose_Scenario(i); // 0x5E7BF0
					break;
				}
			}
			if (i == session.MultiMission.Count) {
				session.Config.ScenarioIndex = 0;
				NetShare::Choose_Scenario(0);
			}
		} else {
			CampaignChoice = chosen;
			Entry_Of(chosen); // 0x49E3B0, its answer dropped
			char * name = nullptr;
			Campaign->GetMapName(name, 0); // 0x49D070
			char const * const fileName = session.MultiMission.Items[session.Config.ScenarioIndex]->FileName; // +0x58
			Debug::Log("@@@ Looking for %s", fileName); // 0x82DC18
			// The campaign set again (through another campaign, so that its
			// maps are drawn anew) until its first map is the chosen one,
			// forever when no draw gives that name.
			for (int round = 0; !Starts_With(fileName, name); ++round) {
				if constexpr (Fixes::Enabled) {
					// FIX MPCoopMapDrawLimit: the executable sets the
					// campaign again forever when no draw gives the chosen
					// map's name; this stops after 0x1000 rounds.
					if (round >= 0x1000) {
						break;
					}
				}
				Campaign->SetCampaign(chosen == 0 ? 1 : 0);
				Campaign->SetCampaign(chosen);
				name = nullptr;
				Campaign->GetMapName(name, 0);
			}
		}
	}
	Unknown_340 = true; // +0x340
	if (void * const dialog = NetShare::Lobby_Dialog()) { // 0x5E26C0
		Refresh_Lobby(dialog); // 0x5C2500
		Show_Campaign_Controls(dialog, true); // 0x5C21D0
	}
}

// gamemd 0x5C1FA0 MPCooperativeClass::vt_entry_28()
int MPCooperativeClass::vt_entry_28()
{
	CoopCampaignINIClass::Entry * const entry = Entry_Of(CampaignChoice); // +0x33C
	if (entry == nullptr) {
		return -2;
	}
	DynamicVectorClass<char *> const * const list = Map_List(entry->Players, Current_Map(Campaign));
	if (list == nullptr || list->Count == 0 || list->Count >= 2) {
		return -2;
	}
	return CoopCampaignClass::FindHouseIndex(list->Items[0]); // 0x49D9F0
}

// gamemd 0x5C2640 MPCooperativeClass::vt_entry_38(DWORD)
void MPCooperativeClass::vt_entry_38(void * dialog)
{
	int const count = NodeNameType::Array.Count; // read once, 0xA8DA84
	if (dialog == nullptr) {
		return;
	}
	for (int i = 0; i < count; ++i) {
		Fill_Side_Combo(dialog, GDlgSupp::ControlAId(i)); // 0x4E37D0, 0x5C23B0
	}
	Show_Campaign_Controls(dialog, true); // 0x5C21D0
}

// gamemd 0x5C1CC0 MPCooperativeClass::FirstValidMapIndex()
int MPCooperativeClass::FirstValidMapIndex()
{
	int count = 0;
	CoopCampaignINIClass::Instance.GetCount(&count); // 0x49E4F0
	if (count == 0) {
		return -1;
	}
	if (Campaign == nullptr) { // +0x40
		Campaign = new CoopCampaignClass; // 0x70 bytes, 0x49B610
	}
	Campaign->SetCampaign(0); // 0x49CAF0
	char * name = nullptr;
	Campaign->GetMapName(name, 0); // 0x49D070
	SessionClass & session = SessionClass::Instance;
	for (int i = 0; i < session.MultiMission.Count; ++i) { // 0xA8B8D8, read again each time
		if (Starts_With(session.MultiMission.Items[i]->FileName, name)) { // +0x58; 0x7CD680
			return i;
		}
	}
	vt_entry_10(); // slot 4 (+0x10), through the vtable
	return -1;
}

// gamemd 0x5C2040 MPCooperativeClass::vt_entry_58(int, DynamicVectorClass<int>, DWORD, DWORD)
bool MPCooperativeClass::vt_entry_58(int index, DynamicVectorClass<int> list, char * player2, char * player1)
{
	if (Campaign == nullptr) { // +0x40
		MakeCampaign(); // 0x5C3EC0
		Unknown_340 = true; // +0x340
	}
	if (Campaign == nullptr) {
		return false;
	}
	// For a campaign not set the executable compares the stack word that
	// held this; here it differs from any index.
	int current = 0;
	if (!Campaign->GetCampaignIndex(current) || current != index) { // 0x49BC80
		Unknown_340 = true;
	}
	// The list goes by value (a copy, 0x4779E0); the answer is dropped.
	Campaign->SetCampaignInfo(index, DynamicVectorClass<int>(list), player2, player1); // 0x49CCF0
	CampaignChoice = index; // +0x33C
	return true;
}

// gamemd 0x5C2100 MPCooperativeClass::vt_entry_5C(DWORD, DWORD, DWORD)
bool MPCooperativeClass::vt_entry_5C(int mapIndex, int time, CampaignScoreType * scores)
{
	if (Campaign == nullptr) { // +0x40
		return false;
	}
	// For a campaign not set the executable compares the stack word that
	// held this; here it differs from any map.
	int before = 0;
	bool const set = Campaign->GetMapIndex(before); // 0x49BCC0
	// The two 0x70-byte lines copied into the by-value argument (the same
	// layout).
	CoopScoresStruct copy;
	static_assert(sizeof(CoopPlayerScore) == sizeof(CampaignScoreType));
	std::memcpy(static_cast<void *>(&copy.Players[0]), &scores[0], sizeof(CoopPlayerScore));
	std::memcpy(static_cast<void *>(&copy.Players[1]), &scores[1], sizeof(CoopPlayerScore));
	bool const answer = Campaign->AddScores(mapIndex, time, copy); // 0x49CC50
	if (!set || before != mapIndex || Unknown_340) { // +0x340
		if (void * const dialog = NetShare::Lobby_Dialog()) { // 0x5E26C0
			Refresh_Lobby(dialog); // 0x5C2500
			Unknown_340 = false;
		}
	}
	return answer;
}

int MPCooperativeClass::TakenColors[8] = {}; // 0xABF460

// gamemd 0x5C26D0 MPCooperativeClass::Take_Picked_Colors() (?)
void MPCooperativeClass::Take_Picked_Colors()
{
	for (int & color : TakenColors) {
		color = -2;
	}
	int const players = NodeNameType::Array.Count; // 0xA8DA84, read once
	for (int i = 0; i < players; ++i) {
		if constexpr (Fixes::Enabled) {
			// FIX MPCoopTakenColorsBound: as in slot 25, the executable
			// writes the picked colours of more than eight players on past
			// TakenColors; this stops at eight.
			if (i >= 8) {
				break;
			}
		}
		TakenColors[i] = NodeNameType::Array.Items[i]->GetPickedColor(); // 0x696F30
	}
}

// gamemd 0x5C2710 MPCooperativeClass::vt_entry_64()
bool MPCooperativeClass::vt_entry_64()
{
	CoopCampaignINIClass::Entry * const entry = Entry_Of(CampaignChoice); // 0x49E3B0; +0x33C
	int maps = 0;
	if constexpr (Fixes::Enabled) {
		// FIX MPCoopAISettingsNoEntry: the executable reads the map count
		// (+0x08) of a null entry (no campaign chosen); this sends no map.
		maps = entry != nullptr ? static_cast<signed char>(entry->MapCount) : 0;
	} else {
		maps = static_cast<signed char>(entry->MapCount); // +0x08, through null without an entry
	}
	// FIX MPCoopAISettingsLineBound: the executable sprintf's the line and
	// strcat's each pair onto it in a 400-byte stack buffer, unbounded
	// (eight pairs a map: a long campaign overruns it); this cuts the line
	// there.
	char line[400];
	if constexpr (Fixes::Enabled) {
		std::snprintf(line, sizeof(line), "C1,%d", maps);
	} else {
		std::sprintf(line, "C1,%d", maps); // 0x7C8EF4, 0x82DCB8
	}
	auto const taken = [](int color) {
		bool found = false;
		for (int const other : TakenColors) {
			found = found || other == color;
		}
		return found;
	};
	for (int row = 0; row < 8; ++row) {
		int capacity = Sides[row].Capacity;
		Sides[row].Clear();                   // slot 3
		Sides[row].SetCapacity(capacity, nullptr); // slot 2
		capacity = Colors[row].Capacity;
		Colors[row].Clear();
		Colors[row].SetCapacity(capacity, nullptr);
	}
	int const players = NodeNameType::Array.Count; // read once, 0xA8DA84
	ScenarioClass * const scenario = ScenarioClass::Instance;
	for (int map = 0; map < maps; ++map) {
		for (int & color : TakenColors) {
			color = -2;
		}
		for (int i = 0; i < NodeNameType::Array.Count; ++i) {
			if constexpr (Fixes::Enabled) {
				// FIX MPCoopTakenColorsBound: the executable writes the
				// picked colours of more than eight players on past
				// TakenColors (0xABF460, eight words); this stops at eight.
				if (i >= 8) {
					break;
				}
			}
			TakenColors[i] = NodeNameType::Array.Items[i]->GetPickedColor(); // 0x696F30; past the eight for a ninth
		}
		for (int row = 0; row < 8; ++row) {
			if (row < players) {
				Sides[row].AddItem(RandomHumanCountryIndex()); // slot 27 (+0x6C)
				Colors[row].AddItem(TakenColors[row]);
			} else {
				Sides[row].AddItem(RandomAICountryIndex()); // slot 28 (+0x70)
				// A colour no row has (0 to 7, the scenario's generator),
				// drawn until one comes up.
				int color = -2;
				for (int draw = 0; color == -2; ++draw) {
					if constexpr (Fixes::Enabled) {
						// FIX MPCoopColorDrawLimit: the executable draws on
						// until a colour no row has comes up (forever when
						// every one is taken); this takes the first free
						// colour (-2 with none) after 0x1000 draws.
						if (draw >= 0x1000) {
							for (int free = 0; color == -2 && free < 8; ++free) {
								if (!taken(free)) {
									color = free;
								}
							}
							break;
						}
					}
					color = scenario->Random.RandomRanged(0, 7); // 0x65C7E0; +0x218
					if (taken(color)) {
						color = -2;
					}
				}
				TakenColors[row] = color;
				Colors[row].AddItem(color);
			}
			int side = 0;
			int colour = 0;
			if constexpr (Fixes::Enabled) {
				// FIX MPCoopAISettingsPastCount: the executable reads entry
				// `map` of a row's sides and colours past their counts when
				// an AddItem failed; this reads -1 then.
				side = map < Sides[row].Count ? Sides[row].Items[map] : -1;
				colour = map < Colors[row].Count ? Colors[row].Items[map] : -1;
			} else {
				side = Sides[row].Items[map];
				colour = Colors[row].Items[map];
			}
			if constexpr (Fixes::Enabled) {
				char pair[32]; // FIX MPCoopAISettingsLineBound
				std::snprintf(pair, sizeof(pair), ",%d,%d", side, colour);
				std::strncat(line, pair, sizeof(line) - std::strlen(line) - 1);
			} else {
				char pair[16]; // the executable's stack buffer
				std::sprintf(pair, ",%d,%d", side, colour); // 0x82DCB0
				std::strcat(line, pair);
			}
		}
	}
	Debug::Log("@@@@ Sending campaign game AI settings: %s\n", line); // 0x82DC84
	NetShare::Send_Public_Game_Options(line); // 0x5E3720
	Debug::Log("@@@@ Sent\n"); // 0x81F1D4
	return true;
}

// gamemd 0x5C30C0 MPCooperativeClass::vt_entry_68()
bool MPCooperativeClass::vt_entry_68()
{
	SessionClass & session = SessionClass::Instance;
	ScenarioClass * const scenario = ScenarioClass::Instance; // 0xA8B230
	int const add = NetShare::MapPlayerCount(session.Config.ScenarioIndex) - scenario->NumCoopHumanStartSpots; // 0x5E6520; +0x11E4
	Debug::Log("@@@@ Adding %d AI players\n", add); // 0x82DD98
	if (add < 1) {
		return false;
	}
	session.Config.AIPlayers = add; // 0xA8B274
	CoopCampaignINIClass::Entry * const entry = Entry_Of(CampaignChoice); // +0x33C
	if (entry == nullptr || entry->Enemies.Count == 0) { // +0x38
		return false;
	}
	// Only the count is read here: a negative map passes (no list read).
	if (Current_Map(Campaign) >= entry->Enemies.Count) {
		return false;
	}
	AISlotsStruct & slots = session.Config.AISlots; // 0xA8B27C
	int placed = 0;
	int first = scenario->NumCoopHumanStartSpots; // +0x11E4
	if constexpr (Fixes::Enabled) {
		// FIX MPCoopNegativeSpots: the executable starts at a negative
		// spot count and writes the AI slots before the arrays (each
		// array's words before it, the first one's before Config.AISlots);
		// this starts at slot 0.
		if (first < 0) {
			first = 0;
		}
	}
	for (int slot = first; slot < 8; ++slot) {
		if (placed < add) {
			Debug::Log("@@@@ Setting slot %d for AI\n", slot); // 0x82DD78
			int const difficulty = GameOptionsClass::Instance.CampDifficulty; // 0xA8EB68
			slots.Difficulties[slot] = difficulty == 0 ? 2 : (difficulty == 1 ? 1 : 0);
			Debug::Log("@@@@     AI difficulty: %d\n", slots.Difficulties[slot]); // 0x82DD5C
			slots.Countries[slot] = -2;
			slots.Colors[slot] = -2;
			++placed;
			slots.Starts[slot] = -2;
			slots.Allies[slot] = -2;
		} else {
			slots.Difficulties[slot] = -1;
			slots.Countries[slot] = -1;
			slots.Colors[slot] = -1;
			slots.Starts[slot] = -1;
			slots.Allies[slot] = -1;
		}
	}
	return true;
}

namespace {

// Slots 27 and 28: a house of the scenario's generator (0 to the house
// type count at entry - 1) drawn until one of the map's houses (from
// `lists`, the entry's players or enemies) is it. 0 without an entry or
// past its maps. The campaign's index is asked of the campaign, null or
// not, and a map whose houses are no house type draws on forever, as in
// the executable (FIX MPCoopRandomHouseNullCampaign: asked only of one;
// and MPCoopRandomHouseDrawLimit: 0 after 0x1000 draws; see
// RandomHumanCountryIndex).
int Random_House(CoopCampaignClass const * campaign, bool enemies, char const * format)
{
	int const types = HouseTypeClass::ArrayCount; // 0xA83CA8, read once
	int index = 0;
	if constexpr (Fixes::Enabled) {
		if (campaign != nullptr) { // FIX MPCoopRandomHouseNullCampaign
			campaign->GetCampaignIndex(index); // 0x49BC80
		}
	} else {
		campaign->GetCampaignIndex(index); // 0x49BC80, through null without a campaign
	}
	CoopCampaignINIClass::Entry * const entry = Entry_Of(index); // 0x49E3B0
	if (entry == nullptr) {
		return 0;
	}
	DynamicVectorClass<char *> const * const list = Map_List(enemies ? entry->Enemies : entry->Players, Current_Map(campaign));
	if (list == nullptr) {
		return 0;
	}
	ScenarioClass * const scenario = ScenarioClass::Instance;
	for (int draw = 0;; ++draw) {
		if constexpr (Fixes::Enabled) {
			if (draw >= 0x1000) { // FIX MPCoopRandomHouseDrawLimit
				break;
			}
		}
		int const house = scenario->Random.RandomRanged(0, types - 1); // 0x65C7E0; +0x218
		bool found = false;
		// Every name is looked at; the count is read again each time.
		for (int i = 0; i < list->Count; ++i) {
			if (CoopCampaignClass::FindHouseIndex(list->Items[i]) == house) { // 0x49D9F0
				found = true;
			}
		}
		if (found) {
			Debug::Log(format, house, WideToCharRing(HouseTypeClass::ArrayItems[house]->UIName)); // 0x7350C0; +0x60
			return house;
		}
	}
	return 0;
}

} // namespace

// gamemd 0x5C34F0 MPCooperativeClass::RandomHumanCountryIndex()
int MPCooperativeClass::RandomHumanCountryIndex()
{
	// FIX MPCoopRandomHouseNullCampaign: the executable asks the campaign
	// its index with no campaign too (a read through null); this asks none
	// then (index 0). Random_House, slot 28 too.
	// FIX MPCoopRandomHouseDrawLimit: the executable draws houses on
	// forever when none of the map's houses is a house type below the
	// count; this answers 0 after 0x1000 draws. Random_House, slot 28 too.
	return Random_House(Campaign, false, "@@@@ Choosing a random player house: %d(%s)\n"); // 0x82DE44
}

// gamemd 0x5C35F0 MPCooperativeClass::RandomAICountryIndex()
int MPCooperativeClass::RandomAICountryIndex()
{
	return Random_House(Campaign, true, "@@@@ Choosing a random AI house: %d(%s)\n");
}

// gamemd 0x5C2A60 MPCooperativeClass::vt_entry_74(DWORD, DWORD)
void MPCooperativeClass::vt_entry_74(int digit, char * text)
{
	if (digit != 1) {
		return;
	}
	char const * token = std::strtok(text, ","); // 0x7C9CC2
	if (token == nullptr) {
		return;
	}
	int const maps = static_cast<int>(std::atol(token)); // 0x7C9B72
	if (maps <= 0) {
		return;
	}
	for (int row = 0; row < 8; ++row) {
		int capacity = Sides[row].Capacity;
		Sides[row].Clear();                       // slot 3
		Sides[row].SetCapacity(capacity, nullptr); // slot 2
		capacity = Colors[row].Capacity;
		Colors[row].Clear();
		Colors[row].SetCapacity(capacity, nullptr);
	}
	for (int map = 0; map < maps; ++map) {
		for (int row = 0; row < 8; ++row) {
			token = std::strtok(nullptr, ",");
			Sides[row].AddItem(token != nullptr ? static_cast<int>(std::atol(token)) : -1);
			token = std::strtok(nullptr, ",");
			Colors[row].AddItem(token != nullptr ? static_cast<int>(std::atol(token)) : -1);
		}
	}
}

// gamemd 0x5C2CB0 MPCooperativeClass::UnfixAlliances()
bool MPCooperativeClass::UnfixAlliances()
{
	void * dialog = NetShare::Lobby_Dialog(); // 0x5E26C0
	if (dialog == nullptr) {
		dialog = UI::FindDialog(0xBC6); // 0x775940
	}
	if (dialog != nullptr) {
		Show_Campaign_Controls(dialog, true); // 0x5C21D0
	}
	return true;
}

// gamemd 0x5C2EF0 MPCooperativeClass::StartingPositionsToHouseBaseCells2(bool)
bool MPCooperativeClass::StartingPositionsToHouseBaseCells2(bool arg)
{
	static_cast<void>(arg); // loaded into DL for 0x688380, which does not read it
	DynamicVectorClass<CellStruct> cells;
	ScenarioClass::StartingCells(&cells); // 0x688380
	ScenarioClass * const scenario = ScenarioClass::Instance;
	unsigned char taken[16];
	for (int k = 0; k < 16; ++k) {
		taken[k] = scenario->HouseIndices[k] == -1 ? 0 : 1; // +0x1180
	}
	AISlotsStruct & slots = SessionClass::Instance.Config.AISlots; // 0xA8B27C
	// The count is read again each time round.
	for (int i = 0; i < HouseClass::ArrayCount; ++i) {
		HouseClass * const house = HouseClass::ArrayItems[i];
		if (house->Type->MultiplayPassive) { // +0x34 -> +0x1A6
			continue;
		}
		// The last start point recorded for this house.
		int point = -1;
		for (int k = 0; k < 16; ++k) {
			if (scenario->HouseIndices[k] == i) {
				point = k;
			}
		}
		if (point < 0) {
			Debug::Log("Assigning Starting Points for house %d (%s)\n", i, house->Type->ID); // 0x82DD2C; +0x24
			point = Pick_Start_Point(i, &cells, taken); // 0x5C2D00
			int node = 0;
			while (node < NodeNameType::Array.Count && NodeNameType::Array.Items[node]->HouseIndex != i) { // +0x6F
				++node;
			}
			if (node < NodeNameType::Array.Count) {
				NodeNameType * const player = NodeNameType::Array.Items[node];
				player->SetStartPoint(point); // 0x696FF0
				player->SetTeam(0);           // 0x697020
				Debug::Log("Playernum %d:Starting position is %d, team is %d\n", node, player->GetStartPoint(), player->GetTeam()); // 0x82DCF8; 0x696F50, 0x696F70
			} else {
				// The first computer slot with a country that still has a
				// random start.
				int slot = 0;
				while (slot < 8 && (slots.Countries[slot] == -1 || slots.Starts[slot] != -2)) {
					++slot;
				}
				// With no such slot the executable writes slot 8 (Starts[8],
				// the first ally word, and Allies[8], the word after the
				// allies).
				int start = point;
				bool write = true;
				if constexpr (Fixes::Enabled) {
					// FIX MPCoopNoFreeAISlot: the executable writes slot 8
					// when no computer slot has a random start (past both
					// arrays); this writes nothing.
					write = slot < 8;
				}
				if (write) {
					slots.Starts[slot] = point;
					slots.Allies[slot] = 1;
					start = slots.Starts[slot];
				}
				Debug::Log("AI Playernum %d:Starting position is %d, team is %d\n", slot, start, 1); // 0x82DCC0
			}
		}
		if constexpr (Fixes::Enabled) {
			// FIX MPCoopSpawnCellBound: the executable reads the cell at
			// the point unchecked (past the list for a house given the
			// count, every point taken: a word of the list's storage or
			// past it); this leaves the house's spawn cell alone then.
			if (point >= cells.Count) {
				continue;
			}
		}
		house->SetBaseSpawnCell(cells.Items[point]); // 0x50E000
	}
	return true;
}

// gamemd 0x5C3220 MPCooperativeClass::AllyTeams()
bool MPCooperativeClass::AllyTeams()
{
	Debug::Log("@@@@ Making Alliances\n"); // 0x82DE2C
	// The human houses with each other, then the others with each other.
	for (int pass = 0; pass < 2; ++pass) {
		bool const human = pass == 0;
		// The counts are read again each time round.
		for (int i = 0; i < HouseClass::ArrayCount; ++i) {
			HouseClass * const house = HouseClass::ArrayItems[i];
			Debug::Log("@@@@     House1 = %s, team is %d\n", WideToCharRing(house->UIName), house->Team); // 0x82DE08; +0x1602A, +0x1605C
			if (house->Type->MultiplayPassive || house->IsHumanPlayer != human) { // +0x1A6; +0x1EC
				continue;
			}
			for (int j = i + 1; j < HouseClass::ArrayCount; ++j) {
				HouseClass * const other = HouseClass::ArrayItems[j];
				Debug::Log("@@@@         House2 = %s\n", WideToCharRing(other->UIName)); // 0x82DDEC
				if (other->Type->MultiplayPassive || other->IsHumanPlayer != human) {
					continue;
				}
				Debug::Log("@@@@ Making Allies of %s(%d/%d/%d) and %s(%d/%d/%d)\n", // 0x82DDB4
					WideToCharRing(house->UIName), house->Type->ArrayIndex, house->Type->SideIndex, house->Type->ColorSchemeIndex,
					WideToCharRing(other->UIName), other->Type->ArrayIndex, other->Type->SideIndex, other->Type->ColorSchemeIndex);
				house->MakeAlly(other, false); // 0x4F9B70
				other->MakeAlly(house, false);
			}
		}
	}
	return true;
}

// gamemd 0x5C3F80 MPCooperativeClass::vt_entry_90()
void MPCooperativeClass::vt_entry_90()
{
	if (UI::GetTopDialogValue() == 0x6B) { // 0x775B20
		if (SavedGameListed) { // +0x49
			// The saved game (the list's last item) taken out of the map
			// list; the item before it selected when it was selected.
			void * const list = Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x553); // 0x775B10, GetDlgItem
			std::intptr_t const count = Platform::Send_Message(list, 0x18B, 0, 0); // LB_GETCOUNT
			if (count != -1) {
				if (Platform::Send_Message(list, 0x188, 0, 0) == count - 1) { // LB_GETCURSEL
					Platform::Send_Message(list, 0x186, static_cast<std::uintptr_t>(count - 2), 0); // LB_SETCURSEL
				}
				Platform::Send_Message(list, 0x182, static_cast<std::uintptr_t>(count - 1), 0); // LB_DELETESTRING
				SavedGameListed = false;
			}
		}
	} else {
		if (Campaign != nullptr && ProgressLoaded) { // +0x40, +0x48
			// The campaign set again (through another campaign) and its
			// current map looked up among the session's maps.
			Campaign->SetCampaign(ChosenCampaign == 0 ? 1 : 0); // 0x49CAF0; +0x4C
			Campaign->SetCampaign(ChosenCampaign);
			char * name = nullptr;
			Campaign->GetMapName(name, -1); // 0x49D070
			// A missing name is "(null)" as the C library prints it.
			char fileName[0x104];
			char const * const shown = name != nullptr ? name : "(null)";
			if constexpr (Fixes::Enabled) {
				// FIX MPCoopMapFileNameBound: the executable sprintf's the
				// name and ".MAP" into its 0x104-byte stack buffer
				// unbounded; this cuts it there.
				std::snprintf(fileName, sizeof(fileName), "%s.MAP", shown);
			} else {
				std::sprintf(fileName, "%s.MAP", shown); // 0x7C8EF4, 0x82DEA0
			}
			SessionClass & session = SessionClass::Instance;
			int const count = session.MultiMission.Count; // 0xA8B8D8, read once
			int i = 0;
			while (i < count && Game_stricmp(session.MultiMission.Items[i]->FileName, fileName) != 0) { // 0x7C8D20
				++i;
			}
			session.Config.ScenarioIndex = i;      // 0xA8B254 (the count when none matched)
			ScenarioClass::Instance->TechLevel = i; // +0x1254
			NetShare::Choose_Scenario(i);           // 0x5E7BF0
		}
		if (void * const dialog = NetShare::Lobby_Dialog()) { // 0x5E26C0
			NetShare::Show_Mode_Name(dialog, this); // 0x5E2EF0
			NetShare::Show_Map_Description(dialog); // 0x5E2F60
			NetShare::Fetch_Preview(dialog);        // 0x5E74E0
		}
		NetShare::Send_Game_Options(true, true); // 0x5E32D0
	}
	if (Campaign != nullptr) {
		Campaign->SetPlayerNames(EmptyName, EmptyName); // 0x49B760, 0x887734
	}
}

// gamemd 0x5C4110 MPCooperativeClass::vt_entry_94()
void MPCooperativeClass::vt_entry_94()
{
	if (Campaign == nullptr) { // +0x40
		Campaign = new CoopCampaignClass; // 0x70 bytes, 0x49B610
		Campaign->SetCampaign(0);         // 0x49CAF0
	}
	Name_Players(Campaign);
	vt_entry_60(); // slot 24 (+0x60), through the vtable
	if (!Campaign->HasSavedProgress()) { // 0x49D120
		return;
	}
	if (UI::GetTopDialogValue() == 0x6B) { // 0x775B20
		if (SavedGameListed) { // +0x49
			return;
		}
		// The saved next map's file name ("Map<n>" of the save, then ".MAP").
		char name[0x104 + 4] = {};
		Campaign->IsSavedCampaignOver(name); // 0x49D390, its answer dropped
		std::strncat(name, ".MAP", sizeof(name) - std::strlen(name) - 1); // 0x82DF18
		SessionClass & session = SessionClass::Instance;
		int const count = session.MultiMission.Count; // read once
		MultiMission * mission = nullptr;
		for (int i = 0; i < count && mission == nullptr; ++i) {
			if (Game_stricmp(session.MultiMission.Items[i]->FileName, name) == 0) { // 0x7C8D20
				mission = session.MultiMission.Items[i];
			}
		}
		if (mission == nullptr) {
			return;
		}
		// Added to the map list (0x553), its item data the map.
		void * const list = Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x553); // 0x775B10, GetDlgItem
		std::intptr_t const item = Platform::Send_Message(list, 0x18B, 0, 0); // LB_GETCOUNT
		if (item == -1) {
			return;
		}
		WideChar const * const text = StringTable::LoadString("TXT_COOP_USE_SAVE", nullptr, SourceFile, 0x77A); // 0x734E60, 0x82DF04
		Platform::Send_Message(list, 0x4CD, 0, reinterpret_cast<std::intptr_t>(text));
		Platform::Send_Message(list, 0x19A, static_cast<std::uintptr_t>(item), reinterpret_cast<std::intptr_t>(mission)); // LB_SETITEMDATA
		SavedGameListed = true;
	} else {
		// Into the chat as its format.
		NetShare::Print_To_Chat_Output(-1, StringTable::LoadString("TXT_SAVE_CAMP_AVAILABLE", nullptr, SourceFile, 0x780)); // 0x5E2700, 0x82DF50
	}
}

// gamemd 0x5C3F30 MPCooperativeClass::vt_entry_9C()
void MPCooperativeClass::vt_entry_9C()
{
	if (void * const dialog = NetShare::Lobby_Dialog()) { // 0x5E26C0
		Show_Campaign_Controls(dialog, false); // 0x5C21D0
		GDlgSupp::FillSideCombos(dialog);      // 0x4E3B90
	}
	for (int i = 0; i < NodeNameType::Array.Count; ++i) {
		NodeNameType::Array.Items[i]->SpectatorFlag = static_cast<unsigned>(i); // +0x6B
	}
}

// gamemd 0x5C4CA0 MPCooperativeClass::vt_entry_B0()
void MPCooperativeClass::vt_entry_B0()
{
	NetShare::DeleteNodes(NodeNameType::Array); // 0x5C6120
	SessionClass & session = SessionClass::Instance;
	session.MPlayerCount = 0; // 0xA8B54C
	for (int n = 0; n < Nodes.Count; ++n) { // +0x68, read again each time
		NodeNameType * const saved = Nodes.Items[n]; // +0x5C
		for (int h = 0; h < HouseClass::ArrayCount; ++h) {
			if (Platform_Wcsicmp(HouseClass::ArrayItems[h]->UIName, saved->Name) != 0) { // 0x7DD0F8; +0x1602A
				continue;
			}
			saved->HouseIndex = h; // +0x6F
			// 0x85 bytes (0x7C8E17) and the address's constructor (0x53ECB0).
			NodeNameType * node = nullptr;
			if constexpr (Fixes::Enabled) {
				// FIX MPCoopPutBackNodeZeroed: the executable leaves the
				// fields it does not copy (the start point, team and house
				// index among them, which the start points read later) as
				// allocated; this zeroes the node.
				node = new NodeNameType();
			} else {
				node = new NodeNameType; // as allocated
			}
			new (node->Address) IPXAddressClass();
			std::memcpy(node->Name, saved->Name, sizeof(node->Name)); // wcscpy 0x7CA489
			node->Clan = saved->Clan;       // +0x7B
			node->Country = saved->Country; // +0x4B
			node->Color = saved->Color;     // +0x53
			// The text at +0x34 (strcpy, unbounded).
			if constexpr (Fixes::Enabled) {
				// FIX MPCoopNodeTextBound: the executable strcpy's the
				// saved node's text at +0x34 unbounded (an unterminated one
				// runs on past the new node's 0x85 bytes); this stops at
				// the node's end.
				unsigned char const * from = reinterpret_cast<unsigned char const *>(saved) + 0x34;
				unsigned char * to = reinterpret_cast<unsigned char *>(node) + 0x34;
				for (std::size_t k = 0x34; k < sizeof(NodeNameType); ++k) {
					*to++ = *from;
					if (*from++ == 0) {
						break;
					}
				}
			} else {
				std::strcpy(reinterpret_cast<char *>(node) + 0x34, reinterpret_cast<char const *>(saved) + 0x34);
			}
			node->InitialCountry = saved->InitialCountry; // +0x4F
			node->InitialColor = saved->InitialColor;     // +0x57
			node->SpectatorFlag = saved->SpectatorFlag;   // +0x6B
			node->Time = saved->Time;                     // +0x73
			node->unknown_int_77 = saved->unknown_int_77; // +0x77
			node->Clan = saved->Clan;                     // +0x7B
			unsigned char network[4] = {};
			unsigned char address[8] = {};
			unsigned short port = 0;
			reinterpret_cast<IPXAddressClass const *>(saved->Address)->Get(network, address, &port); // 0x53ED60
			reinterpret_cast<IPXAddressClass *>(node->Address)->Set(network, address, port);         // 0x53ED20
			// AddItem inlined. Modelling: a node the list cannot take (its
			// growth failing, an allocation that does not fail here) is
			// freed; the executable drops it, a leak no mod can see.
			// Counted either way.
			if (!NodeNameType::Array.AddItem(node)) {
				delete node;
			}
			++session.MPlayerCount;
			break;
		}
	}
}

// gamemd 0x5C2DE0 MPCooperativeClass::AssignStartingPositionsToHouse(CellStruct*, int, DynamicVectorClass<CellStruct>*, byte*)
CellStruct * MPCooperativeClass::AssignStartingPositionsToHouse(CellStruct * result, int houseIndex,
	DynamicVectorClass<CellStruct> * cells, unsigned char * taken)
{
	int const point = Pick_Start_Point(houseIndex, cells, taken);
	if constexpr (Fixes::Enabled) {
		// FIX MPCoopStartCellBound: the executable reads the cell at a
		// point past the list (every cell taken) unchecked; this gives
		// the last cell (0,0 without one).
		if (point >= cells->Count) {
			*result = cells->Count > 0 ? cells->Items[cells->Count - 1] : CellStruct{0, 0};
			return result;
		}
	}
	*result = cells->Items[point]; // past the list when every cell is taken
	return result;
}

// gamemd 0x5C2D00 MPCooperativeClass::Pick_Start_Point(int, DynamicVectorClass<CellStruct>*, byte*) (?)
int MPCooperativeClass::Pick_Start_Point(int houseIndex, DynamicVectorClass<CellStruct> * cells, unsigned char * taken)
{
	int used = 0;
	for (int i = 0; i < cells->Count; ++i) {
		if (taken[i] != 0) {
			++used;
		}
	}
	int humans = 0;
	for (int i = 0; i < HouseClass::ArrayCount; ++i) {
		HouseClass const * const house = HouseClass::ArrayItems[i];
		if (house != nullptr && house->IsControlledByHuman()) { // 0x50B730
			++humans;
		}
	}
	ScenarioClass * const scenario = ScenarioClass::Instance;
	int const spots = scenario->NumCoopHumanStartSpots; // +0x11E4
	int point;
	if (used < humans) {
		point = scenario->Random.RandomRanged(0, spots - 1); // 0x65C7E0; +0x218
		// Then on round the human spots to a free one.
		if constexpr (Fixes::Enabled) {
			// FIX MPCoopStartPointRound: the executable goes round the
			// human spots until a free one, forever when all are taken,
			// and divides by a zero spot count (an integer division
			// fault); this goes round once (not at all with no spots).
			for (int step = 0; step < spots && point >= 0 && point < 16 && taken[point] != 0; ++step) {
				point = (point + 1) % spots;
			}
		} else {
			while (taken[point] != 0) {
				point = (point + 1) % spots; // forever when all are taken; a fault with no spots
			}
		}
	} else {
		// The first free point from the human spots on; the count is not
		// passed (quirk kept: with every one taken the point is the
		// count, marked past the list).
		point = spots;
		if constexpr (Fixes::Enabled) {
			// FIX MPCoopStartMarksBound: the executable reads and writes
			// the marks (16 bytes on the caller's stack) and HouseIndices
			// (sixteen words) at any point, the spot count among them;
			// this reads and marks only the sixteen.
			while (point >= 0 && point < 16 && taken[point] != 0 && point < cells->Count) {
				++point;
			}
		} else {
			while (taken[point] != 0 && point < cells->Count) {
				++point;
			}
		}
	}
	bool mark = true;
	if constexpr (Fixes::Enabled) {
		mark = point >= 0 && point < 16; // FIX MPCoopStartMarksBound
	}
	if (mark) {
		taken[point] = 1;
		scenario->HouseIndices[point] = houseIndex; // +0x1180
	}
	return point;
}

// gamemd 0x5C21D0 MPCooperativeClass::Show_Campaign_Controls(HWND, bool) (?)
void MPCooperativeClass::Show_Campaign_Controls(void * dialog, bool show)
{
	if (show) {
		NetShare::HideRowsFrom(dialog, 2); // 0x5EBC00
	}
	if (Campaign != nullptr) { // +0x40
		int index = 0;
		int map = 0;
		bool const haveIndex = Campaign->GetCampaignIndex(index); // 0x49BC80
		bool const haveMap = Campaign->GetMapIndex(map);          // 0x49BCC0
		if (haveMap && haveIndex) {
			char label[64];
			std::snprintf(label, sizeof(label), "NAME:COOPDESC%d%d", index + 1, map + 1); // 0x7C8EF4, 0x82DC64
			void * const text = Platform::Get_Dialog_Item(dialog, 0x72F); // GetDlgItem
			if (text == nullptr) {
				return;
			}
			WideChar const * const description = StringTable::LoadString(label, nullptr, SourceFile, 0x281); // 0x734E60
			Platform::Send_Message(text, 0x4B2, 0, reinterpret_cast<std::intptr_t>(description));
			Platform::Show_Window(text, Show_Command(show));
			Platform::Invalidate_Rect(text, nullptr, 0);
		}
	}
	if (void * const bar = Platform::Get_Dialog_Item(dialog, 0x732)) {
		Platform::Post_Message(bar, 0x4AC, 0, 0);
		Platform::Post_Message(bar, 0x406, 1, 0x20000);   // TBM_SETRANGE 0 .. 2
		Platform::Post_Message(bar, 0x405, 1, GameOptionsClass::Instance.CampDifficulty); // TBM_SETPOS; 0xA8EB68
		Platform::Show_Window(bar, Show_Command(show));
		Platform::Enable_Window(bar, NetShare::IsHandleNetworkName() ? 1 : 0); // 0x5E8760
		Platform::Invalidate_Rect(bar, nullptr, 1);
	}
	for (int const id : {0x78E, 0x78D, 0x78C}) {
		if (void * const control = Platform::Get_Dialog_Item(dialog, id)) {
			Platform::Show_Window(control, Show_Command(show));
		}
	}
}

// gamemd 0x5C23B0 MPCooperativeClass::Fill_Side_Combo(HWND, int) (?)
void MPCooperativeClass::Fill_Side_Combo(void * dialog, int id)
{
	int const types = HouseTypeClass::ArrayCount; // 0xA83CA8, read once
	if (types == 0) {
		return;
	}
	void * const combo = Platform::Get_Dialog_Item(dialog, id); // GetDlgItem
	Platform::Show_Window(combo, 0);
	Platform::Send_Message(combo, 0x14B, 0, 0); // CB_RESETCONTENT
	CoopCampaignINIClass::Entry * const entry = Entry_Of(CampaignChoice); // +0x33C
	if (entry == nullptr || entry->Players.Count == 0) { // +0x20
		return;
	}
	DynamicVectorClass<char *> const * const list = Map_List(entry->Players, Current_Map(Campaign));
	if (list == nullptr) {
		return;
	}
	int const houses = list->Count; // read once
	if (houses > 1) {
		WideChar const * const random = StringTable::LoadString("GUI:Random", nullptr, SourceFile, 0x2ED); // 0x734E60, 0x82DC78
		std::intptr_t const item = Platform::Send_Message(combo, 0x4C2, 0, reinterpret_cast<std::intptr_t>(random));
		Platform::Send_Message(combo, 0x151, static_cast<std::uintptr_t>(item), -2); // CB_SETITEMDATA
	}
	for (int i = 0; i < houses; ++i) {
		int const house = CoopCampaignClass::FindHouseIndex(list->Items[i]); // 0x49D9F0
		if (house >= 0 && house < types) {
			std::intptr_t const item = Platform::Send_Message(combo, 0x4C2, 0,
				reinterpret_cast<std::intptr_t>(HouseTypeClass::ArrayItems[house]->UIName)); // +0x60
			Platform::Send_Message(combo, 0x151, static_cast<std::uintptr_t>(item), house);
		}
	}
	Platform::Send_Message(combo, 0x14E, 0, 0); // CB_SETCURSEL
	Platform::Show_Window(combo, 5);
}

// gamemd 0x5C2500 MPCooperativeClass::Refresh_Lobby(HWND) (?)
void MPCooperativeClass::Refresh_Lobby(void * dialog)
{
	SessionClass & session = SessionClass::Instance;
	int const rows = session.ScenarioMaxPlayers; // 0xA8BB0C, read once
	if (dialog == nullptr) {
		return;
	}
	CoopCampaignINIClass::Entry * const entry = Entry_Of(CampaignChoice); // +0x33C
	if (entry == nullptr || entry->Players.Count == 0) { // +0x20
		return;
	}
	DynamicVectorClass<char *> const * const list = Map_List(entry->Players, Current_Map(Campaign));
	if (list == nullptr) {
		return;
	}
	int const houses = list->Count; // +0x10
	int row = 0;
	for (; row < rows; ++row) {
		int const id = GDlgSupp::ControlAId(row); // 0x4E37D0
		Fill_Side_Combo(dialog, id); // 0x5C23B0
		int side = -2;
		if (houses < 2) {
			if constexpr (Fixes::Enabled) {
				// FIX MPCoopNoHouseName (a map without houses: -1)
				side = CoopCampaignClass::FindHouseIndex(houses > 0 ? list->Items[0] : nullptr); // 0x49D9F0
			} else {
				side = CoopCampaignClass::FindHouseIndex(list->Items[0]); // past the count without houses
			}
		}
		GDlgSupp::SelectSide(dialog, id, side); // 0x4E3F70
		NodeNameType * node = nullptr;
		if constexpr (Fixes::Enabled) {
			// FIX MPCoopLobbyRowNullNode: the executable sets the country
			// of an empty row's null node (a write through null) and, for
			// rows past the eighth (ScenarioMaxPlayers above 8), of the
			// words after PlayerRowNodes; this passes them over.
			node = row < 8 ? session.PlayerRowNodes[row] : nullptr;
			if (node == nullptr) {
				continue;
			}
		} else {
			node = session.PlayerRowNodes[row]; // 0xA8DA90; past the eight for a row past them
		}
		node->SetCountry(side); // 0x696F90, through null for an empty row
	}
	NetShare::HideRowsFrom(dialog, row); // 0x5EBC00
	if (void * const lobby = NetShare::Lobby_Dialog()) { // 0x5E26C0
		Show_Campaign_Controls(lobby, true); // 0x5C21D0
	}
}

namespace {

// The blocks of `list` as the score screens take them: the executable
// hands the screen a copy of the list itself (0x5C4F30); CampaignScoreType
// has CoopPlayerScore's layout (0x70 bytes, the same fields at the same
// offsets).
DynamicVectorClass<CampaignScoreType *> As_Lines(DynamicVectorClass<CoopPlayerScore *> const & list)
{
	static_assert(sizeof(CoopPlayerScore) == sizeof(CampaignScoreType));
	DynamicVectorClass<CampaignScoreType *> lines;
	for (int i = 0; i < list.Count; ++i) {
		lines.AddItem(reinterpret_cast<CampaignScoreType *>(list.Items[i]));
	}
	return lines;
}

// The list's blocks freed from the front (operator delete 0x7C8B3D), each
// slot nulled and the list closed up behind it, until none is left.
void Free_Scores(DynamicVectorClass<CoopPlayerScore *> & list)
{
	while (list.Count != 0) {
		delete list.Items[0];
		list.Items[0] = nullptr;
		list.RemoveItem(0);
	}
}

// The campaign being played and its COOPCAMPMD.INI entry: the index -1
// and no entry when the campaign is not set.
int Campaign_Entry(CoopCampaignClass const & campaign, CoopCampaignINIClass::Entry *& entry)
{
	entry = nullptr;
	int index = 0;
	if (!campaign.GetCampaignIndex(index)) { // 0x49BC80
		return -1;
	}
	CoopCampaignINIClass::Instance.GetEntry(index, &entry); // 0x49E3B0, 0x89F518
	return index;
}

} // namespace

// gamemd 0x5C44E0 MPCooperativeClass::vt_entry_A4(DWORD)
void MPCooperativeClass::vt_entry_A4(unsigned unknown)
{
	if (Campaign == nullptr) { // +0x40
		return;
	}
	// The counts are stack words the campaign leaves unwritten when it is
	// not set (garbage); the campaign is set whenever it has an index, so
	// only a cleared one reads them.
	int maps;
	int map;
	if constexpr (Fixes::Enabled) {
		// FIX MPCoopScoreCountsUnset: the executable compares two stack
		// words a campaign not set leaves unwritten (garbage); this starts
		// them at 0.
		maps = 0;
		map = 0;
	}
	Campaign->GetMapCount(maps); // 0x49BCA0
	Campaign->GetMapIndex(map);  // 0x49BCC0
	if (static_cast<unsigned char>(unknown) == 0 || map < maps) { // the low byte only
		return;
	}
	CampaignEndScoreClass * const screen = new CampaignEndScoreClass(); // 0x470C00, 4 bytes
	DynamicVectorClass<CoopPlayerScore *> list; // vtable 0x7EE3F0, growth 10
	int time = 0;
	Campaign->GetScores(&list, &time); // 0x49BCE0
	CoopCampaignINIClass::Entry * entry = nullptr;
	int const index = Campaign_Entry(*Campaign, entry);
	WideChar const * text = nullptr;
	if constexpr (Fixes::Enabled) {
		// FIX MPCoopScoreNoEntry: the executable reads the name (+0x04) of
		// a null entry (a campaign without a COOPCAMPMD.INI entry); this
		// shows an empty text.
		text = entry != nullptr ? entry->Name : EmptyName;
	} else {
		text = entry->Name; // +0x04, through null without an entry
	}
	screen->Show(As_Lines(list), time, GameOptionsClass::Instance.CampDifficulty, index + 1, text); // slot 1; 0xA8EB68
	delete screen; // slot 0 (1)
	Free_Scores(list);
}

// gamemd 0x5C42D0 MPCooperativeClass::vt_entry_A8()
bool MPCooperativeClass::vt_entry_A8()
{
	if (ScoreScreen == nullptr) { // +0x50
		ScoreScreen = new CampaignScoreClass(); // 0x46D330, 8 bytes
	}
	if (Campaign == nullptr) { // +0x40
		return false;
	}
	DynamicVectorClass<CoopPlayerScore *> list; // vtable 0x7EE3F0, growth 10
	int time = 0;
	Campaign->GetScores(&list, &time); // 0x49BCE0; the time it gives is not used
	CoopCampaignINIClass::Entry * entry = nullptr;
	int const index = Campaign_Entry(*Campaign, entry);
	// The campaign's group: 0 for the first two campaigns, 1 for the
	// next two, 2 for the fifth, -1 for any other.
	int group = -1;
	if (index == 0 || index == 1) {
		group = 0;
	} else if (index == 2 || index == 3) {
		group = 1;
	} else if (index == 4) {
		group = 2;
	}
	int maps = 0;
	int map = 0;
	Campaign->GetMapCount(maps); // 0x49BCA0
	Campaign->GetMapIndex(map);  // 0x49BCC0
	// The scenario's elapsed time (its timer read inline: the ticks
	// gathered, plus those since it started when it runs).
	CDTimerClass const & timer = ScenarioClass::Instance->ElapsedTimer; // +0x614
	int elapsed = timer.TimeLeft; // +0x61C
	if (timer.StartTime != -1) {
		elapsed += static_cast<int>(SystemTimer::GetTime()) - timer.StartTime; // 0x6C8C40
	}
	WideChar const * const text = entry != nullptr ? entry->Name : EmptyName; // +0x04; 0x887734
	ScoreScreen->Show(As_Lines(list), elapsed, map < maps, group, text); // slot 1
	Free_Scores(list);
	// The screen's outcome, cleared for the next one.
	bool const next = CampaignScoreClass::unknown_89E04C; // 0x89E04C
	CampaignScoreClass::unknown_89E04C = false;
	return next;
}
