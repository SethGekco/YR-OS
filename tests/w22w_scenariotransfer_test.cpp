// VERIFIES 0x6951F0
// VERIFIES 0x6941A0
// VERIFIES 0x693B70
// VERIFIES 0x795CD0
//
// The scenario's transfer before an online game (wave 22w): the local
// scenario looked for (Find_Scenario_File), a file received chunk by chunk
// (Receive_Remote_File), the scenario fetched from the host
// (Get_Scenario_From_Host) and the negotiation of Start_Game_Now
// (WOL::Negotiate_Scenario_Transfer). Expected values by hand from the
// disassembly:
//
// - Find: never RandMap.Sed; a listed map (the name without case) whose
//   file has the size and whose [Digest] 1 is the digest asked (any with a
//   null or empty digest; a file without the key answers the default "No
//   digest here mate. Nope.") gives true and the map's own name. A missing
//   file asks for the CD with checkCD (Suspended raised and lowered) and
//   still gives false.
// - Receive (the channel, GameMode 0, no progress screen): a 400-byte file
//   in three chunks from the route address; a chunk from another node, a
//   stray command, a repeated chunk and a chunk past the file's end are
//   dropped; any old file is deleted first. On the internet (GameMode 4,
//   the session in the lobby so the idle work leaves the channel alone)
//   the sender's name is what counts (the first flagged user's), not the
//   address, and the channel's timing is 0x78, -1, 0x4B0 meanwhile.
// - Get: REQ_SCENARIO (0x10, "me") to the host by name (to the route
//   address in GameMode 3); the host's announcement (a stray command and
//   one from another node dropped) names the file; the acknowledgement
//   (0x15, "me") to the route address; then the file received.
// - Negotiate (GameMode 0, so the idle work does not service the
//   channel): the host collects each node's first answer by address and
//   name (another product's packet, a wrong name and a repeat ignored) and
//   sends GO (0x0B, "me", 0x2F bytes) to each other node; a DONT_GO
//   (failure 1; that node's ConnectResults 0 when below its limit) or a
//   NO_SCENARIO (2) gives DONT_GO to all; REQ_SCENARIO lists the asking
//   nodes in the session and sends the scenario, a failed send giving 2
//   but GO all the same. The player sends READY_TO_GO (DONT_GO when not
//   verified) or NO_SCENARIO (no name) to the host and waits for the
//   host's GO; the host's DONT_GO marks the host's node 3. The routing is
//   off and the timing 0x32, -1, 5000 while it runs; afterwards eight
//   response times (at least 120) and the response time plus 2.
//
// The fetch from inside the negotiation (with its progress screen) and the
// serial line are not run; the countdowns run out only after hundreds of
// 16 ms ticks, so every case here ends on a packet.

#include "runtime/fixes.h"
#include "game/initialvalues.h"
#include "ipx/commbufferclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "platform/cd.h"
#include "scenario/scenarioclass.h"
#include "session/globalpackettype.h"
#include "session/multimission.h"
#include "session/nodenametype.h"
#include "session/sendfile.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/ui.h"
#include "w21w_fakes.h"
#include "w27_cdprobe.h"
#include "wol/gamestart.h"
#include "wol/lists.h"

#include <cstdio>
#include <cstring>
#include <deque>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace {

int failures = 0;

void Check(char const * name, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", name);
		++failures;
	}
}

// ---- the players and the channel ---------------------------------------------

NodeNameType Nodes[3] = {};
char const * const NodeNames[3] = {"me", "ann", "bob"};

IPXAddressClass Address_Of(int node)
{
	IPXAddressClass address;
	std::memcpy(&address, Nodes[node].Address, sizeof address);
	return address;
}

// A packet sent: its bytes, the node it went to (the fourth byte of the
// address: node + 1), the acknowledgement asked, and the routing and the
// manager's retry delta at the time.
struct Sent
{
	std::vector<unsigned char> Bytes;
	int Node;
	int Ack;
	bool Routed;
	int Retry;

	int Command() const
	{
		int command = 0;
		std::memcpy(&command, Bytes.data(), sizeof command);
		return command;
	}
	std::string Name() const { return std::string(reinterpret_cast<char const *>(Bytes.data() + 4)); }
};

