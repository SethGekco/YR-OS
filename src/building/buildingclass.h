#pragma once

#include "audio/audiocontroller.h"
#include "runtime/timer.h"
#include "stage/stageclass.h"
#include "runtime/vectorclass.h"
#include "techno/technoclass.h"

class AnimClass;
class BuildingLightClass;
class CellClass;
class FactoryClass;
class FoggedObjectClass;
class LightConvertClass;
class LightSourceClass;
struct SHPStruct;
class BuildingTypeClass;
class InfantryClass;

// The animation slots of a building (YRpp BuildingAnimSlot), indexes of
// BuildingClass::Anims.
enum class BuildingAnimSlot : int
{
	All = -2,
	None = -1,
	Upgrade1 = 0,
	Upgrade2 = 1,
	Upgrade3 = 2,
	Active = 3,
	ActiveTwo = 4,
	ActiveThree = 5,
	ActiveFour = 6,
	PreProduction = 7,
	Production = 8,
	Turret = 9,
	Special = 10,
	SpecialTwo = 11,
	SpecialThree = 12,
	SpecialFour = 13,
	Super = 14,
	SuperTwo = 15,
	SuperThree = 16,
	SuperFour = 17,
	Idle = 18,
	LowPower = 19,
	SuperLowPower = 20,
	Count = 21,
};

// A placed building (YRpp BuildingClass.h): a TechnoClass (0x520 bytes)
// followed by the building state, 0x720 bytes in all. Only the fields the
// converted functions touch are declared, with their original offsets. The
// vtable (0x7E3EBC, 322 slots) adds 13 to TechnoClass's 309 (MERGE:
// BuildingClass vtable and fields). A slot whose body is not converted is
// pure here (docs/PLAN.md, wave 4a).
class BuildingClass : public TechnoClass
{
public:
	// The loading path and the tests': TechnoClass's fresh object with the
	// fields below at rest; not listed in Array.
	BuildingClass() = default;

