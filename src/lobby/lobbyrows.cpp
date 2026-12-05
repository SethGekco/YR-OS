#include "lobby/lobby.h"

#include "cddrive/cd.h"
#include "cddrive/cddrivemanagerclass.h"
#include "file/ccfileclass.h"
#include "game/globals.h"
#include "mapseed/rmgcells.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "scenario/scenarioclass.h"
#include "session/multimission.h"
#include "session/netsharechat.h"
#include "session/netsharelobby.h"
#include "session/netsharequery.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/stringtable.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/skirmishdialog.h"
#include "ui/ui.h"
#include "ui/wwmessagebox.h"
#include "wol/channelusers.h"
#include "wol/setupprocs.h"

#include <cstdio>
#include <cstring>

namespace {

char const NetShareFile[] = "D:\\ra2mdpost\\netshare.cpp"; // 0x8317D8

// One of the three computer player placeholders (a null node is none).
bool Is_AI(NodeNameType const * node)
{
	return node != nullptr
		&& (node == NetShare::EasyAISlot || node == NetShare::NormalAISlot || node == NetShare::HardAISlot);
}

// Null or one of the seven placeholders (no player's node).
bool Is_Placeholder(NodeNameType const * node)
{
	return node == nullptr || node == NetShare::OpenSlot || node == NetShare::ClosedSlot
		|| node == NetShare::WaitingSlot || node == NodeNameType::OpenObserverSlot || Is_AI(node);
}

// An observer's node: the open observer placeholder, or a node that is not
// null, open, closed, waiting or a computer player with SpectatorFlag -1.
bool Is_Observer(NodeNameType const * node)
{
	if (node == NodeNameType::OpenObserverSlot) {
		return true;
	}
	if (node == nullptr || node == NetShare::OpenSlot || node == NetShare::ClosedSlot || node == NetShare::WaitingSlot
		|| Is_AI(node)) {
		return false;
	}
	return node->SpectatorFlag == 0xFFFFFFFFu; // +0x6B
}

// The item of combo `id` whose data is `node` selected, the combo hidden
// meanwhile and shown again (SW_SHOW) whether found or not: the inline
// loop of 0x5EC9F0 and 0x5ED5A0.
void Select_Node(void * dialog, int id, NodeNameType const * node)
{
	void * const window = Platform::Get_Dialog_Item(dialog, id); // 0x7E14A8
	Platform::Show_Window(window, 0);                            // 0x7E1498
	std::intptr_t const count = Platform::Send_Dialog_Item_Message(dialog, id, 0x146, 0, 0); // CB_GETCOUNT
	for (std::intptr_t item = 0; item < count; ++item) {
		std::intptr_t const data = Platform::Send_Dialog_Item_Message(dialog, id, 0x150, // CB_GETITEMDATA
			static_cast<std::uintptr_t>(item), 0);
		if (data == reinterpret_cast<std::intptr_t>(node)) {
			Platform::Send_Dialog_Item_Message(dialog, id, 0x14E, static_cast<std::uintptr_t>(item), 0); // CB_SETCURSEL
			break;
		}
	}
	Platform::Show_Window(window, 5);
}

void Print_Text(char const * label, int line)
{
	WideChar const * const text = StringTable::LoadString(label, nullptr, NetShareFile, line); // 0x734E60
	NetShare::Print_To_Chat_Output(-1, text); // 0x5E2700
}

} // namespace

