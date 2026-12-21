#include "techno/technoclass.h"

#include "library/alpha1.h"
#include "library/alpha4.h"
#include "library/alpha5.h"
#include "library/alpha8.h"
#include "library/beta4.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma11.h"
#include "library/gamma12.h"
#include "library/gamma2.h"
#include "library/gamma4.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "anim/animclass.h"
#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "capture/capturemanagerclass.h"
#include "cell/cellclass.h"
#include "disklaser/disklaserclass.h"
#include "ebolt/ebolt.h"
#include "foot/footclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "laserdraw/laserdrawclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "particle/particlesystemclass.h"
#include "radbeam/radbeam.h"
#include "rules/rulesclass.h"
#include "runtime/cellcoords.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"
#include "spawn/spawnmanagerclass.h"
#include "tactical/tacticalclass.h"
#include "team/teamclass.h"
#include "trajectory/ballistics.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"
#include "wave/waveclass.h"

#include <cmath>
#include <cstdlib>

// TechnoClass's shot (Fire) and the weapon effects it starts: the rate of
// fire, tesla bolts, radiation beams, the rad eruption, the railgun, the
// lead on a moving target, the lob, and draining.

namespace {

double const QuarterTurn = 0x1.921fb54442d18p+0;      // 0x7E2820, pi / 2
double const UnitsPerRadian = -0x1.45f07af68ecefp+13; // 0x7E2818, -65536 / (2 pi)
double const RadiansPerUnit = -0x1.9222d989f5e57p-14; // 0x7E2810, -2 pi / 65536
double const HalfTurn = 0x1.921fb54442d18p+1;         // 0x7E44D0, pi
double const FullTurn = 0x1.921fb54442d18p+2;         // 0x7E3CC0, 2 pi

// An angle in radians as a facing: less a quarter turn, in facing units,
// truncated (0x7C5F00) to 16 bits.
unsigned short RawFromRadians(double radians)
{
	return static_cast<unsigned short>(
		FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(radians, QuarterTurn), UnitsPerRadian)));
}

// A facing as an angle in radians: the signed 16 bits less 0x3FFF, in
// radians.
double RadiansFromRaw(unsigned short raw)
{
	return FPU::Chop_Multiply(static_cast<double>(static_cast<short>(raw) - 0x3FFF), RadiansPerUnit);
}

// A random direction from `random`: a draw of 0 to 0x7FFFFFFE as a fraction
// (0x7E3570, a little over 2^-31) of a full turn, taken through the 16-bit
// facing and back.
double RandomRadians(Randomizer & random)
{
	int const draw = random.RandomRanged(0, 0x7FFFFFFE); // 0x65C7E0
	double const angle = FPU::Chop_Multiply(FPU::Chop_Multiply(static_cast<double>(draw), 0x1.0000004p-31), FullTurn);
	return RadiansFromRaw(RawFromRadians(angle));
}

// The square of an int with the executable's 32-bit wrap.
int Square(int value)
{
	return static_cast<int>(static_cast<unsigned>(value) * static_cast<unsigned>(value));
}

// The eight spray offsets (0xB0EAA8, 8 CoordStructs), clockwise from east
// in 45-degree steps, 256 leptons out (180 on the diagonals). The original
// fills them on its first SprayAttack shot (guard bit 0 of 0xB0EB30) and
// registers an empty atexit stub (0x6FF950); constant data here.
// gamemd 0x6FF950 TechnoClass::Fire SprayOffsets exit routine (?)
CoordStruct const SprayOffsets[8] = {
	{256, 0, 0}, {180, 180, 0}, {0, 256, 0}, {-180, 180, 0},
	{-256, 0, 0}, {-180, -180, 0}, {0, -256, 0}, {180, -180, 0},
};

// The test TechnoClass::Fire makes twice before it reveals the firer to a
// target of the player's (inlined both times): an object neither of the
// player's nor discovered by him always passes; otherwise only one whose
// spot is shrouded or fogged, and never the player's own aircraft.
bool FirerMayBeRevealed(TechnoClass * firer)
{
	if (firer->IsOwnedByCurrentPlayer || firer->DiscoveredByCurrentPlayer) { // +0x41A, +0x41B
		CoordStruct buffer;
		if (!MapClass::Instance.IsLocationShrouded(*firer->GetCoords(&buffer))      // slot 18; 0x586360
			&& !MapClass::Instance.IsLocationFogged(*firer->GetCoords(&buffer))) { // 0x5865E0
			return false;
		}
		if (firer->WhatAmI() == AbstractType::Aircraft && firer->IsOwnedByCurrentPlayer) { // slot 11
			return false;
		}
	}
	return true;
}

bool IsObject(AbstractClass const * object)
{
	return (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Object)) != 0; // +0x14
}

