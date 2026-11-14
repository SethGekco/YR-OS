#pragma once

#include "layer/layerclass.h"
#include "map/mapclass.h"
#include "runtime/timer.h"

class GadgetClass;
class HouseClass;
class Surface;
class ObjectClass;
class ObjectTypeClass;
struct IStream;
struct SHPStruct;

// The five drawing layers in Layer order (YRpp LayerClass::Array, the
// LayerClass array at 0x8A0360); declared here until
// src/layer/layerclass.h (the middle range's) declares it (MERGE).
extern LayerClass LayerArray[5];

// The map as displayed: the layer above MapClass in the GScreen /
// Display / Radar / ... hierarchy (YRpp DisplayClass.h). Only the fields
// the converted functions touch are declared, with their original offsets
// (MERGE: the rest; MapClass's own layout is partial, so the offsets here
// are documentation).
class DisplayClass : public MapClass
{
public:
	// The one map object (YRpp: MapClass::Instance, a MouseClass; this tree
	// declares the hierarchy as far as DisplayClass). MapClass::Instance is
	// a reference to it, so the cells and the placement state are one
	// object as in the executable.
	static DisplayClass Instance; // 0x87F7E8

	// Marks (or unmarks) the cells of the foundation being placed, centred
	// on `center`, as holding a building; cells off the map are skipped and
	// the zero cell means no placement.
	void MarkFoundation(CellStruct const * center, bool mark);

	// Takes `object` out of the drawing layers: out of its LastLayer when
	// it has one, then, if that failed to drop the layer, out of every
	// layer; LastLayer becomes None.
	void Remove(ObjectClass * object);

	// The tooltip text of gadget `id`: what the sidebar layer of the same
	// map object answers (0x6AC210; TabClass::Instance in this tree).
	// YRpp's name; a virtual in YRpp's DisplayClass (MERGE: the hierarchy
	// has no virtuals in this tree).
	WideChar const * GetToolTip(unsigned id);

	// (?) DisplayClass's own entry of slot 33 (YRpp DisplayClass::GetToolTip;
	// in this tree that name is the live entry's, 0x6D1800), reached from
	// RadarClass's: the tip of the battlefield under the mouse, for the
	// ids 500 to 900 only. Null while a drag is in progress (slot 26, the
	// live entry ScrollClass::DraggingInProgress). The mouse position less
	// the view's corner goes to ProcessClickCoords. With
	// ToolTipManager::DebugCellTips the cell coordinates "(x,y)" (leptons /
	// 256, toward zero; in CellTipBuffer). A cell not Mapped, with a game
	// window: "TXT_SHADOW". No object: null. A techno not the player's
	// that is cloaked (CloakState 2) on a cell the player does not sense,
	// or of an Invisible type: null. Otherwise a techno's GetUIName; for
	// any other object (its GetUIName is called and dropped) the cell's
	// CellClass::GetUIName. Named by behavior.
	WideChar const * GetCellToolTip(unsigned id);

	// (?) The cell coordinates tip GetCellToolTip formats (100 characters
	// up to the next variable). Named by behavior.
	static WideChar CellTipBuffer[100]; // 0x8A0630

	// Puts `object` into the drawing layer its InWhichLayer slot names
	// (after taking it out of the one it was in); the ground layer (2) is
	// kept sorted. LastLayer is set only when the layer took it. A null
	// object and Layer::None do nothing.
	void Submit(ObjectClass * object);

	// The base-proximity rule for placing a building of `type` for house
	// `houseIndex` with its foundation centred on `center`: some building
	// of that house with BaseNormal (or, with the build-off-ally option, an
	// ally's with EligibileForAllyBuilding) must stand within Adjacent + 1
	// cells of the footprint. Always passed for other houses than the
	// player's, in Armageddon mode, without a foundation, at the zero cell
	// or for a type that is not a building type.
	bool PassesProximityCheck(ObjectTypeClass * type, int houseIndex, CellStruct const * foundation,
		CellStruct const * center) const;

	// Makes `foundation` (a list of cell offsets ended by (0x7FFF, 0x7FFF),
	// or null for none) the foundation being placed: the cells of the old
	// one are unmarked, the list is copied into FoundationBuffer, the
	// top-left offset becomes minus half of (size - 1) in each direction and
	// the cells of the new one are marked around the current centre cell.
	void SetActiveFoundation(CellStruct const * foundation);

