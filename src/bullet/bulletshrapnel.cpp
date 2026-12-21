// BulletClass::Shrapnel. Converted from the disassembly: the two aiming
// sequences are inlined differently in the executable (the order of the
// steps and of the squares in the lengths differ) and are kept apart.
#include "bullet/bulletclass.h"

#include <bit>
#include <cstdint>

#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "library/beta4.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/library.h"
#include "map/cellspread.h"
#include "map/mapclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "types/weapontypeclass.h"

namespace {

double const QuarterTurn = 0x1.921fb54442d18p+0;      // 0x7E2820, pi / 2
double const UnitsPerRadian = -0x1.45f07af68ecefp+13; // 0x7E2818, -65536 / (2 pi)
double const RadiansPerUnit = -0x1.9222d989f5e57p-14; // 0x7E2810, -2 pi / 65536
// The pitch the fragments leave at (about pi / 4).
double const ShrapnelPitch = std::bit_cast<double>(std::uint64_t{0x3FE921648732995C}); // 0.78532...

// An angle in radians as a 16-bit direction: less a quarter turn, in
// direction units, truncated (0x7C5F00).
unsigned short DirectionOf(double radians)
{
	return static_cast<unsigned short>(
		FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(radians, QuarterTurn), UnitsPerRadian)));
}

// A 16-bit direction as an angle: the signed word less 0x3FFF, in radians.
double RadiansOf(unsigned short raw)
{
	return FPU::Chop_Multiply(static_cast<double>(static_cast<short>(raw) - 0x3FFF), RadiansPerUnit);
}

// The direction across the ground from `from` to `to` (atan2 of the Y
// difference, reversed, and the X difference).
double YawFrom(CoordStruct const & from, CoordStruct const & to)
{
	double const across = static_cast<double>(to.X) - static_cast<double>(from.X);
	double const up = static_cast<double>(from.Y) - static_cast<double>(to.Y);
	return RadiansOf(DirectionOf(Math::atan2(up, across))); // 0x4CAE30
}

// A zero velocity turned to `yaw` across the ground: it first becomes
// (100, 0) (0x41C460 inlined), then cos and minus sin times that length.
Vector3D<double> TurnedVelocity(double yaw)
{
	Vector3D<double> velocity(0.0, 0.0, 0.0);
	Vector2D<double> flat{velocity.X, velocity.Y};
	Math::MakeNonZero(flat);
	double const across = Math::Length(flat); // 0x41C430
	velocity.X = FPU::Chop_Multiply(Math::cos(yaw), across); // 0x4CAD00
	velocity.Y = -FPU::Chop_Multiply(Math::sin(yaw), across); // 0x4CACB0
	return velocity;
}

// The velocity tilted to ShrapnelPitch with `length` in Z: the
// horizontal parts first divided by the cosine of the current pitch
// (taken through the 16-bit direction) unless that is 0 (or not a
// number).
void Repitch(Vector3D<double> & velocity, double length)
{
	double const current = RadiansOf(DirectionOf(
		Math::atan2(velocity.Z, Math::Length(Vector2D<double>{velocity.X, velocity.Y})))); // 0x41C350
	if (current < 0.0 || current > 0.0) {
		velocity.X = FPU::Chop_Divide(velocity.X, Math::cos(current));
		velocity.Y = FPU::Chop_Divide(velocity.Y, Math::cos(current));
	}
	velocity.X = FPU::Chop_Multiply(Math::cos(ShrapnelPitch), velocity.X);
	velocity.Y = FPU::Chop_Multiply(Math::cos(ShrapnelPitch), velocity.Y);
	velocity.Z = FPU::Chop_Multiply(Math::sin(ShrapnelPitch), length);
}

// Each part times `factor`, the factor first for X (as the executable
// multiplies).
void ScaleBy(Vector3D<double> & velocity, double factor)
{
	velocity.X = FPU::Chop_Multiply(factor, velocity.X);
	velocity.Y = FPU::Chop_Multiply(velocity.Y, factor);
	velocity.Z = FPU::Chop_Multiply(velocity.Z, factor);
}

