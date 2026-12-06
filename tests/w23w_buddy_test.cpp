// VERIFIES 0x789960
// VERIFIES 0x7A19E0
// VERIFIES 0x789B60
// VERIFIES 0x7A1BB0
//
// Joining and making internet games (wave 23w, WOL pass, fork C2): the
// match opponent shown with his ping (Show_Match_Opponent), a game joined
// (Join_Game: refused, plain, the resolution question answered no and
// yes, a password game whose dialog cannot open), the game channel made
// for a match (Create_Game: the channel asked for, the player's node, the
// session words, a refused creation's box) and the match start command
// (Start_Match_Game: bad fields, a nick in neither field, a refused
// channel list, the host's game made). Expected values by hand from the
// disassembly.

#include "w24u_b_standins.h"
#include "w24m_g1_standins.h"
#include "drawing/drawing.h"
#include "file/rawfileclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "ipx/ipxaddressclass.h"
#include "platform/byteorder.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "session/multimission.h"
#include "scenario/scenarioclass.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "w20w_chatlist.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "w22w_box.h"
#include "wol/buddygames.h"
#include "wol/channelusers.h"
#include "wol/eventsinks.h"
#include "wol/lists.h"
#include "wol/quickmatch.h"

#include <cstdio>
#include <cstring>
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

// The chat object, recording the channels asked to be made and joined.
struct Chat : W21w::Chat
{
	std::vector<WOL::TChannel> Creates;
	long CreateResult = 0;
	long OPENYR_SYSTEM_CALL RequestChannelCreate(WOL::TChannel * channel) override
	{
		Creates.push_back(*channel);
		return CreateResult;
	}
	std::vector<WOL::TChannel> Joins;
	long OPENYR_SYSTEM_CALL RequestChannelJoin(WOL::TChannel * channel) override
	{
		Joins.push_back(*channel);
		return 0;
	}
};

char Lobby = 0;
W20wChat::Box Output;

// The hidden surface the dialog frame is drawn on (Draw_Dialog_Frame of
// null), counting the frames: each starts with a fill.
struct Frame : BSurface
{
	Frame()
		: BSurface(64, 48)
	{
	}
	bool Fill(unsigned) override
	{
		++Fills;
		return true;
	}
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
	int Fills = 0;
};
Frame * Hidden = nullptr;
char GameWindow = 0;

// The frame's fixture (as tests/w17s_dialogframe_test.cpp's).
void Frame_Setup()
{
	RulesClass::Instance = new RulesClass;
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	Game::hWnd = &GameWindow;
	static RectangleStruct none{0, 0, 0, 0};
	OwnerDraw::MainScreenRect = &none;
	OwnerDraw::SideTopRect = &none;
	OwnerDraw::ButtonBackgroundRect = &none;
	OwnerDraw::SmallButtonAnimRect = &none;
	OwnerDraw::SideBottomRect = &none;
	OwnerDraw::LowerScreenRect = &none;
	OwnerDraw::ButtonBackgroundCount = 0;
	OwnerDraw::FrameLoaded = true;
	Platform::ClientRectHandler = [](void *, LTRBStruct *) { return 0; };
	Hidden = new Frame;
	DSurface::Hidden = Hidden;
}

void * Item(void * dialog, int id)
{
	return dialog == &Lobby && id == 0x53F ? &Output : nullptr;
}

void Push_Lobby()
{
	UI::DialogStack[0] = UI::DialogStackEntry{&Lobby, 0x55};
	UI::DialogCount = 1;
	UI::TopDialog = &Lobby;
	UI::TopDialogValue = 0x55;
}

std::vector<std::u16string> Lines()
{
	std::vector<std::u16string> lines;
	for (auto const & item : Output.Items) {
		lines.push_back(item.Text);
	}
	return lines;
}

void Users(std::vector<WOL::TUser> const & users)
{
	WOL::Users.Clear();
	for (WOL::TUser const & user : users) {
		WOL::Users.Insert(user, WOL::Users.Count);
	}
}

WOL::TUser User(char const * name, unsigned ip)
{
	WOL::TUser user;
	std::strncpy(user.name, name, sizeof user.name - 1);
	user.ipaddr = ip;
	return user;
}

void Reset()
{
	Output.Items.clear();
	Push_Lobby();
	WOL::AwaitedAnswers = 0;
	WOL::ChannelJoinPending = 0;
	std::memset(WOL::JoiningChannel.name, 0, sizeof WOL::JoiningChannel.name);
	std::memset(WOL::Channel.name, 0, sizeof WOL::Channel.name);
}

