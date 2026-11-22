// VERIFIES 0x5DFE00
//
// Wave 20b, middle range: NetShare::Answer_Query (?), the network
// dialogs' answers to the global channel's game (0) and join (2) queries.
// Expected values by hand from the disassembly: the answers' layout
// (command 1: the network text at +0x04, the lobby flag at +0x2F; command
// 3: handle +0x04, serial +0x18, side +0x2F, colour +0x33, the network
// text's CRC +0x37 (Game::Name_CRC, verified elsewhere), row +0x53,
// observer +0x57), 0x1C7 bytes sent to the asker with an acknowledgement
// asked for. The send goes through IPXManagerClass to a channel of this
// test's. The options' send (0x5E32D0, converted in wave 21a) writes its
// text through the LAN builder (NetShare::LAN_Options_Text 0x5DBB60,
// converted in wave 21b; its map description packed by
// Wstring::PackedFromWide 0x7B82E0, a seam whose handler counted the texts
// built until wave 22w; the sends are counted now) and sends it to the other
// nodes (command 0x17, kept apart from the answers): a forced
// send is seen within the second of the last one only with `now`, and
// with nothing changed only when forced.
#include "game/globals.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "runtime/pending.h"
#include "runtime/wstring.h"
#include "session/netsharelobby.h"
#include "session/framecrc.h"
#include "session/globalpackettype.h"
#include "session/netsharequery.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "ui/netshare.h"

#include <cstdio>
#include <cstring>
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

struct Sent
{
	std::vector<unsigned char> Bytes;
	int Node;
	int Ack;
};

struct Channel : IPXGlobalConnClass
{
	Channel() : IPXGlobalConnClass(4, 4, 0x200, 0xAA04, 0x2222) {}

	int Send_Packet(void const * buf, int buflen, IPXAddressClass const * address, int ack_req, unsigned short,
		int) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buf);
		int command = 0;
		std::memcpy(&command, bytes, sizeof command);
		(command == 0x17 ? OptionSends : Sends).push_back(Sent{std::vector<unsigned char>(bytes, bytes + buflen),
			address != nullptr ? address->NodeAddress[3] : -1, ack_req});
		return 1;
	}

	std::vector<Sent> Sends;
	std::vector<Sent> OptionSends; // the game options (command 0x17)
};

struct Mode : MPGameModeClass
{
	int FirstValidMapIndex() override { return 0; }
	void PopulateTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void DrawTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void PopulateTeamDropdownForPlayer(void *, int) override {}
	int RandomHumanCountryIndex() override { return 0; }
	void CreateMPTeams(DynamicVectorClass<MPTeam *> *) override {}
	bool SpawnBaseUnits(HouseClass *, unsigned) override { return false; }
	bool GenerateStartingUnits(HouseClass *, int &) override { return false; }
	bool vt_entry_60() override
	{
		++Slot24;
		return true;
	}
	int Slot24 = 0;
};

Channel * channel = nullptr;
NodeNameType Nodes[2] = {};
// Whether Fresh sends the options once first (the join queries).
bool PreSend = false;

void Copy(WideChar * to, char16_t const * from)
{
	int i = 0;
	for (; from[i] != 0; ++i) {
		to[i] = from[i];
	}
	to[i] = 0;
}

IPXAddressClass Asker()
{
	IPXAddressClass address;
	std::memset(&address, 0, sizeof address);
	address.NetworkNumber[0] = 0x34;
	address.NodeAddress[0] = 10;
	address.NodeAddress[3] = 7;
	return address;
}

GlobalPacketType Query(int command, char const * name)
{
	GlobalPacketType packet;
	packet.Command = command;
	std::strcpy(packet.Name, name);
	return packet;
}

int Int_At(std::vector<unsigned char> const & bytes, int offset)
{
	int value = 0;
	std::memcpy(&value, bytes.data() + offset, sizeof value);
	return value;
}

bool Zero_Except(std::vector<unsigned char> const & bytes, std::vector<std::pair<int, int>> const & fields)
{
	for (int i = 0; i < static_cast<int>(bytes.size()); ++i) {
		bool inside = false;
		for (auto const & field : fields) {
			inside = inside || (i >= field.first && i < field.first + field.second);
		}
		if (!inside && bytes[i] != 0) {
			return false;
		}
	}
	return true;
}

