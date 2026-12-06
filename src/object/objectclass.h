#pragma once

#include "abstract/abstractclass.h"
#include "audio/audiocontroller.h"
#include "mission/missioncontrolclass.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class AnimClass;
class BombClass;
class BuildingClass;
class CellClass;
class HouseClass;
class LightConvertClass;
class LineTrail;
class ObjectTypeClass;
struct SHPStruct;
class TagClass;
class TechnoClass;
class TechnoTypeClass;
class WarheadTypeClass;

// What ReceiveDamage (slot 91) answers (YRpp DamageState).
enum class DamageState : int
{
	Unaffected = 0,
	Unchanged = 1,
	NowYellow = 2,
	NowRed = 3,
	NowDead = 4,
	PostMortem = 5,
};

// The three health bands (YRpp HealthState), as GetHealthStatus numbers
// them.
enum class HealthState : int
{
	Red = 0,
	Yellow = 1,
	Green = 2,
};

// The drawing layers (YRpp Layer); ObjectClass::LastLayer holds one.
enum class Layer : int
{
	None = -1,
	Underground = 0,
	Surface = 1,
	Ground = 2,
	Air = 3,
	Top = 4,
};

// What ObjectClass::Mark (slot 73) is asked to do (YRpp MarkType).
enum class MarkType : int
{
	Up = 0,            // take the object off the map's cells
	Down = 1,          // put it on
	Change = 2,        // it changed where it is: redraw
	ChangeRedraw = 3,  // put it on and redraw
	OverlapDown = 4,
	OverlapUp = 5,
};

// A direction as one byte, a full turn being 256 (YRpp DirType).
enum class DirType : unsigned char
{
	North = 0,
	NorthEast = 32,
	East = 64,
	SouthEast = 96,
	South = 128,
	SouthWest = 160,
	West = 192,
	NorthWest = 224,
};

// The messages objects send each other over the radio (YRpp RadioCommand,
// its names; several values carry two names, a question and its answer).
// ReceiveCommand (slot 101) answers one of them.
enum class RadioCommand : int
{
	AnswerInvalid = 0,
	AnswerPositive = 1,
	RequestLink = 2,
	NotifyUnlink = 3,
	unknown_4 = 4,                 // requesting transport
	unknown_5 = 5,                 // attach to transport
	unknown_6 = 6,                 // a delivery for you
	NotifyBeginLoad = 7,
	NotifyUnloaded = 8,
	RequestUnload = 9,
	AnswerNegative = 10,
	RequestBeginProduction = 11,   // construction starts: act busy
	RequestEndProduction = 12,     // construction finished
	RequestRedraw = 13,
	RequestLoading = 14,
	AnswerLoading = 14,
	QueryCanEnter = 15,
	QueryCanUnload = 16,           // ready to receive a shipment?
	QueryWantEnter = 17,
	RequestMoveTo = 18,
	QueryMoving = 19,
	AnswerAwaiting = 20,
	RequestCompleteEnter = 21,
	RequestDockRefinery = 22,
	AnswerLeave = 23,              // run away
	NotifyLeave = 23,
	RequestTether = 24,
	RequestUntether = 25,
	RequestAlternativeTether = 26,
	RequestAlternativeUntether = 27,
	RequestRepair = 28,
	QueryReadiness = 29,
	RequestAttack = 30,
	RequestReload = 31,
	AnswerBlocked = 32,
	QueryDone = 33,
	AnswerDone = 33,
	QueryNeedRepair = 34,
	QueryOnBuilding = 35,
	QueryCanTote = 36,
};

enum class FacingType : char;

// An object that can stand on the map, 0xAC bytes in the executable. Only
// what the converted functions touch is declared (MERGE: ObjectClass
// vtable and fields). The main vtable (0x7EF060, 122 slots) continues
// AbstractClass's 24; the slot offsets are given on each virtual. A slot
// whose body exists in the executable but is not converted yet is pure here
// (docs/PLAN.md, wave 4a); a vtable-only slot (no pseudocode) is written
// from its disassembly without a marker.
class ObjectClass : public AbstractClass
{
public:
	// A fresh object: full health (255), in limbo, alive, visible, at the
	// origin, registered in the four pointer-expiry lists, flagged as an
	// ObjectClass.
	ObjectClass();

	// The loading constructor (YRpp's noinit_t): AbstractClass's, then the
	// four vtable pointers and nothing else. The object is not registered
	// anywhere; the fields keep their memory in the original (their member
	// defaults here), and the loading code fills them.
	explicit ObjectClass(NoInit);

	// Disarms an attached bomb, leaves DestroyedObjects and the four
	// pointer-expiry lists, forgets NextObject, is no longer alive, stops
	// both sounds, lets go of its line trail and leaves the logic list.
	// Nobody is told (the derived destructors announce the pointer).
	~ObjectClass() override;

	// (?) The one slot of the interface vtable at +0x08, a thiscall on that
	// interface pointer with two arguments (ret 8). AbstractClass's entry
	// (0x410580, vtable 0x7E1F2C) is `xor al, al`: false, nothing done.
	// UnitClass has its own (0x746100, codes 0x117B and 0x117C, in
	// src/unit/unitslots13.cpp). A jumpjet that climbs out of a war factory or a
	// barracks sends 0x117B, 0 through it (0x54BA30). Named by behavior.
	// gamemd 0x410580 ObjectClass::Receive_Notice(int, int) (?)
	virtual bool Receive_Notice(int code, int value)
	{
		(void)code;
		(void)value;
		return false;
	}

