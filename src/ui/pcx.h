#pragma once

#include "convert/bytepalette.h"
#include "runtime/dictionary.h"
#include "runtime/wstring.h"

class BSurface;
class Surface;
struct RectangleStruct;

// The loaded PCX pictures, keyed by file name (YRpp PCX.h; the one instance
// at 0xAC4848). YRpp declares only a first pointer; GetSurface reads the
// object as the game's Dictionary (table +0x00, count +0x04, bits +0x0C,
// hash function +0x18), whose values are a picture and its palette.
class PCX
{
public:
	// One loaded picture (0x304 bytes): the surface it was read into and
	// the palette at the file's end.
	struct Entry
	{
		BSurface * Surface = nullptr; // +0x000
		BytePalette Palette;          // +0x004
	};

	// (?) An empty cache: Pictures with 128 buckets and HashName (the
	// Dictionary's sizing inline), ShrinkThreshold 0.2, ExpandThreshold
	// 0.8, MinTableSize 128. Named by behavior.
	PCX();

	// The one cache of pictures, built by its start-up constructor (its
	// atexit destructor 0x600550, PCX's 0x6B9530, is not converted).
	static PCX Instance; // 0xAC4848

	// (?) The hash of a picture's name (a __fastcall, the name in ECX):
	// its length, then for each character (signed) at index i, plus the
	// character and i, the sum rotated left by eight bits
	// ((h << 8) ^ (h >> 24)). Named by behavior.
	static unsigned HashName(Wstring const & name);

	// The picture file `name` read (CCFileClass, Read_PCX_File with the
	// file's palette) and cached under the name in lower case; false (the
	// cache as it was) when it cannot be read. `mode` 2: the picture made
	// 16-bit, each pixel its palette colour packed with the Drawing shifts
	// (the 8-bit surface deleted); the entry's palette is not set (the
	// executable leaves the stack's bytes there: black here). `mode` 1:
	// the picture kept as it is, the entry's palette the file's; with
	// `remap` too, each pixel becomes the red byte of its palette colour.
	// Any other mode: the picture as read, no palette (black here). A
	// picture cached under the name before is taken out (Remove) and its
	// surface deleted. The new entry goes in at the head of its bucket
	// (Insert inline, the table growing past ExpandThreshold). True.
	bool ForceLoadFile(char const * name, int mode, int remap);

	// (?) ForceLoadFile(`name`, 1, 1): an 8-bit picture with its pixels
	// remapped to its palette's red bytes. Named by behavior.
	bool LoadRemappedFile(char const * name);

	// (?) Pictures halved (Dictionary::Shrink) when its table is above
	// MinTableSize and KeepSize is clear; nothing otherwise. The
	// executable's out-of-line Shrink of the pictures' dictionary, a
	// thiscall on it (Pictures is at +0x00). Named by behavior.
	void Shrink_Pictures();

	// (?) `palette` turned warm, each of its 256 entries in place: red
	// the old green times 15 / 10 (at most 255), green the old red, blue
	// the old blue / 4 (a thiscall on the palette; one caller, at
	// 0x621D71 outside the ledger). Named by behavior.
	static void Warm_Palette(BytePalette & palette);

	// The picture loaded under `name` (compared as a Wstring), null when
	// there is none; with `palette` its palette is copied there too (only
	// when found). The entry found is copied into LastFound first (a
	// function-local static in the executable whose surface is cleared on
	// every call).
	BSurface * GetSurface(char const * name, BytePalette * palette);

	// Copies the whole of `source` onto `dest` with its corner at `rect`'s
	// (the rectangle's size is not read), leaving `dest`'s pixel where the
	// source's equals `key`; both are locked (slot 23) and unlocked (slot
	// 24) around it, the copy two bytes a pixel along `dest`'s pitch. False
	// when either lock fails (`dest` unlocked again when only the source's
	// does). Reads nothing of `this`. Deliberate guard: pixels that would
	// land outside `dest` are not written (the original writes past it).
	bool BlitToSurface(RectangleStruct const * rect, Surface * dest, Surface * source, unsigned short key);

	// (?) GetSurface's static copy of the entry found (0xB0B948, guarded
	// by bit 0 of 0xB0B930, its destructor registered with atexit). Named
	// by behavior.
	static Entry LastFound; // 0xB0B948

	Dictionary<Wstring, Entry> Pictures; // +0x00
};

// The shell's 192 PCX pictures loaded into PCX::Instance in a fixed order
// (the dialog background DialogBackgroundPicture, the countries' flags,
// the scroll bar and frame pieces, the lobby's buttons and bars,
// ForceLoadFile's answers not looked at), all made 16-bit (mode 2) but
// dlgsysi.pcx (mode 1) and dlgsysa.pcx (LoadRemappedFile).
// OwnerDraw::RegisterChildControlProc calls it once. YRpp's name.
void LoadPCXFiles();

// (?) The name of the dialogs' background picture, "dbak6440.pcx" (a
// pointer in the data). Named by behavior.
extern char const * DialogBackgroundPicture; // 0x833654
