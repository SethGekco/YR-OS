// The network wait's abort box (wave 20b, upper range): its dialog
// procedure NetQueue::Abort_Dialog_Proc (0x64AE50), its kick buttons
// (Propose_Kick, 0x64AAE0) and its response bars (Paint_Bars, 0x64A7B0),
// on fake window handles (the platform shims' handlers answer).
//
// Start (0x497): the box joins the modeless list; the eight name buttons
// and bars disabled (name, bar, by row: 0x640, 0x642, 0x641, ...), then
// rows with a node handed it (0x4B2) and enabled, the rest destroyed; an
// Internet game zeroes the pings and stall bookkeeping and sets timer 1
// (1,000 ms); the mouse shown either way. Destroy (2) leaves the list.
// Erase (0x14) and draw-item (0x2B) answer 1, the control colours
// (0x132 .. 0x138) the black brush (stock object 4), anything else 0.
// Commands: Abort (2, the high word ignored) sets the dialog's value to
// 2; the kick buttons kick node 0, 2, 1, 3 .. by id 0x640 ..; other ids
// nothing. Timer: only timer 1 of an Internet game with the NetUtil
// object; pings while fewer than five were asked; in a tournament a stall
// past 5 ticks with no ping answered counts once in unknown_B04884, past
// 10 once in unknown_B04888; past their limits (5, 2) unknown_B04878 is
// set, the value 2 and the timer not set again.
// Kick: a slot outside the nodes does nothing; the player's own row adds
// MISSING:'TXT_RECONNECT_KICK_SELF' (no string table loaded), a
// tournament's TXT_CANT_KICK, the list kept at 50 lines (51: the first
// deleted, the top index 49; 10: 9). Otherwise the 0x1C7-byte packet 0x1C
// (the name "host" narrowed, the target's house +0x2F, the player's
// +0x33) goes to nodes 1 .. acknowledged, and the player's vote is
// counted (Vote_Kick; outside LAN and Internet games no list line).
// Bars (16-bit 565 packing: green 0x0640, yellow 0xCE40, red 0xC800, blue
// 0x0019, the frame's pure red 0xF800; controls 100 x 20 at (10, 20 +
// 30 * row)): row 0 never waits (green, full); 300 ticks yellow, 75%
// (75); 600 ticks red, 50% (50) unless heard just now (blue, the heard
// sixtieths about 0: full); 5,000 ticks no bar left (at least 6 pixels);
// 42,949,673 ticks wrap the product to 4 (full bar, red); an unknown
// connection reads zeros (100 ticks: green, 92%). 32-bit packing
// (shifts 16, 8, 0): the fill keeps the low word (green 0xC800), the
// frame all of it (0xFF0000). Each bar: the frame over the control, the
// fill 2 pixels in, both clipped to the surface's rectangle.
// Expected values by hand from the disassembly.
// VERIFIES 0x64AE50
// VERIFIES 0x64AAE0
// VERIFIES 0x64A7B0
#include "w24m_g1_standins.h"
#include "drawing/drawing.h"
#include "event/netqueue.h"
#include "graphics/surface.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "platform/time.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wintimer.h"
#include "runtime/fixes.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/stringtable.h"
#include "ui/dialogshims.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "ui/wwmouseclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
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

void CheckIs(char const * what, long long got, long long want)
{
	if (got != want) {
		std::printf("FAIL %s: %lld, expected %lld\n", what, got, want);
		++failures;
	}
}

// The box and its controls (ids 0x640 .. 0x65F).
char Dialog;
char Items[0x20];

void * Item(int id)
{
	return &Items[id - 0x640];
}

int IdOf(void const * window)
{
	char const * const at = static_cast<char const *>(window);
	if (at >= Items && at < Items + sizeof Items) {
		return 0x640 + static_cast<int>(at - Items);
	}
	return -1;
}

struct Sent
{
	int Id;
	unsigned Message;
	std::uintptr_t W;
	std::intptr_t L;
};

