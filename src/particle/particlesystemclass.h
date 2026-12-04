#pragma once

#include "object/objectclass.h"
#include "runtime/vectorclass.h"

class ParticleClass;
class ParticleSystemTypeClass;
class ParticleTypeClass;

// A particle system (smoke, fire, sparks, a railgun's trail; YRpp
// ParticleSystemClass.h): an ObjectClass (0xAC bytes) followed by its
// particles, 0x100 bytes in all. The vtable (0x7EFB9C) is ObjectClass's
// 122 slots with fourteen entries of its own: 3, 5, 6, 8, 10 to 13, 17,
// 23, 30, 34, 62 and 69. Update (slot 23) and DrawIt (slot
// 69) have bodies since wave 11b but stay pure: other ranges' tests
// (w11a_damage_test, w11x_execute_test) reach `new ParticleSystemClass`
// with a null type and count on GameNew answering null for an abstract
// class. Dropping the two `= 0` makes the class concrete once those tests
// expect systems to be made. Field names from YRpp.
class ParticleSystemClass : public ObjectClass
{
public:
	// The tests' doubles: nothing but ObjectClass's construction. The
	// executable's argument-free constructor, the one its class factory
	// makes a saved game's systems with, is ConstructNoInit.
	ParticleSystemClass() = default;

	// 0x62DF20, the class factory's constructor (CreateInstance 0x6C5990)
	// run over an object the C++ default constructor made (ObjectClass's
	// part, 0x5F3900, ran there): no type, the particle list made anew
	// (empty, growing by 10; what it held is forgotten, nothing freed) and
	// cleared (its slot 3), the target coordinates the zero ones at
	// 0xAC4A58, no owner or target, the spawn and life counts 0, not told
	// to die. The system joins Array and, a second time, the object
	// listeners (NotifyInvalidObject; quirk kept, as in the other
	// constructor). SpawnDistanceToOwner and OwnerHouse are not written.
	void ConstructNoInit();

	// A system of `type` at `coords`. SpawnFrames (as a float), Lifetime
	// and SparkSpawnFrames come from the type; the spotlight radius is 29.
	// The system gets a unique id, joins Array and takes `ownerHouse`.
	// - Without a `target` the target coordinates are `targetCoords`; with
	//   one they are the target's (slot 18), lifted by the bridge height
	//   (the int at 0xAC4A8C) when the target is a cell (kind 11) and the
	//   cell under those coordinates has flag 0x100.
	// - With an `owner` the system belongs to it and aims at the owner's
	//   own target when the owner is a techno (at nothing otherwise);
	//   without one it aims at `target`.
	// - It is put on the map at `coords` (ObjectClass::Unlimbo, called
	//   directly), and with an owner remembers where it stands relative to
	//   the owner (SpawnDistanceToOwner).
	// - Last it registers once more with the object listeners
	//   (NotifyInvalidObject, where ObjectClass's constructor listed it
	//   already): quirk kept; the destructor takes that entry out again.
	ParticleSystemClass(ParticleSystemTypeClass * type, CoordStruct const & coords, AbstractClass * target,
		ObjectClass * owner, CoordStruct const & targetCoords, HouseClass * ownerHouse);

	// The destructor (0x62E070) and, in the vtable (slot 8, 0x630230), its
	// deleting variant. The system is announced as gone and taken off the
	// map (ObjectClass::Limbo, called directly). Then, while it lists
	// particles: the first one is deleted (when not null), the entry that
	// is first after that is taken out of DestroyedObjects, and the first
	// entry is dropped from the list. The type is forgotten; the system
	// leaves Array, the type listeners (NotifyInvalidType) and the object
	// listeners (one entry each); then ObjectClass's destructor.
	// Quirk kept: a deleted particle announces itself, on which the system
	// drops it from its list (PointerExpired), so the "first entry" read
	// after the delete is already the next particle, and that one is
	// dropped from the list without being deleted: every second particle
	// survives its system.
	~ParticleSystemClass() override;

	// A new particle of the type's own particle type (HoldsWhat, an index
	// into ParticleTypeClass::Array that is not checked) at `coords`
	// heading for `target`, appended to Particles. Null when the type
	// holds none (-1), without memory, and while ParticleClass cannot be
	// made (see the class comment).
	ParticleClass * SpawnParticle(CoordStruct const * coords, CoordStruct const * target);

	// A new particle of `type` at `coords`, heading for the zero
	// coordinates at 0xAC4A58, appended to Particles. Null as above.
	ParticleClass * SpawnParticle(ParticleTypeClass * type, CoordStruct const * coords);

