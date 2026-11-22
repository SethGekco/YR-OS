#include "color/hsvequal.h"

// gamemd 0x5175D0 HSVClass::operator==(HSVClass const &) const (?)
bool HSV_Is_Equal(HSVColor const & left, HSVColor const & right)
{
	// The executable loops here forever (see the declaration).
	return left.Hue == right.Hue && left.Saturation == right.Saturation && left.Value == right.Value;
}