// gamemd 0x5EC9F0 NetShare::Row_Node_Changed(HWND, int, NodeNameType *, int) (?)
void NetShare::Row_Node_Changed(void * dialog, int id, NodeNameType * node, int mode)
{
	SessionClass & session = SessionClass::Instance;
	int const row = ControlRow(id); // inline
	// An id of no row gives -1, taken as a row: the word before the rows,
	// OwnRow (0xA8DA8C), read as its node and later written, and the words
	// before the AI slots' arrays.
	if constexpr (Fixes::Enabled) {
		// FIX LobbyRowNoRow: the executable takes an id of no row as row -1
		// (reading and writing OwnRow, the word before PlayerRowNodes, and
		// the words before the AI slots' arrays); this does nothing then.
		if (row < 0) {
			return;
		}
	}
	NodeNameType * const before = session.PlayerRowNodes[row]; // 0xA8DA90
	NodeNameType * old = before;
	if (Is_AI(node) && row != ObserverRow) { // 0x8316A4
		bool observed = Game::ObserverMode != 0; // 0xAC10C8
		if (!observed && ObserverRow > 0) {
			NodeNameType const * const watcher = session.PlayerRowNodes[ObserverRow];
			// An empty observer row's (null) SpectatorFlag is read through
			// null.
			bool watched = true;
			if constexpr (Fixes::Enabled) {
				// FIX LobbyRowEmptyObserver: the executable reads an empty
				// row's (null) SpectatorFlag; this takes it as no observer.
				watched = watcher != nullptr;
			}
			observed = watched
				&& (watcher->SpectatorFlag == 0xFFFFFFFFu || watcher == NodeNameType::OpenObserverSlot);
		}
		if (observed) {
			Print_Text("TXT_NO_AI_WITH_OBSERVER", 0x1806);
			NodeNameType * shown = before;
			if (Is_AI(shown)) {
				shown = ClosedSlot; // 0xAC11A0
			}
			Select_Node(dialog, id, shown);
			old = node; // the comparison below ends it
		}
	} else if (node == NodeNameType::OpenObserverSlot) { // 0xAC11B4
		bool booted = false;
		for (int other = 0; other < 8; ++other) {
			if (other == row || !Is_AI(session.PlayerRowNodes[other])) {
				continue;
			}
			int const combo = RowControlId(other); // inline
			Select_Node(dialog, combo, ClosedSlot);
			Row_Node_Changed(dialog, combo, ClosedSlot, 0);
			booted = true;
		}
		if (booted) {
			Print_Text("TXT_OBSERVER_BOOTED_AI", 0x1823);
		}
	}
	if (node == old) {
		return;
	}
	session.PlayerRowNodes[row] = node;
	bool const online = WOL::Chat != nullptr; // 0xAC116C
	if (mode == 1 || mode == 2) {
		if (Is_Placeholder(node) && !Is_Placeholder(before)) {
			if (online) {
				WOL::Kick_User(before->Name); // 0x7A28B0, the node in ECX (its name at +0x00)
			} else {
				Send_Kick(before); // 0x5DB600
			}
		}
		if (online) {
			WOL::Send_Slot_List(); // 0x77DB90
		} else {
			Send_Slot_List(); // 0x5DAF30
		}
	}
	bool const aiNow = Is_AI(node);
	bool const aiBefore = Is_AI(before);
	bool const observerNow = Is_Observer(node);
	bool const observerBefore = Is_Observer(before);
	AISlotsStruct & slots = session.Config.AISlots; // 0xA8B27C
	if (observerNow) {
		GDlgSupp::FillObserverCombo(dialog, GDlgSupp::ControlAId(row)); // 0x4E3B00, 0x4E37D0
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, RowControlId(row)), 0x4F1, 0, 1); // 0x7E14A4
		int const color = GDlgSupp::ControlBId(row);  // 0x4E41D0
		GDlgSupp::FillRandomColorCombo(dialog, color); // 0x4E4770
		GDlgSupp::SelectColor(dialog, color, 8);      // 0x4E49A0
		GDlgSupp::FillRandomStartCombo(dialog, GDlgSupp::ControlCId(row)); // 0x4E5260
		// Quirk kept: the team column gets the random start combo too.
		GDlgSupp::FillRandomStartCombo(dialog, GDlgSupp::ControlDId(row));
		EnableRow(dialog, row, false); // 0x5E9E70
		slots.Difficulties[row] = -1;
		slots.Countries[row] = -1;
		slots.Colors[row] = -1;
	} else if (observerBefore) {
		GDlgSupp::FillSideCombo(dialog, GDlgSupp::ControlAId(row)); // 0x4E3A00
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, RowControlId(row)), 0x4F1, 0, 0);
		int const color = GDlgSupp::ControlBId(row);
		GDlgSupp::FillRandomColorCombo(dialog, color);
		GDlgSupp::SelectColor(dialog, color, -2);
		GDlgSupp::FillStartCombo(dialog, GDlgSupp::ControlCId(row)); // 0x4E50C0
		GDlgSupp::FillTeamCombo(dialog, GDlgSupp::ControlDId(row));  // 0x4E5B60
		EnableRow(dialog, row, false);
		slots.Difficulties[row] = -1;
		slots.Countries[row] = -1;
		slots.Colors[row] = -1;
		slots.Starts[row] = -1;
		slots.Allies[row] = -1;
	}
	if (aiNow) {
		EnableRow(dialog, row, true);
		int difficulty = -1;
		if (node == EasyAISlot) {
			difficulty = 2;
		} else if (node == NormalAISlot) {
			difficulty = 1;
		} else if (node == HardAISlot) {
			difficulty = 0;
		}
		slots.Difficulties[row] = difficulty;
		slots.Countries[row] = -2;
		slots.Colors[row] = -2;
		slots.Starts[row] = -2;
		// Slot 12 of the session's mode, called unchecked.
		if constexpr (Fixes::Enabled) {
			// FIX LobbyRowNoMode: the executable calls slot 12 through a
			// null game mode; this gives -2.
			slots.Allies[row] = session.MPGameMode != nullptr ? session.MPGameMode->vt_entry_30() : -2; // 0xA8B23C
		} else {
			slots.Allies[row] = session.MPGameMode->vt_entry_30(); // 0xA8B23C
		}
	} else if (aiBefore) {
		EnableRow(dialog, row, false);
		slots.Difficulties[row] = -1;
		slots.Countries[row] = -1;
		slots.Colors[row] = -1;
		slots.Starts[row] = -1;
		slots.Allies[row] = -1;
	}
	if (online) {
		WOL::Update_Channel_Limit(); // 0x78F000
	}
	ResetRowTeams(row); // 0x5EE510
	if (aiNow || aiBefore || observerNow || observerBefore) {
		int count = 0;
		for (NodeNameType const * const held : session.PlayerRowNodes) {
			if (Is_AI(held)) {
				++count;
			}
		}
		session.Config.AIPlayers = count; // 0xA8B274
		if (mode == 2) {
			if (online) {
				WOL::Refresh_Lobby_Lists_Plain(); // 0x785360
			} else {
				Refresh_Player_List_Jump(); // 0x5DAFD0: Refresh_Player_List(false)
			}
			Send_Game_Options(true, false); // 0x5E32D0
		}
	}
}

