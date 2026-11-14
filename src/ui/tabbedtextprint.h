#pragma once

#include "core/basicstructures.h"
#include "runtime/structures.h"

class ColorScheme;
class Surface;

// The text printers of the gadget boxes (the list, check list, colour
// list and edit gadgets call them): a line of text in columns at tab
// stops, cut to a width. Wave 14a, dialog pass.

// (?) Prints `text` on `surface` at `position` in columns: the text is
// split at its tabs ('\t') and each piece printed with
// Simple_Text_Print_Wide (its last argument true) at `position` moved
// right by the width printed so far; a piece is measured in the game's
// font (BitFont::Instance) character by character and the character that
// reaches `width` (unsigned compare) is dropped, as is everything after
// it. After a piece the next column starts at the first tab stop of
// `tabs` not before the width so far (the stops are walked forward and
// the walk is kept for the later pieces; they must reach past `width`),
// or without stops at 50 * width + 50 (quirk kept). `result` receives
// where the last piece started (`position` when nothing was printed).
// A __fastcall (`result` in ECX, `text` in EDX); named by behavior.
Point2D * Simple_Tabbed_Text_Print_Wide(Point2D * result, WideChar const * text, Surface * surface,
	RectangleStruct const * clip, Point2D const * position, unsigned color, unsigned backColor, unsigned style,
	unsigned width, unsigned const * tabs);

// (?) Simple_Tabbed_Text_Print_Wide in the colour of `scheme` (its
// BaseColor as hue, saturation and value, HsvColor::ToRgb, packed with
// the pixel format's shifts). A __fastcall (`result` in ECX, `text` in
// EDX); named by behavior.
Point2D * Tabbed_Text_Print_Wide(Point2D * result, WideChar const * text, Surface * surface,
	RectangleStruct const * clip, Point2D const * position, ColorScheme * scheme, unsigned backColor,
	unsigned style, unsigned width, unsigned const * tabs);