bool IsTechno(AbstractClass const * object)
{
	return (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0;
}

bool IsFoot(AbstractClass const * object)
{
	return (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0;
}

} // namespace

// gamemd 0x6FDD50 TechnoClass::Fire(AbstractClass *, int)
BulletClass * TechnoClass::Fire(AbstractClass * target, int weaponIndex)
{
	WeaponTypeClass * const weapon = GetWeapon(weaponIndex)->WeaponType; // slot 254
	if (weapon == nullptr) {
		return nullptr;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 RecountBurst= (Phobos 0.5): another weapon's burst
		// from its first shot.
		Library::Delta6::Recount_Burst(this, weapon);
	}
	// The target as an ObjectClass, from the target the caller gave (the
	// spray and area shots below aim at a cell instead).
	ObjectClass * const targetObject = (target != nullptr && IsObject(target)) ? static_cast<ObjectClass *>(target) : nullptr;
	BulletTypeClass * const projectile = weapon->Projectile; // +0xA0
	if (Unsorted::ArmageddonMode || target == nullptr) { // 0xA8ED6B
		return nullptr;
	}
	if (targetObject != nullptr && targetObject->InLimbo) { // +0x81
		return nullptr;
	}

	if (weapon->Suicide) { // +0x144
		// LIBRARY Delta4 (Phobos 0.4): at least the firer's health.
		int damage = Library::Points ? Library::Delta4::Suicide_Damage(this, GetTechnoType()->Strength)
									 : GetTechnoType()->Strength; // slot 33; +0xA0
		if constexpr (Library::Points) {
			// LIBRARY Beta4 fix 44 (NPatch Extended): any slot's counts.
			Library::Beta4::Suicide_Begins(this);
		}
		ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, true, false, nullptr); // slot 91; +0xFA8
		if constexpr (Library::Points) {
			Library::Beta4::Suicide_Ends();
		}
		return nullptr;
	}
	// A weapon that fires through a particle system or a wave already
	// running does nothing more.
	if ((weapon->UseFireParticles && FireParticleSystem != nullptr)     // +0x129, +0x304
		|| (weapon->IsRailgun && RailgunParticleSystem != nullptr)     // +0x12D, +0x314
		|| (weapon->UseSparkParticles && SparkParticleSystem != nullptr) // +0x12A, +0x308
		|| (weapon->IsSonic && Wave != nullptr)) {                     // +0x130, +0x324
		return nullptr;
	}

	if constexpr (Library::Points) {
		// LIBRARY Delta4 DiscardOn=firing (Phobos 0.4): spawner and drain
		// weapons too.
		Library::Delta4::Attached_Fired(this);
	}
	if (weapon->Spawner) { // +0x131
		// FIX FireSpawnerNoManager: the executable calls into SpawnManager
		// unchecked, so a spawner weapon on a type without Spawns reads
		// through null (a fault); this does nothing without one.
		if (!Fixes::Enabled || SpawnManager != nullptr) {
			SpawnManager->SetTarget(target); // +0x2D0; 0x6B7B90
		}
		if (!FirerMayBeRevealed(this) || targetObject == nullptr) {
			return nullptr;
		}
		CoordStruct buffer;
		HouseClass * const house = targetObject->GetOwningHouse(); // slot 15
		if (house != nullptr && house->IsControlledByCurrentPlayer() && weapon->RevealOnFire) { // 0x50B6F0; +0x137
			MapClass::Instance.RevealArea1(GetCoords(&buffer), 3, house, false, false, false, true, false); // 0x5673A0
		}
		MapClass::Instance.RevealArea3(GetCoords(&buffer), 0, 4, false); // 0x567DA0
		return nullptr;
	}

	if (weapon->DrainWeapon) { // +0x142
		if (!IsTechno(target)) {
			return nullptr;
		}
		TechnoClass * const victim = static_cast<TechnoClass *>(target);
		if (!victim->GetTechnoType()->Drainable) { // +0x5EF
			return nullptr;
		}
		StartDraining(victim); // 0x70FD70
		SetTarget(nullptr);    // slot 242
		return nullptr;
	}

	// Where the shot is aimed.
	CoordStruct aim;
	CoordStruct buffer;
	if (GetTechnoType()->SprayAttack) { // +0x691
		// The step divides by Burst first: a weapon with Burst 0 faults
		// (integer divide).
		int step = 0;
		if constexpr (Fixes::Enabled) {
			// FIX SprayZeroBurst: the executable divides 8 by Burst (an
			// integer divide fault for Burst 0); this takes the step as 0.
			step = weapon->Burst != 0 ? 8 / weapon->Burst : 0; // +0x9C
		} else {
			step = 8 / weapon->Burst; // +0x9C; idiv
		}
		if (CurrentBurstIndex == 0) { // +0x3B8
			SprayOffsetIndex = static_cast<unsigned>(ScenarioClass::Instance->Random.RandomRanged(0, 7)); // +0x2A0
		} else {
			SprayOffsetIndex = static_cast<unsigned>((static_cast<int>(SprayOffsetIndex) + step) % 8); // signed
		}
		// The table is indexed with the signed remainder: a negative step
		// from a negative Burst reads before it.
		int sprayIndex = static_cast<int>(SprayOffsetIndex);
		if constexpr (Fixes::Enabled) {
			// FIX SprayOffsetBound: the executable indexes the spray table
			// with the signed remainder (before the table for a negative
			// Burst: garbage C++ cannot reproduce; the default reads
			// before it); this uses the low three bits.
			sprayIndex &= 7;
		}
		CoordStruct const & offset = (&SprayOffsets[0])[sprayIndex];
		aim = CoordStruct{Location.X + offset.X, Location.Y + offset.Y, Location.Z + offset.Z}; // +0x9C
		target = MapClass::Instance.GetTargetCell(Point2D{aim.X, aim.Y}); // 0x565730
	} else if (weapon->AreaFire) { // +0x150
		CoordStruct const & here = *GetCoords(&buffer); // slot 18
		CellStruct const cell{static_cast<short>(here.X / 256), static_cast<short>(here.Y / 256)};
		MapClass::Instance.GetCellAt(cell)->GetCoords(&aim); // 0x5657A0; slot 18
		target = MapClass::Instance.GetTargetCell(Point2D{aim.X, aim.Y});
		if constexpr (Library::Points) {
			// LIBRARY Delta3 AreaFire.Target= (Phobos 0.3): the firer itself
			// or a random cell in range instead; none allowed, no shot.
			if (!Library::Delta3::Area_Target(this, weapon, &target, &aim)) {
				return nullptr;
			}
		}
	} else if (targetObject != nullptr) {
		targetObject->GetTargetCoords(&aim); // slot 41
	} else {
		target->GetCenterCoords(&aim); // slot 22
	}

	CoordStruct flh;
	GetFLH(&flh, weaponIndex, CoordStruct{0, 0, 0}); // slot 44
	if (projectile->ROT == 0 && !projectile->Dropping) { // +0x2DC, +0x29C
		// The original works out the direction from the FLH to the aim
		// here (Math::atan2) and drops it.
	} else {
		DirStruct unused;
		GetRealFacing(&unused); // slot 194; the answer is not used
		if (projectile->Dropping) {
			GetCoords(&flh); // a dropped shot starts at the firer itself
		}
	}

	int damage = weapon->Damage; // +0xA4
	// LIBRARY Gamma6 ApplyDamage= (Ares 0.8).
	if (Library::Points ? Library::Gamma6::No_Damage(weapon) : (weapon->IsSonic || weapon->UseFireParticles)) {
		damage = 0;
	} else if (damage > 0) {
		if constexpr (Library::Points) {
			// LIBRARY Gamma4 AttachEffect.FirepowerMultiplier= (Ares 0.4).
			damage = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Multiply(FPU::Chop_Multiply(Owner->FirepowerMultiplier,
				FirepowerMultiplier), Library::Gamma4::Effect_Firepower(this)), static_cast<double>(damage)));
		} else {
			damage = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Multiply(Owner->FirepowerMultiplier, FirepowerMultiplier),
				static_cast<double>(damage))); // +0x21C, +0x188; +0x160
		}
		// HasAbility (0x70D0D0) inlined: FIREPOWER.
		if (HasAbility(2)) {
			damage = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(damage), RulesClass::Instance->VeteranCombat)); // +0x670
		}
	}
	if (CanOccupyFire()) { // slot 256
		damage = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(damage),
			static_cast<double>(RulesClass::Instance->OccupyDamageMultiplier))); // +0xF40
	}
	if (BunkerLinkedItem != nullptr && WhatAmI() != AbstractType::Building) { // +0x2E4
		damage = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(damage),
			static_cast<double>(RulesClass::Instance->BunkerDamageMultiplier))); // +0xF4C
	}
	if (InOpenToppedTransport) { // +0x82
		// LIBRARY Delta3 OpenTopped.DamageMultiplier= (Phobos 0.3): the transport's.
		damage = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(damage), Library::Points
			? Library::Delta3::Open_Damage_Multiplier(this)
			: static_cast<double>(RulesClass::Instance->OpenToppedDamageMultiplier))); // +0xF58
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): a DecloakToFire shot uncloaks the
		// open-topped transport.
		Library::Gamma1::Decloak_Transport(this, weapon);
	}

	if (weapon->DiskLaser) { // +0x14A
		// operator new(0x40) and the constructor (0x4A7A30); without a
		// block the shot goes on as an ordinary projectile.
		DiskLaserClass * const disk = GameNew<DiskLaserClass>();
		if (disk != nullptr) {
			if constexpr (Library::Points) {
				// LIBRARY Delta4 ChargeTurret.Delays= (Phobos 0.4): this shot's.
				Library::Delta4::Charge_Fired(this, weapon);
			}
			++CurrentBurstIndex;
			int const rof = GetROF(weaponIndex); // slot 198
			ChargeTurretDelay = rof;             // +0x2F8
			// The original also stores a stale stack word into the timer's
			// Clock; the Clock is left alone here.
			RearmTimer.Start(rof); // +0x2EC
			CurrentBurstIndex = weapon->Burst != 0 ? CurrentBurstIndex % weapon->Burst : 0; // Burst 0: as above
			disk->Fire(this, target, weapon, damage); // 0x4A71A0
			if constexpr (Library::Points) {
				// LIBRARY Delta3 FeedbackWeapon= (Phobos 0.3).
				Library::Delta3::Feedback(this, weapon);
			}
			return nullptr;
		}
	}

	int const flatDistance = FPU::Ftol(Math::sqrt(static_cast<double>(
		static_cast<int>(static_cast<unsigned>(Square(aim.X - flh.X)) + static_cast<unsigned>(Square(aim.Y - flh.Y)))))); // 0x4CAC40
	int speed = weapon->GetSpeed(flatDistance); // 0x773070
	BulletClass * bullet = projectile->CreateBullet(target, this, damage, weapon->Warhead, speed, weapon->Bright); // 0x46B050
	Vector3D<double> velocity{0.0, 0.0, 0.0};

	do {
		if (bullet == nullptr) {
			break;
		}
		bullet->SetWeaponType(weapon); // 0x46B260
		bullet->Limbo();               // slot 53
		if (IsFoot(this)) {
			// A missing locomotor is _com_issue_error(E_POINTER) (0x7DC720)
			// in the original; here it counts as not moving.
			ILocomotion * const locomotor = static_cast<FootClass *>(this)->Locomotor; // +0x674
			if (locomotor != nullptr && locomotor->Is_Moving() && !GetTechnoType()->JumpJet) { // +0xD94
				bullet->unknown_B4 = true; // +0xB4
			}
		}
		if (!bullet->unknown_B4 && !projectile->Inaccurate) { // +0x2A2
			// The shot is counted against the current target's expected
			// health (EstimateDamage).
			TechnoClass * const victim = (Target != nullptr && IsTechno(Target)) ? static_cast<TechnoClass *>(Target) : nullptr; // +0x2B4
			WeaponTypeClass * const fired = bullet->GetWeaponType(); // 0x46B270
			if (victim != nullptr && fired != nullptr) {
				victim->EstimatedHealth -= EstimateDamage(victim, fired); // +0x70; 0x6FDB80
			}
		}

		CoordStruct lead;
		GetLeadAimCoords(&lead); // 0x70BCB0
		int deltaX = lead.X - flh.X;
		int deltaY = lead.Y - flh.Y;
		int const deltaZ = lead.Z - flh.Z;
		if (projectile->Inaccurate && projectile->Arcing) { // +0x29B
			Randomizer & random = ScenarioClass::Instance->Random; // +0x218
			int const scatterMax = RulesClass::Instance->BallisticScatter; // +0x1734
			int scatter;
			double radians;
			if (projectile->FlakScatter && !projectile->Inviso) { // +0x2A3, +0x29E
				// Farther off the longer the shot: a draw of 0 to
				// BallisticScatter times the shot's length over the
				// weapon's range.
				float const fx = FPU::Chop_To_Float(static_cast<double>(deltaX));
				float const fy = FPU::Chop_To_Float(static_cast<double>(deltaY));
				double const sum = FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(fx, fx), FPU::Chop_Multiply(fy, fy)),
					FPU::Chop_Multiply(static_cast<double>(deltaZ), static_cast<double>(deltaZ)));
				float const length = FPU::Chop_To_Float(Math::sqrt(sum));
				int draw = 0;
				bool drawn = false;
				if constexpr (Library::Points) {
					// LIBRARY Gamma6 BallisticScatter.Min= / .Max= (Ares 0.7).
					drawn = Library::Gamma6::Scatter_Draw(projectile, random, &draw);
				}
				if (drawn) {
				} else {
					// LIBRARY Beta4 ScatterRadius= (NPatch Extended).
					draw = random.RandomRanged(0, Library::Points && Library::Beta4::Scatter_Radius(projectile) > 0
							? Library::Beta4::Scatter_Radius(projectile)
							: scatterMax);
				}
				int const product = static_cast<int>(static_cast<unsigned>(draw) * static_cast<unsigned>(FPU::Ftol(length)));
				int const range = GetWeaponRange(weaponIndex); // slot 90
				if constexpr (Fixes::Enabled) {
					// FIX ScatterZeroRange: the executable divides by the
					// weapon's range (an integer divide fault for range 0);
					// this does not scatter the shot then.
					scatter = range != 0 ? product / range : 0;
				} else {
					scatter = product / range; // idiv
				}
				radians = RandomRadians(random);
			} else {
				bool drawn = false;
				if constexpr (Library::Points) {
					// LIBRARY Gamma6 BallisticScatter.Min= / .Max= (Ares 0.7).
					drawn = Library::Gamma6::Scatter_Draw(projectile, random, &scatter);
				}
				if (drawn) {
				} else {
					scatter = random.RandomRanged(scatterMax / 2, scatterMax);
				}
				radians = RandomRadians(random);
			}
			deltaY = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(deltaY),
				FPU::Chop_Multiply(Math::sin(radians), static_cast<double>(scatter)))); // 0x4CACB0
			deltaX = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(radians), static_cast<double>(scatter)),
				static_cast<double>(deltaX))); // 0x4CAD00
		}

		DirStruct facing{0, 0};
		if (projectile->ROT == 0 && !projectile->Dropping) {
			facing.Raw = RawFromRadians(Math::atan2(static_cast<double>(-deltaY), static_cast<double>(deltaX))); // 0x4CAE30
		} else {
			GetRealFacing(&facing);
			if (projectile->Dropping) {
				GetCoords(&flh);
			}
		}

		double const squareX = FPU::Chop_Multiply(static_cast<double>(deltaX), static_cast<double>(deltaX));
		double const squareY = FPU::Chop_Multiply(static_cast<double>(deltaY), static_cast<double>(deltaY));
		double const squareZ = FPU::Chop_Multiply(static_cast<double>(deltaZ), static_cast<double>(deltaZ));
		// No faster than half the length of the shot a frame.
		int const half = FPU::Ftol(Math::sqrt(FPU::Chop_Add(FPU::Chop_Add(squareZ, squareY), squareX))) / 2;
		if (speed > half) {
			speed = half;
		}

		int const segments = GetTechnoType()->RadialFireSegments; // +0x6A4
		if (projectile->ROT > 0 || projectile->Vertical) { // +0x2C0
			if (segments == 0) {
				speed = 1;
			}
			bullet->Speed = weapon->Speed; // +0x110; +0xA8
		}

		// The launch velocity: `speed` leptons a frame along the facing
		// (or along the next of RadialFireSegments directions fanned
		// around the body's facing).
		velocity = Vector3D<double>{100.0, 0.0, 0.0};
		double const factor = FPU::Chop_Divide(static_cast<double>(speed), Math::sqrt(10000.0));
		velocity.X = FPU::Chop_Multiply(factor, velocity.X);
		velocity.Y = FPU::Chop_Multiply(factor, velocity.Y);
		velocity.Z = FPU::Chop_Multiply(factor, velocity.Z);
		unsigned short direction;
		if (segments > 0) {
			double const fan = FPU::Chop_Subtract(FPU::Chop_Multiply(FPU::Chop_Divide(HalfTurn, static_cast<double>(segments)),
				static_cast<double>(static_cast<int>(unknown_43C))), QuarterTurn); // +0x43C, signed
			double const body = RadiansFromRaw(PrimaryFacing.Current().Raw); // +0x388; 0x4C93D0
			direction = RawFromRadians(FPU::Chop_Add(body, fan));
		} else {
			direction = facing.Raw;
		}
		if (velocity.X == 0.0 && velocity.Y == 0.0) {
			velocity.X = 100.0;
		}
		double const flatSpeed = Math::sqrt(FPU::Chop_Add(FPU::Chop_Multiply(velocity.X, velocity.X),
			FPU::Chop_Multiply(velocity.Y, velocity.Y)));
		double const heading = RadiansFromRaw(direction);
		velocity.X = FPU::Chop_Multiply(Math::cos(heading), flatSpeed);
		velocity.Y = -FPU::Chop_Multiply(Math::sin(heading), flatSpeed);
		if (segments > 0) {
			++unknown_43C;
			if (static_cast<int>(unknown_43C) >= segments) {
				unknown_43C = 0;
			}
		}

		// The pitch: level (0x3FFF) unless worked out below.
		DirStruct pitch{0x3FFF, 0};
		bool aimed = true;
		BulletTypeClass * const flying = bullet->Type; // +0xAC
		if (flying->Arcing) {
			double gravity = static_cast<double>(RulesClass::Instance->Gravity); // +0x16B8
			if (flying->Floater) { // +0x295
				gravity = Game::GetFloaterGravity(); // 0x48ACF0
			}
			if constexpr (Library::Points) {
				// LIBRARY Delta3 [Projectile] Gravity= (Phobos 0.3).
				gravity = Library::Delta3::Bullet_Gravity(flying, gravity);
			}
			int const run = FPU::Ftol(Math::sqrt(FPU::Chop_Add(squareY, squareX)));
			if constexpr (Library::Points) {
				// LIBRARY Delta4 [Projectile]
				// Arcing.AllowElevationInaccuracy=no (Phobos 0.4): the
				// exact throw at a target above.
				aimed = Library::Delta4::Arc_Direction(flying, UseHighArc(weaponIndex), speed, run, deltaZ, gravity, &pitch);
			} else {
				aimed = Ballistics::FindDirection(UseHighArc(weaponIndex), speed, run, deltaZ, gravity, &pitch); // 0x70D590; 0x48A8D0
			}
		} else if (Library::Points ? Library::Delta6::Initial_Facing(flying) : flying->Voxel) { // +0x236
			// LIBRARY Delta6 VerticalInitialFacing= (Phobos 0.5): a
			// Vertical= one's too, by default.
			CoordStruct there;
			CoordStruct here;
			int const targetZ = target->GetCoords(&there)->Z;
			pitch.Raw = targetZ < GetCoords(&here)->Z ? 0x8000 : 0x4000;
		} else {
			int height = deltaZ;
			int rise = std::abs(height);
			if (rise > 200) {
				double margin = 20.0; // 0x7E44C8
				if (Target != nullptr && Target->WhatAmI() == AbstractType::Building) {
					// At a building: toward its top (Height times 200
					// leptons) from the muzzle's height (slot 192).
					CoordStruct muzzle;
					vt_entry_300(&muzzle, weaponIndex);
					height = static_cast<int>(static_cast<unsigned>(static_cast<BuildingClass *>(Target)->Type->Height) * 200u)
						- muzzle.Z; // +0x520, +0xEF4
					rise = std::abs(height);
					if (static_cast<double>(rise) < 20.0) {
						margin = 0.0;
					}
				}
				double run = static_cast<double>(FPU::Ftol(Math::sqrt(FPU::Chop_Add(squareY, squareX))));
				if (run < 0.05) { // 0x7E8AE8
					run = 0.05;
				}
				double angle = Math::atan2f(FPU::Chop_To_Float(FPU::Chop_Subtract(static_cast<double>(rise), margin)),
					FPU::Chop_To_Float(run)); // 0x4CB3D0
				if (height < 0) {
					angle = -angle;
				}
				pitch.Raw = RawFromRadians(angle);
			}
		}

		// Turn the velocity to the pitch, keeping its length.
		double const current = RadiansFromRaw(RawFromRadians(
			Math::atan2(velocity.Z, Math::Length(Vector2D<double>{velocity.X, velocity.Y})))); // 0x41C350
		double const length = Math::sqrt(FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(velocity.X, velocity.X),
			FPU::Chop_Multiply(velocity.Y, velocity.Y)), FPU::Chop_Multiply(velocity.Z, velocity.Z)));
		if (!(current == 0.0 || current != current)) { // an unordered compare counts as equal
			velocity.X = FPU::Chop_Divide(velocity.X, Math::cos(current));
			velocity.Y = FPU::Chop_Divide(velocity.Y, Math::cos(current));
		}
		double const elevation = RadiansFromRaw(pitch.Raw);
		velocity.X = FPU::Chop_Multiply(Math::cos(elevation), velocity.X);
		velocity.Y = FPU::Chop_Multiply(Math::cos(elevation), velocity.Y);
		velocity.Z = FPU::Chop_Multiply(Math::sin(elevation), length);

		if (!aimed || !bullet->MoveTo(flh, velocity)) { // slot 124
			bullet->Release(); // IUnknown slot 2
			bullet = nullptr;
			break;
		}

		if (CanOccupyFire() && WhatAmI() == AbstractType::Building) {
			// The next occupant fires next time.
			BuildingClass * const building = static_cast<BuildingClass *>(this);
			++building->FiringOccupantIndex; // +0x69C
			int const occupants = building->GetOccupantCount(); // slot 258
			if constexpr (Fixes::Enabled) {
				// FIX OccupantFireNoOccupants: the executable takes the
				// index modulo the occupant count (an integer divide fault
				// with none); this sets the index back to 0 then.
				building->FiringOccupantIndex = occupants != 0 ? building->FiringOccupantIndex % occupants : 0;
			} else {
				building->FiringOccupantIndex = building->FiringOccupantIndex % occupants; // idiv
			}
		}
		if (bullet->Type->Inviso && targetObject != nullptr && targetObject->OnBridge) { // +0x8C
			bullet->OnBridge = true;
		}
		// LIBRARY Delta6 TurretRecoil.Suppress= (Phobos 0.5).
		if (HasTurret() && GetTechnoType()->TurretRecoil // slot 255; +0xCA2
			&& !(Library::Points && Library::Delta6::Recoil_Suppressed(weapon))) {
			TurretRecoil.Fire(); // +0x3D8; RecoilData::Fire (0x70ECE0) inlined
			BarrelRecoil.Fire(); // +0x3F8
		}

		// operator new(0x100) and the constructor (0x62DC50) for each.
		if (weapon->UseFireParticles && FireParticleSystem == nullptr) {
			FireParticleSystem = GameNew<ParticleSystemClass>(weapon->AttachedParticleSystem, flh, target, this,
				CoordStruct{0, 0, 0}, nullptr); // +0x11C; 0xB0EA90
		}
		if (weapon->UseSparkParticles && SparkParticleSystem == nullptr) {
			SparkParticleSystem = GameNew<ParticleSystemClass>(weapon->AttachedParticleSystem, flh, target, this,
				CoordStruct{0, 0, 0}, nullptr);
		}
		if (weapon->IsRailgun && RailgunParticleSystem == nullptr) {
			CoordStruct end;
			FireRailgun(&end, flh, target, weapon); // 0x70C690
			RailgunParticleSystem = GameNew<ParticleSystemClass>(weapon->AttachedParticleSystem, flh, nullptr, this,
				end, nullptr);
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma12 IsDetachedRailgun= (Ares 3.0): the railgun's
			// line and particles on every shot, none kept to wait for.
			if (!weapon->IsRailgun && Library::Gamma12::Detached_Railgun(weapon)) {
				CoordStruct end;
				FireRailgun(&end, flh, target, weapon);
				GameNew<ParticleSystemClass>(weapon->AttachedParticleSystem, flh, nullptr, this, end, nullptr);
			}
		}

		if constexpr (Library::Points) {
			// LIBRARY Delta3 (Phobos 0.3): the side the projectile left.
			Library::Delta3::Note_Burst(this);
			// LIBRARY Delta4 ChargeTurret.Delays= (Phobos 0.4): this shot's.
			Library::Delta4::Charge_Fired(this, weapon);
		}
		++CurrentBurstIndex;
		int rof = GetROF(weaponIndex);
		if (Berzerk) { // +0x298
			// LIBRARY Gamma6 BerserkROFMultiplier=, Berserk.ROFMultiplier=
			// (Ares 0.8).
			rof = Library::Points ? Library::Gamma6::Berserk_ROF(this, rof) : rof / 2;
		}
		ChargeTurretDelay = rof;
		RearmTimer.Start(rof); // the stale Clock word left alone, as above
		CurrentBurstIndex = weapon->Burst != 0 ? CurrentBurstIndex % weapon->Burst : 0;

		// The muzzle flash: by facing from eight, else the first; the
		// occupant's from a garrison; the open-topped one as a last
		// resort.
		AnimTypeClass * flash = nullptr;
		if (weapon->Anim.Count == 8) { // +0x104
			DirStruct facingNow;
			GetRealFacing(&facingNow);
			unsigned const index = (((((static_cast<unsigned>(facingNow.Raw) >> 12) + 1) >> 1) & 7) + 1) % 8;
			flash = weapon->Anim.Items[index]; // +0xF8
		} else if (weapon->Anim.Count > 0) {
			flash = weapon->Anim.Items[0];
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma7 (Ares 0.9): 16 or 32 muzzle flashes by facing.
			flash = Library::Gamma7::Facing_Flash(this, weapon, flash);
		}
		if (CanOccupyFire()) {
			flash = weapon->OccupantAnim; // +0x110
		}
		if (flash == nullptr && InOpenToppedTransport && weapon->OpenToppedAnim != nullptr) { // +0x118
			flash = weapon->OpenToppedAnim;
		}
		if (weapon->Report.Count > 0 && !GetTechnoType()->IsGattling) { // +0xCC; +0xCD5
			unsigned const pick = static_cast<unsigned>(static_cast<unsigned short>(unknown_short_3C8))
				% static_cast<unsigned>(weapon->Report.Count); // +0x3C8, unsigned
			VocClass::PlayAt(weapon->Report.Items[pick], flh); // +0xC0; 0x7509E0
		}
		if constexpr (Library::Points) {
			// LIBRARY Beta4 WeaponShake* (NPatch Extended), FireShake*
			// (NPSE 2.0).
			Library::Beta4::Fire_Shake(this, weapon);
		}
		if (flash != nullptr) {
			AnimClass * const anim = GameNew<AnimClass>(flash, flh, 0, 1, 0x600u, 0, false); // operator new(0x1C8); 0x421EA0
			if (WhatAmI() == AbstractType::Building) {
				// Drawn no lower than the muzzle shows above the building's
				// drawn position; behind everything for a garrison. The
				// original stores into the animation unchecked (a failed
				// allocation writes through null); only a made one is
				// changed here.
				CoordStruct drawn;
				GetRenderCoords(&drawn); // slot 43
				int const above = -((flh.Y - drawn.Y) / 4);
				if (anim != nullptr) {
					anim->ZAdjust = above < 0 ? above : 0; // +0x100
				}
				if (GetOccupantCount() > 0 && anim != nullptr) {
					anim->ZAdjust = -200;
				}
			}
			if (anim != nullptr && WhatAmI() != AbstractType::Building) {
				anim->SetOwnerObject(this); // 0x424B50
				if constexpr (Library::Points) {
					// LIBRARY Delta6 Anim.Update= (Phobos 0.5): it follows.
					Library::Delta6::Firing_Anim(this, weapon, weaponIndex, anim);
				}
			}
		}

		if (weapon->IsSonic) {
			if constexpr (Library::Points) {
				// LIBRARY Gamma1 (Ares 0.1): the wave's own weapon; its
				// Wave.ReverseAgainst*= ends.
				bool const swap = Library::Gamma1::Wave_Reversed(weapon, target);
				Wave = GameNew<WaveClass>(swap ? flh : aim, swap ? aim : flh, this, WaveType::Sonic, target);
				Library::Gamma1::Note_Wave(Wave, weaponIndex);
			} else {
				// operator new(0x240) and the constructor (0x75E950).
				Wave = GameNew<WaveClass>(aim, flh, this, WaveType::Sonic, target);
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 Wave.IsLaser=, Wave.IsBigLaser= (Ares 0.1): the
			// unused laser waves, made as the sonic wave is but not kept as
			// the object's wave (which holds back its sonic weapons); a
			// Sonic= weapon makes its sonic wave only.
			int const laser = Library::Gamma1::Laser_Wave(weapon);
			if (laser != 0 && !weapon->IsSonic) {
				bool const swap = Library::Gamma1::Wave_Reversed(weapon, target);
				WaveClass * const beam = GameNew<WaveClass>(swap ? flh : aim, swap ? aim : flh, this,
					laser == 2 ? WaveType::BigLaser : WaveType::Laser, target);
				Library::Gamma1::Note_Wave(beam, weaponIndex);
			}
		}
		if (GetTechnoType()->TargetLaser && Owner->IsControlledByCurrentPlayer()) { // +0xC90
			TargetLaserTimer.Start(15); // +0x3BC; the stale Clock word left alone
		}

		if constexpr (Library::Points) {
			// LIBRARY Delta3 (Phobos 0.3): the laser, the bolt and the beams
			// from the side the projectile left (the burst index before the
			// step).
			Library::Delta3::Effect_Burst(this, true);
		}
		if (weapon->IsLaser) { // +0x149
			if (WhatAmI() == AbstractType::Building) {
				// A building draws its turret weapon's laser; a prism tower's
				// is thicker, thicker still with supporting prisms.
				// LIBRARY Delta3 (Phobos 0.3): the laser of the weapon firing.
				LaserDrawClass * const laser = CreateLaser(target, weaponIndex,
					Library::Points ? Library::Delta3::Laser_Weapon(this, weapon) : GetTurretWeapon()->WeaponType,
					CoordStruct{0, 0, 0}); // slot 253; 0x6FD210
				BuildingClass * const building = static_cast<BuildingClass *>(this);
				// LIBRARY Beta6 PrismType= per building (NPSE 2.0).
				if (laser != nullptr && (Library::Points ? Library::Beta4::Is_Prism(building->Type)
														 : building->Type == RulesClass::Instance->PrismType)) { // +0x520; +0x498
					laser->Thickness = 3; // +0x1C
					if (building->SupportingPrisms > 0) { // +0x664
						laser->IsSupported = true; // +0x21
						laser->Thickness = 5;
					}
				}
				if constexpr (Library::Points) {
					// LIBRARY Alpha8 LaserSize= and IsBigLaser= (1.10).
					// (Delta 3: the weapon firing's keys.)
					WeaponTypeClass * const lasing = Library::Delta3::Laser_Weapon(this, weapon);
					Library::Alpha8::Laser_Size(laser, lasing);
					// LIBRARY Gamma2 LaserThickness= (Ares 0.2).
					Library::Gamma2::Laser_Thickness(laser, lasing);
					// LIBRARY Gamma2 PrismForwarding.Intensity= (Ares 0.2).
					Library::Gamma2::Prism_Laser(building, laser, lasing);
				}
			} else {
				LaserDrawClass * const laser = CreateLaser(target, weaponIndex, weapon, CoordStruct{0, 0, 0});
				// LIBRARY Delta3 IsSingleColor= (Phobos 0.3): as a house-colour
				// laser.
				if (laser != nullptr && (weapon->IsHouseColor // +0x14D
						|| (Library::Points && Library::Delta3::Single_Color(weapon)))) {
					laser->Thickness = 2;
				}
				if constexpr (Library::Points) {
					// LIBRARY Alpha8 LaserSize= and IsBigLaser= (1.10).
					Library::Alpha8::Laser_Size(laser, weapon);
					// LIBRARY Gamma2 LaserThickness= (Ares 0.2).
					Library::Gamma2::Laser_Thickness(laser, weapon);
				}
			}
		} else if (weapon->IsElectricBolt) { // +0x151
			FireEBolt(target); // 0x6FD570
		} else if (weapon->IsRadBeam) { // +0x154
			bool const temporal = weapon->Warhead != nullptr && weapon->Warhead->Temporal; // +0xAC; +0x15A
			if constexpr (Library::Points) {
				// LIBRARY Gamma1 (Ares 0.1): the beam from this weapon's FLH.
				Library::Gamma1::Note_Beam(this, weaponIndex);
				// LIBRARY Alpha1 UseSpecialColor (1.03): the beam in the
				// weapon's [SpecialColors] colour.
				RadBeam * const beam = FireRadBeam(target, temporal ? 1 : 0);
				ColorStruct color;
				if (beam != nullptr && Library::Alpha1::Special_Color(weapon, &color)) {
					beam->SetColor(color);
				}
				// LIBRARY Alpha4 UseRadColor (1.07): the weapon's RadColor.
				if (beam != nullptr && Library::Alpha4::Rad_Color(weapon, &color)) {
					beam->SetColor(color);
				}
				// LIBRARY Gamma1 Beam.* (Ares 0.1): the weapon's beam.
				Library::Gamma1::Style_Beam(beam, weapon, Owner);
			} else {
				FireRadBeam(target, temporal ? 1 : 0); // 0x6FD620
			}
		} else if (weapon->IsRadEruption) { // +0x155
			if constexpr (Library::Points) {
				// LIBRARY Alpha4 UseRadColor (1.07): the eruption's beams in
				// the weapon's RadColor.
				int const before = RadBeam::Array.Count;
				FireRadEruption(FPU::Ftol(static_cast<double>(weapon->Warhead->CellSpread)));
				ColorStruct color;
				if (Library::Alpha4::Rad_Color(weapon, &color)) {
					for (int index = before; index < RadBeam::Array.Count; ++index) {
						RadBeam::Array.Items[index]->SetColor(color);
					}
				}
				// LIBRARY Gamma1 Beam.* (Ares 0.1): the eruption's beams.
				for (int index = before; index < RadBeam::Array.Count; ++index) {
					Library::Gamma1::Style_Beam(RadBeam::Array.Items[index], weapon, Owner);
				}
			} else {
				FireRadEruption(FPU::Ftol(static_cast<double>(weapon->Warhead->CellSpread))); // +0x124; 0x6FD800
			}
		} else if (weapon->IsMagBeam) { // +0x15C
			// The original also asks whether the target is a building, but
			// only when a wave runs already, which stops it either way.
			if (Wave == nullptr) {
				if constexpr (Library::Points) {
					// LIBRARY Gamma1 (Ares 0.1): the wave's own weapon; its
					// Wave.ReverseAgainst*= ends.
					bool const swap = Library::Gamma1::Wave_Reversed(weapon, target);
					Wave = GameNew<WaveClass>(swap ? flh : aim, swap ? aim : flh, this, WaveType::Magnetron, target);
					Library::Gamma1::Note_Wave(Wave, weaponIndex);
				} else {
					Wave = GameNew<WaveClass>(aim, flh, this, WaveType::Magnetron, target); // 0x75E950
				}
			}
		}

		if constexpr (Library::Points) {
			// LIBRARY Delta3 (Phobos 0.3): the burst index back.
			Library::Delta3::Effect_Burst(this, false);
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma7 [Weapon] Ammo= (Ares 0.B): the weapon's rounds.
			Library::Gamma7::Use_Ammo(this, weapon);
		} else {
			DecreaseAmmo();          // slot 228
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 (Ares 0.1): infantry and buildings reload;
			// Gamma 7: not after a weapon that uses no rounds.
			if (!Library::Gamma7::No_Ammo_Used(weapon)) {
				Library::Gamma1::Fired(this);
			}
		}
		Mark(MarkType::Change);  // slot 73
		if (FirerMayBeRevealed(this) && IsObject(target)) {
			HouseClass * const house = static_cast<ObjectClass *>(target)->GetOwningHouse();
			if (house != nullptr && house->IsControlledByCurrentPlayer() && weapon->RevealOnFire) {
				MapClass::Instance.RevealArea1(GetCoords(&buffer), 3, house, false, false, false, true, false);
				MapClass::Instance.RevealArea3(GetCoords(&buffer), 0, 4, false);
			}
		}
		LastFireBulletFrame = Unsorted::CurrentFrame; // +0x120
	} while (false);

	if (weapon->LimboLaunch) { // +0x132
		// The firer rides its own projectile (a hijacker-style payload):
		// it leaves the map, remembering whether to be selected again and
		// which team to rejoin.
		if (GetTechnoType()->ReselectIfLimboed && IsSelected // +0xD3C; +0x83
			&& GetOwningHouse()->IsControlledByCurrentPlayer() && target->WhatAmI() == AbstractType::Infantry) {
			ShouldBeReselectOnUnlimbo = true; // +0x432
		}
		if (GetTechnoType()->RejoinTeamIfLimboed && IsFoot(this) && static_cast<FootClass *>(this)->Team != nullptr // +0xD3D; +0x5D4
			&& target->WhatAmI() == AbstractType::Infantry) {
			OldTeam = static_cast<FootClass *>(this)->Team; // +0x434
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta6 UnlimboDetonate.KeepSelected= (Phobos 0.5).
			Library::Delta6::Limbo_Launch(this, weapon);
		}
		Limbo(); // slot 53
		if (weapon->Warhead->Parasite) { // +0x159
			if (target != nullptr && IsFoot(target)) {
				static_cast<FootClass *>(target)->LastBeParasitedStartFrame = Unsorted::CurrentFrame + 20; // +0x698
			}
			// The original goes on unchecked (no projectile was made, or it
			// was released above: a call through null); nothing more
			// happens here then.
			if (bullet != nullptr) {
				bullet->Limbo();
				bullet->Construct(projectile, target, this, damage, weapon->Warhead, weapon->Speed, weapon->Bright); // 0x4664C0
				bullet->MoveTo(flh, velocity);
			}
		}
	}
	if (GetTechnoType()->DistributedFire // +0x6B0
		&& (CurrentMission != Mission::Attack || WhatAmI() == AbstractType::Building)) { // +0xAC
		AttackedTargets.AddItem(target); // +0x470, inlined
		SetTarget(nullptr);
	}
	if (weapon->FireOnce) { // +0x135
		if (IsFoot(this) && static_cast<FootClass *>(this)->Team != nullptr) {
			TeamClass * const team = static_cast<FootClass *>(this)->Team;
			team->AssignMissionTarget(nullptr); // 0x6E9050
			team->StepCompleted = true;         // +0x80
		}
		// LIBRARY Delta4 FireOnce.ResetSequence= (Phobos 0.4).
		if constexpr (Library::Points) {
			Library::Delta4::Fire_Once_Sequence(this, weapon, true);
		}
		SetTarget(nullptr);
		if constexpr (Library::Points) {
			Library::Delta4::Fire_Once_Sequence(this, weapon, false);
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta3 FeedbackWeapon= (Phobos 0.3): last, as it may
		// hurt the firer.
		if (bullet != nullptr) {
			Library::Delta3::Feedback(this, weapon);
		}
	}
	return bullet;
}

