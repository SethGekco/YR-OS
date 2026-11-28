// Wave 22a (lobby pass): the modem game's setup, the parts of the lobby
// pass's modem half (ipx/modemlobby, ipx/nullmodemdialogs,
// lobby/modemdialogs). The sign-offs, the guest's loop, options decoder
// and start, the host's message handler, preview upload, start and dialog
// read, the connection dialog's port buttons and the OK / Cancel box.
//
// Expected values by hand from the disassembly (the packets' byte offsets
// are checked in the sent bytes). The packets go through
// NullModemClass::Instance to a connection that records what is sent and
// answers Get_Packet from a queue the test fills. The status dialogs and
// boxes are made through the window shims (templates 0xF0, the one-button
// box 0xCE, the two-button box 0x120) and their texts recorded (message
// 0x4B2: the control's id and the text); a box is answered from the game's
// callback (CallBackProbe) by pressing the planned button (0x5AE the
// first, 2 the second). The game's callback also moves the tick stopwatch
// (standing, Started -1) on by the step the test sets. The setup
// dialog's controls are stand-ins as in w21m_modemlobby_test (GetDlgItem
// answers 0x10000 + the id unless the id is listed as missing). Files are
// written in this test's own directory (w22k_modem.d).
// VERIFIES 0x5BAB00
// VERIFIES 0x5B6F30
// VERIFIES 0x5C60D0
// VERIFIES 0x5B5EF0
// VERIFIES 0x5B67F0
// VERIFIES 0x5B7090
// VERIFIES 0x5BA060
// VERIFIES 0x5BB290
// VERIFIES 0x5BAC60
// VERIFIES 0x5B8CE0
// VERIFIES 0x5EFF70
// VERIFIES 0x5B4EE0
#include "w24u_b_standins.h"
#include "w24m_g1_standins.h"
#include "runtime/fixes.h"
#include "w19l_callbackprobe.h"

#include "drawing/drawing.h"
#include "event/eventclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/versionclass.h"
#include "housetype/housetypeclass.h"
#include "graphics/surface.h"
#include "ipx/commbufferclass.h"
#include "ipx/connectionclass.h"
#include "ipx/modemlobby.h"
#include "ipx/nullmodemclass.h"
#include "ipx/nullmodemdialogs.h"
#include "lobby/modemdialogs.h"
#include "messagelist/messagelistclass.h"
#include "platform/comm.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "rules/rulesclass.h"
#include "scenario/previewclass.h"
#include "scenario/scenarioclass.h"
#include "serial/winmodemclass.h"
#include "session/multimission.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "ui/wwmessagebox.h"
#include "wol/options.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <functional>
#include <initializer_list>
#include <map>
#include <set>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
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

using V = std::vector<std::string>;
V Log;   // dialogs made and ended, list lines, buttons enabled
V Texts; // "control text" sent with 0x4B2

void Show(char const * what, V const & got)
{
	std::printf("  %s:", what);
	for (std::string const & line : got) {
		std::printf(" [%s]", line.c_str());
	}
	std::printf("\n");
}

void Check_Is(char const * what, V const & got, V const & expected)
{
	if (got != expected) {
		Check(what, false);
		Show("got", got);
		Show("expected", expected);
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

std::string Load(char const * label, char const * file, int line)
{
	return Narrow(StringTable::LoadString(label, nullptr, file, line));
}

char const * const Host = "D:\\ra2mdpost\\ModemHst.cpp";
char const * const Guest = "D:\\ra2mdpost\\ModemGst.cpp";

V Ok_Box(std::string const & text, std::string const & ok)
{
	return V{"1456 " + text, "1454 " + ok};
}

// --- the windows ---------------------------------------------------------------

char dialogTemplate = 0;
char statusWindow = 0;
char boxWindow = 0;
char gameWindow = 0;
char setupWindow = 0;
void * const Dialog = &setupWindow;
unsigned lastTemplate = 0;
std::intptr_t statusValue = 0;
std::intptr_t boxValue = 0;
std::deque<unsigned> Presses;

int IdOf(void * window)
{
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(window) & 0xFFFF);
}

std::set<int> Missing;                       // setup controls GetDlgItem does not find
std::map<int, std::intptr_t> Selected;       // CB_GETCURSEL per combo
std::map<int, std::map<int, std::intptr_t>> ItemData;
std::map<int, std::intptr_t> Positions;      // TBM_GETPOS per trackbar
std::map<int, std::intptr_t> States;         // BM_GETCHECK per box
std::u16string NameText;                     // the name box's text (0x4B3)
bool InListAdd = false;
// With Recording on, what is sent to the setup controls (but the chat
// list) is kept as "id message wParam lParam" (hexadecimal but wParam;
// the text for 0x4B2, 0x4C1 and 0x4C2); a combo counts the items added
// with 0x4C2 (CB_GETCOUNT answers it) and keeps CB_SETITEMDATA.
bool Recording = false;
V Sends;
std::map<int, int> Counts;

void Install()
{
	Platform::FindResourceHandler = [](void *, char const * name, char const *) -> void * {
		lastTemplate = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(name) & 0xFFFF);
		return &dialogTemplate;
	};
	Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
	Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };
	Platform::CreateDialogIndirectHandler = [](void *, void const *, void *, Platform::DialogProc,
		std::intptr_t) -> void * {
		Log.push_back("dialog " + std::to_string(lastTemplate));
		return lastTemplate == 0xF0 ? static_cast<void *>(&statusWindow) : static_cast<void *>(&boxWindow);
	};
	Platform::SetWindowLongHandler = [](void * window, int index, std::intptr_t value) -> std::intptr_t {
		if (index == 8) {
			(window == &boxWindow ? boxValue : statusValue) = value;
		}
		return 0;
	};
	Platform::WindowLongHandler = [](void * window, int index) -> std::intptr_t {
		return index != 8 ? 0 : window == &boxWindow ? boxValue : statusValue;
	};
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		if (dialog == Dialog && Missing.count(id) != 0) {
			return nullptr;
		}
		return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000u + static_cast<unsigned>(id)
			+ (dialog == &boxWindow ? 0x100000u : 0u)));
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		int const id = IdOf(window);
		if (Recording && reinterpret_cast<std::uintptr_t>(window) >> 16 == 1 && id != 0x53F) {
			char head[64];
			std::snprintf(head, sizeof head, "%X %X %d ", static_cast<unsigned>(id), message,
				static_cast<int>(static_cast<std::intptr_t>(wParam)));
			bool const text = message == 0x4B2 || message == 0x4C1 || message == 0x4C2;
			char tail[32];
			std::snprintf(tail, sizeof tail, "%X", static_cast<unsigned>(lParam));
			Sends.push_back(head + (text ? Narrow(reinterpret_cast<WideChar const *>(lParam)) : std::string(tail)));
			if (message == 0x4C2) {
				return Counts[id]++;
			}
			if (message == 0x146) {
				return Counts[id];
			}
			if (message == 0x151) {
				ItemData[id][static_cast<int>(wParam)] = lParam;
				return 0;
			}
		}
		if (message == 0x4B2) {
			Texts.push_back(std::to_string(id) + " " + Narrow(reinterpret_cast<WideChar const *>(lParam)));
			return 1;
		}
		if (id == 0x53F) {
			if (message == 0x49D) {
				InListAdd = lParam == 1;
			} else if (InListAdd && message == 0x4CD) {
				Log.push_back("list " + Narrow(reinterpret_cast<WideChar const *>(lParam)));
			} else if (InListAdd && message == 0x498) {
				Log.back() += " colour " + std::to_string(lParam);
			}
			// An item taller than the box: no whole row (w24m_g1_standins.h).
			return InListAdd && message == 0x1A1 ? 1000 : 0;
		}
		switch (message) {
		case 0x147:
			return Selected.count(id) != 0 ? Selected[id] : -1;
		case 0x150:
			return ItemData[id][static_cast<int>(wParam)];
		case 0x400:
			return Positions[id];
		case 0xF0:
			return States[id];
		case 0x4B3: {
			WideChar * const out = reinterpret_cast<WideChar *>(lParam);
			std::size_t i = 0;
			for (; i < NameText.size(); ++i) {
				out[i] = NameText[i];
			}
			out[i] = 0;
			return static_cast<std::intptr_t>(i);
		}
		default:
			return 0;
		}
	};
	Platform::ShowWindowHandler = [](void *, int) { return 0; };
	Platform::ForegroundWindowHandler = [](void *) { return 1; };
	Platform::DestroyWindowHandler = [](void * gone) {
		Log.push_back(gone == &statusWindow ? "end status" : gone == &boxWindow ? "end box" : "end?");
		if (gone == &boxWindow) {
			boxValue = 0;
		}
		return 1;
	};
	Platform::FocusHandler = [](void *) -> void * { return nullptr; };
	Platform::EnableWindowHandler = [](void * window, int enable) {
		Log.push_back("enable " + std::to_string(IdOf(window)) + " " + std::to_string(enable));
		return 0;
	};
	Platform::ClientRectHandler = [](void *, LTRBStruct *) { return 0; };
	// The chat list's rectangle (List_Add_Text fits the line into it).
	Platform::WindowRectHandler = [](void *, LTRBStruct * rect) {
		*rect = LTRBStruct{0, 0, 600, 200};
		return 1;
	};
	Platform::SystemMetricsHandler = [](int index) { return index == 0x10 ? 640 : 480; };
}

