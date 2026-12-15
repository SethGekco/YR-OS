// Library Delta 4 (Phobos 0.4): the alternate FLHs of a transport's
// places (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// [TechnoType] (art) AlternateFLH5=, AlternateFLH6=, ...: the places past
// gamemd's five AlternateFLH0..4, read up to the first one not given
// (Alternate_FLH, TechnoClass::GetFLH; gamemd: nothing added past the
// fifth). AlternateFLH.ApplyVehicle= (no): a vehicle riding in it, open
// topped, fires from its place's AlternateFLH as an infantry does
// (Vehicle_Place; gamemd and the default: from its own FLH).

#include "library/delta4.h"

#include "foot/footclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <climits>
#include <cstdio>
#include <unordered_map>
#include <vector>

namespace Library::Delta4 {

namespace {

struct FlhKeys
{
	std::vector<CoordStruct> Extra; // AlternateFLH5= on
	bool ApplyVehicle = false;      // AlternateFLH.ApplyVehicle=
};

std::unordered_map<TechnoTypeClass const *, FlhKeys> flhKeys;

FlhKeys const * Flh_Keys_Of(TechnoTypeClass const * type)
{
	auto const found = flhKeys.find(type);
	return found != flhKeys.end() ? &found->second : nullptr;
}

} // namespace

bool Alternate_FLH(TechnoTypeClass const * type, int weaponIndex, CoordStruct * flh)
{
	if (!In_Series() || type == nullptr || flh == nullptr || weaponIndex >= -5 || weaponIndex == INT_MIN) {
		return false;
	}
	FlhKeys const * const keys = Flh_Keys_Of(type);
	std::size_t const place = static_cast<std::size_t>(-weaponIndex - 6);
	if (keys == nullptr || place >= keys->Extra.size()) {
		return false;
	}
	*flh = keys->Extra[place];
	return true;
}

int Vehicle_Place(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr || techno->WhatAmI() != AbstractType::Unit || !techno->InOpenToppedTransport
		|| techno->Transporter == nullptr) {
		return 0;
	}
	FlhKeys const * const keys = Flh_Keys_Of(techno->Transporter->GetTechnoType());
	if (keys == nullptr || !keys->ApplyVehicle) {
		return 0;
	}
	int const place = techno->Transporter->Passengers.IndexOf(static_cast<FootClass const *>(techno));
	return place > 0 ? place : 0;
}

bool Passenger_Side(int weaponIndex)
{
	return In_Series() && weaponIndex < 0;
}

void Read_Flh_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	(void)ini;
	if (!In_Series() || type == nullptr) {
		return;
	}
	INIClass & art = CCINIClass::INI_Art;
	char const * const image = type->ImageFile;
	FlhKeys keys;
	if (image[0] != '\0') {
		for (int i = 5;; ++i) {
			char key[32];
			std::snprintf(key, sizeof key, "AlternateFLH%d", i);
			if (!art.Exists(image, key)) {
				break;
			}
			CoordStruct read;
			CoordStruct primary = type->Weapon[0].FLH;
			keys.Extra.push_back(art.ReadPoint3D(read, image, key, primary));
		}
		keys.ApplyVehicle = art.ReadBool(image, "AlternateFLH.ApplyVehicle", false);
	}
	if (keys.Extra.empty() && !keys.ApplyVehicle) {
		flhKeys.erase(type);
	} else {
		flhKeys[type] = std::move(keys);
	}
}

void Reset_Flh()
{
	flhKeys.clear();
}

} // namespace Library::Delta4
