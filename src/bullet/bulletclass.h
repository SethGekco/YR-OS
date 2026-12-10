#pragma once

#include "bullettype/bullettypeclass.h"
#include "object/objectclass.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"

class AnimClass;
class TechnoClass;
class WarheadTypeClass;
class WeaponTypeClass;
struct Matrix3D;
struct VoxelStruct;

// What a projectile knows about its flight (YRpp BulletData, 0x28 bytes at
// BulletClass +0xB8).
struct BulletData
{
	// Both timers stamped with the current frame with nothing on them (the
	// clock words left alone), no place to reach, no distance.
	BulletData();

	// (?) Starts both countdowns on the current frame, the first with the
	// larger of `arm` and `limit` frames and the second with `arm`, notes
	// `target` as the place to reach and the distance to it from `from`
	// (the game's square root, truncated). The timers' clock words are
	// left alone (uninitialized stack words in the executable). Named by
	// behavior.
	void Set(CoordStruct const * from, CoordStruct const * target, int arm, int limit);

	// (?) How a projectile at `where` stands to the place to reach, once
	// armed (ArmTimer run out): half the distance to Location (the game's
	// square root, truncated, then halved toward zero) below 32 answers 1
	// (arrived); below 256 and farther than the closest so far (Distance)
	// answers 2 (it has passed); otherwise that half-distance becomes
	// Distance and the answer is 0, as it is while not armed. Named by
	// behavior.
	int Approach(CoordStruct const & where);

	CDTimerClass UnknownTimer; // +0x00  YRpp's name
	CDTimerClass ArmTimer;     // +0x0C  until the projectile is armed
	CoordStruct Location{};    // +0x18  where it is headed
	int Distance = 0;          // +0x24  how far that was at the start
};

// A projectile in flight (YRpp BulletClass.h): an ObjectClass followed by
// its type, firer, flight data and target (the vtable at 0x7E46E4 has 125
// slots, three of its own).
class BulletClass : public ObjectClass
{
public:
	// ObjectClass's part, every field cleared (the color -1, the last cell
	// (-1, -1), unknown_104 and CourseLock set), the flight data made
	// (BulletData()), a unique id (Create_ID), and the bullet joins Array.
	BulletClass();

	// Slot 8, the destructor: the bullet is announced gone (removed for
	// good); one waiting for its follow-up animation (SpawnNextAnim) leaves
	// the animation listeners; in a running game it leaves the map
	// (ObjectClass::Limbo, called directly); type, firer and follow-up
	// animation are forgotten and the bullet leaves Array. ObjectClass's
	// part follows.
	~BulletClass() override;

	// gamemd 0x46B550 BulletClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Bullet; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0x160).
	// gamemd 0x46B540 BulletClass::Size() const
	int Size() const override { return 0x160; }

	// The weapon the projectile was fired from (YRpp SetWeaponType /
	// GetWeaponType).
	void SetWeaponType(WeaponTypeClass * weapon);
	WeaponTypeClass * GetWeaponType() const;

	// Slot 5 (+0x14), IPersistStream: ObjectClass's Load, whose failure is
	// the answer. Then the loading constructor's part: both timers of the
	// flight data are started anew with nothing on them (the saved ones are
	// lost); a bullet with a follow-up animation joins the animation
	// listeners; type, firer, warhead, target, weapon and follow-up
	// animation go to the swizzle manager. ObjectClass's answer.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18), IPersistStream: AbstractClass's part
	// (Internal_Save) and nothing more.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slots 1 and 2 (+0x04, +0x08), IUnknown: bullets, unlike every other
	// game object, are reference counted for real (the projectile
	// trajectory COM interfaces hold them). Both also step the global
	// count at 0xABCD3C that the locomotors keep
	// (LocomotionClass::LocomotorCount: it counts live references to
	// bullets too). Release deletes the bullet when the count reaches 0.
	unsigned long OPENYR_SYSTEM_CALL AddRef() override;
	unsigned long OPENYR_SYSTEM_CALL Release() override;

	// (?) Whether the type turns toward its target (its ROT above 0). The
	// type is read unchecked. No caller in the executable.
	bool IsHoming() const;

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 73 (+0x124): ObjectClass's Mark.
	bool Mark(MarkType mark) override;