	// (?) Whether the building of `type` may be placed for house
	// `houseIndex` at `center` as far as the shroud goes (named by
	// behavior; the original C&C's "Passes_Shroud_Check"): for the
	// player's house (outside Armageddon mode, with a foundation, away from
	// the zero cell and for a building type) no cell of the type's
	// foundation (its width and its height without the bib, from `center`)
	// may be under shroud (MapClass::IsLocationShrouded of the cell's
	// centre at its ground height), unless the type turns into a tile
	// (ToTile). Every other case passes. Without a current player the
	// original reads through a null pointer; here that passes too.
	bool PassesShroudCheck(ObjectTypeClass * type, int houseIndex, CellStruct const * foundation,
		CellStruct const * center) const;

	// (?) Moves the placement cursor to `cell` and writes the cell it was
	// at to `result` (named by behavior; the original C&C's
	// "Set_Cursor_Pos"). The zero cell means "where the mouse is": the
	// mouse's position (WWMouseClass slot 13) inside DSurface::ViewBounds
	// is turned into a cell by the radar layer (slot 51, 0x653760; a zero
	// answer keeps the zero cell), outside it by
	// TacticalClass::CoordsToCell of the position relative to ViewBounds.
	// Without a foundation being placed the centre cell just becomes the
	// cell. Otherwise (outside Armageddon mode the cell goes through
	// TacticalClass's 0x6DA360 with the top-left offset added and taken
	// off again) an unchanged centre answers the cell itself; a new one
	// unmarks the old foundation (unless the old centre was the zero cell),
	// marks the new one (unless the new centre is the zero cell), becomes
	// the centre, and PlacementNearBase and PlacementUnshrouded are worked
	// out for the building being placed at the top-left cell.
	CellStruct * SetCursorPos(CellStruct * result, CellStruct const * cell);

	// The copy SetActiveFoundation keeps of the list it was given (the 120
	// cells at 0x8A041C; YRpp: "limited to 120 cells").
	static CellStruct FoundationBuffer[120];

	// (?) SetActiveFoundation for the second placement state (YRpp: "All
	// the Copies are used in the time between clicking and actual
	// execution"): the cells of the old copy are unmarked, the list is
	// copied into FoundationCopyBuffer, the top-left offset is recomputed
	// and the cells of the new one marked around the copy's centre cell.
	// Named by behavior.
	void SetActiveFoundationCopy(CellStruct const * foundation);

	// (?) MarkFoundation for the copy: sets or clears AltCellFlag::Unknown_4
	// on the cells of CurrentFoundationCopy_Data around `center`. Named by
	// behavior.
	void MarkFoundationCopy(CellStruct const * center, bool mark);

	// (?) What a click or a shot at `coords` means on the cell `cell`:
	// CellClass::GetSomeObject of that cell, on the ground (`alt` false).
	// Named by behavior.
	ObjectClass * GetObjectAt(CellStruct const & cell, CoordStruct const & coords) const;

	// What the view position `pixel` (relative to the battlefield's
	// corner) is on. `cell` and `coords` get the cell and the lepton
	// position under it (TacticalClass::CoordsToCell / ClientToCoords of
	// the position plus the view's corner; zero without a tactical view),
	// `shrouded` whether the cell is under shroud (and there is a game
	// window), `fogged` whether it is under fog of war (a building's own
	// IsFogged when the cell has one). For an uncovered cell `object` gets
	// what the pointer is on (TacticalClass::GetObjectAt), except an enemy
	// techno cloaked on a cell the player does not sense, an enemy of an
	// Invisible type, and an enemy building fully translucent on an
	// unsensed cell or of an InvisibleInGame type. False for a negative
	// position, without a tactical view and off the map; true otherwise.
	// `this` is not read: the global map answers (as in the executable).
	bool ProcessClickCoords(Point2D const * pixel, CellStruct * cell, CoordStruct * coords, ObjectClass ** object,
		bool * fogged, bool * shrouded) const;

	// (?) The object the view follows: ObjectToFollow while FollowObject is
	// set, else null. Named by behavior.
	ObjectClass * GetObjectToFollow() const;

	// (?) Makes the view follow `object`; null stops following. Named by
	// behavior.
	void SetObjectToFollow(ObjectClass * object);

