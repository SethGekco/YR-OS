#pragma once

#include "graphics/matrix3d.h"
#include "runtime/structures.h"

// The tactical (battlefield) view: where the camera is and how leptons map
// to pixels. Names from YRpp's TacticalClass.h; only the fields the
// converted methods touch are declared. Converted from gamemd 0x6D1F10 /
// 0x6D2070 / 0x6D20E0 / 0x6D2140 / 0x6D2280.
// MERGE: the AbstractClass base (0x24 bytes) belongs to the
// 0x401000-0x5fffff conversion; the one instance is at 0x887324.
class TacticalClass
{
public:
	// The on-screen rise of a height in leptons: height * HeightToPixelFactor
	// + 0.5, plus one more pixel from 728 leptons (a cell height is 104)
	// up, truncated. A __fastcall static in the original (height in ECX).
	static int AdjustForZ(int height);

	// Turns a cell-space offset (in cells, Y down the right edge) into the
	// pixel offset of the isometric view: X = (x - y) * 30, Y = (x + y) * 15,
	// each then divided by 256 toward zero (the original adds 255 to a
	// negative sum before its arithmetic shift). Reads nothing of `this`.
	Point2D * AdjustForZShapeMove(Point2D * result, Point2D const * offset) const;

	// Leptons to pixels on the unscrolled map: x and y each contribute half
	// of 60 (horizontal) and 30 (vertical) pixels per 256 leptons, the
	// height lifts the point by AdjustForZ.
	void CoordsToScreen(Point2D * screen, CoordStruct const * coords) const;

	// CoordsToScreen less the camera position, and whether that lies within
	// 360 pixels horizontally and 180 vertically of the view.
	bool CoordsToClient(CoordStruct const * coords, Point2D * client) const;

	// `offset` (a pixel offset, Z 0) through IsoTransformMatrix, truncated.
	void ApplyMatrix_Pixel(Point2D * result, Point2D const * offset) const;

	// A view position to leptons through IsoTransformMatrix (Z 0); positions
	// right of or below the view yield OffViewCoords. Returns `result`.
	CoordStruct * ClientToCoords(CoordStruct * result, Point2D const & client) const;

	// The view's rectangle on the screen (YRpp: view_bound).
	// The tactical view the game draws through (YRpp TacticalClass::Instance).
	static TacticalClass * Instance;  // 0x887324

	static RectangleStruct view_bound;  // 0xB0CE28

	// (?) Pixels per lepton of height, a double set at start-up (sin 60
	// degrees times the pixels per lepton, per YRpp's comment). Named by
	// behavior.
	static double HeightToPixelFactor;  // 0xB0CD48

	// (?) The coordinates ClientToCoords returns for a position outside the
	// view. Named by behavior.
	static CoordStruct OffViewCoords;  // 0xB0CE08

	Point2D TacticalPos;          // +0xB0 the view's top-left on the map, in pixels
	bool Redrawing = false;       // +0xD7D set while redrawing (MapClass::RedrawSidebar sets it)
	Matrix3D IsoTransformMatrix;  // +0xDE4 pixels to leptons
};
