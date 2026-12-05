// The LAN lobby's two dialog procedures (wave 24d, dialogs):
// NetShare::LAN_Dialog_Proc (0x5DDBD0) and NetShare::Host_Lobby_Proc
// (0x5DE520), pinned by tests/w26c03_lobbyprocs_test.cpp, on the stage of
// tests/w23d_stage.h (GetDlgItem answers 0x10000 + id) in the lobby
// (SessionClass::InLobby). The paths that send packets (a new name, the
// games' selection changed, the dialog's start, a combo changed, the map
// chosen) and the one that writes RA2MD.INI (leave) are left to the lobby
// tests that carry the channel; the paths here change the lobby's state,
// the session's options and the controls. Expected values by hand from
// the disassembly.
#include "w23d_stage.h"

#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "ipx/modemlobby.h"
#include "lobby/lobbymain.h"
#include "lobby/lobbypackets.h"
#include "platform/windowtree.h"
#include "runtime/structures.h"
#include "session/netsharequery.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "ui/dialogshims.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"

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

void * const Dialog = &W23dStage::Windows[1];

// What the stage's controls answer.
std::u16string NameText;
std::intptr_t Selected = -1;
std::intptr_t ObserverCheck = 0;
std::vector<std::u16string> Texts;

std::intptr_t Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (window == W23dStage::Item(0x541) && message == 0x4B3) {
		std::u16string const text = NameText.substr(0, wParam - 1);
		std::memcpy(reinterpret_cast<void *>(lParam), text.c_str(), (text.size() + 1) * sizeof(char16_t));
		return static_cast<std::intptr_t>(text.size());
	}
	if (message == 0x4B2) {
		Texts.emplace_back(reinterpret_cast<char16_t const *>(lParam));
		return 0;
	}
	if (window == W23dStage::Item(0x549) && message == 0x188) {
		return Selected;
	}
	if (window == W23dStage::Item(0x760) && message == 0xF0) {
		return ObserverCheck;
	}
	if (message == 0x400) { // TBM_GETPOS
		int const id = static_cast<int>(reinterpret_cast<std::uintptr_t>(window)) - 0x10000;
		switch (id) {
		case 0x732:
			return 2;
		case 0x529:
			return 4;
		case 0x402:
			return 10000;
		case 0x54F:
			return 9;
		default:
			return 0;
		}
	}
	return 0;
}

void Fresh()
{
	W23dStage::Log.clear();
	Texts.clear();
}

bool Sent(W23dStage::Call const & call, void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return call.Kind == 'S' && call.Window == window && call.Message == message && call.WParam == wParam
		&& call.LParam == lParam;
}

std::intptr_t Lan(unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return NetShare::LAN_Dialog_Proc(Dialog, message, wParam, lParam);
}

std::intptr_t Lan_Command(int id, unsigned code)
{
	return Lan(0x111, static_cast<std::uintptr_t>(id) | (code << 16), reinterpret_cast<std::intptr_t>(W23dStage::Item(id)));
}

std::intptr_t Host(unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return NetShare::Host_Lobby_Proc(Dialog, message, wParam, lParam);
}

std::intptr_t Host_Command(int id, unsigned code)
{
	return Host(0x111, static_cast<std::uintptr_t>(id) | (code << 16), reinterpret_cast<std::intptr_t>(W23dStage::Item(id)));
}

// The dialog and its name edit disabled, in that order.
bool Disabled_Both()
{
	std::vector<W23dStage::Call> const enabled = W23dStage::Calls('E');
	return enabled.size() == 2 && enabled[0].Window == Dialog && enabled[0].WParam == 0
		&& enabled[1].Window == W23dStage::Item(0x541) && enabled[1].WParam == 0;
}

std::vector<int> TabCalls;
std::vector<void *> Focused;
Point2D TooltipPoint{-1, -1};

