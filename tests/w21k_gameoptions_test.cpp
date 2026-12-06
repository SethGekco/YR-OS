// VERIFIES 0x5E32D0
//
// Wave 21a (lobby pass): NetShare::Send_Game_Options (?), the lobby's game
// options sent when they changed. Expected values by hand from the
// disassembly. The LAN's text builder is NetShare::LAN_Options_Text
// (0x5DBB60, converted in wave 21b; its text checked by
// w21m_lanoptions_test), the WOL one WOL::Options_Text (0x77E430); both
// pack the map description with Wstring::PackedFromWide (0x7B82E0, a seam
// until wave 22w: its handler then answered "DESC" and counted the texts
// built); the texts are now looked at for the packed description. The LAN text goes to the other node through IPXManagerClass
// to a channel of this test's (command 0x17, the text at +0x2F,
// NetShare::Send_Public_Game_Options); the WOL text to a stand-in chat
// (slot 15). The clock is the C runtime's time():
// a case that needs the call to fall in the second of the last send is run
// again when the second turned during it. The session's +0x8AA string is
// empty here.
#include "w19n_fakechat.h"

#include "game/globals.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "session/netsharequery.h"
#include "session/nodenametype.h"
#include "runtime/wstring.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "wol/options.h"

#include <cstdio>
#include <cstring>
#include <ctime>
#include <functional>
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

struct Channel : IPXGlobalConnClass
{
	Channel() : IPXGlobalConnClass(4, 4, 0x200, 0xAA04, 0x2222) {}

	int Send_Packet(void const * buf, int buflen, IPXAddressClass const *, int, unsigned short, int) override
	{
		char const * const bytes = static_cast<char const *>(buf);
		int command = 0;
		std::memcpy(&command, bytes, sizeof command);
		if (command == 0x17 && buflen == 0x1C7) {
			Texts.push_back(bytes + 0x2F);
		}
		return 1;
	}

	std::vector<std::string> Texts;
};

struct Chat : W19nFakeChat
{
	long OPENYR_SYSTEM_CALL RequestPublicGameOptions(char * options) override
	{
		Texts.push_back(options);
		return 0;
	}
	std::vector<std::string> Texts;
};

Channel * channel = nullptr;
NodeNameType Nodes[2] = {};
// The packed map description the texts carry (Wstring::PackedFromWide,
// as both builders call it).
std::string Packed()
{
	WideWstring const wide(reinterpret_cast<WideChar const *>(SessionClass::Instance.Config.MapDescription));
	Wstring const packed = Wstring::PackedFromWide(wide);
	return packed.PeekBuffer() != nullptr ? std::string(packed.PeekBuffer()) : std::string();
}

int Now()
{
	return static_cast<int>(std::time(nullptr));
}

// Nothing sent yet.
void Clear()
{
	channel->Texts.clear();
}

// The options sent once as they stand (the copies match them), then the
// last send moved `ago` seconds back (a large negative value: far ahead).
void Settle(int ago)
{
	NetShare::Send_Game_Options(true, true);
	NetShare::OptionsSentTime = Now() - ago;
	NetShare::OptionsForcePending = false;
	Clear();
}

// Sent through the LAN builder (once) to the other node: the text
// LAN_Options_Text builds (built again here; nothing it reads changed).
bool Lan_Sent()
{
	char expected[0x208] = {};
	NetShare::LAN_Options_Text(expected);
	return channel->Texts == std::vector<std::string>{expected} && !Packed().empty()
		&& std::strstr(expected, Packed().c_str()) != nullptr;
}

bool Nothing_Sent()
{
	return channel->Texts.empty();
}

// Checks made inside Stable, counted only when the clock held.
std::vector<std::pair<std::string, bool>> Later;

void Check_Later(char const * what, bool ok)
{
	Later.emplace_back(what, ok);
}

// `run` after Settle(ago) (ago 0: the last send at this second, nothing
// sent since); again, up to five times, when the second turned while it
// ran, and its checks counted only for a run within one second.
void Stable(int ago, std::function<void()> const & run)
{
	for (int tries = 0; tries < 5; ++tries) {
		Later.clear();
		int const now = Now();
		Settle(ago);
		NetShare::OptionsSentTime = now - ago;
		run();
		if (Now() == now) {
			for (auto const & check : Later) {
				Check(check.first.c_str(), check.second);
			}
			return;
		}
	}
	Check("the clock kept turning", false);
}

