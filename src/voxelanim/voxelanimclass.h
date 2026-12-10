#pragma once

#include "audio/audiocontroller.h"
#include "bounce/bounceclass.h"
#include "object/objectclass.h"
#include "runtime/vectorclass.h"

class HouseClass;
class ParticleSystemClass;
class VoxelAnimTypeClass;

// A piece of voxel debris tumbling through the air (YRpp
// VoxelAnimClass.h): an ObjectClass (0xAC bytes) and its own data, 0x148
// bytes in all. Field names and offsets from YRpp. The vtable (0x7F6318)
// is ObjectClass's 122 slots with thirteen entries of its own: 3, 5, 6, 8,
// 11, 12, 13, 23, 30, 34, 65, 66 and 69.
//
// Every slot has its body since wave 25a (DrawIt, slot 69): the class is
// concrete, so GameNew makes real pieces (Update since wave 11b, Load,
// slot 5, since wave 24a).
class VoxelAnimClass : public ObjectClass
{
public:
	// Every voxel animation: the DynamicVectorClass<VoxelAnimClass*> at
	// 0x887388. MERGE: defined here by value until tools/initializers.py
	// generates the global (it skipped it while the class did not exist).
	static DynamicVectorClass<VoxelAnimClass *> Array;

	// (?) 0x749F00, no caller: the first animation of Array deleted
	// (slot 8) until Array is empty; a null first entry would loop for
	// ever, as in the executable. Named by behavior.
	static void DeleteAll();

	// The loading path and the tests: nothing but ObjectClass's
	// construction. The executable's argument-free constructor, the one
	// its class factory makes a saved game's animations with, is
	// ConstructNoInit.
	VoxelAnimClass() = default;

	// 0x7498D0, the class factory's constructor (CreateInstance 0x6C1790)
	// run over an object the C++ default constructor made (ObjectClass's
	// part, 0x5F3900, ran there): what the constructor below sets before
	// the type is read, with no type or owner (the bounce parameters
	// zeroed, its angles the identity, +0x100 at -1, no particle system,
	// not dying or invisible, no duration); the animation gets an id and
	// joins Array (a full array that cannot grow leaves it out).
	void ConstructNoInit();

	// A piece of debris of `type` for `owner`, thrown from `coords`. It
	// joins Array and lasts the type's Duration frames.
	// - An ordinary piece is put on the map at `coords` (ObjectClass's
	//   Unlimbo) and starts 10 leptons higher with a random velocity: X
	//   and Y each a whole number in 0 .. 2 MaxXYVel - 1 less MaxXYVel, Z
	//   a whole number in 0 .. MaxZVel - MinZVel plus MinZVel.
	// - A meteor (IsMeteor) falls instead: X and Y drawn the same way,
	//   both negated when X is below -Y, Z the type's MinZVel; its
	//   Duration is shortened by up to 19 frames, and it is put on the
	//   map where it has to start to reach `coords` when the duration
	//   ends: `coords` less Duration times the velocity (chopped).
	// Either way the tumble starts (BounceClass::Initialize) with the
	// type's Elasticity, a gravity of 1.4 (the float), no speed limit and
	// a spin of a whole number in 0 .. MaxAngularVelocity -
	// MinAngularVelocity plus MinAngularVelocity. The type's StartSound
	// plays at `coords` on Audio3 (without one Audio3 stops looping) and
	// Audio4 is ended; a type with an AttachedSystem gets a particle
	// system at `coords`, aimed at the cell there and owned by this
	// object. The random numbers are the scenario's. A range of 0 gives a
	// remainder of 0 (a division fault in the executable).
	VoxelAnimClass(VoxelAnimTypeClass * type, CoordStruct const * coords, HouseClass * owner);

	// The destructor (0x7499F0) and, in the vtable (slot 8, 0x74AB50), its
	// deleting variant. The animation is announced as gone and leaves
	// Array; an attached particle system is told to die (its UnInit, slot
	// 62) and forgotten; while the game runs (Game::IsActive) the object
	// is taken off the map (ObjectClass::Limbo, called directly); the two
	// sounds stop looping and their controllers are destroyed; the object
	// leaves the type listeners (NotifyInvalidType, one entry) and forgets
	// its type; then ObjectClass's destructor.
	~VoxelAnimClass() override;

	// Slot 3 (+0x0C), IPersist: the class id
	// {0E272DC1-9C0F-11D1-B709-00A024DDAFD1}; E_POINTER without `id`.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 5 (+0x14): ObjectClass's part (ObjectClass::Load), whose
	// failure is the answer; then both sound handles made again over the
	// loaded image (AudioController's constructor, nothing stopped) and the
	// type, the attached system and the owner handed to the swizzle
	// manager. ObjectClass's answer, a success as it was.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): AbstractClass's part (Internal_Save) and its answer,
	// nothing else.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Not game functions: ObjectClass's image and the animation's own
	// fields at their offsets (see AbstractClass::Pack_Image). The type,
	// the attached system and the owner travel as their ids, which Load
	// swizzles; of each sound handle, which Load makes again over the
	// image, only the last word (Unused, which it keeps) is taken back.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 11 (+0x2C). 0x74AB20: mov eax, 0x29.
	// gamemd 0x74AB20 VoxelAnimClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::VoxelAnim; }

