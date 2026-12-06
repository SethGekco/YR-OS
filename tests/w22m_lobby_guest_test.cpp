// Wave 22b (middle range, lobby pass): the LAN lobby's guest side. The
// name row enabled (NetShare::Enable_Name_Row, 0x5EA180), a chat line sent
// (Send_Chat_Line, 0x5DE360), the private options sent
// (Send_Private_Game_Options, 0x5E3850), the guest's dialog procedure
// (Guest_Lobby_Proc, 0x5E1CA0, in the ledger since wave 25b), and the
// cases of the packet loop (Process_Lobby_Packets, 0x5E00B0) and of the
// options' decode
// (Decode_Game_Options, 0x5E3D10) the lobby pass's tests left, the chat
// box's text fitted (Fit_Chat_Text, 0x5EDD00): the
// options line (0x17, with its 'A' and 'L' lines), the preview ready on
// the host (0x19: the download, NetShare::Download_Preview 0x5E7920, over
// the LAN's global channel to the route address), the preview asked for
// (0x1B) and the acceptance asked for (0x28); the join request's timer
// (NetShare::JoinTimer, its initializer 0x5DAEE0) and leaving a LAN game
// (Leave_Game, 0x5DF8C0), and the Internet game's graceful disconnect
// (Disconnect_Gracefully, 0x55CF10).
//
// The global channel is a recorder (as in w22k_packets): its incoming
// packets a queue of 0x1C7-byte packets from a host, its sends kept with
// the host they went to (sends never queue). The idle work is the
// callback probe's stand-in. The dialog is a stand-in window: GetDlgItem
// answers 0x10000 + the id for every control but the chat output (0x53F,
// so no chat line is measured); EnableWindow, InvalidateRect and the
// messages are kept as events. The chat box (0x540) answers its length
// (WM_GETTEXTLENGTH, kept as "len 540") and message 0x4B3 with ChatText. The string table is not loaded. The preview's file is
// written by the download in this test's own directory
// (w22m_lobby_guest.d). Expected values by hand from the pseudocode and
// the disassembly (no Python model).
// VERIFIES 0x5EA180
// VERIFIES 0x5E1CA0
// VERIFIES 0x5DE360
// VERIFIES 0x5E3850
// VERIFIES 0x5E7920
// VERIFIES 0x5E00B0
// VERIFIES 0x5E3D10
// VERIFIES 0x5DAEE0
// VERIFIES 0x5DF8C0
// VERIFIES 0x55CF10
// VERIFIES 0x5EDD00
#include "w19l_callbackprobe.h"
#include "w19n_fakechat.h"
#include "w13s_ddraw.h"

#include "game/game.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "ipx/modemlobby.h"
#include "lobby/lobby.h"
#include "lobby/lobbydecode.h"
#include "lobby/lobbypackets.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/bufferpipe.h"
#include "runtime/lzopipe.h"
#include "runtime/pending.h"
#include "runtime/timer.h"
#include "runtime/wstring.h"
#include "scenario/previewclass.h"
#include "session/framecrc.h"
#include "session/netsharequery.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL: %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

using V = std::vector<std::string>;

void CheckList(char const * what, V const & got, V const & expected)
{
	if (got == expected) {
		return;
	}
	std::printf("FAIL: %s\n  got:", what);
	for (std::string const & line : got) {
		std::printf(" [%s]", line.c_str());
	}
	std::printf("\n  expected:");
	for (std::string const & line : expected) {
		std::printf(" [%s]", line.c_str());
	}
	std::printf("\n");
	++failures;
}

// --- the global channel ------------------------------------------------------

IPXAddressClass Host_Address(int host)
{
	IPXAddressClass address;
	std::memset(&address, 0, sizeof address);
	address.NodeAddress[0] = 10;
	address.NodeAddress[3] = static_cast<unsigned char>(host);
	return address;
}

struct Incoming
{
	std::vector<unsigned char> Bytes;
	int Host;
	unsigned short Product;
};

struct Sent
{
	std::vector<unsigned char> Bytes;
	int Host; // -1 without an address
};

struct Channel : IPXGlobalConnClass
{
	Channel() : IPXGlobalConnClass(4, 4, 0x200, 0xAA04, 0x2222) {}

	int Send_Packet(void const * buf, int buflen, IPXAddressClass const * address, int, unsigned short, int) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buf);
		Sends.push_back(Sent{std::vector<unsigned char>(bytes, bytes + buflen),
			address != nullptr ? address->NodeAddress[3] : -1});
		return 1;
	}

	int Get_Packet(void * buf, int * buflen, IPXAddressClass * address, unsigned short * productid) override
	{
		if (Queue.empty()) {
			return 0;
		}
		Incoming const next = Queue.front();
		Queue.pop_front();
		std::memcpy(buf, next.Bytes.data(), next.Bytes.size());
		*buflen = static_cast<int>(next.Bytes.size());
		*address = Host_Address(next.Host);
		*productid = next.Product;
		return 1;
	}

	std::deque<Incoming> Queue;
	std::vector<Sent> Sends;
};

Channel * channel = nullptr;

// The commands sent and their hosts, in order ("command@host").
V Sent_List()
{
	V list;
	for (Sent const & sent : channel->Sends) {
		int command = 0;
		std::memcpy(&command, sent.Bytes.data(), 4);
		char line[32];
		std::snprintf(line, sizeof line, "%x@%d", command, sent.Host);
		list.push_back(line);
	}
	return list;
}

