// BuildingClass's missile mission (wave 19a, foundation): the nuclear silo's
// and the EMP cannon's launch, and the pitch a building aims with (vtable
// slot 178).

#include "building/buildingclass.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/alpha2.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "super/superweapontypeclass.h"
#include "tactical/tacticalclass.h"
#include "trajectory/ballistics.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace {

// Frames from minutes of 900 frames (0x7E27F8), truncated (_ftol).
int Frames(double minutes)
{
	return FPU::Ftol(FPU::Chop_Multiply(minutes, 900.0));
}

// The zero cell (0x89C818, storage nothing initializes): no EMP target.
CellStruct const NoCell{0, 0};

// pi / 2 (0x7E2820) and -65536 / (2 pi) (0x7E2818) turn radians into a
// facing's 16 bits; -2 pi / 65536 (0x7E2810) turns them back.
double const QuarterTurn = 0x1.921fb54442d18p+0;
double const UnitsPerRadian = -0x1.45f07af68ecefp+13;
double const RadiansPerUnit = -0x1.9222d989f5e57p-14;

// atan2(y, x) as a facing: less a quarter turn, scaled, truncated (_ftol)
// and kept as a signed word.
short FacingOf(double y, double x)
{
	return static_cast<short>(FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(Math::atan2(y, x), QuarterTurn), UnitsPerRadian))); // 0x4CAE30
}

// A facing (sign-extended) less 0x3FFF, in radians (fild, fmul).
double RadiansOf(short raw)
{
	return FPU::Chop_Multiply(static_cast<double>(static_cast<int>(raw) - 0x3FFF), RadiansPerUnit);
}

// Whether a facing is not yet `wanted`: the 16-bit difference, sign-
// extended, has a size above 0.
bool Differs(DirStruct const & current, DirStruct const & wanted)
{
	return std::abs(static_cast<int>(static_cast<short>(current.Raw - wanted.Raw))) > 0;
}

} // namespace

