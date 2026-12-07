// The lobby dialogs' helpers and the public game options' send (wave 19a,
// network pass): NetShare::Lobby_Dialog (the first of 0xC2, 0xC9, 0xBC,
// 0xBD on the dialog stack, the topmost of a value), Show_Mode_Name (a
// mode, none), Show_Map_Description, Run_Mode_Slot_37 (dialog 0x6B on top
// with a selection, none, an entry without a mode; another dialog with
// and without the session's mode) and Send_Public_Game_Options (online:
// the chat object's slot 15, the options cut at 1,023 characters; on a
// LAN: the packet of command 0x17 to every node but the first, with the
// acknowledgement asked for, one Game::CallBack after each send; options
// of 399, 400 and 450 characters; a lobby of one). The dialog calls go to
// recorders; the IPX manager is up (protocol 2) with a stand-in global
// channel that records what it is asked to send; Game::CallBack is
// counted at its in-game movie question (tests/w19l_callbackprobe.h; its
// audio service 0x406F70 is real since wave 19b and does nothing without
// a sound device), and the game mode is 0 so CallBack does nothing else. Expected values by hand from the
// disassembly; the CRC at +0x1C3 is Game::Name_CRC's (its own test
// verifies it).
// VERIFIES 0x5E26C0
// VERIFIES 0x5E2EF0
// VERIFIES 0x5E2F60
// VERIFIES 0x5E2FA0
// VERIFIES 0x5E3720
#include "runtime/fixes.h"
#include "w19n_fakechat.h"
#include "w19l_callbackprobe.h"

#include "game/globals.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "runtime/pending.h"
#include "session/framecrc.h"
#include "session/netsharelobby.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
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

void Copy(WideChar * out, char16_t const * text)
{
	for (int i = 0;; ++i) {
		out[i] = text[i];
		if (text[i] == 0) {
			break;
		}
	}
}

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

std::vector<std::string> Log;

// The dialog functions' recorders: a control is its id plus 0x10000; the
// list box (0x6EB) answers LB_GETCURSEL with Selected and LB_GETITEMDATA
// with the entry of Entries.
std::intptr_t Selected = -1;
std::vector<MPGameModeClass *> Entries;

void * Item(void *, int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

std::intptr_t Message(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	unsigned const id = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(window) - 0x10000);
	char text[64];
	if (message == 0x4B2) {
		std::snprintf(text, sizeof text, "text 0x%X ", id);
		Log.push_back(text + Narrow(reinterpret_cast<WideChar const *>(lParam)));
		return 0;
	}
	std::snprintf(text, sizeof text, "0x%X to 0x%X %d", message, id, static_cast<int>(wParam));
	Log.emplace_back(text);
	if (id == 0x6EB && message == 0x188) {
		return Selected;
	}
	if (id == 0x6EB && message == 0x199) {
		return wParam < Entries.size() ? reinterpret_cast<std::intptr_t>(Entries[wParam]) : 0;
	}
	return 0;
}

struct Mode : MPGameModeClass
{
	explicit Mode(char const * name) : Name(name) {}
	void vt_entry_94() override { Log.push_back(std::string("slot 37 ") + Name); }
	char const * Name;
};

void Stack(std::vector<std::pair<std::uintptr_t, int>> const & entries)
{
	UI::DialogCount = static_cast<int>(entries.size());
	for (std::size_t i = 0; i < entries.size(); ++i) {
		UI::DialogStack[i].Window = reinterpret_cast<void *>(entries[i].first);
		UI::DialogStack[i].Value = entries[i].second;
	}
}

std::uintptr_t Found()
{
	return reinterpret_cast<std::uintptr_t>(NetShare::Lobby_Dialog());
}

void TestLobbyDialog()
{
	Stack({{1, 0xBD}, {2, 0xBC}, {3, 0xC9}, {4, 0x6B}});
	Check("lobby: 0xC9 before 0xBC and 0xBD", Found() == 3);
	Stack({{1, 0xBD}, {2, 0xBC}, {5, 0xC2}, {3, 0xC9}});
	Check("lobby: 0xC2 first", Found() == 5);
	Stack({{1, 0xBD}, {2, 0xBC}, {6, 0xBC}});
	Check("lobby: the topmost 0xBC", Found() == 6);
	Stack({{1, 0xBD}, {4, 0x6B}});
	Check("lobby: 0xBD last", Found() == 1);
	Stack({{4, 0x6B}});
	Check("lobby: none", Found() == 0);
	Stack({});
}

