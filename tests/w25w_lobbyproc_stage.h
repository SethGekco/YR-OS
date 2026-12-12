#pragma once

// Not a test: the stage the wave 25a lobby procedure tests share
// (tests/w25w_lobbyproc_*_test.cpp; WOL::Lobby_Proc 0x78AC10 and the
// functions only it reaches, all outside the ledger). The lobby dialog
// (0x113) is made on the w23d stage with the real procedure; its chat
// output (0x53F) is a W20wChat box; the chat box (0x540) holds EditText
// (WM_GETTEXTLENGTH, the owner-drawn text message 0x4B3, set by 0x4B2);
// list boxes answer LB_GETCURSEL from Selection, LB_GETITEMDATA from
// ItemData and the user list's LB_GETSELITEMS from Selected; check boxes
// answer BM_GETCHECK from Checks; message 0x4A9 (0, 1), which a modal
// wait sends as it brings its dialog to the front, runs OnFront (the
// player's choice there). The chat object records what it is asked; the
// events are marks whose SetEvent calls go to Sets, the waits answered
// from Waits. What the game always has is lent (an input manager, a mouse
// and font, the ladder table, a scenario, the screens the owner-draw paint
// and the closing transition draw on with the rectangles they read, as
// tests/w24u_paint_standins.h and tests/w24w_login_dialog_test.cpp lend
// them), and the dialog frame is drawn on a counting hidden surface (as
// tests/w24w_lobbyscreen_flow_test.cpp's).
#include "w24u_b_standins.h"
#include "w24m_g1_standins.h"
#include "w24u_paint_standins.h"
#include "audio/audiocontroller.h"
#include "audio/audiostream.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "theme/themeclass.h"
#include "ui/dialogshims.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "w20w_chatlist.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "w23d_stage.h"
#include "wol/channellist.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"
#include "wol/lobbyproc.h"
#include "wol/lobbyscreen.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace W25wLobby {

inline int Failures = 0;

inline void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++Failures;
	}
}

inline std::u16string Wide(WideChar const * text)
{
	std::u16string out;
	for (; text != nullptr && *text != 0; ++text) {
		out.push_back(static_cast<char16_t>(*text));
	}
	return out;
}

// The chat object: the unicode messages and actions (public, and private
// with the users' names), the joins (answering JoinAnswer), the filters.
struct Chat : W21w::Chat
{
	struct Private
	{
		std::vector<std::string> Users;
		std::u16string Text;
		bool operator==(Private const &) const = default;
	};
	std::vector<std::u16string> PublicSays;
	std::vector<std::u16string> PublicActions;
	std::vector<Private> PrivateSays;
	std::vector<Private> PrivateActions;
	std::vector<std::string> Joins;
	long JoinAnswer = 0;
	std::vector<int> LangFilters;
	std::vector<std::pair<int, int>> FindPages;

