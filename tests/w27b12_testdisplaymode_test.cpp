// Game::Test_Display_Mode (0x561180; wave 27, batch b12). Expected values
// by hand from the disassembly:
// - The answer word (-1) on the stack; the log line (dropped); the mouse's
//   slot 3 (hide); Hidden's slot 6 (Fill 0); UpdatePrimarySurface(true,
//   Hidden, null) (0x4F4780); ChangeVideoMode(width, height) (0x560BF0).
//   When that fails: false at once (the cursor stays hidden, Temp
//   untouched).
// - Else Hidden filled and shown again, the mouse's slot 4 (show),
//   Draw_Dialog_Frame(null, true) (0x52FEC0), then dialog 0xD9 with
//   Mode_Confirm_Dialog_Proc (0x561350) through UI::BeginDialog. No dialog:
//   the "keeping" log, Temp (0x887314) = Hidden, true.
// - A dialog: SetWindowLongA(dialog, 8, &answer), FocusOnWindow; a
//   countdown on the system clock (timeGetTime >> 4) of 600 ticks; while
//   the answer is below 0 and UI::Updated (0x623120) answers other than 1:
//   Refresh_Dialog_Frame(false), and when the ticks since the start reach
//   the time left (or none is left), PostMessageA(dialog, WM_COMMAND,
//   0x6CA, 0) and the countdown restarted at 300 ticks. Then EndDialog.
//   Answer 1: the "keeping" log, Temp = Hidden, true. Any other: the
//   options' ScreenWidth and ScreenHeight (0xA8EB84, 0xA8EB88) logged and
//   set (ChangeVideoMode, its answer dropped), Temp = Hidden, false.
// The display is tests/w15a_videostage.h's: ChangeVideoMode runs for real
// (windowed, or full screen with the mode refused for the failure), its
// surfaces other than the primary made by a DirectDraw object of the test's
// that notes them as the stage's does; the
// frame's shapes are references with no data (laid out by their sizes,
// drawn as nothing). UpdatePrimarySurface asks for the game window's
// client area first: the handler notes it ("screen") and refuses, which
// ends that call; the mouse's own asks go to the stage. The first Hidden
// surface notes its fill. The dialog is made through the resource and
// dialog handlers (as tests/w27b10_about_test.cpp does), the world of
// tests/w10a_world.h under it (the sidebar's layout reads the scenario);
// each pump round
// of UI::Updated moves the clock 100 ticks and may answer.
#include "w10a_world.h"
#include "w15a_videostage.h"
#include "w24u_b_standins.h"

#include "game/gameoptionsclass.h"
#include "game/videomode.h"
#include "mix/mixfileclass.h"
#include "platform/postmessage.h"
#include "platform/time.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/crc.h"
#include "session/sessionclass.h"
#include "ui/ownerdraw.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

using namespace W15aVideo;

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// The first Hidden surface: its fills noted.
struct NotedSurface : BSurface
{
	NotedSurface() : BSurface(16, 16) {}
	bool Fill(unsigned color) override
	{
		Order.push_back("fill " + std::to_string(color));
		return true;
	}
};

// The stage's DirectDraw object, but the surfaces other than the primary
// (which the stage refuses after noting them) are made, of the size asked:
// the dialog frame is drawn on the new Hidden surface and copied.
struct DrawingRecorder : SurfaceRecorder
{
	int CreateSurface(Platform::DDSurfaceDesc * desc, Platform::IDirectDrawSurface ** surface, void * outer) override
	{
		int const answer = SurfaceRecorder::CreateSurface(desc, surface, outer);
		if (answer == Platform::DD_OK) {
			return answer;
		}
		auto made = std::make_unique<FakeDDSurface>(static_cast<int>(desc->Width), static_cast<int>(desc->Height));
		*surface = made.get();
		Made.push_back(std::move(made));
		return Platform::DD_OK;
	}
	std::vector<std::unique_ptr<FakeDDSurface>> Made;
};

