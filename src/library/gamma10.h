#pragma once

// Not game functions: library Gamma 10, Ares 0.E, 1.0 and 1.0p1 (series
// A10; docs/LIBRARIES.md, "Gamma 10"; the survey
// re/survey/ares-0.E-1.0p1-changes.md). Gamma 10 carries Gamma 9 to 1:
// what 0.E to 1.0p1 changed asks for the series here (In_Series:
// Library::Gamma_Series() >= 10). Sources src/library/gamma10*.cpp.

#include "runtime/structures.h"

class BuildingClass;
class CCINIClass;
class FootClass;
class HouseClass;
class INIClass;
class ObjectClass;
class TechnoClass;
class TechnoTypeClass;
class VoxelAnimTypeClass;
class WarheadTypeClass;
class WeaponTypeClass;

namespace Library {
namespace Gamma10 {

bool In_Series();

// The readers, from library.cpp's dispatch for the series: the techno
// types' keys, the warheads' and rules' general sections (every INI read,
// the map's too).
void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini);
void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini);
void Read_General(CCINIClass * ini);
void Reset();

// Veteran and elite abilities (gamma10abilities.cpp; new/veteranabilities,
// 0.E): RADIMMUNE, UNWARPABLE, POISONIMMUNE, PSIONICWEAPONIMMUNE,
// PSIONICSIMMUNE and PROTECTED_DRIVER in VeteranAbilities= and
// EliteAbilities= (an elite has its veteran abilities too, as gamemd's
// own). Immune (`stock` or the ability): RadImmune for ImmuneToRadiation
// (TechnoClass::ReceiveDamage's Radiation= hit, FootClass's radiation
// sites), Unwarpable for Warpable=no (TemporalClass::CanWarpTarget),
// PoisonImmune and PsionicWeaponImmune for ImmuneToPoison and
// ImmuneToPsionicWeapons (ReceiveDamage's Poison= and PsychicDamage=
// hits), PsionicsImmune for ImmuneToPsionics (Psychedelic= hits and
// fire, CaptureManagerClass::CanCapture, CanBePermaMindControlled; not
// the Psychic Dominator, which overrides it as it overrides the flag).
// Modelled: the Desolator's own deploy (InfantryClass) keeps asking the
// type's flag.
int const RadImmune = 0;
int const Unwarpable = 1;
int const PoisonImmune = 2;
int const PsionicWeaponImmune = 3;
int const PsionicsImmune = 4;
int const ProtectedDriver = 5;
bool Has_Ability(TechnoClass const * techno, int ability);
bool Immune(TechnoClass const * techno, int ability, bool stock);

// KillDriver (gamma10abilities.cpp; new/killingdrivers, 0.E), asked by
// Gamma 2's Kill_Driver in the series:
// - applied as regular damage: CellSpread (no direct-hit test) and
//   Driver_Spared: PROTECTED_DRIVER (unconditional,
//   ProtectedDriver.MinHealth= not asked), a Radiation=, Poison= or
//   PsychicDamage= warhead against the matching immunity (type or
//   ability), an Iron-Curtained or force-shielded vehicle. Modelled: those
//   three immunities as "all immunities" (the docs name ImmuneToPoison).
// - [Warhead] KillDriver.Chance= (100%): Driver_Chance, the scenario's
//   generator drawn only below 100% (0.01% steps), after every other test.
bool Driver_Spared(TechnoClass const * vehicle, WarheadTypeClass const * warhead);
bool Driver_Chance(WarheadTypeClass const * warhead);

