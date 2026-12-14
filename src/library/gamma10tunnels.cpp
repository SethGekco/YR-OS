#include "library/gamma10.h"

#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "foot/footclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "platform/stricmp.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <cctype>
#include <string>
#include <unordered_map>
#include <vector>

// Not game functions: library Gamma 10's tunnel networks (Ares 0.E and
// 1.0's text, new/buildings/tunnels); gamma10.h.

namespace Library {
namespace Gamma10 {

namespace {

struct TunnelType
{
	std::string Name;
	int Passengers = 0;
	double MaxSize = 0.0;
};
std::vector<TunnelType> TunnelTypes;              // [TunnelTypes], in order
std::unordered_map<std::string, int> TunnelIndex; // upper-case name -> index
std::unordered_map<TechnoTypeClass const *, std::string> TunnelOf; // [BuildingType] Tunnel=

std::string Upper(char const * text)
{
	std::string name(text);
	for (char & c : name) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	return name;
}

// The tunnel type of an entrance; null for any other building.
TunnelType const * Tunnel_Of(BuildingClass const * building)
{
	if (TunnelOf.empty() || building == nullptr || !In_Series()) {
		return nullptr;
	}
	auto const named = TunnelOf.find(building->Type);
	if (named == TunnelOf.end()) {
		return nullptr;
	}
	auto const found = TunnelIndex.find(named->second);
	return found != TunnelIndex.end() ? &TunnelTypes[static_cast<std::size_t>(found->second)] : nullptr;
}

// Each standing entrance of `entrance`'s network (its owner's of the same
// tunnel type), `entrance` itself when it stands, in the building array's
// order.
template<class Visit>
void For_Network(BuildingClass const * entrance, Visit visit)
{
	TunnelType const * const tunnel = Tunnel_Of(entrance);
	if (tunnel == nullptr) {
		return;
	}
	DynamicVectorClass<BuildingClass *> const & all = BuildingClass::Array;
	for (int i = 0; i < all.Count; ++i) {
		BuildingClass * const other = all.Items[i];
		if (other != nullptr && other->IsAlive && !other->InLimbo && other->Owner == entrance->Owner
			&& Tunnel_Of(other) == tunnel) {
			visit(other);
		}
	}
}

// `from`'s occupants into `to`, in the order they were (gamemd's lists
// take a new passenger at the front).
void Move_All(BuildingClass * from, BuildingClass * to)
{
	std::vector<FootClass *> moving;
	while (FootClass * const occupant = from->Passengers.RemoveFirstPassenger()) {
		moving.push_back(occupant);
	}
	for (auto it = moving.rbegin(); it != moving.rend(); ++it) {
		to->Passengers.AddPassenger(*it);
	}
}

} // namespace

void Read_Tunnel_Types(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	char const * const section = "TunnelTypes";
	int const count = ini->GetKeyCount(section);
	for (int i = 0; i < count; ++i) {
		char name[0x80];
		if (ini->ReadString(section, ini->GetKeyName(section, i), "", name, sizeof name) == 0) {
			continue;
		}
		std::string const key = Upper(name);
		auto found = TunnelIndex.find(key);
		if (found == TunnelIndex.end()) {
			found = TunnelIndex.emplace(key, static_cast<int>(TunnelTypes.size())).first;
			TunnelTypes.push_back(TunnelType{});
			TunnelTypes.back().Name = name;
		}
		(void)found;
	}
	// Every listed type's keys, a type listed earlier (in the rules, a
	// map's again) too.
	for (TunnelType & tunnel : TunnelTypes) {
		char const * const name = tunnel.Name.c_str();
		tunnel.Passengers = ini->ReadInteger(name, "Passengers", tunnel.Passengers);
		tunnel.MaxSize = ini->ReadDouble(name, "MaxSize", tunnel.MaxSize);
	}
}

void Read_Tunnel_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	char const * const section = type->ID;
	if (!ini->Exists(section, "Tunnel")) {
		return;
	}
	char name[0x80];
	ini->ReadString(section, "Tunnel", "", name, sizeof name);
	if (name[0] == '\0' || Platform_Stricmp(name, "none") == 0 || Platform_Stricmp(name, "<none>") == 0) {
		TunnelOf.erase(type);
		return;
	}
	TunnelOf[type] = Upper(name);
}

bool Is_Tunnel(BuildingClass const * building)
{
	return Tunnel_Of(building) != nullptr;
}

int Tunnel_Count(BuildingClass const * entrance)
{
	int count = 0;
	For_Network(entrance, [&count](BuildingClass * other) {
		count += other->Passengers.NumPassengers;
	});
	return count;
}

bool Tunnel_Can_Enter(BuildingClass const * entrance, TechnoClass const * from)
{
	TunnelType const * const tunnel = Tunnel_Of(entrance);
	if (tunnel == nullptr || from == nullptr) {
		return false;
	}
	// As gamemd asks a unit absorber: a vehicle or a soldier, water or
	// land as the building's unless amphibious, no balloon, the building
	// powered, controlling nothing.
	AbstractType const kind = from->WhatAmI();
	if (kind != AbstractType::Unit && kind != AbstractType::Infantry) {
		return false;
	}
	TechnoTypeClass const * const type = from->GetTechnoType();
	if (type == nullptr) {
		return false;
	}
	if (type->MovementZone != 5 && entrance->Type->Naval != type->Naval) {
		return false;
	}
	if (type->BalloonHover || !entrance->HasPower) {
		return false;
	}
	if (from->CaptureManager != nullptr && from->CaptureManager->IsControllingSomething()) {
		return false;
	}
	// One place a unit (Size not counted), Size up to MaxSize= and the
	// entrance's SizeLimit= (1.0's text).
	if (Tunnel_Count(entrance) + 1 > tunnel->Passengers) {
		return false;
	}
	return !(type->Size > tunnel->MaxSize) && !(type->Size > entrance->Type->SizeLimit);
}

void Tunnel_Entered(BuildingClass * entrance)
{
	if (!Is_Tunnel(entrance)) {
		return;
	}
	int const sound = entrance->Type->EnterTransportSound;
	if (sound != -1) {
		VocClass::PlayAtPos(sound, entrance->Location, 0);
	}
}

void Tunnel_Left(BuildingClass * entrance)
{
	if (!Is_Tunnel(entrance)) {
		return;
	}
	int const sound = entrance->Type->LeaveTransportSound;
	if (sound != -1) {
		VocClass::PlayAtPos(sound, entrance->Location, 0);
	}
}

void Tunnel_Gather(BuildingClass * entrance)
{
	if (!Is_Tunnel(entrance)) {
		return;
	}
	For_Network(entrance, [entrance](BuildingClass * other) {
		if (other != entrance) {
			Move_All(other, entrance);
		}
	});
}

bool Entrance_Lost(BuildingClass * entrance)
{
	if (!Is_Tunnel(entrance) || entrance->Passengers.NumPassengers == 0) {
		return false;
	}
	BuildingClass * heir = nullptr;
	For_Network(entrance, [entrance, &heir](BuildingClass * other) {
		if (other != entrance && heir == nullptr) {
			heir = other;
		}
	});
	if (heir == nullptr) {
		return false; // the last: gamemd's own handling of its passengers
	}
	Move_All(entrance, heir);
	return true;
}

int Cargo_Places(TechnoClass const * techno, int stock)
{
	if (techno == nullptr || techno->WhatAmI() != AbstractType::Building) {
		return stock;
	}
	TunnelType const * const tunnel = Tunnel_Of(static_cast<BuildingClass const *>(techno));
	return tunnel != nullptr ? tunnel->Passengers : stock;
}

bool Tunnel_Pips(TechnoClass const * techno, int * row, int places)
{
	if (techno == nullptr || row == nullptr || techno->WhatAmI() != AbstractType::Building) {
		return false;
	}
	BuildingClass const * const entrance = static_cast<BuildingClass const *>(techno);
	if (!Is_Tunnel(entrance)) {
		return false;
	}
	for (int i = 0; i < places; ++i) {
		row[i] = 0;
	}
	// The network's occupants from the first place, as an absorber's: an
	// infantry's Pip, 4 for a vehicle.
	int place = 0;
	For_Network(entrance, [row, places, &place](BuildingClass * other) {
		for (FootClass const * occupant = other->Passengers.GetFirstPassenger(); occupant != nullptr && place < places;
			 occupant = static_cast<FootClass const *>(occupant->NextObject)) {
			int pip = 1;
			if (occupant->WhatAmI() == AbstractType::Infantry) {
				pip = static_cast<InfantryClass const *>(occupant)->Type->Pip;
			} else if (occupant->WhatAmI() == AbstractType::Unit) {
				pip = 4;
			}
			row[place++] = pip;
		}
	});
	return true;
}

void Reset_Tunnels()
{
	TunnelTypes.clear();
	TunnelIndex.clear();
	TunnelOf.clear();
}

} // namespace Gamma10
} // namespace Library