void TestOpponent(W21w::NetUtil & net)
{
	InitialValues::g_b76ac4 = "Bob";
	Users({User("alice", 5), User("BOB", 0x0100007F)});
	net.Averages[0x0100007F] = 42;
	Reset();
	WOL::Show_Match_Opponent();
	Check("opponent: found and his ping", Lines() == std::vector<std::u16string>{u"found", u"ping 42"}
		&& Output.Items[0].Color == 0xC0FFFF && Output.Items[1].Color == 0xC0FFFF
		&& net.AverageAsks == std::vector<unsigned long>{0x0100007F});

	net.Averages.clear();
	net.AverageAsks.clear();
	Reset();
	WOL::Show_Match_Opponent();
	Check("opponent: no average ping", Lines() == std::vector<std::u16string>{u"found", u"unknown"}
		&& net.AverageAsks.size() == 1);

	Users({User("bob", 0)});
	net.AverageAsks.clear();
	Reset();
	WOL::Show_Match_Opponent();
	Check("opponent: address 0 asks no ping", Lines() == std::vector<std::u16string>{u"found", u"unknown"}
		&& net.AverageAsks.empty());

	Users({User("carol", 9)});
	Reset();
	WOL::Show_Match_Opponent();
	Check("opponent: not listed", Lines() == std::vector<std::u16string>{u"found", u"unknown"} && net.AverageAsks.empty());
}

WOL::TChannel Game(char const * name)
{
	WOL::TChannel channel;
	channel.type = 0x29;
	std::strncpy(channel.name, name, sizeof channel.name - 1);
	channel.maxUsers = 4;
	channel.currentUsers = 1;
	WOL::Build_ExInfo(channel.exInfo);
	return channel;
}

void TestJoin(Chat & chat)
{
	GameOptionsClass & options = GameOptionsClass::Instance;
	options.ScreenWidth = 1024;
	options.ScreenHeight = 768;

	WOL::TChannel full = Game("full");
	full.currentUsers = 4;
	Reset();
	Check("join: a full game is refused", !WOL::Join_Game(&full, false) && chat.Joins.empty()
		&& Lines() == std::vector<std::u16string>{u"game full"});

	WOL::TChannel plain = Game("plain");
	Reset();
	bool const joined = WOL::Join_Game(&plain, false);
	Check("join: a plain game joined with no key", joined && chat.Joins.size() == 1
		&& std::strcmp(chat.Joins[0].name, "plain") == 0 && chat.Joins[0].key[0] == 0
		&& std::strcmp(WOL::JoiningChannel.name, "plain") == 0);

	WOL::TChannel limited = Game("limited");
	limited.reserved = 0x400;
	chat.Joins.clear();
	Reset();
	{
		W22wBox::Scope box(7); // no
		bool const answer = WOL::Join_Game(&limited, false);
		Check("join: the 800 limit asked, no keeps the screen", !answer && chat.Joins.empty()
			&& box.Texts() == std::vector<std::u16string>{u"limit 800"} && options.ScreenWidth == 1024
			&& options.ScreenHeight == 768);
	}
	limited.reserved = 0x200;
	Reset();
	{
		W22wBox::Scope box(6); // yes
		bool const answer = WOL::Join_Game(&limited, false);
		Check("join: the 640 limit asked, yes sets 640 x 480", answer && chat.Joins.size() == 1
			&& box.Texts() == std::vector<std::u16string>{u"limit 640"} && options.ScreenWidth == 640
			&& options.ScreenHeight == 480);
	}
	// Quirk: a 1,024 limit (neither bit) never asks; 640 x 480 is not
	// reached by it. A screen within the limit asks nothing.
	options.ScreenWidth = 800;
	options.ScreenHeight = 600;
	limited.reserved = 0x400;
	std::memset(WOL::JoiningChannel.name, 0, sizeof WOL::JoiningChannel.name);
	chat.Joins.clear();
	Reset();
	{
		W22wBox::Scope box(6);
		Check("join: a screen within the limit is not asked", WOL::Join_Game(&limited, false) && box.Boxes.empty()
			&& options.ScreenWidth == 800);
	}

	// A password game: the dialog cannot open here (RunDialog answers 0,
	// not cancelled), so the key stays empty.
	WOL::TChannel locked = Game("locked");
	locked.flags = 0x100;
	chat.Joins.clear();
	Reset();
	int const fills = Hidden->Fills;
	Check("join: a password game whose dialog does not run", WOL::Join_Game(&locked, false) && chat.Joins.size() == 1
		&& chat.Joins[0].key[0] == 0 && Hidden->Fills == fills + 1);
}

// A map for the scenario Create_Game chooses (Choose_Scenario(0), as
// tests/w22k_lobby_test.cpp's).
MultiMission MapEntry;

void Set_Map()
{
	RawFileClass file("w23w_buddy.map");
	file.Open(FileAccessMode::Write);
	char const text[] = "[Waypoints]\n0=100\n1=200\n";
	file.WriteBytes(text, static_cast<int>(std::strlen(text)));
	file.Close();
	std::strcpy(MapEntry.FileName, "w23w_buddy.map");
	SessionClass::Instance.MultiMission.Clear();
	SessionClass::Instance.MultiMission.AddItem(&MapEntry);
	// Choose_Scenario copies the file name into the scenario unchecked.
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
}

