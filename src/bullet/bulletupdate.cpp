#include "bullet/bulletclass.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletmath.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/matrix3d.h"
#include "graphics/matrix3dmath.h"
#include "house/houseclass.h"
#include "library/alpha2.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/gamma1.h"
#include "library/gamma10.h"
#include "library/gamma11.h"
#include "library/gamma2.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "object/pointerexpirednotification.h"
#include "radar/radareventclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/homingstep.h"
#include "runtime/math.h"
#include "runtime/structures.h"
#include "super/nukeflash.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

namespace {

// What one frame of the flight decides, the executable's stack words: the
// position reached (+0x24), whether the projectile goes off (+0x18),
// whether it came down in its target's cell (+0x1F), and the step's state
// (+0x20: 1 decided, 2 off the map).
struct Step
{
	CoordStruct Coord{};
	bool Explode = false;
	bool AtTarget = false;
	int State = 0;
};

// The x87 tests the flight makes (fcomp, then the status word): C0 means
// "below" and C3 "equal", and an unordered pair sets both.
bool Below(double value, double limit)
{
	return !(value >= limit);
}

bool NotAbove(double value, double limit)
{
	return !(value > limit);
}

// The zero position at 0x89DE30: no target.
bool IsZero(CoordStruct const & coord)
{
	return coord.X == InitialValues::g_89de30 && coord.Y == InitialValues::g_89de34
		&& coord.Z == InitialValues::g_89de38;
}

// The cell of a lepton position: each coordinate divided by 256 toward
// zero (cdq, and 0xFF, add, sar 8).
CellStruct CellOf(CoordStruct const & coord)
{
	return CellStruct{static_cast<short>(coord.X / 256), static_cast<short>(coord.Y / 256)};
}

bool IsBridgeHead(CellClass const * cell)
{
	return (cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0; // +0x140
}

// The cell under a lepton position on the global map (0x87F7E8,
// MapClass::GetTargetCell, 0x565730).
CellClass * CellUnder(CoordStruct const & coord)
{
	return MapClass::Instance.GetTargetCell(Point2D{coord.X, coord.Y});
}

// The flight of a homing type (ROT above 0), 0x4668D9..0x4670BE.
void FlyHoming(BulletClass & bullet, Step & step)
{
	Vector3D<double> & velocity = bullet.Velocity; // +0xE8
	int const speed = bullet.Speed;                // +0x110
	double length = Math::sqrt(BulletMath::SumOfSquares(velocity.X, velocity.Y, velocity.Z));

	// The course lock ends after CourseLockDuration frames; without one,
	// at a Speed of 40 or more or once the speed is within half a lepton
	// of it.
	int const lockFrames = bullet.Type->CourseLockDuration; // +0x2E0
	if (lockFrames == 0) {
		if (bullet.Speed >= 40 || NotAbove(static_cast<double>(speed), FPU::Chop_Add(length, 0.5))) {
			bullet.CourseLock = false; // +0x105
		}
	} else if (bullet.CourseLockCounter < lockFrames) { // +0x108
		++bullet.CourseLockCounter;
		if (bullet.CourseLockCounter >= bullet.Type->CourseLockDuration) {
			bullet.CourseLock = false;
		}
	}

	// The speed moves toward Speed by Acceleration (+0x2D0): up to it at
	// once, down by half of it; one every other frame while locked
	// without a lock duration.
	int acceleration = bullet.Type->Acceleration;
	if (bullet.CourseLock && bullet.Type->CourseLockDuration == 0) {
		acceleration = Unsorted::CurrentFrame % 2 == 0 ? 1 : 0; // 0xA8ED84
	}
	double const wanted = static_cast<double>(speed);
	if (Below(length, wanted)) {
		double const faster = FPU::Chop_Add(static_cast<double>(acceleration), length);
		length = Below(faster, wanted) ? faster : wanted;
		BulletMath::Rescale(velocity, length);
	} else if (!NotAbove(length, wanted)) {
		int const half = acceleration / 2;
		length = FPU::Chop_Subtract(length, static_cast<double>(half));
		if (NotAbove(length, 0.0)) {
			length = 0.0;
		}
		BulletMath::Rescale(velocity, length);
	}

	// The velocity the homing step turns (a copy on the stack).
	Vector3D<double> flight = velocity;

	// The aim: the target's centre (slot 22), or the aim point of an
	// object (slot 41); the zero position without a target.
	CoordStruct buffer;
	CoordStruct aim{InitialValues::g_89de30, InitialValues::g_89de34, InitialValues::g_89de38};
	if (bullet.Target != nullptr) {
		aim = *bullet.Target->GetCenterCoords(&buffer);
	}
	if (bullet.Target != nullptr
		&& (bullet.Target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Object)) != 0) { // +0x14
		aim = *static_cast<ObjectClass *>(bullet.Target)->GetTargetCoords(&buffer);
	}

	// The turn: ROT (+0x2DC) times 1 + MissileROTVar (+0x598) + sin of a
	// fifteen-frame cycle (from the bullet's id) times MissileROTVar;
	// half again within 256 leptons of the aim. The rules are those at
	// 0x8871E0; the ids is the IRTTITypeInfo one (Fetch_ID).
	double const variance = RulesClass::Instance->MissileROTVar;
	int const phase = (bullet.Fetch_ID() + Unsorted::CurrentFrame) % 15;
	// 1/15 (0x7E48F8) and 2 pi (0x7E3CC0).
	double const angle = FPU::Chop_Multiply(FPU::Chop_Multiply(static_cast<double>(phase), 0x1.1111111111111p-4),
		0x1.921fb54442d18p+2);
	double const factor = FPU::Chop_Add(FPU::Chop_Multiply(Math::sin(angle), variance), FPU::Chop_Add(variance, 1.0));
	int const rot = FPU::Ftol(FPU::Chop_Multiply(factor, static_cast<double>(bullet.Type->ROT)));
	int turnRate = rot;
	CoordStruct here;
	bullet.GetCoords(&here); // slot 18
	if (BulletMath::Distance(here.Y - aim.Y, here.Z - aim.Z, here.X - aim.X) < 0x100) {
		turnRate = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(rot), 1.5));
	}

	CoordStruct const before = step.Coord;
	bool const atAircraft = bullet.Target != nullptr && bullet.Target->WhatAmI() == AbstractType::Aircraft; // slot 11
	// The turn goes as the high byte of a direction word, none while the
	// course is locked; the word's other half keeps what the stack held
	// there (the high half of the unscaled turn).
	DirStruct turn;
	turn.Raw = bullet.CourseLock ? 0 : static_cast<unsigned short>((turnRate & 0xFF) << 8);
	turn.Padding = static_cast<unsigned short>(static_cast<unsigned>(rot) >> 16);
	BulletTypeClass const * const type = bullet.Type;
	int const reach = HomingFlightStep(&step.Coord, &flight, &aim, &turn, atAircraft, type->Airburst, type->VeryHigh,
		type->Level); // 0x5B20F0
	CellClass * const cell = CellUnder(step.Coord);
	velocity = flight;

	// Slower than twice the step's answer, or on the ground: it goes off,
	// over the aim when still in the air (not for an Airburst type).
	double const halfSpeed = FPU::Chop_Multiply(
		Math::sqrt(BulletMath::SumOfSquares(velocity.X, velocity.Y, velocity.Z)), 0.5);
	if (!Below(halfSpeed, static_cast<double>(reach)) || bullet.GetHeight() <= 0) { // slot 114
		step.Explode = true;
		step.State = 1;
		if (bullet.GetHeight() > 0 && !bullet.Type->Airburst && !IsZero(aim)) {
			step.Coord = aim;
		}
	}
	// No target, at MissileSafetyAltitude (+0x5A0) or higher: it goes off.
	if (IsZero(aim) && bullet.GetHeight() >= RulesClass::Instance->MissileSafetyAltitude) {
		step.Explode = true;
		step.State = 1;
	}

	// How much nearer the aim this frame brought it. Once the course is
	// free, 60 frames are summed (unknown_118 counts them); then the sum
	// decays by 1/60 a frame (0.98333, 0x7E48F8) and a sum from 0 below 60
	// sets it off (not an Airburst or VeryHigh type).
	int const was = BulletMath::Distance(before.Z - aim.Z, before.Y - aim.Y, before.X - aim.X);
	int const now = BulletMath::Distance(step.Coord.Z - aim.Z, step.Coord.Y - aim.Y, step.Coord.X - aim.X);
	int const progress = was - now;
	if (!bullet.CourseLock) {
		if (bullet.unknown_118 < 60) { // +0x118
			++bullet.unknown_118;
			bullet.unknown_120 = FPU::Chop_Add(static_cast<double>(progress), bullet.unknown_120); // +0x120
		} else {
			double const sum = FPU::Chop_Add(FPU::Chop_Multiply(bullet.unknown_120, 0x1.f777777777777p-1),
				static_cast<double>(progress));
			bullet.unknown_120 = sum;
			if (!Below(sum, 0.0) && Below(sum, 60.0) && !bullet.Type->Airburst && !bullet.Type->VeryHigh) {
				step.Explode = true;
				step.State = 1;
				return;
			}
		}
	}
	if (step.State != 0) {
		return;
	}

	// Through a bridge deck (BridgeHeight over the ground, the copy at
	// 0x89DE64) where either cell is a bridge head: it goes off on it.
	if (IsBridgeHead(cell) || IsBridgeHead(CellUnder(before))) {
		int const deck = MapClass::Instance.GetZPos(step.Coord) + InitialValues::g_89de64; // 0x578080
		if ((step.Coord.Z > deck && before.Z < deck) || (step.Coord.Z < deck && before.Z > deck)) {
			step.State = 1;
			step.Coord.Z = deck;
			step.Explode = true;
		}
	}
}

