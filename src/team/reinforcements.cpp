#include "team/reinforcements.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "library/alpha4.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "platform/com.h"
#include "radar/radareventclass.h"
#include "rules/rulesclass.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "saveload/classids.h"
#include "scenario/scenarioclass.h"
#include "team/scripttypeclass.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "types/technotypeclass.h"

namespace Reinforcements {

namespace {

// The zero cell the reinforcements compare with (the CellStruct at
// 0xB04C38, set by its static initializer 0x65D860 and never written).
CellStruct ZeroCell()
{
	return CellStruct{InitialValues::g_b04c38, InitialValues::g_b04c3a};
}

// X, then Y, as the executable compares.
bool Same(CellStruct const & a, CellStruct const & b)
{
	return a.X == b.X && a.Y == b.Y;
}

FootClass * Next(FootClass const * object)
{
	return static_cast<FootClass *>(object->NextObject); // +0x30
}

// Takes the head off a chain: its NextObject cleared, the rest answered.
FootClass * Detach(FootClass * object)
{
	FootClass * const rest = Next(object);
	object->NextObject = nullptr;
	return rest;
}

// The cell one step `facing` (taken & 7) from `cell` (16-bit sums).
CellStruct Step(CellStruct const & cell, int facing)
{
	CellStruct const & offset = Unsorted::AdjacentCell[facing & 7]; // 0x89F688
	return CellStruct{static_cast<short>(cell.X + offset.X), static_cast<short>(cell.Y + offset.Y)};
}

// A cell's centre, at height 0.
CoordStruct Centre(CellStruct const & cell)
{
	return CoordStruct{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
}

// A locomotor's IPiggyback, or null (the executable's smart-pointer
// assignment: QueryInterface, 0x819088, through 0x45A050, the pointer's
// operator->; a failure stores null).
IPiggyback * PiggybackOf(ILocomotion * locomotor)
{
	if (locomotor == nullptr) {
		return nullptr;
	}
	void * found = nullptr;
	long const result = locomotor->QueryInterface(LocomotionClass::IID_IPiggyback, &found); // slot 0
	// The original raises a COM error (0x7DC720) for a failure other than
	// E_NOINTERFACE (0x80004002); no locomotor of the game fails so.
	return static_cast<int>(result) < 0 ? nullptr : static_cast<IPiggyback *>(found);
}

// A type without a script is given one, and an empty script a Guard
// action (of 50 at most). False only when the script could not be made
// (out of memory: the original reads through the null pointer).
bool EnsureScript(TeamTypeClass * type)
{
	ScriptTypeClass * script = type->ScriptType; // +0xE0
	if (script != nullptr && script->ActionsCount != 0) { // +0xA0
		return true;
	}
	if (script == nullptr) {
		type->ScriptType = GameNew<ScriptTypeClass>(nullptr); // operator new(0x234), 0x6916B0
	}
	script = type->ScriptType;
	if (script == nullptr) {
		return false;
	}
	if (script->ActionsCount < 50) {
		ScriptActionNode & action = script->ScriptActions[script->ActionsCount]; // +0xA4
		action.Action = 5;   // Guard
		action.Argument = 0;
		++script->ActionsCount;
	}
	return true;
}

// The team type's house noted as the last radar event's place when it is
// allied with the player.
void NoteArrival(TeamTypeClass * type, CellStruct const & cell)
{
	if (type->GetHouse() != nullptr // 0x6F2070
		&& type->GetHouse()->IsAlliedWith(HouseClass::CurrentPlayer)) { // 0xA83D4C; 0x4F9A50
		RadarEventClass::NoteLastEventCell(cell); // 0x660B80
	}
}

} // namespace

// gamemd 0x65DD30 Reinforcements::CreateGroup(TeamTypeClass *) (?)
FootClass * CreateGroup(TeamTypeClass * type)
{
	TeamClass * const team = GameNew<TeamClass>(type, type->GetHouse(), 0); // operator new(0xA0), 0x6E8A90; 0x6F2070
	if constexpr (Fixes::Enabled) {
		// FIX ReinforceGroupNoTeam: the executable goes on with the null
		// team operator new could not make and reads through it further
		// on (a fault); this makes nothing then.
		if (team == nullptr) {
			return nullptr;
		}
	}
	if (team != nullptr) { // the two stores are skipped for a null team
		team->IsForcedActive = true;   // +0x77
		team->IsUnderStrength = false; // +0x7A
	}

	ScriptTypeClass const * const script = type->ScriptType; // +0xE0
	bool unloads = false;
	for (int i = 0; i < script->ActionsCount; ++i) { // +0xA0
		if (script->ScriptActions[i].Action == 8) { // +0xA4
			unloads = true;
			break;
		}
	}
	bool const carriedByAir = team->HasCarryingAircraftType(); // 0x6EF470
	bool anyNaval = false;
	for (int i = 0; i < type->TaskForce->CountEntries; ++i) { // +0xE4; +0x9C
		if (type->TaskForce->Entries[i].Type->Naval) { // +0xA8; +0xCCE
			anyNaval = true;
			break;
		}
	}

	FootClass * transports = nullptr;
	FootClass * others = nullptr;
	for (int entry = 0; entry < type->TaskForce->CountEntries; ++entry) {
		TechnoTypeClass * const objectType = type->TaskForce->Entries[entry].Type;
		// The amount is read again for each object.
		for (int made = 0; made < type->TaskForce->Entries[entry].Amount; ++made) { // +0xA4
			++Unsorted::ScenarioInit; // 0xA8E7AC
			FootClass * const object = static_cast<FootClass *>(objectType->CreateObject(team->Owner)); // slot 35; +0x2C
			--Unsorted::ScenarioInit;
			if (object == nullptr) {
				continue;
			}
			if (objectType->Storage > 0 && type->Full) { // +0x800; +0xA5
				// fild, then fstp to a float (chopped).
				object->Tiberium.AddAmount(FPU::Chop_To_Float(static_cast<double>(objectType->Storage)), 0); // +0x33C; 0x6C9690
			}
			// LIBRARY Delta6 (Phobos 0.5's fix): no promotion for a type
			// that is not Trainable=.
			bool const promote = !(Library::Points && Library::Delta6::In_Series() && !objectType->Trainable);
			switch (type->VeteranLevel) { // +0xA0
			case 0:
				object->Veterancy.SetRookie(true); // +0x150; 0x750060
				break;
			case 2:
				if (promote) {
					object->Veterancy.SetVeteran(true); // 0x750090
				}
				break;
			case 3:
				if (promote) {
					object->Veterancy.SetElite(true); // 0x7500B0
				}
				break;
			default:
				break;
			}
			++Unsorted::ScenarioInit;
			team->AddMember(object, false); // 0x6EA500
			--Unsorted::ScenarioInit;
			object->IsInitiated = true; // +0x689

			bool transport = false;
			if (objectType->Passengers > 0 && type->Full) { // +0x5E0
				AbstractType const carrier = carriedByAir ? AbstractType::Aircraft : AbstractType::Unit;
				if (object->WhatAmI() == carrier) { // slot 11
					transport = objectType->Naval || !anyNaval;
				}
			}
			if (transport) {
				object->NextObject = transports;
				transports = object;
			} else {
				object->NextObject = others;
				others = object;
			}
		}
	}

	if (transports == nullptr) {
		if (others != nullptr) {
			return others;
		}
		delete team; // slot 8
		return nullptr;
	}
	if (others != nullptr && type->Full) {
		transports->Passengers.AddPassenger(others); // +0x114; 0x4733A0
		if constexpr (Library::Points) {
			// LIBRARY Delta4 (Phobos 0.4): as if they had boarded.
			Library::Delta4::Team_Boarded(transports);
		}
		if (unloads && transports->WhatAmI() == AbstractType::Aircraft) {
			transports->Spawned = true; // +0x3D4
		}
	}
	return transports;
}

// gamemd 0x65E010 Reinforcements::Place(TeamTypeClass *, FootClass *, CellStruct const &, bool) (?)
bool Place(TeamTypeClass * type, FootClass * objects, CellStruct const & cell, bool usable)
{
	bool const droppod = type->Droppod; // +0xB0
	bool tunnel = true;
	for (FootClass const * object = objects; object != nullptr; object = Next(object)) {
		if (!Platform_SameId(object->GetTechnoType()->Locomotor, ClassIds::TunnelLocomotion)) { // slot 33; +0x34C
			tunnel = false;
			break;
		}
	}

	CellStruct at = cell;
	int facing = 0; // a FacingType, in from the house's edge
	if (!droppod && !tunnel && !usable) {
		HouseClass const * const house = type->GetHouse(); // 0x6F2070
		int edge = house != nullptr ? house->StartingEdge : 0; // +0x1E0
		if (edge == -1) {
			edge = 0;
		}
		facing = edge * 2;
	} else {
		// The executable zeroes the `usable` argument's slot for the cell
		// to be near (the zero cell: one picked by the frame number).
		CellStruct const anywhere{0, 0};
		CellStruct found;
		at = *MapClass::Instance.NearByLocation(found, at, objects->GetTechnoType()->SpeedType, -1, // 0x56DC20; +0x67C
			MovementZone::Normal, false, 1, 1, false, false, false, true, anywhere, false, false);
	}

	CellStruct const none = ZeroCell();
	FootClass * object = objects;
	FootClass * rest = Detach(object);
	bool placed = false;
	if (Same(at, none)) {
		delete object; // slot 8
		while (rest != nullptr) {
			FootClass * const doomed = rest;
			rest = Detach(doomed);
			delete doomed;
		}
		return false;
	}

	// Quirk kept: once the cell becomes the zero cell, the object taken off
	// the chain for it is neither placed nor deleted.
	while (!Same(at, none) && object != nullptr) {
		unsigned short raw = static_cast<unsigned short>(facing << 13);
		if (object->WhatAmI() == AbstractType::Aircraft) { // slot 11
			// An aircraft faces the other way.
			raw = static_cast<unsigned short>(((facing << 13) - 0x6001) & 0xFFFFE000);
		}
		DirType const dir = static_cast<DirType>((((raw >> 7) + 1) >> 1) & 0xFF);
		++Unsorted::ScenarioInit;
		bool ok;
		if (droppod) {
			object->SetLocation(Centre(at)); // slot 109
			object->SetDestination(MapClass::Instance.GetCellAt(at), true); // slot 288; 0x5657A0
			// The original raises a COM error (0x7DC720 with E_POINTER)
			// for a foot without a locomotor; here it is not told to move.
			if (object->Locomotor != nullptr) { // +0x674
				object->Locomotor->Move_To(Centre(at)); // ILocomotion slot 17
			}
			object->UpdateSight(false, false, false, nullptr, 0); // slot 290
			CoordStruct around = object->Location; // +0x9C
			MapClass::Instance.RevealArea3(&around, 0, object->LastSightRange + 3, false); // 0x567DA0; +0x260
			ok = true;
		} else if (tunnel) {
			// Under the cell, 400 leptons down.
			CoordStruct below;
			MapClass::Instance.GetCellAt(at)->GetCellCoords(&below); // 0x480A30
			below.Z -= 400;
			ok = object->Unlimbo(below, dir); // slot 54
			if (ok) {
				int const z = object->GetZ(); // slot 116
				CoordStruct down = object->Location;
				down.Z += -256 - z;
				object->SetLocation(down);
				object->SetDestination(MapClass::Instance.GetCellAt(at), true);
				object->SetSpeedPercentage(1.0); // slot 337
				if (object->Locomotor != nullptr) { // COM error in the original, as above
					object->Locomotor->Move_To(Centre(at));
				}
			}
		} else {
			CoordStruct where;
			ok = object->Unlimbo(*MapClass::Instance.GetCellAt(at)->GetCellCoords(&where), dir);
		}

		if (ok) {
			placed = true;
			if (object->WhatAmI() != AbstractType::Aircraft) {
				object->QueueMission(Mission::Guard, false); // slot 122
				object->NextMission();                       // slot 123
			}
			if (droppod) {
				// The next pod lands on the first neighbour on the map.
				int step = 0;
				for (; step < 8; ++step) {
					CellStruct const next = Step(at, step);
					if (MapClass::Instance.CoordinatesLegal(next)) { // 0x568300
						at = next;
						break;
					}
				}
				if (step >= 8) {
					at = none;
				}
			}
		} else {
			// Another cell: a neighbour, but (quirk kept) only one that
			// fails CoordinatesLegal, and free for the object.
			int step = 0;
			CellStruct next{};
			for (; step < 8; ++step) {
				next = Step(at, step);
				if (MapClass::Instance.CoordinatesLegal(next)) {
					continue;
				}
				if (object->IsCellOccupied(MapClass::Instance.GetCellAt(next), static_cast<FacingType>(step), -1,
						nullptr, true) == 0) { // slot 107
					break;
				}
			}
			if (step < 8) {
				at = next;
				if (!Same(at, none)) {
					// The same object again, on that cell.
					--Unsorted::ScenarioInit;
					continue;
				}
			} else {
				at = none;
			}
			delete object; // slot 8
		}

		--Unsorted::ScenarioInit;
		object = rest;
		if (object != nullptr) {
			rest = Detach(object);
		}
	}

	while (rest != nullptr) {
		FootClass * const doomed = rest;
		rest = Detach(doomed);
		delete doomed; // slot 8
	}
	return placed;
}

// gamemd 0x65D8E0 Reinforcements::Send(TeamTypeClass *, int) (?)
bool Send(TeamTypeClass * type, int waypoint)
{
	if (type == nullptr || type->TaskForce->CountEntries == 0) { // +0xE4; +0x9C
		return false;
	}
	if (!EnsureScript(type)) {
		return false;
	}
	bool const droppod = type->Droppod; // +0xB0
	FootClass * const objects = CreateGroup(type); // 0x65DD30
	// The team's IsTransient is cleared before the objects are looked at,
	// through a null pointer when none was made (or the first was not
	// taken into the team), as in the original.
	if constexpr (Fixes::Enabled) {
		// FIX ReinforceSendNoGroup: the executable clears the team's
		// IsTransient through the first object before it tests for one,
		// and through its team unchecked (a fault when none was made or
		// the first was not taken into the team); this tests both first.
		if (objects == nullptr) {
			return false;
		}
		if (objects->Team != nullptr) { // +0x5D4
			objects->Team->IsTransient = false; // +0x74
		}
	} else {
		objects->Team->IsTransient = false; // +0x5D4, +0x74: unchecked
		if (objects == nullptr) {
			return false;
		}
	}

	bool const atWaypoint = waypoint != -1;
	CellStruct where;
	if (atWaypoint) {
		ScenarioClass::Instance->GetWaypointCoords(&where, waypoint); // 0xA8B230; 0x68BCC0
	} else {
		type->GetWaypoint(&where); // 0x6F18A0
	}
	CellStruct const none = ZeroCell();

	// Infantry only, by land: into a building at the waypoint.
	if (!droppod && !Same(where, none)) {
		bool infantry = true;
		for (FootClass const * object = objects; object != nullptr; object = Next(object)) {
			if (object->WhatAmI() != AbstractType::Infantry) { // slot 11
				infantry = false;
				break;
			}
		}
		if (infantry) {
			CellClass * const centre = MapClass::Instance.GetCellAt(where); // 0x5657A0
			BuildingClass * shelter = nullptr;
			for (int facing = -1; facing < 8; ++facing) {
				CellClass * const cell = facing == -1 ? centre : centre->GetNeighbourCell(static_cast<FacingType>(facing)); // 0x481810
				BuildingClass * const building = static_cast<BuildingClass *>(cell->GetBuilding()); // 0x47C520
				if (building != nullptr && building->Health > 0 && building->HasFreeOutsideCell()) { // +0x6C; 0x459CA0
					shelter = building;
				}
			}
			if (shelter != nullptr) {
				int count = 0;
				FootClass * object = objects;
				do {
					FootClass * const next = Detach(object);
					int const kind = static_cast<int>(shelter->WhatAmI()); // slot 11
					if (kind >= 1 && kind <= 2) {
						// A unit or an aircraft (not for a building): aboard,
						// then unloaded.
						shelter->Passengers.AddPassenger(object); // +0x114; 0x4733A0
						object->Undiscover();                     // slot 71
						shelter->QueueMission(Mission::Unload, false); // slot 122
						++count;
					} else if (kind == static_cast<int>(AbstractType::Building)
						&& shelter->KickOutUnit(object, where) == 2) { // slot 64; 2: succeeded
						shelter->SendToFirstLink(RadioCommand::NotifyUnlink); // slot 157
						++count;
					} else {
						delete object; // slot 8
					}
					object = next;
				} while (object != nullptr);
				return count != 0;
			}
		}
	}

	bool const usable = atWaypoint && MapClass::Instance.IsWithinUsableArea(where, true); // 0x578460
	if (!droppod) {
		if (!Place(type, objects, where, usable)) { // 0x65E010
			return true;
		}
		NoteArrival(type, where);
		return true;
	}

	// By drop pod: a PDPLANE (0x839708) from the edge.
	// LIBRARY Gamma9 ParaDrop.Aircraft= (Ares 0.D): the country's or the
	// side's plane for a map action's team too.
	int const index = Library::Points
		? Library::Gamma9::Team_Drop_Plane(objects->Owner, AircraftTypeClass::FindIndex("PDPLANE"))
		: AircraftTypeClass::FindIndex("PDPLANE"); // 0x41CAA0
	if (index == -1) {
		// The original reads the type before the list (memory-unsafe);
		// here no plane is made, as when the plane cannot be made.
		return true;
	}
	++Unsorted::ScenarioInit;
	AircraftClass * const plane = static_cast<AircraftClass *>(
		AircraftTypeClass::Array.Items[index]->CreateObject(objects->Owner)); // 0xA8B21C; slot 35; +0x21C
	--Unsorted::ScenarioInit;
	if (plane == nullptr) {
		// Quirk kept: the objects stay made, off the map.
		return true;
	}
	plane->Spawned = true; // +0x3D4
	CellStruct edge;
	if (type->UseTransportOrigin) { // +0xB1
		type->GetTransportWaypoint(&edge); // 0x6F18E0
	} else {
		HouseClass const * const house = objects->Owner;
		int side = house->StartingEdge; // +0x1E0
		if (side < 0 || side > 3) {
			side = house->GetEdge(); // 0x50DA80
		}
		MapClass::Instance.PickCellOnEdge(&edge, side, none, none, 4, true, MovementZone::Normal); // 0x4AA440
	}
	plane->QueueMission(Mission::ParadropApproach, false); // slot 122
	plane->SetDestination(nullptr, true);                  // slot 288
	plane->SetTarget(MapClass::Instance.GetCellAt(where)); // slot 242
	++Unsorted::ScenarioInit;
	bool const flying = plane->Unlimbo(Centre(edge), static_cast<DirType>(0)); // 0x41C230; slot 54
	--Unsorted::ScenarioInit;
	if (!flying) {
		// Quirk kept: the objects stay made, off the map.
		delete plane; // slot 8
		return true;
	}
	plane->HasPassengers = true; // +0x6C9
	plane->Passengers.AddPassenger(objects); // +0x114; 0x4733A0
	plane->NextMission();                    // slot 123
	NoteArrival(type, where);
	return true;
}

// gamemd 0x65EC30 Reinforcements::ChronoIn(TeamTypeClass *, int) (?)
// (The pseudocode is degraded: the flags and the coordinates live in
// registers it lost; read from the disassembly.)
bool ChronoIn(TeamTypeClass * type, int waypoint)
{
	if (type == nullptr || type->TaskForce->CountEntries == 0) { // +0xE4; +0x9C
		return false;
	}
	if (!EnsureScript(type)) { // the same block as Send's
		return false;
	}
	FootClass * object = CreateGroup(type); // 0x65DD30
	// The team's IsTransient is cleared before the objects are looked at
	// (through null when none was made, or the first was not taken into
	// the team), as in the original.
	if constexpr (Fixes::Enabled) {
		// FIX ReinforceChronoNoGroup: the executable clears the team's
		// IsTransient through the first object before it tests for one,
		// and through its team unchecked (a fault when none was made or
		// the first was not taken into the team); this tests both first.
		if (object == nullptr) {
			return false;
		}
		if (object->Team != nullptr) { // +0x5D4
			object->Team->IsTransient = false; // +0x74
		}
	} else {
		object->Team->IsTransient = false; // +0x5D4, +0x74: unchecked
		if (object == nullptr) {
			return false;
		}
	}
	CellStruct where;
	type->GetWaypoint(&where); // 0x6F18A0
	if (waypoint != -1) {
		ScenarioClass::Instance->GetWaypointCoords(&where, waypoint); // 0xA8B230; 0x68BCC0
	}

	// The coordinates "none" (0xB04C58, set by its static initializer
	// 0x65D870 and never written).
	CoordStruct const none{InitialValues::g_b04c58, InitialValues::g_b04c5c, InitialValues::g_b04c60};
	FootClass * rest = Detach(object);
	FootClass * arrived = nullptr; // chained through NextObject, the last first
	do {
		bool const isUnit = object->WhatAmI() == AbstractType::Unit;         // slot 11
		bool const isAircraft = object->WhatAmI() == AbstractType::Aircraft;
		CoordStruct coords;
		MapClass::Instance.GetCellAt(where)->GetCoords(&coords); // 0x5657A0; slot 18
		if (!isAircraft) {
			if (!isUnit) {
				// Quirk kept: anything but a vehicle or an aircraft is spread
				// over the cells around by the bits of its Ammo (X -2..+1,
				// Y -1..+2 cells)...
				coords.X += ((object->Ammo & 3) - 2) * 256;     // +0x2FC
				coords.Y += ((object->Ammo & 0xC) - 4) * 64;
			}
			// ...and it and a vehicle lose one Ammo.
			--object->Ammo;
		}
		// The free place nearest the cell under those coordinates; asked
		// again from the cell found while it answers "none" (255 times at
		// most). An aircraft asks as Track (speed type 1). Infantry takes
		// a free spot of the cell.
		CellClass * cell = MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y}); // 0x565730
		CoordStruct found = none;
		for (int tries = 0; found.X == none.X && found.Y == none.Y && found.Z == none.Z && tries < 255; ++tries) {
			CellStruct const anywhere{0, 0};
			CoordStruct centre;
			cell->GetCoords(&centre); // slot 18
			// (Signed division by 256, toward zero.)
			CellStruct const here{static_cast<short>(centre.X / 256), static_cast<short>(centre.Y / 256)};
			int const speedType = isAircraft ? 1 : object->GetTechnoType()->SpeedType; // slot 33; +0x67C
			CellStruct near;
			MapClass::Instance.NearByLocation(near, here, speedType, -1, MovementZone::Normal, false, 1, 1, false, false,
				false, true, anywhere, false, false); // 0x56DC20
			cell = MapClass::Instance.GetCellAt(near); // 0x5657A0
			if (!isUnit && !isAircraft) {
				CoordStruct middle;
				cell->FindInfantrySubposition(&found, *cell->GetCoords(&middle), false, false, false); // 0x481180
			} else {
				cell->GetCoords(&found);
			}
		}
		// Quirk kept: the height is the waypoint cell's, not the place's.
		CoordStruct const at{found.X, found.Y, coords.Z};