// A packet: 0x1C7 bytes, zero but for the command, the name at +0x04 and
// what the case puts in.
struct Out
{
	std::vector<unsigned char> Bytes = std::vector<unsigned char>(0x1C7, 0);

	Out(int command, char const * name)
	{
		Int(0, command);
		std::memcpy(Bytes.data() + 4, name, std::strlen(name));
	}

	Out & Int(int offset, int value)
	{
		std::memcpy(Bytes.data() + offset, &value, 4);
		return *this;
	}

	Out & Short(int offset, int value)
	{
		unsigned short const word = static_cast<unsigned short>(value);
		std::memcpy(Bytes.data() + offset, &word, 2);
		return *this;
	}

	Out & Text(int offset, char const * text)
	{
		std::memcpy(Bytes.data() + offset, text, std::strlen(text));
		return *this;
	}

	Out & Wide(int offset, char16_t const * text)
	{
		for (int i = 0; text[i] != 0; ++i) {
			std::memcpy(Bytes.data() + offset + 2 * i, &text[i], 2);
		}
		return *this;
	}

	Out & Raw(int offset, std::vector<unsigned char> const & bytes)
	{
		std::memcpy(Bytes.data() + offset, bytes.data(), bytes.size());
		return *this;
	}
};

void Receive(Out const & packet, int host, unsigned short product = 0xAA04)
{
	channel->Queue.push_back(Incoming{packet.Bytes, host, product});
}

// --- nodes ---------------------------------------------------------------------

NodeNameType * Node(char16_t const * name, int host)
{
	NodeNameType * const node = new NodeNameType();
	std::memset(static_cast<void *>(node), 0, sizeof *node);
	for (int i = 0; name[i] != 0; ++i) {
		node->Name[i] = name[i];
	}
	IPXAddressClass const address = Host_Address(host);
	std::memcpy(node->Address, &address, sizeof address);
	return node;
}

void Free(DynamicVectorClass<NodeNameType *> & list)
{
	for (int i = 0; i < list.Count; ++i) {
		delete list.Items[i];
	}
	list.Clear();
}

void Wide_Name(WideChar * to, char16_t const * name)
{
	int i = 0;
	for (; name[i] != 0; ++i) {
		to[i] = name[i];
	}
	to[i] = 0;
}

// --- the game mode and the rows' placeholders ------------------------------------

struct Mode : MPGameModeClass
{
	bool vt_entry_1C(unsigned side) override { return side < 5; }
	int vt_entry_28() override { return 9; }
	int vt_entry_2C() override { return 1; }
	int vt_entry_98() override { return 6; }
};

Mode TheMode;

NodeNameType openSlot{};
NodeNameType closedSlot{};
NodeNameType easySlot{};
NodeNameType normalSlot{};
NodeNameType hardSlot{};
NodeNameType waitingSlot{};
NodeNameType observerSlot{};

// --- the stand-in dialog -----------------------------------------------------------

char dialogWindow = 0;
void * const Dialog = &dialogWindow;
V Events; // "enable <id> <flag>", "redraw <id> <erase>", "msg <id> <message> <wParam> <lParam>"
std::vector<std::pair<int, int>> Enables; // (id, enable)
std::u16string ChatText;