	long OPENYR_SYSTEM_CALL RequestPublicUnicodeMessage(WideChar * message) override
	{
		PublicSays.push_back(Wide(message));
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestPrivateUnicodeMessage(WOL::TUser * users, WideChar * message) override
	{
		PrivateSays.push_back(Private{W21w::Names(users), Wide(message)});
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestPublicUnicodeAction(WideChar * action) override
	{
		PublicActions.push_back(Wide(action));
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestPrivateUnicodeAction(WOL::TUser * users, WideChar * action) override
	{
		PrivateActions.push_back(Private{W21w::Names(users), Wide(action)});
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestChannelJoin(WOL::TChannel * channel) override
	{
		Joins.emplace_back(channel->name);
		return JoinAnswer;
	}
	long OPENYR_SYSTEM_CALL SetLangFilter(int filter) override
	{
		LangFilters.push_back(filter);
		return 0;
	}
	long OPENYR_SYSTEM_CALL SetFindPage(int find, int page) override
	{
		FindPages.emplace_back(find, page);
		return 0;
	}
	void Forget()
	{
		PublicSays.clear();
		PublicActions.clear();
		PrivateSays.clear();
		PrivateActions.clear();
		Joins.clear();
		LangFilters.clear();
		FindPages.clear();
		ListAsks.clear();
		Finds.clear();
		Pages.clear();
	}
};

inline char EventMarks[18];
inline std::vector<int> Sets;
inline std::deque<unsigned> Waits;
inline std::vector<void *> Focused;
inline int Validations = 0;
inline W20wChat::Box Output;
inline std::u16string EditText;
inline std::map<int, std::intptr_t> Selection;
inline std::map<int, std::vector<std::intptr_t>> ItemData;
inline std::vector<int> Selected;
inline std::map<int, std::intptr_t> Checks;
inline std::function<void(void *)> OnFront;
inline std::vector<unsigned> Templates; // every template asked for (FindResource)

// The control of `window` (a stage item, 0x10000 + id), -1 for another.
inline int Id_Of(void * window)
{
	auto const raw = reinterpret_cast<std::uintptr_t>(window);
	return raw >= 0x10000 && raw < 0x20000 ? static_cast<int>(raw - 0x10000) : -1;
}

inline std::intptr_t Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	int const id = Id_Of(window);
	switch (message) {
	case 0x0E: // WM_GETTEXTLENGTH
		return id == 0x540 ? static_cast<std::intptr_t>(EditText.size()) : 0;
	case 0x4B3: { // the owner-drawn box's wide text, wParam characters with the end
		if (id != 0x540 || wParam == 0) {
			return 0;
		}
		auto * const out = reinterpret_cast<WideChar *>(lParam);
		std::size_t const count = std::min<std::size_t>(EditText.size(), wParam - 1);
		for (std::size_t i = 0; i < count; ++i) {
			out[i] = EditText[i];
		}
		out[count] = 0;
		return static_cast<std::intptr_t>(count);
	}
	case 0x4B2: // the box's text set
		if (id == 0x540) {
			EditText = Wide(reinterpret_cast<WideChar const *>(lParam));
		}
		return 0;
	case 0x188: { // LB_GETCURSEL
		auto const found = Selection.find(id);
		return found != Selection.end() ? found->second : -1;
	}
	case 0x199: { // LB_GETITEMDATA
		auto const found = ItemData.find(id);
		if (found == ItemData.end() || wParam >= found->second.size()) {
			return -1; // LB_ERR
		}
		return found->second[wParam];
	}
	case 0x191: { // LB_GETSELITEMS of the user list
		if (id != 0x53E) {
			return 0;
		}
		auto * const out = reinterpret_cast<int *>(lParam);
		std::size_t const count = std::min<std::size_t>(Selected.size(), wParam);
		for (std::size_t i = 0; i < count; ++i) {
			out[i] = Selected[i];
		}
		return static_cast<std::intptr_t>(count);
	}
	case 0xF0: { // BM_GETCHECK
		auto const found = Checks.find(id);
		return found != Checks.end() ? found->second : 0;
	}
	case 0x4A9:
		if (wParam == 0 && lParam == 1 && OnFront) {
			OnFront(window);
		}
		return 0;
	default:
		return 0;
	}
}

// The hidden surface the dialog frame is drawn on, counting its fills.
struct Frame : BSurface
{
	Frame() : BSurface(64, 48) {}
	bool Fill(unsigned) override
	{
		++Fills;
		return true;
	}
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
	int Fills = 0;
};

inline Frame & Hidden()
{
	static Frame frame;
	return frame;
}

inline WOL::TUser User(char const * name, char const * clan = "", char const * abbrev = "")
{
	WOL::TUser user{};
	std::strncpy(user.name, name, sizeof user.name - 1);
	std::strncpy(user.squadname, clan, sizeof user.squadname - 1);
	std::strncpy(user.squadabbrev, abbrev, sizeof user.squadabbrev - 1);
	return user;
}

// The calls of `kind` to the control `id`, in order.
inline std::vector<W23dStage::Call> Calls_To(char kind, int id)
{
	std::vector<W23dStage::Call> found;
	for (W23dStage::Call const & call : W23dStage::Log) {
		if (call.Kind == kind && Id_Of(call.Window) == id) {
			found.push_back(call);
		}
	}
	return found;
}

// The messages `message` sent, as (control id, wParam, lParam).
struct Sent
{
	int Id;
	std::uintptr_t WParam;
	std::intptr_t LParam;
	bool operator==(Sent const &) const = default;
};

inline std::vector<Sent> Sends(unsigned message)
{
	std::vector<Sent> found;
	for (W23dStage::Call const & call : W23dStage::Log) {
		if (call.Kind == 'S' && call.Message == message) {
			found.push_back(Sent{Id_Of(call.Window), call.WParam, call.LParam});
		}
	}
	return found;
}

// The EnableWindow calls as (control id, enable), in order.
inline std::vector<std::pair<int, int>> Enables()
{
	std::vector<std::pair<int, int>> found;
	for (W23dStage::Call const & call : W23dStage::Calls('E')) {
		found.emplace_back(Id_Of(call.Window), static_cast<int>(call.WParam));
	}
	return found;
}

inline WideWstring Wide_Of(char16_t const * text)
{
	return WideWstring(reinterpret_cast<WideChar const *>(text));
}

// The lobby's control `id` (GetDlgItem): the chat output 0x53F is the box
// Output; the dialog has no 0x5B5 (the game setup's chat output, which the
// chat code looks for on the top dialog); any other is the stage's item.
inline void * Control(int id)
{
	if (id == 0x53F) {
		return &Output;
	}
	if (id == 0x5B5) {
		return nullptr;
	}
	return W23dStage::Item(id);
}

// The stage: the w23d stage installed with the handlers above, the lobby
// dialog made (and so on top), its outputs emptied. Answers the dialog.
inline void * Stage()
{
	// The stage's windows are reused: the owner-draw elements an earlier
	// case's dialogs got are let go, so each case's dialogs start as new.
	for (char & window : W23dStage::Windows) {
		OwnerDrawDialogElement gone;
		OwnerDraw::Dialogs.Remove(&window, &gone);
	}
	W23dStage::Install();
	Templates.clear();
	Platform::FindResourceHandler = [](void *, char const * name, char const *) -> void * {
		unsigned const id = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(name));
		Templates.push_back(id);
		for (unsigned const missing : W23dStage::Missing) {
			if (missing == id) {
				return nullptr;
			}
		}
		return const_cast<char *>(name);
	};
	Focused.clear();
	Platform::FocusHandler = [](void * window) -> void * {
		Focused.push_back(window);
		return nullptr;
	};
	Platform::DialogItemHandler = [](void *, int id) { return Control(id); };
	Validations = 0;
	Platform::ValidateRectHandler = [](void *, void const *) {
		++Validations;
		return 1;
	};
	W23dStage::Answer = &Answer;
	Output.Items.clear();
	EditText.clear();
	Selection.clear();
	ItemData.clear();
	Selected.clear();
	Checks.clear();
	OnFront = nullptr;
	Sets.clear();
	Waits.clear();
	void * const dialog = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0x113)),
		&WOL::Lobby_Proc, 0);
	W23dStage::Log.clear();
	Focused.clear();
	return dialog;
}

