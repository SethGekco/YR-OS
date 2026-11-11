// VERIFIES 0x626020 (BytePalette::BytePalette(ColorStruct const &))
// VERIFIES 0x6260D0 (BytePalette::operator=)
// VERIFIES 0x626120 (BytePalette::Adjust)
//
// The palette's own members (convert/bytepalette.h). Expected values by
// hand: Adjust moves each component ratio/256 of the way toward the other
// palette's (AdjustColor, 0x6612C0, pinned on its own elsewhere), truncating
// toward zero: from 200 toward 100 by 64/256 is 200 - 25 = 175, from 10
// toward 250 by 128/256 is 10 + 120 = 130, and a ratio of 0 leaves the
// component.
#include "convert/bytepalette.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Same(ColorStruct const & color, int r, int g, int b)
{
	return color.R == r && color.G == g && color.B == b;
}

} // namespace

int main()
{
	// The default palette is black.
	BytePalette black;
	bool allBlack = true;
	for (ColorStruct const & entry : black.Entries) {
		allBlack = allBlack && Same(entry, 0, 0, 0);
	}
	Check("default: black", allBlack);

	// 0x626020: every entry is the one colour.
	ColorStruct const color{12, 200, 99};
	BytePalette filled(color);
	bool allColor = true;
	for (ColorStruct const & entry : filled.Entries) {
		allColor = allColor && Same(entry, 12, 200, 99);
	}
	Check("fill: every entry", allColor);

	// 0x6260D0: the 0x300 bytes; the answer is the palette assigned to.
	BytePalette source;
	for (int i = 0; i < 256; ++i) {
		source.Entries[i] = ColorStruct{static_cast<unsigned char>(i), static_cast<unsigned char>(255 - i),
			static_cast<unsigned char>(i * 3)};
	}
	BytePalette target(color);
	BytePalette & answer = (target = source);
	Check("assign: answers itself", &answer == &target);
	Check("assign: the bytes", std::memcmp(&target, &source, 0x300) == 0);
	// Onto itself: nothing changes.
	BytePalette & self = target;
	target = self;
	Check("assign: to itself", std::memcmp(&target, &source, 0x300) == 0);
	Check("assign: source untouched", Same(source.Entries[7], 7, 248, 21));

	// 0x626120: entry by entry toward the entry of the same number.
	BytePalette from;
	BytePalette toward;
	from.Entries[0] = ColorStruct{200, 10, 50};
	toward.Entries[0] = ColorStruct{100, 250, 50};
	from.Entries[1] = ColorStruct{200, 200, 200};
	toward.Entries[1] = ColorStruct{0, 0, 0};
	from.Entries[255] = ColorStruct{10, 10, 10};
	toward.Entries[255] = ColorStruct{250, 250, 250};
	BytePalette quarter(from);
	quarter.Adjust(64, toward);
	// 200 -> 100: 200 - 100 * 64 / 256 = 175; 10 -> 250: 10 + 240 * 64 /
	// 256 = 70; 200 -> 0: 200 - 50 = 150; 10 -> 250: 70.
	Check("adjust 64: entry 0", Same(quarter.Entries[0], 175, 70, 50));
	Check("adjust 64: entry 1", Same(quarter.Entries[1], 150, 150, 150));
	Check("adjust 64: entry 255", Same(quarter.Entries[255], 70, 70, 70));
	Check("adjust 64: the other palette untouched", Same(toward.Entries[0], 100, 250, 50));
	BytePalette half(from);
	half.Adjust(128, toward);
	// 200 -> 100: 150; 10 -> 250: 10 + 120 = 130.
	Check("adjust 128: entry 0", Same(half.Entries[0], 150, 130, 50));
	BytePalette none(from);
	none.Adjust(0, toward);
	Check("adjust 0: nothing", std::memcmp(&none, &from, 0x300) == 0);
	// Only the low byte of the ratio counts: 256 is 0.
	BytePalette wrapped(from);
	wrapped.Adjust(256, toward);
	Check("adjust 256: the low byte", std::memcmp(&wrapped, &from, 0x300) == 0);

	if (failures == 0) {
		std::printf("w10x_bytepalette_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
