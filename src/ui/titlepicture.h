#pragma once

#include "convert/bytepalette.h"

class Surface;

// The full-screen picture behind the loading screen. Wave 14a, dialog
// pass.

// (?) The hidden surface (DSurface::Hidden) is cleared to colour 0 (slot
// 6), the picture `name` is drawn on it with the shape font's palette
// (MSFont::Palette) by Draw_Picture_File, and with `show` the hidden
// surface goes to the screen (GScreenClass::UpdatePrimarySurface, mouse
// captured, no rectangle). A __fastcall (the name in ECX, `show` in DL).
// Named by behavior.
void Load_Title_Picture(char const * name, bool show);

// (?) Reads the PCX picture `name` and draws it on `surface` with
// `palette`, scaled to the surface where it differs. A __fastcall (the
// name in ECX, the surface in EDX). Not converted: its callee 0x72E820
// waits for 0x72E450 and 0x72E730. Named by behavior.
void Draw_Picture_File(char const * name, Surface * surface, BytePalette * palette);