// "game" as the network text, the handle `handle`, no lobby, nothing
// started; the nodes "game" (an observer when `observer`) and "ann".
void Fresh(char const * handle, bool observer)
{
	SessionClass & session = SessionClass::Instance;
	Copy(Game::NetworkText, u"game");
	std::strcpy(session.Handle, handle);
	session.InLobby = false;
	session.unknown_23D4 = false;
	Game::ScenarioStarted = false;
	NetShare::LobbyState = 2;
	std::strcpy(NetShare::Serial, "1234567890123456789012");
	NodeNameType::Array.Clear();
	for (NodeNameType & node : Nodes) {
		std::memset(&node, 0, sizeof node);
	}
	Copy(Nodes[0].Name, u"game");
	Nodes[0].SpectatorFlag = observer ? 0xFFFFFFFFu : 0u;
	Copy(Nodes[1].Name, u"ann");
	NodeNameType::Array.AddItem(&Nodes[0]);
	NodeNameType::Array.AddItem(&Nodes[1]);
	session.idxSide = 3;
	session.idxSide2 = 0;
	session.PlayerColor = 5;
	session.unknown_160 = 0;
	session.OwnRow = 2;
	NetShare::ObserverRow = 2;
	if (PreSend) {
		// The options sent once as they stand, so the copies match and
		// the time is this second: only a forced send with `now` goes out.
		NetShare::Send_Game_Options(true, true);
	}
	channel->Sends.clear();
	channel->OptionSends.clear();
}

// The options text the LAN builder wrote (built again here; nothing it
// reads changed), as the packet to "ann" carries it (+0x2F).
bool Options_Sent()
{
	char expected[0x208] = {};
	NetShare::LAN_Options_Text(expected);
	WideWstring const wide(reinterpret_cast<WideChar const *>(SessionClass::Instance.Config.MapDescription));
	Wstring const packed = Wstring::PackedFromWide(wide);
	return channel->OptionSends.size() == 1 && channel->OptionSends[0].Node == 0
		&& std::strcmp(reinterpret_cast<char const *>(channel->OptionSends[0].Bytes.data()) + 0x2F, expected) == 0
		&& packed.PeekBuffer() != nullptr && std::strstr(expected, packed.PeekBuffer()) != nullptr;
}

void TestGameQuery()
{
	IPXAddressClass asker = Asker();
	Fresh("game", false);
	GlobalPacketType packet = Query(0, "whoever");
	Check("game query: answered", NetShare::Answer_Query(&packet, &asker));
	Check("game query: one answer to the asker", channel->Sends.size() == 1 && channel->Sends[0].Node == 7
		&& channel->Sends[0].Ack == 1 && channel->Sends[0].Bytes.size() == 0x1C7);
	if (channel->Sends.size() == 1) {
		std::vector<unsigned char> const & bytes = channel->Sends[0].Bytes;
		Check("game query: command 1, the name, no lobby flag", Int_At(bytes, 0) == 1
			&& std::strcmp(reinterpret_cast<char const *>(bytes.data() + 4), "game") == 0
			&& Int_At(bytes, 0x2F) == 0 && Zero_Except(bytes, {{0, 1}, {4, 4}}));
	}

	// In the lobby: the flag set.
	Fresh("game", false);
	SessionClass::Instance.InLobby = true;
	Check("game query: lobby, answered", NetShare::Answer_Query(&packet, &asker));
	Check("game query: lobby flag", channel->Sends.size() == 1 && Int_At(channel->Sends[0].Bytes, 0x2F) == 1);

	// In the lobby under another handle: passed over without an answer.
	Fresh("ann", false);
	SessionClass::Instance.InLobby = true;
	Game::ScenarioStarted = true;
	Check("game query: lobby, not the host, true", NetShare::Answer_Query(&packet, &asker));
	Check("game query: lobby, not the host, no answer", channel->Sends.empty());

	// Outside the lobby under another handle: only once a scenario has
	// started.
	Fresh("ann", false);
	Check("game query: not the host, nothing started, true", NetShare::Answer_Query(&packet, &asker)
		&& channel->Sends.empty());
	Game::ScenarioStarted = true;
	Check("game query: not the host, started, answered", NetShare::Answer_Query(&packet, &asker)
		&& channel->Sends.size() == 1);

	// The handle is compared without case.
	Fresh("GAME", false);
	Check("game query: the handle without case", NetShare::Answer_Query(&packet, &asker)
		&& channel->Sends.size() == 1);

	// No network text: true, nothing sent.
	Fresh("game", false);
	Game::NetworkText[0] = 0;
	Check("game query: no network text", NetShare::Answer_Query(&packet, &asker) && channel->Sends.empty());

	// +0x23D4 set: not a query here (false).
	Fresh("game", false);
	SessionClass::Instance.unknown_23D4 = true;
	Check("game query: +0x23D4, false", !NetShare::Answer_Query(&packet, &asker) && channel->Sends.empty());
	Game::ScenarioStarted = false;
}

