#pragma once

// Library Delta 4: Phobos 0.4 and 0.4.0.1 (2025 to 2026-01), series P4
// (docs/LIBRARIES.md "Delta 4"). 0.4's changes to the keys of Delta 1 to 3
// stay with them (delta1*.cpp to delta3*.cpp by Delta_Series()); this
// header holds what they share. Read by gamemd's own files: forward
// declarations only (VC6).

#include "core/basicstructures.h"
#include "runtime/structures.h"

class AbstractClass;
class AnimTypeClass;
class BuildingClass;
class BuildingTypeClass;
class BulletClass;
class CCINIClass;
class HouseClass;
class INIClass;
class ObjectClass;
class TechnoClass;
class TechnoTypeClass;
class UnitClass;
class WarheadTypeClass;
class WeaponTypeClass;

namespace Library {
namespace Delta4 {

// Delta_Series() is 4 or more.
bool In_Series();

// [Warhead] EffectsRequireVerses= (yes): Phobos' own warhead effects
// (critical hits, the shield keys, RemoveDisguise=, RemoveMindControl=)
// reach a techno only through a non-zero Verses= against its armor, its
// shield's while the shield stands and the warhead does not penetrate
// it. True outside the series.
bool Effects_Reach(WarheadTypeClass const * warhead, TechnoClass const * techno);

// CellSpread reaching a techno (0.4): a building through any cell of its
// foundation, each cell's centre at the building's height; anything else
// (and a building outside the series) through its centre, as before.
bool Spread_Reaches(TechnoClass const * techno, CoordStruct const & centre, int reach);

// The anim's ExtraShadow= (yes): a tumbling debris or meteor animation's
// ground picture (0.4; Delta 1 asked Shadow=).
bool Extra_Shadow(AnimTypeClass const * type);

// A hovering jumpjet vehicle turns its body to its target as other units
// do: when the weapon it would fire at it is not OmniFire= (0.4, the
// [JumpjetControls] TurnToTarget= keys retired). Not a TurretSpins= one.
bool Jumpjet_Faces(UnitClass const * unit);

void Read_Warhead(WarheadTypeClass const * warhead, INIClass * ini);
void Read_Anim_Type(AnimTypeClass const * type, INIClass * ini);
void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini);

// The damage's own warhead keys (delta4damage.cpp).
// PenetratesIronCurtain= / PenetratesForceShield=: the curtain (the force
// shield) does not stop the warhead's damage.
bool Curtain_Penetrated(TechnoClass const * techno, WarheadTypeClass const * warhead);
// RemoveParasite=: whether a hit of the warhead (`healing` a heal) makes a
// parasite leave; gamemd: a heal.
bool Removes_Parasite(WarheadTypeClass const * warhead, bool healing);
// ApplyModifiersOnNegativeDamage=: a heal through PercentAtMax= and
// Verses= (Negative_Damage, never above 0).
bool Negative_Modified(WarheadTypeClass const * warhead);
int Negative_Damage(int damage, WarheadTypeClass const * warhead, int armor, int distance);
// Nonprovocative=: no announcement, attacked events, base defence or
// retaliation.
bool Nonprovocative(WarheadTypeClass const * warhead);
// A CanC4=no building's point of damage not given: a heal, or
// CanC4.AllowZeroDamage=yes.
bool C4_Spared(BuildingClass const * building, int damage);
void Read_Damage_Keys(WarheadTypeClass const * warhead, INIClass * ini);
void Read_Building_Damage(BuildingTypeClass const * type, INIClass * ini);
void Reset_Damage();

// The detonation's keys (delta4warheads.cpp).
// CreateAnimsOnZeroDamage=: SelectDamageAnimation's pick for no damage.
bool Zero_Damage_Anims(WarheadTypeClass const * warhead);
// Conventional.IgnoreUnits=: a hit surface ship's water splashes.
bool Ignores_Units(WarheadTypeClass const * warhead);
// AnimList.* and SplashList.* (CreateAll, CreationInterval, ScatterMin,
// ScatterMax; Crit.AnimList.CreateAll=): the bullet's animations made here
// (or none this time); false: gamemd's one.
bool Detonation_Anims(BulletClass * bullet, AnimTypeClass * picked, CoordStruct const & where);
// Critical hits: Crit.AffectsHouses=, a shield's ImmuneToCrit=,
// Crit.AnimList.CreateAll= (on the targets or in AnimList='s place),
// Crit.Warhead.FullDetonation= (true: done here), Crit.ActiveChanceAnims=.
bool Crit_House_Affected(WarheadTypeClass const * warhead, HouseClass const * firer, TechnoClass const * techno);
bool Crit_Immune_Shield(TechnoClass const * techno);
bool Crit_Creates_All(WarheadTypeClass const * warhead, bool onTargets);
bool Crit_Full_Detonation(WarheadTypeClass const * warhead, WarheadTypeClass * critWarhead, int damage,
	TechnoClass * target, TechnoClass * firer);
void Active_Chance_Anim(WarheadTypeClass const * warhead, CoordStruct const & where, TechnoClass const * firer);
// A warhead's detonation through a projectile of its own at `where` (on
// `target`, else the cell); false when none could be made.
bool Detonate_Full(WarheadTypeClass * warhead, int damage, AbstractClass * target, CoordStruct const & where,
	TechnoClass * firer, HouseClass * house);
// Debris: Debris.Conventional= (none on water), the count's top (0.4:
// MaxDebris=; gamemd MaxDebris - 1), DebrisAnims= in MetallicDebris='s
// place (Debris_Total: its count, else `stock`'s; Debris_Pick: its entry,
// else `stock`'s).
bool Debris_Skipped(WarheadTypeClass const * warhead, CoordStruct const & where);
int Debris_Most(WarheadTypeClass const * warhead);
int Debris_Total(WarheadTypeClass const * warhead, int stock);
AnimTypeClass * Debris_Pick(WarheadTypeClass const * warhead, int index, AnimTypeClass * const * stock);
// Rocker.AmplitudeOverride= and .AmplitudeMultiplier=: the rocker's
// amount (gamemd the damage).
double Rocker_Amount(WarheadTypeClass const * warhead, int damage);
// AmbientDamage.Warhead=, AmbientDamage.IgnoreTarget=; a railgun's
// ambient damage (true: dealt here; 0.4 also where the line met the
// ground).
WarheadTypeClass * Ambient_Warhead(WeaponTypeClass const * weapon);
bool Ambient_Spares(WeaponTypeClass const * weapon, ObjectClass const * object, AbstractClass const * target);
bool Railgun_Damage(TechnoClass * firer, WeaponTypeClass const * weapon, ObjectClass * const * objects, int count,
	AbstractClass const * target);
// ExtraWarheads=: after the bullet's own detonation.
void Extra_Warheads(BulletClass * bullet, CoordStruct const & where);
void Read_Detonation_Keys(WarheadTypeClass const * warhead, INIClass * ini);
void Read_Weapon(WeaponTypeClass const * weapon, INIClass * ini);
void Read_Shield_Crit(CCINIClass * ini);
void Reset_Detonation();

// Weapon selection and firing (delta4weapons.cpp). ROF_Random_Delay:
// GetROF's random frames (ROF.RandomDelay=, the weapon's else
// [CombatDamage]'s; gamemd 0 to 2). Kicks_Out: KickOutPassengers= of the
// weapon an aircraft fires (yes: gamemd's drop). Forced_Weapon:
// ForceWeapon.Cloaked=, ForceWeapon.Disguised= (-1: none).
int ROF_Random_Delay(WeaponTypeClass const * weapon);
bool Kicks_Out(TechnoClass * techno, int weaponIndex);
int Forced_Weapon(TechnoClass const * techno, TechnoClass const * target);
void Read_Weapon_Firing(WeaponTypeClass const * weapon, INIClass * ini);
void Read_Techno_Weapons(TechnoTypeClass const * type, INIClass * ini);
void Read_Combat(CCINIClass * ini);
void Reset_Weapons();

// Forgets the keys read (Library::Clear).
void Reset();

} // namespace Delta4
} // namespace Library
