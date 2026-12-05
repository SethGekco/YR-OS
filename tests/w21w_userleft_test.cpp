// A user leaving the channel (wave 21w, WOL pass). The local user: the
// channel, seats and users cleared, "TXT_YOULEFT" with the channel's name
// or a quick lobby's ("Lob_41_<n>": lobby n % 8, "%s %d" with n / 8 + 1
// from the second round on; a negative n keeps the channel's name), no
// text in the modes 1..3, the awaited-answers dialog closed when its bit
// was the last, the focus to the input, the setup dialogs closed and
// hidden, the lobby joined again (mode 4) or the guest's flag (mode 5),
// the lobby shown unless muted and its channel list refreshed. Another
// user: nothing after the game started; its row's ping cleared, its
// entry, seat (the rest moved down, the last kept), row and node removed
// (the ports after it moved down), the seats' acceptance reset, the rows'
// pings shown again, and for the host the slot list ("L" and each row's
// name or token), the game options and the game mode's slot +0x90 (the
// chat dialog's selected mode in its place); a guest whose host left
// leaves the channel; without a channel only the list and the refresh.
// Got_Ping: every row of the name (case-sensitive) keeps the ping and
// shows its level (-1, 0 below 300, 1 below 500, 2). The channel list's
// refresh (0x781480, converted in wave 21b) is counted by the emptyings
// (LB_RESETCONTENT) of the lobby's channel list (0x6EE, a stand-in box);
// it gives the lobby's input the focus when the lobby is on top. The
// lists' refresh it reaches (0x783C80, real since wave 22w) is seen by
// what it does: with a setup dialog up (0xC2, 0xC9) that dialog's rows
// refreshed without `full` (the options text kept first: OldOptionsText
// is the one the test put in OptionsText exactly when that ran once);
// with the chat dialog (0x6B) up nothing; else the user list (0x53E) of
// the lobby (0x113) emptied (LB_RESETCONTENT counted on a stand-in);
// the map description's packing (0x7B82E0, real since wave 22w)
// is looked for in the options text;
// the slots' tokens are NetShare::PlaceholderCode's (converted). Expected
// values by hand from the disassembly.
// VERIFIES 0x785740
// VERIFIES 0x77DB90
// VERIFIES 0x7A0EA0
// VERIFIES 0x7A0E50
#include "game/game.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/postmessage.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/dictionary.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"
#include "ui/ui.h"
#include "w20w_chatlist.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "w24m_g1_standins.h" // a glyphless game font (FIX ChatTextFontNull)
#include "wol/channelusers.h"
#include "wol/eventsinks.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"
#include "wol/options.h"
#include "w26d01_unstage.h"

#include <algorithm>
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

std::vector<std::u16string> Texts(W20wChat::Box const & box)
{
	std::vector<std::u16string> texts;
	for (auto const & item : box.Items) {
		texts.push_back(item.Text);
	}
	return texts;
}

// ---- windows ---------------------------------------------------------------

char Lobby = 0;   // the lobby (0x113)
char Host = 0;    // the host's setup dialog (0xC2)
char Guest = 0;   // the guest's setup dialog (0xC9)
char Wait = 0;    // the awaited-answers dialog (0xC4)
char Talk = 0;    // the chat dialog (0x6B)
char Input = 0;   // control 0x540
char Ready = 0;   // control 0x59F
char ModeList = 0; // control 0x6EB
char PingWindows[8] = {}; // controls 0x754..0x75B
W20wChat::Box Output; // control 0x53F
W20wChat::Box ChannelBox; // the lobby's channel list (0x6EE)
char UserList = 0; // the lobby's user list (0x53E)
int UserListResets = 0; // its LB_RESETCONTENTs

std::vector<std::pair<void *, int>> Asked; // GetDlgItem's questions
std::vector<int> PingRows;                 // the ping controls asked, by row

// The rows asked, printed when a check of them fails.
void Print_Rows()
{
	std::printf("  rows:");
	for (int row : PingRows) {
		std::printf(" %d", row);
	}
	std::printf("\n");
}

void * Item(void * dialog, int id)
{
	Asked.emplace_back(dialog, id);
	switch (id) {
	case 0x53F:
		return &Output;
	case 0x540:
		return &Input;
	case 0x59F:
		return &Ready;
	case 0x6EB:
		return &ModeList;
	case 0x6EE:
		return &ChannelBox;
	default:
		break;
	}
	if (dialog == &Lobby && id == 0x53E) {
		return &UserList;
	}
	if (id >= 0x754 && id <= 0x75B) {
		PingRows.push_back(id - 0x754);
		return &PingWindows[id - 0x754];
	}
	return nullptr;
}