DrawingRecorder Drawing_;

// The cursor shapes in the mix files' cache (MakeMouse, after a refused
// mode).
struct MouseShapes
{
	MouseShapes()
	{
		Saved = MixFileClass::CacheRoot;
		MixFileClass::CacheRoot = nullptr;
		CRCEngine crc;
		Node.Left = nullptr;
		Node.Right = nullptr;
		Node.ID = static_cast<int>(crc("MOUSE.SHA", 9));
		Node.Data = &Bytes;
		MixFileClass::CacheInsert(&Node, &MixFileClass::CacheRoot);
	}
	~MouseShapes() { MixFileClass::CacheRoot = Saved; }
	MixFileClass::CacheNode * Saved = nullptr;
	MixFileClass::CacheNode Node{};
	char Bytes[4] = {};
};

// The frame's shapes as loaded references without data, of the stage's
// sizes.
SHPReference References[10];

SHPStruct * Reference(int at, SHPStruct const * like)
{
	SHPReference & reference = References[at];
	reference.Type = -1;
	reference.Width = like->Width;
	reference.Height = like->Height;
	reference.Frames = like->Frames;
	reference.Loaded = true;
	reference.Data = nullptr;
	return &reference;
}

void EmptyFrame()
{
	OwnerDraw::SmallButtonAnimShape = Reference(0, &FrameAnim);
	OwnerDraw::MapButtonShape = Reference(1, &FrameMap);
	OwnerDraw::WarningTemplateShape = Reference(2, &FrameWarning);
	OwnerDraw::MainScreenSmallShape = Reference(3, &FrameMainSmall);
	OwnerDraw::MainScreenLargeShape = Reference(4, &FrameMainLarge);
	OwnerDraw::SideTopShape = Reference(5, &FrameTop);
	OwnerDraw::ButtonBackgroundShape = Reference(6, &FrameBackground);
	OwnerDraw::SideBottomShape = Reference(7, &FrameBottom);
	OwnerDraw::LowerScreenSmallShape = Reference(8, &FrameLowerSmall);
	OwnerDraw::LowerScreenLargeShape = Reference(9, &FrameLowerLarge);
}

char Template = 0;
char Dialog = 0;
bool HaveTemplate = true;
std::uintptr_t AskedTemplate = 0;
Platform::DialogProc MadeWith = nullptr;
int * AnswerWord = nullptr;
int AnswerAtOnce = -1;  // written through the pointer when it is handed over
int AnswerAtRound = -1; // the pump round that answers 1 (-1: none)
int Shown = 0;
int Destroyed = 0;
int Rounds = 0;
unsigned Now = 0; // timeGetTime
std::uintptr_t ClientWindow = 0;

struct Post
{
	void * Window;
	unsigned Message;
	std::uintptr_t WParam;
	std::intptr_t LParam;
	unsigned Ticks;
};
std::vector<Post> Posts;

int (*StageClientRect)(void *, LTRBStruct *) = nullptr;

int ClientRect(void * window, LTRBStruct * rect)
{
	if (window == Game::hWnd) { // UpdatePrimarySurface
		Order.push_back("screen");
		return 0;
	}
	return StageClientRect(window, rect);
}