	// Slot 5 (+0x14), IPersistStream: AbstractClass's part (Internal_Load);
	// a failure is answered as it is. Then NextObject, AttachedTag,
	// AttachedBomb, AbstractClass's +0x18 and Parachute are handed to the
	// swizzle manager, both sound handles are made anew (their constructor
	// over whatever was there, as a loading constructor does) and
	// LineTrailer is cleared. 0. The derived classes' Load begins with this
	// one; one whose own Load is not converted inherits it.
	long Load(IStream * stream) override;

	// Not game functions: ObjectClass's fields in the object image, at
	// their offsets (see AbstractClass::Pack_Image), for an image of at
	// least ObjectClass's 0xAC bytes. Pointers travel as their low 32 bits.
	// The two sound handles are not carried (Load makes them anew).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 10 (+0x28): `object` has died. Drops it as the attached tag
	// (giving the tag back an instance), unlinks it from NextObject when
	// `removed`, and forgets it as the parachute. AbstractClass does not
	// declare the slot yet, so this is a new virtual here.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 13 (+0x34): AbstractClass's part, then the ids of NextObject and
	// AttachedTag (each only when set), Health, IsOnMap, the redraw and
	// selection flags (campaign and skirmish games only), InLimbo,
	// HasParachute, OnBridge, IsFallingDown, IsABomb, IsAlive and Location.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 17 (+0x44): not alive. AbstractClass does not declare the slot
	// yet (its own entry 0x410440 is vtable-only).
	bool IsDead() const override;

	// Slots 20 and 21 (+0x50, +0x54): on the map and lower / not lower than
	// two cell levels above the ground.
	bool IsOnFloor() const override;
	bool IsInAir() const override;

	// Slot 23 (+0x5C): an object out of limbo plays its type's ambient
	// sound and its own sound where it is; a falling object falls by its
	// FallRate (marked up and down on the map), lands at height 0
	// (UpdatePosition 2, the parachute's loops ended), and gathers speed
	// (one lepton a frame under a parachute, 1.4 without, down to the
	// rules' limits); one that landed and is a bomb takes its health as
	// C4Warhead damage, and a burning infantry animation runs on (and
	// splashes into water). The layer is resubmitted when it changed.
	void Update() override;

	// Slot 24 (+0x60): the animation `anim` has died; forgotten as the
	// parachute.
	virtual void AnimPointerExpired(AnimClass * anim);

	// Slot 25 (+0x64): no for an ObjectClass.
	// gamemd 0x426390 ObjectClass::IsSelectable() const
	virtual bool IsSelectable() const { return false; }

	// Slot 26 (+0x68): how the object is drawn for `whoIsAsking`: 0 (YRpp
	// VisualType::Normal) for an ObjectClass. `specificOwner` is a
	// VARIANT_BOOL in YRpp.
	// gamemd 0x4263A0 ObjectClass::VisualCharacter(VARIANT_BOOL, HouseClass *) const
	virtual int VisualCharacter(short specificOwner, HouseClass * whoIsAsking) const
	{
		(void)specificOwner; (void)whoIsAsking;
		return 0;
	}

	// Slot 27 (+0x6C): the shape of the object's type (ObjectTypeClass slot
	// 39); the type is not checked.
	virtual SHPStruct * GetImage() const;

	// Slots 28 and 29 (+0x70, +0x74): what a click would do over a cell or
	// an object: nothing (YRpp Action::None) for an ObjectClass.
	virtual int MouseOverCell(CellStruct const * cell, bool checkFog, bool ignoreForce) const;
	virtual int MouseOverObject(ObjectClass const * object, bool ignoreForce) const;

	// Slot 30 (+0x78): Ground unless in the air; then Top from
	// [JumpjetControls] CruiseHeight up, Air below it.
	virtual Layer InWhichLayer() const;

	// Slot 18 (+0x48): copies Location to `result` and returns it.
	CoordStruct * GetCoords(CoordStruct * result) const override;

	// Slot 31 (+0x7C): higher than 20 leptons below the ground (not
	// submerged).
	virtual bool IsSurfaced() const;

	// Slot 32 (+0x80): whether the object is a strange one (a building that
	// is really a vehicle). ObjectClass's entry is `xor al, al`, a stub
	// the vtables of many classes share.
	// gamemd 0x4263B0 ObjectClass::IsStrange() const
	virtual bool IsStrange() const { return false; }

	// Slot 33 (+0x84). ObjectClass's own answer is null.
	// gamemd 0x5F6BC0 ObjectClass::GetTechnoType() const
	virtual TechnoTypeClass * GetTechnoType() const { return nullptr; }

	// Slot 34 (+0x88): the type this object is an instance of. ObjectClass's
	// own entry is `xor eax, eax; ret` (shared with the vtables of
	// MissionClass, RadioClass, TechnoClass and FootClass); the concrete
	// classes answer their Type field.
	// gamemd 0x4E0130 ObjectClass::GetType() const
	virtual ObjectTypeClass * GetType() const { return nullptr; }

	// (?) Whether the object's type (slot 34) has the ID `name`
	// (AbstractTypeClass::IsNamed, case ignored). An object without a type
	// answers false here; the executable reads through the null type.
	// Named by behavior; TechnoClass::VoiceAttack asks it for "FV".
	bool IsTypeNamed(char const * name) const;

	// Slot 35 (+0x8C): the houses that may own this object, as the bits of
	// an IndexBitfield<HouseTypeClass*>: every country for an ObjectClass.
	virtual unsigned GetTypeOwners() const;

	// Slot 36 (+0x90): the display name. ObjectClass's entry answers the
	// constant at 0x8182E0, L"No name".
	virtual WideChar const * GetUIName() const;

	// Slot 37 (+0x94). ObjectClass's entry is `xor al, al`.
	// gamemd 0x5F42B0 ObjectClass::CanBeRepaired() const
	virtual bool CanBeRepaired() const { return false; }

