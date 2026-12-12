#pragma once

#include "foot/footclass.h"

class BulletClass;
class CCINIClass;
class ConvertClass;
class EBolt;
class LightConvertClass;
class Surface;
class UnitTypeClass;
struct SHPStruct;

// A vehicle (YRpp UnitClass.h): a FootClass (0x6C0 bytes) followed by the
// vehicle state. Only the fields the converted functions touch are declared,
// with their original offsets. The vtable (0x7F5C70, 344 slots) adds three
// drawing slots to FootClass's 341 (MERGE: UnitClass vtable and fields). A
// slot whose body is not converted is pure here (docs/PLAN.md, wave 4a).
class UnitClass : public FootClass
{
public:
	// Slot 11 (+0x2C): mov eax, 1.
	// gamemd 0x746E20 UnitClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Unit; }

	// Slot 12 (+0x30): the object's size, 0x8E8 bytes.
	// gamemd 0x746DD0 UnitClass::Size() const
	int Size() const override { return 0x8E8; }

	// Slot 3 (+0x0C), IPersist: the class id
	// {0E272DCA-9C0F-11D1-B709-00A024DDAFD1}; E_POINTER without `id`.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 5 (+0x14): the unit leaves TargetIndex under the id it had;
	// FootClass's Load (a failure is answered at once, the unit out of the
	// index); the loading constructor and the loaded locomotor put back;
	// the unit enters TargetIndex under its loaded id; Type and
	// FollowerCar go to the swizzle manager; ElectricBolt is cleared.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): a bolt the unit owns lets go of it first (EBolt's
	// destructor body, the bolt not freed); then FootClass's Save.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 10 (+0x28): FootClass's part, then a dead FollowerCar or Type
	// is forgotten.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 13 (+0x34): FootClass's sum, then the type's kind and id (the
	// type read unchecked), FollowerCar's id when there is one,
	// FlagHouseIndex, IsFollowerCar, Unloading, IsHarvesting and
	// ShouldScatterInNextIdle.
	void ComputeCRC(CRCEngine & crc) const override;

	// The save image: UnitClass's fields at their offsets (+0x6C0 ..
	// +0x8E7).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 32 (+0x80): not for a NonVehicle type (the type is read
	// unchecked).
	bool IsStrange() const override;

	// Slot 28 (+0x70): None unless the player controls the vehicle; else
	// FootClass's answer, Attack turned AttackSupport for a healer
	// (negative CombatDamage). Under fog with `checkFog` the last fogged
	// overlay's index stands in for the cell's. A Move at a cell that is
	// not shrouded: Harvest at ore (Tiberium land, or a fogged Tiberium
	// overlay) for a Harvester, at weeds (Weeds land, or fogged veins,
	// overlay 126 with OverlayData 48 or more) for a Weeder, and at ore
	// for a ResourceDestination ResourceGatherer. A Move at a tunnel cell
	// gives EnterTunnel (CanEnterTunnel always agrees); a Move while
	// deployed, deploying or undeploying becomes None. A deployed simple
	// deployer of the player's: Move becomes NoMove; Attack needs
	// DeployFire and the cell's middle in range of the weapon chosen
	// against nothing, or NoMove. Attack also needs vt_entry_310, or None.
	int MouseOverCell(CellStruct const * cell, bool checkFog, bool ignoreForce) const override;

	// Slot 29 (+0x74): FootClass's answer (ToggleSelect as it is), then:
	// a healer of the player's (not deploying) offers nothing at an enemy,
	// GRepair at a hurt ally (IsStrange, not itself, surfaced; for an
	// aircraft only off a building; health below Rules +0x16F8) and Select
	// at any other ally that is not a building. Attack from an object that
	// is not active becomes Move to crush (Crusher type or veteran ability,
	// a crushable object) or Select. Self_Deploy turns NoDeploy when
	// planning mode forbids it, or by what the type deploys: a building
	// that cannot be placed one cell up-left (for foundations over two
	// cells) or where it stands (the vehicle lifted off its cells and its
	// locomotor's marks meanwhile); a transport that is empty, or whose
	// first passenger cannot stand on the land (speed below 0.01, not on
	// water), or that is airborne without being amphibious; DeployFire is
	// Self_Deploy; a bunkered vehicle asks CanDeploySlashUnload, anything
	// else None. Every Self_Deploy left needs CanDeploySlashUnload. Select
	// at an allied building that answers QueryCanEnter positively: NoEnter
	// for a flying vehicle, Repair (Action 11) at a Grinding building,
	// else Enter; Move to an empty UnitRepair or Bunker building. Attack
	// without a weapon is AttackSupport. At an allied transport (a techno
	// with Passengers, not itself, not warping, not on Attack, GRepair or
	// GuardArea): NoEnter while it moves, else Enter or NoEnter as it
	// answers QueryCanEnter. A deployed simple deployer: Move becomes
	// NoMove, Attack needs DeployFire and range. None: NoMove for a
	// controllable vehicle of the player's. Attack needs vt_entry_310 (or
	// None) and becomes NoMove at an Immune object. NoMove (and Move from
	// a deployed deployer) at a disguised object with no disguise house
	// that looks like an overlay type is Move.
	int MouseOverObject(ObjectClass const * object, bool ignoreForce) const override;

	// Slot 81 (+0x144): the vehicle asks its own MouseOverObject (slot 29)
	// for `target`. When that differs from `action`, Enter becomes Move
	// and Capture or Sabotage Attack; either way Heal and GRepair become
	// Attack. NoMove or Attack at itself is nothing (false), as is any
	// click while Berzerk; else FootClass's body with that action
	// (unit/unitclick.cpp).
	bool ObjectClickedAction(int action, ObjectClass * target, bool unknown) override;

	// Slot 80 (+0x140): a deployed vehicle whose MouseOverCell (slot 28,
	// no fog check, `unknown` as ignoreForce) answers NoMove takes
	// nothing (false), nor does one while Berzerk; else FootClass's body
	// with the same arguments.
	bool CellClickedAction(int action, CellStruct * cell, CellStruct * cell2, bool unknown) override;

	// Slots 51 and 52 (+0xCC, +0xD0): what the unit shows as its type and
	// its house: the real ones (Type, Owner) when the owner is an ally of
	// the player at this computer and `disguisedAgainstAllies` is not
	// set; otherwise the disguise (Disguise, DisguisedAsHouse), null
	// without one.
	ObjectTypeClass * GetDisguise(bool disguisedAgainstAllies) const override;
	HouseClass * GetDisguiseHouse(bool disguisedAgainstAllies) const override;

	// Slot 284 (+0x470): the disguise goes: Disguised is cleared, the
	// radar pixel refreshed (slot 295) and Disguise and DisguisedAsHouse
	// forgotten.
	void ClearDisguise() override;

