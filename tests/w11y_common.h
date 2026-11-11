#pragma once

// What the wave 11a BuildingClass tests share (not a game function): the
// wave 10a world and an in-memory shape.

#include "w10a_world.h"

#include "graphics/shpstruct.h"

#include <cstring>

namespace W11y {

using namespace W10a;

// A shape of up to 40 frames as a loaded file has it: the header and the
// frame headers (no pixels).
struct Shape
{
	Shape(short width, short height, short count)
	{
		std::memset(Bytes, 0, sizeof(Bytes));
		Get()->Type = 0;
		Get()->Width = width;
		Get()->Height = height;
		Get()->Frames = count;
	}
	SHPStruct * Get() { return reinterpret_cast<SHPStruct *>(Bytes); }
	void Frame(int index, short left, short top, short width, short height)
	{
		SHPFrame * const frame = reinterpret_cast<SHPFrame *>(Bytes + 8) + index;
		frame->Left = left;
		frame->Top = top;
		frame->Width = width;
		frame->Height = height;
	}
	alignas(8) unsigned char Bytes[8 + 40 * 0x18];
};

inline bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

inline bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

} // namespace W11y