struct Sent
{
	void * Window;
	unsigned Message;
	std::uintptr_t WParam;
	std::intptr_t LParam;
};
std::vector<Sent> Posted;
std::vector<std::pair<void *, int>> Shown;
std::vector<std::pair<void *, int>> Enabled;
std::vector<void *> Focused;
std::vector<void *> Destroyed;
std::intptr_t Selected = -1;      // the mode list's LB_GETCURSEL
std::intptr_t SelectedMode = 0;   // its LB_GETITEMDATA

std::intptr_t Send(void * window, unsigned message, std::uintptr_t, std::intptr_t)
{
	if (window == &ModeList && message == 0x188) {
		return Selected;
	}
	if (window == &ModeList && message == 0x199) {
		return SelectedMode;
	}
	if (window == &UserList && message == 0x184) {
		++UserListResets;
	}
	return 0;
}

int Post(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	Posted.push_back(Sent{window, message, wParam, lParam});
	return 1;
}

int Show(void * window, int command)
{
	Shown.emplace_back(window, command);
	return 0;
}

int Enable(void * window, int enable)
{
	Enabled.emplace_back(window, enable);
	return 0;
}

void * Focus(void * window)
{
	Focused.push_back(window);
	return nullptr;
}

int Destroy(void * window)
{
	Destroyed.push_back(window);
	return 1;
}

// The dialog stack, bottom first.
void Stack(std::vector<std::pair<void *, int>> const & dialogs)
{
	UI::DialogCount = 0;
	for (auto const & dialog : dialogs) {
		UI::DialogStack[UI::DialogCount++] = UI::DialogStackEntry{dialog.first, dialog.second};
	}
	UI::TopDialog = dialogs.empty() ? nullptr : dialogs.back().first;
	UI::TopDialogValue = dialogs.empty() ? 0 : dialogs.back().second;
}

void Clear_Records()
{
	Asked.clear();
	PingRows.clear();
	Posted.clear();
	Shown.clear();
	Enabled.clear();
	Focused.clear();
	Destroyed.clear();
	Output.Items.clear();
}

// ---- the ping pictures ------------------------------------------------------

using PictureDict = Dictionary<Wstring, PCX::Entry>;
PictureDict::Node * PictureBuckets[4];
BSurface * Pictures[3]; // green, yellow, red

unsigned HashName(Wstring const & name)
{
	return static_cast<unsigned>(std::strlen(name.PeekBuffer()));
}

void Add_Pictures()
{
	PictureDict & dict = PCX::Instance.Pictures;
	dict.Table = PictureBuckets;
	Unstage_Pictures_At_Exit(); // the staged nodes are not freed at exit
	dict.TableSize = 4;
	dict.TableBits = 2;
	dict.HashFunction = &HashName;
	char const * const names[3] = {"pingg.pcx", "pingy.pcx", "pingr.pcx"};
	for (int i = 0; i < 3; ++i) {
		auto * const node = new PictureDict::Node;
		node->Key = names[i];
		node->Value.Surface = new BSurface(2, 2);
		unsigned const bucket = HashName(node->Key) & 3u;
		node->Next = PictureBuckets[bucket];
		PictureBuckets[bucket] = node;
		++dict.Count;
		Pictures[i] = node->Value.Surface;
	}
	for (char & window : PingWindows) {
		OwnerDraw::Dialogs.Insert(&window, OwnerDrawDialogElement{});
	}
}

// The picture row `row`'s ping control shows (null for none).
Surface * Ping_Picture(int row)
{
	return OwnerDraw::Dialogs.Find(&PingWindows[row])->ControlImage;
}

bool Needs_Image(void * window, int value)
{
	OwnerDrawDialogElement const * const element = OwnerDraw::Dialogs.Find(window);
	return element != nullptr && element->NeedsControlImage == value;
}

// ---- the players -----------------------------------------------------------

void Name(WideChar * to, char16_t const * text)
{
	for (int i = 0;; ++i) {
		to[i] = text[i];
		if (text[i] == 0) {
			break;
		}
	}
}