void * Window_Of(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

std::string Name_Of(void * window)
{
	if (window == Dialog) {
		return "dialog";
	}
	if (window == nullptr) {
		return "none";
	}
	char line[16];
	std::snprintf(line, sizeof line, "%x", static_cast<int>(reinterpret_cast<std::uintptr_t>(window)) - 0x10000);
	return line;
}

bool Has(std::string const & event)
{
	for (std::string const & line : Events) {
		if (line == event) {
			return true;
		}
	}
	return false;
}

// The dialog pushed with `value` alone on the dialog stack (0: none).
void Push(int value)
{
	UI::DialogCount = value != 0 ? 1 : 0;
	UI::DialogStack[0] = UI::DialogStackEntry{value != 0 ? Dialog : nullptr, value};
	UI::TopDialog = value != 0 ? Dialog : nullptr;
	UI::TopDialogValue = value;
}

// The name combos' enables (0x411..0x418), in order.
std::vector<std::pair<int, int>> Name_Enables()
{
	std::vector<std::pair<int, int>> found;
	for (std::pair<int, int> const & enable : Enables) {
		if (enable.first >= 0x411 && enable.first <= 0x418) {
			found.push_back(enable);
		}
	}
	return found;
}

void Install()
{
	Platform::DialogItemHandler = [](void *, int id) -> void * { return id == 0x53F ? nullptr : Window_Of(id); };
	Platform::EnableWindowHandler = [](void * window, int enable) {
		int const id = window == Dialog ? -1 : static_cast<int>(reinterpret_cast<std::uintptr_t>(window)) - 0x10000;
		Enables.emplace_back(id, enable);
		Events.push_back("enable " + Name_Of(window) + " " + std::to_string(enable));
		return 0;
	};
	Platform::InvalidateRectHandler = [](void * window, void const *, int erase) {
		Events.push_back("redraw " + Name_Of(window) + " " + std::to_string(erase));
		return 1;
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		if (message == 0x0E && window == Window_Of(0x540)) { // WM_GETTEXTLENGTH of the chat box
			Events.push_back("len 540");
			return static_cast<std::intptr_t>(ChatText.size());
		}
		if (message == 0x4B3) { // the chat box's text
			WideChar * const out = reinterpret_cast<WideChar *>(lParam);
			std::size_t i = 0;
			for (; i < ChatText.size() && i < wParam; ++i) {
				out[i] = ChatText[i];
			}
			out[i] = 0;
			Events.push_back("msg " + Name_Of(window) + " 4b3 " + std::to_string(wParam));
			return static_cast<std::intptr_t>(i);
		}
		if (message == 0x4B2 || message == 0x4DC || message == 0x4F1) {
			char line[64];
			std::snprintf(line, sizeof line, "msg %s %x %lu", Name_Of(window).c_str(), message,
				static_cast<unsigned long>(wParam));
			std::string event = line;
			if (message == 0x4B2) {
				WideChar const * const text = reinterpret_cast<WideChar const *>(lParam);
				std::string narrow;
				for (int i = 0; text != nullptr && text[i] != 0; ++i) {
					narrow.push_back(static_cast<char>(text[i]));
				}
				event += " '" + narrow + "'";
			} else {
				event += " " + std::to_string(lParam);
			}
			Events.push_back(event);
		}
		return 0;
	};
}

// --- the standard state ------------------------------------------------------------

void Reset()
{
	SessionClass & session = SessionClass::Instance;
	Free(NodeNameType::Array);
	Free(session.unknown_vector_280C);
	Free(session.unknown_vector_2824);
	NetShare::OpenSlot = &openSlot;
	NetShare::ClosedSlot = &closedSlot;
	NetShare::EasyAISlot = &easySlot;
	NetShare::NormalAISlot = &normalSlot;
	NetShare::HardAISlot = &hardSlot;
	NetShare::WaitingSlot = &waitingSlot;
	NodeNameType::OpenObserverSlot = &observerSlot;
	for (NodeNameType *& node : session.PlayerRowNodes) {
		node = &openSlot;
	}
	for (int i = 0; i < 8; ++i) {
		session.Config.AISlots.Colors[i] = 9;
		session.Config.AISlots.Starts[i] = 9;
	}
	session.Config.ScenarioIndex = -1;
	std::strcpy(session.Handle, "me");
	session.UniqueID = 77;
	session.PlayerColor = 3;
	session.GameMode = 0;
	session.MPGameMode = &TheMode;
	session.HasDestNet = 0;
	session.OwnRow = 0;
	session.unknown_2878 = false;
	session.RouterAddress = Host_Address(0);
	Game::NetworkText[0] = 0;
	Game::ObserverMode = 0;
	NetShare::LobbyState = 0;
	NetShare::LobbyResult = 0;
	NetShare::LobbyLaunched = false;
	NetShare::PlayerListMode = 0;
	NetShare::ObserverRow = -1;
	NetShare::OutsideGameLobby = true;
	WOL::Chat = nullptr;
	Push(0);
	Events.clear();
	Enables.clear();
	ChatText.clear();
	channel->Queue.clear();
	channel->Sends.clear();
	if (ModemLobby::Preview != nullptr) {
		delete ModemLobby::Preview;
		ModemLobby::Preview = nullptr;
	}
}

// me (this computer, host 1), ann (host 5) and bob (host 6).
void Three_Nodes()
{
	NodeNameType::Array.AddItem(Node(u"me", 1));
	NodeNameType::Array.AddItem(Node(u"ann", 5));
	NodeNameType::Array.AddItem(Node(u"bob", 6));
}

// --- the cases ------------------------------------------------------------------

void Test_Enable_Name_Row()
{
	Reset();
	NetShare::Enable_Name_Row(Dialog, 2);
	std::vector<std::pair<int, int>> expected;
	for (int i = 0; i < 8; ++i) {
		expected.emplace_back(0x411 + i, 0);
	}
	expected.emplace_back(0x413, 1);
	Check("name row: the eight disabled, then row 2's enabled", Name_Enables() == expected);
	// Each name combo then its row (EnableRow): the row's side combo
	// (column A) follows each name combo, disabled; row 2's enabled last.
	int const side = GDlgSupp::ControlAId(2);
	int lastSide = -1;
	int sides = 0;
	for (std::pair<int, int> const & enable : Enables) {
		if (enable.first == side) {
			lastSide = enable.second;
			++sides;
		}
	}
	Check("name row: row 2's side combo disabled, then enabled", sides == 2 && lastSide == 1);
	Check("name row: a name combo first", !Enables.empty() && Enables.front() == std::make_pair(0x411, 0));
}

void Test_Send_Chat_Line()
{
	Reset();
	Three_Nodes();
	Wide_Name(Game::NetworkText, u"me");
	NetShare::LobbyState = 2;
	ChatText = u"hello";
	NetShare::Send_Chat_Line(Dialog, 0x40FFFF, 0xF0F0);
	Check("chat: the text taken, the box emptied, the dialog redrawn",
		Has("msg 540 4b3 111") && Has("msg 540 4b2 0 ''") && Has("redraw dialog 1"));
	Out const expected = Out(0xC, "me").Wide(0x30, u"hello").Int(0x110, 0xF0F0).Int(0x114,
		static_cast<int>(Game::Name_CRC(Game::NetworkText)));
	CheckList("chat: to ann and bob", Sent_List(), V{"c@5", "c@6"});
	Check("chat: the packet", channel->Sends.size() == 2 && channel->Sends[0].Bytes == expected.Bytes
		&& channel->Sends[1].Bytes == expected.Bytes);

	// Outside the lobby dialog: the session's other list (its first
	// passed over).
	Reset();
	Three_Nodes();
	SessionClass::Instance.unknown_vector_280C.AddItem(Node(u"x", 7));
	SessionClass::Instance.unknown_vector_280C.AddItem(Node(u"y", 8));
	ChatText = u"abc";
	NetShare::Send_Chat_Line(Dialog, 1, 2);
	CheckList("chat outside the lobby: to y", Sent_List(), V{"c@8"});

	// Two characters: the box emptied and redrawn, nothing sent.
	Reset();
	Three_Nodes();
	NetShare::LobbyState = 2;
	ChatText = u"hi";
	NetShare::Send_Chat_Line(Dialog, 1, 2);
	Check("chat of two: emptied, redrawn, not sent",
		Has("msg 540 4b2 0 ''") && Has("redraw dialog 1") && channel->Sends.empty());
}

struct Chat : W19nFakeChat
{
	std::vector<std::pair<std::string, std::string>> Private; // (user, options)
	std::vector<std::string> Public;

	long OPENYR_SYSTEM_CALL RequestPrivateGameOptions(WOL::TUser * user, char * options) override
	{
		Private.emplace_back(user->name, options);
		return 0;
	}

	long OPENYR_SYSTEM_CALL RequestPublicGameOptions(char * options) override
	{
		Public.emplace_back(options);
		return 0;
	}
};

void Test_Send_Private()
{
	// The LAN: to every node (but the first) named so; the colour and the
	// CRC put into the session's receive packet, the packet's stay zero.
	Reset();
	Three_Nodes();
	NodeNameType::Array.AddItem(Node(u"ann", 9));
	NodeNameType::Array.Items[0]->Name[0] = u'a'; // the first is never asked ("ae")
	Wide_Name(Game::NetworkText, u"me");
	SessionClass & session = SessionClass::Instance;
	std::memset(&session.GlobalReceivePacket, 0, sizeof session.GlobalReceivePacket);
	NetShare::Send_Private_Game_Options("ann", "R1,2,3,4");
	CheckList("private: to both anns", Sent_List(), V{"18@5", "18@9"});
	Out const expected = Out(0x18, "me").Text(0x2F, "R1,2,3,4");
	Check("private: the packet", channel->Sends.size() == 2 && channel->Sends[0].Bytes == expected.Bytes);
	unsigned char const * const receive = reinterpret_cast<unsigned char const *>(&session.GlobalReceivePacket);
	int color = 0;
	unsigned crc = 0;
	std::memcpy(&color, receive + 0x1BF, 4);
	std::memcpy(&crc, receive + 0x1C3, 4);
	CheckIs("private: the colour in the receive packet", color, session.GetChosenColor());
	CheckIs("private: the CRC in the receive packet", crc, Game::Name_CRC(Game::NetworkText));
	channel->Sends.clear();
	NetShare::Send_Private_Game_Options("zed", "R1");
	Check("private: nobody so named", channel->Sends.empty());

	// Online: the chat object asked with the user so named; nothing sent.
	Reset();
	Three_Nodes();
	Chat chat;
	WOL::Chat = &chat;
	NetShare::Send_Private_Game_Options("ann", "R5");
	WOL::Chat = nullptr;
	Check("private online: the chat object", chat.Private.size() == 1 && chat.Private[0].first == "ann"
		&& chat.Private[0].second == "R5" && channel->Sends.empty());
}

void Test_Guest_Proc()
{
	Reset();
	CheckIs("proc: erase", NetShare::Guest_Lobby_Proc(Dialog, 0x14, 0, 0), 1);
	CheckIs("proc: another message", NetShare::Guest_Lobby_Proc(Dialog, 0x1234, 0, 0), 0);

	// Destroyed: the preview gone.
	ModemLobby::Preview = new PreviewClass();
	CheckIs("proc: destroy", NetShare::Guest_Lobby_Proc(Dialog, 0x2, 0, 0), 0);
	Check("proc: destroy, the preview gone", ModemLobby::Preview == nullptr);

	// Cancel: the lobby left unless the game is under way.
	NetShare::Guest_Lobby_Proc(Dialog, 0x111, 2, 0);
	CheckIs("proc: cancel", NetShare::LobbyResult, 2);
	NetShare::LobbyResult = 0;
	NetShare::LobbyLaunched = true;
	NetShare::Guest_Lobby_Proc(Dialog, 0x111, 2, 0);
	CheckIs("proc: cancel while launched", NetShare::LobbyResult, 0);
	NetShare::LobbyLaunched = false;

	// The chat box: fitted each time (Fit_Chat_Text, its length asked of
	// the box; a short line is not put back); an entered line (0x501) sent
	// with the guest's colours.
	{
		auto const fits = []() {
			int count = 0;
			for (std::string const & line : Events) {
				count += line == "len 540" ? 1 : 0;
			}
			return count;
		};
		Reset();
		Three_Nodes();
		NetShare::LobbyState = 2;
		ChatText = u"hello";
		NetShare::Guest_Lobby_Proc(Dialog, 0x111, 0x540 | (0x300u << 16), reinterpret_cast<std::intptr_t>(Window_Of(0x540)));
		Check("proc: chat box changed: fitted, nothing sent", fits() == 1 && channel->Sends.empty());
		bool putBack = false;
		for (std::string const & line : Events) {
			putBack = putBack || line.rfind("msg 540 4b2", 0) == 0;
		}
		Check("proc: a short line not put back", !putBack);
		NetShare::Guest_Lobby_Proc(Dialog, 0x111, 0x540 | (0x501u << 16), reinterpret_cast<std::intptr_t>(Window_Of(0x540)));
		CheckList("proc: chat line entered: sent", Sent_List(), V{"c@5", "c@6"});
		int color = 0;
		if (!channel->Sends.empty()) {
			std::memcpy(&color, channel->Sends[0].Bytes.data() + 0x110, 4);
		}
		Check("proc: chat line: fitted again, colour 0xF0F0", fits() == 2 && color == 0xF0F0);
	}

	// Accept: nothing without nodes; else this computer's mark, "A1" to the
	// others, the button disabled, redrawn and its light off.
	Reset();
	NetShare::Guest_Lobby_Proc(Dialog, 0x111, 0x59F, 0);
	Check("proc: accept without nodes: nothing", channel->Sends.empty() && Events.empty());
	Three_Nodes();
	NetShare::Guest_Lobby_Proc(Dialog, 0x111, 0x59F, 0);
	CheckIs("proc: accept: own mark", NodeNameType::Array.Items[0]->unknown_int_77, 1);
	CheckList("proc: accept: A1 to ann and bob", Sent_List(), V{"17@5", "17@6"});
	Out const accept = Out(0x17, "me").Text(0x2F, "A1").Int(0x1BF, 3).Int(0x1C3,
		static_cast<int>(Game::Name_CRC(Game::NetworkText)));
	Check("proc: accept: the packet", !channel->Sends.empty() && channel->Sends[0].Bytes == accept.Bytes);
	Check("proc: accept: the button", Has("enable 59f 0") && Has("redraw 59f 0") && Has("msg 59f 4dc 0 0"));

	// A row's combo: other notifications pass.
	Reset();
	Three_Nodes();
	NetShare::Guest_Lobby_Proc(Dialog, 0x111, 0x510 | (2u << 16), 0);
	Check("proc: a combo not changed: nothing sent", channel->Sends.empty());

	// A tooltip asked without a control: emptied, answered 1.
	OwnerDraw::TooltipTextRequest request{};
	request.Text = static_cast<WideChar const *>(u"old");
	request.Control = nullptr;
	request.Value = 0;
	CheckIs("proc: tooltip without a control", NetShare::Guest_Lobby_Proc(Dialog, 0x4E9, 0,
		reinterpret_cast<std::intptr_t>(&request)), 1);
}

// One fit of the chat box holding `text`: the answer, and the text put
// back into the box (message 0x4B2), if any.
struct Fitted
{
	std::u16string Answer;
	bool PutBack = false;
	std::u16string Sent;
};

std::u16string PutBackText;
decltype(Platform::SendMessageHandler) OuterSend = nullptr;

Fitted Fit(std::u16string const & text)
{
	Events.clear();
	ChatText = text;
	PutBackText.clear();
	auto const saved = Platform::SendMessageHandler;
	OuterSend = saved;
	bool putBack = false;
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		if (message == 0x4B2 && window == Window_Of(0x540)) {
			PutBackText = reinterpret_cast<WideChar const *>(lParam);
			Events.push_back("put back");
			return 0;
		}
		return OuterSend(window, message, wParam, lParam);
	};
	WideWstring const answer = NetShare::Fit_Chat_Text(Window_Of(0x540));
	Platform::SendMessageHandler = saved;
	for (std::string const & line : Events) {
		putBack = putBack || line == "put back";
	}
	Fitted fitted;
	fitted.Answer = answer.PeekBuffer();
	fitted.PutBack = putBack;
	fitted.Sent = PutBackText;
	return fitted;
}