	// Slots 38, 39, 40 (+0x98, +0x9C, +0xA0): all false for an ObjectClass.
	virtual bool CanBeSold() const;
	virtual bool IsActive() const;
	virtual bool IsControllable() const;

	// Slot 42 (+0xA8): where a docker meets this object: its own position
	// (the docker is not read).
	virtual CoordStruct * GetDockCoords(CoordStruct * result, TechnoClass * docker) const;

	// Slot 43 (+0xAC): where the object is drawn: GetCoords for an
	// ObjectClass.
	virtual CoordStruct * GetRenderCoords(CoordStruct * result) const;

	// Slot 44 (+0xB0): where weapon `weaponIndex` fires from, over `base`.
	// ObjectClass's entry ignores both and answers GetCoords raised by 50
	// leptons.
	virtual CoordStruct * GetFLH(CoordStruct * result, int weaponIndex, CoordStruct base) const;

	// Slot 46 (+0xB8): the drawing order key: the render position's Y plus
	// its X.
	virtual int GetYSort() const;

	// Slot 48 (+0xC0). ObjectClass's entry is `mov al, 1`; FootClass
	// answers whether it is frozen still.
	// gamemd 0x426410 ObjectClass::IsStandingStill() const
	virtual bool IsStandingStill() const { return true; }

	// Slots 50 and 52 (+0xC8, +0xD0): disguised as something of `house` /
	// the house the disguise shows. ObjectClass's entries lie in the lower
	// range (0x426430, 0x41BE70) and answer false and null; they are
	// converted here with the class (docs/PLAN.md, wave 3b).
	virtual bool IsDisguisedAs(HouseClass * house) const;
	virtual HouseClass * GetDisguiseHouse(bool disguisedAgainstAllies) const;

	// Slots 41 and 45 (+0xA4, +0xB4): where to aim at the object / where
	// something leaves it: GetCoords (slot 18) copied into `result` for an
	// ObjectClass. BuildingClass overrides both.
	virtual CoordStruct * GetTargetCoords(CoordStruct * result) const;
	virtual CoordStruct * GetExitCoords(CoordStruct * result, int unused) const;

	// Slot 47 (+0xBC): whether the object will be on a bridge where it is
	// going (GetDestination, slot 19, asked with `docker`). An object not
	// on a bridge is, when the ground under it lies more than three cell
	// levels above the ground at the destination and the destination's
	// cell is a bridge head; one on a bridge is not when the ground at the
	// destination lies more than three levels above the ground under it;
	// otherwise OnBridge as it was on entry.
	virtual bool IsOnBridge(TechnoClass * docker) const;

	// Slot 49 (+0xC4): no for an ObjectClass. TechnoClass answers its flag (0x41C010).
	// gamemd 0x426420 ObjectClass::IsDisguised() const
	virtual bool IsDisguised() const { return false; }

	// Slot 51 (+0xCC): the type the object is disguised as: none.
	// gamemd 0x41BE60 ObjectClass::GetDisguise(bool) const
	virtual ObjectTypeClass * GetDisguise(bool disguisedAgainstAllies) const
	{
		(void)disguisedAgainstAllies;
		return nullptr;
	}

	// Slot 53 (+0xD4): takes the object off the map; false when the game
	// is not active or the object is in limbo already. Deselects it
	// (slot 84), makes it disappear for good (slot 55), takes it off the
	// cells (Mark Up) and out of the display's layers, stops the ambient
	// sound and ends the custom one, takes an object of an IsLogic type
	// out of the logic list (see the definition for the multiplayer
	// exception), asks for a redraw of where its type's alpha image was,
	// calls slot 71 and sets InLimbo (NeedsRedraw cleared). RadioClass,
	// TechnoClass and the concrete classes override it.
	virtual bool Limbo();

	// Slot 54 (+0xD8): puts an object that is in limbo on the map at
	// `coords` (moved to where its type wants it, ObjectTypeClass slot
	// 27); `facing` is not used by this body. False for the zero position,
	// outside an active game, for an object not in limbo or already on the
	// map, when (outside scenario setup) the cell is occupied for it
	// (slot 107), or when it cannot be marked down (it stays in limbo
	// then). A live object is then handed to the display's layers (unless
	// slot 30 answers no layer), an object of an IsLogic type joins the
	// logic list (see the definition for the terrain and multiplayer
	// exceptions), an alpha image gets its AlphaShapeClass and a redraw,
	// and a type with UseLineTrail gets a new trail. BuildingLightClass,
	// OverlayClass and TerrainClass have converted overrides, and so do
	// TechnoClass (0x6F6CA0), FootClass (0x4D7170), InfantryClass
	// (0x51DFF0), UnitClass (0x737BA0), AircraftClass (0x414310) and
	// BuildingClass (0x440580); tests/fakes.h records the call for technos.
	virtual bool Unlimbo(CoordStruct const & coords, DirType facing);

	// Slot 55 (+0xDC): the object goes out of sight (`permanently`: for
	// good). Lets go of its line trail, deselects it (slot 84) unless it
	// only goes away for a moment and its owner is the player at this
	// computer or (a techno) its cell is sensed by the player, stops the
	// view following it and announces the pointer
	// (AnnounceExpiredPointer with `permanently`). FootClass and
	// BuildingClass override it.
	virtual void Disappear(bool permanently);

	// Slots 56 and 57 (+0xE0, +0xE4): bookkeeping when destroyed by / when
	// having destroyed something: nothing for an ObjectClass.
	virtual void RegisterDestruction(TechnoClass * destroyer);
	virtual void RegisterKill(HouseClass * destroyer);