// A packet waiting: 0x1C7 bytes (zero-padded), the node it comes from and
// its product.
struct Waiting
{
	std::vector<unsigned char> Bytes;
	int Node;
	unsigned short Product;
};

struct Channel : IPXGlobalConnClass
{
	Channel() : IPXGlobalConnClass(4, 4, 0x200, 0xAA04, 0x2222) {}

	int Send_Packet(void const * buf, int buflen, IPXAddressClass const * address, int ack_req, unsigned short,
		int) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buf);
		Sends.push_back(Sent{std::vector<unsigned char>(bytes, bytes + buflen),
			address != nullptr ? address->NodeAddress[3] - 1 : -1, ack_req, unknown_C8,
			IPXManagerClass::Instance.RetryDelta});
		return 1;
	}

	int Get_Packet(void * buf, int * buflen, IPXAddressClass * address, unsigned short * productid) override
	{
		if (Answers.empty()) {
			return 0;
		}
		Waiting const answer = Answers.front();
		Answers.pop_front();
		RetryWhileTaken.push_back(RetryDelta);
		std::memcpy(buf, answer.Bytes.data(), answer.Bytes.size());
		*buflen = static_cast<int>(answer.Bytes.size());
		*address = Address_Of(answer.Node);
		*productid = answer.Product;
		return 1;
	}

	std::vector<Sent> Sends;
	std::deque<Waiting> Answers;
	std::vector<int> RetryWhileTaken;
};

Channel * TheChannel = nullptr;

std::vector<unsigned char> Blank()
{
	return std::vector<unsigned char>(0x1C7, 0);
}

template<class T>
void Put(std::vector<unsigned char> & bytes, std::size_t at, T value)
{
	std::memcpy(bytes.data() + at, &value, sizeof value);
}

void Put_Text(std::vector<unsigned char> & bytes, std::size_t at, char const * text)
{
	std::memcpy(bytes.data() + at, text, std::strlen(text) + 1);
}

// A GlobalPacketType of `command` named `name` from `node`.
void Answer(int command, char const * name, int node, unsigned short product = 0xAA04)
{
	std::vector<unsigned char> bytes = Blank();
	Put(bytes, 0, command);
	Put_Text(bytes, 4, name);
	TheChannel->Answers.push_back(Waiting{bytes, node, product});
}

// The file's announcement (0x11): the sender at +4, the size at +0xAF, the
// name at +0xB3.
void Announce(char const * sender, int size, char const * name, int node)
{
	std::vector<unsigned char> bytes = Blank();
	Put(bytes, 0, 0x11);
	Put_Text(bytes, 4, sender);
	Put(bytes, 0xAF, size);
	Put_Text(bytes, 0xB3, name);
	TheChannel->Answers.push_back(Waiting{bytes, node, 0xAA04});
}

// A chunk (0x12): the sender at +4, the index and length words at +0x18
// and +0x1A, `length` bytes of `fill` at +0x1C.
void Chunk(char const * sender, int index, int length, unsigned char fill, int node)
{
	std::vector<unsigned char> bytes = Blank();
	Put(bytes, 0, 0x12);
	Put_Text(bytes, 4, sender);
	Put(bytes, 0x18, static_cast<unsigned short>(index));
	Put(bytes, 0x1A, static_cast<unsigned short>(length));
	std::memset(bytes.data() + 0x1C, fill, static_cast<std::size_t>(length));
	TheChannel->Answers.push_back(Waiting{bytes, node, 0xAA04});
}

// Users named as the nodes, `host` flagged (bit 0); this player is "me".
void Users(int host)
{
	WOL::Users.Clear();
	for (int i = 0; i < 3; ++i) {
		WOL::Users.Insert(W21w::User(NodeNames[i], i == host ? 1u : 0u), i);
	}
}

void Write_File(char const * name, std::string const & bytes)
{
	if (std::FILE * const file = std::fopen(name, "wb")) {
		std::fwrite(bytes.data(), 1, bytes.size(), file);
		std::fclose(file);
	}
}

std::string Read_File(char const * name)
{
	std::string bytes;
	if (std::FILE * const file = std::fopen(name, "rb")) {
		char buffer[512];
		std::size_t got = 0;
		while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0) {
			bytes.append(buffer, got);
		}
		std::fclose(file);
	}
	return bytes;
}