	// Slot 37 of the map object's vtable as DisplayClass has it (the
	// layers above answer through RadarClass::RevealFogShroud, which
	// forwards here; the hierarchy has no virtuals in this tree): the
	// cell at `cell` is uncovered for `house`. It loses IsPlot and gains
	// EdgeRevealed, its gap-generator count goes up (`increase`) or down,
	// and its shroud and fog pictures are worked out again; a clear shroud
	// picture sets AltFlags NoFog and a clear fog picture CenterRevealed.
	// When anything changed, or the cell was not uncovered and mapped
	// before, it is noted for drawing and MapClass::RevealCheck runs.
	// With fog of war on, a cell uncovered for the first time loses its
	// fog (CellClass::CleanFog). Answers whether anything changed.
	bool RevealFogShroud(CellStruct const * cell, HouseClass * house, bool increase);

	// Slot 38: the fog lifts from the cell at `cell`. The cell gains
	// EdgeRevealed (and loses IsPlot), its fog picture is worked out
	// again, and so are those of the eight cells around it; see the
	// definition for what happens to each neighbour. Answers whether the
	// cell's own picture changed or it was fogged before.
	bool MapCellFoggedness(CellStruct const * cell, HouseClass * house);

	// Slot 39 (YRpp MapCellVisibility): the cell at `cell` is mapped for
	// `house` (AltFlags gains Mapped), its shroud picture is worked out
	// again (NoFog once nothing around it is covered), and so are those of
	// the eight cells around it, the way MapCell does for the shroud alone
	// (a neighbour left with nothing covered around it is mapped in turn
	// when it was not yet, else gets NoFog and the pictures of its own
	// eight neighbours again; an edge picture on a neighbour not yet mapped
	// maps it). When the cell's picture changed or it was not mapped
	// before, MapClass::RevealCheck runs. Answers whether its picture
	// changed or it was not mapped before.
	bool MapCellVisibility(CellStruct const * cell, HouseClass * house);

	// Slot 36 of the map object's vtable as DisplayClass has it (YRpp
	// MapCell; the layers above answer through RadarClass::MapCell, which
	// forwards here): the cell at `cell` is mapped for `house`. It gains
	// EdgeRevealed and Mapped (and loses IsPlot), and its shroud and fog
	// pictures are worked out again (a clear shroud picture sets AltFlags
	// NoFog, a clear fog picture CenterRevealed); then the shroud and the
	// fog pictures of the eight cells around it, each as MapCellFoggedness
	// does for the fog (a neighbour left with nothing covered around it is
	// mapped in turn when it was not yet, else gets its clear flag and the
	// pictures of its own eight neighbours again; an edge picture on a
	// neighbour not yet mapped maps it). When anything of its own changed,
	// or it was not uncovered and mapped before, MapClass::RevealCheck
	// runs; with fog of war on, a cell uncovered for the first time loses
	// its fog (CellClass::CleanFog). Answers whether anything of its own
	// changed or it was hidden before.
	bool MapCell(CellStruct const * cell, HouseClass * house);

	// The copy SetActiveFoundationCopy keeps (the 50 cells at 0x8A0298;
	// YRpp: "limited to 50 [!] cells").
	static CellStruct FoundationCopyBuffer[50];

	// (?) Slot 18 of the map object's vtable (MouseClass 0x5BDA80; YRpp
	// SetCursor): makes `cursor` the cursor asked for (MouseCursorLastIndex)
	// and shows it (slot 19). The hierarchy has no virtuals in this tree,
	// so the three cursor slots are plain members here.
	bool SetCursor(int cursor, bool miniMap);

	// Slot 19 (MouseClass 0x5BDC80; YRpp UpdateCursor): shows cursor
	// `cursor` of the cursor table, its minimap form when `miniMap` and the
	// cursor has one. False, with nothing done, when a cursor was shown
	// before and either there is no mouse shape or this very cursor in
	// this very form is showing. Otherwise the animation timer is started
	// over the cursor's Interval, the frame counter is cleared, and the
	// mouse is given the cursor's first frame with its hot spot (0, half
	// or all of the shape's width and height by the table's two codes);
	// the cursor and the form are remembered; true.
	bool UpdateCursor(int cursor, bool miniMap);

	// (?) Gives up the selection band: the tactical view's band corners are
	// zeroed (TacticalClass::ClearBand, when there is a view),
	// DraggingRectangle and the byte after it are cleared, BandJustEnded is
	// set and the default cursor is asked for (slot 18, SetCursor(0,
	// false)). Named by behavior.
	void CancelBand();

	// (?) The byte at 0xA8ED9D: set when a band selection ends (CancelBand,
	// 0x4AB9B0), cleared by the main loop (0x55D360) and read by the radar's
	// click code (0x6539D0). Named by behavior.
	static bool BandJustEnded;

