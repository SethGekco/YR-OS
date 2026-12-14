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
struct MovieUnlockableInfo;
struct VoxelStruct;
struct WeaponStruct;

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
// Script_Hold (Gamma 12's team scripts 69 and 70, Ares 3.0): the sonar
// (uncloaked first) or the disabled weapons for `frames` from now, in
// place of any hold; 0 or less ends it.
void Script_Hold(TechnoClass * techno, bool sonar, int frames);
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
// Gamma 12 (Ares 3.0) reads RelativeDamage.Terrain= (0) as well;
// Relative_Terrain_Share answers whether the warhead deals relative damage
// and gives its share for terrain (Gamma12::Relative_Terrain).
bool Relative_Terrain_Share(WarheadTypeClass const * warhead, int * share);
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

// Gunner keys (gamma10gunner.cpp, new/gunner), in the series only:
// - More than 18 weapons and turrets: Weapon19= and EliteWeapon19= on, up
//   to WeaponCount=, with their art (FLH, BarrelLength, BarrelThickness,
//   TurretLocked), and the turret voxels %sTUR18/%sBARL18 on, up to
//   TurretCount= (127 at most), are kept in a table beside the type;
//   gamemd's arrays hold 18 and its readers wrote on past them (Weapon_Cap
//   and Turret_Cap stop TechnoTypeClass's and ObjectTypeClass's readers at
//   the 18; Read_Gunner_Keys and Load_Chargers take the rest).
//   TechnoTypeClass::GetWeapon and GetEliteWeapon hand out Extra_Weapon
//   past the 18 (an empty weapon past WeaponCount), the voxel draw
//   Charger_Turret and Charger_Barrel, and
//   TechnoClass::SetCurrentWeaponNumber takes any index below
//   Weapon_Limit, so an IFVMode= past 17 is a weapon too.
// - WeaponTurretIndexX= (X = 1..WeaponCount): the turret weapon X turns
//   (Turret_Of, TechnoTypeClass::GetTurretWeapon). The page leaves open
//   what -1 means and which wins over the IFV keys' mapping. Modelled: -1
//   unset, the key ahead of the mapping; a turret the type does not have
//   is warned about in the debug log and ignored.
// - The IFV mapping keys reparsed (Map_Turret, in UnitTypeClass's reader):
//   nothing for weapon -1, the default (gamemd stored the turret into
//   IsChargeTurret's dword), so a section restated without them keeps its
//   mapping; a weapon the type cannot have, or a turret past 127, is
//   warned about in the debug log and skipped.
// - WeaponUINameX= (Weapon_UI_Name, at the top of UnitClass::GetUIName
//   after the disguise): a Gunner=yes unit's tooltip while weapon X is
//   active. Modelled: the label is the whole tooltip (the transport's name
//   not added).
int Weapon_Cap(int count);
int Turret_Cap(int count);
int Weapon_Limit(TechnoTypeClass const * type);
void Read_Gunner_Keys(TechnoTypeClass const * type, INIClass * ini);
bool Map_Turret(TechnoTypeClass * type, char const * key, int turret, int weapon);
int Turret_Of(TechnoTypeClass const * type, int index);
WeaponStruct * Extra_Weapon(TechnoTypeClass const * type, int index, bool elite);
bool Load_Chargers(TechnoTypeClass const * type, char const * imageFile, bool barrels);
void Release_Chargers(TechnoTypeClass const * type);
VoxelStruct const * Charger_Turret(TechnoTypeClass const * art, int turret);
// "<name>.VXL" and "<name>.HVA" into `part` (the old pair released), the
// motion scaled by the body's first section; false when the body file is
// missing (`missing` set, no change) or a part did not load (both
// released). Gamma 12's NoSpawnAlt pair loads through it too.
bool Load_Voxel_Pair(VoxelStruct & part, char const * name, bool & missing);
VoxelStruct const * Charger_Barrel(TechnoTypeClass const * art, int turret);
char16_t const * Weapon_UI_Name(TechnoClass const * techno);
void Reset_Gunners();