NodeNameType * New_Node(char16_t const * name)
{
	auto * const node = new NodeNameType{};
	Name(node->Name, name);
	return node;
}

NodeNameType OpenNode{}; // NetShare::OpenSlot

struct Mode : MPGameModeClass
{
	int Calls = 0;
	int FirstValidMapIndex() override { return 0; }
	int RandomHumanCountryIndex() override { return 0; }
	bool SpawnBaseUnits(HouseClass *, unsigned) override { return false; }
	bool GenerateStartingUnits(HouseClass *, int &) override { return false; }
	void vt_entry_90() override { ++Calls; }
};

// The map description packed as WOL::Options_Text packs it.
std::string Packed()
{
	WideWstring const wide(reinterpret_cast<WideChar const *>(SessionClass::Instance.Config.MapDescription));
	Wstring const packed = Wstring::PackedFromWide(wide);
	return packed.PeekBuffer() != nullptr ? packed.PeekBuffer() : "";
}

// What the refreshes did, for a test's life: the channel lists counted,
// the lobby's user lists counted, the setup dialog's rows' refresh seen
// (the map description packing, 0x7B82E0, Wstring::PackedFromWide since
// wave 22w, and the lists' refresh, 0x783C80, since wave 22w, are real;
// seams answered them before).
struct Seams
{
	Seams()
	{
		ChannelBox.Messages.clear();
		UserListResets = 0;
		std::strcpy(NetShare::OptionsText, "seen");
		NetShare::OldOptionsText[0] = 0;
	}
	// The lobby's lists' refreshes that found the lobby: its user list's
	// emptyings.
	int UserLists() const
	{
		return UserListResets;
	}
	// The lists' refresh found a setup dialog once: its rows refreshed
	// without `full` (RefreshRows keeps OptionsText in OldOptionsText,
	// then writes the rows' countries over it).
	bool RowsRefreshed() const
	{
		return std::strcmp(NetShare::OldOptionsText, "seen") == 0;
	}
	// The channel list's refreshes: its emptyings.
	int ChannelLists() const
	{
		return static_cast<int>(std::count(ChannelBox.Messages.begin(), ChannelBox.Messages.end(), 0x184u));
	}
};

void Reset_Online()
{
	std::memset(static_cast<void *>(&WOL::Channel), 0, sizeof(WOL::Channel));
	std::memset(static_cast<void *>(WOL::GameSeats), 0, sizeof(WOL::GameSeats));
	WOL::Users.Clear();
	WOL::HostingGame = 0;
	WOL::GamePhase = 0;
	WOL::ChatMuted = false;
	WOL::AwaitedAnswers = 0;
	WOL::ChannelJoinPending = 0;
	WOL::JoinLobbyNow = 0;
	SessionClass & session = SessionClass::Instance;
	session.unknown_0C = 0;
	session.MPGameMode = nullptr;
	session.Suspended = 0;
	for (NodeNameType *& node : session.PlayerRowNodes) {
		node = nullptr;
	}
	NodeNameType::Array.Clear();
}

// ---- tests -----------------------------------------------------------------

void TestGotPing()
{
	Reset_Online();
	Clear_Records();
	SessionClass & session = SessionClass::Instance;
	NodeNameType * const me = New_Node(u"Me");
	NodeNameType * const bob = New_Node(u"Bob");
	NodeNameType * const bob2 = New_Node(u"Bob");
	NodeNameType * const lower = New_Node(u"bob");
	session.PlayerRowNodes[0] = me;
	session.PlayerRowNodes[1] = bob;
	session.PlayerRowNodes[2] = bob2;
	session.PlayerRowNodes[3] = lower;
	for (int & ping : WOL::RowPings) {
		ping = 7;
	}
	Stack({{&Host, 0xC2}});
	WOL::Got_Ping("Bob", 350);
	Check("ping: every row of the name, case-sensitive", WOL::RowPings[1] == 350 && WOL::RowPings[2] == 350
		&& WOL::RowPings[0] == 7 && WOL::RowPings[3] == 7);
	Check("ping: both rows shown yellow", PingRows == std::vector<int>{1, 2} && Ping_Picture(1) == Pictures[1]
		&& Ping_Picture(2) == Pictures[1]);
	WOL::Got_Ping("Me", 299);
	WOL::Got_Ping("bob", 500);
	Check("ping: green below 300, red from 500", Ping_Picture(0) == Pictures[0] && Ping_Picture(3) == Pictures[2]
		&& WOL::RowPings[0] == 299 && WOL::RowPings[3] == 500);
	WOL::Got_Ping("Me", -4);
	Check("ping: negative none", Ping_Picture(0) == nullptr && WOL::RowPings[0] == -4);
	PingRows.clear();
	Stack({});
	WOL::Got_Ping("Me", 20);
	Check("ping: kept without a lobby, nothing shown", WOL::RowPings[0] == 20 && PingRows.empty());
	if constexpr (Fixes::Enabled) {
		WOL::Got_Ping(nullptr, 1); // the executable compares through null (FIX WOLGotPingNullName)
	}
	WOL::Got_Ping("Nobody", 1);
	Check("ping: no row of the name", WOL::RowPings[0] == 20 && WOL::RowPings[1] == 350);
	Reset_Online();
	delete me;
	delete bob;
	delete bob2;
	delete lower;
}

