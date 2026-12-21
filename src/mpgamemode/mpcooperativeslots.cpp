#include "mpgamemode/mpgamemodeclass.h"

#include "coopcamp/campscore.h"
#include "coopcamp/coopcampaignclass.h"
#include "coopcamp/coopcampaignini.h"
#include "display/displayclass.h"
#include "event/eventclass.h"
#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "game/gametime.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxmanagerclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "lobby/lobby.h"
#include "messagelist/messagelistclass.h"
#include "platform/window.h"
#include "platform/wprintf.h"
#include "rules/rulesclass.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "session/multimission.h"
#include "session/netsharelobby.h"
#include "session/netsharesetup.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/stricmp.h"
#include "text/stringtable.h"
#include "ui/gadgetclass.h"
#include "ui/tooltipmanager.h"
#include "winsock/winsockinterfaceclass.h"
#include "wol/ladders.h"
#include "wol/options.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

// Wave 23a: the co-operative mode's slots 19, 24, 40 and 43, which wave
// 22b left out (the rest of the mode is mpcooperative.cpp).

namespace {

char const SourceFile[] = "D:\\ra2mdpost\\MPCoop.cpp"; // 0x82DC4C

// The empty wide string at 0x887734.
WideChar const EmptyName[1] = {0};

// swprintf (0x7CA564) into a buffer of `capacity` characters.
void Format_Wide(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
}

// The first map of the session's list (slot 19's list) whose file name
// (+0x58) is `fileName` (case folded), null for none. The executable's
// loop keeps going after a match without comparing again.
MultiMission * Find_Map(DynamicVectorClass<MPTeam *> const * list, char const * fileName)
{
	MultiMission * found = nullptr;
	for (int i = 0; i < list->Count; ++i) { // +0x10
		if (found != nullptr) {
			break;
		}
		// The list's items are the session's maps (MultiMission *) in
		// this mode, whatever the base slot's parameter type says.
		MultiMission * const mission = reinterpret_cast<MultiMission *>(list->Items[i]); // +0x04
		if (Game_stricmp(mission->FileName, fileName) == 0) { // +0x58; 0x7C8D20
			found = mission;
		}
	}
	return found;
}

} // namespace

