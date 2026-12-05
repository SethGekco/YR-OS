#include "convert/bytepalette.h"

#include "color/colorstruct.h"
#include "game/initialvalues.h"

#include <cstring>

namespace FileSystem {

// gamemd 0x40D8C0 FileSystem::TEMPERAT_PAL initializer (?)
BytePalette TEMPERAT_PAL; // 0x885780
// gamemd 0x543E50 FileSystem::ISOx_PAL initializer (?)
BytePalette ISOx_PAL;     // 0xABBED0: its 256 entries zeroed (red, green, blue each)
// gamemd 0x40D9A0 FileSystem::WAYPOINT_PAL initializer (?)
BytePalette WAYPOINT_PAL; // 0x885180
// gamemd 0x40D940 FileSystem::TEMPERAT_PAL_Copy initializer (?)
BytePalette TEMPERAT_PAL_Copy; // 0x885A80
// gamemd 0x40D900 FileSystem::BlackPalette initializer (?)
BytePalette BlackPalette{ColorStruct{0, 0, 0}}; // 0x884E80, BytePalette(ColorStruct const &) 0x626020
// gamemd 0x40D920 FileSystem::WhitePalette initializer (?)
BytePalette WhitePalette{ColorStruct{0xFF, 0xFF, 0xFF}}; // 0x885D80, likewise
// gamemd 0x40D960 FileSystem::Palette_885480 initializer (?)
BytePalette Palette_885480; // 0x885480
// gamemd 0x40D980 FileSystem::VOXELS_PAL initializer (?)
BytePalette VOXELS_PAL; // 0x886680

} // namespace FileSystem

// gamemd 0x626020 BytePalette::BytePalette(ColorStruct const &) (?)
BytePalette::BytePalette(ColorStruct const & color)
{
	// The 256 entries are zeroed first (the default member initializer),
	// then each is given the one colour: the source pointer is not moved
	// on.
	for (ColorStruct & entry : Entries) {
		entry = color;
	}
}

// gamemd 0x626070 BytePalette::BytePalette(BytePalette const &)
BytePalette::BytePalette(BytePalette const & other)
{
	// The entries zeroed first (the default member initializer), then the
	// 0x300 bytes copied (rep movsd, 0xC0 words).
	for (int i = 0; i < 256; ++i) {
		Entries[i] = other.Entries[i];
	}
}

// gamemd 0x6260A0 BytePalette::operator==(BytePalette const &) const
bool BytePalette::operator==(BytePalette const & other) const
{
	if (this == &other) {
		return true;
	}
	// 0xC0 words compared; the bytes alike exactly when the words are.
	return std::memcmp(Entries, other.Entries, sizeof(Entries)) == 0;
}

// gamemd 0x6260D0 BytePalette::operator=(BytePalette const &)
BytePalette & BytePalette::operator=(BytePalette const & other)
{
	if (this != &other) {
		for (int i = 0; i < 256; ++i) {
			Entries[i] = other.Entries[i];
		}
	}
	return *this;
}

// gamemd 0x626120 BytePalette::Adjust(int, BytePalette const &) (?)
void BytePalette::Adjust(int ratio, BytePalette const & toward)
{
	for (int i = 0; i < 256; ++i) {
		AdjustColor(Entries[i], ratio, toward.Entries[i]);
	}
}

namespace {

// The colour at 0xA83CD9 (black: its initializer 0x4E8120 leaves it 0, 0,
// 0).
ColorStruct Black()
{
	return ColorStruct{InitialValues::g_a83cd9, InitialValues::g_a83cda, InitialValues::g_a83cdb};
}

} // namespace

// gamemd 0x6260F0 BytePalette::Adjust(int) (?)
void BytePalette::Adjust(int ratio)
{
	ColorStruct const black = Black();
	for (int i = 0; i < 256; ++i) {
		AdjustColor(Entries[i], ratio, black); // 0x6612C0
	}
}

// gamemd 0x626170 BytePalette::Adjust(int, unsigned char const *) (?)
void BytePalette::Adjust(int ratio, unsigned char const * which)
{
	ColorStruct const black = Black();
	for (int i = 0; i < 256; ++i) {
		if (which[i] != 0) {
			AdjustColor(Entries[i], ratio, black); // 0x6612C0
		}
	}
}

// gamemd 0x6261B0 BytePalette::Adjust(int, BytePalette const &, unsigned char const *) (?)
void BytePalette::Adjust(int ratio, BytePalette const & toward, unsigned char const * which)
{
	for (int i = 0; i < 256; ++i) {
		if (which[i] != 0) {
			AdjustColor(Entries[i], ratio, toward.Entries[i % 256]); // and 0x800000FF with the sign fix
		}
	}
}

