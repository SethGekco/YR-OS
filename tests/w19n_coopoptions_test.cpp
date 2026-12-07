// The co-operative campaign's network options and score table (wave 19a,
// network pass): the accept button's state, the host's options packet
// (0x32) sent to the player rows' nodes through a recording global
// channel and decoded back into the rows and the computer slots, a
// player's own choices (0x33) checked against the game mode (a test mode
// taking countries below 5, falling back to 7) and the colour and start
// tables, and the score table made from the houses. Expected values by
// hand from the disassembly.
// VERIFIES 0x46FB50
// VERIFIES 0x46D4A0
// VERIFIES 0x46D650
// VERIFIES 0x46D8B0
// VERIFIES 0x46DA70
#include "coopcamp/coopcampdialog.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/com.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "session/globalpackettype.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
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

void Name(WideChar * out, char16_t const * text)
{
	int i = 0;
	for (; text[i] != 0; ++i) {
		out[i] = text[i];
	}
	out[i] = 0;
}

// A global channel that records what it is asked to send.
struct Channel : IPXGlobalConnClass
{
	struct Sent
	{
		std::vector<unsigned char> Bytes;
		IPXAddressClass Address;
		int Ack;
	};
	int Send_Packet(void const * buf, int buflen, IPXAddressClass const * address, int ack_req, unsigned short,
		int) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buf);
		Packets.push_back(Sent{std::vector<unsigned char>(bytes, bytes + buflen), *address, ack_req});
		return 1;
	}
	std::vector<Sent> Packets;
};

// The dialog's controls (fake handles) and what was enabled.
char AcceptControl;
char OtherControl;
char DifficultyControl;
bool HasAccept = true;
bool HasOther = true;
std::vector<std::pair<void *, int>> Enabled;

// A mode that takes countries below 5 and falls back to 7.
struct Mode : MPBattleClass
{
	bool vt_entry_1C(unsigned country) override { return static_cast<int>(country) < 5; }
	int vt_entry_28() override { return 7; }
};

NodeNameType Nodes[6] = {};    // 0 this computer's, 1 another player's, 2 open, 3 closed, 4 an AI placeholder, 5 waiting

void Fresh_Nodes()
{
	char16_t const * const names[6] = {u"host", u"guest", u"open", u"closed", u"easy", u"waiting"};
	for (int i = 0; i < 6; ++i) {
		std::memset(&Nodes[i], 0, sizeof(Nodes[i]));
		Name(Nodes[i].Name, names[i]);
		Nodes[i].Country = 10 * i + 1;
		Nodes[i].Color = 10 * i + 2;
		Nodes[i].StartPoint = 10 * i + 3;
	}
	Nodes[1].Address[4] = 0x42;
	SessionClass & session = SessionClass::Instance;
	for (NodeNameType *& row : session.PlayerRowNodes) {
		row = nullptr;
	}
	session.PlayerRowNodes[0] = &Nodes[0];
	session.PlayerRowNodes[1] = &Nodes[1];
	session.PlayerRowNodes[2] = &Nodes[2];
	session.PlayerRowNodes[4] = &Nodes[3];
	session.PlayerRowNodes[5] = &Nodes[4];
	session.PlayerRowNodes[6] = &Nodes[5];
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&Nodes[0]);
	NodeNameType::Array.AddItem(&Nodes[1]);
}

int Word(std::vector<unsigned char> const & bytes, int at)
{
	int value = 0;
	std::memcpy(&value, bytes.data() + at, 4);
	return value;
}

