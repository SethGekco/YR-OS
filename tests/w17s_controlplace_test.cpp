// The owner-drawn dialogs' controls placed again for a new screen size
// (wave 17a, shell pass): UpdateControlPosition's callback (0x60C0C0, not
// in the ledger's index, so not named here) and the pieces it places a
// control with.
// VERIFIES 0x608500
// VERIFIES 0x60AF50
// VERIFIES 0x60B000
// VERIFIES 0x60B1D0
// VERIFIES 0x60B350
// VERIFIES 0x60B420
// VERIFIES 0x60B550
// VERIFIES 0x60B610
// VERIFIES 0x60B7A0
// VERIFIES 0x60B950
// VERIFIES 0x602AE0
//
// Expected values from a Python model running the disassembly of
// gamemd-spawn.exe (an x86 interpreter over objdump's listing, with the
// same window world as tests/w17s_dialogworld.h; the import calls and the
// in-game flag answered by the model, the converted callees 0x601360,
// 0x608CD0, 0x609730, 0x624760 run as the executable's code). The tools
// are kept in re/briefs/w17s-tools/.
#include "w17s_dialogworld.h"
#include "w17s_gridids.h"

#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void CheckCase(char const * what, int index, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s (case %d)\n", what, index);
		++failures;
	}
}

bool SameMove(W17s::Move const & move, void * target, int x, int y, int width, int height)
{
	return move.Target == target && move.X == x && move.Y == y && move.Width == width && move.Height == height
		&& move.Repaint == 0;
}

// The frame the pieces read: two shapes and five rectangles.
SHPStruct SmallButtonAnim{};
SHPStruct SideButton{};
RectangleStruct ButtonBackground{0x278, 0xBE, 0xA8, 0x2B};
RectangleStruct SideBottom{0x278, 0x1D0, 0xA8, 0x88};
RectangleStruct ButtonSlot{0x358, 0x160, 0xA8, 0x2C};
RectangleStruct InGameSideBottom{0x358, 0x2E0, 0xA8, 0x40};
RectangleStruct InGameSideBase{0x358, 0x320, 0xA8, 0x20};

void SetFrame()
{
	SmallButtonAnim.Width = 0x93;
	SmallButtonAnim.Height = 0x25;
	SideButton.Width = 0x8F;
	SideButton.Height = 0x24;
	OwnerDraw::SmallButtonAnimShape = &SmallButtonAnim;
	OwnerDraw::SideButtonShape = &SideButton;
	OwnerDraw::ButtonBackgroundRect = &ButtonBackground;
	OwnerDraw::SideBottomRect = &SideBottom;
	OwnerDraw::InGameButtonSlotRect = &ButtonSlot;
	OwnerDraw::InGameSideBottomRect = &InGameSideBottom;
	OwnerDraw::InGameSideBaseRect = &InGameSideBase;
}

bool & InGame()
{
	return SessionClass::Instance.InGameFrameActive;
}

// ---- GetFixedControlRect: every pair of the dialogs and controls below
// at five render widths and both sides; the places it answers true for
// (182 of 1260), false (the rectangle untouched) for the rest.

struct FixedPlace
{
	int DialogID;
	int ControlID;
	int RenderWidth;
	int Side;
	RectangleStruct Place;
};

