#include "library/gamma6.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "cell/cellclass.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "techno/technoclass.h"

// Not game functions: library Gamma 6, Ares 0.6's spawners in the air
// (new/spawners; gamma6.h).

namespace Library {
namespace Gamma6 {

bool Launch_From_Carrier(AircraftClass const * spawn)
{
	if (!In_Series() || spawn == nullptr || spawn->Type == nullptr || spawn->Type->MissileSpawn) {
		return false;
	}
	TechnoClass const * const carrier = spawn->SpawnOwner;
	return carrier != nullptr && carrier->IsInAir();
}

CellClass * Home_Cell(TechnoClass const * carrier)
{
	if (!In_Series() || carrier == nullptr || !carrier->IsInAir()) {
		return nullptr;
	}
	CellStruct cell;
	carrier->GetMapCoords(&cell);
	return MapClass::Instance.GetCellAt(cell);
}

} // namespace Gamma6
} // namespace Library