// gamemd 0x5E7BF0 NetShare::Choose_Scenario(int) (?)
bool NetShare::Choose_Scenario(int index)
{
	SessionClass & session = SessionClass::Instance;
	if (index == -1) {
		session.unknown_8CC = 0;              // 0xA8BB04
		session.unknown_8D0 = false;          // 0xA8BB08
		session.ScenarioMaxPlayers = 0;       // 0xA8BB0C
		session.Config.MapDescription[0] = 0; // 0xA8B322 (a word)
		session.ScenarioFilename[0] = 0;      // 0xA8B8E0
		session.unknown_8AA[0] = 0;           // 0xA8BAE2
		return false;
	}
	::MultiMission * const mission = session.MultiMission.Items[index]; // 0xA8B8CC, unchecked
	bool exists = false;
	{
		CCFileClass file(mission->FileName); // 0x4739F0, +0x58
		exists = file.Exists(false);         // slot 5 (+0x14)
	}
	if (!exists) {
		if (Game::RequiredCD == -2) { // 0x81C1D0
			WWMessageBox box(u" ");  // the caption at 0x82083C
			WideChar const * const ok = StringTable::LoadString("TXT_OK", nullptr, NetShareFile, 0xE2B);
			WideChar const * const text = StringTable::LoadString("TXT_UNABLE_READ_SCENARIO", nullptr, NetShareFile, 0xE2B);
			box.Process(text, ok, nullptr, nullptr, false); // 0x5D3490
			return false;
		}
		int const disc = CDDriveManagerClass::GetCurrentCDNumber(0x3C); // 0x4790A0
		if (!mission->Allows_Players(disc)) { // 0x69AC30
			CD cd; // a stack object of vtable 0x7E4C30
			if (!cd.ForceAvailable(mission->First_Players())) { // 0x69ACC0; slot 0, 0x4790E0
				return false;
			}
		}
	}
	// wcscpy (0x7CA489) of the description (+0x00) and the inline strcpy
	// copies. The wcscpy has no bound: a description filling its 44
	// characters reads on into the file name (+0x58) and writes past the
	// session's 45.
	{
		unsigned short * out = session.Config.MapDescription; // 0xA8B322
		WideChar const * const from = mission->Description;
		int i = 0;
		if constexpr (Fixes::Enabled) {
			// FIX LobbyScenarioDescriptionBound: the executable's wcscpy of
			// the map's description has no bound; this stops at 44
			// characters and the terminator.
			for (; i < 44 && from[i] != 0; ++i) {
				out[i] = from[i];
			}
		} else {
			for (; from[i] != 0; ++i) {
				out[i] = from[i];
			}
		}
		out[i] = 0;
	}
	std::strcpy(session.unknown_8AA, mission->Digest);           // +0x15C into 0xA8BAE2 (31 characters at most)
	std::strcpy(session.ScenarioFilename, mission->FileName);    // +0x58 into 0xA8B8E0
	// Into the scenario (0xA8B230), unchecked.
	bool haveScenario = true;
	if constexpr (Fixes::Enabled) {
		// FIX LobbyScenarioNoInstance: the executable copies the file name
		// into the scenario object unchecked (null before one is made);
		// this passes it over then.
		haveScenario = ScenarioClass::Instance != nullptr;
	}
	if (haveScenario) {
		std::strcpy(ScenarioClass::Instance->FileName, session.ScenarioFilename); // +0x125C
	}
	session.unknown_8D0 = mission->TournamentMap; // +0x17C
	int players = MapPlayerCount(index); // 0x5E6520
	if (session.MPGameMode != nullptr) {
		int const most = session.MPGameMode->vt_entry_98(); // slot 38
		if (most != -1 && most < players) {
			players = most;
		}
	}
	if (session.GameMode == 4) {
		if (WOL::IsTeamLockedGame()) { // 0x77D970
			players &= ~1;
		} else if (WOL::IsTournamentGame()) { // 0x77D940
			players = 2;
		}
	}
	session.ScenarioMaxPlayers = players; // 0xA8BB0C
	// Quirk kept: the file's size is read twice, each through a file of its
	// own (slot 11, +0x2C).
	{
		CCFileClass file(session.ScenarioFilename);
		session.unknown_8CC = file.GetFileSize();
	}
	{
		CCFileClass file(session.ScenarioFilename);
		session.unknown_8CC = file.GetFileSize();
	}
	return true;
}

// gamemd 0x5EBEC0 NetShare::Open_Rows(HWND, int, int) (?)
void NetShare::Open_Rows(void * dialog, int first, int count)
{
	int const end = first + count;
	int limit = 8;
	if (SessionClass::Instance.GameMode == 4) { // 0xA8B238
		limit = WOL::IsTournamentGame() && !WOL::IsTeamLockedGame() ? 2 : 6; // 0x77D940, 0x77D970
	}
	for (int row = first; row < end; ++row) {
		int const id = RowControlId(row); // in line: 0x411 .. 0x418, -1 past them
		std::intptr_t const selected = Platform::Send_Dialog_Item_Message(dialog, id, 0x147, 0, 0); // CB_GETCURSEL; 0x7E1490
		std::intptr_t const data = Platform::Send_Dialog_Item_Message(dialog, id, 0x150,
			static_cast<std::uintptr_t>(selected), 0); // CB_GETITEMDATA
		NodeNameType * const node = reinterpret_cast<NodeNameType *>(data);
		bool const placeholder = data == -1 || node == nullptr || node == OpenSlot || node == ClosedSlot // 0xAC119C, 0xAC11A0
			|| node == NodeNameType::OpenObserverSlot || node == WaitingSlot; // 0xAC11B4, 0xAC11B0
		if (!placeholder) {
			Row_Node_Changed(dialog, id, node, 0); // 0x5EC9F0: the node put back
		} else if (row != ObserverRow) { // 0x8316A4
			Row_Node_Changed(dialog, id, row < limit ? OpenSlot : ClosedSlot, 0);
		}
	}
	ShowRows(dialog, first, count);   // 0x5EB7B0
	Refresh_Player_List_Jump();       // 0x5DAFD0
	Send_Game_Options(true, false);   // 0x5E32D0
}

