// The network dialogs' answers to the global channel's queries
// (session/netsharequery.h), wave 20b.

#include "session/netsharequery.h"

#include "game/globals.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxmanagerclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/stricmp.h"
#include "runtime/pending.h"
#include "session/framecrc.h"
#include "session/globalpackettype.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/convert.h"
#include "ui/netshare.h"

#include <cstring>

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

// pending 0x5E32D0 NetShare::Send_Game_Options(bool, bool) (?)
void NetShare::Send_Game_Options(bool force, bool now)
{
	Pending::Call<void>(0x5E32D0, force, now);
}
