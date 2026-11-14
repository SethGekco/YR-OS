#pragma once

#include "core/basicstructures.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"
#include "ui/gadgetclass.h"

class BuildingTypeClass;
class HouseClass;
class TechnoClass;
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

	// (?) The radar pixels a building of `type` covers, relative to its
	// own pixel: the entry of FoundationTypePixels for the type's
	// foundation shape (BuildingTypeClass::Shape, +0xEF0), unchecked.
	// Named by behavior; BuildingClass's radar tracking slots walk it.
	DynamicVectorClass<Point2D> * GetFoundationPixels(BuildingTypeClass const * type);

	// Marks the radar pixel `point` as needing a redraw: sets its bit and
	// queues the point, once per pixel, and flags the radar as dirty.
	// Points outside the radar surface are ignored.
	void RefreshCrd(Point2D const * point);

	// (?) Queues `cell` for a radar redraw, once (a cell already in the
	// queue is left alone), and flags the radar as dirty. Named by
	// behavior; CellClass::MarkForRedraw calls it.
	void QueueCell(CellStruct const * cell);

	// Draws the whole radar picture afresh (YRpp lists it as
	// MapClass::sub_657CE0). With a game window (Game::hWnd) every pixel
	// of the radar's surface is drawn by RedrawPixel, row by row; without
	// one the terrain picture (unknown_1220) is copied whole onto the
	// surface (slot 2, CopyFromPart, with both surfaces' own rectangles)
	// and the tracked objects are drawn over it (sub_656150).
	// TechnoClass::CreateGap and DestroyGap call it. The surfaces are
	// read unchecked in the original; without the radar's surface nothing
	// happens here.
	void sub_657CE0();

	// (?) Draws radar pixel `point` afresh; nothing without a player at
	// this computer or for a point outside the radar's surface. The
	// pixel's cell is ((b + a) / 2 + 0.5, (b - a) / 2 + 0.5), truncated,
	// with a = X / RadarSizeFactor - unknown_1490 and b = Y /
	// RadarSizeFactor + unknown_1498; its centre at the ground's height is
	// asked for the shroud (MapClass::IsLocationShrouded) and the player's
	// gap generators (MapClass::IsLocationGapCovered) - both only with a
	// game window. The first object tracked at the pixel that may be
	// shown gives the colour: under the shroud only the player's own
	// objects show; a RadarInvisible type only to its allies; an
	// Insignificant type only when it is RadarVisible or its owner's
	// country is not MultiplayPassive. The colour is the owner's Color
	// (the disguise house's for a disguised object; without a house the
	// MainShadeIndex of the "LightGrey" scheme, used as a colour), packed
	// with the Drawing shifts, and inverted while the object's
	// RadarFlashTimer is in an odd FlashFrameTime step and the object is
	// the player's. With no object to show: the terrain picture's pixel
	// (unknown_1220) at half brightness under the player's gap, black
	// under the shroud, unchanged otherwise. Then the pixel, moved by the
	// picture's corner (unknown_rect_149C), joins unknown_rect_120C.
	// Quirk kept: a pixel right of or below that rectangle widens it one
	// pixel further than the pixel. Named by behavior; sub_657CE0 calls
	// it.
	void RedrawPixel(Point2D const * point);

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

	// Slot 33 (+0x84) as RadarClass has it (YRpp's GetToolTip): hands on to
	// DisplayClass's entry, DisplayClass::GetCellToolTip.
	WideChar const * GetToolTip(unsigned id);

	// Slot 51 (+0xCC) of the map object's vtable as RadarClass and every
	// layer above it (YRpp vt_entry_CC): the cell under the view position
	// `pixel`, written to `result` and returned. The zero cell (0xB048C0)
	// when TacticalClass::ClientToCoords answers its "nowhere" coordinates
	// (0, 0, 0 at 0xB04900); otherwise TacticalClass::CoordsToCell of the
	// pixel (asked the same way whether or not ArmageddonMode is set).
	// (MERGE: a plain method of the merged map object here.)
	CellStruct * CellAtPixel(CellStruct * result, Point2D const * pixel) const;

	// The radar layer's MapCell slot (YRpp: DisplayClass::MapCell): the
	// display layer's body (0x4A9890, called by address on the same
	// object) maps `cell` for `house`; its answer normalized to a bool.
	bool MapCell(CellStruct * cell, HouseClass * house);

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

	// An object the radar shows a pixel for: the object, the pixel, and
	// the object once more (16 bytes). Equality is all four words.
	struct TrackedObject
	{
		TechnoClass * Object;   // +0x00
		Point2D Position;       // +0x04
		TechnoClass * Object2;  // +0x0C  always the same object
		bool operator==(TrackedObject const & other) const
		{
			return Object == other.Object && Position.X == other.Position.X && Position.Y == other.Position.Y
				&& Object2 == other.Object2;
		}
	};

	// (?) The tracked objects by pixel: 256 vectors, chosen by the low
	// byte of X - 5 Y. The radar holds a pointer to this, which holds the
	// pointer to the vectors. Named by behavior.
	struct TrackTable
	{
		DynamicVectorClass<TrackedObject> * Buckets = nullptr;              // +0x00  BucketCount of them (new[])
		unsigned (*BucketHashFunction)(TrackedObject const &) = nullptr;    // +0x04  TrackHash
		int BucketCount = 0;                                                // +0x08
		int BucketGrowthStep = 0;                                           // +0x0C
	};

	// (?) The table's bucket function (0x6558B0, a label the ledger does
	// not list as a function; the key arrives in ECX): the pixel's X plus
	// 251 times its Y. Named by behavior.
	static unsigned TrackHash(TrackedObject const & key);

	// The radar layer's SetVisibleRect slot (YRpp: RadarClass::
	// SetVisibleRect, 0x654490). The map layer's body (0x567230, on the
	// same object) sets the visible rectangle; then the radar's own
	// coordinates are worked out from it: with V the visible rectangle and
	// M the map's (all as 16-bit values), a = V.X + V.Y + 1 and b = M.Width
	// - V.X + V.Y, unknown_1490 = b - a, unknown_1494 = (a + V.Width - 1)
	// - (b + 1 - V.Width) (each sum cut to 16 bits); unknown_1498 starts
	// at -1 and unknown_rect_149C at (10000, 10000, 0, 0). Then every cell
	// of the map (the cell walk, reset on the global map) that is within
	// the usable area (level checked) widens that rectangle: the first
	// such cell sets unknown_1498 to its X + Y; its column is unknown_1490
	// - Y + X (two wide; -1 becomes 0 and one wide, and the last column,
	// 2 V.Width - 1, is one wide), its row Y - unknown_1498 + X.
	// Quirk kept: a column (or row) left of (or above) the rectangle moves
	// its X (or Y) there without widening it, so its far edge comes in.
	// MERGE: the map's fields and the cell walk are MapClass::Instance's,
	// the same object as this one in the executable.
	void SetVisibleRect(RectangleStruct const & rect);

	// (?) The radar's pictures made anew for the playable area. Nothing
	// while the picture's rectangle (unknown_rect_149C) has no width or no
	// height. Otherwise its corner goes to (0, 0), the terrain picture
	// (unknown_1220, deleting destructor), the pixel buffer (unknown_123C)
	// and the queued bits (unknown_1274) are freed, and the picture is
	// made anew for that rectangle (sub_6547C0, with the rectangle as
	// both its arguments and the flag set). The rectangle then takes the
	// new picture's size, and its corner is the radar's place on screen
	// (unknown_11F0, unknown_11F4) moved in by half of what the size
	// lacks of 140 x 108 (halves rounded toward zero). The radar's
	// surface (unknown_121C) is replaced by a DSurface (0x4BA5A0) of the
	// picture's size (asked height first; system memory, not video),
	// filled with 0 (slot 6), and the foundation pixels are laid out
	// afresh (sub_6563B0). Named by address.
	void sub_654650();

	// (?) Frees the radar's pictures: the surface (unknown_121C) and the
	// terrain picture (unknown_1220) through their deleting destructors,
	// the pixel buffer (unknown_123C), the tracked-object table
	// (unknown_1258: its buckets' vector deleting destructor, then its
	// block) and the queued bits (unknown_1274); each pointer is left
	// null. Named by behavior.
	void FreePictures();

	// (?) Makes the terrain picture and the pixel buffer for a rectangle
	// (1,746 bytes of the x87, YRpp has no name). A pending seam.
	RectangleStruct * sub_6547C0(RectangleStruct * result, RectangleStruct * rect, RectangleStruct * area, bool fill);

	// (?) Lays out FoundationTypePixels for the 22 foundation shapes at
	// the radar's scale (YRpp has no name): each shape's cells times
	// RadarSizeFactor plus 0.5 (at least 1 pixel for one cell, 2 for
	// more) make a diamond of pixels, listed row by row.
	void sub_6563B0();

	// (?) The radar set up afresh after the playable area changed: the
	// track table is replaced by an empty one (256 buckets, each a vector
	// growing by 10, TrackHash as its function; the old one's buckets are
	// destroyed and both blocks freed), SetVisibleRect is given the map's
	// own VisibleRect (0x87F8E4, on the global map), the pictures are made anew
	// (sub_654650), and no techno is radar-tracked any more (every
	// TechnoClass's IsRadarTracked cleared). Named by address; the
	// trigger action that resizes the playable area calls it.
	void sub_655990();

	// (?) `object` is to be shown at radar pixel (x, y). A pixel outside
	// the radar's surface is held inside it and becomes the object's
	// RadarPosition - except for a building, which is not shown then.
	// Nothing when the object is listed at that pixel already. Otherwise
	// it joins the pixel's vector: at the front when it belongs to the
	// player at this computer, else at the end (a vector that cannot grow
	// takes none); the pixel is refreshed and the radar flagged in every
	// case. The surface and the table are read unchecked in the original;
	// without either nothing happens here. Named by behavior;
	// TechnoClass::RadarTrackingStart calls it.
	void TrackObject(TechnoClass * object, int x, int y);

	// (?) The reverse: the entry of `object` at pixel (x, y) leaves its
	// vector, the pixel is refreshed and the radar flagged; nothing when
	// there is none. Named by behavior; TechnoClass::RadarTrackingStop
	// calls it.
	void UntrackObject(TechnoClass * object, int x, int y);

	// (?) Draws every tracked object's pixel afresh: the "already queued"
	// bits are cleared (one byte more than the picture's pixels over 8),
	// and for each tracked object, bucket by bucket, whose pixel is not
	// marked yet, the pixel is marked and set (the surface's slot 9) to
	// the main shade of a colour scheme: its owner's, or for a disguised
	// object (slot 49) its disguise house's (slot 52), or "LightGrey"
	// (ColorScheme::Find with one shade) without one. So of several
	// objects on one pixel the first listed gives the colour. The surface
	// and the table are read unchecked in the original; without either
	// nothing happens here. Named by address; sub_657CE0 (0x657CE0) calls
	// it.
	void sub_656150();

	// Slot 34 (+0x88) as RadarClass has it (YRpp DisplayClass::InitGUI):
	// DisplayClass's first; then the two buttons go to their places
	// (DiplomacyButtonPlace, OptionsButtonPlace) and the radar gadget
	// (RTacticalClass) to (unknown_11F0, unknown_11F4), each moved right
	// by the view's width when the sidebar is on the right
	// (GameOptionsClass::SidebarMode), told to redraw (GadgetClass's
	// MarkRedraw, called directly), the buttons drawn at that much left
	// on their surface (DrawPosition.X); the buttons' tips: 0xF2
	// "Tip:BriefingButton" in the campaign (SessionClass GameMode 0),
	// "Tip:DiplomacyButton" otherwise, and 0xF3 "Tip:OptionsButton",
	// each over its button's rectangle, in the game's tool tip manager
	// (ToolTipManager::GameInstance, not checked for null); then the
	// byte at +0x14DA is set.
	void InitGUI();

	// (?) Where the radar's two buttons go before the sidebar side is
	// taken into account (set at 0x652EDE, 0x652F22 and 0x652F3E). Named
	// by behavior.
	static Point2D DiplomacyButtonPlace; // 0xB04A00  0xB04978's
	static Point2D OptionsButtonPlace;   // 0xB048C8  0xB04910's

	// (?) Puts the radar's two buttons (0xB04978, then 0xB04910) on the
	// map's button list (`on`, slot 12) or takes them off (slot 13).
	// Named by behavior; SidebarClass::Activate calls it.
	void ListButtons(bool on);

	int unknown_11F0 = 0;                              // +0x11F0  the radar's left edge on screen (?)
	int unknown_11F4 = 0;                              // +0x11F4  the radar's top edge on screen (?)
	RectangleStruct unknown_rect_120C{};               // +0x120C  YRpp's name: the part of the radar picture drawn afresh, on the screen (?)
	Surface * unknown_1220 = nullptr;                  // +0x1220  the terrain picture (?): the pixels under the objects
	TrackTable * unknown_1258 = nullptr;               // +0x1258  the tracked objects
	Surface * unknown_121C = nullptr;                  // +0x121C  the radar's surface (?): asked its width and height
	DynamicVectorClass<CellStruct> unknown_cells_1224; // +0x1224  the cells waiting for a redraw (YRpp misnames it unknown_cells_1124)
	unsigned char * unknown_123C = nullptr;            // +0x123C  the picture's pixels, three bytes each (operator new)
	int unknown_1240 = 0;                              // +0x1240  width (?) of the radar's rectangle in its own coordinates
	int unknown_1244 = 0;                              // +0x1244  height (?) of that rectangle
	DynamicVectorClass<Pixel> unknown_points_125C;     // +0x125C  the pixels waiting for a redraw
	unsigned char * unknown_1274 = nullptr;            // +0x1274  one bit per radar pixel: already queued
	DynamicVectorClass<Point2D> FoundationTypePixels[22]; // +0x1278  YRpp's name: per foundation shape, the radar pixels it covers
	float RadarSizeFactor = 0.0f;                      // +0x1488  radar pixels per radar coordinate
	int unknown_1490 = 0;                              // +0x1490  added to a cell's X - Y for its radar column
	int unknown_1494 = 0;                              // +0x1494  the radar's height (?) in its own rows: set by SetVisibleRect
	int unknown_1498 = 0;                            // +0x1498  subtracted from a cell's X + Y for its radar row
	RectangleStruct unknown_rect_149C{};               // +0x149C  the radar picture's rectangle (?): GetCrdOnRadar clamps to its size
	bool unknown_bool_14D9 = false;                    // +0x14D9  something is queued
	bool unknown_bool_14DA = false;                    // +0x14DA  set by InitGUI
};

// The radar's gadget (RTTI RadarClass::RTacticalClass; vtable 0x7F02BC,
// 0x24 bytes): SidebarClass::Activate puts it on the button list with the
// sidebar; its Action handles clicks on the radar. The one object is at
// 0xB04A10. Named after the RTTI.
class RTacticalClass : public GadgetClass
{
public:
	// What the static initializer 0x652870 builds: GadgetClass(0, 0, 0,
	// 0, 0x9F, true) (sticky: the left press and release join the flags).
	RTacticalClass();

	// Slot 0 (the deleting destructor 0x658780): GadgetClass's.
	~RTacticalClass() override;

	// Slot 31 (+0x7C): a click on the radar (moves the view, gives orders,
	// cursors). A pending seam (1,322 bytes; it needs 0x4AAE90).
	bool Action(unsigned flags, unsigned * key, KeyModifier modifier) override;

	// The one object (0xB04A10).
	static RTacticalClass Instance;
};
