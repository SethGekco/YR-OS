// BulletClass: the blast and what it sets off. Converted from the
// disassembly where the pseudocode loses the objects of the virtual calls
// and the order of the x87 arithmetic.
#include "bullet/bulletclass.h"

#include <bit>
#include <cstdint>

#include "anim/animclass.h"
#include "anim/nukestrike.h"
#include "airstrike/airstrikeclass.h"
#include "audio/vocclass.h"
#include "bomb/bombclass.h"
#include "bomb/bomblistclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletmath.h"
#include "capture/capturemanagerclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/game.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "library/alpha2.h"
#include "library/alpha4.h"
#include "library/alpha6.h"
#include "library/alpha7.h"
#include "library/beta4.h"
#include "library/delta1.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma10.h"
#include "library/gamma11.h"
#include "library/gamma2.h"
#include "library/gamma4.h"
#include "library/gamma5.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "library/performanceworld.h"
#include "map/mapclass.h"
#include "parasite/parasiteclass.h"
#include "radsite/radsiteclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "temporal/temporalclass.h"
#include "trigger/tagclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"
#include "voxelanim/voxelanimclass.h"

namespace {

// This file's copy of the height of a cell level (0x89DE70, 104 leptons).
int & LevelHeightCopy = InitialValues::g_89de70;

// The angle an airburst's bomblets and the nuke fall at (above the
// horizontal; both point down), and the radians of one step of the
// 65,536-step circle, negated (0x7E2810).
double const AirburstPitch = std::bit_cast<double>(std::uint64_t{0x4012D9891049EE22}); // 4.7124369..., about 3 pi / 2
double const NukePitch = std::bit_cast<double>(std::uint64_t{0x3FF921C90FE8FBDA});     // 1.5707483..., about pi / 2
double const NegativeStepRadians = std::bit_cast<double>(std::uint64_t{0xBF19222D989F5E57}); // -2 pi / 65536

// `object` as a T when its AbstractFlags (+0x14) have `flag`, else null
// (the executable's neg / sbb / and).
template<class T>
T * Flagged(AbstractClass * object, AbstractFlag flag)
{
	if (object == nullptr || (object->AbstractFlags & static_cast<unsigned char>(flag)) == 0) {
		return nullptr;
	}
	return static_cast<T *>(object);
}

// The cell a position is in: each coordinate / 256, toward zero.
CellStruct CellOf(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

// The damage times the multiplier (in 256ths): imul, then sar 8.
int ScaledDamage(int multiplier, int damage)
{
	return static_cast<int>(static_cast<unsigned>(multiplier) * static_cast<unsigned>(damage)) >> 8;
}

// The velocity of a launch `pitch` above the horizontal toward `yaw`
// (radians) at `speed`: cos(pitch) cos(yaw) speed, cos(pitch) sin(yaw)
// speed, sin(pitch) speed, each product chopped in that order.
Vector3D<double> VelocityAt(double pitch, double yaw, double speed)
{
	double const x = FPU::Chop_Multiply(FPU::Chop_Multiply(Math::cos(pitch), Math::cos(yaw)), speed); // 0x4CAD00
	double const y = FPU::Chop_Multiply(FPU::Chop_Multiply(Math::cos(pitch), Math::sin(yaw)), speed); // 0x4CACB0
	double const z = FPU::Chop_Multiply(Math::sin(pitch), speed);
	return Vector3D<double>(x, y, z);
}

// An airburst bomblet starts at the bullet's position falling at the
// weapon's Speed / 10 (toward zero), turned a random 0..32 steps of 256
// (the low byte of the number, shifted into a 16-bit angle, less 0x3FFF).
void DropBomblet(BulletClass * bullet, CoordStruct const & from, WeaponTypeClass const * weapon)
{
	int const turn = ScenarioClass::Instance->Random.RandomRanged(0, 0x20); // 0xA8B230 +0x218, 0x65C7E0
	double const speed = static_cast<double>(weapon->Speed / 10); // +0xA8
	short const angle = static_cast<short>(static_cast<unsigned>(turn & 0xFF) << 8);
	double const yaw = FPU::Chop_Multiply(static_cast<double>(angle - 0x3FFF), NegativeStepRadians);
	Vector3D<double> const velocity = VelocityAt(AirburstPitch, yaw, speed);
	bullet->MoveTo(from, velocity); // slot 124
}

} // namespace

// gamemd 0x4690B0 BulletClass::Detonate(CoordStruct const &)
void BulletClass::Detonate(CoordStruct const & coords)
{
	// What the special warheads leave behind: no damage done here.
	DamageAreaResult result = DamageAreaResult::Missed;
	bool nullified = false;

	// The screen shakes (the global generator at 0x886B88).
	// LIBRARY Delta3 ShakeIsLocal= (Phobos 0.3): only within the view.
	// LIBRARY Beta4 IsLocalShake= (NPatch Extended): the same.
	// LIBRARY Delta6 RA2MD.INI [Phobos] HideShakeEffects= (Phobos 0.5): none.
	if (!(Library::Points && (!Library::Delta3::Shake_Here(WH, coords) || !Library::Beta4::Shake_Here(WH, coords)
							  || Library::Delta6::Shake_Hidden()))
		&& (WH->ShakeXlo != 0 || WH->ShakeXhi != 0)) { // +0x128; +0x17C, +0x180
		MapClass::Instance.ScreenShakeX = Randomizer::Global.RandomRanged(WH->ShakeXlo, WH->ShakeXhi); // 0x65C7E0; 0x87F7EC
	}
	if (!(Library::Points && (!Library::Delta3::Shake_Here(WH, coords) || !Library::Beta4::Shake_Here(WH, coords)
							  || Library::Delta6::Shake_Hidden()))
		&& (WH->ShakeYlo != 0 || WH->ShakeYhi != 0)) { // +0x184, +0x188
		MapClass::Instance.ScreenShakeY = Randomizer::Global.RandomRanged(WH->ShakeYlo, WH->ShakeYhi); // 0x87F7F0
	}

	// Radiation (ApplyRadiationToCell, inlined).
	if (WeaponType != nullptr && WeaponType->RadLevel > 0) { // +0x130; +0x158
		int const spread = FPU::Ftol(WeaponType->Warhead->CellSpread); // +0xAC; +0x124; 0x7C5F00
		if constexpr (Library::Points) {
			// LIBRARY Alpha4 per-weapon radiation (1.07): a weapon's kind.
			// LIBRARY Delta2 RadType=, owned radiation (Phobos 0.2).
			if (!Library::Alpha4::Apply_Radiation(CellOf(coords), spread, WeaponType)
				&& !Library::Delta2::Apply_Radiation(CellOf(coords), spread, WeaponType, Owner)) {
				ApplyRadiationToCell(CellOf(coords), spread, WeaponType->RadLevel);
			}
		} else {
			ApplyRadiationToCell(CellOf(coords), spread, WeaponType->RadLevel);
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): EMP.Duration locks what it reaches.
		Library::Gamma1::Apply_EMP(WH, coords, Owner);
		// LIBRARY Gamma1 IronCurtain.Duration=, Ripple.Radius= (Ares 0.1).
		Library::Gamma1::Apply_Iron_Curtain(WH, coords, Owner);
		Library::Gamma1::Make_Ripple(WH, coords);
		// LIBRARY Beta4 UseRippleEffect= (NPatch Extended).
		Library::Beta4::Make_Ripple(WH, coords);
		// LIBRARY Gamma11 IonCannon=, IonCannon.Ripple= (Ares 2.0).
		Library::Gamma11::Ion_Cannon(WH, coords, Owner);
		// LIBRARY Delta1 TransactMoney=, SpySat=, BigGap= (Phobos 0.1).
		Library::Delta1::Detonated(WH, coords, Owner);
		// LIBRARY Delta2 RemoveDisguise=, RemoveMindControl=, Crit.* (Phobos
		// 0.2; 0.3's with Delta 3).
		Library::Delta2::Detonated(WH, coords, Owner, Target, this);
		// LIBRARY Delta3 TransactMoney.Display=, DetonateOnAllMapObjects=
		// (Phobos 0.3).
		Library::Delta3::Detonated(this, coords);
		// LIBRARY Delta4 SpawnsCrateN.Type= (Phobos 0.4): a powerup crate.
		Library::Delta4::Crate_Detonated(WH, coords);
		// LIBRARY Delta4 ReturnWeapon= (Phobos 0.4): a projectile back at
		// the firer.
		Library::Delta4::Return_Weapon(this, coords);
		// LIBRARY Delta2 Interceptor= (Phobos 0.2; 0.3's strength): a projectile hit.
		Library::Delta2::Interceptor_Hit(Owner, Target, this);
		// LIBRARY Performance (YR OS's own) Debris=, Dust=, Smoke=: the
		// blast's sparks, pieces, dust and smoke (the picture only).
		Library::Performance::World_Blast(coords, WH, Health);
	}

	WarheadTypeClass * const warhead = WH;
	if (warhead->MindControl) { // +0x155
		if (Owner != nullptr && Owner->CaptureManager != nullptr) { // +0xB0; +0x2BC
			ObjectClass * const object = Flagged<ObjectClass>(Target, AbstractFlag::Object); // +0x10C
			TechnoClass * const techno = Flagged<TechnoClass>(Target, AbstractFlag::Techno);
			bool const playersTarget = techno != nullptr && techno->Owner->IsControlledByCurrentPlayer(); // +0x21C; 0x50B6F0
			if (object != nullptr && object->IsAlive && object->AttachedTag != nullptr) { // +0x90; +0x34
				CellStruct const none{InitialValues::g_89ddf0, InitialValues::g_89ddf2}; // 0x89DDF0
				object->AttachedTag->RaiseEvent(6, object, none, false, Owner); // 0x6E53A0
				// The tag is read again unchecked: one the first event took
				// away faults.
				if constexpr (Fixes::Enabled) {
					// FIX BulletMindControlTagGone: the executable raises
					// the second event through the tag the first one took
					// away (null: a fault); this skips it then.
					if (object->AttachedTag != nullptr) {
						object->AttachedTag->RaiseEvent(0x2C, object, none, false, Owner);
					}
				} else {
					object->AttachedTag->RaiseEvent(0x2C, object, none, false, Owner);
				}
			}
			if constexpr (Library::Points) {
				// LIBRARY Alpha6 IsPermaControlled (1.08 SE): the capture
				// below is for good.
				Library::Alpha6::Arm_Perma(warhead);
				// LIBRARY Gamma1 MindControl.Permanent= (Ares 0.1).
				Library::Gamma1::Arm_Perma(warhead);
			}
			// LIBRARY Delta2 MindControl.Anim= (Phobos 0.2): the ring.
			if ((Library::Points ? Library::Delta2::Capture(Owner->CaptureManager, Target, warhead)
					: Owner->CaptureManager->CaptureUnit(Target)) // 0x471D40
				&& RulesClass::Instance->YuriMindControlSound != -1 // 0x8871E0; +0x214
				&& (Owner->Owner->IsControlledByCurrentPlayer() || playersTarget)) {
				// The sound is played at the target taken for an object,
				// unchecked (a target that is none faults).
				if constexpr (Fixes::Enabled) {
					// FIX BulletMindControlSoundTarget: the executable reads
					// the target's Location as an object's whatever it is
					// (none: a fault); this plays the sound only at an
					// object.
					if (object != nullptr) {
						VocClass::PlayAt(RulesClass::Instance->YuriMindControlSound, object->Location, nullptr); // 0x7509E0; +0x9C
					}
				} else {
					VocClass::PlayAt(RulesClass::Instance->YuriMindControlSound, static_cast<ObjectClass *>(Target)->Location, nullptr); // 0x7509E0; +0x9C
				}
			}
		}
	} else if (warhead->IvanBomb) { // +0x157
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 IvanBomb.* (Ares 0.1): the bomb of the
			// bullet's weapon.
			Library::Gamma1::Note_Bomb_Weapon(WeaponType);
			// LIBRARY Gamma5 (Ares 0.5): a bomb on a cell (a shrapnel
			// fragment's target) planted on what stands there.
			Library::Gamma5::Plant_In_Cell(this, warhead);
		}
		BombListClass::Instance.Plant(Owner, Flagged<TechnoClass>(Target, AbstractFlag::Techno)); // 0x87F5D8, 0x438E70
		if constexpr (Library::Points) {
			Library::Gamma1::Note_Bomb_Weapon(nullptr);
		}
	} else if (warhead->ElectricAssault) { // +0x158
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 (Ares 0.1): a vehicle overpowers as well. The
			// list holds infantry, but every use of it reads only
			// TechnoClass's part (its Target) or the pointer itself.
			if (Target != nullptr && Target->WhatAmI() == AbstractType::Building
				&& Owner != nullptr && Library::Gamma1::Overpowers(Owner)) {
				static_cast<BuildingClass *>(Target)->ListOverpowerer(reinterpret_cast<InfantryClass *>(Owner));
			}
		} else {
			if (Target != nullptr && Target->WhatAmI() == AbstractType::Building // slot 11
				&& Owner != nullptr && Owner->WhatAmI() == AbstractType::Infantry) {
				static_cast<BuildingClass *>(Target)->ListOverpowerer(static_cast<InfantryClass *>(Owner)); // 0x452820
			}
		}
	} else if (warhead->Parasite) { // +0x159
		if (Owner != nullptr) {
			// The firer is taken for a foot, unchecked.
			FootClass * const firer = static_cast<FootClass *>(Owner);
			firer->ParasiteImUsing->TryInfect(Flagged<FootClass>(Target, AbstractFlag::Foot)); // +0x69C; 0x62A980
		}
	} else if (warhead->Temporal) { // +0x15A
		if (Owner != nullptr && Target != nullptr) {
			FootClass * const foot = Flagged<FootClass>(Target, AbstractFlag::Foot);
			if (foot == nullptr || foot->InWhichLayer() == Layer::Ground) { // slot 30
				TechnoClass * victim = Flagged<TechnoClass>(Target, AbstractFlag::Techno);
				// A unit in a bunker: the bunker is warped instead, and the
				// firer aims at it.
				if (victim != nullptr && victim->BunkerLinkedItem != nullptr // +0x2E4
					&& victim->WhatAmI() == AbstractType::Unit) {
					victim = victim->BunkerLinkedItem;
					Owner->SetTarget(victim); // slot 242
				}
				Owner->TemporalImUsing->Fire(victim); // +0x274; 0x71AF20
			}
		}
	} else if (warhead->IsLocomotor) { // +0x15B
		FootClass * const holder = Flagged<FootClass>(Owner, AbstractFlag::Foot);
		if (Owner != nullptr && Owner->LocomotorTarget != Target && Owner->LocomotorSource == nullptr // +0x2AC, +0x2B0
			&& (holder == nullptr || !holder->IsAttackedByLocomotor)) { // +0x6AD
			// A unit still in the weapons factory that made it (its first
			// radio link, whose cell it stands on) is left alone.
			bool inFactory = false;
			if (Target != nullptr && Target->WhatAmI() == AbstractType::Unit) {
				UnitClass * const unit = static_cast<UnitClass *>(Target);
				TechnoClass * const link = unit->GetNthLink(0); // 0x65AD30
				if (link != nullptr && link->WhatAmI() == AbstractType::Building
					&& static_cast<BuildingClass *>(link)->Type->WeaponsFactory) { // +0x520; +0x16BD
					CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{unit->Location.X, unit->Location.Y}); // 0x565730
					if (cell->GetBuilding() == link) { // 0x47C520
						inFactory = true;
					}
				}
			}
			if (Owner->LocomotorTarget != nullptr) {
				Owner->ReleaseLocomotor(false); // 0x70FEE0
			}
			if (Target != nullptr && !inFactory) {
				FootClass * const foot = Flagged<FootClass>(Target, AbstractFlag::Foot);
				if (foot != nullptr && foot->InWhichLayer() == Layer::Ground // slot 30
					&& !foot->IsIronCurtained() // slot 88
					&& (Target->WhatAmI() == AbstractType::Unit || Target->WhatAmI() == AbstractType::Aircraft)
					&& !foot->IsAttackedByLocomotor
					&& static_cast<double>(foot->Health) > foot->GetTechnoType()->Size) { // +0x6C; slot 33, +0x380
					Owner->ImbueLocomotor(foot, warhead->Locomotor); // 0x710000; +0x15C
					if constexpr (Library::Points) {
						// LIBRARY Delta6 the warhead's Jumpjet*= keys (Phobos 0.5).
						Library::Delta6::Lift_Locomotor(foot, warhead);
					}
				}
			}
		}
	} else if (warhead->Airstrike) { // +0x16C
		TechnoClass * const techno = Flagged<TechnoClass>(Target, AbstractFlag::Techno);
		// LIBRARY Delta6 AllowAirstrike=, AirstrikeTargets= (Phobos 0.5's fix).
		if (Owner != nullptr && techno != nullptr && Owner->Airstrike != nullptr // +0x294
			&& Owner->Airstrike->CanStrike(techno) // 0x41D7E0
			&& !(Library::Points && !Library::Delta6::Airstrike_Allowed(warhead, techno))) {
			Owner->Airstrike->StartMission(techno); // 0x41D830
		}
	} else if (warhead->DirectRocker && Target != nullptr && Target->WhatAmI() == AbstractType::Unit) { // +0x14F
		TechnoClass * const unit = Flagged<TechnoClass>(Target, AbstractFlag::Techno);
		if (Owner != nullptr && unit != nullptr && !unit->IsIronCurtained()) {
			// The push: damage x DirectRockingCoefficient / 100, at most 4.
			int const damage = ScaledDamage(DamageMultiplier, Health); // +0x150, +0x6C
			double force = FPU::Chop_Divide(FPU::Chop_Multiply(static_cast<double>(damage),
				static_cast<double>(RulesClass::Instance->DirectRockingCoefficient)), 100.0); // +0x18B4; 0x81AEF8
			if (!(force < 4.0) && force == force) { // 0x7E3CC8; an unordered force is kept
				force = 4.0;
			}
			// Away from the firer: the unit's position plus ten times the
			// unit vector from it to the firer (as floats).
			CoordStruct const at = unit->Location; // +0x9C
			CoordStruct const & from = Owner->Location;
			float const dx = FPU::Chop_To_Float(static_cast<double>(from.X - at.X));
			float const dy = FPU::Chop_To_Float(static_cast<double>(from.Y - at.Y));
			float const dz = FPU::Chop_To_Float(static_cast<double>(from.Z - at.Z));
			double const length = Math::sqrt(BulletMath::SumOfSquares(dx, dy, dz)); // 0x4CAC40
			float nx = dx;
			float ny = dy;
			float nz = dz;
			// The x87 "equal" test (C3) against 0.0 (0x7E2800) keeps the
			// difference as it is, as does an unordered length.
			if (length < 0.0 || length > 0.0) {
				nx = FPU::Chop_To_Float(FPU::Chop_Divide(dx, length));
				ny = FPU::Chop_To_Float(FPU::Chop_Divide(dy, length));
				nz = FPU::Chop_To_Float(FPU::Chop_Divide(dz, length));
			}
			// 10.0f at 0x7E37B8; the first product is not stored as a float.
			int const ox = FPU::Ftol(FPU::Chop_Multiply(nx, 10.0)); // 0x7C5F00
			int const oy = FPU::Ftol(FPU::Chop_To_Float(FPU::Chop_Multiply(ny, 10.0)));
			int const oz = FPU::Ftol(FPU::Chop_To_Float(FPU::Chop_Multiply(nz, 10.0)));
			CoordStruct const toward{at.X + ox, at.Y + oy, at.Z + oz};
			unit->vt_entry_3D8(&toward, FPU::Chop_To_Float(force), true); // slot 246
			// Both are taken for feet, unchecked.
			unit->DirectRockerLinkedUnit = static_cast<FootClass *>(Owner); // +0x2A8
			Owner->DirectRockerLinkedUnit = static_cast<FootClass *>(unit);
		}
	} else if (warhead->BombDisarm) { // +0x16E
		ObjectClass * const object = Flagged<ObjectClass>(Target, AbstractFlag::Object);
		if (object != nullptr && object->AttachedBomb != nullptr) { // +0x38
			if constexpr (Library::Points) {
				// LIBRARY Gamma1 IvanBomb.Detachable= (Ares 0.1).
				if (Library::Gamma1::Bomb_Detachable(object->AttachedBomb)) {
					object->AttachedBomb->Disarm();
				}
			} else {
				object->AttachedBomb->Disarm(); // 0x4389B0
			}
		}
	} else if (warhead->MakesDisguise) { // +0x175
		if (Owner != nullptr) {
			Owner->DisguiseAs(Target); // slot 283
		}
	} else if (warhead->NukeMaker) { // +0x176
		NukeMaker(); // 0x46B310
	} else {
		if (Type->ShrapnelWeapon != nullptr) { // +0xAC; +0x2B4
			Shrapnel(); // 0x46A310
		}
		int const damage = ScaledDamage(DamageMultiplier, Health);
		if constexpr (Library::Points) {
			// LIBRARY Alpha4 EMEffect (1.07): a pulse in place of the damage.
			// Gamma1 SubjectToTrenches= (Ares 0.1): the projectile named
			// around the damage.
			// Gamma2 Abductor= (Ares 0.2): the target taken in its place.
			if (Library::Alpha4::Pulse(WH, coords, damage, Owner)) {
			} else if (Library::Gamma2::Abduct(this)) {
			} else {
				Library::Gamma1::Note_Detonating(this);
				result = MapClass::DamageArea(coords, damage, Owner, WH, true, Library::Points ? Library::Delta3::Bullet_House(this) : (Owner != nullptr ? Owner->Owner : nullptr));
				Library::Gamma1::Note_Detonating(nullptr);
				if (!IsAlive) {
					return;
				}
				nullified = result == DamageAreaResult::Nullified;
			}
		} else {
			result = MapClass::DamageArea(coords, damage, Owner, WH, true, Library::Points ? Library::Delta3::Bullet_House(this) : (Owner != nullptr ? Owner->Owner : nullptr)); // 0x489280
			if (!IsAlive) { // +0x90
				return;
			}
			nullified = result == DamageAreaResult::Nullified;
		}
	}

	if constexpr (Library::Points) {
		// LIBRARY Gamma2 IronCurtain.* (Ares 0.2): the curtain after the
		// damage.
		Library::Gamma1::Curtain_After_Damage(WH, coords, Owner);
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma4 AttachEffect (Ares 0.4): the warhead's effect on
		// what it reaches.
		Library::Gamma4::Apply_Effects(WH, coords, Owner);
		// LIBRARY Gamma10 Sonar.Duration=, Flash.Duration=,
		// NukeFlash.Duration=, DisableWeapons.Duration= (Ares 0.E).
		Library::Gamma10::Apply_Durations(WH, coords, Owner, Health);
	}

	// The explosion.
	CoordStruct where = coords;
	if (Type->Inviso) { // +0x29E
		CoordStruct near;
		where = *MapClass::GetRandomCoordsNear(near, where, 0x20, false); // 0x49F420
	}
	LandType land = LandType::None;
	if (GetHeight() < 2 * LevelHeightCopy) { // slot 114
		land = MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y})->Land; // 0x565730; +0x9C; +0xEC
		if (land == LandType::Water && result == DamageAreaResult::Hit) {
			// A ship on the surface that was hit takes no splash.
			ObjectClass * const first = MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y})->FirstObject; // +0xE4
			if (first != nullptr && first->WhatAmI() == AbstractType::Unit) {
				UnitTypeClass const * const type = static_cast<UnitClass *>(first)->Type; // +0x6C4
				// LIBRARY Delta4 Conventional.IgnoreUnits= (Phobos 0.4): a splash.
				if (type->Naval && !type->Underwater // +0xCCE, +0xD69
					&& !(Library::Points && Library::Delta4::Ignores_Units(WH))) {
					land = LandType::None;
				}
			}
		}
	}
	// LIBRARY Delta3 Crit.AnimList= (Phobos 0.3): after a critical hit, in
	// the AnimList= pick's place.
	AnimTypeClass * const anim = Library::Points
		? Library::Delta2::Crit_Anim(this, MapClass::SelectDamageAnimation(Health, WH, land, Location))
		: MapClass::SelectDamageAnimation(Health, WH, land, Location); // 0x48A4F0

	if (nullified) {
		AnimTypeClass * const nullify = RulesClass::Instance->WeaponNullifyAnim; // +0x350
		if (nullify != nullptr) {
			GameNew<AnimClass>(nullify, where, 0, 1, 0x2600u, Game::GetExplosionZAdjust(where), false); // operator new(0x1C8), 0x421EA0; 0x48ACE0
		}
		return;
	}
	if (Bright) { // +0xE0
		unsigned flags = 0;
		if (WH->CLDisableRed) { // +0x151
			flags = 2;
		}
		if (WH->CLDisableGreen) { // +0x152
			flags |= 4;
		}
		if (WH->CLDisableBlue) { // +0x153
			flags |= 8;
		}
		MapClass::FlashbangWarheadAt(Health, WH, where, true, flags); // 0x48A620
	}
	// LIBRARY Delta4 AnimList.CreateAll=, .CreationInterval=, .ScatterMin=,
	// .ScatterMax= and SplashList='s (Phobos 0.4): made there, or none.
	if (anim != nullptr && !(Library::Points && Library::Delta4::Detonation_Anims(this, anim, where))) {
		// LIBRARY Delta6 WarheadAnimZAdjust=, AnimZAdjust= (Phobos 0.5).
		AnimClass * const made = GameNew<AnimClass>(anim, where, 0, 1, 0x2600u,
			Library::Points ? Library::Delta6::Warhead_Anim_ZAdjust(WH, Game::GetExplosionZAdjust(where))
							: Game::GetExplosionZAdjust(where),
			false);
		if constexpr (Library::Points) {
			// LIBRARY Delta3 (Phobos 0.3): the firer's house owns it.
			Library::Delta3::Own_Anim(made, Library::Delta3::Bullet_House(this));
			// Its invoker (Damage.DealtByInvoker=, CreateUnit.Owner=).
			Library::Delta3::Anim_Invoker(made, Owner, Library::Delta3::Bullet_House(this));
		}
		// Quirk kept: the rules' NukeWarhead strikes without its
		// animation only when the animation could not be allocated.
		if (made == nullptr && WH == RulesClass::Instance->NukeWarhead) { // +0xF8C
			// LIBRARY Delta3 (Phobos 0.3): the firer's house, the firer gone.
			HouseClass const * const firer = Library::Points ? Library::Delta3::Bullet_House(this) : nullptr;
			int const house = Library::Points ? (firer != nullptr ? firer->Type->ArrayIndex : -1)
				: (Owner != nullptr ? Owner->Owner->Type->ArrayIndex : -1); // +0x21C; +0x34; +0xB8
			CellStruct const cell = CellOf(where);
			if constexpr (Library::Points) {
				// LIBRARY Alpha7 NukeDamage (CE): a nuke clone's payload
				// strikes with its own AtomDamage.
				Library::Alpha7::Swap_Atom_Damage(this, true);
			}
			NukeStrikeAt(house, cell); // 0x4251F0
			if constexpr (Library::Points) {
				Library::Alpha7::Swap_Atom_Damage(this, false);
			}
		}
	}

	// Debris.
	// LIBRARY Delta4 Debris.Conventional= (Phobos 0.4): none on water.
	if (WH->MaxDebris > 0 && !(Library::Points && Library::Delta4::Debris_Skipped(WH, coords))) { // +0x1C4
		Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230 +0x218
		// LIBRARY Delta4 (Phobos 0.4): up to MaxDebris itself.
		int count = random.RandomRanged(WH->MinDebris, Library::Points ? Library::Delta4::Debris_Most(WH) : WH->MaxDebris - 1); // +0x1C8
		if (WH->DebrisTypes.Count > 0 && count > 0) { // +0x19C
			// Round robin over the voxel debris, each type up to its
			// DebrisMaximums entry (read unchecked) at a time.
			int index = 0;
			do {
				int const number = random.Random(); // 0x65C780
				int const magnitude = static_cast<int>(number < 0 ? 0u - static_cast<unsigned>(number) : static_cast<unsigned>(number));
				int pieces = magnitude % (WH->DebrisMaximums.Items[index] + 1); // +0x1AC
				if (pieces >= count) {
					pieces = count;
				}
				for (int piece = pieces; piece > 0; --piece) {
					CoordStruct at;
					GameNew<VoxelAnimClass>(WH->DebrisTypes.Items[index], GetCoords(&at), nullptr); // operator new(0x148), 0x7493B0; +0x190; slot 18
				}
				count -= pieces;
				++index;
				if (index >= WH->DebrisTypes.Count) {
					index = 0;
				}
			} while (count > 0);
		}
		if (WH->DebrisTypes.Count == 0) {
			for (; count > 0; --count) {
				// In the game the position and the pick are made only when
				// the animation was allocated.
				CoordStruct at;
				GetCoords(&at);
				at.Z += 0x14;
				DynamicVectorClass<AnimTypeClass *> const & metal = RulesClass::Instance->MetallicDebris; // +0x13C
				// LIBRARY Delta4 DebrisAnims= (Phobos 0.4) in MetallicDebris='s place.
				int const pick = random.RandomRanged(0,
					(Library::Points ? Library::Delta4::Debris_Total(WH, metal.Count) : metal.Count) - 1);
				GameNew<AnimClass>(Library::Points ? Library::Delta4::Debris_Pick(WH, pick, metal.Items) : metal.Items[pick],
					at, 0, 1, 0x600u, 0, false);
			}
		}
	}

	if constexpr (Library::Points) {
		// LIBRARY Delta4 ExtraWarheads= (Phobos 0.4): after the projectile's own.
		Library::Delta4::Extra_Warheads(this, coords);
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): airburst and splits reimplemented,
		// ahead of Ares's.
		if (Library::Delta4::Burst(this)) {
			return;
		}
		// LIBRARY Gamma6 Splits=, AirburstSpread=, AroundTarget= (Ares
		// 0.7): a split, or another airburst than gamemd's.
		if (Library::Gamma6::Burst(this)) {
			return;
		}
		// LIBRARY Beta4 Cluster= (NPatch Extended, NPSE 2.0): that many
		// bomblets; NPExt's from any projectile with an AirburstWeapon=.
		if (Library::Beta4::Cluster_Burst(this)) {
			return;
		}
	}
	// An airburst: its weapon at the eight cells around and the cell
	// itself, each bomblet with the weapon's damage and warhead at speed 50
	// (BulletTypeClass::CreateBullet, inlined).
	if (!Type->Airburst) { // +0x294
		return;
	}
	WeaponTypeClass * const weapon = Type->AirburstWeapon; // +0x2B0
	BulletTypeClass * const projectile = weapon->Projectile; // +0xA0
	CellClass * const cell = GetCell(); // slot 111
	int facing = 0;
	for (int i = 8; i > 0; --i) {
		CellClass * const target = cell->GetNeighbourCell(static_cast<FacingType>(facing)); // 0x481810
		facing = (facing + 1) & 7;
		BulletClass * const bullet = projectile->CreateBullet(target, Owner, weapon->Damage, weapon->Warhead, 50, false); // +0xA4, +0xAC; 0x46B050
		if (bullet != nullptr) {
			if constexpr (Library::Points) {
				Library::Delta4::Airburst_Weapon(bullet, weapon); // LIBRARY Delta4 (Phobos 0.4)
			}
			DropBomblet(bullet, Location, weapon);
			if constexpr (Library::Points) {
				Library::Delta4::Airburst_Visuals(this, bullet, weapon); // LIBRARY Delta4 (Phobos 0.4)
			}
		}
	}
	BulletClass * const bullet = projectile->CreateBullet(cell, Owner, weapon->Damage, weapon->Warhead, 50, false);
	if (bullet != nullptr) {
		if constexpr (Library::Points) {
			Library::Delta4::Airburst_Weapon(bullet, weapon); // LIBRARY Delta4 (Phobos 0.4)
		}
		DropBomblet(bullet, Location, weapon);
		if constexpr (Library::Points) {
			Library::Delta4::Airburst_Visuals(this, bullet, weapon); // LIBRARY Delta4 (Phobos 0.4)
		}
	}
}

