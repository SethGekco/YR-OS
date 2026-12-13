// Not game functions: library Gamma 2 (Ares 0.2), "Radar Jammers"
// (docs/LIBRARIES.md, "Gamma 2"; see gamma2.h).
#include "library/gamma2.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <algorithm>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Gamma2 {

namespace {

struct Jammer
{
	HouseClass const * Owner;
	CoordStruct Where;
	std::int64_t Reach; // the radius in leptons, squared
};

std::unordered_map<TechnoTypeClass const *, int> Radius;                // RadarJamRadius= (cells) by type
std::vector<Jammer> Jammers;                                            // this frame's
int JammersFrame = -1;                                                  // the frame Jammers is of
// Each house's jammed buildings as its last Jam_Changed found them (that
// frame's: the house asks before it counts its radar).
std::unordered_map<HouseClass const *, std::vector<BuildingClass const *>> JammedOf;

void List_Jammers()
{
	if (JammersFrame == Unsorted::CurrentFrame) {
		return;
	}
	JammersFrame = Unsorted::CurrentFrame;
	Jammers.clear();
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		TechnoClass const * const techno = TechnoClass::Array.Items[i];
		if (techno == nullptr || !techno->IsAlive || techno->InLimbo || !techno->IsOnMap || techno->Owner == nullptr) {
			continue;
		}
		auto const found = Radius.find(techno->GetTechnoType());
		if (found == Radius.end() || found->second <= 0) {
			continue;
		}
		std::int64_t const reach = static_cast<std::int64_t>(found->second) * 256;
		Jammers.push_back(Jammer{techno->Owner, techno->Location, reach * reach});
	}
}

bool Jammed_By_Any(BuildingClass const * building)
{
	CoordStruct where;
	building->GetCoords(&where);
	for (Jammer const & jammer : Jammers) {
		if (jammer.Owner->IsAlliedWith(building->Owner)) {
			continue;
		}
		std::int64_t const dx = where.X - jammer.Where.X;
		std::int64_t const dy = where.Y - jammer.Where.Y;
		if (dx * dx + dy * dy <= jammer.Reach) {
			return true;
		}
	}
	return false;
}

} // namespace

void Read_Jammer(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "RadarJamRadius")) {
		return;
	}
	auto const found = Radius.find(type);
	int const radius = ini->ReadInteger(type->ID, "RadarJamRadius", found != Radius.end() ? found->second : 0);
	Radius[type] = radius;
}

int Jam_Radius(TechnoTypeClass const * type)
{
	if (!In_Series()) {
		return 0;
	}
	auto const found = Radius.find(type);
	return found != Radius.end() ? found->second : 0;
}

bool Jam_Changed(HouseClass * house)
{
	if (!In_Series() || house == nullptr || Radius.empty()) {
		return false;
	}
	List_Jammers();
	std::vector<BuildingClass const *> jammed;
	if (!Jammers.empty()) {
		for (int i = 0; i < house->Buildings.Count; ++i) {
			BuildingClass const * const building = house->Buildings.Items[i];
			if (building == nullptr || building->Type == nullptr || (!building->Type->Radar && !building->Type->SpySat)
				|| building->InLimbo || !building->IsOnMap) {
				continue;
			}
			if (Jammed_By_Any(building)) {
				jammed.push_back(building);
			}
		}
	}
	std::vector<BuildingClass const *> & before = JammedOf[house];
	if (jammed == before) {
		return false;
	}
	before = std::move(jammed);
	return true;
}

bool Jammed(BuildingClass const * building)
{
	if (!In_Series() || building == nullptr || JammedOf.empty()) {
		return false;
	}
	auto const found = JammedOf.find(building->Owner);
	return found != JammedOf.end() && std::find(found->second.begin(), found->second.end(), building) != found->second.end();
}

void Reset_Jammers()
{
	Radius.clear();
	Jammers.clear();
	JammersFrame = -1;
	JammedOf.clear();
}

} // namespace Gamma2
} // namespace Library