// gamemd 0x6FCFA0 TechnoClass::GetROF(int)
int TechnoClass::GetROF(int weaponIndex)
{
	if (WhatAmI() == AbstractType::Building && Ammo > 1) { // +0x2FC
		return 1;
	}
	WeaponTypeClass * const weapon = GetWeapon(weaponIndex)->WeaponType; // slot 254
	if (weapon == nullptr) {
		return 1;
	}
	if (weapon->IsSonic
		|| (weapon->UseSparkParticles && SparkParticleSystem != nullptr)
		|| (weapon->UseFireParticles && FireParticleSystem != nullptr)
		|| (weapon->IsRailgun && RailgunParticleSystem != nullptr)) {
		// LIBRARY Beta4 fix 59 (NPatch Extended): the veteran bonus.
		return Library::Points ? Library::Beta4::Particle_Rof(this, weapon) : weapon->ROF; // +0xB0
	}
	UnitClass * const unit = WhatAmI() == AbstractType::Unit ? static_cast<UnitClass *>(this) : nullptr;
	if (CurrentBurstIndex < weapon->Burst) { // +0x3B8; +0x9C
		// Within a salvo: a vehicle type's BurstDelay for the shot, else 3
		// to 5 frames.
		if constexpr (Library::Points) {
			// LIBRARY Delta6 Burst.NoDelay= (Phobos 0.5): none.
			if (Library::Delta6::No_Burst_Delay(weapon)) {
				return 0;
			}
			// LIBRARY Delta3 Burst.Delays= (Phobos 0.3): the weapon's delay
			// for the shot first.
			int const delay = Library::Delta3::Burst_Delay(this, weapon);
			if (delay >= 0) {
				return delay;
			}
			// LIBRARY Beta4 UseROFAsBurstDelays= (NPatch Extended).
			int const rof = Library::Beta4::Burst_Delay(this, weapon);
			if (rof >= 0) {
				return rof;
			}
		}
		if (CurrentBurstIndex > 0 && CurrentBurstIndex <= 4 && unit != nullptr) {
			int const delay = unit->Type->BurstDelay[CurrentBurstIndex - 1]; // +0x6C4; +0xE48
			if (delay != -1) {
				return delay;
			}
		}
		return ScenarioClass::Instance->Random.RandomRanged(3, 5); // +0x218
	}
	// LIBRARY Delta4 ROF.RandomDelay= (Phobos 0.4).
	int const extra = Library::Points ? Library::Delta4::ROF_Random_Delay(weapon)
		: ScenarioClass::Instance->Random.RandomRanged(0, 2);
	int rof = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(static_cast<double>(weapon->ROF), Owner->ROFMultiplier),
		static_cast<double>(extra))); // +0x1A8
	// HasAbility (0x70D0D0) inlined: ROF.
	if (HasAbility(4)) {
		rof = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(rof), RulesClass::Instance->VeteranROF)); // +0x690
	}
	if (CanOccupyFire()) { // slot 256
		if (GetOccupantCount() > 0) { // slot 258
			rof /= GetOccupantCount();
		}
		float const multiplier = RulesClass::Instance->OccupyROFMultiplier; // +0xF44
		if (multiplier > 0.0f) { // fcomps with 0x7E1748: zero, less or unordered skip
			rof = FPU::Ftol(FPU::Chop_Divide(static_cast<double>(rof), static_cast<double>(multiplier)));
		}
	}
	if (BunkerLinkedItem != nullptr && WhatAmI() != AbstractType::Building) { // +0x2E4
		float const multiplier = RulesClass::Instance->BunkerROFMultiplier; // +0xF50
		if (multiplier < 0.0f || multiplier > 0.0f) { // zero or unordered skip
			rof = FPU::Ftol(FPU::Chop_Divide(static_cast<double>(rof), static_cast<double>(multiplier)));
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma4 AttachEffect.ROFMultiplier= (Ares 2.0).
		rof = Library::Gamma4::Effect_Rof(this, rof);
	}
	return rof;
}

