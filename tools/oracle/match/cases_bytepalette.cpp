// BytePalette (src/convert/bytepalette.cpp) against the executable: its
// static initializers (the palettes as both start-ups left them), the two
// constructors, operator== and operator=, and the four Adjust forms (each
// entry through AdjustColor, 0x6612C0). All are __thiscall; the palette is
// 0x300 bytes of colours, three bytes each.
#include "match.h"

#include <new>

#include "color/colorstruct.h"
#include "convert/bytepalette.h"

using Match::Global;
using Match::Thiscall;

namespace {

// A palette of random bytes, or of a few colours repeated (closer to what
// the game holds, and where Adjust's rounding is easiest to see).
void Any_Palette(Match::Context & c, BytePalette & palette)
{
	c.Random.Fill(&palette, sizeof palette);
	if (c.Random.Chance(30)) {
		unsigned char const value = static_cast<unsigned char>(c.Random.Chance(50) ? 0x00 : 0xFF);
		std::memset(&palette, value, sizeof palette);
	}
}

// Which entries the masked Adjust forms touch: random bytes, every entry,
// no entry, or a sparse set.
void Any_Which(Match::Context & c, unsigned char (&which)[256])
{
	switch (c.Random.Range(0, 3)) {
	case 0:
		c.Random.Fill(which, sizeof which);
		break;
	case 1:
		std::memset(which, c.Random.Range(1, 255), sizeof which);
		break;
	case 2:
		std::memset(which, 0, sizeof which);
		break;
	default:
		for (unsigned char & byte : which) {
			byte = c.Random.Chance(10) ? static_cast<unsigned char>(c.Random.Range(1, 255)) : 0;
		}
		break;
	}
}

// The ratio: any int (only its low byte counts), or the ends of a byte.
int Any_Ratio(Match::Context & c)
{
	switch (c.Random.Range(0, 3)) {
	case 0:
		return c.Random.Range(0, 256);
	case 1:
		return c.Random.Chance(50) ? 0 : 255;
	default:
		return c.Random.AnyInt();
	}
}

void Same_Start(Match::Context & c, BytePalette & theirs, BytePalette & ours)
{
	Any_Palette(c, theirs);
	std::memcpy(static_cast<void *>(&ours), &theirs, sizeof ours);
}

void Compare_Global(Match::Context & c, unsigned address, BytePalette const & ours)
{
	c.Expect_Bytes("palette", &Global<unsigned char>(address), &ours, sizeof ours);
}

} // namespace

// The palettes as the start-ups left them.
MATCH(0x40D8C0, "FileSystem::TEMPERAT_PAL initializer", 1) { Compare_Global(c, 0x885780, FileSystem::TEMPERAT_PAL); }
MATCH(0x543E50, "FileSystem::ISOx_PAL initializer", 1) { Compare_Global(c, 0xABBED0, FileSystem::ISOx_PAL); }
MATCH(0x40D9A0, "FileSystem::WAYPOINT_PAL initializer", 1) { Compare_Global(c, 0x885180, FileSystem::WAYPOINT_PAL); }
MATCH(0x40D940, "FileSystem::TEMPERAT_PAL_Copy initializer", 1) { Compare_Global(c, 0x885A80, FileSystem::TEMPERAT_PAL_Copy); }
MATCH(0x40D900, "FileSystem::BlackPalette initializer", 1) { Compare_Global(c, 0x884E80, FileSystem::BlackPalette); }
MATCH(0x40D920, "FileSystem::WhitePalette initializer", 1) { Compare_Global(c, 0x885D80, FileSystem::WhitePalette); }
MATCH(0x40D960, "FileSystem::Palette_885480 initializer", 1) { Compare_Global(c, 0x885480, FileSystem::Palette_885480); }
MATCH(0x40D980, "FileSystem::VOXELS_PAL initializer", 1) { Compare_Global(c, 0x886680, FileSystem::VOXELS_PAL); }

// Built over garbage: every entry the colour; answers the palette.
MATCH(0x626020, "BytePalette::BytePalette(ColorStruct const &)", 2000)
{
	BytePalette theirs, ours;
	Same_Start(c, theirs, ours);
	ColorStruct color;
	c.Random.Fill(&color, sizeof color);
	c.Note("colour %02x %02x %02x", color.R, color.G, color.B);
	BytePalette * theirReturn = nullptr;
	if (!c.Theirs([&] { theirReturn = Thiscall<BytePalette *>(0x626020, &theirs, &color); })
		|| !c.Ours([&] { new (&ours) BytePalette(color); }))
		return;
	c.Expect_Bytes("palette", &theirs, &ours, sizeof ours);
	c.Expect("answers the palette", theirReturn == &theirs, true);
}