void TestAccept()
{
	SessionClass & session = SessionClass::Instance;
	Platform::DialogItemHandler = [](void *, int id) -> void * {
		if (id == 0x6D1) {
			return HasAccept ? &AcceptControl : nullptr;
		}
		if (id == 0x5C0) {
			return HasOther ? &OtherControl : nullptr;
		}
		return nullptr;
	};
	Platform::EnableWindowHandler = [](void * window, int enable) {
		Enabled.emplace_back(window, enable);
		return 0;
	};
	using E = std::vector<std::pair<void *, int>>;
	Fresh_Nodes(); // two nodes
	session.OwnRow = 1;
	session.ScoreCount = 3;
	Enabled.clear();
	CoopCampaignDialog::Enable_Accept(nullptr);
	Check("accept: fewer players than lines", Enabled == E{{&AcceptControl, 0}, {&OtherControl, 1}});
	HasOther = false;
	Enabled.clear();
	CoopCampaignDialog::Enable_Accept(nullptr);
	Check("accept: fewer players, no 0x5C0", Enabled == E{{&AcceptControl, 0}});
	HasOther = true;
	session.ScoreCount = 2;
	CoopCampaignDialog::Accepted[1] = false;
	Enabled.clear();
	CoopCampaignDialog::Enable_Accept(nullptr);
	Check("accept: not accepted yet", Enabled == E{{&AcceptControl, 1}});
	CoopCampaignDialog::Accepted[1] = true;
	Enabled.clear();
	CoopCampaignDialog::Enable_Accept(nullptr);
	Check("accept: accepted", Enabled == E{{&AcceptControl, 0}});
	HasAccept = false;
	Enabled.clear();
	CoopCampaignDialog::Enable_Accept(nullptr);
	Check("accept: no button", Enabled.empty());
	HasAccept = true;
	CoopCampaignDialog::Accepted[1] = false;
	session.ScoreCount = 0;
	Platform::DialogItemHandler = nullptr;
	Platform::EnableWindowHandler = nullptr;
}

void Fill_AI(int base)
{
	AISlotsStruct & ai = SessionClass::Instance.Config.AISlots;
	for (int i = 0; i < 8; ++i) {
		ai.Difficulties[i] = base + i;
		ai.Countries[i] = base + 10 + i;
		ai.Colors[i] = base + 20 + i;
		ai.Starts[i] = base + 30 + i;
		ai.Allies[i] = base + 40 + i;
	}
}

void TestSend(Channel & channel)
{
	SessionClass & session = SessionClass::Instance;
	Fresh_Nodes();
	std::strcpy(session.Handle, "host");
	Name(Game::NetworkText, u"host");
	GameOptionsClass::Instance.CampDifficulty = 2;
	Fill_AI(100);
	session.Ports[1] = 0x1234;
	channel.Packets.clear();
	CoopCampaignDialog::Send_Options();
	Check("send: to the one player", channel.Packets.size() == 1);
	if (channel.Packets.size() == 1) {
		Channel::Sent const & sent = channel.Packets[0];
		std::vector<unsigned char> const & p = sent.Bytes;
		Check("send: the packet's size, acknowledged", p.size() == 0x1C7 && sent.Ack == 1
			&& sent.Address.NodeAddress[0] == 0x42);
		Check("send: command, name, difficulty", Word(p, 0) == 0x32 && std::strcmp(reinterpret_cast<char const *>(&p[4]), "host") == 0
			&& p[0x2F] == 2);
		// Rows: 0 and 1 players, 2 open (-1), 3 empty (-1), 4 closed (-1),
		// 5 the AI placeholder and 6 the waiting one read as nodes, 7
		// empty.
		Check("send: row 0", Word(p, 0x30) == 3 && Word(p, 0x50) == 1 && Word(p, 0x70) == 2);
		Check("send: row 1", Word(p, 0x34) == 13 && Word(p, 0x54) == 11 && Word(p, 0x74) == 12);
		Check("send: open, empty, closed rows", Word(p, 0x38) == -1 && Word(p, 0x58) == -1 && Word(p, 0x78) == -1
			&& Word(p, 0x3C) == -1 && Word(p, 0x40) == -1 && Word(p, 0x60) == -1 && Word(p, 0x80) == -1);
		Check("send: placeholder nodes read", Word(p, 0x44) == 43 && Word(p, 0x48) == 53 && Word(p, 0x4C) == -1);
		Check("send: the computer slots", Word(p, 0x90) == 110 && Word(p, 0xB0) == 120 && Word(p, 0xD0) == 100
			&& Word(p, 0xF0) == 130 && Word(p, 0x110) == 140 && Word(p, 0x12C) == 147);
	}
	// Not the network name: nothing.
	Name(Game::NetworkText, u"other");
	channel.Packets.clear();
	CoopCampaignDialog::Send_Options();
	Check("send: another handle sends nothing", channel.Packets.empty());
	Name(Game::NetworkText, u"host");
}