// gamemd 0x6FD460 TechnoClass::CreateEBolt(AbstractClass *, WeaponTypeClass *, CoordStruct const &) (?)
EBolt * TechnoClass::CreateEBolt(AbstractClass * target, WeaponTypeClass * weapon, CoordStruct const & from)
{
	EBolt * const bolt = GameNew<EBolt>(); // operator new(0x30); 0x4C1E10
	if (bolt == nullptr) {
		return nullptr;
	}
	int zAdjust = 0;
	if (WhatAmI() == AbstractType::Building) {
		Point2D muzzle;
		TacticalClass::Instance->CoordsToScreen(&muzzle, &from); // 0x887324; 0x6D1F10
		CoordStruct drawn;
		Point2D base;
		TacticalClass::Instance->CoordsToScreen(&base, GetRenderCoords(&drawn)); // slot 43
		zAdjust = muzzle.Y - base.Y;
		if (zAdjust > 0) {
			zAdjust = 0;
		}
	}
	CoordStruct buffer;
	CoordStruct const to = (target != nullptr && IsObject(target))
		? *static_cast<ObjectClass *>(target)->GetTargetCoords(&buffer) // slot 41
		: *target->GetCenterCoords(&buffer);                          // slot 22
	if (weapon != nullptr) {
		bolt->AlternateColor = weapon->IsAlternateColor; // +0x2C; +0x153
		if constexpr (Library::Points) {
			// LIBRARY Alpha5 EBoltColor (1.08): the weapon's own colours;
			// Gamma1 Bolt.Color1= to Color3= (Ares 0.1) the same.
			Library::Alpha5::Color_Bolt(bolt, weapon);
			// LIBRARY Gamma11 Bolt.ParticleSystem= (Ares 2.0).
			Library::Gamma11::Bolt_Weapon(bolt, weapon);
			// LIBRARY Delta2 Bolt.Disable1= to 3= (Phobos 0.2).
			Library::Delta2::Mark_Bolt(bolt, weapon);
			// LIBRARY Delta4 Bolt.Arcs= (Phobos 0.4).
			Library::Delta4::Mark_Bolt_Arcs(bolt, weapon);
			// LIBRARY Delta6 Bolt.Duration= (Phobos 0.5).
			Library::Delta6::Bolt_Duration(bolt, weapon);
		}
	}
	bolt->Fire(from, to, zAdjust); // 0x4C2A60
	return bolt;
}