	// Slot 58 (+0xE8): drops the object by parachute at `coords` (YRpp's
	// name). False, with nothing placed, outside the usable area, on a
	// bridge head whose bridge is down, for a techno that cannot stand in
	// the cell (its movement zone and speed type, as on a bridge at any
	// level) or when Unlimbo (facing south) fails; IsFallingDown is set
	// from the area test on and OnBridge on a bridge head. Otherwise the
	// object stands at `coords` under a parachute: a bullet under
	// [General] BombParachute (not kept), anything else under Parachute 75
	// leptons higher, kept in Parachute and drawn with the object's remap
	// palette and its cell's light. True. InfantryClass overrides it.
	virtual bool SpawnParachuted(CoordStruct const & coords);

	// Slot 59 (+0xEC), YRpp's name: the ground went from under the object
	// (a bridge blown up): it starts to fall and explodes on landing
	// (IsFallingDown and IsABomb set), is taken off the map's cells (slot
	// 73, Up), moved from its display layer to the one of an object not on
	// a bridge (DisplayClass::Remove, OnBridge cleared, Submit) and put
	// back (Down). A foot then gives up its occupation bits: through its
	// locomotor (ILocomotion slot 39, Up) when that says it is moving
	// (slot 4), else slot 61 at its own position. One body for every
	// class.
	virtual void DropAsBomb();

	// Slot 60 (+0xF0): sets the occupation bit (0x40) of the cell under
	// `coords`, on the bridge's bits or the ground's as slot 61 picks them.
	virtual void MarkAllOccupationBits(CoordStruct const & coords);

	// Slot 61 (+0xF4): clears the occupation bit (0x40) of the cell under
	// `coords`: the bridge's bits when the position is at least the bridge
	// height over the ground and the cell is a bridge head, else the
	// ground's. AnimClass, InfantryClass, UnitClass, BuildingClass and
	// TerrainClass override it.
	virtual void UnmarkAllOccupationBits(CoordStruct const & coords);

	// Slot 62 (+0xF8): the object is gone for good (YRpp UnInit): disarms
	// an attached bomb, kills a techno's passengers (no source), announces
	// the pointer as removed, limbos the object (slot 53), marks it dead
	// and lists it in DestroyedObjects for deletion. FootClass, AnimClass
	// and ParticleSystemClass override it.
	virtual void UnInit();

	// Slot 63 (+0xFC): the object is bumped, damaged or detected. ObjectClass's
	// entry is a bare `ret`; TechnoClass uncloaks.
	// gamemd 0x5F4310 ObjectClass::Reveal()
	virtual void Reveal() {}

	// Slot 64 (+0x100): asks the object to let `techno` out at `cell`: an
	// ObjectClass refuses (0, YRpp KickOutResult::Failed).
	virtual int KickOutUnit(TechnoClass * techno, CellStruct cell);

	// Slot 65 (+0x104), YRpp DrawIfVisible: draws the object when it needs
	// it and answers whether it did. With a window (Game::hWnd) and outside
	// Armageddon mode nothing is drawn for an object that is not flagged
	// for a redraw (unless `force`; YRpp calls the argument EvenIfCloaked)
	// or is in limbo. NeedsRedraw is cleared; an object whose render
	// position (slot 43) is off the view is not drawn either, except a
	// particle system. `*bounds` is cut down to its overlap with the
	// battlefield's rectangle (DSurface::ViewBounds; all zero without
	// one), and the object is drawn (slot 69) at its client position,
	// moved left and up by what the cut took off the view's corner. The
	// third argument is not read. AnimClass (0x422C70) and VoxelAnimClass
	// (0x749B20) override it; so do BuildingClass (0x43CEA0), TerrainClass
	// (0x71CC50) and UnitClass (0x73B0B0), whose converted bodies
	// tests/fakes.h replaces with a recorder (tests call them by their
	// qualified names).
	virtual bool DrawIfVisible(RectangleStruct * bounds, bool force, unsigned unknown);

	// Slot 66 (+0x108): the cells the object covers, as offsets from its
	// own cell ending in (0x7FFF, 0x7FFF): the type's list (ObjectTypeClass
	// slot 36), or a lone terminator for an object without a type.
	// BulletClass and AnimClass answer a lone terminator of their own.
	virtual CellStruct * GetFoundationData(bool includeBib) const;

	// Slots 67 and 68 (+0x10C, +0x110): what is drawn behind the object /
	// on top of it (bomb, health bar, talk bubble): nothing for an
	// ObjectClass.
	// gamemd 0x426440 ObjectClass::DrawBehind(Point2D *, RectangleStruct *) const
	virtual void DrawBehind(Point2D const * location, RectangleStruct const * bounds) const { (void)location; (void)bounds; }
	// gamemd 0x426450 ObjectClass::DrawExtras(Point2D *, RectangleStruct *) const
	virtual void DrawExtras(Point2D const * location, RectangleStruct const * bounds) const { (void)location; (void)bounds; }

	// Slot 69 (+0x114): draws the object; nothing for an ObjectClass. (The
	// MissionClass vtable holds the same entry.)
	virtual void DrawIt(Point2D const * location, RectangleStruct const * bounds) const;

	// Slot 70 (+0x118): forwards to DrawIt.
	virtual void DrawAgain(Point2D const & location, RectangleStruct const & bounds) const;

	// Slots 71 and 72 (+0x11C, +0x120): nothing for an ObjectClass.
	virtual void Undiscover();
	virtual void See(unsigned unknown1, unsigned unknown2);