void Install()
{
	if (Platform::ClientRectHandler != &ClientRect) {
		StageClientRect = Platform::ClientRectHandler;
		Platform::ClientRectHandler = &ClientRect;
	}
	Platform::FindResourceHandler = [](void *, char const * name, char const *) -> void * {
		AskedTemplate = reinterpret_cast<std::uintptr_t>(name);
		return HaveTemplate ? &Template : nullptr;
	};
	Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
	Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };
	Platform::CreateDialogIndirectHandler = [](void *, void const *, void *, Platform::DialogProc proc,
												std::intptr_t) -> void * {
		MadeWith = proc;
		Order.push_back("dialog");
		return &Dialog;
	};
	Platform::SetWindowLongHandler = [](void * window, int index, std::intptr_t value) -> std::intptr_t {
		if (window == &Dialog && index == 8) {
			AnswerWord = reinterpret_cast<int *>(value);
			Check("the answer word starts at -1", *AnswerWord == -1);
			if (AnswerAtOnce >= 0) {
				*AnswerWord = AnswerAtOnce;
			}
		}
		return 0;
	};
	Platform::ShowWindowHandler = [](void * window, int command) {
		Shown += window == &Dialog && command == 1 ? 1 : 0;
		Order.push_back("focus");
		return 0;
	};
	Platform::ForegroundWindowHandler = [](void *) { return 1; };
	Platform::DestroyWindowHandler = [](void * window) {
		Destroyed += window == &Dialog ? 1 : 0;
		Order.push_back("end");
		return 1;
	};
	Platform::PeekWindowMessageHandler = [](Platform::Message *, void *, unsigned, unsigned, unsigned) -> int {
		++Rounds;
		Order.push_back("pump");
		Now += 100 * 16;
		if (Rounds == AnswerAtRound && AnswerWord != nullptr) {
			*AnswerWord = 1;
		}
		return 0;
	};
	Platform::PostMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam) {
		Posts.push_back(Post{window, message, wParam, lParam, Now >> 4});
		Order.push_back("post");
		return 1;
	};
	TimeGetTimeHandler = []() -> unsigned { return Now; };
}

void Remove()
{
	Platform::ClientRectHandler = StageClientRect;
	StageClientRect = nullptr;
	Platform::FindResourceHandler = nullptr;
	Platform::LoadResourceHandler = nullptr;
	Platform::LockResourceHandler = nullptr;
	Platform::CreateDialogIndirectHandler = nullptr;
	Platform::SetWindowLongHandler = nullptr;
	Platform::ShowWindowHandler = nullptr;
	Platform::ForegroundWindowHandler = nullptr;
	Platform::DestroyWindowHandler = nullptr;
	Platform::PeekWindowMessageHandler = nullptr;
	Platform::PostMessageHandler = nullptr;
	TimeGetTimeHandler = nullptr;
}

// A fresh round: the six surfaces the mode change deletes (Hidden noting
// its fills), the frame empty and loaded, the handlers, nothing asked.
void Fresh(Stage & stage, bool windowed)
{
	DSurface::WindowedMode = windowed;
	DSurface::Primary = new BSurface(16, 16);
	DSurface::Alternate = new BSurface(16, 16);
	DSurface::Hidden = new NotedSurface();
	Game::TileSurface = new BSurface(16, 16);
	DSurface::Sidebar = new BSurface(16, 16);
	DSurface::Composite = new BSurface(16, 16);
	DSurface::Temp = nullptr;
	EmptyFrame();
	OwnerDraw::FrameLoaded = true;
	DialogFrameDirty = false;
	SessionClass::Instance.GameMode = 0;
	GameOptionsClass::Instance.ScreenWidth = 1024;
	GameOptionsClass::Instance.ScreenHeight = 768;
	Install();
	Platform::DirectDraw = &Drawing_; // the stage puts its own back at the end
	Order.clear();
	stage.Allocations = 0;
	AskedTemplate = 0;
	MadeWith = nullptr;
	AnswerWord = nullptr;
	AnswerAtOnce = -1;
	AnswerAtRound = -1;
	HaveTemplate = true;
	Shown = 0;
	Destroyed = 0;
	Rounds = 0;
	Now = 1000 * 16;
	Posts.clear();
}