// --- the clock and the callback ------------------------------------------------

int Step = 0;          // ticks the game's callback moves the stopwatch on
int Callbacks = 0;     // how many times it ran
std::function<void()> Extra;

void At(int ticks)
{
	TickStopwatch::Instance.Started = -1;
	TickStopwatch::Instance.Accumulated = ticks;
}

int Now()
{
	return TickStopwatch::Instance.Value();
}

void On_Callback()
{
	++Callbacks;
	TickStopwatch::Instance.Accumulated += Step;
	if (boxValue != 0 && !Presses.empty()) {
		unsigned const button = Presses.front();
		Presses.pop_front();
		WWMessageBox::DialogProc(&boxWindow, 0x111, button, 0);
	}
	if (Extra) {
		Extra();
	}
}

// --- the modem's connection ------------------------------------------------------

struct Recorder : ConnectionClass
{
	using ConnectionClass::ConnectionClass;
	std::vector<std::vector<unsigned char>> Packets;
	std::vector<int> Acks;
	std::deque<std::vector<unsigned char>> Replies;
	int Send_Packet(void const * buf, int buflen, int ack_req, unsigned char) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buf);
		Packets.emplace_back(bytes, bytes + buflen);
		Acks.push_back(ack_req);
		return 1;
	}
	int Get_Packet(void * buf, int * buflen) override
	{
		if (Replies.empty()) {
			return 0;
		}
		std::vector<unsigned char> const reply = Replies.front();
		Replies.pop_front();
		std::memcpy(buf, reply.data(), reply.size());
		*buflen = static_cast<int>(reply.size());
		return 1;
	}
};

Recorder * Link = nullptr;

unsigned U32(std::vector<unsigned char> const & p, int at)
{
	unsigned value = 0;
	std::memcpy(&value, p.data() + at, 4);
	return value;
}

std::string Text(std::vector<unsigned char> const & p, int at)
{
	return std::string(reinterpret_cast<char const *>(p.data() + at));
}

// Every byte of `p` outside the listed ranges is zero.
bool ZeroElsewhere(std::vector<unsigned char> const & p, std::vector<std::pair<int, int>> const & used)
{
	for (int i = 0; i < static_cast<int>(p.size()); ++i) {
		bool inside = false;
		for (auto const & range : used) {
			inside = inside || (i >= range.first && i < range.first + range.second);
		}
		if (!inside && p[i] != 0) {
			std::printf("  byte +0x%X is 0x%X\n", i, p[i]);
			return false;
		}
	}
	return true;
}

std::vector<unsigned char> Packet(ModemPacketType const & packet)
{
	unsigned char const * const bytes = reinterpret_cast<unsigned char const *>(&packet);
	return std::vector<unsigned char>(bytes, bytes + sizeof packet);
}

std::vector<unsigned char> Command(int command, int stamp = 0)
{
	ModemPacketType packet;
	packet.Command = command;
	packet.Stamp = static_cast<unsigned char>(stamp);
	return Packet(packet);
}

void Queued(int count)
{
	Link->Queue->SendQueued = count;
}

void Clear_Nodes()
{
	for (int i = 0; i < NodeNameType::Array.Count; ++i) {
		delete NodeNameType::Array.Items[i];
	}
	NodeNameType::Array.Clear();
}

void Fresh()
{
	for (UI::DialogStackEntry & entry : UI::DialogStack) {
		entry = UI::DialogStackEntry{};
	}
	UI::DialogCount = 0;
	UI::TopDialog = nullptr;
	UI::TopDialogValue = 0;
	UI::ModelessDialogs.Clear();
	Log.clear();
	Texts.clear();
	Presses.clear();
	statusValue = 0;
	boxValue = 0;
	Step = 0;
	Callbacks = 0;
	Extra = nullptr;
	Missing.clear();
	Selected.clear();
	ItemData.clear();
	Positions.clear();
	States.clear();
	NameText.clear();
	Link->Packets.clear();
	Link->Acks.clear();
	Link->Replies.clear();
	Queued(0);
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 0;
	session.Config = GameOptionsType{};
	session.unknown_28F8 = 0x2A;
	session.PlayerColor = 3;
	session.idxSide = 1;
	std::strcpy(session.Handle, "Hostess");
	Clear_Nodes();
	At(1000);
}

// --- 0x5C60D0 ------------------------------------------------------------------

void TestOkCancel()
{
	Fresh();
	char const * const file = "D:\\ra2mdpost\\MPLayer.CPP";
	Presses = {0x5AE};
	Check("ok/cancel: OK", MPLayer::OK_Cancel_Box(u"Proceed?"));
	Check_Is("ok/cancel: the box", Texts,
		V{"1456 Proceed?", "1454 " + Load("TXT_OK", file, 0x6C), "2 " + Load("TXT_CANCEL", file, 0x6C)});
	Check_Is("ok/cancel: the two-button box", Log, V{"dialog 288", "end box"});
	Fresh();
	Presses = {2};
	Check("ok/cancel: Cancel", !MPLayer::OK_Cancel_Box(u"Proceed?"));
}

// --- 0x5BAB00, 0x5B6F30 ----------------------------------------------------------

