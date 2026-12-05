// TacticalClass::DrawOccupierLinks (wave 26, w26c18): the cells' and
// objects' occupier links drawn for debugging, on the wave 10a world.
// VERIFIES 0x6DB210
//
// Expected values by hand from the disassembly: the view at TacticalPos
// {-320, 0}; a point (X, Y, 0) in leptons lands on the view at
// ((60 X - 60 Y) / 2 / 256 + 320, (30 X + 30 Y) / 2 / 256), so cell
// (5, 5)'s centre (1408, 1408) at (320, 165), (1664, 1408) at (350, 180),
// (1408, 1664) at (290, 180) and (1920, 1408) at (380, 195). Colours in
// 5-6-5: yellow 0xFFE0, cyan 0x07FF, magenta 0xF81F.
#include "w10a_world.h"

#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "object/objectclass.h"
#include "object/pointerexpirednotification.h"
#include "tactical/tacticalclass.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace W10a;

namespace {

std::vector<std::string> Log;

std::string Box(RectangleStruct const & rect)
{
	char text[64];
	std::snprintf(text, sizeof text, "{%d,%d,%d,%d}", rect.X, rect.Y, rect.Width, rect.Height);
	return text;
}

// The surface the links go to: its fills and lines logged, with whether
// the clip is the view's.
struct LogSurface : Surface
{
	LogSurface() : Surface(640, 480) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool FillRectEx(RectangleStruct const & clip, RectangleStruct const & rect, unsigned color) override
	{
		char text[96];
		std::snprintf(text, sizeof text, "fill%s %s %X", &clip == &DSurface::ViewBounds ? "" : " other", Box(rect).c_str(),
			color);
		Log.push_back(text);
		return true;
	}
	bool DrawLineEx(RectangleStruct const * clip, Point2D const * start, Point2D const * end, unsigned color) override
	{
		char text[96];
		std::snprintf(text, sizeof text, "line%s %d,%d %d,%d %X", clip == &DSurface::ViewBounds ? "" : " other", start->X,
			start->Y, end->X, end->Y, color);
		Log.push_back(text);
		return true;
	}
};

// An object at fixed coordinates.
struct Placed : ObjectClass
{
	explicit Placed(CoordStruct where) : Where(where) {}
	AbstractType WhatAmI() const override { return AbstractType::Unit; }
	CoordStruct * GetCoords(CoordStruct * coords) const override
	{
		*coords = Where;
		return coords;
	}
	CoordStruct Where;
};

std::string Joined()
{
	std::string out;
	for (std::string const & line : Log) {
		out += line + "\n";
	}
	Log.clear();
	return out;
}

void TestLinks(World & world)
{
	TacticalClass & tactical = world.Tactical;
	LogSurface surface;
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &surface;

	// Nothing on any cell, no links: nothing drawn.
	Log.clear();
	tactical.DrawOccupierLinks();
	Check("nothing: nothing drawn", Log.empty());

	// Made in this order (the list's order): A, B, C, D. A stands on
	// (5, 5) with B next; C is on its bridge with D next.
	Placed a(CoordStruct{1664, 1408, 0});
	Placed b(CoordStruct{1408, 1408, 0});
	Placed c(CoordStruct{1408, 1664, 0});
	Placed d(CoordStruct{1920, 1408, 0});
	a.NextObject = &b;
	c.NextObject = &d;
	CellClass & cell = world.At(5, 5);
	cell.FirstObject = &a;
	cell.AltObject = &c;
	tactical.DrawOccupierLinks();
	std::string const expected =
		"fill {319,164,3,3} FFE0\n"         // the cell's point, 1 up and left
		"line 320,165 350,180 FFE0\n"       // to A
		"fill {319,104,3,3} 7FF\n"          // the bridge's point, 60 up
		"line 320,105 290,180 7FF\n"        // to C
		"line 290,180 380,195 F81F\n"       // the list from its end: C to D
		"line 350,180 320,165 F81F\n";      // A to B
	std::string const got = Joined();
	Check("links: the cell's, the bridge's, then the list's from the end", got == expected);
	if (got != expected) {
		std::printf("%s", got.c_str());
	}

	// The view moved: every point with it (the list's next point through
	// CoordsToClient as well).
	tactical.TacticalPos = Point2D{-300, 10};
	tactical.DrawOccupierLinks();
	Check("links: moved with TacticalPos", Joined() ==
		"fill {299,154,3,3} FFE0\nline 300,155 330,170 FFE0\nfill {299,94,3,3} 7FF\nline 300,95 270,170 7FF\n"
		"line 270,170 360,185 F81F\nline 330,170 300,155 F81F\n");
	tactical.TacticalPos = Point2D{-320, 0};

	// Only the bridge: no yellow; a list without links: no magenta.
	cell.FirstObject = nullptr;
	a.NextObject = nullptr;
	c.NextObject = nullptr;
	tactical.DrawOccupierLinks();
	Check("links: the bridge alone", Joined() == "fill {319,104,3,3} 7FF\nline 320,105 290,180 7FF\n");

	cell.AltObject = nullptr;
	DSurface::Temp = savedTemp;
}

} // namespace

int main()
{
	static World theWorld;
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{0, 20, 640, 400};
	theWorld.Tactical.TacticalPos = Point2D{-320, 0};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	TestLinks(theWorld);

	DSurface::ViewBounds = savedView;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w26c18_occupierlinks: all passed\n");
	return 0;
}
