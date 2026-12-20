// Library Delta 6 (Phobos 0.5): buildings in the type selection and in
// waypoint mode; delta6.h.
//
// - [General] BuildingTypeSelectable= (no): the select-by-type key pressed
//   after a selection, and the command bar's button (Game::TypeSelect,
//   through IsOfNamedTypes), take every building of a selected type, not
//   only those gamemd selects like a unit (a deployed vehicle, or one
//   that undeploys). The page: "forcibly disabled" without Ares; here
//   with a Gamma (Ares) series chosen beside the Delta one only. A
//   building still passes TechnoClass's own tests (not a slave, not
//   deactivated, not linked to a bunker, the NPatch ones).
// - [General] BuildingWaypoints= (no): buildings may be given waypoints
//   (TechnoClass::CanUseWaypoint, which planning mode asks of each
//   selected techno). The page says no more; what a building does with
//   its path is gamemd's (modelled).

#include "library/delta6.h"

#include "building/buildingclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "techno/technoclass.h"

namespace Library {
namespace Delta6 {

namespace {

bool typeSelectable = false; // [General] BuildingTypeSelectable=
bool waypoints = false;      // [General] BuildingWaypoints=

} // namespace

void Read_Select_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	typeSelectable = ini->ReadBool("General", "BuildingTypeSelectable", typeSelectable);
	waypoints = ini->ReadBool("General", "BuildingWaypoints", waypoints);
}

bool Type_Selects_Building(TechnoClass const * techno)
{
	if (!In_Series() || !typeSelectable || Gamma_Series() == 0 || techno == nullptr
		|| techno->WhatAmI() != AbstractType::Building) {
		return false;
	}
	// TechnoClass's own answer, not BuildingClass's (a deployed vehicle
	// only).
	return techno->TechnoClass::CanBeSelectedNow();
}

bool Building_Waypoints(TechnoClass const * techno)
{
	return In_Series() && waypoints && techno != nullptr && techno->WhatAmI() == AbstractType::Building;
}

void Reset_Select()
{
	typeSelectable = false;
	waypoints = false;
}

} // namespace Delta6
} // namespace Library
