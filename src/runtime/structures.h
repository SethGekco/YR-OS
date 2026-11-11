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
Point2D operator-(Point2D const & left, Point2D const & right);

// (?) Whether two positions have the same X and Y: the one out-of-line copy
// of that comparison in the executable, a member function that reads the
// first two ints of each side. Its callers hand it coordinates (a
// CoordStruct's X and Y; the height that follows is not looked at). Named
// by behavior.
bool SameXY(CoordStruct const & left, CoordStruct const & right);
