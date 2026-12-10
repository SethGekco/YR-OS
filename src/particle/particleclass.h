#pragma once

#include "core/basicstructures.h"
#include "object/objectclass.h"
#include "particle/particletypeclass.h"
#include "runtime/vectorclass.h"

struct IStream;

class ConvertClass;
class ParticleSystemClass;
// (ParticleTypeClass is defined in particle/particletypeclass.h, included above.)

// One particle of a particle system (YRpp ParticleClass.h): an ObjectClass
// (0xAC bytes) and its own data, 0x138 bytes in all. A minimal
// declaration: what ParticleSystemClass's converted slots need (the class
// as an object with an id) and the class's small slots. The vtable
// (0x7EF954) is ObjectClass's 122 slots and one more, with twelve entries
// of its own: 3, 5, 6, 8, 11, 12, 30, 34, 66, 69, 73 and 122.
//
// Load (src/particle/particleload.cpp) and Save are converted. DrawIt and the class's own slot 122 have bodies
// since wave 11b, so the class is concrete and GameNew
// (runtime/gamenew.h) makes particles. Field names from YRpp where it has
// them; the rest by what the constructor stores.
class ParticleClass : public ObjectClass
{
public:
	// Slot 6 (+0x18): AbstractClass's part (Internal_Save) and its answer;
	// the byte at +0x130 is set afterwards, whatever the answer.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 5 (+0x14): ObjectClass's Load (a failure is answered as it
	// is); the type and the particle system are swizzled. 0.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Not game functions: the fields at their offsets in the saved image
	// (see AbstractClass::Pack_Image).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Every particle (0xA83DC8): the generated vector of
	// game/initialvalues.h, which the name list calls
	// VeinholeMonsterClass_IsCurrentPosAffected (the name looks wrong; the
	// constructor and destructor here are what use it).
	static DynamicVectorClass<ParticleClass *> & Array;

	// YRpp FileSystem::ANIM_PAL (0x87F6C0): the palette DrawIt draws
	// shapes through, made from ANIM.PAL by the start-up (Game::Init_Game);
	// null until then. MERGE: belongs with a FileSystem header beside
	// WWMouseClass::MousePalette (0x87F6C8).
	static ConvertClass * AnimPalette;

	// The tests' doubles: nothing but ObjectClass's construction. The
	// executable's argument-free constructor, the one its class factory
	// makes a saved game's particles with, is ConstructNoInit.
	ParticleClass() = default;

	// 0x62BB20, the class factory's constructor (CreateInstance 0x6C5690)
	// run over an object the C++ default constructor made (ObjectClass's
	// part, 0x5F3900, ran there): no type or system, black, no colour
	// entry or blend, no velocity, the drift (0, 0, -1), no speed, the
	// three coordinates the zero ones at 0xAC49D8, no direction or
	// position, the state bytes 0; the particle joins Array. RemainingEC
	// and RemainingDC are not written.
	void ConstructNoInit();

	// A particle of `type` at `coords`, heading for `target`, in `system`.
	// - Speed is the type's Velocity; a Smoke type (BehavesLike 1) adds -1,
	//   0 or 1 drawn from the scenario's generator (a draw's remainder by 2,
	//   sign kept).
	// - RemainingDC is the type's MaxDC; RemainingEC the type's MaxEC plus
	//   the absolute remainder of a draw by MaxEC, or by 10 for a Railgun
	//   type (BehavesLike 4), both as 16-bit numbers.
	// - The particle stands at `coords`, lifted to the ground's height
	//   there when below it (MapClass::GetZPos, asked twice).
	// - Direction is the vector from `coords` to `target` made a unit
	//   vector (left as it is when its length is 0); Position is `coords`
	//   as floats.
	// - For a Normalized type StateAIAdvance becomes the number of frames
	//   per state on the way: the smaller of |dx| / |Direction.X * Speed|
	//   and |dy| / |Direction.Y * Speed| (each only when the divisor,
	//   truncated to a whole number, is above 0.000001; 9999 when neither
	//   is), divided by FinalDamageState + 1, plus 1, truncated to a byte.
	// - With a colour list the colour is its first entry, or, when either
	//   start colour is not black, a blend of the two start colours by a
	//   drawn fraction.
	// - The particle gets a unique id, joins Array and is put on the map
	//   (ObjectClass::Unlimbo, called directly).
	// The original divides by a MaxEC of 0 (a fault); the remainder is 0
	// here then.
	ParticleClass(ParticleTypeClass * type, CoordStruct const * coords, CoordStruct const * target,
		ParticleSystemClass * system);

