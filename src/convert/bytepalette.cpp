#include "convert/bytepalette.h"

#include "color/colorstruct.h"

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
