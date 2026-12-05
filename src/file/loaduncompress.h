#pragma once

class FileClass;

// (?) A memory block as the file loaders below see it: its address and
// its size in bytes, 8 bytes in the executable (Westwood's BuffType has
// the same two words). Named by behavior.
struct LoadBuffer
{
	void * Data = nullptr; // +0x00
	int Size = 0;          // +0x04
};

// (?) The header in front of a compressed block, 8 bytes: the method
// (3 nothing to do, 4 LCW, anything else stored as it is), the size of
// the unpacked data and the bytes of extra data between the header and
// the block. Named by behavior.
#pragma pack(push, 1)
struct CompHeader
{
	signed char Method;   // +0x00
	signed char Pad;      // +0x01
	unsigned Size;        // +0x02
	short Skip;           // +0x06
};
#pragma pack(pop)
static_assert(sizeof(CompHeader) == 8);

// (?) 0x5584F0: the block behind the header at `source` (Skip bytes on)
// unpacked into `dest`: method 3 writes nothing, method 4 is LCW
// (LCW_Uncomp, 0x551C60), any other method copies Size bytes (memcpy
// 0x7CA090). Answers Size; 0 with a null source or destination. A
// __fastcall (source in ECX, destination in EDX). Named by behavior.
unsigned Uncompress_Data(void const * source, void * dest);

// (?) 0x4A3A10: a compressed block read from `file` and unpacked into
// `dest`. The file is opened for reading when it has no handle (0 when
// that fails) and closed again at the end. A 16-bit length (the header
// and data that follow), the 8-byte header; its Skip bytes go into
// `reserved` when there is one, else are skipped (Seek from the current
// place), and are taken off the length. The header and the packed data
// go to the start of `uncomp`; when `uncomp` and `dest` are the same
// block, to its end instead (Size less the data length less 8), so the
// unpacking runs in place. Answers Uncompress_Data's size, its low 16
// bits. A __fastcall (file in ECX, uncomp in EDX). Named by behavior.
unsigned Load_Uncompress(FileClass & file, LoadBuffer & uncomp, LoadBuffer & dest, void * reserved);

// (?) 0x4A3B80: Load_Uncompress's answer over 8000 (the 320 x 200 pages
// of 8,000 bytes, toward zero); the third stack word is not read. Nothing
// calls it. Named by behavior.
int Load_Uncompress_Pages(FileClass & file, LoadBuffer & uncomp, LoadBuffer & dest, void * reserved, int unused);