void Test_Fit_Chat_Text()
{
	Reset();
	std::u16string const wide(1, u'\x4E2D');
	// A text that narrows, shorter than 120: kept, its trailing line
	// breaks removed (only the trailing ones).
	Fitted fitted = Fit(u"he\nllo\r\n\r");
	Check("fit: short: the answer", fitted.Answer == u"he\nllo");
	Check("fit: short: not put back", !fitted.PutBack);
	// 130 narrow characters: cut to 120, put back.
	fitted = Fit(std::u16string(130, u'a'));
	Check("fit: long: cut to 120", fitted.Answer == std::u16string(120, u'a'));
	Check("fit: long: put back cut", fitted.PutBack && fitted.Sent == std::u16string(120, u'a'));
	// Exactly 120: kept.
	fitted = Fit(std::u16string(120, u'a'));
	Check("fit: 120 kept", fitted.Answer == std::u16string(120, u'a') && !fitted.PutBack);
	// A wide character at 50: cut to 49 (its index less one).
	fitted = Fit(std::u16string(50, u'a') + wide + std::u16string(30, u'b'));
	Check("fit: wide at 50: cut to 49", fitted.Answer == std::u16string(49, u'a') && fitted.PutBack
		&& fitted.Sent == std::u16string(49, u'a'));
	// A wide character at 10: at least 40 kept.
	std::u16string const early = std::u16string(10, u'a') + wide + std::u16string(60, u'b');
	fitted = Fit(early);
	Check("fit: wide at 10: cut to 40", fitted.Answer == early.substr(0, 40) && fitted.PutBack);
	// Exactly 41 kept for a wide character at 42; 40 for one at 41.
	fitted = Fit(std::u16string(42, u'a') + wide + u"b");
	Check("fit: wide at 42: 41", fitted.Answer == std::u16string(41, u'a'));
	fitted = Fit(std::u16string(41, u'a') + wide + u"b");
	Check("fit: wide at 41: 40", fitted.Answer == std::u16string(40, u'a'));
	// A text that begins with a wide character: the unsigned 0 - 1, not cut.
	std::u16string const first = wide + std::u16string(60, u'b');
	fitted = Fit(first);
	Check("fit: wide first: not cut", fitted.Answer == first && !fitted.PutBack);
	// 0x100 does not narrow but passes the scan: the length less one.
	std::u16string const hundred = std::u16string(45, u'a') + u"\x0100" + std::u16string(10, u'b');
	fitted = Fit(hundred);
	Check("fit: 0x100: the last character cut", fitted.Answer == hundred.substr(0, 55) && fitted.PutBack);
	// 0xFF narrows: up to 120.
	std::u16string const ff = std::u16string(45, u'a') + u"\x00FF" + std::u16string(10, u'b');
	fitted = Fit(ff);
	Check("fit: 0xFF narrows: kept", fitted.Answer == ff && !fitted.PutBack);
	// An empty box: empty.
	fitted = Fit(u"");
	Check("fit: empty", fitted.Answer.empty() && !fitted.PutBack);
	ChatText.clear();
}