// gamemd 0x43E940 BuildingClass::vt_entry_2C8(DirStruct *, AbstractClass *)
DirStruct * BuildingClass::vt_entry_2C8(DirStruct * result, AbstractClass * target)
{
	if (GetWeapon(0)->WeaponType->IsLaser) { // slot 254; +0x149
		GetTechnoType(); // slot 33, its answer unused
		if (target == nullptr) {
			*result = BarrelFacing.Current(); // +0x370; 0x4C93D0
			return result;
		}
		CoordStruct aimBuffer;
		CoordStruct const aim = *GetLeadAimCoords(&aimBuffer); // 0x70BCB0
		int const flhZ = GetWeapon(0)->FLH.Z; // slot 254; +0x0C
		CoordStruct renderBuffer;
		CoordStruct const render = *GetRenderCoords(&renderBuffer); // slot 43
		Point2D const position = Type->BuildingAnim[static_cast<int>(BuildingAnimSlot::Turret)].Position; // +0x11E0
		Point2D shift;
		TacticalClass::Instance->ApplyMatrix_Pixel(&shift, &position); // 0x887324; 0x6D2070
		int const dx = aim.X - (render.X + shift.X);
		int const dy = aim.Y - (render.Y + shift.Y);
		int const dz = aim.Z - (render.Z + flhZ);
		if (dz == 0) {
			// Only the word is stored: the buffer's padding stays.
			result->Raw = 0x4000;
			return result;
		}
		// The level distance from the integer squares (imul, wrapping),
		// then the full one from the squares in doubles: X, Z, then Y.
		unsigned const levelSquares = static_cast<unsigned>(dy) * static_cast<unsigned>(dy) + static_cast<unsigned>(dx) * static_cast<unsigned>(dx);
		double const level = Math::sqrt(static_cast<double>(static_cast<int>(levelSquares))); // 0x4CAC40
		double const x = static_cast<double>(dx);
		double const y = static_cast<double>(dy);
		double const z = static_cast<double>(dz);
		int const distance = FPU::Ftol(Math::sqrt(FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(x, x), FPU::Chop_Multiply(z, z)),
			FPU::Chop_Multiply(y, y)))); // 0x7C5F00
		double ratio = FPU::Chop_Divide(level, static_cast<double>(distance));
		if (ratio > 1.0) { // 0x7E1718; fcomp: smaller, equal or unordered keep it
			ratio = 1.0;
		}
		// asin, times 16384 (0x7E4418) and 2 / pi (0x7E4410).
		int const angle = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Multiply(Math::asin(ratio), 16384.0), 0x1.45f306dc9c883p-1)); // 0x4CAD80
		// Assembled over the full distance's dword: its high half is the
		// padding. Aiming down mirrors the angle (0x8000 less it).
		result->Raw = static_cast<unsigned short>(dz < 0 ? 0x8000 - angle : angle);
		result->Padding = static_cast<unsigned short>(static_cast<unsigned>(distance) >> 16);
		return result;
	}

	if (Type->EMPulseCannon) { // +0x16C3
		// `target` is a cell here (the only caller, Mission_Missile).
		CoordStruct heightBuffer;
		MapClass::Instance.GetZPos(*target->GetCoords(&heightBuffer)); // slot 18; 0x578080, its answer unused
		CoordStruct centreBuffer;
		CoordStruct const centre = *target->GetCoords(&centreBuffer);
		CoordStruct flhBuffer;
		CoordStruct const flh = *GetFLH(&flhBuffer, 0, CoordStruct{0, 0, 0}); // slot 44
		// The heading to the target is worked out and dropped.
		Math::atan2(static_cast<double>(flh.Y) - static_cast<double>(centre.Y),
			static_cast<double>(centre.X) - static_cast<double>(flh.X)); // 0x4CAE30
		// LIBRARY Delta4 (Phobos 0.4): the projectile's gravity and the
		// FLH; here and in Mission_Missile.
		int const speed = Ballistics::SpeedForRange(DistanceFrom3D(target),
			Library::Points ? Library::Delta4::Pulse_Gravity(this, static_cast<double>(RulesClass::Instance->Gravity))
							: static_cast<double>(RulesClass::Instance->Gravity)); // 0x5F6360; +0x16B8; 0x48AB90
		CoordStruct launchBuffer;
		CoordStruct const launch = Library::Points ? Library::Delta4::Pulse_Launch(this, *vt_entry_300(&launchBuffer, 0))
												   : *vt_entry_300(&launchBuffer, 0); // slot 192
		CoordStruct thereBuffer;
		CoordStruct const there = *target->GetCoords(&thereBuffer);
		int const dx = there.X - launch.X;
		int const dy = there.Y - launch.Y;
		int const dz = there.Z - launch.Z;
		unsigned const levelSquares = static_cast<unsigned>(dy) * static_cast<unsigned>(dy) + static_cast<unsigned>(dx) * static_cast<unsigned>(dx);
		double const squares = static_cast<double>(static_cast<int>(levelSquares));
		// The answer's stack words are not written before (here 0).
		DirStruct direction{0, 0};
		double const gravity = Library::Points
			? Library::Delta4::Pulse_Gravity(this, static_cast<double>(RulesClass::Instance->Gravity))
			: static_cast<double>(RulesClass::Instance->Gravity);
		int const distance = FPU::Ftol(Math::sqrt(squares));
		bool const high = UseHighArc(0); // 0x70D590
		if (!Ballistics::FindDirection(high, speed, distance, dz, gravity, &direction)) { // 0x48A8D0
			// Again at 10/8 of the speed (truncated toward zero); its
			// answer is not looked at.
			int const again = FPU::Ftol(Math::sqrt(squares));
			bool const highAgain = UseHighArc(0);
			Ballistics::FindDirection(highAgain, speed * 10 / 8, again, dz,
				Library::Points ? Library::Delta4::Pulse_Gravity(this, static_cast<double>(RulesClass::Instance->Gravity))
								: static_cast<double>(RulesClass::Instance->Gravity), &direction);
		}
		*result = direction;
		return result;
	}

	DirStruct buffer;
	*result = *TechnoClass::vt_entry_2C8(&buffer, target); // 0x6FDA00
	return result;
}

