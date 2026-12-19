#pragma once

#include "platform/systemcall.h"
#include "layer/layerclass.h"
#include "map/mapclass.h"
#include "map/waypointpathclass.h"
#include "runtime/timer.h"

class CCINIClass;
class GadgetClass;
class HouseClass;
class Surface;
class ObjectClass;
class ObjectTypeClass;
struct IStream;
struct SHPStruct;
struct WaypointClass;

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
	// The one map object seen as its display layer: MouseClass::Instance
	// (map/mouseclass.h), whose class chain is GScreenClass, MapClass,
	// DisplayClass, RadarClass, PowerClass, SidebarClass, TabClass,
	// ScrollClass, MouseClass as in the executable. Every layer's Instance
	// is a reference to that object.
	static DisplayClass & Instance; // 0x87F7E8

	// MapClass's constructor (0x565090) first; then the foundation centres
	// (+0x1174, +0x1182) the zero cell 0x8A03F8, the owner indexes
	// (+0x1198, +0x11AC) and the aimed superweapon (+0x11B8) -1, every other
	// field from +0x1178 to +0x11E0 zero; PlaceShape and ShadowShape null
	// and the word at 0x8A0418 (nothing reads it) zero.
	DisplayClass();

	// The display layer adds nothing to destroy: its deleting destructor
	// (slot 4 of vtable 0x7E6114) runs MapClass's (0x5652C0) and frees the
	// object with flag 1.
	~DisplayClass();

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
	// executable reads through the null (FIX ShroudCheckNoPlayer: passes).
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

	// (?) The lighting of the whole map from scratch: the light converts
	// are made again (LightConvertClass::ResetAll), the stand-in cell
	// (MapClass::InvalidCell) forgets its own, and every cell of the
	// global map takes plain numbers (CellClass::InitLightConvert with
	// none, scale 0x10000, 0, and 1000 three times); then the sidebar is
	// redrawn (RedrawSidebar(1)). Scenario lighting changes (0x4E1DE0,
	// 0x55FAA0) call it on the map object. Named by behavior.
	void ResetAllLighting();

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

	// Slot 46 (+0xB8; YRpp ConvertAction): sets the cursor for `action`
	// (the action the selection would take) over `cell`, which is
	// `shrouded` or not and holds `object` (or null). First, unknown_bool_11D0
	// is cleared and a techno `object` is marked hovered over
	// (IsMouseHovering), unless it is a building of an InvisibleInGame type
	// or the game is in Armageddon mode. In planning mode a moved waypoint
	// (unknown_11BC) is put on the centre of a usable cell without a
	// planning waypoint, at the ground's height there (a bridge head's
	// cell one bridge higher). Over a planning waypoint the moves (1, 2)
	// become 0x2D, the attacks (5, 6) 0x31 and 3, 9, 0xB 0x32. The mouse
	// palette's colour 1 is saved (SavedMouseColor) the first time; then
	// its colours 1 to 8 become those of a planning path's colours
	// (ColorMouseForPath): the house's selected path for 0x2A, 0x2B and
	// 0x2F; the waypoint's path for 0x2C to 0x2E and 0x31 to 0x33 (made the
	// selected one outside planning mode); otherwise the first colours,
	// the selected path forgotten outside planning mode. The action
	// passes through 0x70F0B0 (Seam::sub_70F0B0), then picks the cursor
	// (slot 18, `miniMap` passed on) by the two tables of the definition,
	// one for a shrouded cell and one for a clear one. The answer is the
	// cursor's (SetCursor), or true for 0x1C on a clear cell, which sets
	// none.
	bool ConvertAction(CellStruct const & cell, bool shrouded, ObjectClass * object, int action, bool miniMap);

	// The mouse action over `cell` holding `object` (or null) (YRpp's name
	// and parameters; non-virtual, and it reads the one map object's
	// fields, Instance, not `this`'s). With a selection (ObjectClass::
	// CurrentObjects not empty) it is the selected object's that should
	// act (ObjectClass::SelectedObjectFor, on `object`, else on `cell`):
	// its MouseOverObject(object, false), or without an object its
	// MouseOverCell(cell, the low byte of `flags`, false). Otherwise,
	// starting from 0 (none):
	//  - The object may be told apart unless it is a techno not the
	//    player's that is cloaked (CloakState 2) on a cell the player does
	//    not sense, or of an Invisible type; nor an enemy building at
	//    translucency 15 on a cell the player does not sense. When it may,
	//    7 (select) for an object that CanBeSelected, unless it is a
	//    fogged building or a spawned techno; then 0x3D over a beacon
	//    (BeaconManagerClass::BeaconAt the cell's centre at its level).
	//  - Repair mode: 10 for the player's object that CanBeRepaired, else
	//    0xF.
	//  - Power toggle mode: 0x21 for the player's selectable building, not
	//    IsStrange, of a TogglePower type that drains power (Drain above 0)
	//    or needs it (Powered); else 0x22.
	//  - Planning mode (the planning waypoint under the cell, of the
	//    player's house, and its path): 0x30 while a waypoint is being
	//    moved (unknown_11BC); with a force-select key down (either of the
	//    two game options' keys), over a waypoint of the selected path
	//    that has room and a waypoint after it: 0x2F; over any waypoint
	//    0x2E; with a selected path that has room, on a usable cell (level
	//    checked) 0x2A; else 0x2B.
	//  - Beacon mode: 0x3C.
	//  - Sell mode: for the player's object that CanBeSold, 0xC for a
	//    building that is not IsStrange and 0xE otherwise; without one,
	//    0xC on a cell neither shrouded nor fogged (its centre at the
	//    ground's height) with a wall of the player's (an overlay of a
	//    Wall type, its WallOwnerIndex the player's house), else 0xE.
	//  - Aiming a superweapon (CurrentSWTypeIndex): the type's
	//    MouseOverObject(cell, object) when it is not 0.
	// Then 0 over a planning waypoint becomes 0x2C; and while a building
	// is being placed (CurrentBuildingType) the answer is 0.
	int DecideAction(CellStruct const & cell, ObjectClass * object, unsigned flags);

	// (?) Colours 1 to 8 of the mouse palette (WWMouseClass::MousePalette's
	// PaletteData) become the eight WAYPOINT.PAL colours of planning path
	// `pathIndex` (path % 12 times 8 on; -1 the first eight), packed
	// for the display (Drawing::RGB_To_Int). Named by behavior; a static
	// function in the executable (TacticalClass's planning-path drawing,
	// 0x6DAD60, calls it; ConvertAction has it in line).
	static void ColorMouseForPath(int pathIndex);

	// (?) ConvertAction's planning step on its own: over a planning
	// waypoint of the player (HouseClass::GetPlanningWaypointAt on
	// CurrentPlayer) the moves (1, 2) become 0x2D, the attacks (5, 6) 0x31
	// and 3, 9 and 0xB 0x32; any other action, or no waypoint there, as it
	// was. ECX is not read. No caller in the executable. Named by behavior.
	static int PlanningAction(int action, CellStruct const * cell);

	// Slot 48 (+0xC0; YRpp LeftMouseButtonUp): the left button went up
	// over `cell` (at `coords`, not read) holding `object`, the selection
	// to take `action`. An object the player cannot see (slot 26 answers 5)
	// counts as none in a started, active game outside Armageddon mode.
	// - While a building is being placed (CurrentBuilding): over a building
	//   type, PlacementNearBase is worked out again at the cell plus the
	//   foundation's top-left offset (PassesProximityCheck), and set when
	//   `object` is a building that can take the type as an upgrade. Unless
	//   both PlacementNearBase and PlacementUnshrouded hold, EVA says
	//   EVA_CannotDeployHere and that is all. Otherwise a Place event (the
	//   object's kind, the type's index, naval for a Naval techno type, the
	//   offset cell) is queued, the sidebar's tab object is cleared (for a
	//   building), and outside Armageddon mode the placement state moves
	//   to the copies, the copy's foundation becomes the type's (with its
	//   bib), the foundation is dropped and the placement is forgotten.
	// - Otherwise a selection band being dragged ends: the view redraws
	//   (Redrawing), without the shift key (0x10) everything is deselected
	//   when the band holds something selectable (or else the click goes
	//   on as below), the band selects (0x6D9FF0 with SelectBandObject),
	//   the selection timer starts (TechnoClass::StartTimer_B0EA80), the
	//   default cursor is set, and BandJustEnded. Then by action: 8 over an
	//   object while the first selected object's house is the player's
	//   toggles the object's selection (or, selecting by type, its type's)
	//   and orders the selection; 8 otherwise counts as 7; 7 and 0 select
	//   `object` (0 only one that can be selected and is not), unless it is
	//   another house's building fully faded (Translucency 15) the player's
	//   sensors do not see, deselecting everything first and setting the
	//   default cursor. 0x3D selects the beacon at the cell's centre; the
	//   sidebar and special actions (8, 0xA, 0xC to 0xF, 0x14, 0x21, 0x22,
	//   0x25 to 0x29, 0x3A, 0x3C, 0x41 to 0x46, 0x48) and the others the
	//   planning checks (0x639040, 0x639130) allow order the selection
	//   (OrderSelection) and start the selection timer, then: 0x21 queues
	//   a power toggle for a building, 0x3C places a beacon (not for an
	//   observer) and leaves the beacon mode, 0xA queues a repair of a
	//   building, 0xD the sale of a unit or aircraft, 0xC the sale of the
	//   object or else the cell; and a superweapon whose Action is the
	//   action is fired at the cell (SpecialPlace). unknown_bool_11D0 is
	//   cleared after the clicks, and Game::SelectionCommandFlag on every
	//   way out (0x731CF0). `miniMap` goes to the cursor calls.
	void LeftMouseButtonUp(CoordStruct const & coords, CellStruct const & cell, ObjectClass * object, int action,
		bool miniMap);

	// (?) Every selected object takes the order at `cell` (first moved
	// into the usable area, MapClass::ClampToUsableArea), outside
	// Armageddon mode: each is told the planning waypoint there (path and
	// index; -1 and 0 without one) through slot 105, and a foot's
	// unknown_bool_430 is cleared. Then, with `object`, each clicks it
	// (ObjectClickedAction with its MouseOverObject action); else for
	// `action` 1, 0x33 and 2 each clicks the cell (CellClickedAction with
	// its MouseOverCell action, the cell as both cells), for any other
	// action with (-1, -1) as the second cell. MoveFeedback is off after
	// each order and on at the end. Named by behavior.
	void OrderSelection(ObjectClass * object, CellStruct cell, int action);

	// (?) The selection band's handler for each object inside it: an object
	// of a house the player controls that can be selected, now, and is not
	// in limbo is selected (slot 83); when that worked, MoveFeedback is
	// turned off. A function taking the object in ECX in the executable.
	// Named by behavior.
	static void SelectBandObject(ObjectClass * object);

	// Slot 45 (+0xB4; YRpp LeftMouseButtonClick; MouseClass keeps it): the
	// left button went down at `point` (in view pixels). With no sidebar
	// cursor mode (repair, power toggle, sell), no superweapon being aimed
	// (CurrentSWTypeIndex -1) and no building being placed, a selection
	// band may start there: unknown_bool_11D0 is set and both band corners
	// (unknown_11D4, unknown_11DC) become `point`. Otherwise nothing.
	void LeftMouseButtonClick(Point2D const * point);

	// Slot 44 (+0xB0; YRpp RightMouseButtonClick) as the layers up to
	// TabClass have it: nothing (a bare `ret 4`). ScrollClass's
	// (0x693880) calls it first.
	void RightMouseButtonClick(Point2D const * point);

	// Slot 43 (+0xAC; YRpp vt_entry_AC) as every layer has it: nothing (a
	// bare `ret 4`).
	void vt_entry_AC(int unknown);

	// Slot 16 (+0x40; YRpp GScreenClass::Draw) as GScreenClass, MapClass
	// and DisplayClass have it: nothing (a bare `ret 4`, display/
	// displaystubs.cpp; the layers above have their own).
	void Draw(int unknown);

	// Slot 26 (+0x68; YRpp MapClass::DraggingInProgress) as MapClass,
	// DisplayClass, RadarClass, PowerClass, SidebarClass and TabClass have
	// it: false (`xor al, al`). ScrollClass's own is the live entry.
	bool DraggingInProgress() const;

	// MouseClass's slot 40 (+0xA0; YRpp GetLastMouseCursor, pure in
	// DisplayClass): the cursor asked for last (MouseCursorLastIndex).
	int GetLastMouseCursor() const;

	// Slot 32 (+0x80; YRpp LoadFromINI; no layer above overrides it): the
	// map of a scenario file (display/displayini.cpp). The file's read
	// position goes back to the start. [Map] Size (the default 1, 1, 50,
	// 50 is handed over, but INIClass::Read4Integers answers 0, 0, 0, 0
	// for a missing entry) becomes the map: the cell vector set up (InitCells, slot 24) and the
	// cells made (CreateEmptyMap(size, true, 0, true), slot 28, RadarClass's).
	// Every cell of the walk gets a tile drawn by the scenario's randomizer
	// (the clear tile; Fill=Water, case ignored: WaterSet and the three
	// after it), [Map] Level (default 0) more on its level (a byte, it
	// wraps) and SubTileIndex 0. [Map] Theater (default 0) becomes the
	// scenario's theater and is handed to GScreenInit (slot 6). Progress 63
	// and the game's idle work (Game::CallBack). The theater's types: the
	// terrain types; the theater's tiles read (0x545150) unless it is the
	// theater last loaded (then their use counts cleared); the scenario's
	// UniqueID is then the value it had before the terrain types plus
	// 10,000 (what those two counted is dropped); the overlay, building and
	// animation types and the smudge types. Progress 65. The scenario's
	// waypoints; when the home waypoint (HomeCell) is not defined it is set
	// to the cell (W + H) / 2 on both axes (MapRect, toward zero). The
	// cell of the home waypoint (the alternate one, AltHomeCell, when
	// global variable 0 is set) becomes View4, View3, View2 and View1 and
	// the view is centred on it (the cell's centre, height 0). Each key of
	// [CellTags] is a cell number (X = n % 128, Y = n / 128 for
	// ScenarioClass::NewINIFormat below 4, else X = n % 1000, Y = n /
	// 1000; C division) and its value a tag type's name (made when not
	// known): when the cell has no tag yet, the type's tag (TagClass::
	// GetInstance; none: nothing) is given the cell as its default
	// coordinates and attached to the cell. Progress 67. The map's
	// packs IsoMapPack, IsoMapPack2 .. IsoMapPack5 (uuencoded, read into
	// a 640 x 400 two-byte scratch surface's block, at most its size) each
	// read when present (Read_IsoMapPack .. Read_IsoMapPack5). Progress 68.
	// The tiles the map shows (LoadMapTiles(all: ArmageddonMode or
	// unknown_A8ED5D, rmg: the scenario's IsRandom)). Progress 69. [Map]
	// LocalSize (MapRect handed over as the default; missing: 0, 0, 0, 0)
	// becomes VisibleRect and is handed to the radar (SetVisibleRect); the lowest cell level worked out
	// (LowestCellLevel); the theater the last loaded.
	void LoadFromINI(CCINIClass & ini);

	// (?) The other way, the map into a scenario file
	// (display/displayiniwrite.cpp; the scenario's writer 0x687E31 calls it
	// on Instance): [Map] emptied, its Theater (the scenario's, WriteTheater),
	// Size (MapRect) and LocalSize (VisibleRect); the scenario's waypoints
	// (ScenarioClass::WriteWaypoints); [CellTags] emptied, then for every
	// cell of the 512 x 512 grid (rows outer) whose tag has a type, the key
	// y * 1000 + x ("%d") with the type's ID. Then the tiles: the
	// alternate surface's whole block (height x width x bytes per pixel,
	// asked in that order, locked at 0, 0) becomes a BufferPipe that
	// Instance's (not `this`'s) Write_IsoMapPack5 fills; [IsoMapPack] and
	// [IsoMapPack2] to [IsoMapPack5] emptied, and when the pack wrote bytes
	// they go into [IsoMapPack5] (WriteUUBlock) from the block locked again
	// (then unlocked). The first lock is unlocked last. Named by behavior.
	void WriteToINI(CCINIClass & ini);

	// (?) The byte at 0xA8ED5D (no name in YRpp): while it is set, the
	// main menu (0x52D9A0) goes straight to its case 8 and the scenario
	// start (0x683AB0) takes the scenario name from 0xA83E48; LoadFromINI
	// hands LoadMapTiles `all` (as in Armageddon mode). MERGE: a game global
	// (beside Unsorted::ArmageddonMode, 0xA8ED6B); declared here until its
	// owner names it.
	static bool unknown_A8ED5D; // 0xA8ED5D

	// Slot 47 (+0xBC; YRpp LeftMouseButtonDown): the left button is held at
	// `point` (view pixels). While a band is being dragged (and not in
	// planning or beacon mode): the point held to the view (0 ..
	// DSurface::ViewBounds' width and height less one) becomes the band's
	// end (TacticalClass::SetBandEnd, with Redrawing set) when it differs
	// from unknown_11DC. Otherwise, while a band may start: once the point
	// is more than 4 pixels from the band's start (the distance truncated;
	// Math::sqrt) dragging begins (DraggingRectangle set, unknown_bool_11D0
	// cleared), and outside planning and beacon mode the tactical view's
	// band starts at the start point (SetBandStart, Redrawing set) and the
	// map's cursor becomes the default one (DisplayClass::Instance's
	// UpdateCursor(0, false)).
	void LeftMouseButtonDown(Point2D const & point);

	// Slot 49 (+0xC4; YRpp RightMouseButtonUp, ScrollClass 0x693840 calls
	// it when no scroll drag was under way): the right button lets go of
	// the first of these, in this order: a techno being placed
	// (CurrentBuilding with AbstractFlag::Techno: building, type and house
	// forgotten, the house index -1, no foundation), the repair, sell and
	// power toggle modes, a superweapon being aimed (CurrentSWTypeIndex
	// back to -1), the planning mode (SetWaypointMode(0, false)) and the
	// beacon mode; with none of them the selection is dropped
	// (MapClass::UnselectAll). Then the default cursor (SetCursor(0)).
	// `unused` is not looked at.
	void RightMouseButtonUp(unsigned unused);

	// (?) The object after `object` that the player may pick (the TS++
	// name Next_Object): the Top, Air and Ground layers (the order at
	// 0x82003C) are each walked from their last object to their first,
	// and a techno counts when IsSelectable and CanBeSelectedNow say yes.
	// Answers the first one after `object` (the first of all for a null
	// one), else, past the end or with `object` not among them, the first
	// of all; null when none counts. Named after TS++.
	ObjectClass * NextObject(ObjectClass * object) const;

	// Slot 5 (+0x14, One_Time) as DisplayClass has it: MapClass's first,
	// then PLACE.SHP and SHADOW.SHP are taken from the mix files
	// (MixFileClass::Retrieve, not as shapes) into PlaceShape and
	// ShadowShape, and the battlefield is set to the tactical view's
	// rectangle (TacticalClass::ViewBounds, a copy handed to slot 42,
	// Set_View_Dimensions). RadarClass::One_Time calls it first.
	void One_Time();

	// Slot 7 (+0x1C, Init_Clear) as DisplayClass has it: MapClass's first,
	// then no building is being placed (CurrentBuilding, its type and the
	// foundation offsets forgotten, not freed; the owner -1), no
	// superweapon aimed (-1), the repair, sell and power toggle modes off,
	// no band dragged or about to start, and every drawing layer emptied
	// (LayerArray, slot 3 Clear). RadarClass::Init_Clear calls it first.
	void Init_Clear();

	// The placement grid's and the shadow's shapes (0x8A03FC, 0x8A072C):
	// One_Time loads them. Named by behavior (?).
	static void * PlaceShape;
	static void * ShadowShape;

	// Slots 30 and 31 (+0x78, +0x7C; YRpp Load / Save) as DisplayClass has
	// them: the five drawing layers (LayerArray) loaded from or saved to
	// `stream` in order. Load reads all five and answers what the last
	// one answered; Save stops at the first failure (a negative HRESULT)
	// and answers it, otherwise the last layer's answer.
	long Load(IStream * stream);
	long Save(IStream * stream);

	// The loading constructor's DisplayClass part (0x6AC840, YRpp
	// DisplayClass(NoInitClass)): MapClass's (MapClass::ConstructNoInit)
	// and the saved mouse colour (SavedMouseColor, +0x11CC .. +0x11CE)
	// zero. MouseClass::Load runs it (through SidebarClass's) over the
	// object its image was read into.
	void ConstructNoInit();

	// Not a game function: the map object's writer (MouseClass::Save,
	// 0x5BE6D0, slot 31 of its own vtable 0x7E1964) for the callers that
	// reach the object as a DisplayClass (Game::Save_All, which drops its
	// answer). Forwards to MouseClass::Instance.Save.
	long Save_Mouse(IStream * stream);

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

	// The planning (waypoint) mode (YRpp MapClass::SetWaypointMode): the
	// mode is worked out from PlanningMode as for the sell mode; nothing
	// happens when that changes nothing or while a building is being
	// placed. The other four modes go off (no cursor is set) and the
	// player's house is asked for a free planning path
	// (HouseClass::FindFreePlanningPath). On: without a free path, unless
	// `keepPath` and the house has a path selected, the mode stays off (the
	// cursor restored, slot 20, no waypoint being moved); otherwise it is
	// on, the free path becomes the house's selected one unless
	// `keepPath`, and everything is deselected. Off: the cursor is
	// restored, and a waypoint being moved is put back where it stood
	// (MovedWaypointStart), forgotten, and the mouse shown again
	// (WWMouseClass slot 4).
	void SetWaypointMode(int mode, bool keepPath);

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

	// (?) 0x4ADA30: the map's state packed into `buffer`; answers the bytes
	// written. The scenario's Theater (+0x1258 of ScenarioClass::Instance,
	// unchecked), MapRect and VisibleRect (eight words); a word left for
	// the waypoint count, then each waypoint the scenario defines
	// (IsDefinedWaypoint, of 0 .. 701): its number and its cell as
	// X + Y * 1000 (GetWaypointCoords, asked twice); the count. Then a word
	// left for the cell count and, for every cell of the map (the cell
	// walk, CellIteratorReset / CellIteratorNext), 21 bytes packed: its
	// MapCoords, IsoTileTypeIndex, SubTileIndex, Level, SlopeIndex,
	// OverlayTypeIndex, OverlayData, IsIceGrowthAllowed and its tag's type
	// (0 without a tag or type); the count. Nothing calls it. Modelling:
	// the tag type's pointer is kept to its low 32 bits on the 64-bit host
	// (Unpack_State does not read it back). Named by behavior.
	int Pack_State(void * buffer) const;

	// (?) 0x4ADBA0: Pack_State's buffer read back: Theater, the two
	// rectangles, each waypoint (SetWaypoint, its cell split at 1000; the
	// waypoints not listed keep theirs), then the cells in the walk's order
	// (their IsoTileTypeIndex, SubTileIndex, Level, SlopeIndex,
	// OverlayTypeIndex, OverlayData and IsIceGrowthAllowed; the coordinates
	// and the tag are passed over, and the cell count is not read: the
	// walk runs to the map's end, reading past the data when the map has
	// more cells than were packed). Nothing calls it. Named by behavior.
	void Unpack_State(void const * buffer);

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
	// YRpp's name (a DWORD there): (?) the planning waypoint being moved;
	// ConvertAction puts it on the cell under the mouse in planning mode.
	WaypointClass * unknown_11BC = nullptr;             // +0x11BC
	// (?) Where that waypoint stood when its move began (SetWaypointMode
	// puts it back there when planning ends).
	WaypointClass MovedWaypointStart{};                 // +0x11C0
	// (?) The mouse palette's colour 1 as ConvertAction first found it
	// (red, green, blue: YRpp's unknown_bool_11CC, 11CD and 11CE); all
	// three zero until then.
	ColorStruct SavedMouseColor{};                      // +0x11CC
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
	// (?) The techno objects of the ground layer that sight `coords` are
	// seen again (slot 72 See(0, 0)): the current player's own when he has
	// discovered them, and with [General] AllyReveal an ally's building;
	// one sights it when the distance (the square root of the summed
	// squares, truncated) is at most its type's Sight cells (x 256) plus
	// `extra`. Nothing calls it in the executable; a static (no this, the
	// two arguments popped). Named by behavior.
	static void SeeGroundObjectsNear(CoordStruct const & coords, int extra);
	// (?) The fog grows back by one step (LogicClass::AI every FogRate
	// minutes with fog of war; the middle range's seam calls it Fog_Step):
	// every cell of the map walk (CellIteratorReset / Next) that is
	// EdgeRevealed but not CenterRevealed is marked IsPlot (0x40); the
	// ground layer's objects are seen again (SeeGroundObjects(false, 1));
	// then each marked cell is unmarked and fogged (FogCell at its
	// MapCoords). Named by behavior.
	void GrowFog();
	// (?) `cell` (when legal) is fogged: its Foggedness becomes -2 and it
	// loses CenterRevealed and EdgeRevealed (noted for the tactical view
	// when Mapped). Each of its eight neighbours takes its fog edge picture
	// again (TacticalClass::GetOcclusion of the neighbour's MapCoords with
	// fog): one now hidden completely (-2) that was not is fogged the same
	// way (recursively); otherwise a picture (0 or more) that differs, or
	// any picture of a CenterRevealed neighbour, is taken when the
	// neighbour's Foggedness is -1 or more, with CenterRevealed cleared,
	// EdgeRevealed set and the neighbour noted. A cell that was revealed
	// (either bit) then falls under the fog (CellClass::FogCell). Named by
	// behavior.
	void FogCell(CellStruct const & cell);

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

	// Slot 8 (+0x20, Init_IO) as DisplayClass has it: the GScreen part's
	// first (0x4F42E0: the button list forgotten); then, outside
	// Armageddon mode, the battlefield's gadget (DisplayTacticalClass::
	// Instance, 0x8A06F8) unlinked (LinkClass::Zap: its neighbours
	// forgotten, not told) and put on the list (slot 12, AddButton; its
	// answer dropped). RadarClass::Init_IO calls it first.
	void Init_IO();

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
	// on the screen. Named by behavior. The map object's
	// TabClass::unknown_byte_5546 (+0x5546, set while TabClass::Draw draws
	// the command bar) by its address, one byte.
	static bool & KeepBottomStrip;

	// (?) 0xB0FC58: the rectangle of the strip at the bottom of the screen
	// (the command bar; {0, height - 32, width - 168, 32}, allocated by
	// 0x72FC60, the upper range's, not converted: MERGE). Only its
	// height (+0xC) is read here. Named by behavior.
	static RectangleStruct * BottomStripRect;

	// (?) Named after its log line ("Set_View_Dimensions"): the battlefield
	// becomes `view` (DSurface::ViewBounds). With a tactical view, the view
	// takes the rectangle (TacticalClass::SetViewBound) and, the mouse
	// hidden (slot 3) meanwhile, the depth and alpha buffers are deleted
	// and made again at its size (ZBuffer's word at +0x24 set to 0x8000
	// again); the mouse is shown again (slot 4). Then the sidebar is laid
	// out again (SidebarClass::InitGUI on the map object), the rectangle
	// becomes the battlefield gadget's (DisplayTacticalClass::Instance's
	// X, Y, Width and Height), the game's tooltips (when there is a
	// manager) get tip 500 over it again (removed, then added with no
	// text), and the message list is set up at its top left (3 pixels in,
	// 6 messages of 98 characters, 14 high, no typed line, overflow 20 to
	// 98, 6 pixels narrower) with its width. Reads nothing of `this`; a
	// thiscall on the map object. The log lines (0x4068E0) are dropped.
	void Set_View_Dimensions(RectangleStruct * view);

	// GScreenClass slot 9 (+0x24), one body for every layer of the map
	// object: `x` and `y` become the mouse's position (WWMouseClass slots
	// 11 and 12). Without a button list the key is the next one of the
	// input queue, taken (InputManagerClass Check, then Get; each cut to
	// its low word; 0 for an empty queue). With one, a list that needs
	// drawing asks for a redraw first (slot 23; RedrawSidebar(0)), and the
	// key is what the list's input round answers (GadgetClass slot 10,
	// Input; the whole value), DSurface::Temp being DSurface::Hidden
	// meanwhile. Last the map object's update (slot 10) gets the key and
	// the position. A plain member: the hierarchy has no virtuals here.
	void GetInputAndUpdate(unsigned & key, int & x, int & y);

	// Slot 10 (+0x28, Update) as DisplayClass has it: the GScreen part's
	// (MapClass::GScreenUpdate). RadarClass::Update calls it last.
	void Update(int const & key, Point2D const & mouse);

	// Slot 41 (+0xA4): scrolls the tactical view `*distance` leptons in
	// `direction` (0 to 7) when `really` is set, answering true. Otherwise
	// only whether it could: false for a distance of 0, else whether the
	// view can go that way (TacticalClass::ScrollDirection is not -1).
	// The map object is not read.
	bool ScrollMap(int direction, int * distance, bool really);
};

// (?) A window procedure that leaves every message to Windows
// (DefWindowProcA), its answer. A __stdcall laid out among DisplayClass's
// code; no caller in the executable. Named by behavior.
long OPENYR_CALLBACK Default_Window_Proc(void * window, unsigned message, unsigned long wParam, long lParam);