	// A building of `type` for `owner`: TechnoClass's fresh object, then the
	// building's own state. No state animation yet (BState and QueueBState
	// -1), power on, extras enabled, sellable by the AI, no superweapon
	// firing, no wall-tower turret, the gate stage -1, the light on record
	// 1000; the countdowns (C4, factory retry, gate, repair, cash) start
	// on the current frame with nothing left. The barrel is turned to the
	// type's BarrelStartPitch and then east. The building joins Array,
	// runs BuildingClass::Init (called directly), joins the factory and
	// animation listeners and the id table (TargetIndex), and gets one
	// radio link per dock of the type (at least one).
	BuildingClass(BuildingTypeClass * type, HouseClass * owner);
	// gamemd 0x459EC0 BuildingClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Building; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0x720).
	// gamemd 0x459E70 BuildingClass::Size() const
	int Size() const override { return 0x720; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long GetClassID(ClassID * id) const override;

	// Slot 18 (+0x48): the centre of the footprint: Location plus half a
	// cell for every cell of the foundation beyond the first, in X by its
	// width and in Y by its height (without the bib).
	CoordStruct * GetCoords(CoordStruct * result) const override;

	// Slot 32 (+0x80): a jump into the type's IsVehicle.
	bool IsStrange() const override;

	// Slot 34 (+0x88).
	ObjectTypeClass * GetType() const override;

	// Slot 36 (+0x90): the type's UIName.
	WideChar const * GetUIName() const override;

	// Slot 37 (+0x94): some health left, a ClickRepairable type, not a
	// deployed vehicle, and TechnoClass's test.
	bool CanBeRepaired() const override;

	// Slot 43 (+0xAC): Location less half a cell in X and Y.
	CoordStruct * GetRenderCoords(CoordStruct * result) const override;

	// Slot 46 (+0xB8): ObjectClass's key, 32 more for a type whose turret
	// is a voxel, 16 less for a gate.
	int GetYSort() const override;

	// Slot 55 (+0xDC). Pure: BuildingClass's body (0x44EBF0) is not
	// converted.
	void Disappear(bool permanently) override = 0;

	// Slot 60 (+0xF0): marks the cell under `coords` as holding a building
	// (bit 0x80 of its OccupationFlags). Slot 60 of ObjectClass's vtable is
	// not declared in src/object/objectclass.h yet, so a plain method here
	// (MERGE).
	void MarkAllOccupationBits(CoordStruct const & coords) override;

	// Slot 61 (+0xF4): clears that bit.
	void UnmarkAllOccupationBits(CoordStruct const & coords) override;

	// Slot 73 (+0x124): TechnoClass's body first (false ends it), then by
	// the kind of mark.
	//
	// Up: the building leaves the map's cells (MapClass::RemoveContentAt
	// at its origin cell, slot 110).
	//
	// Down and ChangeRedraw: a type with a ToTile turns into ground: when
	// the origin cell is free (slot 107), every cell of the footprint that
	// could hold the building (CellClass::CanThisExistHere), does not show
	// the tile already and is not a road loses its smudge and gets the
	// tile's object (the type's slot 35, then Unlimbo at the cell's
	// centre), the shroud and the fog are lifted one cell around it for
	// the player's own house (MapClass::RevealArea2 twice), the footprint
	// and the ring around it are redrawn, and when at least one cell took
	// the tile the radio links are told (NotifyUnlink) and the building
	// removes itself (UnInit); the answer is true. Otherwise TechnoClass's
	// mark is taken back (Mark(Up)) and the answer is false. A Wall type
	// makes its ToOverlay on the origin cell for the owner's country and
	// removes itself the same way. Any other building, unless the mark is
	// ChangeRedraw, answers false when the origin cell is not free;
	// otherwise it enters the map's cells (MapClass::AddContentAt), takes
	// the position its type gives the origin cell's centre (type slot 27),
	// moves every animation to its place (the type's BuildingAnim
	// position through TacticalClass::PixelToCoords, added to slot 43),
	// takes the smudges off its footprint and redraws the footprint and
	// the ring around it.
	//
	// Change: the light the building is drawn with (the cell's, through
	// slot 281, tinted when iron-curtained or the target of the air strike
	// on record) is noted in LightDrawn and, with the palette of slot 121,
	// handed to the animations whose type asks for the cell drawer; every
	// animation takes the building's Translucency (16 for a hidden one of
	// 15).
	bool Mark(MarkType mark) override;

	// Slot 69 (+0x114): draws the building's shape at `location`, cut to
	// `bounds`, through TechnoClass::DrawObject (0x705E00). Nothing
	// without an image (slot 27) or for an InvisibleInGame type. A
	// building being sold out of its build-up state first makes its
	// animations invisible. The colour added is that of the [ColorAdd]
	// entry [AudioVisual] LaserTargetColor names while an air strike is on
	// record, of ForceShieldColor under a force shield, none on a shrouded
	// centre cell. A gate on the move (mission Open with the transition
	// under way) draws the stage the transition has reached, GateStages +
	// 1 frames further when not above ConditionYellow, and nothing else.
	// Otherwise: the image (the DeployingAnim, or RoofDeployingAnim for a
	// hovering or jumpjet first link, while unloading) at the frame of
	// GetShapeNumber held to the first half of the frames, with the depth
	// shape BuildingZShape placed by the foundation and the type's
	// ZShapePointMove; then the bib (frame GetShapeNumber) once past the
	// build-up state; then, while unloading, the UnderDoorAnim (or
	// UnderRoofDoorAnim), frame 1 when damaged.
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override;

	// Slot 54 (+0xD8): the building is put on the map at `coords`.
	//
	// Walls first: when the cell is free (slot 107) a wall tower sells the
	// owner's wall under it (overlay types 2 and 0), a ToOverlay type the
	// owner's wall of its own kind, and a gate the owner's walls and laser
	// fences on its whole footprint (HouseClass::SellWall, silent;
	// RemoveLaserFenceAt).
	//
	// A Wall type is placed as its overlay (the type's slot 35 and the
	// overlay's Unlimbo); the cell notes the owner, the first radio link
	// is told (NotifyUnlink), the shroud and fog are lifted for the owner
	// around it by the type's Sight, and the building removes itself;
	// false when the cell is taken or the overlay could not be placed.
	//
	// A type with a PowersUpBuilding goes into the owner's own building
	// on the cell (DisplayClass::GetObjectAt) when its ID is that name
	// and a level is free: PowersUpToLevel -1 takes the next free level,
	// 1 to 3 only an untouched building. The target's animation name for
	// the level becomes the upgrade's ImageFile, the target advances
	// (AdvanceUpgrade, PowersUpToLevel times) and notes the upgrade type,
	// the owner rechecks power, radar, superweapons and tech tree, and
	// the upgrade removes itself. False otherwise.
	//
	// Any other building: a fence section takes its dark frame by the
	// facing, a post replaces the owner's fence section on the cell;
	// TechnoClass's body (false ends it); then the building is entered in
	// the world's books: the owner's cloak note, the rebuild flag of a
	// computer player in multiplayer, the fog (FreezeInFog when every cell
	// is fogged under fog of war), the base spacing (0x455F10), the
	// blocking count of the cells around, the owner's centre and factory
	// counts, discovery by the player (or the light source of a lit type),
	// the fences of a post (0x452DC0 four ways, CreateEndPost), the
	// sidebar, the type's natural particle system, the wall connections
	// beside a wall tower or gate, the spotlight, the primary factory, and
	// the owner's lists of buildings by trait; the owner's production of
	// the type's Factory kind is looked at again.
	bool Unlimbo(CoordStruct const & coords, DirType facing) override;

	// Slots 293 and 294 (+0x494, +0x498): the radar starts (stops) showing
	// the building on every pixel of its foundation's pixel list (RadarClass
	// 0x656580) around RadarPosition, and IsRadarTracked says which.
	void RadarTrackingStart() override;
	void RadarTrackingStop() override;

	// Slot 85 (+0x154): a planted C4 is dropped (its timer restarted with
	// nothing left, the planter forgotten) before TechnoClass's body.
	void IronCurtain(int duration, HouseClass * source, bool forceShield) override;

	// Slot 101 (+0x194). Pure: BuildingClass's body (0x43C2D0, 2,959
	// bytes) is not converted.
	RadioCommand ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *& data) override = 0;