void TestLanButtons()
{
	using namespace NetShare;
	Check("lan: WM_ERASEBKGND 1", Lan(0x14) == 1);
	Check("lan: another message 0", Lan(0x201) == 0);
	Check("lan: another id 0", Lan_Command(0x5AA, 0) == 0);

	Fresh();
	Game::ObserverMode = 1;
	Lan_Command(0x6CC, 0);
	Check("lan: host, as an observer", LobbyResult == 0x6CC && HostAsObserver);
	Game::ObserverMode = 0;
	Lan_Command(0x6CC, 0);
	Check("lan: host, as a player", LobbyResult == 0x6CC && !HostAsObserver);
	Check("lan: host, no message", W23dStage::Log.empty());

	Fresh();
	Lan_Command(0x6CD, 0);
	Check("lan: join, disabled, 0x6CD", LobbyResult == 0x6CD && Disabled_Both());
	Fresh();
	Lan_Command(0x6CE, 0);
	Check("lan: observe, disabled, 0x6CE", LobbyResult == 0x6CE && Disabled_Both());
	LobbyResult = 0;

	// The observer choices: 0x760's check, turned for 0x75F.
	Fresh();
	ObserverCheck = 1;
	Lan_Command(0x760, 0);
	Check("lan: 0x760 checked, observer", Game::ObserverMode == 1);
	Check("lan: 0x760 asked", W23dStage::Log.size() == 1 && Sent(W23dStage::Log[0], W23dStage::Item(0x760), 0xF0, 0, 0));
	Lan_Command(0x75F, 0);
	Check("lan: 0x75F, 0x760 checked, player", Game::ObserverMode == 0);
	ObserverCheck = 0;
	Lan_Command(0x75F, 0);
	Check("lan: 0x75F, 0x760 clear, observer", Game::ObserverMode == 1);
	Lan_Command(0x760, 0);
	Check("lan: 0x760 clear, player", Game::ObserverMode == 0);
}

void TestLanGames()
{
	using namespace NetShare;
	SessionClass & session = SessionClass::Instance;
	DynamicVectorClass<NodeNameType *> & games = session.unknown_vector_2824;
	NodeNameType * const first = new NodeNameType();
	NodeNameType * const second = new NodeNameType();
	std::memcpy(first->Name, u"", sizeof u"");
	std::memcpy(second->Name, u"Big game", sizeof u"Big game");
	games.AddItem(first);
	games.AddItem(second);
	std::memcpy(Game::NetworkText, u"before", sizeof u"before");

	Fresh();
	LobbyState = 1;
	PlayerListMode = 0;
	Selected = 1;
	Check("games: a lobby state above 0, 0", Lan_Command(0x549, 0) == 0);
	Check("games: a lobby state above 0, nothing", W23dStage::Log.empty() && PlayerListMode == 0);
	LobbyState = 0;
	OutsideGameLobby = true;
	Lan_Command(0x549, 0);
	Check("games: the second chosen, its name the network's", PlayerListMode == 1
		&& std::u16string(Game::NetworkText) == u"Big game");
	Check("games: the selection asked", W23dStage::Log.size() == 1
		&& Sent(W23dStage::Log[0], W23dStage::Item(0x549), 0x188, 0, 0));
	Selected = -1;
	PlayerListMode = 0;
	Lan_Command(0x549, 0);
	Check("games: no selection, nothing", PlayerListMode == 0 && std::u16string(Game::NetworkText) == u"Big game");
	Selected = 0;
	OutsideGameLobby = false;
	Lan_Command(0x549, 0);
	Check("games: inside a game's lobby, nothing", PlayerListMode == 0);
	OutsideGameLobby = true;
	Lan_Command(0x549, 0);
	Check("games: the first, an empty name", PlayerListMode == 0 && Game::NetworkText[0] == 0);

	// A double click joins: as Game::ObserverMode says.
	Fresh();
	Selected = 1;
	Game::ObserverMode = 1;
	Lan_Command(0x549, 2);
	Check("games: double click, observe", LobbyResult == 0x6CE && Disabled_Both() && PlayerListMode == 1);
	Fresh();
	Game::ObserverMode = 0;
	Lan_Command(0x549, 2);
	Check("games: double click, join", LobbyResult == 0x6CD && Disabled_Both());
	LobbyResult = 0;
	PlayerListMode = 0;
	games.Clear();
	delete first;
	delete second;
}

void TestLanName()
{
	using namespace NetShare;
	SessionClass & session = SessionClass::Instance;
	static int enabled = 1;
	Platform::WindowEnabledHandler = [](void *) { return enabled; };

	Fresh();
	enabled = 0;
	std::strcpy(session.Handle, "Ann");
	NameText = u"Bea";
	Check("name: disabled, 0", Lan_Command(0x541, 0) == 0);
	Check("name: disabled, nothing", W23dStage::Log.empty() && std::strcmp(session.Handle, "Ann") == 0);
	enabled = 1;
	LobbyResult = 0x6CD;
	Lan_Command(0x541, 0);
	Check("name: the lobby ending, nothing", W23dStage::Log.empty() && std::strcmp(session.Handle, "Ann") == 0);
	LobbyResult = 0;

	Fresh();
	NameText = u"Ann";
	Lan_Command(0x541, 0);
	Check("name: the same, only read (20)", W23dStage::Log.size() == 1
		&& W23dStage::Log[0].Window == W23dStage::Item(0x541) && W23dStage::Log[0].Message == 0x4B3
		&& W23dStage::Log[0].WParam == 20 && std::strcmp(session.Handle, "Ann") == 0);

	// Nothing but spaces: emptied in the edit too; the same as an empty
	// Handle.
	Fresh();
	session.Handle[0] = '\0';
	NameText = u"   ";
	Lan_Command(0x541, 0);
	Check("name: spaces, emptied", Texts == std::vector<std::u16string>{u""} && W23dStage::Calls('S').size() == 2
		&& session.Handle[0] == '\0');
	// A space after a letter is kept (only a text of spaces is emptied).
	Fresh();
	std::strcpy(session.Handle, " A");
	NameText = u" A";
	Lan_Command(0x541, 0);
	Check("name: a space then a letter, kept", Texts.empty() && std::strcmp(session.Handle, " A") == 0);
	session.Handle[0] = '\0';
	Platform::WindowEnabledHandler = nullptr;
}

