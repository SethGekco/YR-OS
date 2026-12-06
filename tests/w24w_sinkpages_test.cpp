// The chat sink's pages (wave 24w): Selected_Pager_Name takes the name
// from the first "(name) ..." line from the selection down (every '('
// dropped), else the selected buddy's; OnPaged and OnPagedUnicode give
// nothing for a failure or talk not shown; outside a game frame the line
// "(name) text" goes to control 0x5B5's chat output of the dialogs passed
// and to the chat output 0x53F of the first that has one, or to the page
// reply dialog 0x11E opened for it, whose reply line gets the pager name;
// in a game frame only control 0x5B5's chat output gets it (OnPaged also
// keeps the name and starts PagedTimer with 300 ticks); while away the away
// message is paged back. The sink is W20wSinks's, its slots called by
// their qualified names. Expected values by hand from the disassembly.
// Not covered: the message list's lines (no font in the test, so none are
// made) and the sound (no voices).
// VERIFIES 0x79DA90
// VERIFIES 0x7A9200
// VERIFIES 0x7A9550
#include "drawing/drawing.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "platform/window.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "runtime/systemtimer.h"
#include "session/wol.h"
#include "session/wolaway.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "wol/sinkpages.h"
#include "w20w_chatlist.h"
#include "w20w_sinks.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "w23d_stage.h"
#include "wol/chatfilter.h"
#include "wol/eventsinks.h"
#include "wol/sinkpages.h"
#include "wol/sinkusers.h"
#include "w24m_g1_standins.h" // a mouse and a glyphless game font (FIX MessageBoxMouseNull, ChatTextFontNull)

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

std::u16string Wide(WideChar const * text)
{
	std::u16string out;
	while (text != nullptr && *text != 0) {
		out.push_back(static_cast<char16_t>(*text++));
	}
	return out;
}

// The hidden surface the dialog frame is drawn on (Draw_Dialog_Frame of
// null, before the page reply dialog opens), as tests/w23w_buddy_test.cpp's.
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

void Frame_Setup(Frame & hidden)
{
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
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
	DSurface::Hidden = &hidden;
}

// A chat object that keeps the private wide messages sent.
struct PageChat : W21w::Chat
{
	std::vector<std::pair<std::string, std::u16string>> Replies;

	long OPENYR_SYSTEM_CALL RequestPrivateUnicodeMessage(WOL::TUser * users, WideChar * message) override
	{
		Replies.emplace_back(users->name, Wide(message));
		return 0;
	}
};

// Two dialogs of the test's own: the lobby (its chat output 0x53F and
// reply line 0x718) and a game dialog (only the other chat output 0x5B5);
// a dialog the stage opens has a chat output and a reply line too.
char Lobby = 0;
char Game = 0;
char Reply = 0;
char Pages = 0;
W20wChat::Box OutLobby;
W20wChat::Box OutGame;
W20wChat::Box OutPage;
std::vector<std::string> Replied;

// The pager list for Selected_Pager_Name: its lines and selection.
std::vector<std::u16string> PageLines;
std::intptr_t PageSelected = -1;

bool Stage_Window(void * window)
{
	return W23dStage::Index_Of(window) >= 0;
}

void * Item(void * dialog, int id)
{
	if (dialog == &Lobby || Stage_Window(dialog)) {
		if (id == 0x53F) {
			return dialog == &Lobby ? &OutLobby : &OutPage;
		}
		if (id == 0x718) {
			return &Reply;
		}
	}
	if (dialog == &Game && id == 0x5B5) {
		return &OutGame;
	}
	return nullptr;
}

std::intptr_t Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (window == &Reply && message == 0x4B4) {
		Replied.emplace_back(reinterpret_cast<char const *>(lParam));
		return 0;
	}
	if (window != &Pages) {
		return 0;
	}
	switch (message) {
	case 0x188: // LB_GETCURSEL
		return PageSelected;
	case 0x18B: // LB_GETCOUNT
		return static_cast<std::intptr_t>(PageLines.size());
	case 0x18A: // LB_GETTEXTLEN
		return wParam < PageLines.size() ? static_cast<std::intptr_t>(PageLines[wParam].size()) : 0;
	case 0x4B6: { // the wide text
		std::u16string const & line = PageLines[wParam];
		auto * const out = reinterpret_cast<char16_t *>(lParam);
		std::memcpy(out, line.c_str(), (line.size() + 1) * sizeof(char16_t));
		return static_cast<std::intptr_t>(line.size());
	}
	default:
		return 0;
	}
}

