#pragma once

// Reading a PCX picture into a surface (the shell's movie overlays read
// their pictures with it). Not a class of the executable: a free
// __fastcall function.

class CCFileClass;
class FileClass;
class Surface;
struct BytePalette;

// (?) Read_PCX_File: the PCX picture of `file` as a new BSurface (vtable
// 0x7E2070). The file must exist; it is opened for reading and its
// 128-byte header read. A header whose maker byte is 10, whose version is
// 5 or whose bits a pixel are 8 (any one of them) is taken; otherwise
// null, the file left open. The surface is the picture's width x height
// (from the header's corners), 1 byte a pixel for one colour plane and 2
// for more; with `buffer` it is drawn in `size` bytes there (no more rows
// than fit, less one), otherwise in a block of its own. The run-length
// data is unpacked through a 2,048-byte read-ahead: three planes become
// 16-bit pixels of the drawing code's colour format; a picture whose line
// is as wide as the surface is unpacked whole into the 8-bit pixels; any
// other is unpacked line by line, the bytes past the width dropped. For a
// one-plane picture `palette` (when not null) receives the 768 bytes at
// the file's end. The file is closed; the answer is the surface, or null
// when no surface (or no line block for three planes) could be had, the
// file then left open. Named by behavior (the ledger's name).
Surface * Read_PCX_File(CCFileClass * file, void * palette, void * buffer, int size);

// (?) Write_PCX_File: `surface` written to `file` as a PCX picture with
// `palette` (a __fastcall: the file in ECX, the surface in EDX, the
// palette on the stack; ScreenCaptureCommandClass::Execute calls it). The
// file is opened for writing unless it has a handle (and then closed at
// the end). A 0x80-byte header (ZSoft 10, version 5, run-length, 8 bits;
// the window 0, 0 to width - 1, height - 1; resolution and screen size the
// surface's size; three planes for a 16-bit surface, else one; lines of
// `width` bytes; palette kind 1); then each line packed: a 16-bit line
// split into red, green and blue bytes (Drawing's shifts undone) packed
// with PCX_Pack_Line into one block of ten times the width and written; an
// 8-bit line packed the same way straight to the file. Then the byte 12
// (for three planes too, quirk kept) and for an 8-bit surface the 768
// bytes of `palette`. 0; 1 when a 16-bit line cannot be locked (the blocks
// kept and the file left open, quirk kept). Any file class: the
// executable calls only FileClass's slots (HasHandle, Open, WriteBytes,
// Close); the random map dialog hands it a RawFileClass, the screen
// capture a CCFileClass. Named by behavior.
int Write_PCX_File(FileClass * file, Surface * surface, BytePalette * palette);

// (?) `count` bytes at `source` run-length packed into `target` as PCX
// lines are (0x7B0B00, a __fastcall: `count` in ECX, `source` in EDX):
// runs of up to 46 as the count | 0xC0 and the byte, 47 of a kind as 0xEF
// and the byte with the run counted from 0 again; a single byte alone
// unless its top two bits are set (then 0xC1 first). The bytes written.
// Named by behavior.
int PCX_Pack_Line(int count, unsigned char const * source, unsigned char * target);
