// The dialog frame drawn on a surface (wave 17a, shell pass).
// VERIFIES 0x52FEC0
// VERIFIES 0x532100
//
// Expected values by hand from the disassembly. The frame itself is
// OwnerDraw::DrawFrameAndScreen's (converted and verified elsewhere); here
// the order of the clear and the copy, the copy's source (a 16-bit surface
// of the target's size, already gone after the call) and its flags, the
// Hidden surface for a null one, and whether the surface goes to the
// screen (UpdatePrimarySurface asks for the window's client area first:
// the handler counts it and refuses, which ends that call). The frame is
// set up as loaded, with empty rectangles and no shapes: nothing drawn.
#include "ui/titlepicture.h"

#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "ui/ownerdraw.h"

#include <cstdio>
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

// A target that records what is done to it, in order.
struct Target : BSurface
{
	Target(int width, int height)
		: BSurface(width, height)
	{
	}

	bool Fill(unsigned color) override
	{
		Events.push_back("fill " + std::to_string(color));
		return true;
	}

	bool CopyFromWhole(Surface * source, bool unknown1, bool unknown2) override
	{
		Events.push_back("copy " + std::to_string(source->GetWidth()) + "x" + std::to_string(source->GetHeight()) + " "
			+ std::to_string(source->GetBytesPerPixel()) + " " + (unknown1 ? "1" : "0") + (unknown2 ? "1" : "0"));
		Source = source;
		return true;
	}

	std::vector<std::string> Events;
	Surface * Source = nullptr;
};

int clientAsks = 0;
void * clientWindow = nullptr;
char window;

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	Game::hWnd = &window;
	static RectangleStruct none{0, 0, 0, 0};
	OwnerDraw::MainScreenRect = &none;
	OwnerDraw::SideTopRect = &none;
	OwnerDraw::ButtonBackgroundRect = &none;
	OwnerDraw::SmallButtonAnimRect = &none;
	OwnerDraw::SideBottomRect = &none;
	OwnerDraw::LowerScreenRect = &none;
	OwnerDraw::ButtonBackgroundCount = 0;
	OwnerDraw::FrameLoaded = true;
	Platform::ClientRectHandler = [](void * which, LTRBStruct *) {
		++clientAsks;
		clientWindow = which;
		return 0;
	};

	// Not shown: cleared, then the frame copied whole (false, true).
	Target target(64, 48);
	Draw_Dialog_Frame(&target, false);
	Check("cleared, then copied", target.Events.size() == 2 && target.Events[0] == "fill 0"
		&& target.Events[1] == "copy 64x48 2 01");
	Check("not shown", clientAsks == 0);

	// A null surface is the Hidden one.
	Target hidden(32, 20);
	Surface * const savedHidden = DSurface::Hidden;
	DSurface::Hidden = &hidden;
	Draw_Dialog_Frame(nullptr, false);
	Check("null: the hidden surface", hidden.Events.size() == 2 && hidden.Events[0] == "fill 0"
		&& hidden.Events[1] == "copy 32x20 2 01");
	DSurface::Hidden = savedHidden;

	// Shown: then UpdatePrimarySurface (the game window's client area).
	target.Events.clear();
	Draw_Dialog_Frame(&target, true);
	Check("shown: drawn", target.Events.size() == 2);
	Check("shown: to the screen", clientAsks == 1 && clientWindow == &window);

	// The refresh: nothing unless the flag is set or it is forced; then the
	// flag cleared, the hidden surface drawn and shown twice.
	DSurface::Hidden = &hidden;
	hidden.Events.clear();
	clientAsks = 0;
	DialogFrameDirty = false;
	Refresh_Dialog_Frame(false);
	Check("refresh: not wanted", hidden.Events.empty() && clientAsks == 0);
	Refresh_Dialog_Frame(true);
	Check("refresh: forced", hidden.Events.size() == 2 && hidden.Events[0] == "fill 0" && clientAsks == 2
		&& !DialogFrameDirty);
	hidden.Events.clear();
	clientAsks = 0;
	DialogFrameDirty = true;
	Refresh_Dialog_Frame(false);
	Check("refresh: wanted", hidden.Events.size() == 2 && clientAsks == 2 && !DialogFrameDirty);
	DSurface::Hidden = savedHidden;

	Platform::ClientRectHandler = nullptr;
	OwnerDraw::FrameLoaded = false;
	OwnerDraw::MainScreenRect = nullptr;
	OwnerDraw::SideTopRect = nullptr;
	OwnerDraw::ButtonBackgroundRect = nullptr;
	OwnerDraw::SmallButtonAnimRect = nullptr;
	OwnerDraw::SideBottomRect = nullptr;
	OwnerDraw::LowerScreenRect = nullptr;
	Game::hWnd = nullptr;
	Drawing::RenderWidth = 0;
	Drawing::RenderHeight = 0;
	if (failures == 0) {
		std::printf("w17s_dialogframe_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