	// Slot 8 (+0x20), the deleting destructor with the body inline: the
	// particle is taken off the map (ObjectClass::Limbo, called directly)
	// and announced as gone, forgets its type and leaves Array; then
	// ObjectClass's destructor.
	~ParticleClass() override;

	// Slot 3 (+0x0C), IPersist: the class id
	// {0E272DCC-9C0F-11D1-B709-00A024DDAFD1}; E_POINTER without `id`.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 11 (+0x2C). 0x62D980: mov eax, 0x16.
	// gamemd 0x62D980 ParticleClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Particle; }

	// Slot 12 (+0x30): the object's size, 0x138 bytes.
	// gamemd 0x62D970 ParticleClass::Size() const
	int Size() const override { return 0x138; }

	// Slot 30 (+0x78): always the Air layer (mov eax, 3).
	// gamemd 0x62D770 ParticleClass::InWhichLayer() const
	Layer InWhichLayer() const override { return Layer::Air; }

	// Slot 34 (+0x88): the particle's type.
	// gamemd 0x62D990 ParticleClass::GetType() const
	ObjectTypeClass * GetType() const override { return Type; }

	// Slot 66 (+0x108): a one-entry list holding only the (0x7FFF, 0x7FFF)
	// terminator (a static of the executable at 0xAC49D0, made on the
	// first call): a particle covers no cell.
	CellStruct * GetFoundationData(bool includeBib) const override;

	// Slot 69 (+0x114): draws the particle.
	// - Nothing while the frame rate (FPSCounter::CurrentFrameRate) is
	//   below Detail::GetMinFrameRate() for a type without Damage, at
	//   detail level 0 for a Smoke or Spark type (BehavesLike 1 or 3), or
	//   at a fogged position (MapClass::IsLocationFogged) when the
	//   scenario's SpecialFlags have 0x1000, there is a window (hWnd) and
	//   it is not ArmageddonMode.
	// - A Spark or Railgun type (BehavesLike 3 or 4) is one pixel: the
	//   particle's own Location on the screen (TacticalClass::
	//   CoordsToClient, Y moved down by DSurface::ViewBounds.Y), inside
	//   `bounds`, where the alpha buffer's word is not 0 and the depth
	//   ((ZBuffer's +0x24 + Bounds.Y - y) & 0xFFFF, less AdjustForZ of the
	//   height and 50) is below the depth buffer's word. Its colour blends
	//   the colour (ColorIndex 0: Color, else the type's list entry) with
	//   the next list entry by ColorFactor, each component truncated;
	//   below an alpha of 127 each is scaled by alpha / 128 (shift by 7).
	//   The pixel packs them with the Drawing shifts and goes to
	//   DSurface::Temp's SetPixel. `location` is not read on that path.
	// - Others draw frame vt_entry_1E8() of the shape (slot 27, GetImage;
	//   nothing without one) at `location` through FileSystem::ANIM_PAL
	//   onto DSurface::Temp (CC_Draw_Shape) with the flags 0x2E00 (at
	//   detail level 2 a Translucency of 25 adds 2, 50 adds 4, 75 or more
	//   adds 6), the depth -15 - AdjustForZ(GetZ()), gradient 2 and
	//   brightness 1000.
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override;

