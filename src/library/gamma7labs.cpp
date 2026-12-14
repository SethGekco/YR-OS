// Library Gamma 7 (Ares 0.9): when a Secret Lab picks its boon
// (new/secretlabs); gamma7.h.

#include "library/gamma7.h"

#include "building/buildingclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "game/globals.h"

namespace Library {
namespace Gamma7 {

bool Lab_Draws(BuildingClass const * lab)
{
	if (!In_Series()) {
		return true;
	}
	return lab != nullptr && lab->Owner != nullptr && lab->Owner->Type != nullptr
		&& !lab->Owner->Type->MultiplayPassive;
}

bool Lab_Redraws(BuildingClass const * lab, bool again)
{
	if (!In_Series()) {
		return again;
	}
	if (!Lab_Draws(lab)) {
		return false;
	}
	// The first such owner after the map's loading (a pre-placed lab's is
	// drawn with the others, Gamma 1's Assign_Secret_Labs).
	return again || (lab->SecretProduction == nullptr && Unsorted::ScenarioInit == 0);
}

} // namespace Gamma7
} // namespace Library