// The host's preview file as NetShare's host side writes it (the picture's
// size, then its LZO packing): a 2 by 1 picture of one colour.
std::vector<unsigned char> Preview_File()
{
	std::vector<unsigned char> picture(16, 0);
	int const sizes[3] = {2, 1, 1};
	std::memcpy(picture.data(), sizes, sizeof sizes);
	picture[12] = 0x00;
	picture[13] = 0x0F;
	std::vector<unsigned char> block(256, 0);
	BufferPipe sink(block.data(), static_cast<int>(block.size()));
	LZOPipe packer(0, 0x2000);
	packer.Put_To(&sink);
	int packed = packer.Put(picture.data(), static_cast<int>(picture.size()));
	packed += packer.Flush();
	std::vector<unsigned char> file(4 + static_cast<std::size_t>(packed), 0);
	int const pictureSize = static_cast<int>(picture.size());
	std::memcpy(file.data(), &pictureSize, 4);
	std::memcpy(file.data() + 4, block.data(), static_cast<std::size_t>(packed));
	return file;
}

// The preview's picture (the DSurface constructor, 0x4BA5A0) asks
// DirectDraw for a surface unchecked (a null DirectDraw object faults in
// the executable): this one makes a host-memory surface of the size asked.
struct MakingDirectDraw : Platform::IDirectDraw
{
	int CreateSurface(Platform::DDSurfaceDesc * desc, Platform::IDirectDrawSurface ** surface, void *) override
	{
		Made.push_back(std::make_unique<FakeDDSurface>(static_cast<int>(desc->Width), static_cast<int>(desc->Height)));
		*surface = Made.back().get();
		return Platform::DD_OK;
	}
	std::vector<std::unique_ptr<FakeDDSurface>> Made;
};