inline void Unstage()
{
	Platform::ValidateRectHandler = nullptr;
	W23dStage::Remove();
}

inline unsigned On_Wait(void * const *, unsigned count, unsigned)
{
	if (Waits.empty() || count != 18) {
		return 0; // the abort ends any runaway wait
	}
	unsigned const result = Waits.front();
	Waits.pop_front();
	return result;
}

// What the game always has, lent for the test's life; the events marks.
struct World
{
	W24uPaint::StandIns Paint; // Alternate, the client and window rectangles
	BSurface Screen{640, 480};
	Surface * SavedPrimary = nullptr;
	Dictionary<Wstring, WOL::TLadder> Ladders{8, &NetShare::HashName};
	Dictionary<Wstring, WOL::TLadder> * SavedLadders = nullptr;
	ScenarioClass Scenario;
	ScenarioClass * SavedScenario = nullptr;

	World()
	{
		SavedLadders = WOL::ActiveLadders;
		WOL::ActiveLadders = &Ladders;
		SavedScenario = ScenarioClass::Instance;
		ScenarioClass::Instance = &Scenario;
		for (int i = 0; i < 18; ++i) {
			WOL::Events[i] = &EventMarks[i];
		}
		WOL::WaitEventsHandler = &On_Wait;
		WOL::ResetEventHandler = [](void *) { return true; };
		Platform::SetEventHandler = [](void * event) {
			for (int i = 0; i < 18; ++i) {
				if (event == &EventMarks[i]) {
					Sets.push_back(i);
				}
			}
			return true;
		};
		SessionClass::Instance.InLobby = true;
		Drawing::RenderWidth = 640;
		Drawing::RenderHeight = 480;
		static RectangleStruct none{0, 0, 0, 0};
		OwnerDraw::MainScreenRect = &none;
		OwnerDraw::SideTopRect = &none;
		OwnerDraw::ButtonBackgroundRect = &none;
		OwnerDraw::SmallButtonAnimRect = &none;
		OwnerDraw::SideBottomRect = &none;
		OwnerDraw::LowerScreenRect = &none;
		OwnerDraw::MapButtonRect = &none; // the closing transition reads these two
		OwnerDraw::WarningTemplateRect = &none;
		OwnerDraw::ButtonBackgroundCount = 0;
		OwnerDraw::FrameLoaded = true;
		SavedPrimary = DSurface::Primary;
		DSurface::Primary = &Screen;
		DSurface::Hidden = &Hidden();
		std::strcpy(WOL::Channel.name, "Lob_41_0");
		InitialValues::g_b73e40 = "ace";
	}
	~World()
	{
		WOL::ActiveLadders = SavedLadders;
		ScenarioClass::Instance = SavedScenario;
		for (void *& event : WOL::Events) {
			event = nullptr;
		}
		WOL::WaitEventsHandler = nullptr;
		WOL::ResetEventHandler = nullptr;
		Platform::SetEventHandler = nullptr;
		DSurface::Primary = SavedPrimary;
		DSurface::Hidden = nullptr;
		SessionClass::Instance.InLobby = false;
		WOL::Channel = WOL::TChannel{};
		WOL::ChannelListRequests.Clear();
	}
	World(World const &) = delete;
	World & operator=(World const &) = delete;
};

