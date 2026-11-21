#include "convert/bytepalette.h"

#include "color/colorstruct.h"

namespace FileSystem {

// gamemd 0x40D8C0 FileSystem::TEMPERAT_PAL initializer (?)
BytePalette TEMPERAT_PAL; // 0x885780
BytePalette ISOx_PAL;     // 0xABBED0
// gamemd 0x40D9A0 FileSystem::WAYPOINT_PAL initializer (?)
BytePalette WAYPOINT_PAL; // 0x885180
// gamemd 0x40D940 FileSystem::TEMPERAT_PAL_Copy initializer (?)
BytePalette TEMPERAT_PAL_Copy; // 0x885A80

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