// gamemd 0x5C3B10 MPCooperativeClass::DrawTeamDropdown(HWND, DynamicVectorClass<MPTeam*>*, MPTeam*)
void MPCooperativeClass::DrawTeamDropdown(void * window, DynamicVectorClass<MPTeam *> * teams, MPTeam * team)
{
	// In this mode slot 19 fills the lobby's map list box `window` with
	// the campaigns: `teams` is the session's map list
	// (DynamicVectorClass<MultiMission *>), `team` is not read.
	static_cast<void>(team);
	unknown_4 = true; // +0x04
	if (ScoreScreen == nullptr) { // +0x50
		ScoreScreen = new CampaignScoreClass; // 8 bytes, 0x46D330
	}
	Platform::Send_Message(window, 0x184, 0, 0); // LB_RESETCONTENT
	SavedGameListed = false; // +0x49
	if (Campaign == nullptr) { // +0x40
		if (NodeNameType::Array.Count == 2) { // 0xA8DA84
			Campaign = new CoopCampaignClass(NodeNameType::Array.Items[0]->Name, NodeNameType::Array.Items[1]->Name); // 0x70 bytes, 0x49B660
		}
	} else if (NodeNameType::Array.Count != 2) {
		Campaign->SetPlayerNames(EmptyName, EmptyName); // 0x49B760, 0x887734
	}

	if (Campaigns.Count == 0) { // +0x334
		int count = 0;
		CoopCampaignINIClass::Instance.GetCount(&count); // 0x49E4F0, its answer dropped
		for (int i = 0; i < count; ++i) {
			CoopCampaignClass * const campaign = new CoopCampaignClass; // 0x70 bytes, 0x49B610
			campaign->SetCampaign(i); // 0x49CAF0
			// AddItem in line. Modelling (as in Add_Campaigns): a campaign
			// the list cannot take (its growth failing, an allocation that
			// does not fail here) is freed; the executable drops it, a leak
			// no mod can see.
			if (!Campaigns.AddItem(campaign)) {
				delete campaign;
			}
		}
	}

	// The campaigns' names (a DynamicVectorClass<WideChar *> on the stack,
	// growth 10; GetNames sets its capacity and fills the copies).
	DynamicVectorClass<WideChar *> names;
	names.CapacityIncrement = 10;
	CoopCampaignINIClass::Instance.GetNames(names); // 0x49E740
	int const total = names.Capacity; // the copies fill the capacity
	int row = 0;
	for (; row < total; ++row) {
		if (names.Items[row] == nullptr) {
			continue;
		}
		// GetMapName (0x49D070, its answer dropped) writes null first: a
		// campaign without a map name formats "(null).MAP" as the C
		// library prints it.
		char * mapName = nullptr;
		if constexpr (Fixes::Enabled) {
			// FIX MPCoopTeamCampaignBound: the executable asks
			// Campaigns.Items[row] for any row of the names, one past the
			// list among them (a word past its storage taken for a
			// campaign); this asks no campaign then (no name).
			if (row < Campaigns.Count) {
				static_cast<void>(Campaigns.Items[row]->GetMapName(mapName, -1));
			}
		} else {
			static_cast<void>(Campaigns.Items[row]->GetMapName(mapName, -1)); // +0x328; past the list for a row past it
		}
		char const * const shown = mapName != nullptr ? mapName : "(null)";
		char fileName[0x104];
		if constexpr (Fixes::Enabled) {
			std::snprintf(fileName, sizeof(fileName), "%s.MAP", shown); // FIX MPCoopMapFileNameBound
		} else {
			std::sprintf(fileName, "%s.MAP", shown); // 0x82DEA0, unbounded
		}
		MultiMission * const mission = Find_Map(teams, fileName);
		if (mission != nullptr) {
			WideChar line[0x104];
			Format_Wide(line, 0x104, u"%d. %s", row + 1, names.Items[row]); // 0x82DF40
			Platform::Send_Message(window, 0x4CD, 0, reinterpret_cast<std::intptr_t>(line));
			// Quirk kept: the item data goes to the campaign's index, not
			// to the row the list box gave the line.
			Platform::Send_Message(window, 0x19A, static_cast<std::uintptr_t>(row), reinterpret_cast<std::intptr_t>(mission)); // LB_SETITEMDATA
		} else {
			Debug::Log("@@@@ Could not find %s for %s\n", fileName, names.Items[row]); // 0x82DF20 (the name is wide)
		}
		::operator delete(names.Items[row]); // 0x7C8B3D
	}

	if (Campaign != nullptr && Campaign->HasSavedProgress() && !SavedGameListed) { // 0x49D120
		char fileName[0x104];
		Campaign->IsSavedCampaignOver(fileName); // 0x49D390, "Map<n>"
		std::strncat(fileName, ".MAP", sizeof(fileName) - std::strlen(fileName) - 1); // 0x82DF18
		MultiMission * const mission = Find_Map(teams, fileName);
		if (mission != nullptr) {
			WideChar const * const text = StringTable::LoadString("TXT_COOP_USE_SAVE", nullptr, SourceFile, 0x6BE); // 0x82DF04
			Platform::Send_Message(window, 0x4CD, 0, reinterpret_cast<std::intptr_t>(text));
			Platform::Send_Message(window, 0x19A, static_cast<std::uintptr_t>(row), reinterpret_cast<std::intptr_t>(mission));
			SavedGameListed = true;
		}
	}
	Platform::Send_Message(window, 0x186, 0, 0); // LB_SETCURSEL
	// The names' vector is destroyed (vtable 0x7ECD0C): its storage freed.
}

