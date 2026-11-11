#pragma once

#include "abstract/abstractclass.h"
#include "graphics/matrix3d.h"
#include "runtime/structures.h"

class CellClass;
class ObjectClass;

// One object drawn in the view and where (YRpp TacticalClass.h), 12 bytes.
struct TacticalSelectableStruct
{
	ObjectClass * Object = nullptr; // +0x00
	int X = 0;                      // +0x04
	int Y = 0;                      // +0x08
};

// The tactical (battlefield) view: where the camera is and how leptons map
// to pixels. Names from YRpp's TacticalClass.h; only the fields the
// converted methods touch are declared. An AbstractClass (0x24 bytes; the
// vtable 0x7F4348 has its 24 slots and one more, 0x6DBB60), 0xE18 bytes in
// all; the one instance is at 0x887324. Converted from gamemd 0x6D1F10 /
// 0x6D2070 / 0x6D20E0 / 0x6D2140 / 0x6D2280 / 0x6D2360 / 0x6D2790 /
// 0x6DA560 / 0x6DA7D0 / 0x6DBCE0 / 0x6DC450 / 0x6DC460.
//
// Not converted, AbstractClass's bodies answer: slots 5 and 6 (Load
// 0x6DBD20, Save 0x6DBE00), slot 23 (Update 0x6D2540) and the class's own
// slot 24 (0x6DBB60, not declared); the destructor (0x6DC470) is the
// compiler's.
class TacticalClass : public AbstractClass
{
public:
	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long GetClassID(ClassID * id) const override;

	// Slot 10 (+0x28): `object` has died. Every entry of TacticalSelectables
	// that shows it is cleared; when it is the building of the display's
	// placement copy, that copy is dropped (no foundation, no building, no
	// type, owner index -1). `removed` is not read.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 11 (+0x2C).
	// gamemd 0x6DC450 TacticalClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::TacticalMap; }

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x6DC460 TacticalClass::Size() const
	int Size() const override { return 0xE18; }

	// (?) ClientToCoords for a position that already includes the camera:
	// through IsoTransformMatrix (Z 0), truncated; a position right of the
	// view's width or below its height (neither edge offset added, and
	// nothing checked on the left and top) yields OffViewCoords. Returns
	// `result`. Named by behavior.
	CoordStruct * PixelToCoords(CoordStruct * result, Point2D const & pixel) const;

	// Adds `rect` (in view pixels) to Drawing::DirtyAreas, `alpha` telling
	// whether the alpha layer needs redrawing there too. A rect lying
	// within a listed area is dropped (unless it asks for alpha and the
	// area does not have it); listed areas lying within the rect leave the
	// list (unless they have alpha and the rect does not); otherwise the
	// overlapping area whose union with the rect is smallest, and smaller
	// than the two areas together, grows to that union and takes alpha
	// from either. With none of these the rect is appended (when the
	// vector takes it). Reads nothing of `this`.
	void RegisterDirtyArea(RectangleStruct rect, bool alpha);

	// Which shroud (or, with `fog`, fog) edge picture the cell at `cell`
	// takes: -1 for a cell that is not hidden at all (no picture), -2 for
	// one hidden completely, otherwise the frame for the pattern of its
	// eight neighbours that are still hidden. "Not hidden" is the cell's
	// AltFlags Mapped bit (fog: CellFlags 0x2); a cell with neither that
	// nor NoFog (fog: 0x1) is hidden completely. Reads nothing of `this`.
	char GetOcclusion(CellStruct const & cell, bool fog) const;

	// Notes `cell` as one to draw this frame, at most once per frame
	// (CellClass::VisibleFrame holds the frame of the last look) and only
	// a cell that is mapped or whose visibility changed. Nothing at all
	// while the map object's redraw mode (MapClass::RedrawBitfield, the
	// dword at 0x87F7F4) is not 0. The cell's centre is projected as
	// CoordsToScreen does, but with no rise for its height; when that lies
	// within the view (DSurface::ViewBounds widened by 30 pixels left and
	// right, from 30 above the screen's top to 15 below the view's bottom)
	// the cell joins VisibleCells (which takes 799 of its 800 entries),
	// its VisibilityChanged is cleared and Redrawing set, also when the
	// list was full.
	void RegisterCellAsVisible(CellClass * cell);

	// The objects drawn this frame and where (YRpp Unsorted.h:
	// TacticalSelectables, 500 entries at 0xB0CEC8).
	static TacticalSelectableStruct TacticalSelectables[500]; // 0xB0CEC8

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

	// The other way: leptons of height per pixel, computed by the static
	// initializer 0x6D1BF0 as [0xB0CD78] / (sin 60 degrees * 60). YRpp
	// knows it as LightningStorm::CloudHeightFactor; it is the generated
	// LightningStorm_CloudHeightFactor of game/initialvalues.h, under the
	// name of what the tactical code uses it for (?).
	static double & PixelToHeightFactor;  // 0xB0CDD8

	// (?) The height in leptons that rises `pixels` on the screen:
	// (pixels - 0.5) * PixelToHeightFactor, truncated. A __fastcall
	// static in the original (pixels in ECX). Named by behavior.
	static int HeightFromPixels(int pixels);

	// (?) The coordinates ClientToCoords returns for a position outside the
	// view. Named by behavior.
	static CoordStruct OffViewCoords;  // 0xB0CE08

	Point2D TacticalPos;          // +0xB0 the view's top-left on the map, in pixels
	int VisibleCellCount = 0;     // +0xE0
	CellClass * VisibleCells[800] = {}; // +0xE4 the cells RegisterCellAsVisible noted
	bool Redrawing = false;       // +0xD7D set while redrawing (MapClass::RedrawSidebar sets it)
	Matrix3D IsoTransformMatrix;  // +0xDE4 pixels to leptons
};