void TestSignOff()
{
	for (int side = 0; side < 2; ++side) {
		bool const host = side == 0;
		std::string const who = host ? "host" : "guest";
		auto sign_off = [host] {
			if (host) {
				ModemHost::Sign_Off();
			} else {
				ModemGuest::Sign_Off();
			}
		};
		// The answer comes on the first turn: no callback.
		Fresh();
		SessionClass::Instance.PlayerColor = 0x105; // its low byte goes
		Queued(1);
		Link->Replies.push_back(Command(0x66, 0x2A));
		sign_off();
		Check((who + " sign-off: one packet, acknowledged").c_str(), Link->Packets.size() == 1 && Link->Acks[0] == 1);
		if (Link->Packets.size() == 1) {
			std::vector<unsigned char> const & p = Link->Packets[0];
			Check((who + " sign-off: the packet").c_str(), U32(p, 0) == 0x66 && p[0x18] == 0x2A && p[0x1D] == 5
				&& ZeroElsewhere(p, {{0, 1}, {0x18, 1}, {0x1D, 1}}));
		}
		Check((who + " sign-off: answered at once").c_str(), Callbacks == 0);
		Check_Is((who + " sign-off: the status").c_str(), Texts,
			V{"1456 " + Load("TXT_SIGNING_OFF", host ? Host : Guest, host ? 0x95E : 0x693)});
		Check_Is((who + " sign-off: the dialog").c_str(), Log, V{"dialog 240", "end status"});
		// Another command and a stamp whose low byte matches a longer word:
		// no answer; 300 ticks (100 a turn: three turns).
		Fresh();
		SessionClass::Instance.unknown_28F8 = 0x12A;
		Step = 100;
		Queued(1);
		Link->Replies.push_back(Command(0x65, 0x2A));
		Link->Replies.push_back(Command(0x66, 0x2A));
		sign_off();
		Check((who + " sign-off: 300 ticks").c_str(), Callbacks == 3 && Link->Replies.empty());
		// 299 ticks are not enough.
		Fresh();
		Step = 299;
		Queued(1);
		sign_off();
		Check((who + " sign-off: 299 then 598").c_str(), Callbacks == 2);
		// Nothing waits: no turn.
		Fresh();
		Link->Replies.push_back(Command(0x66, 0x2A));
		sign_off();
		Check((who + " sign-off: nothing waits").c_str(), Callbacks == 0 && Link->Replies.size() == 1
			&& Log == V({"dialog 240", "end status"}));
	}
}

// --- 0x5B5EF0 --------------------------------------------------------------------

void TestGuestProcess()
{
	Fresh();
	ModemGuest guest;
	guest.Window = Dialog;
	guest.OptionsChanged = true;
	guest.OptionsSentAt = 980;
	guest.HeartbeatAt = 960;
	At(1010);
	guest.Process(false);
	// 30 ticks: the options not yet; the heartbeat (50 ticks).
	Check("guest process: the heartbeat", Link->Packets.size() == 1 && Link->Acks[0] == 0 && guest.HeartbeatAt == 1010
		&& guest.OptionsChanged && guest.OptionsSentAt == 980);
	if (Link->Packets.size() == 1) {
		std::vector<unsigned char> const & p = Link->Packets[0];
		Check("guest heartbeat: command, stamp, response time", U32(p, 0) == 0x69 && p[0x18] == 0x2A
			&& U32(p, 0x9A) == NullModemClass::Instance.Response_Time()
			&& ZeroElsewhere(p, {{0, 1}, {0x18, 1}, {0x9A, 4}}));
	}
	Link->Packets.clear();
	At(1011);
	guest.Process(false);
	Check("guest process: 31 ticks, the options", Link->Packets.size() == 1 && U32(Link->Packets[0], 0) == 0x65
		&& !guest.OptionsChanged && guest.OptionsSentAt == 1011);
	Link->Packets.clear();
	At(1050);
	guest.Process(false);
	Check("guest process: 40 ticks, nothing", Link->Packets.empty());
	guest.Process(true);
	Check("guest process: forced", Link->Packets.size() == 1 && U32(Link->Packets[0], 0) == 0x65
		&& guest.OptionsSentAt == 1050);
	Link->Packets.clear();
	At(1051);
	guest.Process(false);
	Check("guest process: 41 ticks, the heartbeat", Link->Packets.size() == 1 && U32(Link->Packets[0], 0) == 0x69);
}

// --- 0x5B67F0 --------------------------------------------------------------------

// The setup and a packet that agrees with it.
ModemPacketType Agreeing()
{
	SessionClass & session = SessionClass::Instance;
	GameOptionsType & config = session.Config;
	config.Bases = true;
	config.MCVRedeploy = true;
	config.HarvesterTruce = false;
	config.BridgeDestruction = true;
	config.Crates = false;
	config.FogOfWar = true;
	config.AIPlayers = 2;
	config.AIDifficulty = 1;
	Unsorted::TechLevel = 7;
	config.Money = 10000;
	config.UnitCount = 5;
	Unsorted::Seed = 0x5EED;
	EventClass::SpecialFlags = 0xC0;
	config.GameSpeed = 4;
	config.ShortGame = true;
	config.SWAllowed = false;
	config.BuildOffAlly = true;
	config.MultiEngineer = false;
	config.MapDescription[0] = u'D';
	config.MapDescription[1] = 0;
	std::strcpy(session.ScenarioFilename, "Duel.map");
	std::strcpy(session.unknown_8AA, "Digest");
	session.unknown_8CC = 1234;
	session.unknown_8D0 = false;
	ModemPacketType packet;
	packet.Command = 0x65;
	packet.Flags1 = 1u | 2u;                     // Bases, BridgeDestruction
	packet.Flags2 = 4u | 8u | 0x10u | 0x40u;     // MCVRedeploy, FogOfWar, ShortGame, BuildOffAlly
	packet.AIPlayers = 2;
	packet.AIDifficulty = 1;
	packet.TechLevel = 7;
	packet.Money = 10000;
	packet.UnitCount = 5;
	packet.Seed = 0x5EED;
	packet.SpecialFlags = 0x80000C0; // bit 27: not compared
	packet.GameSpeed = 4;
	packet.FileSize = 1234;
	std::strcpy(packet.FileName, "DUEL.MAP");
	std::strcpy(packet.Digest, "Digest");
	return packet;
}