	// Slot 45 (+0xB4; YRpp LeftMouseButtonClick; MouseClass keeps it): the
	// left button went down at `point` (in view pixels). With no sidebar
	// cursor mode (repair, power toggle, sell), no superweapon being aimed
	// (CurrentSWTypeIndex -1) and no building being placed, a selection
	// band may start there: unknown_bool_11D0 is set and both band corners
	// (unknown_11D4, unknown_11DC) become `point`. Otherwise nothing.
	void LeftMouseButtonClick(Point2D const * point);

	// Slots 30 and 31 (+0x78, +0x7C; YRpp Load / Save) as DisplayClass has
	// them: the five drawing layers (LayerArray) loaded from or saved to
	// `stream` in order. Load reads all five and answers what the last
	// one answered; Save stops at the first failure (a negative HRESULT)
	// and answers it, otherwise the last layer's answer.
	long Load(IStream * stream);
	long Save(IStream * stream);

	// Slot 34 (+0x88; YRpp InitGUI): the window InfoWindow names, when
	// there is one, is minimized (CloseWindow) and forgotten.
	void InitGUI();

	// (?) A window handle only InitGUI reads and clears (0xB73554): no
	// code of the executable stores one, so it stays null. Named by
	// behavior.
	static void * InfoWindow;

	// Slot 20 (MouseClass 0x5BDAA0; YRpp RestoreCursor): shows the cursor
	// asked for last (MouseCursorLastIndex), in its normal form.
	bool RestoreCursor();

	// The sell cursor mode: -1 toggles it, 0 switches it off, 1 on; any
	// other value leaves it. Nothing happens when that changes nothing or
	// while a building is being placed (CurrentBuildingType). Otherwise
	// the default cursor is set (slot 18), the other modes are switched
	// off, and the mode goes on only when the player owns a building: then
	// everything is deselected (MapClass::UnselectAll); else it is off and
	// the cursor is restored (slot 20).
	void SetSellMode(int mode);

	// The repair cursor mode, likewise (the other modes are switched off
	// before the default cursor is set).
	void SetRepairMode(int mode);

	// The power toggle cursor mode, as the sell mode (the default cursor
	// set before the other modes are switched off).
	void SetTogglePowerMode(int mode);

	// The beacon placing mode: -1 toggles, 0 off, 1 on, any other value
	// keeps, all from RepairMode (quirk kept: the repair mode is read where
	// the beacon mode is meant), then compared with PlaceBeaconMode.
	// Nothing happens when that changes nothing or while a building is
	// being placed. Switching on needs the player's house to have a beacon
	// left (BeaconManagerClass::CanPlaceBeacon); without one it switches
	// off. The other modes go off, the default cursor is set (slot 18);
	// on: everything is deselected; off: the cursor is restored (slot 20).
	void SetPlaceBeaconMode(int mode);

	// (?) Every techno on the map looks around again, for the player.
	// TechnoClass::Array is walked up to the count it had at the start;
	// null entries, objects in limbo and (with `skipBuildings`) buildings
	// are passed over. Named by behavior; HouseClass::MakeAlly / MakeEnemy
	// and MapClass::Reveal / Reshroud call it. `this` is not read.
	// - One whose house the player controls, once the player has
	//   discovered it: UpdateSight (slot 290) with nothing set, the shroud
	//   pictures around its position are worked out again
	//   (MapClass::RevealArea3 over LastSightRange + 3), and a
	//   GapGenerator type makes its gap (CreateGap, slot 261).
	// - A building of a house allied with the player, when [General]
	//   AllyReveal is on: UpdateSight with `unused` as its second
	//   argument, then the same RevealArea3; no gap.
	// - A building of a RevealToAll type: UpdateSight for the player
	//   (forHouse), then the same RevealArea3; no gap.
	// - Anything else: only the gap of a GapGenerator type.
	void UpdateAllSight(bool skipBuildings, bool unused);

	// (?) The reverse: every techno takes its recorded sight back
	// (vt_entry_48C, slot 291) and a GapGenerator type removes its gap
	// (DestroyGap, slot 262), walked and filtered like UpdateAllSight.
	// The player's own discovered technos call slot 291 with nothing set,
	// then DestroyGap; an allied building under AllyReveal calls slot 291
	// with `unused` as its second argument and keeps its gap; everything
	// else only loses its gap. Named by behavior.
	void RemoveAllSight(bool skipBuildings, bool unused);

