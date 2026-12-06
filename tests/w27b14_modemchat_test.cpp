// The modem lobby's chat and accept handlers out of line (wave 27, batch
// b14), with the stand-in controls and the recording connection of
// w21m_modemlobby_test.cpp (GetDlgItem answers 0x10000 + the id unless the
// id is missing; the chat box 0x540 answers 0x4B3 with ChatText; the chat
// list 0x53F is seen through the list-box stand-in). Expected values by
// hand from the disassembly:
// - 0x5B57D0 ModemGuest::Send_Line and 0x5B9250 ModemHost::Send_Line (the
//   host's clears its line first): the chat box (0x540; none: nothing)
//   read into the line (0x4B3, 0x100 units) and emptied (0x4B2, the empty
//   text 0x887734); nothing for an empty line (wcslen 0x7CA405) or one
//   starting with a carriage return; the line trimmed (0x727D60); the
//   0xFA-byte packet at esp+0x14 cleared, its command 0x68, the handle
//   (0xA8B380, strcpy) at +4, the colour's low byte (0xA8B394) at +0x18,
//   the line (esp+0x110, 0xFC bytes behind the packet) copied by wcscpy to
//   +0x19: a line of 114 units runs on into its own first unit (unit 113's
//   high byte and the terminator land on it), so the line shown is empty;
//   sent (0x5F1BF0, 0xFA bytes, ack 1) and the modem served (0x5F1C60);
//   then the chat list (0x53F; none: nothing shown) gets "[handle] line"
//   (0x81B460) in the colour's COLORREF (0x8316A8 for 0..7, else
//   0x7EEF44's) (0x5E2820). FIX ModemChatLineOverlap copies what the
//   packet holds and shows the line as typed.
// - 0x5B5E90 ModemGuest::Accept_Options: the OK button (1) disabled when
//   found (0x7E14A0 with 0); the cleared packet with command 0x74 sent
//   (0xFA bytes, ack 1); the modem not served.
// - 0x5B6DA0 ModemGuest::Send_Chat(text): nothing for null; else the chat
//   packet as above with `text` copied by wcscpy (0x7CA489) unbounded to
//   +0x19 (a text of 112 units or more leaves no terminator in the packet,
//   its last byte the low byte of unit 112, and runs on past the packet
//   into the stack), sent and served, shown as "[handle] text". FIX
//   ModemGuestChatBound copies 111 units and the terminator.
// VERIFIES 0x5B57D0
// VERIFIES 0x5B5E90
// VERIFIES 0x5B6DA0
// VERIFIES 0x5B9250
#include "w24m_g1_standins.h"

#include "ipx/connectionclass.h"
#include "ipx/modemlobby.h"
#include "ipx/nullmodemclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "serial/winmodemclass.h"
#include "session/sessionclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <set>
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

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; text != nullptr && *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

char dialogWindow = 0;
void * const Dialog = &dialogWindow;

void * WindowOf(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

int IdOf(void * window)
{
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(window)) - 0x10000;
}

std::set<int> Missing;
std::u16string ChatText;
std::vector<std::string> Log;
bool InListAdd = false;

void Install()
{
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		if (dialog != Dialog || Missing.count(id) != 0) {
			return nullptr;
		}
		return WindowOf(id);
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		int const id = IdOf(window);
		if (id == 0x53F) {
			if (message == 0x49D) {
				InListAdd = lParam == 1;
			} else if (InListAdd && message == 0x4CD) {
				Log.push_back("list " + Narrow(reinterpret_cast<WideChar const *>(lParam)));
			} else if (InListAdd && message == 0x498) {
				Log.back() += " colour " + std::to_string(lParam);
			}
			return InListAdd && message == 0x1A1 ? 1000 : 0;
		}
		switch (message) {
		case 0x4B3: {
			Log.push_back("get text " + std::to_string(id) + " " + std::to_string(wParam));
			WideChar * const out = reinterpret_cast<WideChar *>(lParam);
			std::size_t i = 0;
			for (; i < ChatText.size(); ++i) {
				out[i] = ChatText[i];
			}
			out[i] = 0;
			return static_cast<std::intptr_t>(i);
		}
		case 0x4B2:
			Log.push_back("text " + std::to_string(id) + " " + Narrow(reinterpret_cast<WideChar const *>(lParam)));
			return 1;
		default:
			return 0;
		}
	};
	Platform::EnableWindowHandler = [](void * window, int enable) {
		Log.push_back("enable " + std::to_string(IdOf(window)) + " " + std::to_string(enable));
		return 1;
	};
	Platform::WindowRectHandler = [](void *, LTRBStruct * rect) {
		*rect = LTRBStruct{0, 0, 600, 200};
		return 1;
	};
	Platform::ClientRectHandler = [](void *, LTRBStruct *) { return 0; };
}

struct Recorder : ConnectionClass
{
	using ConnectionClass::ConnectionClass;
	std::vector<std::vector<unsigned char>> Packets;
	std::vector<int> Acks;
	int Send_Packet(void const * buf, int buflen, int ack_req, unsigned char) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buf);
		Packets.emplace_back(bytes, bytes + buflen);
		Acks.push_back(ack_req);
		return 1;
	}
};

