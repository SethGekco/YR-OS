#pragma once

#include "core/basicstructures.h"

// (?) The convex polygon fill the wave drawers (0x75FA90, 0x7602E0,
// 0x7609E0) use: a polygon of screen points turned into one span of
// columns a row. The executable's free functions at 0x63F080 and
// 0x63F2E0; the struct and function names are chosen by behavior (YRpp
// does not list them).

// (?) The polygon handed in: Count points, in order round the edge.
struct PolygonPointList
{
	int Count = 0;              // +0x00
	Point2D * Points = nullptr; // +0x04
};

// (?) One row of the filled polygon: its first and last column.
struct PolygonSpan
{
	int XStart = 0; // +0x00
	int XEnd = 0;   // +0x04
};

// (?) The rows of the filled polygon: Length rows from YStart. Spans is
// made (operator new) for Length + 200 rows when it is null and is then
// the caller's.
struct PolygonSpanList
{
	int Length = 0;                // +0x00
	int YStart = 0;                // +0x04
	PolygonSpan * Spans = nullptr; // +0x08
};

// (?) The rows covered by a convex polygon (a __fastcall: the polygon in
// ECX, the list in EDX). Nothing for an empty polygon, a single point or
// a polygon with no height. The top is the first point with the least Y
// (ties keep the first; the bottom likewise the first with the greatest
// Y); the run of points at the top's height either way of it gives the
// top's two ends. A flat top (the ends apart) is a row of its own; a
// pointed top is not (its row is skipped by both edges). The left edge
// is the end with the smaller X for a flat top, otherwise the one the
// cross product of the two neighbouring edges says (32-bit products).
// Rows: maxY - minY - 1, plus 1 for a flat top, from minY + 1 (minY for a
// flat top); none leaves the list as it was apart from Length. Without
// storage and none to be had, Length is 0. Each left edge's points write
// XStart (ScanPolygonEdge); the right edge's, each X less 1, write XEnd;
// both walk round from the top to the bottom point.
void ConvexPolygonSpans(PolygonPointList const * polygon, PolygonSpanList * spans);

// (?) One edge from (x1, y1) to (x2, y2) into the rows at `*edge` (a
// __fastcall: x1 in ECX, y1 in EDX): for y2 - y1 rows (less `skipFirst`,
// whose row is stepped over) the column the edge crosses each row at
// becomes XStart (`setStart` 1) or XEnd (anything else), stepped with the
// integer line walk (the error term starts at 0 going right, 1 - height
// going left); `*edge` ends past the last row written. An edge with no
// height writes nothing and leaves `*edge` alone.
void ScanPolygonEdge(int x1, int y1, int x2, int y2, int setStart, int skipFirst, PolygonSpan ** edge);