bool Exists(char const * name)
{
	struct stat info;
	return stat(name, &info) == 0;
}

// The maps listed in the session: MAP1.MAP (a file with a digest),
// PLAIN.MAP (a file without one), GONE.MAP (no file) and RandMap.Sed.
MultiMission Maps[4];
std::string const Map1 = "[Digest]\n1=abcdef\n";
std::string const Plain = "[Basic]\nName=x\n";

void List_Maps()
{
	SessionClass & session = SessionClass::Instance;
	char const * const names[4] = {"MAP1.MAP", "PLAIN.MAP", "GONE.MAP", "RandMap.Sed"};
	session.MultiMission.Clear();
	for (int i = 0; i < 4; ++i) {
		std::strcpy(Maps[i].FileName, names[i]);
		session.MultiMission.AddItem(&Maps[i]);
	}
	// A missing map asks for the CD its first Players word names, read
	// unchecked (FIX MultiMissionNoPlayers): a list with 0, the CD the
	// guarded read answers without one.
	if (Maps[2].Players.Count == 0) {
		Maps[2].Players.AddItem(0);
	}
	Write_File("MAP1.MAP", Map1);
	Write_File("PLAIN.MAP", Plain);
	Write_File("RandMap.Sed", Map1);
	std::remove("GONE.MAP");
}

// ---- Find_Scenario_File ----------------------------------------------------

void TestFind()
{
	List_Maps();
	SessionClass & session = SessionClass::Instance;
	int const size = static_cast<int>(Map1.size());
	char name[0x104];
	auto find = [&](char const * asked, int bytes, char const * digest, bool checkCD) {
		std::strcpy(name, asked);
		return Find_Scenario_File(name, bytes, digest, false, checkCD);
	};
	Check("find: the map without case, its own name", find("map1.map", size, "abcdef", true)
		&& std::strcmp(name, "MAP1.MAP") == 0);
	Check("find: another size", !find("MAP1.MAP", size + 1, "abcdef", true) && std::strcmp(name, "MAP1.MAP") == 0);
	Check("find: another digest", !find("MAP1.MAP", size, "abcdeg", true));
	Check("find: an empty digest: any", find("MAP1.MAP", size, "", true));
	Check("find: no digest: any", find("MAP1.MAP", size, nullptr, true));
	Check("find: no key: the default digest", find("PLAIN.MAP", static_cast<int>(Plain.size()),
		"No digest here mate. Nope.", false));
	Check("find: no key, a digest asked", !find("PLAIN.MAP", static_cast<int>(Plain.size()), "abcdef", false));
	Check("find: never RandMap.Sed", !find("randmap.sed", size, "", false));
	Check("find: not listed", !find("OTHER.MAP", size, "", true));
	W27CDProbe cd;
	int const suspended = session.Suspended;
	Check("find: missing, no CD asked", !find("GONE.MAP", 0, "", false) && W27CDProbe::Asks == 0);
	// The drive is asked for its disc (GetCurrentCDNumber), then the CD
	// check asks it again.
	Check("find: missing, the CD asked", !find("GONE.MAP", 0, "", true) && W27CDProbe::Asks == 2
		&& session.Suspended == suspended);
}

// ---- Receive_Remote_File ---------------------------------------------------

void TestReceive()
{
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 0;
	session.RouterAddress = Address_Of(1);
	Users(1);
	Write_File("OUT.BIN", std::string(1000, 'x'));
	TheChannel->Answers.clear();
	Chunk("ann", 1, 0xC0, 0xB1, 1);
	Chunk("ann", 0, 0xC0, 0xEE, 2); // from bob's address: not the route
	Answer(0x33, "ann", 1);
	Chunk("ann", 0, 0xC0, 0xA0, 1);
	Chunk("ann", 0, 0xC0, 0xEE, 1); // again
	if constexpr (Fixes::Enabled) {
		// FIX ReceiveFileChunkBound: the executable marks and copies a
		// chunk past the file's end unchecked (past its blocks).
		Chunk("ann", 7, 0x10, 0xEE, 1); // past the file's end
	}
	Chunk("ann", 2, 0x10, 0xC2, 1);
	bool const received = Receive_Remote_File("OUT.BIN", 400, 3, false);
	std::string const expected = std::string(0xC0, '\xA0') + std::string(0xC0, '\xB1') + std::string(0x10, '\xC2');
	Check("receive: three chunks", received && TheChannel->Answers.empty());
	Check("receive: the file replaced", Read_File("OUT.BIN") == expected);

	// The internet: the sender's name counts, not its address.
	session.GameMode = 4;
	session.InLobby = true;
	TheChannel->RetryDelta = 7;
	TheChannel->RetryWhileTaken.clear();
	Chunk("bob", 0, 0x10, 0xEE, 1); // ann's address, bob's name
	Chunk("ANN", 0, 0x10, 0xD0, 2); // bob's address, ann's name
	bool const named = Receive_Remote_File("OUT.BIN", 0x10, 4, false);
	Check("receive: the internet, by name", named && Read_File("OUT.BIN") == std::string(0x10, '\xD0'));
	Check("receive: the internet's timing meanwhile", TheChannel->RetryWhileTaken == std::vector<int>{0x78, 0x78}
		&& TheChannel->RetryDelta == 7);
	session.GameMode = 0;
	session.InLobby = false;
	std::remove("OUT.BIN");
}

