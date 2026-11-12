// BulletClass: the start of a flight. Converted from the disassembly (the
// pseudocode loses the x87 work and the objects of several calls).
#include "bullet/bulletclass.h"

#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "trajectory/trajectoryhelper.h"
#include "types/weapontypeclass.h"

#include <bit>
#include <cstdint>

namespace {

// MERGE: RulesClass::BallisticScatter (+0x1734, YRpp's name; the reader
// 0x66BBB0 stores the key there) is not declared in src/rules/rulesclass.h
// yet; until it is, the scatter is drawn from 0..0.
template<class Rules>
int BallisticScatterOf(Rules const * rules)
{
	if constexpr (requires { rules->BallisticScatter; }) {
		return rules->BallisticScatter;
	} else {
		(void)rules;
		return 0;
	}
}

// The squares of the three numbers summed as the executable does it:
// first * first + second * second, then + third * third, chopped.
double SumOfSquares(double first, double second, double third)
{
	return FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(first, first), FPU::Chop_Multiply(second, second)),
		FPU::Chop_Multiply(third, third));
}

// A velocity of all zeros becomes (100, 0, 0), and the whole is scaled by
// `numerator` over its length. The comparisons are the x87's "equal" test
// (C3), which an unordered operand also passes.
void Rescale(Vector3D<double> & velocity, double numerator)
{
	auto const isZero = [](double value) { return !(value < 0.0) && !(value > 0.0); };
	if (isZero(velocity.X) && isZero(velocity.Y) && isZero(velocity.Z)) {
		velocity.X = 100.0; // the dwords 0, 0x40590000
	}
	double const length = Math::sqrt(SumOfSquares(velocity.Z, velocity.Y, velocity.X));
	double const factor = FPU::Chop_Divide(numerator, length);
	velocity.X = FPU::Chop_Multiply(factor, velocity.X);
	velocity.Y = FPU::Chop_Multiply(factor, velocity.Y);
	velocity.Z = FPU::Chop_Multiply(factor, velocity.Z);
}

} // namespace

// gamemd 0x4E1130 BulletData::Set(CoordStruct const *, CoordStruct const *, int, int) (?)
// (Ghidra's FUN_004E1130; `this` is BulletClass +0xB8. Named by behavior.)
void BulletData::Set(CoordStruct const * from, CoordStruct const * target, int arm, int limit)
{
	if (limit <= arm) {
		limit = arm;
	}
	UnknownTimer.StartTime = Unsorted::CurrentFrame; // 0xA8ED84
	UnknownTimer.TimeLeft = limit;
	ArmTimer.StartTime = Unsorted::CurrentFrame;
	ArmTimer.TimeLeft = arm;
	Location = *target;
	// (dy)^2 + (dz)^2, then + (dx)^2.
	double const dy = static_cast<double>(from->Y - target->Y);
	double const dz = static_cast<double>(from->Z - target->Z);
	double const dx = static_cast<double>(from->X - target->X);
	Distance = FPU::Ftol(Math::sqrt(SumOfSquares(dy, dz, dx)));
}

