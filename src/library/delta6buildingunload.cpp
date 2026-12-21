// Library Delta 6 (Phobos 0.6): "Fixed the bug that buildings with
// passengers cannot unload via the Deploy hotkey or command bar button" and
// "Fixed the bug that Ares tunnel-type buildings cannot unload via the
// Deploy hotkey or command bar button"; delta6.h.
//
// The Deploy key and the command bar's Deploy button (Game::DeploySelected)
// give a Deploy order only to what TechnoClass::CanDeploySlashUnload
// allows, and for every building gamemd's answer is no (its type's
// CanDeploySlashUnload, 0x465D30); only a garrisoned building is handled
// before that. A Deploy order puts a building on Mission_Unload, which lets
// an absorber's passengers out, so clicking an absorber (UnitAbsorb=,
// InfantryAbsorb=) unloads it but the key and the button do nothing. From
// Delta 6 Building_Unloads says yes for an absorber with passengers, and,
// with Gamma 10 chosen too, for a tunnel entrance whose network holds
// anyone (Gamma 10's Mission_Unload treats an entrance as an absorber).
// Modelled: an empty absorber stays a no, so the key's deploy sound is not
// played for it; a building's other unloads (a gap generator, a factory)
// stay gamemd's.

#include "library/delta6.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "library/gamma10.h"

namespace Library {
namespace Delta6 {

bool Building_Unloads(BuildingClass const * building)
{
	if (!In_Series() || building == nullptr) {
		return false;
	}
	BuildingTypeClass const * const type = building->Type; // +0x520
	if ((type->UnitAbsorb || type->InfantryAbsorb) && building->Passengers.NumPassengers > 0) { // +0x16AE, +0x16AF; +0x114
		return true;
	}
	return Gamma10::Is_Tunnel(building) && Gamma10::Tunnel_Count(building) > 0;
}

} // namespace Delta6
} // namespace Library