// ---- Get_Scenario_From_Host ------------------------------------------------

void TestGet()
{
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 0;
	session.RouterAddress = Address_Of(1);
	Users(1);
	TheChannel->Sends.clear();
	TheChannel->Answers.clear();
	Answer(0x33, "ann", 1);
	Announce("ann", 200, "WRONG.MAP", 2); // bob: not the route
	Announce("ann", 200, "GOT.MAP", 1);
	Chunk("ann", 1, 8, 0xB2, 1);
	Chunk("ann", 0, 0xC0, 0xA1, 1);
	char name[0x104] = "ASKED.MAP";
	bool const got = Get_Scenario_From_Host(name, 3, false);
	Check("get: the announced file", got && std::strcmp(name, "GOT.MAP") == 0
		&& Read_File("GOT.MAP") == std::string(0xC0, '\xA1') + std::string(8, '\xB2'));
	std::vector<Sent> const & sends = TheChannel->Sends;
	Check("get: REQ_SCENARIO to the host by name, then the ack to the route", sends.size() == 2
		&& sends[0].Command() == 0x10 && sends[0].Name() == "me" && sends[0].Node == 1 && sends[0].Ack == 1
		&& sends[0].Bytes.size() == 0x1C7 && sends[1].Command() == 0x15 && sends[1].Name() == "me"
		&& sends[1].Node == 1 && sends[1].Bytes.size() == 0x1C7);
	std::remove("GOT.MAP");

	// GameMode 3: the request to the route address (bob's here).
	session.GameMode = 3;
	session.InLobby = true; // the idle work leaves the channel alone
	session.RouterAddress = Address_Of(2);
	TheChannel->Sends.clear();
	Announce("bob", 8, "GOT.MAP", 2);
	Chunk("bob", 0, 8, 0xC3, 2);
	std::strcpy(name, "ASKED.MAP");
	Check("get: GameMode 3: the route", Get_Scenario_From_Host(name, 3, false) && TheChannel->Sends.size() == 2
		&& TheChannel->Sends[0].Node == 2 && TheChannel->Sends[1].Node == 2
		&& Read_File("GOT.MAP") == std::string(8, '\xC3'));
	session.GameMode = 0;
	session.InLobby = false;
	std::remove("GOT.MAP");
}

// ---- Negotiate_Scenario_Transfer -------------------------------------------

// A fresh negotiation: the channel's routing on, its response time
// `response`, nothing sent or waiting; the session's scenario MAP1.MAP of
// its size, digest abcdef.
void Fresh(unsigned response)
{
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 0;
	session.unknown_0C = 0;
	session.unknown_8D0 = false;
	std::strcpy(session.ScenarioFilename, "MAP1.MAP");
	session.unknown_8CC = static_cast<int>(Map1.size());
	std::strcpy(session.unknown_8AA, "abcdef");
	std::strcpy(ScenarioClass::Instance->FileName, "OLD.MAP");
	TheChannel->unknown_C8 = true;
	TheChannel->Queue->AverageResponseTime = response;
	TheChannel->Sends.clear();
	TheChannel->Answers.clear();
	for (int & result : WOL::ConnectResults) {
		result = -1;
	}
}