FixedPlace const FixedPlaces[] = {
	{0x94, 0x6EA, 800, 0, {0x8D, 0x3A, 0x15C, 0x88}},
	{0x94, 0x6EA, 800, 1, {0x8D, 0x3A, 0x15C, 0x88}},
	{0x94, 0x6EA, 1024, 0, {0x8D, 0x3A, 0x15C, 0x88}},
	{0x94, 0x6EA, 1024, 1, {0x8D, 0x3A, 0x15C, 0x88}},
	{0x94, 0x6EA, 1280, 0, {0x8D, 0x3A, 0x15C, 0x88}},
	{0x94, 0x6EA, 1280, 1, {0x8D, 0x3A, 0x15C, 0x88}},
	{0x94, 0x6EC, 800, 0, {0x8D, 0x16C, 0x15C, 0x88}},
	{0x94, 0x6EC, 800, 1, {0x8D, 0x16C, 0x15C, 0x88}},
	{0x94, 0x6EC, 1024, 0, {0x8D, 0x16C, 0x15C, 0x88}},
	{0x94, 0x6EC, 1024, 1, {0x8D, 0x16C, 0x15C, 0x88}},
	{0x94, 0x6EC, 1280, 0, {0x8D, 0x16C, 0x15C, 0x88}},
	{0x94, 0x6EC, 1280, 1, {0x8D, 0x16C, 0x15C, 0x88}},
	{0x94, 0x50F, 800, 0, {0xB1, 0x109, 0x110, 0x16}},
	{0x94, 0x50F, 800, 1, {0xB1, 0x109, 0x110, 0x16}},
	{0x94, 0x50F, 1024, 0, {0xB1, 0x109, 0x110, 0x16}},
	{0x94, 0x50F, 1024, 1, {0xB1, 0x109, 0x110, 0x16}},
	{0x94, 0x50F, 1280, 0, {0xB1, 0x109, 0x110, 0x16}},
	{0x94, 0x50F, 1280, 1, {0xB1, 0x109, 0x110, 0x16}},
	{0x94, 0x71E, 800, 0, {0xB1, 0x123, 0x8D, 0x14}},
	{0x94, 0x71E, 800, 1, {0xB1, 0x123, 0x8D, 0x14}},
	{0x94, 0x71E, 1024, 0, {0xB1, 0x123, 0x8D, 0x14}},
	{0x94, 0x71E, 1024, 1, {0xB1, 0x123, 0x8D, 0x14}},
	{0x94, 0x71E, 1280, 0, {0xB1, 0x123, 0x8D, 0x14}},
	{0x94, 0x71E, 1280, 1, {0xB1, 0x123, 0x8D, 0x14}},
	{0x94, 0x670, 800, 0, {0x135, 0x123, 0x8D, 0x14}},
	{0x94, 0x670, 800, 1, {0x135, 0x123, 0x8D, 0x14}},
	{0x94, 0x670, 1024, 0, {0x135, 0x123, 0x8D, 0x14}},
	{0x94, 0x670, 1024, 1, {0x135, 0x123, 0x8D, 0x14}},
	{0x94, 0x670, 1280, 0, {0x135, 0x123, 0x8D, 0x14}},
	{0x94, 0x670, 1280, 1, {0x135, 0x123, 0x8D, 0x14}},
	{0x94, 0x7A7, 800, 0, {0xA, 0xC6, 0x262, 0x14}},
	{0x94, 0x7A7, 800, 1, {0xA, 0xC6, 0x262, 0x14}},
	{0x94, 0x7A7, 1024, 0, {0xA, 0xC6, 0x262, 0x14}},
	{0x94, 0x7A7, 1024, 1, {0xA, 0xC6, 0x262, 0x14}},
	{0x94, 0x7A7, 1280, 0, {0xA, 0xC6, 0x262, 0x14}},
	{0x94, 0x7A7, 1280, 1, {0xA, 0xC6, 0x262, 0x14}},
	{0x94, 0x7A8, 800, 0, {0xA, 0x1F9, 0x262, 0x14}},
	{0x94, 0x7A8, 800, 1, {0xA, 0x1F9, 0x262, 0x14}},
	{0x94, 0x7A8, 1024, 0, {0xA, 0x1F9, 0x262, 0x14}},
	{0x94, 0x7A8, 1024, 1, {0xA, 0x1F9, 0x262, 0x14}},
	{0x94, 0x7A8, 1280, 0, {0xA, 0x1F9, 0x262, 0x14}},
	{0x94, 0x7A8, 1280, 1, {0xA, 0x1F9, 0x262, 0x14}},
	{0x103, 0x72B, 640, 0, {0x18, 0x8E, 0x1A8, 0xDC}},
	{0x103, 0x72B, 640, 1, {0x17, 0x82, 0x1A8, 0xE6}},
	{0x103, 0x72B, 799, 0, {0x18, 0x8E, 0x1A8, 0xDC}},
	{0x103, 0x72B, 799, 1, {0x17, 0x82, 0x1A8, 0xE6}},
	{0x103, 0x72B, 800, 0, {0x68, 0x8E, 0x1A8, 0xDC}},
	{0x103, 0x72B, 800, 1, {0x67, 0x82, 0x1A8, 0xE6}},
	{0x103, 0x72B, 1024, 0, {0x68, 0x8E, 0x1A8, 0xDC}},
	{0x103, 0x72B, 1024, 1, {0x67, 0x82, 0x1A8, 0xE6}},
	{0x103, 0x72B, 1280, 0, {0x68, 0x8E, 0x1A8, 0xDC}},
	{0x103, 0x72B, 1280, 1, {0x67, 0x82, 0x1A8, 0xE6}},
	{0xBC7, 0x72B, 640, 0, {0x18, 0x8E, 0x1A8, 0xDC}},
	{0xBC7, 0x72B, 640, 1, {0x17, 0x82, 0x1A8, 0xE6}},
	{0xBC7, 0x72B, 799, 0, {0x18, 0x8E, 0x1A8, 0xDC}},
	{0xBC7, 0x72B, 799, 1, {0x17, 0x82, 0x1A8, 0xE6}},
	{0xBC7, 0x72B, 800, 0, {0x68, 0x8E, 0x1A8, 0xDC}},
	{0xBC7, 0x72B, 800, 1, {0x67, 0x82, 0x1A8, 0xE6}},
	{0xBC7, 0x72B, 1024, 0, {0x68, 0x8E, 0x1A8, 0xDC}},
	{0xBC7, 0x72B, 1024, 1, {0x67, 0x82, 0x1A8, 0xE6}},
	{0xBC7, 0x72B, 1280, 0, {0x68, 0x8E, 0x1A8, 0xDC}},
	{0xBC7, 0x72B, 1280, 1, {0x67, 0x82, 0x1A8, 0xE6}},
	{0xBC, 0x72F, 640, 0, {0x34, 0x4E, 0x18C, 0x8F}},
	{0xBC, 0x72F, 640, 1, {0x34, 0x4E, 0x18C, 0x8F}},
	{0xBC, 0x72F, 800, 0, {0x3C, 0x62, 0x21C, 0x8F}},
	{0xBC, 0x72F, 800, 1, {0x3C, 0x62, 0x21C, 0x8F}},
	{0xBC, 0x72F, 1024, 0, {0x3C, 0x62, 0x21C, 0x8F}},
	{0xBC, 0x72F, 1024, 1, {0x3C, 0x62, 0x21C, 0x8F}},
	{0xBC, 0x732, 640, 0, {0x6E, 0xD7, 0x10A, 0x15}},
	{0xBC, 0x732, 640, 1, {0x6E, 0xD7, 0x10A, 0x15}},
	{0xBC, 0x732, 800, 0, {0xB4, 0xD7, 0x10A, 0x16}},
	{0xBC, 0x732, 800, 1, {0xB4, 0xD7, 0x10A, 0x16}},
	{0xBC, 0x732, 1024, 0, {0xB4, 0xD7, 0x10A, 0x16}},
	{0xBC, 0x732, 1024, 1, {0xB4, 0xD7, 0x10A, 0x16}},
	{0xBC, 0x78C, 640, 0, {0x15A, 0xBE, 0x4B, 0x14}},
	{0xBC, 0x78C, 640, 1, {0x15A, 0xBE, 0x4B, 0x14}},
	{0xBC, 0x78C, 800, 0, {0x1AE, 0xBE, 0x4B, 0x14}},
	{0xBC, 0x78C, 800, 1, {0x1AE, 0xBE, 0x4B, 0x14}},
	{0xBC, 0x78C, 1024, 0, {0x1AE, 0xBE, 0x4B, 0x14}},
	{0xBC, 0x78C, 1024, 1, {0x1AE, 0xBE, 0x4B, 0x14}},
	{0xBC, 0x78D, 640, 0, {0xE4, 0xBE, 0x4B, 0x14}},
	{0xBC, 0x78D, 640, 1, {0xE4, 0xBE, 0x4B, 0x14}},
	{0xBC, 0x78D, 800, 0, {0x127, 0xBE, 0x4B, 0x14}},
	{0xBC, 0x78D, 800, 1, {0x127, 0xBE, 0x4B, 0x14}},
	{0xBC, 0x78D, 1024, 0, {0x127, 0xBE, 0x4B, 0x14}},
	{0xBC, 0x78D, 1024, 1, {0x127, 0xBE, 0x4B, 0x14}},
	{0xBC, 0x78E, 640, 0, {0x50, 0xBE, 0x4B, 0x14}},
	{0xBC, 0x78E, 640, 1, {0x50, 0xBE, 0x4B, 0x14}},
	{0xBC, 0x78E, 800, 0, {0xAA, 0xBE, 0x4B, 0x14}},
	{0xBC, 0x78E, 800, 1, {0xAA, 0xBE, 0x4B, 0x14}},
	{0xBC, 0x78E, 1024, 0, {0xAA, 0xBE, 0x4B, 0x14}},
	{0xBC, 0x78E, 1024, 1, {0xAA, 0xBE, 0x4B, 0x14}},
	{0xBD, 0x72F, 640, 0, {0x34, 0x4E, 0x18C, 0x8F}},
	{0xBD, 0x72F, 640, 1, {0x34, 0x4E, 0x18C, 0x8F}},
	{0xBD, 0x72F, 800, 0, {0x3C, 0x62, 0x21C, 0x8F}},
	{0xBD, 0x72F, 800, 1, {0x3C, 0x62, 0x21C, 0x8F}},
	{0xBD, 0x72F, 1024, 0, {0x3C, 0x62, 0x21C, 0x8F}},
	{0xBD, 0x72F, 1024, 1, {0x3C, 0x62, 0x21C, 0x8F}},
	{0xBD, 0x732, 640, 0, {0x6E, 0xD7, 0x10A, 0x15}},
	{0xBD, 0x732, 640, 1, {0x6E, 0xD7, 0x10A, 0x15}},
	{0xBD, 0x732, 800, 0, {0xB4, 0xD7, 0x10A, 0x16}},
	{0xBD, 0x732, 800, 1, {0xB4, 0xD7, 0x10A, 0x16}},
	{0xBD, 0x732, 1024, 0, {0xB4, 0xD7, 0x10A, 0x16}},
	{0xBD, 0x732, 1024, 1, {0xB4, 0xD7, 0x10A, 0x16}},
	{0xBD, 0x78C, 640, 0, {0x15A, 0xBE, 0x4B, 0x14}},
	{0xBD, 0x78C, 640, 1, {0x15A, 0xBE, 0x4B, 0x14}},
	{0xBD, 0x78C, 800, 0, {0x1AE, 0xBE, 0x4B, 0x14}},
	{0xBD, 0x78C, 800, 1, {0x1AE, 0xBE, 0x4B, 0x14}},
	{0xBD, 0x78C, 1024, 0, {0x1AE, 0xBE, 0x4B, 0x14}},
	{0xBD, 0x78C, 1024, 1, {0x1AE, 0xBE, 0x4B, 0x14}},
	{0xBD, 0x78D, 640, 0, {0xE4, 0xBE, 0x4B, 0x14}},
	{0xBD, 0x78D, 640, 1, {0xE4, 0xBE, 0x4B, 0x14}},
	{0xBD, 0x78D, 800, 0, {0x127, 0xBE, 0x4B, 0x14}},
	{0xBD, 0x78D, 800, 1, {0x127, 0xBE, 0x4B, 0x14}},
	{0xBD, 0x78D, 1024, 0, {0x127, 0xBE, 0x4B, 0x14}},
	{0xBD, 0x78D, 1024, 1, {0x127, 0xBE, 0x4B, 0x14}},
	{0xBD, 0x78E, 640, 0, {0x50, 0xBE, 0x4B, 0x14}},
	{0xBD, 0x78E, 640, 1, {0x50, 0xBE, 0x4B, 0x14}},
	{0xBD, 0x78E, 800, 0, {0xAA, 0xBE, 0x4B, 0x14}},
	{0xBD, 0x78E, 800, 1, {0xAA, 0xBE, 0x4B, 0x14}},
	{0xBD, 0x78E, 1024, 0, {0xAA, 0xBE, 0x4B, 0x14}},
	{0xBD, 0x78E, 1024, 1, {0xAA, 0xBE, 0x4B, 0x14}},
	{0xC2, 0x72F, 640, 0, {0x34, 0x4E, 0x18C, 0x8F}},
	{0xC2, 0x72F, 640, 1, {0x34, 0x4E, 0x18C, 0x8F}},
	{0xC2, 0x72F, 800, 0, {0x3C, 0x62, 0x21C, 0x8F}},
	{0xC2, 0x72F, 800, 1, {0x3C, 0x62, 0x21C, 0x8F}},
	{0xC2, 0x72F, 1024, 0, {0x3C, 0x62, 0x21C, 0x8F}},
	{0xC2, 0x72F, 1024, 1, {0x3C, 0x62, 0x21C, 0x8F}},
	{0xC2, 0x732, 640, 0, {0x6E, 0xD7, 0x10A, 0x16}},
	{0xC2, 0x732, 640, 1, {0x6E, 0xD7, 0x10A, 0x16}},
	{0xC2, 0x732, 800, 0, {0xB4, 0xD7, 0x10A, 0x15}},
	{0xC2, 0x732, 800, 1, {0xB4, 0xD7, 0x10A, 0x15}},
	{0xC2, 0x732, 1024, 0, {0xB4, 0xD7, 0x10A, 0x15}},
	{0xC2, 0x732, 1024, 1, {0xB4, 0xD7, 0x10A, 0x15}},
	{0xC2, 0x78C, 640, 0, {0x15A, 0xBE, 0x4B, 0x14}},
	{0xC2, 0x78C, 640, 1, {0x15A, 0xBE, 0x4B, 0x14}},
	{0xC2, 0x78C, 800, 0, {0x1AE, 0xBE, 0x4B, 0x14}},
	{0xC2, 0x78C, 800, 1, {0x1AE, 0xBE, 0x4B, 0x14}},
	{0xC2, 0x78C, 1024, 0, {0x1AE, 0xBE, 0x4B, 0x14}},
	{0xC2, 0x78C, 1024, 1, {0x1AE, 0xBE, 0x4B, 0x14}},
	{0xC2, 0x78D, 640, 0, {0xE4, 0xBE, 0x4B, 0x14}},
	{0xC2, 0x78D, 640, 1, {0xE4, 0xBE, 0x4B, 0x14}},
	{0xC2, 0x78D, 800, 0, {0x127, 0xBE, 0x4B, 0x14}},
	{0xC2, 0x78D, 800, 1, {0x127, 0xBE, 0x4B, 0x14}},
	{0xC2, 0x78D, 1024, 0, {0x127, 0xBE, 0x4B, 0x14}},
	{0xC2, 0x78D, 1024, 1, {0x127, 0xBE, 0x4B, 0x14}},
	{0xC2, 0x78E, 640, 0, {0x50, 0xBE, 0x4B, 0x14}},
	{0xC2, 0x78E, 640, 1, {0x50, 0xBE, 0x4B, 0x14}},
	{0xC2, 0x78E, 800, 0, {0xAA, 0xBE, 0x4B, 0x14}},
	{0xC2, 0x78E, 800, 1, {0xAA, 0xBE, 0x4B, 0x14}},
	{0xC2, 0x78E, 1024, 0, {0xAA, 0xBE, 0x4B, 0x14}},
	{0xC2, 0x78E, 1024, 1, {0xAA, 0xBE, 0x4B, 0x14}},
	{0xC9, 0x72F, 640, 0, {0x34, 0x4E, 0x18C, 0x8F}},
	{0xC9, 0x72F, 640, 1, {0x34, 0x4E, 0x18C, 0x8F}},
	{0xC9, 0x72F, 800, 0, {0x3C, 0x62, 0x21C, 0x8F}},
	{0xC9, 0x72F, 800, 1, {0x3C, 0x62, 0x21C, 0x8F}},
	{0xC9, 0x72F, 1024, 0, {0x3C, 0x62, 0x21C, 0x8F}},
	{0xC9, 0x72F, 1024, 1, {0x3C, 0x62, 0x21C, 0x8F}},
	{0xC9, 0x732, 640, 0, {0x6E, 0xD7, 0x10A, 0x15}},
	{0xC9, 0x732, 640, 1, {0x6E, 0xD7, 0x10A, 0x15}},
	{0xC9, 0x732, 800, 0, {0xB4, 0xD7, 0x10A, 0x16}},
	{0xC9, 0x732, 800, 1, {0xB4, 0xD7, 0x10A, 0x16}},
	{0xC9, 0x732, 1024, 0, {0xB4, 0xD7, 0x10A, 0x16}},
	{0xC9, 0x732, 1024, 1, {0xB4, 0xD7, 0x10A, 0x16}},
	{0xC9, 0x78C, 640, 0, {0x15A, 0xBE, 0x4B, 0x14}},
	{0xC9, 0x78C, 640, 1, {0x15A, 0xBE, 0x4B, 0x14}},
	{0xC9, 0x78C, 800, 0, {0x1AE, 0xBE, 0x4B, 0x14}},
	{0xC9, 0x78C, 800, 1, {0x1AE, 0xBE, 0x4B, 0x14}},
	{0xC9, 0x78C, 1024, 0, {0x1AE, 0xBE, 0x4B, 0x14}},
	{0xC9, 0x78C, 1024, 1, {0x1AE, 0xBE, 0x4B, 0x14}},
	{0xC9, 0x78D, 640, 0, {0xE4, 0xBE, 0x4B, 0x14}},
	{0xC9, 0x78D, 640, 1, {0xE4, 0xBE, 0x4B, 0x14}},
	{0xC9, 0x78D, 800, 0, {0x127, 0xBE, 0x4B, 0x14}},
	{0xC9, 0x78D, 800, 1, {0x127, 0xBE, 0x4B, 0x14}},
	{0xC9, 0x78D, 1024, 0, {0x127, 0xBE, 0x4B, 0x14}},
	{0xC9, 0x78D, 1024, 1, {0x127, 0xBE, 0x4B, 0x14}},
	{0xC9, 0x78E, 640, 0, {0x50, 0xBE, 0x4B, 0x14}},
	{0xC9, 0x78E, 640, 1, {0x50, 0xBE, 0x4B, 0x14}},
	{0xC9, 0x78E, 800, 0, {0xAA, 0xBE, 0x4B, 0x14}},
	{0xC9, 0x78E, 800, 1, {0xAA, 0xBE, 0x4B, 0x14}},
	{0xC9, 0x78E, 1024, 0, {0xAA, 0xBE, 0x4B, 0x14}},
	{0xC9, 0x78E, 1024, 1, {0xAA, 0xBE, 0x4B, 0x14}},
};