	// Slot 73 (+0x124): ObjectClass's Mark, its answer normalized to a
	// bool.
	bool Mark(MarkType mark) override;

	// Slot 122 (+0x1E8), the class's own, YRpp vt_entry_1E8: the shape
	// frame DrawIt draws. StartStateAI (signed) for Gas and Smoke types
	// (BehavesLike 0, 1); for a Fire type (2) it is moved by the type's
	// EndStateAI (signed) times the screen direction from StartCoords to
	// TargetCoords (ScreenDirection8 of the two CoordsToClient points):
	// up or down 0 times, the diagonals 1 (up-right, down-left) or 3
	// (down-right, up-left) times, sideways 2 times. 0 for other types.
	virtual int vt_entry_1E8();

	// (?) One frame of the particle's own behaviour, by its type's
	// BehavesLike (gas, smoke, fire, spark, railgun: the five below);
	// then RemainingEC counts down, and at 0 the particle is done
	// (unknown_131). Its system calls this every frame. Named by
	// behavior; the five are __thiscall functions of no arguments.
	void UpdateBehavior();

	// (?) Gas (BehavesLike 0). On even frames: one draw in eight nudges
	// Velocity X or Y by -1, 0 or 1 (kept within -2..2); Drift becomes
	// (0, 0, -2) less Rules Gravity, and the position plus Drift is
	// tested against the ground and bridges (see the file): a hit clamps
	// the height and turns Drift through the cell's ramp (into the ramp's
	// frame, Z mirrored, back). Velocity.Z then sinks by 1 (to -5 at
	// most) while GetHeight() is above 5, else stops at 0 from below.
	// Every frame: RemainingDC counts down; at 0 with a damaging type it
	// starts over at MaxDC and every live object with health in the
	// particle's cell takes the type's Damage with its Warhead, at the
	// distance AdjustForZ(|dx| + |dy|), from the system's OwnerHouse.
	// Last the state advances (see UpdateSmoke) and at EndStateAI the
	// particle is done (DeleteOnStateLimit) or starts again at 0.
	void UpdateGas();

	// (?) Smoke (BehavesLike 1). On odd frames: one draw in four nudges
	// Velocity X or Y by -1, 0 or 1 (kept within -5..5), and Velocity.Z
	// becomes 0. Below EndStateAI the state advances when the id plus
	// (MaxEC - RemainingEC) is a multiple of the type's StateAIAdvance
	// plus the id's low bit; reaching EndStateAI with DeleteOnStateLimit
	// ends the particle. Above a Speed of 3 the type's Deacc is taken off.
	void UpdateSmoke();

	// (?) Fire (BehavesLike 2). Without Speed left the particle is done.
	// Otherwise unknown_coords_100 becomes Direction times Speed, each
	// scaled by 1 + (draw % 10 - 5) * 0.02. Below EndStateAI the state
	// advances as for smoke but by the particle's own StateAIAdvance, and
	// reaching Translucent25State / Translucent50State sets Translucency
	// 25 / 50; reaching EndStateAI with DeleteOnStateLimit ends it. Speed
	// loses Deacc; RemainingDC counts down, and at 0 with a damaging type
	// whose FinalDamageState is not passed it starts over at MaxDC and
	// every live object with health in the cell (on the bridge when the
	// particle is at bridge height or above), except the system's owner,
	// takes the Damage at a tenth of the distance from the particle.
	void UpdateFire();

	// (?) Spark (BehavesLike 3): falls by Rules Gravity (Direction.Z
	// loses it; the step uses Direction with Z less Gravity once more) and
	// moves to the new place; a hit on the ground, a building top or a
	// bridge clamps the height and ends the particle (the bounced
	// direction the original works out is never stored). The colour then
	// advances (see UpdateRailgun).
	void UpdateSpark();

