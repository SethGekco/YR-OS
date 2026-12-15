// Library Delta 4 (Phobos 0.4): the airstrike's and spy plane's spawn
// distance and height (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// [AircraftType] SpawnDistanceFromTarget= (cells): an aircraft of an
// airstrike team (Reinforcements::Create_Air_Reinforcement) or a spy
// plane (HouseClass::SendSpyPlanes) starts that far from its target (or
// destination) instead of at the map's edge: on the line from the target
// to the edge point gamemd picked (modelled), the edge point kept when it
// is nearer. SpawnHeight= (leptons): its height once placed (gamemd: its
// FlightLevel=, or [General]'s).

#include "library/delta4.h"

#include "abstract/abstractclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "ini/iniclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <cmath>
#include <unordered_map>

namespace Library {
namespace Delta4 {

namespace {

struct Spawn_Keys {
	double Distance = -1.0; // SpawnDistanceFromTarget= (cells; below 0: the edge)
	int Height = -1;        // SpawnHeight= (leptons; below 0: gamemd's)
};

std::unordered_map<TechnoTypeClass const *, Spawn_Keys> spawns;

Spawn_Keys const * Keys_Of(TechnoTypeClass const * type)
{
	if (spawns.empty() || !In_Series()) {
		return nullptr;
	}
	auto const found = spawns.find(type);
	return found != spawns.end() ? &found->second : nullptr;
}

} // namespace

CoordStruct const & Spawn_At(TechnoTypeClass const * type, AbstractClass * target, AbstractClass * destination,
	CoordStruct const & edge)
{
	// Returned by reference (an lvalue like gamemd's own place, so the
	// hook's ternary copies nothing when the library is off).
	static CoordStruct spawned;
	Spawn_Keys const * const keys = Keys_Of(type);
	AbstractClass * const goal = target != nullptr ? target : destination;
	if (keys == nullptr || keys->Distance < 0.0 || goal == nullptr) {
		return edge;
	}
	CoordStruct buffer;
	CoordStruct const centre = *goal->GetCoords(&buffer);
	double const dx = static_cast<double>(edge.X - centre.X);
	double const dy = static_cast<double>(edge.Y - centre.Y);
	double const length = std::sqrt(dx * dx + dy * dy);
	double const reach = keys->Distance * 256.0;
	if (length < 1.0 || reach >= length) {
		return edge;
	}
	spawned = edge;
	spawned.X = centre.X + static_cast<int>(dx * reach / length);
	spawned.Y = centre.Y + static_cast<int>(dy * reach / length);
	return spawned;
}

void Spawn_Height(TechnoClass * aircraft)
{
	Spawn_Keys const * const keys = aircraft != nullptr ? Keys_Of(aircraft->GetTechnoType()) : nullptr;
	if (keys != nullptr && keys->Height >= 0) {
		aircraft->SetHeight(keys->Height);
	}
}

void Read_Spawn_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::AircraftType) {
		return;
	}
	char const * const section = type->ID;
	if (spawns.count(type) == 0 && !ini->Exists(section, "SpawnDistanceFromTarget") && !ini->Exists(section, "SpawnHeight")) {
		return;
	}
	Spawn_Keys & keys = spawns[type];
	keys.Distance = ini->ReadDouble(section, "SpawnDistanceFromTarget", keys.Distance);
	keys.Height = ini->ReadInteger(section, "SpawnHeight", keys.Height);
}

void Reset_Spawns()
{
	spawns.clear();
}

} // namespace Delta4
} // namespace Library