void TestFixedControlRect()
{
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	int const dialogs[] = {0x94, 0x103, 0xBC7, 0xBC, 0xBD, 0xC2, 0xC9, 0x55, -1};
	int const controls[] = {0x6EA, 0x6EC, 0x50F, 0x71E, 0x670, 0x7A7, 0x7A8, 0x72B, 0x72F, 0x732, 0x78C, 0x78D,
		0x78E, 0x123};
	int const widths[] = {640, 799, 800, 1024, 1280};
	int const savedWidth = Drawing::RenderWidth;
	int answered = 0;
	for (int dialog : dialogs) {
		for (int control : controls) {
			for (int width : widths) {
				for (int side = 0; side < 2; ++side) {
					W17s::Reset();
					if (dialog >= 0) {
						W17s::Enter(0).DialogID = dialog;
					}
					W17s::Windows[1].ID = control;
					Drawing::RenderWidth = width;
					scenario.PlayerSideIndex = side;
					RectangleStruct place{0x77777777, 0x77777777, 0x77777777, 0x77777777};
					bool const got = OwnerDraw::GetFixedControlRect(W17s::Handle(0), W17s::Handle(1), &place);
					FixedPlace const * expected = nullptr;
					for (FixedPlace const & entry : FixedPlaces) {
						if (entry.DialogID == dialog && entry.ControlID == control && entry.RenderWidth == width
							&& entry.Side == side) {
							expected = &entry;
						}
					}
					bool ok;
					if (expected != nullptr) {
						++answered;
						ok = got && place.X == expected->Place.X && place.Y == expected->Place.Y
							&& place.Width == expected->Place.Width && place.Height == expected->Place.Height;
					} else {
						ok = !got && place.X == 0x77777777 && place.Y == 0x77777777 && place.Width == 0x77777777
							&& place.Height == 0x77777777;
					}
					if (!ok) {
						std::printf("FAIL fixed place: dialog 0x%X control 0x%X width %d side %d\n", dialog, control,
							width, side);
						++failures;
					}
				}
			}
		}
	}
	Check("fixed place: every listed place answered", answered == 182);
	Drawing::RenderWidth = savedWidth;
	ScenarioClass::Instance = nullptr;
}