void Copy(unsigned short * to, char16_t const * from)
{
	int i = 0;
	for (; from[i] != 0; ++i) {
		to[i] = from[i];
	}
	to[i] = 0;
}

void TestFirstSend()
{
	// The starting copies (-1 for the speed, money, units and +0x8CC, 1
	// for +0x8D0) differ from a fresh session's: sent at once.
	Clear();
	NetShare::OptionsSentTime = Now() + 100000;
	NetShare::Send_Game_Options(false, false);
	Check("first: sent", Lan_Sent());
	SessionClass const & session = SessionClass::Instance;
	Check("first: the copies kept", NetShare::SentGameSpeed == session.Config.GameSpeed
		&& NetShare::SentMoney == session.Config.Money && NetShare::SentUnitCount == session.Config.UnitCount
		&& NetShare::Sent8CC == session.unknown_8CC && NetShare::Sent8D0 == (session.unknown_8D0 ? 1 : 0));
	Check("first: the time kept", NetShare::OptionsSentTime >= Now() - 1 && NetShare::OptionsSentTime <= Now());
}

void TestTiming()
{
	// Nothing changed, the time not up: nothing.
	Settle(-100000);
	NetShare::Send_Game_Options(false, false);
	Check("timing: nothing changed", Nothing_Sent());
	NetShare::Send_Game_Options(false, true);
	Check("timing: `now` alone sends nothing", Nothing_Sent());
	// Forced (outside the second of the last send): sent.
	NetShare::Send_Game_Options(true, false);
	Check("timing: forced", Lan_Sent() && !NetShare::OptionsForcePending);
	// Two seconds on a LAN.
	Stable(1, [] {
		NetShare::Send_Game_Options(false, false);
		Check_Later("timing: one second", Nothing_Sent());
	});
	Settle(2);
	NetShare::Send_Game_Options(false, false);
	Check("timing: two seconds", Lan_Sent());

	// Within the second of the last send: a forced send waits without
	// `now`, and goes with the next call that gets past the second's check.
	Stable(0, [] {
		NetShare::Send_Game_Options(true, false);
		Check_Later("this second: forced, not now: kept", Nothing_Sent() && NetShare::OptionsForcePending);
		NetShare::Send_Game_Options(false, false);
		Check_Later("this second: still kept", Nothing_Sent() && NetShare::OptionsForcePending);
		NetShare::Send_Game_Options(false, true);
		Check_Later("this second: `now` sends the kept one", Lan_Sent() && !NetShare::OptionsForcePending);
	});
	Stable(0, [] {
		NetShare::Send_Game_Options(true, true);
		Check_Later("this second: forced and now", Lan_Sent());
	});
	// A kept force goes with a later call outside the second.
	Settle(-100000);
	NetShare::OptionsForcePending = true;
	NetShare::Send_Game_Options(false, false);
	Check("timing: a kept force", Lan_Sent() && !NetShare::OptionsForcePending);
}

