// The network dialogs' answers to the global channel's queries
// (session/netsharequery.h), wave 20b.

#include "session/netsharequery.h"

#include "game/globals.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxmanagerclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/stricmp.h"
#include "runtime/fixes.h"
#include "session/framecrc.h"
#include "session/globalpackettype.h"
#include "session/netsharelobby.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/convert.h"
#include "ui/netshare.h"
#include "wol/options.h"

#include <cstring>
#include <ctime>

char NetShare::Serial[23] = {}; // 0xABFF7C
int NetShare::LobbyState = 0;   // 0xAC0264

namespace {

// The answers as Answer_Query lays them out in its 0x1C7-byte buffer
// (zeroed first). Field names by behavior.
#pragma pack(push, 1)
struct GameAnswer
{
	int Command = 1;               // +0x00
	char Name[43] = {};            // +0x04  the network text, narrow
	unsigned LobbyFlag = 0;        // +0x2F  bit 0: SessionClass::InLobby
	unsigned char Rest[0x194] = {};
};
static_assert(sizeof(GameAnswer) == 0x1C7, "an answer is 0x1C7 bytes");

struct JoinAnswer
{
	int Command = 3;               // +0x00
	char Handle[20] = {};          // +0x04
	char Serial[23] = {};          // +0x18
	int Side = 0;                  // +0x2F
	int Color = 0;                 // +0x33
	unsigned NameCRC = 0;          // +0x37
	unsigned char Gap[0x18] = {};  // +0x3B
	int Row = 0;                   // +0x53
	int Observer = 0;              // +0x57
	unsigned char Rest[0x16C] = {};
};
static_assert(sizeof(JoinAnswer) == 0x1C7, "an answer is 0x1C7 bytes");
#pragma pack(pop)

bool Has_Network_Text()
{
	return Game::NetworkText[0] != 0; // wcslen 0x7CA405 of 0xA8D610, not 0
}

} // namespace

// gamemd 0x5DFE00 NetShare::Answer_Query(GlobalPacketType *, IPXAddressClass *) (?)
bool NetShare::Answer_Query(GlobalPacketType * packet, IPXAddressClass * address)
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	if (packet->Command == 0 && !session.unknown_23D4) { // 0xA8D60C
		if (!Has_Network_Text()) {
			return true;
		}
		if (session.InLobby // 0xA8D60E
			&& Platform_Stricmp(session.Handle, WideToCharRing(Game::NetworkText)) != 0) { // 0xA8B380; 0x7350C0; 0x7C8D20
			return true;
		}
		if (Platform_Stricmp(session.Handle, WideToCharRing(Game::NetworkText)) != 0 && !Game::ScenarioStarted) { // 0xA8ED5C
			return true;
		}
		GameAnswer answer;
		std::strcpy(answer.Name, WideToCharRing(Game::NetworkText));
		answer.LobbyFlag = session.InLobby ? 1u : 0u;
		IPXManagerClass::Instance.Send_Global_Message(&answer, 0x1C7, 1, address, 0, 0); // 0xA8E9C0; 0x5410F0
		return true;
	}
	if (packet->Command != 2) {
		return false;
	}
	if (Platform_Stricmp(packet->Name, WideToCharRing(Game::NetworkText)) != 0 || !Has_Network_Text() // +0x04
		|| session.unknown_23D4 || LobbyState < 2) { // 0xAC0264
		return false;
	}
	JoinAnswer answer;
	std::strcpy(answer.Handle, session.Handle);
	std::memcpy(answer.Serial, Serial, sizeof answer.Serial); // strcpy of 0xABFF7C
	answer.Serial[sizeof answer.Serial - 1] = '\0';
	answer.Side = session.GetChosenSide();   // 0x69B700
	answer.Color = session.GetChosenColor(); // 0x69B720
	answer.NameCRC = Game::Name_CRC(Game::NetworkText); // 0x5DAC00
	answer.Row = session.OwnRow; // 0xA8DA8C
	answer.Observer = session.OwnRow == ObserverRow ? 1 : 0; // 0x8316A4
	if (NodeNameType::Array.Count == 0) { // 0xA8DA84
		return true;
	}
	NodeNameType * const first = NodeNameType::Array.Items[0]; // 0xA8DA78
	if (first->SpectatorFlag != 0xFFFFFFFFu) { // +0x6B
		answer.Observer = 0;
	}
	IPXManagerClass::Instance.Send_Global_Message(&answer, 0x1C7, 1, address, 0, 0);
	if (Platform_Stricmp(packet->Name, WideToCharRing(first->Name)) == 0) {
		Send_Game_Options(true, true); // 0x5E32D0
		if (MPGameModeClass * const mode = session.MPGameMode) { // 0xA8B23C
			mode->vt_entry_60(); // slot 24
		}
	}
	return true;
}

