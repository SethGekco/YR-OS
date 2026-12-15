#include "session/sessionclass.h"

#include "library/alpha1.h"
#include "library/alpha5.h"
#include "library/alpha7.h"
#include "library/delta4.h"
#include "library/gamma1.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "runtime/fixes.h"

#include "platform/stricmp.h"

// gamemd 0x4E8030 SessionClass::Instance initializer (?)
// gamemd 0x4E8050 SessionClass::Instance exit routine (?)
// The constructor (0x6970A0) on 0xA8B238, and the destructor's exit
// routine (0x4E8050) registered with atexit.
SessionClass SessionClass::Instance; // 0xA8B238

#include <cstdlib>
#include <cstring>

#include "game/globals.h"
#include "game/initialvalues.h"
#include "ipx/ipxconnclass.h"
#include "runtime/systemtimer.h"
#include "session/wol.h"
#include "ipx/ipxaddressclass.h"

// gamemd 0x6970A0 SessionClass::SessionClass()
SessionClass::SessionClass()
{
	// The members' own constructors ran first in the executable, in the
	// order of their offsets: the three option sets (below), the eight
	// MPStats addresses, the vectors (DynamicVectorClass's defaults), the
	// addresses (IPXAddressClass(): the broadcast address; the route
	// server's at +0x296C is RouteServer::Address and the one at +0x2978
	// UDPInterfaceClass::LoopbackAddress here, statics with their own
	// constructors), the message list (+0xA28; MessageListClass::Instance
	// here), RecordFile
	// (CCFileClass(), 0x473A80) and the eight system-clock countdowns.
	MPGameMode = nullptr; // +0x04
	// The three option sets (+0x18C, +0x208, +0x284) were made by their
	// own constructor (0x697050) with the members.
	for (CDTimerClass & timer : unknown_2F8C) { // +0x2F8C, 0xC apart
		timer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
		timer.TimeLeft = 0;
	}
	unknown_30C8 = false; // +0x30C8 (written again below)
	GameMode = 0;         // +0x00
	CommProtocol = 2;     // +0x14
	// The game options (+0x18): MPModeIndex (+0x18) is not written, nor are
	// the difficulties, starts and allies of the AI slots. Crates,
	// SWAllowed, BuildOffAlly and MCVRedeploy are also Unsorted's names
	// for the same bytes (game/globals.h).
	Config.ScenarioIndex = 0;          // +0x1C
	Config.Bases = true;               // +0x20
	Config.Money = 0;                  // +0x24
	Config.BridgeDestruction = false;  // +0x28
	Config.Crates = false;             // +0x29
	Config.unknown_1D = false;         // +0x35
	Config.UnitCount = 0;              // +0x38
	Config.ShortGame = false;          // +0x2A
	Config.SWAllowed = false;          // +0x2B
	Config.BuildOffAlly = false;       // +0x2C
	Config.GameSpeed = 0;              // +0x30
	Config.MultiEngineer = false;      // +0x34
	Config.AlliesAllowed = false;      // +0xE4 .. +0xE8
	Config.HarvesterTruce = false;
	Config.CaptureTheFlag = false;
	Config.FogOfWar = false;
	Config.MCVRedeploy = false;
	Config.AIDifficulty = 1;           // +0x40
	UniqueID = 0;                      // +0x144
	Handle[0] = 0;                     // +0x148
	idxSide = 0;                       // +0x174
	idxSide2 = -1;                     // +0x178
	PlayerColor = 2;                   // +0x15C
	unknown_160 = -1;                  // +0x160
	Side = idxSide;                    // +0x184
	Side2 = idxSide2;                  // +0x188
	Color = PlayerColor;               // +0x17C
	Color2 = unknown_160;              // +0x180
	WOLTaunts = true;                  // +0x1ED9
	LANTaunts = true;                  // +0x1ED8
	AnimateInternetMessages = true;    // +0x1FC1
	AnimateLanMessages = true;         // +0x1FC0
	std::memset(Ports, 0, sizeof(Ports)); // +0x307A, 16 bytes
	unknown_3078 = false;              // +0x3078
	unknown_306C = false;              // +0x306C
	unknown_306E = 0;                  // +0x306E
	unknown_3070 = 0;                  // +0x3070
	unknown_2FF0 = 0x4E2;              // +0x2FF0
	unknown_2FF4 = 0;                  // +0x2FF4
	unknown_3018 = true;               // +0x3018
	unknown_2F48 = false;              // +0x2F48
	unknown_301C = 0;                  // +0x301C
	// Two globals of the online code are cleared too (rep stos of 0x800 and
	// 0x40 dwords).
	std::memset(WOL::ManglerHosts, 0, sizeof(WOL::ManglerHosts)); // 0xB73E44
	std::memset(WOL::ManglerPorts, 0, sizeof(WOL::ManglerPorts)); // 0xB76338
	MultiplayerObserver = 0;           // +0x300
	Unknown_304 = 0;                   // +0x304
	LastNickSlot = -1;                 // +0x30C
	WOLLimitResolution = false;        // +0x308
	Game::Network::UseRouteServer = false; // +0x2968 (0xA8DBA0, a global here: MERGE)
	std::memset(MasterPlayerName, 0, sizeof(MasterPlayerName)); // +0x3020, 42 bytes
	MasterPlayerID = -1;               // +0x3074
	unknown_308C = 0;                  // +0x308C
	UseRouter = true;                  // +0x3090
	unknown_3094 = -1;                 // +0x3094
	ChoosingHost = false;              // +0x3098
	Game::Network::RouteResponse = 20; // +0x309C (0xA8E2D4, a global here: MERGE)
	unknown_30A0 = 0;                  // +0x30A0
	unknown_30A4 = 0;                  // +0x30A4
	unknown_30A8 = -1;                 // +0x30A8
	RouteServer::OwnPort &= ~0xFFFF;   // +0x2984 (0xA8DBBC, a global here: MERGE): its low word
	field_688 = false;                 // +0x688
	SawCompletion = false;             // +0x689
	OutOfSync = false;                 // +0x68A
	MPlayerMax = 8;                    // +0x310
	Game::Network::MaxAhead = 15;      // +0x318 (0xA8B550, a global here: MERGE)
	MaxMaxAhead = 15;                  // +0x330
	MPlayerCount = 0;                  // +0x314
	Game::Network::FrameSendRate = 5;  // +0x31C (0xA8B554, a global here: MERGE)
	// DesiredFrameRate (+0x320, Game::Network::RequestedFPS) is not written.
	// MPStats (+0x33C, 0xD0 dwords) zeroed after their addresses were made:
	// the addresses end up all zero, not the broadcast address.
	for (MPStatsType & stats : MPStats) {
		std::memset(stats.Name, 0, sizeof(stats.Name));
		stats.MaxRoundTrip = 0;
		stats.Resends = 0;
		stats.Lost = 0;
		stats.PercentLost = 0;
		stats.MaxAvgRoundTrip = 0;
		stats.FrameSyncStalls = 0;
		stats.CommandCoundStalls = 0;
		std::memset(stats.Address.NetworkNumber, 0, sizeof(stats.Address.NetworkNumber));
		std::memset(stats.Address.NodeAddress, 0, sizeof(stats.Address.NodeAddress));
	}
	PrecalcMaxAhead = 0;               // +0x334
	PrecalcDesiredFrameRate = 0;       // +0x338
	Unsorted::EnableMPDebug = false;   // +0x67C (0xA8B8B4, a global here: MERGE)
	Unsorted::DrawMPDebugStats = false; // +0x67D (0xA8B8B5, a global here: MERGE)
	LoadGame = 0;                      // +0x680
	SaveGame = 0;                      // +0x684
	LastMessage[0] = 0;                // +0x1EDA
	unknown_1FBC &= ~1u;               // +0x1FBC: bit 0 cleared
	RecordFile.SetFileName("RECORD.BIN"); // +0x2354, slot 2; the string at 0x83EEAC
	Unsorted::RecordingFlag &= ~7u;    // +0x23C0 (0xA8D5F8, a global here: MERGE): Record, Play, Attract
	HasDestNet = 0;                    // +0x23C4
	unknown_23D4 = false;              // +0x23D4
	unknown_23D5 = true;               // +0x23D5
	InLobby = false;                   // +0x23D6
	Game::NetworkText[0] = 0;          // +0x23D8 (0xA8D610, a global here: MERGE)
	GlobalReceiveProductID = 0;        // +0x25D8
	Suspended = 0;                     // +0x287C
	Game::Network::LatencyFudge = 1;   // +0x2964 (0xA8DB9C, a global here: MERGE)
	PacketBufferLength = 0x22E;        // +0x2808
	for (int & word : unknown_908) {   // +0x908, 8 dwords
		word = 0;
	}
	for (int & word : unknown_928) {   // +0x928, 0x40 dwords
		word = -1;
	}
	ModemFlags |= 1;                   // +0x2880
	PhoneIndex = 0;                    // +0x2884
	SerialDefaults.Port = 0x2F8;       // +0x2888
	SerialDefaults.IRQ = 3;            // +0x288C
	SerialDefaults.Baud = 9600;        // +0x2890
	SerialDefaults.DialMethod = 0;     // +0x2894
	SerialDefaults.InitStringIndex = -1;    // +0x2898
	SerialDefaults.CallWaitStringIndex = 0; // +0x289C
	SerialDefaults.CallWaitString[0] = 0;   // +0x28A8 strcpy of "" (0x889F64)
	unknown_28F8 = 0;                  // +0x28F8
	unknown_30AC = 0x7FFFFFFF;         // +0x30AC
	unknown_30B0 = 0;                  // +0x30B0
	unknown_30B4 = 0;                  // +0x30B4
	unknown_30B8[0] = InitialValues::g_b07740; // +0x30B8 .. +0x30C0
	unknown_30B8[1] = InitialValues::g_b07744;
	unknown_30B8[2] = InitialValues::g_b07748;
	unknown_30C8 = false;              // +0x30C8
	unknown_30CC = 0;                  // +0x30CC
	unknown_30D0 = 0;                  // +0x30D0
	PrintCRCFrame = 0;                 // +0x30D4
	unknown_2878 = false;              // +0x2878
	Config.AIPlayers = 0;              // +0x3C
	for (int i = 0; i < 8; ++i) {
		Config.AISlots.Countries[i] = -1; // +0x64
		Config.AISlots.Colors[i] = -1;    // +0x84
	}
	unknown_0C = 0;                    // +0x0C
	unknown_10 = 0;                    // +0x10
	ScenarioFilename[0] = 0;           // +0x6A8
	unknown_8CC = 0;                   // +0x8CC
	unknown_8D0 = false;               // +0x8D0
	ScenarioMaxPlayers = 0;            // +0x8D4
}