// gamemd 0x468670 BulletClass::MoveTo(CoordStruct const &, Vector3D<double> const &)
bool BulletClass::MoveTo(CoordStruct const & where, Vector3D<double> const & velocity)
{
	if (!ObjectClass::Unlimbo(where, DirType::North)) { // 0x5F4EC0, called directly
		return false;
	}
	Velocity = velocity;  // +0xE8
	SourceCoords = where; // +0x134
	LastMapCoords = CellStruct{static_cast<short>((SourceCoords.X + ((SourceCoords.X >> 31) & 0xFF)) >> 8),
		static_cast<short>((SourceCoords.Y + ((SourceCoords.Y >> 31) & 0xFF)) >> 8)}; // +0x14C
	DisplayClass::Instance.Remove(this); // 0x4A9770 on 0x87F7E8

	CoordStruct aim;
	Target->GetCenterCoords(&aim); // +0x10C, unchecked; slot 22
	TargetCoords = aim; // +0x140

	if (Type->FlakScatter && Type->Inviso) { // +0xAC; +0x2A3, +0x29E
		// The distance, from two floats and the height difference.
		float const dx = FPU::Chop_To_Float(static_cast<double>(where.X - aim.X));
		float const dy = FPU::Chop_To_Float(static_cast<double>(aim.Y - where.Y));
		double const dz = static_cast<double>(where.Z - aim.Z);
		float const distance = FPU::Chop_To_Float(Math::sqrt(SumOfSquares(dx, dy, dz)));
		Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230 +0x218
		int const spread = random.RandomRanged(0, BallisticScatterOf(RulesClass::Instance) << 1); // +0x1734
		// Deliberate change: a projectile without a weapon type, or a
		// weapon with Range 0, gets no scatter (the executable reads
		// through null, or divides by zero).
		int scatter = 0;
		int const product = static_cast<int>(static_cast<unsigned>(spread) * static_cast<unsigned>(FPU::Ftol(distance)));
		if (WeaponType != nullptr && WeaponType->Range != 0 // +0x130; +0xB4
			&& !(product == INT32_MIN && WeaponType->Range == -1)) {
			scatter = product / WeaponType->Range;
		}
		// A random direction: the number as a part of a turn less a
		// quarter, as a 16-bit binary angle, then as radians again.
		int const drawn = random.RandomRanged(0, 0x7FFFFFFE);
		double turn = FPU::Chop_Multiply(static_cast<double>(drawn), std::bit_cast<double>(std::uint64_t{0x3E00000000400000})); // 0x7E3570
		turn = FPU::Chop_Multiply(turn, std::bit_cast<double>(std::uint64_t{0x401921FB54442D18}));     // 0x7E3CC0: 2 pi
		turn = FPU::Chop_Subtract(turn, std::bit_cast<double>(std::uint64_t{0x3FF921FB54442D18}));     // 0x7E2820: pi / 2
		turn = FPU::Chop_Multiply(turn, std::bit_cast<double>(std::uint64_t{0xC0C45F07AF68ECEF}));     // 0x7E2818
		int const binary = static_cast<short>(FPU::Ftol(turn)) - 0x3FFF;
		double const angle = FPU::Chop_Multiply(static_cast<double>(binary), std::bit_cast<double>(std::uint64_t{0xBF19222D989F5E57})); // 0x7E2810
		double const reach = static_cast<double>(scatter);
		int const y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(aim.Y), FPU::Chop_Multiply(Math::sin(angle), reach)));
		int const x = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), reach), static_cast<double>(aim.X)));
		aim.X = x;
		aim.Y = y;
	}

	if (Type->Inviso) { // +0x29E
		HouseClass * const house = Owner != nullptr ? Owner->Owner : nullptr; // +0xB0; +0x21C
		CoordStruct wall;
		MapClass::Instance.FindFirstFirestorm(&wall, where, aim, house); // 0x5880A0
		if (wall.X != 0 || wall.Y != 0 || wall.Z != 0) { // the zero position at 0x89DE30
			wall.Z = MapClass::Instance.GetZPos(wall); // 0x578080
			SetLocation(wall); // slot 109
		} else {
			CellClass * const obstacle = TrajectoryHelper::FindFirstObstacle(where, aim, Type, house); // 0x4CC100
			// Quirk kept: whatever stood in the way, the projectile is
			// put at the aim right after.
			if (obstacle != nullptr) {
				CoordStruct at;
				SetLocation(*obstacle->GetCoords(&at)); // slot 18
			} else {
				SetLocation(aim);
			}
			SetLocation(aim);
			Speed = 0; // +0x110
			Rescale(Velocity, 0.0); // 0x7E2800
		}
	}

	// Against an aircraft the projectile is armed at once.
	int arm;
	if (Target != nullptr && Target->WhatAmI() == AbstractType::Aircraft) { // slot 11
		arm = 0;
	} else {
		arm = Type->Arm; // +0x2F0
	}
	CoordStruct here = Location; // +0x9C
	Data.Set(&here, &aim, arm, 0x7FFFFFFF); // 0x4E1130 on +0xB8
	if (Type->ROT > 0) { // +0x2DC
		Rescale(Velocity, 1.0); // 0x7E1718
	}
	if (IsAlive) { // +0x90
		DisplayClass::Instance.Submit(this); // 0x4A9720 on 0x87F7E8
	}
	return true;
}
