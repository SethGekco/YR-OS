// The online lobby's channel list filled again (wave 21b, upper range):
// nothing without the lobby dialog (0x113); with it, the selected and top
// items' texts kept (0x623F00), the list held (0x49D), emptied and filled
// from WOL::Channels - the open channels first, then the full ones (in
// observer mode those with an observer seat open first), in the sort
// mode's order (0 listed, 1 reversed, 15 ping highest first, others ping
// lowest first with no ping last; 2 to 13 twice, by Channel_Hidden's
// groups, 12 with its groups the other way round), internet channels with
// the reserved bit 0x800 left out. Each row: its name ("%hs %d/%d": users
// with the ExInfo's computers, less a taken observer seat; the limit one
// less with an observer seat) with the channel's place as its data, and
// five cells (the name, grey when full; the kind's picture; the password;
// the lock or open observer seat; the ping, "???" without one). The kept
// selection found again (LB_SETCURSEL even when lost), the top one only
// when found, the list let go, repainted, the focus to the input when the
// lobby is on top. The cell constructor (0x600630) and the item text
// getter (0x623F00) alone too. The list box, the pictures and the string
// table are stand-ins. Expected values by hand from the disassembly.
// VERIFIES 0x781480
// VERIFIES 0x781130
// VERIFIES 0x600630
// VERIFIES 0x623F00
// VERIFIES 0x77B980
#include "w20w_strings.h"

#include "graphics/surface.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/dictionary.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"
#include "ui/ui.h"
#include "wol/channelusers.h"
#include "wol/lists.h"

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
		std::printf("FAIL: %s\n", what);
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

std::string Str(char const * text)
{
	return text != nullptr ? text : "";
}

// --- the pictures -----------------------------------------------------------

using PictureDict = Dictionary<Wstring, PCX::Entry>;
char const * const PictureNames[7] = {"gt18.pcx", "wolclan.pcx", "woltrny.pcx", "wolpriv.pcx", "wolreslk.pcx",
	"wolrslkob.pcx", "wolob.pcx"};
PictureDict::Node PictureNodes[7];
BSurface * Pictures[7] = {};
PictureDict::Node * PictureBucket[1];

unsigned HashNothing(Wstring const &)
{
	return 0;
}

void Load_Pictures()
{
	for (int i = 0; i < 7; ++i) {
		Pictures[i] = new BSurface(2, 2);
		PictureNodes[i].Key = PictureNames[i];
		PictureNodes[i].Value.Surface = Pictures[i];
		PictureNodes[i].Next = i < 6 ? &PictureNodes[i + 1] : nullptr;
	}
	PictureDict & dict = PCX::Instance.Pictures;
	PictureBucket[0] = &PictureNodes[0];
	dict.Table = PictureBucket;
	dict.TableSize = 1;
	dict.TableBits = 0;
	dict.HashFunction = &HashNothing;
	dict.Count = 7;
}

std::string Picture_Name(void const * image)
{
	for (int i = 0; i < 7; ++i) {
		if (image == Pictures[i]) {
			return PictureNames[i];
		}
	}
	return image == nullptr ? "-" : "?";
}

// --- the list box -----------------------------------------------------------

struct Cell
{
	int Column;
	int Row;
	int Kind;
	std::string Label;
	std::string Text;
	int Color;
	std::string Image;
	int Extra;

	bool operator==(Cell const & other) const
	{
		return Column == other.Column && Row == other.Row && Kind == other.Kind && Label == other.Label
			&& Text == other.Text && Color == other.Color && Image == other.Image && Extra == other.Extra;
	}
};

struct ListBox
{
	std::vector<std::string> Items;
	std::vector<std::intptr_t> Data;
	std::intptr_t Current = -1;
	std::intptr_t Top = 0;
	std::vector<Cell> Cells;
	std::vector<std::string> Log;
};

ListBox box;
char lobbyWindow = 0;
char listWindow = 0;
char inputWindow = 0;
char otherWindow = 0;
void * const Lobby = &lobbyWindow;
void * const List = &listWindow;
void * const Input = &inputWindow;
std::vector<void *> Focused;

