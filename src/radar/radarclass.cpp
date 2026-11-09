#include "radar/radarclass.h"

#include "graphics/surface.h"

RadarClass RadarClass::Instance;

// gamemd 0x6562D0 RadarClass::RefreshCrd(Point2D*)
void RadarClass::RefreshCrd(Point2D const * point)
{
	// The executable reads through the surface and the bit array without a
	// check (a fault before the radar is set up); nothing is refreshed
	// here then.
	if (unknown_121C == nullptr || unknown_1274 == nullptr) {
		return;
	}
	if (point->X < 0 || unknown_121C->GetWidth() <= point->X) {
		return;
	}
	if (point->Y < 0 || point->Y >= unknown_121C->GetHeight()) {
		return;
	}
	// The width is asked a second time for the pixel's index.
	int const index = unknown_121C->GetWidth() * point->Y + point->X;
	unsigned char & bits = unknown_1274[index >> 3];
	unsigned char const mask = static_cast<unsigned char>(1 << (index & 7));
	if ((bits & mask) != 0) {
		return;
	}
	bits |= mask;
	// DynamicVectorClass<Point2D>::AddItem, inlined in the executable. A
	// point the full vector cannot take is dropped, its bit stays set.
	unknown_points_125C.AddItem(*point);
	unknown_bool_14D9 = true;
}