	// Slot 23 (+0x5C): one logic frame of the flight. ObjectClass's part
	// first; a dead projectile does nothing more. One waiting for its
	// follow-up animation (SpawnNextAnim) goes off and is removed once the
	// animation is gone. Otherwise the shape frame advances (AnimLow /
	// AnimHigh at AnimRate), the Trailer is left every SpawnDelay frames
	// (the scaled delay when set), and the projectile moves:
	//  - a homing type (ROT above 0) changes its speed toward Speed by its
	//    Acceleration (one every other frame while its course is locked),
	//    steers at its target through the homing step (0x5B20F0, a turn of
	//    its ROT varied by [General] MissileROTVar, half again within 256
	//    leptons, none while locked) and goes off when it slows down, when
	//    it has no target at MissileSafetyAltitude, when its last 60
	//    frames came no nearer, or when it passes a bridge deck;
	//  - a Vertical type speeds up straight to Speed and goes off above its
	//    DetonationAltitude, under the ground or at a bridge deck;
	//  - any other falls by the gravity (the floater gravity for a
	//    Floater type) and goes off at a bridge deck; one without a firer
	//    also goes off under the ground or on a building or wall in its way
	//    (not an ally's, a strange one or an open laser fence post), its
	//    velocity bounced off the slope first (a firer's is left to
	//    ShouldExplode there);
	//  - both of the last two go off in the target's cell (or its
	//    building) when low, next to a techno that is not its firer's or
	//    an ally's, off the map (removed there), or when slow and low.
	// Then the position is taken (Mark, SetLocation); ShouldExplode is
	// asked when nothing decided yet; a homing or Ranged type asks its
	// flight data how near it is (BulletData::Approach). Still flying, a
	// Degenerates type loses health down to 5. Otherwise a target near
	// enough is jumped to, and the projectile goes off (Explode) and is
	// removed, except that a NUKE warhead lights the nuke flash, a radar
	// event and the NUKEBALL animation and waits for it. LastMapCoords
	// becomes the cell reached.
	void Update() override;

	// Slot 69 (+0x114): draws the projectile at `location`, cut to
	// `bounds`. Nothing for an Inviso type or one waiting for its
	// follow-up animation (nor under fog of war where the ground is
	// fogged). A Voxel type's body is turned to the 32 facings of its
	// velocity (heading, then pitch) and drawn by DrawVoxel. Otherwise its
	// image at GetAnimFrame: a Shadow type in the air first casts its
	// shadow (PALETTE_PAL, flags 0x2601) on the ground below (the bridge
	// deck when over a bridge head that high), then the image is drawn
	// (flags 0x2E00) through PALETTE_PAL, ANIM_PAL for an AnimPalette type,
	// or the light of the house color for a FirersPalette type (its
	// InheritedColor, else the player's).
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override;

	// (?) Draws the voxel body `voxel` with `matrix` at `location` cut to
	// `bounds` (frame `frame` of its motion, blitter flags `flags`,
	// brightness `brightness`): lit from Unsorted::VoxelLightSource, each
	// section put through its motion transform of that frame (modulo the
	// frame count), `matrix` and Drawing::VoxelTransformMatrix, drawn into
	// the voxel buffer and blitted onto DSurface::Temp at `location` moved
	// by the buffer's offset, through the plain blitter of the type's
	// colour scheme (ZRemap off; a Flat type adds BlitterFlags::Flat and
	// a depth adjust of FlatZAdjust with no gradient, any other a
	// gradient of 2). Named by behavior.
	void DrawVoxel(VoxelStruct const & voxel, Matrix3D const * matrix, Point2D const * location,
		RectangleStruct const * bounds, unsigned frame, unsigned flags, int brightness) const;

	// Slot 34 (+0x88).
	// gamemd 0x46B5B0 BulletClass::GetType() const
	ObjectTypeClass * GetType() const override { return Type; }

	// Slot 122 (+0x1E8), BulletClass's own (YRpp GetAnimFrame): the
	// shape frame to draw. A rotating type (NoRotate clear) takes the
	// turret frame (the table at 0x7F4890) of the 32 facings its velocity
	// points to (Math::atan2 of -Y and X, less pi / 2, times -32768 / pi,
	// chopped); a type with AnimLow or AnimHigh shows AnimFrame instead;
	// else 0.
	virtual int GetAnimFrame() const;

	// Slot 10 (+0x28): ObjectClass's part first. Its firer, type, weapon
	// or follow-up animation going away is forgotten. Its target going
	// away: outside scenario setup a target on the ground (slot 21) is
	// replaced by the cell under it, unless that is 0x89DDF0's cell; else
	// the target is dropped. A bullet of a Scalable type removed for good
	// leaves ScalableBullets.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 123 (+0x1EC), BulletClass's own: the object to home on.
	// gamemd 0x46B5A0 BulletClass::SetTarget(AbstractClass *)
	virtual void SetTarget(AbstractClass * target) { Target = target; }

