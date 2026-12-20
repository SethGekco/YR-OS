#pragma once

// Library Beta 4 and Beta 5: NPatch Extended (NPExt, 2011) on NPatch SE
// #0022 (Beta 4, the last build #173) and AE #0011 (Beta 5, #175), as its
// manual describes it: the English "#169" text and the author's Chinese
// original (#171), with the notes of builds #170 to #175. Beta 4 has every
// Beta 2 change, Beta 5 every Beta 3 change; both have every NPExt change.
// Library Beta 6, NPSE 2.0 (#208), restates many NPExt changes, some under
// other names: Line() is true with it too, and each change below says
// which series have it. docs/LIBRARIES.md lists what each reproduces and
// how. Not game functions.

class AircraftTypeClass;
class AnimTypeClass;
class BuildingClass;
class BulletClass;
class BuildingTypeClass;
class AbstractClass;
class AircraftClass;
class HouseClass;
class InfantryClass;
class BulletTypeClass;
class CCINIClass;
class FootClass;
class INIClass;
class ObjectClass;
class SuperClass;
class TechnoClass;
class UnitClass;
class UnitTypeClass;
class TechnoTypeClass;
class WarheadTypeClass;
class WeaponTypeClass;

#include "runtime/structures.h"
#include "runtime/vectorclass.h"