#include "event/eventclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "session/nodenametype.h"
#include "ipx/ipxmanagerclass.h"
#include "map/mapclass.h"
#include "messagelist/messagelistclass.h"
#include "platform/wprintf.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "session/ownertalkclass.h"
#include "text/stringtable.h"
#include "ui/netshare.h"

#include <cstdarg>

namespace {

char const NetDlgSource[] = "D:\\ra2mdpost\\NetDlg.CPP"; // 0x831214

// swprintf (0x7CA564) into a stack buffer of `capacity` characters; the
// executable does not bound it (cut here).
void Format_Text(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
}

} // namespace

// gamemd 0x5DA750 SessionClass::Destroy_Connection(int, int)
void SessionClass::Destroy_Connection(int id, int error)
{
	SessionClass & session = Instance;
	HouseClass * const house = HouseClass::ArrayItems[id]; // 0xA8022C, unchecked
	if (house == nullptr || !house->IsHumanPlayer) { // +0x1EC
		return;
	}
	WideChar text[136];
	text[0] = 0;
	if (error == 1) {
		Format_Text(text, 136, StringTable::LoadString("TXT_CONNECTION_LOST", nullptr, NetDlgSource, 0x1D0),
			house->UIName); // 0x83122C; +0x1602A
	} else if (error == 0) {
		Format_Text(text, 136, StringTable::LoadString("TXT_LEFT_GAME", nullptr, NetDlgSource, 0x1D2),
			house->UIName); // 0x831204
	}
	if (text[0] != 0) { // wcslen 0x7CA405
		int const timeout = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->MessageDelay, 900.0)); // +0x14C0; 0x7E27F8
		MessageListClass::Instance.AddMessage(nullptr, 0, text, house->Type->ColorSchemeIndex, 0x4046, timeout,
			false); // 0x5D3BA0; +0x34 +0xC0
		MapClass::Instance.RedrawSidebar(0); // 0x4F42F0
	}
	IPXManagerClass::Instance.Delete_Connection(id); // 0x540F00 on 0xA8E9C0
	bool chooseHost = true;
	if (error != 0) {
		if (Unsorted::CurrentFrame == 0) { // 0xA8ED84
			house->MarkGameOver(); // 0x4FC980
		} else {
			EventClass const event(HouseClass::CurrentPlayer->ArrayIndex, EventType::RemovePlayer, id); // 0x4C6720
			EventClass::OutList.Add(event); // inlined; dropped when full
		}
	} else {
		chooseHost = false;
		if (session.GameMode == 4) {
			if (WOL::Tournament != 0) { // 0xB779C4
				house->MarkGameOver();
			}
			if (session.GameMode == 4 && Game::Network::UseRouteServer) { // 0xA8DBA0
				OwnerTalkClass::Instance.Remove_Player(id); // 0x6646C0
				chooseHost = true;
			}
		}
	}
	if (chooseHost && session.GameMode == 4 && Game::Network::UseRouteServer && session.Am_I_Master(house)) {
		session.ChoosingHost = true; // 0xA8E2D0
		int const host = OwnerTalkClass::Instance.Choose_Host(); // 0x664440
		HouseClass const * const hostHouse = host != -1 ? HouseClass::ArrayItems[host] : nullptr;
		if (hostHouse != nullptr) {
			if (NodeNameType::Array.Count > 2) { // 0xA8DA84
				IPXAddressClass const * address = nullptr;
				for (int i = 0; i < NodeNameType::Array.Count; ++i) {
					if (NodeNameType::Array.Items[i]->HouseIndex == host) { // +0x6F
						address = reinterpret_cast<IPXAddressClass const *>(NodeNameType::Array.Items[i]->Address); // +0x28
						RouteServer::OwnPort = (RouteServer::OwnPort & ~0xFFFF) | session.Ports[i]; // 0xA8DBBC; 0xA8E2B2
						break;
					}
				}
				// The executable reads the address of a null node when no
				// node has the host's index; the route server's address is
				// left as it is then.
				if (address != nullptr) {
					unsigned char network[4];
					unsigned char node[6];
					address->Get(network, node);              // 0x53EDA0
					RouteServer::Address.Set(network, node, 0); // 0x53ED20 on 0xA8DBA4
				}
				IPXManagerClass::Instance.Set_Second_Address(&RouteServer::Address); // 0x543050
			}
			for (int i = 0; i < 21; ++i) { // wcscpy 0x7CA489 to 0xA8E258 (unbounded there)
				session.MasterPlayerName[i] = hostHouse->UIName[i];
				if (hostHouse->UIName[i] == 0) {
					break;
				}
			}
			session.MasterPlayerID = host; // 0xA8E2AC
			if (session.Am_I_Master(nullptr)) {
				OwnerTalkClass::Instance.Send_Player_List(); // 0x6639D0
			}
		}
	}
	for (int i = 0; i < NodeNameType::Array.Count; ++i) {
		NodeNameType * const node = NodeNameType::Array.Items[i];
		if (node->HouseIndex != id) { // +0x6F
			continue;
		}
		for (NodeNameType *& row : session.PlayerRowNodes) { // 0xA8DA90 .. 0xA8DAB0
			if (row == node) {
				row = NetShare::OpenSlot; // 0xAC119C
				break;
			}
		}
		// The node deleted (0x7C8B3D), then its pointer looked for (slot 4,
		// FindItemIndex: `i`, the first equal) and that entry taken out
		// (inlined).
		int const index = NodeNameType::Array.FindItemIndex(node);
		::operator delete(node);
		NodeNameType::Array.RemoveItem(index);
		session.Remove_Port(i); // 0x69BBF0
		if (session.GameMode == 4 && Game::Network::UseRouteServer) {
			OwnerTalkClass::Instance.Remove_Player(id);
		}
		break;
	}
	--session.MPlayerCount; // 0xA8B54C
}