// The rows' pings shown again: a player's row keeps its ping, a row
// without a player (no node, or a placeholder) is set to none first;
// every row with a node shown, empty rows (a null name) nothing.
void TestRowPings()
{
	Reset_Online();
	Clear_Records();
	SessionClass & session = SessionClass::Instance;
	NodeNameType * const me = New_Node(u"Me");
	session.PlayerRowNodes[0] = me;
	session.PlayerRowNodes[1] = &OpenNode;
	if constexpr (!Fixes::Enabled) {
		// An empty row's null name goes to Got_Ping, which compares it with
		// the other rows' names through null (FIX WOLGotPingNullName): the
		// rows all given a node in the default build.
		for (int row = 2; row < 8; ++row) {
			session.PlayerRowNodes[row] = &OpenNode;
		}
	}
	for (int & ping : WOL::RowPings) {
		ping = 7;
	}
	WOL::RowPings[0] = 120;
	Stack({{&Host, 0xC2}});
	PingRows.clear();
	WOL::Show_Row_Pings();
	Check("row pings: kept for a player, none for the rest", WOL::RowPings[0] == 120 && WOL::RowPings[1] == -1
		&& WOL::RowPings[2] == -1 && WOL::RowPings[7] == -1);
	if constexpr (Fixes::Enabled) {
		Check("row pings: the rows with nodes shown", PingRows == std::vector<int>{0, 1}
			&& Ping_Picture(0) == Pictures[0] && Ping_Picture(1) == nullptr);
	} else {
		// Each placeholder row's name shows all seven placeholder rows. Row
		// 7's name is narrowed into the ring slot (eight of them) holding
		// the name looked for, so row 7 matches every name: "Me" shows rows
		// 0 and 7.
		bool const shown = PingRows.size() == 2 + 7 * 7 && PingRows[0] == 0 && PingRows[1] == 7
			&& Ping_Picture(0) == Pictures[0] && Ping_Picture(1) == nullptr;
		Check("row pings: the rows with nodes shown", shown);
		if (!shown) {
			Print_Rows();
		}
	}
	PingRows.clear();
	Stack({});
	Reset_Online();
	delete me;
}

void TestSlotList()
{
	Reset_Online();
	Seams seams;
	W21w::Chat chat;
	SessionClass & session = SessionClass::Instance;
	NodeNameType * const me = New_Node(u"Me");
	session.PlayerRowNodes[0] = me;
	session.PlayerRowNodes[2] = &OpenNode;
	WOL::Send_Slot_List();
	Check("slots: names and tokens", chat.PublicOptions == std::vector<std::string>{
		"LMe,@Waiting@,@Open@,@Waiting@,@Waiting@,@Waiting@,@Waiting@,@Waiting@,"});
	Reset_Online();
	delete me;
}

void Setup_Local(char const * channel, int mode)
{
	Reset_Online();
	Clear_Records();
	WOL::Channel.type = 0x29;
	std::strcpy(WOL::Channel.name, channel);
	std::strcpy(WOL::GameSeats[3].Name, "seat");
	WOL::Users.Insert(W21w::User("Me", 0x8000), 0);
	WOL::Users.Insert(W21w::User("Bob"), 1);
	WOL::HostingGame = 1;
	WOL::ChannelJoinPending = 1;
	SessionClass & session = SessionClass::Instance;
	session.unknown_0C = mode;
	session.Config.MapDescription[0] = u'x';
	session.unknown_8CC = 5;
}