	// Slot 171 (+0x2AC): a firing garrison (slot 256) counts as armed;
	// otherwise TechnoClass's test.
	bool IsArmed() const override;

	// gamemd 0x454250 BuildingClass::ReadyToNextMission() const
	bool ReadyToNextMission() const override { return IsReadyToCommence != false; }

	// Slot 136 (+0x220): guarding an area is plain guarding for a
	// building: a jump through slot 135 (Mission_Guard).
	int Mission_AreaGuard() override;

	// Slot 161 (+0x284): a factory for anything but infantry and vehicles,
	// unless it repairs or clones units.
	bool IsUnitFactory() const override;

	// Slot 254 (+0x3F8): the weapon in slot `index`. An upgrade that has
	// one comes first; a garrison that may fire (slot 256, with a firing
	// occupant on record) answers that occupant's occupy weapon (the type's
	// OccupyWeapon, EliteOccupyWeapon for an elite soldier), or the
	// occupant's own weapon 0 when it has none; otherwise TechnoClass's
	// answer.
	WeaponStruct * GetWeapon(int index) override;

	// Slot 195 (+0x30C): a building that never changed hands gives an
	// Engineer ([General] Engineer) 25 times in 100 when its type is a
	// structure factory (Factory=BuildingType, a construction yard); the
	// number 0..99 is drawn from the scenario's generator before the type
	// is looked at, so every unchanged building costs one number.
	// Otherwise TechnoClass's crew.
	InfantryTypeClass * GetCrew() const override;

	// Slot 212 (+0x350): whether the building works. Not without power
	// (HasPower) unless two or more infantry overpower it; not while an
	// EMP holds it, with no health left, while a Powered type that drains
	// power stands in a house short of power (again unless overpowered
	// twice), while a PoweredSpecial type's house is blacked out or being
	// drained, while a NeedsEngineer type has none, and not while being
	// built or sold (GetCurrentMission, slot 97, is asked twice).
	bool IsPowerOnline() const override;

	// Slot 242 (+0x3C8): a building being sold or without power drops its
	// target. Otherwise a null target, a building without a weapon 0, one
	// whose weapon 0 fires an AA projectile and one close enough to attack
	// `target` (slot 235) take it through TechnoClass's body. A target out
	// of reach is dropped instead, and a TickTank or Artillary type
	// (a deployed vehicle) of a house no human controls that is not under
	// an EMP then sells itself to go after it (QueueMission(Selling) and
	// NextMission, slots 122 and 123).
	void SetTarget(AbstractClass * target) override;

	// gamemd 0x4581F0 BuildingClass::GetOccupantCount() const
	int GetOccupantCount() const override { return Occupants.Count; }

	// Slot 288 (+0x480): unless the building is being sold, a unit
	// factory or a construction yard also records the destination as its
	// archive target (a rally point); TechnoClass's body does nothing.
	void SetDestination(AbstractClass * destination, bool unknown) override;

	// Slot 292 (+0x490). Pure: BuildingClass's body (0x458A80, 809 bytes)
	// is not converted.
	bool ForceCreate(CoordStruct & coord, unsigned unknown) override = 0;