// A fragment at an enemy: turned, tilted (the length the whole one,
// 0x41C3C0), then made `speed` long.
Vector3D<double> VelocityAtEnemy(CoordStruct const & from, CoordStruct const & to, double speed)
{
	Vector3D<double> velocity = TurnedVelocity(YawFrom(from, to));
	Repitch(velocity, Math::Length(velocity)); // 0x41C3C0
	Math::MakeNonZero(velocity); // 0x41C3F0 inlined
	ScaleBy(velocity, FPU::Chop_Divide(speed, Math::Length(velocity)));
	return velocity;
}

// A fragment at a random cell: turned, made `speed` long (the length
// summed z, x, y), then tilted (the length summed y, z, x).
Vector3D<double> VelocityAtCell(CoordStruct const & from, CoordStruct const & to, double speed)
{
	Vector3D<double> velocity = TurnedVelocity(YawFrom(from, to));
	Math::MakeNonZero(velocity);
	double const first = Math::sqrt(FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(velocity.Z, velocity.Z),
		FPU::Chop_Multiply(velocity.X, velocity.X)), FPU::Chop_Multiply(velocity.Y, velocity.Y))); // 0x4CAC40
	ScaleBy(velocity, FPU::Chop_Divide(speed, first));
	double const second = Math::sqrt(FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(velocity.Y, velocity.Y),
		FPU::Chop_Multiply(velocity.Z, velocity.Z)), FPU::Chop_Multiply(velocity.X, velocity.X)));
	Repitch(velocity, second);
	return velocity;
}

} // namespace