void Test_Preview_Ready()
{
	static MakingDirectDraw directDraw;
	Platform::IDirectDraw * const savedDirectDraw = Platform::DirectDraw;
	Platform::DirectDraw = &directDraw;
	// 0x19 outside the guest's lobby dialog: nothing asked.
	Reset();
	Three_Nodes();
	SessionClass::Instance.GameMode = 3;
	Push(0xBC);
	Receive(Out(0x19, "host"), 0);
	NetShare::Process_Lobby_Packets();
	Check("preview ready, not the guest's dialog: nothing sent", channel->Sends.empty() && ModemLobby::Preview == nullptr);

	// In it: the download over the LAN's channel. The ask (0x1A), the
	// scenario's request (0x10) and the announcement's acknowledgement
	// (0x15), each to the route address (host 0); the host's announcement
	// (0x11, the size at +0xAF, the name at +0xB3) and its one chunk (0x12,
	// index and length at +0x18 and +0x1A, the bytes at +0x1C) from it.
	// The session is in the lobby (InLobby, as the lobby sets it), so the
	// idle work (Game::CallBack's Service_Global_Channel at game mode 3)
	// leaves the global packets to the lobby's loop.
	Reset();
	Three_Nodes();
	SessionClass::Instance.GameMode = 3;
	SessionClass::Instance.InLobby = true;
	Push(0xBD);
	std::vector<unsigned char> const file = Preview_File();
	Receive(Out(0x19, "host"), 0);
	Receive(Out(0x11, "host").Int(0xAF, static_cast<int>(file.size())).Text(0xB3, "W22MPREV.BIN"), 0);
	Receive(Out(0x12, "host").Short(0x18, 0).Short(0x1A, static_cast<int>(file.size())).Raw(0x1C, file), 0);
	NetShare::Process_Lobby_Packets();
	CheckList("preview ready: the sends", Sent_List(), V{"1a@0", "10@0", "15@0"});
	Check("preview ready: the ask's bytes", !channel->Sends.empty() && channel->Sends[0].Bytes == Out(0x1A, "").Bytes);
	Check("preview ready: the picture", ModemLobby::Preview != nullptr && ModemLobby::Preview->ImageSurface != nullptr
		&& ModemLobby::Preview->ImageSurface->GetWidth() == 2 && ModemLobby::Preview->ImageSurface->GetHeight() == 1);
	Check("preview ready: the dialog redrawn", Has("redraw dialog 0"));
	IPXManagerClass & manager = IPXManagerClass::Instance;
	Check("preview ready: the timing put back", manager.RetryDelta == 0x1E && manager.Timeout == 600);
	Check("preview ready: everything read", channel->Queue.empty());
	SessionClass::Instance.InLobby = false;
	std::remove("W22MPREV.BIN");
	Platform::DirectDraw = savedDirectDraw;
}