void TestLocalLeft()
{
	Seams seams;
	W20wStrings::Scope strings({{"TXT_YOULEFT", u"You left %s"}});
	W20wChat::Scope boxes;
	W20wChat::Boxes() = {&Output, &ChannelBox};
	WOL::LobbyNames[2] = u"Gamma";
	WOL::LobbyNames[3] = u"Delta";
	WOL::TUser me = W21w::User("Me", 0x8000);

	// Mode 4, a guest in the second round of lobby 2, the answers awaited
	// only for this dialog: it closes; the guest's dialog closes, the
	// lobby joined again and told (0x593), shown and its list refreshed.
	Setup_Local("Lob_41_10", 4);
	WOL::AwaitedAnswers = 0x40;
	Stack({{&Lobby, 0x113}, {&Guest, 0xC9}, {&Wait, 0xC4}});
	OwnerDraw::Dialogs.Insert(&Lobby, OwnerDrawDialogElement{});
	OwnerDraw::Dialogs.Insert(&Guest, OwnerDrawDialogElement{});
	WOL::User_Left(&me);
	SessionClass & session = SessionClass::Instance;
	Check("local: the lobby's name, second round", Texts(Output) == std::vector<std::u16string>{u"You left Gamma 2"});
	Check("local: channel, seats and users cleared", WOL::Channel.type == 0 && WOL::Channel.name[0] == 0
		&& WOL::GameSeats[3].Name[0] == 0 && WOL::Users.Count == 0 && WOL::Users.Items != nullptr
		&& WOL::HostingGame == 0 && WOL::ChannelJoinPending == 0);
	Check("local: the session's fields", session.Config.MapDescription[0] == 0 && session.unknown_8CC == 0
		&& session.Suspended == 0);
	Check("local: the answers dialog and the guest's closed", WOL::AwaitedAnswers == 0
		&& Destroyed == std::vector<void *>{&Wait, &Guest} && UI::DialogCount == 1);
	// The closes give the focus to the dialog below (Guest, then Lobby).
	// The channel list's refreshes (the join's, then the last), the lobby
	// on top: the input again each time.
	Check("local: the focus to the input", Focused == std::vector<void *>{&Guest, &Input, &Lobby, &Input, &Input});
	Check("local: guest hidden, lobby shown", Shown == std::vector<std::pair<void *, int>>{{&Guest, 0}, {&Lobby, 5}}
		&& Needs_Image(&Guest, 1) && Needs_Image(&Lobby, 0));
	// The lobby join (0x788A30) chooses among no quick lobbies (0x788180,
	// converted in wave 22w: LobbyChannels is empty, -1), so it only
	// refreshes the channel list.
	Check("local: lobby joined and told", WOL::LobbyChannels.Count == 0 && Posted.size() == 1 && Posted[0].Window == &Lobby
		&& Posted[0].Message == 0x593 && seams.ChannelLists() == 2 && WOL::JoinLobbyNow == 0);
	Check("local: no lists' refresh", seams.UserLists() == 0 && !seams.RowsRefreshed());

	// Mode 5, muted: a channel of its own name; the lobby hidden first and
	// not shown again; both setup dialogs closed, the guest's flag set.
	Setup_Local("#game", 5);
	WOL::ChatMuted = true;
	WOL::AwaitedAnswers = 0x41;
	Stack({{&Lobby, 0x113}, {&Host, 0xC2}, {&Guest, 0xC9}, {&Wait, 0xC4}});
	WOL::User_Left(&me);
	Check("muted: the channel's name", Texts(Output) == std::vector<std::u16string>{u"You left #game"});
	// Its dialog is not closed for its bit, but goes with the guest's
	// below it.
	Check("muted: only the answers bit cleared", WOL::AwaitedAnswers == 0x01
		&& Destroyed == std::vector<void *>{&Wait, &Guest, &Host});
	Check("muted: lobby hidden, both dialogs hidden", Shown == std::vector<std::pair<void *, int>>{{&Lobby, 0},
		{&Guest, 0}, {&Host, 0}} && Needs_Image(&Lobby, 1));
	Check("muted: the guest's flag, no join", WOL::JoinLobbyNow == 1 && Posted.empty()
		&& seams.ChannelLists() == 3);

	// Mode 2: no text; the first round of lobby 3; a negative number keeps
	// the channel's name; no lobby: nothing shown, no refresh (the chat
	// dialog on top for the output).
	Setup_Local("Lob_41_3", 2);
	Stack({{&Talk, 0x6B}});
	WOL::User_Left(&me);
	Check("mode 2: no text, nothing shown", Output.Items.empty() && Shown.empty() && seams.ChannelLists() == 3);
	Setup_Local("Lob_41_3", 0);
	Stack({{&Talk, 0x6B}});
	WOL::User_Left(&me);
	Check("lobby 3, first round", Texts(Output) == std::vector<std::u16string>{u"You left Delta"});
	if constexpr (Fixes::Enabled) {
		// The executable formats the word before LobbyNames (FIX
		// WOLLobbyNameNegative).
		Setup_Local("Lob_41_-3", 0);
		Stack({{&Talk, 0x6B}});
		WOL::User_Left(&me);
		Check("negative: the channel's name", Texts(Output) == std::vector<std::u16string>{u"You left Lob_41_-3"});
	}
	WOL::LobbyNames[2] = nullptr;
	WOL::LobbyNames[3] = nullptr;
	Stack({});
	Reset_Online();
}

