#pragma once

#include "abstract/abstractclass.h"
#include "graphics/matrix3d.h"
#include "library/library.h"
#include "runtime/structures.h"
#include "runtime/timer.h"

class CellClass;
class ColorScheme;
class ConvertClass;
class ObjectClass;
class Surface;
struct SHPStruct;

namespace FileSystem {

// GRFXTXT.SHP, the end-game graphics TacticalClass::DrawScreenText draws a
// frame of, and its drawer (YRpp FileSystem::GRFXTXT_SHP and
// GRFXTXT_Convert). Null until loaded (Game::Init_Game loads them;
// Game::FreeGameData 0x6BE1C0 and 0x6BB9A0 free them). Declared here until the file system's loaders take them (MERGE).
extern SHPStruct * GRFXTXT_SHP;         // 0xA8F794
extern ConvertClass * GRFXTXT_Convert;  // 0xA8F798

} // namespace FileSystem

// (?) Point2D's in-place difference as the executable has it, out of line
// in the tactical code (0x6DC4C0: a __thiscall on `left`, answering it).
// Named by behavior; it belongs with the Point2D operators of
// runtime/structures.h (MERGE).
Point2D & operator-=(Point2D & left, Point2D const & right);

// (?) The pulses of the placement range rings (TacticalClass::
// DrawRadialIndicators): each frame a pulse moves ten times its step,
// the step turning to -1 at 100 or more and to 1 at 0 or less; the ring's
// colour is moved that many 256ths toward black. Named by behavior.
namespace PlacementPulse {

extern int Building;      // 0xB0E648 (.bss)
extern int BuildingStep;  // 0x842950 (.data 1)
extern int Super;         // 0xB0E64C (.bss)
extern int SuperStep;     // 0x842954 (.data 1)

} // namespace PlacementPulse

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
// The destructor (0x6DC470) is the compiler's.
class TacticalClass : public AbstractClass
{
public:
	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 5 (+0x14), IPersistStream: AbstractClass::Internal_Load (a
	// failure answered as it is, nothing more done), then the loading
	// constructor (ConstructNoInit); SelectableCount 0; each of the
	// VisibleCellCount saved cells handed to the swizzle manager; the view
	// moved to TacticalCoord1 as SetTacticalCoord does (clamped unless in
	// Armageddon mode; both coordinates, UpdateViewOrigin, Redrawing); 0.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18), IPersistStream: AbstractClass::Internal_Save, a
	// success answered as 0 and a failure as it is.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// (?) Slot 24 (+0x60), the class's own: a line from `from` to `to` on
	// DSurface::Temp through the depth buffer (DrawLineColor_AZ, slot 13,
	// clipped to DSurface::ViewBounds) in `color`: each end is its map
	// pixel (ProjectLeptons / 256 toward zero, less AdjustForZ of its
	// height) less TacticalPos, its depth 14 less AdjustForZ of its
	// height; `writeDepth` passed on. Always true. Named by behavior.
	virtual bool DrawLineAZ(CoordStruct const * from, CoordStruct const * to, unsigned color, bool writeDepth);

	// The one view (0x6D1C20): the fields as listed below (EndGameGraphicsFrame
	// and LastAIFrame -1, ZoomInFactor 1.0, Point_C8 and Point_D0 the X and Y
	// of OffViewCoords, field_D7C set, ContainingMapCoords the rectangle at
	// 0xB0CD60, StartTime started on SystemTimer's clock with 0 left);
	// Unused_Matrix3D the identity turned 60 degrees about X and 45 about Z
	// and scaled by 60 / sqrt(131072); IsoTransformMatrix the pixel-to-lepton
	// rows (4.2667, 8.5333, 0, 0 / -4.2667, 8.5333, 0, 0 / 0, 0, 1, 0).
	// Instance becomes this object.
	TacticalClass();

	// The executable's only destructor (slot 8, the deleting one, 0x6DC470,
	// the memory freed under the flag): Instance becomes null, whichever
	// view it named; then AbstractClass's part.
	~TacticalClass() override;

	// The loading constructor (TacticalClass(NoInitClass), 0x6D1E30) run
	// over a view a saved image was read into: AbstractClass's loading
	// part (the vtables, which the compiler keeps here) and StartTime
	// started on SystemTimer's clock with nothing left. Load calls it.
	void ConstructNoInit();

	// Slot 23 (+0x5C), once a logic frame (LastAIFrame): nothing while a
	// recording plays back (RecordingFlag 2). After the scenario has
	// started, a move begun by FocusOn advances (field_DC grows by
	// field_D8, up to 1; the point is LerpPoint of Point_C8 and Point_D0,
	// both cleared with the fractions once the move is done) and the view
	// goes there (ClampTacticalPos's answer unless in Armageddon mode).
	// Each time StartTime runs out it restarts with WaypointAnimationSpeed
	// and MouseFrameIndex counts on. A view that did not move this way
	// but whose TacticalCoord2 differs from TacticalCoord1 goes to
	// TacticalCoord2 (clamped likewise). Moving sets both coordinates,
	// UpdateViewOrigin and Redrawing.
	void Update() override;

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

	// Not game functions: the declared fields at their offsets in the
	// saved image (AbstractClass::Pack_Image); the visible cells as the ids
	// the swizzle manager resolves.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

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
	// TacticalSelectables, 500 entries at 0xB0CEC8). LIBRARY Performance
	// UnitLimit= (YR OS): 8,192 in YR OS's own build, as many filled as the
	// plugin allows (500 without it, or in a network game).
	static TacticalSelectableStruct TacticalSelectables[Library::Points ? 8192 : 500]; // 0xB0CEC8

	// YRpp SetTacticalPosition: centres the view on `coords`. The map
	// pixel of the position is X = (x * 60 / 2 + y * -60 / 2) / 256 and
	// Y = (x * 30 / 2 + y * 30 / 2) / 256 - AdjustForZ(z), every division
	// toward zero; ClampTacticalPos keeps it over the visible map, and the
	// clamped point is taken unless Unsorted::ArmageddonMode is set. Both
	// TacticalCoord1 and TacticalCoord2 take the point, UpdateViewOrigin
	// follows, and Redrawing is set.
	void SetTacticalPosition(CoordStruct const * coords);

	// (?) The view jumps to the player's base: to the last-listed
	// construction yard of the player's (the search stops at a primary
	// one; buildings in limbo skipped), else to a vehicle of the player's
	// of a [General] BaseUnit type when the player owns units (the
	// last-listed one), else to the base center (HouseClass::
	// GetBaseCenterCoords) unless that is (0, 0, 0) or (128, 128, 0),
	// else to the last-listed other building; nothing when none of these
	// is found. Then, while a building is being placed, the display's
	// 0x4A91B0 is asked with the cell (0, 0); the object to follow is
	// cleared and a redraw requested (mode 1). Not a member in the
	// executable (no object). Named by behavior.
	static void JumpToPlayerBase();

	// (?) Moves `point` (a view centre in map pixels) into the range the
	// visible map allows and answers whether it had to. Left edge:
	// view width / 2 + (VisibleRect.X * 2 - MapRect.Width) * 30; right:
	// left + VisibleRect.Width * 60 - view width; top: (MapRect.Width - 5
	// + VisibleRect.Y * 2) * 15 + view height / 2; bottom: top +
	// (VisibleRect.Height * 60 + 270) / 2 - view height (the view is
	// DSurface::ViewBounds). A point above the top is moved down before
	// one below the bottom is looked at, likewise left before right, so
	// with a view larger than the map the top and left edges win. Reads
	// nothing of `this`. Named by behavior.
	bool ClampTacticalPos(Point2D * point) const;

	// (?) Takes `bounds` as view_bound, then moves the view to
	// TacticalCoord2 as SetTacticalPosition does (clamped unless in
	// Armageddon mode): both coordinates, UpdateViewOrigin, Redrawing.
	// Named by behavior.
	void SetViewBound(RectangleStruct const * bounds);

	// (?) Moves the view to `point` (a map pixel) as SetTacticalPosition
	// does with its pixel. Named by behavior.
	void SetTacticalCoord(Point2D const * point);

	// (?) Pushes the view's target (TacticalCoord2) by `distance` steps in
	// `direction` (0 to 7, the steps of ScrollDirection), when that moves
	// TacticalCoord1 at all (a zero distance does not). Named by behavior.
	void ScrollBy(int direction, int distance);

	// (?) The view's corner follows its centre: TacticalPos is
	// TacticalCoord1 less half of view_bound's size, and
	// ContainingMapCoords becomes the cell (IsoTransformMatrix applied to
	// the corner moved 60 pixels left and 30 up, truncated, / 256) with
	// view width / 60 + 2 by view height / 15 + 4 cells. Named by
	// behavior.
	void UpdateViewOrigin();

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

	// (?) The cell whose ground is drawn over the cell of `coords`, looked
	// for along the line toward the viewer: from 6.5 cells south-east of
	// the cell's corner back toward it in steps of 8 leptons, the first
	// cell that stands high enough (half a cell of X and Y for each level
	// above the starting cell; four levels more for a cell with the bridge
	// head flag 0x100 when the starting cell has flag 0x1000) to reach
	// back to the starting cell in both X and Y. The starting cell itself
	// when the walk arrives there first. Reads nothing of `this`. Returns
	// `result`. Named by behavior.
	CellStruct * GetCoveringCell(CellStruct * result, CoordStruct const * coords) const;

	// (?) The isometric pixel position of the lepton position (x, y):
	// *px = ((x * 60) / 2 + (-y * 60) / 2) / 256 + 0x3C00 and *py =
	// ((x * 30) / 2 + (y * 30) / 2) / 256, each division toward zero. Reads
	// nothing of `this`. Named by behavior.
	void LeptonsToPixels(int x, int y, int * px, int * py) const;

	// (?) The isometric projection of the lepton offset (x, y) in 1/256
	// pixels: result->X = (x * 60) / 2 + (-y * 60) / 2 and result->Y =
	// (x * 30) / 2 + (y * 30) / 2 (each term halved toward zero; all are
	// even, so 30 * (x - y) and 15 * (x + y)). A thiscall on `result` in
	// the executable (ECX); returns it. Named by behavior.
	static Point2D * ProjectLeptons(Point2D * result, int x, int y);

	// The cell drawn at `client`, a position on the screen (the view's
	// corner, DSurface::ViewBounds, is taken off). YRpp declares the
	// second parameter a CoordStruct; only two ints are read. The flat
	// answer (the position through IsoTransformMatrix at height 0) is
	// corrected for height: up to 180 screen rows below the position, one
	// row at a time from the farthest, are turned into cells, and the
	// first whose ground, lifted 15 rows per level, reaches the position
	// is the answer; the flat answer when none does. A bridge head cell
	// (flag 0x100) counts 60 rows higher, except on the ramp side of the
	// bridge end (flag 0x800 gives the bridge's direction), where the
	// position must be more than 15 rows past the cell's edge; where the
	// position lies at or below such a cell's top corner and the next
	// cell along the bridge is no bridge head, that next cell is the
	// answer. Returns `result`.
	CellStruct * CoordsToCell(CellStruct * result, Point2D const * client) const;

	// (?) What the pointer at view position `client` is on: of the objects
	// drawn this frame (TacticalSelectables) the one nearest to it, by
	// x squared plus half of y squared, below 200. A techno counts when it
	// is alive and not in limbo, and, cloaked and not the player's, only
	// on a cell the player senses; anything else counts only when its
	// type is a veinhole terrain type. With none, the first object of the
	// cell at the position (CoordsToCell). Named by behavior.
	ObjectClass * GetObjectAt(Point2D const * client) const;

	// Starts moving the view toward `coords` at speed `speed` (0..4, an
	// index into five fractions from 0.0015 to 0.06; not checked): the
	// target position Point_D0 is where the coordinates are on the
	// unscrolled map (CoordsToScreen), the start Point_C8 is
	// TacticalCoord1, the progress field_DC starts at 0 and field_D8 is
	// the fraction.
	void FocusOn(CoordStruct const * coords, int speed);

	// (?) Small accessors, named by behavior: the entries of
	// TacticalSelectables in use; the object of entry `index` (not
	// checked; reads nothing of `this`); TacticalCoord1; TacticalCoord1
	// less the camera position; the SlopeIndex of the cell under `coords`.
	// Each answer is written to `result` where there is one.
	int GetSelectableCount() const;
	static ObjectClass * GetSelectable(int index);

	// (?) The tactical view's rectangle in the game window: 168 pixels
	// (the sidebar's width) from the left when GameOptions puts the
	// sidebar on the left and the game is not in Armageddon mode, else 0;
	// the window's width less 168 wide and its height less 32 high
	// (WindowBounds' position is read and not used). Written to `result`,
	// which is returned. A __fastcall (result in ECX). Named by behavior.
	static RectangleStruct * ViewBounds(RectangleStruct * result);

	// (?) The same from the options' screen size (GameOptionsClass
	// ScreenWidth and ScreenHeight) instead of the window's: X 168 or 0
	// by the same rule, Y 0, the screen's width less 168 and its height
	// less 32. A __fastcall (result in ECX), returning it. Named by
	// behavior; SidebarClass::PlaceSidebar calls it.
	static RectangleStruct * ScreenViewBounds(RectangleStruct * result);

	// A countdown in the bottom right corner of the view, on line `index`
	// counted up from the bottom (each line the font's LineHeight + 2
	// high: the text's top is DSurface::ViewBounds' height less that
	// times index + 1). `seconds` is drawn as h:mm:ss, or mm:ss under an
	// hour, in `scheme`, right-aligned 3 pixels from ViewBounds' width;
	// "`text`  " is drawn right-aligned against it. Both go through
	// Fancy_Text_Print_Wide on DSurface::Composite (its whole rectangle,
	// style 0x4618) as formats. At 0 seconds with `blinkTimer` and
	// `blinkState` both given, the state flips once the audio clock has
	// reached the timer (which is then set 1,000 later), and while it is
	// set the time is drawn in ColorScheme::Array's sixth scheme. A
	// __fastcall static in the original (index in ECX, scheme in EDX)
	// that leaves the second print's answer in EAX; no caller reads it.
	static void DrawTimer(int index, ColorScheme * scheme, int seconds, WideChar const * text,
		unsigned long long * blinkTimer, bool * blinkState);

	// (?) Render's last step, with ScreenText as `text`: nothing in
	// Armageddon mode, nor when `text` is null or empty and
	// EndGameGraphicsFrame is -1, nor unless DSurface::Composite is a
	// DSurface (slot 33). With a frame (not -1) that GRFXTXT.SHP has, its
	// drawer and shape loaded, that frame is drawn on Composite centred
	// in DSurface::ViewBounds' size (each half toward zero; ViewBounds the
	// clip, brightness 1000) and nothing more; otherwise a non-empty
	// `text` is printed in white (the display's packing of 255, 255, 255)
	// in the game's font, centred in ViewBounds (GetTextDimension limited
	// to its width, each half toward zero), clipped to it, with the
	// font's field 41 set. Named by behavior.
	void DrawScreenText(WideChar const * text);

	// (?) The cell a placement is shown at: `cell` itself, written to
	// `result` and returned; `foundation` is not read. Named by behavior;
	// DisplayClass::SetCursorPos asks it with the placement's top-left
	// cell and foundation.
	CellStruct * GetPlacementCell(CellStruct * result, CellStruct const * cell, CellStruct const * foundation) const;

	// Enters `object`, drawn at view position (`x`, `y`), in
	// TacticalSelectables: while fewer than 500 are entered and the point
	// lies within 32 pixels of the view (DSurface::ViewBounds' width and
	// height, inclusive), the entry is the object with the point moved to
	// the map (TacticalPos added) and true is answered; else false.
	bool AddSelectable(ObjectClass * object, int x, int y);
	void GetTacticalCoord1(Point2D * result) const;
	void GetTacticalCoord1InView(Point2D * result) const;
	unsigned char GetSlopeIndexAt(CoordStruct const * coords) const;

	// (?) Deselects every selected object (the first of
	// ObjectClass::CurrentObjects until none is left) and forgets the last
	// selection command (Game::SetLastSelectionCommand(0)). Reads nothing
	// of `this`. Named by behavior.
	void UnselectAll();

	// (?) The selection band: emptied (all four edges 0); and its far
	// corner moved to `point` while a band is being drawn (Left or Top
	// not 0). Named by behavior.
	void ClearBand();
	void SetBandEnd(Point2D const * point);

	// (?) Starts a selection band at `point` (both corners there), but
	// only when none is being drawn (Left and Top both 0). Named by
	// behavior.
	void SetBandStart(Point2D const * point);

	// (?) Whether any object entered in TacticalSelectables this frame
	// (still alive, IsAlive) stands inside the selection band: the band's
	// corners are ordered, and an empty band (no positive width and
	// height) holds nothing. Each entry's map point less TacticalPos is
	// tested, the band's right and bottom edges inclusive.
	bool IsAnySelectableInBand() const;

	// (?) Ends a selection band: when one is drawn (Left or Top not 0) its
	// corners are ordered, the objects in it (both far edges inclusive)
	// handed to SelectInRect with `callback`, and Left and Top cleared
	// (Right and Bottom stay). Named by behavior; DisplayClass::
	// LeftMouseButtonUp calls it with DisplayClass::SelectBandObject.
	void SelectBand(void (*callback)(ObjectClass * object));

	// (?) Every object entered in TacticalSelectables this frame that is
	// alive (IsAlive) and whose map point less TacticalPos lies in `rect`
	// (view pixels; nothing for a rectangle without positive width and
	// height): while selecting by type, the type selection of its type's
	// ID (Game::UICommands_TypeSelect_7327D0); else `callback` gets it;
	// with no callback the object is selected (slot 83) when its house is
	// the player's, it can be selected (slot 78) and it is no building
	// other than one that unpacks into a vehicle (BuildingTypeClass::
	// IsVehicle, asked only with UndeploysInto set). TechnoClass::
	// MoveFeedback is set on the way in and out; a selection by the
	// default clears it, so only the first object answers. The callback
	// is a __thiscall taking the object in ECX in the executable. Named
	// by behavior.
	void SelectInRect(RectangleStruct const * rect, void (*callback)(ObjectClass * object));

	// (?) Outlines the selection band (its ordered corners, both edges
	// inclusive) on DSurface::Temp, clipped to DSurface::ViewBounds, in
	// entry 15 of ShapeButtonClass::PalettePal's palette (a byte at one
	// byte a pixel, else a word); nothing while no band is drawn (Left and
	// Top both 0). The band is not offset by the view's corner.
	void DrawBand() const;

	// (?) For a scroll one step in `direction` (0 to 7: (0,-1), (1,-1),
	// (1,0), (1,1), (0,1), (-1,1), (-1,0), (-1,-1)) from TacticalCoord1:
	// the step is clamped by ClampTacticalPos when that changes it and
	// Armageddon mode is off, and the answer is the entry of the 3 by 3
	// table at 0x84291C for the step taken, seen backwards (old less new,
	// X plus 3 Y): the opposite direction (4, 5, 6, 7, 0, 1, 2, 3) for an
	// unclamped step and -1 for none. Named by behavior.
	int ScrollDirection(int direction) const;

	// (?) If exactly one object is selected and it has an owner that is
	// not the player's (IsInPlayerControl in a campaign, else
	// IsControlledByCurrentPlayer), it is deselected (slot 84) and true is
	// answered; false otherwise. Reads nothing of `this`.
	bool DeselectForeignSingle();

	// (?) Draws (slot 65, DrawIfVisible with a copy of `bounds`, `force`
	// and 0) every terrain object of the ground layer, from the last to
	// the first, that is not dead (slot 17), not of an animated type and
	// not crumbling, whose redraw rectangle (slot 75, moved by the view's
	// corner) overlaps `area` cut by `bounds`; its NeedsRedraw is then
	// cleared. Reads nothing of `this`.
	void DrawTerrainIn(bool force, RectangleStruct const * area, RectangleStruct const * bounds);

	// (?) The same for the buildings of the ground layer, first to last,
	// that are not fogged (or all of them in Armageddon mode).
	void DrawBuildingsIn(bool force, RectangleStruct const * area, RectangleStruct const * bounds);

	// (?) Render's building pass: DrawBuildingsIn (forced, with the same
	// rectangle as area and bounds) once for each visible cell (the 60 by
	// 30 box whose top middle is the cell's corner on the screen, less
	// TacticalPos, moved down by DSurface::ViewBounds.Y), once for each
	// dirty area from the last to the first (moved down the same way, cut
	// by DSurface::ViewBounds, skipped when empty), then for the whole
	// view when `whole`, else for each of `first` and `second` that is
	// not empty. Named by behavior.
	void RedrawBuildings(RectangleStruct const * first, RectangleStruct const * second, bool whole);

	// (?) The same pass for the terrain objects, through DrawTerrainIn.
	void RedrawTerrain(RectangleStruct const * first, RectangleStruct const * second, bool whole);

	// (?) The overlays (and then their shadows) of the cells under `area`
	// (surface pixels): the area's corner taken back to the map
	// (IsoTransformMatrix, each coordinate at least 0) names a cell; from
	// it, moved 4 left and 2 up, a diamond of rows (height / 15 + 21, from
	// the last to the first, each starting half its index on and half of
	// one more down) of width / 60 + 4 cells each (one right and one up a
	// step). A legal cell with an overlay whose GetContainingRect (for the
	// overlay; ShapeRect for the shadow) meets `area` cut by
	// DSurface::ViewBounds is drawn at its corner on the screen less
	// TacticalPos, 30 to the left, within that cut. Named by behavior.
	void DrawOverlaysIn(RectangleStruct const * area);

	// (?) Render's overlay pass: DrawOverlaysIn for the whole view when
	// `whole`, else for each of `first` and `second` that is not empty;
	// then, unless `whole`, for each visible cell's 60 by 30 box (as
	// RedrawBuildings has it); then for each dirty area from the last to
	// the first (moved down by the view's Y, cut by the view, skipped when
	// empty). Named by behavior.
	void RedrawOverlays(RectangleStruct const * first, RectangleStruct const * second, bool whole);

	// (?) The shroud and fog of the cells under `area` (surface pixels),
	// when the game has a window: the area's corner taken back to the map
	// names a cell; from it, moved 2 left, height / 15 + 17 rows (from the
	// first, each starting half its index on and half of one more down) of
	// width / 60 + 4 cells (one right and one up a step). A legal cell's 60
	// by 30 box (its corner on the screen less TacticalPos, 30 to the left,
	// moved down by the view's Y) cut by `area` and then by the view is,
	// when not empty, the clip its DrawShroudAndFog gets, at that box's
	// corner moved by the view's corner. Then the alpha shapes are drawn
	// into `area` (AlphaShapeClass::DrawIntoArea). Named by behavior.
	void DrawShroudIn(RectangleStruct const * area);

	// (?) Render's shroud pass. Unless `whole`: each visible cell's shroud
	// and fog (when the game has a window) and alpha shapes, at its centre
	// on the screen less TacticalPos, 30 left and 15 up, moved by the
	// view's corner, within `clip`; and DrawShroudIn for each of `first`
	// and `second` that is not empty. When `whole`, DrawShroudIn for the
	// whole view. Then, for each dirty area from the first to the last
	// (moved by the view's corner, cut by `clip`) that marks the alpha
	// layer, the alpha buffer is blitted there (ABuffer::BlitRect) and
	// DrawShroudIn draws over the cut. Named by behavior.
	void RedrawShroud(RectangleStruct const * first, RectangleStruct const * second, RectangleStruct const * clip,
		bool whole);

	// (?) The rally lines: for each selected object, from the last to the
	// first, that is a building alive, selected, the player's, a unit
	// factory (slot 161) and has an ArchiveTarget, a dashed line (Temp's
	// slot 19, the pattern at 0x842930 from (0x7FFFFFFF - frame) % 15,
	// `alphaZero` passed on) from the building (slot 18, CoordsToScreen)
	// to the target on the ground (slot 18 with GetZPos's height, the
	// bridge height more on a bridge head; ProjectLeptons / 256 toward
	// zero less AdjustForZ), both less TacticalPos and moved by
	// DSurface::ViewBounds' corner: two pixels down in black, then one
	// down and level in the owner's colour, each cut to ViewBounds
	// (Line_In_Bounds, which moves the ends kept for the next). Named by
	// behavior.
	void DrawRallyPoints(bool alphaZero);

	// (?) The placement grid (Render calls it twice, `alpha` false then
	// true). While a building type is being placed and the mouse is in
	// DSurface::ViewBounds: each cell of its foundation's bounds
	// (FoundationBoundsSize; a gate's from -1 to 2 each way) moved by
	// CurrentFoundation_CenterCell and _TopLeftOffset, when legal, draws
	// its square (CellClass 0x47EC90) at its corner on the screen less
	// TacticalPos, 30 to the left; all of them answering yes is kept. In
	// Armageddon mode the placed object is moved there (slot 109, the
	// corner for a building type, at GetZPos's height) and, unless the
	// type is an IsotileType, drawn there (slot 70). When every square
	// answered yes and a building is placed, a laser fence post, a
	// firestorm wall or a wall (ToOverlay's Wall) draws its preview from
	// the first cell. Then, outside Armageddon mode, the copy's grid
	// (CurrentBuildingTypeCopy, CurrentFoundationCopy_*) the same way
	// without a height, its answers not read. Named by behavior.
	void DrawPlacement(bool alpha);

	// (?) The laser fence that placing a post at `cell` would make: in
	// each of the four straight directions (AdjacentCell 0, 2, 4, 6) the
	// cells are walked until one with a building, at most GuardRange / 256
	// of them, each free of terrain (GetTerrain(false)), flat and passable
	// (Passability 0). When that building is a LaserFencePost whose owner
	// is controlled by the player, PlaceShape's frame 0 is drawn on each
	// cell walked (at its corner, less TacticalPos, 1 + 15 per level up,
	// the depth 2 + 15 per level; flags 0x20606, 0x10606 for `alpha`).
	// Named by behavior.
	void DrawLaserFencePreview(bool alpha, CellStruct cell);

	// (?) The same for a firestorm wall: the walk ends at a building that
	// is a FirestormWall the player controls; a cell the placed type
	// cannot stand on (CanThisExistHere for the player) stops it. Named by
	// behavior.
	void DrawFirestormPreview(bool alpha, CellStruct cell);

	// (?) The same for a wall: the walk ends at a cell holding the placed
	// type's ToOverlay owned by the player (WallOwnerIndex); the point is
	// ProjectLeptons / 256 less AdjustForZ(0). Named by behavior.
	void DrawWallPreview(bool alpha, CellStruct cell);

	// (?) The range rings: every selected object whose type has a
	// RadialIndicator draws its own (slot 76 with 1). With the
	// UnitActionLines option (0xA8EB7E): a building being placed whose
	// range (GetRadialIndicatorRange) is above 0 rings the centre of
	// CurrentFoundation_CenterCell in its owner's colour, pulsed toward
	// black (PlacementPulse::Building), and the player's buildings of the
	// same type alive at the nearest whole distance in cells of at most
	// twice that range draw theirs (slot 76 with 0). Otherwise a
	// superweapon being aimed with a Range above 0 rings that cell's
	// centre, 126 leptons up and left, in the player's colour pulsed
	// (PlacementPulse::Super): once, when its LineMultiplier is not above
	// 0, else as rings growing by 1 / LineMultiplier cells up to Range,
	// each a pulse step on. Named by behavior.
	void DrawRadialIndicators() const;

	// (?) The objects of the five drawing layers, first layer to last and
	// each first to last: IsVisible is cleared, and an object whose
	// position (Location; an anim's slot 18) lies in a lepton box around
	// the view (the view's corners turned through IsoTransformMatrix and
	// doubled) is drawn (slot 65 with `force`):
	//  - a foot object (GetDestination asked, the answer not read; not
	//    under fog when FogOfWar is on) when its slot 18 position lies
	//    within 360 and 180 pixels of the view: its DrawBehind first;
	//  - another techno always (slot 65 with 1), its DrawBehind and
	//    DrawExtras first when CoordsToClient keeps it;
	//  - an anim, unless it is no building anim, its type ShouldFogRemove
	//    and its place fogged;
	//  - a terrain object only while animated (its type) or crumbling, and
	//    not fogged;
	//  - anything else as a foot object, its point ProjectLeptons less the
	//    rise.
	// IsVisible is set for each drawn. After the ground layer, every
	// building on the map and visible within 360 and 180 pixels of the
	// view (slot 43) draws its info tip (DrawInfoTipAndSpiedSelection).
	// Then every visible techno, foot objects again not under fog (with a
	// window, outside Armageddon mode, FogOfWar on), draws its extras
	// (slot 68) where CoordsToClient keeps it. Named by behavior.
	void DrawObjects(bool force);

	// (?) For every building of the ground layer, first to last, that
	// needs a redraw and whose redraw rectangle (moved by the view's
	// corner) overlaps (x, y, width, height): the rectangle (not moved)
	// goes to RegisterDirtyArea and NeedsRedraw is cleared.
	void RegisterBuildingsIn(int x, int y, int width, int height);

	// (?) Whether any building alive, needing a redraw and on the map is
	// drawn (slot 43, through CoordsToScreen) inside (x, y, width,
	// height) of the view, every edge inclusive.
	bool IsBuildingToRedrawIn(int x, int y, int width, int height) const;

	// (?) Enters (AddSelectable) every building alive and on the map
	// whose type is not InvisibleInGame and whose Location (through
	// CoordsToScreen) lies inside (x, y, width, height) of the view, every
	// edge inclusive, at that point less TacticalPos.
	void AddSelectableBuildingsIn(int x, int y, int width, int height);

	// (YRpp: Render) Draws one pass of the view; GScreenClass::Render
	// calls passes 0, 1 and 2 with DSurface::Composite. SelectableCount
	// is cleared and IsBuildingToRedrawIn asked of DSurface::ViewBounds.
	// The scroll is LastTacticalPos less TacticalPos. Pass 0 asks for a
	// whole redraw (RedrawAll set, `redraw` true) when the scroll is at
	// least the view's size either way, else clears RedrawAll; later
	// passes take `redraw` true while RedrawAll is set. A whole redraw
	// counts as no scroll. Nothing is drawn (on to the last step) for
	// pass 2, nor without `redraw`, a building to redraw, Redrawing and
	// dirty areas while TacticalPos is LastTacticalPos (or, with
	// field_D7C clear, TacticalCoord1 is field_D6C / field_D70).
	// Otherwise, for passes 0 and 3: without a scroll a redraw fills the
	// depth buffer with 0xFFFF and the alpha buffer with 0x7F; with one
	// the composite surface copies the part that stays (view_bound less
	// the scroll) from TileSurface, both buffers move by it
	// (BlitAt), and Composite and TileSurface trade places (Temp and
	// `surface` the new Composite). Pass 0 ends there. Unless in
	// Armageddon mode the buildings within 64 pixels of the view are
	// registered (RegisterBuildingsIn); then on TileSurface (Temp, locked)
	// passes 1 and 3 draw the strips the scroll uncovered (the left or
	// right strip as `first`, the top or bottom one less the first's
	// width as `second`, each cut by ViewBounds) and the dirty areas:
	// ClearDirtyAreas, RedrawShroud, RedrawTiles, RedrawFoggedObjects,
	// RedrawOverlays, RedrawTerrain, RedrawTileExtras and RedrawBuildings,
	// then every dirty area is taken out (last to first), TileSurface
	// unlocked, Temp put back and VisibleCellCount cleared. The last step
	// keeps TacticalCoord1 in field_D6C / field_D70 and TacticalPos in
	// LastTacticalPos; passes 1 and 3 copy TileSurface's ViewBounds to
	// Temp (CopyFromPart), pass 1 ending there. Passes 2 and 3 then draw
	// over `surface` (locked, as Temp): the buildings are entered as
	// selectable (AddSelectableBuildingsIn), the waypoint paths, rally
	// points and placement grid (alpha false), the ion blasts, the
	// objects (forced), spotlights, laser draws, electric bolts, line
	// trails, rad beams, range rings, beacons and the band, the waypoint
	// paths, rally points and placement grid again (alpha true), the
	// planning underlays and overlays (planning mode), and for each techno
	// (TechnoClass::Array): one the player controls, outside planning
	// mode, draws its action lines (slot 270, unforced and undashed) when
	// selected and Flag_843108 is set; another sensed by a psychic sensor
	// (0x43B150) draws its pulsing action line when it is a foot not in
	// limbo; outside planning mode, each alive draws its own and its
	// controller's mind-control links when they need it, and the caller of
	// an airstrike whose target is a building draws a flicker line from
	// its first weapon's FLH to a point circling the target's centre
	// (15 leptons; X by the cosine of 0.37 times the clock, Z by its sine,
	// the clock timeGetTime >> FlickerClockShift). Then the planning
	// highlights (planning mode) and the pixel effects (DrawPixelEffects);
	// Temp is put back and `surface` unlocked. Last, the timers in the
	// bottom right (DrawTimer): the mission timer (while started) on line
	// 0 in the player's scheme with the scenario's caption, then each
	// superweapon of SuperClass::ShowTimers whose time left is not its
	// recharge time (or that is not suspended, or in a multiplayer game)
	// with its owner's scheme, its type's UIName and its blink timer and
	// state, then each house whose power blackout has time left with the
	// string table's MSG:BlackoutTimer; the screen text
	// (DrawScreenText); field_D7C and Redrawing cleared.
	void Render(Surface * surface, bool redraw, int pass);

	// (?) Render's first pass over the dirty areas: unless `whole`, each
	// dirty area from the last to the first is moved by (dx, dy) and cut
	// to the view's size at (0, 0) (kept in the area); an empty one is
	// taken out of the list, another clears the depth buffer there
	// (ZBuffer::BlitRect). Then, unless `whole` and with a window, each
	// visible cell draws its blank tile (CellClass::DrawBlankTile) at its
	// centre on the screen less TacticalPos, moved by the view's corner,
	// 30 left and 15 up, within `clip`. Named by behavior.
	void ClearDirtyAreas(bool whole, int dx, int dy, RectangleStruct const * clip);

	// (?) Render's tile pass: DrawTilesIn (the area its own clip) for the
	// whole view when `whole`, else for each of `first` and `second` that
	// is not empty; unless `whole`, DrawTilesAround for each visible cell
	// whose 60 by 30 box (as RedrawBuildings has it) meets the view; and
	// unless `whole`, DrawTilesIn for each dirty area from the last to the
	// first (moved down by the view's Y, cut by the view, skipped when
	// empty). Named by behavior.
	void RedrawTiles(RectangleStruct const * first, RectangleStruct const * second, bool whole);

	// (?) The tiles of the cells under `area` (surface pixels): the area's
	// corner taken back to the map (IsoTransformMatrix, no lower bound)
	// and divided by 256 toward zero names a cell; from it, moved 2 left,
	// height / 15 + 17 rows (as DrawShroudIn) of width / 60 + 4 cells. A
	// legal cell whose tile rectangle (GetTileRect) is not empty and meets
	// `area` draws its tile (CellClass::DrawTile, not as a shadow)
	// at its corner as CoordsToClient has it, 30 to the left, within
	// `clip`. Named by behavior.
	void DrawTilesIn(RectangleStruct const * area, RectangleStruct const * clip);

	// (?) The tiles around the visible cell at `cell` that rise into its
	// box: the cell's own (at its corner on the screen less TacticalPos,
	// 30 to the left, within DSurface::ViewBounds) when its Level is below
	// 2; then, for levels 0, 2, ..., 22 (each step one cell further down
	// and right), the three cells below, below right and right of the
	// diagonal: one whose Level is one above the step's (two to three
	// above for the middle one), or that a tall picture (unknown_11D)
	// makes reach it, or at the step's level whose tile picture has its
	// extra part (bit 0 of IsoTileCellImage::Flags), draws its tile at
	// its corner (ProjectLeptons / 256, less AdjustForZ(0) and
	// TacticalPos, 30 to the left) within ViewBounds. `box` is not read.
	// Named by behavior.
	void DrawTilesAround(CellStruct const * cell, RectangleStruct const * box);

	// (?) Render's pass of the fogged objects: FoggedObjectClass's drawing
	// of an area (FoggedObjectClass::DrawIn) for the whole view when
	// `whole`, else for each of `first` and `second` that is not empty;
	// unless `whole`, for each visible cell's 60 by 30 box (uncut); then
	// for each dirty area from the last to the first (moved down by the
	// view's Y, cut by the view, skipped when empty), `whole` or not.
	// Named by behavior.
	void RedrawFoggedObjects(RectangleStruct const * first, RectangleStruct const * second, bool whole);

	// (?) Render's pass of the tiles' extra pictures, as RedrawTiles
	// through DrawTileExtrasIn, but each visible cell's box is cut by the
	// view and drawn as an area of its own, and the dirty areas are drawn
	// `whole` or not. Named by behavior.
	void RedrawTileExtras(RectangleStruct const * first, RectangleStruct const * second, bool whole);

	// (?) The extra pictures of the cells under `area`: the cell under its
	// corner (taken back to the map and asked of MapClass::GetTargetCell),
	// moved 2 left and 3 down, height / 15 + 20 rows of width / 60 + 7
	// cells; each legal cell draws its extra picture
	// (CellClass::DrawTileExtra) at its corner as CoordsToClient has it, 30 to the left, within
	// `clip`. Named by behavior.
	void DrawTileExtrasIn(RectangleStruct const * area, RectangleStruct const * clip);

	// (?) 0x6D8260: DrawTileExtrasIn's walk with the lepton point under the
	// area's corner held on the map (a negative Y moved into X, then a
	// negative X into Y: X - Y, 0 and 0, Y - X), from its map cell two
	// west and three south, Height / 15 + 20 rows of Width / 60 + 7 cells;
	// each legal cell draws its extra picture (CellClass::DrawTileExtra)
	// at its corner (CoordsToScreen less TacticalPos, 30 to the left),
	// within `area` itself. The first argument is not read. Nothing calls
	// it. Named by behavior.
	void DrawTileExtrasClamped(RectangleStruct const * unused, RectangleStruct const * area);

	// (?) The pixel effects (the glints of ore and of water): only at a
	// frame rate not below Detail::GetMinFrameRate, on a 16-bit Temp, at
	// DetailLevel above 0, and when Temp locks. The time since the last
	// call (PixelFXClock, timeGetTime, at most 1,000 ms) is the step. Over
	// the cells under `area` (as DrawTilesIn walks them), each legal one
	// that is out of the fog (AltCellFlag::NoFog), not shrouded, holds ore
	// or is water, holds no object and lacks bit 12 of Flags keeps a
	// PixelFXClass (made for it, of kind 1 with ore, the first
	// time; reset once its phase reached 0x2000); one whose wait ran out
	// (Wait) and whose point (the tile rectangle's middle, moved by the
	// effect's offset) lies inside `clip` steps (Update) and puts its
	// colour (packed for the display) at that pixel of Temp. Temp is then
	// unlocked. Named by behavior.
	void DrawPixelEffects(RectangleStruct const * area, RectangleStruct const * clip);

	// (?) The player's planning paths (`alpha` false: the waypoints not
	// under the shroud; true: those under it), outside Armageddon mode.
	// The mouse palette's colours 1 to 8 are kept and put back at the end.
	// MOUSE.SHA is loaded once (WaypointShape). For each of the twelve
	// paths (made when missing) with waypoints, the palette takes the
	// path's colours (DisplayClass::ColorMouseForPath); each waypoint
	// whose point (ProjectLeptons / 256, less AdjustForZ of its height and
	// TacticalPos) lies within 360 and 180 pixels of view_bound and whose
	// shroud matches `alpha` draws the waypoint cursor's frame (cursor 60,
	// MouseFrameIndex on) at that point, one up, moved down by the view's
	// Y, and its number (from 0, "%d") 26 up and one left in scheme 14 (12
	// in the snow theater); with a waypoint after it, a line to that one's
	// point (its height in pixels rounded, one more from 728 leptons up)
	// cut to ViewBounds in the palette's colour 3: dashed (the pattern
	// at 0x842940, the phase carried from line to line) for the selected
	// path, plain for the others. Named by behavior.
	void DrawWaypoints(bool alpha);

	// (?) Render's whole-redraw flag (0xB0E63C): set by pass 0 when the
	// view scrolled by its size or more. Named by behavior.
	static bool RedrawAll;

	// (?) The shift of the airstrike flicker line's clock (0x842900,
	// .data 7). Named by behavior.
	static int FlickerClockShift;

	// (?) The last timeGetTime DrawPixelEffects stepped from (0xB0E640,
	// .bss). Named by behavior.
	static unsigned PixelFXClock;

	// (?) MOUSE.SHA as DrawWaypoints loaded it (0xB0E644, .bss; null
	// until then). Named by behavior.
	static SHPStruct * WaypointShape;

	// (?) The waypoint number DrawWaypoints prints (0xB0CD80, .bss: 0x58
	// bytes up to the next variable). Named by behavior.
	static WideChar WaypointText[0x2C];

	// (?) Sets the text shown over the view and the frame that goes with
	// it: `text` is copied into ScreenText (null empties it) and `frame`
	// stored in EndGameGraphicsFrame. Named by behavior.
	void SetScreenText(WideChar const * text, int frame);

	// The code between the functions no caller reaches (wave 25b; named
	// by behavior, tactical/tacticalgaps.cpp):
	// (?) 0x6D4E00: EndGameGraphicsFrame -1, then ScreenText emptied.
	void ClearScreenText();
	// (?) 0x6D5F30: the view's rectangle (DSurface::ViewBounds) copied
	// from Game::TileSurface into DSurface::Temp (slot 2, as Render's
	// passes 1 and 3 do).
	void CopyTilesToView();
	// (?) 0x6D61C0, a __fastcall (x in ECX, y in EDX): ProjectLeptons'
	// arithmetic into two ints, each term halved toward zero on its own.
	static void ProjectLeptonsTo(int x, int y, int * px, int * py);
	// (?) 0x6D6220, a __fastcall, and 0x6D6280 (the same over `x` and `y`
	// times 256): 15 (x + 2 y) / 576 - 0x10000 and 15 (2 y - x) / 576 +
	// 0x10000, each divided toward zero.
	static void UnprojectPixels(int x, int y, int * lx, int * ly);
	static void UnprojectScaled(int x, int y, int * lx, int * ly);
	// (?) 0x6D6370: UnprojectScaled less an origin set on the first call
	// to (-0x10000, 0x10000) (0x842904 and 0x842908, -1 both until then).
	static void UnprojectScaledFromOrigin(int x, int y, int * lx, int * ly);
	// (?) 0x6D6A90: the floor height (CellClass::GetFloorHeight) at the
	// lepton position `leptons` in the cell under it (MapClass::
	// GetTargetCell). Reads nothing of `this`.
	int GetFloorHeightAt(Point2D const * leptons) const;
	// (?) 0x6D9910: the fogged objects in `area` drawn
	// (FoggedObjectClass::DrawIn). Reads nothing of `this`.
	void DrawFoggedObjectsIn(RectangleStruct const * area);
	// (?) 0x6D84D0: `point` as the view would go there, into `out`:
	// ClampTacticalPos's answer when it moved the point and Armageddon
	// mode is off, `point` itself otherwise (the test SetTacticalCoord,
	// Update and ScrollDirection have in line). Returns `out`.
	Point2D * ClampedTacticalPos(Point2D * out, Point2D const * point) const;
	// (?) 0x6D8AE0: whether `cell` is in ContainingMapCoords (the
	// corner cell of the view and its size in cells), the right and
	// bottom edges excluded.
	bool ContainsCell(CellStruct const * cell) const;

	// (?) 0x6D6BB0: the cell holding a bridge's repair-hut flag near `cell`:
	// the first with BridgeOwner (0x80), an OverlayTypeIndex other than 0
	// (none, -1, passes) and BridgeDir (0x800) among the five cells down
	// from (X + 2, Y), then from (X + 1, Y); else the first without
	// BridgeDir among the five cells east from (X, Y + 2), then from
	// (X, Y + 1); null when none. The object in ECX is not read. Nothing
	// calls it. Named by behavior.
	static CellClass * FindBridgeOwner(CellStruct const * cell);

	// (?) 0x6D8C60, a __fastcall (`object` in ECX, `clip` in EDX): the
	// object's place (slot 18) put on the view as DrawObjects puts it
	// (ProjectLeptons / 256 toward zero, less AdjustForZ, less
	// TacticalPos of TacticalClass::Instance) and, when that lies within
	// 360 pixels left and right and 180 up and down of view_bound, what is
	// drawn behind it (slot 67) and on top of it (slot 68) there, within
	// `clip`. Nothing calls it. Named by behavior.
	static void DrawObjectExtras(ObjectClass * object, RectangleStruct const * clip);

	// (?) 0x6DB210 (wave 26, w26c18; tactical/tacticaloccupation.cpp): the
	// cells' and objects' occupier links drawn on DSurface::Temp, for
	// debugging. Over every cell of the map (the cell walk): with a
	// FirstObject, a yellow (RGB_To_Int 255, 255, 0, in line) 3-by-3
	// square at the cell's centre on the view (GetCellCoords, CoordsToScreen
	// less TacticalPos, the square 1 up and left; slot 4 with
	// DSurface::ViewBounds) and a yellow line (slot 11) from that point to
	// the object's (slot 18 on it, the same way); with an AltObject, the
	// same in cyan (0, 255, 255) from the point 60 higher (the bridge).
	// Then for every object in the fourth notification list
	// (PointerExpiredNotification::NotifyInvalid_A8E360, the count read
	// once, last first) with a NextObject, a magenta (255, 0, 255) line
	// from the object's point to the next one's (CoordsToClient, its answer
	// dropped). Nothing is cut to the view but by the surface's slots.
	// Nothing calls it. Named by behavior.
	void DrawOccupierLinks();

	// (?) 0x6DB620 (wave 26, w26c08; tactical/tacticaloccupation.cpp): a
	// picture of the cells' occupation, for debugging. Over every cell of
	// the map (the cell walk) whose tile rectangle (CellClass::GetTileRect)
	// overlaps DSurface::ViewBounds: its centre (GetCellCoords) put on the
	// view (CoordsToScreen less TacticalPos, 2 up and left, moved down by
	// ViewBounds.Y), and a yellow 4-by-4 square (RGB_To_Int 255, 255, 0,
	// in line) filled on DSurface::Temp for each part of its
	// OccupationFlags: bit 2 10 to the right, bit 4 6 down, bit 3 10 to the
	// left, any of 0xE0 at the point; then for AltOccupationFlags (the
	// bridge over it) the same 60 higher, but bit 4 66 higher (6 up, not
	// down: quirk kept). Bits 0 and 1 draw nothing; the squares are not cut
	// to the view. Nothing calls it. Named by behavior.
	void DrawOccupationFlags();

	// The view's rectangle on the screen (YRpp: view_bound).
	// The tactical view the game draws through (YRpp TacticalClass::Instance).
	static TacticalClass * Instance;  // 0x887324

	static RectangleStruct view_bound;  // 0xB0CE28

	// (?) Pixels per lepton of height, computed by the static initializer
	// 0x6D1BB0-range code as sin(60 degrees) * 60 / [0xB0CD78] (about
	// 0.2030; the generated g_b0cd48 of game/initialvalues.h). Named by
	// behavior.
	static double & HeightToPixelFactor;  // 0xB0CD48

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

	WideChar ScreenText[64] = {}; // +0x24
	int EndGameGraphicsFrame = 0; // +0xA4
	int LastAIFrame = -1;         // +0xA8 the frame Update last ran in
	bool field_AC = false;        // +0xAC YRpp's name
	bool field_AD = false;        // +0xAD YRpp's name
	Point2D TacticalPos;          // +0xB0 the view's top-left on the map, in pixels
	Point2D LastTacticalPos{};    // +0xB8
	double ZoomInFactor = 1.0;    // +0xC0  YRpp name; 1.0 from the constructor 0x6D1C20; the ZoomIn / ZoomOut trigger actions store the rules factor or 1.0
	Point2D Point_C8{};           // +0xC8  YRpp's name: where a move of the view started (FocusOn)
	Point2D Point_D0{};           // +0xD0  YRpp's name: where it is going
	float field_D8 = 0.0f;        // +0xD8  YRpp's name: the fraction of the way taken per step (?)
	float field_DC = 0.0f;        // +0xDC  YRpp's name: the fraction done (?)
	int VisibleCellCount = 0;     // +0xE0
	CellClass * VisibleCells[800] = {}; // +0xE4 the cells RegisterCellAsVisible noted
	Point2D TacticalCoord1{};     // +0xD64
	int field_D6C = 0;            // +0xD6C YRpp's name
	int field_D70 = 0;            // +0xD70 YRpp's name
	Point2D TacticalCoord2{};     // +0xD74  YRpp's name: SetTacticalPosition stores the same point here
	bool field_D7C = true;        // +0xD7C YRpp's name
	bool Redrawing = false;       // +0xD7D set while redrawing (MapClass::RedrawSidebar sets it)
	RectangleStruct ContainingMapCoords{}; // +0xD80  YRpp's name: the corner cell of the view and its size in cells (UpdateViewOrigin)
	LTRBStruct Band{};            // +0xD90 the selection band's corners
	int MouseFrameIndex = 0;      // +0xDA0 counts up once each WaypointAnimationSpeed system ticks (Update)
	CDTimerClass StartTime;       // +0xDA4 YRpp's name: a countdown on SystemTimer's clock
	int SelectableCount = 0;      // +0xDB0 entries of TacticalSelectables in use
	Matrix3D Unused_Matrix3D;     // +0xDB4 YRpp's name: made by the constructor, read nowhere
	Matrix3D IsoTransformMatrix;  // +0xDE4 pixels to leptons
	int field_E14 = 0;            // +0xE14 YRpp's name
};