NodeNameType * Own_Node()
{
	return NodeNameType::Array.Count == 1 ? NodeNameType::Array.Items[0] : nullptr;
}

void TestCreate(Chat & chat)
{
	SessionClass & session = SessionClass::Instance;
	Set_Map();
	session.unknown_0C = 1; // a match: no creation dialog
	WOL::LobbyNumber = 3;
	WOL::GameMaxPlayers = 0;
	WOL::GameStartSent = true;
	Game::ObserverMode = 0;
	WOL::Session_Word_164() = 0;
	WOL::Session_Word_168() = 0;
	Users({User("other", 1), User("ME", 0x0A0B0C0D)});
	chat.Creates.clear();
	chat.CreateResult = 0;
	int const leaves = chat.Leaves;
	Reset();
	// The extra info is built before the scenario is chosen: with no
	// scenario file yet.
	session.ScenarioFilename[0] = 0;
	char exInfo[0x50] = {};
	WOL::Build_ExInfo(exInfo);
	exInfo[0x28] = 0;
	bool const made = WOL::Create_Game();
	Check("create: the match channel asked for", made && chat.Creates.size() == 1 && chat.Leaves == leaves + 1
		&& std::strcmp(chat.Creates[0].name, "me's_game") == 0 && chat.Creates[0].type == 0x29
		&& chat.Creates[0].minUsers == 1 && chat.Creates[0].maxUsers == 2 && chat.Creates[0].tournament == 1
		&& chat.Creates[0].reserved == 0x800 + 3 && chat.Creates[0].key[0] == 0
		&& std::strncmp(chat.Creates[0].exInfo, exInfo, sizeof chat.Creates[0].exInfo) == 0
		&& WOL::GameMaxPlayers == 2 && !WOL::GameStartSent);
	NodeNameType const * const node = Own_Node();
	unsigned char const network[4] = {};
	unsigned char const station[6] = {0x0D, 0x0C, 0x0B, 0x0A, 0, 0};
	IPXAddressClass const address(network, station, 0);
	Check("create: the player's node", node != nullptr && std::u16string(node->Name) == u"me"
		&& node->unknown_int_77 == 1 && node->SpectatorFlag == 0 && node->GetStartPoint() == NodeNameType::Random
		&& node->GetTeam() == NodeNameType::Random && std::memcmp(node->Address, &address, sizeof address) == 0
		&& node->Address[4] == 0x0D && node->Address[7] == 0x0A);
	Check("create: the session words and the network text", WOL::Session_Word_164() == -1
		&& WOL::Session_Word_168() == -2 && NetShare::ObserverRow == 7 && Game::ObserverMode == 0
		&& std::u16string(Game::NetworkText) == u"me");
	Check("create: the creating text shown", (WOL::AwaitedAnswers & 4) != 0);
	Check("create: scenario 0 chosen after", std::strcmp(session.ScenarioFilename, "w23w_buddy.map") == 0);

	// The Internet tour match: 0x1000 and tournament 1.
	session.GameMode = static_cast<int>(GameMode::Internet);
	session.unknown_0C = 3;
	chat.Creates.clear();
	Reset();
	Check("create: an Internet tour match", WOL::Create_Game() && chat.Creates.size() == 1
		&& chat.Creates[0].reserved == 0x1000 + 3 && chat.Creates[0].tournament == 1);
	session.unknown_0C = 2;
	chat.Creates.clear();
	Reset();
	Check("create: a match of kind 2", WOL::Create_Game() && chat.Creates.size() == 1
		&& chat.Creates[0].reserved == 0x800 + 3 && chat.Creates[0].tournament == 0);
	session.GameMode = 0;
	session.unknown_0C = 1;

	// Refused: the box, false, the waiting bit 0x80 answered.
	chat.CreateResult = 1;
	Reset();
	{
		W22wBox::Scope box(1);
		Check("create: a refused channel", !WOL::Create_Game()
			&& box.Texts() == std::vector<std::u16string>{u"cannot create"});
	}
	chat.CreateResult = static_cast<long>(0x800401F8u);
	Reset();
	{
		W22wBox::Scope box(1);
		Check("create: a bad key", !WOL::Create_Game() && box.Texts() == std::vector<std::u16string>{u"bad key"});
	}
	chat.CreateResult = 0;

	// Not in the user list: no address, false.
	Users({User("other", 1)});
	Reset();
	Check("create: the player not listed", !WOL::Create_Game());
	Users({User("me", 0x0A0B0C0D)});
}