std::intptr_t Send(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (window != List) {
		return 0;
	}
	std::size_t const index = wParam;
	switch (message) {
	case 0x188: // LB_GETCURSEL
		return box.Current;
	case 0x18E: // LB_GETTOPINDEX
		return box.Top;
	case 0x18A: // LB_GETTEXTLEN
		return index < box.Items.size() ? static_cast<std::intptr_t>(box.Items[index].size()) : -1;
	case 0x4B7: // the narrow text
		if (index < box.Items.size()) {
			std::strcpy(reinterpret_cast<char *>(lParam), box.Items[index].c_str());
			return static_cast<std::intptr_t>(box.Items[index].size());
		}
		return -1;
	case 0x184: // LB_RESETCONTENT
		box.Log.push_back("reset");
		box.Items.clear();
		box.Data.clear();
		return 0;
	case 0x4C7: // a row added, its narrow text
		box.Items.push_back(reinterpret_cast<char const *>(lParam));
		box.Data.push_back(0);
		box.Log.push_back(std::string("add ") + box.Items.back());
		return static_cast<std::intptr_t>(box.Items.size()) - 1;
	case 0x19A: // LB_SETITEMDATA
		if (index < box.Data.size()) {
			box.Data[index] = lParam;
		}
		return 0;
	case 0x4A8: { // a cell
		NetShare::ListCell const * const cell = reinterpret_cast<NetShare::ListCell const *>(lParam);
		box.Cells.push_back(Cell{static_cast<int>(wParam & 0xFFFF), static_cast<int>(wParam >> 16), cell->Kind,
			Narrow(cell->Label.PeekBuffer()), Narrow(cell->Text.PeekBuffer()), cell->Color,
			Picture_Name(cell->Image), cell->Extra});
		return 0;
	}
	case 0x4C5: { // the row of a narrow text
		std::string const text = lParam != 0 ? reinterpret_cast<char const *>(lParam) : "";
		box.Log.push_back("find " + text);
		for (std::size_t i = 0; i < box.Items.size(); ++i) {
			if (box.Items[i] == text) {
				return static_cast<std::intptr_t>(i);
			}
		}
		return -1;
	}
	case 0x186: // LB_SETCURSEL
		box.Log.push_back("cursel " + std::to_string(static_cast<std::intptr_t>(wParam)));
		box.Current = static_cast<std::intptr_t>(wParam);
		return 0;
	case 0x197: // LB_SETTOPINDEX
		box.Log.push_back("top " + std::to_string(static_cast<std::intptr_t>(wParam)));
		box.Top = static_cast<std::intptr_t>(wParam);
		return 0;
	case 0x49D:
		box.Log.push_back("hold " + std::to_string(lParam));
		return 0;
	default:
		box.Log.push_back("message " + std::to_string(message));
		return 0;
	}
}

void * Item(void * dialog, int id)
{
	if (dialog != Lobby) {
		return nullptr;
	}
	return id == 0x6EE ? List : id == 0x540 ? Input : nullptr;
}

void Lobby_Dialog(bool onTop)
{
	UI::DialogStack[0] = UI::DialogStackEntry{Lobby, 0x113};
	UI::DialogStack[1] = UI::DialogStackEntry{&otherWindow, 0x6B};
	UI::DialogCount = onTop ? 1 : 2;
	UI::TopDialog = onTop ? Lobby : &otherWindow;
	UI::TopDialogValue = onTop ? 0x113 : 0x6B;
}

// --- the channels -----------------------------------------------------------

WOL::TChannel Table[5];

void Channel(int place, char const * name, int max, int current, int latency, char const * exInfo)
{
	WOL::TChannel & channel = Table[place];
	channel = WOL::TChannel{};
	std::strcpy(channel.name, name);
	channel.maxUsers = max;
	channel.currentUsers = current;
	channel.latency = latency;
	std::strcpy(channel.exInfo, exInfo);
}

