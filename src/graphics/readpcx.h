#pragma once

// Reading a PCX picture into a surface (the shell's movie overlays read
// their pictures with it). Not a class of the executable: a free
// __fastcall function.

class CCFileClass;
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
// `palette` (a __fastcall: the file in ECX, the surface in EDX). Not
// converted (wave 23a): ScreenCaptureCommandClass::Execute calls it.
int Write_PCX_File(CCFileClass * file, Surface * surface, BytePalette * palette);
