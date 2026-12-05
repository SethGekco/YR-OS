#pragma once

#include "core/basicstructures.h"

// The game's small value types beyond those in core/basicstructures.h, and
// the operators on them that exist as functions in the executable. Names
// are YRpp's (GeneralStructures.h, BasicStructures.h, Dir.h).

// YRpp Vector3D<int>: a position in leptons (256 per cell).
using CoordStruct = Vector3D<int>;

struct LTRBStruct
{
	int Left;   // +0x00
	int Top;    // +0x04
	int Right;  // +0x08
	int Bottom; // +0x0C
};

struct ColorStruct
{
	unsigned char R; // +0x00
	unsigned char G; // +0x01
	unsigned char B; // +0x02
};

// (?) ColorStruct's three-channel constructor, the copy HouseClass::
// Read_INI calls (a __thiscall on the struct answering nothing; the one
// drawing code calls is Drawing::MakeColor, 0x4355B0): stores the three
// channels. Named by behavior; a free function because ColorStruct is an
// aggregate.
void Set_Color(ColorStruct & color, unsigned char red, unsigned char green, unsigned char blue);

// (?) Three ColorStruct members the executable keeps beside HsvColor's
// (0x517360 .. 0x517560), free here like Set_Color; nothing in the
// executable calls them. Named by behavior.
// - Blend_Color: each channel (blue, green, then red) moved toward
//   `other`'s by `ratio` (its low byte) 256ths of the difference, the
//   share taken toward zero, the sum cut to a byte: the same as the upper
//   range's copy AdjustColor (0x6612C0, color/colorstruct.h), which takes
//   red first.
// - Color_Distance_Squared: the sum of the squared channel differences.
// - Same_Color: the three bytes equal (ColorStruct's operator==, which
//   color/colorstruct.h keeps inline with the same comparison).
void Blend_Color(ColorStruct & color, unsigned ratio, ColorStruct const & other);
int Color_Distance_Squared(ColorStruct const & color, ColorStruct const & other);
bool Same_Color(ColorStruct const & left, ColorStruct const & right);

struct IStream;

// (?) A colour into or out of a saved game: its 3 bytes in one write or
// read, whose HRESULT is the answer. Members of ColorStruct in the
// executable (`this` the colour, the stream the one argument; free
// functions here like the operators below). RulesClass::Save writes its
// ColorAdd table with Save_Color. Named by behavior.
long Save_Color(IStream * stream, ColorStruct const & color);
long Load_Color(IStream * stream, ColorStruct & color);

// A facing. Raw counts 65536 units per full turn; the second word is
// padding that the game copies along with the value.
struct DirStruct
{
	unsigned short Raw;     // +0x00
	unsigned short Padding; // +0x02
};

// The CellStruct and Point2D operators the executable has as functions
// (YRpp has them as members; the shared aggregate types take them as free
// operators here).
CellStruct operator+(CellStruct const & left, CellStruct const & right);
CellStruct operator-(CellStruct const & left, CellStruct const & right);
bool operator==(CellStruct const & left, CellStruct const & right);
bool operator!=(CellStruct const & left, CellStruct const & right);
// Adds `right` to `left` word by word (each sum truncated to 16 bits) and
// answers `left`.
CellStruct & operator+=(CellStruct & left, CellStruct const & right);
Point2D operator-(Point2D const & left, Point2D const & right);

// (?) Whether two positions have the same X and Y: the one out-of-line copy
// of that comparison in the executable, a member function that reads the
// first two ints of each side. Its callers hand it coordinates (a
// CoordStruct's X and Y; the height that follows is not looked at). Named
// by behavior.
bool SameXY(CoordStruct const & left, CoordStruct const & right);

// (?) The facing from `from` to `to`, written into `result` (a member of
// DirStruct in the executable, `this` the result), which is answered: the
// table atan2 (Math::atan2) of from.Y - to.Y over to.X - from.X (both
// differences as doubles), less pi/2, times -32767 / pi, truncated,
// the low 16 bits. Quirk kept: for two positions with the same X and Y
// the result is first zeroed, then overwritten all the same (atan2(0, 0)
// is 0, so east, 0x3FFF). The original stores a whole dword whose high
// half is a stale stack word (the upper half of the `from` pointer);
// Padding is left as it was here. Named by behavior.
DirStruct * Direction_Between(DirStruct * result, CoordStruct const & from, CoordStruct const & to);

// The DirStruct arithmetic the homing step (runtime/homingstep.cpp) calls;
// members of DirStruct in the executable (`this` the left side), named by
// behavior. They work on the 16-bit words and wrap.
//
// (?) result->Raw = left.Raw + right.Raw, `result` answered. The original
// stores a whole dword whose high half is the high half of the `right`
// pointer's stack slot; Padding is left as it was here.
DirStruct * Dir_Sum(DirStruct * result, DirStruct const & left, DirStruct const & right);

// (?) result->Raw = left.Raw - right.Raw, `result` answered; Padding as in
// Dir_Sum.
DirStruct * Dir_Difference(DirStruct * result, DirStruct const & left, DirStruct const & right);

// (?) result->Raw = (short)dir.Raw / divisor (signed, toward zero), the low
// 16 bits; `result` answered. The original writes the quotient over the
// low word of the divisor's stack slot and stores that dword, so Padding
// becomes the divisor's high half (0 for the 2 its one caller passes).
DirStruct * Dir_Quotient(DirStruct * result, DirStruct const & dir, int divisor);

// (?) Whether `dir` is within `tolerance` of `other`: |(short)tolerance.Raw|
// >= |(short)(dir.Raw - other.Raw)| (the magnitudes as ints, so 0x8000
// counts as 32768).
bool Dir_Within(DirStruct const & dir, DirStruct const & other, DirStruct const & tolerance);

// (?) Turns `dir` toward `target` by `step`: onto `target` (answering true)
// when it is within `step` of it (Dir_Within), otherwise `step` added or,
// when (short)(target - dir) is negative, taken away (answering false).
// Only Raw is written.
bool Dir_Step_Toward(DirStruct & dir, DirStruct const & target, DirStruct const & step);