namespace Library {
namespace Beta4 {

// True with Beta 4 and Beta 5 (NPExt on SE or AE).
bool In_Series();

// True with Beta 4, 5 or 6: NPExt's changes NPSE 2.0 restates.
bool Line();

// True with Beta 6 (NPSE 2.0).
bool NPSE2();

// [General] and [AudioVisual] keys, read with the rules' [General] (a
// read of the rules file itself starts again; a later read without a key
// keeps it).
void Read_General(CCINIClass * ini);

// A techno type's keys (TechnoTypeClass::LoadFromINI, every kind), as
// Read_General.
void Read_Techno_Type(TechnoTypeClass * type, INIClass * ini);

// 14 (Beta 4 to 6). [AudioVisual] DecloakSound= (CloakSound by default)
// and a type's own CloakSound= and DecloakSound=: the sound a techno
// cloaking (`cloaking`) or uncloaking plays; `sound` (the rules' or
// another library's) when none is given.
int Cloak_Sound(TechnoClass const * techno, bool cloaking, int sound);

// 6 (Beta 4 to 6). IsCyclicGattling=yes with IsGattling=yes: "after the
// last stage it drops back to Stage1 (EliteStage1) and climbs again".
bool Cyclic_Gattling(TechnoTypeClass const * type);

// 7 (Beta 4 to 6). [General] PrismSupportDelayVeteran= and
// PrismSupportDelayElite= (45 each): the support beam's downtime of a
// veteran or elite tower; `delay` (PrismSupportDelay=) for a rookie.
int Prism_Support_Delay(BuildingClass const * tower, int delay);

// 25 (Beta 4, 5). Vehicle TurretROT= (-1: the unit's ROT): the turret's
// turn rate; `rot` when not given or below 0.
int Turret_ROT(TechnoTypeClass const * type, int rot);

// Experience for a kill (TechnoClass::RegisterDestruction), `cost` the
// victim's worth; true when given here (gamemd's own sharing skipped):
// - 5 (Beta 4 to 6). [General] MindControllerGainExperienceRatio= (0%):
//   a mind-controlled killer's experience goes that part to its
//   controller, the rest to it (100% or more: none to it); an untrainable
//   killer: nobody gains. 0: gamemd's (the killer's own).
// - 2 (Beta 4 to 6). TrainPassengers=yes with OpenTopped=yes: a passenger
//   who kills gets the experience; an elite or untrainable passenger's
//   goes to the vehicle (gamemd's: the vehicle).
// - 22 (Beta 4, 5). A spawned aircraft's kill, spawner and aircraft both
//   Trainable=yes: both gain it (gamemd's: the aircraft).
// Modelled: each earner's share is measured against its own cost, as
// gamemd's (the victim owner's price, gamemd's quirk kept).
bool Share_Experience(TechnoClass * victim, TechnoClass * destroyer, int cost);

// 22 (Beta 4, 5). "When the carrier is promoted, all its aircraft are
// promoted to that rank too" (an elite aircraft is not demoted): after
// `carrier` gained experience.
void Promote_Spawns(TechnoClass * carrier);

// A warhead's keys (WarheadTypeClass::LoadFromINI), as Read_General.
void Read_Warhead_Type(WarheadTypeClass * warhead, INIClass * ini);

// 9 (Beta 4 to 6). The warhead an animation deals its Damage= with: its
// own Warhead= (artmd.ini) when it has one, else `fallback` (gamemd's
// FlameDamage2, C4Warhead for INVISO). EMP and shakes follow the
// warhead; the damage has no source, so it scores no kills (gamemd's).
WarheadTypeClass * Anim_Warhead(AnimTypeClass const * type, WarheadTypeClass * fallback);

// 15 (Beta 4 to 6). Warhead SuppressesInfantryDeathWeapon=: infantry it
// kills fires no DeathWeapon; NPSE 2.0's SuppressesVehiclesDeathWeapon=
// (Beta 6): vehicles. Set_Killing_Warhead around the death weapon of
// TechnoClass::ReceiveDamage (the killing blow), Death_Weapon_Suppressed
// in TechnoClass::FireDeathWeapon.
void Set_Killing_Warhead(WarheadTypeClass const * warhead);
bool Death_Weapon_Suppressed(TechnoClass const * techno);

// 19 (Beta 4 to 6). AircraftType Explodes=yes: a destroyed aircraft blows
// up in the air (as Ares's Crashable=no) instead of crashing.
bool Explodes_In_Air(TechnoTypeClass const * type);

// 24 (Beta 4 to 6). Warhead DoesntAffectEnemies= (no): the mirror of
// AffectsAllies=: no damage to a house not allied with the attacker's.
bool Spares_Enemy(WarheadTypeClass const * warhead, HouseClass const * attacker, HouseClass const * victim);

// Fix 92 (Beta 4 to 6) with 24 (TechnoClass::GetFireError): no attack on
// a techno the weapon cannot affect: DoesntAffectEnemies= against an
// enemy; Poison against ImmuneToPoison; PsychicDamage against
// ImmuneToPsionicWeapons; a radiation weapon (RadLevel=) against
// ImmuneToRadiation; RockPatch's ImmunityType= against an ImmuneTo= list
// (NPatch's immunity, Alpha 5); NPSE 2.0 (Beta 6) adds MindControl
// against ImmuneToPsionics. "If Primary cannot hit, Secondary is not
// tried either": weapon `index` 1 is refused when the primary cannot
// affect the target (NPExt; NPSE 2.0 does not say).
bool Cannot_Affect(TechnoClass const * attacker, TechnoClass const * target, int index);

// Fix 41 (Beta 4, 5). Human players' units cannot target iron-curtained
// units either (gamemd keeps only the computer's off them).
bool Curtain_Untargetable();

// Fix 40 (Beta 4, 5) and the obsolete keys: the attack voice of weapon
// `index` (0 primary), `elite` or not: VoicePrimaryWeaponAttack= and
// VoicePrimaryEliteWeaponAttack= are no longer read (-1: VoiceAttack=);
// VoiceSecondaryEliteWeaponAttack= falls back to
// VoiceSecondaryWeaponAttack=. `voice`, gamemd's answer, outside the
// series.
int Attack_Voice(TechnoTypeClass const * type, int index, bool elite, int voice);

// 12 (Beta 4, 5) building AIBasePlanningCount= (1; 0 is 1), NPSE 2.0's
// AIPlanningCount= (Beta 6; 0: none extra): how many of a building the
// AI plans: `order` (HouseClass::GenerateBaseNodes' base plan) takes the
// count less one more of each type it holds, each after a random entry
// from its first on (as gamemd's extra refineries and Ares's
// AIBuildCounts=).
void Add_Planning_Counts(HouseClass const * house, DynamicVectorClass<BuildingTypeClass *> & order);

// Fix 5 (Beta 4 to 6). A [General] without PrismSupportModifier= (a map's
// or a game mode's) keeps the field (gamemd multiplies it by 100 again).
int Prism_Support_Modifier(int read, bool present);

// Whether the chosen series has NPatch Extended's fix `number` (its
// manual's list, 1 to 99): Beta 4 and 5 all of them, Beta 6 (NPSE 2.0)
// the ones its manual restates (2, 3, 4, 5, 11, 15, 18, 24, 28, 34, 42,
// 48, 49, 51, 52, 73, 89, 92, 93, 94). Where Ares made the same fix
// (Gamma 1, 2), its code asks this beside its own series.
bool Fix(int number);

// Fix 18 (Beta 4 to 6, BuildingClass::Mission_Attack's support search):
// a prism tower being built or sold does not support.
bool Prism_Cannot_Support(BuildingClass const * tower);

// Fix 67 (Beta 4, 5): the 1% and 2% Verses= tests in double precision
// (gamemd compares with the float 0.01f and 0.02f, so exactly 1% still
// retaliates and 2% still acquires). `stock` is gamemd's threshold.
double Verses_Threshold(double exact, double stock);

// 10, the screen shake (Beta 4 to 6). Each sets MapClass's
// ScreenShakeX/Y, which the screen settles back to 0 (gamemd's detonation
// shake).
// - Shake_Here: a warhead's IsLocalShake= (no): shakes only when `coords`
//   are in view (BulletClass::Detonate, with Phobos's ShakeIsLocal=).
// - Warhead_Shake: a warhead's ShakeXlo= to ShakeYhi= where it lands
//   without a bullet: the Lightning Storm's and the Psychic Dominator's
//   (LightningStorm::Strike2, PsyDom::Update), an animation's damage.
// - Fire_Shake (TechnoClass::Fire after the shot): NPExt's warhead
//   WeaponShakeXlo= to WeaponShakeYhi=, local (the firer in view); NPSE
//   2.0's FireShakeXlo= to FireShakeYhi=, global unless FireLocalShake=.
// - Destroyed_Shake: NPExt: a building destroyed in view whose Strength=
//   is above [AudioVisual] ShakeScreen= shakes the screen up and down by
//   3 log2(Strength) - 2 log2(ShakeScreen) pixels (0 or less none; the
//   axis is modelled: the manual gives the size only). NPSE 2.0: a
//   building or vehicle with Strength= at least ShakeScreen= by [General]
//   ShakeXlo= to ShakeYhi= (0 none). BuildingClass's and UnitClass's
//   deaths.
bool Shake_Here(WarheadTypeClass const * warhead, CoordStruct const & coords);
void Warhead_Shake(WarheadTypeClass const * warhead, CoordStruct const & coords);
void Fire_Shake(TechnoClass const * firer, WeaponTypeClass const * weapon);
void Destroyed_Shake(TechnoClass const * victim);

// Fix 79 (Beta 4, 5; ScenarioClass::Clear_Scenario): the screen shake
// does not carry into the next game.
bool Clear_Shake();

// 3 and 3a, the EMP (beta4emp.cpp; Beta 4 to 6). An EMEffect=yes
// warhead's blast (MapClass::DamageArea, so from projectiles, animations
// and particles alike) deals no damage: its damage is how long each
// techno it reaches stays EMPed, scaled as damage would be (PercentAtMax=
// by distance, Verses= by armor, [CombatDamage] MaxDamage=; the longer
// lock kept). It reaches infantry with Organic=no, Cyborg=yes, JumpJet=yes
// or BalloonHover=yes, vehicles and aircraft without Organic=yes,
// buildings with Powered=yes, none EMPHardened=yes (NPSE 2.0:
// ImmuneToEMP=, and EMP_PROOF in VeteranAbilities=/EliteAbilities=). A
// unit reached plays its ActivateSound= (else [AudioVisual]'s), crashes
// when an aircraft, jumpjet or balloon in the air, sinks when a hover unit
// on water, else stops with its locomotor off; a building is switched
// off. When it ends (TechnoClass::Update), DeactivateSound= (else
// [AudioVisual]'s). EMPed vehicles are drawn dark (UnitClass's voxel
// draw, as a deactivated one). NPSE 2.0's EMPulsePower= (warhead, else
// [General]): a power plant reached blacks out its owner's power for
// [General] EMPulsePowerTime= frames (1000). RockPatch's EMEffect pulse
// (Alpha 4) gives way (Emp_Rewritten).
bool Emp_Blast(CoordStruct const & coords, int damage, TechnoClass * source, WarheadTypeClass const * warhead,
	HouseClass const * house);
void Emp_Ended(TechnoClass * techno);
bool Emp_Dark(TechnoClass const * techno);
bool Emp_Rewritten();
// Their keys, read from Read_General, Read_Techno_Type and
// Read_Warhead_Type; Reset_Emp from Reset.
void Read_Emp_General(CCINIClass * ini);
void Read_Emp_Techno(TechnoTypeClass const * type, INIClass * ini);
void Read_Emp_Warhead(WarheadTypeClass const * warhead, INIClass * ini);
void Reset_Emp();

// Batch 6 (beta4blast.cpp). ScatterRadius= (11; Beta 4 to 6): a
// projectile's own flak scatter, in leptons, for Inaccurate=yes
// FlakScatter=yes projectiles (0: not given; BallisticScatter=).
int Scatter_Radius(BulletTypeClass const * type);
// Whether a blast at `height` above the ground reaches aircraft (`stock`:
// the answer otherwise). NPExt (16): always, unless IsFlatExplosion=yes;
// NPSE 2.0: with AirDamageSettings=yes, from AirDamageThreshold= leptons
// up, or (threshold 0) AirExplosion=.
bool Damages_Air(WarheadTypeClass const * warhead, int height, bool stock);
// NPExt's 3D blast (16): the height between a blast and an aircraft
// counted three times in the distance.
int Blast_Height(int height);
// UseRippleEffect= (17; Beta 4 to 6): the ion cannon's ripple where a
// projectile's warhead detonates.
void Make_Ripple(WarheadTypeClass const * warhead, CoordStruct const & coords);
// NPExt (21): a vehicle paradropped hangs under [General] BombParachute=.
AnimTypeClass * Vehicle_Parachute(ObjectClass const * object, AnimTypeClass * stock);
// NPExt (23): a hit on a garrisoned building whose warhead's
// BunkerPenetrationLevel= is above the building's BunkerProtectionLevel=
// kills the last occupant in; a negative level whose size is above it
// kills them all. Not for Bio Reactors (InfantryAbsorb=yes).
void Penetrate(BuildingClass * building, WarheadTypeClass const * warhead, ObjectClass * attacker);
// Their keys: Read_Projectile from Library::Read_Bullet_Type, the others
// from Read_Warhead_Type and Read_Techno_Type; Reset_Blast from Reset.
void Read_Projectile(BulletTypeClass const * type, INIClass * ini);
// Batch 7 (beta4blast.cpp), Cluster= (20; NPSE 2.0's row). Whether a
// projectile's AirburstWeapon= fires where it detonates: any with one
// (NPExt; Airburst= only steers), Airburst=yes ones (NPSE 2.0).
bool Bursts(BulletTypeClass const * type);
// How many times a projectile goes off (gamemd: Cluster=): once for
// NPExt's bursting ones.
int Detonations(BulletTypeClass const * type);
// Cluster= bomblets of the AirburstWeapon= over the 3x3 cells (9:
// gamemd's airburst); true when it did, in place of gamemd's.
bool Cluster_Burst(BulletClass * bullet);
void Read_Blast_Warhead(WarheadTypeClass const * warhead, INIClass * ini);
void Read_Blast_Techno(TechnoTypeClass const * type, INIClass * ini);
void Reset_Blast();

// Batch 8 (beta4deploy.cpp), Beta 4 and 5. Vehicle-to-vehicle deploy (1):
// an IsSimpleDeployer=yes TrueConversion=yes vehicle deployed becomes its
// UnloadingClass= for real (Ares's type change), undeployed; its old
// type's DeploySound= then, not on each frame (Deploy_Sound false).
bool Deploy_Converted(UnitClass * unit);
bool Deploy_Sound(UnitClass const * unit);
// DeployFacing= (DeployingFacing=; -1 not given): a ground vehicle turns
// to it (0 to 7) before deploying (Deploy_Turn: -1 no say, 0 ready, 1
// turning); a jumpjet lands turned to it, or (-2) as it is.
int Deploy_Facing(UnitClass const * unit);
int Deploy_Turn(UnitClass * unit);
bool Jumpjet_Turns(UnitClass const * unit);
int Jumpjet_Deploy_Dir(UnitClass const * unit, int stock);
// AlternateOnWaterArt= (18): on water drawn as its UnloadingClass=.
UnitTypeClass * Water_Art(UnitClass const * unit);
void Read_Deploy_Techno(TechnoTypeClass const * type, INIClass * ini);
void Reset_Deploy();

// Batch 9, Beta 4 and 5. AI production (4; beta4ai.cpp):
// DisableAIParallelProduction=yes, one AI factory of a kind at a time
// (BuildingClass::UpdateFactory); EnableAIBuildLimitation=yes, the AI's
// unit choice skips a type at its BuildLimit= (buildings: the planning
// counts, row 14).
bool Parallel_Blocked(BuildingClass const * factory);
bool At_Build_Limit(HouseClass * house, TechnoTypeClass * type);
// AI superweapon targets (13): a building's AISWTargetingSpecialValue= (1
// to 3) rates it at AIIonCannonSpecialOneValue= to ...ThreeValue= for the
// difficulty; IsPlug=, IsTemple= and HoverPad= are no longer rated
// (Old_Special_Targets false).
bool Special_Target_Value(BuildingTypeClass const * type, int difficulty, int * value);
bool Old_Special_Targets();
// UseROFAsBurstDelays= (8; beta4burst.cpp): the shots of a burst after
// the first (to the fifth) wait the weapon's ROF (-1: no say);
// UseAlternateFLH=: shot n leaves from the FLH plus AlternateFLH(n mod 5)
// and is not mirrored. Both need Burst= above 1.
int Burst_Delay(TechnoClass const * techno, WeaponTypeClass const * weapon);
bool Alternate_FLH(TechnoClass const * techno, int weaponIndex, CoordStruct * offset);
void Read_Ai_General(CCINIClass * ini);
void Read_Ai_Techno(TechnoTypeClass const * type, INIClass * ini);
void Read_Burst_Techno(TechnoTypeClass const * type, INIClass * ini);
void Reset_Ai();
void Reset_Burst();

// Batch 10 (beta4select.cpp): not selectable now (TechnoClass::
// CanBeSelectedNow): fix 15, a spawned aircraft; fix 24, a vehicle still
// in the factory that made it; fix 46, dying infantry and anything
// crashing.
bool Unselectable(TechnoClass const * techno);

// Batch 11 (beta4mind.cpp). Fix 61: a controlling clone may enter a
// transport. Fix 62/63: the links of a controller in a transport in a
// transport drawn from the outermost, and shown while any carrier is
// selected. Fix 64: a cloaked unit's mind control ring hidden (each
// frame, TechnoClass::Update). Fix 68: a building an engineer captures is
// freed from its controller first. Fix 70: MindClearedSound= heard by the
// controller's, the unit's or its first house only. Fix 94: slaves of a
// master killed by no unit (a superweapon) join the attacking house.
bool Controller_Enters();
bool Carrier_Selected(TechnoClass const * controller);
void Link_From(TechnoClass const * controller, CoordStruct * from);
void Ring_Cloak(TechnoClass * techno);
void Free_Captured(TechnoClass * building);
bool Hears_Mind_Cleared(TechnoClass const * controller, TechnoClass const * unit, HouseClass const * original);
HouseClass * Liberating_House(HouseClass * stock, HouseClass * attacker);
void Reset_Mind();

// Batch 12 (beta4fire.cpp). Fix 13: a crashable vehicle that is no
// BalloonHover fires its DeathWeapon too when it hits the ground. Fix 44:
// a Suicide=yes weapon in any slot counts as the firer's (Explodes:
// passengers killed, DeathWeapon fired); TechnoClass::Fire marks the
// firer around its self-damage. Fix 59: the veteran ROF bonus for a
// sonic, spark, fire or railgun weapon. Fix 91: a missile launched by a
// veteran or elite carrier takes its rank.
bool Crash_Death_Weapon(UnitTypeClass const * type);
void Suicide_Begins(TechnoClass const * techno);
void Suicide_Ends();
bool Suicided(TechnoClass const * techno);
int Particle_Rof(TechnoClass const * techno, WeaponTypeClass const * weapon);
void Missile_Rank(TechnoClass const * carrier, AircraftClass * missile);
void Reset_Fire();

// Batch 13 (beta4small.cpp). Fix 17: a Naval factory's rally point found
// as a ship's (Float, Water). Fix 65: a building whose damage leaves it
// at exactly half its strength turns yellow (BuildingDamageSound).
// Fix 71: no Industrial Plant discount for an Organic=yes vehicle.
// Fix 76: superweapons in a campaign whatever the last skirmish chose.
// Fix 81: a planted C4 (a delayed kill) announces the attack.
bool Water_Rally(BuildingClass const * building);
bool Reaches_Half(BuildingClass const * building, int applied);
bool Plant_Skips(TechnoTypeClass const * type);
bool Campaign_Super_Weapons();
bool C4_Alarm(BuildingClass const * building, ObjectClass const * attacker);

// Batch 14 (beta4defeat.cpp). Fix 56: in a multiplayer game a defeated
// player's garrisonable or capturable building is emptied and goes to the
// civilians instead of being destroyed. Fix 57: a player whose soldiers
// garrison a building is not beaten (no short game). Fix 58: the squid of
// a defeated player lets its ship go. Fix 60: a MultiplayPassive house
// given a construction yard plans no base.
HouseClass * Neutral_Owner(TechnoClass const * techno, HouseClass const * defeated);
void Give_Building(TechnoClass * techno, HouseClass * civilians);
bool Garrison_Alive(HouseClass const * house);
bool Squid_Lets_Go(TechnoClass const * squid);
bool No_Base_Plan(HouseClass const * house);

// Batch 15 (beta4shared.cpp), the fixes NPSE 2.0 restates. Fix 34: a
// garrisonable building at red health takes infantry (not a TechLevel=-1
// one). Fix 49: a primary factory still deploying is passed over while
// another can take the unit. Fix 52: occupants with nowhere to go stay in
// a standing building. Fix 73: a building sold while its Gatling sound
// plays stops it. Fix 89: repair or sell mode, or a group key, drops the
// superweapon being aimed.
bool Red_Takes(BuildingClass const * building);
bool Still_Deploying(BuildingClass const * building);
bool Keeps_Occupants(BuildingClass const * building);
void Sold_Quiet(TechnoClass * techno);
void Drop_Super();

// Batch 16 (beta4shared.cpp). Fix 3: a Cloning Vat plays its own
// CreateUnitSound= for each clone. Fix 4: the Genetic Mutator's
// infantryman that cannot be placed goes with its animation (Ares's).
// Fix 11: a Chronosphere put on hold while its owner, the player, aims
// the warp drops the aim (answers true; SuperClass::SetOnHold then drops
// the source's animation). Fix 48: shrapnel passes over paradropping
// infantry.
void Clone_Sound(BuildingClass const * vat);
bool Delete_Stuck_Mutation();
bool Hold_Drops_Warp(SuperClass * super);
bool Shrapnel_Skips(ObjectClass const * object);

// Batch 17 (beta4score.cpp). Fix 42: the computer's object under fire
// keeps a living target still in reach instead of turning on the
// attacker (a charging prism or tesla tower is not reset). Fix 55: the
// promotion's cost ratio from the earner's own house. Fix 66: the
// garrison's experience to the occupant who fired (the one before the
// firing index). Fix 80: the Psychic Dominator's damage in its own
// owner's name (gamemd: the Lightning Storm's house).
bool Keeps_Target(TechnoClass * techno, ObjectClass const * attacker);
HouseClass * Earner_House(TechnoClass const * earner, HouseClass * victimHouse);
int Firing_Occupant(BuildingClass const * garrison, int index);
HouseClass * Dominator_House(HouseClass * dominator, HouseClass * stock);

// Batch 18 (beta4ground.cpp). Fix 69: infantry on water (not on a
// bridge) does not go prone (the Down sequence refused). Fix 72: a
// NavalTargeting=6 firer cannot attack a water or beach cell or a tree
// there. Fix 77: a LandTargeting=1 firer cannot attack a tree on land
// (Phobos's Ground_Illegal, the same tests).
bool Ground_Illegal(TechnoClass const * techno, AbstractClass * target);
bool No_Prone(InfantryClass * infantry);

// Batch 19 (beta4repair.cpp). Fix 31: a Naval UnitRepair building (the
// shipyard) refuses an Organic unit (dolphin, squid). Fix 32: aircraft
// heal as vehicles do with the house's UnitsGainSelfHeal building, unless
// MissileSpawn=yes. Fix 53: a SensorArray's placement ring is its
// SensorsSight (Ares's Gamma 5 rule). Fix 95: a NeedsEngineer building
// without its engineer keeps its Powered animations stopped, the damaged
// ones too (Ares's Gamma 6 rule).
bool Shipyard_Refuses(BuildingClass const * shipyard, TechnoClass const * from);

// Batch 30 (beta4repair.cpp; Beta 4 and 5). Fix 8: a ship on its naval
// factory's cell is hurt as anywhere (gamemd shelters a vehicle on the
// cell of the factory it is linked to; Ares's Gamma 6 only while a
// shipyard repairs it). Fix 21: a transport a Squid holds lets no one in
// (UnitClass's QueryCanEnter answer; gamemd refuses a held passenger
// only). Fix 14 shares Ares's beam and wave weapon (Gamma 1's
// Beam_Weapon, Wave_Weapon); fix 45 adds no deploy types to type select
// (typeselecting.cpp).
bool Shipyard_Exposes(BuildingClass const * link);
bool Transport_Held(UnitClass const * transport);

// Batch 31 (beta4repair.cpp; Beta 4 and 5). Fix 36: a vehicle that heals
// (the Repair IFV) repairs an aircraft standing on a building's cell (a
// fighter on its airforce command's pad; gamemd passes it over in the
// mouse action, the auto target and TechnoClass::Update's drop). Fix 37:
// it does not repair an Organic=yes vehicle (a dolphin, a squid). Fix 25:
// the radar map drops the C4 action (16), so no C4 is planted from it.
bool Repairs_On_Pads();
bool Organic_Unrepaired(ObjectClass const * object);
bool Radar_Drops(int action);

// Batch 32 (beta4fire.cpp; Beta 4 and 5). Fix 96: a crashing soldier (a
// Rocketeer shot down) is no target (TechnoClass::GetFireError and the
// auto target); the damage of its fall is not built. Fix 30: a soldier
// with C4= (Tanya) or an object with an AirstrikeTeam= (Boris) gives up a
// building that is now friendly (TechnoClass::Update).
bool Crashing_Target(AbstractClass const * target);
bool Friendly_Target_Dropped(TechnoClass const * techno);

// Batch 33 (beta4small.cpp; Beta 4 and 5). Fix 29: a crashable vehicle (a
// helicopter) destroyed on the ground lets its passengers out as any
// vehicle does, unless Explodes=yes (UnitClass::ReceiveDamage). Fix 74:
// the stop command (S) drops what a Magnetron holds (the Idle event).
bool Ground_Crash_Escape(UnitClass * unit);
bool Stop_Drops(TechnoClass const * techno);

// Batch 34 (beta4small.cpp; Beta 4 and 5). The keys NPatch Extended no
// longer reads (it reuses their slots): [General] IceCrackingWeight=,
// IceBreakingWeight=, AIIonCannonPlugValue=, AIIonCannonHelipadValue=,
// AIIonCannonTempleValue=; [AudioVisual] LeaveGrinderSound=; techno
// VoicePrimaryWeaponAttack=, VoicePrimaryEliteWeaponAttack=,
// ImmuneToVeins=, TiberiumHeal=, DoubleOwned=, NoAutoFire=, LightningRod=,
// EnterBioReactorSound=, LeaveBioReactorSound=; weapon
// DistributedWeaponFire=; projectile Arm=; warhead Veinhole= keep their
// defaults (each reader skips them while Withdrawn answers yes).
bool Withdrawn();

// Batch 35 (beta4small.cpp; Beta 4 and 5). Fix 97: RA2MD.INI [Video]
// VideoBackBuffer= defaults to no (WinMain; the library is chosen before
// it is read). Build note #172: an EMP running out does not switch a
// deactivated Robot Tank's locomotor back on (TechnoClass::Update).
bool Back_Buffer_Default();
bool Emp_Keeps_Off(TechnoClass const * techno);

// Batch 36 (beta4select.cpp; Beta 4 and 5). Fix 78: type select (T) takes
// buildings of a selected building's type (a building is otherwise
// selectable only as a deployed vehicle); every war factory of any side
// goes together, as do the shipyards, and a Cloning=yes building counts as
// a barracks (Game::IsOfNamedTypes).
bool Type_Selects_Building(TechnoClass const * techno, char const * name);
bool Aircraft_Self_Heals(TechnoClass const * techno);
int Sensor_Radius(BuildingTypeClass const * type);
bool Tech_Anim_Down(BuildingClass const * building, int slot);

// Batch 20 (beta4repair.cpp; fix 12 is Ares's tracking, gamma5sensors.cpp's
// Sensors_Tracked). Fix 39: a building being erased by a Chrono Legionnaire
// does not put up its SuperLowPower animation as its power goes (EMP
// still does; NPSE 2.0's "frozen ones no longer" too). Fix 88: a Pip= or
// OccupyPip= left out keeps the type's pip (gamemd looks the pip's value
// up as an index into its names: green turned yellow).
bool Erased_Quiet(BuildingClass const * building);
bool Pip_Kept(CCINIClass * ini, char const * section, char const * key);

// Batch 21 (beta4npse.cpp, beta4ai.cpp; NPSE 2.0 only). CloakStop=: a
// CloakStop=yes object is cloaked only standing still (gamemd took the
// object's Cloakable flag past IsCloakable's CloakStop test). An aircraft
// weapon with FireWhileMoving=no fires only while the aircraft is not
// moving (vehicles keep gamemd's test; infantry stop to fire anyway). A
// parasite whose SuppressionThreshold= is below 0 is not killed with its
// host. [General] AIBuildWalls= (yes): no, and the computer builds no
// base walls (its yes, walls only around ProtectWithWall=yes buildings,
// is not built).
bool Cloak_Stopped(TechnoClass const * techno);
bool Must_Stop(FootClass * foot, WeaponTypeClass const * weapon);
bool Parasite_Survives(TechnoClass const * parasite);
bool No_Walls();

// Batch 22 (beta4npse.cpp; NPSE 2.0 only). Warhead TreeTargeting= (no):
// the attack cursor on a tree for a Wood=yes warhead, no falling back to
// [CombatDamage] TreeTargeting; a Wood=no warhead never (a TerrainFire=
// weapon still may). Infantry FlyingDeath=yes dies the InfDeath=3 way
// whatever hits it. Vehicle and aircraft IsCrewed=yes: its own CrewEscape=
// (a percent) for its crew's chance in place of [General] CrewEscape.
void Read_Npse_Techno(TechnoTypeClass const * type, INIClass * ini);
void Read_Npse_Warhead(WarheadTypeClass const * warhead, INIClass * ini);
bool Tree_Targeting(WeaponTypeClass const * weapon, bool global);
bool Flying_Death(TechnoTypeClass const * type);
double Crew_Escape(TechnoTypeClass const * type, double global);
void Reset_Npse();

// Batch 23 (beta4npse.cpp; NPSE 2.0 only). [General] OccupyBuildingRange=:
// how far a garrison looks for targets (gamemd: [CombatDamage]
// OccupyWeaponRange), not given: as before. Weapon OccupyWeaponRange=
// (cells, 0 to 255): that weapon's reach from a garrison in place of the
// rules'. [CombatDamage] DestroyableBridges= (no; a map's own [CombatDamage]
// overrides, its [Basic] setting is not asked): whether a Wall= warhead's
// blast takes bridges; a game set to keep them still keeps them; a bomb on
// a bridge hut still drops its bridge.
void Read_Npse_General(CCINIClass * ini);
void Read_Weapon_Type(WeaponTypeClass const * weapon, INIClass * ini);
int Occupy_Range(WeaponTypeClass const * weapon, int global);
int Occupy_Acquire(int global);
bool Bridges_Destroyable(bool flag);

// Batch 25 (beta4npse.cpp; NPSE 2.0 only). Projectile AirShrapnelWeapon=
// (no): hitting something in the air (or on a bridge) lets the
// ShrapnelWeapon out, which gamemd holds back with no object in the cell
// below; ShrapnelWeapons= (no): over an empty cell or a building too.
// ActiveAttack= (no), skirmish games only: the player's object picks
// unarmed enemy buildings as targets by itself.
void Read_Npse_Projectile(BulletTypeClass const * type, INIClass * ini);
bool Shrapnel_Allowed(BulletClass const * bullet);
bool Active_Attack(TechnoClass const * techno);

// Batch 26 (beta4emp.cpp; NPSE 2.0 only). An EMPed object is left out of
// band selection and type selection (a click still selects it). An EMPed
// building counts as unpowered for its superweapons, so their timers stop
// (only IsPowered=yes ones, gamemd's test); its PoweredSpecial animations
// give way to the LowPower one as in a blackout. Radar=yes buildings and
// superweapon buildings with a negative Power= are EMP targets besides
// Powered=yes ones.
bool Emp_Unpicked(ObjectClass const * object);
bool Super_Powered(BuildingClass const * building);
bool Emp_Low_Power(BuildingClass const * building);

// Batch 27 (beta4npse.cpp; NPSE 2.0 only). CanBeDetected=no: the object
// is never on the radar map, for anyone (its owner too; the map itself
// still shows it), and a psychic sensor draws no line for it.
bool Undetectable(TechnoClass const * techno);

// Batch 28 (beta4npse.cpp; NPSE 2.0). Building PrismType=yes joins
// gamemd's prism towers (beside the rules' PrismType) with its own
// PrismSupportModifier= (100%), PrismSupportMax= (8), PrismSupportDelay=
// (45), PrismSupportDuration= (15), PrismSupportDelayVeteran= and
// PrismSupportDelayElite= (45 each) and PrismGroup= (0: towers of two
// other groups do not support each other; 0 supports and is supported by
// every group). Without PrismType=yes: the rules' values (Is_Prism: the
// rules' PrismType only). The firing tower's Max and Modifier count, the
// supporter's Delay, Duration and ranks.
bool Is_Prism(BuildingTypeClass const * type);
bool Prism_Supports(BuildingClass const * supporter, BuildingClass const * tower);
int Prism_Max(BuildingClass const * tower);
int Prism_Modifier(BuildingClass const * tower);
int Prism_Duration(BuildingClass const * tower);
void Prism_Delays(BuildingClass const * tower, int * delay, int * veteran, int * elite);

// Batch 29 (beta4npse.cpp; NPSE 2.0 only). Neutral_Locked: a garrisonable
// building of a MultiplayPassive house (a map's civilians) with a
// TechLevel other than -1 takes no one else's infantry; an engineer does
// not repair it (BuildingClass::CanBeOccupiedBy; InfantryClass's mouse
// action and its entry), so one with Capturable=yes is captured as an
// enemy's. Open_Guard_Range: an open-topped transport (not with Phobos's
// OpenTopped.IgnoreRangefinding=) scans for targets with the longest of
// its own and its passengers' weapons (gamemd's GetWeaponRange answers
// the shortest; firing ranges are unchanged). Falling_No_Deploy: a
// vehicle under its parachute or falling takes no deploy or unload
// order. Chrono_Lifted: a vehicle a magnetron holds is not chronoshifted.
bool Neutral_Locked(BuildingClass const * building);
bool Open_Guard_Range(TechnoClass const * transport, int * range);
bool Falling_No_Deploy(UnitClass const * unit);
bool Chrono_Lifted(FootClass const * foot);

// Forgets every key read (Library::Clear).
void Reset();

} // namespace Beta4
} // namespace Library