std::vector<Sent> Messages;
std::vector<std::pair<int, int>> Enabled;
std::vector<int> Destroyed;
std::u16string LastLine;
std::intptr_t ListCount = 0;
int Result = -1;
bool HasResult = true;
int StockAsked = -1;
char Stock;
void const * Validated = &Dialog;
int Validations = 0;

std::intptr_t On_Message(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	Messages.push_back(Sent{IdOf(window), message, wParam, lParam});
	if (message == 0x18B) { // LB_GETCOUNT
		return ListCount;
	}
	if (message == 0x1A1) { // LB_GETITEMHEIGHT
		// An item taller than the box: no whole row, as FIX
		// ChatLineHeightZero's 0 (the executable divides by the height).
		return 1000;
	}
	if (message == 0x4CD) { // the list's line
		LastLine = reinterpret_cast<WideChar const *>(lParam);
	}
	return 0;
}

void Install()
{
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		return dialog == &Dialog && id >= 0x640 && id < 0x660 ? Item(id) : nullptr;
	};
	Platform::SendMessageHandler = On_Message;
	// The game window's client rectangle, zero (UI::GetDisplayRect reads
	// its origin, the stack's contents in the default build without one:
	// FIX UIDisplayRectOrigin).
	Platform::ClientRectHandler = [](void *, LTRBStruct * rect) {
		*rect = LTRBStruct{};
		return 0;
	};
	Platform::EnableWindowHandler = [](void * window, int enable) {
		Enabled.emplace_back(IdOf(window), enable);
		return 0;
	};
	Platform::DestroyWindowHandler = [](void * window) {
		Destroyed.push_back(IdOf(window));
		return 1;
	};
	Platform::WindowLongHandler = [](void * window, int index) -> std::intptr_t {
		return window == &Dialog && index == 8 && HasResult ? reinterpret_cast<std::intptr_t>(&Result) : 0;
	};
	Platform::WindowRectHandler = [](void * window, LTRBStruct * rect) {
		int const id = IdOf(window);
		if (id == 0x651) {
			*rect = LTRBStruct{0, 0, 400, 100};
			return 1;
		}
		if (id >= 0x648 && id <= 0x64F) {
			int const row = id - 0x648;
			*rect = LTRBStruct{10, 20 + 30 * row, 110, 40 + 30 * row};
			return 1;
		}
		// Others zero (the chat line reads the rectangle unchecked: FIX
		// ChatLineRectZeroed).
		*rect = LTRBStruct{};
		return 0;
	};
	Platform::StockObjectHandler = [](int index) -> void * {
		StockAsked = index;
		return &Stock;
	};
	Platform::ValidateRectHandler = [](void * window, void const * rect) {
		++Validations;
		Validated = window == &Dialog ? rect : &Dialog;
		return 1;
	};
}

void Clear()
{
	Messages.clear();
	Enabled.clear();
	Destroyed.clear();
	LastLine.clear();
}

std::intptr_t Proc(unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return NetQueue::Abort_Dialog_Proc(&Dialog, message, wParam, lParam);
}

struct Mouse : WWMouseClass
{
	void ShowCursor() override { ++Shows; }
	int Shows = 0;
};

// The global channel: what it is asked to send.
struct Channel : IPXGlobalConnClass
{
	struct Packet
	{
		std::vector<unsigned char> Bytes;
		IPXAddressClass Address;
		int Ack;
	};
	int Send_Packet(void const * buf, int buflen, IPXAddressClass const * address, int ack_req, unsigned short,
		int) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buf);
		Packets.push_back(Packet{std::vector<unsigned char>(bytes, bytes + buflen), *address, ack_req});
		return 1;
	}
	std::vector<Packet> Packets;
};