// gamemd 0x697840 SessionClass::~SessionClass()
SessionClass::~SessionClass()
{
	// Each entry freed and taken out from the front (DynamicVectorClass::
	// RemoveItem(0) inlined: the rest moved down a slot).
	while (InitStrings.Count != 0) {
		::operator delete(InitStrings.Items[0]); // 0x7C8B3D
		InitStrings.RemoveItem(0);
	}
	while (WaitTexts.Count != 0) {
		std::free(WaitTexts.Items[0]); // 0x7C93E8
		WaitTexts.RemoveItem(0);
	}
	// The members' destructors follow (each vector's storage freed when it
	// is its own; the file's buffer and its BufferIOFileClass part,
	// 0x43AE50 and 0x431B80), by the language here.
}

#include "session/multimission.h"

// gamemd 0x69A1F0 SessionClass::Free_Lists() (?)
void SessionClass::Free_Lists()
{
	for (int i = 0; i < MultiMission.Count; ++i) { // +0x6A0
		::MultiMission * const mission = MultiMission.Items[i]; // +0x694
		if (mission != nullptr) {
			// The destructor inlined: Modes (+0x1A4, VectorClass<Wstring>'s
			// vtable 0x7F1294 stored) cleared by VectorClass<Wstring>::Clear
			// (0x69CB00), Players (+0x188, 0x7F1274 stored) by its Clear's
			// work in line, then the free (0x7C8B3D). Here the members'
			// destructors do it: the Wstring vectors' own storage functions
			// (wstring.cpp) delete[] the block as 0x69CB00 does, so the
			// names' buffers are freed too.
			delete mission;
		}
	}
	MultiMission.Clear(); // slot 3
	for (int i = 0; i < InitStrings.Count; ++i) { // +0x2924
		::operator delete(InitStrings.Items[i]); // +0x2918; 0x7C8B3D, unchecked
	}
	InitStrings.Clear(); // slot 3
	for (int i = 0; i < PhoneBook.Count; ++i) { // +0x290C
		PhoneEntryType * const entry = PhoneBook.Items[i]; // +0x2900
		if (entry != nullptr) {
			::operator delete(entry); // 0x7C8B3D
		}
	}
	PhoneBook.Clear(); // slot 3
}

// gamemd 0x69BBE0 SessionClass::IsInGameFrameActive() const
bool SessionClass::IsInGameFrameActive() const
{
	return InGameFrameActive;
}

#include "house/houseclass.h"
#include "platform/wcsicmp.h"

// gamemd 0x697E70 SessionClass::Am_I_Master(HouseClass*)
bool SessionClass::Am_I_Master(HouseClass * who) const
{
	if (who == nullptr) {
		who = HouseClass::CurrentPlayer;
	}
	// On the internet the master is the house recorded by id, or by name
	// when no id is set.
	if (GameMode == static_cast<int>(::GameMode::Internet) && who != nullptr) {
		if (MasterPlayerID != -1) {
			return who->ArrayIndex == MasterPlayerID;
		}
		if (Platform_Wcsicmp(who->UIName, MasterPlayerName) == 0) {
			return true;
		}
	}
	// Otherwise the first human house still in the game is the master.
	for (int i = 0; i < HouseClass::ArrayCount; ++i) {
		HouseClass const * house = HouseClass::ArrayItems[i];
		if (house->IsHumanPlayer && !house->Defeated) {
			return who == house;
		}
	}
	return false;
}

#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"

// gamemd 0x69B700 SessionClass::GetChosenSide() const (?)
int SessionClass::GetChosenSide() const
{
	return idxSide2 != -2 ? idxSide : -2; // +0x178, +0x174
}

// gamemd 0x69B720 SessionClass::GetChosenColor() const (?)
int SessionClass::GetChosenColor() const
{
	return unknown_160 != -2 ? PlayerColor : -2; // +0x160, +0x15C
}

// gamemd 0x69AE70 SessionClass::IsRandomMap() const (?)
bool SessionClass::IsRandomMap() const
{
	return Platform_Stricmp(ScenarioFilename, "RandMap.Sed") == 0; // +0x6A8; the string at 0x82BC30
}

// gamemd 0x69B760 SessionClass::SetSide(int, bool) (?)
void SessionClass::SetSide(int side, bool random)
{
	if (side == -2) {
		int last = 9;
		if constexpr (Library::Points) {
			// LIBRARY Alpha1 NewPlayableCountries (1.02): Random reaches the
			// countries past the tenth.
			last = Library::Alpha1::Last_Random_Country();
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 RandomSelectionWeight= (Ares 0.1): any
			// Multiplay country, by its weight.
			int const weighted = random ? Library::Gamma1::Random_Country() : -1;
			if (weighted != -1) {
				Side = weighted;
			} else {
				Side = random ? ScenarioClass::Instance->Random.RandomRanged(0, last) : 0;
			}
		} else {
			Side = random ? ScenarioClass::Instance->Random.RandomRanged(0, last) : 0; // 0xA8B230 +0x218; 0x65C7E0; +0x184
		}
		Side2 = -2; // +0x188
	} else {
		Side = side;
		Side2 = -1;
	}
	idxSide = Side;   // +0x174
	idxSide2 = Side2; // +0x178
}

// gamemd 0x69B7E0 SessionClass::SetColor(int, bool) (?)
void SessionClass::SetColor(int color, bool random)
{
	if (color == -2) {
		if (!random) {
			Color = 0; // +0x17C
		} else {
			// The lobby's list is this session's member at +0x283C
			// (NodeNameType::Array, 0xA8DA74, of the one session).
			auto const taken = [](int candidate) {
				for (int i = 0; i < NodeNameType::Array.Count; ++i) { // +0x284C
					NodeNameType const * const node = NodeNameType::Array.Items[i]; // +0x2840
					int const used = node->InitialColor == -2 && node->Color == -1 ? -2 : node->Color; // +0x57, +0x53
					if (used == candidate) {
						return true;
					}
				}
				return false;
			};
			int candidate;
			for (;;) {
				candidate = ScenarioClass::Instance->Random.RandomRanged(0, 7); // 0x65C7E0
				if (candidate == -2) { // never: the range is 0 to 7
					break;
				}
				if (taken(candidate)) {
					continue;
				}
				bool aiHasIt = false;
				for (int slot = 0; slot < 8; ++slot) {
					if (Config.AISlots.Colors[slot] == candidate) { // +0x84
						aiHasIt = true;
						break;
					}
				}
				if (!aiHasIt) {
					break;
				}
			}
			Color = candidate;
		}
		Color2 = -2; // +0x180
	} else {
		Color = color;
		Color2 = -1;
	}
	PlayerColor = Color;  // +0x15C
	unknown_160 = Color2; // +0x160
}

#include "text/stringtable.h"

#include <cstdlib>

// gamemd 0x6977C0 SessionClass::LoadWaitTexts() (?)
void SessionClass::LoadWaitTexts()
{
	static char const * const labels[4] = {
		"TXT_CWAIT_STAR70", "TXT_CWAIT_70NUM", "TXT_CWAIT_1170", "TXT_CUSTOM", // 0x83ED04
	};
	for (char const * label : labels) {
		WideChar const * const text = StringTable::LoadString(label, nullptr, "D:\\ra2mdpost\\Session.CPP", 0x251); // 0x734E60
		// _wcsdup (0x7DDE13): wcslen, malloc, wcscpy; null when malloc fails.
		std::size_t length = 0;
		while (text[length] != 0) {
			++length;
		}
		WideChar * const copy = static_cast<WideChar *>(std::malloc((length + 1) * sizeof(WideChar)));
		if (copy != nullptr) {
			for (std::size_t i = 0; i <= length; ++i) {
				copy[i] = text[i];
			}
		}
		// DynamicVectorClass::AddItem inlined (+0x292C): grown by its
		// increment through the SetCapacity slot when full.
		WaitTexts.AddItem(copy);
	}
}