// gamemd 0x5EB660 NetShare::Remove_AI_Rows(HWND) (?)
bool NetShare::Remove_AI_Rows(void * dialog)
{
	SessionClass & session = SessionClass::Instance;
	bool changed = false;
	int limit = 8;
	if (session.GameMode == 4) { // 0xA8B238
		limit = WOL::IsTournamentGame() && !WOL::IsTeamLockedGame() ? 2 : 6; // 0x77D940, 0x77D970
	}
	for (int row = 0; row < 8; ++row) {
		int const id = RowControlId(row); // in line: 0x411 .. 0x418
		std::intptr_t const selected = Platform::Send_Dialog_Item_Message(dialog, id, 0x147, 0, 0); // CB_GETCURSEL; 0x7E1490
		std::intptr_t const data = Platform::Send_Dialog_Item_Message(dialog, id, 0x150,
			static_cast<std::uintptr_t>(selected), 0); // CB_GETITEMDATA
		NodeNameType * const node = reinterpret_cast<NodeNameType *>(data);
		if (data == 0 || (node != EasyAISlot && node != NormalAISlot && node != HardAISlot)) { // 0xAC11A4, 0xAC11A8, 0xAC11AC
			continue;
		}
		session.PlayerRowNodes[row] = row < limit ? OpenSlot : ClosedSlot; // 0xA8DA90; 0xAC119C, 0xAC11A0
		EnableRow(dialog, row, false); // 0x5E9E70
		session.Config.AISlots.Difficulties[row] = -1; // 0xA8B27C
		session.Config.AISlots.Countries[row] = -1;    // 0xA8B29C
		session.Config.AISlots.Colors[row] = -1;       // 0xA8B2BC
		changed = true;
	}
	return changed;
}

// gamemd 0x5ED400 NetShare::Collect_Session_Options(HWND, SessionOptionsClass *) (?)
void NetShare::Collect_Session_Options(void * dialog, SessionOptionsClass * options)
{
	SessionClass & session = SessionClass::Instance;
	GameOptionsType const & config = session.Config;
	options->MPGameMode = config.MPModeIndex;  // 0xA8B250
	options->ScenIndex = config.ScenarioIndex; // 0xA8B254
	for (int row = 1; row < 8; ++row) {
		int const id = RowControlId(row); // in line: 0x411 .. 0x418
		std::intptr_t const selected = Platform::Send_Dialog_Item_Message(dialog, id, 0x147, 0, 0); // CB_GETCURSEL; 0x7E1490
		std::intptr_t data = Platform::Send_Dialog_Item_Message(dialog, id, 0x150,
			static_cast<std::uintptr_t>(selected), 0); // CB_GETITEMDATA
		if (data == -1) {
			data = 0; // CB_ERR counts as no node
		}
		NodeNameType const * const node = reinterpret_cast<NodeNameType const *>(data);
		int kind;
		if (node == OpenSlot) { // 0xAC119C
			kind = 2;
		} else if (node == ClosedSlot) { // 0xAC11A0
			kind = 3;
		} else if (node == EasyAISlot) { // 0xAC11A4
			kind = 4;
		} else if (node == NormalAISlot) { // 0xAC11A8
			kind = 5;
		} else if (node == HardAISlot) { // 0xAC11AC
			kind = 6;
		} else if (node == NodeNameType::OpenObserverSlot) { // 0xAC11B4
			kind = 7;
		} else {
			kind = 2; // a player (or no node) counts as open
		}
		options->SlotData[row][0] = kind;                                                      // +0x1C
		options->SlotData[row][1] = GDlgSupp::SelectedSide(dialog, GDlgSupp::ControlAId(row), -1);  // 0x4E37D0, 0x4E4170
		options->SlotData[row][2] = GDlgSupp::SelectedColor(dialog, GDlgSupp::ControlBId(row), -1); // 0x4E41D0, 0x4E4E20
	}
	options->GameSpeed = config.GameSpeed;                // 0xA8B268
	options->Credits = config.Money;                      // 0xA8B25C
	options->UnitCount = config.UnitCount;                // 0xA8B270
	options->ShortGame = config.ShortGame;                // 0xA8B262
	options->SuperWeaponsAllowed = config.SWAllowed;      // 0xA8B263
	options->BuildOffAlly = config.BuildOffAlly;          // 0xA8B264
	options->MCVRepacks = config.MCVRedeploy;             // 0xA8B320
	options->CratesAppear = config.Crates;                // 0xA8B261
}