// The music's switches set to "music may play" (as
// tests/w23u_wolmain_test.cpp's): no stream unless a test gives one, the
// themes INTRO (0) and GRINDER (1).
struct Music
{
	bool Scores = ThemeClass::ScoresPresent;
	bool Off = ThemeClass::MusicOff;
	AudioDeviceTag * Device = Audio::Device;
	ThemeClass Saved = ThemeClass::Instance;
	static inline int Storage = 0;
	ThemeControl Intro{};
	ThemeControl Other{};
	ThemeControl * Items[2] = {&Intro, &Other};

	Music()
	{
		ThemeClass::ScoresPresent = true;
		ThemeClass::MusicOff = false;
		Audio::Device = reinterpret_cast<AudioDeviceTag *>(&Storage);
		std::strcpy(Intro.ID, "INTRO");
		std::strcpy(Other.ID, "GRINDER");
		ThemeClass::Instance.Themes.Items = Items;
		ThemeClass::Instance.Themes.Count = 2;
		ThemeClass::Instance.Stream = nullptr;
		ThemeClass::Instance.IsFading = false;
	}
	~Music()
	{
		ThemeClass::ScoresPresent = Scores;
		ThemeClass::MusicOff = Off;
		Audio::Device = Device;
		ThemeClass::Instance = Saved;
	}
	Music(Music const &) = delete;
	Music & operator=(Music const &) = delete;

	static void Set(int current, int last, int queued)
	{
		ThemeClass::Instance.CurrentTheme = current;
		ThemeClass::Instance.LastTheme = last;
		ThemeClass::Instance.QueuedTheme = queued;
	}
	static bool Is(int current, int last, int queued)
	{
		return ThemeClass::Instance.CurrentTheme == current && ThemeClass::Instance.LastTheme == last
			&& ThemeClass::Instance.QueuedTheme == queued;
	}
};

} // namespace W25wLobby
