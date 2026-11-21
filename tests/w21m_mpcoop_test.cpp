// Wave 21b (middle range): five slots of the cooperative campaign's game
// mode (MPCooperativeClass): the player names handed to the campaign (slot
// 5), the team combo (slot 20, the base's body), the difficulty bar (slot
// 30), slot 45 and the campaign's last-map bit (slot 46).
//
// Expected values by hand from the disassembly. The mode is a local
// subclass answering the slots that are still pure; its CreateMPTeams
// counts its calls (the base's slot 20 body makes the teams afresh). The
// dialog's controls are stand-ins: GetDlgItem answers 0x10000 + the id
// unless told otherwise; PostMessage and SendMessage are recorded.
// VERIFIES 0x5C1D80
// VERIFIES 0x5C2CE0
// VERIFIES 0x5C21A0
// VERIFIES 0x5C4E90
// VERIFIES 0x5C4670
// VERIFIES 0x5C3EC0
// VERIFIES 0x5C1980
#include "coopcamp/coopcampaignclass.h"
#include "coopcamp/coopcampaignini.h"
#include "game/gameoptionsclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/postmessage.h"
#include "platform/window.h"
#include "session/multimission.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"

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

struct Coop : MPCooperativeClass
{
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
	void vt_entry_90() override {}
	void vt_entry_94() override {}
	void vt_entry_9C() override {}
	void vt_entry_A0(unsigned) override {}
	void vt_entry_A4(unsigned) override {}
	bool vt_entry_A8() override { return true; }
	void vt_entry_AC() override {}
	void vt_entry_B0() override {}
	void CreateMPTeams(DynamicVectorClass<MPTeam *> *) override { ++Made; }

	int Made = 0;
};

char dialogWindow = 0;
void * const Dialog = &dialogWindow;
bool BarMissing = false;
std::vector<std::string> Log;

void Install()
{
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		if (dialog != Dialog || (BarMissing && id == 0x732)) {
			return nullptr;
		}
		return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
	};
	Platform::PostMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam) {
		Log.push_back("post " + std::to_string(static_cast<int>(reinterpret_cast<std::uintptr_t>(window)) - 0x10000) + " "
			+ std::to_string(message) + " " + std::to_string(wParam) + " " + std::to_string(lParam));
		return 1;
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t, std::intptr_t) -> std::intptr_t {
		Log.push_back("send " + std::to_string(reinterpret_cast<std::uintptr_t>(window)) + " " + std::to_string(message));
		return 0;
	};
}

void TestNames()
{
	NodeNameType al{};
	NodeNameType bo{};
	al.Name[0] = u'A';
	al.Name[1] = u'l';
	bo.Name[0] = u'B';
	bo.Name[1] = u'o';
	Coop mode;
	WideWstring message;
	// No campaign: true, nothing to hand.
	NodeNameType::Array.AddItem(&al);
	NodeNameType::Array.AddItem(&bo);
	Check("names: no campaign", mode.vt_entry_14(&message));
	// Two players: the campaign gets their names.
	CoopCampaignClass campaign;
	mode.Campaign = &campaign;
	Check("names: two players", mode.vt_entry_14(&message) && std::string(campaign.Player1Name) == "Al"
		&& std::string(campaign.Player2Name) == "Bo");
	// One player: nothing.
	CoopCampaignClass other;
	mode.Campaign = &other;
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&bo);
	Check("names: one player", mode.vt_entry_14(&message) && other.Player1Name[0] == 0 && other.Player2Name[0] == 0);
	NodeNameType::Array.Clear();
	mode.Campaign = nullptr;
}

void TestTeams()
{
	Coop mode;
	Log.clear();
	char comboWindow = 0;
	mode.PopulateTeamDropdownForPlayer(&comboWindow, 0);
	// The base's body: the combo emptied (CB_GETCOUNT asked first), the
	// teams made afresh; no player 0, nothing added.
	Check("teams: the base's body", mode.Made == 1 && !Log.empty()
		&& Log[0] == "send " + std::to_string(reinterpret_cast<std::uintptr_t>(&comboWindow)) + " 326");
}

void TestDifficulty()
{
	Coop mode;
	Log.clear();
	GameOptionsClass::Instance.CampDifficulty = 2;
	mode.vt_entry_78(Dialog);
	Check("difficulty: posted to the bar", Log.size() == 1 && Log[0] == "post 1842 1029 1 2");
	Log.clear();
	BarMissing = true;
	mode.vt_entry_78(Dialog);
	Check("difficulty: no bar", Log.empty());
	BarMissing = false;
}

void TestSlot45()
{
	Coop mode;
	DynamicVectorClass<int> list;
	list.AddItem(5);
	int result = 7;
	Check("slot 45: no campaign", !mode.vt_entry_B4(list, &result) && result == 0);
	CoopCampaignClass campaign;
	mode.Campaign = &campaign;
	result = 7;
	Check("slot 45: a campaign", mode.vt_entry_B4(list, &result) && result == 0 && list.Count == 1);
	mode.Campaign = nullptr;
}