void TestChanges()
{
	SessionClass & session = SessionClass::Instance;
	GameOptionsType & options = session.Config;
	struct Case
	{
		char const * What;
		std::function<void()> Change;
		bool Sends;
	};
	std::vector<Case> const cases{
		{"game speed", [&] { ++options.GameSpeed; }, true},
		{"money", [&] { options.Money += 100; }, true},
		{"unit count", [&] { ++options.UnitCount; }, true},
		{"short game", [&] { options.ShortGame = !options.ShortGame; }, true},
		{"superweapons", [&] { options.SWAllowed = !options.SWAllowed; }, true},
		{"build off ally", [&] { options.BuildOffAlly = !options.BuildOffAlly; }, true},
		{"MCV redeploy", [&] { options.MCVRedeploy = !options.MCVRedeploy; }, true},
		{"crates", [&] { options.Crates = !options.Crates; }, true},
		{"+0x8CC", [&] { ++session.unknown_8CC; }, true},
		{"+0x8D0", [&] { session.unknown_8D0 = !session.unknown_8D0; }, true},
		{"bases (not compared)", [&] { options.Bases = !options.Bases; }, false},
		{"AI players (not compared)", [&] { ++options.AIPlayers; }, false},
		{"description", [&] { Copy(options.MapDescription, u"Other map"); }, true},
		{"description, case only", [&] { Copy(options.MapDescription, u"OTHER MAP"); }, false},
		{"file name", [&] { std::strcpy(session.ScenarioFilename, "other.map"); }, true},
		{"file name, case only", [&] { std::strcpy(session.ScenarioFilename, "OTHER.MAP"); }, false},
	};
	Copy(options.MapDescription, u"Map");
	std::strcpy(session.ScenarioFilename, "map.map");
	for (Case const & one : cases) {
		Settle(-100000);
		one.Change();
		NetShare::Send_Game_Options(false, false);
		std::string const what = std::string("changes: ") + one.What;
		Check(what.c_str(), one.Sends ? Lan_Sent() : Nothing_Sent());
	}
	// The description's copy is cut at 43 characters before the compare,
	// so one of 44 differs every time: sent again unchanged.
	std::u16string const long_description(44, u'Q');
	Copy(options.MapDescription, long_description.c_str());
	Settle(-100000);
	NetShare::Send_Game_Options(false, false);
	Check("changes: a description of 44 characters is sent every time", Lan_Sent());
	Copy(options.MapDescription, u"Map");

	// A file name of more than 13 characters is sent every time (its copy
	// is cut at 13); one of 16 or more also runs on over the +0x8AA copy.
	std::strcpy(session.ScenarioFilename, "abcdefghijklm.map");
	Settle(-100000);
	NetShare::Send_Game_Options(false, false);
	Check("changes: a long file name is sent every time", Lan_Sent());
	Check("changes: the long name runs on over the +0x8AA copy",
		std::strcmp(NetShare::SentNames, "abcdefghijklm.map") == 0 && std::strcmp(NetShare::SentNames + 0x10, "p") == 0);
	std::strcpy(session.ScenarioFilename, "abcdefghijklm");
	Settle(-100000);
	NetShare::Send_Game_Options(false, false);
	Check("changes: 13 characters are not", Nothing_Sent());
	Check("changes: the +0x8AA copy", NetShare::SentNames[0x10] == 0);
	std::strcpy(session.ScenarioFilename, "map.map");
}

void TestWol()
{
	Chat chat;
	WOL::IChat * const saved = WOL::Chat;
	WOL::Chat = &chat;
	// WOL::Options_Text reads every row's node name (FIX
	// WOLOptionsTextNullRow): open rows of a node of their own in the
	// default build (named "Open", matching no player).
	NodeNameType open;
	std::memset(static_cast<void *>(&open), 0, sizeof open);
	open.Name[0] = u'O';
	open.Name[1] = u'p';
	open.Name[2] = u'e';
	open.Name[3] = u'n';
	if constexpr (!Fixes::Enabled) {
		for (NodeNameType *& row : SessionClass::Instance.PlayerRowNodes) {
			if (row == nullptr) {
				row = &open;
			}
		}
	}
	// Five seconds with a chat.
	Settle(2);
	chat.Texts.clear();
	NetShare::Send_Game_Options(false, false);
	Check("WOL: two seconds", Nothing_Sent() && chat.Texts.empty());
	Stable(4, [&chat] {
		chat.Texts.clear();
		NetShare::Send_Game_Options(false, false);
		Check_Later("WOL: four seconds", Nothing_Sent() && chat.Texts.empty());
	});
	Settle(5);
	chat.Texts.clear();
	NetShare::Send_Game_Options(false, false);
	// The text WOL::Options_Text builds (built again here; nothing it reads
	// changed), the packed description in it.
	char expected[0x208] = {};
	WOL::Options_Text(expected);
	Check("WOL: five seconds, WOL's text to the chat", channel->Texts.empty()
		&& chat.Texts == std::vector<std::string>{expected} && std::strstr(expected, Packed().c_str()) != nullptr);
	WOL::Chat = saved;
	for (NodeNameType *& row : SessionClass::Instance.PlayerRowNodes) {
		if (row == &open) {
			row = nullptr;
		}
	}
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
	NodeNameType::Array.Clear();
	for (NodeNameType & node : Nodes) {
		std::memset(&node, 0, sizeof node);
		NodeNameType::Array.AddItem(&node);
	}
	std::strcpy(SessionClass::Instance.Handle, "me");


	TestFirstSend();
	TestTiming();
	TestChanges();
	TestWol();

	NodeNameType::Array.Clear();
	manager.GlobalChannel = nullptr;
	manager.IPXStatus = 0;
	manager.Listening = 0;
	delete channel;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