// gamemd 0x5ED5A0 NetShare::Apply_Session_Options(HWND, SessionOptionsClass *) (?)
void NetShare::Apply_Session_Options(void * dialog, SessionOptionsClass * options)
{
	SessionClass & session = SessionClass::Instance;
	GameOptionsType & config = session.Config;
	if (options->MPGameMode < 1 || options->MPGameMode > MPGameModeClass::ModeCount()) { // 0x5D5ED0
		options->MPGameMode = MPGameModeClass::FirstMode()->MPModeIndex; // 0x5D5E10, +0x28
	}
	config.MPModeIndex = options->MPGameMode; // 0xA8B250
	MPGameModeClass * mode = MPGameModeClass::Get(config.MPModeIndex); // 0x5D5F30
	if (mode == nullptr) {
		mode = MPGameModeClass::FirstMode();
	}
	if ((WOL::IsTournamentGame() || WOL::IsTeamLockedGame()) && mode != nullptr && mode->vt_entry_04()) {
		config.MPModeIndex = MPGameModeClass::FirstMode()->MPModeIndex;
		options->MPGameMode = config.MPModeIndex;
		mode = MPGameModeClass::Get(config.MPModeIndex);
		if (mode == nullptr) {
			mode = MPGameModeClass::FirstMode();
		}
	}
	options->MPGameMode = mode->MPModeIndex;
	config.MPModeIndex = mode->MPModeIndex;
	if (options->ScenIndex < 0 || options->ScenIndex >= session.MultiMission.Count) { // 0xA8B8D8
		options->ScenIndex = 0;
	}
	config.ScenarioIndex = Choose_Scenario(options->ScenIndex) ? options->ScenIndex : 0; // 0xA8B254
	::MultiMission * const mission = session.MultiMission.Items[config.ScenarioIndex];
	bool noStarts = false;
	if (mission != nullptr && mission->Is_Random_Map()) { // 0x69ADF0
		if (RMG::CountStarts() == 0) { // 0x58B7D0
			noStarts = true;
		} else {
			RMG::StartsToScenario(); // 0x58BB30
		}
	}
	if (!mode->Is_Valid_Map(mission) || noStarts) { // 0x5D63E0
		int first = mode->FirstValidMapIndex(); // slot 17
		if (first == -1) {
			mode = MPGameModeClass::FirstMode();
			options->MPGameMode = mode->MPModeIndex;
			config.MPModeIndex = mode->MPModeIndex;
			first = mode->FirstValidMapIndex();
		}
		options->ScenIndex = first;
		config.ScenarioIndex = first;
		Choose_Scenario(first);
	}
	session.MPGameMode = mode; // 0xA8B23C
	Choose_Scenario(config.ScenarioIndex); // once more, whatever came before
	session.MPGameMode->vt_entry_20();
	session.MPGameMode->vt_entry_24();
	mode->vt_entry_18();
	mode->UnfixAlliances(); // slot 31 (+0x7C)
	int most = 8;
	if (session.GameMode == 4) { // 0xA8B238
		most = WOL::IsTournamentGame() && !WOL::IsTeamLockedGame() ? 2 : 6;
	}
	if (ObserverRow == 0 && most < 8) { // 0x8316A4
		++most;
	}
	for (int row = 1; row < 8; ++row) {
		int const combo = RowControlId(row); // inline
		int const * const slot = options->SlotData[row]; // +0x1C
		int kind = slot[0];
		if ((WOL::IsTournamentGame() || ObserverRow == 0 || Game::ObserverMode != 0) // 0xAC10C8
			&& (kind == 4 || kind == 5 || kind == 6)) {
			kind = 2;
		}
		NodeNameType * node = nullptr;
		if (row >= most) {
			kind = 3;
			node = ClosedSlot;
		} else if (kind == 7) {
			kind = 2; // quirk kept: the observer branch below is never reached
			node = OpenSlot;
		} else if (kind == 2) {
			node = OpenSlot;
		} else if (kind == 3) {
			node = ClosedSlot;
		} else if (kind == 4) {
			node = EasyAISlot;
		} else if (kind == 5) {
			node = NormalAISlot;
		} else if (kind == 6) {
			node = HardAISlot;
		}
		Select_Node(dialog, combo, node);
		Row_Node_Changed(dialog, combo, node, 0);
		int const a = GDlgSupp::ControlAId(row); // 0x4E37D0
		int const b = GDlgSupp::ControlBId(row); // 0x4E41D0
		int const c = GDlgSupp::ControlCId(row); // 0x4E4E60
		int const d = GDlgSupp::ControlDId(row); // 0x4E5940
		if (kind == 2 || kind == 3 || kind == 7) {
			if (kind == 7) {
				GDlgSupp::SelectSide(dialog, a, -3); // 0x4E3F70
			} else {
				GDlgSupp::SelectSide(dialog, a, session.MPGameMode->vt_entry_28()); // slot 10
			}
			GDlgSupp::SelectColor(dialog, b, -2); // 0x4E49A0
			GDlgSupp::SelectStart(dialog, c, -2); // 0x4E5480
			GDlgSupp::SelectTeam(dialog, d, session.MPGameMode->vt_entry_2C()); // slot 11; 0x4E5ED0
			void * const columnA = Platform::Get_Dialog_Item(dialog, a);
			void * const columnB = Platform::Get_Dialog_Item(dialog, b);
			void * const columnC = Platform::Get_Dialog_Item(dialog, c);
			void * const columnD = Platform::Get_Dialog_Item(dialog, d);
			Platform::Enable_Window(columnA, 0); // 0x7E14A0
			Platform::Enable_Window(columnB, 0);
			Platform::Enable_Window(columnC, 0);
			Platform::Enable_Window(columnD, 0);
			continue;
		}
		GDlgSupp::SelectSide(dialog, a, slot[1]);
		SideComboChanged(dialog, a); // 0x5E9B60
		GDlgSupp::SelectColor(dialog, b, slot[2]);
		int color = GDlgSupp::SelectedColor(dialog, b, -1); // 0x4E4E20
		int const colorRow = GDlgSupp::RowOfControlB(b);    // 0x4E4230
		if (colorRow == session.OwnRow) { // 0xA8DA8C
			GDlgSupp::TakeSelectedColor(dialog, b); // 0x4E4C20
			if (color != -2) {
				bool taken = false;
				for (NodeNameType const * const held : session.PlayerRowNodes) {
					if (!Is_Placeholder(held) && held->GetColor() == color) { // 0x696F20
						taken = true;
						break;
					}
				}
				for (int i = 0; !taken && i < 8; ++i) {
					taken = config.AISlots.Colors[i] == color; // 0xA8B2BC
				}
				if (taken) {
					color = -2;
				}
			}
			session.SetColor(color, false); // 0x69B7E0
			if (NodeNameType::Array.Count != 0) { // 0xA8DA84
				NodeNameType::Array.Items[0]->SetColor(color); // 0x696FC0
			}
		} else {
			config.AISlots.Colors[colorRow] = color; // unchecked
		}
		GDlgSupp::SelectStart(dialog, c, -2);
		int start = GDlgSupp::SelectedStart(dialog, c, -1); // 0x4E5900
		int const startRow = GDlgSupp::RowOfControlC(c);    // 0x4E4EC0
		if (startRow == session.OwnRow) {
			GDlgSupp::TakeSelectedStart(dialog, c); // 0x4E5700
			if (start != -2) {
				bool taken = false;
				for (NodeNameType const * const held : session.PlayerRowNodes) {
					if (!Is_Placeholder(held) && held->GetStartPoint() == start) { // 0x696F50
						taken = true;
						break;
					}
				}
				for (int i = 0; !taken && i < 8; ++i) {
					taken = config.AISlots.Starts[i] == start; // 0xA8B2DC
				}
				if (taken) {
					start = -2;
				}
			}
			if (NodeNameType::Array.Count != 0) {
				NodeNameType::Array.Items[0]->SetStartPoint(start); // 0x696FF0
			}
		} else {
			config.AISlots.Starts[startRow] = start;
		}
		GDlgSupp::SelectTeam(dialog, d, session.MPGameMode->vt_entry_30()); // slot 12
		int const team = GDlgSupp::SelectedTeam(dialog, d, -1); // 0x4E6030
		int const teamRow = GDlgSupp::RowOfControlD(d);         // 0x4E59A0
		if (teamRow == session.OwnRow) {
			GDlgSupp::SelectTeam(dialog, d, team);
			if (NodeNameType::Array.Count != 0) {
				NodeNameType::Array.Items[0]->SetTeam(team); // 0x697020
			}
		} else {
			config.AISlots.Allies[teamRow] = team;
		}
	}
	config.GameSpeed = options->GameSpeed;   // 0xA8B268
	config.Money = options->Credits;         // 0xA8B25C
	config.UnitCount = options->UnitCount;   // 0xA8B270
	config.ShortGame = options->ShortGame;   // 0xA8B262
	config.SWAllowed = options->SuperWeaponsAllowed; // 0xA8B263
	config.BuildOffAlly = options->BuildOffAlly;     // 0xA8B264
	config.MCVRedeploy = options->MCVRepacks;        // 0xA8B320
	config.Crates = options->CratesAppear;           // 0xA8B261
}