// alpha 2/4 (a password, ping 120), beta 2/2 (full, no ping), gamma 2/5
// (a computer, an observer seat open, a resource lock, ping 50), delta 2/2
// (its observer seat taken: full, ping 300), eps 1/4 (reserved 0x800,
// ping 10).
void Channels()
{
	Channel(0, "alpha", 4, 2, 120, "1,2,0,0,0,map");
	Table[0].flags = 0x100;
	Channel(1, "beta", 2, 2, -1, "1,2,0,0,0,x");
	Channel(2, "gamma", 6, 1, 50, "1,2,1,0,1,y");
	Table[2].reserved = 0x200;
	Channel(3, "delta", 3, 3, 300, "1,2,0,1,0,z");
	Channel(4, "eps", 4, 1, 10, "1,2,0,0,0,q");
	Table[4].reserved = 0x800;
	WOL::Channels.Items = Table;
	WOL::Channels.Count = 5;
	WOL::Channels.Capacity = 5;
}

std::vector<std::string> Rows()
{
	return box.Items;
}

void Fresh(std::vector<std::string> items, std::intptr_t current, std::intptr_t top)
{
	box = ListBox{};
	box.Items = std::move(items);
	box.Data.assign(box.Items.size(), 0);
	box.Current = current;
	box.Top = top;
	Focused.clear();
	WOL::ChannelListRefreshed = false;
}

// --- the cases --------------------------------------------------------------

void TestNoLobby()
{
	UI::DialogCount = 0;
	UI::TopDialog = nullptr;
	Fresh({"old"}, 0, 0);
	WOL::Refresh_Channel_List();
	Check("no lobby: nothing", box.Log.empty() && box.Items.size() == 1 && !WOL::ChannelListRefreshed
		&& Focused.empty());
}

void TestListed()
{
	Lobby_Dialog(true);
	SessionClass::Instance.GameMode = 3;
	WOL::ChannelSortMode = 0;
	Fresh({"zzz", "beta"}, 1, 0);
	WOL::Refresh_Channel_List();
	Check("listed: open first, then full", Rows() == std::vector<std::string>{"alpha", "gamma", "eps", "beta", "delta"});
	Check("listed: each row's data its place", box.Data == std::vector<std::intptr_t>{0, 2, 4, 1, 3});
	Check("listed: the flag", WOL::ChannelListRefreshed);
	std::vector<Cell> const expected = {
		{0, 0, 1, "alpha 2/4", "", -1, "-", -1},
		{1, 0, 2, "alpha 2/4", "", -1, "gt18.pcx", -1},
		{2, 0, 2, "alpha 2/4", "pw", -1, "wolpriv.pcx", -1},
		{3, 0, 0, "", "", -1, "wolpriv.pcx", -1},
		{4, 0, 3, "", "120 ms", -1, "wolpriv.pcx", 120},
		{0, 1, 1, "gamma 2/5", "", -1, "-", -1},
		{1, 1, 2, "gamma 2/5", "", -1, "gt18.pcx", -1},
		{2, 1, 0, "gamma 2/5", "", -1, "gt18.pcx", -1},
		{3, 1, 2, "", "", -1, "wolrslkob.pcx", -1},
		{4, 1, 3, "", "50 ms", -1, "wolrslkob.pcx", 50},
		{0, 2, 1, "eps 1/4", "", -1, "-", -1},
		{1, 2, 2, "eps 1/4", "", -1, "gt18.pcx", -1},
		{2, 2, 0, "eps 1/4", "", -1, "gt18.pcx", -1},
		{3, 2, 0, "", "", -1, "gt18.pcx", -1},
		{4, 2, 3, "", "10 ms", -1, "gt18.pcx", 10},
		{0, 3, 1, "beta 2/2", "", 0x808080, "-", -1},
		{1, 3, 2, "beta 2/2", "", 0x808080, "gt18.pcx", -1},
		{2, 3, 0, "beta 2/2", "", 0x808080, "gt18.pcx", -1},
		{3, 3, 0, "", "", 0x808080, "gt18.pcx", -1},
		{4, 3, 1, "???", "-1 ms", 0x808080, "gt18.pcx", -1},
		{0, 4, 1, "delta 2/2", "", 0x808080, "-", -1},
		{1, 4, 2, "delta 2/2", "", 0x808080, "gt18.pcx", -1},
		{2, 4, 0, "delta 2/2", "", 0x808080, "gt18.pcx", -1},
		{3, 4, 0, "", "", 0x808080, "gt18.pcx", -1},
		{4, 4, 3, "", "300 ms", 0x808080, "gt18.pcx", 300},
	};
	Check("listed: the cells", box.Cells == expected);
	if (!(box.Cells == expected)) {
		for (Cell const & cell : box.Cells) {
			std::printf("  %d %d %d '%s' '%s' %d %s %d\n", cell.Column, cell.Row, cell.Kind, cell.Label.c_str(),
				cell.Text.c_str(), cell.Color, cell.Image.c_str(), cell.Extra);
		}
	}
	// The selected "beta" found again (row 3); the top "zzz" lost.
	std::vector<std::string> const tail(box.Log.end() - 5, box.Log.end());
	Check("listed: held, emptied", box.Log.size() > 6 && box.Log[0] == "hold 1" && box.Log[1] == "reset");
	Check("listed: the kept items", tail == std::vector<std::string>{"find beta", "cursel 3", "find zzz", "hold 0",
		"invalidate"});
	Check("listed: the focus to the input", Focused == std::vector<void *>{Input});

	// The selection lost too: LB_SETCURSEL -1; the top found; the lobby
	// not on top: no focus.
	Lobby_Dialog(false);
	Fresh({"gamma", "nope"}, 1, 0);
	WOL::Refresh_Channel_List();
	std::vector<std::string> const tail2(box.Log.end() - 6, box.Log.end());
	Check("lost: -1 selected, the top found", tail2 == std::vector<std::string>{"find nope", "cursel -1", "find gamma",
		"top 1", "hold 0", "invalidate"});
	Check("lost: no focus", Focused.empty());
}