// ---- The eight pieces: each on five parents (a window rectangle and a
// client area that differs for two), two controls, out of and in game;
// the layout size's height and the control's entry (none, ExtraWidth 0,
// ExtraWidth 0x20) vary along. Each moves the control once (no repaint)
// or not at all; PlaceControlAt invalidates it.

struct Parent
{
	LTRBStruct Rect;
	LTRBStruct Client;
};

Parent const Parents[] = {
	{{0, 0, 640, 480}, {0, 0, 640, 480}},
	{{0, 0, 800, 600}, {0, 0, 794, 575}},
	{{0, 0, 1024, 768}, {0, 0, 1024, 768}},
	{{100, 50, 1380, 1074}, {0, 0, 1274, 999}},
	{{10, 20, 700, 500}, {0, 0, 690, 480}},
};

struct Offset
{
	int X;
	int Y;
	int Width;
	int Height;
};

Offset const Controls[] = {{300, 250, 80, 22}, {33, 7, 87, 33}};

struct Placement
{
	int Piece;
	int Parent;
	int Control;
	int InGame;
	int BaseHeight;
	int Extra;
	int Moved;
	int X;
	int Y;
	int Width;
	int Height;
	int Invalidated;
};

Placement const Placements[] = {
	{0, 0, 0, 0, 600, 0, 1, 141, 58, 348, 136, 1},
	{0, 0, 0, 1, 768, 1, 1, 141, 58, 348, 136, 1},
	{0, 0, 1, 0, 600, 2, 1, 141, 58, 348, 136, 1},
	{0, 0, 1, 1, 768, 0, 1, 141, 58, 348, 136, 1},
	{0, 1, 0, 0, 600, 1, 1, 141, 58, 348, 136, 1},
	{0, 1, 0, 1, 768, 2, 1, 141, 58, 348, 136, 1},
	{0, 1, 1, 0, 600, 0, 1, 141, 58, 348, 136, 1},
	{0, 1, 1, 1, 768, 1, 1, 141, 58, 348, 136, 1},
	{0, 2, 0, 0, 600, 2, 1, 253, 142, 348, 136, 1},
	{0, 2, 0, 1, 768, 0, 1, 141, 58, 348, 136, 1},
	{0, 2, 1, 0, 600, 1, 1, 253, 142, 348, 136, 1},
	{0, 2, 1, 1, 768, 2, 1, 141, 58, 348, 136, 1},
	{0, 3, 0, 0, 600, 0, 1, 381, 270, 348, 136, 1},
	{0, 3, 0, 1, 768, 1, 1, 141, 58, 348, 136, 1},
	{0, 3, 1, 0, 600, 2, 1, 381, 270, 348, 136, 1},
	{0, 3, 1, 1, 768, 0, 1, 141, 58, 348, 136, 1},
	{0, 4, 0, 0, 600, 1, 1, 141, 58, 348, 136, 1},
	{0, 4, 0, 1, 768, 2, 1, 141, 58, 348, 136, 1},
	{0, 4, 1, 0, 600, 0, 1, 141, 58, 348, 136, 1},
	{0, 4, 1, 1, 768, 1, 1, 141, 58, 348, 136, 1},
	{1, 0, 0, 0, 600, 0, 1, 484, 233, 147, 37, 0},
	{1, 0, 0, 1, 768, 1, 1, 493, 388, 143, 36, 0},
	{1, 0, 1, 0, 600, 2, 1, 484, 18, 147, 37, 0},
	{1, 0, 1, 1, 768, 0, 1, 493, 244, 143, 36, 0},
	{1, 1, 0, 0, 600, 1, 1, 644, 233, 147, 37, 0},
	{1, 1, 0, 1, 768, 2, 1, 653, 388, 143, 36, 0},
	{1, 1, 1, 0, 600, 0, 1, 644, 18, 147, 37, 0},
	{1, 1, 1, 1, 768, 1, 1, 653, 244, 143, 36, 0},
	{1, 2, 0, 0, 600, 2, 1, 756, 319, 147, 37, 0},
	{1, 2, 0, 1, 768, 0, 1, 877, 388, 143, 36, 0},
	{1, 2, 1, 0, 600, 1, 1, 756, 104, 147, 37, 0},
	{1, 2, 1, 1, 768, 2, 1, 877, 244, 143, 36, 0},
	{1, 3, 0, 0, 600, 0, 1, 884, 448, 147, 37, 0},
	{1, 3, 0, 1, 768, 1, 1, 1133, 388, 143, 36, 0},
	{1, 3, 1, 0, 600, 2, 1, 884, 233, 147, 37, 0},
	{1, 3, 1, 1, 768, 0, 1, 1133, 244, 143, 36, 0},
	{1, 4, 0, 0, 600, 1, 1, 534, 233, 147, 37, 0},
	{1, 4, 0, 1, 768, 2, 1, 543, 388, 143, 36, 0},
	{1, 4, 1, 0, 600, 0, 1, 534, 18, 147, 37, 0},
	{1, 4, 1, 1, 768, 1, 1, 543, 244, 143, 36, 0},
	{2, 0, 0, 0, 600, 0, 1, 516, 250, 80, 22, 0},
	{2, 0, 0, 1, 768, 1, 1, 516, 250, 80, 22, 0},
	{2, 0, 1, 0, 600, 2, 1, 521, 7, 87, 33, 0},
	{2, 0, 1, 1, 768, 0, 1, 513, 7, 87, 33, 0},
	{2, 1, 0, 0, 600, 1, 1, 676, 250, 80, 22, 0},
	{2, 1, 0, 1, 768, 2, 1, 688, 250, 80, 22, 0},
	{2, 1, 1, 0, 600, 0, 1, 673, 7, 87, 33, 0},
	{2, 1, 1, 1, 768, 1, 1, 673, 7, 87, 33, 0},
	{2, 2, 0, 0, 600, 2, 1, 800, 334, 80, 22, 0},
	{2, 2, 0, 1, 768, 0, 1, 900, 250, 80, 22, 0},
	{2, 2, 1, 0, 600, 1, 1, 785, 91, 87, 33, 0},
	{2, 2, 1, 1, 768, 2, 1, 905, 7, 87, 33, 0},
	{2, 3, 0, 0, 600, 0, 1, 916, 462, 80, 22, 0},
	{2, 3, 0, 1, 768, 1, 1, 1156, 250, 80, 22, 0},
	{2, 3, 1, 0, 600, 2, 1, 921, 219, 87, 33, 0},
	{2, 3, 1, 1, 768, 0, 1, 1153, 7, 87, 33, 0},
	{2, 4, 0, 0, 600, 1, 1, 566, 250, 80, 22, 0},
	{2, 4, 0, 1, 768, 2, 1, 578, 250, 80, 22, 0},
	{2, 4, 1, 0, 600, 0, 1, 563, 7, 87, 33, 0},
	{2, 4, 1, 1, 768, 1, 1, 563, 7, 87, 33, 0},
	{3, 0, 0, 0, 600, 0, 1, 484, 405, 147, 37, 0},
	{3, 0, 0, 1, 768, 1, 1, 493, 700, 143, 36, 0},
	{3, 0, 1, 0, 600, 2, 1, 484, 405, 147, 37, 0},
	{3, 0, 1, 1, 768, 0, 1, 493, 700, 143, 36, 0},
	{3, 1, 0, 0, 600, 1, 1, 644, 405, 147, 37, 0},
	{3, 1, 0, 1, 768, 2, 1, 653, 700, 143, 36, 0},
	{3, 1, 1, 0, 600, 0, 1, 644, 405, 147, 37, 0},
	{3, 1, 1, 1, 768, 1, 1, 653, 700, 143, 36, 0},
	{3, 2, 0, 0, 600, 2, 1, 756, 405, 147, 37, 0},
	{3, 2, 0, 1, 768, 0, 1, 877, 700, 143, 36, 0},
	{3, 2, 1, 0, 600, 1, 1, 756, 405, 147, 37, 0},
	{3, 2, 1, 1, 768, 2, 1, 877, 700, 143, 36, 0},
	{3, 3, 0, 0, 600, 0, 1, 884, 405, 147, 37, 0},
	{3, 3, 0, 1, 768, 1, 1, 1133, 700, 143, 36, 0},
	{3, 3, 1, 0, 600, 2, 1, 884, 405, 147, 37, 0},
	{3, 3, 1, 1, 768, 0, 1, 1133, 700, 143, 36, 0},
	{3, 4, 0, 0, 600, 1, 1, 534, 405, 147, 37, 0},
	{3, 4, 0, 1, 768, 2, 1, 543, 700, 143, 36, 0},
	{3, 4, 1, 0, 600, 0, 1, 534, 405, 147, 37, 0},
	{3, 4, 1, 1, 768, 1, 1, 543, 700, 143, 36, 0},
	{4, 0, 0, 0, 600, 0, 1, 516, 442, 80, 22, 0},
	{4, 0, 0, 1, 768, 1, 1, 516, 778, 80, 22, 0},
	{4, 0, 1, 0, 600, 2, 1, 521, 431, 87, 33, 0},
	{4, 0, 1, 1, 768, 0, 1, 513, 767, 87, 33, 0},
	{4, 1, 0, 0, 600, 1, 1, 670, 442, 80, 22, 0},
	{4, 1, 0, 1, 768, 2, 1, 682, 778, 80, 22, 0},
	{4, 1, 1, 0, 600, 0, 1, 667, 431, 87, 33, 0},
	{4, 1, 1, 1, 768, 1, 1, 667, 767, 87, 33, 0},
	{4, 2, 0, 0, 600, 2, 1, 800, 442, 80, 22, 0},
	{4, 2, 0, 1, 768, 0, 1, 900, 778, 80, 22, 0},
	{4, 2, 1, 0, 600, 1, 1, 785, 431, 87, 33, 0},
	{4, 2, 1, 1, 768, 2, 1, 905, 767, 87, 33, 0},
	{4, 3, 0, 0, 600, 0, 1, 913, 442, 80, 22, 0},
	{4, 3, 0, 1, 768, 1, 1, 1150, 778, 80, 22, 0},
	{4, 3, 1, 0, 600, 2, 1, 918, 431, 87, 33, 0},
	{4, 3, 1, 1, 768, 0, 1, 1147, 767, 87, 33, 0},
	{4, 4, 0, 0, 600, 1, 1, 566, 442, 80, 22, 0},
	{4, 4, 0, 1, 768, 2, 1, 578, 778, 80, 22, 0},
	{4, 4, 1, 0, 600, 0, 1, 563, 431, 87, 33, 0},
	{4, 4, 1, 1, 768, 1, 1, 563, 767, 87, 33, 0},
	{5, 0, 0, 0, 600, 0, 1, 10, 457, 80, 22, 0},
	{5, 0, 0, 1, 768, 1, 1, 10, 457, 80, 22, 0},
	{5, 0, 1, 0, 600, 2, 1, 10, 446, 87, 33, 0},
	{5, 0, 1, 1, 768, 0, 1, 10, 446, 87, 33, 0},
	{5, 1, 0, 0, 600, 1, 1, 10, 552, 80, 22, 0},
	{5, 1, 0, 1, 768, 2, 1, 10, 552, 80, 22, 0},
	{5, 1, 1, 0, 600, 0, 1, 10, 541, 87, 33, 0},
	{5, 1, 1, 1, 768, 1, 1, 10, 541, 87, 33, 0},
	{5, 2, 0, 0, 600, 2, 1, 122, 661, 80, 22, 0},
	{5, 2, 0, 1, 768, 0, 1, 10, 745, 80, 22, 0},
	{5, 2, 1, 0, 600, 1, 1, 122, 650, 87, 33, 0},
	{5, 2, 1, 1, 768, 2, 1, 10, 734, 87, 33, 0},
	{5, 3, 0, 0, 600, 0, 1, 247, 777, 80, 22, 0},
	{5, 3, 0, 1, 768, 1, 1, 10, 976, 80, 22, 0},
	{5, 3, 1, 0, 600, 2, 1, 247, 766, 87, 33, 0},
	{5, 3, 1, 1, 768, 0, 1, 10, 965, 87, 33, 0},
	{5, 4, 0, 0, 600, 1, 1, 10, 457, 80, 22, 0},
	{5, 4, 0, 1, 768, 2, 1, 10, 457, 80, 22, 0},
	{5, 4, 1, 0, 600, 0, 1, 10, 446, 87, 33, 0},
	{5, 4, 1, 1, 768, 1, 1, 10, 446, 87, 33, 0},
	{6, 0, 0, 0, 600, 0, 1, 516, 578, 80, 22, 0},
	{6, 0, 0, 1, 768, 1, 1, 516, 810, 80, 22, 0},
	{6, 0, 1, 0, 600, 2, 1, 521, 567, 87, 33, 0},
	{6, 0, 1, 1, 768, 0, 1, 513, 799, 87, 33, 0},
	{6, 1, 0, 0, 600, 1, 1, 670, 578, 80, 22, 0},
	{6, 1, 0, 1, 768, 2, 1, 682, 810, 80, 22, 0},
	{6, 1, 1, 0, 600, 0, 1, 667, 567, 87, 33, 0},
	{6, 1, 1, 1, 768, 1, 1, 667, 799, 87, 33, 0},
	{6, 2, 0, 0, 600, 2, 1, 800, 578, 80, 22, 0},
	{6, 2, 0, 1, 768, 0, 1, 900, 810, 80, 22, 0},
	{6, 2, 1, 0, 600, 1, 1, 785, 567, 87, 33, 0},
	{6, 2, 1, 1, 768, 2, 1, 905, 799, 87, 33, 0},
	{6, 3, 0, 0, 600, 0, 1, 913, 578, 80, 22, 0},
	{6, 3, 0, 1, 768, 1, 1, 1150, 810, 80, 22, 0},
	{6, 3, 1, 0, 600, 2, 1, 918, 567, 87, 33, 0},
	{6, 3, 1, 1, 768, 0, 1, 1147, 799, 87, 33, 0},
	{6, 4, 0, 0, 600, 1, 1, 566, 578, 80, 22, 0},
	{6, 4, 0, 1, 768, 2, 1, 578, 810, 80, 22, 0},
	{6, 4, 1, 0, 600, 0, 1, 563, 567, 87, 33, 0},
	{6, 4, 1, 1, 768, 1, 1, 563, 799, 87, 33, 0},
	{7, 0, 0, 0, 600, 0, 0, 0, 0, 0, 0, 0},
	{7, 0, 0, 1, 768, 1, 1, 220, 190, 80, 22, 0},
	{7, 0, 1, 0, 600, 2, 0, 0, 0, 0, 0, 0},
	{7, 0, 1, 1, 768, 0, 1, 0, 0, 87, 33, 0},
	{7, 1, 0, 0, 600, 1, 0, 0, 0, 0, 0, 0},
	{7, 1, 0, 1, 768, 2, 1, 300, 250, 80, 22, 0},
	{7, 1, 1, 0, 600, 0, 0, 0, 0, 0, 0, 0},
	{7, 1, 1, 1, 768, 1, 1, 33, 7, 87, 33, 0},
	{7, 2, 0, 0, 600, 2, 0, 0, 0, 0, 0, 0},
	{7, 2, 0, 1, 768, 0, 1, 412, 334, 80, 22, 0},
	{7, 2, 1, 0, 600, 1, 0, 0, 0, 0, 0, 0},
	{7, 2, 1, 1, 768, 2, 1, 145, 91, 87, 33, 0},
	{7, 3, 0, 0, 600, 0, 0, 0, 0, 0, 0, 0},
	{7, 3, 0, 1, 768, 1, 1, 640, 512, 80, 22, 0},
	{7, 3, 1, 0, 600, 2, 0, 0, 0, 0, 0, 0},
	{7, 3, 1, 1, 768, 0, 1, 373, 269, 87, 33, 0},
	{7, 4, 0, 0, 600, 1, 0, 0, 0, 0, 0, 0},
	{7, 4, 0, 1, 768, 2, 1, 255, 210, 80, 22, 0},
	{7, 4, 1, 0, 600, 0, 0, 0, 0, 0, 0, 0},
	{7, 4, 1, 1, 768, 1, 1, 0, 0, 87, 33, 0},
};

