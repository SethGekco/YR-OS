#pragma once
// Not game functions: library Gamma 5, Ares 0.5 (2013-12-21), from the
// release's documentation diffed against 0.4's (docs/LIBRARIES.md,
// "Gamma 5"). Gamma 5 carries Gamma 4 to 1: `Gamma4::In_Series()` and the
// earlier ones hold for it, and what 0.5 changed asks for the series here.

#include <vector>

class AbstractClass;
class BuildingClass;
class BuildingTypeClass;
class BulletClass;
class CellClass;
class ObjectClass;
class ObjectTypeClass;
class CCINIClass;
class FootClass;
class InfantryClass;
class InfantryTypeClass;
class INIClass;
class RulesClass;
class TechnoClass;
class TechnoTypeClass;
class TiberiumClass;
class UnitClass;
class WarheadTypeClass;

namespace Library {
namespace Gamma5 {

// Whether a Gamma series of 5 or later is chosen.
bool In_Series();

// "C4 Veteran Ability" (Type 2): gamemd's soldier that reaches the
// building it was sent to sabotage plants its charge only for a C4=yes
// type, though Mission_Attack sends one whose veteran or elite abilities
// give C4 as well; in the series that one plants it too.
bool C4_Ability(InfantryClass const * infantry);

// Hover units no longer rock under a ripple (the ion cannon's, Gamma 1's
// Ripple.Radius=): true for a unit of a SpeedType=Hover type in the series
// (IonBlastClass::Update skips its tilt). Source: the LP blueprints, no
// page; modelled by the speed type.
bool Ripple_Spares(FootClass const & unit);

// Ivan bombs as shrapnel (new/weapons, 0.5: "supports shrapnel weapons, as
// long as they have a CellSpread of 0.5 or more"): read as a bomb
// projectile that detonates on a cell (a shrapnel fragment's target)
// planting its bomb on the first unit or building in that cell without
// one, when the warhead's CellSpread is 0.5 or more (BulletClass::Detonate,
// before gamemd's plant on a techno target). Modelled.
void Plant_In_Cell(BulletClass * bullet, WarheadTypeClass const * warhead);

// The nine keys whose default 0.5 made their global's last read value
// (migration, "From Ares 0.4 and below"): [Side] DefaultDisguise=, Crew=,
// SurvivorDivisor=, AI.BaseDefenses=, AI.BaseDefenseCounts= and [Weapon]
// IvanBomb.Warhead=, .Damage=, .Delay=, .FlickerRate=. Rules_Read, at the
// end of RulesClass::Read_File, keeps the globals the rules INI's read
// leaves (rulesmd.ini's); in series 1 to 4 a side or weapon without the
// key takes those, in series 5 the live global (after the game mode and the
// map) as gamemd's callers read it. gamma5defaults.cpp.
void Rules_Read(RulesClass const * rules, CCINIClass const * ini);
// Whether rulesmd.ini's values are the defaults: series 1 to 4 after the
// rules INI was read.
bool First_Read_Defaults();
// By gamemd's side order (Allied, Soviet, else Third; GetCrew's Technician
// past the third, no divisor or counts there); none (nullptr, false) when
// the defaults are the live globals: the callers read those.
InfantryTypeClass * First_Disguise(int side);
InfantryTypeClass * First_Crew(int side);
bool First_Divisor(int side, int * divisor);
std::vector<BuildingTypeClass *> const * First_Defenses(int side);
std::vector<int> const * First_Counts(int side);
// The Ivan bomb's: rulesmd.ini's in series 1 to 4, else the live value
// given (the delay: -1, gamemd's Plant set the live one).
WarheadTypeClass * Ivan_Warhead(WarheadTypeClass * live);
int Ivan_Damage(int live);
int Ivan_Delay();
int Ivan_Flicker(int live);
void Reset_Defaults();

// The series' [TechnoType] keys (Read_Techno_Type, each INI) and its
// [General]/[AudioVisual] keys (Read_General, at the end of each INI's
// RulesClass::Read_General). A key not given keeps what an earlier INI
// read; the rules INI starts them afresh.
void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini);
void Read_General(CCINIClass * ini);

// Cloak (new/cloak; gamma5cloak.cpp). [TechnoType] CloakSound=,
// DecloakSound= (sound names; [AudioVisual] CloakSound, DecloakSound),
// Cloakable.Stages= ([General] CloakingStages), Cloakable.Allowed= (yes),
// [InfantryType] Cloakable.Deployed= (no), [BuildingType]
// Cloakable.Powered= (no); [AudioVisual] DecloakSound= (CloakSound),
// [General] CloakHeight= (HoverHeight). In the series:
// - Self_Cloak: cloaking itself (its type's or own flag's cloak,
//   FootClass's CloakStop= test now kept, BalloonHover= types aside, or the
//   CLOAK ability) unless switched off (PoweredUnit=, PoweredBy=, a killed
//   driver), an undeployed Cloakable.Deployed= soldier or an unpowered
//   Cloakable.Powered= building. Otherwise only an allied generator's cell
//   cloaks it, and only at a height of CloakHeight or less (any height for
//   a self-cloak); Cloakable.Allowed=no never cloaks.
// - Ready_Verdict (top of TechnoClass::IsReadyToCloak; -1 gamemd's, 0 not
//   ready), Height_Allows (its last test, gamemd's height 0 or less),
//   Uncloak_Verdict (top of TechnoClass::ShouldNotBeCloaked; -1 gamemd's,
//   1 uncloak, 0 stay).
// - Cloak_Sound: Cloak's (cloaking) and Uncloak's sound; Cloak_Stages and
//   Stage_Share: Uncloak's first stage and VisualCharacter's share.
// - Cloak_Disappearing (around the Disappear of Cloak and of UpdateCloak's
//   cloaked step) and Parasite_Stays (ParasiteClass::PointerExpired): a
//   parasite stays in a victim that cloaks. Is_Disappearing: whether the
//   object is that techno (Gamma 6 asks).
// - Cloak_Allowed: also the cloak crate's (no flag; money for the finder).
// Modelled: CloakHeight read as "the height or less" (YR's 0 the ground);
// a generator-cloaked unit above it uncloaks; CloakStop= for the self-cloak
// only.
void Read_Cloak_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Cloak_General(CCINIClass * ini);
bool Cloak_Allowed(TechnoClass const * techno);
bool Self_Cloak(TechnoClass const * techno);
int Cloak_Height();
int Ready_Verdict(TechnoClass const * techno);
bool Height_Allows(TechnoClass const * techno);
int Uncloak_Verdict(TechnoClass const * techno);
int Cloak_Sound(TechnoClass const * techno, bool cloaking, int sound);
int Cloak_Stages(TechnoClass const * techno, int stages);
int Stage_Share(TechnoClass const * techno, int stage, int share);
void Cloak_Disappearing(TechnoClass const * techno);
bool Is_Disappearing(AbstractClass const * object);
bool Parasite_Stays(FootClass const * victim, bool removed);
void Reset_Cloak();

// Sensor arrays (new/cloak/sensorarray; gamma5sensors.cpp). In the series
// BuildingClass::SensorArrayActivate and Deactivate go through Sensor_Start
// and Sensor_Stop: an array is on once, for its owner, over its
// SensorsSight= (gamemd switched off over CloakRadiusInCells: the cells
// stayed sensed), and off with the owner and range it went on with.
// Update_Sensor (BuildingClass::Update, after the temporal update) turns it
// off when it loses power, is warped out or dies, and over to a new owner;
// on again when that ends. Sensor_Radius: the radial indicator's ring.
// Sensor_Warns ([TechnoType] SensorArray.Warn=, yes) and Sensor_Eva: the
// sensed enemy's radar event (TechnoClass::RadarTrackingUpdate) and with a
// new one EVA_CloakedUnitDetected or EVA_SubterraneanUnitDetected (more
// than 20 leptons under the ground). Modelled: the EVA lines for any
// sensor (gamemd's event is raised for any); a loaded game's arrays taken
// as on when wanted, not saved.
void Read_Sensor_Keys(TechnoTypeClass const * type, INIClass * ini);
bool Sensor_Start(BuildingClass const * building, unsigned * house, int * range);
bool Sensor_Stop(BuildingClass const * building, unsigned * house, int * range);
void Update_Sensor(BuildingClass * building);
// Whether the arrays are tracked as above: the series, or Beta 4's fix 12
// (NPatch Extended: a powered array senses while powered, RA2's).
bool Sensors_Tracked();
int Sensor_Radius(BuildingTypeClass const * type);
bool Sensor_Warns(TechnoClass const * techno);
void Sensor_Eva(int detection);
bool Sensor_Active(BuildingClass const * building);
void Forget_Sensor(TechnoClass const * techno);
void Sensors_Cleared();
void Reset_Sensors();

// Tiberium (new/tiberium; gamma5tiberium.cpp). Keys: [TechnoType]
// TiberiumSpill= (no), TiberiumRemains= (TiberiumHeal= when [General]
// TiberiumHealEnabled=yes, else no), TiberiumProof= (a soldier's is
// gamemd's own key, no; others yes), TiberiumTransmogrify= ([General]'s);
// [BuildingType] Refinery.UseStorage= (no); [General] TiberiumHealEnabled=
// (no), TiberiumHeal= (minutes, 1.13333), TiberiumDamageEnabled= (no);
// [CombatDamage] TiberiumExplosiveWarhead= (none); [Tiberium] Heal.Delay=,
// Heal.Step=, Heal.IStep=, Heal.UStep=, Damage=, Warhead= (Read_Tiberium,
// in TiberiumClass::Read_All after each kind's own read); [General]
// URepairStep= (Heal.UStep='s default; YR no longer reads it: RepairStep
// when not given). In the series:
// - Store_Tiberium (UnitClass's unload at the refinery): at a
//   Refinery.UseStorage= building the load goes into the house's storage
//   (that refinery first, then its other buildings with Storage=, the rest
//   lost) instead of the bank; the purifiers' bonus still goes to the
//   bank. Silos_Needed: EVA_SilosNeeded where gamemd only starts its
//   speech timer (less than 30 free of more than 50). Tiberium_Pips:
//   PipScale=Tiberium pips on a storage building (a refinery or
//   ResourceDestination= one only with Refinery.UseStorage=; no weeder).
// - Building_Spills: gamemd's spill of a destroyed building's load only
//   with TiberiumSpill=yes. Tiberium_Death (TechnoClass::ReceiveDamage's
//   death): a vehicle or soldier with TiberiumSpill=yes spills up to nine
//   bails of the first kind by how full it is (at most its Storage); with
//   TiberiumRemains five tries at a bail on a random neighbouring cell.
// - Tiberium_Explodes (UnitClass::Explode, where gamemd's dead code is):
//   with [CombatDamage] TiberiumExplosive=yes, the warhead and no
//   harvester truce, the bails times their Power as damage over the
//   warhead's own spread (Explosive_Damage).
// - Tiberium_Heal (TechnoClass::Update): a damaged foot with TiberiumHeal=
//   or TIBERIUM_HEAL on ore at HoverHeight or less heals its step
//   (Heal.IStep= soldiers, .UStep= vehicles, .Step= the rest) each delay.
// - Tiberium_Damage (FootClass::UpdatePosition on entering a cell, after
//   the laser fence): with TiberiumDamageEnabled=yes a foot neither
//   TiberiumProof= nor TIBERIUM_PROOF at HoverHeight or less takes the
//   ore's Damage= with its Warhead=; with [Basic]
//   TiberiumDeathToVisceroid=yes a death turns into a [General]
//   SmallVisceroid of Neutral's by TiberiumTransmogrify=.
// - Merge_Visceroids (UnitClass::UpdateVisceroid, once still): two
//   SmallVisceroid= units in one cell become a [General] LargeVisceroid of
//   the first's owner.
// Modelled: storage order and the lost excess, the score counted for all
// of it; nine bails by truncation; remains of the first kind; the heal
// clock per foot from its arrival on ore, not saved; the visceroid placed
// where the dead stood.
void Read_Tiberium_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Tiberium_General(CCINIClass * ini);
void Read_Tiberium(TiberiumClass const * ore, INIClass * ini);
bool Tiberium_Heal_Enabled();
bool Uses_Storage(BuildingTypeClass const * type);
bool Store_Tiberium(BuildingClass * refinery, float amount, int slot);
void Silos_Needed();
bool Tiberium_Pips(TechnoClass const * techno);
bool Building_Spills(BuildingClass const * building);
void Tiberium_Death(TechnoClass * techno);
int Explosive_Damage(TechnoClass const * techno);
void Tiberium_Explodes(UnitClass * unit);
int Heal_Frames(TiberiumClass const * ore);
int Heal_Step(TiberiumClass const * ore, TechnoClass const * techno);
int Ore_Damage(TiberiumClass const * ore);
WarheadTypeClass * Ore_Warhead(TiberiumClass const * ore);
void Tiberium_Heal(TechnoClass * techno);
bool Tiberium_Proof(TechnoClass const * techno);
void Tiberium_Damage(FootClass * foot);
bool Merge_Visceroids(UnitClass * unit);
void Forget_Tiberium(TechnoClass const * techno);
void Tiberium_Cleared();
void Reset_Tiberium();

// Chain reactions (new/tiberium/chainreactions; gamma5chain.cpp). Keys:
// [Tiberium] ExplosionWarhead= ([CombatDamage] C4Warhead),
// ExplosionDamage= ([CombatDamage] TiberiumExplosionDamage),
// Debris.Chance= (33; Read_Chain_Keys from Read_Tiberium); [General]
// OverlayExplodeThreshold= (0). In the series:
// - AnimClass::Start's TiberiumChainReaction= explosion (gamemd's own: the
//   ore gone, debris by a third, TiberiumExplosionDamage with C4Warhead)
//   takes the kind's ExplosionDamage= and ExplosionWarhead=
//   (Explosion_Damage, Explosion_Warhead: gamemd's values outside the
//   series) and rolls its debris by Debris.Chance= percent (Debris_Rolls).
// - Overlay_Explodes (MapClass::DamageArea): an Explodes=yes overlay goes
//   off only for damage above OverlayExplodeThreshold=.
// - Chain_Reaction: Tiberian Sun's reaction of ChainReaction=yes ore,
//   which YR's CellClass::ChainReaction left empty, where gamemd's callers
//   were (MapClass::DamageArea before its tenth of the damage, the wave's
//   ambient damage, a destroyed SpawnsTiberium= tree): past its first
//   stage, by five percent a stage, the stage is halved, the stages taken
//   go off at the ore's Power each with ExplosionWarhead= (one of its
//   AnimList=, the stronger for more, at most the sixth), and each
//   neighbour with ore past its second stage gets an INVISO animation 15
//   to 120 frames later by 80 percent (one with TiberiumChainReaction=yes
//   carries the reaction on). Source: the 0.5 page and ModEnc's
//   ChainReaction page. Modelled: the stage counted from 1; the damage
//   dealt without spreading to the ore (no recursion); INVISO looked up
//   by name.
void Read_Chain_Keys(TiberiumClass const * ore, INIClass * ini);
void Read_Chain_General(CCINIClass * ini);
WarheadTypeClass * Explosion_Warhead(TiberiumClass const * ore);
int Explosion_Damage(TiberiumClass const * ore);
int Debris_Chance(TiberiumClass const * ore);
bool Debris_Rolls(TiberiumClass const * ore);
bool Overlay_Explodes(int damage);
void Chain_Reaction(CellClass * cell);
void Reset_Chain();

// The other tags (gamma5tags.cpp), read with the techno type
// (Read_Tag_Keys, from Read_Techno_Type) and [General] (Read_Tag_General):
// - Type selection groups (new/typeselect): GroupAs= (up to 30
//   characters; the type's ID) is the name the T key gathers and matches
//   (Group_Name in Game::SelectedTypeNames, Group_Named in
//   Game::IsOfNamedTypes), so types of one group are selected together;
//   [General] TypeSelectUseDeploy= (yes) adds the DeploysInto= and
//   UndeploysInto= types as gamemd does (Type_Select_Use_Deploy).
// - The unit lost report (new/unitlost; FootClass::Destroyed): EVA.Lost=
//   (EVA_UnitLost) is the line (Unit_Lost_Eva); none, DontScore=yes and
//   Insignificant=yes report nothing (Unit_Lost_Silent; gamemd: Spawned=
//   only). Given_Lost_Eva: the line given (not none), else null (Gamma 12's
//   structures).
// - Enemy insignia (new/customizableinsignia; TechnoClass::
//   DrawVeterancyPips): [General] EnemyInsignia= (yes) and the type's
//   Insignia.ShowEnemy= hide the rank of a house the player is not allied
//   with (Insignia_Hidden); an observer sees all.
// - The crew (new/survivors, new/sidescountries; BuildingClass::GetCrew,
//   Gamma 1's pilots): a building's crew member is, as gamemd draws, the
//   side's Engineer= ([General] Engineer) by Crew.EngineerChance= (25 for
//   Factory=BuildingType, else 0; never once captured), else for a house
//   whose type names no side the Technician, else the side's Technician=
//   ([General] Technician) by Crew.TechnicianChance= (15 for an armed
//   building, else 0), else the type's Survivor.Side#= for the owner's
//   side, else the side's crew (Building_Crew); a vehicle's pilot is the
//   side's Technician by its Crew.TechnicianChance= (Technician_Instead).
//   Modelled: "armed" as gamemd's IsArmed; a draw only for a chance above
//   0.
void Read_Tag_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Tag_General(CCINIClass * ini);
char const * Group_Name(ObjectTypeClass const * type);
bool Group_Named(ObjectClass const * object, char const * name);
bool Type_Select_Use_Deploy();
bool Unit_Lost_Silent(TechnoTypeClass const * type);
char const * Unit_Lost_Eva(TechnoTypeClass const * type);
char const * Given_Lost_Eva(TechnoTypeClass const * type);
bool Insignia_Hidden(TechnoClass const * techno);
int Technician_Chance(TechnoClass const * techno);
int Engineer_Chance(BuildingClass const * building);
InfantryTypeClass * Side_Engineer(int side);
InfantryTypeClass * Side_Technician(int side);
InfantryTypeClass * Building_Crew(BuildingClass const * building);
InfantryTypeClass * Technician_Instead(TechnoClass const * techno, InfantryTypeClass * crew);
void Reset_Tags();

// Forgets the series' state.
void Reset();

} // namespace Gamma5
} // namespace Library