// The host's channel: Me (row 0), Bob (row 1), Cat (row 2); seats
// accepted, the last one marked; the ports 1..8.
struct Channel
{
	NodeNameType * Me = New_Node(u"Me");
	NodeNameType * Bob = New_Node(u"Bob");
	NodeNameType * Cat = New_Node(u"Cat");

	explicit Channel(bool hosting)
	{
		Reset_Online();
		Clear_Records();
		SessionClass & session = SessionClass::Instance;
		WOL::Channel.type = 0x29;
		std::strcpy(WOL::Channel.name, "#game");
		WOL::HostingGame = hosting ? 1 : 0;
		char const * const names[3] = {"Me", "Bob", "Cat"};
		NodeNameType * const nodes[3] = {Me, Bob, Cat};
		for (int i = 0; i < 3; ++i) {
			WOL::Users.Insert(W21w::User(names[i]), i);
			std::strcpy(WOL::GameSeats[i].Name, names[i]);
			NodeNameType::Array.AddItem(nodes[i]);
			session.PlayerRowNodes[i] = nodes[i];
		}
		for (WOL::GameSeat & seat : WOL::GameSeats) {
			seat.Accepted = 1;
		}
		std::strcpy(WOL::GameSeats[15].Name, "Last");
		for (int i = 0; i < 8; ++i) {
			session.Ports[i] = static_cast<unsigned short>(i + 1);
		}
		if constexpr (!Fixes::Enabled) {
			// User_Left hands an empty row's null name to Got_Ping, which
			// compares it with the named rows through null (FIX
			// WOLGotPingNullName): placeholders in the default build.
			for (int row = 3; row < 8; ++row) {
				session.PlayerRowNodes[row] = &OpenNode;
			}
		}
		Cat->unknown_int_77 = 1;
		WOL::RowPings[0] = 600;
		WOL::RowPings[1] = 100;
		WOL::RowPings[2] = 450;
		for (int row = 3; row < 8; ++row) {
			WOL::RowPings[row] = 100;
		}
	}
	// The nodes User_Left did not delete.
	~Channel()
	{
		for (int i = 0; i < NodeNameType::Array.Count; ++i) {
			delete NodeNameType::Array.Items[i];
		}
		Reset_Online();
	}
	Channel(Channel const &) = delete;
	Channel & operator=(Channel const &) = delete;
};