	// Slot 124 (+0x1F0), BulletClass's own (YRpp: MoveTo): the projectile
	// starts its flight at `where` with `velocity`. ObjectClass::Unlimbo
	// puts it there (false ends it, answering false); the velocity, the
	// start, its cell and the target's centre (slot 22 of Target, which is
	// read unchecked) are noted and the projectile leaves the display's
	// layers. An Inviso type is at its target at once: a FlakScatter one
	// first moves the aim by up to [CombatDamage] BallisticScatter x 2 x
	// distance / the weapon's Range leptons in a random direction (two
	// numbers from the scenario's generator); a firestorm wall of another
	// house on the way stops it there (at ground height), otherwise it
	// is placed at the aim with no speed and a zeroed velocity. Then the
	// flight data is set (BulletData::Set from the position to the aim,
	// with the type's Arm, 0 against an aircraft), a homing type (ROT
	// above 0) gets a velocity of length one, and a live projectile joins
	// the display's layers again. True.
	virtual bool MoveTo(CoordStruct const & where, Vector3D<double> const & velocity);

	// Slot 30 (+0x78): Surface for a Flat type, else Air.
	Layer InWhichLayer() const override;
	// Slot 66 (+0x108): the (0x7FFF, 0x7FFF) terminator alone.
	CellStruct * GetFoundationData(bool includeBib) const override;

	// The target is gone: outside scenario setup, a target on the ground
	// is replaced by the cell under it (unless that is the zero cell);
	// otherwise the bullet has no target.
	void LoseTarget();

	// Registers this bullet among the Scalable ones and sets its type's
	// scaled spawn delay from how many there are: SpawnDelay plus a third
	// of those beyond the first five.
	void InitScalable();

	// What the firing code fills a new bullet with (the constructor only
	// links it in): type, target, firer, damage (kept as the bullet's
	// Health), warhead, speed and whether it lights up; the animation
	// starts at frame 0 with the type's rate, the color is the firer's
	// house's for a FirersPalette type (-1 otherwise or without a firer),
	// the damage multiplier is 256 (one), no follow-up animation.
	void Construct(BulletTypeClass * type, AbstractClass * target, TechnoClass * owner, int damage,
		WarheadTypeClass * warhead, int speed, bool bright);

	// (?) Whether the projectile goes off where it is; `*where` is set to
	// its position. Yes when a type SubjectToCliffs or SubjectToWalls
	// meets an obstacle between the start and the aim
	// (TrajectoryHelper::GetObstacle from the start's cell, the aim's cell
	// and the last cell, for the firer's house); when it is four cell
	// levels or more under the ground; for a FlakScatter type below its
	// target's centre and under the ground; for a Level type over a cell
	// that is not water; for an AA type within 128 leptons of a target in
	// the air. Named by behavior.
	bool ShouldExplode(CoordStruct * where);

	// YRpp's: the projectile goes off (Detonate) where it should. Not
	// Inaccurate: within 32 leptons of its target's position a type that
	// is not Airburst goes off there; a warhead without EMEffect on a type
	// that is not Airburst then aims, unless `destroy` or the type is
	// Arcing or homing, at the place its flight was set for (when set);
	// at a flying target (not in the Ground layer) within 128 leptons the
	// target's aim point (slot 41), else at a target within 42 leptons its
	// centre, or the aim point of a building whose type has a
	// TargetCoordOffset. A type that is not Airburst goes off Cluster
	// times while the bullet lives, each after the first at a random
	// place 256 to 511 leptons around the first; an Airburst one once.
	void Explode(bool destroy);

