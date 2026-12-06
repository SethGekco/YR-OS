// Three small members of the co-operative campaign's setup dialog (wave
// 27b, batch 08). Expected values by hand from the disassembly:
// - Send_Player_Options (0x46D810): a packet of 0x1C7 bytes on the stack:
//   the word 0x33, the session's Handle (0xA8B380) strcpy'd at +0x04, the
//   first node's (NodeNameType::Array, 0xA8DA78, read three times)
//   GetStartPoint (0x696F50) at +0x2F, GetCountry (0x696F10) at +0x33 and
//   GetColor (0x696F20) at +0x37; when player row 0 (0xA8DA90) holds a
//   node, IPXManagerClass::Send_Named_Message (0x541260) of the packet,
//   0x1C7 bytes, acknowledged (1), to that node (its name is its first
//   field), then IPXManagerClass::Service (0x541820). Without a node in
//   row 0 nothing is sent.
// - Set_Item_Number (0x46DA20 and its copy 0x470C40, the same bytes): a
//   __fastcall (dialog in ECX, id in EDX, the value on the stack): swprintf
//   (0x7CA564) of "%d" (0x81B3D0) into 64 bytes, GetDlgItem (0x7E14A8) of
//   the dialog and id, SendMessageA (0x7E14A4) of 0x4B2, wParam 0, the text
//   as lParam to whatever came back (null too).
// - Service_Network (0x46FBD0): GameMode (0xA8B238) 3 jumps to
//   NetShare::Lobby_Packets_Service (0x5DAF20), 4 to WOL::Pump (0x77F900),
//   their answers; else Game::CallBack (0x48D080) and false. Seen through
//   the idle work (CallBack's in-game movie probe): the lobby service runs
//   it twice (its own call, then the packet loop's before the first, empty
//   read), WOL::Pump counts MessagePumpCount (0xAA0430) once.
#include "coopcamp/coopcampdialog.h"
#include "game/globals.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "platform/window.h"
#include "session/globalpackettype.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/inputmanagerclass.h"
#include "w19l_callbackprobe.h"

#include <climits>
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

int Word(std::vector<unsigned char> const & bytes, int at)
{
	int value = 0;
	std::memcpy(&value, bytes.data() + at, 4);
	return value;
}

NodeNameType Me = {};
NodeNameType Host = {};

void TestPlayerOptions(Channel & channel)
{
	SessionClass & session = SessionClass::Instance;
	std::memset(&Me, 0, sizeof(Me));
	std::memset(&Host, 0, sizeof(Host));
	Name(Me.Name, u"guest");
	Name(Host.Name, u"host");
	Me.Country = 4;
	Me.Color = 5;
	Me.StartPoint = 6;
	Host.Country = 14;
	Host.Color = 15;
	Host.StartPoint = 16;
	Host.Address[4] = 0x42;
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&Me);
	NodeNameType::Array.AddItem(&Host);
	for (NodeNameType *& row : session.PlayerRowNodes) {
		row = nullptr;
	}
	session.PlayerRowNodes[0] = &Host;
	session.PlayerRowNodes[1] = &Me;
	std::strcpy(session.Handle, "Guest_1");

	channel.Packets.clear();
	CoopCampaignDialog::Send_Player_Options();
	Check("options: one packet to row 0's node", channel.Packets.size() == 1);
	if (channel.Packets.size() == 1) {
		Channel::Sent const & sent = channel.Packets[0];
		std::vector<unsigned char> const & p = sent.Bytes;
		Check("options: 0x1C7 bytes, acknowledged, the host's address", p.size() == 0x1C7 && sent.Ack == 1
			&& sent.Address.NodeAddress[0] == 0x42);
		Check("options: command 0x33 and the handle", Word(p, 0) == 0x33
			&& std::strcmp(reinterpret_cast<char const *>(&p[4]), "Guest_1") == 0);
		Check("options: the first node's start, country and colour", Word(p, 0x2F) == 6 && Word(p, 0x33) == 4
			&& Word(p, 0x37) == 5);
	}

	// The first node's choices, whoever is in row 0.
	Me.StartPoint = 2;
	Me.Country = 9;
	Me.Color = 1;
	channel.Packets.clear();
	CoopCampaignDialog::Send_Player_Options();
	Check("options: the first node read again", channel.Packets.size() == 1
		&& Word(channel.Packets[0].Bytes, 0x2F) == 2 && Word(channel.Packets[0].Bytes, 0x33) == 9
		&& Word(channel.Packets[0].Bytes, 0x37) == 1);

	// No node in row 0: nothing.
	session.PlayerRowNodes[0] = nullptr;
	channel.Packets.clear();
	CoopCampaignDialog::Send_Player_Options();
	Check("options: no row 0, nothing sent", channel.Packets.empty());

	// Row 0 is this computer's own node: Send_Named_Message sends nothing.
	session.PlayerRowNodes[0] = &Me;
	channel.Packets.clear();
	CoopCampaignDialog::Send_Player_Options();
	Check("options: to oneself, nothing sent", channel.Packets.empty());

	for (NodeNameType *& row : session.PlayerRowNodes) {
		row = nullptr;
	}
	NodeNameType::Array.Clear();
}

