// WinMain's exception frame (wave 25a): the filter (0x6BE068) hands the
// exception's code and pointers to Exceptions::Exception_Handler, and the
// handler (0x6BE075) runs the shutdown WinMain runs after the game: the
// unhandled-exception filter set, the cursor hidden, the hidden surface
// filled with 0 and shown, the shutdown state 1, the theme stopped, the
// sound shut down, WM_DESTROY posted to the main window and the messages
// pumped until the window leaves the shutdown state, the start-up freed,
// 0. The filter's run is the handler's cheapest path (depth 0 to 1, no
// dump; another thread than the main one, so no dialog: 0). The window
// procedure is stood in for by the queue's peek, which ends the shutdown
// state once the WM_DESTROY is posted. Expected values by hand from the
// disassembly.
// VERIFIES 0x6BE068
// VERIFIES 0x6BE075
#include "w24m_g1_standins.h"

#include "game/exceptiondump.h"
#include "game/globals.h"
#include "game/winmain.h"
#include "graphics/surface.h"
#include "platform/com.h"
#include "platform/mouse.h"
#include "platform/crashprobe.h"
#include "platform/window.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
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

// A surface of no size that records its fills.
struct Recorder : Surface
{
	Recorder() : Surface(0, 0) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool Fill(unsigned color) override
	{
		Fills.push_back(color);
		return true;
	}
	std::vector<unsigned> Fills;
};

int Peeks = 0;

int OnPeekWindow(Platform::Message *, void *, unsigned, unsigned, unsigned)
{
	++Peeks;
	if (Game::ShutdownState == 1) {
		for (Platform_PostedMessage const & posted : Platform_PostedMessages()) {
			if (posted.Id == 2 && posted.Window == Game::hWnd) {
				Game::ShutdownState = 2;
			}
		}
	}
	return 0;
}

void TestFilter()
{
	Exceptions::Record32 record;
	record.Code = 0xC0000005u;
	Exceptions::Pointers32 const pointers{&record, nullptr};
	Game::MainThreadId = Platform::Current_Thread_Id() + 1;
	Exceptions::Depth = 0;
	Check("filter: the handler's answer, 0 off the main thread", Game::WinMain_Exception_Filter(&pointers) == 0);
	Check("filter: the handler ran (depth 1)", Exceptions::Depth == 1);
	Exceptions::Depth = -1;
}

void TestHandler()
{
	Recorder hidden;
	DSurface::Hidden = &hidden;
	static int window = 0;
	Game::hWnd = &window;
	Platform::PeekWindowMessageHandler = OnPeekWindow;
	Platform::Set_Unhandled_Exception_Filter(nullptr);
	Platform_PostedMessages().clear();
	Game::ShutdownState = 0;

	int const result = Game::WinMain_Exception_Handler();
	Check("handler: 0", result == 0);
	Check("handler: the unhandled-exception filter set",
		Platform::Exception_Filter() == &Game::Unhandled_Exception_Filter);
	Check("handler: the cursor hidden", Platform::Mouse_CursorDisplayCount < 0);
	Check("handler: the hidden surface filled with 0", hidden.Fills.size() == 1 && hidden.Fills[0] == 0u);
	bool posted = false;
	for (Platform_PostedMessage const & message : Platform_PostedMessages()) {
		posted = posted || (message.Id == 2 && message.Window == &window && message.WParam == 0 && message.LParam == 0);
	}
	Check("handler: WM_DESTROY posted to the main window", posted);
	Check("handler: pumped until the window left the shutdown state", Game::ShutdownState == 2 && Peeks > 0);
	DSurface::Hidden = nullptr;
	Platform::PeekWindowMessageHandler = nullptr;
}

} // namespace

int main()
{
	TestFilter();
	TestHandler();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