void Place(int piece, OwnerDrawLayoutSize * base)
{
	void * const control = W17s::Handle(1);
	RectangleStruct const place{0x8D, 0x3A, 0x15C, 0x88};
	switch (piece) {
	case 0: OwnerDraw::PlaceControlAt(control, &place); break;
	case 1: OwnerDraw::PlaceSideButton(control, base); break;
	case 2: OwnerDraw::PlaceSideColumnControl(control, base); break;
	case 3: OwnerDraw::PlaceBottomSideButton(control); break;
	case 4: OwnerDraw::PlaceSideBottomControl(control); break;
	case 5: OwnerDraw::PlaceBottomLeftControl(control); break;
	case 6: OwnerDraw::PlaceSideBottomControlLow(control); break;
	case 7: OwnerDraw::CenterControlInGame(control); break;
	}
}

void TestPieces()
{
	SetFrame();
	int index = 0;
	for (Placement const & entry : Placements) {
		W17s::Reset();
		Parent const & parent = Parents[entry.Parent];
		Offset const & offset = Controls[entry.Control];
		W17s::Windows[0].Rect = parent.Rect;
		W17s::Windows[0].Client = parent.Client;
		W17s::Windows[1].Parent = W17s::Handle(0);
		W17s::Windows[1].Rect = W17s::Box(parent.Rect.Left + offset.X, parent.Rect.Top + offset.Y, offset.Width,
			offset.Height);
		if (entry.Extra != 0) {
			OwnerDrawDialogElement & element = W17s::Enter(1);
			element.ControlType = 0;
			element.SetExtraWidth(entry.Extra == 2 ? 0x20 : 0);
		}
		InGame() = entry.InGame != 0;
		OwnerDrawLayoutSize base{1024, entry.BaseHeight};
		Place(entry.Piece, &base);
		bool ok = static_cast<int>(W17s::Moves.size()) == entry.Moved
			&& static_cast<int>(W17s::Invalidated.size()) == entry.Invalidated;
		if (ok && entry.Moved != 0) {
			ok = SameMove(W17s::Moves[0], W17s::Handle(1), entry.X, entry.Y, entry.Width, entry.Height);
		}
		if (ok && entry.Invalidated != 0) {
			ok = W17s::Invalidated[0] == W17s::Handle(1);
		}
		CheckCase("piece", index, ok);
		++index;
	}
	InGame() = false;
}