// gamemd 0x46ADE0 BulletClass::ApplyRadiationToCell(CellStruct, int, int)
void BulletClass::ApplyRadiationToCell(CellStruct cell, int radius, int amount)
{
	CellClass * const where = MapClass::Instance.GetCellAt(cell); // 0x87F7E8, 0x5657A0
	RadSiteClass * const site = where->GetRadSite(); // 0x487C80
	if (site != nullptr) {
		site->Add(amount); // 0x65B530
		return;
	}
	RadSiteClass * const made = GameNew<RadSiteClass>(); // operator new(0x74), 0x65B1E0
	// A failed allocation is used anyway (a null this faults).
	if constexpr (Fixes::Enabled) {
		// FIX BulletRadSiteNoMemory: the executable sets up the null
		// answer of a failed radiation site allocation (a fault); this
		// does nothing more.
		if (made == nullptr) {
			return;
		}
	}
	made->SetBaseCell(&cell);   // 0x65B4C0
	made->SetSpread(radius);    // 0x65B4D0
	made->SetRadLevel(amount);  // 0x65B4F0
	made->Activate();           // 0x65B580
	where->SetRadSite(made);    // 0x487C70
}

// gamemd 0x46B310 BulletClass::NukeMaker()
void BulletClass::NukeMaker()
{
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 NewNuke (1.05b): a clone's missile turns over into
		// its Payload (NukePayload without one) with its Warhead (the
		// payload's without one), kept with the clone; the height is this
		// bullet's own projectile's (the clone's Projectile; modelled).
		int const clone = Library::Alpha2::Nuke_Up_Of(this);
		if (clone != -1) {
			AbstractClass * const target = Target;
			CoordStruct at;
			CellStruct const cell = CellOf(*target->GetCoords(&at));
			CellClass * const where = MapClass::Instance.GetCellAt(cell);
			WeaponTypeClass * const weapon = Library::Alpha2::Nuke_Payload(clone);
			if (weapon == nullptr || weapon->Projectile == nullptr) {
				return;
			}
			BulletClass * const bullet = weapon->Projectile->CreateBullet(target, Owner,
				Library::Alpha2::Nuke_Damage(clone, weapon->Damage), Library::Alpha2::Nuke_Warhead(clone, weapon->Warhead),
				weapon->Speed, Library::Delta3::Nuke_Bright(weapon, true)); // LIBRARY Delta3 Bright= (Phobos 0.3)
			if (bullet == nullptr) {
				return;
			}
			Library::Alpha2::Tag_Nuke(bullet, clone, true);
			bullet->Limbo();
			bullet->WeaponType = weapon;
			CoordStruct start;
			where->GetCoords(&start);
			start.Z += Type->DetonationAltitude;
			Vector3D<double> const velocity = VelocityAt(NukePitch, NukePitch, -1.0);
			bullet->MoveTo(start, velocity);
			return;
		}
	}
	AbstractClass * const target = Target; // +0x10C
	CoordStruct at;
	CellStruct const cell = CellOf(*target->GetCoords(&at)); // slot 18
	CellClass * const where = MapClass::Instance.GetCellAt(cell); // 0x5657A0
	int const index = WeaponTypeClass::FindIndex("NukePayload"); // 0x81AFA0, 0x773030
	// No NukePayload weapon: the word before the array is read (a fault).
	if constexpr (Fixes::Enabled) {
		// FIX BulletNukeNoPayload: the executable reads the word before
		// the weapon type array when there is no NukePayload weapon (a
		// fault); this does nothing then.
		if (index < 0) {
			return;
		}
	}
	WeaponTypeClass * const weapon = WeaponTypeClass::Array.Items[index]; // 0x88756C
	// BulletTypeClass::CreateBullet (0x46B050), inlined.
	BulletClass * const bullet = weapon->Projectile->CreateBullet(target, Owner, weapon->Damage, weapon->Warhead, weapon->Speed,
		Library::Points ? Library::Delta3::Nuke_Bright(weapon, true) : true); // +0xA0, +0xA4, +0xAC, +0xA8; LIBRARY Delta3 Bright= (Phobos 0.3)
	if (bullet == nullptr) {
		return;
	}
	bullet->Limbo(); // slot 53
	bullet->WeaponType = weapon; // +0x130
	CoordStruct start;
	where->GetCoords(&start); // slot 18
	// The height is this bullet's weapon's projectile's, read unchecked.
	start.Z += WeaponType->Projectile->DetonationAltitude; // +0x130; +0xA0; +0x2BC
	// -1.0 at 0x7E4900: it falls.
	Vector3D<double> const velocity = VelocityAt(NukePitch, NukePitch, -1.0);
	bullet->MoveTo(start, velocity); // slot 124
}
