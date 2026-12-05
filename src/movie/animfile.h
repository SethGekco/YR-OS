#pragma once

#include "movie/animate.h"

// A Deluxe Paint animation file (.ANM: "LPF " pages of "ANIM" records)
// read one frame at a time into a 320 x 200 surface of one byte a pixel
// (the vtable at 0x7E3584, 8 slots, 0xE1C bytes; the name is the
// executable's type information). Nothing in gamemd constructs one: the
// constructor (0x426670) and the vtable are referenced only by the class's
// own functions, so the whole class is unreachable there. The file layout
// it reads: the header (0x80 bytes) at 0, the colour cycles (0x80) at 0x80,
// the palette (0x400) at 0x100, the page table (0x600) at 0x500 and page n
// (at most 0x10000 bytes) at 0xB00 + n * 0x10000. A page starts with 8
// bytes the reader skips, then one 16-bit size per record; each record is
// 2 skipped bytes, a 16-bit format and the frame data (see DecodeFrame).
// Field names are chosen by what the methods do (?); the offsets are the
// executable's.
class AnimFile : public Animate
{
public:
	// The file header (0x80 bytes at +0x8C), read as it is in the file.
	struct FileHeader
	{
		unsigned Id;                        // +0x00 (+0x8C) "LPF "
		unsigned short MaxPages;            // +0x04 (+0x90) 0x100
		unsigned short PageCount;           // +0x06 (+0x92)
		unsigned RecordCount;               // +0x08 (+0x94)
		unsigned short MaxRecordsPerPage;   // +0x0C (+0x98) at most 0x100
		unsigned short PageTableOffset;     // +0x0E (+0x9A) 0x500
		unsigned ContentType;               // +0x10 (+0x9C) "ANIM"
		unsigned short Width;               // +0x14 (+0xA0) 320
		unsigned short Height;              // +0x16 (+0xA2) 200
		unsigned char Variant;              // +0x18 (+0xA4)
		unsigned char Version;              // +0x19 (+0xA5)
		unsigned char HasLastDelta;         // +0x1A (+0xA6)
		unsigned char LastDeltaValid;       // +0x1B (+0xA7)
		unsigned char PixelType;            // +0x1C (+0xA8) 0
		unsigned char Compression;          // +0x1D (+0xA9) 0 or 1
		unsigned char OtherRecordsPerFrame; // +0x1E (+0xAA) 0
		unsigned char BitmapType;           // +0x1F (+0xAB) 1
		unsigned char RecordTypes[32];      // +0x20 (+0xAC)
		int FrameCount;                     // +0x40 (+0xCC)
		unsigned short FramesPerSecond;     // +0x44 (+0xD0)
		unsigned short Padding[29];         // +0x46 (+0xD2)
	};

	// One entry of the page table (6 bytes; 256 of them at +0x80C).
	struct PageEntry
	{
		unsigned short FirstRecord; // +0x00
		unsigned short RecordCount; // +0x02
		unsigned short ByteCount;   // +0x04
	};

	// Closed: no file, no surface, no page buffer, a black palette, no
	// frame (-1) and no page (-1) yet.
	// gamemd 0x426670 AnimFile::AnimFile()
	AnimFile();

	// Close's work inline, then Animate's.
	// gamemd 0x4266D0 AnimFile::~AnimFile()
	// gamemd 0x4272A0 AnimFile::~AnimFile() (deleting)
	~AnimFile() override;

	// (?) Where page 0 starts in the file: 0xB00. Nothing calls it
	// (0x426740, between the destructor and Open; ECX not read). Named by
	// behavior.
	static int FirstPage();

	// Slot 1 (+0x04): reads `file`, opening it for Read when it is not
	// open (and then closing it in Close); Load's answer. A null file
	// answers false.
	bool Open(FileClass * file) override;
	// Slot 2 (+0x08): closes the file when Open opened it, forgets it,
	// frees the surface and the page buffer. The frame and page numbers
	// are left as they are.
	void Close() override;
	// Slot 3 (+0x0C): the surface showing `frame`, decoded forward from
	// the frame it shows now; null while nothing is loaded.
	BSurface * GetFrame(int frame) override;
	// Slot 4 (+0x10): the palette as red, green, blue bytes (+0x50C).
	unsigned char * GetPalette() override;
	// Slot 5 (+0x14): the header's frame count, less the last delta.
	int FrameCount() const override;
	// Slots 6 and 7 (+0x18, +0x1C): the header's width and height.
	unsigned short Width() const override;
	unsigned short Height() const override;

	// Reads the header, the colour cycles, the palette and the page table
	// once a file is set; a file the reader does not take is closed again
	// (Close, through slot 2). Answers whether it is loaded.
	bool Load();
	// Whether the header and the page table are those of a file this
	// reader takes.
	bool IsValid() const;
	// Bytes to read for page `page`: its data, its record sizes and the 8
	// bytes in front of them.
	int PageSize(int page) const;
	// Reads page `page` into the page buffer unless it is there already;
	// false while nothing is loaded or when the read comes up short.
	bool LoadPage(int page);
	// (?) The page holding record `record`: the first page table entry
	// whose records take it in, -1 for none or for a record at or past
	// the header's frame count. Named by behavior; GetFrame does this in
	// line. No caller in the executable.
	int PageOfRecord(int record) const;
	// (?) Where record `record` lies in the page buffer: past the page's
	// 8 bytes, its record sizes, the records before it and the record's
	// own first 2 bytes. Its page is read first (LoadPage in line, its
	// answer not asked); null without a page. Named by behavior; no
	// caller in the executable.
	unsigned char * RecordData(int record);
	// (?) The size of record `record`'s frame data: its size less the 2
	// leading bytes (when 2 or more), its page read first as RecordData
	// reads it; 0 without a page. Named by behavior; no caller in the
	// executable.
	unsigned RecordSize(int record);
	// Decodes one record (`size` bytes at `data`: a 16-bit format, then
	// the frame) into `dest` (`destSize` bytes): format 0 is the whole
	// picture, raw; format 1 is a delta in Deluxe Paint's run/skip/dump
	// code, which must end in 0x80 0x00 0x00. True when decoded, or when
	// there is nothing to decode.
	bool DecodeFrame(unsigned char const * data, int size, unsigned char * dest, unsigned destSize);

	unsigned char ColorCycles[0x80]; // +0x04 read, never used
	FileClass * File;                // +0x84
	bool IsLoaded;                   // +0x88
	bool OpenedFile;                 // +0x89 Open opened the file
	FileHeader Header;               // +0x8C
	unsigned char FilePalette[0x400]; // +0x10C blue, green, red, unused
	unsigned char Palette[0x300];    // +0x50C red, green, blue
	PageEntry Pages[256];            // +0x80C
	BSurface * Surface;              // +0xE0C 320 x 200, one byte a pixel
	unsigned char * PageBuffer;      // +0xE10 0x10000 bytes
	int CurrentFrame;                // +0xE14
	int CurrentPage;                 // +0xE18
};