	// (?) 0x746630, no caller: a disguise as `type` (null: nothing):
	// Disguise the type, no house, Disguised set from the current frame
	// (DisguiseCreationFrame), then the radar pixel refreshed (slot 295).
	// Named by behavior.
	void DisguiseAsType(ObjectTypeClass * type);

	// (?) 0x7438B0, no caller: what the load is worth, Tiberium's total
	// value (as a float) times the owner's income multiplier, chopped.
	// Named by behavior.
	int GetLoadValue() const;

	// Slot 223 (+0x37C): a unit in its death sequence (DeathFrameCounter
	// not -1) counts as under EMP; else TechnoClass's answer.
	bool IsUnderEMP() const override;

	// Slot 23 (+0x5C), YRpp Update (AI): one logic frame of a vehicle. In
	// order: a switched-off vehicle (IsDeactivated) throws the rules'
	// DefaultSparkSystem now and then, within 100 leptons; a drain that
	// lost its building (checked on frame 2 of 16), or an anim left
	// without a target, stops; the temporal weapon warping it updates; a
	// vehicle warping in or out sparkles (ChronoSparkle1, every 24
	// frames) and, warping in or held while warped out, its locomotor
	// processes (stopping when that killed it); warping in under a
	// temporal weapon, or out, it drops its target and destination and
	// stops. A death counter running out explodes it (Explode, Up,
	// UnInit). In a tunnel only UpdateTube and the radar. Then the firing
	// frame counts down, a computer's MCV (the type deploying into one of
	// the rules' BuildConst) without construction yards hunts, the queued
	// mission starts, FootClass::Update runs, a disguise updates; a
	// sinking vehicle drops 5 leptons (gone below -400, with wakes every 4
	// frames); a dead one stops here. A live one: harvesting flag kept
	// only for Harvest, firing and rotation, a guard off the map leaves
	// (its team told), visceroids, reloading, a transport's door, the next
	// mission, a cloaked flag carrier revealed; every 16 frames a damaged
	// computer vehicle guarding goes to a repair depot; a computer's
	// harvester idle 300 frames at a refinery's dock (3, 1 from its cell)
	// moves off next to it.
	void Update() override;

	// Slot 185 (+0x2E4): a deployed unit of a DeployFire type uses the
	// type's DeployFireWeapon; else TechnoClass's choice. tests/fakes.h
	// still answers 0.
	int SelectWeapon(AbstractClass * target) const override;

	// Slot 170 (+0x2A8): the turret's direction (SecondaryFacing) for a
	// type with a Turret, else the body's (PrimaryFacing).
	DirStruct * TurretFacing(DirStruct * buffer) const override;

	// Slot 194 (+0x308): the turret's direction for a type with a Turret,
	// else TechnoClass's answer.
	DirStruct * GetRealFacing(DirStruct * buffer) const override;

	// Slot 173 (+0x2B4): the stored tiberium as a fraction of the type's
	// Storage for a Harvester or Weeder type; 0.0 for any other.
	double GetStoragePercentage() const override;

	// (?) Slot 167 (+0x29C): whether the door transition (UnloadTimer) is
	// in none of the states AreStates11, AreStates10 and AreStates01.
	// Named by behavior.
	bool IsDoorClosed() const override;

	// (?) Small questions the game keeps out of line, named by behavior:
	// the type's DeployFire; whether a simple deployer may deploy where
	// it is (an IsSimpleDeployer type, and on the ground unless the type
	// has DeployToLand); the Deployed flag; Deployed or Deploying.
	bool IsDeployFire() const;
	bool CanSimpleDeployHere() const;
	bool IsDeployed() const;
	bool IsDeployedOrDeploying() const;

	// Slot 61 (+0xF4): clears the vehicle bit (0x20) of the cell under
	// `coords`: the bridge's when the position is at least the bridge
	// height over the ground, else the ground's.
	void UnmarkAllOccupationBits(CoordStruct const & coords) override;

	// Slot 60 (+0xF0): sets the vehicle bit (0x20) of the cell under
	// `coords`: the bridge's when the position is at least the bridge
	// height over the ground and the cell is a bridge head, else the
	// ground's.
	void MarkAllOccupationBits(CoordStruct const & coords) override;

	// Slot 335 (+0x53C), ApproachTarget (unit/unitapproach.cpp): a
	// computer's vehicle with a target and no destination drives over a
	// crushable techno target (Crusher or veteran ability 17, nearer than
	// Rules Crush, the victim IsCrushable by it, AutoCrush or a computer
	// owner asked again); a BalloonHover type whose weapon against the
	// target fires a Vertical projectile heads for the target; an
	// OmniCrusher with an object target that is crushable by it (not for a
	// human's vehicle with ShouldLoseTargetNow) drives over it. Those set
	// the target as the destination (forced; not when `unknown`) and
	// answer it. Anything else is FootClass's body asked with false (not
	// `unknown`: kept).
	AbstractClass * ApproachTarget(bool unknown) override;

	// Slot 99 (+0x18C), UpdatePosition (unit/unitposition.cpp). A deploying
	// vehicle tries to deploy first (`how` 0 and 2). For `how` 2 (a cell
	// reached): eaten by a grinder (paid out with its passengers and
	// parasite), absorbed by a bio reactor, docking with a repair
	// building, boarding a transport in its cell, the tether's
	// NotifyUnloaded and its answer, a guard off the map removed, the
	// sight, a harvester or weeder leaving its dock, the rearm timer,
	// blowing up where it may not stand. Then a crusher crushes the
	// overlay, TryCrushCell (slot 333), and FootClass's body (0x4D85D0)
	// while alive.
	void UpdatePosition(int how) override;

	// Slot 288 (+0x480), SetDestination (unit/unitdestination.cpp). A
	// BalloonHover type told to stop near its target attacks instead; the
	// same destination again does nothing (unless the flag at +0x1F8 asks);
	// a deployed unit not held by a magnetron, or one deploying, stops. On
	// the way: a transport lets its soldier go, a carryall holding the unit
	// lets go, a harvester unloading takes the west building's Special
	// animation off; entering without contact queues up for a vehicle or
	// a bio reactor, takes on a free building (RequestLoading) or a techno;
	// a digging unit (IsSubterranean) plans its stops (slot 113, the
	// navigation queue, AssignDestination_7447B0) and surfaces; a chrono
	// vehicle (Teleporter) teleports to an empty refinery dock and drives
	// elsewhere on a Drive locomotor carrying its own; a tunneling one on
	// the ground drives too unless a dig is worth it; a repair depot or
	// bunker in contact takes it at once; leaving a weapons factory goes
	// through its exit cell first; a harvester sent to its dock enters it
	// or heads for a cell near it; a locomotor switched off comes on in a
	// depot's or bunker's cell. Then FootClass's body (0x4D94B0).
	void SetDestination(AbstractClass * destination, bool unknown) override;

