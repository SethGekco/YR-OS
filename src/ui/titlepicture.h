#pragma once

#include "convert/bytepalette.h"

class Surface;

// The full-screen picture behind the loading screen. Wave 14a, dialog
// pass; Draw_Dialog_Frame wave 17a (shell pass).

// (?) `surface` (DSurface::Hidden when null) cleared to colour 0 (slot 6),
// then the dialog frame with its main screen (OwnerDraw::DrawFrameAndScreen
// with the buttons) drawn on a 16-bit surface of its size and copied whole
// onto it (CopyFromWhole, false, true); with `show` the surface goes to
// the screen (GScreenClass::UpdatePrimarySurface, mouse not captured, no
// rectangle). A __fastcall (the surface in ECX, `show` in DL). Named by
// behavior.
void Draw_Dialog_Frame(Surface * surface, bool show);

// (?) Set when the dialog frame on the hidden surface wants drawing again
// (0x5D1E55 sets it; Refresh_Dialog_Frame and others clear it). Named by
// behavior.
extern bool & DialogFrameDirty; // 0x8A00A0 (the byte of MSEngine::RedrawPending)

// (?) With DialogFrameDirty set or `force`: the flag cleared, the frame
// drawn on the hidden surface and shown (Draw_Dialog_Frame(null, true)),
// then the hidden surface shown again (UpdatePrimarySurface, mouse not
// captured, no rectangle). A __fastcall (`force` in CL). Named by
// behavior.
void Refresh_Dialog_Frame(bool force);

// (?) The hidden surface filled with 0 (its slot 6) and, when `show`, shown
// (UpdatePrimarySurface with the mouse captured, no rectangle). A
// __fastcall (`show` in CL). Named by behavior; nothing in the executable
// calls it.
void Clear_Hidden_Surface(bool show);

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