// ---- NudgeControl: every DialogID of the grid against every control id,
// out of game at a render width of 800 (the parent at (100, 50), the
// control 40 right and 30 down of it, 80 by 22); then 0x694 of every
// dialog in game, and every control of 0x103 at 640 out of and in game.
// The moves it makes; none for the rest.

struct Nudge
{
	int DialogID;
	int ControlID;
	int X;
	int Y;
	int Width;
	int Height;
};

Nudge const NudgesOut800[] = {
	{0x6B, 0x694, 40, 31, 80, 22},
	{0x73, 0x694, 40, 37, 80, 23},
	{0x94, 0x694, 40, 37, 80, 23},
	{0xA3, 0x694, 40, 37, 80, 23},
	{0xB5, 0x694, 40, 37, 80, 23},
	{0xB7, 0x694, 40, 37, 80, 23},
	{0xB8, 0x694, 40, 37, 80, 23},
	{0xBB, 0x540, 40, 30, 79, 22},
	{0xBB, 0x694, 40, 37, 80, 23},
	{0xBC, 0x3E8, 39, 30, 80, 22},
	{0xBC, 0x402, 40, 29, 80, 22},
	{0xBC, 0x53F, 40, 30, 81, 22},
	{0xBC, 0x54D, 39, 30, 80, 22},
	{0xBC, 0x54E, 39, 30, 80, 22},
	{0xBC, 0x54F, 40, 29, 80, 22},
	{0xBC, 0x694, 40, 31, 80, 22},
	{0xBC, 0x69A, 39, 30, 80, 22},
	{0xBD, 0x3E8, 39, 30, 80, 22},
	{0xBD, 0x402, 40, 29, 80, 22},
	{0xBD, 0x53F, 40, 30, 81, 22},
	{0xBD, 0x54D, 39, 30, 80, 22},
	{0xBD, 0x54E, 39, 30, 80, 22},
	{0xBD, 0x54F, 40, 29, 80, 22},
	{0xBD, 0x694, 40, 31, 80, 22},
	{0xBD, 0x69A, 39, 30, 80, 22},
	{0xD5, 0x694, 40, 37, 80, 23},
	{0xD6, 0x694, 40, 37, 80, 23},
	{0xD7, 0x694, 40, 37, 80, 23},
	{0xD8, 0x694, 40, 37, 80, 23},
	{0xE2, 0x694, 40, 37, 80, 23},
	{0xE6, 0x694, 40, 32, 80, 22},
	{0xE7, 0x694, 40, 32, 80, 22},
	{0xF3, 0x694, 40, 32, 80, 22},
	{0xF4, 0x694, 40, 32, 80, 22},
	{0xF5, 0x694, 40, 37, 80, 23},
	{0xFF, 0x694, 40, 37, 80, 23},
	{0x100, 0x694, 40, 37, 80, 23},
	{0x101, 0x694, 40, 37, 80, 23},
	{0x102, 0x50C, 40, 29, 80, 22},
	{0x102, 0x54E, 39, 30, 80, 22},
	{0x102, 0x693, 39, 30, 80, 22},
	{0x102, 0x694, 40, 31, 80, 22},
	{0x102, 0x696, 39, 30, 80, 22},
	{0x102, 0x69A, 39, 30, 80, 22},
	{0x102, 0x6A0, 41, 30, 81, 22},
	{0x103, 0x694, 40, 37, 80, 23},
	{0x103, 0x69F, 40, -20, 80, 22},
	{0x103, 0x6EF, 40, -20, 80, 22},
	{0x103, 0x6F0, 40, -20, 80, 22},
	{0x103, 0x6F1, 40, -20, 80, 22},
	{0x103, 0x6F2, 40, -20, 80, 22},
	{0x103, 0x6F3, 40, -20, 80, 22},
	{0x103, 0x6F4, 40, -20, 80, 22},
	{0x103, 0x6F6, 40, -20, 80, 22},
	{0x105, 0x694, 40, 31, 80, 22},
	{0x108, 0x694, 40, 37, 80, 23},
	{0x108, 0x78F, 41, 30, 80, 22},
	{0x108, 0x790, 41, 30, 80, 22},
	{0x108, 0x791, 41, 30, 80, 22},
	{0x108, 0x792, 41, 31, 80, 22},
	{0x108, 0x793, 41, 31, 80, 22},
	{0x108, 0x794, 41, 31, 80, 22},
	{0x108, 0x795, 41, 31, 80, 22},
	{0x108, 0x796, 41, 32, 80, 22},
	{0x108, 0x797, 41, 32, 80, 22},
	{0x108, 0x798, 41, 32, 80, 22},
	{0x109, 0x694, 40, 32, 80, 22},
	{0x10C, 0x694, 40, 37, 80, 23},
	{0x10E, 0x694, 40, 32, 80, 22},
	{0x10E, 0x79F, 41, 30, 80, 22},
	{0x10F, 0x694, 40, 32, 80, 22},
	{0x112, 0x694, 40, 32, 80, 22},
	{0x113, 0x53F, 40, 30, 79, 22},
	{0x113, 0x768, 41, 30, 80, 22},
	{0x114, 0x694, 40, 32, 80, 22},
	{0x116, 0x694, 40, 32, 80, 22},
	{0x117, 0x694, 40, 32, 80, 22},
	{0x11C, 0x694, 40, 32, 80, 22},
	{0x11D, 0x694, 40, 32, 80, 22},
	{0x125, 0x694, 40, 32, 80, 22},
	{0x129, 0x694, 40, 37, 80, 23},
	{0x2B4, 0x694, 40, 37, 80, 23},
	{0x2B5, 0x694, 40, 37, 80, 23},
	{0x2BC, 0x694, 40, 32, 80, 22},
	{0xBBA, 0x694, 40, 37, 80, 23},
	{0xBBB, 0x694, 40, 37, 80, 23},
	{0xBC6, 0x694, 40, 31, 80, 22},
	{0xBC7, 0x694, 40, 37, 80, 23},
};
Nudge const NudgesIn800[] = {
	{0xE6, 0x694, 40, 32, 80, 22},
	{0xE7, 0x694, 40, 32, 80, 22},
	{0xF3, 0x694, 40, 32, 80, 22},
	{0xF4, 0x694, 40, 32, 80, 22},
	{0x109, 0x694, 40, 32, 80, 22},
	{0x10E, 0x694, 40, 32, 80, 22},
	{0x10F, 0x694, 40, 32, 80, 22},
	{0x112, 0x694, 40, 32, 80, 22},
	{0x114, 0x694, 40, 32, 80, 22},
	{0x116, 0x694, 40, 32, 80, 22},
	{0x117, 0x694, 40, 32, 80, 22},
	{0x11C, 0x694, 40, 32, 80, 22},
	{0x11D, 0x694, 40, 32, 80, 22},
	{0x125, 0x694, 40, 32, 80, 22},
	{0x2BC, 0x694, 40, 32, 80, 22},
};
Nudge const NudgesOut640[] = {
	{0x103, 0x694, 40, 37, 80, 23},
};