		++Unsorted::ScenarioInit; // 0xA8E7AC
		bool const ok = object->Unlimbo(at, static_cast<DirType>(0)); // slot 54
		--Unsorted::ScenarioInit;
		if (!ok) {
			delete object; // slot 8
			object = rest;
			if (object != nullptr) {
				rest = Detach(object);
			}
			continue;
		}

		// A Teleport locomotor (CLSCTX 7) rides on the object's own
		// (IPiggyback). Quirk kept: the own locomotor's IPiggyback is asked
		// for first and let go again for the teleporter's; only reference
		// counts move.
		IPiggyback * const own = PiggybackOf(object->Locomotor); // +0x674
		ILocomotion * teleport = nullptr;
		long const made = LocomotionClass::CreateInstance(&teleport, &ClassIds::TeleportLocomotion, nullptr, 7); // 0x41C250
		// FIX ChronoInNoTeleporter: the executable raises a COM error
		// (0x7DC720) for a failed creation other than E_NOINTERFACE and, with
		// E_POINTER, without a teleporter, ending the reinforcement there;
		// this counts a missing teleporter as one without IPiggyback, which
		// the executable lets through: the object keeps its own locomotor.
		// The game registers the teleporter, so neither happens there.
		if constexpr (!Fixes::Enabled) {
			if (made < 0 && made != static_cast<long>(0x80004002u)) { // E_NOINTERFACE passes
				ComSupport::Issue_Error(made);
			}
			if (teleport == nullptr) {
				ComSupport::Issue_Error(ComSupport::PointerError); // at Link_To_Object
			}
		}
		IPiggyback * piggy = nullptr;
		if (teleport != nullptr) {
			teleport->Link_To_Object(static_cast<ObjectClass *>(object)); // ILocomotion slot 3
			piggy = PiggybackOf(teleport);
		}
		if (own != nullptr) {
			own->Release(); // slot 2
		}
		if (piggy != nullptr) {
			piggy->Begin_Piggyback(object->Locomotor); // IPiggyback slot 3, the own locomotor
			ILocomotion * const old = object->Locomotor;
			if (old != teleport) {
				object->Locomotor = teleport;
				teleport->AddRef();
				if (old != nullptr) {
					old->Release();
				}
			}
		}
		object->ChronoDestCoords = at; // +0x288
		// A COM error, E_POINTER (0x7DC720), without a locomotor, as in
		// the original.
		if constexpr (Fixes::Enabled) {
			// FIX ChronoInNoLocomotor: the executable raises a COM error
			// (E_POINTER) for an object left without a locomotor (one
			// whose type names no locomotor that can be made); this does
			// not tell it to move.
			if (object->Locomotor != nullptr) {
				object->Locomotor->Move_To(at); // ILocomotion slot 17
			}
		} else {
			if (object->Locomotor == nullptr) {
				ComSupport::Issue_Error(ComSupport::PointerError); // 0x80004003
			}
			object->Locomotor->Move_To(at); // ILocomotion slot 17
		}
		object->WarpingOut = true; // +0x271
		object->NextObject = arrived;
		arrived = object;
		object->ChronoLockRemaining = RulesClass::Instance->ChronoReinfDelay; // +0x284; 0x8871E0, +0xBF0
		object = rest;
		if (object != nullptr) {
			rest = Detach(object);
		}
		if (teleport != nullptr) {
			teleport->Release();
		}
		if (piggy != nullptr) {
			piggy->Release();
		}
	} while (object != nullptr);