// The order's steps that show Test_Display_Mode's own work: the mouse's
// hides and shows, the first Hidden's fills, the screen updates, the
// dialog made and ended, and of the mode change its surfaces made or its
// mode asked; a hide followed at once by a show (the mode change's inner
// pair) is left out.
std::vector<std::string> Steps()
{
	std::vector<std::string> steps;
	for (std::string const & step : Order) {
		if (step == "show" && !steps.empty() && steps.back() == "hide") {
			steps.pop_back();
			continue;
		}
		if (step == "hide" || step == "show" || step == "fill 0" || step == "screen" || step == "dialog"
			|| step == "end" || step == "Allocate_Surfaces" || step == "SetDisplayMode" || step == "pump"
			|| step == "post" || step == "focus") {
			steps.push_back(step);
		}
	}
	return steps;
}

void Print(std::vector<std::string> const & steps)
{
	for (std::string const & step : steps) {
		std::printf("  [%s]\n", step.c_str());
	}
	std::printf("  rounds %d, posts", Rounds);
	for (Post const & post : Posts) {
		std::printf(" %u", post.Ticks);
	}
	std::printf("\n");
}

std::vector<std::string> const Shown_{"hide", "fill 0", "screen", "hide", "Allocate_Surfaces", "show", "screen", "show",
	"screen"};

std::vector<std::string> Then(std::vector<std::string> steps, std::vector<std::string> const & more)
{
	steps.insert(steps.end(), more.begin(), more.end());
	return steps;
}

bool StepsAre(char const * what, std::vector<std::string> const & expected)
{
	std::vector<std::string> const steps = Steps();
	Check(what, steps == expected);
	if (steps != expected) {
		Print(steps);
	}
	return steps == expected;
}

// VERIFIES 0x561180
void TestModeRefused()
{
	Stage stage;
	MouseShapes shapes;
	Fresh(stage, false);
	stage.ModeAnswer = false;
	bool const answer = Game::Test_Display_Mode(800, 600);
	Check("refused: false", !answer);
	// Hidden cleared and shown, then the mode change (its own hide, the
	// mode refused; the new mouse it makes asks the game window's client
	// area too, the last step); no show, no frame, no dialog.
	StepsAre("refused: the steps", {"hide", "fill 0", "screen", "hide", "SetDisplayMode", "screen"});
	Check("refused: Temp untouched, nothing allocated", DSurface::Temp == nullptr && stage.Allocations == 0);
	Check("refused: no dialog asked", AskedTemplate == 0 && MadeWith == nullptr);
	Remove();
}

void TestNoDialog()
{
	Stage stage;
	Fresh(stage, true);
	HaveTemplate = false;
	bool const answer = Game::Test_Display_Mode(800, 600);
	Check("no dialog: true", answer);
	// Shown, the mode (800 x 600: the surfaces made once, between its hide
	// and show), shown again, the cursor, the frame drawn and shown.
	StepsAre("no dialog: the steps", Shown_);
	Check("no dialog: one mode change to 800 x 600", stage.Allocations == 1 && stage.AllocHidden.Width == 800
		&& stage.AllocHidden.Height == 600);
	Check("no dialog: template 0xD9 asked", AskedTemplate == 0xD9 && MadeWith == nullptr);
	Check("no dialog: Temp the Hidden surface", DSurface::Temp == DSurface::Hidden && DSurface::Hidden != nullptr);
	Check("no dialog: no clock, no post", Rounds == 0 && Posts.empty());
	Remove();
}

// FocusOnWindow and EndDialog each pump twice (InputManagerClass::
// DoSomething, 0x54F720, in this state): those rounds are not the loop's.
void TestKept()
{
	Stage stage;
	Fresh(stage, true);
	AnswerAtOnce = 1;
	bool const answer = Game::Test_Display_Mode(800, 600);
	Check("kept: true", answer);
	Check("kept: dialog 0xD9 with the confirming procedure", AskedTemplate == 0xD9
		&& MadeWith == &Game::Mode_Confirm_Dialog_Proc);
	Check("kept: focused, ended", Shown == 1 && Destroyed == 1);
	Check("kept: answered before the loop: no post", Posts.empty());
	Check("kept: one mode change", stage.Allocations == 1 && stage.AllocHidden.Width == 800);
	Check("kept: Temp the Hidden surface", DSurface::Temp == DSurface::Hidden);
	StepsAre("kept: the steps", Then(Shown_, {"dialog", "focus", "pump", "pump", "pump", "pump", "end"}));
	Remove();
}