template<int N>
void CheckNudges(char const * what, int dialog, int control, Nudge const (&expected)[N])
{
	W17s::Reset();
	if (dialog != 0) {
		W17s::Enter(0).DialogID = dialog;
	}
	W17s::Windows[0].Rect = W17s::Box(100, 50, 800, 600);
	W17s::Windows[1].Parent = W17s::Handle(0);
	W17s::Windows[1].Rect = W17s::Box(140, 80, 80, 22);
	W17s::Windows[1].ID = control;
	OwnerDraw::NudgeControl(W17s::Handle(1));
	Nudge const * found = nullptr;
	for (Nudge const & entry : expected) {
		if (entry.DialogID == dialog && entry.ControlID == control) {
			found = &entry;
		}
	}
	bool ok;
	if (found != nullptr) {
		ok = W17s::Moves.size() == 1
			&& SameMove(W17s::Moves[0], W17s::Handle(1), found->X, found->Y, found->Width, found->Height);
	} else {
		ok = W17s::Moves.empty();
	}
	if (!ok) {
		std::printf("FAIL nudge %s: dialog 0x%X control 0x%X\n", what, dialog, control);
		++failures;
	}
}

void TestNudge()
{
	int const savedWidth = Drawing::RenderWidth;
	Drawing::RenderWidth = 800;
	InGame() = false;
	for (int dialog : W17s::GridIDs) {
		for (int control : W17s::GridIDs) {
			CheckNudges("out of game, 800", dialog, control, NudgesOut800);
		}
	}
	InGame() = true;
	for (int dialog : W17s::GridIDs) {
		CheckNudges("in game, 800", dialog, 0x694, NudgesIn800);
	}
	Drawing::RenderWidth = 640;
	for (int control : W17s::GridIDs) {
		Nudge const none[1] = {{-1, -1, 0, 0, 0, 0}};
		CheckNudges("in game, 640", 0x103, control, none);
	}
	InGame() = false;
	for (int control : W17s::GridIDs) {
		CheckNudges("out of game, 640", 0x103, control, NudgesOut640);
	}
	Drawing::RenderWidth = savedWidth;
}

// ---- IsListedDialogID2: the 18 dialogs of the grid it answers true for.

void TestListed2()
{
	int const listed[] = {0xC2, 0xC9, 0xE6, 0xE7, 0xF3, 0xF4, 0x109, 0x10E, 0x10F, 0x112, 0x113, 0x114, 0x116, 0x117, 0x11C, 0x11D, 0x125, 0x2BC};
	for (int dialog : W17s::GridIDs) {
		bool expected = false;
		for (int id : listed) {
			expected = expected || id == dialog;
		}
		if (OwnerDraw::IsListedDialogID2(dialog) != expected) {
			std::printf("FAIL listed 2: 0x%X\n", dialog);
			++failures;
		}
	}
}