#include "audio/volumestruct.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "ui/wwmouseclass.h"
#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "game/game.h"
#include "movie/movie.h"
#include "ui/tooltipmanager.h"

int SessionClass::SavedGameSpeed = -1;             // 0x83ED20
AudioLevelsTag * SessionClass::PausedLevels = nullptr; // 0x87E758

// gamemd 0x69BAB0 SessionClass::Resume()
void SessionClass::Resume()
{
	if (InGameFrameActive || !Game::IsActive) { // +0x30D8; 0xA8E9A0
		return;
	}
	InGameFrameActive = true;
	if (SavedGameSpeed == -1) {
		SavedGameSpeed = GameOptionsClass::Instance.GameSpeed; // 0xA8EB60
	}
	if (GameMode == static_cast<int>(::GameMode::Campaign)) { // +0x00
		// LIBRARY Delta4 CampaignDefaultGameSpeed= (Phobos 0.4).
		GameOptionsClass::Instance.GameSpeed = Library::Points ? Library::Delta4::Campaign_Speed() : 2;
	}
	if (!ScenarioClass::Instance->UserInputLocked) { // 0xA8B230; +0x35A2
		ScenarioClass::LockUserInput();                                   // 0x684240
		ScenarioClass::InputUnlockFrame = Unsorted::CurrentFrame + 3;    // 0xB07784; 0xA8ED84
	}
	if (!WWMouseClass::Instance->IsCaptured()) { // 0x887640; slot 7
		WWMouseClass::Instance->CaptureMouse();   // slot 6
	}
	// A tail jump; the pointer is not checked.
	PausedLevels->Volume.Set(0x4000); // 0x407150
}

// gamemd 0x69BB40 SessionClass::Pause() (?)
void SessionClass::Pause()
{
	if (!InGameFrameActive) { // +0x30D8
		return;
	}
	InGameFrameActive = false;
	if (SavedGameSpeed != -1) { // 0x83ED20
		GameOptionsClass::Instance.GameSpeed = SavedGameSpeed; // 0xA8EB60
		SavedGameSpeed = -1;
	}
	Game::PauseStub();           // 0x532130
	Game::StopInGameMovies();    // 0x5BF450
	Audio::StopEffects();        // 0x406E80
	VocClass::StopAllTracked();  // 0x750FA0
	VoxClass::Reset();           // 0x7535D0
	VoxClass::HaltSecondStream(); // 0x752CA0
	// The pointer is not checked, as in Resume.
	PausedLevels->Volume.Set(0x4000); // 0x407150
	if (ToolTipManager::GameInstance != nullptr) { // 0x887368
		ToolTipManager::GameInstance->SetState(false); // 0x7241A0
	}
	if (WWMouseClass::Instance->IsCaptured()) { // 0x887640; slot 7
		WWMouseClass::Instance->ReleaseMouse();  // slot 5
	}
	WWMouseClass::Instance->HideCursor(); // slot 3
	ScenarioClass::InputUnlockFrame = 0;  // 0xB07784
}

#include "session/nodenametype.h"

// gamemd 0x69BC20 SessionClass::Port_Of_House(int) const (?)
unsigned short SessionClass::Port_Of_House(int house) const
{
	// The answer is a word; the executable leaves the loop counter's high
	// half above it.
	for (int i = 0; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84
		if (NodeNameType::Array.Items[i]->HouseIndex == house) { // +0x6F
			return i < 8 ? Ports[i] : 0; // +0x307A; past the eighth the executable reads on
		}
	}
	return 0;
}

// gamemd 0x69BBF0 SessionClass::Remove_Port(int) (?)
void SessionClass::Remove_Port(int index)
{
	// A negative index moves the words before Ports in the executable
	// (the loop starts there); from 0 here.
	for (int i = index < 0 ? 0 : index; i < 7; ++i) {
		Ports[i] = Ports[i + 1]; // +0x307A
	}
}

#include "text/convert.h"

// gamemd 0x69BC60 SessionClass::Row_Of_Node(int) (?)
int SessionClass::Row_Of_Node(int node) const
{
	for (int row = 0; row < 8; ++row) { // 0xA8DA90 .. 0xA8DAB0
		// Both names through the text ring, the node's first (read
		// unchecked, as the executable does).
		char const * const name = WideToCharRing(NodeNameType::Array.Items[node]->Name); // 0xA8DA78; 0x7350C0
		NodeNameType const * const entry = PlayerRowNodes[row];
		// The node's Name is at +0: an empty row narrows to a null text.
		char const * const rowName = WideToCharRing(entry != nullptr ? entry->Name : nullptr);
		if constexpr (Fixes::Enabled) {
			// FIX RowOfNodeEmptyRow: the executable hands _stricmp the null
			// text of an empty row (read through, a fault); this lets an
			// empty row match nothing.
			if (rowName == nullptr) {
				continue;
			}
		}
		if (Platform_Stricmp(name, rowName) == 0) { // 0x7C8D20
			return row;
		}
	}
	return 0;
}

#include "platform/com.h"
#include "trigger/triggerimage.h"

#include <cstring>

// gamemd 0x69B560 GameOptionsType::Save(IStream *) (?)
bool GameOptionsType::Save(IStream * stream) const
{
	if (stream == nullptr) {
		return false;
	}
	unsigned char size[4];
	TriggerImage::Put32(size, 0, ImageSize);
	if (static_cast<int>(stream->Write(size, 4, nullptr)) < 0) { // slot +0x10
		return false;
	}
	// The second write's length is the word just written (read back from
	// the local), 0x12C.
	unsigned char image[ImageSize];
	Pack_Image(image);
	return static_cast<int>(stream->Write(image, TriggerImage::Get32(size, 0), nullptr)) >= 0;
}

// gamemd 0x69B5B0 GameOptionsType::Load(IStream *) (?)
bool GameOptionsType::Load(IStream * stream)
{
	if (stream == nullptr) {
		return false;
	}
	// The size goes into the stack slot of the stream argument, so a short
	// read leaves the rest of that address there (here the slot starts as
	// the stream's low 32 bits; any such word but 0x12C fails below).
	unsigned char size[4];
	TriggerImage::Put32(size, 0, TriggerImage::IdOf(stream));
	if (static_cast<int>(stream->Read(size, 4, nullptr)) < 0) { // slot +0x0C
		return false;
	}
	if (TriggerImage::Get32(size, 0) != static_cast<unsigned>(ImageSize)) {
		return false;
	}
	// The bytes are read over the object itself: a short or failed read
	// leaves the rest as it was.
	unsigned char image[ImageSize];
	Pack_Image(image);
	long const result = stream->Read(image, ImageSize, nullptr);
	Unpack_Image(image);
	ScenarioIndex = -1; // +0x04, before the read's answer is looked at
	return static_cast<int>(result) >= 0;
}

void GameOptionsType::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	std::memset(image, 0, ImageSize);
	Put32(image, 0x00, static_cast<unsigned>(MPModeIndex));
	Put32(image, 0x04, static_cast<unsigned>(ScenarioIndex));
	image[0x08] = Bases ? 1 : 0;
	Put32(image, 0x0C, static_cast<unsigned>(Money));
	image[0x10] = BridgeDestruction ? 1 : 0;
	image[0x11] = Crates ? 1 : 0;
	image[0x12] = ShortGame ? 1 : 0;
	image[0x13] = SWAllowed ? 1 : 0;
	image[0x14] = BuildOffAlly ? 1 : 0;
	Put32(image, 0x18, static_cast<unsigned>(GameSpeed));
	image[0x1C] = MultiEngineer ? 1 : 0;
	image[0x1D] = unknown_1D ? 1 : 0;
	Put32(image, 0x20, static_cast<unsigned>(UnitCount));
	Put32(image, 0x24, static_cast<unsigned>(AIPlayers));
	Put32(image, 0x28, static_cast<unsigned>(AIDifficulty));
	int const * const slots[5] = {AISlots.Difficulties, AISlots.Countries, AISlots.Colors, AISlots.Starts,
		AISlots.Allies};
	for (int list = 0; list < 5; ++list) {
		for (int i = 0; i < 8; ++i) {
			Put32(image, 0x2C + 0x20 * list + 4 * i, static_cast<unsigned>(slots[list][i]));
		}
	}
	image[0xCC] = AlliesAllowed ? 1 : 0;
	image[0xCD] = HarvesterTruce ? 1 : 0;
	image[0xCE] = CaptureTheFlag ? 1 : 0;
	image[0xCF] = FogOfWar ? 1 : 0;
	image[0xD0] = MCVRedeploy ? 1 : 0;
	for (int i = 0; i < 45; ++i) {
		Put16(image, 0xD2 + 2 * i, MapDescription[i]);
	}
}