// The end of a flight that does not home, 0x4677D3..0x467B75: the
// target's cell, a techno met, the map's edge, too slow.
void FinishStraight(BulletClass & bullet, Step & step, Vector3D<double> const & flight)
{
	// Low (under two cell levels, the copy at 0x89DE70) in the target's
	// cell or on the building there: it goes off. Not a Vertical type.
	int const low = 2 * InitialValues::g_89de70;
	CellStruct const at = CellOf(step.Coord);
	CellStruct const goal = CellOf(bullet.TargetCoords); // +0x140
	bool reached = at.X == goal.X && at.Y == goal.Y && !bullet.Type->Vertical && bullet.GetHeight() < low;
	if (!reached) {
		CellClass * const cellAt = MapClass::Instance.GetCellAt(at); // 0x5657A0
		CellClass * const cellGoal = MapClass::Instance.GetCellAt(goal);
		ObjectClass * const building = cellAt->GetBuilding(); // 0x47C520
		ObjectClass * const goalBuilding = cellGoal->GetBuilding();
		reached = building != nullptr && !bullet.Type->Vertical && building == goalBuilding && bullet.GetHeight() < low;
	}
	if (reached) {
		step.State = 1;
		step.Explode = true;
		step.AtTarget = true;
		return;
	}

	// The techno nearest the cell's corner, unless it is the firer or an
	// ally of its house, within 128 leptons: it goes off, at the techno's
	// position unless the type is Inaccurate.
	Point2D const corner{0, 0};
	ObjectClass * const techno = CellUnder(step.Coord)->FindTechnoNearestTo(corner, false, nullptr); // 0x47C3D0
	TechnoClass * const owner = bullet.Owner; // +0xB0
	bool const isOwner = owner != nullptr && techno == owner;
	bool const friendly = techno != nullptr && owner != nullptr && owner->Owner->IsAlliedWith(techno); // +0x21C; 0x4F9A90
	bool close = false;
	if (techno != nullptr) {
		CoordStruct const & there = techno->Location; // +0x9C
		close = BulletMath::Distance(step.Coord.X - there.X, step.Coord.Z - there.Z, step.Coord.Y - there.Y) < 0x80;
	}
	if (!isOwner && !friendly && close) {
		step.State = 1;
		step.Explode = true;
		if (!bullet.Type->Inaccurate) { // +0x2A2
			step.Coord = techno->Location;
		}
		return;
	}

	// Off the map: it goes off where it was and is removed.
	if (!MapClass::Instance.CoordinatesLegal(step.Coord)) { // 0x568350
		step.State = 2;
		step.Explode = true;
		step.Coord = bullet.Location;
		return;
	}

	if (!bullet.Type->Vertical) {
		bullet.Velocity = flight;
	}
	// Under 10 leptons a frame and under 10 leptons high: it goes off.
	Vector3D<double> const & velocity = bullet.Velocity;
	if (Below(Math::sqrt(BulletMath::SumOfSquares(velocity.X, velocity.Y, velocity.Z)), 10.0)
		&& bullet.GetHeight() < 10) {
		step.State = 1;
		step.Explode = true;
	}
}