void Start_Text(char const * text)
{
	std::memset(WOL::MatchStartText, 0, sizeof WOL::MatchStartText);
	std::strncpy(WOL::MatchStartText, text, sizeof WOL::MatchStartText - 1);
}

void TestStart(Chat & chat)
{
	SessionClass::Instance.unknown_0C = 1;
	WOL::MatchState = 0;
	Start_Text("Start:me,2,3");
	Reset();
	Check("start: too few fields", !WOL::Start_Match_Game() && WOL::MatchState == 3 && WOL::MatchTimeout == 20
		&& Lines() == std::vector<std::u16string>{u"bad parameters"} && Output.Items[0].Color == 0x20C0FF);

	Start_Text("Start:a,2,3,4,5,6,7,8,9,b");
	Reset();
	Check("start: the nick in neither field", !WOL::Start_Match_Game() && WOL::MatchState == 3
		&& Lines() == std::vector<std::u16string>{u"bad parameters"});

	// The guest, with the channel list refused.
	Start_Text("Start:Host,2,3,4,5,6,7,8,9,ME");
	chat.ListAsks.clear();
	chat.ListResult = 1;
	WOL::ChannelListRequests.Clear();
	Reset();
	Check("start: the guest's list refused", !WOL::Start_Match_Game() && WOL::MatchState == 3
		&& WOL::MatchTimeout == 20 && chat.ListAsks.size() == 1 && chat.ListAsks[0].first == 0x29
		&& std::string(InitialValues::g_b76ac4.PeekBuffer()) == "Host"
		&& Lines() == std::vector<std::u16string>{u"found", u"unknown", u"finding", u"not found"});
	chat.ListResult = 0;

	// The host makes the game (Create_Game: under the fixes only, as in
	// TestCreate; FIX WOLCreateGameNoMode).
	if constexpr (Fixes::Enabled) {
		Start_Text("Start:me,2,3,4,5,6,7,8,9,Guest");
		chat.Creates.clear();
		WOL::GameStartSent = true;
		Reset();
		Check("start: the host makes the game", WOL::Start_Match_Game() && chat.Creates.size() == 1
			&& WOL::MatchState == 6 && WOL::MatchTimeout == 30 && !WOL::GameStartSent && WOL::GamePhase == 0
			&& std::string(InitialValues::g_b76ac4.PeekBuffer()) == "Guest"
			&& Lines() == std::vector<std::u16string>{u"found", u"unknown", u"creating", u"waiting"});
	}
}

} // namespace

int main()
{
	// Save_Settings writes RA2MD.INI: a directory of its own.
	mkdir("w23w_buddy.d", 0755);
	if (chdir("w23w_buddy.d") != 0) {
		std::printf("FAIL cannot enter w23w_buddy.d\n");
		return 1;
	}
	W20wStrings::Scope strings({
		{"WOL:MatchFoundWith", u"found"},
		{"WOL:MatchOpponentPing", u"ping %d"},
		{"WOL:MatchOpponentPingUnknown", u"unknown"},
		{"WOL:GameFull", u"game full"},
		{"WOL:ResolutionLimited800", u"limit 800"},
		{"WOL:ResolutionLimited640", u"limit 640"},
		{"TXT_JOINLOB", u"joining"},
		{"TXT_BAD_CHANKEY", u"bad key"},
		{"TXT_CANTCREATE_CHAN", u"cannot create"},
		{"GUI:CreatingChannel", u"creating channel"},
		{"WOL:MatchBadParameters", u"bad parameters"},
		{"WOL:MatchCreatingGame", u"creating"},
		{"WOL:MatchWaitingForJoin", u"waiting"},
		{"WOL:MatchAttemptingToFindGame", u"finding"},
		{"WOL:MatchGameChannelNotFound", u"not found"},
	});
	auto * const savedItems = Platform::DialogItemHandler;
	Platform::DialogItemHandler = &Item;
	InitialValues::g_b73e40 = "me";
	Frame_Setup();
	Chat chat;
	W21w::NetUtil net;
	WOL::Chat = &chat;
	WOL::NetUtil = &net;
	{
		W20wChat::Scope boxes;
		W20wChat::Boxes() = {&Output};
		TestOpponent(net);
		TestJoin(chat);
		// The creation reads the first game mode through null without one
		// (FIX WOLCreateGameNoMode): run under the fixes only.
		if constexpr (Fixes::Enabled) {
			TestCreate(chat);
		}
		TestStart(chat);
	}
	WOL::Chat = nullptr;
	WOL::NetUtil = nullptr;
	Platform::DialogItemHandler = savedItems;
	UI::DialogCount = 0;
	UI::TopDialog = nullptr;
	if (chdir("..") != 0) {
		std::printf("FAIL cannot leave w23w_buddy.d\n");
		return 1;
	}
	if (failures != 0) {
		std::printf("%d failed\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
