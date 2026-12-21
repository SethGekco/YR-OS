// Library Delta 6 (Phobos 0.5): RevealToAll.Radius=; delta6.h.
//
// [BuildingType] RevealToAll.Radius= (the type's Sight=): the radius, in
// cells, a RevealToAll=yes building of another house shows the player at
// this computer, where gamemd takes Sight= (BuildingClass::Place and
// DisplayClass's sight pass hand it to TechnoClass::UpdateSight as its
// range, and the redrawn area is that radius and 3 more).
//
// Modelled: a radius of 0 or below is the type's Sight= (UpdateSight's own
// convention for a range of 0); the sight taken back when the building
// goes or leaves the map is the one UpdateSight recorded, as in gamemd.
//
// Before Delta 6 the key is not read and gamemd's rules hold.

#include "library/delta6.h"

#include "ini/iniclass.h"
#include "library/library.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

std::unordered_map<TechnoTypeClass const *, int> radii; // RevealToAll.Radius= when given

} // namespace

void Read_Reveal_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "RevealToAll.Radius")) {
		return;
	}
	auto const found = radii.find(type);
	int const radius = ini->ReadInteger(type->ID, "RevealToAll.Radius", found != radii.end() ? found->second : 0);
	if (radius > 0) {
		radii[type] = radius;
	} else {
		radii.erase(type);
	}
}

int Reveal_Radius(TechnoClass const * techno)
{
	if (radii.empty() || !In_Series() || techno == nullptr) {
		return 0;
	}
	auto const found = radii.find(techno->GetTechnoType());
	return found != radii.end() ? found->second : 0;
}

void Reset_Reveal()
{
	radii.clear();
}

} // namespace Delta6
} // namespace Library
