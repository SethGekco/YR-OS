// Wave 21b (middle range): the modem game's setup dialogs (ipx/modemlobby).
// The host's option handlers (the colour, the trackbars and the check
// boxes), the guest's line (Set_Guest), the periodic sends (Process), the
// options packet and the chat line; the guest's dialog read, side and
// colour handlers, the host's line (Set_Host), the guest's options packet
// and the chat display.
//
// Expected values by hand from the disassembly (the packets' byte offsets
// are checked directly in the sent bytes, not through ModemPacketType).
// The dialogs' controls are stand-ins: GetDlgItem answers 0x10000 + the id
// unless the id is listed as missing; the combos answer their selection and
// item data, the trackbars their position, the check boxes their state,
// the name box its text; what is sent (0x4B2 texts, 0x498 colours, 0x14E
// and 0xF1) is logged. The packets go through NullModemClass::Instance to
// a connection whose Send_Packet records them. The chat list (0x53F) is
// observed through the list-box stand-in (0x49D, 0x4CD, 0x498). The map's
// file is written in this test's own directory (w21m_modemlobby.d). The
// tick stopwatch stands (Started -1) at the times the test sets. Also the
// null-modem manager's stub NullModemClass::Change_Priority (0x5F3440).
// VERIFIES 0x5B9450
// VERIFIES 0x5B9550
// VERIFIES 0x5B9650
// VERIFIES 0x5B9680
// VERIFIES 0x5B96B0
// VERIFIES 0x5B96E0
// VERIFIES 0x5B9710
// VERIFIES 0x5B9750
// VERIFIES 0x5B9780
// VERIFIES 0x5B97C0
// VERIFIES 0x5B9830
// VERIFIES 0x5B9870
// VERIFIES 0x5B98B0
// VERIFIES 0x5B98F0
// VERIFIES 0x5B9930
// VERIFIES 0x5B99A0
// VERIFIES 0x5B99E0
// VERIFIES 0x5B9A20
// VERIFIES 0x5B9F30
// VERIFIES 0x5BA660
// VERIFIES 0x5BA970
// VERIFIES 0x5B56F0
// VERIFIES 0x5B5960
// VERIFIES 0x5B59B0
// VERIFIES 0x5B5AD0
// VERIFIES 0x5B6CD0
// VERIFIES 0x5B6EB0
// VERIFIES 0x5F3440
#include "w24m_g1_standins.h"
#include "event/eventclass.h"
#include "game/buildinfo.h"
#include "game/globals.h"
#include "game/versionclass.h"
#include "housetype/housetypeclass.h"
#include "ipx/connectionclass.h"
#include "ipx/modemlobby.h"
#include "ipx/nullmodemclass.h"
#include "messagelist/messagelistclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "session/multimission.h"
#include "session/sessionclass.h"
#include "wol/options.h"
#include "serial/winmodemclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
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

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; text != nullptr && *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

// --- the controls ------------------------------------------------------------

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

std::set<int> Missing;                       // ids GetDlgItem does not find
std::map<int, std::intptr_t> Selected;       // CB_GETCURSEL per combo
std::map<int, std::map<int, std::intptr_t>> ItemData; // CB_GETITEMDATA per combo and item
std::map<int, std::intptr_t> Positions;      // TBM_GETPOS per trackbar
std::map<int, std::intptr_t> States;         // BM_GETCHECK per box
std::u16string NameText;                     // what the name box 0x5C1 answers to 0x4B3
std::vector<std::string> Log;                // what the code sent
bool InListAdd = false;
std::vector<std::pair<void *, int>> Enabled; // EnableWindow calls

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
			Log.push_back("get text " + std::to_string(id) + " " + std::to_string(wParam));
			WideChar * const out = reinterpret_cast<WideChar *>(lParam);
			std::size_t i = 0;
			for (; i < NameText.size(); ++i) {
				out[i] = NameText[i];
			}
			out[i] = 0;
			return static_cast<std::intptr_t>(i);
		}
		case 0x4B2:
			Log.push_back("text " + std::to_string(id) + " " + Narrow(reinterpret_cast<WideChar const *>(lParam)));
			return 1;
		case 0x498:
			Log.push_back("colour " + std::to_string(id) + " " + std::to_string(lParam));
			return 1;
		case 0x14E:
			Log.push_back("select " + std::to_string(id) + " " + std::to_string(wParam));
			return static_cast<std::intptr_t>(wParam);
		case 0xF1:
			Log.push_back("check " + std::to_string(id) + " " + std::to_string(wParam));
			return 0;
		default:
			return 0;
		}
	};
	Platform::EnableWindowHandler = [](void * window, int enable) {
		Enabled.emplace_back(window, enable);
		return 1;
	};
	Platform::WindowRectHandler = [](void *, LTRBStruct * rect) {
		*rect = LTRBStruct{0, 0, 600, 200};
		return 1;
	};
	Platform::ClientRectHandler = [](void *, LTRBStruct *) { return 0; };
}