void TestShowText()
{
	Mode mode("battle");
	mode.UIName = u"Battle";
	Log.clear();
	NetShare::Show_Mode_Name(nullptr, &mode);
	NetShare::Show_Mode_Name(nullptr, nullptr);
	Mode unnamed("none"); // UIName null: PeekBuffer's u""
	NetShare::Show_Mode_Name(nullptr, &unnamed);
	Check("mode name: the mode's, none for no mode, u\"\" for a null name",
		Log == std::vector<std::string>{"text 0x6EC Battle", "text 0x6EC "});

	char16_t const * const lakes = u"Twin Lakes";
	for (int i = 0;; ++i) {
		SessionClass::Instance.Config.MapDescription[i] = lakes[i];
		if (lakes[i] == 0) {
			break;
		}
	}
	Log.clear();
	NetShare::Show_Map_Description(nullptr);
	Check("map description", Log == std::vector<std::string>{"text 0x5A8 Twin Lakes"});
	SessionClass::Instance.Config.MapDescription[0] = 0;
}

void TestSlot37()
{
	Mode first("first");
	Mode second("second");
	Mode session("session");
	Entries = {&first, nullptr, &second};

	UI::TopDialogValue = 0x6B;
	SessionClass::Instance.MPGameMode = &session;
	Selected = 2;
	Log.clear();
	NetShare::Run_Mode_Slot_37();
	Check("slot 37: the selected entry's mode",
		Log == std::vector<std::string>{"0x188 to 0x6EB 0", "0x199 to 0x6EB 2", "slot 37 second"});

	Selected = -1;
	Log.clear();
	NetShare::Run_Mode_Slot_37();
	Check("slot 37: no selection", Log == std::vector<std::string>{"0x188 to 0x6EB 0"});

	Selected = 1;
	Log.clear();
	NetShare::Run_Mode_Slot_37();
	Check("slot 37: an entry without a mode",
		Log == std::vector<std::string>{"0x188 to 0x6EB 0", "0x199 to 0x6EB 1"});

	UI::TopDialogValue = 0xBC;
	Log.clear();
	NetShare::Run_Mode_Slot_37();
	Check("slot 37: another dialog, the session's mode", Log == std::vector<std::string>{"slot 37 session"});

	SessionClass::Instance.MPGameMode = nullptr;
	Log.clear();
	NetShare::Run_Mode_Slot_37();
	Check("slot 37: another dialog, no mode", Log.empty());
	UI::TopDialogValue = 0;
	Entries.clear();
}

// What the channel was asked to send.
struct Sent
{
	std::vector<unsigned char> Bytes;
	int Host;
	int Ack;
	unsigned short Port;
	int Id;
	int CallBacksBefore;
};

int CallBacks = 0;

struct Channel : IPXGlobalConnClass
{
	Channel() : IPXGlobalConnClass(4, 4, 0x200, 0xAA04, 0x2222) {}

	int Send_Packet(void const * buf, int buflen, IPXAddressClass const * address, int ack_req, unsigned short port,
		int id) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buf);
		Sends.push_back(Sent{std::vector<unsigned char>(bytes, bytes + buflen),
			address != nullptr ? address->NodeAddress[3] : -1, ack_req, port, id, CallBacks});
		return 1;
	}
	std::vector<Sent> Sends;
};

Channel * channel = nullptr;

struct Chat : W19nFakeChat
{
	long OPENYR_SYSTEM_CALL RequestPublicGameOptions(char * options) override
	{
		Options.push_back(options);
		return 0;
	}
	std::vector<std::string> Options;
};

NodeNameType Nodes[3] = {};

// "me" (this computer), "ann" and "bob" at 10.0.0.1, .2 and .3; the
// handle "me", the colour 3, the game named "host"; nothing sent.
void Fresh_Lobby(int count)
{
	char16_t const * const names[3] = {u"me", u"ann", u"bob"};
	NodeNameType::Array.Clear();
	for (int i = 0; i < count; ++i) {
		std::memset(&Nodes[i], 0, sizeof Nodes[i]);
		Copy(Nodes[i].Name, names[i]);
		IPXAddressClass address;
		std::memset(&address, 0, sizeof address);
		address.NetworkNumber[0] = 0x34; // the port 0x1234
		address.NetworkNumber[1] = 0x12;
		address.NodeAddress[0] = 10;
		address.NodeAddress[3] = static_cast<unsigned char>(i + 1);
		std::memcpy(Nodes[i].Address, &address, sizeof address);
		NodeNameType::Array.AddItem(&Nodes[i]);
	}
	std::strcpy(SessionClass::Instance.Handle, "me");
	SessionClass::Instance.PlayerColor = 3;
	SessionClass::Instance.GameMode = 0;
	Copy(Game::NetworkText, u"host");
	channel->Sends.clear();
	CallBacks = 0;
}

int Int_At(std::vector<unsigned char> const & bytes, int offset)
{
	int value = 0;
	std::memcpy(&value, bytes.data() + offset, sizeof value);
	return value;
}