	// Slot 73 (+0x124): puts the object on the map's cells (Down,
	// ChangeRedraw: IsOnMap set, a redraw asked for), takes it off (Up:
	// IsOnMap cleared) or asks for a redraw of an object on the map
	// (Change); true when something was done, never in limbo. On the way,
	// a techno (except a building of a ToTile type being put down) has its
	// threat value, owner index and cell asked for (slots 176, 14, 110)
	// and the answers dropped: what the executable does, kept. TechnoClass
	// and the concrete classes override it.
	virtual bool Mark(MarkType mark);

	// Slot 74 (+0x128), YRpp GetDimensions: the rectangle the object's
	// picture covers in the tactical view, in view pixels: the bounds of
	// frame 0 of its image (slot 27), moved by the screen position of
	// where it is drawn (slot 43 through TacticalClass::CoordsToClient)
	// less half the image's width and height. The empty rectangle (all
	// zero) without an image, or when that rectangle (moved by the
	// surface's ViewBounds corner) lies outside ViewBounds. No class
	// overrides it.
	virtual RectangleStruct * GetDimensions(RectangleStruct * result) const;

	// Slot 75 (+0x12C), YRpp GetRenderDimensions: the rectangle to redraw
	// for the object, in view pixels: the union (Drawing::Union's, with
	// its extra pixel) of the bounds of the first and the middle frame of
	// its type's image (ObjectTypeClass slot 39), for a building also of
	// frame 0 of its type's BibShape, moved like slot 74's but not tested
	// against the view. A building of a FirestormWall type uses frames 15
	// and 15 + half the count. The empty rectangle without an image.
	// BuildingClass (0x455C20) and TerrainClass (0x71D160) override it.
	virtual RectangleStruct * GetRenderDimensions(RectangleStruct * result);

	// Slot 76 (+0x130): nothing for an ObjectClass.
	// gamemd 0x41BE80 ObjectClass::DrawRadialIndicator(DWORD)
	virtual void DrawRadialIndicator(unsigned unknown) { (void)unknown; }

	// Slot 77 (+0x134): flags the object for redrawing (once) and tells the
	// map through MapClass::RedrawSidebar(0). YRpp: MarkForRedraw.
	virtual void MarkForRedraw();

	// Slots 78 and 79 (+0x138, +0x13C): whether the player may select the
	// object: not when disguised against the player with no house to show;
	// otherwise the type's Selectable. CanBeSelectedNow answers CanBeSelected.
	virtual bool CanBeSelected() const;
	virtual bool CanBeSelectedNow() const;

	// Slots 80, 81, 82 (+0x140, +0x144, +0x148): a cell or object click
	// does nothing (false); Flash does nothing.
	virtual bool CellClickedAction(int action, CellStruct * cell, CellStruct * cell2, bool unknown);
	virtual bool ObjectClickedAction(int action, ObjectClass * target, bool unknown);
	virtual void Flash(int duration);

	// Slot 83 (+0x14C): selects the object and answers whether it did.
	// Refused for an object in limbo, already selected or answering no to
	// CanBeSelected (none of the three in Armageddon mode), for a
	// controllable spawned techno, a techno being warped out, and while a
	// building is being placed. A selection that is not all the current
	// player's (the first selected object's house or this one's) is
	// dropped first. A techno whose type has HasPrimary goes to the front
	// of CurrentObjects, anything else to the end. TechnoClass and its
	// descendants override it (0x6FBFA0).
	virtual bool Select();

	// Slot 84 (+0x150): a selected object leaves CurrentObjects, is no
	// longer selected, and the view stops following it. No class overrides
	// it.
	virtual void Deselect();

	// Slots 85 to 87 (+0x154 to +0x15C): the iron curtain and the airstrike
	// timer mean nothing to an ObjectClass. TechnoClass overrides them.
	// gamemd 0x426460 ObjectClass::IronCurtain(int, HouseClass *, bool)
	virtual void IronCurtain(int duration, HouseClass * source, bool forceShield) { (void)duration; (void)source; (void)forceShield; }
	// gamemd 0x426470 ObjectClass::StopAirstrikeTimer()
	virtual void StopAirstrikeTimer() {}
	// gamemd 0x426480 ObjectClass::StartAirstrikeTimer(int)
	virtual void StartAirstrikeTimer(int duration) { (void)duration; }

	// Slot 88 (+0x160). ObjectClass's entry is `xor al, al`.
	// gamemd 0x426490 ObjectClass::IsIronCurtained() const
	virtual bool IsIronCurtained() const { return false; }

	// Slots 89 and 90 (+0x164, +0x168): never close enough; no range.
	// Slot 89 asks whether weapon `weaponIndex` reaches the coordinates
	// (TechnoClass's override shows the arguments; ObjectClass reads none).
	virtual bool IsCloseEnough3D(CoordStruct const * coords, int weaponIndex) const;
	virtual int GetWeaponRange(int weaponIndex) const;