Recorder * Link = nullptr;

void Fresh()
{
	Missing.clear();
	Log.clear();
	Link->Packets.clear();
	Link->Acks.clear();
}

unsigned U32(std::vector<unsigned char> const & p, int at)
{
	unsigned value = 0;
	std::memcpy(&value, p.data() + at, 4);
	return value;
}

// The packet's wide text at +0x19 (unaligned), up to `limit` units or the
// terminator.
std::u16string WideAt(std::vector<unsigned char> const & p, int limit)
{
	std::u16string text;
	for (int i = 0; i < limit && 0x19 + 2 * i + 1 < static_cast<int>(p.size()); ++i) {
		char16_t unit = 0;
		std::memcpy(&unit, p.data() + 0x19 + 2 * i, 2);
		if (unit == 0) {
			break;
		}
		text += unit;
	}
	return text;
}

bool ZeroFrom(std::vector<unsigned char> const & p, int from)
{
	for (std::size_t i = static_cast<std::size_t>(from); i < p.size(); ++i) {
		if (p[i] != 0) {
			return false;
		}
	}
	return true;
}

// A chat packet: 0xFA bytes, acknowledged, command 0x68, the handle, the
// colour byte, `text` and zeros after its terminator.
bool ChatPacket(std::size_t index, std::u16string const & text, unsigned char colour)
{
	if (Link->Packets.size() <= index) {
		return false;
	}
	std::vector<unsigned char> const & p = Link->Packets[index];
	return p.size() == 0xFA && Link->Acks[index] == 1 && U32(p, 0) == 0x68
		&& std::strcmp(reinterpret_cast<char const *>(p.data() + 4), "Guesty") == 0 && p[0x18] == colour
		&& WideAt(p, 0x70) == text && ZeroFrom(p, 0x19 + 2 * static_cast<int>(text.size()))
		&& ZeroFrom(std::vector<unsigned char>(p.begin() + 4 + 7, p.begin() + 0x18), 0);
}

std::u16string Letters(std::size_t count)
{
	std::u16string text;
	for (std::size_t i = 0; i < count; ++i) {
		text += static_cast<char16_t>(u'a' + i % 26);
	}
	return text;
}

template<class Lobby>
void TestSendLine(char const * who)
{
	SessionClass & session = SessionClass::Instance;
	Lobby lobby;
	lobby.Window = Dialog;
	std::string const name(who);

	// No chat box: nothing.
	Fresh();
	Missing.insert(0x540);
	ChatText = u"hello";
	lobby.Send_Line();
	Check((name + " line: no box, nothing").c_str(), Log.empty() && Link->Packets.empty());

	// A line: read, emptied, trimmed, sent, shown.
	Fresh();
	ChatText = u"  hello there";
	session.PlayerColor = 3;
	lobby.Send_Line();
	Check((name + " line: read and emptied, shown").c_str(), Log == std::vector<std::string>{"get text 1344 256",
		"text 1344 ", "list [Guesty] hello there colour " + std::to_string(0x2ED13E)});
	Check((name + " line: the packet").c_str(), Link->Packets.size() == 1 && ChatPacket(0, u"hello there", 3));

	// Out of the colours: 0x7EEF44's; the colour byte its low byte.
	Fresh();
	session.PlayerColor = 0x109;
	ChatText = u"x";
	lobby.Send_Line();
	Check((name + " line: no COLORREF for 0x109").c_str(), Log.size() == 3
		&& Log[2] == "list [Guesty] x colour " + std::to_string(0x40FFFF) && ChatPacket(0, u"x", 9));
	session.PlayerColor = 3;

	// Empty, or a carriage return first: nothing sent.
	Fresh();
	ChatText = u"";
	lobby.Send_Line();
	Check((name + " line: empty, nothing sent").c_str(), Log == std::vector<std::string>{"get text 1344 256",
		"text 1344 "} && Link->Packets.empty());
	Fresh();
	ChatText = u"\rabc";
	lobby.Send_Line();
	Check((name + " line: a carriage return first, nothing sent").c_str(), Log.size() == 2 && Link->Packets.empty());
	// Spaces only: trimmed to nothing, sent all the same.
	Fresh();
	ChatText = u"   ";
	lobby.Send_Line();
	Check((name + " line: spaces, an empty line sent").c_str(), Link->Packets.size() == 1 && ChatPacket(0, u"", 3)
		&& Log.size() == 3 && Log[2] == "list [Guesty]  colour " + std::to_string(0x2ED13E));

	// No chat list: sent, not shown.
	Fresh();
	Missing.insert(0x53F);
	ChatText = u"quiet";
	lobby.Send_Line();
	Check((name + " line: no list, sent, not shown").c_str(), Link->Packets.size() == 1 && ChatPacket(0, u"quiet", 3)
		&& Log.size() == 2);

	// 114 units: the copy runs on into the line's first unit.
	Fresh();
	ChatText = Letters(114);
	lobby.Send_Line();
	if constexpr (Fixes::Enabled) {
		Check((name + " long line (FIX ModemChatLineOverlap): the packet's 111 units").c_str(),
			Link->Packets.size() == 1 && WideAt(Link->Packets[0], 0x70) == Letters(111)
			&& Link->Packets[0][0xF9] == 0);
		Check((name + " long line (FIX): shown as typed").c_str(), Log.size() == 3
			&& Log[2] == "list [Guesty] " + Narrow(reinterpret_cast<WideChar const *>(Letters(114).c_str())) + " colour "
				+ std::to_string(0x2ED13E));
	} else {
		std::vector<unsigned char> const & p = Link->Packets[0];
		Check((name + " long line: 112 units in the packet, unit 112's low byte last").c_str(),
			Link->Packets.size() == 1 && WideAt(p, 112) == Letters(112) && p[0xF9] == 'a' + 112 % 26);
		Check((name + " long line: the line shown empty").c_str(), Log.size() == 3
			&& Log[2] == "list [Guesty]  colour " + std::to_string(0x2ED13E));
	}
}