// The warheads' durations (gamma10warheads.cpp; new/warheads, 0.E; read
// from Read_Warhead_Type, a later read without a key keeps it), on every
// techno within the warhead's CellSpread whose armor its Verses do not
// zero (the firer's allies only with AffectsAllies=yes, as Gamma 1's and
// 4's warheads), at BulletClass's detonation after the damage
// (Apply_Durations):
// - Sonar.Duration= (frames, 0): uncloaked, and kept from cloaking again
//   (Sonar_Holds, in TechnoClass::IsReadyToCloak with Gamma 1's sonar);
// - Flash.Duration= (frames, 0): TechnoClass::Flash, when the hit deals
//   damage (none for a heal);
// - DisableWeapons.Duration= (frames, 0): Weapons_Disabled, the rearm
//   answer at the top of TechnoClass::GetFireError (the target kept,
//   reloading goes on; death weapons and C4 are not fire);
// - NukeFlash.Duration= (frames; 30 for the warhead named NUKE, else 0):
//   the nuke flash fades in and holds that long (NukeFlash::Duration
//   after FadeIn), 0 none. Flash_Nuke, at the NUKE projectile's ground
//   path in BulletClass's update: true in the series (gamemd's FadeIn
//   skipped). Modelled: the warhead named NUKE flashes there, where
//   gamemd's did; any other at its detonation. Overlapping flashes restart
//   the fade.
void Read_Warhead_Durations(WarheadTypeClass const * warhead, INIClass * ini);
int Nuke_Flash_Duration(WarheadTypeClass const * warhead);
bool Flash_Nuke(WarheadTypeClass const * warhead);
void Apply_Durations(WarheadTypeClass const * warhead, CoordStruct const & coords, TechnoClass const * firer, int damage);
// [Warhead] AttachEffect.PenetratesIronCurtain= (no; new/attacheffect):
// Effect_Blocked, in Gamma 4's Apply_Effects: in the series an
// Iron-Curtained or force-shielded techno takes no warhead's effect
// unless it says yes. Modelled: before 0.E the effect attached (the docs
// do not say); a techno's own effect is not concerned.
bool Effect_Blocked(WarheadTypeClass const * warhead, TechnoClass const * techno);
bool Sonar_Holds(TechnoClass const * techno);
bool Weapons_Disabled(TechnoClass const * techno);
void Reset_Warheads();

// RelativeDamage= (gamma10damage.cpp; new/warheads/relativedamage, 0.E;
// read from Read_Warhead_Type, a later read without a key keeps it):
// [Warhead] RelativeDamage= (no), RelativeDamage.Buildings=, .Aircraft=,
// .Infantry=, .Vehicles= (percent, -100 to 100, a value outside taken to
// the nearer end; 0). Relative_Damage, at the top of
// TechnoClass::ReceiveDamage: with RelativeDamage=yes the damage becomes
// the victim's kind's share (Organic=yes vehicles count as infantry,
// ConsideredAircraft=yes ones as aircraft) of its type's Strength
// (positive) or its health left (negative), truncated, negative when the
// hit's Damage= was (a heal); true for a share of 0 (no damage: the hit
// leaves it alone). The country's and the rank's armor, Verses and the
// CellSpread falloff follow as for any damage. Modelled: the falloff
// (the docs name only the multipliers and Verses); infantry's
// ProneDamage=/DeployedDamage= are overwritten (the docs: not supported).
void Read_Relative_Damage(WarheadTypeClass const * warhead, INIClass * ini);
bool Relative_Damage(TechnoClass const * techno, WarheadTypeClass const * warhead, int * damage);
void Reset_Damage();

// Technos (gamma10techno.cpp; Read_Techno_Keys from Read_Techno_Type,
// Read_Techno_General from Read_General; a later read without a key
// keeps it):
// - [TechnoType] Chronoshift.Crushable= (yes) and [General]
//   ChronoInfantryCrush= (yes; new/chronoshift): Chrono_Crushes, in
//   TeleportLocomotionClass::Clear_Landing, false when the arriving foot
//   dies in place of the foot it lands on: that one's type says
//   Crushable=no, or the arrival is infantry, the occupant not, and
//   ChronoInfantryCrush=no. Buildings are not concerned. Modelled: "onto
//   tanks" as onto any foot that is not infantry.
// - [TechnoType] Promote.IncludePassengers= (no; new/promotion):
//   Promote_Passengers, in TechnoClass's update where the rank is
//   remembered: every Trainable=yes passenger takes the transport's rank
//   (the rank, not the experience: elite 2.0, veteran 1.0, rookie 0.0).
//   Modelled: the first look too (a transport built a veteran hands its
//   rank to its Initial Payload).
// - [BuildingType] SpyEffect.SabotageDelay= (frames, 0 none; below 0
//   [CombatDamage] C4Delay= minutes times 900; new/buildings/spybehavior):
//   Sabotage, after Gamma 1's SpyEffect.Custom=yes effects: the charge
//   of an infantry's C4 (C4Applied, the timer, a flash of half the
//   fuse), a running charge only shortened. Modelled: no one credited
//   (C4AppliedBy kept).
void Read_Techno_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Techno_General(CCINIClass * ini);
bool Chrono_Crushes(FootClass const * arriving, ObjectClass const * occupant);
void Promote_Passengers(TechnoClass * transport);
bool Sabotage(BuildingClass * building);
void Reset_Technos();