void TestReset()
{
	Stage stage;
	Fresh(stage, true);
	AnswerAtOnce = 2;
	bool const answer = Game::Test_Display_Mode(800, 600);
	Check("reset: false", !answer);
	Check("reset: the options' size set again", stage.Allocations == 2 && stage.AllocHidden.Width == 1024
		&& stage.AllocHidden.Height == 768);
	Check("reset: Temp the (new) Hidden surface", DSurface::Temp == DSurface::Hidden && DSurface::Hidden != nullptr);
	Check("reset: ended, no post", Destroyed == 1 && Posts.empty());
	// After the dialog the second mode change only: no surface shown, no
	// frame.
	StepsAre("reset: the steps", Then(Shown_, {"dialog", "focus", "pump", "pump", "pump", "pump", "end", "hide",
		"Allocate_Surfaces", "show"}));
	// Any answer but 1 resets: 0.
	Fresh(stage, true);
	AnswerAtOnce = 0;
	Check("reset: answer 0 resets too", !Game::Test_Display_Mode(800, 600) && stage.Allocations == 2);
	Remove();
}

void TestCountdown()
{
	Stage stage;
	Fresh(stage, true);
	// The clock at 1000 ticks, 100 more each round; FocusOnWindow's two
	// rounds come before the start: 1200. Loop round k is at 1200 + 100k:
	// round 6 is 600 since the start (the first post, the countdown at 300
	// from 1800), round 9 300 since (the second post, at 2100); round 10
	// (the twelfth pump) answers 1.
	AnswerAtRound = 12;
	bool const answer = Game::Test_Display_Mode(800, 600);
	Check("countdown: kept (answer 1)", answer);
	Check("countdown: two posts", Posts.size() == 2);
	if (Posts.size() == 2) {
		Check("countdown: WM_COMMAND 0x6CA to the dialog", Posts[0].Window == &Dialog && Posts[0].Message == 0x111
			&& Posts[0].WParam == 0x6CA && Posts[0].LParam == 0 && Posts[1].Window == &Dialog
			&& Posts[1].Message == 0x111 && Posts[1].WParam == 0x6CA && Posts[1].LParam == 0);
		Check("countdown: at 600 ticks, then 300 more", Posts[0].Ticks == 1800 && Posts[1].Ticks == 2100);
	}
	Check("countdown: one mode change, ended", stage.Allocations == 1 && Destroyed == 1);
	// No frame refresh drawn (not wanted): the three screens before only.
	StepsAre("countdown: the steps", Then(Shown_, {"dialog", "focus", "pump", "pump", "pump", "pump", "pump", "pump",
		"pump", "pump", "post", "pump", "pump", "pump", "post", "pump", "pump", "pump", "end"}));

	// A frame marked dirty is drawn in the first round (shown twice: by
	// the drawing and by the refresh) and clean after.
	Fresh(stage, true);
	AnswerAtRound = 4;
	DialogFrameDirty = true;
	Check("dirty: kept", Game::Test_Display_Mode(800, 600));
	StepsAre("dirty: refreshed in the first round only", Then(Shown_, {"dialog", "focus", "pump", "pump", "pump",
		"screen", "screen", "pump", "pump", "pump", "end"}));
	Check("dirty: clean after, no post", !DialogFrameDirty && Posts.empty());
	Remove();
}

} // namespace

int main()
{
	// The map, rules and scenario the sidebar's layout reads (as
	// tests/w12u_displaymode_test.cpp has them).
	static W10a::World world;
	TestModeRefused();
	TestNoDialog();
	TestKept();
	TestReset();
	TestCountdown();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