std::vector<std::string> Order(int mode, int gameMode, int observer)
{
	Lobby_Dialog(true);
	SessionClass::Instance.GameMode = gameMode;
	Game::ObserverMode = observer;
	WOL::ChannelSortMode = mode;
	Fresh({}, -1, 0);
	WOL::Refresh_Channel_List();
	Game::ObserverMode = 0;
	return Rows();
}

void TestOrders()
{
	using Names = std::vector<std::string>;
	Check("reversed", Order(1, 3, 0) == Names{"eps", "gamma", "alpha", "delta", "beta"});
	Check("ping lowest first, none last", Order(14, 3, 0) == Names{"eps", "gamma", "alpha", "delta", "beta"});
	Check("ping highest first", Order(15, 3, 0) == Names{"alpha", "gamma", "eps", "delta", "beta"});
	Check("mode 2: passwords first", Order(2, 3, 0) == Names{"alpha", "eps", "gamma", "delta", "beta"});
	Check("mode 3: passwords last", Order(3, 3, 0) == Names{"eps", "gamma", "alpha", "delta", "beta"});
	// Observer mode: the channels with a seat open and free first; every
	// other one grey.
	Check("observer: the open seat first", Order(0, 3, 1) == Names{"gamma", "alpha", "beta", "delta", "eps"});
	bool grey = true;
	for (Cell const & cell : box.Cells) {
		if (cell.Column == 0) {
			grey = grey && (cell.Row == 0 ? cell.Color == -1 : cell.Color == 0x808080);
		}
	}
	Check("observer: the others grey", grey);

	// The internet: eps left out (0x800); alpha a clan game, delta a
	// tournament. Mode 12 shows the ones that fail its test first.
	Table[0].reserved = 0x100;
	Table[3].tournament = 1;
	Check("mode 12: the plain ones first", Order(12, 4, 0) == Names{"gamma", "alpha", "beta", "delta"});
	Check("mode 13: the clan and tournament games first", Order(13, 4, 0) == Names{"alpha", "gamma", "delta", "beta"});
	Check("mode 10: the clan game first", Order(10, 4, 0) == Names{"alpha", "gamma", "delta", "beta"});
	Order(0, 4, 0);
	std::vector<std::string> kinds;
	for (Cell const & cell : box.Cells) {
		if (cell.Column == 1) {
			kinds.push_back(cell.Image + ":" + cell.Text);
		}
	}
	Check("internet: the kinds' pictures", kinds == std::vector<std::string>{"wolclan.pcx:clan", "gt18.pcx:",
		"gt18.pcx:", "woltrny.pcx:tourney"});
	// The same mode 12 on a LAN: no channel passes.
	Check("mode 12 on a LAN: one group", Order(12, 3, 0) == Names{"eps", "gamma", "alpha", "delta", "beta"});
	Table[0].reserved = 0;
	Table[3].tournament = 0;
}