void GameOptionsType::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	MPModeIndex = static_cast<int>(Get32(image, 0x00));
	ScenarioIndex = static_cast<int>(Get32(image, 0x04));
	Bases = image[0x08] != 0;
	Money = static_cast<int>(Get32(image, 0x0C));
	BridgeDestruction = image[0x10] != 0;
	Crates = image[0x11] != 0;
	ShortGame = image[0x12] != 0;
	SWAllowed = image[0x13] != 0;
	BuildOffAlly = image[0x14] != 0;
	GameSpeed = static_cast<int>(Get32(image, 0x18));
	MultiEngineer = image[0x1C] != 0;
	unknown_1D = image[0x1D] != 0;
	UnitCount = static_cast<int>(Get32(image, 0x20));
	AIPlayers = static_cast<int>(Get32(image, 0x24));
	AIDifficulty = static_cast<int>(Get32(image, 0x28));
	int * const slots[5] = {AISlots.Difficulties, AISlots.Countries, AISlots.Colors, AISlots.Starts, AISlots.Allies};
	for (int list = 0; list < 5; ++list) {
		for (int i = 0; i < 8; ++i) {
			slots[list][i] = static_cast<int>(Get32(image, 0x2C + 0x20 * list + 4 * i));
		}
	}
	AlliesAllowed = image[0xCC] != 0;
	HarvesterTruce = image[0xCD] != 0;
	CaptureTheFlag = image[0xCE] != 0;
	FogOfWar = image[0xCF] != 0;
	MCVRedeploy = image[0xD0] != 0;
	for (int i = 0; i < 45; ++i) {
		MapDescription[i] = static_cast<unsigned short>(Get16(image, 0xD2 + 2 * i));
	}
}

#include "ipx/ipxmanagerclass.h"
#include "ipx/nullmodemclass.h"
#include "pending/seams_net.h"
#include "platform/sleep.h"
#include "runtime/fpu.h"
#include "runtime/systemtimer.h"
#include "ui/inputmanagerclass.h"
#include "ui/progressscreenclass.h"

namespace {

// The loading screen's own share in percent, truncated (fmul 100.0,
// _ftol 0x7C5F00).
int Own_Percent()
{
	return FPU::Ftol(FPU::Chop_Multiply(ProgressScreenClass::Instance.GetPlayerShare(0), 100.0)); // 0x643E90
}

// SetProgress's wait: a countdown of 240 ticks (inline, its StartTime from
// SystemTimer::GetTime as the wait began): true while time is left.
bool Wait_Left(unsigned start)
{
	int left = 0xF0;
	if (start != 0xFFFFFFFFu) {
		int const elapsed = static_cast<int>(SystemTimer::GetTime() - start); // 0x6C8C40
		if (elapsed >= left) {
			return false;
		}
		left -= elapsed;
	}
	return left > 0;
}

} // namespace

// gamemd 0x69AE90 SessionClass::SetProgress(int)
void SessionClass::SetProgress(int percent)
{
	if (Unsorted::ArmageddonMode) { // 0xA8ED6B
		return;
	}
	int value = percent;
	if (ScenarioClass::Instance->IsRandom) { // 0xA8B230; +0x34BD
		value /= 2;
	}
	double const share = FPU::Chop_Multiply(ProgressScreenClass::Instance.GetPlayerShare(0), 100.0); // 0x643E90; 0x7E2AC0
	if (share < static_cast<double>(value)) {
		ProgressScreenClass::Instance.SetPlayerProgress(0, static_cast<double>(value), -1, -1); // 0x643C50
	}
	if (NodeNameType::Array.Count == 1) { // +0x284C: 0xA8DA84
		return;
	}
	unsigned const start = SystemTimer::GetTime(); // 0x6C8C40
	switch (GameMode) { // +0x00
	case 1:
	case 2: {
		unsigned char packet[0xFA] = {};
		int const kind = 0x6C;
		std::memcpy(packet, &kind, 4);
		int const own = Own_Percent();
		std::memcpy(packet + 0x19, &own, 4);
		packet[0x18] = static_cast<unsigned char>(unknown_28F8); // 0xA8DB30
		NullModemClass & modem = NullModemClass::Instance; // 0xA8EA70
		modem.Send_Message(packet, 0xFA, 0); // 0x5F1BF0
		modem.Service();                     // 0x5F1C60
		while (modem.Num_Send() > 5) {       // 0x5F1EA0
			if (!Wait_Left(start)) {
				break;
			}
			Platform::Sleep_For(20); // Sleep, 0x7E11F0
			bool check = true;
			if constexpr (Fixes::Enabled) {
				// FIX SetProgressNoInputManager: the executable calls Check
				// on the input manager unchecked (through null without one);
				// this skips the check.
				check = InputManagerClass::Instance != nullptr;
			}
			if (check) {
				InputManagerClass::Instance->Check(); // 0x87F770; 0x54F000
			}
			modem.Service();
		}
		break;
	}
	case 3:
	case 4: {
		unsigned char packet[0x1C7] = {};
		int const kind = 0x0F;
		std::memcpy(packet, &kind, 4);
		int const own = Own_Percent();
		std::memcpy(packet + 0x2F, &own, 4);
		// strcpy of the first node's name (narrowed through the text ring,
		// 0x7350C0) to +4: the first node read unchecked, the copy
		// unbounded (a node name is 20 characters at most).
		bool copy = true;
		if constexpr (Fixes::Enabled) {
			// FIX SetProgressFirstNode: the executable reads the first node
			// unchecked (through the list's items with no node at all) and
			// strcpy's its name unbounded into the packet; this copies only
			// a node there is, cut to the packet.
			copy = false;
			if (NodeNameType::Array.Count > 0) {
				char const * const name = WideToCharRing(NodeNameType::Array.Items[0]->Name); // 0xA8DA78
				std::size_t const length = std::strlen(name);
				std::memcpy(packet + 4, name, length + 1 < sizeof(packet) - 4 ? length + 1 : sizeof(packet) - 5);
			}
		}
		if (copy) {
			std::strcpy(reinterpret_cast<char *>(packet + 4), WideToCharRing(NodeNameType::Array.Items[0]->Name)); // 0xA8DA78
		}
		// The share as the packet holds it (fild of +0x2F, read after the
		// copy) against 99.95 (0x7F12F0).
		int held = 0;
		std::memcpy(&held, packet + 0x2F, 4);
		if (static_cast<double>(held) < 99.95) {
			IPXManagerClass::Instance.Send_Global_Message(packet, 0x33, 0, nullptr, 0, 0); // 0x5410F0
		} else {
			for (int node = 1; node < NodeNameType::Array.Count; ++node) {
				// "Sending guarenteed progress message" (0x83F674; the print
				// 0x4068E0 is compiled out).
				IPXManagerClass::Instance.Send_Named_Message(packet, 0x33, 1,
					NodeNameType::Array.Items[node]->Name); // 0x541260
			}
		}
		Game::CallBack(); // 0x48D080
		while (IPXManagerClass::Instance.Global_Num_Send() > 5) { // 0x5422D0
			if (!Wait_Left(start)) {
				break;
			}
			Platform::Sleep_For(20);
			Message_Pump();   // 0x5D4D50
			Game::CallBack();
		}
		break;
	}
	default:
		break;
	}
	Game::CallBack();
}

