#pragma once

// Library Delta 3: Phobos 0.3 and 0.3.0.1 (2023-01 to 07), series P3
// (docs/LIBRARIES.md "Delta 3"): 0.3's fixes of the game's own behaviour
// (delta3fixes.cpp). Delta 3's changes to Delta 2's keys stay with them
// (delta2*.cpp by Delta_Series()). This header is read by gamemd's own
// files: forward declarations only (VC6).

#include "core/basicstructures.h"
#include "runtime/structures.h"

class AbstractClass;
class AnimClass;
class AnimTypeClass;
class BuildingClass;
class BuildingTypeClass;
class CCINIClass;
class ConvertClass;
class LightConvertClass;
class ObjectClass;
class RLEBlitter;
class UnitClass;
class BulletClass;
class CellClass;
class FootClass;
class HouseClass;
class INIClass;
class InfantryClass;
class TechnoClass;
class TechnoTypeClass;
class TerrainTypeClass;
class WarheadTypeClass;
class WeaponTypeClass;
class WWMessageBox;
struct WeaponStruct;

namespace Library {
namespace Delta3 {

// Delta_Series() is 3 or more.
bool In_Series();

// Foundation=0x0 on a TerrainType: no cells (the executable's row 21 has
// no end and runs on past the table); else stock.
CellStruct * Terrain_Foundation(int foundation, CellStruct * stock);
// An IsAnimated= TerrainType animates without SpawnsTiberium=.
bool Animated_Terrain(TerrainTypeClass const * type);
// The cell's tree is RadarInvisible=: no tree colour on the radar.
bool Radar_Hidden_Terrain(CellClass const * cell);
// The part of a map before [Map] has no [PreviewPack]: the preview is
// read from the whole map.
bool Preview_After_Map(INIClass & head);
// A self-healing building above ConditionYellow again leaves its damaged
// animations, as a repair does.
void After_Self_Heal(TechnoClass * techno, int before);
// The self-heal sign moves with PixelSelectionBracketDelta= as the
// health pips do.
int Heal_Pip_Lift(TechnoClass const * techno);

// A Burst weapon's laser, electric bolt and beams from the side its
// projectile left (the burst index before the step; TechnoClass::Fire):
// noted before the step, swapped in for the effects (true) and back.
void Note_Burst(TechnoClass const * techno);
void Effect_Burst(TechnoClass * techno, bool start);
// A building's laser after the weapon firing (its Secondary too), not
// its first.
WeaponTypeClass * Laser_Weapon(TechnoClass * techno, WeaponTypeClass * weapon);
// A building target's TargetCoordOffset= in the lead aim (the fire angle,
// the target lines).
void Building_Aim(AbstractClass const * target, CoordStruct * aim);
// The railgun's end where its projectile aims: a building's
// TargetCoordOffset=, a bridge's height.
CoordStruct * Railgun_End(AbstractClass * target, CoordStruct * result);
// The nuke's carrier and payload with their weapon's Bright=.
bool Nuke_Bright(WeaponTypeClass const * weapon, bool stock);
// A projectile keeps its firer's house once the firer is gone.
void Firer_Gone(BulletClass const * bullet);
HouseClass * Bullet_House(BulletClass const * bullet);
void Forget_Bullet(BulletClass const * bullet);
// An animation without an owner takes the house (explosions, trailers,
// the Play Anim action, a bomb's).
void Own_Anim(AnimClass * anim, HouseClass * house);
// An open-topped transport's range from a passenger's
// OpenTransportWeapon=, not its turret weapon.
WeaponStruct * Open_Weapon(FootClass * passenger);
// Nested passengers die by the transport's killer, not by themselves.
TechnoClass * Nested_Killer(TechnoClass * source, TechnoClass * passenger);
// The EMPulse cannon's projectile carries its weapon (its radiation).
void Pulse_Weapon(BulletClass * bullet, WeaponTypeClass * weapon);
// The tables cleared (Library::Clear).
void Read_General(CCINIClass * ini);
bool Laser_Thick();
LightConvertClass * Unit_Convert(UnitClass const * unit, LightConvertClass * stock);
void Read_Anim_Type(AnimTypeClass const * type, INIClass * ini);
int X_Draw_Offset(AnimTypeClass const * type);
void Note_Ring(TechnoClass const * techno, AnimClass const * ring, int raise, bool building);
void Restore_Ring(TechnoClass * techno);
void Forget_Ring(TechnoClass const * techno);
void Read_Muzzle_Flashes(BuildingTypeClass const * type, INIClass * art, char const * image);
Point2D const * Muzzle_Flash(BuildingTypeClass const * type, int index);
RLEBlitter * Lucent_RLE(ConvertClass const * convert, int translucency, RLEBlitter * stock);
void Forget_Convert(ConvertClass const * convert);
void Reset_Draw();
bool Naval_On_Land(BuildingTypeClass const * type);
bool Deploy_Sound(bool finished);
bool Grinder_Takes(BuildingTypeClass const * type, TechnoClass const * techno);
bool Engineer_Grinds(InfantryClass const * engineer, BuildingClass const * building);
bool Grinder_Refuses(UnitClass const * unit, ObjectClass const * object);
int Modified_Speed(FootClass const * foot, int speed);
void Unit_Kill_Events(TechnoClass * techno, bool culprit);
void Read_Deploy_Weapon(TechnoTypeClass const * type, INIClass * ini);
int Deploy_Fire_Weapon(UnitClass * unit, AbstractClass * target, int index);
void Deploy_Fired_Once(UnitClass const * unit, WeaponTypeClass const * weapon);
bool Deploy_Cooling(UnitClass const * unit);
void Forget_Deploy(TechnoClass const * techno);
int Infantry_Weapon(InfantryClass const * infantry, AbstractClass * target, int stock);
void Reset_Deploy();
void Read_AI_Rules(CCINIClass * ini);
void Read_Curtain_Type(TechnoTypeClass const * type, INIClass * ini);
int Gate_Axis(BuildingTypeClass const * type);
bool Gate_Links_Wall(CellClass const * cell, int overlay, int facing);
void Gate_Walls(BuildingTypeClass const * type, CellStruct const & here);
int Building_Count(HouseClass const * house, TechnoTypeClass const * object, int stock);
bool Radial_Visible(BuildingClass const * building);
void Keep_Iron_Curtain(TechnoClass const * from, TechnoClass * to);
void Deploy_Elsewhere(UnitClass * unit);
int Retry_Answer(WWMessageBox & box, WideChar const * ask, WideChar const * yes, WideChar const * no);
bool Retry_Loaded();
void Retint_Cells();
void Read_Jumpjet_Rules(CCINIClass * ini);
void Read_Jumpjet_Type(TechnoTypeClass const * type, INIClass * ini);
bool Jumpjet_Turns(ObjectClass const * object);
void Jumpjet_Sensors(FootClass * foot, CellStruct const & cell);
CellStruct Sensors_Cell(TechnoClass const * techno, CellStruct const & stock);
void Forget_Sensors(TechnoClass const * techno);
void Reset_Jumpjet();

// Phobos' Affected House lists (delta3warheads.cpp): the bits (the
// firer's own house, its allies, the rest); House_Mask, a list's bits
// (none, owner/self, allies/ally, team, enemies/enemy, all; -1 for any
// other word); House_Affected, whether `other` is among those of `house`
// (no house: no).
enum { HousesOwner = 1, HousesAllies = 2, HousesEnemies = 4, HousesAll = 7 };
int House_Mask(char * value);
bool House_Affected(int mask, HouseClass const * house, HouseClass const * other);

// Warheads (0.3; delta3warheads.cpp). Read_Warhead reads
// TransactMoney.Display= (.AtFirer=, .Houses=, .Offset=),
// DetonateOnAllMapObjects= (.AffectTargets=, .AffectHouses=,
// .AffectTypes=, .IgnoreTypes=, .RequireVerses=), NotHuman.DeathSequence=,
// AllowDamageOnSelf=, DecloakDamagedTargets=, ShakeIsLocal= and LaunchSW=
// (.RealLaunch=, .IgnoreInhibitors=, .IgnoreDesignators=).
// Shake_Here: whether BulletClass::Detonate shakes the screen (with
// ShakeIsLocal=, only for a detonation within the tactical view).
// Damages_Self: MapClass::DamageArea and BuildingClass::ReceiveDamage let
// the warhead hurt its firer without DamageSelf=. Decloaks: whether
// TechnoClass::ReceiveDamage uncloaks what it hurts. Death_Sequence: the
// NotHuman= soldier's death (Die1 to Die5; `stock` Die1). Detonate_On: the
// warhead going off on a techno with no projectile (MapClass's area
// damage, the damage animation, Delta 1's and Delta 2's keys; Delta 2's
// Crit.Warhead=; nested at most 8 deep). Detonated (BulletClass::Detonate,
// after Delta 2's keys): the money text over the place or the firer for
// the houses listed (Gamma 7's rising text, the offset in pixels), and
// DetonateOnAllMapObjects=: Detonate_On with the bullet's damage on every
// techno standing on the map (not sinking or crashing) of the kinds and
// houses (when the firing house is known) given, of the types listed if
// any, not of those ignored, the warhead's Verses not 0 when required;
// not again from those detonations. LaunchSW= (both detonations): the
// house's weapons listed go off at the cell (.IgnoreInhibitors=,
// .IgnoreDesignators= for Ares' SW.Inhibitors= and SW.Designators=;
// .RealLaunch=: only those the house has, Money.Amount= given or taken,
// one it cannot pay for left out; the charge left as it is).
void Read_Warhead(WarheadTypeClass const * warhead, INIClass * ini);
bool Shake_Here(WarheadTypeClass const * warhead, CoordStruct const & coords);
bool Damages_Self(WarheadTypeClass const * warhead);
bool Decloaks(WarheadTypeClass const * warhead);
int Death_Sequence(WarheadTypeClass const * warhead, int stock);
void Detonate_On(WarheadTypeClass * warhead, int damage, TechnoClass * target, TechnoClass * firer);
void Detonated(BulletClass * bullet, CoordStruct const & coords);
void Reset_Warheads();

// Weapons (0.3; delta3weapons.cpp). Read_Weapon reads CanTarget=,
// CanTargetHouses=, AreaFire.Target=, Burst.Delays=, FeedbackWeapon= and
// IsSingleColor=. Can_Target (TechnoClass::GetFireError: else illegal):
// whether the weapon may fire at the target: a techno of a kind listed
// (infantry; units: vehicles and aircraft; buildings), a place with none
// (a cell, or an object not a techno, by what stands in its cell, on a
// bridge's deck first) only with `empty`; land or water, when the list
// names either, the target's surface (a bridge is land); the techno's
// house among CanTargetHouses='s; an AreaFire= weapon's given target is
// not held (its shot goes elsewhere). Pick_Weapon (TechnoClass::
// SelectWeapon, after the fixed choices: no ammo, several turrets, the
// open-topped weapon, Gattling): the one weapon that may fire at the
// target when only one may, else -1. Burst_Delay (TechnoClass::GetROF,
// within a salvo, before a vehicle's BurstDelayN=): the delay after the
// shot, the last given for the shots past the list, -1 (gamemd's) for
// none, a negative delay or an aircraft. Area_Target (TechnoClass::Fire,
// an AreaFire= weapon, after gamemd's cell under the firer): self, the
// firer as its target (held, false, unless CanTarget= and
// CanTargetHouses= allow it and the warhead's Verses against it are not
// 0); random, a cell within Range picked from those Can_Target allows
// (sync random; none: false, no shot). Feedback (TechnoClass::Fire, the
// shot made): FeedbackWeapon= goes off on the firer by Detonate_On (its
// Damage, the firer its source: hurt only by an AllowDamageOnSelf=
// warhead), or, from an open-topped transport, on the transport when it
// has FireInTransport=. Single_Color (TechnoClass::CreateLaser and Fire):
// IsSingleColor=, a house-colour laser in LaserInnerColor (outer at half,
// as the house colour's; Thickness 2 from a unit).
void Read_Weapon(WeaponTypeClass const * weapon, INIClass * ini);
bool Can_Target(TechnoClass const * firer, WeaponTypeClass const * weapon, AbstractClass * target);
int Pick_Weapon(TechnoClass const * techno, AbstractClass * target, WeaponTypeClass const * primary,
	WeaponTypeClass const * secondary);
int Burst_Delay(TechnoClass const * techno, WeaponTypeClass const * weapon);
bool Area_Target(TechnoClass * firer, WeaponTypeClass const * weapon, AbstractClass ** target, CoordStruct * aim);
void Feedback(TechnoClass * firer, WeaponTypeClass const * weapon);
bool Single_Color(WeaponTypeClass const * weapon);
void Reset_Weapons();
void Reset_AI();
void Reset();

} // namespace Delta3
} // namespace Library