// Each send's command and node, and whether all went with the routing
// off, the timing 0x32 and (for 0x2F-byte packets) "me" or no name.
std::vector<std::pair<int, int>> Commands(bool named = true)
{
	std::vector<std::pair<int, int>> commands;
	for (Sent const & sent : TheChannel->Sends) {
		bool const ok = !sent.Routed && sent.Retry == 0x32 && sent.Bytes.size() == 0x2F && sent.Ack == 1
			&& sent.Name() == (named ? "me" : "");
		commands.emplace_back(ok ? sent.Command() : -sent.Command(), sent.Node);
	}
	return commands;
}

// The timing afterwards: the response time plus 2, -1, eight response
// times (at least 120); the routing back on.
bool Timing_After(int retry, int timeout)
{
	IPXManagerClass const & manager = IPXManagerClass::Instance;
	return manager.RetryDelta == retry && manager.MaxRetries == 0xFFFFFFFFu && manager.Timeout == timeout
		&& TheChannel->unknown_C8;
}

void TestHost()
{
	using Pairs = std::vector<std::pair<int, int>>;
	SessionClass & session = SessionClass::Instance;
	Users(0);
	Fresh(20);
	Answer(0x13, "ann", 1, 0xAA05); // another product
	Answer(0x13, "ann", 2);          // bob's address
	Answer(0x13, "ann", 1);
	Answer(0x2A, "ann", 1);          // ann answered already
	Answer(0x13, "BOB", 2);
	Check("host: everyone ready: GO", WOL::Negotiate_Scenario_Transfer(true) == 0
		&& Commands() == Pairs{{0x0B, 1}, {0x0B, 2}} && TheChannel->Answers.empty());
	Check("host: the timing after (20: 22, 160)", Timing_After(22, 160));

	Fresh(10);
	WOL::ConnectResults[2] = 5;
	Answer(0x2A, "ann", 1);
	Answer(0x2A, "bob", 2);
	Check("host: DONT_GO: 1, DONT_GO to all", WOL::Negotiate_Scenario_Transfer(true) == 1
		&& Commands() == Pairs{{0x2A, 1}, {0x2A, 2}});
	Check("host: DONT_GO marks below the limit", WOL::ConnectResults[1] == 0 && WOL::ConnectResults[2] == 5
		&& WOL::ConnectResults[0] == -1);
	Check("host: the timing after (10: 12, at least 120)", Timing_After(12, 0x78));

	Fresh(0);
	Answer(0x14, "ann", 1);
	Answer(0x13, "bob", 2);
	Check("host: NO_SCENARIO: 2", WOL::Negotiate_Scenario_Transfer(true) == 2
		&& Commands() == Pairs{{0x2A, 1}, {0x2A, 2}} && WOL::ConnectResults[1] == -1);

	Fresh(0);
	Answer(0x13, "ann", 1);
	Answer(0x13, "bob", 2);
	Check("host: not verified: 1", WOL::Negotiate_Scenario_Transfer(false) == 1
		&& Commands() == Pairs{{0x2A, 1}, {0x2A, 2}});

	// bob asks for the scenario; the scenario's file is missing, so the
	// send fails: 2, yet GO.
	Fresh(0);
	std::strcpy(ScenarioClass::Instance->FileName, "NOFILE.MAP");
	std::memset(session.unknown_8D8, 9, sizeof session.unknown_8D8);
	session.unknown_8E0 = 5;
	Answer(0x13, "ann", 1);
	Answer(0x10, "bob", 2);
	Check("host: REQ_SCENARIO, the send failed: 2 and GO", WOL::Negotiate_Scenario_Transfer(true) == 2
		&& Commands() == Pairs{{0x0B, 1}, {0x0B, 2}});
	signed char const listed[8] = {2, 0, 0, 0, 0, 0, 0, 0};
	Check("host: the asking nodes listed", std::memcmp(session.unknown_8D8, listed, 8) == 0 && session.unknown_8E0 == 1);
}