int NetShare::OptionsSentTime = 0;        // 0xAC11B8
bool NetShare::OptionsForcePending = false; // 0xAC11BC
int NetShare::SentGameSpeed = -1;        // 0x8316D8
int NetShare::SentMoney = -1;            // 0x8316DC
int NetShare::SentUnitCount = -1;        // 0x8316E0
unsigned char NetShare::SentShortGame = 0;    // 0xAC11BD
unsigned char NetShare::SentSWAllowed = 0;    // 0xAC11BE
unsigned char NetShare::SentBuildOffAlly = 0; // 0xAC11BF
unsigned char NetShare::SentMCVRedeploy = 0;  // 0xAC11C0
unsigned char NetShare::SentCrates = 0;       // 0xAC11C1
unsigned short NetShare::SentDescription[45] = {}; // 0xAC10F0
char NetShare::SentNames[0x10 + 0x202] = {};       // 0xAC0CF0
int NetShare::Sent8CC = -1;              // 0x8316E8
unsigned char NetShare::Sent8D0 = 1;     // 0x8316E4 (a dword of the data, read and written as its low byte)

namespace {

// The 16-bit compare of _wcsicmp (0x7DD0F8): ASCII case folded, as
// Platform_Wcsicmp does, over the description's unsigned shorts.
int Description_Compare(unsigned short const * left, unsigned short const * right)
{
	for (;; ++left, ++right) {
		int a = *left;
		int b = *right;
		if (a >= 'A' && a <= 'Z') {
			a += 'a' - 'A';
		}
		if (b >= 'A' && b <= 'Z') {
			b += 'a' - 'A';
		}
		if (a != b) {
			return a - b;
		}
		if (a == 0) {
			return 0;
		}
	}
}

// strcpy into SentNames at `offset`: the string's characters and its
// terminator, unbounded (FIX SentNamesBound, named in Send_Game_Options:
// cut at the buffer's end).
void Copy_Name(int offset, char const * text)
{
	if constexpr (Fixes::Enabled) {
		// FIX SentNamesBound (named in Send_Game_Options).
		std::size_t const room = sizeof NetShare::SentNames - static_cast<std::size_t>(offset);
		std::size_t length = 0;
		while (length + 1 < room && text[length] != 0) {
			++length;
		}
		std::memcpy(NetShare::SentNames + offset, text, length);
		NetShare::SentNames[static_cast<std::size_t>(offset) + length] = 0;
	} else {
		std::strcpy(NetShare::SentNames + offset, text);
	}
}

int Now_Seconds()
{
	return static_cast<int>(std::time(nullptr)); // 0x7CA67F, a 32-bit time_t in the executable
}

} // namespace