void TestSlot46()
{
	Coop mode;
	Check("slot 46: no campaign", mode.vt_entry_B8() == 0);
	CoopCampaignClass campaign;
	mode.Campaign = &campaign;
	Check("slot 46: not set", mode.vt_entry_B8() == 0);
	campaign.IsSet = true;
	campaign.CampaignIndex = 3;
	campaign.MapCount = 4;
	campaign.MapIndex = 2;
	Check("slot 46: maps left", mode.vt_entry_B8() == 0);
	campaign.MapIndex = 4;
	Check("slot 46: the last map: bit 3", mode.vt_entry_B8() == 8);
	campaign.CampaignIndex = 0;
	Check("slot 46: campaign 0: bit 0", mode.vt_entry_B8() == 1);
	campaign.CampaignIndex = 33;
	Check("slot 46: the shift is the low five bits", mode.vt_entry_B8() == 2);
	mode.Campaign = nullptr;
}

void TestMakeCampaign()
{
	// One campaign of no maps in the campaign list (loaded, so nothing is
	// read).
	CoopCampaignINIClass::Entry entry;
	CoopCampaignINIClass & list = CoopCampaignINIClass::Instance;
	list.Entries = &entry;
	list.Count = 1;
	list.Loaded = true;
	Coop mode;
	NodeNameType al{};
	NodeNameType bo{};
	al.Name[0] = u'A';
	al.Name[1] = u'l';
	bo.Name[0] = u'B';
	bo.Name[1] = u'o';
	// One player: a campaign set to campaign 0, no names.
	NodeNameType::Array.AddItem(&al);
	Check("make: one player", mode.MakeCampaign() && mode.Campaign != nullptr && mode.Campaign->IsSet
		&& mode.Campaign->CampaignIndex == 0 && mode.Campaign->MapCount == 0 && mode.Campaign->Player1Name[0] == 0);
	// Two players: a new campaign with their names.
	CoopCampaignClass * const first = mode.Campaign;
	first->CampaignIndex = 5; // marks the old one (the new one is made after it is deleted)
	NodeNameType::Array.AddItem(&bo);
	Check("make: two players", mode.MakeCampaign() && mode.Campaign != nullptr && mode.Campaign->CampaignIndex == 0
		&& std::string(mode.Campaign->Player1Name) == "Al" && std::string(mode.Campaign->Player2Name) == "Bo");
	NodeNameType::Array.Clear();
	delete mode.Campaign;
	mode.Campaign = nullptr;
	list.Entries = nullptr;
	list.Count = 0;
	list.Loaded = false;
}

void TestCampaignOfChosenMap()
{
	// Three campaigns of one map each: the names of their first map.
	CoopCampaignINIClass::MapNames maps[3] = {};
	std::strcpy(maps[0][0], "coop_a1");
	std::strcpy(maps[0][1], "coop_a2");
	std::strcpy(maps[0][2], "coop_a3");
	std::strcpy(maps[1][0], "coop_b1");
	std::strcpy(maps[1][1], "COOP_X");
	std::strcpy(maps[1][2], "coop_b3");
	std::strcpy(maps[2][0], "coop_x");
	std::strcpy(maps[2][1], "coop_c2");
	std::strcpy(maps[2][2], "coop_c3");
	CoopCampaignINIClass::Entry entries[3];
	for (int i = 0; i < 3; ++i) {
		entries[i].MapCount = 1;
		entries[i].Maps = &maps[i];
	}
	CoopCampaignINIClass & list = CoopCampaignINIClass::Instance;
	list.Entries = entries;
	list.Count = 3;
	list.Loaded = true;
	// The session's map list: map 0 and map 1.
	MultiMission first;
	MultiMission second;
	std::strcpy(first.FileName, "coop_a1.map");
	std::strcpy(second.FileName, "Coop_X_big.map");
	SessionClass & session = SessionClass::Instance;
	session.MultiMission.AddItem(&first);
	session.MultiMission.AddItem(&second);
	int const savedIndex = session.Config.ScenarioIndex;

	// Map 1 starts with "COOP_X" (campaign 1) and "coop_x" (campaign 2):
	// the last, 2.
	session.Config.ScenarioIndex = 1;
	Check("campaign of map: the last match", MPCooperativeClass::CampaignOfChosenMap() == 2);
	// Map 0 is never compared, even though campaign 0 names it.
	session.Config.ScenarioIndex = 0;
	Check("campaign of map: map 0 never", MPCooperativeClass::CampaignOfChosenMap() == -1);
	// A prefix of the campaign's name is not enough: "coop_a" vs "coop_a1".
	std::strcpy(second.FileName, "coop_a");
	session.Config.ScenarioIndex = 1;
	Check("campaign of map: too short", MPCooperativeClass::CampaignOfChosenMap() == -1);
	// Only the first map of a campaign counts; a campaign without a list
	// is passed (deliberate guard).
	std::strcpy(second.FileName, "coop_b3");
	entries[0].Maps = nullptr;
	Check("campaign of map: third name", MPCooperativeClass::CampaignOfChosenMap() == 1);
	// No campaigns: -1.
	list.Count = 0;
	Check("campaign of map: none", MPCooperativeClass::CampaignOfChosenMap() == -1);

	for (CoopCampaignINIClass::Entry & entry : entries) {
		entry.Maps = nullptr;
		entry.MapCount = 0;
	}
	session.Config.ScenarioIndex = savedIndex;
	session.MultiMission.Clear();
	list.Entries = nullptr;
	list.Loaded = false;
}

} // namespace

int main()
{
	Install();
	TestNames();
	TestTeams();
	TestDifficulty();
	TestSlot45();
	TestSlot46();
	TestMakeCampaign();
	TestCampaignOfChosenMap();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