void Test_Preview_Asked()
{
	// 0x1B in the host's dialog (0xBC): the other players' marks reset
	// (this computer's kept), the preview sent (none here: nothing).
	Reset();
	Three_Nodes();
	Wide_Name(Game::NetworkText, u"me");
	for (int i = 0; i < 3; ++i) {
		NodeNameType::Array.Items[i]->unknown_int_77 = 1;
	}
	Push(0xBC);
	Receive(Out(0x1B, "ann"), 5);
	NetShare::Process_Lobby_Packets();
	Check("preview asked: the others' marks reset", NodeNameType::Array.Items[0]->unknown_int_77 == 1
		&& NodeNameType::Array.Items[1]->unknown_int_77 == 0 && NodeNameType::Array.Items[2]->unknown_int_77 == 0);
	Check("preview asked: no preview, nothing sent", channel->Sends.empty());

	// In another dialog: passed over.
	Reset();
	Three_Nodes();
	NodeNameType::Array.Items[1]->unknown_int_77 = 1;
	Push(0xBD);
	Receive(Out(0x1B, "ann"), 5);
	NetShare::Process_Lobby_Packets();
	CheckIs("preview asked in the guest's dialog: kept", NodeNameType::Array.Items[1]->unknown_int_77, 1);
}

void Test_Accept_Asked()
{
	// 0x28: a guest asked; the accept button lit (this computer's mark is
	// not 1).
	Reset();
	Three_Nodes();
	Push(0xBD);
	Receive(Out(0x28, "host"), 0);
	NetShare::Process_Lobby_Packets();
	Check("accept asked: the session's flag", SessionClass::Instance.unknown_2878);
	Check("accept asked: the button lit", Has("msg 59f 4dc 0 1"));

	// The host (the handle is the network name): nothing.
	Reset();
	Three_Nodes();
	Wide_Name(Game::NetworkText, u"me");
	Push(0xBD);
	Receive(Out(0x28, "host"), 0);
	NetShare::Process_Lobby_Packets();
	Check("accept asked of the host: nothing", !SessionClass::Instance.unknown_2878 && !Has("msg 59f 4dc 0 1"));
}

void Test_Options_Line()
{
	// 0x17 from a player of this game: decoded ('A1': bob accepted).
	Reset();
	Three_Nodes();
	Receive(Out(0x17, "bob").Text(0x2F, "A1"), 6);
	NetShare::Process_Lobby_Packets();
	CheckIs("options: bob accepted", NodeNameType::Array.Items[2]->unknown_int_77, 1);
	// From someone else, or once the game is under way: passed over.
	Reset();
	Three_Nodes();
	Receive(Out(0x17, "zed").Text(0x2F, "A1"), 6);
	NetShare::LobbyLaunched = false;
	NetShare::Process_Lobby_Packets();
	Check("options from a stranger: nothing", NodeNameType::Array.Items[2]->unknown_int_77 == 0);
	NetShare::LobbyLaunched = true;
	Receive(Out(0x17, "bob").Text(0x2F, "A1"), 6);
	NetShare::Process_Lobby_Packets();
	Check("options while launched: nothing", NodeNameType::Array.Items[2]->unknown_int_77 == 0);
	NetShare::LobbyLaunched = false;

	// 'L' through the options line, without the rows' dialog (0xC9): the
	// rows taken (ann, then me), nothing else.
	Reset();
	Three_Nodes();
	SessionClass & session = SessionClass::Instance;
	Receive(Out(0x17, "ann").Text(0x2F, "Lann,me,"), 5);
	NetShare::Process_Lobby_Packets();
	Check("L: the rows", session.PlayerRowNodes[0] == NodeNameType::Array.Items[1]
		&& session.PlayerRowNodes[1] == NodeNameType::Array.Items[0]);
	Check("L without the dialog: the own row kept, nothing enabled", session.OwnRow == 0 && Name_Enables().empty());
}

void Test_Decode_Rows()
{
	// 'L' with the rows' dialog: this computer's row (1) found again; its
	// name combo told 0x4F1 0 (not an observer); every name combo
	// disabled, then the own one enabled.
	Reset();
	Three_Nodes();
	SessionClass & session = SessionClass::Instance;
	Push(0xC9);
	NetShare::Decode_Game_Options("Lann,me,", "ann");
	Check("L: the rows", session.PlayerRowNodes[0] == NodeNameType::Array.Items[1]
		&& session.PlayerRowNodes[1] == NodeNameType::Array.Items[0]);
	CheckIs("L: the own row", session.OwnRow, 1);
	Check("L: the own name combo told", Has("msg 412 4f1 0 0"));
	std::vector<std::pair<int, int>> expected;
	for (int i = 0; i < 8; ++i) {
		expected.emplace_back(0x411 + i, 0);
	}
	expected.emplace_back(0x412, 1);
	Check("L: the name combos", Name_Enables() == expected);

	// The own row unchanged: the rows only.
	Reset();
	Three_Nodes();
	session.OwnRow = 1;
	Push(0xC9);
	NetShare::Decode_Game_Options("Lann,me,", "ann");
	Check("L, the same row: nothing enabled", session.OwnRow == 1 && Name_Enables().empty() && !Has("msg 412 4f1 0 0"));
}