// The dialog's controls: a fake handle per id, null for 0x999.
char Dialog;
char Controls[2];
struct Told
{
	void * Window;
	unsigned Message;
	std::uintptr_t WParam;
	std::u16string Text;
};
std::vector<Told> Messages;
std::vector<std::pair<void *, int>> Asked;

void TestItemNumber()
{
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		Asked.emplace_back(dialog, id);
		if (id == 0x999) {
			return nullptr;
		}
		return id == 0x70A ? &Controls[0] : &Controls[1];
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam) -> std::intptr_t {
		Messages.push_back(Told{window, message, wParam, std::u16string(reinterpret_cast<char16_t const *>(lParam))});
		return 0;
	};
	struct Case
	{
		int Id;
		int Value;
		void * Control;
		char16_t const * Text;
	};
	Case const cases[] = {
		{0x70A, 1234, &Controls[0], u"1234"},
		{0x70B, 0, &Controls[1], u"0"},
		{0x70B, -56, &Controls[1], u"-56"},
		{0x70A, INT_MAX, &Controls[0], u"2147483647"},
		{0x70A, INT_MIN, &Controls[0], u"-2147483648"},
		{0x999, 7, nullptr, u"7"}, // no control: sent to null all the same
	};
	for (Case const & c : cases) {
		Messages.clear();
		Asked.clear();
		CoopCampaignDialog::Set_Item_Number(&Dialog, c.Id, c.Value);
		char what[96];
		std::snprintf(what, sizeof what, "item number: %d into control 0x%X", c.Value, c.Id);
		Check(what, Asked.size() == 1 && Asked[0].first == &Dialog && Asked[0].second == c.Id && Messages.size() == 1
			&& Messages[0].Window == c.Control && Messages[0].Message == 0x4B2 && Messages[0].WParam == 0
			&& Messages[0].Text == c.Text);
	}
	Platform::DialogItemHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
}

void TestServiceNetwork()
{
	SessionClass & session = SessionClass::Instance;
	IPXManagerClass & ipx = IPXManagerClass::Instance;
	int idles = 0;
	CallBackProbe::Probe probe{[&idles]() { ++idles; }};
	WOL::PumpHeld = true; // Game::CallBack does not pump the online objects
	int const savedMode = session.GameMode;
	int const savedStatus = ipx.IPXStatus;
	ipx.IPXStatus = 0; // nothing read by the lobby's packet loop

	struct Case
	{
		int Mode;
		int Idles;
		int Pumps;
	};
	Case const cases[] = {
		{0, 1, 0}, // Game::CallBack
		{5, 1, 0},
		{3, 2, 0}, // NetShare::Lobby_Packets_Service
		{4, 1, 1}, // WOL::Pump
	};
	for (Case const & c : cases) {
		session.GameMode = c.Mode;
		idles = 0;
		int const pumps = MessagePumpCount;
		bool const answer = CoopCampaignDialog::Service_Network();
		char what[96];
		std::snprintf(what, sizeof what, "service: mode %d, %d idle, %d pump, false", c.Mode, c.Idles, c.Pumps);
		Check(what, !answer && idles == c.Idles && MessagePumpCount - pumps == c.Pumps);
	}
	session.GameMode = savedMode;
	ipx.IPXStatus = savedStatus;
}

} // namespace

int main()
{
	IPXManagerClass & ipx = IPXManagerClass::Instance;
	static Channel channel;
	ipx.IPXStatus = 1;
	ipx.Listening = 1;
	ipx.GlobalChannel = &channel;

	// VERIFIES 0x46D810
	TestPlayerOptions(channel);
	// VERIFIES 0x46DA20
	// VERIFIES 0x470C40
	TestItemNumber();

	ipx.GlobalChannel = nullptr;
	ipx.IPXStatus = 0;
	ipx.Listening = 0;

	// VERIFIES 0x46FBD0
	TestServiceNetwork();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