	// Slots of TechnoClass's and ObjectClass's vtables that
	// src/techno/technoclass.h and src/object/objectclass.h do not declare
	// yet; plain methods here (MERGE).
	//
	// Slot 41 (+0xA4): the position plus the type's TargetCoordOffset.
	CoordStruct * GetTargetCoords(CoordStruct * result) const override;
	// Slot 45 (+0xB4): the position plus the type's ExitCoord, or the
	// position itself when the type has none.
	CoordStruct * GetExitCoords(CoordStruct * result, int unused) const override;
	// Slot 256 (+0x400): garrisoned by someone and allowed to fire.
	bool CanOccupyFire() const override;
	// Slot 257 (+0x404): half the smaller side of the foundation.
	int GetOccupyRangeBonus() const override;
	// Slot 27 (+0x6C): the type's shape once the building is past its
	// build-up state and placed on the map (ActuallyPlacedOnMap), else
	// the type's build-up shape (which may be read from its file now).
	SHPStruct * GetImage() const override;
	// Slots 181 to 183 (+0x2D4 .. +0x2DC): what the AI's threat sums count
	// the building as against aircraft, armor and infantry: the type's
	// three values.
	int GetAntiAirValue() const override;
	int GetAntiArmorValue() const override;
	int GetAntiInfantryValue() const override;
	// Slot 187 (+0x2EC): what is added to the building's depth when it is
	// drawn: less the screen height of its altitude (TacticalClass::
	// AdjustForZ of slot 116, GetZ), plus the turret animation's ZAdjust
	// for a type whose turret is a voxel.
	int GetZAdjustment() const override;
	// Slot 255 (+0x3FC): the type has a turret, or one of the placed
	// upgrades does.
	bool HasTurret() const override;
	// Slot 281 (+0x464): the brightness the building is drawn with while
	// it flashes: on every other pair of frames (bit 1 of the flash count)
	// `intensity` goes up by 500, or down by 500 when it is over 1500.
	// TechnoClass declares this slot, so this one is a real override.
	int GetFlashingIntensity(int intensity) const override;
	// Slot 9 (+0x24): TechnoClass's body; the owner's country index is
	// noted (OwnerCountryIndex) and the owner counts the building
	// (HouseClass::AddTracking). With a type: Health and EstimatedHealth
	// take its Strength, Ammo its InitialAmmo (its Ammo when that is -1),
	// the facing its ROT; when the type has a build-up shape (slot 48,
	// which may read it from its file) the shape is dropped again
	// (BuildingTypeClass::ClearBuildUp) and HasBuildUp set, otherwise
	// AI_Sellable is cleared; a Trainable type that unpacks into a vehicle
	// and is not Naval starts veteran in a house whose war factory a spy
	// entered. A SecretLab type joins SecretLabs.
	void Init() override;
	// Slot 75 (+0x12C): the rectangle the building's pictures can cover
	// on the screen: the type's GetImageBounds moved to the screen position
	// of slot 43 (TacticalClass::CoordsToClient). The answer is kept with
	// the position and the view's corner it was worked out for
	// (RenderDimensionsDrawn, RenderCoordsDrawn, TacticalPosDrawn) and
	// given again while neither changes.
	RectangleStruct * GetRenderDimensions(RectangleStruct * result) override;
	// Slot 65 (+0x104): draws the building when it has to be drawn.
	// Outside Armageddon mode and with a game window, nothing happens (and
	// false is answered) unless the building is flagged for redraw or
	// `force` is set, and is on the map (IsOnMap) and not in limbo. Then
	// the redraw flag is cleared and `*bounds` becomes its overlap with the
	// battlefield's rectangle (Drawing::Intersect). False when that
	// overlap misses the building's picture (slot 75, GetRenderDimensions,
	// moved by the battlefield's corner). Otherwise the building's screen
	// position (slot 43 through TacticalClass::CoordsToClient) is moved
	// left and up by as much as `*bounds` starts right of and below the
	// battlefield's corner, and the building is drawn there: with the low
	// byte of `unknown` clear through slot 69 (DrawIt), with it set through
	// BuildingClass's own slot 313 (Draw) unless the building is fogged;
	// the answer is true either way.
	bool DrawIfVisible(RectangleStruct * bounds, bool force, unsigned unknown) override;
	// Slot 313 (+0x4E4), one of BuildingClass's own (YRpp: Draw). Pure:
	// the body (0x43DA80) is not converted.
	virtual void Draw(Point2D const & point, RectangleStruct const & rect) = 0;
	// Slot 91 (+0x16C). Pure: BuildingClass's body (0x442230) is not
	// converted.
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override = 0;
	// Slot 168 (+0x2A0): TechnoClass's test, and no Sensors type of
	// another house on the foundation or the ring of cells around it: on
	// each cell from one before the building's own cell to its width and
	// height past it, the techno nearest the cell's corner
	// (CellClass::FindTechnoNearestTo; the cell's infantry instead when
	// that is the building itself) must not be a sensing techno of another
	// house.
	bool IsReadyToCloak() const override;
	// Slot 245 (+0x3D4). Pure: BuildingClass's body (0x448260) is not
	// converted.
	bool SetOwningHouse(HouseClass * house, bool announce) override = 0;
	// Slot 311 (+0x4DC), one of BuildingClass's own (YRpp: Place): what a
	// building does once it stands on the map (`captured` for one that
	// changed hands). Pure: the body (0x445F80, 4160 bytes) is not
	// converted; map action 0x6E4200 calls it after ForceCreate.
	virtual void Place(bool captured) = 0;
	// Slots 317 and 318 (+0x4F4, +0x4F8), YRpp's names: a building counts
	// its sensors, for its owner, on (and off) the cells around `cell`
	// (walked like the disguise detector's, below), and every unit,
	// infantry and aircraft standing on such a cell is told
	// (TechnoClass::Sensed, slot 264). Activate only when the building
	// works (IsPowerOnline, slot 212), over the type's SensorsSight.
	// Quirk kept: Deactivate walks the type's CloakRadiusInCells (the byte
	// at +0x1707, sign-extended), not SensorsSight, and does not ask
	// whether the owner senses the cell.
	virtual void SensorArrayActivate(CellStruct cell);
	virtual void SensorArrayDeactivate(CellStruct cell);
	// Slots 319 and 320 (+0x4FC, +0x500), YRpp's names: a building whose
	// type detects disguises (DetectDisguiseRange) counts itself, for its
	// owner, on every cell less than that many cells from `cell` (the cell
	// of its own position, slot 18, when `cell` is the zero cell): a
	// square of offsets -range .. range - 1 in X and Y, of which those
	// inside the circle are taken. Activate only when the building works
	// (IsPowerOnline, slot 212); Deactivate always. Cells off the map all
	// count on the map's one stand-in cell.
	virtual void DisguiseDetectorActivate(CellStruct cell);
	virtual void DisguiseDetectorDeactivate(CellStruct cell);
	// Slot 321 (+0x504), the last of BuildingClass's own (YRpp:
	// AlwaysZero).
	// gamemd 0x452250 BuildingClass::AlwaysZero()
	int AlwaysZero() { return 0; }