void TestReadOptions()
{
	Fresh();
	SessionClass & session = SessionClass::Instance;
	GameOptionsType & config = session.Config;
	ModemGuest guest;
	ModemPacketType packet = Agreeing();
	ScenarioClass::Instance->SpecialFlags = 0x400 | 0x10;
	session.Config.AlliesAllowed = false;
	ModemLobby::Preview = new PreviewClass;
	Check("read options: the same", !guest.Read_Options(packet));
	Check("read options: the same, nothing written", EventClass::SpecialFlags == 0xC0
		&& ScenarioClass::Instance->SpecialFlags == 0x410 && !config.AlliesAllowed && ModemLobby::Preview != nullptr);
	// The digest is compared with case here.
	std::strcpy(packet.Digest, "DIGEST");
	GameOptionsClass::Instance.GameSpeed = 0;
	Check("read options: the digest's case", guest.Read_Options(packet));
	Check("read options: written", EventClass::SpecialFlags == (0x80000C0u | 0xC0u)
		&& GameOptionsClass::Instance.GameSpeed == 4 && ScenarioClass::Instance->SpecialFlags == 0x10
		&& config.AlliesAllowed);
	// The map's name and digest compare without case here, the size and
	// TournamentMap agree and there is a description: the map stays.
	Check("read options: the map kept", std::string(session.ScenarioFilename) == "Duel.map"
		&& std::string(session.unknown_8AA) == "Digest" && ModemLobby::Preview != nullptr
		&& config.MapDescription[0] == u'D');

	// Every option taken.
	Fresh();
	packet = Agreeing();
	packet.Flags1 = 4u;                       // Crates
	packet.Flags2 = 2u | 0x20u | 0x80u;       // HarvesterTruce, SWAllowed, MultiEngineer
	packet.AIPlayers = 3;
	packet.AIDifficulty = 2;
	packet.TechLevel = 9;
	packet.Money = 5000;
	packet.UnitCount = 8;
	packet.Seed = 77;
	packet.SpecialFlags = 0x1000;
	packet.GameSpeed = 1;
	Check("read options: changed", guest.Read_Options(packet));
	Check("read options: the flags", !config.Bases && !config.MCVRedeploy && config.HarvesterTruce
		&& !config.BridgeDestruction && config.Crates && !config.FogOfWar && !config.ShortGame && config.SWAllowed
		&& !config.BuildOffAlly && config.MultiEngineer);
	Check("read options: the numbers", config.AIPlayers == 3 && config.AIDifficulty == 2 && Unsorted::TechLevel == 9
		&& config.Money == 5000 && config.UnitCount == 8 && Unsorted::Seed == 77 && config.GameSpeed == 1
		&& EventClass::SpecialFlags == 0x10C0 && GameOptionsClass::Instance.GameSpeed == 1);
	// Only bits 19 and up differ: the same.
	Fresh();
	packet = Agreeing();
	packet.SpecialFlags = 0x800C0;
	Check("read options: bit 19 not compared", !guest.Read_Options(packet));
	packet.SpecialFlags = 0x400C0;
	Check("read options: bit 18 compared", guest.Read_Options(packet));

	// A new map: the setup's map of that name gives the description; the
	// preview is deleted.
	Fresh();
	packet = Agreeing();
	::MultiMission * const other = new ::MultiMission;
	std::strcpy(other->FileName, "other.map");
	for (char const * c = "Other map"; *c != 0; ++c) {
		other->Description[c - "Other map"] = static_cast<WideChar>(*c);
	}
	::MultiMission * const random = new ::MultiMission;
	std::strcpy(random->FileName, "randmap.sed");
	random->Description[0] = u'R';
	session.MultiMission.AddItem(random);
	session.MultiMission.AddItem(other);
	std::strcpy(packet.FileName, "OTHER.MAP");
	std::strcpy(packet.Digest, "NewDigest");
	packet.FileSize = 99;
	packet.Flags1 |= 0x10; // TournamentMap
	packet.Description[0] = u'P';
	ModemLobby::Preview = new PreviewClass;
	Check("read options: a new map", guest.Read_Options(packet));
	Check("read options: the new map taken", std::string(session.ScenarioFilename) == "OTHER.MAP"
		&& std::string(session.unknown_8AA) == "NewDigest" && session.unknown_8CC == 99 && session.unknown_8D0
		&& Narrow(reinterpret_cast<WideChar const *>(config.MapDescription)) == "Other map"
		&& ModemLobby::Preview == nullptr);
	// The random map with TournamentMap: the packet's description.
	Fresh();
	packet = Agreeing();
	std::strcpy(packet.FileName, "RandMap.Sed");
	packet.Flags1 |= 0x10;
	packet.Description[0] = u'P';
	packet.Description[1] = u'k';
	Check("read options: the random map", guest.Read_Options(packet));
	Check("read options: the packet's description", Narrow(reinterpret_cast<WideChar const *>(config.MapDescription))
		== "Pk");
	// Without TournamentMap the setup's random map (its name compared
	// without case) gives it.
	Fresh();
	packet = Agreeing();
	std::strcpy(packet.FileName, "RandMap.Sed");
	packet.Description[0] = u'P';
	Check("read options: the random map, no tournament", guest.Read_Options(packet)
		&& Narrow(reinterpret_cast<WideChar const *>(config.MapDescription)) == "R");
	// An unknown map: the packet's description. Only the description
	// missing is enough to take the map.
	Fresh();
	packet = Agreeing();
	packet.Description[0] = u'Q';
	packet.Money = 1;
	config.MapDescription[0] = 0;
	Check("read options: no description", guest.Read_Options(packet)
		&& Narrow(reinterpret_cast<WideChar const *>(config.MapDescription)) == "Q");
	// A description filling the packet's 0x2C characters: the executable's
	// wcscpy reads on into Money and writes past MapDescription; FIX
	// ModemDescriptionBound cuts it to the field's 44.
	if constexpr (Fixes::Enabled) {
		Fresh();
		packet = Agreeing();
		for (int i = 0; i < 0x2C; ++i) {
			packet.Description[i] = u'x';
		}
		packet.FileSize = 1;
		Check("read options: a full description (fix)", guest.Read_Options(packet)
			&& Narrow(reinterpret_cast<WideChar const *>(config.MapDescription)) == std::string(0x2C, 'x'));
	}
	for (int i = 0; i < session.MultiMission.Count; ++i) {
		delete session.MultiMission.Items[i];
	}
	session.MultiMission.Clear();
}

// --- 0x5B7090 --------------------------------------------------------------------

std::string Node_Name(NodeNameType const * node)
{
	WideChar name[20];
	std::memcpy(name, node->Name, sizeof name);
	return Narrow(name);
}

void TestGuestStart()
{
	Fresh();
	SessionClass & session = SessionClass::Instance;
	ModemGuest guest;
	guest.Window = Dialog;
	Check("guest start: cancelled", !guest.Start_Game(true) && NodeNameType::Array.Count == 0 && Callbacks == 0);

	Fresh();
	NameText = u"Ann";
	Selected[0x405] = 4;
	Selected[0x667] = 2;
	ItemData[0x667][2] = 6;
	std::memcpy(guest.HostName, u"Bob", 8);
	guest.HostColor = 2;
	guest.HostCountry = 9;
	session.Config.ScenarioIndex = 3;
	session.Config.BridgeDestruction = true;
	session.Config.HarvesterTruce = true;
	session.InLobby = true;
	session.MPlayerCount = 7;
	session.CommProtocol = 0;
	Unsorted::CurrentFrame = 55;
	EventClass::SpecialFlags = 0x8800 ^ 0xFFFFFFFF; // the two bits clear, every other set
	Step = 20;
	Check("guest start", guest.Start_Game(false));
	Check("guest start: the players", NodeNameType::Array.Count == 2 && session.MPlayerCount == 2);
	if (NodeNameType::Array.Count == 2) {
		NodeNameType const * const self = NodeNameType::Array.Items[0];
		NodeNameType const * const host = NodeNameType::Array.Items[1];
		Check("guest start: this player", Node_Name(self) == "Ann" && self->Country == 6 && self->Color == 4
			&& self->Time == -1);
		Check("guest start: the host", Node_Name(host) == "Bob" && host->Country == 9 && host->Color == 2
			&& host->Time == -1);
	}
	// Nothing waits: 60 ticks, 20 a turn.
	Check("guest start: 60 ticks", Callbacks == 3);
	Check("guest start: the setup", !session.InLobby && ScenarioClass::Instance->TechLevel == 3
		&& Unsorted::CurrentFrame == 0 && session.CommProtocol == 2 && EventClass::SpecialFlags == 0xFFFFFFFFu);
	Check_Is("guest start: the status", Texts, V{"1456 " + Load("TXT_SENDING_GO_ACK", Guest, 0x6F3)});
	Check_Is("guest start: the dialog", Log, V{"dialog 240", "end status"});
	// The flags without the two bits: cleared; packets waiting: 1,800 ticks.
	Fresh();
	session.Config.BridgeDestruction = false;
	session.Config.HarvesterTruce = false;
	EventClass::SpecialFlags = 0x8800;
	Queued(1);
	Step = 600;
	Check("guest start: again", guest.Start_Game(false));
	Check("guest start: 1,800 ticks", Callbacks == 3 && EventClass::SpecialFlags == 0xC0
		&& Link->Queue->SendQueued == 0);
	Fresh();
	Queued(1);
	Step = 599;
	guest.Start_Game(false);
	Check("guest start: 599 a turn, four turns", Callbacks == 4);
}

// --- 0x5BA060 --------------------------------------------------------------------