// ---- Wave 23a: the rows fitted to the chosen map, the observer row
// settled, the map list's choice taken.

int NetShare::ShownRows = 8;     // 0x831700
int NetShare::ShownExtraRow = 0; // 0xAC11CC

namespace {

// The most rows a lobby offers (in line in each caller) is
// NetShare::Most_Rows (0x5E6440's body; ui/netshare.h), which the callers
// below find first.

// The rows map `scenario` gives (in line in each caller): 8 for -1; else
// its player count (MapPlayerCount), at most the session's game mode's
// slot 38 when it answers other than -1; online made even in a team-locked
// game, else 2 in a tournament game.
int Map_Rows(int scenario)
{
	SessionClass const & session = SessionClass::Instance;
	if (scenario == -1) {
		return 8;
	}
	int rows = NetShare::MapPlayerCount(scenario); // 0x5E6520, ECX
	if (MPGameModeClass * const mode = session.MPGameMode) { // 0xA8B23C
		int const most = mode->vt_entry_98(); // slot 38 (+0x98)
		if (most != -1 && most < rows) {
			rows = most;
		}
	}
	if (session.GameMode == 4) {
		if (WOL::IsTeamLockedGame()) { // 0x77D970
			rows &= ~1;
		} else if (WOL::IsTournamentGame()) { // 0x77D940
			rows = 2;
		}
	}
	return rows;
}

} // namespace

// gamemd 0x5EC030 NetShare::Settle_Observer_Rows(HWND) (?)
void NetShare::Settle_Observer_Rows(void * dialog)
{
	SessionClass & session = SessionClass::Instance;
	bool changed = false;
	if (ObserverRow < 1) { // 0x8316A4
		int const limit = Most_Rows();
		for (int row = 1; row < 8; ++row) {
			int const id = RowControlId(row); // in line
			NodeNameType const * const node = session.PlayerRowNodes[row]; // 0xA8DA90
			// An empty row's (null) SpectatorFlag is read through null.
			// FIX LobbySettleEmptyObserver: the executable reads an empty
			// row's SpectatorFlag through null; this takes it as no
			// observer.
			bool const observer = node == NodeNameType::OpenObserverSlot // 0xAC11B4
				|| ((!Fixes::Enabled || node != nullptr) && node->SpectatorFlag == 0xFFFFFFFFu); // +0x6B
			if (observer) {
				Row_Node_Changed(dialog, id, row < limit ? OpenSlot : ClosedSlot, 1); // 0x5EC9F0; 0xAC119C, 0xAC11A0
				changed = true;
			}
		}
	} else {
		NodeNameType * node = session.PlayerRowNodes[ObserverRow];
		int const rows = Map_Rows(session.Config.ScenarioIndex); // 0xA8B254
		if (ObserverRow > rows) {
			bool replace;
			if (node == nullptr) {
				replace = node == OpenSlot; // compared, as the executable does
			} else if (node != OpenSlot && node != ClosedSlot && node != NodeNameType::OpenObserverSlot
				&& node != WaitingSlot && node->SpectatorFlag != 0xFFFFFFFFu) {
				replace = true; // a player or a computer
			} else {
				replace = Is_AI(node) || node == OpenSlot;
			}
			if (replace) {
				node = ClosedSlot;
				changed = true;
			}
		}
		ShowObserverRow(dialog); // 0x5EBA00
		Row_Node_Changed(dialog, RowControlId(ObserverRow), node, 1);
	}
	if (changed) {
		SideComboChanged(dialog, GDlgSupp::ControlAId(ObserverRow)); // 0x4E37D0; 0x5E9B60
	}
	Refresh_Player_List_Jump();     // 0x5DAFD0
	Send_Game_Options(true, false); // 0x5E32D0 (a jump)
}