	// Whether units may pass: always for anything but a gate; a gate only
	// while it stands open (mission Open with the gate's transition timer
	// in its "0, 1" state).
	bool IsTraversable() const;

	// Asks a gate to open: unless it is opening already (mission Open and
	// the timer in neither its "1, 0" nor its "0, 0" state) the Open
	// mission is started from scratch, and the answer is no; otherwise the
	// answer is IsTraversable's. Always yes for anything but a gate.
	bool MakeTraversable();

	// The power this building makes: the type's Power, plus
	// ExtraPowerBonus when flagged, plus ExtraPowerBonus per passenger of
	// an absorber (bio reactor), plus the upgrades' Power; scaled by the
	// health fraction when the type is Powered (HasPower); nothing while
	// being warped out.
	int GetPowerOutput() const;

	// Whether every cell of the footprint is fogged for the player.
	bool IsAllFogged() const;

	// Lets the unit out of this tank bunker: its locomotor is switched on
	// and sent one cell toward the south-west, its speed restored, the
	// link cut on both sides and the radio told.
	void UnloadBunker();

	// One bit per side (0 north, 1 east, 2 south, 3 west) whose neighbour
	// cell holds a live, placed FirestormWall building.
	unsigned GetFWFlags() const;

	// Whether the type absorbs units or infantry (YRpp lists this as
	// TechnoClass::IsAbsorbAllowed; it reads the building type's flags).
	bool IsAbsorbAllowed() const;

	// Deletes the animation in a slot (All: every slot) and clears it.
	void DestroyNthAnim(BuildingAnimSlot slot);

	// Starts the animation type `animName` in `slot`, at the type's
	// position for the slot (BuildingAnim[slot].Position through
	// TacticalClass::PixelToCoords, added to slot 43), delayed by
	// `effectDelay`, one loop. A change of the damaged state (IsDamaged
	// against `damaged`) first replays every animation there is in its
	// other set (PlayAnimOfSlot). Nothing more for a name that is no
	// animation type. The new animation takes the slot's ZAdjust and YSort,
	// counts as a building animation, is fogged with the building, takes
	// over the frame of the animation it replaces (which is deleted), is
	// powered down when the building is not working and both the type and
	// the slot are Powered, takes the building's palette and light when
	// its type asks for the cell drawer, is invisible in the turret slot
	// of a type with a voxel barrel, and paused while the building is
	// being warped out. The animations already there take the building's
	// Translucency.
	void PlayAnim(char const * animName, BuildingAnimSlot slot, bool damaged, bool garrisoned, int effectDelay);

	// (?) PlayAnim with the slot's own name: the Damaged one when
	// `damaged`, else the Garrisoned one when `garrisoned`, else Anim;
	// nothing for an empty name. Named by behavior.
	void PlayAnimOfSlot(BuildingAnimSlot slot, bool damaged, bool garrisoned, int effectDelay);

	// (?) What an upgrade does to the building. First, unless it is at
	// full Strength already: Health becomes the type's Strength, a damaged
	// building replays its animations undamaged, the damage smoke is
	// removed when the health is above ConditionYellow, the four Active
	// animations that are missing start, and the building is redrawn.
	// Then the level goes up: false when UpgradeLevel is the type's
	// Upgrades already; otherwise UpgradeLevel is counted up and the
	// animation of that upgrade slot (its Damaged one when not above
	// ConditionYellow) played. [General] WallTower instead takes the next
	// of its three turrets (the animation "<ImageFile>_B", "_C", "_D" in
	// the turret slot, unless the turret is a voxel) and counts
	// UpgradeLevel up without limit. Named by behavior.
	bool AdvanceUpgrade();

	// (?) What the animations do when the power goes: a Powered one stops
	// (AnimClass::PowerDown); a PoweredLight one is deleted, and when that
	// was the Special animation of an IsAnimDelayedFire type whose Active
	// animation is Powered, the Active one is played again; a
	// PoweredEffect one is deleted and remembered in AnimStates, and
	// SuperThree leaves the SuperLowPower animation behind. Named by
	// behavior.
	void PowerDownAnims();

	// Switches the building's extras on (YRpp's names): StuffEnabled, the
	// light source (LightSourceClass::Activate), a laser fence post's
	// fences (CreateEndPost) and the Powered animations (PowerUp).
	void EnableStuff();
	// And off: also a cloak generator notes the radius to take back, a gap
	// generator at work closes its gap (slot 262).
	void DisableStuff();

