#pragma once

#include "audio/audiocontroller.h"
#include "core/basicstructures.h"
#include "display/displayclass.h"
#include "runtime/structures.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"
#include "ui/gadgetclass.h"

class BuildingTypeClass;
struct IStream;
class HouseClass;
class TechnoClass;
class Surface;
struct SHPStruct;

// The radar layer of the map object (YRpp RadarClass.h): the layer above
// DisplayClass, below PowerClass. Only the fields the converted functions
// touch are declared, at their original offsets as documentation.
class RadarClass : public DisplayClass
{
public:
	// The one map object (MouseClass::Instance, map/mouseclass.h) seen as
	// its radar layer.
	static RadarClass & Instance; // 0x87F7E8

	// The radar layer built (0x652960; its DisplayClass part first, by the
	// base's own constructor, 0x4A8730, not converted). The fields keep
	// their defaults (0, empty vectors growing by 10, null pointers, zero
	// rectangles) except: unknown_int_148C 1, unknown_int_14D4 -1 (no
	// voice), the step timer started now on the system clock
	// (SystemTimer::GetTime) with nothing left, the queued pixels growing
	// by 500, and a new empty track table (256 buckets growing by 10,
	// TrackHash; NewTrackTable's table, made in line here). Wave 19b: the
	// one map object (MouseClass::Instance) runs it through the implicit
	// constructors of the layers above (PowerClass .. MouseClass), so no
	// generated initializer is involved.
	RadarClass();