// The flight of a type that does not home (ROT 0 or less),
// 0x4670C3..0x4677CF, then FinishStraight.
void FlyStraight(BulletClass & bullet, Step & step)
{
	Vector3D<double> & velocity = bullet.Velocity; // +0xE8
	Vector3D<double> flight = velocity;            // a copy on the stack (+0x90)
	// Slower than 8 leptons a frame: noted (the state is not read again on
	// this path).
	if (Below(Math::sqrt(BulletMath::SumOfSquares(velocity.Y, velocity.X, velocity.Z)), 8.0)) {
		step.State = 1;
	}
	Vector3D<double> position{static_cast<double>(step.Coord.X), static_cast<double>(step.Coord.Y),
		static_cast<double>(step.Coord.Z)};
	double gravity = static_cast<double>(RulesClass::Instance->Gravity); // +0x16B8
	if (bullet.Type->Floater) {                                           // +0x295
		gravity = Game::GetFloaterGravity();                              // 0x48ACF0
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta3 [Projectile] Gravity= (Phobos 0.3).
		gravity = Library::Delta3::Bullet_Gravity(bullet.Type, gravity);
	}

	if (bullet.Type->Vertical) { // +0x2C0
		// Straight on, speeding up to Speed by Acceleration; it goes off
		// above its DetonationAltitude, under the ground or through a
		// bridge deck.
		int const length = FPU::Ftol(Math::sqrt(BulletMath::SumOfSquares(velocity.X, velocity.Y, velocity.Z)));
		if (length < bullet.Speed) {
			BulletMath::Rescale(velocity, static_cast<double>(bullet.Type->Acceleration + length));
		}
		int const dx = FPU::Ftol(velocity.X);
		int const dy = FPU::Ftol(velocity.Y);
		int const dz = FPU::Ftol(velocity.Z);
		CoordStruct const before = step.Coord;
		step.Coord.X += dx;
		step.Coord.Y += dy;
		step.Coord.Z += dz;
		if (step.Coord.Z > bullet.Type->DetonationAltitude) { // +0x2BC
			step.State = 1;
			step.Explode = true;
		} else if (bullet.GetHeight() < 0) {
			step.State = 1;
			step.Explode = true;
		} else {
			int const deck = MapClass::Instance.GetZPos(step.Coord) + InitialValues::g_89de64;
			if (IsBridgeHead(CellUnder(step.Coord))
				|| IsBridgeHead(CellUnder(before))) {
				bool const crossed = step.Coord.Z < deck ? before.Z >= deck : before.Z < deck;
				if (crossed) {
					step.State = 1;
					step.Explode = true;
				}
			}
		}
		FinishStraight(bullet, step, flight);
		return;
	}

	// Falling: the gravity comes off the vertical speed and the position
	// moves on in doubles.
	flight.Z = FPU::Chop_Subtract(flight.Z, gravity);
	double const elasticity = bullet.Type->Elasticity; // +0x2C8
	TechnoClass * const owner = bullet.Owner;          // +0xB0
	CoordStruct const from{FPU::Ftol(position.X), FPU::Ftol(position.Y), FPU::Ftol(position.Z)};
	BulletMath::Add(position, flight); // 0x46B960
	CoordStruct const next{FPU::Ftol(position.X), FPU::Ftol(position.Y), FPU::Ftol(position.Z)};
	int const ground = MapClass::Instance.GetZPos(next); // 0x578080
	int const deck = ground + InitialValues::g_89de64;
	CellClass * const cell = CellUnder(next);

	// Through a bridge deck where either cell is a bridge head: down onto
	// it or up into it.
	bool down = false;
	bool up = false;
	if (IsBridgeHead(cell) || IsBridgeHead(CellUnder(from))) {
		if (next.Z < deck) {
			if (from.Z >= deck) {
				down = true;
			}
		} else if (from.Z < deck) {
			up = true;
		}
	}

	// Within 150 leptons over the ground of a cell with a building or an
	// overlay that connects (ConnectsToOverlay(-1, -1)): it hits, unless
	// the building is the firer, an open laser fence post (LaserFenceFrame
	// 8 or more, a signed test), a strange one (slot 32) or an ally of the
	// firer's house.
	double const groundLevel = static_cast<double>(ground);
	bool hit = false;
	if (!down && !up && !Below(position.Z, groundLevel)
		&& Below(FPU::Chop_Subtract(position.Z, 150.0), groundLevel)) {
		ObjectClass * const building = cell->GetBuilding(); // 0x47C520
		if (building != nullptr || cell->ConnectsToOverlay(-1, -1)) { // 0x480510
			hit = true;
			if (building != nullptr) {
				BuildingClass const * const structure = static_cast<BuildingClass const *>(building);
				if (building == owner
					|| (structure->Type->LaserFence && static_cast<int>(structure->LaserFenceFrame) >= 8)) { // +0x520; +0x16BF; +0x618
					hit = false;
				}
				if (building->IsStrange()) {
					hit = false;
				}
				if (owner != nullptr && owner->Owner->IsAlliedWith(building)) {
					hit = false;
				}
			}
		}
	}

	if (Below(position.Z, groundLevel) || down || up || hit) {
		if (owner == nullptr) {
			if (down) {
				position.Z = static_cast<double>(deck);
			} else if (up) {
				position.Z = static_cast<double>(deck - 20);
			} else if (Below(static_cast<double>(ground - 100), position.Z)) {
				position.Z = groundLevel;
			}
			// Without a firer the velocity bounces off the cell's slope: into
			// the slope's frame (the transposed ramp matrix of the cell's
			// slope, TacticalClass::GetSlopeIndexAt), scaled by the type's
			// Elasticity, its Z reversed, and back; Y is flipped on the way
			// in and out. It goes off all the same.
			Matrix3D ramp;
			CopyVoxelRampMatrix(&ramp, TacticalClass::Instance->GetSlopeIndexAt(&next)); // 0x887324; 0x6D6AD0; 0x7559B0
			Matrix3D unramp;
			Matrix3D_TransposeMatrix(&unramp, &ramp); // 0x5AFC20
			Vector3D<float> bounce(FPU::Chop_To_Float(flight.X), FPU::Chop_To_Float(-flight.Y),
				FPU::Chop_To_Float(flight.Z)); // 0x43A0B0
			Vector3D<float> turned{};
			Matrix3D_RotateVector(&turned, &unramp, &bounce); // 0x5AF4D0
			bounce = turned;
			Math::Scale(bounce, FPU::Chop_To_Float(elasticity)); // 0x43A0D0
			bounce.Z = -bounce.Z;
			Matrix3D_RotateVector(&turned, &ramp, &bounce);
			bounce = turned;
			flight.X = bounce.X;
			flight.Y = -static_cast<double>(bounce.Y);
			flight.Z = bounce.Z;
			step.State = 1;
			step.Explode = true;
		} else if (down || up) {
			// With a firer only the deck stops it here (the ground is left
			// to ShouldExplode).
			position.Z = static_cast<double>(down ? deck : deck - 20);
			step.State = 1;
			step.Explode = true;
		}
	}
	step.Coord = CoordStruct{FPU::Ftol(position.X), FPU::Ftol(position.Y), FPU::Ftol(position.Z)};
	FinishStraight(bullet, step, flight);
}

} // namespace