	// Slot 12 (+0x30): the object's size, 0x148 bytes.
	// gamemd 0x74AB10 VoxelAnimClass::Size() const
	int Size() const override { return 0x148; }

	// Slot 13 (+0x34): ObjectClass's words, then the int at +0x100, the
	// type's id, the attached system's when there is one, the owner
	// house's, TimeToDie, Invisible and Duration. The type's and the
	// house's id are read unchecked (left out when null under
	// VoxelAnimCRCNoTypeOrHouse).
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 23 (+0x5C). The
	// start sound follows the piece (Audio3); one told to die goes
	// (UnInit). Duration counts down; while some is left:
	// - every other frame a TrailerAnim (its height scaled oddly, see the
	//   definition); the tumble moves on (BounceClass::Update); a meteor
	//   gets the frame's gravity back;
	// - on a bounce over water the duration ends; elsewhere a BounceAnim
	//   and Damage (the type's own field is passed, and may be changed)
	//   to every object in the cell within DamageRadius (the X plus Y
	//   distance; Warhead, the distance through AdjustForZ); when the
	//   tumble stops the duration ends;
	// - the piece moves to the tumble's position.
	// At the end, on water lower than the bridge height above the ground
	// the piece splashes (Wake and the first SplashList entry 10 higher,
	// a meteor the last entry 5 higher) and goes; elsewhere an ExpireAnim
	// (with Damage over the area and its flash, both only with one); then
	// a meteor throws SpawnCount..2 SpawnCount pieces of Spawns (two draws
	// of 0..SpawnCount) and a low IsTiberium meteor seeds ore on the eight
	// cells around (radar and screen redrawn), a low IsTiberium piece on
	// its own cell; then it goes.
	void Update() override;

	// Slot 30 (+0x78): always the Air layer (mov eax, 3).
	// gamemd 0x74A960 VoxelAnimClass::InWhichLayer() const
	Layer InWhichLayer() const override { return Layer::Air; }

	// Slot 34 (+0x88): the animation's type.
	ObjectTypeClass * GetType() const override;

	// Slot 65 (+0x104): a voxel animation over a cell the player sees
	// without fog (AltCellFlag::NoFog on the cell under its position) is
	// flagged for a redraw first; then ObjectClass's body, with 0 for the
	// third argument.
	bool DrawIfVisible(RectangleStruct * bounds, bool force, unsigned unknown) override;

	// Slot 66 (+0x108): no foundation at all (xor eax, eax): null, not a
	// terminator list.
	// gamemd 0x74AB40 VoxelAnimClass::GetFoundationData(bool) const
	CellStruct * GetFoundationData(bool includeBib) const override
	{
		(void)includeBib;
		return nullptr;
	}

	// Slot 69 (+0x114; voxelanim/voxelanimdraw.cpp). Under fog of war
	// (ScenarioFlag::FogOfWar) nothing over a fogged spot. The shadow's
	// place is the ground under the piece (GetZPos; the deck of a bridge
	// head when the piece is at least BridgeHeight above it) on the
	// tactical view. Nothing more when Invisible or the type has no voxel
	// body (MainVoxel.VXL; the type is read unchecked). Then the shadow:
	// the type's section (VoxelIndex) outlined through the tumble's
	// matrix (BounceClass::GetDrawingMatrix) and the voxel view, blitted
	// onto DSurface::Temp through UNITx_PAL with flags 0x2001, depth -4
	// less AdjustForZ of the shadow's height, brightness 1000; and the
	// piece, lit from Unsorted::VoxelLightSource, at `location` plus the
	// drawn offset, flags 0x2800 (0x2804 Translucent), depth -2 less
	// AdjustForZ(GetZ()), through the owner's colour scheme's light
	// drawer at the cell's Intensity_Normal (read signed), else an
	// IsTiberium type's TerrainClass::TiberiumPalette at that brightness,
	// else UNITx_PAL at 1000. Both within `bounds`.
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override;

	BounceClass Bounce;                            // +0xB0
	int unknown_int_100 = 0;                       // +0x100 YRpp's name
	VoxelAnimTypeClass * Type = nullptr;           // +0x104
	ParticleSystemClass * AttachedSystem = nullptr; // +0x108
	HouseClass * OwnerHouse = nullptr;             // +0x10C
	bool TimeToDie = false;                        // +0x110 remove on the next update
	AudioController Audio3;                        // +0x114 YRpp's name
	AudioController Audio4;                        // +0x128 YRpp's name
	bool Invisible = false;                        // +0x13C not drawn, but updated
	int Duration = 0;                              // +0x140 counting down to zero
};
