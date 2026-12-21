#include "techno/technoclass.h"

#include "anim/animclass.h"
#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletclass.h"
#include "bomb/bombclass.h"
#include "bullettype/bullettypeclass.h"
#include "capture/capturemanagerclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/beta4.h"
#include "library/alpha5.h"
#include "library/alpha8.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma10.h"
#include "library/gamma11.h"
#include "library/gamma12.h"
#include "library/gamma4.h"
#include "library/gamma5.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "library/performanceworld.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"
#include "spawn/slavemanagerclass.h"
#include "team/teamclass.h"
#include "types/objecttypeclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "voxelanim/voxelanimclass.h"

// gamemd 0x70D690 TechnoClass::FireDeathWeapon(int)
int TechnoClass::FireDeathWeapon(int additionalDamage)
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma7 DeathWeapon.Suppress=, .SuppressVehicles=,
		// .SuppressInfantry= (Ares 0.A): nothing fires.
		// LIBRARY Beta4 SuppressesInfantryDeathWeapon= (NPatch Extended),
		// SuppressesVehiclesDeathWeapon= (NPSE 2.0).
		if (Library::Gamma7::Death_Weapon_Suppressed(this) || Library::Beta4::Death_Weapon_Suppressed(this)) {
			return 0;
		}
	}
	WeaponTypeClass * weapon;
	int damage;
	if (GetTechnoType()->DeathWeapon != nullptr) { // +0xD18
		weapon = GetTechnoType()->DeathWeapon;
		damage = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(weapon->Damage),
			GetTechnoType()->DeathWeaponDamageModifier)); // +0xA4; +0xD1C
	} else if (GetTurretWeapon() != nullptr && GetTurretWeapon()->WeaponType != nullptr) { // slot 253
		weapon = GetTurretWeapon()->WeaponType;
		damage = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(weapon->Damage),
			GetTechnoType()->DeathWeaponDamageModifier));
	} else {
		weapon = RulesClass::Instance->DeathWeapon; // +0xFDC
		damage = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(GetTechnoType()->Strength), 0.5)); // +0xA0; 0x7E1738
	}
	if (weapon == nullptr) {
		return 0;
	}
	damage += additionalDamage;
	BulletClass * const bullet = weapon->Projectile->CreateBullet(this, this, damage, weapon->Warhead, 0,
		weapon->Bright); // +0xA0, +0xAC, +0x12F; 0x46B050
	if (bullet != nullptr) {
		bullet->SetWeaponType(weapon); // 0x46B260
		bullet->Limbo();               // slot 53
		CoordStruct coords;
		bullet->Detonate(*GetCoords(&coords)); // slot 18; 0x4690B0
		bullet->Release();             // IUnknown slot 2
	}
	return damage;
}

namespace {

constexpr int STRONGER = 1; // the ability indices (technotypeclass.h)
constexpr int SCATTER = 3;
constexpr int EXPLODES = 10;

// Scatter (slot 93) from the zero coordinates at 0xB0EA90, ignoring the
// mission, not the destination.
void ScatterFrom(TechnoClass * techno)
{
	CoordStruct const none{0, 0, 0};
	techno->Scatter(none, true, false);
}

// A sound from a type's list (one of Count, the global randomizer's next
// number taken unsigned) at `coords`.
void PlayOneOf(DynamicVectorClass<int> const & sounds, CoordStruct const & coords)
{
	unsigned const pick = static_cast<unsigned>(Randomizer::Global.Random()) % static_cast<unsigned>(sounds.Count); // 0x886B88
	VocClass::PlayAt(sounds.Items[pick], coords, nullptr); // 0x7509E0
}

} // namespace

