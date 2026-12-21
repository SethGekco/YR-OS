// Library Delta 6 (Phobos 0.5): "Restore turret recoil effect" (the notes'
// "Turret recoil"); delta6.h.
//
// gamemd keeps TS's recoil: [TechnoType] TurretRecoil= with TurretTravel=,
// TurretCompressFrames=, TurretHoldFrames=, TurretRecoverFrames= and the
// Barrel ones are read, a turret's recoil starts on every shot
// (TechnoClass::Fire, BuildingClass's missile) and is stepped every frame
// (TechnoClass::Update), but only a building's voxel turret is drawn with
// it. From Delta 6 a vehicle's voxel turret and barrel are drawn pushed
// back by it too (UnitClass's voxel drawing, as gamemd draws a
// building's: the turret along its facing, the barrel about the turret's
// pivot before its pitch; not from the caches while either recoils), and
// a [Weapon] with TurretRecoil.Suppress=yes starts no recoil.
//
// Modelled: voxel turrets only (an SHP turret has no matrix to push);
// the travel in the turret matrix's units, as the building's.

#include "library/delta6.h"

#include "ini/iniclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <unordered_set>

namespace Library {
namespace Delta6 {

namespace {

std::unordered_set<WeaponTypeClass const *> suppressed; // TurretRecoil.Suppress=yes

} // namespace

void Read_Recoil_Weapon(WeaponTypeClass const * weapon, INIClass * ini)
{
	if (!In_Series() || weapon == nullptr || ini == nullptr || !ini->Exists(weapon->ID, "TurretRecoil.Suppress")) {
		return;
	}
	if (ini->ReadBool(weapon->ID, "TurretRecoil.Suppress", suppressed.count(weapon) != 0)) {
		suppressed.insert(weapon);
	} else {
		suppressed.erase(weapon);
	}
}

bool Recoil_Suppressed(WeaponTypeClass const * weapon)
{
	return !suppressed.empty() && In_Series() && suppressed.count(weapon) != 0;
}

bool Recoil_Drawn(TechnoClass const * techno)
{
	return In_Series() && techno != nullptr && techno->GetTechnoType()->TurretRecoil;
}

void Reset_Recoil()
{
	suppressed.clear();
}

} // namespace Delta6
} // namespace Library