// gamemd 0x46A310 BulletClass::Shrapnel()
void BulletClass::Shrapnel()
{
	// How many fragments: ShrapnelCount, or for a negative one its
	// opposite less the cells to the firer (truncated; 3 without one).
	int count = Type->ShrapnelCount; // +0xAC; +0x2B8
	if (count < 0) {
		if (Owner == nullptr) { // +0xB0
			count = 3;
		} else {
			CoordStruct at;
			Owner->GetCoords(&at); // slot 18
			Vector3D<int> const offset(at.X - Location.X, at.Y - Location.Y, at.Z - Location.Z); // 0x41C230; +0x9C
			count = -count - Math::Length(offset) / 256; // 0x41C380
			if (count <= 0) {
				return;
			}
		}
	}
	// Nothing over an empty cell or a building.
	if constexpr (Library::Points) {
		// LIBRARY Delta3 Shrapnel.AffectsGround=, Shrapnel.AffectsBuildings= (Phobos 0.3).
		// LIBRARY Beta6 AirShrapnelWeapon=, ShrapnelWeapons= (NPSE 2.0).
		if (Library::Delta3::Shrapnel_Held(this) && !Library::Beta4::Shrapnel_Allowed(this)) {
			return;
		}
	} else {
		if (GetCell()->FirstObject == nullptr) { // slot 111; +0xE4
			return;
		}
		if (GetCell()->FirstObject->WhatAmI() == AbstractType::Building) { // slot 11
			return;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 Shrapnel.ObeyWarheadTriggerConditions= (Phobos 0.5).
		if (Library::Delta6::Shrapnel_Withheld(this)) {
			return;
		}
		// LIBRARY Delta6 Shrapnel.IgnoreHitBuildings= (Phobos 0.5).
		Library::Delta6::Shrapnel_Begin();
	}
	WeaponTypeClass * const weapon = Type->ShrapnelWeapon; // +0x2B4
	BulletTypeClass * const projectile = weapon->Projectile; // +0xA0
	CellStruct mine;
	GetMapCoords(&mine); // slot 110

	// First the enemies around, ring by ring out to the weapon's range
	// (the first object of each cell, not the firer, not of an allied
	// house; nothing without a firer).
	int const range = weapon->Range / 256; // +0xB4
	int shots = 0;
	// Rings past 11 read beyond the twelve counts at 0x7ED3D0 in the game;
	// here they end the scan.
	int const lastRing = range < 11 ? range : 11;
	for (int ring = 1; ring <= lastRing; ++ring) {
		for (int index = CellSpread::NumCells[ring - 1]; index < CellSpread::NumCells[ring]; ++index) {
			CellStruct const offset = Unsorted::CellSpreadTable[index]; // 0xABD490
			CellStruct const there{static_cast<short>(mine.X + offset.X), static_cast<short>(mine.Y + offset.Y)};
			ObjectClass * const object = MapClass::Instance.GetCellAt(there)->FirstObject; // 0x5657A0
			// LIBRARY Delta4 Shrapnel.UseWeaponTargeting= (Phobos 0.4).
			if (object == nullptr || object == Owner || Owner == nullptr
				|| (Library::Points ? !Library::Delta4::Shrapnel_Hits(this, weapon, object)
									: Owner->Owner->IsAlliedWith(object)) // +0x21C; 0x4F9A90
				|| (Library::Points && Library::Beta4::Shrapnel_Skips(object)) // LIBRARY Beta4 fix 48 (NPatch Extended)
				// LIBRARY Delta6 Shrapnel.IgnoreHitBuildings= (Phobos 0.5).
				|| (Library::Points && Library::Delta6::Shrapnel_Hit_Again(this, object))) {
				continue;
			}
			// BulletTypeClass::CreateBullet (0x46B050), inlined.
			BulletClass * const bullet = projectile->CreateBullet(object, Owner, weapon->Damage, weapon->Warhead,
				weapon->Speed, weapon->Bright); // +0xA4, +0xAC, +0xA8, +0x12F
			if (bullet != nullptr) {
				CoordStruct to;
				object->GetCoords(&to); // slot 18
				Vector3D<double> const velocity = VelocityAtEnemy(Location, to, static_cast<double>(weapon->Speed));
				bullet->MoveTo(Location, velocity); // slot 124
				if (weapon->IsLaser && Owner != nullptr) { // +0x149
					Owner->CreateLaser(object, 0, weapon, Location); // 0x6FD210
				}
				if (weapon->IsElectricBolt && Owner != nullptr) { // +0x151
					Owner->CreateEBolt(object, weapon, Location); // 0x6FD460
				}
			}
			// A shot counts whether or not its bullet was made. Quirk kept:
			// a count of 0 never matches, and every enemy in range is hit.
			++shots;
			if (shots == count) {
				return;
			}
		}
	}

	// The rest at random cells up to two away on each axis.
	for (int left = count - shots; left > 0; --left) {
		CellStruct there;
		GetMapCoords(&there);
		Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230 +0x218
		there.X = static_cast<short>(there.X + random.RandomRanged(-2, 2)); // 0x65C7E0
		there.Y = static_cast<short>(there.Y + random.RandomRanged(-2, 2));
		CellClass * const cell = MapClass::Instance.GetCellAt(there);
		BulletClass * const bullet = projectile->CreateBullet(cell, Owner, weapon->Damage, weapon->Warhead,
			weapon->Speed, weapon->Bright);
		if (bullet == nullptr) {
			continue;
		}
		CoordStruct to;
		MapClass::Instance.GetCellAt(there)->GetCoords(&to); // slot 18
		Vector3D<double> const velocity = VelocityAtCell(Location, to, static_cast<double>(weapon->Speed));
		bullet->MoveTo(Location, velocity);
		if (weapon->IsLaser && Owner != nullptr) {
			Owner->CreateLaser(MapClass::Instance.GetCellAt(there), 0, weapon, Location);
		}
		if (weapon->IsElectricBolt && Owner != nullptr) {
			Owner->CreateEBolt(MapClass::Instance.GetCellAt(there), weapon, Location);
		}
	}
}
