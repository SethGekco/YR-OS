#pragma once

#include "core/basicstructures.h"

class Surface;
struct VoxelCacheStruct;

namespace VoxelDraw {
struct DrawnArea;
}

// (?) The memory the voxel picture caches live in (0x887460, 0xC bytes in
// the executable: Size +0x00, Buffer +0x04, Cursor +0x08): one block of
// Size bytes handed out front to back. Nothing is freed piecemeal; when it
// is full ObjectTypeClass::DestroyVoxelCaches drops every type's cache
// tables and moves the cursor back to the start. Named by behavior.
//
// The executable keeps Buffer and Cursor as pointers. Here they are kept
// as offsets from the block in ObjectTypeClass::VoxelCacheBaseline
// (0x887464) and ObjectTypeClass::VoxelCacheLevel (0x887468), the two
// ints DestroyVoxelCaches (types/objecttypeload.cpp) already sets, so its
// reset reaches the pool: Buffer is Block plus VoxelCacheBaseline (0 once
// the constructor has run), Cursor is Block plus VoxelCacheLevel.
class VoxelCachePool
{
public:
	// Takes a block of `size` bytes; both offsets at its start.
	explicit VoxelCachePool(int size);
	~VoxelCachePool();

	VoxelCachePool(VoxelCachePool const &) = delete;
	VoxelCachePool & operator=(VoxelCachePool const &) = delete;

	// (?) Copies the part of `surface` a voxel frame drew (`area`'s
	// rectangle, read through the surface's lock, one byte a pixel) into
	// the pool: a header (the area's offset and size, the rows after it),
	// then each row packed by ZeroRun::EncodeLine. Null when the header
	// does not fit, or when a row does not fit (the surface is unlocked;
	// what was handed out stays used).
	VoxelCacheStruct * Store(Surface * surface, VoxelDraw::DrawnArea const & area);

	// (?) The same for `rect` of `surface`, the header's offset given
	// apart. No caller in the executable.
	VoxelCacheStruct * Store(Surface * surface, RectangleStruct const & rect, int x, int y);

	unsigned char * GetBuffer() const;
	unsigned char * GetCursor() const;

	int Size;               // +0x00
	unsigned char * Block;  // the memory (+0x04 Buffer; see the class comment)

	// Built with 4,000,000 bytes by the initializer 0x40F270, freed at exit
	// (0x40F290).
	static VoxelCachePool Instance; // 0x887460

private:
	// Hands out `count` bytes: null (and nothing changed) when they do not
	// fit; otherwise the cursor moves past them, and null comes back when
	// there is no block (the original goes on to write at small addresses).
	unsigned char * Take(int count);
};

// (?) The zero-run packing of the voxel cache rows (two thiscall functions
// whose `this` is not read; named by behavior). A nonzero byte is copied;
// a run of zero bytes becomes a zero and the run's length (at most 255).
namespace ZeroRun {

// Packs `count` bytes of `source` into `dest` (only counted when `dest` is
// null) and answers the bytes written. Quirk kept: the run that reaches the
// end of the bytes is counted one longer when the byte after them,
// source[count], is zero as well (the original reads it, and the byte
// after that, which cannot change the answer); callers make that byte
// readable.
int Encode(unsigned char const * source, unsigned char * dest, int count);

// One cached row: a 16-bit length (the packed bytes plus the two of the
// length itself) then the packed row; the length is answered, and only
// counted when `dest` is null.
int EncodeLine(unsigned char const * source, unsigned char * dest, int count);

// (?) The unpacking (0x6615D0; a thiscall whose `this` is not read;
// nothing calls it): `count` packed bytes of `source` into `dest`, a
// nonzero byte copied, a zero followed by n written as n zero bytes (none
// for n = 0); the bytes written are answered. Quirk kept: a zero as the
// last packed byte still reads its length byte, one past `count`.
int Decode(unsigned char const * source, unsigned char * dest, int count);

// (?) One cached row unpacked (0x661640; likewise): the 16-bit length at
// `source` (the packed bytes plus its own two) then the packed bytes, as
// Decode; the bytes written are answered.
int DecodeLine(unsigned char const * source, unsigned char * dest);

} // namespace ZeroRun