// The chat outputs keep no texts for a reader: an item's text read
// (LB_GETTEXTLEN, the owner-draw wide read 0x4B6) is empty. Unanswered,
// Selected_Pager_Name read its uncleared block as it was (as the
// executable would), which held a freed line's text on Windows' heap.
std::intptr_t Boxes_Send(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (W20wChat::Find(window) != nullptr && message == 0x4B6) {
		*reinterpret_cast<WideChar *>(lParam) = 0;
		return 0;
	}
	return W20wChat::Send(window, message, wParam, lParam);
}

std::vector<std::u16string> Lines(W20wChat::Box const & box)
{
	std::vector<std::u16string> lines;
	for (W20wChat::Box::Item const & item : box.Items) {
		lines.push_back(item.Text);
	}
	return lines;
}

void Clear_Outputs()
{
	OutLobby.Items.clear();
	OutGame.Items.clear();
	OutPage.Items.clear();
	Replied.clear();
}

void Stack(std::vector<void *> const & dialogs)
{
	UI::DialogCount = static_cast<int>(dialogs.size());
	for (std::size_t i = 0; i < dialogs.size(); ++i) {
		UI::DialogStack[i] = UI::DialogStackEntry{dialogs[i], 0xD0 + static_cast<int>(i)};
	}
	UI::TopDialog = dialogs.empty() ? nullptr : dialogs.back();
}

std::string Pager()
{
	return WOL::Selected_Pager_Name(&Pages).PeekBuffer();
}

void TestPagerName()
{
	InitialValues::g_b76e24 = "buddy";
	PageLines.clear();
	PageSelected = -1;
	Check("pager: an empty list gives the selected buddy", Pager() == "buddy");
	PageLines = {u"hello", u"(x no close", u"((cy)) z", u"(bob) hi"};
	Check("pager: none selected, from the first line; every ( dropped", Pager() == "cy");
	PageSelected = 3;
	Check("pager: from the selection", Pager() == "bob");
	PageSelected = 4;
	Check("pager: past the end, the buddy", Pager() == "buddy");
	PageLines = {u"hello", u"(x no close"};
	PageSelected = 0;
	Check("pager: no page line, the buddy", Pager() == "buddy");
}