	// One entry of the cursor table (YRpp MouseCursor), 0x1C bytes.
	struct MouseCursor
	{
		int Frame;      // +0x00  the first frame in the mouse shape
		int Count;      // +0x04
		int Interval;   // +0x08  frames (of the system timer) per step
		int MiniFrame;  // +0x0C  the first frame of the minimap form, -1 for none
		int MiniCount;  // +0x10
		int HotX;       // +0x14  0 left, 0x3039 centre, 0xD431 right
		int HotY;       // +0x18  0 top, 0x3039 middle, 0xD431 bottom
	};
	// The 86 cursors (YRpp MouseCursor::Cursors, 0x82D028), as the
	// executable's data has them.
	static MouseCursor const Cursors[86];

	// (?) The mouse shape the cursors are frames of (0xABF294), whether a
	// cursor was shown yet (0xABF2DD) and the cursor animation's timer on
	// the system clock (0xABF2A0). Named by behavior.
	static SHPStruct * MouseShape;
	static bool CursorShown;
	static CDTimerClass CursorTimer;

	CellStruct CurrentFoundation_CenterCell{};          // +0x1174
	CellStruct CurrentFoundation_TopLeftOffset{};       // +0x1178
	CellStruct * CurrentFoundation_Data = nullptr;      // +0x117C  offsets ended by (0x7FFF, 0x7FFF)
	bool PlacementNearBase = false;                     // +0x1180  YRpp unknown_1180: what PassesProximityCheck said at the cursor
	bool PlacementUnshrouded = false;                   // +0x1181  YRpp unknown_1181: what PassesShroudCheck said there
	CellStruct CurrentFoundationCopy_CenterCell{};      // +0x1182
	CellStruct CurrentFoundationCopy_TopLeftOffset{};   // +0x1186
	CellStruct * CurrentFoundationCopy_Data = nullptr;  // +0x118C  offsets ended by (0x7FFF, 0x7FFF)
	ObjectClass * CurrentBuildingCopy = nullptr;        // +0x1190
	ObjectTypeClass * CurrentBuildingTypeCopy = nullptr; // +0x1194
	int CurrentBuildingOwnerArrayIndexCopy = 0;         // +0x1198
	bool FollowObject = false;                          // +0x119C
	ObjectClass * ObjectToFollow = nullptr;             // +0x11A0
	ObjectClass * CurrentBuilding = nullptr;            // +0x11A4  the building being placed
	ObjectTypeClass * CurrentBuildingType = nullptr;    // +0x11A8  and its type
	int CurrentBuildingOwnerArrayIndex = 0;             // +0x11AC  YRpp's name: the house it is placed for
	bool RepairMode = false;                            // +0x11B0  the cursor modes of the sidebar's buttons
	bool SellMode = false;                              // +0x11B1
	bool PowerToggleMode = false;                       // +0x11B2
	bool PlanningMode = false;                          // +0x11B3
	bool PlaceBeaconMode = false;                       // +0x11B4
	int CurrentSWTypeIndex = -1;                        // +0x11B8  (?) a superweapon type being aimed, -1 for none (the constructor's -1; not Unsorted::CurrentSWType)
	bool DraggingRectangle = false;                     // +0x11CF  YRpp's name: a selection band is being dragged
	bool unknown_bool_11D0 = false;                     // +0x11D0  YRpp's name: a band may start (LeftMouseButtonClick)
	Point2D unknown_11D4{};                             // +0x11D4  YRpp's name: (?) where the band started
	Point2D unknown_11DC{};                             // +0x11DC  YRpp's name: (?) the band's other corner
	// The MouseClass part (YRpp's names; the offsets are the code's, four
	// bytes above the ones YRpp's layout gives).
	bool MouseCursorIsMini = false;                     // +0x555C
	int MouseCursorIndex = 0;                           // +0x5560  the cursor showing
	int MouseCursorLastIndex = 0;                       // +0x5564  the cursor asked for last (SetCursor)
	int MouseCursorCurrentFrame = 0;                    // +0x5568

	// The width and height in cells of a building foundation: a list of
	// cell offsets ended by (0x7FFF, 0x7FFF). An empty list gives 1 x 1, a
	// null list 0 x 0.
	static void FoundationBoundsSize(CellStruct * result, CellStruct const * foundation);