	// Slot 91 (+0x16C), YRpp ReceiveDamage: the object takes `*damage`
	// points from `warhead` (the amount dealt is written back), `distance`
	// leptons from the blast's centre; the answer says what became of it.
	// Seven argument words (every body ends in `ret 0x1C`).
	//
	// ObjectClass's body: nothing (Unaffected) for an object without
	// health, for no damage, and - unless `ignoreDefenses` - for an Immune
	// type. Unless `ignoreDefenses` the damage is first scaled by the
	// warhead against the type's Armor at that distance
	// (MapClass::GetTotalDamage); a building whose type is not CanC4
	// always takes at least 1. A negative amount heals up to the type's
	// Strength and flashes the object (still Unaffected). Otherwise the
	// health goes down (the amount dealt is capped at the health left)
	// and the answer is Unchanged, NowYellow when the health crossed half
	// the Strength, NowRed when it crossed [AudioVisual] ConditionRed, or
	// NowDead: at health 0 the kill is registered (slot 56 with the
	// attacker, or slot 57 with `attackingHouse` when that is another
	// house than the attacker's) and the object disappears for good (slot
	// 55). An infantry of a Cyborg type that would die and is not legless
	// yet instead leaves [AudioVisual] InfantryExplode, keeps a quarter of
	// its Strength, becomes legless and crawls (NowRed). The attached tag
	// hears the events 0x27 / 0x2A (yellow), 0x28 / 0x2B (red), 0x26 /
	// 0x29 (first damage from full health), 6 and 0x2C (attacked by an
	// attacker, not when it died); an object that stops being alive on
	// the way answers PostMortem. A selected object is redrawn.
	// `preventPassengerEscape` is not read. `attacker` is read as a
	// TechnoClass (its Owner) at the kill.
	//
	// TechnoClass (0x701900), BuildingClass (0x442230), FootClass
	// (0x4D7330), AircraftClass (0x4165C0) and UnitClass (0x737C90)
	// override it with converted bodies; InfantryClass (0x517FA0) and
	// TerrainClass (0x71B920) with bodies that are not converted (pure
	// there). tests/fakes.h records the call.
	virtual DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse);

	// Slot 92 (+0x170): nothing for an ObjectClass.
	// gamemd 0x4264A0 ObjectClass::Destroy()
	virtual void Destroy() {}

	// Slots 93 to 96 (+0x174 .. +0x180): an ObjectClass does not scatter,
	// ignite (false) or extinguish, and is worth no points.
	virtual void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination);
	virtual bool Ignite();
	virtual void Extinguish();
	virtual unsigned GetPointsValue() const;

	// Slot 97 (+0x184). ObjectClass's entry is `or eax, -1`: no mission;
	// MissionClass answers its current one.
	// gamemd 0x5F43E0 ObjectClass::GetCurrentMission() const
	virtual Mission GetCurrentMission() const { return Mission::None; }

	// Slots 98 and 99 (+0x188, +0x18C): nothing for an ObjectClass.
	// gamemd 0x41BE90 ObjectClass::RestoreMission(Mission)
	virtual void RestoreMission(Mission mission) { (void)mission; }
	// gamemd 0x4264B0 ObjectClass::UpdatePosition(int)
	virtual void UpdatePosition(int how) { (void)how; }

	// Slot 100 (+0x190): the factory that can build an object of this
	// object's type for its owner: the type's FindFactory (ObjectTypeClass
	// slot 37) asked with the two flags, "does not need CanBuild" and the
	// owning house (slot 15). The type is not checked for null. Null until
	// the upper range's header declares that slot (MERGE).
	virtual BuildingClass * FindFactory(bool allowOccupied, bool requirePower) const;

	// Slot 101 (+0x194): the answer to a radio message from `from`, `data`
	// carried both ways (YRpp's signature; this body reads neither).
	// RequestRedraw marks the object changed and is accepted; QueryNeedRepair
	// is refused (AnswerNegative) when Health over the type's Strength is
	// at or above RulesClass::unknown_double_16F8 and accepted below it;
	// every other command is ignored (AnswerInvalid). RadioClass and
	// TechnoClass override it.
	virtual RadioCommand ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *& data);

	// Slot 102 (+0x198): whether `house` has just found the object: any
	// house does.
	virtual bool DiscoveredBy(HouseClass * house);

	// Slots 103 and 104 (+0x19C, +0x1A0): nothing for an ObjectClass.
	virtual void SetRepairState(int state);
	virtual void Sell(int control);

	// Slot 105 (+0x1A4): nothing for an ObjectClass.
	virtual void AssignPlanningPath(int pathIndex, signed char waypointIndex);

	// Slot 106 (+0x1A8): marks the object up, moves it one cell in the
	// direction (Unsorted::AdjacentCoord, the facing's low three bits) when
	// IsCellOccupied answers 0 for the cell there (the facing itself, level
	// -1, no source cell, the bridge chain), and marks it down again. YRpp
	// notes it as vestigial: nothing in the game calls it.
	virtual void MoveToDirection(FacingType facing);

	// Slot 107 (+0x1AC): what stands in the way of entering `destination`
	// (YRpp Move; 0 is free). ObjectClass's entry (0x4264C0) answers 0;
	// FootClass asks its locomotor.
	// gamemd 0x4264C0 ObjectClass::IsCellOccupied(CellClass *, FacingType, int, CellClass *, bool) const
	virtual int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const
	{
		(void)destination; (void)facing; (void)level; (void)source; (void)alt;
		return 0;
	}

	// Slot 108 (+0x1B0), YRpp's vt_entry_1B0 (no name there): whether the
	// level step from `source` (the cell the object leaves; null for the
	// cell behind `destination` against `facing`) onto `destination` can
	// be taken at `level` (in and out: -1 is filled in for a bridge), and
	// `flag` set for a step down off a bridge; the answers are those of
	// IsCellOccupied (slot 107; 0 free, 7 no). The callers are the
	// IsCellOccupied bodies of UnitClass (0x73F0A0) and InfantryClass
	// (0x51BF90). 0 for an ObjectClass; FootClass's is 0x4D9C60.
	// gamemd 0x4264D0 ObjectClass::vt_entry_1B0(CellClass *, FacingType, int *, bool *, CellClass *) const
	virtual int vt_entry_1B0(CellClass * destination, FacingType facing, int * level, bool * flag, CellClass * source) const
	{
		(void)destination; (void)facing; (void)level; (void)flag; (void)source;
		return 0;
	}

	// Slot 109 (+0x1B4): stores the position.
	virtual void SetLocation(CoordStruct const & coords);

	// Slot 110 (+0x1B8): Location as a cell, each coordinate divided by 256
	// toward zero.
	virtual CellStruct * GetMapCoords(CellStruct * result) const;

	// Slot 111 (+0x1BC): the map cell under Location (MapClass::InvalidCell
	// off the map).
	virtual CellClass * GetCell() const;

	// Slots 112 and 113 (+0x1C0, +0x1C4): the same two through
	// GetDestination (slot 19, asked with no docker) instead of Location.
	virtual CellStruct * GetMapCoordsAgain(CellStruct * result) const;
	virtual CellClass * GetCellAgain() const;

	// Slot 114 (+0x1C8): Location.Z over the ground under it (MapClass::
	// GetZPos), less the bridge height when on a bridge. Every class of the
	// hierarchy keeps this entry in its vtable.
	virtual int GetHeight() const;

	// Slot 115 (+0x1CC): puts the object `height` leptons over the ground
	// under it (plus the bridge height when OnBridge); an object on the
	// map is marked up before and down after.
	virtual void SetHeight(int height);

	// Slot 116 (+0x1D0): Location.Z.
	// gamemd 0x5F5F30 ObjectClass::GetZ() const
	virtual int GetZ() const { return Location.Z; }

	// Slot 117 (+0x1D4). ObjectClass's entry is `xor al, al`; TechnoClass
	// answers its BeingWarpedOut flag.
	// gamemd 0x4264E0 ObjectClass::IsBeingWarpedOut() const
	virtual bool IsBeingWarpedOut() const { return false; }

	// Slots 118 to 120 (+0x1D8 to +0x1E0): chrono warping: not warping in,
	// not warping anything out, so "not warping" for an ObjectClass.
	// TechnoClass overrides the first two.
	// gamemd 0x4264F0 ObjectClass::IsWarpingIn() const
	virtual bool IsWarpingIn() const { return false; }
	// gamemd 0x426500 ObjectClass::IsWarpingSomethingOut() const
	virtual bool IsWarpingSomethingOut() const { return false; }
	// gamemd 0x426510 ObjectClass::IsNotWarping() const
	virtual bool IsNotWarping() const { return true; }

	// Slot 121 (+0x1E4): the remap palette to draw with: none.
	// gamemd 0x426520 ObjectClass::GetRemapColour() const
	virtual LightConvertClass * GetRemapColour() const { return nullptr; }

	// (?) Health over the type's Strength, as the x87 divides it. Named by
	// behavior (YRpp does not list 0x5F5C60); the other health functions
	// below inline the same quotient.
	double GetHealthPercentage() const;

	// Health = Strength * percentage truncated, at least 1; zero or less
	// (or a NaN) empties it.
	void SetHealthPercentage(double percentage);

	// (?) Sets Location.Z: an object on the map is marked up, moved and
	// marked down again; one off the map just takes the value. Named by
	// behavior (YRpp does not list 0x5F6060).
	void SetZ(int z);

	// (?) Lets go of the line trail: with one, the trail's destructor
	// (0x556B30) runs on it without freeing it (it stays in
	// LineTrail::Array), so it forgets its owner and the owner it, then
	// LineTrailer is cleared. The destructor and Disappear hold the same
	// steps inline; nothing calls this copy. Named by behavior. Wave 23b.
	void ClearLineTrail();

	// The band of the health fraction against [AudioVisual] ConditionRed
	// and ConditionYellow: red at or below ConditionRed with some health
	// left, yellow above red up to ConditionYellow, green above that.
	bool IsRedHP() const;
	bool IsYellowHP() const;
	bool IsGreenHP() const;
	HealthState GetHealthStatus() const;

	// The level of the cell under the object, plus the four levels of a
	// bridge when the object stands on one.
	int GetCellLevel() const;

	// Replaces the attached tag: the old one loses an instance, `tag` (when
	// given) gains one. True when a tag was attached. ReplaceTag is the
	// executable's second entry point into the same body.
	bool AttachTrigger(TagClass * tag);
	bool ReplaceTag(TagClass * tag);

	// Whether `crusher` may run this object over: an OmniCrusher crushes any
	// techno that is not OmniCrushResistant, not a building, not an ally's
	// and not iron-curtained; otherwise the object's type must be Crushable,
	// the object a techno that is not Uncrushable, not an ally's and not
	// iron-curtained.
	bool IsCrushable(TechnoClass const * crusher) const;

	// (?) Drawing-order comparisons through GetYSort: this object sorts
	// before (lower key) / after (higher key) `other`. Named by behavior.
	bool SortsBefore(ObjectClass const * other) const;
	bool SortsAfter(ObjectClass const * other) const;

	// (?) The mean of the objects' Locations, written into `result` and
	// returned; a __fastcall free function of this file in the executable
	// (result in ECX, the vector in EDX). Named by behavior. The original
	// divides by the count unguarded (a fault on an empty vector); here an
	// empty vector gives (0, 0, 0).
	static CoordStruct * AverageLocation(CoordStruct * result, DynamicVectorClass<ObjectClass *> const & objects);

	// (?) The box of the objects' Locations (X and Y only; 0x5F66A0, no
	// caller reaches it), written into `result` and returned (a __fastcall
	// free function of this file: result in ECX, the vector in EDX). It
	// starts at the first object's point with no size; then, from the last
	// object to the first, a point left of (above) the box moves its left
	// (top) edge there and widens it by as much, and a point past its right
	// (bottom) edge stretches it to reach the point: Width and Height are
	// the spans. All zero for an empty list. Named by behavior.
	static RectangleStruct * BoundingRect(RectangleStruct * result, DynamicVectorClass<ObjectClass *> const & objects);

	// (?) Of `objects`, the one nearest `location` (the game's square root
	// of the summed squares of the Location differences, truncated): the
	// list is walked from the last object to the first, the last one is
	// taken whatever its distance and an earlier one only when strictly
	// nearer. Null for an empty list. A __fastcall free function of this
	// file (the vector in ECX, `location` in EDX); EventClass's planning
	// code asks it. Named by behavior.
	static ObjectClass * NearestTo(DynamicVectorClass<ObjectClass *> const & objects, CoordStruct const & location);

	// The link drawn from a mind controller to what it controls (YRpp's
	// name; a __thiscall whose object is not read, static as YRpp has it):
	// a 3 x 3 dot in `color` at each end, then 32 straight pieces between
	// them along an arch 512 leptons high at the middle, each cut to the
	// view; a band of brighter pieces (towards white) runs along the
	// link with the clock. Drawn on DSurface::Composite.
	static void DrawALinkTo(int srcX, int srcY, int srcZ, int dstX, int dstY, int dstZ, ColorStruct color);

	// (?) A straight link from `from` to `to` on DSurface::Composite that
	// fades from black (0xA83CD9) at `from` to `color` at `to`. Both ends as
	// the view shows them (TacticalClass::CoordsToClient), moved down by
	// DSurface::ViewBounds' Y (not across by its X). With `shadow`, first a
	// 3 x 3 box (at the point less 2, cut to ViewBounds) one pixel lower at
	// each end, in `color` at `from` and black at `to` (quirk kept: the
	// reverse of the link's own boxes), and the line between them in
	// PALETTE_PAL's colour 0 when some of it is inside the view
	// (Line_In_Bounds). Then the boxes at the ends, black at `from` and
	// `color` at `to`, and 64 pieces: the k-th (k from 1) ends at
	// (from * (64 - k) + to * k) / 64 (each sum divided toward zero), is
	// clipped to the view and drawn only when some of it is left, in
	// `color` moved min(0x100 - 4k, 0xFE)/256 toward black (AdjustColor).
	// A thiscall member in the executable whose body does not read `this`
	// (0x705270, eight words of arguments); static here. No caller. Named
	// by behavior.
	static void DrawFadingLinkTo(CoordStruct from, CoordStruct to, ColorStruct color, bool shadow);

	// The objects the player has selected (initializer 0x4E7D40): the
	// generated ObjectClass_CurrentObjects of game/initialvalues.h.
	static DynamicVectorClass<ObjectClass *> & CurrentObjects; // 0xA8ECB8

	// (?) Of the selected objects (CurrentObjects), the one that should act
	// on `cell` or, without a cell, on `target`. Each object gets a
	// readiness: 0 for a non-techno (or a Berzerk techno), 1 under EMP, 2
	// unarmed, 3 an armed building, 4 armed and not a building, 5 also
	// dealing positive damage (CombatDamage(-1)). The highest readiness
	// wins; among equals the one nearest (Math::sqrt of the squared 3D
	// distance, truncated) to the cell's centre at height 0 or to the
	// target's GetCoords; without either every distance is 0x7FFFFFFF and
	// the first of the best wins. Null with nothing selected. A __fastcall
	// free function (cell in ECX, target in EDX); RTacticalClass::Action
	// calls it. Named by behavior. The executable calls slot 18 through a
	// null entry of the list when given a cell or a target (the fix
	// ObjectSelectNullEntry treats it as a non-techno at distance
	// 0x7FFFFFFF).
	static ObjectClass * SelectedObjectFor(CellStruct const * cell, ObjectClass * target);

	int unknown_24 = 0;                 // +0x24  YRpp's name
	int unknown_28 = 0;                 // +0x28  YRpp's name
	int FallRate = 0;                   // +0x2C  leptons per frame while falling (positive moves up)
	// Next object in the same cell (or transport): a singly linked list
	// threaded through the objects themselves.
	ObjectClass * NextObject = nullptr; // +0x30
	TagClass * AttachedTag = nullptr;   // +0x34
	BombClass * AttachedBomb = nullptr; // +0x38  an Ivan bomb
	// (?) Sets CustomSound; -1 (none) also ends what CustomSoundController
	// is playing. Named by behavior.
	void SetCustomSound(int sound);

	AudioController AmbientSoundController; // +0x3C
	AudioController CustomSoundController;  // +0x50
	int CustomSound = -1;               // +0x64
	bool BombVisible = false;           // +0x68  the bomb is in sight of the player's bomb-seeing units
	int Health = 0;                     // +0x6C
	int EstimatedHealth = 0;            // +0x70  for threat estimation
	bool IsOnMap = false;               // +0x74  placed on the map
	int unknown_78 = 0;                 // +0x78  YRpp's name; the constructor sets 1
	int unknown_7C = 0;                 // +0x7C  YRpp's name
	bool NeedsRedraw = false;           // +0x80
	bool InLimbo = false;               // +0x81  off the map (loaded, in production, dead)
	bool InOpenToppedTransport = false; // +0x82
	bool IsSelected = false;            // +0x83  by the player at this computer
	bool HasParachute = false;          // +0x84
	AnimClass * Parachute = nullptr;    // +0x88
	bool OnBridge = false;              // +0x8C
	bool IsFallingDown = false;         // +0x8D
	bool WasFallingDown = false;        // +0x8E
	bool IsABomb = false;               // +0x8F  explodes on reaching the ground
	bool IsAlive = false;               // +0x90
	Layer LastLayer = Layer::None;      // +0x94
	bool IsInLogic = false;             // +0x98  in LogicClass's list
	bool IsVisible = false;             // +0x99  was inside the view when drawn
	CoordStruct Location{};             // +0x9C  position in leptons
	LineTrail * LineTrailer = nullptr;  // +0xA8
};