MATCH(0x626070, "BytePalette::BytePalette(BytePalette const &)", 2000)
{
	BytePalette theirs, ours, source;
	Same_Start(c, theirs, ours);
	Any_Palette(c, source);
	BytePalette * theirReturn = nullptr;
	if (!c.Theirs([&] { theirReturn = Thiscall<BytePalette *>(0x626070, &theirs, &source); })
		|| !c.Ours([&] { new (&ours) BytePalette(source); }))
		return;
	c.Expect_Bytes("palette", &theirs, &ours, sizeof ours);
	c.Expect("answers the palette", theirReturn == &theirs, true);
}

// Equal, one byte apart (anywhere, the last word's padding-free tail
// included), or the palette itself.
MATCH(0x6260A0, "BytePalette::operator==", 3000)
{
	BytePalette a, b;
	Any_Palette(c, a);
	std::memcpy(static_cast<void *>(&b), &a, sizeof b);
	int const kind = c.Random.Range(0, 3);
	if (kind == 1) {
		int const at = c.Random.Chance(20) ? 0x2FF : c.Random.Range(0, 0x2FF);
		reinterpret_cast<unsigned char *>(&b)[at] ^= static_cast<unsigned char>(c.Random.Range(1, 255));
		c.Note("byte 0x%x differs", at);
	} else if (kind == 2) {
		Any_Palette(c, b);
	}
	bool const self = kind == 3;
	c.Note("kind %d", kind);
	BytePalette const * right = self ? &a : &b;
	bool theirs = false, ours = false;
	if (!c.Theirs([&] { theirs = Thiscall<bool>(0x6260A0, &a, right); }) || !c.Ours([&] { ours = (a == *right); }))
		return;
	c.Expect("equal", theirs, ours);
}

MATCH(0x6260D0, "BytePalette::operator=", 2000)
{
	BytePalette theirs, ours, source;
	Same_Start(c, theirs, ours);
	Any_Palette(c, source);
	bool const self = c.Random.Chance(20);
	c.Note("self %d", self);
	BytePalette * theirReturn = nullptr;
	BytePalette * ourReturn = nullptr;
	if (!c.Theirs([&] { theirReturn = Thiscall<BytePalette *>(0x6260D0, &theirs, self ? &theirs : &source); })
		|| !c.Ours([&] { ourReturn = &(ours = self ? ours : source); }))
		return;
	c.Expect_Bytes("palette", &theirs, &ours, sizeof ours);
	c.Expect("answers the palette", theirReturn == &theirs, ourReturn == &ours);
}

MATCH(0x6260F0, "BytePalette::Adjust(int)", 2000)
{
	BytePalette theirs, ours;
	Same_Start(c, theirs, ours);
	int const ratio = Any_Ratio(c);
	c.Note("ratio %d", ratio);
	if (!c.Theirs([&] { Thiscall<void>(0x6260F0, &theirs, ratio); }) || !c.Ours([&] { ours.Adjust(ratio); }))
		return;
	c.Expect_Bytes("palette", &theirs, &ours, sizeof ours);
}

// Toward another palette, or toward itself.
MATCH(0x626120, "BytePalette::Adjust(int, BytePalette const &)", 2000)
{
	BytePalette theirs, ours, toward;
	Same_Start(c, theirs, ours);
	Any_Palette(c, toward);
	int const ratio = Any_Ratio(c);
	bool const self = c.Random.Chance(15);
	c.Note("ratio %d, self %d", ratio, self);
	if (!c.Theirs([&] { Thiscall<void>(0x626120, &theirs, ratio, self ? &theirs : &toward); })
		|| !c.Ours([&] { ours.Adjust(ratio, self ? ours : toward); }))
		return;
	c.Expect_Bytes("palette", &theirs, &ours, sizeof ours);
}

MATCH(0x626170, "BytePalette::Adjust(int, unsigned char const *)", 2000)
{
	BytePalette theirs, ours;
	Same_Start(c, theirs, ours);
	unsigned char which[256];
	Any_Which(c, which);
	int const ratio = Any_Ratio(c);
	c.Note("ratio %d", ratio);
	if (!c.Theirs([&] { Thiscall<void>(0x626170, &theirs, ratio, which); }) || !c.Ours([&] { ours.Adjust(ratio, which); }))
		return;
	c.Expect_Bytes("palette", &theirs, &ours, sizeof ours);
}

MATCH(0x6261B0, "BytePalette::Adjust(int, BytePalette const &, unsigned char const *)", 2000)
{
	BytePalette theirs, ours, toward;
	Same_Start(c, theirs, ours);
	Any_Palette(c, toward);
	unsigned char which[256];
	Any_Which(c, which);
	int const ratio = Any_Ratio(c);
	bool const self = c.Random.Chance(15);
	c.Note("ratio %d, self %d", ratio, self);
	if (!c.Theirs([&] { Thiscall<void>(0x6261B0, &theirs, ratio, self ? &theirs : &toward, which); })
		|| !c.Ours([&] { ours.Adjust(ratio, self ? ours : toward, which); }))
		return;
	c.Expect_Bytes("palette", &theirs, &ours, sizeof ours);
}