// The online utility object: the pings it is asked for.
struct NetUtil final : WOL::INetUtil
{
	long OPENYR_SYSTEM_CALL QueryInterface(void const *, void **) override { return 0; }
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return 1; }
	unsigned long OPENYR_SYSTEM_CALL Release() override { return 1; }
	long OPENYR_SYSTEM_CALL RequestGameresSend(char const *, int, unsigned char *, int) override { return 0; }
	long OPENYR_SYSTEM_CALL RequestLadderSearch(char const *, int, char const *, unsigned long, int, int, int, int, int) override { return 0; }
	long OPENYR_SYSTEM_CALL RequestLadderList(char const *, int, char const *, unsigned long, int, int, int) override { return 0; }
	long OPENYR_SYSTEM_CALL RequestPing(char const * host, int timeout, int * handle) override
	{
		++Pings;
		Host = host;
		Timeout = timeout;
		Handle = handle;
		return 0;
	}
	long OPENYR_SYSTEM_CALL PumpMessages() override { return 0; }
	int Pings = 0;
	char const * Host = nullptr;
	int Timeout = 0;
	int * Handle = nullptr;
};

// The surface the bars are drawn on: each call written down.
class Recorder final : public Surface
{
public:
	Recorder() : Surface(640, 480) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool DrawRectEx(RectangleStruct const * clip, RectangleStruct const * rect, unsigned color) override
	{
		Calls.push_back(Text("rect", *clip, *rect, color));
		return true;
	}
	bool FillRectEx(RectangleStruct const & clip, RectangleStruct const & rect, unsigned color) override
	{
		Calls.push_back(Text("fill", clip, rect, color));
		return true;
	}
	static std::string Text(char const * kind, RectangleStruct const & clip, RectangleStruct const & rect, unsigned color)
	{
		char line[128];
		std::snprintf(line, sizeof line, "%s %d,%d,%d,%d %d,%d,%d,%d %x", kind, clip.X, clip.Y, clip.Width, clip.Height,
			rect.X, rect.Y, rect.Width, rect.Height, color);
		return line;
	}
	std::vector<std::string> Calls;
};

NodeNameType Nodes[4] = {};

void Fresh_Nodes(int count)
{
	char16_t const * const names[4] = {u"host", u"guest", u"third", u"fourth"};
	NodeNameType::Array.Clear();
	for (int i = 0; i < 4; ++i) {
		std::memset(&Nodes[i], 0, sizeof(Nodes[i]));
		for (int c = 0; names[i][c] != 0; ++c) {
			Nodes[i].Name[c] = names[i][c];
		}
		Nodes[i].HouseIndex = 3 - i; // 3, 2, 1, 0
		Nodes[i].Address[4] = static_cast<unsigned char>(0x40 + i);
		if (i < count) {
			NodeNameType::Array.AddItem(&Nodes[i]);
		}
	}
}

int Get32(std::vector<unsigned char> const & bytes, std::size_t at)
{
	int value = 0;
	std::memcpy(&value, bytes.data() + at, 4);
	return value;
}

bool Is_Modeless()
{
	return UI::ModelessDialogs.FindItemIndex(&Dialog) != -1;
}

