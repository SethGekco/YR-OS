// Library Gamma 12 (Ares 3.0): radial indicators (RadialIndicatorRadius=,
// units' rings; new/radialindicator); gamma12.h.

#include "library/gamma12.h"

#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "shell/radialindicator.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <unordered_map>

namespace Library {
namespace Gamma12 {

namespace {

std::unordered_map<TechnoTypeClass const *, int> Radii; // RadialIndicatorRadius= (cells)

int Radius_Of(TechnoTypeClass const * type)
{
	if (Radii.empty() || type == nullptr) {
		return -1;
	}
	auto const found = Radii.find(type);
	return found != Radii.end() ? found->second : -1;
}

} // namespace

void Read_Radial_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "RadialIndicatorRadius")) {
		return;
	}
	int const radius = ini->ReadInteger(type->ID, "RadialIndicatorRadius", 0);
	if (radius >= 0) {
		Radii[type] = radius;
	} else {
		Radii.erase(type); // below 0: the game's own again
	}
}

int Radial_Radius(BuildingTypeClass const * type)
{
	return In_Series() ? Radius_Of(type) : -1;
}

int Unit_Radial_Radius(ObjectClass const * object)
{
	if (!In_Series() || object == nullptr) {
		return 0;
	}
	AbstractType const kind = object->WhatAmI();
	if (kind != AbstractType::Unit && kind != AbstractType::Infantry && kind != AbstractType::Aircraft) {
		return 0;
	}
	TechnoClass * const techno = const_cast<TechnoClass *>(static_cast<TechnoClass const *>(object));
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (type == nullptr || !type->HasRadialIndicator || techno->Owner == nullptr
		|| !techno->Owner->IsControlledByCurrentPlayer()) {
		return 0;
	}
	int const given = Radius_Of(type);
	if (given != -1) {
		return given;
	}
	// The game's: the primary weapon's reach in whole cells.
	WeaponStruct const * const weapon = techno->GetWeapon(0);
	if (weapon == nullptr || weapon->WeaponType == nullptr || weapon->WeaponType->Range <= 0) {
		return 0;
	}
	return weapon->WeaponType->Range / 256;
}

void Draw_Unit_Radial(ObjectClass * object)
{
	int const radius = Unit_Radial_Radius(object);
	if (radius <= 0) {
		return;
	}
	TechnoClass * const techno = static_cast<TechnoClass *>(object);
	CoordStruct buffer;
	Game::DrawRadialIndicator(false, true, *techno->GetCoords(&buffer), techno->Owner->Color, static_cast<float>(radius),
		false, true);
}

void Reset_Radials()
{
	Radii.clear();
}

} // namespace Gamma12
} // namespace Library
