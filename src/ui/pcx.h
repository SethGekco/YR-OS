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

	// The one cache of pictures. Its start-up constructor is not converted:
	// empty here until it is (tests fill it).
	static PCX Instance; // 0xAC4848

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