void TestStart(Mouse & mouse)
{
	SessionClass & session = SessionClass::Instance;
	Fresh_Nodes(3);
	session.GameMode = 4;
	WOL::PingsAsked = 3;
	WOL::PingsAnswered = 2;
	NetQueue::unknown_B0488C = true;
	NetQueue::unknown_B0488D = true;
	NetQueue::StallTicks = 9;
	NetQueue::unknown_B04878 = true;
	int const sets = Platform::Timer_Sets;
	Clear();
	CheckIs("start: answer 0", Proc(0x497), 0);
	Check("start: the box joins the modeless list", Is_Modeless());
	int const names[8] = {0x640, 0x642, 0x641, 0x643, 0x644, 0x645, 0x646, 0x647};
	std::vector<std::pair<int, int>> enabled;
	for (int i = 0; i < 8; ++i) {
		enabled.emplace_back(names[i], 0);
		enabled.emplace_back(0x648 + i, 0);
	}
	for (int i = 0; i < 3; ++i) {
		enabled.emplace_back(names[i], 1);
		enabled.emplace_back(0x648 + i, 1);
	}
	Check("start: all disabled, then the three rows enabled", Enabled == enabled);
	std::vector<int> destroyed;
	for (int i = 3; i < 8; ++i) {
		destroyed.push_back(names[i]);
		destroyed.push_back(0x648 + i);
	}
	Check("start: the other five rows destroyed", Destroyed == destroyed);
	bool handed = Messages.size() == 3;
	for (std::size_t i = 0; handed && i < 3; ++i) {
		handed = Messages[i].Id == names[i] && Messages[i].Message == 0x4B2 && Messages[i].W == 0
			&& Messages[i].L == reinterpret_cast<std::intptr_t>(&Nodes[i]);
	}
	Check("start: each row's name handed its node", handed);
	Check("start: pings and stalls zeroed", WOL::PingsAsked == 0 && WOL::PingsAnswered == 0 && !NetQueue::unknown_B0488C
		&& !NetQueue::unknown_B0488D && NetQueue::StallTicks == 0 && !NetQueue::unknown_B04878);
	Check("start: timer 1, 1,000 ms", Platform::Timer_Sets == sets + 1 && Platform::Timer_Window == &Dialog
		&& Platform::Timer_ID == 1 && Platform::Timer_Delay == 1000);
	CheckIs("start: the mouse shown", mouse.Shows, 1);

	// A LAN game: nothing zeroed, no timer.
	session.GameMode = 3;
	WOL::PingsAsked = 4;
	NetQueue::StallTicks = 7;
	Proc(0x497);
	Check("LAN start: pings and stalls kept, no timer", WOL::PingsAsked == 4 && NetQueue::StallTicks == 7
		&& Platform::Timer_Sets == sets + 1);
	CheckIs("LAN start: the mouse shown", mouse.Shows, 2);

	// Two starts added it twice; each destroy takes one copy out.
	CheckIs("destroy: answer 0", Proc(0x2), 0);
	Check("destroy: one copy left", Is_Modeless());
	Proc(0x2);
	Check("destroy: twice, gone", !Is_Modeless());
}

void TestSmall()
{
	CheckIs("erase: 1", Proc(0x14), 1);
	OwnerDraw::DrawItemStruct item{};
	CheckIs("draw item: 1", Proc(0x2B, 0, reinterpret_cast<std::intptr_t>(&item)), 1);
	StockAsked = -1;
	Check("control colour 0x132: the black brush", Proc(0x132) == reinterpret_cast<std::intptr_t>(&Stock) && StockAsked == 4);
	Check("control colour 0x138: the black brush", Proc(0x138) == reinterpret_cast<std::intptr_t>(&Stock));
	StockAsked = -1;
	Check("0x131 and 0x139: 0, no brush", Proc(0x131) == 0 && Proc(0x139) == 0 && StockAsked == -1);
	CheckIs("another message: 0", Proc(0x200), 0);
}

void TestCommands(Channel & channel)
{
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 0;
	Fresh_Nodes(3);
	Result = -1;
	CheckIs("abort: answer 0", Proc(0x111, 2), 0);
	CheckIs("abort: the value 2", Result, 2);
	Result = -1;
	Proc(0x111, 0x10002);
	CheckIs("abort: the high word ignored", Result, 2);
	if constexpr (Fixes::Enabled) {
		// FIX AbortProcNoResult: the executable writes through null.
		HasResult = false;
		Result = -1;
		Proc(0x111, 2);
		CheckIs("abort without a value: nothing written", Result, -1);
		HasResult = true;
	}

	// 0x641 kicks node 2 (house 1), 0x642 node 1 (house 2).
	channel.Packets.clear();
	for (int & votes : session.unknown_908) {
		votes = 0;
	}
	Proc(0x111, 0x641);
	Check("button 0x641: node 2's vote", session.unknown_908[1] == 1 && session.unknown_908[2] == 0
		&& session.unknown_928[8] == 3);
	CheckIs("button 0x641: two packets", static_cast<long long>(channel.Packets.size()), 2);
	if (channel.Packets.size() == 2) {
		CheckIs("button 0x641: the target", Get32(channel.Packets[0].Bytes, 0x2F), 1);
	}
	Proc(0x111, 0x642);
	Check("button 0x642: node 1's vote", session.unknown_908[2] == 1);
	channel.Packets.clear();
	Clear();
	Proc(0x111, 0x648);
	Check("a bar's id: nothing", channel.Packets.empty() && Messages.empty() && session.unknown_908[0] == 0);
	for (int & votes : session.unknown_908) {
		votes = 0;
	}
}

