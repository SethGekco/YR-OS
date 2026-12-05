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

	// (?) Every picture taken out and its surface deleted, one at a time
	// while Count is not 0: the first bucket with a node (scanned from 0
	// while below TableSize, signed; none, or a TableSize of 0 or less,
	// ends it), its head's name copied into a local Wstring and its entry
	// into a local one, the head freed (its name's destructor, 0x7C8B3D)
	// and its Next made the bucket, Count one less; then the table halved
	// (Shrink, inline) when the load before the removal, (Count - 1) /
	// TableSize as a float (x87: fild of the count, fidiv by the signed
	// size, fstp), is at most ShrinkThreshold, TableSize is above
	// MinTableSize and KeepSize is not 1; then the entry's surface deleted
	// (slot 0 with 1) when there is one. Then the local Wstring destroyed
	// and Pictures destroyed (the Dictionary destructor inline, with the
	// out-of-line Shrink 0x6BAEF0). Named by behavior.
	~PCX();

	PCX(PCX const &) = delete;
	PCX & operator=(PCX const &) = delete;

	// The one cache of pictures, built by its start-up constructor and
	// destroyed by its atexit destructor (0x600550: PCX's destructor on
	// it).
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

	// (?) A picture cached from an 8-bit BMP file held in memory at
	// `bitmap` (`size` is not read): its BITMAPINFO copied into a block
	// with room for 1 << biBitCount colours (biClrUsed of them copied, see
	// FIX PcxBitmapColourTable), 256 of that block's colours packed with
	// the Drawing shifts, the pixels after the colour table (bfSize -
	// bfOffBits bytes) copied out, and a new surface of biWidth x
	// biHeight with `mode` bytes a pixel (BSurface, inline) filled bottom
	// row first: with `mode` 2 each pixel its packed colour, otherwise the
	// index itself, two bytes a pixel either way (see FIX
	// PcxBitmapNarrowSurface). The file's rows are taken (biWidth & ~3) +
	// 4 bytes apart (quirk kept: 4 more than the file's for a width that
	// is a multiple of 4; FIX PcxBitmapStride). `mode` 1 gives the entry
	// the colour table's first 768 bytes as its palette (B, G, R, 0 quads,
	// quirk kept); any other mode leaves the palette as the stack held it
	// (FIX PcxBitmapPaletteZeroed). The picture is cached under the name
	// in lower case as ForceLoadFile does (one cached before taken out and
	// its surface deleted, the new entry at the head of its bucket). True.
	// The chat sink's OnConnection hands it each game type's icon (mode
	// 2). Named by behavior.
	bool Load_Bitmap(char const * name, unsigned char const * bitmap, int size, int mode);

	// (?) Fills `rect` of `dest` with `source` repeated: the source's
	// pixel for the rectangle's pixel (column, row) is ((x + offsetX +
	// column) % width, (y + offsetY + row) % height) of the source's
	// rectangle (slot 30), where the offsets centre a smaller rectangle on
	// the source (half the difference of the sizes, toward zero, 0 when
	// the rectangle is not smaller); two bytes a pixel along each
	// surface's pitch, both locked (slot 23) and unlocked (slot 24) around
	// it. False when either lock fails (`dest` unlocked again when only
	// the source's does). Reads nothing of `this`; `dest`'s rectangle is
	// asked (slot 30) and not used. Unchecked (see FIX PcxTileBounds).
	// Nothing in the executable calls it. Named by behavior.
	bool TileToSurface(RectangleStruct const * rect, Surface * dest, Surface * source, int x, int y);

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
	// (?) One colour turned warm as Warm_Palette turns an entry (0x6B9370,
	// a __fastcall: `red` in ECX, `green` in EDX, `blue` on the stack) and
	// packed for the display with the Drawing shifts (RGB_To_Int's, in
	// line): red the green times 15 / 10 (at most 255), green the red, blue
	// the blue / 4 (toward zero). Nothing calls it. Named by behavior.
	static unsigned Warm_Color(int red, int green, int blue);
	// (?) The picture cached under `name` taken out (0x6BA230): the name
	// made a Wstring (not lower-cased, quirk kept: ForceLoadFile caches
	// names in lower case, so a name with capitals is not found) and, when
	// Pictures holds it, its entry copied out, the node removed (Remove's
	// steps in line, the table halved as Remove halves it) and the
	// entry's surface deleted (slot 0 with 1) when there is one. Nothing
	// calls it. Named by behavior.
	void UnloadFile(char const * name);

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
	// does). Reads nothing of `this`. Pixels that land outside `dest` are
	// written past it (see FIX PCXBlitBound).
	bool BlitToSurface(RectangleStruct const * rect, Surface * dest, Surface * source, unsigned short key);

	// (?) A part of `image` blended at `rect` onto the 16-bit `dest`
	// through the 8-bit mask `alpha` (0x6BA690, a thiscall on
	// PCX::Instance with eight stack arguments, `this` not read; its one
	// caller, DrawBitsBorder, gives 0, the part's left column and 0
	// last). The part: the picture cut to the rectangle's size (with
	// `center` centred, the odd pixel cut at the left and top, else cut
	// at the right and bottom; a smaller picture centred in the
	// rectangle with `center`), slid to start at `sourceX` / `sourceY`
	// when those are further on. `dest`, `image` and `alpha` are locked
	// (slot 23; false when `dest`'s or the picture's lock fails, `dest`
	// unlocked again for the picture's; the mask's not checked, see FIX
	// PCXMaskLock) and unlocked (slot 24) after. The picture is 16-bit
	// without `palette`, else 8-bit through `palette` packed for the
	// display; its pitch (in pixels) steps the mask as well. Each pixel
	// whose mask byte w is not 0 becomes, per channel (OwnerDraw's
	// ColorShift masks), (colour * w + old * (255 - w)) >> 8, red and
	// green kept to their masks (BlendAlpha and BlendInverse stored).
	// True after. Unchecked writes and reads: see FIX PCXMaskBound.
	// Named by behavior.
	bool BlitMasked(RectangleStruct const * rect, Surface * dest, BSurface * image, BSurface * alpha,
		BytePalette * palette, int center, int sourceX, int sourceY);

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
