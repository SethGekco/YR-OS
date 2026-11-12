#pragma once

// Not game functions: the forwarding seams of the surface pass (wave 13a;
// AGENTS.md, runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee that belongs to another agent's class, or to no class yet, and
// is not converted is reached through a free function here:
// Seam::Class_Method(self, args...) whose whole body is
// Pending::Call<R>(0xADDRESS, self, args...). The call aborts unless a test
// installed a handler of that exact signature (a reference parameter
// travels as a pointer). When the owner converts the function, the
// forwarder's callers call the real function and the forwarder goes.

#include "core/basicstructures.h"

class BitFont;
class BitText;
struct RectangleStruct;
class CCFileClass;
class DisplayClass;
class Surface;
class Wstring;

namespace Seam {

// 0x434CD0 BitText::DrawText(BitFont *, Surface *, wchar_t const *, int,
// int, int, int, char, int, int) (YRpp's name; 1,603 bytes): `text` in
// `font` on `surface` within the box (`x`, `y`, `width`, `height`),
// wrapped at its width; bit 1 of `flags` centres each line, bit 2 puts it
// on the right. Null without a font or text answers 0. Called by
// MSBitPrintAnim::Update (0x5CD410) and Draw (0x5CD4D0) with flags 0 or 1
// and zeros, and by CCToolTip::DrawText (0x478E30) with zeros.
int BitText_DrawText(BitText * self, BitFont * font, Surface * surface, WideChar const * text, int x, int y,
	int width, int height, char flags, int unknown9, int colorAdjust);

// 0x7B4DA0 Wstring::operator+(char const *) const (303 bytes; the member
// form is not declared in runtime/wstring.h): `self`'s text followed by
// `text`, constructed into `result`, which is the answer. Called by the
// MSPCXAnim constructors (0x5CE4A0, 0x5CE640) for the image's file name.
Wstring * Wstring_Plus(Wstring const * self, Wstring * result, char const * text);

// 0x630310 (?) Read_PCX_File (1,635 bytes, a __fastcall: `file` in ECX,
// `palette` in EDX, `buffer` and `size` on the stack): the PCX picture of
// `file` (opened through slot 7 and read; a header not of version 5 with
// 8 bits a pixel gives null) as a new BSurface (vtable 0x7E2070), drawn
// in `buffer` when one is given. Called by the MSPCXAnim constructors
// (0x5CE4A0, 0x5CE640), which pass null and zeros.
Surface * Read_PCX_File(CCFileClass * file, void * palette, void * buffer, int size);

// 0x4A5A50 (?) Draw_Box(RectangleStruct const *, int, bool) (1,011 bytes,
// a __fastcall: `rect` in ECX, `style` in EDX, `filled` on the stack): a
// box of style `style` (0 to 5; its four shades from the gadget colour
// scheme) on DSurface::Temp around `rect`, its inside filled with the
// style's first shade when `filled`. Called by GaugeClass::Draw
// (0x4E2690), GaugeClass::DrawThumb (0x4E29A0) and
// TriColorGaugeClass::Draw (0x4E2B50).
void Draw_Box(RectangleStruct const * rect, int style, bool filled);

// 0x6D1800 DisplayClass::GetToolTip(unsigned int) (YRpp's name for the
// map's slot 33; 13 bytes, the entry of MouseClass, TabClass and
// ScrollClass, which hands the id to SidebarClass's entry 0x6AC210, 454
// bytes): the map's text for the tool tip of gadget `id`. Called by
// CCToolTip::GetToolTipText (0x479050) on the map object (0x87F7E8).
WideChar const * DisplayClass_GetToolTip(DisplayClass * self, unsigned id);

} // namespace Seam