	// Slot 53 (+0xD4): FootClass's body (0x4DB260); when it took the
	// vehicle off the map, a vehicle carrying a flag (FlagHouseIndex not
	// -1) drops it where it stands: the flag's house (HouseClass::Array at
	// that index, unchecked) is told DroppedFlag with the vehicle's cell
	// (slot 110) and no home clearing, and the vehicle carries none from
	// then on. Answers FootClass's answer. Wave 19b.
	bool Limbo() override;

	// Slot 56 (+0xE0): the death events TechnoClass's body leaves out for
	// a vehicle, then that body (0x702D40). With a tag (+0x34) - unless a
	// hijacker is inside (HijackerInfantryType, +0x338, not -1) and the
	// tag is to be carried on (TagClass::ShouldReplace) - the tag hears
	// event 7 (only with a destroyer), 0x30 and 0x1D, each on the vehicle
	// at the empty cell (0xB1CFB8), the tag asked for again before each.
	// Unlike TechnoClass's body, the object's IsAlive is not asked. Wave
	// 19b.
	void RegisterDestruction(TechnoClass * destroyer) override;

	// Slot 151 (+0x25C), Mission_Patrol: the vehicle stops harvesting
	// (IsHarvesting, +0x6D2); an unload timer (+0x350) that is not idle
	// (AreStates00) is started again for the type's DeployTime (+0x3C8,
	// StartTimer10); then FootClass's patrol (0x4D4280) and its answer.
	// Wave 19b.
	int Mission_Patrol() override;

	// Slots 303 and 304 (+0x4AC, +0x4B0): the class's own vtable entries
	// are five-byte jumps to TechnoClass's bodies (0x70F070, 0x70F090).
	// gamemd 0x746CB0 UnitClass::CanUseWaypoint() const (?)
	bool CanUseWaypoint() const override { return TechnoClass::CanUseWaypoint(); }
	// gamemd 0x746CC0 UnitClass::CanAttackOnTheMove() const (?)
	bool CanAttackOnTheMove() const override { return TechnoClass::CanAttackOnTheMove(); }

	// Slot 73 (+0x124): the Unit vtable holds FootClass's body (0x4D3780),
	// inherited.

	// Slot 289 (+0x484): FootClass's body (whose answer is the answer),
	// then the vehicle picks the mission to idle in, unless it has a mega
	// mission or is on Wait. A locomotor it manipulates is released (with
	// a target); a vehicle on Move without a destination standing at its
	// cell's centre at height 0 tells its first link NotifyUnlink (slot
	// 157). The next navigation point is taken (NextNavigation). Then:
	// with a destination, Move. A Harvester or Weeder: nothing while it has
	// a radio link, is on Harvest or has it queued; else Harvest, except
	// that a human's (not `initial`) not standing on its ore (Tiberium land
	// for a Harvester, Weeds for a Weeder) guards; target and destination
	// dropped. An unarmed vehicle (slot 171): Unload for a spawned one
	// with Passengers in its type, a passenger aboard and no team; else
	// nothing when deploying, unloading as a DeploysInto type, or on
	// Area_Guard; else Guard, target and destination dropped. An armed
	// one: nothing on Guard or Area_Guard, nor when its mission's control
	// is Zombie or Paralyzed; Area_Guard when its owner's IQLevel2 reaches
	// Rules' IQGuardArea (or it has ability 0x10, or its type
	// DefaultToGuardArea) and it has no team, slave owner or slave
	// manager, unless it is in a bunker; else Guard. The mission is queued
	// (slot 122, not started) unless the vehicle is on Patrol, Area_Guard,
	// Unload or Eaten, or is on Enter with a Bunker building as first link
	// it does not stand in.
	// gamemd 0x738970 UnitClass::EnterIdleMode(bool, bool)
	bool EnterIdleMode(bool initial, bool unused) override;

