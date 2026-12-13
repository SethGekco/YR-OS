#include "library/beta2.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "anim/animclass.h"
#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "library/beta1.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "runtime/vectorclass.h"
#include "types/technotypeclass.h"

#include <cstring>

// Not game functions: library Beta 2's new factories
// (NPatch_Docs_Using_a_new_factory_type.htm); beta2.h.

namespace Library {
namespace Beta2 {

namespace {

// A building type's ChronoBay=, DropPodBay=, ParaDropBay=, ParaDropPlane=
// and WholeBib=, by its ID.
struct BayKeys
{
	char ID[0x18 + 1];
	bool Chrono;
	bool DropPod;
	bool ParaDrop;
	int Plane; // an AircraftTypeClass index, -1 none
	bool WholeBib;
};
DynamicVectorClass<BayKeys *> Bays;

BayKeys * Keys_Of(char const * id)
{
	for (int index = 0; index < Bays.Count; ++index) {
		if (std::strcmp(Bays.Items[index]->ID, id) == 0) {
			return Bays.Items[index];
		}
	}
	return nullptr;
}

bool Is_Zero(CellStruct const & cell)
{
	return cell.X == 0 && cell.Y == 0;
}

CoordStruct Centre(CellStruct const & cell)
{
	return CoordStruct{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
}

CellStruct Cell_Of(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

// The product sent on from where it arrived as gamemd sends one out of a
// building that is no war factory (BuildingClass::KickOutUnit): to the
// exit cell; a computer's then guards the area of the place its house
// sends it.
void Send_On(BuildingClass * building, TechnoClass * techno, CellStruct const & exit)
{
	techno->QueueMission(Mission::Move, false);
	techno->SetDestination(MapClass::Instance.GetCellAt(exit), true);
	if (!building->Owner->IsControlledByHuman()) {
		techno->QueueMission(Mission::Area_Guard, false);
		CellStruct where;
		building->Owner->WhereToGo(&where, techno);
		bool const go = !Is_Zero(where) && building->Type->Factory != AbstractType::None;
		techno->SetArchiveTarget(go ? MapClass::Instance.GetCellAt(where) : nullptr);
	}
}

int Chrono_Bay(BuildingClass * building, TechnoClass * techno)
{
	CellStruct exit;
	building->FindExitCell(&exit, techno, CellStruct{0, 0});
	if (Is_Zero(exit)) {
		return 0;
	}
	// "When unit is ready, it chronoshifted to factory building",
	// "Initial position is specified by ExitCoord=": where gamemd puts a
	// war factory's product (BuildingClass::GetExitCoords), with the
	// rules' WarpIn animation and ChronoInSound there.
	CoordStruct at;
	building->GetExitCoords(&at, 0);
	++Unsorted::ScenarioInit;
	bool const placed = techno->Unlimbo(at, static_cast<DirType>(0x40));
	--Unsorted::ScenarioInit;
	if (!placed) {
		return 0;
	}
	if (RulesClass::Instance->WarpIn != nullptr) {
		GameNew<AnimClass>(RulesClass::Instance->WarpIn, at, 0, 1, 0x600u, 0, false);
	}
	VocClass::PlayAt(RulesClass::Instance->ChronoInSound, at);
	Send_On(building, techno, exit);
	return 2;
}

int Drop_Pod_Bay(BuildingClass * building, TechnoClass * techno)
{
	CellStruct exit;
	building->FindExitCell(&exit, techno, CellStruct{0, 0});
	if (Is_Zero(exit)) {
		return 0;
	}
	// "When unit is ready, it dropped to factory building by droppod":
	// gamemd's drop pod (Beta 1's), onto the building's exit cell.
	// Modelled: the pod lands where the product can stand (gamemd's pod
	// blows up on landing without room, as on the foundation ExitCoord=
	// points into; the help's WholeBib=true, not described, may be what
	// makes room there).
	Beta1::Ride_Down(static_cast<FootClass *>(techno), exit);
	return 2;
}

int Para_Drop_Bay(BuildingClass * building, TechnoClass * techno, int planeType)
{
	// "it dropped from plane (like paradrop SW)": the plane as gamemd
	// sends a paradrop's (Reinforcements::Create_Paradrop), from the
	// house's edge, the product aboard, its target the building's cell
	// ("unit will be dropped near building": within [General]
	// ParadropRadius, as gamemd's paradrop drops).
	HouseClass * const house = building->Owner;
	AircraftTypeClass * const type = AircraftTypeClass::Array.Items[planeType];
	++Unsorted::ScenarioInit;
	TechnoClass * const plane = static_cast<TechnoClass *>(type->CreateObject(house));
	--Unsorted::ScenarioInit;
	if (plane == nullptr) {
		return 0;
	}
	plane->Spawned = true;
	int side = house->StartingEdge;
	if (side < 0 || side > 3) {
		side = house->GetEdge();
	}
	CellStruct const none{0, 0};
	CellStruct buffer;
	CellStruct const edge = *MapClass::Instance.PickCellOnEdge(&buffer, side, none, none, 4, true, MovementZone::Normal);
	CoordStruct here;
	CellClass * const target = MapClass::Instance.GetCellAt(Cell_Of(*building->GetCoords(&here)));
	plane->QueueMission(Mission::ParadropApproach, false);
	plane->SetTarget(target);
	++Unsorted::ScenarioInit;
	bool const flying = plane->Unlimbo(Centre(edge), static_cast<DirType>(0));
	--Unsorted::ScenarioInit;
	if (!flying || plane->WhatAmI() != AbstractType::Aircraft) {
		delete plane;
		return 0;
	}
	AircraftClass * const aircraft = static_cast<AircraftClass *>(plane);
	aircraft->HasPassengers = true;
	aircraft->Passengers.AddPassenger(static_cast<FootClass *>(techno));
	plane->NextMission();
	return 2;
}

} // namespace

void Read_Bay_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	char const * const section = type->ID;
	char value[0x20];
	bool const chrono = ini->ReadString(section, "ChronoBay", "", value, sizeof(value)) != 0;
	bool const pod = ini->ReadString(section, "DropPodBay", "", value, sizeof(value)) != 0;
	bool const para = ini->ReadString(section, "ParaDropBay", "", value, sizeof(value)) != 0;
	bool const plane = ini->ReadString(section, "ParaDropPlane", "", value, sizeof(value)) != 0;
	bool const bib = ini->ReadString(section, "WholeBib", "", value, sizeof(value)) != 0;
	if (!chrono && !pod && !para && !plane && !bib) {
		return;
	}
	BayKeys * keys = Keys_Of(section);
	if (keys == nullptr) {
		keys = new BayKeys;
		std::memset(keys->ID, 0, sizeof(keys->ID));
		std::strncpy(keys->ID, section, sizeof(keys->ID) - 1);
		keys->Chrono = false;
		keys->DropPod = false;
		keys->ParaDrop = false;
		keys->Plane = -1;
		keys->WholeBib = false;
		Bays.AddItem(keys);
	}
	keys->Chrono = ini->ReadBool(section, "ChronoBay", keys->Chrono);
	keys->DropPod = ini->ReadBool(section, "DropPodBay", keys->DropPod);
	keys->ParaDrop = ini->ReadBool(section, "ParaDropBay", keys->ParaDrop);
	keys->WholeBib = ini->ReadBool(section, "WholeBib", keys->WholeBib);
	if (plane) {
		// "Supported only Aircraft types": another name gives none.
		ini->ReadString(section, "ParaDropPlane", "", value, sizeof(value));
		keys->Plane = AircraftTypeClass::FindIndex(value);
	}
}

int Bay_Kind(TechnoTypeClass const * type, int * plane)
{
	if (!In_Series() || type == nullptr || Bays.Count == 0) {
		return 0;
	}
	BayKeys const * const keys = Keys_Of(type->ID);
	if (keys == nullptr) {
		return 0;
	}
	if (plane != nullptr) {
		*plane = keys->Plane;
	}
	// One kind a building: the help's order.
	if (keys->Chrono) {
		return 1;
	}
	if (keys->DropPod) {
		return 2;
	}
	if (keys->ParaDrop && keys->Plane != -1) {
		return 3;
	}
	return 0;
}

int Kick_Out_Bay(BuildingClass * building, TechnoClass * techno)
{
	if (building == nullptr || techno == nullptr || building->Type->WeaponsFactory) {
		return -1;
	}
	AbstractType const what = techno->WhatAmI();
	if (what != AbstractType::Unit && what != AbstractType::Infantry) {
		return -1;
	}
	int plane = -1;
	switch (Bay_Kind(building->Type, &plane)) {
	case 1:
		return Chrono_Bay(building, techno);
	case 2:
		return Drop_Pod_Bay(building, techno);
	case 3:
		return Para_Drop_Bay(building, techno, plane);
	default:
		return -1;
	}
}

void Reset_Bays()
{
	for (int index = 0; index < Bays.Count; ++index) {
		delete Bays.Items[index];
	}
	Bays.Clear();
}

} // namespace Beta2
} // namespace Library
