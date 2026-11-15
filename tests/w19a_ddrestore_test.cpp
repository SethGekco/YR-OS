// VERIFIES 0x4A44F0 (DirectDrawWrap::Restore)
//
// The display mode given back and the DirectDraw object let go (wave 19a,
// foundation pass): RestoreDisplayMode, the mode's size and depth zeroed,
// Release, the object pointer cleared; each failure (and a Release that
// leaves references, quirk kept) reported to the error handler or in the
// "Direct X" box. Expected values by hand from the disassembly.
#include "drawing/videomodeset.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "platform/ddrawmode.h"
#include "platform/window.h"
#include "w13s_ddraw.h"

#include <cstdio>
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

struct Calls
{
	std::vector<std::string> Order; // "restore", "release" with the mode's width seen at each
	std::vector<Platform::IDirectDraw *> Objects;
	int RestoreAnswer = Platform::DD_OK;
	unsigned ReleaseAnswer = 0;
	std::vector<int> Handled;
	std::vector<std::string> Boxes; // text | caption | type
	std::vector<void *> BoxWindows;
};

Calls * calls = nullptr;

void Hook(Calls & record)
{
	calls = &record;
	Platform::RestoreDisplayMode = [](Platform::IDirectDraw * object) {
		calls->Order.push_back("restore at width " + std::to_string(Drawing::RenderWidth));
		calls->Objects.push_back(object);
		return calls->RestoreAnswer;
	};
	Platform::ReleaseDirectDraw = [](Platform::IDirectDraw * object) {
		calls->Order.push_back("release at width " + std::to_string(Drawing::RenderWidth) + " bits "
			+ std::to_string(Drawing::RenderBitsPerPixel) + (Platform::DirectDraw == object ? " held" : " gone"));
		calls->Objects.push_back(object);
		return calls->ReleaseAnswer;
	};
	Platform::MessageBoxHandler = [](void * window, char const * text, char const * caption, unsigned type) {
		calls->Boxes.push_back(std::string(text) + " | " + caption + " | " + std::to_string(type));
		calls->BoxWindows.push_back(window);
		return 1;
	};
}

void Unhook()
{
	Platform::RestoreDisplayMode = [](Platform::IDirectDraw *) { return Platform::DD_OK; };
	Platform::ReleaseDirectDraw = [](Platform::IDirectDraw *) { return 0u; };
	Platform::MessageBoxHandler = nullptr;
	Drawing::DirectDrawErrorHandler = nullptr;
	calls = nullptr;
}

void SetMode()
{
	Drawing::RenderWidth = 800;
	Drawing::RenderHeight = 600;
	Drawing::RenderBitsPerPixel = 16;
}

bool ModeZeroed()
{
	return Drawing::RenderWidth == 0 && Drawing::RenderHeight == 0 && Drawing::RenderBitsPerPixel == 0;
}

} // namespace

int main()
{
	FakeDirectDraw directDraw;
	int window = 0;
	void * const savedWindow = Game::hWnd;
	Game::hWnd = &window;

	// Without an object: nothing asked, the mode kept.
	{
		Calls record;
		Hook(record);
		Platform::DirectDraw = nullptr;
		SetMode();
		DirectDrawWrap::Restore();
		Check("none: nothing asked", record.Order.empty());
		Check("none: the mode kept", Drawing::RenderWidth == 800 && Drawing::RenderHeight == 600
			&& Drawing::RenderBitsPerPixel == 16);
		Check("none: no box", record.Boxes.empty());
		Unhook();
	}

	// Both calls succeed: restore with the mode still set, then release
	// after it is zeroed, the object still held; then the pointer cleared.
	{
		Calls record;
		Hook(record);
		Platform::DirectDraw = &directDraw;
		SetMode();
		DirectDrawWrap::Restore();
		Check("ok: order", record.Order == (std::vector<std::string>{"restore at width 800",
			"release at width 0 bits 0 held"}));
		Check("ok: both on the object", record.Objects == (std::vector<Platform::IDirectDraw *>{&directDraw, &directDraw}));
		Check("ok: the mode zeroed", ModeZeroed());
		Check("ok: the object let go", Platform::DirectDraw == nullptr);
		Check("ok: no box", record.Boxes.empty());
		Unhook();
	}

	// A failed restore: the box, and the rest goes on.
	{
		Calls record;
		Hook(record);
		record.RestoreAnswer = static_cast<int>(0x887600A3u);
		Platform::DirectDraw = &directDraw;
		SetMode();
		DirectDrawWrap::Restore();
		Check("restore fails: one box", record.Boxes == (std::vector<std::string>{
			"DDRAW.DLL Error code = 887600A3 | Direct X | 48"}));
		Check("restore fails: over the game window", record.BoxWindows.size() == 1 && record.BoxWindows[0] == &window);
		Check("restore fails: still released", record.Order.size() == 2);
		Check("restore fails: the mode zeroed", ModeZeroed());
		Check("restore fails: the object let go", Platform::DirectDraw == nullptr);
		Unhook();
	}

	// Quirk: a Release that leaves references (here 2) is reported as an
	// error code.
	{
		Calls record;
		Hook(record);
		record.ReleaseAnswer = 2;
		Platform::DirectDraw = &directDraw;
		SetMode();
		DirectDrawWrap::Restore();
		Check("references left: one box", record.Boxes == (std::vector<std::string>{
			"DDRAW.DLL Error code = 00000002 | Direct X | 48"}));
		Check("references left: the object let go", Platform::DirectDraw == nullptr);
		Unhook();
	}

	// With the error handler: both failures go to it, in order; no box.
	{
		Calls record;
		Hook(record);
		Drawing::DirectDrawErrorHandler = [](int error) { calls->Handled.push_back(error); };
		record.RestoreAnswer = static_cast<int>(0x88760091u);
		record.ReleaseAnswer = 1;
		Platform::DirectDraw = &directDraw;
		SetMode();
		DirectDrawWrap::Restore();
		Check("handler: both errors", record.Handled == (std::vector<int>{static_cast<int>(0x88760091u), 1}));
		Check("handler: no box", record.Boxes.empty());
		Check("handler: the mode zeroed", ModeZeroed());
		Check("handler: the object let go", Platform::DirectDraw == nullptr);
		Unhook();
	}

	// Twice: the second finds no object and asks nothing.
	{
		Calls record;
		Hook(record);
		Platform::DirectDraw = &directDraw;
		DirectDrawWrap::Restore();
		SetMode();
		DirectDrawWrap::Restore();
		Check("twice: two calls only", record.Order.size() == 2);
		Check("twice: the second keeps the mode", Drawing::RenderWidth == 800);
		Unhook();
	}

	Game::hWnd = savedWindow;
	Drawing::RenderWidth = 0;
	Drawing::RenderHeight = 0;
	Drawing::RenderBitsPerPixel = 0;
	if (failures == 0) {
		std::printf("w19a_ddrestore: all checks passed\n");
	}
	return failures == 0 ? 0 : 1;
}