	// (?) 0x62E5D0: for an index below the particle count, that particle
	// told to die (UnInit, slot 62) and then whatever pointer is at that
	// index afterwards taken out of Particles by value (quirk kept: when
	// UnInit already took the particle out, the next one goes); true. False
	// for an index past the count (a negative index is not checked). No
	// caller in the executable. Named by behavior.
	bool Remove_Particle(int index);

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long GetClassID(ClassID * id) const override;

	// Slot 5 (+0x14): ObjectClass::Load (a failure is answered as it is);
	// the particle vector made anew; Type, Target and Owner swizzled; the
	// count and the particles' addresses read (a failed read is answered
	// as it is), appended, and each entry swizzled. 0.
	// Quirk kept: OwnerHouse (+0xFC) is not swizzled; see Unpack_Image.
	long Load(IStream * stream) override;

	// Slot 6 (+0x18): AbstractClass's part only (Internal_Save, not
	// ObjectClass's Save), then the count and each particle's address;
	// the first failure is answered, else the last write's answer.
	long Save(IStream * stream, int clearDirty) override;

	// Not game functions: the fields at their offsets in the saved image
	// (see AbstractClass::Pack_Image). The particle vector's words are
	// written but never read back: Load makes the vector anew.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 10 (+0x28): `object` has died. ObjectClass's part, then a dead
	// particle leaves Particles, a dead type or target is forgotten, and
	// with a dead owner the system is told to die (TimeToDie).
	void PointerExpired(AbstractClass * object, bool removed) override;

	// gamemd 0x630210 ParticleSystemClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::ParticleSystem; }

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x630200 ParticleSystemClass::Size() const
	int Size() const override { return 0x100; }

	// Slot 13 (+0x34): ObjectClass's words, then every particle's id, the
	// owner's and the target's when there is one, SpawnFrames and
	// Lifetime.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 17 (+0x44): a system told to die (TimeToDie) is dead once its
	// last particle is gone. IsAlive is not asked.
	bool IsDead() const override;

	// Slot 23 (+0x5C): one frame of the system by its type's BehavesLike
	// (smoke, gas, fire, spark, railgun: the five below). Then Lifetime
	// counts down and at 0 the system is told to die (UnInit, slot 62); a
	// live system told to die whose particles are all gone leaves the map
	// (Limbo, slot 53), is no longer alive and goes on DestroyedObjects.
	void Update() override = 0; // pure with a body (see the class comment)

	// (?) Smoke systems. With an owner that is an object other than a
	// building the system follows it (the owner's coordinates plus
	// SpawnDistanceToOwner). Every particle takes its frame (front to
	// back); then, back to front, a finished particle whose type names a
	// NextParticle leaves two of them, each up to Radius / 8 leptons
	// (and at least that far) to either side, with its Speed and
	// Translucency (25 more unless a draw by 6 has no remainder), and is
	// UnInit; the others move. While the system lives and is not told to
	// die it spawns every SpawnFrames frames (as a whole number), unless
	// its owner is a foot in a tunnel (TubeIndex 0 or more): a particle of
	// the type's own up to SpawnRadius leptons off and 10 up, heading for
	// TargetCoords, 25 more translucent while SpawnFrames is past the
	// SpawnTranslucencyCutoff, slowed by 0.35 per frame of SpawnFrames
	// over the type's (no slower than 2). SpawnFrames then grows by the
	// type's Slowdown; past SpawnCutoff the system is told to die.
	void UpdateSmoke();

	// (?) Gas systems: every particle takes its frame (back to front);
	// then, back to front, a finished particle whose type names a
	// NextParticle leaves one of them at its place plus the type's
	// NextParticleOffset, with its Speed and Velocity, and is UnInit; the
	// others move.
	void UpdateGas();

	// (?) Fire systems: every particle takes its frame and moves; the
	// finished ones are UnInit. Without an owner that is a techno, or with
	// a dead one, the system is told to die. While the owner turns its
	// PrimaryFacing toward a target, the system follows the muzzle (the
	// owner's FLH of weapon 0) and TargetCoords swings around the owner
	// at the target's distance. Not told to die, the system spawns every
	// SpawnFrames frames, or every third frame after such a swing: a
	// particle from one lepton above the system toward TargetCoords moved
	// sideways (by the eight-way direction toward it) by a wobble (the
	// wave tables' 0.125 sine at frame % 500, times 4 / 3, or times 4
	// within 200 leptons of the target), slotted among the last four
	// (SpawnParticleAmong).
	void UpdateFire();