// ---- UpdateControlPositionProc: a parent (window 0, at (100, 50), 800
// by 600, its client area 794 by 575) with one control (window 1 at (140,
// 80), 80 by 22): which piece places it, then the nudge; the layout size
// 1024 by 768. The moves (at most two) and the invalidations.

struct ProcCase
{
	int Positioned;
	int DialogID;
	int ControlID;
	int Style;
	int ControlType;
	int Extra;
	int InGame;
	int RenderWidth;
	int MoveCount;
	Offset Moves[2];
	int Invalidated;
};

ProcCase const ProcCases[] = {
	{0, 0x94, 0x6EA, 0xB, 0x0, 0x0, 0, 800, 0, {{0, 0, 0, 0}, {0, 0, 0, 0}}, 0},
	{1, 0x94, 0x6EA, 0x0, -1, 0x0, 0, 800, 1, {{141, 58, 348, 136}, {0, 0, 0, 0}}, 1},
	{1, 0x94, 0x6EA, 0x0, -1, 0x0, 1, 800, 1, {{141, 58, 348, 136}, {0, 0, 0, 0}}, 1},
	{1, 0x94, 0x6EA, 0x0, -1, 0x0, 0, 640, 1, {{40, 30, 80, 22}, {0, 0, 0, 0}}, 0},
	{1, 0x94, 0x694, 0xB, 0x0, 0x0, 0, 800, 2, {{644, -25, 147, 37}, {40, 37, 80, 23}}, 0},
	{1, 0x94, 0x694, 0xB, 0x0, 0x0, 1, 800, 1, {{653, 244, 143, 36}, {0, 0, 0, 0}}, 0},
	{1, 0x94, 0x694, 0xB, 0xB, 0x20, 0, 800, 2, {{688, -54, 80, 22}, {40, 37, 80, 23}}, 0},
	{1, 0x94, 0x694, 0x0, 0x0, 0x0, 0, 800, 2, {{676, -54, 80, 22}, {40, 37, 80, 23}}, 0},
	{1, 0x94, 0x694, 0xB, 0x0, 0x0, 0, 640, 2, {{644, -25, 147, 37}, {40, 37, 80, 23}}, 0},
	{1, 0x94, 0x686, 0xB, 0x0, 0x0, 0, 800, 1, {{644, 405, 147, 37}, {0, 0, 0, 0}}, 0},
	{1, 0x94, 0x686, 0xB, 0x0, 0x0, 1, 800, 1, {{653, 700, 143, 36}, {0, 0, 0, 0}}, 0},
	{1, 0x94, 0x686, 0xB, -1, 0x0, 0, 800, 1, {{670, 442, 80, 22}, {0, 0, 0, 0}}, 0},
	{1, 0x94, 0x686, 0x2, 0x0, 0x10, 1, 800, 1, {{698, 778, 80, 22}, {0, 0, 0, 0}}, 0},
	{1, 0x10C, 0x695, 0x0, -1, 0x0, 0, 800, 1, {{10, 552, 80, 22}, {0, 0, 0, 0}}, 0},
	{1, 0x10C, 0x695, 0x0, -1, 0x0, 1, 800, 1, {{10, 552, 80, 22}, {0, 0, 0, 0}}, 0},
	{1, 0xE2, 0x71D, 0x0, -1, 0x0, 0, 800, 1, {{670, 578, 80, 22}, {0, 0, 0, 0}}, 0},
	{1, 0xE2, 0x71D, 0x0, 0x0, 0x18, 1, 800, 1, {{690, 810, 80, 22}, {0, 0, 0, 0}}, 0},
	{1, 0xB7, 0x123, 0x0, -1, 0x0, 0, 800, 0, {{0, 0, 0, 0}, {0, 0, 0, 0}}, 0},
	{1, 0xB7, 0x123, 0x0, -1, 0x0, 1, 800, 1, {{140, 80, 80, 22}, {0, 0, 0, 0}}, 0},
	{1, 0xEA, 0x50C, 0x0, -1, 0x0, 1, 800, 1, {{140, 80, 80, 22}, {0, 0, 0, 0}}, 0},
	{1, 0x102, 0x50C, 0x0, -1, 0x0, 0, 800, 2, {{40, 30, 80, 22}, {40, 29, 80, 22}}, 0},
	{1, 0x102, 0x6A0, 0x0, -1, 0x0, 1, 800, 2, {{40, 30, 80, 22}, {41, 30, 81, 22}}, 0},
	{1, 0x55, 0x123, 0x0, -1, 0x0, 0, 800, 1, {{40, 30, 80, 22}, {0, 0, 0, 0}}, 0},
	{1, -1, 0x694, 0xB, 0x0, 0x0, 0, 800, 1, {{40, 30, 80, 22}, {0, 0, 0, 0}}, 0},
};

void TestProc()
{
	SetFrame();
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	int const savedWidth = Drawing::RenderWidth;
	char other = 0;
	int index = 0;
	for (ProcCase const & entry : ProcCases) {
		W17s::Reset();
		W17s::Windows[0].Rect = W17s::Box(100, 50, 800, 600);
		W17s::Windows[0].Client = LTRBStruct{0, 0, 794, 575};
		W17s::Windows[1].Parent = W17s::Handle(0);
		W17s::Windows[1].Rect = W17s::Box(140, 80, 80, 22);
		W17s::Windows[1].ID = entry.ControlID;
		W17s::Windows[1].Style = entry.Style;
		if (entry.DialogID >= 0) {
			OwnerDrawDialogElement & dialog = W17s::Enter(0);
			dialog.DialogID = entry.DialogID;
			dialog.ControlType = 0xB;
		}
		if (entry.ControlType >= 0) {
			OwnerDrawDialogElement & control = W17s::Enter(1);
			control.DialogID = 0;
			control.ControlType = entry.ControlType;
			control.SetExtraWidth(entry.Extra);
		}
		OwnerDraw::PositionedDialog = entry.Positioned != 0 ? W17s::Handle(0) : &other;
		InGame() = entry.InGame != 0;
		Drawing::RenderWidth = entry.RenderWidth;
		OwnerDrawLayoutSize base{1024, 768};
		int const answer = OwnerDraw::UpdateControlPositionProc(W17s::Handle(1), reinterpret_cast<std::intptr_t>(&base));
		bool ok = answer == 1 && static_cast<int>(W17s::Moves.size()) == entry.MoveCount
			&& static_cast<int>(W17s::Invalidated.size()) == entry.Invalidated;
		for (int i = 0; ok && i < entry.MoveCount; ++i) {
			Offset const & move = entry.Moves[i];
			ok = SameMove(W17s::Moves[i], W17s::Handle(1), move.X, move.Y, move.Width, move.Height);
		}
		CheckCase("update control position", index, ok);
		++index;
	}
	// A control of another window: its parent asked, nothing else.
	W17s::Reset();
	W17s::Windows[1].Parent = &other;
	OwnerDraw::PositionedDialog = W17s::Handle(0);
	Check("update control position: another parent", OwnerDraw::UpdateControlPositionProc(W17s::Handle(1), 0) == 1
		&& W17s::ParentAsked.size() == 1 && W17s::Moves.empty());
	OwnerDraw::PositionedDialog = nullptr;
	InGame() = false;
	Drawing::RenderWidth = savedWidth;
	ScenarioClass::Instance = nullptr;
}

} // namespace

int main()
{
	TestFixedControlRect();
	TestPieces();
	TestNudge();
	TestListed2();
	TestProc();
	W17s::Uninstall();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