	// Each that came in: off its cells, the teleporter's state 3 to start
	// from (TeleportLocomotionClass::Process takes it), on to its next
	// mission. The chain's head is detached before it is tested (a read
	// and a write through null when none came in), as in the original.
	if constexpr (Fixes::Enabled) {
		// FIX ChronoInNoneArrived: the executable detaches the head of the
		// chain of arrivals before it tests it (through null when every
		// object failed to come in, a fault); this has nothing to do then.
		if (arrived == nullptr) {
			NoteArrival(type, where);
			return true;
		}
	}
	FootClass * next = Detach(arrived); // through null when none came in
	if (arrived != nullptr) {
		for (;;) {
			arrived->Mark(MarkType::Up);  // slot 73
			arrived->unknown_280 = 3;     // +0x280
			arrived->NextMission();       // slot 123
			if (next == nullptr) {
				break;
			}
			arrived = next;
			next = Detach(arrived);
		}
	}
	NoteArrival(type, where);
	return true;
}

} // namespace Reinforcements

#include "airstrike/airstrikeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"

// gamemd 0x65E850 Reinforcements::Create_Air_Reinforcement(HouseClass *, int, int, Mission, AbstractClass *, AbstractClass *, int, int, AirstrikeClass *) (?)
int Reinforcements::Create_Air_Reinforcement(HouseClass * house, int aircraftType, int count, Mission mission,
	AbstractClass * target, AbstractClass * destination, int passengerType, int passengerCount,
	AirstrikeClass * airstrike)
{
	AircraftTypeClass * const type = AircraftTypeClass::Array.Items[aircraftType]; // 0xA8B21C
	int side = house->StartingEdge; // +0x1E0
	if (side < 0 || side > 3) {
		side = house->GetEdge(); // 0x50DA80
	}
	CellStruct const none = ZeroCell(); // 0xB04C38
	CellStruct buffer;
	CellStruct const edge = *MapClass::Instance.PickCellOnEdge(&buffer, side, none, none, 4, true,
		MovementZone::Normal); // 0x4AA440

	int made = 0;
	while (made < count) {
		++Unsorted::ScenarioInit; // 0xA8E7AC
		TechnoClass * const plane = static_cast<TechnoClass *>(type->CreateObject(house)); // slot 35
		--Unsorted::ScenarioInit;
		if (plane == nullptr) {
			return made;
		}
		plane->Airstrike = airstrike; // +0x294
		plane->Spawned = true;        // +0x3D4
		FootClass * const foot = (plane->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0
			? static_cast<FootClass *>(plane)
			: nullptr;
		if (airstrike != nullptr && foot != nullptr) {
			foot->NextTeamMember = airstrike->FirstObject; // +0x5D8; +0x5C
			airstrike->FirstObject = foot;
		}

		CellStruct const anywhere{0, 0};
		CellStruct near;
		CellStruct const place = *MapClass::Instance.NearByLocation(near, edge, 4, -1, MovementZone::Normal, false,
			1, 1, false, false, false, true, anywhere, false, false); // 0x56DC20

		plane->QueueMission(mission, false); // slot 122
		if (destination != nullptr) {
			plane->SetDestination(destination, true); // slot 288
		}
		if (target != nullptr) {
			plane->SetTarget(target); // slot 242
		}
		++Unsorted::ScenarioInit;
		// LIBRARY Delta4 SpawnDistanceFromTarget= (Phobos 0.4).
		bool const flying = plane->Unlimbo(
			Library::Points ? Library::Delta4::Spawn_At(type, target, destination, Centre(place)) : Centre(place),
			static_cast<DirType>(0)); // slot 54
		--Unsorted::ScenarioInit;
		if (!flying) {
			delete plane; // slot 8
			// Quirk kept: one less than the number made before it.
			return made - 1;
		}

		if (plane->WhatAmI() == AbstractType::Aircraft && passengerType != -1 && passengerCount != 0) { // slot 11
			AircraftClass * const aircraft = static_cast<AircraftClass *>(plane);
			aircraft->HasPassengers = true; // +0x6C9
			InfantryTypeClass * const passengerKind = InfantryTypeClass::Array.Items[passengerType]; // 0xA8E34C
			if (passengerKind != nullptr) {
				// The count runs down to 0 (a negative one wraps).
				unsigned left = static_cast<unsigned>(passengerCount);
				do {
					FootClass * const passenger = static_cast<FootClass *>(passengerKind->CreateObject(house)); // slot 35
					if (passenger != nullptr) {
						passenger->Limbo(); // slot 53
						aircraft->Passengers.AddPassenger(passenger); // +0x114; 0x4733A0
					}
				} while (--left != 0);
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta4 SpawnHeight= (Phobos 0.4).
			Library::Delta4::Spawn_Height(plane);
		}
		plane->NextMission(); // slot 123
		++made;
	}
	return made;
}

// gamemd 0x65E660 Reinforcements::Create_Paradrop(HouseClass *, int, int, Mission, AbstractClass *, AbstractClass *, int, int) (?)
int Reinforcements::Create_Paradrop(HouseClass * house, int aircraftType, int count, Mission mission,
	AbstractClass * target, AbstractClass * destination, int passengerType, int passengerCount)
{
	AircraftTypeClass * const type = AircraftTypeClass::Array.Items[aircraftType]; // 0xA8B21C
	int made = 0;
	while (made < count) {
		++Unsorted::ScenarioInit; // 0xA8E7AC
		TechnoClass * const plane = static_cast<TechnoClass *>(type->CreateObject(house)); // slot 35
		--Unsorted::ScenarioInit;
		if (plane == nullptr) {
			return made;
		}
		plane->Spawned = true; // +0x3D4
		int side = house->StartingEdge; // +0x1E0
		if (side < 0 || side > 3) {
			side = house->GetEdge(); // 0x50DA80
		}
		// For each plane: a cell on the edge for a Winged object (speed
		// type 4), checked, with the zero cell at 0xB04C38 as the place and
		// the fallback.
		CellStruct const none = ZeroCell(); // 0xB04C38
		CellStruct buffer;
		CellStruct const edge = *MapClass::Instance.PickCellOnEdge(&buffer, side, none, none, 4, true,
			MovementZone::Normal); // 0x4AA440
		plane->QueueMission(mission, false); // slot 122
		if (destination != nullptr) {
			plane->SetDestination(destination, true); // slot 288
		}
		if (target != nullptr) {
			plane->SetTarget(target); // slot 242
		}
		++Unsorted::ScenarioInit;
		bool const flying = plane->Unlimbo(Centre(edge), static_cast<DirType>(0)); // slot 54
		--Unsorted::ScenarioInit;
		if (!flying) {
			delete plane; // slot 8
			// Quirk kept: one less than the number made before it.
			return made - 1;
		}
		if constexpr (Library::Points) {
			// LIBRARY Alpha4 ParaDropUnits (1.07): vehicles aboard instead;
			// Gamma1 ParaDrop.Types= (Ares 0.1) the same.
			if (Library::Alpha4::Board_Units(plane, house, passengerType, passengerCount)
				|| Library::Gamma1::Board_Units(plane, house, passengerType, passengerCount)) {
				passengerType = -1;
			}
		}
		if (plane->WhatAmI() == AbstractType::Aircraft && passengerType != -1 && passengerCount != 0) { // slot 11
			AircraftClass * const aircraft = static_cast<AircraftClass *>(plane);
			aircraft->HasPassengers = true; // +0x6C9
			InfantryTypeClass * const passengerKind = InfantryTypeClass::Array.Items[passengerType]; // 0xA8E34C
			if (passengerKind != nullptr) {
				// The count runs down to 0 (a negative one wraps).
				unsigned left = static_cast<unsigned>(passengerCount);
				do {
					FootClass * const passenger = static_cast<FootClass *>(passengerKind->CreateObject(house)); // slot 35
					if (passenger != nullptr) {
						passenger->Limbo(); // slot 53
						aircraft->Passengers.AddPassenger(passenger); // +0x114; 0x4733A0
					}
				} while (--left != 0);
			}
		}
		plane->NextMission(); // slot 123
		++made;
	}
	return made;
}

// gamemd 0x65D8D0 Reinforcements::Always_False() (?)
bool Reinforcements::Always_False()
{
	return false;
}

// gamemd 0x65E650 Reinforcements::Always_False(int, int, int) (?)
bool Reinforcements::Always_False(int, int, int)
{
	return false;
}