// gamemd 0x701900 TechnoClass::ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *)
DamageState TechnoClass::ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
	bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse)
{
	int incoming = 0;
	if constexpr (Library::Points) {
		// LIBRARY Delta6 PenetratesTransport.* (Phobos 0.5): the hit as it came.
		incoming = *damage;
		// LIBRARY Delta2 (Phobos 0.2): one already dead is not killed again.
		if (Library::Delta2::Dead_Already(this)) {
			*damage = 0;
			return DamageState::PostMortem;
		}
		// LIBRARY Delta2 shields (Phobos 0.2): the shield takes the blow first;
		// Delta4 (Phobos 0.4): not one Immune= or TypeImmune= turns.
		if (!Library::Delta4::Shield_Spared(this, attacker, *damage, ignoreDefenses)
			&& Library::Delta2::Shield_Takes(this, damage, distance, warhead, ignoreDefenses)) {
			// LIBRARY Delta6 ApplyPerTargetEffectsOnDetonate=no (Phobos
			// 0.5): the warhead's per-target effects all the same.
			return Library::Delta6::Damage_Effects(this, warhead, attacker, attackingHouse, ignoreDefenses,
				DamageState::Unaffected);
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma10 RelativeDamage= (Ares 0.E): a share of the
		// victim's strength or health; a share of 0 leaves it alone.
		if (Library::Gamma10::Relative_Damage(this, warhead, damage)) {
			return DamageState::Unaffected;
		}
	}
	bool const healing = *damage < 0;
	if (!ignoreDefenses && !healing) {
		if constexpr (Library::Points) {
			// LIBRARY Delta6 DamageOwnerMultiplier=, DamageAlliesMultiplier=,
			// DamageEnemiesMultiplier=, DamageSourceHealthMultiplier=,
			// DamageTargetHealthMultiplier= (Phobos 0.5): before the armour.
			// Changed to 0 or less, none (a 0 as it came is gamemd's 1 below).
			int const multiplied = Library::Delta6::Multiplied_Damage(this, *damage, warhead, attacker, attackingHouse);
			if (multiplied != *damage) {
				*damage = multiplied;
				if (multiplied <= 0) {
					*damage = 0;
					return DamageState::Unaffected;
				}
			}
		}
		double const amount = static_cast<double>(*damage);
		double const armor = FPU::Chop_Multiply(Owner->GetArmorMultiplier(GetTechnoType()), ArmorMultiplier); // 0x50BD30; +0x158
		*damage = FPU::Ftol(FPU::Chop_Divide(amount, armor));
		if constexpr (Library::Points) {
			// LIBRARY Gamma4 AttachEffect.ArmorMultiplier= (Ares 0.4);
			// Delta4 ArmorMultiplier= (Phobos 0.4), by the warhead.
			double const effect = FPU::Chop_Multiply(Library::Gamma4::Effect_Armor(this),
				Library::Delta4::Attached_Armor(this, warhead));
			if (effect != 1.0) {
				*damage = FPU::Ftol(FPU::Chop_Divide(amount, FPU::Chop_Multiply(armor, effect)));
			}
		}
		if (HasAbility(STRONGER)) { // +0x150
			*damage = FPU::Ftol(FPU::Chop_Divide(static_cast<double>(*damage), RulesClass::Instance->VeteranArmor)); // +0x688
		}
		if (*damage < 1) {
			*damage = 1;
		}
		// Its own kind of its own house leaves a TypeImmune object alone.
		if (attacker != nullptr && GetTechnoType()->TypeImmune) { // +0xC8C
			if (attacker->GetTechnoType() == GetTechnoType() && Owner == static_cast<TechnoClass *>(attacker)->Owner) { // +0x21C
				return DamageState::Unaffected;
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Alpha5 Immunity (1.08): a warhead the unit is immune
			// to at its rank does nothing.
			if (Library::Alpha5::Immune(this, warhead)) {
				*damage = 0;
				return DamageState::Unaffected;
			}
		}
	}
	// LIBRARY Delta4 PenetratesIronCurtain=, PenetratesForceShield= (Phobos
	// 0.4): the damage goes through.
	if (IsIronCurtained() && !ignoreDefenses && !healing // slot 88
		&& !(Library::Points && Library::Delta4::Curtain_Penetrated(this, warhead))) {
		// LIBRARY Gamma9 IronCurtainFlash=, IronCurtain.Flash= (Ares 0.D).
		if (Library::Points ? Library::Gamma9::Curtain_Flash(warhead) : true) {
			MapClass::FlashbangWarheadAt(*damage * 2, warhead, Location, true, ForceShielded == 1 ? 6u : 1u); // +0x9C, +0x1C4; 0x48A620
		}
		*damage = 0;
		return DamageState::Unaffected;
	}
	if (IsBeingWarpedOut() && !ignoreDefenses) { // slot 117
		*damage = 0;
		return DamageState::Unaffected;
	}
	if (GetTechnoType()->DamageReducesReadiness) { // +0x6B1
		// Ammunition lost: the type's full load times the multiplier times
		// the share of Strength the damage is.
		double const share = FPU::Chop_Divide(static_cast<double>(*damage), static_cast<double>(GetTechnoType()->Strength));
		double const scaled = FPU::Chop_Multiply(static_cast<double>(GetTechnoType()->ReadinessReductionMultiplier), share); // +0x6B4
		double const lost = FPU::Chop_Multiply(static_cast<double>(GetTechnoType()->Ammo), scaled); // +0x684
		Ammo = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(Ammo), lost)); // +0x2FC
		if (Ammo < 0) {
			Ammo = 0;
		}
		StartReloading(); // 0x6FB080
	}
	if (BunkerLinkedItem != nullptr && !ignoreDefenses && warhead != nullptr) { // +0x2E4
		if (WhatAmI() == AbstractType::Building) {
			// The bunker itself: a penetrating warhead is for the occupant.
			if (warhead->PenetratesBunker) { // +0x146
				*damage = 0;
				return DamageState::Unaffected;
			}
		} else if (!warhead->PenetratesBunker) {
			CellClass * const cell = GetCell(); // slot 111
			if (cell->GetBuilding() == BunkerLinkedItem) { // 0x47C520
				*damage = 0;
				return DamageState::Unaffected;
			}
		}
	}
	if (warhead != nullptr) {
		// LIBRARY Gamma10 RADIMMUNE, PSIONICWEAPONIMMUNE, POISONIMMUNE (Ares
		// 0.E): the veteran abilities as the flags.
		if (warhead->Radiation
			&& (Library::Points ? Library::Gamma10::Immune(this, Library::Gamma10::RadImmune, GetTechnoType()->ImmuneToRadiation)
								  : GetTechnoType()->ImmuneToRadiation)) { // +0x177; +0xD37
			*damage = 0;
			return DamageState::Unaffected;
		}
		if (warhead->PsychicDamage
			&& (Library::Points ? Library::Gamma10::Immune(this, Library::Gamma10::PsionicWeaponImmune, GetTechnoType()->ImmuneToPsionicWeapons)
								  : GetTechnoType()->ImmuneToPsionicWeapons)) { // +0x178; +0xD36
			*damage = 0;
			return DamageState::Unaffected;
		}
		if (warhead->Poison
			&& (Library::Points ? Library::Gamma10::Immune(this, Library::Gamma10::PoisonImmune, GetTechnoType()->ImmuneToPoison)
								  : GetTechnoType()->ImmuneToPoison)) { // +0x156; +0xD3B
			*damage = 0;
			return DamageState::Unaffected;
		}
		// LIBRARY Gamma11 AffectsOwner= (Ares 2.0).
		if (!(Library::Points ? Library::Gamma11::Affects_Allies(warhead, attacker, Owner) : warhead->AffectsAllies)
			&& attacker != nullptr
			&& static_cast<TechnoClass *>(attacker)->Owner->IsAlliedWith(static_cast<HouseClass const *>(Owner))) { // +0x179; 0x4F9A50
			*damage = 0;
			return DamageState::Unaffected;
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 AffectsEnemies= (Ares 0.1): no hurt to an enemy.
			HouseClass const * by = attackingHouse;
			if (by == nullptr && attacker != nullptr
				&& (attacker->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) {
				by = static_cast<TechnoClass *>(attacker)->Owner;
			}
			// LIBRARY Gamma4 (Ares 0.4): an owned animation's damage.
			if (by == nullptr && attacker == nullptr) {
				by = Library::Gamma4::Anim_Damage_House();
			}
			// LIBRARY Beta4 DoesntAffectEnemies= (NPatch Extended).
			if (Library::Gamma1::Spares_Enemy(warhead, by, Owner) || Library::Beta4::Spares_Enemy(warhead, by, Owner)) {
				*damage = 0;
				return DamageState::Unaffected;
			}
			if (Library::Gamma4::Spares_Ally(warhead, attacker, by, Owner)) {
				*damage = 0;
				return DamageState::Unaffected;
			}
			// LIBRARY Delta6 AffectsBelowPercent=, AffectsAbovePercent=,
			// AffectsVeterancy= (Phobos 0.5).
			if (!Library::Delta6::Warhead_Affects(warhead, this)) {
				*damage = 0;
				return DamageState::Unaffected;
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Alpha8 warhead IronCurtain= (1.10): the Iron
			// Curtain for as many frames as the damage would be, as the
			// superweapon gives it.
			if (!healing && Library::Alpha8::Iron_Curtain_Warhead(warhead)) {
				int const duration = MapClass::GetTotalDamage(*damage, warhead, GetType()->Armor, 0);
				*damage = 0;
				bool const foot = (AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0;
				if (!foot || !IsImmobilized) {
					IronCurtain(duration, attackingHouse, false);
				}
				return DamageState::Unaffected;
			}
		}
		if (warhead->Psychedelic) { // +0x16D
			// Berserk instead of damage; the damage is left as it was when
			// nothing happens.
			// LIBRARY Delta6 [CombatDamage] AllowBerzerkOnAllies= (Phobos 0.5).
			if (Owner->IsAlliedWith(static_cast<HouseClass const *>(attackingHouse))
				&& !(Library::Points && Library::Delta6::Berzerk_Allies())) {
				return DamageState::Unaffected;
			}
			// LIBRARY Gamma10 PSIONICSIMMUNE (Ares 0.E), Gamma11
			// ImmuneToBerserk= (Ares 2.0).
			if (Library::Points ? Library::Gamma11::Berserk_Immune(this,
									  Library::Gamma10::Immune(this, Library::Gamma10::PsionicsImmune, GetTechnoType()->ImmuneToPsionics))
								: GetTechnoType()->ImmuneToPsionics) { // +0xD35
				return DamageState::Unaffected;
			}
			if (WhatAmI() == AbstractType::Building) {
				return DamageState::Unaffected;
			}
			int const duration = MapClass::GetTotalDamage(*damage, warhead, GetType()->Armor, 0); // slot 34, +0x9C; 0x489180
			*damage = duration;
			// LIBRARY Delta6 Psychedelic.StackingMode= (Phobos 0.5).
			BerzerkDurationLeft = Library::Points
				? Library::Delta6::Berzerk_Stack(warhead, Berzerk, BerzerkDurationLeft, duration)
				: duration; // +0x29C
			if (!Berzerk) { // +0x298
				Berzerk = true;
				if ((AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0) {
					FootClass * const foot = static_cast<FootClass *>(this);
					if (foot->Team != nullptr) { // +0x5D4
						foot->Team->LiberateMember(foot, -1, false); // 0x6EA870
					}
				}
				SetTarget(nullptr);                  // slot 242
				QueueMission(Mission::Hunt, false);  // slot 122
			}
			return DamageState::Unchanged;
		}
	}

	DamageState result = ObjectClass::ReceiveDamage(damage, distance, warhead, attacker, ignoreDefenses,
		preventPassengerEscape, attackingHouse); // 0x5F5390
	if constexpr (Library::Points) {
		// LIBRARY Gamma12 Culling.* (Ares 3.0): the deadly blow to a
		// victim the hit left below the line.
		result = Library::Gamma12::Cull(this, damage, warhead, attacker, preventPassengerEscape, attackingHouse, result);
		// LIBRARY Gamma11 SelfHealing.CombatDelay= (Ares 2.0).
		Library::Gamma11::Damaged(this, *damage, result != DamageState::Unaffected);
		// LIBRARY Delta4 ReflectDamage= (Phobos 0.4).
		if (result != DamageState::Unaffected) {
			Library::Delta4::Reflect_Damage(this, *damage, warhead, attacker);
		}
		// LIBRARY Delta6 PenetratesTransport.* (Phobos 0.5): on into the
		// passengers of a transport the hit hurt and left alive.
		Library::Delta6::Penetrate_Transport(this, incoming, distance, warhead, attacker, result);
		// LIBRARY Delta6 ApplyPerTargetEffectsOnDetonate=no (Phobos 0.5):
		// the warhead's per-target effects on the techno it hurt; those that
		// killed it end the hit.
		DamageState const effects = Library::Delta6::Damage_Effects(this, warhead, attacker, attackingHouse,
			ignoreDefenses, result);
		if (effects != result) {
			return effects;
		}
	}
	if (attacker != nullptr) {
		// The owner's anger at the attacker's house: the share of Strength
		// the damage is, times the type's cost.
		TechnoTypeClass const * const type = GetTechnoType();
		HouseClass * const theirs = static_cast<TechnoClass *>(attacker)->Owner;
		double const share = FPU::Chop_Divide(static_cast<double>(*damage), static_cast<double>(GetTechnoType()->Strength));
		int const cost = type->GetCost(); // slot 43
		Owner->UpdateAngerNodes(FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(cost), share)), theirs); // 0x504790
	}
	if (result == DamageState::NowDead) {
		if (WhatAmI() == AbstractType::Building && warhead != nullptr && warhead->CausesDelayKill) { // +0x130
			BuildingClass * const building = static_cast<BuildingClass *>(this);
			if (building->Type->EligibleForDelayKill) { // +0x520; +0x1551
				// DelayKillFrames at the centre, DelayKillAtMax times it at
				// CellSpread (whole cells, in leptons), along the distance.
				double const frames = static_cast<double>(warhead->DelayKillFrames); // +0x134
				double const edge = FPU::Chop_Subtract(FPU::Chop_Multiply(static_cast<double>(warhead->DelayKillAtMax), frames),
					frames); // +0x138
				int const spread = FPU::Ftol(static_cast<double>(warhead->CellSpread)) << 8; // +0x124
				double const slope = FPU::Chop_Divide(edge, static_cast<double>(spread));
				int const delay = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(slope, static_cast<double>(distance)), frames));
				// A running C4 timer is only ever shortened.
				if (!building->C4Applied || delay < building->C4Timer.GetTimeLeft()) { // +0x6DF; +0x528
					building->C4Applied = true;
					// The clock word receives a stack word (no data).
					building->C4Timer.StartTime = Unsorted::CurrentFrame;
					building->C4Timer.TimeLeft = delay;
				}
				IsAlive = true; // +0x90
				Health = 1;     // +0x6C
				return DamageState::PostMortem;
			}
		}
	} else if (result == DamageState::PostMortem) {
		return result;
	}
	if (result != DamageState::Unaffected) {
		// (The clock words below receive a stack word; they carry no data.)
		RadarFlashTimer.StartTime = Unsorted::CurrentFrame; // +0x174
		RadarFlashTimer.TimeLeft = RulesClass::Instance->RadarCombatFlashTime; // +0x8C
		if (result != DamageState::NowDead && GetTechnoType()->CanDisguise && !GetTechnoType()->PermaDisguise) { // +0xD2F, +0xD30
			if (IsDisguised()) { // slot 49
				ClearDisguise(); // slot 284
			}
			InfantryBlinkTimer.StartTime = Unsorted::CurrentFrame; // +0x1E0
			InfantryBlinkTimer.TimeLeft = *damage * 2;
		}
	}
	if (Health == 0) {
		result = DamageState::NowDead;
	}

	if (result == DamageState::NowDead) {
		if constexpr (Library::Points) {
			// LIBRARY Delta4 RevengeWeapon= (Phobos 0.4): on the killer.
			Library::Delta4::Revenge(this, attacker, warhead);
			// LIBRARY Delta6 KillWeapon= (Phobos 0.5): the warhead's kill
			// weapons.
			Library::Delta6::Kill_Weapons(this, attacker, warhead, attackingHouse);
			// LIBRARY Delta4 ExpireWeapon.TriggerOn=death (Phobos 0.4).
			Library::Delta4::Attached_Died(this);
			// LIBRARY Performance (YR OS's own) Debris=, Smoke=: the wreck
			// bursts and burns (the picture only).
			if (WhatAmI() == AbstractType::Unit || WhatAmI() == AbstractType::Aircraft) {
				Library::Performance::World_Wreck(this);
			}
		}
		if (SlaveManager != nullptr) { // +0x2D8
			// LIBRARY Beta4 fix 94 (NPatch Extended): the attacking house.
			SlaveManager->Killed(static_cast<TechnoClass *>(attacker),
				Library::Points ? Library::Beta4::Liberating_House(nullptr, attackingHouse) : nullptr); // 0x6B0AE0
		}
		if (DrainTarget != nullptr) { // +0x1CC
			if (DrainAnim != nullptr) { // +0x1D4
				DrainAnim->UnInit();
				DrainAnim = nullptr;
			}
			if (DrainTarget != nullptr) {
				DrainTarget->DrainingMe = nullptr; // +0x1D0
				if (DrainTarget->Owner != nullptr) {
					DrainTarget->Owner->RecheckPower = true; // +0x5778
				}
				DrainTarget = nullptr;
			}
		}
		TechnoClass * const drainer = DrainingMe;
		if (drainer != nullptr) {
			if (drainer->DrainAnim != nullptr) {
				drainer->DrainAnim->UnInit();
				drainer->DrainAnim = nullptr;
			}
			if (drainer->DrainTarget != nullptr) {
				drainer->DrainTarget->DrainingMe = nullptr;
				if (drainer->DrainTarget->Owner != nullptr) {
					drainer->DrainTarget->Owner->RecheckPower = true;
				}
				drainer->DrainTarget = nullptr;
			}
		}
		if (CaptureManager != nullptr) { // +0x2BC
			CaptureManager->FreeAll(); // 0x472140
		}
		if (GetTechnoType()->VoiceDie.Count > 0 && Owner->IsControlledByCurrentPlayer()) { // +0x4BC
			if constexpr (Library::Points) {
				// LIBRARY Gamma12 VoiceDie.Override= (Ares 3.0): the
				// warhead's voice in place of the type's, or none.
				int const voice = Library::Gamma12::Die_Override(warhead, true);
				if (voice == Library::Gamma12::NoOverride) {
					PlayOneOf(GetTechnoType()->VoiceDie, Location);
				} else if (voice >= 0) {
					VocClass::PlayAt(voice, Location, nullptr);
				}
			} else {
				PlayOneOf(GetTechnoType()->VoiceDie, Location);
			}
		}
		if (GetTechnoType()->DieSound.Count > 0) { // +0x510
			if constexpr (Library::Points) {
				// LIBRARY Gamma12 DieSound.Override= (Ares 3.0).
				int const sound = Library::Gamma12::Die_Override(warhead, false);
				if (sound == Library::Gamma12::NoOverride) {
					PlayOneOf(GetTechnoType()->DieSound, Location);
				} else if (sound >= 0) {
					VocClass::PlayAt(sound, Location, nullptr);
				}
			} else {
				PlayOneOf(GetTechnoType()->DieSound, Location);
			}
		}
		SendToEachLink(RadioCommand::NotifyUnlink); // slot 160
		Stun();                                     // slot 232
		if (FireParticleSystem != nullptr) { // +0x304
			FireParticleSystem->UnInit();
			FireParticleSystem = nullptr;
		}
		// A falling bomb that comes down on water leaves nothing more.
		bool sunk = false;
		if (GetHeight() <= 10 && IsABomb) { // slot 114; +0x8F
			CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y}); // 0x565730
			sunk = cell->Land == LandType::Water; // +0xEC
		}
		if (!sunk) {
			if (GetTechnoType()->MaxDebris > 0) { // +0x5BC
				int left = ScenarioClass::Instance->Random.RandomRanged(GetTechnoType()->MinDebris,
					GetTechnoType()->MaxDebris - 1); // +0x5C0
				if (GetTechnoType()->DebrisTypes.Count > 0) { // +0x314
					// Voxel debris, type by type in turn, each at most its
					// DebrisMaximums entry, until the count is used up.
					// (Quirk kept: maximums of 0 for every type never end.)
					int index = 0;
					while (left > 0) {
						int const maximum = GetTechnoType()->DebrisMaximums.Items[index]; // +0x330
						// The draw made positive as the executable does it (cdq,
						// xor, sub: 0x80000000 stays negative).
						int const drawn = ScenarioClass::Instance->Random.Random();
						unsigned const sign = static_cast<unsigned>(drawn >> 31);
						int const magnitude = static_cast<int>((static_cast<unsigned>(drawn) ^ sign) - sign);
						// LIBRARY Delta6 DebrisMinimums= (Phobos 0.5): the
						// draw within minimum..maximum.
						int count = Library::Points ? Library::Delta6::Debris_Count(GetTechnoType(), index, maximum, magnitude)
													: magnitude % (maximum + 1);
						if (count >= left) {
							count = left;
						}
						for (int i = 0; i < count; ++i) {
							CoordStruct coords;
							GameNew<VoxelAnimClass>(GetTechnoType()->DebrisTypes.Items[index], GetCoords(&coords), Owner); // 0x7493B0
						}
						left -= count;
						++index;
						if (index >= GetTechnoType()->DebrisTypes.Count) {
							// LIBRARY Delta2 DebrisMaximums= (Phobos 0.2): one pass;
							// LIBRARY Delta6 DebrisTypes.Limit= (Phobos 0.5).
							if (Library::Points && Library::Delta6::Debris_Limited(GetTechnoType())) {
								break;
							}
							index = 0;
						}
					}
				}
				if (GetTechnoType()->DebrisAnims.Count > 0) { // +0x5C4
					for (; left > 0; --left) {
						CoordStruct coords;
						GetCoords(&coords);
						coords.Z += 20;
						int const pick = ScenarioClass::Instance->Random.RandomRanged(0, GetTechnoType()->DebrisAnims.Count - 1);
						GameNew<AnimClass>(GetTechnoType()->DebrisAnims.Items[pick], coords, 0, 1, 0x600u, 0, false); // 0x421EA0
					}
				} else if (GetTechnoType()->DebrisTypes.Count == 0) {
					for (; left > 0; --left) {
						CoordStruct coords;
						GetCoords(&coords);
						coords.Z += 20;
						DynamicVectorClass<AnimTypeClass *> const & metal = RulesClass::Instance->MetallicDebris; // +0x13C
						int const pick = ScenarioClass::Instance->Random.RandomRanged(0, metal.Count - 1);
						GameNew<AnimClass>(metal.Items[pick], coords, 0, 1, 0x600u, 0, false);
					}
				}
			}
			WeaponTypeClass const * const weapon = GetWeapon(CurrentWeaponNumber)->WeaponType; // slot 254; +0x138
			// LIBRARY Delta4 Explodes.DuringBuildup=no (Phobos 0.4).
			if ((Library::Points ? Library::Delta4::Explodes(this) : GetTechnoType()->Explodes) || HasAbility(EXPLODES) // +0xD15
				|| (weapon != nullptr && weapon->Suicide) // +0x144
				|| (Library::Points && Library::Beta4::Suicided(this))) { // LIBRARY Beta4 fix 44 (NPatch Extended)
				// The passengers die with it (LIBRARY Delta3
				// Explodes.KillPassengers= (Phobos 0.3): unless spared).
				while (Passengers.FirstPassenger != nullptr // +0x118
					&& !(Library::Points && Library::Delta3::Spare_Passengers(this))) {
					FootClass * const first = Passengers.GetFirstPassenger();
					if (first->Team != nullptr) {
						first->Team->LiberateMember(first, -1, false);
					}
					FootClass * const passenger = Passengers.RemoveFirstPassenger(); // 0x473430
					if (passenger != nullptr) {
						// 0x707CB0: its own passengers, itself the source
						// (LIBRARY Delta3 (Phobos 0.3): the killer).
						passenger->KillPassengers(Library::Points
							? Library::Delta3::Nested_Killer(static_cast<TechnoClass *>(attacker), passenger) : passenger);
						passenger->RegisterDestruction(static_cast<TechnoClass *>(attacker)); // slot 56
						passenger->UnInit();                   // slot 62
					}
				}
				if constexpr (Library::Points) {
					// LIBRARY Gamma7 DeathWeapon.Suppress= (Ares 0.A): the
					// killing blow's warhead.
					Library::Gamma7::Set_Killing_Warhead(warhead);
					Library::Beta4::Set_Killing_Warhead(warhead);
				}
				FireDeathWeapon(0); // 0x70D690
				if constexpr (Library::Points) {
					Library::Gamma7::Set_Killing_Warhead(nullptr);
					Library::Beta4::Set_Killing_Warhead(nullptr);
				}
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma5 TiberiumSpill=, TiberiumRemains= (Ares 0.5).
				Library::Gamma5::Tiberium_Death(this);
			}
		}
		if (AttachedBomb != nullptr) { // +0x38
			AttachedBomb->Detonate(); // 0x438720
		}
		return result;
	}
	// LIBRARY Delta6 CombatAlert= (Phobos 0.5): the player's techno hurt.
	if (Library::Points && result != DamageState::Unaffected && *damage > 0) {
		Library::Delta6::Combat_Alert(this, warhead, attacker, attackingHouse);
	}
	if (result == DamageState::NowYellow) {
		TechnoTypeClass const * const type = GetTechnoType();
		if (type->VoiceFeedback.Count > 0 && Randomizer::Global.RandomRanged(0, 99) < 30 // +0x4D8
			&& Owner->IsControlledByCurrentPlayer()) {
			unsigned const pick = static_cast<unsigned>(Randomizer::Global.Random()) % static_cast<unsigned>(type->VoiceFeedback.Count);
			CoordStruct coords;
			VocClass::PlayAt(type->VoiceFeedback.Items[pick], *GetCoords(&coords), nullptr);
		}
	} else if (result != DamageState::Unaffected && result != DamageState::NowRed) {
		// Unchanged: the damage sound (played twice, quirk kept), and an AI
		// base's defenders are called.
		// LIBRARY Delta6 DisableDamageSound= (Phobos 0.5): neither.
		if (GetTechnoType()->DamageSound != -1 && !(Library::Points && Library::Delta6::Quiet_Damage(this))) { // +0x538
			VocClass::PlayAtPos(GetTechnoType()->DamageSound, Location, 0); // 0x750E20
		}
		if (GetTechnoType()->DamageSound != -1 && !(Library::Points && Library::Delta6::Quiet_Damage(this))) {
			VocClass::PlayAtPos(GetTechnoType()->DamageSound, Location, 0);
		}
		// LIBRARY Delta4 Nonprovocative= (Phobos 0.4): no defence called.
		if ((GetTechnoType()->ToProtect || unknown_bool_3CF) && !Owner->IsControlledByHuman() && attacker != nullptr // +0xC96; +0x3CF
			&& !(Library::Points && Library::Delta4::Nonprovocative(warhead))) {
			// The attacker goes as it is; BaseIsAttacked asks its threat
			// (slot 176) before anything else, so only a techno can be
			// asked here; any other attacker would leave at its kind test
			// with nothing done.
			if ((attacker->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) {
				BaseIsAttacked(static_cast<TechnoClass *>(attacker)); // 0x708080
			}
		}
		// (The original returns here for NowDead, which never gets here.)
	}

	if (attacker != nullptr && !Owner->IsAlliedWith(static_cast<ObjectClass const *>(attacker))) { // 0x4F9A90
		HasBeenAttacked = true; // +0x3D1
	}
	// LIBRARY Gamma10 (Ares 0.E): a heal or a hit that dealt nothing
	// leaves it cloaked.
	// LIBRARY Delta3 DecloakDamagedTargets= (Phobos 0.3): the warhead's say.
	if (Library::Points ? !Library::Gamma10::Stays_Cloaked(healing, *damage) && Library::Delta3::Decloaks(warhead) : true) {
		Reveal(); // slot 63
	}
	if (GetHealthPercentage() > RulesClass::Instance->ConditionYellow) { // 0x5F5C60; +0x1700
		// Healthy again: the smoke goes (the pointer is left as it is).
		if (DamageParticleSystem != nullptr) { // +0x310
			DamageParticleSystem->UnInit();
		}
	} else if (result == DamageState::NowYellow || result == DamageState::NowRed) {
		// Smoke: one of the type's damage particle systems that behave as
		// smoke, at the type's particle offset.
		DynamicVectorClass<ParticleSystemTypeClass *> smoke;
		for (int i = GetTechnoType()->DamageParticleSystems.Count - 1; i >= 0; --i) { // +0x778
			ParticleSystemTypeClass * const system = GetTechnoType()->DamageParticleSystems.Items[i];
			if (system->BehavesLike == 0) { // +0x2B4
				smoke.AddItem(system);
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma6 DamageSmokeParticleSystems= (Ares 0.7): the
			// list given, whatever its systems behave like.
			int const own = Library::Gamma6::Damage_System_Count(GetTechnoType(), false);
			if (own >= 0) {
				smoke.Clear();
				for (int i = 0; i < own; ++i) {
					smoke.AddItem(Library::Gamma6::Damage_System(GetTechnoType(), false, i));
				}
			}
		}
		if (DamageParticleSystem == nullptr && smoke.Count > 0 && GetHeight() > -10) {
			CoordStruct offset;
			GetTechnoType()->GetParticleSysOffset(&offset); // 0x7178C0
			CoordStruct const at{Location.X + offset.X, Location.Y + offset.Y, Location.Z + offset.Z};
			int const pick = ScenarioClass::Instance->Random.RandomRanged(0, smoke.Count - 1);
			CoordStruct const none{0, 0, 0}; // 0xB0EA90
			DamageParticleSystem = GameNew<ParticleSystemClass>(smoke.Items[pick], at, nullptr, this, none, nullptr); // 0x62DC50
		}
	}
	if (healing) {
		return result;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 Taunt= (Phobos 0.5): it attacks the source.
		if (Library::Delta6::Taunted(this, attacker, warhead)) {
			return result;
		}
	}

	bool const foot = (AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0;
	// LIBRARY Delta4 Nonprovocative= (Phobos 0.4): no retaliation.
	if (CanRetaliateToAttacker(attacker, warhead) // 0x7087C0
		&& !(Library::Points && Library::Delta4::Nonprovocative(warhead))) {
		if (attacker != nullptr) {
			int const weaponIndex = SelectWeapon(attacker); // slot 185
			bool answer = true;
			if (!IsCloseEnough(attacker, weaponIndex) && Owner->IsControlledByHuman()) { // slot 234
				// A human's object out of reach answers only within its
				// sight and a half cell.
				CoordStruct from;
				CoordStruct to;
				CoordStruct const & them = *attacker->GetCoords(&from);
				CoordStruct const & me = *GetCoords(&to);
				double const x = static_cast<double>(me.X - them.X);
				double const y = static_cast<double>(me.Y - them.Y);
				double const z = static_cast<double>(me.Z - them.Z);
				double const sum = FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(x, x), FPU::Chop_Multiply(z, z)),
					FPU::Chop_Multiply(y, y));
				int const apart = FPU::Ftol(Math::sqrt(sum)); // 0x4CAC40
				double const reach = FPU::Chop_Multiply(static_cast<double>(GetTechnoType()->Sight) + 0.5, 256.0); // +0x5E8; 0x7E1710
				answer = !(reach < static_cast<double>(apart));
			}
			// LIBRARY Beta4 fix 42 (NPatch Extended): the computer's object
			// keeps a target still in reach.
			if (answer && !(Library::Points && Library::Beta4::Keeps_Target(this, attacker))) {
				Override_Mission(Mission::Attack, attacker, nullptr); // slot 125
			}
		}
		if (foot && Target == nullptr && static_cast<FootClass *>(this)->Destination == nullptr) { // +0x2B4; +0x5A4
			if (RulesClass::Instance->PlayerScatter || HasAbility(SCATTER)) { // +0x17ED
				ScatterFrom(this);
			}
		}
		return result;
	}
	if (foot && GetMissionControl()->Scatter && !IsTether) { // 0x5B3A00, +0x09; +0x418
		// The original raises a COM error (0x7DC720 with E_POINTER) for a
		// foot without a locomotor; here such a foot is not moving.
		ILocomotion * const locomotor = static_cast<FootClass *>(this)->Locomotor; // +0x674
		bool const moving = locomotor != nullptr && locomotor->Is_Moving(); // ILocomotion slot 4
		if (!moving && Target == nullptr && static_cast<FootClass *>(this)->Destination == nullptr
			&& WhatAmI() != AbstractType::Aircraft) {
			if (!Owner->IsControlledByHuman() || RulesClass::Instance->PlayerScatter || HasAbility(SCATTER)) {
				ScatterFrom(this);
			}
		}
	}
	return result;
}