// The received packet as the host built it.
void Receive(CampaignOptionsPacket const & packet)
{
	std::memcpy(static_cast<void *>(&SessionClass::Instance.GlobalReceivePacket), &packet, sizeof(packet));
}

std::vector<std::pair<unsigned, long>> Posted()
{
	std::vector<std::pair<unsigned, long>> out;
	for (Platform_PostedMessage const & message : Platform_PostedMessages()) {
		if (message.Window == &DifficultyControl && message.WParam == 1) {
			out.emplace_back(message.Id, message.LParam);
		}
	}
	return out;
}

void TestDecode()
{
	SessionClass & session = SessionClass::Instance;
	Fresh_Nodes();
	Fill_AI(100);
	GameOptionsClass::Instance.CampDifficulty = 2;
	CampaignOptionsPacket packet;
	packet.Command = 0x32;
	packet.Difficulty = 2;
	for (int row = 0; row < 8; ++row) {
		packet.Starts[row] = Nodes[row < 6 ? row : 0].StartPoint;
		packet.AICountries[row] = 110 + row;
		packet.AIColors[row] = 120 + row;
		packet.AIDifficulties[row] = 100 + row;
		packet.AIStarts[row] = 130 + row;
		packet.AIAllies[row] = 140 + row;
	}
	packet.Starts[0] = 3;
	packet.Countries[0] = 1;
	packet.Colors[0] = 2;
	packet.Starts[1] = 13;
	packet.Countries[1] = 11;
	packet.Colors[1] = 12;
	// The AI placeholder row (5) and the waiting row (6) are read too.
	packet.Starts[5] = 43;
	packet.Countries[5] = 41;
	packet.Colors[5] = 42;
	packet.Starts[6] = 53;
	packet.Countries[6] = 51;
	packet.Colors[6] = 52;
	Receive(packet);
	Check("decode: nothing new", !CoopCampaignDialog::Decode_Options());

	packet.Countries[1] = -2;
	Receive(packet);
	Check("decode: a row's country", CoopCampaignDialog::Decode_Options() && Nodes[1].InitialCountry == -2
		&& Nodes[1].Country == 0);
	// The open row (2) and the closed row (4) are passed over.
	packet.Starts[2] = 99;
	packet.Starts[4] = 99;
	Receive(packet);
	Check("decode: the open and closed rows untouched", !CoopCampaignDialog::Decode_Options()
		&& Nodes[2].StartPoint == 23 && Nodes[3].StartPoint == 33);
	packet.AIAllies[7] = 1;
	Receive(packet);
	Check("decode: a computer slot", CoopCampaignDialog::Decode_Options()
		&& session.Config.AISlots.Allies[7] == 1);

	// The difficulty, posted to the dialog's control.
	Platform_PostedMessages().clear();
	UI::DialogStack[0] = UI::DialogStackEntry{&AcceptControl, 0xBC6};
	UI::DialogCount = 1;
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		return dialog == &AcceptControl && id == 0x732 ? &DifficultyControl : nullptr;
	};
	packet.Difficulty = -1;
	Receive(packet);
	Check("decode: the difficulty", CoopCampaignDialog::Decode_Options()
		&& GameOptionsClass::Instance.CampDifficulty == -1);
	Check("decode: posted", Posted() == std::vector<std::pair<unsigned, long>>{{0x405, -1}});
	UI::DialogStack[0] = UI::DialogStackEntry{};
	UI::DialogCount = 0;
	Platform::DialogItemHandler = nullptr;
	Platform_PostedMessages().clear();

	packet.Command = 0x33;
	Receive(packet);
	Check("decode: another command", !CoopCampaignDialog::Decode_Options());
	GameOptionsClass::Instance.CampDifficulty = 0;
}

void Free_Choices()
{
	for (GDlgSupp::Choice & choice : GDlgSupp::ColorChoices) {
		choice.Owner = -1;
	}
	for (GDlgSupp::Choice & choice : GDlgSupp::StartChoices) {
		choice.Owner = -1;
	}
}