// gamemd 0x5EC3A0 NetShare::Fit_Rows_To_Map(HWND, int, int) (?)
void NetShare::Fit_Rows_To_Map(void * dialog, int previous, int scenario)
{
	SessionClass & session = SessionClass::Instance;
	int rows = Map_Rows(scenario);
	MPGameModeClass * const mode = session.MPGameMode; // 0xA8B23C
	bool const computers = (mode == nullptr || mode->vt_entry_40()) && !WOL::IsTournamentGame(); // slot 16 (+0x40); 0x77D940
	if (!computers) {
		int const limit = Most_Rows();
		if (rows > limit) {
			rows = limit;
		}
	}
	if (previous == -1) {
		ShownRows = 8;     // 0x831700
		ShownExtraRow = 0; // 0xAC11CC
	}
	int delta = rows - ShownRows;
	int extra = 0;
	if (ObserverRow == 0) { // 0x8316A4
		bool more = computers;
		if (!computers) {
			int limit = Most_Rows();
			if (limit < (session.GameMode == 4 ? 6 : 8)) {
				++limit; // the observer's row past the players'
			}
			more = rows < limit;
		}
		if (more) {
			extra = 1;
			if (ShownExtraRow == 0 && delta + rows < 7) {
				++delta;
			}
		}
	}
	if (previous == -1 && ObserverRow == 0) {
		// Row 0 made the observer's: its side combo the observer's (-3),
		// its name combo told (0x4F1 with 0, 1) and its colour combo the
		// random colours (8 chosen).
		int const side = GDlgSupp::ControlAId(0);     // 0x4E37D0
		GDlgSupp::FillObserverCombo(dialog, side);    // 0x4E3B00
		GDlgSupp::SelectSide(dialog, side, -3);       // 0x4E3F70
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x411), 0x4F1, 0, 1); // 0x7E14A8, 0x7E14A4
		int const color = GDlgSupp::ControlBId(0);    // 0x4E41D0
		GDlgSupp::FillRandomColorCombo(dialog, color); // 0x4E4770
		GDlgSupp::SelectColor(dialog, color, 8);       // 0x4E49A0
	}
	if (delta > 0) {
		Open_Rows(dialog, ShownExtraRow + ShownRows, delta); // 0x5EBEC0
	} else if (delta < 0) {
		int const first = extra + rows;
		int const limit = Most_Rows();
		for (int row = first; row < 8; ++row) {
			int const id = RowControlId(row); // in line
			if (row != ObserverRow) {
				Row_Node_Changed(dialog, id, row < limit ? OpenSlot : ClosedSlot, 1); // 0x5EC9F0
			}
		}
		HideRowsFrom(dialog, first); // 0x5EBC00
		if (WOL::Chat != nullptr) { // 0xAC116C
			WOL::Refresh_Lobby_Lists_Plain(); // 0x785360
		} else {
			Refresh_Player_List_Jump(); // 0x5DAFD0
		}
		Send_Game_Options(true, false); // 0x5E32D0
	} else if (extra + rows >= 7) {
		Open_Rows(dialog, 7, 1);
	}
	Settle_Observer_Rows(dialog); // 0x5EC030
	if (ObserverRow == -1) {
		MPGameModeClass * const now = session.MPGameMode; // read again
		if (now != nullptr && now->vt_entry_BC()) { // slot 47 (+0xBC)
			ObserverRow = 7;
			Settle_Observer_Rows(dialog);
			Debug::Log("Sending observer slot of 7\n"); // 0x831D50; 0x4068E0
			NodeNameType const * const node = session.PlayerRowNodes[ObserverRow]; // 0xA8DA90
			WideWstring name; // 0x7B66C0
			if (Is_Placeholder(node)) {
				name.FromNarrow(PlaceholderCode(node)); // 0x5EDEF0; 0x7B7ED0 into a copy, 0x7B68E0
			} else {
				name = node->Name; // 0x7B6880
			}
			WideWstring const copy(name.PeekBuffer()); // 0x7B7100; 0x7B66D0
			Wstring narrow;
			narrow.FromWide(copy); // 0x7B7F90
			char options[0x100] = {}; // the executable's 256-byte stack buffer
			// sprintf (0x7C8EF4) "O%d%s", unbounded.
			char const * const text = narrow.PeekBuffer() != nullptr ? narrow.PeekBuffer() : "";
			if constexpr (Fixes::Enabled) {
				// FIX LobbyObserverOptionsBound: the executable's sprintf
				// into the 256-byte buffer has no bound; this cuts it there.
				std::snprintf(options, sizeof options, "O%d%s", ObserverRow, text); // 0x831D48
			} else {
				std::sprintf(options, "O%d%s", ObserverRow, text); // 0x831D48
			}
			Send_Public_Game_Options(options); // 0x5E3720, ECX
		}
	}
	ShownRows = rows;
	ShownExtraRow = extra;
}

