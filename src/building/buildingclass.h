#pragma once

#include "audio/audiocontroller.h"
#include "runtime/timer.h"
#include "stage/stageclass.h"
#include "runtime/vectorclass.h"
#include "techno/technoclass.h"

class AnimClass;
class BSurface;
class BuildingLightClass;
class CCINIClass;
class CellClass;
class FactoryClass;
class FoggedObjectClass;
class LightConvertClass;
class LightSourceClass;
struct Matrix3D;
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

	// Slot 8: the two looping sounds (+0x6B4, +0x6A0) stop (their handles
	// are destroyed with the members after this body, nothing in between
	// touches them); the light source is switched off and deleted;
	// everything that points at the building is told
	// (AnnounceExpiredPointer, removed); the building goes into limbo
	// (BuildingClass::Limbo, called directly), leaves Array and SecretLabs,
	// deletes all its animations (DestroyNthAnim(All)) and gives back its
	// type's build-up shape (ClearBuildUp); the fires go (UnInit). In a
	// running game a cloak generator takes its cloak back: HasCloakingData
	// -1, the radius the type's when it was 0 (a dead store: it is then
	// set to 1), a redraw, and one step of UpdateCloak (0x454DB0, called
	// directly, with true). When the building grants a superweapon
	// (FirstActiveSWIdx or SecondActiveSWIdx not -1, inlined) the owner
	// rechecks its superweapons. In a running game the owner rechecks its
	// power when the health differs from unknown_544, and a building with
	// a type is taken off the owner's tracking (when it has one) and goes
	// into limbo once more. The factory is deleted, the building leaves
	// the animation and factory listeners and the id table (TargetIndex,
	// its archive forgotten), the type is forgotten and the building is no
	// longer alive; the occupant vectors and TechnoClass's destructor
	// follow. The type is read unchecked for ClearBuildUp and the
	// superweapon test (a fault without one; FIX BuildingDestructorNoType
	// in the body skips both), and the power recheck writes through the
	// owner unchecked although the tracking step after it tests the owner
	// for null (FIX BuildingDestructorNoOwner skips it for an ownerless
	// building).
	~BuildingClass() override;

	// gamemd 0x459EC0 BuildingClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Building; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0x720).
	// gamemd 0x459E70 BuildingClass::Size() const
	int Size() const override { return 0x720; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 18 (+0x48): the centre of the footprint: Location plus half a
	// cell for every cell of the foundation beyond the first, in X by its
	// width and in Y by its height (without the bib).
	CoordStruct * GetCoords(CoordStruct * result) const override;

	// Slot 23 (+0x5C), YRpp AI: one logic frame. In order: the working /
	// not-working sound follows the power (on a change UpdatePowerState
	// runs); the damage fires come (CreateDamageFireAnims) or go with the
	// health (red for a garrisonable type, else yellow); a turret's
	// TurretIsRotating; a temporal weapon warping it runs its frame. A
	// building being warped out or in only sparkles (ChronoSparkle1 every
	// 24 frames, at each occupant's muzzle position when it has
	// MaxNumberOccupants) and drops its target. Otherwise: cash production
	// (when one frame is left on CashProductionTimer it restarts and, for a
	// powered building of a house whose country is not MultiplayPassive,
	// pays or charges ProduceCashAmount), an airstrike aimed at it redraws
	// it, a SAM drops a target that is not flying, UpdateAnimations,
	// IsReadyToCommence cleared when the next mission was taken, then
	// TechnoClass's frame (TechnoClass::Update). A building still alive: gattling bookkeeping (TurretAnimFrame
	// counts while the gattling value is above 0, twice when not attacking,
	// and the value runs down GuardAreaTargetingDelay + 5 frames after the
	// last shot), Ammo refilled to the type's for anything but a hospital
	// or armory, the queued state animation started, a health change
	// rechecks the owner's power and radar. At no health the fires go and,
	// once C4Timer is out, the building leaves (Limbo, EjectSurvivors with
	// C4AppliedBy, UnInit, AfterDestruction). Else UpdateDelayedFire,
	// UpdateOverpowered (Overpowerable types, in line), UpdateGarrisonOwner
	// (CanBeOccupied types), UpdateRepairs, UpdateFactory (types with a
	// Factory), a planted C4 that went off (all the health as C4Warhead
	// damage, or, for a BridgeRepairHut, the wooden or concrete bridge
	// around it destroyed), and a target out of reach dropped (an aircraft
	// only once it has landed).
	void Update() override;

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

	// Slot 55 (+0xDC). For good (`permanently`): the building's factory
	// abandons its production and is deleted; then, with an owner, each
	// primary factory of the owner for the building's Factory kind (for a
	// construction yard the five building ones, otherwise
	// HouseClass::GetPrimaryFactory with Naval) whose object no other
	// building of the owner can produce (FindFactory while this one counts
	// as InLimbo) has that production abandoned (HouseClass 0x4FAA10); every
	// link is told NotifyUnlink. Otherwise only the links that are not the
	// owner's allies are told (all of RadioLinks' capacity). Then
	// ObjectClass's body.
	void Disappear(bool permanently) override;

	// (?) What a destroyed building leaves behind (called from 0x4400E5
	// and from ReceiveDamage at 0x4426A2). When the type gives a rubble
	// image (GetRubbleImage: LeaveRubble), every cell of the foundation
	// (no bib) is redrawn and gets overlay 239 (0xEF) and no Rubble, its
	// attributes and zones worked out again and its targeting cleared;
	// then the origin cell (under the render coordinates) gets Rubble =
	// Type and the union of its containing and shape rectangles, made
	// relative to the view, is registered dirty, and the cell marked
	// visible. A type with CrateBeneath then places a crate there: money
	// (0) with CrateBeneathIsMoney, otherwise powerup 0x14.
	void AfterDestruction();

	// Slot 60 (+0xF0): marks the cell under `coords` as holding a building
	// (bit 0x80 of its OccupationFlags). Slot 60 of ObjectClass's vtable is
	// not declared in src/object/objectclass.h yet, so a plain method here
	// (MERGE).
	void MarkAllOccupationBits(CoordStruct const & coords) override;

	// Slot 61 (+0xF4): clears that bit.
	void UnmarkAllOccupationBits(CoordStruct const & coords) override;

	// Slot 64 (+0x100), YRpp KickOutUnit: lets `techno` out of the
	// building (`cell` the exit cell asked for). Answers 0 (failed), 1
	// (busy) or 2 (out); the object is first marked IsInPlayfield. Unlimbo
	// runs with ScenarioInit raised by one on most roads.
	// - An aircraft (the owner's AI state and ProducingAircraftTypeIndex
	//   reset): with a free dock (or an ion storm and a type not
	//   AirportBound) it lands on the pad (SetZ 0; on the dock coordinates
	//   with PoseDir, linked and tethered, DockNowHeadingTo this, sent on to
	//   ArchiveTarget unless AirportBound; during an ion storm next to the
	//   building instead); without one an AirportBound type fails, any
	//   other comes in at a random cell of the visible map's edge nearer
	//   the building and flies (ForceMission Move) to ArchiveTarget or a
	//   place near the building.
	// - A unit or infantry: busy unless the building is a hospital, armory
	//   or weapons factory or has a free radio link; the AI state reset for
	//   the kind (not for a hospital or armory). A refinery or weeder puts
	//   its vehicle two cells off and starts it harvesting (answering 0, a
	//   quirk), anything else is scattered. A shipyard: a cell toward
	//   ArchiveTarget off the building on free water, else a free cell
	//   nearby. A war factory: SetArchiveTarget; while unloading an idle
	//   factory building of the same type lets it out, else busy; otherwise
	//   out at GetExitCoords, linked, tethered, and the factory unloads.
	//   Other buildings: at FindExitCell's cell (failed when none), on the
	//   building's own cell next to it (moved by ExitCoord for the
	//   barracks' exits), facing outward; barracks first copy a soldier
	//   into each of the owner's cloning vats; the product moves out and a
	//   computer's (or a hospital's) guards where WhereToGo sends it.
	// - A building of the AI's base plan (not for a human owner): placed at
	//   its node's cell, a found place (FindBuildLocation with
	//   ScoreByDistance) or its upgrade cell; FlushForPlacement decides:
	//   placed (2; slave miner deployed, wall or firestorm wall made, a wall
	//   tower takes the next base defence node's place), busy (1; the
	//   node's failures counted, a node that failed too often in
	//   multiplayer dropped) or refused (0; the nodes at that cell forgotten,
	//   or a wall or gate node dropped).
	// - Anything else fails.
	int KickOutUnit(TechnoClass * techno, CellStruct cell) override;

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

	// Slot 70 (+0x118): the building drawn again in two bands (the shape
	// cut at its middle row), each through DrawObject at the frame of
	// GetShapeNumber, brightness the cell's Intensity_Normal: nothing
	// without an image (slot 27), for InvisibleInGame, or while a gate opens
	// (mission Open) with its UnloadTimer under way (not AreStates00). The
	// image is the shape, or while unloading (mission Unload) the type's
	// DeployingAnim when it has one (RoofDeployingAnim when the factory's
	// object is a JumpJet type). With `split` the location's Y less half
	// the image's height (toward zero): the top band in `bounds` cut to
	// `split` rows (quirk kept: compared with the height, not with the
	// rectangle's bottom), depth -2 - AdjustForZ(GetZ()), gradient 2; the
	// bottom band from bounds.Y + split, the image's height tall, held to
	// the bottom of `bounds` and to its top (the point moved down as
	// much), at the location less `split` rows, depth -AdjustForZ(GetZ()),
	// gradient 0. A band of no rows is not drawn.
	void DrawAgain(Point2D const & location, RectangleStruct const & bounds) const override;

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

	// Slot 53 (+0xD4): takes the building off the map. A building on the
	// map with a type first: its eight damage fires go, a building that
	// was placed takes its share off the owner's counts (ore purifiers,
	// airport docks, hospital and repair-bay heal steps; none below zero),
	// a fence post takes its fences down, and outside scenario set-up the
	// sensor and disguise-detector ranges go and the base spacing is
	// unmarked (0x4561F0; not for a deployed harvester or a strange
	// building). Outside an active game that is all: true, without
	// TechnoClass's body. Otherwise the walls beside a wall tower join up
	// again (and an undamaged one is damaged by 200), as do the walls at the
	// ends of a gate, the blocking count of the footprint and its ring
	// drops (not for a type that becomes a tile), the tactical view redraws
	// the building's rectangle, the spotlight goes, and the owner's factory
	// count, tech tree, centre, sidebar (the player's building) and base
	// plan (0x50A490) are told. Then, in every case, TechnoClass's body
	// (0x6F6AC0) answers; the owner acquires a threat node again when one
	// of the upgrades was one, and looks at its production of the type's
	// Factory kind again. A fence post outside scenario set-up ends dark.
	bool Limbo() override;

	// Slots 293 and 294 (+0x494, +0x498): the radar starts (stops) showing
	// the building on every pixel of its foundation's pixel list (RadarClass
	// 0x656580) around RadarPosition, and IsRadarTracked says which.
	void RadarTrackingStart() override;
	void RadarTrackingStop() override;

	// Slot 260 (+0x410), YRpp UpdateCloak. First the building's own
	// cloak, from its centre cell: while cloaking (CloakState 1) the
	// Translucency climbs by one up to 15 (a redraw at 1, 6 and 11), the
	// animations take it (SetAnimsTranslucency, inlined) and at 15 the
	// building is cloaked (2) and its natural particle system deleted;
	// while uncloaking (3) it falls by one down to 0 (a redraw at 0, 5
	// and 10), the animations take it, and at 0 the building is uncloaked
	// (0) and, without a particle system and with a type whose
	// NaturalParticleSystemLocation is not the zero coordinate, makes the
	// type's NaturalParticleSystem at the building's position plus that
	// offset, aimed at the cell under the building. A cloaked building
	// that must not be (slot 169) uncloaks (slot 279, not silent); an
	// uncloaked one ready to cloak (slot 168) cloaks (slot 280).
	//
	// Then, for a CloakGenerator type while HasCloakingData is not 0,
	// one step of the generator's circle on CloakMask (a square of side
	// `size`, its centre at size / 2 on both axes, matching the
	// building's centre cell): growing (HasCloakingData above 0) the
	// radius goes up by one until it is the type's CloakRadiusInCells
	// (then HasCloakingData is 0), the mask is cleared and the circle of
	// the radius drawn in 1 (XSurface::FillCircle); every cell under a 1
	// that the owner does not cloak yet is cloaked for it
	// (CloakGen_AddHouse) and its units, infantry and aircraft hear of
	// it (Sensed, slot 264); a building of the owner centred on such a
	// cell undoes this step (the radius goes back down by one) and ends
	// it. Shrinking (HasCloakingData 0 or below) the radius goes down by
	// one until it is 0 (then HasCloakingData is 0 too), the mask is
	// filled with 2, the type's full circle drawn in 0 and the new one,
	// when not 0, in 1; every cell under a 0 that the owner cloaks is
	// uncloaked for it (CloakGen_RemHouse) and its objects told; a
	// building of the owner centred on such a cell undoes this step and
	// ends it unless `force`. When the radius has reached 0, every other
	// live building with a CloakGenerator type that is online (slot 212)
	// and not changing its circle, whose centre is less than twice
	// (this type's radius + 2) cells from this one's, starts growing its
	// circle again (HasCloakingData 1, its radius 0 when it was full, a
	// redraw) one cell smaller (its radius down by one when not 0). The
	// mask is locked for the walk and never unlocked (as in the
	// original). The mask is read unchecked: without one (no scenario
	// start made one) the executable faults; FIX CloakGeneratorNoMask in
	// the body skips the generator step then.
	void UpdateCloak(bool force) override;

	// Slot 85 (+0x154): a planted C4 is dropped (its timer restarted with
	// nothing left, the planter forgotten) before TechnoClass's body.
	void IronCurtain(int duration, HouseClass * source, bool forceShield) override;

	// Slot 101 (+0x194): the building's answers to its radio. TechnoClass's
	// body (0x6F4AB0) is asked first or last for most
	// commands, its answer often dropped:
	// - NotifyUnlink (3): the idle state (BeginMode(1)); positive.
	// - NotifyUnloaded (8): a repair bay or bunker whose sender is still
	//   within 384 leptons answers positive at once; otherwise a weapons
	//   factory, repair bay or bunker tells it to run away (23).
	// - 11 (construction starts): the Repair mission queued; positive.
	// - 12 (construction done): unless selling, Guard queued and a
	//   construction yard swaps its build animations for Production.
	// - RequestRedraw (13): a weapons factory answers positive itself.
	// - 14 (docking): with power, a docker is linked and sent where it
	//   belongs: a helipad's pad, a refinery's or weeder's dock cell (3
	//   east, 1 south of the corner), a hospital's or armory's own cell.
	// - 15 (may I enter?): for an allied, powered building that is neither
	//   built nor sold: absorbers by kind, size and room; grinders; bunkers
	//   and repair bays by kind; hospitals and armories (infantry not
	//   controlling or controlled, the building's Ammo set); helipads
	//   (aircraft); refineries and weeders (an empty one, for harvesters or
	//   weeders). Water and land do not mix unless the visitor is
	//   amphibious.
	// - 16 (are you a refinery?): an own, placed, empty refinery, repair
	//   bay or weeder with a free link.
	// - 21 (I'm in): absorbers say yes; repair bays, reloaders, hospitals,
	//   armories and bunkers start Repair (the visitor sleeps); a refinery
	//   sends the visitor to Unload.
	// Everything else is TechnoClass's.
	RadioCommand ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *& data) override;

	// YRpp's name: the building's state animation (YRpp BStateType: 0
	// construction, 1 idle, 2 active, ...) becomes `state`; while one
	// plays, a state other than construction waits in QueueBState unless
	// the scenario is being set up. During setup the idle and the four
	// active animations start as well (damaged or garrisoned names when
	// so). The state's first frame and frame time (scaled by the game
	// speed for a Normalized type, construction excepted) restart
	// Animation.
	void BeginMode(int state);

	// Slot 171 (+0x2AC): a firing garrison (slot 256) counts as armed;
	// otherwise TechnoClass's test.
	bool IsArmed() const override;

	// Slot 241 (+0x3C4): TechnoClass's search with the threats both
	// weapons may fire at (WeaponTypeClass::AllowedThreats, a weapon with
	// a type only) and ground threats (bit 0) added.
	AbstractClass * GreatestThreat(unsigned threat, CoordStruct * coords, bool onlyTargetHouseEnemy) override;

	// gamemd 0x454250 BuildingClass::ReadyToNextMission() const
	bool ReadyToNextMission() const override { return IsReadyToCommence != false; }

	// Slot 135 (+0x21C): guarding. A gattling type's spin slows by the
	// mission's accumulated time first (GattlingRateDown, the time
	// cleared). An armed building (slot 171) is ready to commence and,
	// with a target, switches to Attack (1) - unless it is an EMPulseCannon,
	// a superweapon building (one whose weapon needs an auxiliary building
	// the owner has none active of guards like the others) or an empty
	// garrison (CanBeOccupied, no occupants); otherwise it waits the
	// mission control's AARate. An unarmed building answers 100 for
	// HasStupidGuardMode; otherwise status 0 takes the idle state
	// (BeginMode(1)) and goes to status 1, where a repair, reload or bunker
	// building queues Repair for the first linked techno that is entering,
	// within 64 leptons and answers QueryMoving positively (and is done);
	// a weapons factory then clears its bib (ClearFactoryBib). A reloading
	// building with a link that does not answer QueryReadiness but answers
	// QueryMoving positively queues Repair. The delay: Rate (three times
	// for anything but a repair building) plus 0 to 2.
	int Mission_Guard() override;

	// Slot 143 (+0x23C): unloading. Occupants are thrown out first
	// (EjectOccupants(false, false)). An absorber (UnitAbsorb,
	// InfantryAbsorb) with passengers lets the first one out: of the eight
	// directions from the one opposite the building's facing, the first
	// whose next two cells are free for it (then: whose next cell is free,
	// from the second direction on) and not flagged 0x100; it is put down
	// there (infantry at a free spot of the cell, others in a nearby free
	// cell for its speed type), facing that way, with ScenarioInit raised
	// meanwhile; leaving a bio reactor plays LeaveBioReactorSound and
	// counts the infantry for its house again; it moves on to the farther
	// cell (the nearer one in the second pass) and an ExtraPowerBonus
	// building rechecks its owner's power. When it cannot be put down it
	// goes back inside (Undiscover). A building that is no weapons factory
	// toggles a super gap generator's radius (with power; otherwise the
	// plain radius again) and goes back to Guard (answering 1). A weapons
	// factory steps its door: 0 the vehicle inside guards, the door opens,
	// the production animation plays (damaged at yellow health), status 1
	// (4 for a naval yard); 1 the bib is cleared (ClearFactoryBib) - status
	// 2 once nothing is in the way; 2 with the door open the vehicle moves
	// out: a Drive locomotor along track 0x42 to the exit, a Tunnel or
	// Teleport one carried by a new Drive locomotor (destroyed by C4 when
	// that cannot carry it), anything else to the cell four right and one
	// down; at half speed, status 3 (no vehicle: the door closes, status
	// 4); 3 the door closes once the vehicle is untethered; 4 once shut
	// the building idles. The delay: Rate plus 0 to 2.
	int Mission_Unload() override;

	// Slot 132 (+0x210): attacking. A SAM site (SAM) works in two steps
	// against aircraft in the air only (any other target, or none, is
	// dropped; without an aircraft the building guards again): step 0
	// waits for full power when the type is Powered and drains, turns its
	// facing (PrimaryFacing) toward the target (FireAngleTo, slot 314) and
	// goes to step 1 once within 0x2000; step 1 asks weapon 0's fire
	// error with range: OK fires both weapons (slot 243, 0 then 1) and
	// goes back to step 0, FACING goes back to step 0, ILLEGAL / CANT /
	// RANGE drop the target (step 0), any other error stays in step 1;
	// another step waits the mission control's AARate plus 0 to 2 frames. Any other building: without a target it drops
	// the target (slot 242), forgets its supporting prisms, takes the next
	// planning node when not warping in and, unless waiting (Wait), queues
	// Guard. With one it picks its weapon (slot 185), is ready to commence
	// and asks the fire error with range; FACING with a voxel turret
	// (TurretAnimIsVoxel, slot 255) snaps the facing to the target when
	// the turn left is within the type's ROT (its low byte times 256 as a
	// signed short; ROT 0 always) and asks again. Then: OK fires
	// (below), FACING and REARM turn to the target and speed a gattling up
	// (REARM otherwise counts TurretAnimFrame up) answering 2, BUSY slows
	// a gattling down, CLOAKED uncloaks (not silent) and slows a gattling
	// down before turning, ROTATING and MOVING turn; AMMO, ILLEGAL, CANT
	// and RANGE drop the target as with none (a gattling slowing down
	// before Guard) and turn to whatever target is left. Turning clears
	// MissionAccumulateTime. Firing: a building with an upgrade placed
	// fires both weapons when its first upgrade fires repeatedly
	// (TechnoTypeClass::FiresRepeatedly) and nothing otherwise; a prism
	// tower (Rules PrismType) below PrismSupportMax supporters recruits the
	// nearest idle prism of its owner within its secondary weapon's range
	// (its rearm timer and delay run out, not drained, not attacking, not
	// itself) to fire at its weapon's firing point (StartDelayedFire stage
	// 2), else charges itself (stage 1, weapon 0); an IsAnimDelayedFire
	// type charges itself with its weapon (stage 1); anything else fires
	// its weapon. After firing a gattling speeds up, anything else counts
	// TurretAnimFrame up. Mostly 1.
	int Mission_Attack() override;

	// Slot 136 (+0x220): guarding an area is plain guarding for a
	// building: a jump through slot 135 (Mission_Guard).
	int Mission_AreaGuard() override;

	// Slot 145 (+0x244): the build-up. Status 0: the construction state
	// (BeginMode(0)), RequestBeginProduction to the first link, the type's
	// BuildupSound (else the rules' Construction sound, none when both are
	// -1) at the building, then status 1. Status 1: the sound follows the
	// building; once IsReadyToCommence, RequestEndProduction and
	// NotifyUnlink to the first link, the idle state (BeginMode(1)), Place
	// (slot 311, not captured), Guard queued, the turret turned to the
	// low byte of the type's field_ED8 (not for a LaserFence), the type's
	// build-up shape released and the sound's loop ended. Both statuses
	// ask for a redraw. Always 1.
	int Mission_Construction() override;

	// Slot 146 (+0x248), YRpp Mission_Selling: the sale, or the pack-up of
	// a building that may turn back into its vehicle (CanUndeploy). Every
	// call first drops the repair (SetRepairState(0)). Status 0: an
	// Artillary or TickTank that may pack up drops its target; one that
	// may pack up says VoiceDeploy and plays its DeploySound; a slave
	// miner's base sent to an ore cell moves its slave manager on; a
	// bunker lets its vehicle out. A building with upgrades sells only the
	// last one (its refund paid, the upgrade taken off, power and radar
	// rechecked, "EVA_StructureSold" for the player's own) and goes back
	// to Guard. Otherwise: not ready, NotifyLeave to each link, a laser
	// fence post loses its fences, the damage fires go out; status 1.
	// Status 1 (nothing while tethered): NotifyUnlink to each link. When
	// selling (no ArchiveTarget or no UndeploysInto): a bio reactor's
	// passengers come out at the building (each counted once more as the
	// house's infantry, scattered, hunting for a computer house; dead when
	// the building has NoCrew), the occupants are ejected and the crew
	// (GetCrewCount soldiers of GetCrew, at most one Engineer) is put down
	// at random foundation cells and scattered. The player hears the
	// rules' SellSound (unless packing up) and the type's PackupSound;
	// the construction state plays backwards (BeginMode(0)), status 2,
	// and a selected building is selected again. Status 2: the sound
	// follows the building; once IsReadyToCommence the owner rechecks its
	// tech tree, the target goes and the player's sale says
	// "EVA_StructureSold". Packing up: an Artillary turns barrel and body
	// to their start first; then the UndeploysInto vehicle is made at the
	// building (one cell down and right of the location's cell for a
	// foundation wider or taller than 2), with the same share of health,
	// the slave manager, group, veterancy, barrel facing, tag, queued
	// voice and selection; whoever targeted the building targets it; the
	// building disappears (no vehicle: the refund is paid). Selling: the
	// owner gets the refund and the stored ore, the building leaves the
	// map (UnInit) and a cloak generator takes its cloak back. Always 1.
	int Mission_Selling() override;

	// Slot 147 (+0x24C): the repair mission (a bunker's state is updated
	// first). A construction yard: status 0 plays the active state and
	// the pre-production animation (status 2); status 2 queues Guard and
	// drops that animation once no link is left; 1. A hospital or an
	// armory: status 0 starts RepairProgress (rate 1, one frame) and
	// spends one Ammo (a hospital only when its type's Ammo is not -1),
	// then status 2, where the progress steps until it reaches IRepairRate
	// minutes: then a hospital asks its first link RequestRepair (Blocked:
	// the passenger kicked out; Negative or Done: kicked out with Guard
	// queued, Done for the player's house with a radar event, the
	// "EVA_UnitRepaired" voice and the rules' HealCrateSound), an armory
	// makes the first link veteran (elite unless its veterancy is
	// negative) and kicks the passenger out with Guard queued. A service
	// depot (UnitRepair): status 0 lets the first link in when it stopped
	// within 100 leptons of the dock (200 for a hover or ship locomotor;
	// status 1, answer 3) and otherwise powers its locomotor (unless ion
	// storms keep it off); status 1 switches the locomotor of a unit on
	// the pad off, starts the repair (status 2, the special animation,
	// "EVA_Repairing" for the player) while RequestRepair is answered for
	// a damaged or ManualReload unit, sells a useless computer unit, and
	// sends a unit at full health away (back to its archive target for a
	// computer house, else to the exit cell or the building's archive
	// target's cell); status 2 steps the progress and each URepairRate
	// minutes asks RequestRepair: Blocked closes (and says
	// "EVA_InsufficientFunds" to a player without money), anything other
	// than positive closes and sends the unit away. An airfield
	// (UnitReload): every docked craft is rearmed and repaired or, once
	// done, sent on (idle, Guard, its next planning waypoint); ReloadRate
	// minutes while any waits, else Guard queued and 3. Anything else: 15.
	// Otherwise the mission control's Rate in frames.
	int Mission_Repair() override;

	// Slot 148 (+0x250): a superweapon building's launch. A NukeSilo, by
	// MissionStatus: 0 starts the launch state (BeginMode(2)) and puts a
	// PSIWARN animation (owned by the house, invisible, kept in
	// PsiWarnAnim) on the house's NukeTarget, falling into 1, which moves
	// to the open state (BeginMode(4), status 2) once IsReadyToCommence,
	// falling into 2: the FiringSWType's weapon makes its projectile at
	// the target (speed 255, bright), the PSIWARN animation follows it,
	// and it leaves straight up from the firing point (slot 44) with the
	// NukeTakeOff animation (ZAdjust -100), status 3 (answer 1); 3 closes
	// (BeginMode(5), status 4, answer 6); 4 goes idle with Guard queued
	// (60). After a silo's other statuses, and for anything else, a set
	// FiringSWType fires weapon 0 at the NukeTarget cell and queues Guard.
	// An EMPulseCannon, by status: 0 turns the body (FireAngleTo), then
	// the barrel (slot 178), at the house's EMPTarget, status 1 when both
	// point there; 1 plays PULSBALL at the firing point (32); 2 fires the
	// first weapon at the EMPTarget (not in Armageddon or for the zero
	// cell: idle and Guard, 60) at 3/4 of the speed for the range, along
	// the barrel's pitch, with the recoil and a Report sound (not for a
	// Gattling type), status 3; 3 levels the barrel and goes idle with
	// Guard queued (60). Otherwise the mission control's Rate in frames.
	int Mission_Missile() override;

	// Slot 161 (+0x284): a factory for anything but infantry and vehicles,
	// unless it repairs or clones units.
	bool IsUnitFactory() const override;

	// Slots 80 and 81 (+0x140, +0x144): the player's click with this
	// building selected, on a cell or on an object; always true.
	//
	// CellClickedAction: Attack (action 5) is ClickedMission(Attack) on
	// the map's cell. Move or Harvest (1, 6): a construction yard that is
	// not a human's in a multiplayer game with MCVRedeploy that nobody
	// mind-controls sends nothing; any other building that undeploys
	// (UndeploysInto) or is a unit factory (slot 161) moves its rally
	// point there (SetRallypoint, with the effect), and one that undeploys
	// then sends a Sell event for itself. Other actions do nothing.
	//
	// ObjectClickedAction: Attack (5) on an object is ClickedMission(Attack)
	// (nothing on null). Self (4): a factory sends a Primary event for
	// itself; then a GapGenerator, a bio reactor (UnitAbsorb or
	// InfantryAbsorb) and a building with occupants (slot 258) each give
	// ClickedMission(Unload) (one call each that applies). Detonate (0x37):
	// a Detonate event for itself in the name of the attached bomb's
	// house. Move (1): a factory of infantry, vehicles or aircraft moves its
	// rally point to the object's cell; anything else sends an Archive
	// event (this building, the object).
	bool CellClickedAction(int action, CellStruct * cell, CellStruct * cell2, bool unknown) override;
	bool ObjectClickedAction(int action, ObjectClass * target, bool unknown) override;

	// Slot 219 (+0x36C): a resource destination that is also a gatherer
	// (the slave miner's base) targeting an ore cell says the type's
	// VoiceHarvest (when it has one); otherwise TechnoClass's body.
	void VoiceDeploy() override;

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

	// Slot 178 (+0x2C8), YRpp vt_entry_2C8: the pitch to fire at `target`
	// with. A laser first weapon (IsLaser): without a target the barrel's
	// facing; otherwise from the turret's place (render coordinates moved
	// by the turret animation's pixel position, at the first weapon's FLH
	// height) to the lead-aim coordinates: level 0x4000 when at the same
	// height, else asin(level / full distance) as a facing, mirrored
	// (0x8000 less it) when aiming down. An EMPulseCannon: the ballistic
	// direction from the muzzle (slot 192) to the target's centre at the
	// speed for its 3D distance, tried again at 10/8 of that speed. Any
	// other building: TechnoClass's. `target` is a cell for the EMP (the
	// one caller, Mission_Missile, never passes null).
	DirStruct * vt_entry_2C8(DirStruct * result, AbstractClass * target) override;

	// Slot 180 (+0x2D0): how many survivors leave the wreck. None with
	// NoCrew or a type that is not Crewed; otherwise the refund (the
	// type's slot 46, not the full price) divided by [General]
	// AlliedSurvivorDivisor, SovietSurvivorDivisor or ThirdSurvivorDivisor
	// for the owner's side 0, 1 or 2 (none for any other side or a 0
	// divisor; twice the divisor for a captured building), held to 1..5.
	int GetCrewCount() const override;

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

	// Slot 292 (+0x490), YRpp ForceCreate: puts the building on the map at
	// `coord` facing `facing` whatever stands there. Each footprint cell
	// (slot 66, from the cell of `coord`) loses its overlay (with its data
	// and rubble type), and its objects are taken off (Limbo); anything
	// that is no techno, or a building, stops it: what was taken off goes
	// back to its own Location and the answer is false (the overlays stay
	// removed). Then the building is unlimboed; when that fails it is
	// removed (UnInit), the objects go back, false. Otherwise each object
	// taken off, the last first, stands on the centre of the nearest free
	// cell to its own (NearByLocation as its type's SpeedType, any zone,
	// Normal, bridges allowed) facing north, or is removed; true.
	bool ForceCreate(CoordStruct & coord, unsigned facing) override;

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
	// Slot 170 (+0x2A8): a building without a turret (slot 255) points at
	// its target, from its centre; otherwise, and without a target, its
	// facing (PrimaryFacing).
	DirStruct * TurretFacing(DirStruct * buffer) const override;
	// Slot 194 (+0x308): without a target the facing rounded to 1/256 of
	// a turn; with a turret that is not a voxel the facing rounded to 1/32;
	// otherwise the direction the building fires at the target in (slot
	// 314). The two rounded answers write only the low word of `buffer`.
	DirStruct * GetRealFacing(DirStruct * buffer) const override;
	// Slot 26 (+0x68): a building that is not Translucent draws as
	// TechnoClass says. Translucency 10 or less (also below 0): indistinct
	// (1) up to 5, darken (2) above. More: with `specificOwner` (its low
	// byte) shadowy (3) when `whoIsAsking` senses the cell under the
	// building (hidden, 5, without one); otherwise shadowy for the player's
	// own, a cell the player senses (slot 202), no game window, or
	// outside a campaign when owner and player are allied both ways;
	// hidden else.
	int VisualCharacter(short specificOwner, HouseClass * whoIsAsking) const override;
	// Slot 192 (+0x300): where a shot of weapon `weaponIndex` leaves. A
	// garrisoned building (CanBeOccupied, slot 258 above 0): the firing
	// occupant's MuzzleFlash pixel offset; else the type's
	// PrimaryFirePixelOffset when it has one: either through the tactical
	// view's pixel matrix, added to X and Y of the render coordinates
	// (slot 43). Without one: the barrel's end for a BarrelAnimIsVoxel
	// type (GetBarrelEndCoords), else TechnoClass's turret position with,
	// for a TurretAnimIsVoxel type, the turret animation's pixel offset
	// added to X and Y.
	CoordStruct * vt_entry_300(CoordStruct * result, int weaponIndex) const override;
	// (?) Where the voxel barrel ends: the type's
	// VoxelBarrelOffsetToBarrelEnd (its Y for the burst shot 0, negated
	// for shot 1, none else; with `previousShot` the shot before the
	// current one, the last of the salvo before the first) through the
	// barrel's matrix (GetVoxelBarrelOffsetMatrix), added to the render
	// coordinates with the turret animation's pixel offset on X and Y.
	// Named by behavior.
	CoordStruct * GetBarrelEndCoords(CoordStruct * result, int weaponIndex, bool previousShot) const;
	// Slot 238 (+0x3B8), YRpp's name: a building of the player at this
	// computer destroyed by someone notes its cell (from slot 19) in the
	// ring of last radar events. Without a killer nothing happens.
	void Destroyed(ObjectClass * killer) override;
	// Slot 281 (+0x464): the brightness the building is drawn with while
	// it flashes: on every other pair of frames (bit 1 of the flash count)
	// `intensity` goes up by 500, or down by 500 when it is over 1500.
	// TechnoClass declares this slot, so this one is a real override.
	int GetFlashingIntensity(int intensity) const override;
	// Slot 282 (+0x468), YRpp's name: with a RefinerySmokeParticleSystem
	// in the type, one particle system of it for each of the four
	// RefinerySmokeOffsets that is neither (0, 0, 0) nor (128, 128, 0)
	// (the second compared through CoordStruct::operator==): made at
	// Location plus the offset with the building as its owner, no target
	// (target coordinates (0, 0, 0)) and no house, its Lifetime the type's
	// RefinerySmokeFrames (read once, at the start). The harvester's
	// unloading (UnitClass::Mission_Unload) calls it on the refinery each
	// time it dumps.
	void UpdateRefinerySmokeSystems() override;
	// Slot 19 (+0x4C): where a docker is sent: a helipad's, repair bay's
	// or bunker's dock (slot 42), else the centre (slot 18).
	CoordStruct * GetDestination(CoordStruct * result, TechnoClass * docker) const override;
	// Slot 107 (+0x1AC): 0 (free) or 7 (no): the destination cell asked,
	// for a building that can pack up and is on the map, whether its type
	// can stand there (CellClass::CanThisExistHere with its SpeedType and
	// owner), otherwise the type's placement question (slot 42).
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override;
	// Slot 38 (+0x98): not while drained by a tower or Unsellable; yes
	// for a built-up building playing a state animation, unless being built
	// or sold; yes for a firestorm wall while its owner's firestorm is off.
	bool CanBeSold() const override;
	// Slot 40 (+0xA0): not while EMP-locked; yes for a unit factory
	// (slot 161); a construction yard only for a human, outside the
	// campaign, with MCVRedeploy and not mind controlled; then whether the
	// type packs up into a vehicle.
	bool IsControllable() const override;
	// Slot 289 (+0x484): placed in a running game for the first time
	// (`initial`, outside setup and Armageddon mode), the build-up state
	// and Construction; otherwise the idle state and Guard. False.
	bool EnterIdleMode(bool initial, bool unused) override;
	// Slot 295 (+0x49C): the radar redraws the foundation's pixels.
	void RadarTrackingFlash() override;
	// Slot 184 (+0x2E0): every live unit heading for a point on this
	// building, with no destination object or this one, scatters.
	void GotHijacked() override;

	// Wave 14b (src/building/buildingslots14.cpp).
	//
	// Slot 174 (+0x2B8): a type that shows ore (PipScale 2) fills the
	// owner's weed storage share of its pips (type slot 29, truncated)
	// when it is a Weeder, none otherwise; any other scale TechnoClass's.
	int GetPipFillLevel() const override;
	// Slot 240 (+0x3C0): ILLEGAL (5) for a garrison building that may not
	// fire or holds no one (slot 258), one drained by a tower, one being
	// sold or built (slot 97); CANT (6) for an EMPulseCannon or one
	// without power (slot 212); REARM (3) while DelayBeforeFiring runs.
	// Then TechnoClass's answer; when that is OK and the building has a
	// turret (slot 255), FACING (2) unless PrimaryFacing is within 0x800
	// of the angle to the target (slot 314; exactly for a voxel turret).
	int GetFireError(AbstractClass * target, int weaponIndex, bool checkRange) override;
	// Slot 82 (+0x148): redrawn when `duration` is not 0, TechnoClass's
	// flash, then the animations take the building's light, palette and
	// translucency anew (as Mark(Change) works them out, LightDrawn too).
	void Flash(int duration) override;
	// Slot 201 (+0x324): never for an Invisible type or in limbo; the
	// player's own once discovered. Anything else must stand in the usable
	// area (slot 18's cell, with the level check). It shows outright
	// unless cloaked, at translucency 15, fogged (IsFogged) or shrouded at
	// both corners of its foundation (with a game window); otherwise only
	// to the player's sensors (slot 202), noting `*detection` 1 when the
	// player is not allied with the owner and it is neither fogged nor
	// shrouded.
	bool IsRadarVisible(int * detection) const override;
	// Slot 76 (+0x130): the range ring of a powered building of the
	// player's with a range (GetRadialIndicatorRange) above 0: one ring of
	// that many cells in the owner's colour, darkened, with the sweeping
	// lines when the argument's low byte is set; for a
	// ConcentricRadialIndicator type a pulse by the clock (timeGetTime /
	// 2, 1,024 steps): the ring in the first half (fading from white over
	// the first quarter) and an inner ring growing toward it, drawn once
	// more than 32 pixels across.
	void DrawRadialIndicator(unsigned unknown) override;
	// Slot 44 (+0xB0): a garrison fires from the firing occupant's
	// MuzzleFlash, a type with a PrimaryFirePixelOffset from it (both in
	// pixels, TacticalClass::ApplyMatrix_Pixel, added to the leptons as
	// they are) over the corner (slot 43) or, with PrimaryFireDualOffset,
	// TechnoClass's FLH; a voxel barrel from its end (GetBarrelEndCoords,
	// the previous shot's); otherwise TechnoClass's FLH (over no offset),
	// moved by the turret animation's position for a voxel turret. `base`
	// is not read.
	CoordStruct * GetFLH(CoordStruct * result, int weaponIndex, CoordStruct base) const override;
	// Slot 28 (+0x70): None for an InvisibleInGame type. A building that
	// unpacks asks TechnoClass without the fog when `checkFog` is set; its
	// Move onto unshrouded ore is Harvest (6) for a type that is
	// ResourceDestination and ResourceGatherer. Move or NoMove: None for a
	// Move of a building that cannot be controlled; a unit factory needs
	// force move (else None) and, for vehicles or infantry, NoMove where
	// its products cannot go (slot 179, or an impassable cell that is not
	// a bridge head). An Attack whose weapon cannot fire at the ground or
	// of an EMPulseCannon is None, and None while selling. A unit factory
	// of the player's always answers Move.
	int MouseOverCell(CellStruct const * cell, bool checkFog, bool ignoreForce) const override;
	// Slot 29 (+0x74): None for an InvisibleInGame type or over one.
	// TechnoClass's answer; ToggleSelect as it is. Self_Deploy: a gap
	// generator of the player's needs more spare power than its
	// ExtraPowerDrain unless supercharged; otherwise someone inside (a bio
	// reactor's passengers, a garrison) or a factory; a primary factory
	// answers None. Attack: None as in slot 28; NoMove at an Immune
	// object. Move or NoMove: Select for a building that cannot be
	// controlled; a factory of vehicles, infantry or aircraft needs force
	// move (else Select) and, but for aircraft, NoMove where its products
	// cannot reach the object's cell.
	int MouseOverObject(ObjectClass const * object, bool ignoreForce) const override;

	// Wave 14b, second part (src/building/buildingslots14b.cpp).
	//
	// Slot 42 (+0xA8): where `docker` meets the building. A Weeder: the
	// middle of the cell two east and one south of its corner cell (slot
	// 110), at its height. A Refinery: ObjectClass's answer moved 128 east.
	// A Bunker, for a docker: the corner 128 off its centre (slot 18) on
	// the docker's side, by the docker's 256-step direction from it
	// (Math::atan2 less a quarter turn, times -32768 / pi): north-east
	// below 0x40, south-east below 0x80, south-west below 0xC0, else
	// north-west. A Helipad or UnitRepair: its centre moved by the
	// docker's dock offset (DockingOffsets: the first for one dock, the
	// one of the docker's radio link otherwise; none without docks or a
	// link). Anything else ObjectClass's answer.
	CoordStruct * GetDockCoords(CoordStruct * result, TechnoClass * docker) const override;
	// Slot 149 (+0x254), Mission_Open: a Gate opens (UnloadTimer toward 11
	// over DeployTime, the GateDown sound, the area redrawn), stays open
	// while anyone stands on its foundation and GateCloseDelay (a
	// GateTimer counted in frames) after, then closes (toward 10, the
	// GateUp sound) and goes idle (slot 289) once shut, its GateStage
	// following the transition (of GateStages). A type that is no Gate
	// queues Guard and answers 1.
	int Mission_Open() override;

	// Slot 309 (+0x4D4), one of BuildingClass's own: (?) the cell where
	// `techno` leaves the building, the first one that is legal and that
	// `techno` would find free (its slot 107: facing none, level -1, no
	// source; the `alt` flag as noted), from the building's cell (slot
	// 110): a GDI barracks' (1, 2), a Nod barracks' (2, 2), a Yuri
	// barracks' (2, 1) (each alt); for a naval weapons factory the cells
	// (1, 1), (1, 0) and (0, 1) from the cell of its dock for `techno`
	// (slot 42); `preferred` unless it is the zero cell; then, for a type
	// with FoundationOutside that is no Hospital, those cells in order;
	// for any other, the row below the foundation and the row above it
	// (from one left to one right of it, alternating; alt) and then the
	// column right of it and the column left of it (from one above to one
	// below it, alternating; alt). None: the zero cell (0x89C818).
	virtual CellStruct * FindExitCell(CellStruct * result, TechnoClass * techno, CellStruct preferred) const;

	// Slot 310 (+0x4D8), YRpp's name: the distance in leptons from the
	// object (slot 18) to the dock it would use here (slot 42), truncated.
	virtual int DistanceToDockingCoord(ObjectClass * object) const;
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
	// Slot 313 (+0x4E4), one of BuildingClass's own (YRpp: Draw): what
	// goes on top of the building's picture at `point`, cut to `rect`.
	// While a unit drives out (Unload) of a tethered building, every linked
	// object that is on the map and not a building is drawn at its screen
	// position (DrawIt), unless fog of war is on and its position or its
	// destination is fogged. The door (DoorAnim) is drawn at the stage of
	// the unload transition (DoorStages, the damaged set after the first
	// with DamagedDoor), and a closed door asks for a redraw. A type whose
	// turret animation is a voxel (TurretAnimIsVoxel) draws, unless it is
	// being built up or sold (and not Artillary), its turret and barrel
	// voxels turned by the facings (the barrel before or after the turret
	// by the facing's quarter), at the turret animation's position, lit by
	// the cell and tinted for an airstrike or a force shield (none when
	// shrouded); with BarrelAnimIsVoxel only the barrel
	// (GetVoxelBarrelOffsetMatrix), the turret animation drawn behind or
	// in front of it.
	virtual void Draw(Point2D const & point, RectangleStruct const & rect);
	// Slot 314 (+0x4E8), one of BuildingClass's own (YRpp: FireAngleTo,
	// which types the target ObjectClass; the caller hands it Target): the
	// direction from the firing point to `target`'s centre. The firing
	// point is the centre moved by the type's PrimaryFirePixelOffset,
	// unless that is (0xFFFF, 0xFFFF), else by the turret animation's
	// position unless that is (0, 0), each turned into leptons by the
	// tactical view (ApplyMatrix_Pixel).
	virtual DirStruct * FireAngleTo(DirStruct * buffer, AbstractClass * target) const;
	// Slot 315 (+0x4EC), YRpp Destory: the building is destroyed by
	// `killer` (`noSurvivor`: no one escapes); `cell` is the first of the
	// foundation's cell offsets, the list ending in (0x7FFF, 0x7FFF)
	// (the caller hands GetFoundationData's answer). In order: the damage
	// fires go out (UnInit); a building a spy had entered forgets the
	// houses (DisplayProductionTo) and, for a Radar type, the owner's
	// RadarVisibleTo is gathered again from its live Radar buildings and
	// the sidebar redrawn (mode 2); a cloak generator takes its cloak back
	// (HasCloakingData -1, radius 1, one UpdateCloak); a laser fence post
	// blows its fences up; a RevealToAll building of a house the player
	// does not control takes its sight back for the player (slot 291); a
	// type without a DieSound plays [AudioVisual] BuildingDieSound; a
	// foundation of at least 2 x 2 leaves a burn or a crater (one in two)
	// at its cell; each foundation cell gets one of the type's Explosion
	// animations near it (delay 0..3) when it has any; an Explodes type
	// sets fire (FIRE3) to exploding overlay on the four cells beside it;
	// the stored ore spills on the cells around (one unit per draw, the
	// owner's storage losing it too); the C4 timer starts (0 frames for a
	// building being sold or an Explodes type, whose state animation also
	// stops; 8 otherwise); one of the type's DestroyAnim plays (in the
	// owner's colours with a Palette type); a smoke system of the type's
	// DestroyParticleSystems (Smoke ones) starts over the wreck unless a
	// firing system is on or the building is sunk; health goes to 0
	// (NoCrew with `noSurvivor`), the survivors leave (EjectSurvivors,
	// for whoever planted C4) and the passengers die (KillPassengers).
	// tests/fakes.h's FakeBuilding still records the call (its tests read
	// the arguments); the body is tested by its qualified name.
	virtual void Destory(unsigned unused, TechnoClass * killer, bool noSurvivor, CellStruct const & cell);
	// Slot 316 (+0x4F0), YRpp TogglePrimaryFactory: for a factory type
	// (Factory not None) a primary building stops being one; any other
	// becomes it, and every building of the owner's (not in limbo) with
	// the same Factory kind and the same Naval flag stops being one; the
	// player hears EVA_PrimaryBuildingSelected and a construction yard
	// (Factory BuildingType) has its owner update the base edge
	// (HouseClass::UpdateEdgeFromBase); then Mark(Change). Answers
	// IsPrimaryFactory afterwards (as it was for a type that makes
	// nothing, untouched).
	virtual bool TogglePrimaryFactory();
	// What is drawn over a selected building (YRpp's name). First the cell
	// of the position is asked for (slot 110; the answer is not read).
	// While selected, with the player at this computer allied to the owner
	// or among DisplayProductionTo (a spy went in): the extra information
	// of slot 278 (BuildingClass's entry is TechnoClass's body, 0x70AA60)
	// 10 pixels left of and below `location`. With the player in
	// DisplayProductionTo, while selected: the sidebar picture (slot 38 of
	// the slot-33 type) of what the factory makes (a human owner's primary
	// factory of the type's Factory kind and Naval flag, else Factory) on
	// DSurface::Temp through PALETTE_PAL at `location`, cut to `bounds`
	// (flags 0xE00, brightness 1000). YRpp declares it const, answering an
	// int: the executable leaves nothing meaningful in EAX.
	void DrawInfoTipAndSpiedSelection(Point2D const * location, RectangleStruct const * bounds);
	// (?) YRpp's name. The barrel voxel's transform for BarrelAnimIsVoxel:
	// moved to the building's pivot, turned by the facing, moved to the
	// rotate pivot, pitched by the barrel's facing, moved to the pitch
	// pivot and scaled by VoxelBarrelScale; written to `result`.
	Matrix3D * GetVoxelBarrelOffsetMatrix(Matrix3D * result);
	// Slot 91 (+0x16C): a building hit by `attacker`. Hitting itself
	// does nothing unless the attacker's type has DamageSelf; a laser
	// fence (unless `ignoreDefenses`) and an Immune bridge repair hut take
	// nothing. Before that the attacker is reported to the owner (LATime,
	// LAEnemy, BaseIsAttacked) unless the building is a strange one, and
	// the radio contacts are listed. With health left TechnoClass's body
	// (0x701900) deals the damage; on NowYellow the natural particle
	// system spawns half as slowly again, NowYellow and NowRed sound the
	// rules' BuildingDamageSound (a type without its own DamageSound) and
	// a Sparky warhead sets the rules' OnFire animations on the foundation
	// cells at random; NowDead empties the bunker, the capture manager and
	// the locomotor link, kills the docked units next to it (or on a
	// helipad) with C4Warhead and sends the others away, ejects the
	// occupants, puts the light out and destroys the building (slot 315),
	// and a planted C4 finishes it off. A building no longer alive answers
	// NowDead. A hit that did something has the owner told (not for an
	// Insignificant type or a strange building), remembers the attacker's
	// house in OwnerCountryIndex, and makes a building that is not being
	// sold and has a weapon 0 without an AA projectile and no target in
	// reach turn to a random facing (an aircraft attacker, or a human
	// owner without PlayerReturnFire) or take the attacker as target; the
	// damaged animations follow the health, and a change of picture asks
	// for a redraw.
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override;
	// Slot 168 (+0x2A0): TechnoClass's test, and no Sensors type of
	// another house on the foundation or the ring of cells around it: on
	// each cell from one before the building's own cell to its width and
	// height past it, the techno nearest the cell's corner
	// (CellClass::FindTechnoNearestTo; the cell's infantry instead when
	// that is the building itself) must not be a sensing techno of another
	// house.
	bool IsReadyToCloak() const override;
	// Slot 169 (+0x2A4): TechnoClass's answer, or else whether a Sensors
	// techno of another house stands on the foundation or the ring of
	// cells around it, looked for as in IsReadyToCloak (the techno nearest
	// each cell's corner, the cell's infantry when that is the building).
	bool ShouldNotBeCloaked() const override;
	// Slot 245 (+0x3D4): the building changes hands. False for its own
	// owner. A bomb on a building that cannot be occupied is disarmed; a
	// neutral (MultiplayPassive) owner's building that produces cash pays
	// the new owner its ProduceCashStartup and restarts its cash timer.
	// The new owner's bit leaves DisplayProductionTo (a Radar type then
	// recounts the old owner's RadarVisibleTo). The speech when the player
	// at this computer is one of the two (`announce`, a new owner that is
	// not MultiplayPassive): "EVA_BuildingCaptured" with a radar event, or
	// for a NeedsEngineer type "EVA_TechBuildingLost" to the loser and its
	// CaptureEvaEvent to the taker. A NeedsEngineer type is switched on
	// (EnableStuff in line). The foot links that answer QueryMoving and
	// are a weapons factory's or within 64 leptons of the dock change
	// hands with it (slot 245 on each) and are linked again at the end;
	// the others are sent NotifyLeave and NotifyUnlink. The factory goes,
	// the building leaves the old owner's trait lists, power, healing and
	// dock counts and joins the new owner's (TechnoClass's body, 0x7014A0,
	// changes the owner in between, with the cloak and gap taken back and
	// put up again around it), the centres are worked out again, the
	// building is placed again as captured (slot 311) and a fence post
	// puts up its fences. A computer player that took it from another
	// player in a multiplayer game sells its upgrades back and then the
	// building (slot 104). True.
	bool SetOwningHouse(HouseClass * house, bool announce) override;
	// Slot 102 (+0x198): TechnoClass's (false ends it). Outside the
	// scenario's start the owner notes this type as the last it built
	// (LastBuiltBuildingType, IsBuiltSomething); the owner rechecks its
	// tech tree. A building with no radio link is then placed (slot 311,
	// Place(false)) when its owner is a human player and it is not being
	// built (GetCurrentMission and QueuedMission not Construction), or,
	// for a computer owner, when `house` is the owner itself and the
	// current mission is not Construction. True.
	bool DiscoveredBy(HouseClass * house) override;
	// Slot 311 (+0x4DC), one of BuildingClass's own (YRpp: Place): what a
	// building does once it stands on the map (`captured` for one that
	// changed hands; map action 0x6E4200 calls it after ForceCreate).
	// Nothing for a building placed before unless captured. A type that
	// produces cash starts its timer. The first time: the state
	// animations start (a refinery's by how full it is, four steps of
	// Storage, which StorageFilledSlots notes; otherwise Idle and Active
	// (garrisoned pictures when occupied), ActiveTwo to ActiveFour), the
	// owner counts its ore purifiers, self-healing and helipad docks (the
	// sidebar's tab 3 is repainted soon), the superweapon's Super (or,
	// charged to under 15 frames, SuperThree) animation plays, a turret
	// picture is put up (a wall tower's by WallTowerTurret, "_B" on) and
	// faces the building's way, the light is made and switched on, a
	// fence post puts up its fences, sensors and disguise detectors start
	// and the building is ready to commence. Then: a Powered type's
	// animations power down; a RevealToAll building of another player
	// shows itself (sight for the current player, the area around it,
	// unless captured) and the radar marks a superweapon detected; a
	// building of neither the player nor an ally (outside a campaign, with
	// launches not muted) has EVA announce its superweapon; a naval
	// factory without a rally point sets one near the water; the owner
	// rechecks its tech tree, power and radar; a gap generator starts.
	// Unless captured or during setup (or in Armageddon mode), a building
	// with a FreeUnit gets it (a human's only when it cost more than the
	// type's price) south of its centre or nearby, harvesting; a unit
	// that fits nowhere is refunded. A HoverPad gets the rules' first pad
	// aircraft, linked to it, unless SeparateAircraft.
	virtual void Place(bool captured);
	// Slot 312 (+0x4E0), YRpp's name: a building of the player's on the
	// map, discovered by the player and powered (HasPower) puts on the
	// sidebar a cameo for every type of its Factory kind (aircraft,
	// building, infantry or unit types, by index) the player can build
	// now (HouseClass::CanBuild with the limit counted, production
	// allowed: anything but Unbuildable). Nothing for any other kind.
	virtual void UpdateConstructionOptions();
	// Slot 103 (+0x19C): turns repairing on (1), off (0) or over (-1;
	// any other value leaves it). While repairing a damaged building
	// flashes for the player (slot 82, 7 frames), NeedsRepairs is set and
	// the player hears EVA_Repairing; the player then hears the rules'
	// GenericClick at the building (ScoldSound when it is at full health).
	void SetRepairState(int state) override;
	// Slot 104 (+0x1A0): a building with a build-up sells: mission
	// Selling queued and started (1: unless selling already or with C4 in
	// it; -1: unless selling already; 0: never), and the player hears the
	// rules' GenericClick (not for 0 or 1 when nothing was to be done).
	// One without a build-up: only a FirestormWall, which goes at once
	// (its cost and the owner's being human are asked, the answers
	// unused; then Limbo and UnInit).
	void Sell(int control) override;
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

	// (?) Takes the last placed upgrade off: false when there is none.
	// An ordinary upgrade loses its slot's animation (Upgrade1 + level - 1)
	// and one level; a turret upgrade (the type's Turret: a wall tower's
	// gun) loses the Turret animation and every level, and the wall
	// tower's turret goes back to none (-1). An upgrade granting a
	// superweapon makes the owner recheck which of its superweapons are
	// out of reach (HouseClass 0x50AF10). Named by behavior.
	bool RemoveLastUpgrade();

	// (?) Wave 16b. Every placed upgrade is sold back, the last first: the
	// owner gets its type's refund at the full price (slot 46 with true),
	// the upgrade comes off (RemoveLastUpgrade) and the owner rechecks its
	// power and radar. Then the building itself sells (slot 104 with 1).
	// Named by behavior.
	void SellUpgradesAndSelf();

	// (?) A spy of `spyHouse` walked in (InfantryClass, 0x51A00B); nothing
	// at all when `spyHouse` owns the building. When the owner or the spy's
	// house is the current player a radar event of kind 9 is made at the
	// building's cell; the voices below play only when it was made (but
	// the superweapon's owner hears its at once). By the type: a Radar
	// resets the owner's shroud (EVA_RadarSabotaged to the owner,
	// EVA_BuildingInfRadarSabotaged to the spy, neither while the owner's
	// spy satellite is up); one with Power above 0 blacks the owner out
	// for [General] SpyPowerBlackout frames (EVA_PowerSabotaged to the
	// owner, else EVA_BuildingInfiltrated and EVA_EnemyBasePoweredDown to
	// the spy); one of [AI] BuildTech gives the spy's house the tech of
	// its AIBasePlanningSide (0, 1, else 2) and a tech-tree recheck
	// (EVA_TechnologyStolen to the owner, EVA_BuildingInfiltrated and
	// EVA_NewTechnologyAcquired to the spy); one with a SuperWeapon resets
	// the owner's (SuperClass::Reset; EVA_BuildingInfiltrated to the
	// owner without the event check, else to the spy); one with Storage
	// moves SpyMoneyStealPercent of the owner's Available_Money (x87,
	// truncated) to the spy's house (EVA_CashStolen, EVA_BuildingInf-
	// CashStolen); a war factory or barracks (Factory UnitType or
	// InfantryType) makes the spy's house's new vehicles or infantry
	// veteran, with a recheck and, for the current player, the sidebar
	// flag (CCToolTip::SidebarDirty), and the voices of the tech case.
	// Then slot 73 (Mark) with Change. Named by behavior.
	void Infiltrate(HouseClass * spyHouse);

	// (?) Whether the building may turn back into its UndeploysInto
	// vehicle: any building that has one, except a ConstructionYard, which
	// may only in a multiplayer game with MCVRedeploy, for a human owner,
	// with an ArchiveTarget and when no one mind-controls it. Named by
	// behavior.
	bool CanUndeploy() const;

	// (?) A prism tower readies a shot (stage 1: the weapon index in
	// coords.X) or a support beam (stage 2: to `coords`): PrismStage takes
	// `stage`, DelayBeforeFiring the type's DelayedFireDelay and
	// PrismTargetCoords `coords`; the Active animation goes and the Special
	// one plays (its damaged picture at or below ConditionYellow). Named
	// by behavior.
	void StartDelayedFire(int stage, CoordStruct const & coords);

	// (?) The prism tower's countdown: nothing without a PrismStage or
	// while DelayBeforeFiring counts down (one frame each call). At 0 a
	// stage 1 fires weapon PrismTargetCoords.X at Target when slot 240
	// finds no fire error (slot 243); a bullet made while prisms support
	// the tower deals (PrismSupportModifier * SupportingPrisms + 100) / 100
	// of its damage (DamageMultiplier in 256ths, unsigned) and the support
	// is used up. A stage 2 fires the support beam (FireLaser). PrismStage
	// is 0 afterwards. Named by behavior.
	void UpdateDelayedFire();

	// (?) The overpowerers that no longer aim at the building are dropped
	// (from the last); IsOverpowered is then set with three or more left,
	// or with one or two when the building has power and its owner's power
	// percentage is exactly 1 (or not a number). Named by behavior.
	void UpdateOverpowered();

	// (?) The AI's repairs and sales, then one repair step. For a house
	// whose IQLevel2 reaches IQRepairSell, a building neither being built
	// nor sold that can be repaired: with CreditReserve or more to spend, a
	// house not repairing yet starts repairing it (slot 103 with 1) when it
	// was captured, is ShouldRebuild or the house is human, a computer
	// house then waiting RepairDelay x 225 to x 1800 frames (RepairTimer);
	// with less, a building in a multiplayer game (or AI_Sellable) that was
	// attacked, of a house with IQSellBack, untagged, not a building
	// factory and below ConditionRed sells (slot 104 with 1) when 0 to 50
	// drawn is below the house's TechLevel. Every RepairRate frames a
	// building being repaired flips NeedsRepairs and buys one step
	// (GetRepairStepCost, GetRepairStep; without the money repairing
	// stops), up to Strength; crossing ConditionYellow swaps the running
	// animations for their damaged or plain pictures, and above it the
	// damage smoke stops; a changed picture asks for a redraw. Named by
	// behavior.
	void UpdateRepairs();

	// (?) The factory of a building with a Factory kind. A finished object
	// is let out once FactoryRetryTimer is out (slot 64 with the zero
	// cell): out (2), the type's CreateUnitSound plays, the owner registers
	// it, the factory completes and goes; blocked (1), FactoryRetryTimer
	// waits PlacementDelay; refused (0), the factory abandons and goes (a
	// naval building object first clears its owner's NodeLogic_1F0). Then,
	// for a house whose Production has begun and a building neither being
	// built nor sold: without a factory, with more than 10 credits to
	// spend, a new factory takes the house's producing type of the kind (a
	// vehicle type only when it and the building agree on Naval) and is
	// unsuspended, or goes when it refuses; with one, once FactoryRetryTimer
	// is out, a factory not producing (Production.Rate 0) or suspended
	// abandons and goes. Named by behavior.
	void UpdateFactory();

	// (?) The power went: the LowPower animation plays (its damaged picture
	// at or below ConditionYellow) and every slot whose PoweredSpecial is
	// set loses its animation. Named by behavior.
	void ShowPowerOffAnims();

	// (?) The power came back: the LowPower animation goes and every slot
	// whose PoweredSpecial is set plays its animation again (damaged at or
	// below ConditionYellow). Named by behavior.
	void ShowPowerOnAnims();

	// (?) Whether `object` (slot 18 of each) is within the type's
	// PsychicDetectionRadius cells: the straight distance, square-rooted
	// and truncated, at most the radius times 256. Named by behavior.
	bool IsInPsychicDetectionRange(AbstractClass const * object) const;

	// (?) After the garrison changed: each of the Idle, Active and
	// ActiveTwo to ActiveFour slots that has an animation plays its slot's
	// picture again: Damaged at or below ConditionYellow, else Garrisoned
	// while occupied (slot 258), else Anim; nothing for an empty name.
	// Named by behavior.
	void UpdateGarrisonAnims();

	// (?) A garrisonable civilian building's owner follows its garrison
	// (only a type of TechLevel -1): at red health the occupants are
	// thrown out (EjectOccupants(false, false)); the first house of the
	// "Civilian" side (none when there is no such house) takes the
	// building back once it is empty (the current player hears
	// BuildingAbandonedSound and, when a radar event of kind 15 is made at
	// its cell, EVA_StructureAbandoned), and the first occupant's owner
	// takes it from that house. Each change replays the garrison
	// animations (UpdateGarrisonAnims) before the owner changes (slot 245,
	// not announced). Named by behavior.
	void UpdateGarrisonOwner();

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

	// (?) `anim` ended in one of the building's slots: nothing for a
	// building that is not alive, or an animation in no slot; otherwise
	// the slot is cleared and what follows is played (the Damaged name at
	// or below the rules' ConditionYellow, else the slot's Anim):
	// Special: on a UnitRepair building in radio contact and repairing,
	// SpecialTwo; on another UnitRepair building Idle; on an
	// IsAnimDelayedFire type whose animation ran out (TimeToDie), Active
	// (Garrisoned with occupants). SpecialThree on a UnitRepair building,
	// once run out: Idle. SuperTwo run out: SuperThree. SuperFour run out:
	// Super. Named by behavior.
	void AnimationExpired(AnimClass * anim);

	// Slot 5 (+0x14): the building leaves TargetIndex under the id it had;
	// TechnoClass's Load; the loading constructor (ConstructNoInit); the
	// building enters TargetIndex under its loaded id; its pointers go to
	// the swizzle manager, the two sound handles are made again; then
	// Overpowerers and Occupants are read back (a count and that many
	// words, appended, each swizzled); then the 21 animation slots, the
	// three upgrades and the eight damage fires are swizzled and the
	// light source forgotten. A failed read answers its HRESULT at once.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): TechnoClass's Save, then Overpowerers and Occupants
	// as a count and their words. A failed write answers its HRESULT.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 10 (+0x28): TechnoClass's body; then the building forgets
	// `object`: C4AppliedBy, FirestormAnim, Factory, Spotlight and
	// LightSource. An ending Production animation starts Idle, an ending
	// Special one of a Grinding type Active. An animation among the damage
	// fires is cleared there and nothing more is done; a building
	// animation is handed to AnimationExpired and nothing more is done.
	// Otherwise Type and the upgrades are cleared, and the object leaves
	// Overpowerers and (during scenario setup) Occupants.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 13 (+0x34): TechnoClass's sum, then the building's state (see
	// the definition for the order).
	void ComputeCRC(CRCEngine & crc) const override;

	// 0x43B680, the loading constructor run over a loaded building:
	// TechnoClass's (0x6F4300), RepairProgress made again (started now
	// with nothing left, rate 0, step 1), both infantry lists constructed
	// anew (what the image held is forgotten, not freed).
	void ConstructNoInit();

	// The save image: BuildingClass's declared fields at their offsets;
	// the two lists and the sound handles travel apart (zero in the
	// image).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// (?) PlayAnim with the slot's own name: the Damaged one when
	// `damaged`, else the Garrisoned one when `garrisoned`, else Anim;
	// nothing for an empty name. Named by behavior.
	void PlayAnimOfSlot(BuildingAnimSlot slot, bool damaged, bool garrisoned, int effectDelay);

	// The building's frame step: the state animation (Animation) steps on
	// its timer; the animations take the building's light and
	// translucency; the repair depot's idle, the bio reactor's full and
	// empty, the ore silo's fill, the refinery's storage and the
	// superweapon's charged animations change with what they show; a
	// state animation at its last frame makes the building ready to
	// commence and one past it starts over; the turret animation follows
	// PrimaryFacing.
	void UpdateAnimations();

	// (?) The turret picture (Anims[Turret], +0x580) of a building with a
	// turret (slot 255) set to the frame of its facing (the 32-step table
	// at 0x7F4890) with its step cleared, as Place does in line; answers
	// the frame, 0 without a turret or a picture. No caller in the
	// executable. Named by behavior.
	int UpdateTurretAnimFrame();

	// (?) A wall tower's turret changed to `turret` as UpgradeLevel's
	// path does in line: for another turret than WallTowerTurret, unless
	// the type's turret is a voxel, the turret animation is destroyed,
	// and for a turret other than -1 "<ImageFile>_" and the letter after
	// 'A' of the turret played in the turret slot and noted. No caller in
	// the executable. Named by behavior.
	void SetWallTowerTurret(int turret);

	// (?) Disappear's question for one primary factory out of line: a
	// factory (null: nothing) whose object no factory of the owner could
	// produce (FindFactory, type slot 37) gives that production up for
	// the owner (HouseClass::AbandonProduction), asked with this building
	// counted off the map (InLimbo set, then put back). No caller in the
	// executable. Named by behavior.
	void AbandonFactoryProduction(FactoryClass * factory);

	// (?) The light the building and its animations are drawn with,
	// worked out again: the cell's Intensity_Normal (signed) through the
	// flashing (slot 281), then the effect tint (GetEffectTintIntensity)
	// while iron curtained (slot 88) or the target of its own airstrike
	// (Airstrike's Target this building); that light is LightDrawn. Each
	// animation of a type drawn with the cell's light (ShouldUseCellDrawer)
	// takes the remap colour (slot 121) and the light; every animation
	// takes Translucency as its TranslucencyLevel (15 becomes 16 while
	// VisualCharacter answers 5). Quirk kept: the translucency pass runs
	// over all 21 slots once for each animation present, and once more
	// after. Named by behavior; TechnoClass::AI (0x6F9E50) calls it.
	void UpdateAnimLighting();

	// (?) A weapons factory clears its bib: the cell of FoundationOutside
	// entry 10 from the building's cell (slot 110), one more to the west.
	// With a techno there (CellClass::FindTechnoNearestTo the corner, this
	// building excluded): Debug::Log names its type, the cell's content
	// scatters (ScatterContent, forced, with mission and destination
	// ignored) toward the CoordStruct at 0x89C848 (storage nothing writes:
	// (0, 0, 0)); then each of the eight neighbours with a techno logs it
	// and scatters toward the bib cell's centre; true. False for any other
	// type or an empty bib cell. Named by behavior.
	bool ClearFactoryBib();

	// (?) The fires of a damaged building: the type's DamageFireOffset
	// slots in order, until one whose offset is (0, 0) (the coordinates at
	// 0x89C848) or whose DamageFireAnims entry burns already, which ends
	// the walk. Each gets a [AudioVisual] DamageFireTypes animation (one
	// loop, flags 0x600), taken in turn from a random first one (Scenario
	// Random; none without types), at the offset through the tactical
	// pixel matrix plus the render coordinates (slot 43); its ZAdjust is
	// (offset Y less 15 per foundation cell of width and height) times
	// 3/2 (rounded down) less 10, at most 0, and its frame a random one
	// below the type's End when that is positive. A failed allocation
	// leaves the slot empty and the turn where it was. Named by behavior.
	void CreateDamageFireAnims();

	// (?) The damage fires gone: each of the eight fire animations
	// (+0x5C8) taken off (UnInit, slot 62) and forgotten. No caller in the
	// executable (the destructor and Limbo do it in line). Named by
	// behavior.
	void RemoveDamageFireAnims();

	// (?) FlushForPlacement of `object`'s type (slot 34, taken as a
	// building type unchecked) at `cell` for this building's owner; -1
	// for a null object. No caller in the executable. Named by behavior.
	int FlushPlacement(ObjectClass * object, CellStruct const * cell) const;

	// (?) The cell 6 across and 5 down from the building's cell (slot 18,
	// each lepton coordinate divided by 256 toward zero), each step taken
	// toward the map's middle: negated when the cell's X less
	// MapCoordBounds.Left is more than half of MapCoordBounds.Right (Y:
	// Top and Bottom; quirk kept: Right and Bottom are compared, not the
	// width and height). `which` 0 leaves X, 2 leaves Y as it is. No
	// caller in the executable. Named by behavior.
	CellStruct * CellTowardMapMiddle(CellStruct * result, int which) const;

	// (?) The owner's RadarVisibleTo counted again: cleared, then the
	// DisplayProductionTo of each of the owner's buildings (Count read
	// once) that is on the map and gives radar; the sidebar redrawn (2).
	// No caller in the executable (Capture does it in line). Named by
	// behavior.
	void RecountOwnerRadarVisibleTo();

	// (?) Each animation (+0x55C) moved to the building's drawing place
	// (slot 43) plus its type's pixel offset (BuildingAnim[slot].Position)
	// as TacticalClass::PixelToCoords gives it (slot 109). No caller in
	// the executable. Named by behavior.
	void UpdateAnimPositions();

	// (?) The animation of `slot` (all 21 for All) made Invisible. No
	// other slot value is checked (None would write through the word
	// before the array). No caller in the executable. Named by behavior.
	void HideNthAnim(BuildingAnimSlot slot);

	// (?) IsInPsychicDetectionRange for a cell: the distance from the
	// building (slot 18) to the cell's coordinates (GetCellCoords) within
	// PsychicDetectionRadius cells. No caller in the executable. Named by
	// behavior.
	bool IsInPsychicDetectionRange(CellClass const * cell) const;

	// (?) A laser fence post's fences built outside scenario start-up when
	// the building is alive and on the map: the four directions 0, 2, 4, 6
	// (BuildLaserFence) and the end post (CreateEndPost(true)). No caller
	// in the executable (Capture does it in line). Named by behavior.
	void BuildLaserFences();

	// (?) A laser fence post's LaserFenceFrame cleared outside scenario
	// start-up. No caller in the executable. Named by behavior.
	void ResetLaserFenceFrame();

	// (?) A cloak generator switched on as Capture does in line:
	// HasCloakingData 1, CloakRadius cleared when it is the type's full
	// radius, redrawn. No caller in the executable. Named by behavior.
	void ActivateCloakGenerator();

	// (?) A cloak generator switched off as Capture does in line:
	// HasCloakingData -1, CloakRadius the type's radius when it was 0,
	// redrawn. No caller in the executable. Named by behavior.
	void DeactivateCloakGenerator();

	// (?) The cash production timer started (ProduceCashDelay frames) and,
	// unless the owner's country is MultiplayPassive, with power, the
	// type's ProduceCashAmount given to the owner (taken for a negative
	// or zero amount). No caller in the executable. Named by behavior.
	void ProduceCashNow();

	// (?) Whether the building keeps base spacing: not an ore gatherer
	// that undeploys, and not strange (slot 32). No caller in the
	// executable (Unlimbo and the destructor ask it in line). Named by
	// behavior.
	bool KeepsBaseSpacing() const;

	// Switches the animations between the damaged and the undamaged set:
	// when that changes IsDamaged, every slot that has an animation plays
	// the other set's name (Damaged or Anim) when the type has one, the
	// damaged flag passed on.
	void ToggleDamagedAnims(bool damaged);

	// A prism tower's support beam to `coords`: a laser from the muzzle
	// (GetFLH of weapon 0 over no offset) in the owner's LaserColor, its
	// own colour (IsHouseColor), 3 thick, fading from intensity 1 to 0
	// over PrismSupportDuration frames; the tower then supports no one
	// (SupportingPrisms 0) and rearms for PrismSupportDelay frames from
	// now. (The timer's clock word gets the coordinates' Y: the stack
	// word under the executable's temporary timer, quirk kept.)
	void FireLaser(CoordStruct coords);

	// A tank bunker lets its vehicle go for good (the vehicle stays where
	// it is): the bunker's two lids (slots Special and SpecialTwo) go;
	// with a vehicle inside, BunkerWallsDownSound plays at the bunker
	// (when there is one), the open lids play in SpecialThree and
	// SpecialFour (the Damaged names at or below ConditionYellow), the
	// first link is told NotifyUnlink (slot 157), both sides forget the
	// link, TankBunkerState goes back to 0 and the bunker guards (slot
	// 122).
	void ClearBunker();

	// A tank bunker throws its vehicle out: the two lids go, the walls-down
	// sound and the open lids come (whether a vehicle is inside or not).
	// With no vehicle, TankBunkerState goes back to 0 and the bunker
	// guards. With a unit: it forgets the link, its locomotor is switched
	// on and pushed one cell toward the south-west, its speed restored,
	// and it moves to a free cell near the cell south-west of the
	// bunker's; then the bunker forgets it, goes back to state 0, guards
	// and tells its first link NotifyUnlink. Another kind of object stays
	// linked and nothing more happens.
	void EmptyBunker();

	// One step of a tank bunker taking in its vehicle (BunkerLinkedItem,
	// else the first radio link; not a unit: back to state 0 and guard),
	// by TankBunkerState: 0 once the unit rests on the bunker, scatter
	// whatever else is on the foundation; 1 once nothing else is there,
	// turn the unit to face the centre; 2 once turned, track it into the
	// centre (a track by facing); 3 once at rest there, turn it south;
	// 4 once turned, close the lids (Special, SpecialTwo); 5 link the two,
	// take the unit out of its group and the selection, make it guard and
	// play BunkerWallsUpSound. 6 and above do nothing.
	void UpdateBunker();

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
	// (?) The reverse when the power comes back: the SuperLowPower
	// animation goes; a Powered animation runs again (AnimClass::PowerUp);
	// a missing PoweredLight one is played again once the building is on
	// the map (not the Special one of an IsAnimDelayedFire type); a
	// PoweredEffect one PowerDownAnims remembered is played again and
	// forgotten. Named by behavior.
	void PowerUpAnims();
	// (?) Brings the power-dependent parts in line with IsPowerOnline
	// (slot 212), as after a change of owner or power: the owner's
	// PowersUnit registration, the cloak a generator gives, a gap
	// generator's gap, the Powered animations (when the type drains power)
	// and the PoweredSpecial ones; without power also the mind-controlled
	// units and a held locomotor go. Named by behavior.
	void UpdatePowerState();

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
	// (?) The reverse, for Limbo: the owner's bit leaves the base-spacing
	// cells of the area (AIBaseSpacing around the foundation); every other
	// building within a further AIBaseSpacing (not a deployed harvester,
	// UndeploysInto with ResourceGatherer, nor IsStrange) marks its own
	// area again (cells only); then over the area and one cell more on the
	// near sides, two on the far ones, the owner's rim list (Base.Cells_24)
	// is brought up to date: a cell with all eight neighbours spacing
	// cells leaves it, one with some joins it, and one with none leaves it
	// and loses the owner's bit. Named by behavior.
	void UnmarkBaseSpacing();

	// (?) 0x452DC0, behind a pending seam: builds the fence sections from
	// this post to the owner's post in `direction`. Named by behavior;
	// called by Unlimbo.
	void BuildLaserFence(int direction);

	// (?) Puts up the laser fences of every post (BuildingClass::Array):
	// outside the scenario's set-up (ScenarioInit 0), a living post on the
	// map builds its fences north, east, south and west (BuildLaserFence
	// 0, 2, 4, 6) and frames them (CreateEndPost(true)). Null entries are
	// passed over; the count is read again after each building. The
	// scenario start (0x686B20) calls it. Named by behavior.
	static void BuildAllLaserFences();

	// The garrison dies (YRpp's name). With `killer` (an assaulting
	// soldier's side) each occupant, last first, shows the AssaultAnim of
	// the killer's weapon 0 at its muzzle position (the type's
	// MuzzleFlash through TacticalClass::ApplyMatrix_Pixel, added to slot
	// 43; the animation is drawn 200 nearer), is put on the killer's
	// record (slot 56) and removed (UnInit); without one the occupants are
	// just removed. Then nobody fires, the list is emptied at its old
	// capacity and the cell's threat is counted again.
	void KillOccupants(TechnoClass * killer);

	// (?) The garrison leaves: nothing for an empty building. A free cell
	// (slot 107 of the first occupant) is looked for around the footprint:
	// down the column past its far side, then back along the row past its
	// bottom, then along the row before it, then down the column before
	// it. With none, the occupants die (KillOccupants(null)) unless
	// `force`, which uses the footprint's own last cell. Every occupant,
	// last first, is put there (slot 54, with ScenarioInit raised) or
	// removed when that fails; one that got out forgets its target and its
	// garrison orders (a human player's), scatters from the building's
	// centre and, with `hunt`, leaves its team and goes hunting. The list
	// is emptied as in KillOccupants. Named by behavior.
	void EjectOccupants(bool hunt, bool force);

	// Sends this factory's rally point toward `cell`: the nearest free
	// cell to it (MapClass::NearByLocation, one cell, any overlay, bridges
	// allowed, on the bridge level when `cell` has a bridge) for what the
	// factory makes (an aircraft factory: Winged in the Fly zone; a naval
	// one: Amphibious, AmphibiousCrusher; otherwise on foot, Normal; the
	// zone of the building's own cell) goes out as an Archive event (this
	// building and that cell) on EventClass::OutList, unless the queue is
	// full. With no such cell, a human's construction yard in a
	// multiplayer game with MCVRedeploy that nobody mind-controls sends its
	// own cell instead, and that is all. Otherwise, with `playEffect`, the
	// current player's own factory (neither a construction yard nor a
	// ResourceDestination) says "EVA_NewRallyPointEstablished".
	void SetRallypoint(CellStruct const * cell, bool playEffect);

	// (?) `object` as a building: itself when its kind is Building, else
	// null (also for null). The executable's out-of-line copy of the cast.
	// Named by behavior.
	static BuildingClass * Cast(AbstractClass * object);

	// (?) Whether the player at this computer (HouseClass::CurrentPlayer)
	// sees `cell` with psychic detection on behalf of `house`'s doings:
	// false when the player is allied with `house` (HouseClass::
	// IsAlliedWith); else whether any of the player's
	// PsychicDetectionBuildings that works (IsPowerOnline, slot 212) stands
	// within its type's PsychicDetectionRadius cells (times 256 leptons) of
	// the cell: the distance from its position (GetCoords, slot 18) to the
	// cell's centre (CellClass::GetCellCoords), Math::sqrt of the summed
	// squares, truncated. A __fastcall (`house` in ECX, `cell` in EDX);
	// AnimClass::Update asks it for a PsiWarning animation, which is hidden
	// unless it answers true. Named by behavior.
	static bool PsychicDetects(HouseClass const * house, CellClass const * cell);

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

	// (?) Whether a cell around the footprint (the type's
	// FoundationOutside) is on the map, empty and clear to walk onto.
	// Named by behavior.
	bool HasFreeOutsideCell() const;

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

	// (?) A laser fence post taking down its fences: outside scenario
	// setup, in each of the four directions (north, east, south, west)
	// whose neighbouring cell holds a section of the owner's (by house
	// index) lying that way, the direction's bit (1, 2, 4, 8) is set in
	// LaserFenceFrame and the fence removed (RemoveLaserFence), blown up
	// when `mode` is 1. Named by behavior.
	void RemoveLaserFences(int mode);

	// (?) The fence section on `cell` goes: the post at the end its
	// facing points to takes down the fence back to it (RemoveLaserFence);
	// a section without such a post is removed alone. Named by behavior.
	static void RemoveLaserFenceAt(CellStruct const * cell);

	// (?) What leaves a destroyed building (Destory hands it C4AppliedBy
	// as `source`). For a UnitAbsorb or InfantryAbsorb type each passenger
	// comes out (first first, ScenarioInit raised) at the building's
	// Location with the height of its cell, facing the building's way, and
	// scatters (a computer house's goes hunting; it counts towards the
	// owner's infantry once); with NoCrew, or when it cannot be put down,
	// it dies to `source` instead. Then, when slot 180 gives survivors,
	// each further foundation cell may give one (one draw 0..weight equal
	// to 1, the weight 2, 1 with a C4 planter, 6 more when captured; not
	// for a house whose game is over): a soldier of the crew type (slot
	// 195) with 5..Strength health, a Technician when the building has its
	// build-up and the type is Nominal, put at a free spot of the cell
	// and scattered; it attacks `source` unless the owner can overpower
	// it, otherwise moves (human owner) or hunts. Every such cell that is
	// clear to move into gets a burn or a crater (one in two) near its
	// centre. Named by behavior.
	void EjectSurvivors(TechnoClass * source);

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

	// The scenario's [Structures] lines (the reader the scenario load
	// calls; ini in ECX): for each line whose house exists (in a
	// multiplayer game not the player's own) and whose type is known, a
	// building of that type and house with the line's tag, AI_SELLABLE,
	// AI_REBUILDABLE, AI_REPAIRABLE and ShowRealName, its health (256ths
	// of Strength, 256 at most, truncated; within 3 of Strength counts as
	// full) put down at the centre of the line's cell (one packed number
	// before NewINIFormat 4) with the line's facing (deleted when it does
	// not go down); then the spotlight's behaviour (1, Sweep, by default),
	// online or offline (online by default), a building needing an
	// engineer without one disabled, as many of the three upgrades as the
	// count asks for put down on it (an absent name keeps the previous
	// line's upgrade), and a turret's picture set to its facing.
	static void ReadINI(CCINIClass * ini);

	// The scenario's [Structures] section, emptied, then one line per
	// building on the map (not in limbo) whose type is not a laser fence
	// (WriteINILine).
	static void WriteINI(CCINIClass * ini);

	// (?) The nearest of `house`'s repair stations (UnitRepairStations)
	// that `techno` may enter (its SendCommand QueryCanEnter answers
	// anything but 0), nearer than 20 cell diagonals (the 3D distance in
	// leptons, chopped, below 7,240); null when none is. Ties keep the
	// first. A fastcall static (house in ECX, techno in EDX) the unit's
	// update calls for a damaged unit on guard. Named by behavior.
	static BuildingClass * FindRepairStation(HouseClass * house, TechnoClass * techno);

	// (?) The building's [Structures] line, keyed by its id (Fetch_ID):
	// house, type, health in 256ths (rounded), cell X, Y, facing in 256ths,
	// tag ("None"), AI_SELLABLE, AI_REBUILDABLE, powered, upgrade count,
	// the spotlight's behaviour (0 without one), the three upgrades' IDs
	// ("None"), AI_REPAIRABLE and ShowRealName, comma separated. Named
	// by behavior.
	void WriteINILine(CCINIClass * ini);

	// Every building alive (YRpp BuildingClass::Array, 0xA8EB40): the
	// generated BuildingClass_Array of game/initialvalues.h.
	static DynamicVectorClass<BuildingClass *> & Array; // 0xA8EB40

	// (?) Every building of a SecretLab type (the vector at 0x8B41E0, the
	// generated g_8b41e0 of game/initialvalues.h). Named by behavior.
	static DynamicVectorClass<BuildingClass *> & SecretLabs;

	// (?) The picture a cloak generator draws its circle into: a square
	// surface of one byte per pixel (0x89DDC0), made by
	// BuildingTypeClass::Init_Cloak_And_ToTile (0x465450) and
	// BuildingTypeClass::Init (0x45E970) when some type has a cloak radius;
	// null until then. Named by behavior.
	static BSurface * CloakMask;

	// The depth shape buildings are drawn against (0x89DDBC, YRpp
	// FileSystem::BUILDINGZ_SHA); null until the file loader sets it
	// (MERGE: belongs with the other loaded files).
	static SHPStruct * BuildingZShape;

	// (?) POWEROFF.SHP and WRENCH.SHP (0x89DDC4, 0x89DDC8; YRpp
	// FileSystem::POWEROFF_SHP, WRENCH_SHP), read by BuildingTypeClass::
	// Init. Null until then. Named by behavior.
	static SHPStruct * PowerOffShape;
	static SHPStruct * WrenchShape;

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