void TestHandleMessage()
{
	Fresh();
	SessionClass & session = SessionClass::Instance;
	ModemHost host;
	host.Window = Dialog;
	host.HeardAt = 0;
	host.Timeout = 0;
	host.RulesCRC = 0x11;
	host.ArtCRC = 0x22;
	host.AICRC = 0x33;
	// No packet, heard 1,200 ticks ago: not yet.
	host.HeardAt = 1000;
	host.Timeout = 0x4B0;
	At(1000 + 0x4B0);
	Check("message: none", !host.Handle_Message(false) && Texts.empty());
	At(1000 + 0x4B1);
	Presses = {0x5AE};
	Check("message: timed out", host.Handle_Message(false));
	Check_Is("message: timed out, the box", Texts,
		Ok_Box(Load("TXT_SYSTEM_NOT_RESPONDING", Host, 0x895), Load("TXT_OK", Host, 0x895)));
	Fresh();
	At(1000 + 0x4B1);
	Check("message: timed out, quiet", host.Handle_Message(true) && Texts.empty());

	// Our own packet back.
	Fresh();
	host.Timeout = 5;
	Link->Replies.push_back(Command(0x65, 0x2A));
	Presses = {0x5AE};
	Check("message: our own", host.Handle_Message(false) && host.HeardAt == 1000 && host.Timeout == 0x4B0);
	Check_Is("message: our own, the box", Texts,
		Ok_Box(Load("TXT_SYSTEM_NOT_RESPONDING", Host, 0x7E2), Load("TXT_OK", Host, 0x7E2)));
	Fresh();
	Link->Replies.push_back(Command(0x6C, 0x2A));
	Check("message: our own, quiet", host.Handle_Message(true) && Texts.empty());
	// A chat line (0x68) with the stamp is not ours.
	Fresh();
	Link->Replies.push_back(Command(0x68, 0x2A));
	Check("message: a chat line is not ours", !host.Handle_Message(true));

	// The guest's options.
	VersionClass & version = VersionClass::Instance;
	ModemPacketType options;
	options.Command = 0x65;
	std::strcpy(options.Name, "Guesty");
	options.Stamp = 7;
	options.Side = 4;
	options.Color = 0xFE; // -2 as a signed byte
	options.RulesCRC = 0x11;
	options.ArtCRC = 0x22;
	options.AICRC = 0x33;
	Fresh();
	version.Init_Clipping(); // 0x20000 .. 0x20000
	options.MinVersion = 0x10000;
	options.MaxVersion = 0x30000;
	Link->Replies.push_back(Packet(options));
	session.CommProtocol = 0;
	host.GuestJoined = false;
	Missing.insert(0x668); // the guest's line (Set_Guest, its own test's) left out
	Check("message: options accepted", !host.Handle_Message(true) && host.GuestJoined
		&& session.CommProtocol == VersionClass::Version_Protocol(0x20000) && host.GuestColor == -2
		&& host.GuestCountry == 4 && Narrow(host.GuestName) == "Guesty");
	struct Failure
	{
		unsigned Min;
		unsigned Max;
		unsigned Art;
		char const * Label;
		int Line;
	};
	for (Failure const & failure : {Failure{0x30000, 0x40000, 0x22, "TXT_YOURGAME_OUTDATED", 0x814},
			 Failure{0x1000, 0x10000, 0x22, "TXT_DESTGAME_OUTDATED", 0x80B},
			 Failure{0x10000, 0x30000, 0x23, "TXT_MISMATCH", 0x851}}) {
		Fresh();
		version.Init_Clipping();
		host.GuestJoined = false;
		host.HeardAt = 0;
		options.MinVersion = failure.Min;
		options.MaxVersion = failure.Max;
		options.ArtCRC = failure.Art;
		Link->Replies.push_back(Packet(options));
		Presses = {0x5AE};
		std::string const what = std::string("message: ") + failure.Label;
		Check(what.c_str(), host.Handle_Message(false) && !host.GuestJoined && host.HeardAt == 1000);
		Check_Is((what + ", the box").c_str(), Texts, Ok_Box(Load(failure.Label, Host, failure.Line),
			Load("TXT_OK", Host, failure.Line)));
	}
	options.ArtCRC = 0x22;
	version.Init_Clipping();

	// The guest signs off: 60 ticks, the box.
	Fresh();
	Step = 30;
	Link->Replies.push_back(Command(0x66, 1));
	Presses = {0x5AE};
	Check("message: signed off", host.Handle_Message(false) && host.HeardAt == Now());
	Check("message: signed off, 60 ticks", Now() >= 1060);
	Check_Is("message: signed off, the box", V(Texts.end() - 2, Texts.end()),
		Ok_Box(Load("TXT_USER_SIGNED_OFF", Host, 0x7F6), Load("TXT_OK", Host, 0x7F6)));
	Fresh();
	Step = 30;
	Link->Replies.push_back(Command(0x66, 1));
	Check("message: signed off, quiet", host.Handle_Message(true) && Callbacks == 2 && Texts.empty());

	// A chat line.
	Fresh();
	ModemPacketType chat;
	chat.Command = 0x68;
	std::strcpy(chat.Name, "Guesty");
	std::vector<unsigned char> line = Packet(chat);
	line[0x18] = 5;
	for (int i = 0; i < 3; ++i) {
		line[0x19 + 2 * i] = static_cast<unsigned char>("hey"[i]);
	}
	Link->Replies.push_back(line);
	Check("message: a chat line", !host.Handle_Message(false));
	Check_Is("message: a chat line, shown", Log, V{"list [Guesty] hey colour " + std::to_string(0xE6D732)});
	Fresh();
	Missing.insert(0x53F);
	Link->Replies.push_back(line);
	Check("message: a chat line, no list", !host.Handle_Message(true) && Log.empty());

	// The heartbeat: the response time; before the guest joined the
	// options are marked.
	Fresh();
	ModemPacketType beat;
	beat.Command = 0x69;
	beat.ResponseTime = 77;
	host.GuestJoined = false;
	host.OptionsChanged = false;
	Link->Replies.push_back(Packet(beat));
	Check("message: heartbeat", !host.Handle_Message(true) && host.GuestResponseTime == 77 && host.OptionsChanged);
	host.GuestJoined = true;
	host.OptionsChanged = false;
	beat.ResponseTime = 78;
	Link->Replies.push_back(Packet(beat));
	Check("message: heartbeat, joined", !host.Handle_Message(true) && host.GuestResponseTime == 78
		&& !host.OptionsChanged);
	// Accepted: the OK button.
	Fresh();
	Link->Replies.push_back(Command(0x74));
	Check("message: accepted", !host.Handle_Message(true));
	Check_Is("message: accepted, OK enabled", Log, V{"enable 1 1"});
	// The preview asked for (not the random map: nothing sent).
	Fresh();
	std::strcpy(session.ScenarioFilename, "duel.map");
	host.HeardAt = 0;
	Link->Replies.push_back(Command(0x77));
	Check("message: preview", !host.Handle_Message(true) && host.HeardAt == 1000 && Link->Packets.empty());
	// Others: nothing, but heard.
	Fresh();
	host.HeardAt = 0;
	Link->Replies.push_back(Command(0x6A));
	Check("message: score screen", !host.Handle_Message(false) && host.HeardAt == 1000 && Texts.empty());
}

// --- 0x5BB290 --------------------------------------------------------------------