void TestKick(Channel & channel)
{
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 0;
	WOL::Tournament = 0;
	Fresh_Nodes(3);
	for (int & votes : session.unknown_908) {
		votes = 0;
	}
	channel.Packets.clear();
	Clear();
	NetQueue::Propose_Kick(&Dialog, -1);
	NetQueue::Propose_Kick(&Dialog, 3);
	Check("kick: outside the nodes nothing", Messages.empty() && channel.Packets.empty());

	// The player's own row.
	ListCount = 51;
	NetQueue::Propose_Kick(&Dialog, 0);
	Check("kick self: the line", LastLine == u"MISSING:'TXT_RECONNECT_KICK_SELF'");
	Check("kick self: nothing sent, no vote", channel.Packets.empty() && session.unknown_908[3] == 0);
	bool deleted = false;
	std::intptr_t top = -1;
	for (Sent const & one : Messages) {
		if (one.Id == 0x651 && one.Message == 0x182) {
			deleted = true;
		}
		if (one.Id == 0x651 && one.Message == 0x197) {
			top = static_cast<std::intptr_t>(one.W);
		}
	}
	Check("kick self: 51 lines, the first deleted", deleted);
	CheckIs("kick self: scrolled to 49", top, 49);
	Clear();
	ListCount = 10;
	NetQueue::Propose_Kick(&Dialog, 0);
	deleted = false;
	for (Sent const & one : Messages) {
		deleted = deleted || one.Message == 0x182;
		if (one.Message == 0x197) {
			top = static_cast<std::intptr_t>(one.W);
		}
	}
	Check("kick self: 10 lines, none deleted, scrolled to 9", !deleted && top == 9);

	// A tournament.
	session.GameMode = 4;
	WOL::Tournament = 1;
	Clear();
	NetQueue::Propose_Kick(&Dialog, 1);
	Check("tournament: the line", LastLine == u"MISSING:'TXT_CANT_KICK'");
	Check("tournament: nothing sent, no vote", channel.Packets.empty() && session.unknown_908[2] == 0);
	WOL::Tournament = 0;

	// The proposal.
	session.GameMode = 0;
	Clear();
	NetQueue::Propose_Kick(&Dialog, 2);
	CheckIs("proposal: to the two others", static_cast<long long>(channel.Packets.size()), 2);
	if (channel.Packets.size() == 2) {
		bool same = true;
		for (int i = 0; i < 2; ++i) {
			Channel::Packet const & one = channel.Packets[static_cast<std::size_t>(i)];
			same = same && one.Bytes.size() == 0x1C7 && Get32(one.Bytes, 0) == 0x1C
				&& std::memcmp(one.Bytes.data() + 4, "host\0", 5) == 0 && Get32(one.Bytes, 0x2F) == 1
				&& Get32(one.Bytes, 0x33) == 3 && one.Ack == 1
				&& std::memcmp(&one.Address, Nodes[i + 1].Address, sizeof(IPXAddressClass)) == 0;
		}
		Check("proposal: packet 0x1C, the name, target 1, player 3, acknowledged, each node's address", same);
	}
	Check("proposal: the player's vote", session.unknown_908[1] == 1 && session.unknown_928[8] == 3);
	Check("proposal: no list line outside LAN and Internet", LastLine.empty());
	for (int & votes : session.unknown_908) {
		votes = 0;
	}
}

