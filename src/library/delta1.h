#pragma once

// Not game functions: library Delta 1, Phobos 0.1 and 0.1.1 (series P1;
// docs/LIBRARIES.md, "Delta 1"; the survey re/survey/phobos.md). The first
// Phobos library: In_Series asks Library::Delta_Series() >= 1, so later
// Delta series carry what they keep. Phobos is a family of its own, chosen
// beside an Ares (Gamma) series or alone. Sources src/library/delta1*.cpp.

#include "runtime/structures.h"

struct RectangleStruct;
class BuildingClass;
class BuildingTypeClass;
class CCINIClass;
class HouseClass;
class INIClass;
class ObjectClass;
class TacticalClass;
class TechnoClass;
class TechnoTypeClass;
class UnitClass;
class WarheadTypeClass;
class WeaponTypeClass;
class AnimTypeClass;

namespace Library {
namespace Delta1 {

bool In_Series();

// Keys (delta1.cpp). Read_Techno_Type: [TechnoType] LowSelectionPriority=
// (no), HealthBar.Hide= (no), Deployed.RememberTarget= (no); [BuildingType]
// PowersUp.Owner= (Self; any of Self, Ally, Enemy), PowersUp.Buildings=
// (none: PowersUpBuilding= alone). Read_Warhead_Type: TransactMoney= (0),
// SpySat= (no), BigGap= (no). Read_Weapon_Type: DiskLaser.Radius= (38.2).
// Read_General: RA2MD.INI [Phobos] PrioritySelectionFiltering= (yes), the
// player's own setting.
void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini);
void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini);
void Read_Weapon_Type(WeaponTypeClass const * weapon, INIClass * ini);
void Read_General(CCINIClass * ini);

// Warheads (delta1.cpp). Detonated (BulletClass::Detonate, beside Ares'
// warhead effects): the firer's house gets TransactMoney= (a negative
// amount takes, down to nothing), SpySat=yes reveals the whole map to it
// (MapClass::Reveal) and BigGap=yes covers it again for each of its
// enemies (HouseClass::ReshroudMap: a house with a spy satellite keeps
// its view). Modelled: a bullet whose firer is gone has no house and does
// nothing.
void Detonated(WarheadTypeClass const * warhead, CoordStruct const & coords, TechnoClass * firer);

// DiskLaser.Radius= (delta1.cpp): Disk_Point (DiskLaserClass::Update, each
// of the ring's sixteen points) scales gamemd's ring of 240 leptons to
// the radius times 2 pi (38.2 makes about 240); a weapon without the key
// keeps the ring.
CoordStruct Disk_Point(WeaponTypeClass const * weapon, CoordStruct const & point);

// Box selection (delta1.cpp; TacticalClass::SelectInRect, both the type
// selection and the plain band): Band_Has_Normal, whether the band holds
// one of the player's selectable objects whose type is not
// LowSelectionPriority=yes; then Skipped (true for a low priority object
// while it does). PrioritySelectionFiltering=no turns it off.
bool Band_Has_Normal(TacticalClass const * tactical, RectangleStruct const * rect);
bool Skipped(ObjectClass const * object, bool hasNormal);

// HealthBar.Hide= (delta1.cpp; TechnoClass::DrawHealthBar): neither the
// bar nor its pips.
bool Health_Bar_Hidden(TechnoClass const * techno);

// SHP debris shadows (delta1.cpp; AnimClass's drawing of a tumbling
// Bouncer= or IsMeteor= animation): the ground picture only for Shadow=yes.
bool Debris_Shadow(AnimTypeClass const * type);

// Building upgrades (delta1.cpp; BuildingClass::CanTakeUpgrade, the
// placement cursor's test, and BuildingClass::Unlimbo): Upgrade_Owner,
// whether `house` may put `upgrade` on a building of `owner` (PowersUp.
// Owner=); Upgrade_Fits, whether `upgrade` goes on a `building` type
// (PowersUp.Buildings=, else PowersUpBuilding=); Upgrade_Placed (the
// upgrade went on): another house's building's owner gets the rechecks
// gamemd gives the placing house (power, radar, tech tree, supers, threat
// node). Modelled: Ares' upgrade build limits are not asked (as the page
// says); the computer places upgrades on its own buildings as before.
bool Upgrade_Owner(BuildingTypeClass const * upgrade, HouseClass const * house, HouseClass const * owner);
bool Upgrade_Fits(BuildingTypeClass const * upgrade, BuildingTypeClass const * building);
void Upgrade_Placed(BuildingClass const * upgrade, BuildingClass * target);

// Deploying into a building (delta1deploy.cpp). Remember_Target: the
// type's Deployed.RememberTarget= (delta1.cpp). Note_Deploy_Target
// (UnitClass::UpdateFiring, as it queues the deploy): the target is noted
// for a Deployed.RememberTarget=yes vehicle. Deployed (UnitClass::
// TryToDeploy, before the vehicle goes): a mind-controlled vehicle's
// controller holds the building instead (its node and ring move over;
// gamemd's building stayed the controller's for good); the building takes
// the noted target when it has none. Construction_Done (BuildingClass::
// Mission_Construction, built): the building takes it again when it lost
// it. Modelled: a super weapon of the building is not told (the page says
// so for 0.1); the target is kept only while it is alive (or a cell).
bool Remember_Target(TechnoTypeClass const * type);
void Note_Deploy_Target(UnitClass const * unit);
void Deployed(UnitClass * unit, BuildingClass * building);
void Construction_Done(BuildingClass * building);
void Reset_Deploy();

void Reset();

} // namespace Delta1
} // namespace Library