void TestSendPreview()
{
	Fresh();
	SessionClass & session = SessionClass::Instance;
	std::strcpy(session.ScenarioFilename, "duel.map");
	ModemHost::Send_Preview();
	Check("preview: not the random map", Link->Packets.empty());

	Fresh();
	std::strcpy(session.ScenarioFilename, "RANDMAP.SED");
	session.unknown_8E0 = 0;
	// A preview without a picture (null, 0 bytes); the executable calls
	// through a missing preview (a fault), which only FIX
	// ModemSendNoPreview takes as the same.
	ModemLobby::Preview = Fixes::Enabled ? nullptr : new PreviewClass;
	std::remove("Preview.bin");
	Link->Replies.push_back(Command(0x65));
	Link->Replies.push_back(Command(0x76));
	ModemHost::Send_Preview();
	delete ModemLobby::Preview;
	ModemLobby::Preview = nullptr;
	Check("preview: offered, sent", Link->Packets.size() == 3);
	if (Link->Packets.size() == 3) {
		Check("preview: the offer", U32(Link->Packets[0], 0) == 0x75 && Link->Acks[0] == 1
			&& ZeroElsewhere(Link->Packets[0], {{0, 1}}));
		Check("preview: the file", U32(Link->Packets[1], 0) == 0x6F && Text(Link->Packets[1], 0xA3) == "Preview.bin"
			&& U32(Link->Packets[1], 0x9E) == 4);
		Check("preview: its one chunk", U32(Link->Packets[2], 0) == 0x70);
	}
	// Two turns: the other packet, then the answer.
	Check("preview: two turns", Callbacks >= 2 && Link->Replies.empty());
	FILE * const file = std::fopen("Preview.bin", "rb");
	unsigned char bytes[8] = {};
	std::size_t const size = file != nullptr ? std::fread(bytes, 1, sizeof bytes, file) : 0;
	if (file != nullptr) {
		std::fclose(file);
	}
	Check("preview: Preview.bin (no picture: size 0)", size == 4 && U32(std::vector<unsigned char>(bytes, bytes + 4), 0) == 0);
	std::remove("Preview.bin");
}

// --- 0x5BAC60 --------------------------------------------------------------------

void TestHostStart()
{
	Fresh();
	SessionClass & session = SessionClass::Instance;
	ModemHost host;
	host.Window = Dialog;
	Check("host start: loaded game", !host.Start_Game(true) && NodeNameType::Array.Count == 0);

	::MultiMission * const map = new ::MultiMission;
	std::strcpy(map->FileName, "duel.map");
	session.MultiMission.AddItem(nullptr);
	session.MultiMission.AddItem(map);
	auto setup = [&](int protocol, int guestResponse) {
		Fresh();
		session.Config.ScenarioIndex = 1;
		session.Config.GameSpeed = 2;
		session.CommProtocol = protocol;
		session.PrecalcMaxAhead = 9;
		session.PrecalcDesiredFrameRate = 9;
		session.InLobby = true;
		session.Config.AlliesAllowed = false;
		Game::Network::FrameSendRate = 9;
		Game::Network::LatencyFudge = 9;
		std::memcpy(host.GuestName, u"Guesty", 14);
		host.GuestColor = 6;
		host.GuestCountry = 2;
		host.GuestResponseTime = guestResponse;
		ScenarioClass::Instance->SpecialFlags = 0x410;
		ScenarioClass::Instance->Difficulty1 = 0;
		ScenarioClass::Instance->Difficulty2 = 0;
		EventClass::SpecialFlags = 0;
		Step = 20;
	};
	setup(2, 100);
	Link->Replies.push_back(Command(0x72));
	Check("host start", host.Start_Game(false));
	Check("host start: the players", NodeNameType::Array.Count == 2 && session.MPlayerCount == 2);
	if (NodeNameType::Array.Count == 2) {
		NodeNameType const * const self = NodeNameType::Array.Items[0];
		NodeNameType const * const guest = NodeNameType::Array.Items[1];
		Check("host start: this player", Node_Name(self) == "Hostess" && self->Country == 1 && self->Color == 3
			&& self->Time == -1);
		Check("host start: the guest", Node_Name(guest) == "Guesty" && guest->Country == 2 && guest->Color == 6);
	}
	Check("host start: the go", Link->Packets.size() == 1 && Link->Acks[0] == 1);
	if (Link->Packets.size() == 1) {
		std::vector<unsigned char> const & p = Link->Packets[0];
		Check("host start: the go's bytes", U32(p, 0) == 0x67 && p[0x18] == 0x2A && U32(p, 0x9A) == 100
			&& ZeroElsewhere(p, {{0, 1}, {0x18, 1}, {0x9A, 4}}));
	}
	// 100 / 8 = 12, + 4, rounded down to fives: 15.
	Check("host start: the timing", Game::Network::MaxAhead == 15 && Game::Network::FrameSendRate == 5
		&& Game::Network::LatencyFudge == 0 && session.PrecalcMaxAhead == 0 && session.PrecalcDesiredFrameRate == 0
		&& GameOptionsClass::Instance.GameSpeed == 2);
	Check("host start: the scenario", std::string(ScenarioClass::Instance->FileName) == "duel.map"
		&& ScenarioClass::Instance->TechLevel == 1 && ScenarioClass::Instance->Difficulty1 == 1
		&& ScenarioClass::Instance->Difficulty2 == 1 && ScenarioClass::Instance->SpecialFlags == 0x10);
	Check("host start: the setup", !session.InLobby && session.CommProtocol == 2 && session.Config.AlliesAllowed
		&& EventClass::SpecialFlags == 0xC0 && Unsorted::CurrentFrame == 0);
	Check_Is("host start: the status", Texts,
		V{"1456 " + Load("TXT_SENDING_GO", Host, 0x9EC), "1456 " + Load("TXT_WAITING_GO", Host, 0x9FD)});
	Check_Is("host start: the dialog", Log, V{"dialog 240", "end status"});
	// 60 ticks (three turns), then one turn for the answer.
	Check("host start: four turns", Callbacks == 4);

	// The response times and MaxAhead.
	struct Timing
	{
		int Protocol;
		int Guest;
		unsigned Sent;
		int Ahead;
	};
	unsigned const own = NullModemClass::Instance.Response_Time();
	for (Timing const & timing : {Timing{2, 10000, own, 10}, Timing{2, 40, 40, 10}, Timing{2, 88, 88, 15},
			 Timing{1, 100, 100, 12}, Timing{1, 16, 16, 5}, Timing{1, 48, 48, 6}}) {
		setup(timing.Protocol, timing.Guest);
		Link->Replies.push_back(Command(0x72));
		host.Start_Game(false);
		std::string const what = "host start: timing " + std::to_string(timing.Protocol) + " "
			+ std::to_string(timing.Guest);
		Check(what.c_str(), !Link->Packets.empty() && U32(Link->Packets[0], 0x9A) == timing.Sent
			&& Game::Network::MaxAhead == timing.Ahead);
	}

	// The guest lacks the map: the box, false, the status left open.
	setup(2, 100);
	Link->Replies.push_back(Command(0x73));
	Presses = {0x5AE};
	host.HeardAt = 0;
	Check("host start: no map", !host.Start_Game(false) && host.HeardAt == Now() && session.InLobby);
	Check_Is("host start: no map, the box", V(Texts.end() - 2, Texts.end()),
		Ok_Box(Load("TXT_NO_EXPANSION_SCENARIO", Host, 0xA16), Load("TXT_CANCEL", Host, 0xA16)));
	Check_Is("host start: no map, the status left open", Log, V{"dialog 240", "dialog 206", "end box"});
	// The guest asks for the map (the file is not there: nothing sent).
	setup(2, 100);
	Link->Replies.push_back(Command(0x6E));
	Check("host start: the map asked for", host.Start_Game(false) && Link->Packets.size() == 1);
	// No answer: 1,200 ticks (20 a turn: 60 turns after the first three).
	setup(2, 100);
	Check("host start: no answer", host.Start_Game(false) && Callbacks == 3 + 60);
	// A node already there: not two.
	setup(2, 100);
	NodeNameType::Array.AddItem(new NodeNameType());
	Check("host start: three nodes", !host.Start_Game(false) && Link->Packets.empty());

	session.MultiMission.Clear();
	delete map;
}