void Player(char const * name, int start, int country, int color)
{
	PlayerOptionsPacket packet;
	packet.Command = 0x33;
	std::strcpy(packet.Name, name);
	packet.Start = start;
	packet.Country = country;
	packet.Color = color;
	std::memcpy(static_cast<void *>(&SessionClass::Instance.GlobalReceivePacket), &packet, sizeof(packet));
}

void TestPlayer(Mode & mode)
{
	SessionClass & session = SessionClass::Instance;
	Fresh_Nodes();
	Free_Choices();
	session.MPGameMode = &mode;
	NodeNameType & guest = Nodes[1]; // country 11, colour 12, start 13

	if constexpr (Fixes::Enabled) {
		// The search passes row 3, which holds no node: the executable
		// reads its name through the null (FIX CoopPlayerRowNullNode).
		Player("nobody", 1, 1, 1);
		Check("player: no such row (fixed)", !CoopCampaignDialog::Decode_Player_Options() && guest.Country == 11);
	}

	// A country the mode takes; the colour and start free.
	Player("guest", 4, 3, 5);
	Check("player: taken over", CoopCampaignDialog::Decode_Player_Options() && guest.Country == 3
		&& guest.Color == 5 && guest.StartPoint == 4);
	// The same again: the colour (5) differs from the start asked for (4).
	Check("player: the same, the start quirk", CoopCampaignDialog::Decode_Player_Options());
	Player("guest", 5, 3, 5);
	Check("player: colour equal to the start, nothing", !CoopCampaignDialog::Decode_Player_Options()
		&& guest.StartPoint == 5);

	// A country the mode refuses: the node's own kept when allowed, else
	// the fallback.
	Player("guest", 5, 9, 5);
	Check("player: refused, own kept", CoopCampaignDialog::Decode_Player_Options() && guest.Country == 3);
	guest.Country = 8;
	Player("guest", 5, 9, 5);
	Check("player: refused, the fallback", CoopCampaignDialog::Decode_Player_Options() && guest.Country == 7);
	session.MPGameMode = nullptr;
	Player("guest", 5, 9, 5);
	Check("player: no mode, the country kept", CoopCampaignDialog::Decode_Player_Options() && guest.Country == 7);
	session.MPGameMode = &mode;

	// A colour another row holds: random when not the node's own.
	GDlgSupp::ColorChoices[6].Owner = 0;
	Player("guest", 6, 7, 6);
	Check("player: a taken colour", CoopCampaignDialog::Decode_Player_Options() && guest.Color == -1
		&& guest.InitialColor == -2);
	guest.Color = 6;
	guest.InitialColor = -1;
	Player("guest", 6, 7, 6);
	Check("player: a taken colour, its own", !CoopCampaignDialog::Decode_Player_Options() && guest.Color == 6);

	// A taken start point: random when not its own, and no change counted.
	GDlgSupp::StartChoices[2].Owner = 0;
	Player("guest", 2, 7, 6);
	bool const changed = CoopCampaignDialog::Decode_Player_Options();
	Check("player: a taken start", changed && guest.StartPoint == -1 && guest.InitialStartPoint == -2);
	guest.StartPoint = 6;
	guest.InitialStartPoint = -1;
	Player("guest", 2, 7, 6);
	// Colour 6, start asked 2: the quirk counts a change; the start
	// becomes random (not counted).
	Check("player: taken start, colour quirk", CoopCampaignDialog::Decode_Player_Options()
		&& guest.StartPoint == -1);
	guest.Color = 2;
	guest.StartPoint = 6;
	guest.InitialStartPoint = -1;
	GDlgSupp::ColorChoices[2].Owner = 0;
	Player("guest", 2, 7, 2);
	Check("player: only the taken start, not counted", !CoopCampaignDialog::Decode_Player_Options()
		&& guest.StartPoint == -1);

	// Random choices (-2): taken in the executable (a zero word read as
	// the owner), not with FIX CoopChoiceTakenBound; either way the node
	// ends up random.
	Free_Choices();
	Player("guest", -2, 7, -2);
	Check("player: random", CoopCampaignDialog::Decode_Player_Options() && guest.InitialColor == -2
		&& guest.InitialStartPoint == -2);
	session.MPGameMode = nullptr;
	Free_Choices();
}