void TestJoinQuery()
{
	IPXAddressClass asker = Asker();
	PreSend = true;
	Mode mode;
	SessionClass::Instance.MPGameMode = &mode;

	Fresh("me", true);
	GlobalPacketType packet = Query(2, "GAME");
	Check("join query: answered", NetShare::Answer_Query(&packet, &asker));
	Check("join query: one answer to the asker", channel->Sends.size() == 1 && channel->Sends[0].Node == 7
		&& channel->Sends[0].Ack == 1 && channel->Sends[0].Bytes.size() == 0x1C7);
	if (channel->Sends.size() == 1) {
		std::vector<unsigned char> const & bytes = channel->Sends[0].Bytes;
		char const * const text = reinterpret_cast<char const *>(bytes.data());
		Check("join query: command 3, handle, serial", Int_At(bytes, 0) == 3 && std::strcmp(text + 4, "me") == 0
			&& std::strcmp(text + 0x18, "1234567890123456789012") == 0);
		Check("join query: side, colour, CRC, row, observer", Int_At(bytes, 0x2F) == 3 && Int_At(bytes, 0x33) == 5
			&& static_cast<unsigned>(Int_At(bytes, 0x37)) == Game::Name_CRC(Game::NetworkText)
			&& Int_At(bytes, 0x53) == 2 && Int_At(bytes, 0x57) == 1);
		Check("join query: the rest zero", Zero_Except(bytes, {{0, 1}, {4, 2}, {0x18, 22}, {0x2F, 4}, {0x33, 4},
			{0x37, 4}, {0x53, 4}, {0x57, 4}}));
	}
	Check("join query: from the first node, options sent (forced, now) and slot 24", Options_Sent()
		&& mode.Slot24 == 1);

	// The first node not an observer: the flag cleared.
	Fresh("me", false);
	Check("join query: not an observer", NetShare::Answer_Query(&packet, &asker) && channel->Sends.size() == 1
		&& Int_At(channel->Sends[0].Bytes, 0x57) == 0);
	// Another row than the observers'.
	Fresh("me", true);
	SessionClass::Instance.OwnRow = 1;
	Check("join query: another row", NetShare::Answer_Query(&packet, &asker) && channel->Sends.size() == 1
		&& Int_At(channel->Sends[0].Bytes, 0x57) == 0 && Int_At(channel->Sends[0].Bytes, 0x53) == 1);

	// The side and colour not chosen: -2.
	Fresh("me", true);
	SessionClass::Instance.idxSide2 = -2;
	SessionClass::Instance.unknown_160 = -2;
	NetShare::Answer_Query(&packet, &asker);
	Check("join query: nothing chosen", channel->Sends.size() == 1 && Int_At(channel->Sends[0].Bytes, 0x2F) == -2
		&& Int_At(channel->Sends[0].Bytes, 0x33) == -2);

	// The first node's name differs from the query's: no options; without
	// a game mode only the options.
	Fresh("me", true);
	Copy(Nodes[0].Name, u"host");
	mode.Slot24 = 0;
	Check("join query: another first node", NetShare::Answer_Query(&packet, &asker) && channel->Sends.size() == 1
		&& channel->OptionSends.empty() && mode.Slot24 == 0);
	Fresh("me", true);
	SessionClass::Instance.MPGameMode = nullptr;
	Check("join query: no game mode", NetShare::Answer_Query(&packet, &asker) && Options_Sent());
	SessionClass::Instance.MPGameMode = &mode;

	// No nodes: true, nothing sent.
	Fresh("me", true);
	NodeNameType::Array.Clear();
	Check("join query: no nodes", NetShare::Answer_Query(&packet, &asker) && channel->Sends.empty()
		&& channel->OptionSends.empty());

	// Not answered (false): another game's name, no network text, +0x23D4,
	// the lobby not far enough.
	Fresh("me", true);
	GlobalPacketType other = Query(2, "other");
	Check("join query: another game", !NetShare::Answer_Query(&other, &asker));
	Fresh("me", true);
	Game::NetworkText[0] = 0;
	GlobalPacketType empty = Query(2, "");
	Check("join query: no network text", !NetShare::Answer_Query(&empty, &asker));
	Fresh("me", true);
	SessionClass::Instance.unknown_23D4 = true;
	Check("join query: +0x23D4", !NetShare::Answer_Query(&packet, &asker));
	Fresh("me", true);
	NetShare::LobbyState = 1;
	Check("join query: lobby state 1", !NetShare::Answer_Query(&packet, &asker));
	Check("join query: none of them sent", channel->Sends.empty() && channel->OptionSends.empty());

	// Other commands: false.
	Fresh("me", true);
	GlobalPacketType chat = Query(0xC, "game");
	GlobalPacketType answer = Query(1, "game");
	Check("other commands: false", !NetShare::Answer_Query(&chat, &asker) && !NetShare::Answer_Query(&answer, &asker)
		&& channel->Sends.empty());
	SessionClass::Instance.MPGameMode = nullptr;
	PreSend = false;
}

} // namespace

int main()
{
	IPXAddressClass::SetProtocol(2);
	channel = new Channel;
	channel->Init();
	IPXManagerClass & manager = IPXManagerClass::Instance;
	manager.GlobalChannel = channel;
	manager.IPXStatus = 1;
	manager.Listening = 1;

	TestGameQuery();
	TestJoinQuery();

	manager.GlobalChannel = nullptr;
	manager.IPXStatus = 0;
	manager.Listening = 0;
	delete channel;
	NodeNameType::Array.Clear();
	SessionClass::Instance.Handle[0] = 0;
	Game::NetworkText[0] = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