void TestHidden()
{
	WOL::TChannel plain;
	WOL::TChannel locked;
	locked.reserved = 0x400;
	SessionClass::Instance.GameMode = 3;
	WOL::ChannelSortMode = 6;
	Check("mode 6: a lock in group 0", !WOL::Channel_Hidden(&locked, 0, 0, 0) && WOL::Channel_Hidden(&locked, 1, 0, 0)
		&& WOL::Channel_Hidden(&plain, 0, 0, 0) && !WOL::Channel_Hidden(&plain, 1, 0, 0));
	WOL::ChannelSortMode = 5;
	Check("mode 5: a seat in group 1", WOL::Channel_Hidden(&plain, 0, 0, 1) && !WOL::Channel_Hidden(&plain, 1, 1, 0)
		&& !WOL::Channel_Hidden(&plain, 0, 0, 0));
	Check("mode 5: group 2 never", !WOL::Channel_Hidden(&plain, 2, 0, 0) && !WOL::Channel_Hidden(&plain, 2, 1, 1));
	WOL::ChannelSortMode = 14;
	Check("mode 14: never", !WOL::Channel_Hidden(&plain, 0, 0, 0) && !WOL::Channel_Hidden(&plain, 1, 0, 0));
	WOL::ChannelSortMode = 0;
}

void TestHelpers()
{
	alignas(NetShare::ListCell) unsigned char storage[sizeof(NetShare::ListCell)];
	std::memset(storage, 0x5A, sizeof storage);
	NetShare::ListCell * const cell = OwnerDraw::Construct_List_Cell(storage);
	Check("cell: made in place", static_cast<void *>(cell) == static_cast<void *>(storage) && cell->Kind == 0
		&& cell->Color == -1 && cell->Image == nullptr && cell->Extra == -1 && Narrow(cell->Label.PeekBuffer()).empty()
		&& Narrow(cell->Text.PeekBuffer()).empty());
	cell->~ListCell();

	Fresh({"one", "", "three"}, -1, 0);
	Wstring text;
	text = "before";
	std::intptr_t const answer = OwnerDraw::Get_List_Item_Text(List, 2, &text);
	Check("item text: the narrow text", answer == 5 && Str(text.PeekBuffer()) == "three");
	Check("item text: empty", OwnerDraw::Get_List_Item_Text(List, 1, &text) == 0 && Str(text.PeekBuffer()).empty());
}

} // namespace

int main()
{
	W20wStrings::Scope strings({
		{"WOL:GamePing", u"%d ms"},
		{"TXT_GAME_PASSWORD", u"pw"},
		{"TXT_BATTLECLAN_GAME", u"clan"},
		{"TXT_TOURNAMENT_GAME", u"tourney"},
	});
	Platform::DialogItemHandler = &Item;
	Platform::SendMessageHandler = &Send;
	Platform::FocusHandler = [](void * window) -> void * {
		Focused.push_back(window);
		return nullptr;
	};
	Platform::InvalidateRectHandler = [](void * window, void const * rect, int erase) {
		if (window == List && rect == nullptr && erase == 0) {
			box.Log.push_back("invalidate");
		}
		return 1;
	};
	Load_Pictures();
	WOL::ChannelNameColumn = 0;
	WOL::ChannelKindColumn = 1;
	WOL::ChannelPasswordColumn = 2;
	WOL::ChannelLockColumn = 3;
	WOL::ChannelPingColumn = 4;
	Channels();

	TestNoLobby();
	TestListed();
	TestOrders();
	TestHidden();
	TestHelpers();

	WOL::Channels.Items = nullptr;
	WOL::Channels.Count = 0;
	WOL::Channels.Capacity = 0;
	PCX::Instance.Pictures.Table = nullptr;
	PCX::Instance.Pictures.TableSize = 0;
	PCX::Instance.Pictures.Count = 0;
	Platform::DialogItemHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	Platform::FocusHandler = nullptr;
	Platform::InvalidateRectHandler = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