void TestTimer()
{
	SessionClass & session = SessionClass::Instance;
	static NetUtil util;
	int sets = Platform::Timer_Sets;
	session.GameMode = 3;
	WOL::NetUtil = &util;
	NetQueue::StallTicks = 0;
	CheckIs("timer, LAN: answer 0", Proc(0x113, 1), 0);
	session.GameMode = 4;
	Proc(0x113, 2);
	WOL::NetUtil = nullptr;
	Proc(0x113, 1);
	Check("timer: not LAN, not timer 2, not without NetUtil", util.Pings == 0 && NetQueue::StallTicks == 0
		&& Platform::Timer_Sets == sets);

	WOL::NetUtil = &util;
	WOL::Tournament = 0;
	WOL::PingsAsked = 0;
	WOL::PingsAnswered = 0;
	Result = -1;
	for (int i = 0; i < 6; ++i) {
		Proc(0x113, 1);
	}
	CheckIs("timer: five pings", util.Pings, 5);
	CheckIs("timer: five asked", WOL::PingsAsked, 5);
	Check("timer: the results server, 1,000 ms", util.Host == WOL::GameresHost && util.Timeout == 1000
		&& util.Handle != nullptr);
	CheckIs("timer: six ticks", NetQueue::StallTicks, 6);
	CheckIs("timer: set again each time", Platform::Timer_Sets, sets + 6);
	Check("timer: no tournament, no stall counted", NetQueue::unknown_B04884 == 0 && Result == -1);

	// A tournament: the first stall past 5, the second past 10.
	WOL::Tournament = 1;
	NetQueue::StallTicks = 0;
	NetQueue::unknown_B04884 = 0;
	NetQueue::unknown_B04888 = 0;
	NetQueue::unknown_B0488C = false;
	NetQueue::unknown_B0488D = false;
	NetQueue::unknown_B04878 = false;
	sets = Platform::Timer_Sets;
	for (int i = 0; i < 5; ++i) {
		Proc(0x113, 1);
	}
	Check("tournament: five ticks, nothing", NetQueue::unknown_B04884 == 0 && !NetQueue::unknown_B0488C);
	Proc(0x113, 1);
	Check("tournament: the sixth, the first stall", NetQueue::unknown_B04884 == 1 && NetQueue::unknown_B0488C
		&& NetQueue::unknown_B04888 == 0);
	for (int i = 0; i < 4; ++i) {
		Proc(0x113, 1);
	}
	Check("tournament: to ten, the second not yet", NetQueue::unknown_B04888 == 0 && !NetQueue::unknown_B0488D);
	Proc(0x113, 1);
	Check("tournament: the eleventh, the second stall", NetQueue::unknown_B04888 == 1 && NetQueue::unknown_B0488D
		&& NetQueue::unknown_B04884 == 1);
	Proc(0x113, 1);
	Check("tournament: each once", NetQueue::unknown_B04884 == 1 && NetQueue::unknown_B04888 == 1);
	CheckIs("tournament: the timer set each tick", Platform::Timer_Sets, sets + 12);
	Check("tournament: under the limits", !NetQueue::unknown_B04878 && Result == -1);

	// Past the first limit.
	NetQueue::unknown_B04884 = 5;
	NetQueue::unknown_B0488C = false;
	sets = Platform::Timer_Sets;
	CheckIs("limit: answer 0", Proc(0x113, 1), 0);
	Check("limit: 6 > 5, the flag and the value 2", NetQueue::unknown_B04884 == 6 && NetQueue::unknown_B04878
		&& Result == 2);
	CheckIs("limit: the timer not set again", Platform::Timer_Sets, sets);

	// Past the second (the first mark already set).
	NetQueue::unknown_B04884 = 0;
	NetQueue::unknown_B04888 = 2;
	NetQueue::unknown_B0488D = false;
	NetQueue::unknown_B04878 = false;
	Result = -1;
	Proc(0x113, 1);
	Check("second limit: 3 > 2", NetQueue::unknown_B04888 == 3 && NetQueue::unknown_B04878 && Result == 2);

	// An answered ping: no stall counted.
	NetQueue::unknown_B04888 = 0;
	NetQueue::unknown_B0488C = false;
	NetQueue::unknown_B0488D = false;
	NetQueue::unknown_B04878 = false;
	WOL::PingsAnswered = 1;
	Proc(0x113, 1);
	Check("answered: nothing counted", NetQueue::unknown_B04884 == 0 && NetQueue::unknown_B04888 == 0
		&& !NetQueue::unknown_B0488C);

	WOL::NetUtil = nullptr;
	WOL::Tournament = 0;
	WOL::PingsAsked = 0;
	WOL::PingsAnswered = 0;
	NetQueue::StallTicks = 0;
	NetQueue::unknown_B04884 = 0;
	NetQueue::unknown_B04888 = 0;
	NetQueue::unknown_B0488C = false;
	NetQueue::unknown_B0488D = false;
	NetQueue::unknown_B04878 = false;
	Result = -1;
}