	// The radar layer taken down (0x652C00; its deleting form 0x6587A0,
	// slot 4 of the vtable 0x7F0344, runs the same body in line and then
	// frees the object for bit 0 of its flag): the sound handle (+0x14C0,
	// AudioController's destructor), the pictures freed (FreePictures:
	// both surfaces, the pixel buffer, the track table, the queued bits),
	// the 22 FoundationTypePixels vectors, the queued pixels (+0x125C)
	// and the queued cells (+0x1224) destroyed, then the map layer's
	// destructor (MapClass::~MapClass, 0x5652C0; DisplayClass has no body
	// of its own). The layers above (PowerClass .. MouseClass) end in it.
	~RadarClass();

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
	// whether it changed the cell.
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
	// the object once more (16 bytes; the executable's
	// HashObject<RadarTrackingStruct, TechnoClass *>). Equality is the
	// first three words, as the vectors' comparisons (0x658910, 0x658AA0,
	// 0x658C20) have it: the second object is not compared.
	struct TrackedObject
	{
		TechnoClass * Object;   // +0x00
		Point2D Position;       // +0x04
		TechnoClass * Object2;  // +0x0C  always the same object
		bool operator==(TrackedObject const & other) const
		{
			return Object == other.Object && Position.X == other.Position.X && Position.Y == other.Position.Y;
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
	// The map's fields and the cell walk are this object's; the
	// iterator's reset goes to MapClass::Instance (0x87F7E8) by address.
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

	// (?) Draws the terrain picture (unknown_1220) for `area` of the
	// radar's rectangle `rect` (YRpp has no name). With `fill`, an empty
	// `area` becomes `rect`. The pixel buffer (unknown_123C, three bytes
	// a pixel, `rect`'s size kept in unknown_1240 / unknown_1244) is made
	// and cleared when there is none; with `fill` the cells are laid into
	// it (sub_654EA0). Without a picture one is made: a BSurface of 140
	// wide and the height the same scale gives (140 / width, a float),
	// or, when that is 108 or more, of 108 high at 108 / height; the scale
	// becomes RadarSizeFactor and the picture is filled with 0. Each
	// picture pixel the area covers (its edges times the scale, truncated,
	// one more on the far side, within the picture) is the mean of the
	// buffer pixels under it, weighted by how much of each it covers (the
	// x87 sums at double precision), plus 0.5 per component, truncated, at
	// most 255, packed with the Drawing shifts. Then the queued bits
	// (unknown_1274) are made and cleared when there are none. Returns
	// `result`: the picture pixels drawn.
	RectangleStruct * sub_6547C0(RectangleStruct * result, RectangleStruct * rect, RectangleStruct * area, bool fill);

	// (?) Lays the cells of `area` (in the radar's own coordinates) into
	// the pixel buffer: every cell of the map (the cell walk) on or below
	// the radar's first row (X + Y at least unknown_1498) gets its two
	// colours (CellClass 0x47C060: left and right half) at its column,
	// X - Y - (2 VisibleRect.X - MapRect.Width + 1), and row, Y -
	// unknown_1498 + X; a cell whose left half is just outside the area
	// gives its right colour alone, one at the area's last column its left
	// colour alone. The buffer is indexed by `rect`'s width. Named by
	// address; sub_6547C0 calls it.
	void sub_654EA0(RectangleStruct const * rect, RectangleStruct const * area);

	// (?) The queued cells (unknown_cells_1224) laid into the pixel buffer
	// and the picture, from the last to the first, then the queue cleared.
	// A cell outside the usable area (level checked) is passed over. Its
	// column is unknown_1490 - Y + X and its row Y - unknown_1498 + X, two
	// pixels wide (-1 becomes 0 and one wide; the last column, 2 times the
	// map's VisibleRect.Width - 1, one wide), cut to the buffer's size
	// (unknown_1240 x unknown_1244). Its two colours (CellClass 0x47C060)
	// go at its place: both, or the first alone when one pixel is left;
	// at column 0 one pixel wide the second goes one pixel to the right
	// (quirk kept: for a column of -1 that is the cell's own pixel plus
	// one). Each such pixel is drawn into the picture (sub_6547C0, the
	// whole buffer and the cell's pixels, not filled) and what it drew is
	// gathered (Drawing::Union's arithmetic, inlined) into
	// unknown_rect_1248. The usable area and VisibleRect are this
	// object's, the cell is looked up on MapClass::Instance (0x87F7E8) by
	// address. Named by behavior.
	void DrawQueuedCells();

	// (?) The kill board in the radar's place, while the sidebar is shown:
	// frame 0x20 of AnimationShape (the radar's convert, brightness 1000)
	// at (unknown_11E4, unknown_11EC); TXT_NAME_COLON at (unknown_11F0,
	// unknown_11F4 + 2) and TXT_KILLS_COLON ending at the picture's right
	// edge less 2, both in Grey (style 0x19, 0x219); a line in SIDEBAR.PAL's
	// colour 14 from unknown_11F0 to unknown_11F0 + unknown_11F8 - 1 at
	// unknown_11F4 + 9; then, from unknown_11F4 + 13 down by 9, every house
	// of a multiplayer country (HouseTypeClass::Multiplay): its UIName (a
	// row of underscores when empty; past 18 characters cut to 18 and a
	// full stop) and the units and buildings it killed of the first 20
	// houses ("%2d", ending at the right edge less 2), in Grey (style 0x19)
	// once defeated, else in its colour scheme (style 0x4019). Everything on
	// the sidebar surface within its whole rectangle. Named by behavior.
	void DrawKillBoard();

	// (?) Row `row` (0 to 7) of the diplomacy dialog `dialog` filled from
	// `house`. For a house of a multiplayer country
	// (HouseTypeClass::Multiplay): its UIName as the text (owner-draw
	// message 0x4B2) of the row's name control (0x411 + row) in its colour
	// (message 0x498 with the RGB of the scheme's base colour, an HSV:
	// LightGrey for HouseClass::Observer, Grey once defeated, else its own
	// scheme); the row's flag (column E, GDlgSupp::SideIcon of its type's
	// index; the observer's flag for the Observer, the first picture still
	// asked for); the row's alliance check box (0x6CF + row - 1, none in
	// row 0): disabled for a multiplayer observer, hidden once the house is
	// defeated, else checked when the player is allied with the house, then
	// sent whether the house is allied with the player
	// (OwnerDraw::SendFlag4E6); the row's second check box (0x6D6, 0x6D7,
	// 0x6D8, 0x6D9, 0x6E2, 0x6E3, 0x6E4 for rows 1 to 7; id -1 asked for in
	// row 0): hidden for a house whose player left (IsGiverUpper), else
	// checked and disabled for a multiplayer observer; and the units and
	// buildings it killed of the first 20 houses ("%d") on the kills
	// control (0x419 + row) in the same colour. Otherwise (no house, or not
	// a multiplayer country) both texts are emptied. `this` is not read
	// (a __thiscall with three arguments on the stack). Named by behavior.
	void Refresh_Diplomacy_Row(void * dialog, int row, HouseClass * house);

	// (?) The diplomacy dialog `dialog` filled anew: each house of
	// HouseClass's list (its count read once) on the row of its index
	// (Refresh_Diplomacy_Row), the player's (IsControlledByCurrentPlayer,
	// the last such) and every one not of a MultiplayPassive country;
	// then the player's house is moved to row 0: row 0 shows it and its row
	// shows the first house. HouseClass::AcceptDefeat calls it for the
	// diplomacy dialog on top. Named by behavior.
	void Refresh_Diplomacy_Dialog(void * dialog);

	// (?) The sidebar movie's turn in the radar (Game::InGameMovies, the
	// count taken at the start): with movies and the movie not running
	// (unknown_bool_14BD clear) the announcer is asked whether it is busy
	// (VoxClass::IsBusy, the answer dropped); once the radar's art is set
	// (unknown_bool_14DA) and the movie not running, frame 0x20 of
	// AnimationShape is drawn (as DrawKillBoard does) and the whole radar
	// (its corner, the sidebar's width 0xA8, 0x6E high) is to be drawn
	// afresh (unknown_rect_120C). With movies: the first one draws its next
	// frame (slot 1; one drawn redraws the whole radar as well), is asked
	// whether it has played out (slot 5) and gives its State as the pause
	// wanted; an empty first entry counts as played out. A played-out
	// movie leaves the list and is deleted; with more to come
	// RulesClass::MovieOn plays on the radar's sound handle and the switch
	// animation starts (state 4, frame 0x19). unknown_bool_14D9 is
	// cleared. With none left: state 5, the mode put off comes back
	// (SetMode(unknown_14B4, false)), the audio held for the movie is let
	// go, MovieOff plays, the detail level's normal minimum frame rate is
	// set again, unknown_bool_14D9 is set and no pause is wanted. The
	// movie runs on (unknown_bool_14BD) unless it played out; the game is
	// paused (ScenarioClass::PauseFor(0)) or the pause ended when the
	// pause wanted differs from unknown_bool_14BC, which follows it. The
	// debug-log lines (0x4068E0) are not kept. Named by behavior.
	void UpdateMovie();

	// (?) The radar picture's turn (RadarClass::Draw's). The view box
	// (unknown_rect_14DC) is worked out afresh: the cell at the middle of
	// the tactical view (DSurface::ViewBounds; TacticalClass::CoordsToCell,
	// then the map's cell there) gives the column unknown_1490 - Y + X and
	// the row Y - unknown_1498 + X, which times RadarSizeFactor plus the
	// picture's corner (unknown_rect_149C), truncated, is the box's middle
	// (a column one left of the picture moves one right); the box is the
	// view's width times 2 over 60 / RadarSizeFactor, plus 1, and its
	// height times 2 over 30 / RadarSizeFactor (as a float), both
	// truncated, its corner the middle less the width over 60 / factor and
	// half of the doubled height over the float, kept within the picture.
	// With the art set (unknown_bool_14DA) the box counts as drawn
	// already (unknown_rect_14EC). Nothing more unless a redraw is asked
	// (unknown_bool_14D9), the box moved, radar events are on, pixels or
	// cells are queued or a beacon shows (BeaconManagerClass::IsRadarBeaconShown).
	// Then, the radar open in mode 1 (state 1) clearing the request: the
	// queued cells are laid in (DrawQueuedCells); a moved box's old
	// border is queued for a redraw (RefreshCrd, its rows first, then its
	// columns); the picture's part the cells drew is copied onto the
	// radar's surface (slot 2, not transparent), joins unknown_rect_120C
	// on the screen (Drawing::Union's arithmetic, in line) and has every
	// pixel drawn afresh (RedrawPixel, column by column), and is
	// forgotten; the queued pixels are drawn afresh from the last and
	// the queue emptied; the radar events drawn; the beacons drawn
	// (BeaconManagerClass::DrawRadar). Open in mode 1 the radar
	// goes on screen: with the art set unknown_rect_120C is the whole
	// picture and frame 0x20 of AnimationShape is drawn as DrawKillBoard
	// does; the part in unknown_rect_120C is copied from the radar's
	// surface to the sidebar (slot 2), and the view box and a frame one
	// pixel round the picture are drawn in unknown_1208 (slot 22); a
	// moved box joins the old box and unknown_rect_120C into
	// unknown_rect_120C (Drawing::Union's arithmetic twice). The box is
	// then the one drawn and finished radar events go. Always, the queued
	// bits (unknown_1274) are cleared, and unless the radar is open in
	// mode 1 unknown_rect_120C gets back its value from the start. Named
	// by behavior.
	void DrawPicture();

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

	// (?) The radar set up again after a saved game is read: the picture,
	// pixel, table and bit pointers (unknown_121C, unknown_1220,
	// unknown_123C, unknown_1258, unknown_1274) forgotten without freeing
	// (they are the saved game's stale words), a new empty track table
	// made as sub_655990 makes one (each bucket growing by 10),
	// SetVisibleRect given the map's VisibleRect, the pictures made anew
	// (sub_654650), no techno radar-tracked any more; a radar shown in
	// mode 3 is set to 5 and given the mode it was going to
	// (SetMode(unknown_14B4, false)), and the detail level's minimum frame
	// rate is the rules' DetailMinFrameRateNormal again. Named by
	// behavior; ScenarioClass::Post_Load_Game calls it on the global map.
	void Init_For_Load();

	// (?) A new empty track table as Init_For_Load makes one (256
	// buckets, each a vector growing by 10, TrackHash as its function)
	// becomes unknown_1258; null when the table's block cannot be had. The
	// table held before is not freed. Named by behavior; the scenario's
	// map reading (0x599650) calls it.
	void NewTrackTable();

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

	// Slot 8 (+0x20) as RadarClass has it (YRpp GScreenClass::Init_IO;
	// PowerClass's entry is the same body): DisplayClass's first (0x4A8930,
	// DisplayClass::Init_IO); then, outside Armageddon mode, the two
	// buttons are set up: the diplomacy button (0xB04978) as id 0xF2 and
	// the options button (0xB04910) as 0xF3, each on the sidebar surface
	// (UseSidebarSurface), drawn through FileSystem::SIDEBAR_PAL, off, not
	// a toggle, flags 5 (left press and release), at its place
	// (DiplomacyButtonPlace, OptionsButtonPlace), showing its shape
	// (DiplomacyButtonShape, OptionsButtonShape; ShapeButtonClass::
	// SetShape with no size of its own, called directly) and told to
	// redraw (GadgetClass's MarkRedraw, called directly).
	void Init_IO();

	// (?) The two buttons' shapes Init_IO hands them. Named by behavior.
	static SHPStruct * DiplomacyButtonShape; // 0xB048E0
	static SHPStruct * OptionsButtonShape;   // 0xB048AC

	// (?) Where the radar's two buttons go before the sidebar side is
	// taken into account (set at 0x652EDE, 0x652F22 and 0x652F3E). Named
	// by behavior.
	static Point2D DiplomacyButtonPlace; // 0xB04A00  0xB04978's
	static Point2D OptionsButtonPlace;   // 0xB048C8  0xB04910's

	// (?) Puts the radar's two buttons (0xB04978, then 0xB04910) on the
	// map's button list (`on`, slot 12) or takes them off (slot 13).
	// Named by behavior; SidebarClass::Activate calls it.
	void ListButtons(bool on);

	// (?) What screen point `point` on the radar shows: the last tracked
	// object listed at that picture pixel (point less the picture's
	// corner, unknown_rect_149C), written to `object` (null for none), and
	// the cell: the object's (slot 19, GetDestination with no docker, each
	// coordinate / 256) or, without one, the pixel's cell as RedrawPixel
	// works it out. Named by behavior; RTacticalClass::Action calls it.
	void CellAtRadarPoint(Point2D const * point, CellStruct * cell, TechnoClass ** object) const;

	// Slot 16 (+0x40; YRpp GScreenClass::Draw) as RadarClass has it.
	// Nothing in Armageddon mode (both redraw flags cleared). Otherwise
	// `full` sets unknown_bool_14DA, which sets unknown_bool_14D9; with
	// that set the top piece (OwnerDraw::SideTopPieceShape, frame 0, at
	// unknown_11E4, unknown_11E8) and the diplomacy and options buttons
	// are drawn. While the radar is opening or closing (unknown_14AC
	// neither 0 nor 1; 2 is closing) the animation steps every 4 system ticks (unknown_timer_1500):
	// unknown_14FC counts up to 0x20 (on, unknown_bool_14DA set) or down to
	// 0 (off), the sound stopped at either end; while it is not on, the
	// frame unknown_14FC of AnimationShape is drawn (a step or
	// unknown_bool_14D9) and becomes the redrawn rectangle. Then the radar
	// events update and the picture is drawn (DrawPicture); while on,
	// mode 2 draws the kill board, mode 3 updates the movie, modes other
	// than 1 to 4 draw frame 0 (each once per unknown_bool_14D9, cleared).
	// unknown_bool_14DA draws the repair and sell buttons and is cleared;
	// a button drawn (IsDrawn) joins unknown_rect_120C and sets
	// SidebarClass::ActiveStripChanged. PowerClass::Draw calls it.
	void Draw(bool full);

	// (?) A lone ret 8 placed after Draw's jump table (0x653750; the ledger
	// has no function there): two stack words taken and nothing done.
	// Nothing calls it (wave 25b). Named by behavior.
	static void DoNothing(int first, int second);

	// Slot 10 (+0x28; YRpp GScreenClass::Update) as RadarClass has it: the
	// display layer's update (0x4A9700) first; the default cursor shown
	// (UpdateCursor(0, false)) while the mouse is over the diplomacy or
	// the options button (their places shifted right by the view's width
	// when the sidebar is on the right, GameOptionsClass::SidebarMode).
	// Key 0x80F2 (the diplomacy button) asks for special dialog 9 in a
	// skirmish (GameMode 0) or in a game of mode 3 or 4 whose
	// MPGameModeClass answers slots 2 and 1 true, else 8; key 0x80F3 (the
	// options button) for dialog 1. While an in-game movie is listed
	// (Game::InGameMovies) and the radar shows neither mode 3 nor 4, the
	// mode shown is put off (unknown_14B4) for mode 4 (SetMode(4, false))
	// and the transmission starts over (unknown_14B8 0). In mode 4 the
	// transmission goes on (UpdateTransmission); otherwise the voices are
	// let speak again (VoxClass::Enable) unless the chrono screen effect
	// is on. PowerClass::Update calls it.
	void Update(int const & key, Point2D const & mouse);

	// (?) A step of the incoming transmission that leads into an in-game
	// movie on the radar (mode 4), by unknown_14B8: 0, the voice queues
	// cleared, the transmission's voice (unknown_int_14D4,
	// EVA_IncomingTransmission) asked for (VoxClass::PlayIndex(voice, 0,
	// 3)), the voices disabled and the stage 1; 1, once that voice is idle
	// the music fades out (AudioStream::FadeOutAll, with a movie listed)
	// and the stage is 2; 2, with a movie listed nothing until the streams
	// settled (AudioStream::AllSettled), then the voices enabled again and
	// the audio held for the movie (Game::HoldAudioForMovie); then the
	// radar shows mode 3 (SetMode(3, false)), its looping sound ends,
	// RulesClass::MovieOn plays into its sound handle (unknown_14C0) and
	// the minimum frame rate becomes DetailMinFrameRateMovie. Any other
	// stage does nothing. Named by behavior.
	void UpdateTransmission();

	// Slot 30 (+0x78; YRpp Load) as RadarClass has it (SidebarClass's
	// calls it): the display layer's Load (0x4AE6F0) first, then from
	// `stream` the count of the pixels waiting for a redraw; the sound
	// handle made anew (AudioController's constructor) and that vector
	// made empty (growth 10) and refilled with the pixels read (8 bytes
	// each); the count of the cells waiting for a redraw, that vector made
	// empty and refilled (4 bytes each); the 22 FoundationTypePixels
	// vectors made empty; then the mode shown (unknown_14B0), the state
	// (unknown_14AC), the mode put off (unknown_14B4) and the
	// transmission's stage (unknown_14B8); the sound handle made anew
	// again; 0. The first failed read is answered at once (a negative
	// HRESULT). The vectors are constructed over the words they hold, so
	// the storage they had is dropped, not freed (FIX
	// RadarLoadVectorLeak frees it).
	long Load(IStream * stream);

	// Slot 31 (+0x7C; YRpp Save) as RadarClass has it: the display
	// layer's Save (0x4AE720) first, then what Load reads, in its order
	// (the counts and the vectors' items, the four words). The first
	// failure is answered at once; otherwise 0.
	long Save(IStream * stream);

	// Slot 28 (+0x70; YRpp CreateEmptyMap) as RadarClass has it: the map
	// layer's (MapClass::CreateEmptyMap, 0x565C10) with the same
	// arguments, nothing else.
	void CreateEmptyMap(RectangleStruct const & rect, bool reuse, char level, bool unknown);

	// (?) Opens (`on`) or closes the radar. Opening only happens from
	// state 0 or 2 (unknown_14AC): the state becomes 3, the sound handle's
	// looping sound is ended, and with `sound` RulesClass::RadarOn plays.
	// Closing ends the looping sound, sets state 2 and with `sound` plays
	// RadarOff. The debug-log lines (0x4068E0) are not kept.
	void Activate(bool on, bool sound);

	// (?) Shows `mode` (unknown_14B0): an observer who has lost a
	// multiplayer game always gets mode 1. While mode 3, or mode 4 with
	// anything but 3 asked, is showing and the state (unknown_14AC) is not
	// 5, the mode is only kept in unknown_14B4 for later. Mode 0 closes
	// the radar (the sound only when leaving mode 1); mode 1 opens or
	// closes it after IsAvailableNow, with `sound`, unless the radar is
	// open (state 1 or 5) and available, which starts the switch animation
	// (state 4, frame 0x19); mode 4 is only taken; any other mode opens
	// a closed radar silently or starts the switch animation.
	void SetMode(int mode, bool sound);

	// (?) IsAvailableNow (+0x14D8).
	bool IsAvailable() const;

	// (?) Takes a new availability: a change sets IsAvailableNow, then in
	// mode 1 opens or closes the radar with sound, in any other mode asks
	// for mode 1 with sound. The debug-log line is not kept.
	void SetAvailable(bool available);

	// (?) Whether mode 2 is showing on an open radar (unknown_14B0 2,
	// unknown_14AC 1). TechnoClass's house count changes (0x702D40,
	// 0x703230) redraw it then.
	bool IsShowingMode2() const;

	// (?) Asks for a redraw: unknown_bool_14D9 set, and unknown_bool_14DA
	// too when `full` (an earlier full request stays).
	void QueueRedraw(bool full);

	// Slot 5 (+0x14; YRpp GScreenClass::One_Time) as RadarClass has it
	// (PowerClass's entry, 0x63F7B0, jumps here): the radar's places set
	// first (unknown_11E4 0, unknown_11E8 0x10, unknown_11EC 0x30,
	// unknown_11F4 0x31, the sizes unknown_11F8 and unknown_1200 0x8C,
	// unknown_11FC and unknown_1204 0x6C), then DisplayClass's One_Time;
	// the radar's gadget (RTacticalClass::Instance) takes unknown_11F4 as
	// its Y, unknown_1200 x unknown_1204 as its size and flags 0xDF; the
	// voice "EVA_IncomingTransmission" is looked up (VoxClass::FindIndex)
	// into unknown_int_14D4. The debug-log line (0x4068E0) is not kept.
	void One_Time();

	// Slot 7 (+0x1C; YRpp GScreenClass::Init_Clear) as RadarClass has it:
	// DisplayClass's first; then the state and the mode (unknown_14AC,
	// unknown_14B0), the bytes at +0x14BC and +0x14BD, the animation's
	// frame (unknown_14FC) and IsAvailableNow cleared, a redraw queued
	// (unknown_bool_14D9 set) and both redraw queues emptied (the cells,
	// then the pixels: slot 3, Clear). The two debug-log lines (0x4068E0)
	// are not kept. PowerClass::Init_Clear calls it.
	void Init_Clear();

	// Slot 50 (+0xC8; YRpp DisposeOfArt) as RadarClass has it: the two
	// buttons' shapes freed when they are the radar's own
	// (DiplomacyButtonShapeOwned, OptionsButtonShapeOwned, each cleared
	// then) and forgotten either way. Reads nothing of `this`.
	void DisposeOfArt();

	// Slot 53 (+0xD4; YRpp Init_For_House) as RadarClass has it: the
	// radar's art for the player's side. All the map object's art goes
	// first (slot 50 of the map object: TabClass::DisposeOfArt and the
	// layers below). For the Allied side (ScenarioClass PlayerSideIndex 0)
	// unknown_11F0 is (168 - 0x90) / 2 + 4 (the sidebar's width, 0x7F5BF8)
	// and the buttons go 0xB and 0x53 right of unknown_11E4 and 4 below
	// unknown_11E8; for the others (168 - 0x91) / 2 + 5, 0xE, 0x56 and 5
	// (both answer 16 for the edge). The radar's gadget takes unknown_11F0
	// as its X. DIPLOBTN.SHP and OPTBTN.SHP are read whole
	// (FileSystem::LoadWholeFileEx, whether each block is the radar's own
	// into its flag), their sizes go to DiplomacyButtonSize and
	// OptionsButtonSize, the opening animation is the command bar art's
	// (TabClass::unknown_B0FA68) and unknown_1208 the counter's text colour
	// (TabClass::unknown_B0FA1C) packed with the Drawing shifts. The
	// debug-log line (0x4068E0) is not kept.
	// The shapes' sizes are read unchecked, as in the original (a fault
	// for a missing file).
	void Init_For_House();

	// (?) What Init_For_House and DisposeOfArt keep: whether each button
	// shape is the radar's own block (0xB048F9, 0xB048F8), the shapes'
	// sizes (0xB04A08, 0xB048D0) and the radar's opening animation
	// (0xB04A38, the shape Draw steps through). Named by behavior.
	static bool DiplomacyButtonShapeOwned; // 0xB048F9
	static bool OptionsButtonShapeOwned;   // 0xB048F8
	static Point2D DiplomacyButtonSize;    // 0xB04A08
	static Point2D OptionsButtonSize;      // 0xB048D0
	static void * AnimationShape;          // 0xB04A38

	// (?) Slot 52 (+0xD0; YRpp vt_entry_D0) as RadarClass and every layer
	// above it have it: the tactical view centred on `coords`
	// (TacticalClass::SetTacticalPosition; the view not checked for null).
	// Named by behavior.
	void CenterView(CoordStruct const * coords);

	// (?) Wave 26 (batch B04): small members no caller reaches, each named
	// by behavior.
	// The radar closed: unknown_14AC 4, the opening animation's frame
	// (unknown_14FC) 25.
	void Set_Closed();
	// The cell within the usable area, the level checked (the map layer's
	// IsWithinUsableArea, 0x578460, on this object).
	bool Is_Cell_Usable(CellStruct const * cell) const;
	// The cell's rectangle in the radar's own coordinates, unscaled: the
	// column unknown_1490 - Y + X, two wide; -1 becomes 0 and one wide, and
	// the last column (2 VisibleRect.Width - 1) is one wide; the row
	// Y - unknown_1498 + X, one high. Returns `result`.
	RectangleStruct * Get_Cell_Radar_Rect(RectangleStruct * result, CellStruct const * cell) const;
	// The other way: the cell under radar pixel `pixel`. With a the
	// pixel's X / RadarSizeFactor - unknown_1490 and b its Y /
	// RadarSizeFactor + unknown_1498 (x87, round toward zero), the cell's X
	// is (a + b) * 0.5 + 0.5 and its Y (b - a) * 0.5 + 0.5, each truncated
	// (_ftol) and cut to 16 bits. Returns `result`.
	CellStruct * Pixel_To_Cell(CellStruct * result, Point2D const * pixel) const;
	// A point's X plus 251 times its Y (the key in ECX), as TrackHash does
	// with a tracked object's pixel.
	static unsigned PointHash(Point2D const & key);
	// unknown_14AC is 1 (the radar open).
	bool Is_Open() const;
	// The radar takes clicks: unknown_14B0 (the mode shown) and
	// unknown_14AC both 1.
	bool Is_Clickable() const;
	// The radar shows the movie: mode 3 with unknown_14AC 1.
	bool Is_Showing_Movie() const;

	int unknown_11E4 = 0;                            // +0x11E4  (YRpp: DisplayClass's padding_11E4) the radar's left edge (?): 0
	int unknown_11E8 = 0;                              // +0x11E8  the radar's top edge (?): 0x10
	int unknown_11EC = 0;                              // +0x11EC  0x30 (?)
	int unknown_11F0 = 0;                              // +0x11F0  the radar's left edge on screen (?)
	int unknown_11F4 = 0;                              // +0x11F4  the radar's top edge on screen (?)
	int unknown_11F8 = 0;                              // +0x11F8  the picture's width (?): 0x8C
	int unknown_11FC = 0;                              // +0x11FC  the picture's height (?): 0x6C
	int unknown_1200 = 0;                              // +0x1200  the radar gadget's width: 0x8C
	int unknown_1204 = 0;                              // +0x1204  the radar gadget's height: 0x6C
	unsigned unknown_1208 = 0;                         // +0x1208  a packed colour: the counter's text colour
	RectangleStruct unknown_rect_120C{};               // +0x120C  YRpp's name: the part of the radar picture drawn afresh, on the screen (?)
	Surface * unknown_121C = nullptr;                  // +0x121C  the radar's surface (?): asked its width and height
	Surface * unknown_1220 = nullptr;                  // +0x1220  the terrain picture (?): the pixels under the objects
	DynamicVectorClass<CellStruct> unknown_cells_1224; // +0x1224  the cells waiting for a redraw (YRpp misnames it unknown_cells_1124)
	unsigned char * unknown_123C = nullptr;            // +0x123C  the picture's pixels, three bytes each (operator new)
	int unknown_1240 = 0;                              // +0x1240  width (?) of the radar's rectangle in its own coordinates
	int unknown_1244 = 0;                              // +0x1244  height (?) of that rectangle
	RectangleStruct unknown_rect_1248{};               // +0x1248  (YRpp: unknown_1248 .. unknown_1254) the picture pixels the queued cells last drew (DrawQueuedCells)
	TrackTable * unknown_1258 = nullptr;               // +0x1258  the tracked objects
	DynamicVectorClass<Pixel> unknown_points_125C;     // +0x125C  the pixels waiting for a redraw
	unsigned char * unknown_1274 = nullptr;            // +0x1274  one bit per radar pixel: already queued
	DynamicVectorClass<Point2D> FoundationTypePixels[22]; // +0x1278  YRpp's name: per foundation shape, the radar pixels it covers
	float RadarSizeFactor = 0.0f;                      // +0x1488  radar pixels per radar coordinate
	int unknown_int_148C = 0;                          // +0x148C  YRpp's name; 1 from the constructor, read by nothing converted
	int unknown_1490 = 0;                              // +0x1490  added to a cell's X - Y for its radar column
	int unknown_1494 = 0;                              // +0x1494  the radar's height (?) in its own rows: set by SetVisibleRect
	int unknown_1498 = 0;                            // +0x1498  subtracted from a cell's X + Y for its radar row
	RectangleStruct unknown_rect_149C{};               // +0x149C  the radar picture's rectangle (?): GetCrdOnRadar clamps to its size
	int unknown_14AC = 0;                              // +0x14AC  YRpp's name; the radar takes clicks only while it and unknown_14B0 are 1
	int unknown_14B0 = 0;                              // +0x14B0  YRpp's name: the mode shown (SetMode)
	int unknown_14B4 = 0;                              // +0x14B4  YRpp's name: the mode SetMode put off while mode 3 or 4 was showing
	int unknown_14B8 = 0;                              // +0x14B8  YRpp's name: the transmission's stage before a movie (UpdateTransmission)
	bool unknown_bool_14BC = false;                    // +0x14BC  YRpp's name; cleared by Init_Clear
	bool unknown_bool_14BD = false;                    // +0x14BD  YRpp's name; cleared by Init_Clear
	AudioController unknown_14C0;                      // +0x14C0  the radar's sound handle (YRpp: unknown_14C0 .. unknown_14D0)
	int unknown_int_14D4 = 0;                          // +0x14D4  YRpp's name: the voice "EVA_IncomingTransmission" (One_Time)
	bool IsAvailableNow = false;                       // +0x14D8  YRpp's name
	bool unknown_bool_14D9 = false;                    // +0x14D9  something is queued
	bool unknown_bool_14DA = false;                    // +0x14DA  set by InitGUI
	RectangleStruct unknown_rect_14DC{};               // +0x14DC  YRpp's name: the tactical view's box on the screen (DrawPicture)
	RectangleStruct unknown_rect_14EC{};               // +0x14EC  (YRpp: unknown_14EC .. unknown_14F8) that box as last drawn
	int unknown_14FC = 0;                              // +0x14FC  the opening animation's frame (?)
	CDTimerClass unknown_timer_1500;                   // +0x1500  YRpp's name: the animation's step timer, on the system clock
};

// The radar's gadget (RTTI RadarClass::RTacticalClass; vtable 0x7F02BC,
// 0x24 bytes): SidebarClass::Activate puts it on the button list with the
// sidebar; its Action handles clicks on the radar. The one object is at
// 0xB04A10. Named after the RTTI.
// The vectors of TrackedObject (the radar's track table buckets): the
// executable's constructor and SetCapacity build every new element by
// zeroing its first three words (the object and the pixel; the second
// object is left as it is), a caller's buffer as well. Defined in
// radarclass.cpp.
template<>
VectorClass<RadarClass::TrackedObject>::VectorClass(int capacity, RadarClass::TrackedObject * items);
template<>
bool VectorClass<RadarClass::TrackedObject>::SetCapacity(int capacity, RadarClass::TrackedObject * items);
template<>
bool DynamicVectorClass<RadarClass::TrackedObject>::SetCapacity(int capacity, RadarClass::TrackedObject * items);

class RTacticalClass : public GadgetClass
{
public:
	// What the static initializer 0x652870 builds: GadgetClass(0, 0, 0,
	// 0, 0x9F, true) (sticky: the left press and release join the flags).
	RTacticalClass();