#include "file/rawfileclass.h"
#include "ini/cciniclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "rules/rulesclass.h"

#include <cstdio>

// gamemd 0x697050 SessionOptionsClass::SessionOptionsClass()
SessionOptionsClass::SessionOptionsClass()
{
	GameSpeed = 1;              // +0x08
	ShortGame = true;           // +0x14
	SuperWeaponsAllowed = true; // +0x15
	BuildOffAlly = true;        // +0x16
	MCVRepacks = true;          // +0x17
	CratesAppear = true;        // +0x18
	MPGameMode = 0;             // +0x00
	ScenIndex = 0;              // +0x04
	Credits = 10000;            // +0x0C
	UnitCount = 10;             // +0x10
	for (int slot = 0; slot < 8; ++slot) { // +0x1C
		SlotData[slot][0] = 0;
		SlotData[slot][1] = 0;
		SlotData[slot][2] = 0;
	}
}

namespace {

// The four network bytes, ":" and the six node bytes of an address,
// "%02X" each (0x83F32C, 0x8318B8), as Dump prints them.
void Dump_Address(std::FILE * file, IPXAddressClass const & address)
{
	unsigned char network[4];
	unsigned char node[6];
	address.Get(network, node); // 0x53EDA0
	for (unsigned i = 0; i < 4; ++i) {
		std::fprintf(file, "%02X", static_cast<unsigned>(network[i]));
	}
	std::fprintf(file, ":");
	for (unsigned i = 0; i < 6; ++i) {
		std::fprintf(file, "%02X", static_cast<unsigned>(node[i]));
	}
}

} // namespace

// gamemd 0x698CB0 SessionClass::Dump(FILE *) (?)
bool SessionClass::Dump(std::FILE * file)
{
	// The index is the global session's (0xA8B254), not `this`'s.
	if (Instance.Config.ScenarioIndex < 0) {
		std::fprintf(file, "BOGUS scenario index!?!\n"); // 0x83F368
		Instance.Config.ScenarioIndex = 0;
	}
	// Quirk kept: a wide description through "%s".
	std::fprintf(file, "Scenario = %s\n", // 0x83F358; 0xA8B8CC
		reinterpret_cast<char const *>(Instance.MultiMission.Items[Instance.Config.ScenarioIndex]->Description));
	std::fprintf(file, "Handle = %s\n", Handle); // 0x83F348; +0x148
	for (int i = 0; i < MPlayerCount; ++i) { // +0x314
		NodeNameType const * const node = NodeNameType::Array.Items[i]; // 0xA8DA78
		std::fprintf(file, "Player Addr[%d] = ", i); // 0x83F334
		Dump_Address(file, *reinterpret_cast<IPXAddressClass const *>(node->Address)); // +0x28
		std::fprintf(file, "\n"); // 0x83F328
	}
	std::fprintf(file, "\n");
	std::fprintf(file, "Address = "); // 0x83F31C
	Dump_Address(file, Instance.RouterAddress); // 0xA8BB1C
	std::fprintf(file, "\n\n"); // 0x83F318
	// MaxAhead is the session's +0x318, Game::Network::MaxAhead here.
	std::fprintf(file, "MaxAhead = %d\n", Game::Network::MaxAhead); // 0x83F308
	std::fprintf(file, "LoadGame = %d\n", LoadGame);     // +0x680
	std::fprintf(file, "PrefColor = %d\n", Color);       // +0x17C
	std::fprintf(file, "ColorIdx = %d\n", PlayerColor);  // +0x15C
	std::fprintf(file, "House = %d\n", idxSide);         // +0x174
	std::fprintf(file, "NumPlayers = %d\n", MPlayerCount); // +0x314
	std::fprintf(file, "Options.Bases = %d\n", static_cast<int>(static_cast<unsigned char>(Config.Bases))); // +0x20
	std::fprintf(file, "Options.Credits = %d\n", Config.Money); // +0x24
	std::fprintf(file, "Options.BridgeDestruction = %d\n", static_cast<int>(static_cast<unsigned char>(Config.BridgeDestruction))); // +0x28
	std::fprintf(file, "Options.Goodies = %d\n", static_cast<int>(static_cast<unsigned char>(Config.Crates))); // +0x29
	std::fprintf(file, "Options.Ghosts = %d\n", static_cast<int>(static_cast<unsigned char>(Config.unknown_1D))); // +0x35
	std::fprintf(file, "Options.UnitCount = %d\n", Config.UnitCount);   // +0x38
	std::fprintf(file, "Options.AIPlayers = %d\n", Config.AIPlayers);   // +0x3C
	std::fprintf(file, "Options.AIDifficulty = %d\n", Config.AIDifficulty); // +0x40
	std::fprintf(file, "ObiWan = %d\n", MultiplayerObserver); // +0x300
	if (Instance.GameMode == 3) { // 0xA8B238
		std::fprintf(file, "Type = IPX\n");
		return true;
	}
	if (Instance.GameMode == 4) {
		std::fprintf(file, "Type = INTERNET\n");
		return true;
	}
	std::fprintf(file, "Type = !!Unknown!!\n");
	return true;
}

// gamemd 0x698F90 SessionOptionsClass::Write(INIClass *, char const *) const (?)
void SessionOptionsClass::Write(INIClass * ini, char const * section) const
{
	ini->WriteInteger(section, "GameMode", MPGameMode, 0); // 0x5275C0
	ini->WriteInteger(section, "ScenIndex", ScenIndex, 0);
	ini->WriteInteger(section, "GameSpeed", GameSpeed, 0);
	ini->WriteInteger(section, "Credits", Credits, 0);
	ini->WriteInteger(section, "UnitCount", UnitCount, 0);
	ini->WriteBool(section, "ShortGame", ShortGame); // 0x529560
	ini->WriteBool(section, "SuperWeaponsAllowed", SuperWeaponsAllowed);
	ini->WriteBool(section, "BuildOffAlly", BuildOffAlly);
	ini->WriteBool(section, "MCVRepacks", MCVRepacks);
	ini->WriteBool(section, "CratesAppear", CratesAppear);
	for (int slot = 1; slot < 8; ++slot) {
		char key[16];
		std::snprintf(key, sizeof(key), "Slot%02d", slot); // sprintf 0x7C8EF4
		ini->Write3Integers(section, key, SlotData[slot][0], SlotData[slot][1], SlotData[slot][2]); // 0x477510
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha5 ShowTechLevelSlider (1.08): the slider's kept
		// position.
		Library::Alpha5::Write_Tech_Level(ini, section);
		// Alpha7 ShowMultiEngineerBox (CE): the box's state.
		Library::Alpha7::Write_Engineer_Box(ini, section);
	}
}