std::string Bar(int row, int fillWidth, unsigned color, unsigned frame = 0xF800)
{
	RectangleStruct const clip{0, 0, 640, 480};
	int const y = 20 + 30 * row;
	return Recorder::Text("rect", clip, RectangleStruct{10, y, 100, 20}, frame) + "|"
		+ Recorder::Text("fill", clip, RectangleStruct{12, y + 2, fillWidth, 16}, color);
}

std::string Drawn(Recorder const & surface)
{
	std::string all;
	for (std::size_t i = 0; i < surface.Calls.size(); ++i) {
		all += (i % 2 == 0 && i != 0 ? "\n" : (i % 2 == 1 ? "|" : "")) + surface.Calls[i];
	}
	return all;
}

std::string Expect(std::vector<std::string> const & rows)
{
	std::string all;
	for (std::size_t i = 0; i < rows.size(); ++i) {
		all += (i == 0 ? "" : "\n") + rows[i];
	}
	return all;
}

void TestBars()
{
	SessionClass & session = SessionClass::Instance;
	Recorder surface;
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Alternate = &surface;
	int const shifts[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	session.GameMode = 1; // a modem game: connection 0
	Fresh_Nodes(4);
	NetQueue::WaitTicks = 1000;
	unsigned const now = Platform_TimeGetTime();
	NetQueue::WaitTimings[0].RoundTrip = 700;
	NetQueue::WaitTimings[0].LastTime = now - 100000u;

	Validations = 0;
	Validated = &Dialog;
	CheckIs("paint: answer 0", Proc(0xF), 0);
	Check("paint: the whole client area validated", Validations == 1 && Validated == nullptr);
	Check("300 ticks: row 0 green and full, the others yellow 75%", Drawn(surface)
		== Expect({Bar(0, 96, 0x640), Bar(1, 71, 0xCE40), Bar(2, 71, 0xCE40), Bar(3, 71, 0xCE40)}));

	surface.Calls.clear();
	NetQueue::WaitTimings[0].RoundTrip = 400;
	NetQueue::Paint_Bars(&Dialog);
	Check("600 ticks, not heard: red 50%", Drawn(surface)
		== Expect({Bar(0, 96, 0x640), Bar(1, 46, 0xC800), Bar(2, 46, 0xC800), Bar(3, 46, 0xC800)}));

	surface.Calls.clear();
	NetQueue::WaitTimings[0].LastTime = Platform_TimeGetTime();
	NetQueue::Paint_Bars(&Dialog);
	Check("600 ticks, heard just now: blue, full", Drawn(surface)
		== Expect({Bar(0, 96, 0x640), Bar(1, 96, 0x19), Bar(2, 96, 0x19), Bar(3, 96, 0x19)}));

	surface.Calls.clear();
	NetQueue::WaitTimings[0].LastTime = now - 100000u;
	NetQueue::WaitTimings[0].RoundTrip = 1000 - 5000;
	NetQueue::Paint_Bars(&Dialog);
	Check("5,000 ticks: red, 6 pixels", Drawn(surface)
		== Expect({Bar(0, 96, 0x640), Bar(1, 2, 0xC800), Bar(2, 2, 0xC800), Bar(3, 2, 0xC800)}));

	surface.Calls.clear();
	NetQueue::WaitTimings[0].RoundTrip = 1000 - 42949673;
	NetQueue::Paint_Bars(&Dialog);
	Check("42,949,673 ticks: the product wraps, red and full", Drawn(surface)
		== Expect({Bar(0, 96, 0x640), Bar(1, 96, 0xC800), Bar(2, 96, 0xC800), Bar(3, 96, 0xC800)}));

	// Another frame colour.
	surface.Calls.clear();
	ColorStruct const savedFrame = NetQueue::BarFrameColor;
	CheckIs("frame: its initializer's red", NetQueue::BarFrameColor.R, 0xFF);
	NetQueue::BarFrameColor = ColorStruct{0, 0, 0xFF};
	Fresh_Nodes(1);
	NetQueue::Paint_Bars(&Dialog);
	Check("frame: blue", Drawn(surface) == Bar(0, 96, 0x640, 0x1F));
	NetQueue::BarFrameColor = savedFrame;

	// A LAN game whose manager knows no connection: zeros (guard).
	surface.Calls.clear();
	session.GameMode = 3;
	NetQueue::WaitTicks = 100;
	Fresh_Nodes(2);
	NetQueue::Paint_Bars(&Dialog);
	Check("unknown connection: zeros, 100 ticks green 92%", Drawn(surface)
		== Expect({Bar(0, 96, 0x640), Bar(1, 88, 0x640)}));

	// 32-bit packing: the fill's low word, the frame whole.
	surface.Calls.clear();
	session.GameMode = 1;
	Drawing::RedShiftLeft = 16;
	Drawing::RedShiftRight = 0;
	Drawing::GreenShiftLeft = 8;
	Drawing::GreenShiftRight = 0;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 0;
	Fresh_Nodes(1);
	NetQueue::Paint_Bars(&Dialog);
	Check("32-bit: green's low word, the frame whole", Drawn(surface) == Bar(0, 96, 0xC800, 0xFF0000));

	surface.Calls.clear();
	Fresh_Nodes(0);
	NetQueue::Paint_Bars(&Dialog);
	Check("no nodes: nothing drawn", surface.Calls.empty());

	Drawing::RedShiftLeft = shifts[0];
	Drawing::RedShiftRight = shifts[1];
	Drawing::GreenShiftLeft = shifts[2];
	Drawing::GreenShiftRight = shifts[3];
	Drawing::BlueShiftLeft = shifts[4];
	Drawing::BlueShiftRight = shifts[5];
	NetQueue::WaitTicks = 0;
	NetQueue::WaitTimings[0] = NetQueue::PlayerTiming{};
	DSurface::Alternate = savedAlternate;
	session.GameMode = 0;
}

} // namespace

int main()
{
	static CSFLabel noLabels[1] = {};
	StringTable::Labels = noLabels;
	StringTable::LabelCount = 0;
	Install();
	static Mouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	IPXManagerClass & ipx = IPXManagerClass::Instance;
	static Channel channel;
	ipx.IPXStatus = 1;
	ipx.Listening = 1;
	ipx.GlobalChannel = &channel;

	TestStart(mouse);
	TestSmall();
	TestCommands(channel);
	TestKick(channel);
	TestTimer();
	TestBars();

	ipx.GlobalChannel = nullptr;
	ipx.IPXStatus = 0;
	ipx.Listening = 0;
	WWMouseClass::Instance = savedMouse;
	NodeNameType::Array.Clear();
	StringTable::Labels = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