	// Slot 0 (the deleting destructor 0x658780): GadgetClass's.
	~RTacticalClass() override;

	// Slot 31 (+0x7C): a click on the radar. False at once for flags 0x22
	// or unless the radar's unknown_14AC and unknown_14B0 are both 1; false
	// with the default cursor (UpdateCursor) for a mouse position (the
	// input manager's kept one for flags 0x55, else the mouse's, less the
	// view's width with the sidebar on the right) outside the radar
	// picture. Otherwise the point's cell and object (CellAtRadarPoint);
	// for the zero cell (0xB048C0) nothing more. Without flags 0x50 the
	// action: from the display's mode word (+0x11B8: 0 0x14, 1 0x25, 2
	// 0x26, 5 0x29, 6 0x41, 7 0x42, 8 0x43, 9 0x44, 11 0x48), else with
	// nothing selected none (just the cursor), else what the selected
	// object 0x5353D0 picks would do over the object (slot 29) or the cell
	// (slot 28); an action outside the kept list (see the table in the
	// body) becomes 0 with no object. Unless planning mode is on and
	// Planning::SelectionMode (0x639DA0) answers other than -1, a non-zero
	// action is handed to the
	// display: with flag 8 ConvertAction (0x4AAE90), with flag 4 and no
	// band just ended LeftMouseButtonUp (0x4AB9B0, at the cell's centre);
	// in every other case the default cursor (SetCursor(0, true)) and on
	// to the scroll. With flags 0x11 and a cell other than (0, 0) the view
	// goes to the cell held inside the map (SetTacticalPosition), the
	// sidebar redraws (RedrawSidebar(1)) and the depth buffer's word at
	// +0x24 becomes 0x8000. Ends with GadgetClass::Action(0, key, 0) and
	// true.
	bool Action(unsigned flags, unsigned * key, KeyModifier modifier) override;

	// The one object (0xB04A10).
	static RTacticalClass Instance;
};