// Movie list (gamma10movies.cpp, new/movies), in the series only:
// moviemd.ini [Movies] lists file names (without .BIK) in order, each
// with [<movie>] Description= (a CSF label; a movie without one is left
// out and warned about in the debug log) and Unlockable= (yes).
// Fill_Movies, at the top of GameOptionsClass::Fill_Movie_List: when the
// list has movies it replaces gamemd's (the intro and both sides' tables
// up to their trackers) with the listed ones that are unlocked or not
// Unlockable, in list order; Listed_Movie, in the movie list's answer,
// finds such an entry (no disc asked for). Movie_Played, in
// Game::PlayMovie once the file is found: a listed Unlockable movie is
// unlocked and kept in RA2MD.INI [UnlockedMovies] (<movie>=yes, read back
// with the list), the file written. The page does not say what unlocks a
// movie. Modelled: playing it. Read_Movie_List and Unlock_Movie are the
// parts without files.
void Read_Movie_List(CCINIClass * ini);
bool Fill_Movies(void * listBox);
MovieUnlockableInfo const * Listed_Movie(int answer);
bool Unlock_Movie(char const * name);
void Movie_Played(char const * name);
void Reset_Movies();

// Tunnel networks (gamma10tunnels.cpp, new/buildings/tunnels; 0.E, 1.0's
// text), in the series only: [TunnelTypes] lists the tunnel types, each
// with Passengers= (0) and MaxSize= (0.0); [BuildingType] Tunnel= makes a
// building an entrance (Read_Tunnel_Types from the rules' general
// sections, Read_Tunnel_Keys with the types; a name resolved when asked,
// so the order does not matter). A network is one owner's standing
// entrances of one tunnel type (For_Network): its occupants are the
// entrances' passengers, counted together (Tunnel_Count).
// - Tunnel_Can_Enter, BuildingClass's QueryCanEnter answer after the
//   alliance and mission tests: a vehicle or a soldier, water or land as
//   the building, no balloon, the entrance powered, controlling nothing
//   (as gamemd's absorbers), the network below Passengers= (one place a
//   unit, Size not counted), Size up to MaxSize= and the entrance's
//   SizeLimit= (1.0's text). The vehicles' and soldiers' entry treats an
//   entrance as UnitAbsorb= (UnitClass's cell, destination and position
//   tests) and InfantryAbsorb= (no radio link kept); RequestCompleteEnter
//   answers yes; Tunnel_Entered plays the entrance's EnterTransportSound=.
// - Unloading: the deploy order and Mission_Unload treat an entrance as
//   an absorber; Tunnel_Gather first brings the network's occupants to
//   the unloading entrance (in their order), so they come out of any
//   entrance at once ("units do not travel between them"); Tunnel_Left
//   plays LeaveTransportSound= for each one out.
// - Entrance_Lost, in BuildingClass::Destory before the survivors and in
//   Mission_Selling before the absorbers' evacuation: the occupants go to
//   another entrance of the network (the first standing in the building
//   array); at the last one gamemd's own handling stays: destroyed, its
//   passengers die and the killer is credited (KillPassengers); sold,
//   they evacuate as an absorber's.
// - Pips: Cargo_Places gives an entrance the tunnel's Passengers= as its
//   cargo places; Tunnel_Pips fills the row from the network's occupants
//   as an absorber's (an infantry's Pip, 4 for a vehicle).
// The page also says entrances "are not allowed to have" weapons or
// turrets or to be capturable or mind-controllable, without saying it is
// enforced. Modelled: not enforced (a captured entrance takes its
// occupants into its new owner's network).
void Read_Tunnel_Types(CCINIClass * ini);
void Read_Tunnel_Keys(TechnoTypeClass const * type, INIClass * ini);
bool Is_Tunnel(BuildingClass const * building);
int Tunnel_Count(BuildingClass const * entrance);
bool Tunnel_Can_Enter(BuildingClass const * entrance, TechnoClass const * from);
void Tunnel_Entered(BuildingClass * entrance);
void Tunnel_Left(BuildingClass * entrance);
void Tunnel_Gather(BuildingClass * entrance);
bool Entrance_Lost(BuildingClass * entrance);
int Cargo_Places(TechnoClass const * techno, int stock);
bool Tunnel_Pips(TechnoClass const * techno, int * row, int places);
void Reset_Tunnels();

} // namespace Gamma10
} // namespace Library