void TestPaged(W20wSinks::ChatSink * sink, PageChat & chat, Frame & hidden)
{
	WOL::TUser bob;
	std::strcpy(bob.name, "bob");
	bob.flags = 1; // always shown
	WOL::TUser quiet;
	std::strcpy(quiet.name, "quiet");
	char hello[] = "hello";
	char16_t wideHello[] = u"hi there";

	// Refused: a failure, no user, talk not shown.
	std::strcpy(WOL::LastPagerName, "old");
	Clear_Outputs();
	Stack({&Lobby});
	WOL::DisplayLatin = 0;
	WOL::DisplayAsian = 0;
	WOL::ChatMuted = false;
	Check("paged failure: 0", sink->WOL::CChatEventSink::OnPaged(-1, &bob, hello) == 0);
	Check("paged no user: 0", sink->WOL::CChatEventSink::OnPaged(0, nullptr, hello) == 0);
	Check("paged not shown: 0", sink->WOL::CChatEventSink::OnPaged(0, &quiet, hello) == 0);
	Check("paged unicode not shown: 0",
		sink->WOL::CChatEventSink::OnPagedUnicode(0, &quiet, reinterpret_cast<WideChar *>(wideHello)) == 0);
	Check("refused: nothing shown, the pager kept", OutLobby.Items.empty() && Replied.empty()
		&& std::strcmp(WOL::LastPagerName, "old") == 0 && chat.Replies.empty());

	// Shown in a dialog: the game dialog's other output on the way, the
	// lobby's chat output, its reply line given the pager name (the box
	// keeps no texts: the buddy's); away, the away message paged back.
	WOL::DisplayLatin = 1;
	Stack({&Lobby, &Game});
	WOL::IsAway = true;
	WOL::AwayMessage.Set(reinterpret_cast<WideChar const *>(u"brb"));
	Check("paged: 0", sink->WOL::CChatEventSink::OnPaged(0, &quiet, hello) == 0);
	Check("paged: the pager kept", std::strcmp(WOL::LastPagerName, "quiet") == 0);
	Check("paged: both outputs", Lines(OutGame) == std::vector<std::u16string>{u"(quiet) hello"}
		&& Lines(OutLobby) == std::vector<std::u16string>{u"(quiet) hello"});
	Check("paged: the reply line", Replied == std::vector<std::string>{"buddy"});
	Check("paged: the away message back", chat.Replies == std::vector<std::pair<std::string, std::u16string>>{
		{"quiet", u"brb"}});
	Check("paged: no dialog opened", W23dStage::Opened.empty());
	WOL::IsAway = false;

	// The unicode page the same way, without keeping the pager.
	Clear_Outputs();
	std::strcpy(WOL::LastPagerName, "old");
	Check("paged unicode: 0", sink->WOL::CChatEventSink::OnPagedUnicode(0, &bob, reinterpret_cast<WideChar *>(wideHello)) == 0);
	Check("paged unicode: shown, the pager not kept", Lines(OutLobby) == std::vector<std::u16string>{u"(bob) hi there"}
		&& Lines(OutGame) == std::vector<std::u16string>{u"(bob) hi there"} && Replied == std::vector<std::string>{"buddy"}
		&& std::strcmp(WOL::LastPagerName, "old") == 0 && chat.Replies.size() == 1);

	// No dialog with a chat output: the page reply dialog opened for it.
	Clear_Outputs();
	Stack({&Game});
	Check("paged, no chat output: 0", sink->WOL::CChatEventSink::OnPaged(0, &bob, hello) == 0);
	Check("paged, no chat output: dialog 0x11E opened", W23dStage::Opened.size() == 1
		&& W23dStage::Opened[0].Template == 0x11E && W23dStage::Opened[0].Proc == &WOL::Page_Reply_Proc);
	Check("paged, no chat output: its output and reply line", Lines(OutPage) == std::vector<std::u16string>{u"(bob) hello"}
		&& Replied == std::vector<std::string>{"buddy"} && Lines(OutGame) == std::vector<std::u16string>{u"(bob) hello"});
	bool shown = false;
	for (W23dStage::Call const & call : W23dStage::Calls('W')) {
		shown = shown || (Stage_Window(call.Window) && call.WParam == 1);
	}
	Check("paged, no chat output: the dialog shown, the frame drawn first", shown && hidden.Fills == 1);

	// In a game frame: only the other output; OnPaged starts PagedTimer.
	Clear_Outputs();
	Stack({&Lobby, &Game});
	WOL::ChatMuted = true;
	WOL::PagedTimer = CDTimerClass{-5, 0, 7};
	Check("paged unicode muted: 0", sink->WOL::CChatEventSink::OnPagedUnicode(0, &bob, reinterpret_cast<WideChar *>(wideHello)) == 0);
	Check("paged unicode muted: the other output only, no timer", Lines(OutGame) == std::vector<std::u16string>{u"(bob) hi there"}
		&& OutLobby.Items.empty() && Replied.empty() && WOL::PagedTimer.StartTime == -5 && WOL::PagedTimer.TimeLeft == 7);
	Clear_Outputs();
	int const before = static_cast<int>(SystemTimer::GetTime());
	Check("paged muted: 0", sink->WOL::CChatEventSink::OnPaged(0, &bob, hello) == 0);
	Check("paged muted: the other output only", Lines(OutGame) == std::vector<std::u16string>{u"(bob) hello"}
		&& OutLobby.Items.empty() && Replied.empty() && std::strcmp(WOL::LastPagerName, "bob") == 0);
	Check("paged muted: PagedTimer 300 from now", WOL::PagedTimer.TimeLeft == 300 && WOL::PagedTimer.StartTime >= before);
	WOL::ChatMuted = false;
	Stack({});
}

} // namespace

int main()
{
	W20wStrings::Scope strings({{"TXT_HOW_TO_REPLY", u"how to reply"}});
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = new RulesClass;
	Frame hidden;
	Frame_Setup(hidden);
	W23dStage::Install();
	W23dStage::Answer = &Answer;
	Platform::DialogItemHandler = &Item;
	PageChat chat;
	auto * const sink = new W20wSinks::ChatSink();
	{
		W20wChat::Scope boxes;
		W20wChat::Boxes() = {&OutLobby, &OutGame, &OutPage};
		Platform::SendMessageHandler = &Boxes_Send;
		TestPagerName();
		TestPaged(sink, chat, hidden);
	}
	W23dStage::Remove();
	DSurface::Hidden = nullptr;
	Platform::ClientRectHandler = nullptr;
	delete RulesClass::Instance;
	RulesClass::Instance = savedRules;
	Check("no unconverted slot reached", W20wSinks::Unconverted() == 0);
	if (failures != 0) {
		std::printf("%d failed\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