// gamemd 0x6FD570 TechnoClass::FireEBolt(AbstractClass *) (?)
EBolt * TechnoClass::FireEBolt(AbstractClass * target)
{
	int const weaponIndex = SelectWeapon(target); // slot 185
	WeaponTypeClass * const weapon = GetWeapon(weaponIndex)->WeaponType;
	CoordStruct flh;
	GetFLH(&flh, weaponIndex, CoordStruct{0, 0, 0}); // slot 44
	EBolt * const bolt = CreateEBolt(target, weapon, flh);
	if (bolt != nullptr && WhatAmI() == AbstractType::Unit && IsAlive) { // +0x90
		UnitClass * const unit = static_cast<UnitClass *>(this);
		if (unit->ElectricBolt == nullptr) { // +0x6DC
			unit->ElectricBolt = bolt;
			bolt->SetOwner(unit, weaponIndex); // 0x4C2BD0
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): a second bolt follows the gun too.
		Library::Delta4::Own_Bolt(this, bolt, weaponIndex);
		// LIBRARY Delta6 Bolt.FollowFLH= (Phobos 0.5).
		Library::Delta6::Follow_Bolt(this, bolt, weaponIndex, weapon);
	}
	return bolt;
}

// gamemd 0x6FD620 TechnoClass::FireRadBeam(AbstractClass *, int) (?)
RadBeam * TechnoClass::FireRadBeam(AbstractClass * target, int kind)
{
	RadBeam * const beam = RadBeam::Allocate(RadBeamType::RadBeam); // 0x659110
	CoordStruct source;
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): the firing weapon's FLH.
		GetFLH(&source, Library::Gamma1::Beam_Weapon(this), CoordStruct{0, 0, 0});
	} else {
		GetFLH(&source, 0, CoordStruct{0, 0, 0}); // slot 44
	}
	CoordStruct drawn;
	GetRenderCoords(&drawn); // slot 43
	int zAdjust = 0;
	if (source.Y != drawn.Y) { // the Y, not the height (quirk kept); no clamp
		Point2D muzzle;
		TacticalClass::Instance->CoordsToScreen(&muzzle, &source);
		Point2D base;
		TacticalClass::Instance->CoordsToScreen(&base, &drawn);
		zAdjust = muzzle.Y - base.Y;
	}
	CoordStruct buffer;
	CoordStruct const to = (target != nullptr && IsObject(target))
		? *static_cast<ObjectClass *>(target)->GetTargetCoords(&buffer)
		: *target->GetCenterCoords(&buffer);
	ColorStruct const color = kind == 1 ? RulesClass::Instance->ChronoBeamColor // +0x1866
		: kind == 2 ? RulesClass::Instance->MagnaBeamColor                      // +0x1869
		: RulesClass::Instance->RadColor;                                       // +0x1830
	beam->SetCoordsSource(source); // 0x6594A0
	beam->SetCoordsTarget(to);     // 0x6594C0
	beam->SetPeriod(15);           // 0x6594E0
	beam->SetAmplitude(40.0);      // 0x6594F0
	beam->SetColor(color);         // 0x659470
	beam->SetZAdjust(zAdjust);     // 0x659490
	if (kind == 2) {
		beam->SetUnknown54(1);    // 0x659540
		beam->SetUnknown58(true); // 0x659550
		if (target != nullptr && IsTechno(target)) {
			TechnoClass * const held = static_cast<TechnoClass *>(target);
			beam->Owner = held;          // +0x04
			held->FiringRadBeam = beam;  // +0x510
		}
	}
	return beam;
}