void TestOtherLeftHost()
{
	Seams seams;
	W21w::Chat chat;
	Mode mode;
	Channel channel(true);
	SessionClass & session = SessionClass::Instance;
	session.MPGameMode = &mode;
	Stack({{&Host, 0xC2}});
	WOL::TUser bob = W21w::User("Bob");
	WOL::User_Left(&bob);
	Check("host: Bob's entry removed", WOL::Users.Count == 2 && std::strcmp(WOL::Users.Items[0].name, "Me") == 0
		&& std::strcmp(WOL::Users.Items[1].name, "Cat") == 0);
	Check("host: seats moved down, the last kept", std::strcmp(WOL::GameSeats[1].Name, "Cat") == 0
		&& WOL::GameSeats[2].Name[0] == 0 && std::strcmp(WOL::GameSeats[14].Name, "Last") == 0
		&& std::strcmp(WOL::GameSeats[15].Name, "Last") == 0);
	bool accepted = WOL::GameSeats[0].Accepted == 1;
	for (int seat = 1; seat < 16; ++seat) {
		accepted = accepted && WOL::GameSeats[seat].Accepted == 0;
	}
	Check("host: seats after the first not accepted", accepted);
	Check("host: ready enabled 15 times and twice by the marks' reset", Enabled.size() == 17
		&& Enabled[0] == std::make_pair(static_cast<void *>(&Ready), 1) && Enabled[16] == Enabled[0]);
	Check("host: row freed, node removed, ports moved", session.PlayerRowNodes[1] == &OpenNode
		&& NodeNameType::Array.Count == 2 && NodeNameType::Array.Items[0] == channel.Me
		&& NodeNameType::Array.Items[1] == channel.Cat && session.Ports[0] == 1 && session.Ports[1] == 3
		&& session.Ports[6] == 8 && session.Ports[7] == 8);
	Check("host: other marks reset", channel.Cat->unknown_int_77 == 0);
	Check("host: pings of rows without a player none", WOL::RowPings[0] == 600 && WOL::RowPings[1] == -1
		&& WOL::RowPings[2] == 450 && WOL::RowPings[3] == -1 && WOL::RowPings[7] == -1);
	if constexpr (Fixes::Enabled) {
		Check("host: Bob's row cleared, then each named row shown", PingRows == std::vector<int>{1, 0, 1, 2}
			&& Ping_Picture(0) == Pictures[2] && Ping_Picture(1) == nullptr && Ping_Picture(2) == Pictures[1]);
	} else {
		// The placeholder rows (1, 3 .. 7) each show all six of them; row
		// 7 also matches "Me" and "Cat" (the ring slot shared, above).
		bool const shown = PingRows.size() == 41 && PingRows[0] == 1 && PingRows[1] == 0 && PingRows[2] == 7
			&& PingRows[3] == 1 && PingRows[8] == 7 && PingRows[9] == 2 && PingRows[10] == 7
			&& Ping_Picture(0) == Pictures[2] && Ping_Picture(1) == nullptr && Ping_Picture(2) == Pictures[1];
		Check("host: Bob's row cleared, then each named row shown", shown);
		if (!shown) {
			Print_Rows();
		}
	}
	// The options: WOL::Options_Text's (built again here; nothing it reads
	// changed), the packed description in it.
	char options[0x208] = {};
	WOL::Options_Text(options);
	// The default build's empty rows hold the open placeholder (above).
	std::string const slots = Fixes::Enabled ? "LMe,@Open@,Cat,@Waiting@,@Waiting@,@Waiting@,@Waiting@,@Waiting@,"
		: "LMe,@Open@,Cat,@Open@,@Open@,@Open@,@Open@,@Open@,";
	bool const listed = chat.PublicOptions == std::vector<std::string>{slots, options}
		&& std::strstr(options, Packed().c_str()) != nullptr;
	Check("host: the slot list, then the options", listed);
	if (!listed) {
		for (std::string const & sent : chat.PublicOptions) {
			std::printf("  sent: %s\n", sent.c_str());
		}
	}
	Check("host: the mode's slot, the host's rows refreshed once", mode.Calls == 1 && seams.RowsRefreshed()
		&& chat.Leaves == 0);
	session.MPGameMode = nullptr;
	Stack({});
}

void TestOtherLeftChatDialog()
{
	Seams seams;
	W21w::Chat chat;
	Mode mode;
	Mode selected;
	Channel channel(true);
	SessionClass & session = SessionClass::Instance;
	session.MPGameMode = &mode;
	Stack({{&Lobby, 0x113}, {&Talk, 0x6B}});
	WOL::TUser nobody = W21w::User("Nobody");

	// The chat dialog on top: the selected mode's slot in the session's
	// place. The lists' refresh stops at the chat dialog: the lobby below
	// it not refreshed.
	Selected = 0;
	SelectedMode = reinterpret_cast<std::intptr_t>(&selected);
	WOL::User_Left(&nobody);
	Check("chat dialog: the selected mode's slot", selected.Calls == 1 && mode.Calls == 0
		&& seams.UserLists() == 0 && WOL::Users.Count == 3 && NodeNameType::Array.Count == 3);
	Selected = -1;
	WOL::User_Left(&nobody);
	SelectedMode = 0;
	Selected = 2;
	WOL::User_Left(&nobody);
	Check("chat dialog: none selected, no mode", selected.Calls == 1 && mode.Calls == 0
		&& seams.UserLists() == 0 && !seams.RowsRefreshed());
	Selected = -1;
	session.MPGameMode = nullptr;
	Stack({});
}