void TestAccept()
{
	ModemGuest guest;
	guest.Window = Dialog;
	Fresh();
	guest.Accept_Options();
	Check("accept: OK disabled", Log == std::vector<std::string>{"enable 1 0"});
	Check("accept: the cleared packet, command 0x74, acknowledged", Link->Packets.size() == 1
		&& Link->Packets[0].size() == 0xFA && Link->Acks[0] == 1 && U32(Link->Packets[0], 0) == 0x74
		&& ZeroFrom(Link->Packets[0], 4));
	Fresh();
	Missing.insert(1);
	guest.Accept_Options();
	Check("accept: no OK button, sent all the same", Log.empty() && Link->Packets.size() == 1
		&& U32(Link->Packets[0], 0) == 0x74);
}

void TestSendChat()
{
	SessionClass & session = SessionClass::Instance;
	ModemGuest guest;
	guest.Window = Dialog;
	session.PlayerColor = 6;

	Fresh();
	guest.Send_Chat(nullptr);
	Check("chat: null, nothing", Log.empty() && Link->Packets.empty());

	Fresh();
	guest.Send_Chat(reinterpret_cast<WideChar const *>(u"  hi you "));
	Check("chat: sent as given (not trimmed)", Link->Packets.size() == 1 && ChatPacket(0, u"  hi you ", 6));
	Check("chat: shown", Log == std::vector<std::string>{"list [Guesty]   hi you  colour " + std::to_string(0xBD2895)});

	Fresh();
	Missing.insert(0x53F);
	guest.Send_Chat(reinterpret_cast<WideChar const *>(u"z"));
	Check("chat: no list, sent only", Log.empty() && ChatPacket(0, u"z", 6));

	// 111 units: whole, its terminator the packet's last unit.
	Fresh();
	std::u16string const fits = Letters(111);
	guest.Send_Chat(reinterpret_cast<WideChar const *>(fits.c_str()));
	Check("chat: 111 units, whole", ChatPacket(0, fits, 6) && Link->Packets[0][0xF9] == 0);

	// 115 units: no terminator in the packet.
	Fresh();
	std::u16string const longer = Letters(115);
	guest.Send_Chat(reinterpret_cast<WideChar const *>(longer.c_str()));
	if constexpr (Fixes::Enabled) {
		Check("chat: 115 units (FIX ModemGuestChatBound): 111 and the terminator", Link->Packets.size() == 1
			&& WideAt(Link->Packets[0], 0x70) == Letters(111) && ZeroFrom(Link->Packets[0], 0x19 + 2 * 111));
	} else {
		std::vector<unsigned char> const & p = Link->Packets[0];
		Check("chat: 115 units: 112 in the packet, unit 112's low byte last", Link->Packets.size() == 1
			&& p.size() == 0xFA && WideAt(p, 112) == Letters(112) && p[0xF9] == 'a' + 112 % 26);
	}
	Check("chat: 115 units shown whole", Log.size() == 1
		&& Log[0] == "list [Guesty] " + Narrow(reinterpret_cast<WideChar const *>(longer.c_str())) + " colour "
			+ std::to_string(0xBD2895));
}

} // namespace

int main()
{
	Install();
	SessionClass & session = SessionClass::Instance;
	std::strcpy(session.Handle, "Guesty");
	Link = new Recorder(4, 4, 700, 0x1234, 2, 3, 60, 0);
	Link->Init();
	NullModemClass & modem = NullModemClass::Instance;
	modem.Connection = Link;
	modem.Connected = 1;
	// NullModemClass::Service reads through the serial port object
	// unchecked (FIX NullModemServiceUnready guards it): one with no port.
	WinModemClass * const serialPort = WinModemClass::Instance == nullptr ? new WinModemClass : nullptr;
	if (serialPort != nullptr) {
		WinModemClass::Instance = serialPort;
	}

	TestSendLine<ModemGuest>("guest");
	TestSendLine<ModemHost>("host");
	TestAccept();
	TestSendChat();

	if (serialPort != nullptr) {
		WinModemClass::Instance = nullptr;
		delete serialPort;
	}
	modem.Connected = 0;
	modem.Connection = nullptr;
	delete Link;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