	// Slot 101 (+0x194): a transport's and a harvester's radio. Unlinking
	// sends a vehicle on Return to Guard (then FootClass's body, answer
	// positive). NotifyBeginLoad stops it (no destination, no target,
	// Sleep, no path) and, unless it is tethered to a first link, asks
	// `from` for a link and the first link for a tether. RequestLoading
	// (14): refused under Move while moving or headed somewhere, or when
	// `from` (not the first link already) does not fit (Passengers,
	// SizeLimit), else linked; without a destination a passenger in
	// another movement zone, or a vehicle on water, is driven to and the
	// answer is 14; a transport with room then tells a passenger that does
	// not move (QueryMoving) to come (RequestMoveTo with itself as data,
	// unlinking on refusal) and answers positive; otherwise FootClass's
	// answer. QueryCanEnter: no answer (0) for a non-transport, no one, a
	// stranger, a vehicle in the air or over a building, or a passenger
	// mind-controlled, eaten by a parasite or controlling minds; then
	// positive when it fits, negative when not. RequestCompleteEnter (21):
	// a full transport closes its door; answers 5 (YRpp unknown_5).
	// RequestDockRefinery: FootClass's body, then a turn to face 0x4000 or,
	// standing still and tethered to a building while entering, tells it
	// the vehicle is in (21); positive. NotifyLeave: an unloading harvester
	// or weeder scatters and goes back to Harvest. QueryCanTote (36): no
	// answer in the air; refused at a bridgehead destination it will not
	// be on, under Unload, tethered or in a tunnel; else positive. Anything
	// else: FootClass's body.
	RadioCommand ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *& data) override;

	// Slot 34 (+0x88): mov eax, [ecx+0x6C4].
	ObjectTypeClass * GetType() const override;

	// Slot 283 (+0x46C): a disguise taken from a tree (its type, no
	// house), from a cell this unit can disguise as (slot 230: the
	// overlay's type, no house) or from a disguised unit (its disguise
	// and disguise house, slots 51 and 52), then TechnoClass's body.
	// Nothing for anything else, an undisguised unit among it.
	void DisguiseAs(AbstractClass * target) override;

	// Slot 341 (+0x554), YRpp DrawAsVXL: a vehicle drawn from its voxels
	// (the type, or the disguise against allies when the player does not
	// see it clearly, or a deployed unit's UnloadingClass), composed on
	// TerrainPaletteSurface about its centre: the body (a NoSpawnAlt
	// type's WO voxel while no spawn is docked), then a barrel on the
	// body, or the turret (a multi-turret type's current charger turret)
	// with its barrel before or after it by facing; each through the
	// type's voxel caches under keys the locomotor starts (VPLRead). Then
	// DrawObject (slot 343) to `location` within `bounds`, cut at the
	// sinking line (a sinking unit sets it), flashing, Iron Curtain and
	// berzerk colours, half as bright deactivated; and, not sinking, the
	// shadow from the locomotor's shadow matrix (DrawLocomotorShadow).
	virtual void DrawAsVXL(Point2D location, RectangleStruct bounds, int brightness, int tint);

	// Slot 342 (+0x558), YRpp DrawAsSHP: a vehicle drawn from its shape
	// (GetImage, slot 27). The frame: the body's facing as one of eight
	// (types with 8 Facings, not disguised; 0 otherwise) picks the firing
	// frames while firing, the death frames while dying, the standing or
	// walking frames when still, the walking frame of WalkedFramesSoFar
	// when moving or idling. Without a Turret the frame is drawn at
	// `location` (depth -16 at a bridge head of a TooBigToFitUnderBridge
	// unit with no bridge tile behind). With one: the shadow half of the
	// frames on DSurface::Temp, then body, turret (SecondaryFacing's 32
	// frames after the walking ones) and a BarrelVoxel (turned, pitched
	// for an Inviso weapon, recoiled; before or after the turret by
	// facing) composed on TerrainPaletteSurface, which DrawObject (slot
	// 343) then copies to `location`.
	virtual void DrawAsSHP(Point2D location, RectangleStruct bounds, int brightness, int tint);

	// Slot 343 (+0x55C), YRpp DrawObject (the last of UnitClass's three
	// own slots): copies TerrainPaletteArea of DSurface::Temp to
	// `location` less 128 pixels each way on `surface`, clipped by
	// `bounds`, through the owner's colour scheme. No tint over a shrouded
	// cell. Flags 0x2800, 0x2802 Indistinct, 0x2804 Darken or Shadowy,
	// 0x280A Ripple (0x280C while cloaking), 4 more while warping; a
	// disguised unit of the player's blinks (slot 271). Depth
	// GetZAdjustment (slot 187) on FootClass's gradient. A unit
	// TooBigToFitUnderBridge at a bridge head with no bridge tile behind,
	// or heading somewhere while linked first to a WeaponsFactory, is drawn
	// in two pieces when the area is taller than 16: all but the bottom 16
	// rows at depth less 5 on gradient 0, then those rows on gradient 2.
	virtual void DrawObject(Surface * surface, Point2D location, RectangleStruct bounds, int brightness, int tint);
	using TechnoClass::DrawObject;

	// Slot 36 (+0x90): the display name. Disguised to the current player
	// as a type (slot 50, then slots 51 and 52 asked for allies): that
	// type's UIName, or none without a disguise house. A unit with several
	// turrets and turret tooltips whose first passenger is a soldier: the
	// turret's name before the type's ("%s %s" into ToolTipText): by the
	// turret number Tip:Rocket, Tip:MachineGun (or the soldier's type's
	// UIName for a UseOwnName soldier), Tip:Repair, the soldier's type's
	// UIName for turret 3 (and any other turret of a UseOwnName soldier),
	// else, and for an empty name, Tip:Rocket. Otherwise the type's
	// UIName.
	WideChar const * GetUIName() const override;

	// Slot 128 (+0x200): whether the unit may take its next mission now.
	// Not while Sticky or Rescue is current, nor while it deploys,
	// undeploys or unloads. Unless Enter is queued: not while its
	// locomotor moves it, it is not below the ground (slot 114), the
	// current mission (slot 97) is neither Guard nor an Attack without a
	// target, and unknown_bool_B8 is clear. Not while the unload timer
	// runs. Then by the first radio link: a weapons factory the unit is
	// in contact with keeps it unless Move or Enter is queued; with no
	// link, a unit in the cell just south of (Y + 1 from) the Location
	// cell of the weapons factory standing on its own cell is kept too.
	// Otherwise yes.
	bool ReadyToNextMission() const override;

	// Slot 9 (+0x24): TechnoClass's Init; then, for a unit with a type: a
	// unit whose type is among its owner's country's VeteranUnits starts
	// veteran; so does a Trainable, non-Naval one of an owner whose war
	// factory was infiltrated (WarFactoryInfiltrated); and a Gunner type
	// starts on weapon 0 (SetCurrentWeaponNumber). The owner's country
	// (HouseClass::Type) is read unchecked. tests/fakes.h keeps its
	// counting recorder; the body is tested by its qualified name.
	void Init() override;

	// (?) Whether the unit is in the middle of deploying or undeploying
	// (Deploying or Undeploying). Named by behavior; TechnoClass's
	// SetOwningHouse (0x7014A0) and GetFireError (0x6FC0B0) ask it.
	bool IsDeployingOrUndeploying() const;

	// Slot 240 (+0x3C0): TechnoClass::GetFireError for a vehicle. A dying
	// unit (DeathFrameCounter set) is CANT (6), one whose spawns are taking
	// off is BUSY (10), one with a DirectRockerLinkedUnit ILLEGAL (5). Of
	// TechnoClass's answer, OK or FACING (2) becomes MUST_DEPLOY (11) for
	// a DeployToFire type that could deploy now (slot 313) on a cell that is
	// not ground it could build on. An OK answer is then CANT for a
	// tethered unit whose first contact is a building; ILLEGAL for a
	// healer (negative CombatDamage) unless the target is a techno that is
	// strange (slot 32) with health below Rules unknown_double_16F8; MOVING
	// (7) while it has a Destination (with a type that is not MobileFire,
	// a weapon that is not FireWhileMoving, a weapon that uses fire or spark
	// particles, or a temporal weapon at work), for a weapon not
	// FireWhileMoving a BalloonHover unit asks its locomotor instead;
	// ROTATING (4) while the unit is not firing but unknown_bool_6AF is set
	// and the projectile does not home (ROT 0); FACING (2) when the turret
	// (a Turret type) or the body faces more than 8 * 256 (16 * 256 for a
	// homing projectile) away from the target, unless the weapon is
	// OmniFire or the type a visceroid; and last the locomotor's Can_Fire,
	// when it is not OK.
	int GetFireError(AbstractClass * target, int weaponIndex, bool checkRange) override;

	// Slot 54 (+0xD8): FootClass's Unlimbo; when that worked, the turret
	// (SecondaryFacing) is turned to `facing` at once, a Cloakable unit
	// that is not in the playfield yet starts out cloaked, and the body
	// animation is set: stopped at stage 0, or, for a SmallVisceroid or
	// LargeVisceroid type, at a random stage 0 .. 29 (the scenario's
	// generator) stepping every frame.
	bool Unlimbo(CoordStruct const & coords, DirType facing) override;

	// Slot 69 (+0x114): the vehicle's picture. Nothing while hidden
	// (VisualCharacter 5) or deploying or undeploying; else it joins the
	// selectable objects (14 pixels lower on a carryall), a harvester
	// harvesting at rest shows OREGATH.SHP ahead of it, the body is drawn
	// as voxels (slot 341) or a shape (slot 342) out of a tunnel (a
	// harvester unloading as its UnloadingClass for the moment), a flag
	// carrier FLAGFLY.SHP in the flag house's colours, then FootClass's
	// body and, while TargetLaserTimer runs, the target line. The light:
	// the cell's, on a bridge four times the ambient level more, on a
	// DrawDarkenIfInAir cell 500 less unless in the air, plus
	// ExtraUnitLight.
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override;

	// Slot 65 (+0x104): a unit tethered to a building that is unloading
	// (its mission, current or queued, is Unload) while that building's
	// UnloadTimer is in any of its four states is not drawn (false): the
	// building shows it. Otherwise ObjectClass's body, with 0 for the
	// third argument. The first radio link of a tethered unit is read
	// unchecked in the original; a missing one counts as no building
	// here. tests/fakes.h keeps its recorder; the body is tested by its
	// qualified name.
	bool DrawIfVisible(RectangleStruct * bounds, bool force, unsigned unknown) override;

	// Slot 91 (+0x16C): a vehicle inside the weapons factory building it
	// (first link, on its cell) takes nothing unless `ignoreDefenses`;
	// otherwise FootClass's damage. A surviving vehicle: the player's
	// harvester under attack raises a radar event (4) and the EVA line; a
	// computer's vehicle outside a team, not tethered, hit by an enemy runs
	// a crushable attacker over (Move), or, as a harvester or weeder with a
	// load at or below ConditionYellow health, enters the nearest dock that
	// accepts its link (Enter). A dead one: leaves its bunker; plays its
	// death frames (alive at 1 point), sinks (a heavy Naval type on water)
	// or is Destroyed and explodes (a bomb landing in water splashes
	// instead); is marked up; passengers of a type that is not Crashable
	// get out where it was (Unlimbo with its facing, scatter, hunt or join
	// its team, selected again) or die (RegisterDestruction, UnInit); the
	// hijacker, or by CrewEscape a crewman, gets out with 5 to half its
	// Strength; a CarriesCrate type leaves a crate nearby (TruckCrate /
	// TrainCrate); then it crashes (Crashable) or is UnInit, unless it is
	// sinking. tests/fakes.h keeps its recorder; the body is tested by its
	// qualified name.
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override;

	// Slot 107 (+0x1AC): whether the vehicle may move into `destination`
	// (0 free, 1 a cloaked enemy, 2 wait, 3 an allied gate, 4 an allied
	// wall to crush or shoot, 5 something to crush or fight through, 6 a
	// standing friend, 7 no). A type with MovementRestrictedTo keeps to that
	// ground (tunnel tiles by their middle cell, bridge ramps elsewhere);
	// tubes are entered by face 8 and not crossed; then vt_entry_1B0 (slot
	// 108), the usable area for a vehicle in the playfield and FootClass's
	// answer; crates (a computer's vehicle in a campaign) and walls; then
	// each object in the cell (on the bridge with the bridge flag): its own
	// vehicle bit is ignored, a parasite's victim cell, linked buildings
	// that do not block, small visceroids, buildings entered (UnitAbsorb,
	// Grinding), gates, repair pads, bunkers, invisible buildings, laser
	// fences, firestorm walls and bibs; friends (moving head-on toward it,
	// ahead within 512 leptons: no), cloaked enemies, crushable enemies and the rest;
	// last the ground's speed for the type (0: no) and the occupation bits.
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override;

	// Slot 245 (+0x3D4): nothing (false) for the house the vehicle has
	// already. Otherwise its own IsFollowerCar is cleared (a quirk), the
	// car behind it (FollowerCar) changes sides too and is linked up again
	// (FollowerCar, its IsFollowerCar set), then FootClass's body, always
	// announcing (`announce` is not passed on).
	bool SetOwningHouse(HouseClass * house, bool announce) override;

	// (?) The one slot of the interface at +0x08 (a thiscall on the
	// interface pointer, ret 8; INoticeSink::Receive_Notice). Code 0x117B
	// for a BalloonHover or JumpJet type (+0xD6A, +0xD94) while the vehicle
	// has a radio link: the first link is told NotifyUnloaded (slot 157);
	// then the vehicle heads for its ArchiveTarget (slot 288, true) when it
	// has one other than its Destination, else its motion is aborted
	// (AbortMotion) and it scatters from the zero position (slot 93,
	// ignoring its mission); true. Code 0x117C for a Crashable type
	// (+0xD95): put on the ground (slot 115, 0), then Explode for a type
	// that is not BalloonHover, else FireDeathWeapon(0), and UnInit (slot
	// 62); true. Any other case, whatever the code, while a magnetron holds
	// the vehicle (IsAttackedByLocomotor, +0x6AD): as AircraftClass's
	// crash, except that the first bullet carries CrushWarhead (+0xFAC)
	// and the second C4Warhead (+0xFA8); true. Otherwise false. `value` is
	// never read. Named by behavior.
	bool Receive_Notice(int code, int value) override;

	// Slots 309 and 310 (+0x4D4, +0x4D8), an IFV's gunner coming in and
	// going out. ReceiveGunner: the gunner's temporal weapon at work
	// (TemporalImUsing) becomes the vehicle's (its Owner the vehicle,
	// weapon slot 7); when the gunner's RearmTimer was running the
	// vehicle's burst count goes up and its RearmTimer starts over its
	// ROF (slot 198) of weapon 7; then the weapon slot is the gunner
	// type's IFVMode. RemoveGunner: with a gunner and a temporal weapon at
	// work it goes back to the gunner (its Owner the gunner, and it lets
	// go of a target it still holds); when the vehicle's RearmTimer was
	// running the gunner's burst count goes up and its RearmTimer starts
	// over its ROF of weapon 0; then weapon slot 0.
	void ReceiveGunner(FootClass * gunner) override;
	void RemoveGunner(FootClass * gunner) override;

	// Slot 50 (+0xC8): as InfantryClass's: disguised (slot 49), the owner
	// not allied with `house`, no disguise sensor of `house` over the
	// cell, and the house shown (DisguisedAsHouse) none, `house` itself or
	// one `house` is allied with.
	bool IsDisguisedAs(HouseClass * house) const override;

	// Slot 132 (+0x210): a jump to FootClass's body.
	int Mission_Attack() override;

	// Slot 135 (+0x21C), Mission_Guard. A slave miner whose kick delay
	// ([General] SlaveMinerKickFrameDelay) has passed since the mission
	// began and whose slaves should wake (SlaveManagerClass::
	// ShouldWakeUpNow) sends them out (StartScanning) and answers Rate x
	// 900 plus 0 to 2. A harvester or weeder of a computer house goes
	// harvesting (slot 122) and answers 1 when its house owns a building
	// it docks at, unless it is an ore harvester and its house
	// IsTiberiumShort; a human player's Teleporter harvester does so
	// beside a refinery of its own house, or when it is full and its
	// locomotor is moving. A vehicle that deploys into a [General]
	// BuildConst building, of a computer house that builds its base by
	// itself, queues Unload and answers Rate x 900 plus 0 to 2. A weeder
	// told to (unknown_bool_6B8) clears it and queues Harvest; then
	// FootClass's body (0x4D5070).
	int Mission_Guard() override;

	// Slot 136 (+0x220), Mission_AreaGuard: a slave miner whose kick delay
	// has passed since the mission began and whose slaves should wake sends
	// them out and answers Rate x 900 plus 0 to 2, as Mission_Guard does;
	// otherwise FootClass's body (0x4D6AA0).
	int Mission_AreaGuard() override;

	// Slot 139 (+0x22C), Mission_Move: not harvesting. A vehicle neither
	// deployed, deploying nor undeploying restarts its door transition
	// (UnloadTimer, over the type's DeployTime) unless it is at rest, then
	// FootClass's body; any other queues Guard and answers 1.
	int Mission_Move() override;

	// Slot 143 (+0x23C), Mission_Unload: a transport puts its passengers
	// out one by one (after reaching land and turning toward the way
	// out), a harvester or weeder dumps its load at the refinery, a
	// DeployFire type fires at its own cell, a DeploysInto type deploys
	// and a simple deployer deploys or undeploys; the rest is FootClass's.
	// unit/unitunload.cpp has the whole account.
	int Mission_Unload() override;

	// Slot 147 (+0x24C), Mission_Repair: not harvesting. The nearest
	// repair bay ([General] RepairBay, slot 330 with 0, 0) is asked for a
	// link (slot 158, RequestLink); accepted, Enter is queued and the
	// answer is 1. Without a bay, one found with 0, 1 sends the vehicle
	// idle (slot 289, false, true). Otherwise the answer is Rate x 900.
	int Mission_Repair() override;

	// Slot 333 (+0x534), YRpp's name: a crusher (type or ability 17)
	// entering `cell` (on its bridge at a bridgehead when the vehicle is
	// on a bridge or four levels above it). Warned only, the soldiers
	// there scatter. Otherwise every object there it may crush, not an
	// ally's (unless this is a train), less than 0x80 leptons away and not
	// falling, is crushed (its CrushSound at the vehicle, Destroy,
	// RegisterDestruction, Mark Up, Limbo, UnInit), except a hijacker
	// heading into this vehicle, which takes it over. After a crush the
	// vehicle uncloaks, and one that crushed a vehicle rocks forward
	// (-0.05 a frame) from rest. The answer register is not set (false
	// here).
	bool TryCrushCell(CellStruct const & cell, bool warn) override;

	// Slot 174 (+0x2B8): a jump to TechnoClass's body.
	int GetPipFillLevel() const override;

	// Slot 193 (+0x304): picks the neighbouring cell to leave by. Each of
	// the 8 neighbours scores 128 when it is usable (for `object`: it
	// would not be blocked (slot 107), or it is the object's own cell;
	// without one: passable on foot, no vehicle, building or object mark
	// and not all five infantry spots taken, and empty of technos or the
	// nearest one allied), else -128; less how far its direction (of 256)
	// is from the one toward `object` (or the reverse of the body's
	// facing), less 100 more for direction 4. The best score above zero
	// gives `cell` and the answer (the direction back, 0x8458D0); else the
	// empty cell and 4. A train answers its body's facing (of 8) instead.
	int vt_entry_304(ObjectClass * object, CellStruct * cell) override;

	// Slot 241 (+0x3C4): nothing for a DeployToFire type of a human
	// player. Unless `threat` names one of the kinds 0x1B978 covers, the
	// weapons' allowed threats are added (the current turret's weapon for
	// a multi-turret type that is not Gattling, else weapon slots 0 and
	// 1); then FootClass's search.
	AbstractClass * GreatestThreat(unsigned threat, CoordStruct * coords, bool onlyTargetHouseEnemy) override;

	// Gives the unit the flag of house `index` (capture the flag): false
	// when `index` is -1 or the unit already carries one. FlagRemove takes
	// it away again. Both redraw the unit.
	bool FlagAttach(int index);
	bool FlagRemove();

	// Starts the door transition toward "closed" over the type's
	// DeployTime (the transport's door, kept in TechnoClass::UnloadTimer).
	void APCCloseDoor();

	// Starts the door transition toward "open" over the type's
	// DeployTime, unless the locomotor is moving or the flag at +0x6AF
	// (FootClass) is set.
	void APCOpenDoor();

	// A vehicle on Guard whose position is outside the usable map while
	// it counts as in the playfield leaves the game: its team is marked
	// as leaving the map, it is stunned (slot 232) and destroyed (UnInit,
	// slot 62). True when that happened.
	bool UpdateEdgeOfWorld();

	// Turns the turret and the body toward the target each frame: a Turret
	// type's turret toward it (to the body's facing for a TurretLocked
	// weapon), a Track-speed type without a turret only when standing and
	// already facing it; a TurretSpins turret one step on; an idle turret
	// (no target, GuardAreaTargetingDelay + 5 frames after the last shot,
	// not bunkered) back toward its destination or the body. The flag at
	// +0x6AF says the turret is still turning; TurretIsRotating is set.
	void UpdateRotation();

	// Each frame with a target and a primary weapon: why it cannot fire
	// (slot 240) decides: a unit that may deploy to fire queues Unload;
	// OK fires (slot 243; visceroids show their attack frame); FACING
	// turns turret or body; ILLEGAL drops a healed target; CANT resets the
	// spawns' target; RANGE uncloaks when close enough. Gattling types
	// spin up or down, and TurretAnimFrame steps.
	void UpdateFiring();

	// A visceroid's own life: its body frame cycles, a small one looks
	// for another small one in the eight cells around to merge with, and
	// an idle one wanders to a random neighbouring cell (its last
	// direction kept in unknown_int_6D4).
	void UpdateVisceroid();

	// The death blast: one of the type's Explosion animations (the last
	// for an Explodes type with ammunition) and one of its DestroyAnim
	// animations at the unit's location.
	void Explode();

	// ObjectClass slot 92 (+0x170): the death blast (Explode), then
	// TechnoClass's (the capture manager lets go).
	void Destroy() override;

	// Whether a full path search is worth it between two cells: true for a
	// unit below the ground, cells in different zones, cells 12 or more
	// apart (along the longer axis), either cell outside the usable area,
	// or a trial search (AStarClass::AttemptPath, the unit's own zone kind
	// Normal) of more than 15 steps; false for the same cell or
	// neighbours.
	bool AStarAttempt(CellStruct const & from, CellStruct const & to);

	// The stops a unit that digs (burrows) makes on its way to `target`:
	// they are planned into unknown_abstract_array_588 (cleared first),
	// and the first is taken off it and answered. The unit's cell is the
	// one it heads for (slot 19, no docker), the target's its GetCoords
	// cell; a stop near a cell is NearByLocation for tracked speed (1),
	// zone kind Normal, a 1 x 1 space, bridges allowed. The plan depends on
	// whether the unit is on a bridge (slot 47), below the ground (its cell
	// lets it burrow, or its height is negative), the target's cell is a
	// bridge head and lets it burrow; bridge ends come from
	// MapClass::BridgeEndToward, and only when AStarAttempt says a search
	// is worth it are stops near the ends looked for. Typically: a stop
	// near the unit's end, one near the target's end, then the target
	// itself; when the two ends share no zone, a single cell near the
	// target replaces the target. Null, with the plan empty, when no cell
	// near the target is found or the unit is below the ground then.
	// YRpp's name.
	AbstractClass * AssignDestination_7447B0(AbstractClass * target);

	// A harvester's work in a frame on the cell under it: true while it has
	// a destination; otherwise, a Harvester that is not full on Tiberium
	// ground takes what it can (a Weeder takes veins instead, one unit at
	// a time) and restarts its load animation (HarvesterLoadRate frames, a
	// Weeder's three times as long); anything else stops the animation.
	// True when something was taken.
	bool Harvesting();

	// Each frame: a unit of a DisguiseWhenStill type standing still and
	// alone may take one of the rules' DefaultMirageDisguises when its
	// blink timer has run out. Moving drops the disguise; so does an enemy
	// infantryman in one of the eight cells around, looked for on seven
	// frames of eight (not when the frame is a multiple of 8), which also
	// restarts the timer with InfantryBlinkDisguiseTime. The
	// mind control ring is hidden from other players while disguised.
	void UpdateDisguise();

	// Slot 265 (+0x424): a moving unit of a type that is not MobileFire
	// holds its reload timer one frame; then TechnoClass's Reload.
	void Reload() override;

	// Slot 313 (+0x4E4): a DeployToFire type may always deploy; a computer
	// unit whose type deploys into a TickTank building only when its
	// target is a vehicle and the cell it stands on could be built on.
	bool CanDeployNow() const override;

	// Slot 243 (+0x3CC), YRpp Fire: TechnoClass's shot when the fire error
	// is OK; then the reload starts for a magazine type, the firing frames
	// start (unless a sync frame is due), a Scalable bullet is scaled, and
	// a DisguiseWhenStill type restarts its blink timer at the weapon's
	// DisguiseFakeBlinkTime. The bullet, or null.
	BulletClass * Fire(AbstractClass * target, int weaponIndex) override;

	// A SimpleDeployer's deploy, one step per call: a unit in the air
	// stays as it is unless its type has DeployToLand; otherwise the
	// type's DeployingAnim plays (made on the first call) and the unit
	// counts as Deployed once the body animation reached its end; without
	// such an animation at once. DeploySound plays on every call that gets
	// that far.
	void Deploy();

	// The way back: the DeployingAnim backwards, then not Deployed; a
	// DeployToLand unit then heads for a free cell nearby. A disguise
	// ends; UndeploySound plays on every call.
	void Undeploy();

	// For a type that deploys into a building: whether the building fits
	// where the unit stands (true; also for a type without one); else the
	// unit heads for the first of 36 cells around it where the building
	// fits (false). A construction yard of a house flagged ShipYardConst
	// looks for a place by a shore instead. A computer unit left without a
	// destination scatters.
	bool GotoClearSpot();

	// The vehicle turns into the building its type DeploysInto (true when
	// it did, or is turning to the deploy facing first). Nothing (false)
	// unless it may deploy (slot 197) and stands still without a
	// destination. Its occupation is lifted; the building's place is its
	// cell (one up and left for a building wider or deeper than two). A
	// place the building may not take (type slot 42): EVA_CannotDeployHere
	// for the player's vehicle (not a ResourceGatherer), a computer's
	// clears the place (FlushForPlacement), then Guard. Facing away from
	// the type's deploy facing: the locomotor turns it (unless moving),
	// SendToFirstLink(3), IsDeploying. Otherwise the building is made
	// (Construction mission) and unlimboed on the cell's centre (a failure
	// deletes it, the vehicle marked down again): whoever targets the
	// vehicle targets the building instead (a VehicleThief nothing, for a
	// ConstructionYard); group, veterancy, the target and the voice queue
	// go over; a computer's building is BeingProduced and ShouldRebuild;
	// artillery and tick tanks face 0x4000; the building is discovered by
	// the owner and ready to commence; a computer's construction yard in
	// a skirmish plans its base around it; health as the same percentage
	// of the building's Strength (at least 1); the slave manager deploys
	// and follows the building; a selected vehicle's building is selected
	// (no move feedback); the vehicle is stunned, gives its tag to the
	// building, plays its DeploySound and goes (UnInit).
	bool TryToDeploy();

	// Slot 138 (+0x228), Mission_Hunt: a vehicle that deploys into a
	// building (a BuildConst one, or with a target, or a human's) goes to
	// a clear spot and deploys (MissionStatus 1 while IsDeploying); Rate
	// x 900 plus 0 to 2. Anything else hunts as a foot (0x4D5350).
	int Mission_Hunt() override;

	// Slot 137 (+0x224), Mission_Harvest (wave 22a; unit/unitharvest.cpp).
	// A slave miner (ResourceGatherer and ResourceDestination with a slave
	// manager) relocates (0x6B0DB0). A vehicle that is neither Harvester
	// nor Weeder answers 450. Otherwise, without a building of a Dock type
	// owned by its house it queues Guard (1); with one it runs the harvest
	// steps of MissionStatus: 0 look for ore or weeds, 1 load (the load
	// animation's 9 stages, then Harvesting), 2 head for a dock, 3 Enter
	// it, 4 no ore found: Repair or Hunt when useless, off a refinery, then
	// Guard. See the definition.
	int Mission_Harvest() override;

	// Slot 93 (+0x174), YRpp Scatter: a unit that may scatter (not
	// teleporting, its mission allows it unless `ignoreMission`, not
	// turning, not heading anywhere unless `ignoreDestination`, not
	// (un)deploying, its locomotor powered) moves aside: to the nearest
	// free cell for the zero position; else to a neighbouring cell away
	// from `coords` (or the way it faces), one in sight and not a bridge
	// head preferred, as a Move mission.
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override;

	// Slot 195 (+0x30C). The entry is a jump to TechnoClass's body.
	// gamemd 0x740EE0 UnitClass::GetCrew() const
	InfantryTypeClass * GetCrew() const override { return TechnoClass::GetCrew(); }

	// Whether the unit runs `target` over on its own: a crusher (by type
	// or by veteran ability 0x11) facing something crushable within
	// [General] Crush leptons, when its owner allows automatic crushing.
	bool ShouldCrashIt(TechnoClass * target);

	// All vehicles: the DynamicVectorClass<UnitClass*> at 0x8B4108 (Items
	// at 0x8B410C, Count at 0x8B4118), bound to the generated initial
	// value.
	static DynamicVectorClass<UnitClass *> & Array; // 0x8B4108

	// (?) The palette TerrainPalette vehicles are drawn through: a plain
	// ConvertClass (One_Time; freed with the scenario); null until then.
	// Named by behavior.
	static ConvertClass * TerrainPaletteConvert; // 0xB1D140

	// (?) The 256 x 256 surface a turreted SHP vehicle is composed on
	// (DrawAsSHP) before DrawObject copies it to the screen: made by
	// One_Time with TerrainPaletteConvert; null until then. Named by
	// behavior. Defined in unit/unitdrawshp.cpp.
	static Surface * TerrainPaletteSurface; // 0xB1D13C

	// (?) The visceroids' shapes VISC_SML.SHP and VISC_LRG.SHP (the
	// archives' copies, MixFileClass::Retrieve), loaded by One_Time;
	// nothing in the ledger reads them. Named by behavior.
	static SHPStruct * SmallVisceroidShape; // 0xB1D144
	static SHPStruct * LargeVisceroidShape; // 0xB1D148

	// (?) The vehicles' one-time loading (unit/unitonetime.cpp): unless
	// made already, TerrainPaletteSurface becomes a new 256 x 256 surface
	// of one byte a pixel (an inline BSurface; its buffer allocated)
	// filled with 0 (slot 6); unless made already, TerrainPaletteConvert a
	// new ConvertClass from TEMPERAT_PAL to TEMPERAT_PAL on that surface
	// with one shade; then the two visceroid shapes (always, from the
	// archives). A surface that cannot be allocated is filled and given
	// the drawer all the same, through null (see FIX UnitOneTimeNoSurface).
	// Named by behavior.
	static void One_Time();

	// (?) The screen area the pictures of TerrainPalette vehicles cover:
	// each one drawn (TechnoClass::DrawObject) grows it by its frame's
	// rectangle. Named by behavior.
	static RectangleStruct TerrainPaletteArea; // 0xB1CFC0

	// The scenario's [Units] (statics in the executable, the file in ECX).
	// Each line is house, type, health (of 256), cell x and y, facing (of
	// 256), mission, tag, veterancy (percent), group, on a bridge, the index
	// of the line this unit pulls (-1 for none) and two recruitable flags,
	// comma separated. ReadINI makes a vehicle of each line with a known
	// house and type, put on the map at the cell's centre (a bridge's
	// height when it is on one) with its tag, veterancy, group and flags,
	// its health set and its mission queued; a vehicle the map does not
	// take is deleted. Then every vehicle of Array is linked to the one its
	// line's index names (by position in Array). WriteINI replaces the
	// section with a line for every living vehicle on the map, keyed by its
	// place in Array.
	static void ReadINI(CCINIClass * ini);
	static void WriteINI(CCINIClass * ini);

	// The loading path and the tests: a FootClass without owner or type.
	UnitClass() = default;

	// A vehicle of `type` for `owner` (either may be null): a new unique
	// id; listed in Array; the turret looks where the body does; a
	// locomotor of the type's class is made and linked to the unit; both
	// facings turn at the type's ROT; Ammo is the type's InitialAmmo (its
	// Ammo when that is -1), Cloakable the type's, Health and
	// EstimatedHealth its Strength; the reload timer is stamped; the
	// owner counts the unit (HouseClass::AddTracking); TechnoClass::Init
	// runs; a unit of one of the owner's country's VeteranUnits types, or
	// a Trainable non-naval one of an owner whose war factory was
	// infiltrated, starts as a veteran; a Gunner type takes weapon 0; and
	// the unit is entered in TargetIndex under its id.
	UnitClass(UnitTypeClass * type, HouseClass * owner);

	// The vehicle's bolt lets go of it. During a game (and with a type)
	// its owner rechecks the tech tree when the type is now temporarily
	// unbuildable, its team lets it go, the owner stops counting it, its
	// passengers are deleted (outside a scenario's setup), it leaves the
	// map (FootClass::Limbo) dropping a flag it carries. Then every
	// pointer to it expires, it leaves Array and TargetIndex, and IsAlive
	// is cleared before FootClass's destructor.
	~UnitClass() override;

	// One frame of a vehicle in a tunnel tube (TubeIndex 0 or more; the
	// AI asks it): the unit goes, at its type's Speed times 1.5 a frame,
	// toward CurrentTunnelCoords along the step (TubeFaceIndex) it is on,
	// rising or falling an equal share of the height between the tube's
	// two cells each step. Reaching the point puts it there, takes the
	// next step (the point moves one cell that way) and goes on toward it
	// with what is left of the frame's way. After the last step (-1) it
	// comes out when its cell (the one its Location is in) holds nobody:
	// it is put at the exit cell's centre (at the tunnel point's height),
	// leaves the tube, is marked down, scatters when its Destination is
	// that cell, sets unknown_bool_68B, has come into a cell (slot 99,
	// 2), goes at full speed and faces away from the tube at the exit
	// cell (its ExitFace's opposite). A cell with somebody in it keeps it
	// waiting at speed 0, every vehicle or soldier there whose locomotor
	// is not moving told to scatter. As in the executable, TubeIndex and
	// the step index are read unchecked and a tube without steps divides
	// by zero (see FIX UnitTubeIndexBound, UnitTubeFaceIndex,
	// UnitTubeNoSteps). Quirk kept: the step after the 100th reads the
	// step count.
	// gamemd 0x7359F0 UnitClass::UpdateTube()
	void UpdateTube();

	int CurrentFiringFrame = -1;     // +0x6C0
	UnitTypeClass * Type = nullptr;  // +0x6C4
	UnitClass * FollowerCar = nullptr; // +0x6C8  the vehicle that follows this one (a train's next car)
	int FlagHouseIndex = -1;         // +0x6CC  the house whose flag it carries
	bool IsFollowerCar = false;      // +0x6D0  this vehicle is another one's FollowerCar
	bool Unloading = false;          // +0x6D1
	bool IsHarvesting = false;       // +0x6D2
	bool TerrainPalette = false;     // +0x6D3
	int unknown_int_6D4 = -1;        // +0x6D4  YRpp's name
	int DeathFrameCounter = -1;      // +0x6D8
	EBolt * ElectricBolt = nullptr;  // +0x6DC  the tesla bolt this unit owns
	bool Deployed = false;           // +0x6E0
	bool Deploying = false;          // +0x6E1
	bool Undeploying = false;        // +0x6E2
	int NonPassengerCount = 0;       // +0x6E4
	// YRpp's name: the turret tooltip GetUIName formats (slot 36, a const
	// slot that writes it).
	mutable WideChar ToolTipText[0x100] = {}; // +0x6E8
};