// gamemd 0x5C2680 MPCooperativeClass::vt_entry_60()
bool MPCooperativeClass::vt_entry_60()
{
	if (Campaign == nullptr) { // +0x40
		return false;
	}
	Campaign->GetCampaignIndex(CampaignChoice); // 0x49BC80, +0x33C
	void * const dialog = NetShare::Lobby_Dialog(); // 0x5E26C0
	if (dialog != nullptr && Unknown_340) { // +0x340
		Refresh_Lobby(dialog); // 0x5C2500
		Unknown_340 = false;
	}
	return Campaign->Send_Options(); // 0x49D680
}

// gamemd 0x5C3710 MPCooperativeClass::vt_entry_A0(DWORD)
void MPCooperativeClass::vt_entry_A0(unsigned playerWins)
{
	// Whether a human house is still in the game.
	bool humanLeft = false;
	for (int i = 0; i < HouseClass::ArrayCount; ++i) { // 0xA80238
		HouseClass * const house = HouseClass::ArrayItems[i]; // 0xA8022C
		if (house != nullptr && house->IsControlledByHuman() && !house->Defeated) { // 0x50B730; +0x1F5
			humanLeft = true;
		}
	}
	Debug::Log("@@@@ End-of-Game: PlayerWins:%d, win:%d\n", playerWins, humanLeft ? 1 : 0); // 0x4068E0, 0x82DED8
	if (humanLeft) {
		int const color = GadgetClass::GetColorScheme(); // 0x4E12D0
		if (Campaign != nullptr) {
			Campaign->NextMap(); // 0x49B930
			bool const saved = Campaign->SaveProgress(); // 0x49C5A0
			int const timeout = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->MessageDelay, 900.0)); // +0x14C0; 0x7E27F8
			WideChar const * const text = saved
				? StringTable::LoadString("TXT_COOP_SAVE_SUCCESS", nullptr, SourceFile, 0x5A8) // 0x82DEC0
				: StringTable::LoadString("TXT_COOP_SAVE_FAILED", nullptr, SourceFile, 0x5AA); // 0x82DEA8
			MessageListClass::Instance.AddMessage(nullptr, 0, text, color, 0x16, timeout, false); // 0xA8BC60, 0x5D3BA0
		}
	}

	// The campaign's next map becomes the scenario. GetMapName (0x49D070,
	// its answer dropped) writes null first: a campaign that gives no name
	// formats "(null).MAP" as the C library prints it.
	char * mapName = nullptr;
	if constexpr (Fixes::Enabled) {
		// FIX MPCoopNextMapNullCampaign: the executable asks a null
		// campaign its map name (a read through null); this gives no name
		// then.
		if (Campaign != nullptr) {
			static_cast<void>(Campaign->GetMapName(mapName, -1));
		}
	} else {
		static_cast<void>(Campaign->GetMapName(mapName, -1)); // through null without a campaign
	}
	char const * const shown = mapName != nullptr ? mapName : "(null)";
	char fileName[0x104];
	auto const format = [&fileName, shown]() {
		if constexpr (Fixes::Enabled) {
			std::snprintf(fileName, sizeof(fileName), "%s.MAP", shown); // FIX MPCoopMapFileNameBound
		} else {
			std::sprintf(fileName, "%s.MAP", shown); // 0x82DEA0, unbounded
		}
	};
	format();
	ScenarioClass * const scenario = ScenarioClass::Instance; // 0xA8B230
	std::memcpy(scenario->NextScenario, fileName, sizeof(scenario->NextScenario)); // +0x04, strcpy in line
	scenario->CampaignIndex = -1; // +0x34CC
	scenario->SkipScore = true;   // +0x34AE
	SessionClass & session = SessionClass::Instance;
	format(); // again
	for (int i = 0; i < session.MultiMission.Count; ++i) { // 0xA8B8D8
		if (std::strncmp(fileName, session.MultiMission.Items[i]->FileName, 0x104) == 0) { // +0x58; 0x7CA610
			session.Config.ScenarioIndex = i; // 0xA8B254
			break;
		}
	}
	NetShare::Choose_Scenario(session.Config.ScenarioIndex); // 0x5E7BF0
	scenario->SkipScore = true;      // +0x34AE
	scenario->EndOfGame = false;     // +0x34AC
	scenario->SkipMapSelect = true;  // +0x34B0
	scenario->OneTimeOnly = false;   // +0x34AF

	// The settings kept for the rematch (slot 43 puts them back).
	OwnNode = 0; // +0x54
	for (int i = 0; i < NodeNameType::Array.Count; ++i) {
		if (session.RouterAddress == *reinterpret_cast<IPXAddressClass const *>(NodeNameType::Array.Items[i]->Address)) { // 0xA8BB1C; +0x28; 0x53EE70
			OwnNode = i;
		}
	}
	std::memcpy(static_cast<void *>(SavedAddresses), static_cast<void const *>(session.unknown_2994), sizeof(SavedAddresses)); // +0xC4 <- 0xA8DBCC, 0x18 words
	std::memcpy(SavedFirewall, session.PlayerFirewall, sizeof(SavedFirewall)); // +0x124 <- 0xA8DC2C
	std::memcpy(Saved_2FF8, session.unknown_2FF8, sizeof(Saved_2FF8));       // +0x144 <- 0xA8E230
	std::memcpy(SavedPorts, session.Ports, sizeof(SavedPorts));               // +0x194 <- 0xA8E2B2
	// wcscpy (0x7CA489) of the host's name: both are 21 or more units.
	std::memcpy(SavedMasterName, session.MasterPlayerName, sizeof(session.MasterPlayerName)); // +0x164 <- 0xA8E258
	SavedMasterID = session.MasterPlayerID;     // +0x190 <- 0xA8E2AC
	SavedSide = session.idxSide;                // +0x70 <- 0xA8B3AC
	SavedSeed = Unsorted::Seed;                 // +0x9C <- 0xA8ED94
	Saved_822CF4 = Unsorted::TechLevel;         // +0xA0 <- 0x822CF4
	GameOptionsType const & config = session.Config;
	SavedUnitCount = config.UnitCount;          // +0xA4 <- 0xA8B270
	SavedMoney = config.Money;                  // +0xA8 <- 0xA8B25C
	SavedFogOfWar = config.FogOfWar;            // +0xAC <- 0xA8B31F
	SavedBridgeDestruction = config.BridgeDestruction; // +0xAD <- 0xA8B260
	SavedCrates = config.Crates;                // +0xAE <- 0xA8B261
	SavedMCVRedeploy = config.MCVRedeploy;      // +0xAF <- 0xA8B320
	SavedAlliesAllowed = config.AlliesAllowed;  // +0xB0 <- 0xA8B31C
	SavedHarvesterTruce = config.HarvesterTruce; // +0xB1 <- 0xA8B31D
	SavedBases = config.Bases;                  // +0xB2 <- 0xA8B258
	SavedCaptureTheFlag = config.CaptureTheFlag; // +0xB3 <- 0xA8B31E
	SavedAIPlayers = config.AIPlayers;          // +0xB4 <- 0xA8B274
	SavedAIDifficulty = config.AIDifficulty;    // +0xB8 <- 0xA8B278
	SavedShortGame = config.ShortGame;          // +0xBC <- 0xA8B262
	SavedSWAllowed = config.SWAllowed;          // +0xBD <- 0xA8B263
	SavedBuildOffAlly = config.BuildOffAlly;    // +0xBE <- 0xA8B264
	SavedMultiEngineer = config.MultiEngineer;  // +0xBF <- 0xA8B26C
	SavedGameSpeed = config.GameSpeed;          // +0xC0 <- 0xA8B268

	session.MultiplayerObserver = 0; // 0xA8B538
	DisplayClass & display = DisplayClass::Instance; // 0x87F7E8
	display.SetActiveFoundation(nullptr); // 0x4A8BF0
	display.CurrentBuilding = nullptr;            // 0x88098C
	display.CurrentBuildingType = nullptr;        // 0x880990
	display.CurrentBuildingOwnerArrayIndex = -1;  // 0x880994
	// The score table's column of this mission cleared (-1) on its four
	// lines (0xA8D23C + (ScoreColumn + 0x1C * line) * 4).
	for (int line = 0; line < 4; ++line) {
		session.Scores[line].Kills[session.ScoreColumn] = -1; // +0x2004; 0xA8D588
	}
}

