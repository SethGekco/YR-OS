#pragma once

// HSVClass's equality as the executable compiled it (0x5175D0), apart from
// the inline comparison of color/colorstruct.h. Wave 22b, middle range.
#include "color/colorstruct.h"

// (?) Whether two HSV colours are the same: a __thiscall member of
// HSVClass in the executable (`left` in ECX, `right` in EDX), called by
// VectorClass<HSVClass>::ID (0x628410) and DynamicVectorClass<HSVClass>::ID
// (0x6285A0) on each element. Its whole body is `jmp $` (EB FE): it never
// returns (the source compared a colour with itself through the same
// operator, a tail call the compiler turned into a jump to itself).
// Kept: it hangs (FIX HSVEqualHang: the three bytes are compared, the
// answer the vector searches expect, as for PassengersClass::IndexOf).
// Named by behavior.
bool HSV_Is_Equal(HSVColor const & left, HSVColor const & right);

// (?) Whether two HSV colours differ: HSV_Is_Equal's answer negated (a
// __thiscall member of HSVClass, ECX and EDX passed on). Kept: it hangs
// as HSV_Is_Equal does (FIX HSVEqualHang there). Named by behavior;
// nothing in the executable calls it.
bool HSV_Is_Different(HSVColor const & left, HSVColor const & right);