	// (?) The shroud grows back by one step (the GrowShroud trigger
	// action): every mapped cell without NoFog is marked FlagToShroud, then
	// each marked cell is unmarked and shrouded (ShroudCell), the ground
	// layer's objects are seen again (SeeGroundObjects(false, 0)) and a
	// redraw is asked for (mode 1). Named by behavior.
	void GrowShroud();
	// (?) `cell` (when legal and mapped) loses Mapped and NoFog and its
	// eight neighbours NoFog; each is noted for the tactical view
	// (RegisterCellAsVisible). Named by behavior.
	void ShroudCell(CellStruct const & cell);
	// (?) The techno objects of the ground layer (no building with
	// `skipBuildings`) are seen again: the current player's own when he has
	// discovered them (slot 72 See(0, `seen`)); with [General] AllyReveal
	// an ally's building (See(`seen`, 0)). Named by behavior.
	void SeeGroundObjects(bool skipBuildings, unsigned seen);

	// The screen's button list, the gadgets input goes to (YRpp
	// GScreenClass::Buttons, the global at 0xA8EF54).
	static GadgetClass * Buttons;
	// GScreenClass slots 11 to 13, the same functions in every layer of the
	// map object. Plain members here because the map hierarchy has no
	// virtuals in this tree (MERGE: GScreenClass slots once it has them).
	// Slot 11 (?): whether `gadget` is in the Buttons list, that is, its
	// list's head is Buttons.
	bool IsButtonListed(GadgetClass * gadget);
	// Slot 12: puts `gadget` at the end of the Buttons list (or makes it the
	// list); false when it is listed already.
	bool AddButton(GadgetClass * gadget);
	// Slot 13: takes `gadget` out of the Buttons list, which becomes what is
	// left of it; false when it is not listed.
	bool RemoveButton(GadgetClass * gadget);

	// (YRpp GScreenClass::UpdatePrimarySurface, also DoBlit; a __fastcall
	// static: `mouseCaptured` in CL, `surface` in EDX) Shows `rect` of
	// `surface` (all of it for null) on the screen: DSurface::Primary's
	// rectangle at the window's client corner on the screen
	// (GetClientRect, ClientToScreen; nothing when either fails), the
	// surface's size, takes it (slot 2, CopyFromPart; the last flag set
	// unless a modal dialog is open, Unsorted::WSDialogCount). The screen
	// shake (MapClass ScreenShakeX/Y) moves the picture and shortens it
	// by as much; the gap left on the screen is filled black. Without the
	// sidebar on the right (GameOptionsClass SidebarMode, or 0xA8ED6B) the
	// picture moves right by the width the sidebar surface can take, up to
	// what the window has beside the picture. A zoomed tactical view
	// (TacticalClass::ZoomInFactor not 1.0) shows the middle 1/zoom of the
	// surface instead of `rect`. While the tactical view is shown and
	// neither the screen shakes up or down, a tooltip shows nor
	// KeepBottomStrip is set, the bottom strip's height (BottomStripRect)
	// is left off both rectangles. With `mouseCaptured` the cursor is
	// drawn on `surface` first (WWMouseClass slot 15) and taken off after
	// a 50 ms wait (Sleep, slot 16).
	static void UpdatePrimarySurface(bool mouseCaptured, Surface * surface, RectangleStruct * rect);

	// GScreenClass slot 17 (+0x44, YRpp vt_entry_44), the body of every
	// layer's entry: unless the chrono effect is drawing its snapshot
	// (ChronoScreenEffect::DrawingSnapshot), DSurface::Composite is shown
	// on the screen (UpdatePrimarySurface without the mouse, all of it)
	// and the flag cleared. It reads nothing of the map object: static, so
	// that MapClass's slot (its pending body in map/mapclass.cpp) can call
	// it. The Direct3D scene the executable begins and ends first
	// (0x8A0DF0, the device at 0x8A0DF8, the helpers 0x4A33A0 to
	// 0x4A3840) is never there: the flag that guards it is only ever
	// cleared (WinMain, 0x6BB9A0), so that branch is left out.
	static void vt_entry_44();

	// (?) 0x884D2E: when set, UpdatePrimarySurface keeps the bottom strip
	// on the screen. No converted code sets it. Named by behavior.
	static bool KeepBottomStrip;

	// (?) 0xB0FC58: the rectangle of the strip at the bottom of the screen
	// (the command bar; {0, height - 32, width - 168, 32}, allocated by
	// 0x72FC60, the upper range's, not converted: MERGE). Only its
	// height (+0xC) is read here. Named by behavior.
	static RectangleStruct * BottomStripRect;
};
