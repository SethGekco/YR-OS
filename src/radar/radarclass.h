#pragma once

#include "core/basicstructures.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class HouseClass;
class Surface;

// The radar layer of the map object (YRpp RadarClass.h: RadarClass derives
// from DisplayClass, and RadarClass::Instance is the Map object at
// 0x87F7E8, which this tree declares as MapClass::Instance). A standalone
// class with only the fields the converted functions touch, at their
// original offsets as documentation (MERGE: make it the layer above
// DisplayClass once the Map object is declared with its full type; the
// fields then move there unchanged).
class RadarClass
{
public:
	// The Map object seen as its radar layer (MERGE: the same object as
	// MapClass::Instance).
	static RadarClass Instance; // 0x87F7E8

	// Marks the radar pixel `point` as needing a redraw: sets its bit and
	// queues the point, once per pixel, and flags the radar as dirty.
	// Points outside the radar surface are ignored.
	void RefreshCrd(Point2D const * point);

	// (?) Queues `cell` for a radar redraw, once (a cell already in the
	// queue is left alone), and flags the radar as dirty. Named by
	// behavior; CellClass::MarkForRedraw calls it.
	void QueueCell(CellStruct const * cell);

	// Draws the whole radar picture afresh (YRpp lists it as
	// MapClass::sub_657CE0). Pending (0x657CE0): its callees, the per-cell
	// radar drawing 0x655C50 and 0x656150, are not converted, so its
	// definition is the seam of runtime/pending.h; TechnoClass::CreateGap
	// and DestroyGap call it. A handler has the signature
	// void(RadarClass *).
	void sub_657CE0();

	// (?) Queues the radar pixels `cell` covers: its position in the
	// radar's own coordinates (two wide, one at either edge of the
	// playable area), clipped to the radar's rectangle, scaled by
	// RadarSizeFactor and widened by a pixel on every side. Nothing
	// without the radar's surface. Named by behavior.
	void RefreshCell(CellStruct const * cell);

	// Where `coords` falls on the radar, in radar pixels: the column is
	// ((unknown_1490 << 8) - Y + X) and the row (Y - (unknown_1498 << 8)
	// + X), each times RadarSizeFactor / 256 and truncated. With `clamp`
	// the point is held inside unknown_rect_149C's width and height
	// (0 .. size - 1). Returns `result`.
	Point2D * GetCrdOnRadar(Point2D * result, CoordStruct const * coords, bool clamp) const;

	// Slot 37 of the map object's vtable as RadarClass and every layer
	// above it (PowerClass, SidebarClass, TabClass, ScrollClass,
	// MouseClass) have it: hands on to DisplayClass's body and answers
	// whether it changed the cell. (MERGE: the same object as
	// DisplayClass::Instance, which the call goes to here.)
	bool RevealFogShroud(CellStruct const * cell, HouseClass * house, bool increase);

	// A queued pixel: a Point2D with the equality the vector's search
	// needs (MERGE: Point2D has no operator== in the shared structure
	// headers, which are not this range's; with one, the vector below is
	// YRpp's DynamicVectorClass<Point2D>).
	struct Pixel : Point2D
	{
		Pixel() = default;
		Pixel(Point2D const & point) : Point2D(point) {}
		bool operator==(Pixel const & other) const { return X == other.X && Y == other.Y; }
	};

	// (?) The radar pixel of cell `cell` as a 1 x 1 rectangle, in the
	// surface's coordinates: column (unknown_1490 - Y + X) and row (X + Y
	// - unknown_1498), each times RadarSizeFactor plus the picture's
	// corner (unknown_rect_149C), truncated. Named by behavior;
	// RadarEventClass asks it where an event is.
	// Quirk kept: a column that lands exactly one left of the picture's
	// left edge is moved onto the edge.
	RectangleStruct * GetCellRect(RectangleStruct * result, CellStruct const * cell) const;

	Surface * unknown_121C = nullptr;                  // +0x121C  the radar's surface (?): asked its width and height
	DynamicVectorClass<CellStruct> unknown_cells_1224; // +0x1224  the cells waiting for a redraw (YRpp misnames it unknown_cells_1124)
	int unknown_1240 = 0;                              // +0x1240  width (?) of the radar's rectangle in its own coordinates
	int unknown_1244 = 0;                              // +0x1244  height (?) of that rectangle
	DynamicVectorClass<Pixel> unknown_points_125C;     // +0x125C  the pixels waiting for a redraw
	unsigned char * unknown_1274 = nullptr;            // +0x1274  one bit per radar pixel: already queued
	float RadarSizeFactor = 0.0f;                      // +0x1488  radar pixels per radar coordinate
	int unknown_1490 = 0;                              // +0x1490  added to a cell's X - Y for its radar column
	int unknown_1498 = 0;                              // +0x1498  subtracted from a cell's X + Y for its radar row
	RectangleStruct unknown_rect_149C{};               // +0x149C  the radar picture's rectangle (?): GetCrdOnRadar clamps to its size
	bool unknown_bool_14D9 = false;                    // +0x14D9  something is queued
};