// --- 0x5B8CE0 --------------------------------------------------------------------

std::string Formatted(WideChar const * format, int value, ...)
{
	WideChar out[0x100] = {};
	std::va_list args;
	va_start(args, value);
	Platform_Vswprintf(out, 0x100, format, args);
	va_end(args);
	return Narrow(out);
}

void TestHostReadDialog()
{
	Fresh();
	SessionClass & session = SessionClass::Instance;
	GameOptionsType & config = session.Config;
	FILE * const file = std::fopen("three.map", "wb");
	std::fputs("[Waypoints]\n0=100\n1=200\n2=300\n", file);
	std::fclose(file);
	::MultiMission * const map = new ::MultiMission;
	std::strcpy(map->FileName, "three.map");
	session.MultiMission.AddItem(map);
	config.ScenarioIndex = 0;
	ModemHost host;
	host.Window = Dialog;
	// Two computer players and two people: four, the map takes three.
	Positions[0x552] = 2;
	Presses = {0x5AE};
	Check("host read: too small", !host.ReadDialog() && config.AIPlayers == 0);
	WideChar const * const format = StringTable::LoadString("TXT_SCENARIO_TOO_SMALL", nullptr, Host, 0x2F7);
	Check_Is("host read: too small, the box", Texts,
		Ok_Box(Formatted(format, 0, 3), Load("TXT_OK", Host, 0x2F8)));
	// One computer player: three.
	Fresh();
	NameText = u"Hosty";
	Selected[0x405] = 5;
	Selected[0x667] = 1;
	ItemData[0x667][1] = 8;
	Positions = {{0x552, 1}, {0x669, 7}, {0x550, 6}, {0x402, 2500}, {0x529, 2}, {0x553, 2}};
	States = {{0x66B, 1}, {0x66A, 0}, {0x54C, 1}, {0x54D, 0}, {0x624, 1}, {0x596, 0}, {0x54E, 1}, {0x69A, 0},
		{0x69D, 1}, {0x551, 2}};
	config.Bases = true;
	config.MultiEngineer = true;
	Check("host read", host.ReadDialog() && Texts.empty());
	Check("host read: the player", std::string(session.Handle) == "Hosty" && session.PlayerColor == 5
		&& session.idxSide == 8);
	Check("host read: the bars", config.AIPlayers == 1 && config.UnitCount == 7 && Unsorted::TechLevel == 6
		&& config.Money == 2500 && config.GameSpeed == 4 && config.AIDifficulty == 2);
	// A state of 2 (indeterminate) is not checked.
	Check("host read: the boxes", config.MCVRedeploy && !config.Bases && config.Crates && !config.FogOfWar
		&& config.BridgeDestruction && !config.HarvesterTruce && config.ShortGame && !config.SWAllowed
		&& config.BuildOffAlly && !config.MultiEngineer);
	// Without the controls nothing changes (and without 0x552 two players
	// are enough).
	Fresh();
	Missing = {0x552, 0x5C1, 0x405, 0x667, 0x669, 0x550, 0x402, 0x529, 0x553, 0x66B, 0x66A, 0x54C, 0x54D, 0x624, 0x596,
		0x54E, 0x69A, 0x69D, 0x551};
	config.Money = 77;
	config.Bases = true;
	Unsorted::TechLevel = 3;
	Check("host read: no controls", host.ReadDialog() && config.Money == 77 && config.Bases
		&& Unsorted::TechLevel == 3 && std::string(session.Handle) == "Hostess" && session.PlayerColor == 3);
	session.MultiMission.Clear();
	delete map;
	std::remove("three.map");
}

// --- 0x5EFF70 --------------------------------------------------------------------

struct FakePort : WinModemClass
{
	int Answer = 0;
	int Serial_Port_Open(char const * port, int baud, int, int, int) override
	{
		Log.push_back(std::string("open ") + port + " " + std::to_string(baud));
		return Answer;
	}
};

void TestPortButtons()
{
	Fresh();
	SerialSettingsType & settings = SessionClass::Instance.SerialDefaults;
	FakePort * const port = new FakePort;
	WinModemClass * const lentPort = WinModemClass::Instance;
	WinModemClass::Instance = port;
	settings.Port = 0x2F8;
	settings.IRQ = 3;
	settings.Baud = 19200;
	NullModemDialogs::Enable_Port_Buttons(Dialog);
	Check_Is("port buttons: usable", Log, V{"open COM2 19200", "enable 1619 1", "enable 1620 1", "enable 1621 1"});
	Fresh();
	port->Answer = -1;
	NullModemDialogs::Enable_Port_Buttons(Dialog);
	Check_Is("port buttons: does not open", Log, V{"open COM2 19200", "enable 1619 0", "enable 1620 0", "enable 1621 0"});
	Fresh();
	port->Answer = 0;
	settings.Baud = -1;
	Missing.insert(0x654);
	NullModemDialogs::Enable_Port_Buttons(Dialog);
	Check_Is("port buttons: no baud, a button missing", Log, V{"enable 1619 0", "enable 1621 0"});
	Fresh();
	settings.Baud = 19200;
	settings.IRQ = -1;
	NullModemDialogs::Enable_Port_Buttons(Dialog);
	Check_Is("port buttons: no IRQ", Log, V{"enable 1619 0", "enable 1620 0", "enable 1621 0"});
	Fresh();
	settings.IRQ = 3;
	settings.Port = 0;
	NullModemDialogs::Enable_Port_Buttons(Dialog);
	Check_Is("port buttons: no port", Log, V{"enable 1619 0", "enable 1620 0", "enable 1621 0"});
	Fresh();
	settings.Port = 0x123; // not a port Detect_Port knows
	NullModemDialogs::Enable_Port_Buttons(Dialog);
	Check_Is("port buttons: unknown port", Log, V{"enable 1619 0", "enable 1620 0", "enable 1621 0"});
	WinModemClass::Instance = lentPort;
	delete port;
	settings = SerialSettingsType{};
}

// The connection's own window stand-in.
struct Target : BSurface
{
	Target() : BSurface(32, 20) {}
	bool Fill(unsigned) override { return true; }
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
};

// --- 0x5B4EE0 ------------------------------------------------------------------

std::string S(char const * format, ...)
{
	char line[160];
	va_list args;
	va_start(args, format);
	std::vsnprintf(line, sizeof line, format, args);
	va_end(args);
	return line;
}