	// (?) Spark systems. While SparkSpawnFrames lasts: on its last frame,
	// or when a draw is at most SpawnSparkPercentage, a burst of
	// ParticleCap / 2 plus a draw below that many sparks starts at the
	// system, each heading a random way (the particle type's X and Y
	// Velocity, MinZVelocity plus up to ZVelocityRange) bent by one
	// random offset of the burst (unknown_bool_F9) or by the type's
	// SpawnDirection, made a unit vector and scaled back to its length;
	// at detail level 2 the first burst with a LightSize and no
	// OneFrameLight lights a spotlight. SparkSpawnFrames counts down; at 0
	// the system is told to die. The spotlight radius then shrinks by 3
	// (to 17) on a draw below 0.3, or grows by 3 (to 41) below 0.6. Last
	// every particle takes its frame and the finished ones are UnInit.
	void UpdateSpark();

	// (?) Railgun systems. Once, while it has no particles and is not told
	// to die: the beam from the system to TargetCoords is filled with
	// ParticlesPerCoord particles per lepton on a spiral (SpiralRadius,
	// SpiralDeltaPerCoord) around it, each jittered by the three
	// perturbation coefficients, with a laser drawn along it when the
	// type says Laser; then the system is told to die. Every frame every
	// particle takes its frame and the finished ones are UnInit.
	void UpdateRailgun();

	// (?) A new particle of the type's own particle type at `coords`
	// heading for `target`, appended to Particles and then moved to a
	// random place among the last `spread` entries (fewer when there are
	// fewer). Null when the type holds none or without memory; also null,
	// with the particle made but not listed, for a `spread` of 0 or less.
	// Named by behavior.
	ParticleClass * SpawnParticleAmong(CoordStruct const * coords, CoordStruct const * target, int spread);

	// Slot 30 (+0x78): always the ground layer.
	// gamemd 0x62FE80 ParticleSystemClass::InWhichLayer() const
	Layer InWhichLayer() const override { return Layer::Ground; }

	// Slot 34 (+0x88): the system's type.
	ObjectTypeClass * GetType() const override;

	// Slot 62 (+0xF8): the system is only told to die; it goes when its
	// particles are gone (IsDead). Nothing of ObjectClass::UnInit happens:
	// no pointer is announced, the object stays where it is.
	void UnInit() override;

	// (?) Every particle, from the last, told it is gone (its slot 62),
	// then the entry at its index (re-read: the particle may have taken
	// itself out) looked for and removed. Named by behavior;
	// ScenarioClass::Clear_Scenario calls it on the scenario's particle
	// system before deleting it.
	void UnInit_All_Particles();

	// (?) Lifetime (+0xEC) set to the frames given. Named by behavior;
	// BuildingClass::UpdateRefinerySmokeSystems gives each smoke system it
	// makes the type's RefinerySmokeFrames this way.
	// gamemd 0x6301F0 ParticleSystemClass::Set_Lifetime(int frames) (?)
	void Set_Lifetime(int frames) { Lifetime = frames; }

	// Slot 69 (+0x114): only the light of a OneFrameLight type with a
	// LightSize, while there are particles: a spotlight at the system,
	// sized LightSize times the share of ParticleCap that is out (between
	// 0.4 and 1), moving within SpotlightRadius, drawn and deleted again.
	// The particles draw themselves.
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override = 0; // pure with a body

	// Every particle system (YRpp ParticleSystemClass::Array, 0xA80208):
	// the generated ParticleSystemClass_Array of game/initialvalues.h.
	static DynamicVectorClass<ParticleSystemClass *> & Array;

	ParticleSystemTypeClass * Type = nullptr;        // +0xAC
	CoordStruct SpawnDistanceToOwner{};              // +0xB0  where the system stands, relative to its owner
	DynamicVectorClass<ParticleClass *> Particles;   // +0xBC
	CoordStruct TargetCoords{};                      // +0xD4
	ObjectClass * Owner = nullptr;                   // +0xE0  what the system belongs to; it dies with it
	AbstractClass * Target = nullptr;                // +0xE4  YRpp: a cell or a techno
	// The type's SpawnFrames as a float (the constructor converts it; the
	// checksum takes it through the float overload).
	float SpawnFrames = 0.0f;                        // +0xE8
	int Lifetime = 0;                                // +0xEC  from the type (YRpp)
	int SparkSpawnFrames = 0;                        // +0xF0  from the type (YRpp)
	int SpotlightRadius = 0;                         // +0xF4  29 from the constructor
	bool TimeToDie = false;                          // +0xF8  set by UnInit, and when the owner expires
	bool unknown_bool_F9 = false;                    // +0xF9  YRpp's name
	HouseClass * OwnerHouse = nullptr;               // +0xFC
};
