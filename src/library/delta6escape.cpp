// Library Delta 6 (Phobos 0.5): a warhead that leaves nobody to escape;
// delta6.h.
//
// [WarheadType] PreventCrewEscape=, PreventPassengerEscape=,
// PreventOccupantEscape= (no): what comes out of a target the warhead
// destroys.
//   Crew: a vehicle's crewman and pilots (UnitClass::ReceiveDamage: as
//   gamemd's own no-survivors argument, so a hijacker still gets out); an
//   aircraft's crew and pilots; a building's survivors (EjectSurvivors,
//   asked through the building dying below).
//   Passengers: they die with a vehicle, an aircraft or a building
//   (KillPassengers, the attacker credited) before any gets out, Ares'
//   Survivor.*PassengerChance= included.
//   Occupants: a garrisoned building's infantry die with it (the attacker
//   credited) in place of coming out.
// Begin_Dying / End_Dying bracket BuildingClass::ReceiveDamage's
// destruction (the occupants and passengers killed at the start, the
// building held for Crew_Prevented while it is destroyed).

#include "library/delta6.h"

#include "building/buildingclass.h"
#include "infantry/infantryclass.h"
#include "ini/iniclass.h"
#include "techno/technoclass.h"
#include "types/warheadtypeclass.h"

#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta6 {

namespace {

std::unordered_map<WarheadTypeClass const *, unsigned> warheads; // the Prevent*Escape= given

struct Dying
{
	TechnoClass const * Techno;
	unsigned Kinds;
};
std::vector<Dying> dying; // buildings being destroyed by such a warhead

TechnoClass * Killer(ObjectClass * attacker)
{
	return attacker != nullptr && (attacker->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0
		? static_cast<TechnoClass *>(attacker)
		: nullptr;
}

} // namespace

void Read_Escape_Warhead(WarheadTypeClass * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	static struct
	{
		char const * Key;
		unsigned Kind;
	} const keys[] = {
		{"PreventCrewEscape", EscapeCrew},
		{"PreventPassengerEscape", EscapePassenger},
		{"PreventOccupantEscape", EscapeOccupant},
	};
	for (auto const & key : keys) {
		if (!ini->Exists(warhead->ID, key.Key)) {
			continue;
		}
		unsigned & kinds = warheads[warhead];
		if (ini->ReadBool(warhead->ID, key.Key, (kinds & key.Kind) != 0)) {
			kinds |= key.Kind;
		} else {
			kinds &= ~key.Kind;
		}
	}
}

bool Escape_Prevented(WarheadTypeClass const * warhead, unsigned kind)
{
	if (!In_Series() || warhead == nullptr) {
		return false;
	}
	auto const found = warheads.find(warhead);
	return found != warheads.end() && (found->second & kind) != 0;
}

void Begin_Dying(BuildingClass * building, WarheadTypeClass const * warhead, ObjectClass * attacker)
{
	if (!In_Series() || building == nullptr || warhead == nullptr) {
		return;
	}
	auto const found = warheads.find(warhead);
	if (found == warheads.end() || found->second == 0) {
		return;
	}
	TechnoClass * const killer = Killer(attacker);
	if ((found->second & EscapeOccupant) != 0 && building->Occupants.Count > 0) {
		for (int i = building->Occupants.Count - 1; i >= 0; --i) {
			building->Occupants.Items[i]->RegisterDestruction(killer); // slot 56
		}
		building->KillOccupants(nullptr); // each UnInit, the list emptied
	}
	if ((found->second & EscapePassenger) != 0) {
		building->KillPassengers(killer);
	}
	dying.push_back(Dying{building, found->second});
}

void End_Dying(BuildingClass const * building)
{
	if (!dying.empty() && dying.back().Techno == building) {
		dying.pop_back();
	}
}

bool Crew_Prevented(TechnoClass const * techno)
{
	for (Dying const & one : dying) {
		if (one.Techno == techno && (one.Kinds & EscapeCrew) != 0) {
			return true;
		}
	}
	return false;
}

void Reset_Escape()
{
	warheads.clear();
	dying.clear();
}

} // namespace Delta6
} // namespace Library
