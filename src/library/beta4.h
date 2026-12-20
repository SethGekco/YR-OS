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

class AnimTypeClass;
class BuildingClass;
class BulletTypeClass;
class CCINIClass;
class INIClass;
class TechnoClass;
class TechnoTypeClass;
class WarheadTypeClass;
class WeaponTypeClass;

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

// Forgets every key read (Library::Clear).
void Reset();

} // namespace Beta4
} // namespace Library