// gamemd 0x697F10 SessionOptionsClass::Read(INIClass *, char const *, int, int) (?)
void SessionOptionsClass::Read(INIClass * ini, char const * section, int slotDefault, int firstSlotDefault)
{
	ini->Reset(); // 0x526B00
	// The default game mode: the first mode's index, read unchecked.
	MPGameModeClass const * const first = MPGameModeClass::FirstMode(); // 0x5D5E10
	int firstIndex = 0;
	if constexpr (Fixes::Enabled) {
		// FIX SessionOptionsNoMode: the executable reads the first mode's
		// index unchecked (through null, +0x28, without any game mode);
		// this takes 0 then.
		if (first == nullptr) {
			MPGameMode = ini->ReadInteger(section, "GameMode", 0);
		} else {
			firstIndex = first->MPModeIndex;
			MPGameMode = ini->ReadInteger(section, "GameMode", firstIndex);
		}
	} else {
		firstIndex = first->MPModeIndex; // +0x28
		MPGameMode = ini->ReadInteger(section, "GameMode", firstIndex); // 0x5276D0
	}
	ScenIndex = ini->ReadInteger(section, "ScenIndex", 0);
	RulesClass const * const rules = RulesClass::Instance; // 0x8871E0
	GameSpeed = ini->ReadInteger(section, "GameSpeed", rules->GameSpeed);  // +0x14A0
	Credits = ini->ReadInteger(section, "Credits", rules->Money);          // +0x1484
	UnitCount = ini->ReadInteger(section, "UnitCount", rules->UnitCount);  // +0x1494
	ShortGame = ini->ReadBool(section, "ShortGame", rules->ShortGame);     // +0x14B6; 0x5295F0
	SuperWeaponsAllowed = ini->ReadBool(section, "SuperWeaponsAllowed", rules->SuperWeaponsAllowed); // +0x14B9
	BuildOffAlly = ini->ReadBool(section, "BuildOffAlly", rules->BuildOffAlly); // +0x14BA
	MCVRepacks = ini->ReadBool(section, "MCVRepacks", rules->MCVRedeploys);     // +0x14B8
	CratesAppear = ini->ReadBool(section, "CratesAppear", rules->Crates);       // +0x14B1
	for (int slot = 1; slot < 8; ++slot) {
		char key[16];
		std::snprintf(key, sizeof(key), "Slot%02d", slot); // sprintf 0x7C8EF4; 0x83EF9C
		int first3 = slot == 1 ? firstSlotDefault : slotDefault;
		int second = -2;
		int third = -2;
		ini->Read3Integers(section, key, &first3, &second, &third); // 0x477440
		SlotData[slot][0] = first3; // +0x1C + slot * 12
		SlotData[slot][1] = second;
		SlotData[slot][2] = third;
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha5 ShowTechLevelSlider (1.08): the slider's kept
		// position.
		Library::Alpha5::Read_Tech_Level(ini, section);
		// Alpha7 ShowMultiEngineerBox (CE): the box's state.
		Library::Alpha7::Read_Engineer_Box(ini, section);
	}
}

namespace {

// The dial methods' letters (the pointers at 0x83ECFC), indexed
// unchecked: the executable reads on into the next table, the call-wait
// texts' names (0x83ED04 ...), then words that are no text. The dial
// methods read from INI files are 0 and 1 only.
char const * Dial_Method_Name(int method)
{
	static char const * const names[6] = {"T", "P", // 0x83ED5C, 0x83ED58
		"TXT_CWAIT_STAR70", "TXT_CWAIT_70NUM", "TXT_CWAIT_1170", "TXT_CUSTOM"}; // what follows them
	if constexpr (Fixes::Enabled) {
		// See FIX DialMethodNameBound in Write_Settings.
		if (method < 0 || method >= 2) {
			return "";
		}
	}
	return names[method];
}

} // namespace

// gamemd 0x6990A0 SessionClass::Write_Settings() (?)
void SessionClass::Write_Settings()
{
	RawFileClass file("RA2MD.INI"); // 0x65CA80; 0x826444
	CCINIClass * const ini = &CCINIClass::INI_RA2MD; // 0x8870C0
	// FIX DialMethodNameBound: the executable reads the dial methods'
	// letters unchecked, past the call-wait names into words that are no
	// text (C++ cannot reproduce them); this answers "" for any index but
	// 0 and 1 (Dial_Method_Name).
	// FIX PhoneBookEntryBound: the executable formats each phone book
	// entry into 128 bytes with wsprintfA, which writes up to 1,024 (past
	// the buffer); this cuts it at the buffer's end (Write_Settings_To).
	Write_Settings_To(*ini);
	ini->WriteCCFile(&file, false); // 0x474430, its answer dropped
	// The file's destructor 0x65CA00.
}

// gamemd 0x699450 SessionClass::Write_Chat_Settings() (?)
void SessionClass::Write_Chat_Settings()
{
	RawFileClass file("RA2MD.INI"); // 0x65CA80; 0x826444
	CCINIClass * const ini = &CCINIClass::INI_RA2MD; // 0x8870C0
	Write_Chat_Settings_To(*ini);
	ini->WriteCCFile(&file, false); // 0x474430, its answer dropped
	// The file's destructor 0x65CA00.
}

void SessionClass::Write_Chat_Settings_To(CCINIClass & ini) const
{
	char const * const multi = "MultiPlayer"; // 0x82642C
	ini.WriteBool(multi, "WOLTaunts", WOLTaunts); // +0x1ED9; 0x529560
	ini.WriteBool(multi, "LANTaunts", LANTaunts); // +0x1ED8
	ini.WriteBool(multi, "WOLScrollText", AnimateInternetMessages); // +0x1FC1
	ini.WriteBool(multi, "LANScrollText", AnimateLanMessages);      // +0x1FC0
}

void SessionClass::Write_Settings_To(CCINIClass & ini) const
{
	char const * const multi = "MultiPlayer"; // 0x82642C
	ini.WriteInteger(multi, "PhoneIndex", PhoneIndex, 0); // +0x2884; 0x5275C0
	ini.WriteBool(multi, "WOLLimitResolution", WOLLimitResolution); // +0x308; 0x529560
	ini.WriteInteger(multi, "LastNickSlot", LastNickSlot, 0); // +0x30C
	ini.WriteUnicodeString(multi, "Handle", CharToWideRing(Handle)); // +0x148; 0x735120, 0x528E00
	ini.WriteInteger(multi, "Color", Color, 0);    // +0x17C
	ini.WriteInteger(multi, "ColorEx", Color2, 0); // +0x180
	ini.WriteHouseType(multi, "Side", Side);       // +0x184; 0x475610
	ini.WriteInteger(multi, "SideEx", Side2, 0);   // +0x188
	ini.WriteInteger(multi, "GameMode", MPGameMode != nullptr ? MPGameMode->MPModeIndex : 0, 0); // +0x04; +0x28
	Skirmish.Write(&ini, "Skirmish"); // +0x18C; 0x698F90
	LAN.Write(&ini, "LAN");           // +0x208
	WOL.Write(&ini, "WonlinePref");   // +0x284

	char const * const serial = "SerialDefaults"; // 0x83F0D8
	ini.Clear(serial, nullptr); // 0x5257C0
	SerialSettingsType const & settings = SerialDefaults; // +0x2888
	ini.WriteString(serial, "CallWaitString", settings.CallWaitString); // +0x28A8; 0x528660
	ini.WriteInteger(serial, "CallWaitStringIndex", settings.CallWaitStringIndex, 0); // +0x289C
	ini.WriteInteger(serial, "InitStringIndex", settings.InitStringIndex, 0); // +0x2898
	ini.WriteString(serial, "DialMethod", Dial_Method_Name(settings.DialMethod)); // +0x2894
	ini.WriteInteger(serial, "Baud", settings.Baud, 0); // +0x2890
	ini.WriteInteger(serial, "IRQ", settings.IRQ, 0);   // +0x288C
	ini.WriteInteger(serial, "Port", settings.Port, 1); // +0x2888, in hexadecimal
	ini.WriteInteger(serial, "Compression", settings.Compression, 0); // +0x28A0
	ini.WriteInteger(serial, "ErrorCorrection", settings.ErrorCorrection, 0); // +0x28A4
	ini.WriteString(serial, "ModemName", settings.ModemName); // +0x28B8

	char key[12];
	ini.Clear("InitStrings", nullptr); // 0x83F05C
	for (int i = 0; i < InitStrings.Count; ++i) { // +0x2924
		std::snprintf(key, sizeof(key), "%03d", i); // wsprintfA 0x7E14B0; 0x81898C
		ini.WriteString("InitStrings", key, InitStrings.Items[i]); // +0x2918
	}
	ini.Clear("PhoneBook", nullptr); // 0x83F050
	for (int i = PhoneBook.Count - 1; i >= 0; --i) { // +0x290C
		PhoneEntryType const * const entry = PhoneBook.Items[i]; // +0x2900
		SerialSettingsType const & phone = entry->Settings;
		// wsprintfA into 128 bytes (0x83F384): it writes up to 1,024, so a
		// longer entry runs on over the stack.
		char value[0x80];
		std::size_t bound = 1024; // wsprintfA's own limit
		if constexpr (Fixes::Enabled) {
			bound = sizeof(value); // see FIX PhoneBookEntryBound in Write_Settings
		}
		std::snprintf(value, bound, "%s|%s|%x|%d|%d|%d|%d|%s|%d|%d|%s",
			reinterpret_cast<char const *>(entry->Name), entry->Number, // the wide name's bytes as narrow (quirk kept)
			static_cast<unsigned>(phone.Port), phone.IRQ, phone.Baud, phone.Compression, phone.ErrorCorrection,
			Dial_Method_Name(phone.DialMethod), phone.InitStringIndex, phone.CallWaitStringIndex,
			phone.CallWaitString);
		std::snprintf(key, sizeof(key), "%03d", i);
		ini.WriteString("PhoneBook", key, value);
	}
}