// gamemd 0x4666E0 BulletClass::Update()
void BulletClass::Update()
{
	ObjectClass::Update(); // 0x5F3E70
	if (!IsAlive) {        // +0x90
		return;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta2 Interceptable= (Phobos 0.2): an intercepted
		// projectile goes off where it is (0.3: overridden, deleted or
		// kept intact).
		if (Library::Delta2::Intercepted(this)) {
			int const fate = Library::Delta2::Intercept_Fate(this);
			if (fate != Library::Delta2::Fate_Flies) {
				if (fate == Library::Delta2::Fate_Detonates) {
					Detonate(Location);
				}
				UnInit();
				return;
			}
		}
	}

	// Waiting for the follow-up animation (the nuke's): once it is gone
	// the projectile leaves the animation listeners (FindItemIndex through
	// the vector's vtable, then RemoveItem inlined on 0xB0F5B8), goes off
	// and is removed.
	if (SpawnNextAnim) {             // +0x158
		if (NextAnim != nullptr) {   // +0x154
			if constexpr (Library::Points) {
				// LIBRARY Gamma11 PreImpactAnim.Moves= (Ares 2.0): the
				// projectile follows its animation.
				Library::Gamma11::Follow_Pre_Impact(this);
			}
			return;
		}
		DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidAnim.Array;
		BulletClass * const self = this;
		int const index = listeners.FindItemIndex(self);
		if (index != -1 && index < listeners.Count) {
			listeners.RemoveItem(index);
		}
		SpawnNextAnim = false;
		Explode(false); // 0x468D80
		UnInit();       // slot 62
		return;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): a burning firestorm wall stops it.
		if (Library::Gamma1::Firestorm_Stops(this)) {
			return;
		}
	}

	BulletTypeClass const * const type = Type; // +0xAC
	Step step;
	// A Dropping type (+0x29C) not falling (+0x8D) goes off this frame.
	step.Explode = type->Dropping && !IsFallingDown;
	if (type->AnimLow != 0 || type->AnimHigh != 0) { // +0x2F4, +0x2F5
		if (--AnimRateCounter == 0) {                // +0x12D
			AnimRateCounter = type->AnimRate;        // +0x2F6
			++AnimFrame;                             // +0x12C
			if (AnimFrame > type->AnimHigh) {
				AnimFrame = type->AnimLow;
			}
		}
	}
	step.Coord = Location; // +0x9C

	// The trailer every SpawnDelay frames (+0x2E4), or every scaled delay
	// (+0x2E8) when there is one. Kept: a SpawnDelay of 0 divides by zero
	// (the executable's idiv faults there too).
	if (type->Trailer != nullptr) { // +0x2D8
		int const delay = type->ScaledSpawnDelay != 0 ? type->ScaledSpawnDelay : type->SpawnDelay;
		if (Unsorted::CurrentFrame % delay == 0) {
			if constexpr (Library::Points) {
				// LIBRARY Delta3 (Phobos 0.3): the trailer takes the firer's
				// house.
				Library::Delta3::Own_Anim(GameNew<AnimClass>(Type->Trailer, step.Coord, 1, 1, 0x600u, 0, false),
					Library::Delta3::Bullet_House(this));
			} else {
				GameNew<AnimClass>(Type->Trailer, step.Coord, 1, 1, 0x600u, 0, false); // operator new(0x1C8), 0x421EA0
			}
		}
	}

	if constexpr (Library::Points) {
		// LIBRARY Delta3 Trajectory= (Phobos 0.3): the trajectory's step in
		// place of gamemd's flight, then gamemd's finishing checks.
		if (Library::Delta3::Trajectory_Step(this, &step.Coord, &step.Explode)) {
			if (step.Explode) {
				step.State = 1;
			} else {
				FinishStraight(*this, step, Velocity);
			}
		} else if (Type->ROT > 0) {
			FlyHoming(*this, step);
		} else {
			FlyStraight(*this, step);
		}
	} else {
		if (Type->ROT > 0) { // +0x2DC
			FlyHoming(*this, step);
		} else {
			FlyStraight(*this, step);
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma6 Ranged= (Ares 0.7): out of fuel, the projectile
		// goes off where the step takes it.
		if (step.State != 2 && !step.Explode && Library::Gamma6::Burn_Fuel(this, step.Coord)) {
			step.Explode = true;
		}
	}

	// The position is taken (slot 73 with Change, then slot 109); off the
	// map the projectile is removed without going off.
	if (step.State == 2) {
		Mark(MarkType::Change);
		UnInit();
	} else {
		Mark(MarkType::Change);
		SetLocation(step.Coord);
		if (!step.Explode) {
			CoordStruct where = Location;
			step.Explode = ShouldExplode(&where); // 0x468BB0
			SetLocation(where);
		}
		if (step.Explode && GetHeight() < 0) {
			SetHeight(0); // slot 115
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta3 LaserTrail.Types= (Phobos 0.3).
			Library::Delta3::Update_Trails(this);
		}
		// How near the place to reach a homing or Ranged (+0x2A0) type is
		// (BulletData::Approach, 0x4E11F0); a jump-jet firer (+0xD94 of its
		// type, slot 33) counts "passed" as "arrived".
		int approach = 0;
		if (Type->ROT > 0 || Type->Ranged) {
			approach = Data.Approach(step.Coord); // +0xB8
		}
		if (Owner != nullptr && Owner->GetTechnoType()->JumpJet && approach == 2) {
			approach = 1;
		}

		if (!step.Explode && (Type->Dropping || approach == 0)) {
			// Still flying: a Degenerates type (+0x2A6) loses health down
			// to 5.
			if (Type->Degenerates && Health > 5) { // +0x6C
				--Health;
			}
		} else {
			// Arrived, or come down in the target's cell: a target close
			// enough (a third of the distance in the latter case) is jumped
			// to (slot 18 of the target). The distance halves the height
			// difference; the limit is twice the speed, at least 128, and
			// only when not arrived. Not an Airburst or Inaccurate type.
			if (Target != nullptr && (approach == 1 || step.AtTarget) && !Type->Airburst && !Type->Inaccurate) {
				CoordStruct center;
				Target->GetCenterCoords(&center); // slot 22
				int const middle = (center.Z + step.Coord.Z) / 2;
				int distance = BulletMath::Distance(step.Coord.X - center.X, middle - center.Z, step.Coord.Y - center.Y);
				if (step.AtTarget) {
					distance /= 3;
				}
				bool jump = true;
				if (approach != 1) {
					// The length is taken a second time for a limit above
					// 128 (the same call, the same answer).
					double const twice = [this] {
						double const length = Math::sqrt(BulletMath::SumOfSquares(Velocity.X, Velocity.Y, Velocity.Z));
						return FPU::Chop_Add(length, length);
					}();
					double const limit = Below(twice, 128.0) ? 128.0 : twice;
					jump = NotAbove(static_cast<double>(distance), limit);
				}
				if (jump) {
					CoordStruct there;
					SetLocation(*Target->GetCoords(&there)); // slots 18, 109
				}
			}

			if constexpr (Library::Points) {
				// LIBRARY Alpha2 NewNuke (1.05b): a clone's payload comes
				// down as the nuke's (whatever its warhead's name), its
				// flash only with ScreenFlash, its FirstAnim (NUKEBALL
				// without one) waited for.
				int const clone = Library::Alpha2::Nuke_Payload_Of(this);
				if (clone != -1) {
					if (GetHeight() < 0) {
						SetHeight(0);
					}
					if (Library::Alpha2::Nuke_Screen_Flash(clone)) {
						NukeFlash::FadeIn();
					}
					CellStruct cell;
					RadarEventClass::Create(13, *GetMapCoords(&cell));
					bool cloneWaits = false;
					if (AnimTypeClass * const first = Library::Alpha2::Nuke_First_Anim(clone)) {
						CoordStruct const at = Location;
						NextAnim = GameNew<AnimClass>(first, at, 0, 1, 0x2600u, Game::GetExplosionZAdjust(Location), false);
						SpawnNextAnim = true;
						PointerExpiredNotification::NotifyInvalidAnim.Array.AddItem(this);
						cloneWaits = true;
					}
					if (!cloneWaits) {
						Explode(step.Explode);
						UnInit();
					}
					LastMapCoords = CellOf(step.Coord);
					return;
				}
			}
			// A NUKE warhead (+0x128; the name at 0x81AF98): on the ground,
			// the nuke flash fades in, a radar event of kind 13 at its
			// cell, and the NUKEBALL animation (0x81AF8C) follows; the
			// projectile waits for it (SpawnNextAnim, among the animation
			// listeners: AddItem inlined on 0xB0F5B8) instead of going off.
			bool waits = false;
			bool preImpact = false;
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 PreImpactAnim= (Ares 0.2): the warhead's own
				// animation first.
				preImpact = Library::Gamma2::Pre_Impact(this, &waits);
			}
			if (!preImpact && WH->IsNamed("NUKE")) { // 0x410A40
				if (GetHeight() < 0) {
					SetHeight(0);
				}
				// LIBRARY Gamma10 NukeFlash.Duration= (Ares 0.E): the
				// warhead's own flash, or none.
				if (Library::Points ? !Library::Gamma10::Flash_Nuke(WH) : true) {
					NukeFlash::FadeIn(); // 0x53AB70
				}
				CellStruct cell;
				RadarEventClass::Create(13, *GetMapCoords(&cell)); // slot 110; 0x65FA70
				int const index = AnimTypeClass::FindIndex("NUKEBALL"); // 0x427CB0
				if (index != -1 && AnimTypeClass::ArrayItems[index] != nullptr) { // 0x8B4154
					CoordStruct const at = Location;
					NextAnim = GameNew<AnimClass>(AnimTypeClass::ArrayItems[index], at, 0, 1, 0x2600u,
						Game::GetExplosionZAdjust(Location), false); // operator new(0x1C8), 0x421EA0; 0x48ACE0
					SpawnNextAnim = true;
					PointerExpiredNotification::NotifyInvalidAnim.Array.AddItem(this);
					waits = true;
				}
			}
			if (!waits) {
				Explode(step.Explode); // 0x468D80
				UnInit();
			}
		}
	}
	LastMapCoords = CellOf(step.Coord); // +0x14C
}