void TestPlayer()
{
	using Pairs = std::vector<std::pair<int, int>>;
	SessionClass & session = SessionClass::Instance;
	Users(1);
	Fresh(0);
	std::strcpy(session.ScenarioFilename, "map1.map");
	Answer(0x0B, "bob", 1);    // not the host's name
	Answer(0x33, "ann", 1);    // another command
	Answer(0x0B, "ANN", 2);    // the host's name: GO
	Check("player: found, READY_TO_GO, GO: 0", WOL::Negotiate_Scenario_Transfer(true) == 0
		&& Commands() == Pairs{{0x13, 1}} && TheChannel->Answers.empty() && Timing_After(2, 0x78));
	Check("player: the scenario's name kept", std::strcmp(session.ScenarioFilename, "MAP1.MAP") == 0
		&& std::strcmp(ScenarioClass::Instance->FileName, "MAP1.MAP") == 0);
	Check("player: the host's user flagged", std::strcmp(WOL::FlaggedUser.name, "ann") == 0);

	Fresh(0);
	Answer(0x0B, "ann", 1);
	Check("player: not verified: DONT_GO, 1", WOL::Negotiate_Scenario_Transfer(false) == 1
		&& Commands() == Pairs{{0x2A, 1}});

	Fresh(0);
	Answer(0x2A, "ann", 1);
	Check("player: the host's DONT_GO: 1", WOL::Negotiate_Scenario_Transfer(true) == 1
		&& Commands() == Pairs{{0x13, 1}});
	Check("player: the host's node marked 3", WOL::ConnectResults[1] == 3 && WOL::ConnectResults[0] == -1
		&& WOL::ConnectResults[2] == -1);

	Fresh(0);
	WOL::ConnectResults[1] = 4;
	Answer(0x2A, "ann", 1);
	Check("player: at its limit, not marked", WOL::Negotiate_Scenario_Transfer(true) == 1
		&& WOL::ConnectResults[1] == 4);

	// The scenario missing (another digest), not to be fetched in a
	// clan or ladder lobby (unknown_0C 1): NO_SCENARIO, 2.
	Fresh(0);
	std::strcpy(session.unknown_8AA, "zzz");
	session.unknown_0C = 1;
	Answer(0x0B, "ann", 1);
	Check("player: NO_SCENARIO: 2", WOL::Negotiate_Scenario_Transfer(true) == 2
		&& Commands(false) == Pairs{{0x14, 1}});
	// The same with unknown_8D0 outside the random map.
	Fresh(0);
	std::strcpy(session.unknown_8AA, "zzz");
	session.unknown_8D0 = true;
	Answer(0x0B, "ann", 1);
	Check("player: NO_SCENARIO with unknown_8D0: 2", WOL::Negotiate_Scenario_Transfer(true) == 2
		&& Commands(false) == Pairs{{0x14, 1}});
}

} // namespace

int main()
{
	mkdir("w22w_scenariotransfer.d", 0755);
	if (chdir("w22w_scenariotransfer.d") != 0) {
		std::printf("FAIL cannot enter w22w_scenariotransfer.d\n");
		return 1;
	}
	NodeNameType::Array.Clear();
	for (int i = 0; i < 3; ++i) {
		IPXAddressClass address;
		address.NodeAddress[0] = 10;
		address.NodeAddress[3] = static_cast<unsigned char>(i + 1);
		std::memcpy(Nodes[i].Address, &address, sizeof address);
		for (int c = 0; NodeNames[i][c] != 0; ++c) {
			Nodes[i].Name[c] = static_cast<WideChar>(NodeNames[i][c]);
		}
		NodeNameType::Array.AddItem(&Nodes[i]);
	}
	InitialValues::g_b73e40 = "me";
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	IPXManagerClass & manager = IPXManagerClass::Instance;
	Channel * const channel = new Channel();
	TheChannel = channel;
	manager.GlobalChannel = channel;
	manager.IPXStatus = 1;
	manager.Listening = 1;
	UI::DialogCount = 0;

	TestFind();
	TestReceive();
	TestGet();
	TestHost();
	TestPlayer();

	manager.GlobalChannel = nullptr;
	manager.IPXStatus = 0;
	manager.Listening = 0;
	delete channel;
	SessionClass::Instance.MultiMission.Clear();
	ScenarioClass::Instance = savedScenario;
	NodeNameType::Array.Clear();
	WOL::Users.Clear();
	InitialValues::g_b73e40 = Wstring();
	for (char const * name : {"MAP1.MAP", "PLAIN.MAP", "RandMap.Sed"}) {
		std::remove(name);
	}
	if (chdir("..") == 0) {
		rmdir("w22w_scenariotransfer.d");
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