void TestLanFocusAndTooltip()
{
	Platform::ParentHandler = [](void *) -> void * { return Dialog; };
	Platform::NextDialogTabItemHandler = [](void * dialog, void * control, int previous) -> void * {
		TabCalls.push_back(dialog == Dialog && control == W23dStage::Item(0x540) ? previous : -1);
		return W23dStage::Item(0x541);
	};
	Platform::FocusHandler = [](void * window) -> void * {
		Focused.push_back(window);
		return nullptr;
	};
	Check("tab: 0", Lan(0x4DB, 1, reinterpret_cast<std::intptr_t>(W23dStage::Item(0x540))) == 0);
	Lan(0x4DB, 0, reinterpret_cast<std::intptr_t>(W23dStage::Item(0x540)));
	Check("tab: back, then forward", TabCalls == std::vector<int>{1, 0});
	Check("tab: the next focused", Focused == std::vector<void *>{W23dStage::Item(0x541), W23dStage::Item(0x541)});
	Platform::ParentHandler = nullptr;
	Platform::NextDialogTabItemHandler = nullptr;
	Platform::FocusHandler = [](void *) -> void * { return nullptr; };

	// The tooltip: the point less the dialog's corner, no control there.
	Platform::WindowRectHandler = [](void *, LTRBStruct * rect) {
		*rect = LTRBStruct{100, 50, 740, 530};
		return 1;
	};
	Platform::ChildWindowFromPointHandler = [](void *, Point2D point, unsigned flags) -> void * {
		TooltipPoint = flags == 1 ? point : Point2D{-2, -2};
		return nullptr;
	};
	Fresh();
	Check("tooltip: 0", Lan(0x200, 0, (80 << 16) | 130) == 0);
	Check("tooltip: the point in the dialog", TooltipPoint.X == 30 && TooltipPoint.Y == 30);
	Check("tooltip: an empty text to 0x695", W23dStage::Log.size() == 1 && W23dStage::Log[0].Window == W23dStage::Item(0x695)
		&& W23dStage::Log[0].Message == 0x4B2 && Texts == std::vector<std::u16string>{u""});
	Fresh();
	TooltipPoint = Point2D{-1, -1};
	Check("host tooltip: WM_NCHITTEST 0", Host(0x84, 0, (60 << 16) | 0x8000) == 0);
	Check("host tooltip: the coordinates unsigned", TooltipPoint.X == 0x8000 - 100 && TooltipPoint.Y == 10);
	Check("host tooltip: an empty text", Texts == std::vector<std::u16string>{u""});
	Platform::WindowRectHandler = nullptr;
	Platform::ChildWindowFromPointHandler = nullptr;
}

void TestHostSliders()
{
	using namespace NetShare;
	SessionClass & session = SessionClass::Instance;
	GameOptionsClass & options = GameOptionsClass::Instance;
	options.CampDifficulty = 7;
	Fresh();
	Check("sliders: 0", Host(0x115, 0, reinterpret_cast<std::intptr_t>(W23dStage::Item(0x732))) == 0);
	Check("sliders: the difficulty", options.CampDifficulty == 2);
	Check("sliders: speed 6 - 4, money, units", session.Config.GameSpeed == 2 && session.Config.Money == 10000
		&& session.Config.UnitCount == 9);
	std::vector<W23dStage::Call> sent = W23dStage::Calls('S');
	Check("sliders: 0x732, 0x529, 0x402, 0x54F asked", sent.size() == 4
		&& Sent(sent[0], W23dStage::Item(0x732), 0x400, 0, 0) && Sent(sent[1], W23dStage::Item(0x529), 0x400, 0, 0)
		&& Sent(sent[2], W23dStage::Item(0x402), 0x400, 0, 0) && Sent(sent[3], W23dStage::Item(0x54F), 0x400, 0, 0));
	Fresh();
	options.CampDifficulty = 7;
	session.Config.Money = 0;
	Host(0x114, 0, reinterpret_cast<std::intptr_t>(W23dStage::Item(0x732)));
	Check("sliders: WM_HSCROLL the same", options.CampDifficulty == 2 && session.Config.Money == 10000
		&& W23dStage::Calls('S').size() == 4);
	Fresh();
	options.CampDifficulty = 7;
	session.Config.Money = 0;
	Host(0x115, 0, reinterpret_cast<std::intptr_t>(W23dStage::Item(0x54F)));
	Check("sliders: another slider, not the difficulty", options.CampDifficulty == 7 && session.Config.Money == 10000
		&& W23dStage::Calls('S').size() == 3);

	Fresh();
	session.Config.Money = 0;
	LobbyLaunched = true;
	Host(0x115, 0, reinterpret_cast<std::intptr_t>(W23dStage::Item(0x732)));
	Host(0x115, 0, reinterpret_cast<std::intptr_t>(W23dStage::Item(0x529)));
	Check("sliders: launched, nothing", W23dStage::Log.empty() && options.CampDifficulty == 7 && session.Config.Money == 0);
	LobbyLaunched = false;
}