// gamemd 0x6FD800 TechnoClass::FireRadEruption(int) (?)
void TechnoClass::FireRadEruption(int spread)
{
	CoordStruct buffer;
	CoordStruct const center = *GetCoords(&buffer); // slot 18
	CellStruct const cell{static_cast<short>(center.X / 256), static_cast<short>(center.Y / 256)};
	ColorStruct const color = RulesClass::Instance->RadColor; // +0x1830
	Randomizer & random = Randomizer::Global; // 0x886B88
	for (int i = -1; i <= 1; ++i) {
		for (int j = -1; j <= 1; ++j) {
			if (i == 0 && j == 0) {
				continue;
			}
			CellStruct const there{static_cast<short>(cell.X + static_cast<short>(i * spread)),
				static_cast<short>(cell.Y + static_cast<short>(j * spread))};
			CoordStruct end;
			MapClass::Instance.GetCellAt(there)->GetCellCoords(&end); // 0x5657A0; 0x480A30
			end.X += random.RandomRanged(-128, 128); // 0x65C7E0
			end.Y += random.RandomRanged(-128, 128);
			RadBeam * const beam = RadBeam::Allocate(RadBeamType::Eruption);
			beam->SetColor(color);
			int const period = random.RandomRanged(5, 20);
			int const amplitude = random.RandomRanged(100, 500);
			int const extra = random.RandomRanged(0, 20);
			beam->SetCoordsSource(center);
			beam->SetCoordsTarget(end);
			beam->SetPeriod(period);
			beam->SetAmplitude(static_cast<double>(amplitude));
			beam->SetUnknown48(0.0); // 0x659510
			beam->SetUnknown50(extra); // 0x659530
			// The original also keeps the longest period in a local it
			// never reads.
		}
	}
}

