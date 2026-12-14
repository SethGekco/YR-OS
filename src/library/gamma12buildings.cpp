// Library Gamma 12 (Ares 3.0 and 3.0p1): what the series changed for
// structures: SpyEffect.RevealProduction= showing the production alone
// (3.0p1, new/spyeffects) and EVA.Lost= on structures (3.0,
// new/losteva); gamma12.h.

#include "library/gamma12.h"

#include "audio/voxclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "factory/factoryclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "library/gamma5.h"
#include "library/gamma7.h"
#include "library/library.h"

namespace Library {
namespace Gamma12 {

bool Production_Shown(BuildingClass const * building, HouseClass const * player)
{
	if (!In_Series() || building == nullptr || player == nullptr || player->Type == nullptr || !building->IsSelected
		|| building->Owner == nullptr || building->Type == nullptr) {
		return false;
	}
	if ((Gamma7::Spied_Mask(building, player) & (1u << (player->Type->ArrayIndex & 0x1F))) == 0) {
		return false;
	}
	// The factory BuildingClass::DrawInfoTipAndSpiedSelection shows.
	FactoryClass const * const factory = building->Owner->IsControlledByHuman()
		? building->Owner->GetPrimaryFactory(building->Type->Factory, building->Type->Naval, 0)
		: building->Factory;
	return factory != nullptr && factory->GetObject() != nullptr;
}

void Structure_Lost(BuildingClass const * building)
{
	if (!In_Series() || building == nullptr || building->Type == nullptr) {
		return;
	}
	BuildingTypeClass const * const type = building->Type;
	if (type->DontScore || type->Insignificant || type->Spawned) {
		return;
	}
	char const * const line = Gamma5::Given_Lost_Eva(type);
	if (line != nullptr) {
		VoxClass::Play(line, -1, -1);
	}
}

} // namespace Gamma12
} // namespace Library