// gamemd 0x5C46E0 MPCooperativeClass::vt_entry_AC()
void MPCooperativeClass::vt_entry_AC()
{
	SessionClass & session = SessionClass::Instance;
	WOL::WOLGameID = 0;                                        // 0xB779D4
	WOL::ResultsSKU = static_cast<int>(WOL::ProductSKU);       // 0xB77D6C <- 0x84A234
	WOL::Tournament = 0;                                       // 0xB779C4
	Game::StatisticsSent = false;                              // 0xA8F900
	// strcpy (in line) of this computer's nick into PlayerName.
	if constexpr (Fixes::Enabled) {
		// FIX MPCoopNickBound: the executable strcpy's the nick into the
		// 16 bytes of PlayerName unbounded (a longer one runs on into the
		// globals after it); this cuts it there.
		std::strncpy(WOL::PlayerName, InitialValues::g_b73e40.PeekBuffer(), sizeof(WOL::PlayerName) - 1);
		WOL::PlayerName[sizeof(WOL::PlayerName) - 1] = '\0';
	} else {
		std::strcpy(WOL::PlayerName, InitialValues::g_b73e40.PeekBuffer()); // 0xB73E40, 0x7B5400; 0xB77830
	}
	// This computer's node of the last game: its address as the session's
	// route address, its name as the host's (for now).
	NodeNameType const * const own = NodeNameType::Array.Items[OwnNode]; // 0xA8DA78; +0x54
	std::memcpy(static_cast<void *>(&session.RouterAddress), own->Address, sizeof(IPXAddressClass)); // 0xA8BB1C <- +0x28, three words
	std::memcpy(session.MasterPlayerName, own->Name, sizeof(own->Name)); // wcscpy, 0xA8E258
	session.MasterPlayerID = -1;   // 0xA8E2AC
	session.idxSide = SavedSide;   // 0xA8B3AC <- +0x70

	// The other nodes' ports as UDP broadcast addresses, through the
	// Winsock interface (null or not, as in the executable).
	WinsockInterfaceClass * const winsock = WinsockInterfaceClass::Instance; // 0x887628
	if constexpr (Fixes::Enabled) {
		// FIX MPCoopNoWinsockInterface: the executable calls slots 12 and
		// 11 of a null Winsock interface (none made); this adds nothing
		// then.
		if (winsock != nullptr) {
			winsock->Slot_12();
		}
	} else {
		winsock->Slot_12(); // slot 12: the addresses forgotten; through null without one
	}
	// Quirk kept: the address text stays "xxx.xxx.xxx.xxx" (0x82E108 and
	// zeros, 0x20 bytes): only the port of each node is read.
	char const address[0x20] = "xxx.xxx.xxx.xxx";
	for (int i = 1; i < NodeNameType::Array.Count; ++i) {
		unsigned char network[4];
		unsigned char node[8];
		unsigned short port = 0;
		reinterpret_cast<IPXAddressClass const *>(NodeNameType::Array.Items[i]->Address)->Get(network, node, &port); // +0x28; 0x53ED60
		if constexpr (Fixes::Enabled) {
			if (winsock == nullptr) { // FIX MPCoopNoWinsockInterface
				continue;
			}
		}
		winsock->Slot_11(address, port); // slot 11
	}

	// The settings kept by slot 40 put back.
	std::memcpy(static_cast<void *>(session.unknown_2994), static_cast<void const *>(SavedAddresses), sizeof(SavedAddresses)); // 0xA8DBCC
	std::memcpy(session.PlayerFirewall, SavedFirewall, sizeof(SavedFirewall)); // 0xA8DC2C
	std::memcpy(session.unknown_2FF8, Saved_2FF8, sizeof(Saved_2FF8));       // 0xA8E230
	std::memcpy(session.Ports, SavedPorts, sizeof(SavedPorts));               // 0xA8E2B2
	std::memcpy(session.MasterPlayerName, SavedMasterName, sizeof(session.MasterPlayerName)); // wcscpy, +0x164
	session.MasterPlayerID = SavedMasterID; // +0x190
	Unsorted::Seed = SavedSeed;             // +0x9C
	Game::InitRandom();                     // 0x52FC20
	Debug::Log("Setup Rematch: Random Seed = %d\n", Unsorted::Seed); // 0x82E0E4
	Unsorted::TechLevel = Saved_822CF4;     // 0x822CF4
	GameOptionsType & config = session.Config;
	config.UnitCount = SavedUnitCount;
	config.Money = SavedMoney;
	config.FogOfWar = SavedFogOfWar;
	config.BridgeDestruction = SavedBridgeDestruction;
	config.Crates = SavedCrates;
	config.MCVRedeploy = SavedMCVRedeploy;
	config.AlliesAllowed = SavedAlliesAllowed;
	config.HarvesterTruce = SavedHarvesterTruce;
	config.Bases = SavedBases;
	config.CaptureTheFlag = SavedCaptureTheFlag;
	// Quirk kept: AIPlayers (+0xB4) is not put back.
	config.AIDifficulty = SavedAIDifficulty;
	config.ShortGame = SavedShortGame;
	config.SWAllowed = SavedSWAllowed;
	config.BuildOffAlly = SavedBuildOffAlly;
	config.MultiEngineer = SavedMultiEngineer;
	config.GameSpeed = SavedGameSpeed;
	NetShare::Choose_Scenario(config.ScenarioIndex); // 0x5E7BF0
	GameOptionsClass::Instance.GameSpeed = config.GameSpeed; // 0xA8EB60
	ScenarioClass::Instance->TechLevel = config.ScenarioIndex; // +0x1254

	// The network's pace for the game speed (the table 0x5C4C6C).
	switch (config.GameSpeed) {
	case 0:
		Game::Network::MaxAhead = 40; // 0xA8B550
		session.PrecalcDesiredFrameRate = 60; // 0xA8B570
		Game::Network::FrameSendRate = 10; // 0xA8B554
		break;
	case 1:
		Game::Network::MaxAhead = 40;
		session.PrecalcDesiredFrameRate = 45;
		Game::Network::FrameSendRate = 10;
		break;
	case 2:
		Game::Network::MaxAhead = 30;
		session.PrecalcDesiredFrameRate = 30;
		break;
	case 3:
		Game::Network::MaxAhead = 20;
		session.PrecalcDesiredFrameRate = 20;
		break;
	case 4:
		Game::Network::MaxAhead = 20;
		session.PrecalcDesiredFrameRate = 15;
		break;
	case 5:
		Game::Network::MaxAhead = 20;
		session.PrecalcDesiredFrameRate = 12;
		break;
	default:
		Game::Network::MaxAhead = 10;
		session.PrecalcDesiredFrameRate = 10;
		break;
	}
	session.PrecalcMaxAhead = 0; // 0xA8B56C
	if (!unknown_4) { // +0x04
		session.PrecalcDesiredFrameRate = 0;
	}
	// The worst ping of the nodes (WOL::PingTimes, one per node).
	int worst = 0;
	for (int i = 0; i < NodeNameType::Array.Count; ++i) {
		if constexpr (Fixes::Enabled) {
			// FIX MPCoopPingsBound: the executable reads a ping past
			// WOL::PingTimes' eight for each node past the eighth; this
			// stops at eight.
			if (i >= 8) {
				break;
			}
		}
		if (WOL::PingTimes[i] > worst) { // 0xB7790C; past the eight for a ninth node
			worst = WOL::PingTimes[i];
		}
	}
	Game::Network::LatencyFudge = 1; // 0xA8DB9C
	if (worst == 0 || worst == 1000) {
		session.PrecalcDesiredFrameRate = 0;
		Debug::Log("Ping times not available\n"); // 0x82E0B4
	} else {
		Debug::Log("Max ping is %d ms\n", worst); // 0x82E0D0
		if (worst > 1000) {
			Game::Network::LatencyFudge = 2;
		} else if (worst < 600) {
			Game::Network::LatencyFudge = 1;
		}
		// The worst ping in frames (60 a second, signed division), and
		// 120% of it added.
		int retry = worst * 60 / 1000;
		retry += retry * 120 / 100;
		IPXManagerClass::Instance.SetTiming(retry, -1, retry * 8, true); // 0xA8E9C0, 0x540C60
		if (unknown_4) {
			IPXManagerClass::Instance.SetSecondaryTiming(5, -1, 0x78); // 0x540D80
			if (unknown_4) {
				unsigned ahead = 0;
				unsigned const maxAhead = static_cast<unsigned>(Game::Network::MaxAhead);
				switch (Game::Network::LatencyFudge) { // the table 0x5C4C84
				case 0:
				case 1:
					ahead = maxAhead;
					break;
				case 2:
					ahead = (maxAhead >> 1) + maxAhead;
					break;
				case 3:
					ahead = maxAhead * 2;
					break;
				default:
					ahead = static_cast<unsigned>(session.PrecalcMaxAhead);
					break;
				}
				session.PrecalcMaxAhead = static_cast<int>(ahead / 10 * 10);
			}
		}
	}
	session.MaxMaxAhead = Game::Network::MaxAhead; // 0xA8B568
	std::memset(static_cast<void *>(session.MPStats), 0, 0xD0 * 4); // 0xA8B574, rep stosd 0xD0 words
	WOL::Squad1[0] = '\0'; // 0xB77A04
	GameOptionsClass::Instance.GameSpeed = config.GameSpeed; // 0xA8EB60
	WOL::Squad2[0] = '\0'; // 0xB76568
	NetShare::Pregame_Setup(); // 0x5E7460
	EventClass::DoList.Count = 0;  // 0x8B41F8
	EventClass::DoList.Head = 0;   // 0x8B41FC
	EventClass::DoList.Tail = 0;   // 0x8B4200
	EventClass::OutList.Count = 0; // 0xA802C8
	EventClass::OutList.Head = 0;  // 0xA802CC
	EventClass::OutList.Tail = 0;  // 0xA802D0
	if constexpr (Library::Points) {
		Library::Delta6::Reset_Orders(); // LIBRARY Delta6: the orders waiting too
	}
	if constexpr (Fixes::Enabled) {
		// FIX MPCoopNoToolTipManager: the executable calls SetState on a
		// null tool tip manager (none made); this skips the call then.
		if (ToolTipManager::GameInstance != nullptr) {
			ToolTipManager::GameInstance->SetState(false);
		}
	} else {
		ToolTipManager::GameInstance->SetState(false); // 0x887368; 0x7241A0, through null without one
	}
	Debug::Log("@@@@ Before destroying connections players.count() = %d\n", NodeNameType::Array.Count); // 0x82E078, 0xA8DA84
	while (IPXManagerClass::Instance.Num_Connections() != 0) { // 0x540F90
		IPXManagerClass::Instance.Delete_Connection(IPXManagerClass::Instance.Connection_ID(0)); // 0x540FA0, 0x540F00
	}
	if (Game::Network::UseRouteServer) { // 0xA8DBA0
		if (IPXManagerClass::Instance.IPXGlobalConn2 != nullptr) { // 0xA8EA0C
			OwnerTalkClass::Instance.Send_Shutdown(); // 0xB052D0, 0x664530
		}
		Game::Network::UseRouteServer = false;
	}
	Debug::Log("@@@@ After destroying connections players.count() = %d\n", NodeNameType::Array.Count); // 0x82E040
}
