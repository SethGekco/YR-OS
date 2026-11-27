// Wave 23b (middle range): SpotlightClass::Build_Cache (spotlight/
// spotlightclass.cpp), the spotlights' circle pictures and the blitters'
// table. The processor is a stand-in (CPUID leaf 1 with or without MMX,
// family 6); the rules' SpotlightRadius is 10. Expected values by hand from
// the disassembly: the circles' centre row (row 128 of the 256 x 256
// surface, row 64 of a picture) spans the radius exactly (the midpoint
// circle's first line), each later circle is smaller and paints over, and
// the row copies are 255 wide, so column 255 stays 0; the second group's
// radius is the index less _ftol(600 x -5/1792) = index + 1 (a small
// Python model: int(600 * -0.0027901785714285715) == -1); the table's
// channels by the 565 shifts.
// VERIFIES 0x5FF420
#include "spotlight/spotlightclass.h"

#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "platform/cpu.h"
#include "rules/rulesclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

bool WithMMX = true;

unsigned Flags(unsigned mask)
{
	return mask;
}

void Cpuid(unsigned leaf, Platform::CpuidRegisters * out)
{
	*out = Platform::CpuidRegisters{};
	if (leaf == 0) {
		out->eax = 1;
	} else {
		out->eax = 0x600; // family 6
		out->edx = WithMMX ? 0x800000 : 0;
	}
}

unsigned long long Stamp()
{
	return 0;
}

unsigned Pixel(int picture, int x, int y)
{
	Point2D const point{x, y};
	return SpotlightClass::SurfaceCache[picture]->GetPixel(&point);
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	RulesClass::Instance->SpotlightRadius = 10;
	Platform::Processor = Platform::ProcessorShim{&Flags, &Cpuid, &Stamp};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	SpotlightClass::CacheBuilt = false;
	SpotlightClass::DrawBuffer = nullptr;

	SpotlightClass::Build_Cache();

	bool made = SpotlightClass::CacheBuilt;
	for (Surface * picture : SpotlightClass::SurfaceCache) {
		made = made && picture != nullptr && picture->GetWidth() == 0x100 && picture->GetHeight() == 0x80;
	}
	Check("74 pictures of 256 x 128", made);

	// The first one: a circle of radius 1 in colour 12.
	Check("size 1", Pixel(0, 128, 64) == 12 && Pixel(0, 127, 64) == 12 && Pixel(0, 129, 64) == 12
		&& Pixel(0, 126, 64) == 0 && Pixel(0, 130, 64) == 0 && Pixel(0, 128, 0) == 0);
	// The last of them, size 127: 64 circles, the centre the last colour
	// (12 + 4 x 63, held to 255); at distance d the smallest radius not
	// below it: 119 for 118 (the fifth, 28), 121 for 120 (24), 127 for 127
	// (12), nothing past it, and column 255 never copied.
	Check("size 127: the centre held to 255", Pixel(63, 128, 64) == 0xFF);
	Check("size 127: the rings", Pixel(63, 128 + 118, 64) == 28 && Pixel(63, 128 - 118, 64) == 28
		&& Pixel(63, 128 + 120, 64) == 24 && Pixel(63, 128 - 127, 64) == 12 && Pixel(63, 0, 64) == 0);
	Check("size 127: column 255 left out", Pixel(63, 255, 64) == 0);
	// Rows: picture row 1 is circle row 2 (distance 126 up: inside 127).
	Check("size 127: even rows", Pixel(63, 128, 1) == 12 && Pixel(63, 128, 0) == 0);
	// The second group: radius index + 1, colours 0x80 down by 6.
	Check("group 2: the first, radius 1 in 0x80", Pixel(64, 129, 64) == 0x80 && Pixel(64, 130, 64) == 0);
	Check("group 2: the last, radius 10 in 74", Pixel(73, 138, 64) == 74 && Pixel(73, 139, 64) == 0);

	// The table: with MMX made once, 0x00RRGGBB from the 565 shifts.
	auto const * const table = static_cast<unsigned const *>(SpotlightClass::DrawBuffer);
	Check("table: made", table != nullptr);
	if (table != nullptr) {
		Check("table: white", table[0xFFFF] == 0x00F8FCF8);
		Check("table: red", table[0xF800] == 0x00F80000);
		Check("table: green", table[0x07E0] == 0x0000FC00);
		Check("table: blue", table[0x001F] == 0x000000F8);
		Check("table: black", table[0] == 0);
	}
	Check("layout: the color mode", SpotlightClass::PixelLayout == Drawing::GetColorMode());

	// Again: the pictures kept, the table kept.
	Surface * const first = SpotlightClass::SurfaceCache[0];
	SpotlightClass::Build_Cache();
	Check("again: nothing made anew", SpotlightClass::SurfaceCache[0] == first
		&& SpotlightClass::DrawBuffer == table);

	// Without MMX no table.
	::operator delete(SpotlightClass::DrawBuffer);
	SpotlightClass::DrawBuffer = nullptr;
	WithMMX = false;
	SpotlightClass::Build_Cache();
	Check("no MMX: no table", SpotlightClass::DrawBuffer == nullptr);

	for (Surface *& picture : SpotlightClass::SurfaceCache) {
		delete picture;
		picture = nullptr;
	}
	SpotlightClass::CacheBuilt = false;
	Platform::Processor = Platform::HostProcessor();
	delete RulesClass::Instance;
	RulesClass::Instance = nullptr;
	if (failures == 0) {
		std::printf("w23m_spotcache: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
