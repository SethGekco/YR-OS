#pragma once

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"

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

	Surface * unknown_121C = nullptr;                  // +0x121C  the radar's surface (?): asked its width and height
	DynamicVectorClass<Pixel> unknown_points_125C;     // +0x125C  the pixels waiting for a redraw
	unsigned char * unknown_1274 = nullptr;            // +0x1274  one bit per radar pixel: already queued
	bool unknown_bool_14D9 = false;                    // +0x14D9  something is queued
};