// The packet of command 0x17 with `options` (its first 400 bytes) and the
// fields after it; every other byte zero.
std::vector<unsigned char> Expected(std::string const & options)
{
	std::vector<unsigned char> bytes(0x1C7, 0);
	int const command = 0x17;
	std::memcpy(bytes.data(), &command, 4);
	std::memcpy(bytes.data() + 4, "me", 3);
	std::size_t const length = options.size() + 1 < 400 ? options.size() + 1 : 400;
	std::memcpy(bytes.data() + 0x2F, options.c_str(), length);
	int const color = 3;
	std::memcpy(bytes.data() + 0x1BF, &color, 4);
	unsigned const crc = Game::Name_CRC(u"host");
	std::memcpy(bytes.data() + 0x1C3, &crc, 4);
	return bytes;
}

void TestOptionsLan()
{
	Fresh_Lobby(3);
	NetShare::Send_Public_Game_Options("GS=1,MAP=lakes");
	Check("lan: two sends", channel->Sends.size() == 2);
	Check("lan: to ann, then bob, a callback after each",
		channel->Sends.size() == 2 && channel->Sends[0].Host == 2 && channel->Sends[1].Host == 3
			&& channel->Sends[0].CallBacksBefore == 0 && channel->Sends[1].CallBacksBefore == 1 && CallBacks == 2);
	Check("lan: acknowledged, port 0, id 0",
		channel->Sends.size() == 2 && channel->Sends[0].Ack == 1 && channel->Sends[1].Ack == 1
			&& channel->Sends[0].Port == 0 && channel->Sends[0].Id == 0);
	Check("lan: the packet", channel->Sends.size() == 2 && channel->Sends[0].Bytes == Expected("GS=1,MAP=lakes")
		&& channel->Sends[1].Bytes == channel->Sends[0].Bytes);
	Check("lan: the colour and the CRC", channel->Sends.size() == 2 && Int_At(channel->Sends[0].Bytes, 0x1BF) == 3
		&& static_cast<unsigned>(Int_At(channel->Sends[0].Bytes, 0x1C3)) == Game::Name_CRC(u"host"));

	std::string const fits(399, 'a');
	Fresh_Lobby(2);
	NetShare::Send_Public_Game_Options(fits.c_str());
	Check("lan: 399 characters and their terminator", channel->Sends.size() == 1
		&& channel->Sends[0].Bytes == Expected(fits) && channel->Sends[0].Bytes[0x1BE] == 0);

	std::string const full(400, 'b');
	Fresh_Lobby(2);
	NetShare::Send_Public_Game_Options(full.c_str());
	Check("lan: 400 characters, no terminator", channel->Sends.size() == 1
		&& channel->Sends[0].Bytes == Expected(full) && channel->Sends[0].Bytes[0x1BE] == 'b');

	std::string const longer(450, 'c');
	Fresh_Lobby(2);
	NetShare::Send_Public_Game_Options(longer.c_str());
	Check("lan: 450 characters, the first 400 sent, the fields after them intact",
		channel->Sends.size() == 1 && channel->Sends[0].Bytes == Expected(longer)
			&& Int_At(channel->Sends[0].Bytes, 0x1BF) == 3);

	Fresh_Lobby(1);
	NetShare::Send_Public_Game_Options("alone");
	Check("lan: a lobby of one sends nothing", channel->Sends.empty() && CallBacks == 0);
}

void TestOptionsOnline()
{
	Chat chat;
	WOL::Chat = &chat;
	Fresh_Lobby(3);
	NetShare::Send_Public_Game_Options("GS=1");
	if constexpr (Fixes::Enabled) {
		// The executable hands longer options on without a terminator
		// (FIX PublicOptionsUnterminated).
		std::string const longer(1100, 'x');
		NetShare::Send_Public_Game_Options(longer.c_str());
		Check("online: through the chat object, cut at 1,023 characters",
			chat.Options == std::vector<std::string>{"GS=1", std::string(1023, 'x')});
	} else {
		Check("online: through the chat object", chat.Options == std::vector<std::string>{"GS=1"});
	}
	Check("online: nothing sent on the channel, no callback", channel->Sends.empty() && CallBacks == 0);
	WOL::Chat = nullptr;
}

} // namespace

int main()
{
	IPXAddressClass::SetProtocol(2);
	Platform::DialogItemHandler = Item;
	Platform::SendMessageHandler = Message;
	channel = new Channel;
	channel->Init();
	IPXManagerClass & manager = IPXManagerClass::Instance;
	manager.GlobalChannel = channel;
	manager.IPXStatus = 1;
	manager.Listening = 1;
	CallBackProbe::Probe audio{[]() { ++CallBacks; }};

	TestLobbyDialog();
	TestShowText();
	TestSlot37();
	TestOptionsLan();
	TestOptionsOnline();

	manager.GlobalChannel = nullptr;
	manager.IPXStatus = 0;
	manager.Listening = 0;
	delete channel;
	Platform::DialogItemHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	NodeNameType::Array.Clear();
	Game::NetworkText[0] = 0;
	SessionClass::Instance.Handle[0] = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