// gamemd 0x70C690 TechnoClass::FireRailgun(CoordStruct *, CoordStruct const &, AbstractClass *, WeaponTypeClass *) (?)
CoordStruct * TechnoClass::FireRailgun(CoordStruct * result, CoordStruct const & source, AbstractClass * target,
	WeaponTypeClass * weapon)
{
	CoordStruct buffer;
	// LIBRARY Delta3 (Phobos 0.3): where the projectile aims (a building's
	// TargetCoordOffset=, a bridge's height).
	CoordStruct const end = Library::Points ? *Library::Delta3::Railgun_End(target, &buffer)
		: *target->GetCoords(&buffer); // slot 18
	// The line, in floats as the original keeps it.
	float const sourceX = FPU::Chop_To_Float(static_cast<double>(source.X));
	float const sourceY = FPU::Chop_To_Float(static_cast<double>(source.Y));
	float const sourceZ = FPU::Chop_To_Float(static_cast<double>(source.Z));
	float const endY = FPU::Chop_To_Float(static_cast<double>(end.Y));
	float const endZ = FPU::Chop_To_Float(static_cast<double>(end.Z));
	double const lineX = FPU::Chop_To_Float(FPU::Chop_Subtract(static_cast<double>(end.X), sourceX));
	double const lineY = FPU::Chop_To_Float(FPU::Chop_Subtract(endY, sourceY));
	double const lineZ = FPU::Chop_To_Float(FPU::Chop_Subtract(endZ, sourceZ));

	bool hitTarget = false;
	DynamicVectorClass<ObjectClass *> hit; // 0x4D0440, then Count 0 and CapacityIncrement 10
	auto list = [&hit](ObjectClass * object) {
		// FindItemIndex and AddItem, inlined.
		if (hit.FindItemIndex(object) == -1) {
			hit.AddItem(object);
		}
	};
	CellStruct lastCell{static_cast<short>(source.X / 256), static_cast<short>(source.Y / 256)};
	CoordStruct point = source;
	for (int step = 0; step < 50; ++step) {
		float const fraction = FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(step),
			static_cast<double>(0x1.4e5e0ap-6f))); // 0x7F4E88, about 1/49
		LerpCoords(&point, &source, &end, fraction); // 0x75F540
		CellStruct const cell{static_cast<short>(point.X / 256), static_cast<short>(point.Y / 256)};
		if (cell.X == lastCell.X && cell.Y == lastCell.Y) {
			continue;
		}
		lastCell = cell;
		CellClass * const here = MapClass::Instance.GetCellAt(lastCell); // 0x5657A0
		ObjectClass * object = ((here->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0 // +0x140
			&& point.Z >= (here->Level + 4) * InitialValues::g_b0eb34) // +0x11B; 0xB0EB34, the level height
			? here->AltObject   // +0xE8
			: here->FirstObject; // +0xE4
		for (; object != nullptr; object = object->NextObject) { // +0x30
			if (object == this) {
				continue;
			}
			if (object == target) {
				hitTarget = true;
			}
			if (!IsTechno(object)) {
				continue;
			}
			// How far the techno stands from the line: its offset from the
			// source crossed with the line, crossed with the line again,
			// dotted with the offset, over that vector's length. A building
			// counts as on the line.
			double distance = 0.0;
			if (object->WhatAmI() != AbstractType::Building) {
				CoordStruct const & at = object->Location; // +0x9C
				double const offsetX = FPU::Chop_Subtract(static_cast<double>(at.X), sourceX);
				double const offsetY = FPU::Chop_Subtract(FPU::Chop_To_Float(static_cast<double>(at.Y)), sourceY);
				double const offsetZ = FPU::Chop_Subtract(FPU::Chop_To_Float(static_cast<double>(at.Z)), sourceZ);
				double const crossX = FPU::Chop_Subtract(FPU::Chop_Multiply(offsetY, lineZ), FPU::Chop_Multiply(offsetZ, lineY));
				double const crossY = FPU::Chop_Subtract(FPU::Chop_Multiply(offsetZ, lineX), FPU::Chop_Multiply(lineZ, offsetX));
				double const crossZ = FPU::Chop_Subtract(FPU::Chop_Multiply(lineY, offsetX), FPU::Chop_Multiply(offsetY, lineX));
				float const normalX = FPU::Chop_To_Float(FPU::Chop_Subtract(FPU::Chop_Multiply(crossY, lineZ),
					FPU::Chop_Multiply(crossZ, lineY)));
				float const normalY = FPU::Chop_To_Float(FPU::Chop_Subtract(FPU::Chop_Multiply(crossZ, lineX),
					FPU::Chop_Multiply(lineZ, crossX)));
				double const normalZ = FPU::Chop_Subtract(FPU::Chop_Multiply(crossX, lineY), FPU::Chop_Multiply(crossY, lineX));
				float const dot = FPU::Chop_To_Float(FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(normalZ, offsetZ),
					FPU::Chop_Multiply(normalY, offsetY)), FPU::Chop_Multiply(normalX, offsetX)));
				double const normalLength = Math::sqrt(FPU::Chop_Add(FPU::Chop_Add(
					FPU::Chop_Multiply(normalX, normalX), FPU::Chop_Multiply(normalZ, normalZ)),
					FPU::Chop_Multiply(normalY, normalY))); // 0x4CAC40
				distance = std::abs(FPU::Chop_Divide(dot, normalLength));
			}
			// Unordered (a zero-length normal) counts as close enough.
			bool const close = !(distance >= static_cast<double>(RulesClass::Instance->RailgunDamageRadius)); // +0x494
			if (close || object == target) {
				list(object);
			}
		}
		if (MapClass::Instance.GetZPos(point) > point.Z) { // 0x578080
			// Into the ground: the shot ends here and nothing listed is
			// damaged (quirk kept); a destroyable cliff may collapse.
			if (MapClass::Instance.GetTargetCell(Point2D{point.X, point.Y})->Tile_Is_DestroyableCliff() // 0x565730; 0x486900
				&& ScenarioClass::Instance->Random.RandomRanged(0, 99) < RulesClass::Instance->CollapseChance) { // +0x17CC
				MapClass::Instance.DestroyCliff(MapClass::Instance.GetTargetCell(Point2D{point.X, point.Y})); // 0x581140
			}
			if constexpr (Library::Points) {
				// LIBRARY Delta4 (Phobos 0.4): what was passed is damaged.
				Library::Delta4::Railgun_Damage(this, weapon, hit.Items, hit.Count, target);
			}
			*result = point;
			return result;
		}
	}
	if (!hitTarget && target != nullptr && IsObject(target)) {
		list(static_cast<ObjectClass *>(target));
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma9 AmbientDamage=0 railguns (Ares 0.D): no damage
		// step at all.
		if (Library::Gamma9::Skips_Ambient(weapon->AmbientDamage)) {
			hit.Clear();
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 AmbientDamage.Warhead=, .IgnoreTarget= (Phobos 0.4).
		if (Library::Delta4::Railgun_Damage(this, weapon, hit.Items, hit.Count, target)) {
			hit.Clear();
		}
	}
	for (int i = 0; i < hit.Count; ++i) {
		int damage = weapon->AmbientDamage; // +0x98
		hit.Items[i]->ReceiveDamage(&damage, 0, weapon->Warhead, this, false, false, nullptr); // slot 91
	}
	if (target->WhatAmI() == AbstractType::Cell && static_cast<CellClass *>(target)->Tile_Is_DestroyableCliff()
		&& ScenarioClass::Instance->Random.RandomRanged(0, 99) < RulesClass::Instance->CollapseChance) {
		MapClass::Instance.DestroyCliff(static_cast<CellClass *>(target));
	}
	*result = end;
	return result;
}