void TestHostMessages()
{
	using namespace NetShare;
	SessionClass & session = SessionClass::Instance;
	Check("host: WM_ERASEBKGND 1", Host(0x14) == 1);
	Check("host: WM_DESTROY, no progress window, 0", Host(0x2) == 0);
	Check("host: another message 0", Host(0x201) == 0);

	Fresh();
	Check("host: 0x49B, 0", Host(0x49B, 0x5AA, 0x1234) == 0);
	Check("host: 0x49B, the control's text asked (0x7F)", W23dStage::Log.size() == 1
		&& Sent(W23dStage::Log[0], W23dStage::Item(0x5AA), 0x4B3, 0x7F, 0x1234));

	OwnerDraw::TooltipTextRequest request;
	request.Value = 3;
	request.Text = u"old";
	Check("host: tooltip request, no control, 1", Host(0x4E9, 0, reinterpret_cast<std::intptr_t>(&request)) == 1);
	Check("host: tooltip request, emptied", request.Text.Length() == 0);
	request.Control = W23dStage::Item(0x5AA);
	request.Value = -1;
	request.Text = u"old";
	Check("host: tooltip request, no value, 1", Host(0x4E9, 0, reinterpret_cast<std::intptr_t>(&request)) == 1
		&& request.Text.Length() == 0);

	// A row's combo changed only on CBN_SELCHANGE while not launched.
	Fresh();
	Check("host: side combo, code 0, 0", Host_Command(0x510, 0) == 0);
	Host_Command(0x522, 3);
	Host_Command(0x6A3, 0);
	Host_Command(0x76D, 0);
	Host_Command(0x411, 0);
	LobbyLaunched = true;
	Host_Command(0x510, 1);
	Host_Command(0x411, 1);
	Check("host: combos, nothing", W23dStage::Log.empty());
	Check("host: map, launched, 0", Host_Command(0x5AA, 0) == 0 && W23dStage::Log.empty());

	// Cancel while launched: nothing.
	LobbyResult = 0;
	Host_Command(2, 0);
	Check("host: cancel, launched, nothing", LobbyResult == 0 && W23dStage::Log.empty());
	LobbyLaunched = false;

	// Cancel: the options kept in LAN, the lobby left.
	Fresh();
	ModemLobby::Preview = nullptr;
	session.Config.GameSpeed = 3;
	session.Config.Money = 7500;
	session.Config.UnitCount = 4;
	session.LAN.GameSpeed = 0;
	Host_Command(2, 0);
	Check("host: cancel, 2", LobbyResult == 2 && !LobbyLaunched);
	Check("host: cancel, the options collected", session.LAN.GameSpeed == 3 && session.LAN.Credits == 7500
		&& session.LAN.UnitCount == 4);

	// Start: the button disabled, launched, the options collected.
	Fresh();
	LobbyResult = 0;
	session.Config.GameSpeed = 5;
	Host_Command(0x588, 0);
	std::vector<W23dStage::Call> const enabled = W23dStage::Calls('E');
	Check("host: start, 0x588", LobbyResult == 0x588 && LobbyLaunched);
	Check("host: start, the button disabled", enabled.size() == 1 && enabled[0].Window == W23dStage::Item(0x588)
		&& enabled[0].WParam == 0);
	Check("host: start, the options collected", session.LAN.GameSpeed == 5);
	LobbyLaunched = false;
	LobbyResult = 0;
}

} // namespace

int main()
{
	SessionClass::Instance.InLobby = true;
	W23dStage::Install();
	W23dStage::Answer = Answer;
	TestLanButtons();
	TestLanGames();
	TestLanName();
	TestLanFocusAndTooltip();
	TestHostSliders();
	TestHostMessages();
	W23dStage::Remove();
	SessionClass::Instance.InLobby = false;
	Game::ObserverMode = 0;
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
