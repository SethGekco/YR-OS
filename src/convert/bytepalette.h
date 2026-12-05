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

	// The 256 entries zeroed (the colours' constructors), then the 0x300
	// bytes of `other` copied over them.
	BytePalette(BytePalette const & other);

	// The 0x300 bytes of `other`; nothing when it is this palette.
	BytePalette & operator=(BytePalette const & other);

	// (?) Moves every entry ratio/256 of the way toward the entry of the
	// same number in `toward` (AdjustColor, 0x6612C0, on each). Named by
	// behavior.
	void Adjust(int ratio, BytePalette const & toward);
	// Whether the 0x300 bytes are those of `other` (compared four at a
	// time); true at once for the palette itself.
	bool operator==(BytePalette const & other) const;
	// (?) Every entry moved ratio/256 of the way toward black (AdjustColor
	// toward the colour at 0xA83CD9). Named by behavior.
	void Adjust(int ratio);
	// (?) The entries whose byte in `which` (256 bytes) is not 0 moved
	// ratio/256 of the way toward black. Named by behavior.
	void Adjust(int ratio, unsigned char const * which);
	// (?) The entries whose byte in `which` is not 0 moved ratio/256 of the
	// way toward the entry of the same number in `toward`. Named by
	// behavior.
	void Adjust(int ratio, BytePalette const & toward, unsigned char const * which);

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
// (?) All black (its static initializer 0x40D900 gives every entry the
// colour 0, 0, 0): the palette the theater loading code (0x52BA60) fades
// to at once (Fade_Palette_To, 0x4A3C30, with no steps) before it reads
// the theater, unless 0x8175B0 is set. Named by behavior; YRpp has no name
// for it.
extern BytePalette BlackPalette; // 0x884E80
// (?) All white (its static initializer 0x40D920 gives every entry 0xFF,
// 0xFF, 0xFF); the loader at 0x52BA60 copies BlackPalette's first entry
// over its first, so colour 0 is black. Named by behavior; YRpp has no
// name for it.
extern BytePalette WhitePalette; // 0x885D80
// (?) Zeroed by its static initializer (0x40D960); nothing in the
// executable reads or writes it by its address. Named by its address.
extern BytePalette Palette_885480; // 0x885480
// (?) The colours of the voxel palette (voxels.vpl, VoxelDraw::Palette at
// 0xB2FB78) as the loader at 0x52BA60 copies them, each through
// ColorStruct's constructor. Zeroed by its static initializer (0x40D980).
// Named after the file; YRpp has no name for it.
extern BytePalette VOXELS_PAL; // 0x886680

} // namespace FileSystem