// gamemd 0x70BCB0 TechnoClass::GetLeadAimCoords(CoordStruct *) (?)
CoordStruct * TechnoClass::GetLeadAimCoords(CoordStruct * result)
{
	CoordStruct aim{0, 0, 0}; // 0xB0EA90
	if (Target != nullptr) { // +0x2B4
		Target->GetCenterCoords(&aim); // slot 22
		if constexpr (Library::Points) {
			// LIBRARY Delta3 (Phobos 0.3): a building's TargetCoordOffset=.
			Library::Delta3::Building_Aim(Target, &aim);
		}
		if (Target->WhatAmI() == AbstractType::Unit) {
			UnitClass * const unit = static_cast<UnitClass *>(Target);
			// A missing locomotor is _com_issue_error(E_POINTER) in the
			// original; here it counts as not moving.
			if (unit->Locomotor != nullptr && unit->Locomotor->Is_Moving()) { // +0x674
				int const speed = unit->GetCurrentSpeed(); // slot 334
				int const distance = DistanceFrom3D(Target); // 0x5F6360
				WeaponStruct * const turret = GetTurretWeapon(); // slot 253
				if (turret != nullptr && turret->WeaponType != nullptr) {
					int const shotSpeed = turret->WeaponType->GetSpeed(distance); // 0x773070
					int const lead = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Divide(static_cast<double>(distance),
						FPU::Chop_Multiply(static_cast<double>(shotSpeed), 0.9)), static_cast<double>(speed))); // 0x7F4E80
					double const heading = RadiansFromRaw(unit->PrimaryFacing.Current().Raw); // +0x388
					aim.Y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(aim.Y),
						FPU::Chop_Multiply(Math::sin(heading), static_cast<double>(lead))));
					aim.X = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(heading), static_cast<double>(lead)),
						static_cast<double>(aim.X)));
				}
			}
		}
	}
	*result = aim;
	return result;
}

// gamemd 0x70D590 TechnoClass::UseHighArc(int) (?)
bool TechnoClass::UseHighArc(int weaponIndex)
{
	WeaponTypeClass * const weapon = GetWeapon(weaponIndex)->WeaponType; // slot 254
	if (weapon == nullptr) {
		return true;
	}
	if (weapon->Lobber) { // +0x12E
		return true;
	}
	if (Target == nullptr) {
		return false;
	}
	CoordStruct buffer;
	int const above = Target->GetCoords(&buffer)->Z - Location.Z; // slot 18
	if (above <= 0) {
		return false;
	}
	CoordStruct const there = *Target->GetCoords(&buffer);
	int const dx = Location.X - there.X;
	int const dy = Location.Y - there.Y;
	int const flat = FPU::Ftol(Math::sqrt(FPU::Chop_Add(
		FPU::Chop_Multiply(static_cast<double>(dx), static_cast<double>(dx)),
		FPU::Chop_Multiply(static_cast<double>(dy), static_cast<double>(dy)))));
	return flat < above;
}

// gamemd 0x70FD70 TechnoClass::StartDraining(TechnoClass *) (?)
void TechnoClass::StartDraining(TechnoClass * target)
{
	if (target == nullptr || GetCell()->GetBuilding() != target) { // slot 111; 0x47C520
		return;
	}
	target->DrainingMe = this; // +0x1D0
	DrainTarget = target;      // +0x1CC
	target->Owner->RecheckPower = true; // +0x21C; +0x5778
	if (target->CaptureManager != nullptr) { // +0x2BC
		target->CaptureManager->FreeAll(); // 0x472140
	}
	// operator new(0x1C8) and the constructor (0x421EA0).
	// LIBRARY Delta6 DrainAnimationType= per drainer type (Phobos 0.5);
	// none, no animation.
	CoordStruct buffer;
	AnimTypeClass * const drainType = Library::Points
		? Library::Delta6::Drain_Anim(this, RulesClass::Instance->DrainAnimationType)
		: RulesClass::Instance->DrainAnimationType; // +0x31C
	DrainAnim = !Library::Points || drainType != nullptr
		? GameNew<AnimClass>(drainType, *GetCoords(&buffer), 0, 1, 0x600u, 0, false)
		: nullptr; // +0x1D4
	if (DrainAnim != nullptr) {
		DrainAnim->SetOwnerObject(this); // 0x424B50
	}
	if (IsFoot(this) && static_cast<FootClass *>(this)->Team != nullptr) {
		static_cast<FootClass *>(this)->Team->LiberateMember(static_cast<FootClass *>(this), -1, true); // 0x6EA870
	}
}

// gamemd 0x6FDA00 TechnoClass::vt_entry_2C8(DirStruct *, AbstractClass *)
DirStruct * TechnoClass::vt_entry_2C8(DirStruct * result, AbstractClass * target)
{
	// The type's FireAngle (+0x3D0) is read as a byte into the high byte
	// of the default; the stack word above it is never written (here 0).
	unsigned const fireAngle = static_cast<unsigned char>(GetTechnoType()->FireAngle); // slot 33
	DirStruct direction{static_cast<unsigned short>(fireAngle << 8), 0};
	if (target == nullptr) {
		*result = direction;
		return result;
	}
	CoordStruct aimBuffer;
	CoordStruct const aim = *GetLeadAimCoords(&aimBuffer); // 0x70BCB0
	int const weaponIndex = GetTechnoType()->HasMultipleTurrets() ? CurrentWeaponNumber : 0; // 0x717880; +0x138
	CoordStruct launchBuffer;
	CoordStruct const * const launch = vt_entry_300(&launchBuffer, weaponIndex); // slot 192
	int const dx = aim.X - launch->X;
	int const dy = aim.Y - launch->Y;
	int const dz = aim.Z - launch->Z;
	WeaponTypeClass * const weapon = GetWeapon(weaponIndex)->WeaponType; // slot 254
	if constexpr (Fixes::Enabled) {
		// FIX AimDirectionNoWeapon: the executable reads the projectile
		// through the missing weapon (a fault); this answers the default.
		if (weapon == nullptr) {
			*result = direction;
			return result;
		}
	}
	double gravity = static_cast<double>(RulesClass::Instance->Gravity); // +0x16B8
	if (weapon->Projectile != nullptr && weapon->Projectile->Floater) { // +0xA0; +0x295
		gravity = Game::GetFloaterGravity(); // 0x48ACF0
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta3 [Projectile] Gravity= (Phobos 0.3).
		gravity = Library::Delta3::Bullet_Gravity(weapon->Projectile, gravity);
	}
	// pow(d, 2.0) (0x7C8FB0, std::pow per library.tsv; the squares of
	// map distances are exact), X's then Y's, added.
	double const squares = FPU::Chop_Add(std::pow(static_cast<double>(dx), 2.0), std::pow(static_cast<double>(dy), 2.0));
	int const distance = FPU::Ftol(Math::sqrt(squares)); // 0x4CAC40, 0x7C5F00
	int const speed = weapon->GetSpeed(distance); // 0x773070
	bool const high = UseHighArc(weaponIndex); // 0x70D590
	if (!Ballistics::FindDirection(high, speed, distance, dz, gravity, &direction)) { // 0x48A8D0
		// Assembled in the target argument's slot, where the weapon index
		// was kept: its high half is the padding.
		result->Raw = 0xE000;
		result->Padding = static_cast<unsigned short>(static_cast<unsigned>(weaponIndex) >> 16);
		return result;
	}
	*result = direction;
	return result;
}