void Fresh()
{
	Missing.clear();
	Selected.clear();
	ItemData.clear();
	Positions.clear();
	States.clear();
	Log.clear();
	Enabled.clear();
	SessionClass::Instance.Config = GameOptionsType{};
}

bool Logged(std::vector<std::string> const & expected)
{
	if (Log != expected) {
		for (std::string const & line : Log) {
			std::printf("  logged: %s\n", line.c_str());
		}
		return false;
	}
	return true;
}

// --- the modem's connection ------------------------------------------------------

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

std::string Wide(std::vector<unsigned char> const & p, int at)
{
	std::string out;
	for (int i = at; i + 1 < static_cast<int>(p.size()); i += 2) {
		unsigned const c = p[i] | (p[i + 1] << 8);
		if (c == 0) {
			break;
		}
		out += static_cast<char>(c);
	}
	return out;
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

void At(int ticks)
{
	TickStopwatch::Instance.Started = -1;
	TickStopwatch::Instance.Accumulated = ticks;
}

HouseTypeClass * America = nullptr;

// --- the host ----------------------------------------------------------------

void TestHostColor()
{
	Fresh();
	ModemHost host;
	host.Window = Dialog;
	Selected[0x405] = 3;
	host.Read_Color();
	Check("host colour: 3", SessionClass::Instance.PlayerColor == 3 && host.OptionsChanged && host.SettingsChanged
		&& Logged({"colour 1029 " + std::to_string(0x2ED13E)}));

	Fresh();
	ModemHost other;
	other.Window = Dialog;
	SessionClass::Instance.PlayerColor = 5;
	Selected[0x405] = -1;
	other.Read_Color();
	Check("host colour: no selection", SessionClass::Instance.PlayerColor == 5 && !other.OptionsChanged
		&& !other.SettingsChanged && Logged({}));
	Selected[0x405] = 9;
	other.Read_Color();
	Check("host colour: 9 has no COLORREF", SessionClass::Instance.PlayerColor == 9
		&& Logged({"colour 1029 " + std::to_string(0x40FFFF)}));
	Fresh();
	Missing.insert(0x405);
	ModemHost none;
	none.Window = Dialog;
	none.Read_Color();
	Check("host colour: no combo", !none.OptionsChanged && Logged({}));
}

void TestHostBars()
{
	Fresh();
	GameOptionsType & config = SessionClass::Instance.Config;
	ModemHost host;
	host.Window = Dialog;
	Positions[0x669] = 7;
	Positions[0x550] = 5;
	Positions[0x402] = 10000;
	Positions[0x552] = 3;
	Positions[0x529] = 2;
	Positions[0x553] = 1;
	host.Read_Unit_Count();
	Check("unit count", config.UnitCount == 7 && host.OptionsChanged && !host.SettingsChanged);
	host.Read_Tech_Level();
	Check("tech level", Unsorted::TechLevel == 5);
	host.Read_Money();
	Check("money", config.Money == 10000);
	host.Read_AI_Players();
	Check("computer players", config.AIPlayers == 3);
	host.Read_Game_Speed();
	Check("game speed reversed", config.GameSpeed == 4);
	host.Read_AI_Difficulty();
	Check("computer difficulty", config.AIDifficulty == 1);

	// Without their controls nothing is read and the flag stays clear.
	Fresh();
	ModemHost bare;
	bare.Window = Dialog;
	for (int id : {0x669, 0x550, 0x402, 0x552, 0x529, 0x553}) {
		Missing.insert(id);
	}
	Unsorted::TechLevel = 10;
	bare.Read_Unit_Count();
	bare.Read_Tech_Level();
	bare.Read_Money();
	bare.Read_AI_Players();
	bare.Read_Game_Speed();
	bare.Read_AI_Difficulty();
	Check("bars missing", !bare.OptionsChanged && Unsorted::TechLevel == 10 && config.GameSpeed == 0
		&& config.Money == 0 && config.UnitCount == 0);
}

void TestHostBoxes()
{
	Fresh();
	GameOptionsType & config = SessionClass::Instance.Config;
	ModemHost host;
	host.Window = Dialog;
	States[0x66B] = 1;
	States[0x54C] = 1;
	States[0x54D] = 1;
	States[0x624] = 1;
	States[0x596] = 1;
	States[0x69A] = 1;
	States[0x69D] = 1;
	States[0x551] = 1;
	host.Read_MCV_Redeploy();
	Check("mcv redeploy", config.MCVRedeploy && host.OptionsChanged);
	host.Read_Crates();
	host.Read_Fog_Of_War();
	host.Read_Bridge_Destruction();
	host.Read_Harvester_Truce();
	host.Read_Super_Weapons();
	host.Read_Multi_Engineer();
	Check("boxes checked", config.Crates && config.FogOfWar && config.BridgeDestruction && config.HarvesterTruce
		&& config.SWAllowed && config.MultiEngineer && !config.ShortGame);
	host.Read_Short_Game_Box();
	Check("second short game box: no bases", config.ShortGame && !config.Bases && Logged({}));
	// BM_GETCHECK 2 (indeterminate) is not checked.
	States[0x54C] = 2;
	host.Read_Crates();
	Check("indeterminate: unchecked", !config.Crates);

	// The bases off: the short game off too, its box unchecked.
	Fresh();
	config.ShortGame = true;
	config.Bases = true;
	States[0x66A] = 0;
	ModemHost bases;
	bases.Window = Dialog;
	bases.Read_Bases();
	Check("bases off: short game off", !config.Bases && !config.ShortGame && bases.OptionsChanged
		&& Logged({"check 1358 0"}));
	// On: the short game is left.
	Fresh();
	config.ShortGame = true;
	States[0x66A] = 1;
	bases.Read_Bases();
	Check("bases on", config.Bases && config.ShortGame && Logged({}));
	// Off without the short game's box: the short game is left.
	Fresh();
	config.ShortGame = true;
	Missing.insert(0x54E);
	bases.Read_Bases();
	Check("bases off, no short game box", !config.Bases && config.ShortGame && Logged({}));

	// The short game on: the bases on, their box checked.
	Fresh();
	States[0x54E] = 1;
	ModemHost shortGame;
	shortGame.Window = Dialog;
	shortGame.Read_Short_Game();
	Check("short game on: bases on", config.ShortGame && config.Bases && shortGame.OptionsChanged
		&& Logged({"check 1642 1"}));
	Fresh();
	States[0x54E] = 0;
	config.Bases = false;
	shortGame.OptionsChanged = false;
	shortGame.Read_Short_Game();
	Check("short game off", !config.ShortGame && !config.Bases && shortGame.OptionsChanged && Logged({}));
	Fresh();
	Missing.insert(0x54E);
	shortGame.OptionsChanged = false;
	config.ShortGame = true;
	shortGame.Read_Short_Game();
	Check("short game: no box", config.ShortGame && !shortGame.OptionsChanged);
}

void TestSetGuest()
{
	Fresh();
	ModemHost host;
	host.Window = Dialog;
	host.Set_Guest(u"Bob", 2, 0);
	Check("guest: kept and shown", Narrow(host.GuestName) == "Bob" && host.GuestColor == 2 && host.GuestCountry == 0
		&& host.OptionsChanged
		&& Logged({"text 1640 Bob [Americans]", "colour 1640 " + std::to_string(0xE2742A)}));
	// The same guest (the name compared without case): not shown again.
	Fresh();
	host.OptionsChanged = false;
	host.Set_Guest(u"BOB", 2, 0);
	Check("guest: the same", Narrow(host.GuestName) == "Bob" && host.OptionsChanged && Logged({}));
	// Another colour: kept and shown (the name as given).
	host.Set_Guest(u"BOB", 9, 0);
	Check("guest: new colour", Narrow(host.GuestName) == "BOB" && host.GuestColor == 9
		&& Logged({"text 1640 BOB [Americans]", "colour 1640 " + std::to_string(0x40FFFF)}));
	// No line: still kept.
	Fresh();
	Missing.insert(0x668);
	host.Set_Guest(u"Cy", 1, 0);
	Check("guest: no line", Narrow(host.GuestName) == "Cy" && host.GuestColor == 1 && Logged({}));
}

void TestHostPackets()
{
	Fresh();
	SessionClass & session = SessionClass::Instance;
	GameOptionsType & config = session.Config;
	std::strcpy(session.Handle, "Hostess");
	session.PlayerColor = 3;
	session.idxSide = 0x01020304;
	session.unknown_28F8 = 0x1AB;
	config.Money = 0x2710;
	config.Bases = true;
	config.BridgeDestruction = false;
	config.Crates = true;
	config.UnitCount = 9;
	config.AIPlayers = 2;
	config.AIDifficulty = 1;
	config.GameSpeed = 4;
	config.HarvesterTruce = true;
	config.MCVRedeploy = false;
	config.FogOfWar = true;
	config.ShortGame = true;
	config.SWAllowed = false;
	config.BuildOffAlly = true;
	config.MultiEngineer = false;
	Unsorted::TechLevel = 7;
	Unsorted::Seed = 0x5EED;
	EventClass::SpecialFlags = 0xC0;
	::MultiMission * const map = new ::MultiMission;
	for (int i = 0; i < 0x2B; ++i) {
		map->Description[i] = static_cast<WideChar>(u'a' + i % 26); // 43 characters: the longest
	}
	std::strcpy(map->FileName, "duelling.map");
	std::strcpy(map->Digest, "DIGEST");
	map->TournamentMap = true;
	session.MultiMission.AddItem(nullptr);
	session.MultiMission.AddItem(map);
	config.ScenarioIndex = 1;
	FILE * const file = std::fopen("duelling.map", "wb");
	for (int i = 0; i < 1234; ++i) {
		std::fputc('x', file);
	}
	std::fclose(file);

	ModemHost host;
	host.Window = Dialog;
	host.RulesCRC = 0x11111111;
	host.ArtCRC = 0x22222222;
	host.AICRC = 0x33333333;
	host.Send_Options();
	Check("options: the OK button disabled", Enabled.size() == 1 && Enabled[0].first == WindowOf(1) && Enabled[0].second == 0);
	Check("options: one packet, acknowledged", Link->Packets.size() == 1 && Link->Acks[0] == 1);
	if (Link->Packets.size() == 1) {
		std::vector<unsigned char> const & p = Link->Packets[0];
		std::string description;
		for (int i = 0; i < 0x2B; ++i) {
			description += static_cast<char>('a' + i % 26);
		}
		Check("options: size and command", p.size() == 0xFA && U32(p, 0) == 0x65);
		Check("options: name, stamp, side, colour", Text(p, 4) == "Hostess" && p[0x18] == 0xAB
			&& U32(p, 0x19) == 0x01020304 && p[0x1D] == 3);
		Check("options: versions", U32(p, 0x1E) == VersionClass::Min_Version() && U32(p, 0x22) == VersionClass::Max_Version());
		Check("options: description", Wide(p, 0x26) == description);
		// +0x82: bases (0), crates (2), the map's TournamentMap (4).
		Check("options: money and the first flags", U32(p, 0x7E) == 0x2710 && U32(p, 0x82) == 0x15);
		Check("options: CRCs", U32(p, 0x86) == 0x11111111 && U32(p, 0xD0) == 0x33333333 && U32(p, 0xD4) == 0x22222222);
		Check("options: the bytes", p[0x8A] == 7 && p[0x8B] == 9 && p[0x8C] == 2 && p[0x8D] == 1 && p[0xA2] == 4);
		// +0x8E: truce (1), fog (3), short game (4), build off ally (6).
		Check("options: the second flags", U32(p, 0x8E) == 0x5A);
		Check("options: seed and special flags", U32(p, 0x92) == 0x5EED && U32(p, 0x96) == 0xC0);
		Check("options: the file", U32(p, 0x9E) == 1234 && Text(p, 0xA3).substr(0, 12) == "duelling.map"
			&& p[0xAF] == 0 && Text(p, 0xB0) == "DIGEST");
		Check("options: build number", U32(p, 0xD8) == static_cast<unsigned>(BuildInfo::Number_Value()));
		Check("options: nothing else", ZeroElsewhere(p, {{0, 4}, {4, 8}, {0x18, 6}, {0x1E, 8}, {0x26, 0x56},
			{0x7E, 8}, {0x86, 4}, {0x8A, 5}, {0x8E, 1}, {0x92, 8}, {0x9E, 2}, {0xA2, 13}, {0xB0, 6},
			{0xD0, 12}}));
	}

	// The chat line.
	Link->Packets.clear();
	Link->Acks.clear();
	Log.clear();
	host.Send_Chat(u"hello there");
	Check("chat: one packet, acknowledged", Link->Packets.size() == 1 && Link->Acks[0] == 1);
	if (Link->Packets.size() == 1) {
		std::vector<unsigned char> const & p = Link->Packets[0];
		Check("chat: command, name, colour, text", U32(p, 0) == 0x68 && Text(p, 4) == "Hostess" && p[0x18] == 3
			&& Wide(p, 0x19) == "hello there");
		Check("chat: nothing else", ZeroElsewhere(p, {{0, 1}, {4, 7}, {0x18, 1}, {0x19, 22}}));
	}
	Check("chat: shown", Logged({"list [Hostess] hello there colour " + std::to_string(0x2ED13E)}));
	Link->Packets.clear();
	Log.clear();
	host.Send_Chat(nullptr);
	Check("chat: none", Link->Packets.empty() && Log.empty());
	// 115 units: the executable's wcscpy runs past the packet, no
	// terminator in it, its last byte the low byte of unit 112 (FIX
	// ModemHostChatBound: 111 units and the terminator).
	{
		std::u16string longer;
		for (int i = 0; i < 115; ++i) {
			longer += static_cast<char16_t>(u'a' + i % 26);
		}
		Link->Packets.clear();
		Log.clear();
		host.Send_Chat(reinterpret_cast<WideChar const *>(longer.c_str()));
		bool whole = Link->Packets.size() == 1 && Link->Packets[0].size() == 0xFA;
		if (whole) {
			std::vector<unsigned char> const & p = Link->Packets[0];
			int const units = Fixes::Enabled ? 111 : 112;
			for (int i = 0; i < units && whole; ++i) {
				char16_t unit = 0;
				std::memcpy(&unit, p.data() + 0x19 + 2 * i, 2);
				whole = unit == longer[i];
			}
			if constexpr (Fixes::Enabled) {
				whole = whole && p[0xF7] == 0 && p[0xF8] == 0 && p[0xF9] == 0;
			} else {
				whole = whole && p[0xF9] == 'a' + 112 % 26;
			}
		}
		Check("chat: 115 units, as far as the packet goes", whole);
		Link->Packets.clear();
		Log.clear();
	}

	// Process: nothing due at 1000 (options sent at 980, changed; the
	// heartbeat at 960: 40 ticks are not more than 40).
	Link->Packets.clear();
	Link->Acks.clear();
	Enabled.clear();
	host.OptionsChanged = true;
	host.OptionsSentAt = 980;
	host.HeartbeatAt = 960;
	At(1000);
	host.Process(false);
	Check("process: nothing due", Link->Packets.empty() && host.OptionsChanged);
	// At 1001 the heartbeat (not acknowledged), the options not yet (21).
	At(1001);
	host.Process(false);
	Check("process: the heartbeat", Link->Packets.size() == 1 && Link->Acks[0] == 0 && host.HeartbeatAt == 1001
		&& host.OptionsChanged);
	if (Link->Packets.size() == 1) {
		std::vector<unsigned char> const & p = Link->Packets[0];
		Check("heartbeat: command, stamp, response time", U32(p, 0) == 0x69 && p[0x18] == 0xAB
			&& U32(p, 0x9A) == NullModemClass::Instance.Response_Time()
			&& ZeroElsewhere(p, {{0, 1}, {0x18, 1}, {0x9A, 4}}));
	}
	// Forced: the options at once.
	Link->Packets.clear();
	Link->Acks.clear();
	host.Process(true);
	Check("process: forced", Link->Packets.size() == 1 && U32(Link->Packets[0], 0) == 0x65 && !host.OptionsChanged
		&& host.OptionsSentAt == 1001 && Enabled.size() == 1);
	// Changed again, 31 ticks later: sent (the heartbeat is 31 ticks old:
	// not yet).
	Link->Packets.clear();
	host.OptionsChanged = true;
	At(1032);
	host.Process(false);
	Check("process: 31 ticks", Link->Packets.size() == 1 && U32(Link->Packets[0], 0) == 0x65
		&& host.OptionsSentAt == 1032 && host.HeartbeatAt == 1001);
	// 30 ticks: the options not yet (the heartbeat, 61 ticks old, is
	// sent); not changed: not at all.
	Link->Packets.clear();
	host.OptionsChanged = true;
	At(1062);
	host.Process(false);
	Check("process: 30 ticks", Link->Packets.size() == 1 && U32(Link->Packets[0], 0) == 0x69 && host.OptionsChanged
		&& host.OptionsSentAt == 1032 && host.HeartbeatAt == 1062);
	Link->Packets.clear();
	host.OptionsChanged = false;
	At(1070);
	host.Process(false);
	Check("process: unchanged", Link->Packets.empty());

	session.MultiMission.Clear();
	delete map;
	std::remove("duelling.map");
}

// --- the guest ---------------------------------------------------------------

void TestGuest()
{
	Fresh();
	SessionClass & session = SessionClass::Instance;
	ModemGuest guest;
	guest.Window = Dialog;
	NameText = u"Ann";
	Selected[0x405] = 4;
	Selected[0x667] = 2;
	ItemData[0x667][2] = 7;
	guest.ReadDialog();
	Check("read dialog", std::string(session.Handle) == "Ann" && session.PlayerColor == 4 && session.idxSide == 7
		&& !guest.OptionsChanged && Logged({"get text 1473 20"}));
	// Without the controls nothing changes.
	Fresh();
	Missing = {0x5C1, 0x405, 0x667};
	guest.ReadDialog();
	Check("read dialog: no controls", std::string(session.Handle) == "Ann" && session.PlayerColor == 4
		&& session.idxSide == 7 && Logged({}));

	// The side.
	Fresh();
	Selected[0x667] = -1;
	guest.Read_Side();
	Check("side: no selection", session.idxSide == 7 && !guest.OptionsChanged);
	Selected[0x667] = 1;
	ItemData[0x667][1] = 3;
	guest.Read_Side();
	Check("side: item data", session.idxSide == 3 && guest.OptionsChanged && guest.SettingsChanged);

	// The colour: the host's is taken.
	Fresh();
	ModemGuest colours;
	colours.Window = Dialog;
	colours.HostColor = 2;
	Selected[0x405] = 2;
	colours.Read_Color();
	Check("colour: the host's moves on", session.PlayerColor == 3 && colours.OptionsChanged && colours.SettingsChanged
		&& Logged({"select 1029 3", "colour 1029 " + std::to_string(0x2ED13E)}));
	Fresh();
	colours.HostColor = 7;
	Selected[0x405] = 7;
	colours.Read_Color();
	Check("colour: 7 wraps to 0", session.PlayerColor == 0
		&& Logged({"select 1029 0", "colour 1029 " + std::to_string(0x0DE2DD)}));
	Fresh();
	Selected[0x405] = 5;
	colours.Read_Color();
	Check("colour: free", session.PlayerColor == 5 && Logged({"colour 1029 " + std::to_string(0xE6D732)}));

	// The host's line; its colour is the one the combo selects: moved.
	Fresh();
	ModemGuest line;
	line.Window = Dialog;
	Selected[0x405] = 5;
	line.Set_Host(u"Hal", 5, 0);
	Check("host line", Narrow(line.HostName) == "Hal" && line.HostColor == 5 && line.HostCountry == 0
		&& session.PlayerColor == 6
		&& Logged({"select 1029 6", "colour 1029 " + std::to_string(0xBD2895), "text 1640 Hal [Americans]",
			"colour 1640 " + std::to_string(0xE6D732)}));
	// Another colour selected: not moved.
	Fresh();
	Selected[0x405] = 1;
	line.Set_Host(u"Hal", 2, 0);
	Check("host line: own colour kept", line.HostColor == 2 && session.PlayerColor == 6
		&& Logged({"text 1640 Hal [Americans]", "colour 1640 " + std::to_string(0xE2742A)}));

	// The guest's options.
	Fresh();
	Link->Packets.clear();
	Link->Acks.clear();
	std::strcpy(session.Handle, "Ann");
	session.idxSide = 6;
	session.PlayerColor = 1;
	session.unknown_28F8 = 0x12;
	guest.RulesCRC = 0x44444444;
	guest.ArtCRC = 0x55555555;
	guest.AICRC = 0x66666666;
	guest.Send_Options();
	Check("guest options: one packet, acknowledged", Link->Packets.size() == 1 && Link->Acks[0] == 1);
	if (Link->Packets.size() == 1) {
		std::vector<unsigned char> const & p = Link->Packets[0];
		Check("guest options: fields", p.size() == 0xFA && U32(p, 0) == 0x65 && Text(p, 4) == "Ann" && p[0x18] == 0x12
			&& U32(p, 0x19) == 6 && p[0x1D] == 1 && U32(p, 0x1E) == VersionClass::Min_Version()
			&& U32(p, 0x22) == VersionClass::Max_Version() && U32(p, 0x86) == 0x44444444
			&& U32(p, 0xD0) == 0x66666666 && U32(p, 0xD4) == 0x55555555
			&& U32(p, 0xD8) == static_cast<unsigned>(BuildInfo::Number_Value()));
		Check("guest options: nothing else", ZeroElsewhere(p, {{0, 1}, {4, 3}, {0x18, 6}, {0x1E, 8}, {0x86, 4},
			{0xD0, 12}}));
	}

	// A chat line shown.
	Fresh();
	guest.Show_Chat(u"Hal", 2, u"hi");
	Check("guest chat", Logged({"list [Hal] hi colour " + std::to_string(0xE2742A)}));
	Fresh();
	guest.Show_Chat(u"Hal", 2, nullptr);
	Missing.insert(0x53F);
	guest.Show_Chat(u"Hal", 2, u"hi");
	Check("guest chat: none", Logged({}));
}

} // namespace

int main()
{
	mkdir("w21m_modemlobby.d", 0755);
	if (chdir("w21m_modemlobby.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	RulesClass::Instance = new RulesClass;
	America = new HouseTypeClass;
	America->UIName = u"Americans";
	HouseTypeClass::Array.AddItem(America);
	Install();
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

	TestHostColor();
	TestHostBars();
	TestHostBoxes();
	TestSetGuest();
	TestHostPackets();
	TestGuest();
	Check("change priority: 0", modem.Change_Priority(0) == 0 && modem.Change_Priority(7) == 0);

	if (serialPort != nullptr) {
		WinModemClass::Instance = nullptr;
		delete serialPort;
	}
	modem.Connected = 0;
	modem.Connection = nullptr;
	delete Link;
	HouseTypeClass::Array.Clear();
	if (chdir("..") != 0) {
		std::printf("FAIL chdir back\n");
		return 1;
	}
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
