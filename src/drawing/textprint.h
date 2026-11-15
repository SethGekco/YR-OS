#pragma once

#include "core/basicstructures.h"
#include "runtime/structures.h"

class ColorScheme;
class Surface;

// Bits of the text-printing style the two functions below read (YRpp
// TextPrintType): Center 0x100, Right 0x200, Background 0x400,
// UnknownColor 0x8000.

// Draws `text` on `surface` in the game's font (BitFont::Instance) inside
// `rect`, at `position` relative to the rectangle's corner, in the packed
// colour `color` (YRpp: Simple_Text_Print_Wide; a __fastcall with `result`
// in ECX and `text` in EDX). The text is measured wrapped at the
// rectangle's width; style 0x100 centres it on the position (half the
// width, toward zero), else 0x200 ends it there. Style 0x8000 first dims
// the text's box, one pixel larger all round (two more in width and
// height), with black at 60 (Surface slot 7, FillRectTrans); else 0x400
// fills that box with colour 0 (slot 5). The font draws clipped
// (SetField41(true)) to the rectangle (SetBounds with its right and
// bottom edges exclusive, as given), then BitText::Print of the whole
// text. `result` receives where the text started. `backColor` and
// `unknown` are never read.
Point2D * Simple_Text_Print_Wide(Point2D * result, WideChar const * text, Surface * surface,
	RectangleStruct const * rect, Point2D const * position, unsigned color, unsigned backColor, unsigned style,
	bool unknown);

// Formats `format` with the arguments after `style` (vswprintf into 512
// characters; a null format prints nothing: the text handed on is null),
// packs the colour of `fore` (its BaseColor as hue, saturation and value,
// HsvColor::ToRgb, then the pixel format's shifts) and prints through
// Simple_Text_Print_Wide with `back` in the unread colour argument and
// `unknown` true (YRpp: Fancy_Text_Print_Wide; a __cdecl). `result`
// receives where the text started.
Point2D * Fancy_Text_Print_Wide(Point2D * result, WideChar const * format, Surface * surface,
	RectangleStruct const * rect, Point2D const * position, ColorScheme * fore, ColorScheme * back, unsigned style,
	...);

// As above with the colours already packed (YRpp: Fancy_Text_Print_Wide,
// the COLORREF form; a __cdecl): `format` formatted with the arguments
// after `style` (512 characters; a null format prints nothing) and printed
// through Simple_Text_Print_Wide with `fore`, `back` and `unknown` true.
// `result` receives where the text started.
Point2D * Fancy_Text_Print_Wide(Point2D * result, WideChar const * format, Surface * surface,
	RectangleStruct const * rect, Point2D const * position, unsigned fore, unsigned back, unsigned style, ...);

// (?) Fancy_Text_Print_Wide's colour without its formatting (a __fastcall
// with `result` in ECX and `text` in EDX): `text` printed as it is
// through Simple_Text_Print_Wide in `fore`'s BaseColor (taken as hue,
// saturation and value, HsvColor::ToRgb, packed with the pixel format's
// shifts), with `back` in the unread colour argument and `unknown` handed
// on. `result` receives where the text started. Named by behavior.
Point2D * Simple_Text_Print_Wide_Scheme(Point2D * result, WideChar const * text, Surface * surface,
	RectangleStruct const * rect, Point2D const * position, ColorScheme * fore, ColorScheme * back, unsigned style,
	bool unknown);

// (?) Simple_Text_Print_Wide with a colour scheme (a __fastcall with
// `result` in ECX and `text` in EDX): `scheme` -1 prints in `color`; any
// other is an index into ColorScheme::Array (unchecked) whose BaseColor,
// taken as hue, saturation and value (HsvColor::ToRgb), packed with the
// pixel format's shifts, is the colour instead. `scheme` is not handed
// on; `unknown` is. `result` receives where the text started. Named by
// behavior; TechnoClass::DrawPipScalePips prints the group number with
// it.
Point2D * Scheme_Text_Print_Wide(Point2D * result, WideChar const * text, Surface * surface,
	RectangleStruct const * rect, Point2D const * position, unsigned color, unsigned backColor, unsigned style,
	int scheme, bool unknown);