	// Power on (YRpp's name): only for a building without power that no
	// EMP holds. HasPower, a redraw, the owner rechecks power, radar and
	// tech tree, EnableStuff (in line), the owner's production of the
	// type's Factory kind is looked at again, and the player hears
	// EVA_BuildingOnLine for a building of his own.
	void GoOnline();
	// Power off: only for a building with power whose type drains power
	// or is Powered. The reverse, with DisableStuff and
	// EVA_BuildingOffLine.
	void GoOffline();

	// (?) Makes this the house's primary factory of its kind (the type's
	// Factory; a naval and a land factory do not compete). Another placed
	// primary factory of the kind is demoted when `takeOver`, and keeps the
	// title otherwise. A construction yard then tells the house (0x50DB00).
	// Answers whether IsPrimaryFactory changed; false for a type that
	// produces nothing. Named by behavior.
	bool MakePrimaryFactory(bool takeOver);

	// (?) 0x455F10, behind a pending seam: marks the base-spacing cells
	// around the building for the owner and widens the owner's base
	// rectangle. Named by behavior; called by Unlimbo.
	void MarkBaseSpacing(bool cellsOnly);

	// (?) 0x452DC0, behind a pending seam: builds the fence sections from
	// this post to the owner's post in `direction`. Named by behavior;
	// called by Unlimbo.
	void BuildLaserFence(int direction);

	// (?) `object` as a building: itself when its kind is Building, else
	// null (also for null). The executable's out-of-line copy of the cast.
	// Named by behavior.
	static BuildingClass * Cast(AbstractClass * object);

	// Slot 79 (+0x13C): only a deployed vehicle (the type's IsVehicle) is
	// selectable like a unit: TechnoClass's answer then, false otherwise.
	bool CanBeSelectedNow() const override;

	// (?) How full the building's ore storage is, in quarters of the
	// type's Storage: 0 when nothing is stored. Named by behavior.
	int GetStorageStage() const;

	// (?) Makes an object of `type` for the owner (the type's slot 35) and
	// lets it out (slot 64, KickOutUnit, with the zero cell); whether that
	// answered anything but 0. Named by behavior.
	bool CreateAndKickOut(ObjectTypeClass * type);

	// (?) Every animation takes the translucency `level`, 16 for 15 on a
	// building hidden from view (VisualCharacter 5). Named by behavior.
	void SetAnimsTranslucency(int level);

	// (?) Whether `upgrade` may go into this building for `house`: the
	// owner's own building, named by the upgrade's PowersUpBuilding, with
	// a level free (PowersUpToLevel -1: fewer levels than the type's
	// Upgrades, or none yet; 1 to 3: none yet). The test Unlimbo makes in
	// line. Named by behavior.
	bool CanTakeUpgrade(BuildingTypeClass const * upgrade, HouseClass const * house) const;

	// (?) Hands `palette` and `tint` to the animations whose type asks for
	// the cell drawer; every animation takes the building's Translucency
	// (16 for a hidden building of 15). Named by behavior.
	void SetAnimsLight(LightConvertClass * palette, int tint);

	// The radius of the circle drawn around the selected building, in
	// cells (YRpp's name): the type's PsychicDetectionRadius when it has
	// one; a gap generator's GapRadiusInCells (SuperGapRadiusInCells while
	// supercharged); a sensor array's or cloak generator's
	// CloakRadiusInCells; else the Range of the turret weapon; else 0.
	int GetRadialIndicatorRange();

	// (?) The light the building is drawn with for a cell light of
	// `intensity`: the flashing one (slot 281), tinted when
	// iron-curtained or the target of the air strike on record. Named by
	// behavior.
	int GetLightIntensity(int intensity) const;

	// (?) Puts `infantry` at the end of Overpowerers, listed once. Named
	// by behavior.
	void ListOverpowerer(InfantryClass * infantry);

	// (?) Whether anything but the building itself is on a cell of its
	// footprint (slot 66). Named by behavior.
	bool HasOthersOnFoundation() const;

	// (?) Whether the building blocks `cell`: only a cell it stands on;
	// then always for a type with NumberImpassableRows -1 and for a
	// bunker holding a unit, else for the first NumberImpassableRows
	// columns of the footprint. Named by behavior.
	bool BlocksCell(CellClass const * cell) const;

	// Slots 133 and 137 (+0x214, +0x224): BuildingClass's vtable holds
	// jumps to MissionClass's bodies.
	int Mission_Capture() override;
	int Mission_Harvest() override;

	// (?) The laser fence post of the owner found from this building's
	// centre cell in `direction` (a FacingType), at most `range` cells
	// away (negative: the type's GuardRange in cells for a post, one cell
	// otherwise; at least one). The first building met ends the search
	// unless `throughFence` and it is one of the owner's fence sections
	// lying along `direction`. Null for none. Named by behavior.
	BuildingClass * FindLaserFencePost(int direction, bool throughFence, int range) const;

