// Library Gamma 7 (Ares 0.9 and 0.A): fixes and changes to the game's
// own logic; gamma7.h. Occupants train only when Trainable=
// (bugfixes/type2/occupiersalwaystrained); hijackers keep their health
// and rank (new/hijackers).

#include "library/gamma7.h"

#include "building/buildingclass.h"
#include "bullet/bulletclass.h"
#include "cell/cellclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "map/mapclass.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "techno/veterancystruct.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <unordered_map>

namespace Library {
namespace Gamma7 {

namespace {

// A hijacker as it went into a vehicle (by the vehicle's UniqueID).
struct Hijacker
{
	int Health;
	VeterancyStruct Rank;
};

std::unordered_map<int, Hijacker> Hijackers;

} // namespace

bool Occupant_Trains(InfantryClass const * occupant)
{
	return !In_Series() || (occupant != nullptr && occupant->Type != nullptr && occupant->Type->Trainable);
}

void Keep_Initial_Owner(TechnoClass const * from, TechnoClass * to)
{
	if (In_Series() && from != nullptr && to != nullptr && from->InitialOwner != nullptr) {
		to->InitialOwner = from->InitialOwner;
	}
}

bool Threat_Cell_Skipped(int at, int total)
{
	return In_Series() && (at < 0 || at >= total);
}

bool Hidden_Target(ObjectClass const * object)
{
	if (!In_Series() || object == nullptr || (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
		return false;
	}
	TechnoClass const * const techno = static_cast<TechnoClass const *>(object);
	return techno->CloakState == 2
		|| (techno->WhatAmI() == AbstractType::Building && static_cast<BuildingClass const *>(techno)->Translucency == 0xF);
}

bool Glancing(BulletClass const * bullet, ObjectClass const * object)
{
	if (!In_Series() || object == nullptr) {
		return false;
	}
	if (bullet == nullptr || bullet->Target != object) {
		return true;
	}
	CoordStruct const where = bullet->Location;
	if (object->WhatAmI() == AbstractType::Building) {
		CellStruct const at{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
		CellClass const * const cell = MapClass::Instance.GetCellAt(at);
		return cell == nullptr || cell->GetBuilding() != object;
	}
	CoordStruct centre{};
	object->GetCoords(&centre);
	long long const dx = where.X - centre.X;
	long long const dy = where.Y - centre.Y;
	return dx * dx + dy * dy > 128LL * 128LL;
}

int Support_Extra(int intensity, int chains, int extra)
{
	return In_Series() && intensity < 0 && chains > 0 ? -intensity : extra;
}

bool Temporal_Lent(TechnoClass const * techno, WeaponTypeClass const * weapon)
{
	return In_Series() && techno != nullptr && weapon != nullptr && weapon->Warhead != nullptr
		&& weapon->Warhead->Temporal && techno->TemporalImUsing == nullptr;
}

void Note_Hijacker(InfantryClass const * thief, TechnoClass const * vehicle)
{
	if (In_Series() && thief != nullptr && vehicle != nullptr) {
		Hijackers[vehicle->UniqueID] = Hijacker{thief->Health, thief->Veterancy};
	}
}

void Hijacker_Returns(TechnoClass const * vehicle, InfantryClass * survivor)
{
	if (!In_Series() || vehicle == nullptr || survivor == nullptr || Hijackers.empty()) {
		return;
	}
	auto const found = Hijackers.find(vehicle->UniqueID);
	if (found == Hijackers.end()) {
		return;
	}
	Hijacker const hijacker = found->second;
	Hijackers.erase(found);
	if (survivor->Type == nullptr || survivor->Type->ArrayIndex != vehicle->HijackerInfantryType) {
		return; // the crew, not the hijacker
	}
	// Up to half its health as it went in, at least 1; its rank.
	int const half = hijacker.Health / 2 > 1 ? hijacker.Health / 2 : 1;
	survivor->Health = ScenarioClass::Instance->Random.RandomRanged(1, half);
	survivor->Veterancy = hijacker.Rank;
}

void Reset_Fixes()
{
	Hijackers.clear();
}

} // namespace Gamma7
} // namespace Library