// Fixes (gamma10fixes.cpp), each true or acting in the series only:
// - Construction Yard capture (0.E, bugfixes/type1/conyardcapture):
//   Conyard_Captured, in BuildingClass's capture before the factory
//   queues are updated: the old owner's five building factories give up a
//   production no other building of its own could make, as
//   BuildingClass::Disappear does. Modelled: the crash as the production
//   left on the old owner's combat (and building) tab.
// - Voxel animation damage (0.E, bugfixes/type1/voxelanimdamage):
//   Voxel_Damage, in VoxelAnimClass's bounce: a copy of the type's Damage
//   is dealt (the type's own field no longer changed), nothing without a
//   Warhead; true when it acted (gamemd's call skipped).
// - Assaulter mix-up (0.E, bugfixes/type2/assaultermixup): in
//   BuildingClass::KillOccupants, In_Series: the occupant is registered as
//   destroyed by the assaulter (gamemd registers the assaulter as destroyed
//   by each occupant).
// - Cloak damage (0.E, bugfixes/type2/cloakdamage): Stays_Cloaked, before
//   TechnoClass::ReceiveDamage's Reveal: a heal or a hit that dealt
//   nothing leaves the target cloaked.
// - Save games (1.0, ui-features/savegames): Save_Magic, the stamp
//   ScenarioClass's save writes and LoadOptionsClass compares (gamemd
//   hides a save of another stamp): gamemd's mixed with [VersionInfo]
//   Name= and Version= (Gamma 6) and the series, so a save of another mod,
//   mod version or Ares series is hidden. Modelled: the series in the
//   stamp ("a compatible Ares"); the loader's own mismatch exit is not.
// - Crates after loading (1.0, bugfixes/type1/savegamecrates):
//   Keeps_Crates: CellClass's load keeps the crate overlays (0xB3, 0xF2)
//   gamemd drops, and MapClass::RemoveCrate takes off a skirmish crate the
//   crate table does not list as it does a campaign's. Modelled: that as
//   the bug ("would not disappear when collected").
// - MissileSpawn on buildings (1.0, bugfixes/type2/missilespawnbuildings):
//   Building_Launcher, in SpawnManagerClass's launch: a carrier that is
//   not a foot has no locomotor to ask (gamemd reads a building's bytes as
//   a foot's locomotor).
// - Radial indicator while minimized (1.0p1,
//   bugfixes/type1/radialindicatorcrash): in Game::DrawRadialIndicator,
//   In_Series: nothing drawn without the tactical view or the Temp
//   surface. Modelled: the crash as their absence (our own FIX
//   RadialNoView's test); the page names no cause.
// - Nuke.Payload= (0.E, new/superweapons/types/multimissile, migration):
//   Listed_Weapon, in Alpha 2's reader of the nuke clones in the series:
//   only a weapon type that already exists when the superweapon is read
//   (declared in [WeaponTypes], or met earlier) is taken; another name
//   leaves the payload as it was (gamemd's FindOrAllocate made one, the
//   "Weedguy hack"). Modelled: the default kept for an unknown name.
void Conyard_Captured(BuildingClass const * building, HouseClass * old);
bool Voxel_Damage(ObjectClass * object, VoxelAnimTypeClass const * type, int distance);
bool Stays_Cloaked(bool healing, int damage);
unsigned Save_Magic(unsigned stock);
bool Keeps_Crates();
bool Building_Launcher(TechnoClass const * owner);
WeaponTypeClass * Listed_Weapon(char const * name);

} // namespace Gamma10
} // namespace Library