// gamemd 0x69B540 GameOptionsType::Clear_AI_Players() (?)
void GameOptionsType::Clear_AI_Players()
{
	AIPlayers = 0; // +0x24
	for (int slot = 0; slot < 8; ++slot) {
		AISlots.Countries[slot] = -1; // +0x4C
		AISlots.Colors[slot] = -1;    // +0x6C
	}
}

// gamemd 0x69B600 SessionClass::Is_Color_Taken(int) const (?)
bool SessionClass::Is_Color_Taken(int color) const
{
	if (color == -2) {
		return false;
	}
	for (int i = 0; i < NodeNameType::Array.Count; ++i) { // +0x284C
		if (NodeNameType::Array.Items[i]->GetPickedColor() == color) { // +0x2840; inline 0x696F30
			return true;
		}
	}
	for (int slot = 0; slot < 8; ++slot) {
		if (Config.AISlots.Colors[slot] == color) { // +0x84
			return true;
		}
	}
	return false;
}

// gamemd 0x69B670 SessionClass::Random_Side() (?)
int SessionClass::Random_Side()
{
	if constexpr (Library::Points) {
		// LIBRARY Alpha1 NewPlayableCountries (1.02).
		if (Library::Alpha1::More_Countries()) {
			return ScenarioClass::Instance->Random.RandomRanged(0, Library::Alpha1::Last_Random_Country());
		}
		// LIBRARY Gamma1 RandomSelectionWeight= (Ares 0.1): any Multiplay
		// country, by its weight.
		int const weighted = Library::Gamma1::Random_Country();
		if (weighted != -1) {
			return weighted;
		}
	}
	return ScenarioClass::Instance->Random.RandomRanged(0, 9); // 0xA8B230 +0x218; 0x65C7E0
}

// gamemd 0x69B690 SessionClass::Random_Color() const (?)
int SessionClass::Random_Color() const
{
	for (;;) {
		int const candidate = ScenarioClass::Instance->Random.RandomRanged(0, 7); // 0x65C7E0
		if (candidate == -2) { // never: the range is 0 to 7
			return candidate;
		}
		bool taken = false;
		for (int i = 0; i < NodeNameType::Array.Count && !taken; ++i) { // +0x284C
			taken = NodeNameType::Array.Items[i]->GetPickedColor() == candidate; // +0x2840; inline 0x696F30
		}
		if (taken) {
			continue;
		}
		for (int slot = 0; slot < 8 && !taken; ++slot) {
			taken = Config.AISlots.Colors[slot] == candidate; // +0x84
		}
		if (!taken) {
			return candidate;
		}
	}
}

// gamemd 0x69B8C0 SessionClass::Process_Random_Assignments() (?)
void SessionClass::Process_Random_Assignments()
{
	// "Processing Random Assignments..." (0x4068E0, compiled out).
	Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230 +0x218
	int const count = NodeNameType::Array.Count; // +0x284C, read once
	for (int i = 0; i < count; ++i) {
		NodeNameType * const node = NodeNameType::Array.Items[i]; // +0x2840
		if (node->InitialCountry == -3 || node->Country == -3) { // +0x4F, +0x4B: an observer
			node->Country = -3;
			node->InitialCountry = -1;
			node->Color = 8;          // +0x53
			node->InitialColor = -1;  // +0x57
		} else {
			if (node->InitialCountry == -2) {
				node->InitialCountry = -1;
				node->Country = MPGameMode != nullptr ? MPGameMode->RandomHumanCountryIndex() // +0x04; slot 27
					: random.RandomRanged(0, 9); // 0x65C7E0
			}
			if (node->InitialColor == -2) {
				node->InitialColor = -1;
				node->Color = -1;
				int color = 0;
				do {
					color = random.RandomRanged(0, 7);
				} while (Is_Color_Taken(color)); // 0x69B600
				node->Color = color;
			}
		}
		if (i == 0) {
			PlayerColor = node->Color; // +0x15C
		}
		// A print of the player's name (narrowed through the text ring,
		// 0x7350C0), side and colour (0x4068E0) is compiled out.
	}
	for (int slot = 0; slot < 8; ++slot) {
		int & country = Config.AISlots.Countries[slot]; // +0x64
		if (country == -2) {
			if constexpr (Library::Points) {
				// LIBRARY Gamma9 AIRandomSelectionWeight= (Ares 0.D).
				int const weighted = Library::Gamma9::Random_AI_Country(MPGameMode);
				country = weighted != -1 ? weighted
					: MPGameMode != nullptr ? MPGameMode->RandomAICountryIndex() : random.RandomRanged(0, 9);
			} else {
				country = MPGameMode != nullptr ? MPGameMode->RandomAICountryIndex() // slot 28
					: random.RandomRanged(0, 9);
			}
		}
		int & color = Config.AISlots.Colors[slot]; // +0x84
		if (color == -2) {
			color = Random_Color(); // inline: drawn again while taken
		}
		// A print of the slot, its side and colour is compiled out.
	}
}

#include "game/game.h"
#include "platform/time.h"
#include "session/framecrc.h"
#include "text/convert.h"

// gamemd 0x69B740 SessionClass::GetChosen_164() const (?)
int SessionClass::GetChosen_164() const
{
	return unknown_168 != -2 ? unknown_164 : -2; // +0x168, +0x164
}

// gamemd 0x69A340 SessionClass::Random_Seed() (?)
unsigned SessionClass::Random_Seed()
{
	unsigned seed = Platform_TimeGetTime(); // 0x7E1530
	Game::Add_CRC(&seed, static_cast<int>(Game::Free_Disk_Space())); // 0x48DD50; 0x64DE80
	char const * const path = std::getenv("PATH"); // 0x7CBC11; 0x83EF00
	if (path != nullptr) {
		// The length is measured again each round (repnz scasb).
		for (std::size_t i = 0; i < std::strlen(path); ++i) {
			Game::Add_CRC(&seed, static_cast<signed char>(path[i])); // movsx
		}
	}
	return seed;
}

// gamemd 0x69BCC0 SessionClass::Row_Of_Name(char const *) (?)
int SessionClass::Row_Of_Name(char const * name)
{
	for (int row = 0; row < 8; ++row) { // 0xA8DA90 .. 0xA8DAB0
		NodeNameType const * const entry = Instance.PlayerRowNodes[row];
		// The node's Name is at +0: an empty row narrows to a null text.
		char const * const rowName = WideToCharRing(entry != nullptr ? entry->Name : nullptr); // 0x7350C0
		if constexpr (Fixes::Enabled) {
			// FIX RowOfNameEmptyRow: the executable hands _stricmp the null
			// text of an empty row (a fault); this lets it match nothing.
			if (rowName == nullptr) {
				continue;
			}
		}
		if (Platform_Stricmp(name, rowName) == 0) { // 0x7C8D20
			return row;
		}
	}
	return 0;
}

// gamemd 0x69BD00 SessionClass::Node_Of_Row(int) (?)
int SessionClass::Node_Of_Row(int row)
{
	for (int i = 0; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84
		char const * const name = WideToCharRing(NodeNameType::Array.Items[i]->Name); // 0xA8DA78
		NodeNameType const * const entry = Instance.PlayerRowNodes[row]; // 0xA8DA90, unchecked
		char const * const rowName = WideToCharRing(entry != nullptr ? entry->Name : nullptr);
		if constexpr (Fixes::Enabled) {
			// FIX NodeOfRowEmptyRow: an empty row's null text is handed to
			// _stricmp in the executable (a fault); here it matches nothing.
			if (rowName == nullptr) {
				return 0;
			}
		}
		if (Platform_Stricmp(name, rowName) == 0) {
			return i;
		}
	}
	return 0;
}
