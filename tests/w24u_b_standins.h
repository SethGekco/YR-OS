// Stand-ins the game always has and the executable reaches unchecked
// (wave 24u, fork B). Included by a test, this lends them before main
// runs, in both builds, so that both take the same paths:
// - an input manager (InputManagerClass::Instance; see FIX
//   UIFocusNoInputManager, NetQueueNoInputManager and
//   ExitWaitNoInputManager), left alone when one is already set;
// - the dialog scale's measure (the client size of the game's dialog 0xC6;
//   see FIX ScaleControlZeroBase), here the target size, so that a control
//   keeps its place and grows by one pixel each way. A test without a
//   Move_Window handler does not see the moves.
#pragma once

#include "ui/inputmanagerclass.h"
#include "ui/ownerdraw.h"

namespace W24uB {

inline InputManagerClass & Lent_Input()
{
	static InputManagerClass input;
	return input;
}

inline bool Lend_Stand_Ins()
{
	if (InputManagerClass::Instance == nullptr) {
		InputManagerClass::Instance = &Lent_Input();
	}
	if (OwnerDraw::ScaleBaseWidth == 0) {
		OwnerDraw::ScaleBaseWidth = OwnerDraw::ScaleTargetWidth;
		OwnerDraw::ScaleBaseHeight = OwnerDraw::ScaleTargetHeight;
	}
	return true;
}

} // namespace W24uB

// Internal linkage, so each test that includes this runs it before main (an
// inline variable nothing reads need not be initialized at all).
namespace {
[[maybe_unused]] bool const W24uBStandInsLent = W24uB::Lend_Stand_Ins();
} // namespace