void TestGuestInit()
{
	Fresh();
	SessionClass & session = SessionClass::Instance;
	GameOptionsType & config = session.Config;
	ModemGuest guest;
	guest.Window = Dialog;
	std::strcpy(session.Handle, "Ann");
	session.Color = 5;
	session.idxSide = 2;
	RulesClass & rules = *RulesClass::Instance;
	int const savedMax = rules.MaxMoney;
	rules.MinUnitCount = 1;
	rules.MaxUnitCount = 20;
	rules.MinMoney = 2500;
	rules.MaxMoney = 0x10000 + 10000; // only its low word reaches the range
	config.UnitCount = 7;
	Unsorted::TechLevel = 4;
	config.Money = 5000;
	config.AIPlayers = 2;
	config.GameSpeed = 2;
	config.AIDifficulty = 1;
	config.MCVRedeploy = true;
	config.ShortGame = true;
	config.BuildOffAlly = true;
	config.Crates = true;
	config.BridgeDestruction = true;
	config.MapDescription[0] = 'M';
	char const * const names[4] = {"Alpha", "Beta", "Gamma", "Delta"};
	static std::u16string wideNames[4];
	// The countries are left allocated (as other tests' stand-ins are).
	HouseTypeClass * houses[4];
	DynamicVectorClass<HouseTypeClass *> savedHouses;
	for (int i = 0; i < HouseTypeClass::Array.Count; ++i) {
		savedHouses.AddItem(HouseTypeClass::Array.Items[i]);
	}
	HouseTypeClass::Array.Clear();
	for (int i = 0; i < 4; ++i) {
		wideNames[i] = std::u16string(names[i], names[i] + std::strlen(names[i]));
		houses[i] = new HouseTypeClass();
		houses[i]->UIName = reinterpret_cast<WideChar const *>(wideNames[i].c_str());
		houses[i]->Multiplay = i != 1;
		HouseTypeClass::Array.AddItem(houses[i]);
	}
	VersionClass::Instance.MinClipVer = 5;
	VersionClass::Instance.MaxClipVer = 6;
	ModemLobby::Preview = new PreviewClass;
	std::strcpy(NullModemDialogs::ConnectText, "CONNECT 28800");
	Link->Queue->DelaySum = 90;
	Link->Queue->DelayCount = 3;
	Link->Queue->AverageResponseTime = 30;
	Link->Queue->MaxResponseTime = 40;
	session.InLobby = false;
	NodeNameType::Array.AddItem(new NodeNameType{});
	Counts.clear();
	Sends.clear();
	ItemData[0x667][-1] = -1; // CB_ERR for the item before the first (Find starts at -1)
	Recording = true;
	guest.InitDialog();
	Recording = false;
	V expected{"5C1 C5 19 0", "5C1 4B2 0 Ann", "405 14B 0 0"};
	char const * const colors[8] = {"TXT_GOLD", "TXT_RED", "TXT_BLUE", "TXT_GREEN", "TXT_ORANGE", "TXT_SKY_BLUE",
		"TXT_PURPLE", "TXT_PINK"};
	for (int i = 0; i < 8; ++i) {
		expected.push_back("405 4C1 -1 " + Load(colors[i], Guest, 0x118 + i));
	}
	unsigned const swatches[8] = {0x0DE2DD, 0x1919FF, 0xE2742A, 0x2ED13E, 0x19A0FF, 0xE6D732, 0xBD2895, 0xEB9AFF};
	for (int i = 0; i < 8; ++i) {
		expected.push_back(S("405 498 %d %X", i, swatches[i]));
	}
	for (char const * line : {"405 14E 5 0", "667 14B 0 0", "667 4C2 0 Alpha", "667 151 0 0", "667 4C2 0 Gamma",
			 "667 151 1 2", "667 4C2 0 Delta", "667 151 2 3", "667 146 0 0", "667 150 -1 0", "667 150 0 0",
			 "667 150 1 0", "667 14E 1 0", "669 406 1 140001", "669 405 1 7", "550 406 1 A0001", "550 405 1 4",
			 "402 406 1 271009C4", "402 405 1 1388", "552 406 1 60000", "552 405 1 2", "529 406 1 60000",
			 "529 405 1 4", "553 406 1 20000", "553 405 1 1", "66B F1 1 0", "66A F1 0 0", "54E F1 1 0",
			 "69A F1 0 0", "69D F1 1 0", "551 F1 0 0", "54C F1 1 0", "54D F1 0 0", "624 F1 1 0", "596 F1 0 0"}) {
		expected.push_back(line);
	}
	Check_Is("guest init: the controls", Sends, expected);
	Check("guest init: the colour", session.PlayerColor == 5);
	Check_Is("guest init: the connect message", Log, V{"list [CONNECT 28800]  colour " + std::to_string(0x40FFFF)});
	Check("guest init: the rest", VersionClass::Instance.MinClipVer == 0x20000
		&& VersionClass::Instance.MaxClipVer == 0x20000 && ModemLobby::Preview == nullptr
		&& NullModemDialogs::ConnectText[0] == 0 && Link->Queue->DelaySum == 0 && Link->Queue->DelayCount == 0
		&& Link->Queue->AverageResponseTime == 0 && Link->Queue->MaxResponseTime == 0 && session.InLobby
		&& NodeNameType::Array.Count == 0 && config.MapDescription[0] == 0);

	// No controls: nothing sent, the rest done; a connect message without
	// its end (all 80 bytes used) is cut at the 80th.
	Log.clear();
	Sends.clear();
	Counts.clear();
	for (int id : {0x5C1, 0x405, 0x667, 0x669, 0x550, 0x402, 0x552, 0x529, 0x553, 0x66B, 0x66A, 0x54E, 0x69A, 0x69D,
			 0x551, 0x54C, 0x54D, 0x624, 0x596, 0x53F}) {
		Missing.insert(id);
	}
	session.PlayerColor = 3;
	session.InLobby = false;
	std::memset(NullModemDialogs::ConnectText, 'y', sizeof NullModemDialogs::ConnectText);
	Recording = true;
	guest.InitDialog();
	Recording = false;
	Check("guest init: no controls", Sends.empty() && Log.empty() && session.PlayerColor == 3 && session.InLobby
		&& NullModemDialogs::ConnectText[0] == 0 && NullModemDialogs::ConnectText[0x4F] == 0
		&& NullModemDialogs::ConnectText[0x4E] == 'y');

	// No connect message: no chat line.
	Missing.clear();
	Recording = true;
	guest.InitDialog();
	Recording = false;
	Check("guest init: no connect message", Log.empty() && !Sends.empty());

	HouseTypeClass::Array.Clear();
	for (int i = 0; i < savedHouses.Count; ++i) {
		HouseTypeClass::Array.AddItem(savedHouses.Items[i]);
	}
	rules.MaxMoney = savedMax;
}

} // namespace

int main()
{
	mkdir("w22k_modem.d", 0755);
	if (chdir("w22k_modem.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	RulesClass::Instance = new RulesClass;
	ScenarioClass::Instance = new ScenarioClass;
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	Game::hWnd = &gameWindow;
	static RectangleStruct none{0, 0, 0, 0};
	OwnerDraw::MainScreenRect = &none;
	OwnerDraw::SideTopRect = &none;
	OwnerDraw::ButtonBackgroundRect = &none;
	OwnerDraw::SmallButtonAnimRect = &none;
	OwnerDraw::SideBottomRect = &none;
	OwnerDraw::LowerScreenRect = &none;
	OwnerDraw::ButtonBackgroundCount = 0;
	OwnerDraw::FrameLoaded = true;
	Target hidden;
	Surface * const savedHidden = DSurface::Hidden;
	DSurface::Hidden = &hidden;
	Game::IsActive = true;
	Install();
	CallBackProbe::Probe callback{[]() { On_Callback(); }};
	Link = new Recorder(4, 4, 700, 0x1234, 2, 3, 60, 0);
	Link->Init();
	NullModemClass & modem = NullModemClass::Instance;
	modem.Connection = Link;
	modem.Connected = 1;
	// The serial port object the game makes with the link
	// (NullModemClass::Init): the service reads it unchecked (FIX
	// NullModemServiceUnready). Over the default device it reads nothing.
	WinModemClass * const lentPort = new WinModemClass;
	WinModemClass::Instance = lentPort;

	TestOkCancel();
	TestSignOff();
	TestGuestProcess();
	TestReadOptions();
	TestGuestStart();
	TestHandleMessage();
	TestSendPreview();
	TestHostStart();
	TestHostReadDialog();
	TestPortButtons();
	TestGuestInit();

	Clear_Nodes();
	modem.Connected = 0;
	modem.Connection = nullptr;
	if (WinModemClass::Instance == lentPort) {
		WinModemClass::Instance = nullptr;
		delete lentPort;
	}
	delete Link;
	DSurface::Hidden = savedHidden;
	if (chdir("..") != 0) {
		std::printf("FAIL chdir back\n");
		return 1;
	}
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
