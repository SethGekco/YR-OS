// Stand-ins the game always has and the executable reaches unchecked
// (wave 24m, group G1). Included by a test, this lends them before main
// runs, in both builds, so that both take the same paths:
// - a mouse (WWMouseClass::Instance; see FIX MessageBoxMouseNull): a bare
//   one, its cursor count 0 and not captured, so a message box neither
//   shows nor hides the cursor; left alone when one is already set;
// - a game font (BitFont::Instance; see FIX ChatTextFontNull): a bare one
//   without glyphs, which measures every text 0 by 0, so every chat line
//   fits as under the fix; left alone when one is already set.
// A chat stand-in that answers LB_GETITEMHEIGHT (0x1A1) with 0 divides by
// zero in the default build (FIX ChatLineHeightZero); the tests answer an
// item taller than the box (no whole row, as the fix's 0).
#pragma once

#include "bitfont/bitfont.h"
#include "ui/wwmouseclass.h"

namespace W24mG1 {

inline WWMouseClass & Lent_Mouse()
{
	static WWMouseClass mouse;
	return mouse;
}

inline BitFont & Lent_Font()
{
	static BitFont font;
	return font;
}

inline bool Lend_Stand_Ins()
{
	if (WWMouseClass::Instance == nullptr) {
		WWMouseClass::Instance = &Lent_Mouse();
	}
	if (BitFont::Instance == nullptr) {
		BitFont::Instance = &Lent_Font();
	}
	return true;
}

} // namespace W24mG1

namespace {

// Internal linkage, so each including test runs it (an unused inline
// variable's initializer is not emitted).
[[maybe_unused]] bool const W24mG1StandInsLent = W24mG1::Lend_Stand_Ins();

} // namespace