HouseClass * House(HouseTypeClass * type, char16_t const * name, bool human)
{
	auto * const house = new HouseClass; // kept
	house->Type = type;
	Name(house->UIName, name);
	house->IsHumanPlayer = human;
	return house;
}

void TestScores()
{
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 3;
	auto * const country = new HouseTypeClass; // kept
	auto * const passive = new HouseTypeClass;
	passive->MultiplayPassive = true;
	HouseClass * houses[5] = {
		House(country, u"alpha", true),
		House(country, u"computer", false),
		House(passive, u"neutral", true),
		House(country, u"twenty characters ab", true),
		nullptr,
	};
	HouseClass & alpha = *houses[0];
	alpha.ColorSchemeIndex = 4;
	alpha.KilledUnitsOfHouses[0] = 2;
	alpha.KilledUnitsOfHouses[19] = 3;
	alpha.KilledBuildingsOfHouses[5] = 4;
	alpha.TotalKilledUnits = 5;
	alpha.TotalKilledBuildings = 6;
	alpha.ActiveBuildingTypes.Total = 7;
	alpha.ActiveUnitTypes.Total = 8;
	alpha.ActiveInfantryTypes.Total = 9;
	alpha.ActiveAircraftTypes.Total = 10;
	alpha.PointTotal = 500;
	HouseClass & last = *houses[3];
	last.Defeated = true;
	last.PointTotal = -5;
	last.ColorSchemeIndex = 9;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 5;
	session.ScoreSurvivor = -7;
	session.Scores[1].Lost[1] = 99; // not cleared
	CoopCampaignDialog::Fill_Score_Table();
	CampaignScoreType const & a = session.Scores[0];
	CampaignScoreType const & b = session.Scores[1];
	Check("scores: two lines", session.ScoreCount == 2);
	Check("scores: alpha", std::u16string(a.Name) == u"alpha" && a.Color == 4 && a.Survived == 1
		&& a.Lost[0] == 11 && a.Kills[0] == 9 && a.Built[0] == 45 && a.Score[0] == 500);
	Check("scores: the defeated house", std::u16string(b.Name, 20) == u"twenty characters ab" && b.Color == 9
		&& b.Survived == 0 && b.Lost[0] == 0 && b.Kills[0] == 0 && b.Built[0] == 0 && b.Score[0] == 0
		&& b.Lost[1] == 99);
	Check("scores: the survivor", session.ScoreSurvivor == 0);

	// A campaign: houses in the player's control count too.
	session.GameMode = 0;
	houses[1]->IsInPlayerControl = true;
	CoopCampaignDialog::Fill_Score_Table();
	Check("scores: campaign", session.ScoreCount == 3 && std::u16string(session.Scores[1].Name) == u"computer"
		&& session.ScoreSurvivor == 1);
	HouseClass::ArrayCount = 0;
	CoopCampaignDialog::Fill_Score_Table();
	Check("scores: no houses", session.ScoreCount == 0 && session.ScoreSurvivor == 1);
	HouseClass::ArrayItems = nullptr;
	session.ScoreCount = 0;
}

} // namespace

int main()
{
	NetShare::OpenSlot = &Nodes[2];
	NetShare::ClosedSlot = &Nodes[3];
	NetShare::EasyAISlot = &Nodes[4];
	NetShare::WaitingSlot = &Nodes[5];
	IPXManagerClass & ipx = IPXManagerClass::Instance;
	static Channel channel;
	ipx.IPXStatus = 1;
	ipx.Listening = 1;
	ipx.GlobalChannel = &channel;

	TestAccept();
	TestSend(channel);
	TestDecode();
	static Mode mode;
	TestPlayer(mode);
	TestScores();

	ipx.GlobalChannel = nullptr;
	ipx.IPXStatus = 0;
	ipx.Listening = 0;
	NodeNameType::Array.Clear();
	for (NodeNameType *& row : SessionClass::Instance.PlayerRowNodes) {
		row = nullptr;
	}
	NetShare::OpenSlot = nullptr;
	NetShare::ClosedSlot = nullptr;
	NetShare::EasyAISlot = nullptr;
	NetShare::WaitingSlot = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