	// (?) Railgun (BehavesLike 4): Position moves by Direction times
	// Speed, Speed takes a random step of up to +-0.05, and the particle
	// stands at Position. The colour advances: ColorFactor grows by the
	// type's ColorSpeed plus up to 0.05 at random; past 1 the next list
	// entry begins (ColorIndex + 1, factor 0) while one is left beyond
	// it, else the factor stays at 1.
	void UpdateRailgun();

	// (?) Moves the particle by its type: gas (MoveGas), smoke
	// (MoveSmoke), fire (by unknown_coords_100 while it has Speed; rising
	// ground under the new place ends it and sets unknown_12D). Others do
	// not move here. Named by behavior.
	void Move();

	// (?) Gas: the wind (Rules WindDirection, every 10 / WindEffect frames,
	// two leptons), then on odd frames Drift X and Y, a sink of up to two
	// leptons toward five above the ground, Velocity, and no lower than
	// five above the ground.
	void MoveGas();

	// (?) Smoke: the wind times WindEffect, the Speed as height, and
	// Velocity. Under a bridge, smoke that would come within 2.5 levels
	// below the deck ends instead of moving.
	void MoveSmoke();

	// (?) Fire (0x62D510, in line in Move): by unknown_coords_100 while it
	// has Speed; ground under the new place higher than under the old one
	// sets unknown_12D and unknown_131 (it still moves). Named by
	// behavior.
	void MoveFire();

	ParticleTypeClass * Type = nullptr;      // +0xAC
	ColorStruct Color{};                     // +0xB0  (?) YRpp unknown_B0..B2: the colour picked by the constructor
	int ColorIndex = 0;                      // +0xB4  (?) YRpp unknown_B4: the type's color list entry DrawIt blends from (0: Color)
	double ColorFactor = 0.0;                // +0xB8  (?) YRpp unknown_B8/BC: how far toward the next entry (a double, fldl)
	CoordStruct Velocity{};                  // +0xC0  YRpp's name; the constructor zeroes it
	// (?) YRpp unknown_CC and unknown_double_D0: three floats (the code
	// reads them with flds). The constructor stores (0, 0, -1); a gas
	// particle resets them every second frame and MoveGas adds X and Y.
	float Drift[3] = {};                     // +0xCC
	int unknown_D8 = 0;                      // +0xD8
	int unknown_DC = 0;                      // +0xDC
	int unknown_E0 = 0;                      // +0xE0
	float Speed = 0.0f;                      // +0xE4
	CoordStruct TargetCoords{};              // +0xE8  (?) YRpp unknown_coords_E8: the constructor's `target`
	CoordStruct StartCoords{};               // +0xF4  (?) YRpp unknown_coords_F4: the constructor's `coords`
	CoordStruct unknown_coords_100{};        // +0x100 the zero coordinates at 0xAC49D8
	float Direction[3] = {};                 // +0x10C (?) YRpp unknown_vector3d_10C: unit vector toward the target
	float Position[3] = {};                  // +0x118 (?) YRpp unknown_vector3d_118: `coords` as floats
	ParticleSystemClass * ParticleSystem = nullptr; // +0x124
	short RemainingEC = 0;                   // +0x128
	short RemainingDC = 0;                   // +0x12A
	unsigned char StateAIAdvance = 0;        // +0x12C
	unsigned char unknown_12D = 0;           // +0x12D (?) set with unknown_131 when a fire particle meets rising ground
	unsigned char StartStateAI = 0;          // +0x12E
	unsigned char Translucency = 0;          // +0x12F
	unsigned char unknown_130 = 0;           // +0x130
	unsigned char unknown_131 = 0;           // +0x131 (?) the particle is done: its system UnInits it
};

// (?) Half the sum of the absolute X and Y of `point` (sar by one of the
// sum): 0x62D780, a __thiscall on a pair of ints between ParticleClass's
// members, no caller in the executable. Named by behavior.
int Half_Manhattan(Point2D const & point);
