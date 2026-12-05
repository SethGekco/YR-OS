#include "color/hsvequal.h"

#include "runtime/fixes.h"

// gamemd 0x5175D0 HSVClass::operator==(HSVClass const &) const (?)
bool HSV_Is_Equal(HSVColor const & left, HSVColor const & right)
{
	if constexpr (Fixes::Enabled) {
		// FIX HSVEqualHang: the executable's whole body is `jmp $` (EB FE)
		// and never returns, so a colour search over a non-empty vector
		// hangs the game; this compares the three bytes, the answer the
		// searches expect.
		return left.Hue == right.Hue && left.Saturation == right.Saturation && left.Value == right.Value;
	} else {
		// `jmp $`: the game hangs here. A volatile read each round keeps
		// the loop a loop.
		static int volatile spin = 0;
		for (;;) {
			(void)spin;
		}
	}
}

// gamemd 0x5175E0 HSVClass::operator!=(HSVClass const &) const (?)
bool HSV_Is_Different(HSVColor const & left, HSVColor const & right)
{
	return !HSV_Is_Equal(left, right); // 0x5175D0
}