void TestOtherLeftGuest()
{
	Seams seams;
	W21w::Chat chat;
	Channel channel(false);
	int const observerRow = NetShare::ObserverRow;
	NetShare::ObserverRow = -1;
	Stack({{&Guest, 0xC9}});
	WOL::TUser me = W21w::User("Me");

	// The host (the first user; its node is NodeNameType::Array's first,
	// row 0) left: the guest leaves the channel, the first node's row
	// enabled again (the guest's dialog asked for its controls).
	WOL::User_Left(&me);
	bool askedGuest = false;
	for (auto const & asked : Asked) {
		askedGuest = askedGuest || (asked.first == &Guest && asked.second == GDlgSupp::ControlAId(0));
	}
	Check("guest: the host gone, the channel left, the guest's rows refreshed once", chat.Leaves == 1
		&& WOL::Users.Count == 2 && NodeNameType::Array.Count == 2 && seams.RowsRefreshed());
	Check("guest: its own row enabled again", askedGuest);
	Check("guest: no slot list, the host's node deleted", chat.PublicOptions.empty()
		&& NodeNameType::Array.Items[0] == channel.Bob);
	NetShare::ObserverRow = observerRow;
	Stack({});
}

void TestOtherLeftNoChannel()
{
	Seams seams;
	W21w::Chat chat;
	Channel channel(false);
	WOL::Channel.type = 0;
	Stack({{&Lobby, 0x113}});
	WOL::TUser me = W21w::User("me"); // the list compared without case
	WOL::User_Left(&me);
	Check("no channel: the entry removed, refresh, return", WOL::Users.Count == 2
		&& std::strcmp(WOL::GameSeats[0].Name, "Me") == 0 && NodeNameType::Array.Count == 3 && chat.Leaves == 0
		&& seams.UserLists() == 1 && Enabled.empty());

	// After the game started: nothing.
	WOL::GamePhase = 2;
	WOL::TUser cat = W21w::User("Cat");
	WOL::User_Left(&cat);
	Check("started: nothing", WOL::Users.Count == 2 && seams.UserLists() == 1);
	WOL::GamePhase = 0;

	// Not in the list: the rows still refreshed, the list kept.
	WOL::TUser ghost = W21w::User("Ghost");
	WOL::User_Left(&ghost);
	Check("unknown: the list kept, a refresh", WOL::Users.Count == 2 && seams.UserLists() == 2);
	Stack({});
}

} // namespace

int main()
{
	// The active ladder table the lists and sinks read unchecked (FIX
	// WOLLobbyNoLadders), lent in both builds: an empty one, nobody ranked.
	static Dictionary<Wstring, WOL::TLadder> noLadders(8, &NetShare::HashName);
	WOL::ActiveLadders = &noLadders;
	RulesClass::Instance = new RulesClass;
	// The placeholders apart from one another and from null (an empty row
	// is then "@Waiting@").
	static NodeNameType placeholders[6]{};
	NetShare::OpenSlot = &OpenNode;
	NetShare::ClosedSlot = &placeholders[0];
	NetShare::WaitingSlot = &placeholders[1];
	NetShare::EasyAISlot = &placeholders[2];
	NetShare::NormalAISlot = &placeholders[3];
	NetShare::HardAISlot = &placeholders[4];
	NodeNameType::OpenObserverSlot = &placeholders[5];
	Name(OpenNode.Name, u"Open");
	Add_Pictures();
	Platform::DialogItemHandler = &Item;
	Platform::SendMessageHandler = &Send;
	Platform::PostMessageHandler = &Post;
	Platform::ShowWindowHandler = &Show;
	Platform::EnableWindowHandler = &Enable;
	Platform::FocusHandler = &Focus;
	Platform::DestroyWindowHandler = &Destroy;
	InitialValues::g_b73e40 = "Me";

	TestGotPing();
	TestRowPings();
	TestSlotList();
	TestLocalLeft();
	TestOtherLeftHost();
	TestOtherLeftChatDialog();
	TestOtherLeftGuest();
	TestOtherLeftNoChannel();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