// gamemd 0x5E7160 NetShare::Accept_Map_Choice(HWND) (?)
bool NetShare::Accept_Map_Choice(void * window)
{
	SessionClass & session = SessionClass::Instance;
	std::intptr_t const selected = Platform::Send_Dialog_Item_Message(MapDialog, 0x553, 0x188, 0, 0); // 0xAC0D40; LB_GETCURSEL; 0x7E1490
	if (selected == -1) {
		return false;
	}
	std::intptr_t const data = Platform::Send_Dialog_Item_Message(MapDialog, 0x553, 0x199,
		static_cast<std::uintptr_t>(selected), 0); // LB_GETITEMDATA
	int index = -1;
	for (int i = 0; i < session.MultiMission.Count; ++i) { // 0xA8B8D8
		if (reinterpret_cast<std::intptr_t>(session.MultiMission.Items[i]) == data) { // 0xA8B8CC
			index = i;
			break;
		}
	}
	if (index == -1) {
		return false;
	}
	MPGameModeClass * const before = session.MPGameMode; // 0xA8B23C
	MPGameModeClass * mode = nullptr;
	std::intptr_t const modeItem = Platform::Send_Dialog_Item_Message(MapDialog, 0x6EB, 0x188, 0, 0);
	if (modeItem != -1) {
		mode = reinterpret_cast<MPGameModeClass *>(Platform::Send_Dialog_Item_Message(MapDialog, 0x6EB, 0x199,
			static_cast<std::uintptr_t>(modeItem), 0));
	}
	// Without a mode chosen the executable makes null the session's for a
	// moment and calls slot 16 through it.
	if constexpr (Fixes::Enabled) {
		// FIX LobbyMapNoMode: the executable calls slot 16 through a null
		// mode when none is chosen; this takes nothing.
		if (mode == nullptr) {
			return false;
		}
	}
	// The mode tried as the session's for the rows it would give.
	session.MPGameMode = mode;
	bool const computers = mode->vt_entry_40(); // slot 16 (+0x40)
	bool const observers = mode->vt_entry_BC(); // slot 47 (+0xBC)
	int const rows = Map_Rows(index);
	session.MPGameMode = before;
	bool check = true;
	bool inUse = false;
	bool skirmish = false;
	switch (session.GameMode) { // 0xA8B238
	case 3:
		inUse = LobbyRowsInUse(rows, computers, observers); // 0x5DB650
		break;
	case 4:
		inUse = WOL::Rows_In_Use(rows, computers, observers); // 0x7A2800
		break;
	case 5:
		inUse = SkirmishDialog::Any_Computer_From(rows); // 0x6ACCA0
		skirmish = true;
		break;
	default:
		check = false;
		break;
	}
	if (check && inUse) {
		// Someone would be put out of the rows: asked first.
		WideChar const * const text = StringTable::LoadString(skirmish ? "GUI:EjectAIPlayers" : "GUI:EjectPlayers", nullptr,
			NetShareFile, 0xB93); // 0x831A38, 0x831A4C; 0x734E60
		WideChar const * const ok = StringTable::LoadString("GUI:Ok", nullptr, NetShareFile, 0xB94);         // 0x831A30
		WideChar const * const cancel = StringTable::LoadString("GUI:Cancel", nullptr, NetShareFile, 0xB95); // 0x82635C
		WWMessageBox box(u" "); // 0x82083C
		if (box.Process(text, ok, cancel, nullptr, false) != 0) { // 0x5D3490
			return false;
		}
	}
	MPGameModeClass * const current = session.MPGameMode;
	if (mode != current) {
		if (current != nullptr) {
			current->vt_entry_9C(); // slot 39 (+0x9C)
		}
		session.MPGameMode = mode;
		session.Config.ScenarioIndex = index;            // 0xA8B254
		session.Config.MPModeIndex = mode->MPModeIndex;   // +0x28 into 0xA8B250
		mode->vt_entry_20(); // slot 8 (+0x20)
	}
	session.Config.ScenarioIndex = index;
	mode->vt_entry_24();     // slot 9 (+0x24)
	mode->vt_entry_18();     // slot 6 (+0x18), its answer dropped
	mode->UnfixAlliances();  // slot 31 (+0x7C), its answer dropped
	UI::CloseDialog(window, 1); // 0x7757E0
	void * lobby = UI::FindDialog(0xC2); // 0x775940
	if (lobby == nullptr) {
		lobby = UI::FindDialog(0xC9);
	}
	if (lobby == nullptr) {
		lobby = UI::FindDialog(0xBC);
	}
	if (lobby == nullptr) {
		lobby = UI::FindDialog(0xBD);
	}
	Platform::Send_Message(Platform::Get_Dialog_Item(lobby, 0x6EC), 0x4B2, 0,
		reinterpret_cast<std::intptr_t>(mode->UIName.PeekBuffer())); // +0x20; 0x7B7140
	int const chosen = session.Config.ScenarioIndex;
	if (chosen >= 0 && chosen < session.MultiMission.Count) {
		if (::MultiMission const * const map = session.MultiMission.Items[chosen]) {
			Platform::Send_Message(Platform::Get_Dialog_Item(lobby, 0x5A8), 0x4B2, 0,
				reinterpret_cast<std::intptr_t>(map->Description)); // +0x00
		}
	}
	mode->vt_entry_60(); // slot 24 (+0x60), its answer dropped
	return true;
}

// ---- Wave 26 (w26a13): two row functions no caller reaches.

// gamemd 0x5ED270 NetShare::Set_Row_Kind(HWND, int, int) (?)
void NetShare::Set_Row_Kind(void * dialog, int id, int kind)
{
	NodeNameType * const node = SlotNode(kind); // in line (0x5E9800's body)
	// 0x5E9AA0's body in line: the combo hidden, the item whose data is
	// the node selected, the combo shown.
	Select_Item_Data(dialog, id, reinterpret_cast<std::intptr_t>(node));
	Row_Node_Changed(dialog, id, node, 0); // 0x5EC9F0
}

// gamemd 0x5EC290 NetShare::Reset_Rows_From(HWND, int) (?)
void NetShare::Reset_Rows_From(void * dialog, int first)
{
	int const limit = Most_Rows(); // in line (0x5E6440's body)
	for (int row = first; row < 8; ++row) {
		int const id = RowControlId(row); // in line: 0x411 .. 0x418
		if (row != ObserverRow) { // 0x8316A4, read each time
			Row_Node_Changed(dialog, id, row < limit ? OpenSlot : ClosedSlot, 1); // 0xAC119C, 0xAC11A0; 0x5EC9F0
		}
	}
	HideRowsFrom(dialog, first); // 0x5EBC00
	if (WOL::Chat != nullptr) { // 0xAC116C
		WOL::Refresh_Lobby_Lists_Plain(); // 0x785360
	} else {
		Refresh_Player_List_Jump(); // 0x5DAFD0
	}
	Send_Game_Options(true, false); // 0x5E32D0, a tail jump
}