// gamemd 0x44C980 BuildingClass::Mission_Missile()
int BuildingClass::Mission_Missile()
{
	if (Type->NukeSilo && static_cast<unsigned>(MissionStatus) <= 4) { // +0x16BA; +0xBC
		switch (MissionStatus) {
		case 0: {
			IsReadyToCommence = false; // +0x6DD
			BeginMode(2); // 0x447780
			MissionStatus = 1;
			CellClass * const cell = MapClass::Instance.GetCellAt(Owner->NukeTarget); // +0x21C, +0x5784; 0x5657A0
			HouseClass * const owner = Owner;
			// The array is indexed with the answer unchecked: without a
			// PSIWARN type, the word before it.
			int const index = AnimTypeClass::FindIndex("PSIWARN"); // 0x81907C; 0x427CB0
			AnimTypeClass * type;
			if constexpr (Fixes::Enabled) {
				// FIX BuildingMissileNoPsiWarn: the executable reads the
				// word before the animation type array when there is no
				// PSIWARN type; this gives the animation no type.
				type = index >= 0 ? AnimTypeClass::ArrayItems[index] : nullptr; // 0x8B4154
			} else {
				type = AnimTypeClass::ArrayItems[index]; // 0x8B4154
			}
			if constexpr (Library::Points) {
				// LIBRARY Alpha2 NewNuke (1.05b): a clone's PsiWarning (the
				// silo holds the clone's index).
				if (AnimTypeClass * const warning = Library::Alpha2::Nuke_Psi_Warning(FiringSWType)) {
					type = warning;
				}
			}
			CoordStruct coordsBuffer;
			CoordStruct const at = *cell->GetCoords(&coordsBuffer); // slot 18
			AnimClass * const anim = GameNew<AnimClass>(type, at, 0, 1, 0x600u, 0, false); // operator new(0x1C8), 0x421EA0
			// Set up unchecked: a failed allocation is called through.
			bool made = true;
			if constexpr (Fixes::Enabled) {
				// FIX PsiWarnAllocFailed: the executable calls and writes
				// through a failed allocation of the PSIWARN animation (a
				// fault); this sets nothing up then.
				made = anim != nullptr;
			}
			if (made) {
				anim->SetAttachedBullet(nullptr); // 0x424C90
				anim->SetOwnerHouse(owner);       // 0x424CA0
				anim->Invisible = true;           // +0x19D
			}
			PsiWarnAnim = anim; // +0x54C
		}
			[[fallthrough]];
		case 1:
			if (IsReadyToCommence) {
				BeginMode(4);
				MissionStatus = 2;
			}
			[[fallthrough]];
		case 2: {
			if constexpr (Library::Points) {
				// LIBRARY Alpha2 NewNuke (1.05b): a clone's missile, its
				// Projectile in place of its weapon's and its TakeOff in
				// place of the rules', kept with the clone.
				if (Library::Alpha2::Is_Nuke_Clone_At(FiringSWType)) {
					CellClass * const target = MapClass::Instance.GetCellAt(Owner->NukeTarget);
					WeaponTypeClass * const weapon = SuperWeaponTypeClass::ArrayItems[FiringSWType]->WeaponType;
					BulletTypeClass * const projectile =
						weapon != nullptr ? Library::Alpha2::Nuke_Projectile(FiringSWType, weapon->Projectile) : nullptr;
					BulletClass * const bullet = projectile != nullptr
						? projectile->CreateBullet(target, this, weapon->Damage, weapon->Warhead, 0xFF,
							Library::Delta3::Nuke_Bright(weapon, true)) // LIBRARY Delta3 Bright= (Phobos 0.3)
						: nullptr;
					if (bullet == nullptr) {
						return 1;
					}
					Library::Alpha2::Tag_Nuke(bullet, FiringSWType, false);
					bullet->SetWeaponType(weapon);
					if (PsiWarnAnim != nullptr) {
						PsiWarnAnim->SetAttachedBullet(bullet);
						PsiWarnAnim = nullptr;
					}
					bullet->Limbo();
					CoordStruct flhBuffer;
					CoordStruct const flh = *GetFLH(&flhBuffer, 0, CoordStruct{0, 0, 0});
					double const angle = 0x1.921c90fe8fbdap+0;
					double const sine = Math::sin(angle);
					Vector3D<double> velocity{0.0, 0.0, 0.0};
					velocity.Y = FPU::Chop_Multiply(FPU::Chop_Multiply(Math::cos(angle), sine), 10.0);
					double const cosine = Math::cos(angle);
					velocity.X = FPU::Chop_Multiply(FPU::Chop_Multiply(Math::cos(angle), cosine), 10.0);
					velocity.Z = FPU::Chop_Multiply(Math::sin(angle), 10.0);
					if (!bullet->MoveTo(flh, velocity)) {
						delete bullet;
						MissionStatus = 3;
						return 1;
					}
					AnimTypeClass * const takeOffType =
						Library::Alpha2::Nuke_Take_Off(FiringSWType, RulesClass::Instance->NukeTakeOff);
					if (takeOffType != nullptr) {
						AnimClass * const takeOff = GameNew<AnimClass>(takeOffType, flh, 0, 1, 0x600u, 0, false);
						if (takeOff != nullptr) {
							takeOff->ZAdjust = -100;
						}
					}
					MissionStatus = 3;
					return 1;
				}
			}
			CoordStruct ours;
			GetCoords(&ours); // slot 18, its answer unused
			CellClass * const target = MapClass::Instance.GetCellAt(Owner->NukeTarget);
			// The superweapon types are indexed with FiringSWType unchecked,
			// and the weapon and its projectile read through unchecked.
			WeaponTypeClass * weapon = nullptr;
			BulletClass * bullet = nullptr;
			if constexpr (Fixes::Enabled) {
				// FIX BuildingMissileSiloNoWeapon: the executable indexes
				// the superweapon types with FiringSWType unchecked (-1:
				// the word before the array) and reads through a missing
				// weapon or projectile (a fault); this makes no projectile
				// then (as when the factory fails).
				if (FiringSWType >= 0 && FiringSWType < SuperWeaponTypeClass::Array.Count) { // +0x5F8
					weapon = SuperWeaponTypeClass::ArrayItems[FiringSWType]->WeaponType; // 0xA8E334; +0x9C
				}
				if (weapon != nullptr && weapon->Projectile != nullptr) {
					bullet = weapon->Projectile->CreateBullet(target, this, weapon->Damage, weapon->Warhead, 0xFF,
					Library::Points ? Library::Delta3::Nuke_Bright(weapon, true) : true); // +0xA0, +0xA4, +0xAC; 0x46B050; LIBRARY Delta3 Bright= (Phobos 0.3)
				}
			} else {
				weapon = SuperWeaponTypeClass::ArrayItems[FiringSWType]->WeaponType; // +0x5F8; 0xA8E334; +0x9C
				bullet = weapon->Projectile->CreateBullet(target, this, weapon->Damage, weapon->Warhead, 0xFF,
					Library::Points ? Library::Delta3::Nuke_Bright(weapon, true) : true); // +0xA0, +0xA4, +0xAC; 0x46B050; LIBRARY Delta3 Bright= (Phobos 0.3)
			}
			if (bullet == nullptr) {
				return 1;
			}
			bullet->SetWeaponType(weapon); // 0x46B260
			if (PsiWarnAnim != nullptr) {
				PsiWarnAnim->SetAttachedBullet(bullet);
				PsiWarnAnim = nullptr;
			}
			bullet->Limbo(); // slot 53
			CoordStruct flhBuffer;
			CoordStruct const flh = *GetFLH(&flhBuffer, 0, CoordStruct{0, 0, 0}); // slot 44
			// Straight up: an angle a hair under pi / 2 (0x3FF921C90FE8FBDA,
			// pushed as an immediate), each product times 10 (0x7E44A8).
			double const angle = 0x1.921c90fe8fbdap+0;
			double const sine = Math::sin(angle); // 0x4CACB0
			Vector3D<double> velocity{0.0, 0.0, 0.0};
			velocity.Y = FPU::Chop_Multiply(FPU::Chop_Multiply(Math::cos(angle), sine), 10.0); // 0x4CAD00
			double const cosine = Math::cos(angle);
			velocity.X = FPU::Chop_Multiply(FPU::Chop_Multiply(Math::cos(angle), cosine), 10.0);
			velocity.Z = FPU::Chop_Multiply(Math::sin(angle), 10.0);
			if (!bullet->MoveTo(flh, velocity)) { // slot 124
				delete bullet; // slot 8 with 1
				MissionStatus = 3;
				return 1;
			}
			AnimClass * const takeOff = GameNew<AnimClass>(RulesClass::Instance->NukeTakeOff, flh, 0, 1, 0x600u, 0, false); // +0x98
			// Written unchecked: a failed allocation stores into address
			// 0x100.
			bool took = true;
			if constexpr (Fixes::Enabled) {
				// FIX NukeTakeOffAllocFailed: the executable writes ZAdjust
				// through a failed allocation of NukeTakeOff (address 0x100,
				// a fault); this writes nothing then.
				took = takeOff != nullptr;
			}
			if (took) {
				takeOff->ZAdjust = -100; // +0x100
			}
			MissionStatus = 3;
			return 1;
		}
		case 3:
			BeginMode(5);
			MissionStatus = 4;
			return 6;
		case 4:
			BeginMode(1);
			QueueMission(Mission::Guard, false); // slot 122
			return 60;
		}
	}

	if (FiringSWType != -1) {
		Fire(MapClass::Instance.GetCellAt(Owner->NukeTarget), 0); // slot 243
		QueueMission(Mission::Guard, false);
	}

	if (Type->EMPulseCannon && static_cast<unsigned>(MissionStatus) <= 3) { // +0x16C3
		switch (MissionStatus) {
		case 0: {
			DirStruct bodyBuffer;
			DirStruct const body = *FireAngleTo(&bodyBuffer, MapClass::Instance.GetCellAt(Owner->EMPTarget)); // slot 314; +0x5780
			DirStruct barrelBuffer;
			DirStruct const barrel = *vt_entry_2C8(&barrelBuffer, MapClass::Instance.GetCellAt(Owner->EMPTarget)); // slot 178
			if (Differs(PrimaryFacing.Current(), body)) { // +0x388; 0x4C93D0
				PrimaryFacing.SetDesired(body); // 0x4C9220
				return 1;
			}
			if (Differs(BarrelFacing.Current(), barrel)) { // +0x370
				BarrelFacing.SetDesired(barrel);
				return 1;
			}
			MissionStatus = 1;
			return 1;
		}
		case 1: {
			if constexpr (Library::Points) {
				// LIBRARY Gamma6 EMPulse.PulseBall=, EMPulse.PulseDelay=
				// (Ares 0.8): the launching weapon's ball (none: none; no
				// such type: none) and delay.
				if (Library::Gamma6::In_Series()) {
					if (AnimTypeClass * const ball = Library::Gamma6::Pulse_Ball(this)) {
						CoordStruct ballBuffer;
						GameNew<AnimClass>(ball, *GetFLH(&ballBuffer, 0, CoordStruct{0, 0, 0}), 0, 1, 0x600u, 0, false);
					}
					MissionStatus = 2;
					return Library::Gamma6::Pulse_Delay(this);
				}
			}
			// The array is indexed with the answer unchecked: without a
			// PULSBALL type, the word before it.
			int const index = AnimTypeClass::FindIndexUnlessNone("PULSBALL"); // 0x819070; 0x422B20
			AnimTypeClass * type;
			if constexpr (Fixes::Enabled) {
				// FIX BuildingMissileNoPulsBall: the executable reads the
				// word before the animation type array when there is no
				// PULSBALL type; this gives the animation no type.
				type = index >= 0 ? AnimTypeClass::ArrayItems[index] : nullptr;
			} else {
				type = AnimTypeClass::ArrayItems[index];
			}
			CoordStruct flhBuffer;
			CoordStruct const flh = *GetFLH(&flhBuffer, 0, CoordStruct{0, 0, 0}); // slot 44
			GameNew<AnimClass>(type, flh, 0, 1, 0x600u, 0, false);
			MissionStatus = 2;
			return 32;
		}
		case 2: {
			WeaponTypeClass * const weapon = GetWeapon(0)->WeaponType; // slot 254
			CellClass * const cell = MapClass::Instance.GetCellAt(Owner->EMPTarget);
			CellClass * const aimed = MapClass::Instance.GetCellAt(Owner->EMPTarget); // asked again for the arc
			if (Unsorted::ArmageddonMode || Owner->EMPTarget == NoCell) { // 0xA8ED6B
				BeginMode(1);
				QueueMission(Mission::Guard, false);
				return 60;
			}
			DirStruct pitchBuffer;
			BarrelFacing.SetDesired(*vt_entry_2C8(&pitchBuffer, cell)); // slot 178
			CoordStruct flhBuffer;
			CoordStruct const flh = *GetFLH(&flhBuffer, 0, CoordStruct{0, 0, 0});
			// The middle of the target cell.
			int const tx = Owner->EMPTarget.X * 256 + 128;
			int const ty = Owner->EMPTarget.Y * 256 + 128;
			MapClass::Instance.GetZPos(CoordStruct{tx, ty, 0}); // 0x578080, its answer unused
			short const heading = FacingOf(static_cast<double>(flh.Y) - static_cast<double>(ty),
				static_cast<double>(tx) - static_cast<double>(flh.X));
			int const speed = Ballistics::SpeedForRange(DistanceFrom3D(cell),
				Library::Points ? Library::Delta4::Pulse_Gravity(this, static_cast<double>(RulesClass::Instance->Gravity))
								: static_cast<double>(RulesClass::Instance->Gravity)); // 0x5F6360; 0x48AB90
			// A missing weapon or projectile is read through.
			BulletClass * bullet = nullptr;
			if constexpr (Fixes::Enabled) {
				// FIX BuildingMissileEMPNoWeapon: the executable reads
				// through a missing weapon or projectile (a fault); this
				// makes no projectile (and the launch fails below).
				if (weapon != nullptr && weapon->Projectile != nullptr) {
					bullet = weapon->Projectile->CreateBullet(cell, this, weapon->Damage, weapon->Warhead, speed * 3 / 4, weapon->Bright); // +0x12F; 0x46B050
				}
			} else {
				bullet = weapon->Projectile->CreateBullet(cell, this, weapon->Damage, weapon->Warhead, speed * 3 / 4, weapon->Bright); // +0x12F; 0x46B050
			}
			if constexpr (Library::Points) {
				// LIBRARY Delta3 (Phobos 0.3): the projectile carries its
				// weapon (its radiation).
				Library::Delta3::Pulse_Weapon(bullet, weapon);
			}

			// A level velocity of 100 (the square root of 10000.0) along
			// the heading; Y points the other way from the angle's.
			double const length = Math::sqrt(10000.0); // 0x4CAC40
			double const theta = RadiansOf(heading);
			Vector3D<double> velocity{100.0, 0.0, 0.0};
			velocity.X = FPU::Chop_Multiply(Math::cos(theta), length);
			velocity.Y = -FPU::Chop_Multiply(Math::sin(theta), length);
			// fcomp: equal (or unordered) for each of the three.
			auto const zero = [](double value) { return value == 0.0 || value != value; };
			if (zero(velocity.X) && zero(velocity.Y) && zero(velocity.Z)) {
				velocity.X = 100.0;
			}
			// Scaled to the speed: the squares X, Z, then Y.
			double const ratio = FPU::Chop_Divide(static_cast<double>(speed),
				Math::sqrt(FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(velocity.X, velocity.X), FPU::Chop_Multiply(velocity.Z, velocity.Z)),
					FPU::Chop_Multiply(velocity.Y, velocity.Y))));
			velocity.X = FPU::Chop_Multiply(ratio, velocity.X);
			velocity.Y = FPU::Chop_Multiply(ratio, velocity.Y);
			velocity.Z = FPU::Chop_Multiply(ratio, velocity.Z);

			// The arc from the muzzle (slot 192) to the cell's centre.
			CoordStruct launchBuffer;
			CoordStruct const launch = Library::Points ? Library::Delta4::Pulse_Launch(this, *vt_entry_300(&launchBuffer, 0))
													   : *vt_entry_300(&launchBuffer, 0);
			CoordStruct thereBuffer;
			CoordStruct const there = *aimed->GetCoords(&thereBuffer); // slot 18
			int const dx = there.X - launch.X;
			int const dy = there.Y - launch.Y;
			int const dz = there.Z - launch.Z;
			unsigned const levelSquares = static_cast<unsigned>(dy) * static_cast<unsigned>(dy) + static_cast<unsigned>(dx) * static_cast<unsigned>(dx);
			double const squares = static_cast<double>(static_cast<int>(levelSquares));
			// The answer's stack words are not written before (here 0).
			DirStruct pitch{0, 0};
			double const gravity = Library::Points
				? Library::Delta4::Pulse_Gravity(this, static_cast<double>(RulesClass::Instance->Gravity))
				: static_cast<double>(RulesClass::Instance->Gravity); // +0x16B8
			int const distance = FPU::Ftol(Math::sqrt(squares));
			bool const high = UseHighArc(0); // 0x70D590
			if (!Ballistics::FindDirection(high, speed, distance, dz, gravity, &pitch)) { // 0x48A8D0
				int const again = FPU::Ftol(Math::sqrt(squares));
				bool const highAgain = UseHighArc(0);
				if (!Ballistics::FindDirection(highAgain, speed * 10 / 8, again, dz,
						Library::Points ? Library::Delta4::Pulse_Gravity(this, static_cast<double>(RulesClass::Instance->Gravity))
										: static_cast<double>(RulesClass::Instance->Gravity), &pitch)) {
					// 0xFA00, assembled over the low dword of the squares'
					// double: its high half is the padding.
					std::uint64_t bits = 0;
					std::memcpy(&bits, &squares, sizeof bits);
					pitch.Raw = 0xFA00;
					pitch.Padding = static_cast<unsigned short>(bits >> 16);
				}
			}

			// The velocity turned to the pitch: X and Y undone from the
			// rise it has (none here, it is level), then turned by the
			// pitch's cosine, Z its sine times the length.
			double const flat = Math::sqrt(FPU::Chop_Add(FPU::Chop_Multiply(velocity.Y, velocity.Y), FPU::Chop_Multiply(velocity.X, velocity.X)));
			double const rise = RadiansOf(FacingOf(velocity.Z, flat));
			double const whole = Math::sqrt(FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(velocity.Y, velocity.Y), FPU::Chop_Multiply(velocity.Z, velocity.Z)),
				FPU::Chop_Multiply(velocity.X, velocity.X)));
			if (!zero(rise)) {
				velocity.X = FPU::Chop_Divide(velocity.X, Math::cos(rise));
				velocity.Y = FPU::Chop_Divide(velocity.Y, Math::cos(rise));
			}
			double const lift = RadiansOf(static_cast<short>(pitch.Raw));
			velocity.X = FPU::Chop_Multiply(Math::cos(lift), velocity.X);
			velocity.Y = FPU::Chop_Multiply(Math::cos(lift), velocity.Y);
			velocity.Z = FPU::Chop_Multiply(Math::sin(lift), whole);

			// The factory's answer is launched unchecked.
			bool launched;
			if constexpr (Fixes::Enabled) {
				// FIX BuildingMissileNoBullet: the executable launches the
				// null answer of a projectile that could not be made (a
				// fault); this goes idle, as a refused launch does
				// (without the release).
				launched = bullet != nullptr && bullet->MoveTo(launch, velocity); // slot 124
			} else {
				launched = bullet->MoveTo(launch, velocity); // slot 124
			}
			if (!launched) {
				if constexpr (Fixes::Enabled) {
					if (bullet != nullptr) {
						bullet->Release(); // IUnknown slot 2
					}
				} else {
					bullet->Release(); // IUnknown slot 2
				}
				BeginMode(1);
				QueueMission(Mission::Guard, false);
				return 60;
			}
			// LIBRARY Delta6 TurretRecoil.Suppress= (Phobos 0.5).
			if (HasTurret() && GetTechnoType()->TurretRecoil // slot 255; slot 33; +0xCA2
				&& !(Library::Points && Library::Delta6::Recoil_Suppressed(weapon))) {
				TurretRecoil.Fire(); // +0x3D8; 0x70ECE0
				BarrelRecoil.Fire(); // +0x3F8
			}
			if (!GetTechnoType()->IsGattling) { // +0xCD5
				unsigned const draw = static_cast<unsigned>(Randomizer::Global.Random()); // 0x886B88; 0x65C780
				// The draw is divided by the count unchecked (a weapon
				// without Report sounds faults).
				bool play = true;
				if constexpr (Fixes::Enabled) {
					// FIX BuildingMissileNoReport: the executable divides
					// the draw by the weapon's Report count, a divide
					// fault for a weapon without Report sounds; this plays
					// nothing then.
					play = weapon->Report.Count != 0; // +0xCC
				}
				if constexpr (Library::Points) {
					// LIBRARY Gamma6 (Ares 0.8): no Report= sound, none
					// played.
					if (Library::Gamma6::In_Series() && weapon->Report.Count == 0) {
						play = false;
					}
				}
				if (play) {
					int const sound = weapon->Report.Items[draw % static_cast<unsigned>(weapon->Report.Count)]; // +0xCC; +0xC0
					CoordStruct soundBuffer;
					VocClass::PlayAt(sound, *GetFLH(&soundBuffer, 0, CoordStruct{0, 0, 0}), nullptr); // 0x7509E0
				}
			}
			MissionStatus = 3;
			return 1;
		}
		case 3:
			// The padding is a stack word not written before (here 0).
			BarrelFacing.SetDesired(DirStruct{0x4000, 0});
			BeginMode(1);
			QueueMission(Mission::Guard, false);
			return 60;
		}
	}

	return Frames(GetMissionControl()->Rate); // 0x5B3A00; +0x10
}