	// Lights or darkens the fences of a laser fence post (YRpp's name):
	// only for a live LaserFencePost on the map. In each of the four
	// directions, the owner's fence sections lying that way (at most
	// GuardRange cells) get their frames: lit ones (first, middle and
	// last section each its own) when this post and the post at the other
	// end (FindLaserFencePost) both work, are switched on and are neither
	// sold nor built; dark ones otherwise. Unless `force`, a fence already
	// in the right state (frames 8 and up are dark) is left alone. A fence
	// that lights up destroys every unit, aircraft and infantry standing
	// in it.
	void CreateEndPost(bool force);

	// (?) Takes down the owner's fence sections from this post in
	// `direction`, at most GuardRange cells: each is removed (UnInit), or
	// with `explode` blown up ([CombatDamage] C4Warhead for its own
	// health). Anything else in the way ends the walk. Named by behavior.
	void RemoveLaserFence(int direction, bool explode);

	// (?) The fence section on `cell` goes: the post at the end its
	// facing points to takes down the fence back to it (RemoveLaserFence);
	// a section without such a post is removed alone. Named by behavior.
	static void RemoveLaserFenceAt(CellStruct const * cell);

	// When the building is warped out by a temporal weapon: power off and
	// every animation paused at its frame.
	void DisableTemporal();
	// When it comes back: power on and the animations resume.
	void EnableTemporal();

	// The power this building draws: the type's Drain, plus ExtraPowerDrain
	// when flagged, plus the upgrades' Drain when upgraded; nothing while
	// unpowered or being warped out.
	int GetPowerDrain() const;

	// Whether `infantry` may walk in: never into a building that cannot
	// be occupied, is being built or sold, stands outside the playable
	// area or is being warped out. An Occupier gets in when the building
	// is its owner's or a passive country's, has room left, is not in the
	// red and the soldier is not mind controlled; an Assaulter when the
	// building is not an ally's and somebody is inside. Nobody else.
	bool CanBeOccupiedBy(InfantryClass const * infantry) const;

	// The frame of the type's shape the building is drawn with (see the
	// definition for the cases).
	int GetShapeNumber() const;

	// What a secret lab lets its owner build: the type's SecretInfantry,
	// else its SecretUnit, else its SecretBuilding, else the boon this
	// building was given (SecretProduction); null for none.
	TechnoTypeClass * GetSecretProduction() const;

	// The superweapon type the building grants (Type->SuperWeapon), or -1
	// when there is none or when that weapon needs a second building
	// (SuperWeaponTypeClass::AuxBuilding) of which the owner has no active
	// one (HouseClass::ActiveBuildingTypes). The type is found through
	// SuperClass::Array at the type's index, unchecked: the array holds
	// every house's instances in type order, so the first house's
	// instance answers for all.
	int FirstActiveSWIdx() const;

	// The same for the second weapon (Type->SuperWeapon2).
	int SecondActiveSWIdx() const;

	// The building goes under the fog: it is deselected (slot 84) and a
	// FoggedObjectClass is made of it (0x4D0EF0, with `flag`). For every
	// cell of the type's foundation (without the bib) around the
	// building's own cell, the fogged object is added to `list` when the
	// cell is `cell` (and `cell` is given), else to the cell's
	// FoggedObjects, a vector made on demand with room for one and a step
	// of one.
	void FreezeInFog(DynamicVectorClass<FoggedObjectClass *> * list, CellClass * cell, bool flag);

	// Every building alive (YRpp BuildingClass::Array, 0xA8EB40): the
	// generated BuildingClass_Array of game/initialvalues.h.
	static DynamicVectorClass<BuildingClass *> & Array;

	// (?) Every building of a SecretLab type (the vector at 0x8B41E0, the
	// generated g_8b41e0 of game/initialvalues.h). Named by behavior.
	static DynamicVectorClass<BuildingClass *> & SecretLabs;

	// The depth shape buildings are drawn against (0x89DDBC, YRpp
	// FileSystem::BUILDINGZ_SHA); null until the file loader sets it
	// (MERGE: belongs with the other loaded files).
	static SHPStruct * BuildingZShape;