void Test_Leave_Game()
{
	// Joined (LobbyState 2): the sign-off to ann and bob, to the game's
	// address (host 9), then broadcast; the players gone, the name emptied.
	Reset();
	Three_Nodes();
	SessionClass & session = SessionClass::Instance;
	session.unknown_vector_2824.AddItem(Node(u"other", 8));
	session.unknown_vector_2824.AddItem(Node(u"game", 9));
	Wide_Name(Game::NetworkText, u"me");
	NetShare::LobbyState = 2;
	NetShare::Leave_Game(1);
	CheckList("leave: the sends", Sent_List(), V{"a@5", "a@6", "a@9", "a@-1"});
	Check("leave: the packet", channel->Sends.size() == 4 && channel->Sends[0].Bytes == Out(0xA, "me").Bytes
		&& channel->Sends[3].Bytes == Out(0xA, "me").Bytes);
	Check("leave: the players deleted, the name emptied", NodeNameType::Array.Count == 0 && Game::NetworkText[0] == 0);
	// Joining (1) a game at the broadcast address: not sent there.
	Reset();
	Three_Nodes();
	NodeNameType * const everyone = Node(u"game", 0);
	std::memset(everyone->Address, 0xFF, 10); // the network and node of everyone
	session.unknown_vector_2824.AddItem(everyone);
	NetShare::LobbyState = 1;
	NetShare::Leave_Game(0);
	CheckList("leave a broadcast game: the sends", Sent_List(), V{"a@5", "a@6", "a@-1"});
	// Not joining: the players and the broadcast only.
	Reset();
	Three_Nodes();
	session.unknown_vector_2824.AddItem(Node(u"game", 9));
	NetShare::Leave_Game(0);
	CheckList("leave outside a game: the sends", Sent_List(), V{"a@5", "a@6", "a@-1"});
}

struct NoUnreachable : Mode
{
	bool vt_entry_08() override { return true; }
};

void Test_Disconnect()
{
	// An Internet game over the route server with an interface (a stand-in
	// pointer, never used: there is no second global connection, so no
	// callback runs): the port-unreachable packet (0x2F, 0x2F bytes) to the
	// route server's record of ann (host 7).
	Reset();
	Three_Nodes();
	SessionClass & session = SessionClass::Instance;
	OwnerTalkClass & talk = OwnerTalkClass::Instance;
	OwnerTalkClass::ConnectionListStruct * const ann = new OwnerTalkClass::ConnectionListStruct;
	std::strcpy(ann->Name, "ann");
	ann->Address[0] = 10;
	ann->Address[3] = 7;
	ann->Port = 0x1F90;
	talk.Connections.AddItem(ann);
	char interfaceStandIn = 0;
	WinsockInterfaceClass * const savedInterface = WinsockInterfaceClass::Instance;
	WinsockInterfaceClass::Instance = reinterpret_cast<WinsockInterfaceClass *>(&interfaceStandIn);
	Game::Network::UseRouteServer = true;
	session.GameMode = 4;
	Disconnect_Gracefully();
	CheckList("disconnect: the port unreachable to ann", Sent_List(), V{"2f@7"});
	Check("disconnect: 0x2F bytes", channel->Sends.size() == 1 && channel->Sends[0].Bytes.size() == 0x2F);
	// The mode's slot 2 true: nothing sent.
	channel->Sends.clear();
	NoUnreachable quiet;
	session.MPGameMode = &quiet;
	Disconnect_Gracefully();
	Check("disconnect: slot 2 true, nothing", channel->Sends.empty());
	session.MPGameMode = &TheMode;
	// No route server, no interface or another game: nothing.
	Game::Network::UseRouteServer = false;
	Disconnect_Gracefully();
	Game::Network::UseRouteServer = true;
	WinsockInterfaceClass::Instance = nullptr;
	Disconnect_Gracefully();
	WinsockInterfaceClass::Instance = reinterpret_cast<WinsockInterfaceClass *>(&interfaceStandIn);
	session.GameMode = 3;
	Disconnect_Gracefully();
	Check("disconnect: not over the route server, nothing", channel->Sends.empty());
	WinsockInterfaceClass::Instance = savedInterface;
	Game::Network::UseRouteServer = false;
	session.GameMode = 0;
	talk.Connections.Clear();
	delete ann;
}

} // namespace

int main()
{
	// The join request's timer as its initializer left it (0x5DAEE0):
	// started on the system clock, no time left.
	Check("join timer initializer", NetShare::JoinTimer.StartTime != -1 && NetShare::JoinTimer.TimeLeft == 0);

	std::filesystem::path const home = std::filesystem::current_path();
	std::filesystem::path const own = home / "w22m_lobby_guest.d";
	std::filesystem::create_directories(own);
	std::filesystem::current_path(own);

	static RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	IPXAddressClass::SetProtocol(2);
	channel = new Channel;
	channel->Init();
	IPXManagerClass & manager = IPXManagerClass::Instance;
	manager.GlobalChannel = channel;
	manager.IPXStatus = 1;
	manager.Listening = 1;
	SessionClass::Instance.GameMode = 0;
	CallBackProbe::Probe idle{[]() {}};
	Install();

	Test_Enable_Name_Row();
	Test_Send_Chat_Line();
	Test_Send_Private();
	Test_Guest_Proc();
	Test_Fit_Chat_Text();
	Test_Preview_Ready();
	Test_Preview_Asked();
	Test_Accept_Asked();
	Test_Options_Line();
	Test_Decode_Rows();
	Test_Leave_Game();
	Test_Disconnect();

	Reset();
	Platform::DialogItemHandler = nullptr;
	Platform::EnableWindowHandler = nullptr;
	Platform::InvalidateRectHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	SessionClass::Instance.MPGameMode = nullptr;
	manager.GlobalChannel = nullptr;
	manager.IPXStatus = 0;
	manager.Listening = 0;
	delete channel;
	RulesClass::Instance = savedRules;
	std::filesystem::current_path(home);
	std::error_code ignored;
	std::filesystem::remove_all(own, ignored);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
