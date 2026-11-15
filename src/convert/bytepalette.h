#pragma once

#include "runtime/structures.h"

// A palette of 256 colours, three bytes each, 0x300 bytes (YRpp
// BasicStructures.h BytePalette; the name of the member is YRpp's). The
// executable's own members of it are few and small; most code copies or
// zeroes the 0x300 bytes inline. ClosestPaletteIndex (0x626200,
// color/colorstruct.h) is a member too and takes the entries as a pointer
// there.
struct BytePalette
{
	// All black: what every inline construction of a palette stores (256
	// times three zero bytes).
	BytePalette() = default;

	// (?) Every entry `color`. Named by behavior.
	explicit BytePalette(ColorStruct const & color);

	BytePalette(BytePalette const & other) = default;

	// The 0x300 bytes of `other`; nothing when it is this palette.
	BytePalette & operator=(BytePalette const & other);

	// (?) Moves every entry ratio/256 of the way toward the entry of the
	// same number in `toward` (AdjustColor, 0x6612C0, on each). Named by
	// behavior.
	void Adjust(int ratio, BytePalette const & toward);

	ColorStruct & operator[](int index) { return Entries[index]; }
	ColorStruct const & operator[](int index) const { return Entries[index]; }

	ColorStruct Entries[256] = {}; // +0x00
};

static_assert(sizeof(BytePalette) == 0x300);

// The two palettes the lighting code builds the terrain's light tables
// from (YRpp FileSystem.h); the theater loading code fills them. They are
// globals of the file system code, kept here until that code has a header
// (MERGE).
namespace FileSystem {

extern BytePalette TEMPERAT_PAL; // 0x885780
extern BytePalette ISOx_PAL;     // 0xABBED0
// (?) WAYPOINT.PAL's colours, each component times four (the loader at
// 0x52BA60): eight colours for each of the twelve planning paths.
// Named after the file; YRpp has no name for it.
extern BytePalette WAYPOINT_PAL; // 0x885180
// (?) A copy of TEMPERAT_PAL as the theater loading code (Theater::Init,
// and the loader at 0x52BA60) last filled it, before anything fades it.
// Nothing in the executable reads it by its address. Named by behavior;
// YRpp has no name for it. Its static initializer (0x40D940) zeroes it.
extern BytePalette TEMPERAT_PAL_Copy; // 0x885A80

} // namespace FileSystem