	BuildingTypeClass * Type = nullptr;    // +0x520
	FactoryClass * Factory = nullptr;      // +0x524  what the building is producing
	CDTimerClass C4Timer;                  // +0x528  until a planted C4 goes off
	int BState = 0;                        // +0x534  the state animation playing (YRpp BStateType)
	int QueueBState = 0;                   // +0x538  the state to play next
	int OwnerCountryIndex = 0;             // +0x53C  the owning country's ArrayIndex when Init ran
	InfantryClass * C4AppliedBy = nullptr; // +0x540
	unsigned unknown_544 = 0;              // +0x544  YRpp's name; Unlimbo clears it
	AnimClass * FirestormAnim = nullptr;   // +0x548
	AnimClass * PsiWarnAnim = nullptr;     // +0x54C
	CDTimerClass FactoryRetryTimer;        // +0x550
	AnimClass * Anims[21] = {};            // +0x55C  one per BuildingAnimSlot
	bool AnimStates[21] = {};              // +0x5B0  YRpp's name; PowerDownAnims notes the PoweredEffect animations it deleted
	AnimClass * DamageFireAnims[8] = {};   // +0x5C8
	bool RequiresDamageFires = false;      // +0x5E8
	BuildingTypeClass * Upgrades[3] = {};  // +0x5EC
	int FiringSWType = 0;                  // +0x5F8  the superweapon type being launched; -1 from the constructor
	int WallTowerTurret = 0;               // +0x5FC  (?) YRpp unknown_5FC: which of the wall tower's three turrets is up
	BuildingLightClass * Spotlight = nullptr; // +0x600  the searchlight of a HasSpotlight type
	CDTimerClass GateTimer;                // +0x604  YRpp RateTimer GateTimer: the countdown,
	int GateTimerRate = 0;                 // +0x610  and its rate
	LightSourceClass * LightSource = nullptr; // +0x614  the light of a type with a LightIntensity
	unsigned LaserFenceFrame = 0;          // +0x618
	unsigned FirestormWallFrame = 0;       // +0x61C
	StageClass RepairProgress;             // +0x620  for hospital, armory and unit repair
	RectangleStruct RenderDimensionsDrawn{0, 0, 0, 0}; // +0x63C  (?) what slot 75 answered last
	CoordStruct RenderCoordsDrawn{0, 0, 0}; // +0x64C  (?) the position that answer was for
	Point2D TacticalPosDrawn{0, 0};        // +0x658  (?) and the view's corner
	bool HasPower = false;                 // +0x660
	bool IsOverpowered = false;            // +0x661
	bool RegisteredAsPoweredUnitSource = false; // +0x662  YRpp's name
	int SupportingPrisms = 0;              // +0x664
	bool HasExtraPowerBonus = false;       // +0x668
	bool HasExtraPowerDrain = false;       // +0x669
	DynamicVectorClass<InfantryClass *> Overpowerers; // +0x66C  the infantry overpowering it (two or more: powered whatever the house has)
	DynamicVectorClass<InfantryClass *> Occupants; // +0x684  garrisoned infantry
	int FiringOccupantIndex = 0;           // +0x69C  which occupant fires
	AudioController Audio7;                // +0x6A0
	AudioController Audio8;                // +0x6B4
	bool WasOnline = false;                // +0x6C8
	bool ShowRealName = false;             // +0x6C9
	bool BeingProduced = false;            // +0x6CA  YRpp's name (AI_REBUILDABLE under [Structures])
	bool ShouldRebuild = false;            // +0x6CB  YRpp's name (AI_REPAIRABLE under [Structures]): a computer player rebuilds it
	bool HasEngineer = false;              // +0x6CC  passes the type's NeedsEngineer test
	CDTimerClass CashProductionTimer;      // +0x6D0
	bool AI_Sellable = false;              // +0x6DC  YRpp's name (AI_SELLABLE under [Structures])
	bool IsReadyToCommence = false;        // +0x6DD
	bool NeedsRepairs = false;             // +0x6DE
	bool C4Applied = false;                // +0x6DF
	bool NoCrew = false;                   // +0x6E0
	bool unknown_bool_6E1 = false;         // +0x6E1
	bool unknown_bool_6E2 = false;         // +0x6E2
	bool HasBeenCaptured = false;          // +0x6E3  changed hands at least once
	bool ActuallyPlacedOnMap = false;      // +0x6E4
	bool unknown_bool_6E5 = false;         // +0x6E5
	bool IsDamaged = false;                // +0x6E6  YRpp's name: the damaged set of animations is playing
	bool IsFogged = false;                 // +0x6E7  a FoggedObjectClass stands in for it
	bool IsBeingRepaired = false;          // +0x6E8
	bool HasBuildUp = false;               // +0x6E9
	bool StuffEnabled = false;             // +0x6EA  YRpp's name: EnableStuff / DisableStuff
	char HasCloakingData = 0;              // +0x6EB  YRpp's name; -1 when a cloak generator went off
	unsigned char CloakRadius = 0;         // +0x6EC  the radius of the cloak to take back
	char Translucency = 0;                 // +0x6ED  YRpp's name
	int StorageFilledSlots = 0;            // +0x6F0  YRpp's name
	TechnoTypeClass * SecretProduction = nullptr; // +0x6F4  the boon a secret lab was given
	ColorStruct ColorAdd{};                // +0x6F8
	int unknown_int_6FC = 0;               // +0x6FC
	short LightDrawn = 0;                  // +0x700  (?) the light Mark(Change) worked out last
	unsigned char UpgradeLevel = 0;        // +0x702  how many upgrades are placed
	signed char GateStage = 0;             // +0x703  -1 from the constructor
	int PrismStage = 0;                    // +0x704  YRpp PrismChargeState
	CoordStruct PrismTargetCoords{};       // +0x708
	int DelayBeforeFiring = 0;             // +0x714
	int TankBunkerState = 0;               // +0x718
};
