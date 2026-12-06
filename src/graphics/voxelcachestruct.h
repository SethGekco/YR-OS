#pragma once

// A cached voxel picture (YRpp Drawing.h VoxelCacheStruct; 0xC bytes in the
// executable): where the picture sits relative to the point it is drawn
// at, its size, and its rows, kept in the cache's memory
// (VoxelCachePool::Instance) right after this header: per row a 16-bit
// byte count (itself included) and the row with its runs of zero pixels
// packed as a zero and the run's length (ZeroRun::EncodeLine). The object
// type caches (ObjectTypeClass's four IndexClass<VoxelCacheStruct *>) map
// a key of the drawing state to one.
struct VoxelCacheStruct
{
	short X;               // +0x00
	short Y;               // +0x02
	unsigned short Width;  // +0x04
	unsigned short Height; // +0x06
	void * Buffer;         // +0x08  the rows (wider on a 64-bit host: the header is 16 bytes there, 0xC in a 32-bit build)
};