	// YRpp's: the projectile goes off at `coords`. In order:
	//  - a warhead with a ShakeX (or ShakeY) range draws the map's screen
	//    shake from the global generator (0x886B88);
	//  - a weapon with a RadLevel radiates the cell under `coords` (a new
	//    radiation site with the warhead's CellSpread, truncated, or more
	//    on the cell's site);
	//  - one special warhead effect, the first that applies of
	//    MindControl (the firer's capture manager takes the target, with
	//    the target's trigger events 6 and 44 first and the rules'
	//    YuriMindControlSound for the player's side), IvanBomb (the bomb
	//    list plants on the target), ElectricAssault (an infantry firer
	//    overpowers a building target), Parasite, Temporal (a foot target
	//    only in the Ground layer; a unit in a bunker gives way to the
	//    bunker, which the firer then targets), IsLocomotor (see the
	//    body), Airstrike, DirectRocker (a unit target is rocked away
	//    from the firer), BombDisarm, MakesDisguise and NukeMaker;
	//    otherwise the type's ShrapnelWeapon fires (Shrapnel) and the area
	//    takes the damage (MapClass::DamageArea), and a bullet that died of
	//    it stops here;
	//  - the explosion: an Inviso type's lands at a random place up to 32
	//    leptons away; low projectiles (under two cell levels) pick the
	//    animation for the land under them (none on water with a surface
	//    ship hit); Bright lights the ground (FlashbangWarheadAt); a blast
	//    the damage nullified shows the rules' WeaponNullifyAnim instead
	//    and ends there;
	//  - the warhead's debris (MinDebris to MaxDebris - 1 pieces, voxel
	//    DebrisTypes up to their DebrisMaximums, round robin, else
	//    MetallicDebris animations);
	//  - an Airburst type fires its AirburstWeapon at the eight cells
	//    around its cell and its cell, each bullet falling straight down.
	void Detonate(CoordStruct const & coords);

	// YRpp's: the type's ShrapnelWeapon fires at up to ShrapnelCount
	// enemies around the bullet (a negative count takes off how far the
	// target is, in cells), the rest at random cells around it.
	void Shrapnel();

	// YRpp's: a NukePayload bullet is made over the target's cell (the
	// height of this bullet's weapon's DetonationAltitude) and falls.
	void NukeMaker();

	// (?) YRpp's name: the cell takes `amount` radiation: a new radiation
	// site of spread `radius` when it has none, else more on its own.
	static void ApplyRadiationToCell(CellStruct cell, int radius, int amount);

	// (?) The depth adjust DrawVoxel draws a Flat type's voxel body with
	// (0x81AF00, -65 in the executable's data; nothing writes it). Named
	// by behavior.
	static int FlatZAdjust;

	// Every bullet (YRpp: Array, the DynamicVectorClass at 0xA8ED40).
	static DynamicVectorClass<BulletClass *> Array;

	// Every bullet of a Scalable type in flight (YRpp: ScalableBullets,
	// the DynamicVectorClass at 0x89DE18).
	static DynamicVectorClass<BulletClass *> ScalableBullets;

	// Not game functions: the fields in the object image (see
	// AbstractClass::Pack_Image).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	BulletTypeClass * Type = nullptr; // +0xAC
	TechnoClass * Owner = nullptr;    // +0xB0   who fired it
	bool unknown_B4 = false;          // +0xB4   YRpp's name
	BulletData Data;                  // +0xB8
	bool Bright = false;              // +0xE0
	int unknown_E4 = 0;               // +0xE4   YRpp's name (the constructor leaves it)
	Vector3D<double> Velocity{0.0, 0.0, 0.0}; // +0xE8  leptons a frame (YRpp BulletVelocity)
	int unknown_100 = 0;              // +0x100  YRpp's name
	bool unknown_104 = true;          // +0x104  YRpp's name
	bool CourseLock = true;           // +0x105
	int CourseLockCounter = 0;        // +0x108
	AbstractClass * Target = nullptr; // +0x10C
	int Speed = 0;                    // +0x110
	int InheritedColor = -1;          // +0x114  a ColorScheme index, -1 for none
	int unknown_118 = 0;              // +0x118  YRpp's name; the homing frames counted into unknown_120 (up to 60)
	int unknown_11C = 0;              // +0x11C  YRpp's name
	double unknown_120 = 0.0;         // +0x120  YRpp's name; the homing progress toward the target, summed over 60 frames, then decaying by 1/60
	WarheadTypeClass * WH = nullptr;  // +0x128
	unsigned char AnimFrame = 0;       // +0x12C
	unsigned char AnimRateCounter = 0; // +0x12D
	WeaponTypeClass * WeaponType = nullptr; // +0x130
	CoordStruct SourceCoords{};       // +0x134  where the flight started
	CoordStruct TargetCoords{};       // +0x140  the target's centre at that moment
	CellStruct LastMapCoords{-1, -1}; // +0x14C
	int DamageMultiplier = 0;         // +0x150  in 256ths
	AnimClass * NextAnim = nullptr;   // +0x154
	bool SpawnNextAnim = false;       // +0x158
	int Range = 0;                    // +0x15C  YRpp's name (the constructor leaves it)
};