// gamemd 0x5E32D0 NetShare::Send_Game_Options(bool, bool) (?)
void NetShare::Send_Game_Options(bool force, bool now)
{
	bool send = false;
	if (Now_Seconds() - OptionsSentTime == 0) {
		// Sent this second already: a forced send waits for the next call
		// unless `now`.
		if (force) {
			OptionsForcePending = true;
		}
		if (!now) {
			return;
		}
	}
	if (OptionsForcePending) {
		force = true;
	}
	OptionsForcePending = false;
	// Every 5 seconds on the Internet (a WOL chat), every 2 on a LAN.
	int const interval = WOL::Chat != nullptr ? 5 : 2; // 0xAC116C
	if (Now_Seconds() - OptionsSentTime >= interval) {
		send = true;
	}
	if (force) {
		send = true;
	}

	SessionClass const & session = SessionClass::Instance; // 0xA8B238
	GameOptionsType const & options = session.Config;     // +0x18
	if (SentGameSpeed != options.GameSpeed) { // 0xA8B268
		send = true;
	}
	if (SentMoney != options.Money) { // 0xA8B25C
		send = true;
	}
	if (SentUnitCount != options.UnitCount) { // 0xA8B270
		send = true;
	}
	if (SentShortGame != static_cast<unsigned char>(options.ShortGame)) { // 0xA8B262
		send = true;
	}
	if (SentSWAllowed != static_cast<unsigned char>(options.SWAllowed)) { // 0xA8B263
		send = true;
	}
	if (SentBuildOffAlly != static_cast<unsigned char>(options.BuildOffAlly)) { // 0xA8B264
		send = true;
	}
	if (SentMCVRedeploy != static_cast<unsigned char>(options.MCVRedeploy)) { // 0xA8B320
		send = true;
	}
	if (SentCrates != static_cast<unsigned char>(options.Crates)) { // 0xA8B261
		send = true;
	}
	// The copies are cut before they are compared: the description after
	// 43 characters (0xAC1146), the file name after 13 (0xAC0CFD), the
	// +0x8AA string after 32 (0xAC0D20).
	SentDescription[43] = 0;
	if (Description_Compare(SentDescription, options.MapDescription) != 0) { // 0xA8B322
		send = true;
	}
	SentNames[13] = 0;
	if (Platform_Stricmp(SentNames, session.ScenarioFilename) != 0) { // 0x7C8D20; 0xA8B8E0
		send = true;
	}
	SentNames[0x30] = 0;
	if (Platform_Stricmp(SentNames + 0x10, session.unknown_8AA) != 0) { // 0xA8BAE2
		send = true;
	}
	if (Sent8CC != session.unknown_8CC) { // 0xA8BB04
		send = true;
	}
	if (Sent8D0 == static_cast<unsigned char>(session.unknown_8D0) && !send) { // 0xA8BB08
		return;
	}

	OptionsSentTime = Now_Seconds();
	SentGameSpeed = options.GameSpeed;
	SentMoney = options.Money;
	SentUnitCount = options.UnitCount;
	SentShortGame = static_cast<unsigned char>(options.ShortGame);
	SentSWAllowed = static_cast<unsigned char>(options.SWAllowed);
	SentBuildOffAlly = static_cast<unsigned char>(options.BuildOffAlly);
	SentMCVRedeploy = static_cast<unsigned char>(options.MCVRedeploy);
	SentCrates = static_cast<unsigned char>(options.Crates);
	// wcscpy (0x7CA489), unbounded.
	int i = 0;
	if constexpr (Fixes::Enabled) {
		// FIX SentDescriptionBound: a description with no terminator in
		// its 45 characters reads on into the session and writes past
		// SentDescription in the executable; this copies at most 44.
		for (; i < 44 && options.MapDescription[i] != 0; ++i) {
			SentDescription[i] = options.MapDescription[i];
		}
	} else {
		for (; options.MapDescription[i] != 0; ++i) {
			SentDescription[i] = options.MapDescription[i];
		}
	}
	SentDescription[i] = 0;
	// Both names by strcpy, the +0x8AA string first: a file name of 16
	// characters or more runs on over it (kept: they share SentNames).
	// FIX SentNamesBound: in the executable SentNames is followed by the
	// lobby's map dialog handle (MapDialog, 0xAC0D40): a file name of 80
	// characters or more runs over it and the globals after it (garbage
	// C++ cannot reproduce; SentNames here holds the longest name), and a
	// name with no terminator reads on; this cuts a copy at the buffer's
	// end.
	Copy_Name(0x10, session.unknown_8AA);
	Sent8CC = session.unknown_8CC;
	Copy_Name(0, session.ScenarioFilename);
	Sent8D0 = static_cast<unsigned char>(session.unknown_8D0);

	char text[0x208] = {};
	if (WOL::Chat != nullptr) {
		WOL::Options_Text(text); // 0x77E430
	} else {
		LAN_Options_Text(text); // 0x5DBB60
	}
	Send_Public_Game_Options(text); // 0x5E3720
}
