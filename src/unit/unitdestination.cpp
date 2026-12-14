// UnitClass::SetDestination (slot 288), wave 21b upper pass, read in the
// pseudocode and the disassembly of 0x741970 (the pseudocode loses several
// call arguments and reuses stack words; every branch below follows the
// disassembly).
#include "unit/unitclass.h"

#include "library/delta2.h"
#include "library/gamma10.h"
#include "library/library.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "saveload/classids.h"
#include "unittype/unittypeclass.h"


namespace {

// The cell of a position, each coordinate divided by 256 toward zero
// (cdq; and edx, 0xFF; add; sar 8), as 16-bit words.
CellStruct CellOf(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8),
		static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8)};
}

// NearByLocation's "nothing found", the file-static zero cell at 0xB1CFB8.
bool IsZeroCell(CellStruct const & cell)
{
	return cell.X == InitialValues::g_b1cfb8 && cell.Y == InitialValues::g_b1cfba;
}

// Is_Turn_Within (0x4D03D0, converted file-local in
// locomotion/flylocomotionclass.cpp, the middle range's): whether `turn`
// is no wider than `limit`, both raw values as signed 16 bits (a thiscall
// on `limit` in the executable). MERGE: one shared declaration.
bool TurnWithin(DirStruct const & limit, DirStruct const & turn)
{
	int const wide = static_cast<short>(limit.Raw);
	int const asked = static_cast<short>(turn.Raw);
	return (wide < 0 ? -wide : wide) >= (asked < 0 ? -asked : asked);
}

// Whether the unit's locomotor is there to be asked: the executable's
// interface holder raises E_POINTER (0x7DC720) through its operator-> for
// a missing one; under FIX UnitDestinationNoLocomotor (SetDestination) the
// step is skipped instead.
bool Have(void const * held)
{
	if constexpr (Fixes::Enabled) {
		return held != nullptr;
	}
	if (held == nullptr) {
		ComSupport::Issue_Error(ComSupport::PointerError); // 0x7DC720
	}
	return true;
}

// The class id of the locomotor in `*holder` through its IPersist
// (AssignPersist, 0x45AEA0, or 0x45A050 with the IPersist id 0x818858 and
// 0x4B4D50: the same answer), the interface released after. Without a
// locomotor or an IPersist the executable raises E_POINTER (0x7DC720);
// false under FIX UnitDestinationNoLocomotor.
bool LocomotorClassId(ILocomotion ** holder, ClassID * id)
{
	COM::IPersist * persist = nullptr;
	if (*holder != nullptr) {
		LocomotionClass::AssignPersist(&persist, holder); // 0x45AEA0
	}
	if (!Have(persist)) {
		return false;
	}
	persist->GetClassID(id); // IPersist slot 3
	persist->Release();
	return true;
}

// A locomotor's IPiggyback, or null (the executable's smart-pointer
// assignment: QueryInterface with 0x819088 through 0x45A050; a failure
// stores null). The original raises a COM error (0x7DC720) for a failure
// other than E_NOINTERFACE; no locomotor of the game fails so.
IPiggyback * PiggybackOf(ILocomotion * locomotor)
{
	if (locomotor == nullptr) {
		return nullptr;
	}
	void * found = nullptr;
	long const result = locomotor->QueryInterface(LocomotionClass::IID_IPiggyback, &found); // slot 0
	return static_cast<int>(result) < 0 ? nullptr : static_cast<IPiggyback *>(found);
}

// A ride under way ends: the holder's locomotor is released and the one
// underneath takes its place (IPiggyback slots 7, 5 and 4). `askOk`: only
// when the ride may end now (Is_Ok_To_End); the tunnel step does not ask.
// Answers whether it ended.
bool EndRide(ILocomotion ** holder, IPiggyback * piggy, bool askOk)
{
	if (piggy == nullptr || !piggy->Is_Piggybacking()) { // slot 7
		return false;
	}
	if (askOk && !piggy->Is_Ok_To_End()) { // slot 5
		return false;
	}
	if (*holder != nullptr) {
		(*holder)->Release();
	}
	*holder = nullptr;
	piggy->End_Piggyback(holder); // slot 4
	return true;
}

// A Drive locomotor is made (0x41C250, context 7), linked to `unit`, and
// carries the unit's own locomotor piggyback: it becomes the unit's
// locomotor. `piggy` (the holder of the ride ended before) takes the
// Drive's IPiggyback. With `slope`, the new locomotor takes the slope of
// the cell under the unit (ILocomotion slot 31, CellClass +0x11C).
// A failed creation raises a COM error (0x7DC720 with its HRESULT); under
// FIX UnitDestinationNoLocomotor the unit keeps its locomotor instead.
void RideOnDrive(UnitClass & unit, IPiggyback *& piggy, bool slope)
{
	ILocomotion * made = nullptr;
	long const result = LocomotionClass::CreateInstance(&made, &ClassIds::DriveLocomotion, nullptr, 7); // 0x41C250
	if (static_cast<int>(result) < 0) {
		if constexpr (Fixes::Enabled) {
			return;
		}
		ComSupport::Issue_Error(result); // 0x7DC720
	}
	if (!Have(made)) {
		return;
	}
	made->Link_To_Object(&unit); // ILocomotion slot 3
	IPiggyback * const madePiggy = PiggybackOf(made);
	if (piggy != madePiggy) {
		IPiggyback * const old = piggy;
		piggy = madePiggy;
		if (piggy != nullptr) {
			piggy->AddRef(); // 0x45A170 / slot 1
		}
		if (old != nullptr) {
			old->Release();
		}
	}
	if (madePiggy != nullptr) {
		madePiggy->Release();
	}
	if (piggy != nullptr) {
		piggy->Begin_Piggyback(unit.Locomotor); // IPiggyback slot 3, the own locomotor
		ILocomotion * const old = unit.Locomotor;
		if (old != made) {
			unit.Locomotor = made;
			made->AddRef();
			if (old != nullptr) {
				old->Release();
			}
		}
		if (slope) {
			CoordStruct const at = unit.Location; // +0x9C
			CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{at.X, at.Y}); // 0x565730
			unit.Locomotor->Force_New_Slope(cell->SlopeIndex); // slot 31; +0x11C
		}
	}
	made->Release();
}

// Whether the building under `object` is of a dock kind that holds
// vehicles: UnitRepair (+0x16A9) or Bunker (+0x16AB).
bool RepairOrBunker(BuildingClass const * building)
{
	return building->Type->UnitRepair || building->Type->Bunker; // +0x520
}

} // namespace

// gamemd 0x741970 UnitClass::SetDestination(AbstractClass *, bool)
void UnitClass::SetDestination(AbstractClass * destination, bool unknown)
{
	if constexpr (Library::Points) {
		// LIBRARY Delta2 stationary vehicles (Phobos 0.2.1): Speed=0 goes
		// nowhere.
		if (destination != nullptr && Library::Delta2::Stationary(this)) {
			destination = nullptr;
		}
	}
	// A balloon told to stop while it has a target keeps at it when it is
	// heading for the target (its cell holds the target first) or the
	// target lies within a quarter turn of where it faces: it attacks.
	if (Type->BalloonHover && destination == nullptr && Destination != nullptr && Target != nullptr) { // +0x6C4 +0xD6A; +0x5A4; +0x2B4
		bool keep = Destination == Target;
		if (!keep && Destination->WhatAmI() == AbstractType::Cell // slot 11
			&& static_cast<CellClass *>(Destination)->FirstObject == Target) { // +0xE4
			keep = true;
		}
		if (!keep) {
			DirStruct const limit{0x4000, 0};
			DirStruct current = PrimaryFacing.Current(); // +0x388; 0x4C93D0
			DirStruct toward{0, 0};
			GetTargetDirection(&toward, Target); // 0x5F3DB0
			DirStruct turn{0, 0};
			turn.Raw = static_cast<unsigned short>(toward.Raw - current.Raw);
			keep = TurnWithin(limit, turn); // 0x4D03D0
		}
		if (keep) {
			if (GetCurrentMission() != Mission::Attack) { // slot 97
				ForceMission(Mission::Attack); // slot 124
			}
			return;
		}
	}

	// The same destination again does nothing unless the flag at +0x1F8
	// asks for it; the flag drops.
	if (destination == Destination && !UnlimboingInfantry) { // +0x1F8
		return;
	}
	UnlimboingInfantry = false;

	// A deployed unit not held by a magnetron, or one deploying or
	// undeploying, stops.
	if (Deployed) { // +0x6E0
		if (LocomotorSource == nullptr) { // +0x2B0
			AbortMotion(); // 0x4DF0D0
			return;
		}
	} else if (Deploying || Undeploying) { // +0x6E1, +0x6E2
		AbortMotion();
		return;
	}

	// The building the unit is sent to (null for anything else). A
	// transport (Passengers) whose first link is a soldier lets the
	// soldier go when sent to a techno it is not linked with.
	BuildingClass * building = nullptr;
	if (HasAnyLink() && Type->Passengers > 0 // 0x65AE30; +0x5E0
		&& GetNthLink(0)->WhatAmI() == AbstractType::Infantry // 0x65AD30
		&& destination != nullptr
		&& (destination->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0 // +0x14
		&& !ContainsLink(static_cast<TechnoClass *>(destination))) { // 0x65AD50
		SendToFirstLink(RadioCommand::NotifyUnlink); // slot 157
	}
	if (destination != nullptr) {
		// Sleeping tethered under a carryall that holds it: the carryall
		// stops and lets it go.
		if (HasAnyLink() && GetCurrentMission() == Mission::Sleep && IsTether) { // +0x418
			TechnoClass * const link = GetNthLink(0);
			if (link->WhatAmI() == AbstractType::Aircraft
				&& static_cast<AircraftClass *>(GetNthLink(0))->Type->Carryall) { // +0x6C4; +0xDFC
				GetNthLink(0)->SetDestination(nullptr, true); // slot 288
				SendToFirstLink(RadioCommand::RequestUntether);
				SendToFirstLink(RadioCommand::NotifyUnlink);
			}
		}
		building = destination->WhatAmI() == AbstractType::Building ? static_cast<BuildingClass *>(destination) : nullptr;
	}

	// Unloading (or about to): a harvester takes the special animation off
	// the building west of it.
	if (GetCurrentMission() == Mission::Unload || QueuedMission == Mission::Unload) { // +0xB4
		CellStruct here;
		GetMapCoords(&here); // slot 110
		CellStruct const & step = Unsorted::AdjacentCell[6]; // 0x89F6A0
		CellStruct const west{static_cast<short>(here.X + step.X), static_cast<short>(here.Y + step.Y)};
		BuildingClass * const neighbour = static_cast<BuildingClass *>(MapClass::Instance.GetCellAt(west)->GetBuilding()); // 0x5657A0; 0x47C520
		if (neighbour != nullptr && Type->Harvester // +0xE0E
			&& neighbour->Anims[static_cast<int>(BuildingAnimSlot::Special)] != nullptr) { // +0x584
			neighbour->DestroyNthAnim(BuildingAnimSlot::Special); // 0x451E40
		}
	}

	// Entering without a radio contact.
	if ((GetCurrentMission() == Mission::Enter || QueuedMission == Mission::Enter) && !HasAnyLink()) {
		TechnoClass * const techno = AbstractClass::AsTechno(destination); // 0x40DD70
		if (techno != nullptr && techno->WhatAmI() == AbstractType::Unit) {
			// A vehicle to enter is queued up for; the unit stays.
			QueueUpToEnter = destination->WhatAmI() == AbstractType::Unit ? static_cast<TechnoClass *>(destination) : nullptr; // +0x500
			SetArchiveTarget(nullptr); // 0x70C610
			destination = nullptr;
		} else if (building != nullptr && (Library::Points // LIBRARY Gamma10 (Ares 0.E): a tunnel entrance too
			? (building->Type->UnitAbsorb || Library::Gamma10::Is_Tunnel(building)) : building->Type->UnitAbsorb)) { // +0x16AE
			// A bio reactor too.
			QueueUpToEnter = building;
			SetArchiveTarget(nullptr);
			destination = nullptr;
		} else if (building != nullptr) {
			if (building->HasAnyLink()) {
				// A busy building: not a bunker, the unit remembers it; a
				// bunker lets the unit go; a repair depot queues a damaged
				// unit up (at or below the rules value at +0x16F8; a NaN
				// health counts as below) and lets a sound one go.
				if (!building->Type->Bunker) { // +0x16AB
					SetArchiveTarget(destination);
				}
				if (building->Type->Bunker) {
					SendToFirstLink(RadioCommand::NotifyUnlink);
					destination = nullptr;
				}
				if (building->Type->UnitRepair) { // +0x16A9
					if (!(GetHealthPercentage() >= RulesClass::Instance->unknown_double_16F8)) { // 0x5F5C60; 0x8871E0 +0x16F8
						QueueUpToEnter = building;
						destination = nullptr;
					} else {
						SendToFirstLink(RadioCommand::NotifyUnlink);
						destination = nullptr;
					}
				}
			} else {
				AbstractClass * const before = Destination;
				if (SendCommand(RadioCommand::RequestLoading, building) == RadioCommand::AnswerPositive) { // slot 158
					// A refinery that sent the unit elsewhere: the new
					// destination is taken.
					if (building->Type->DockUnload && Destination != before) { // +0x16B3
						destination = Destination;
					}
				} else {
					SendToFirstLink(RadioCommand::NotifyUnlink);
					if (building->Type->UnitRepair) {
						SetArchiveTarget(destination);
					}
				}
			}
		} else if (destination != nullptr
			&& (destination->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) {
			TechnoClass * const other = static_cast<TechnoClass *>(destination);
			if (other->HasAnyLink()) {
				SetArchiveTarget(destination);
			} else if (SendCommand(RadioCommand::RequestLink, other) == RadioCommand::AnswerPositive
				&& SendToFirstLink(RadioCommand::RequestLoading) != RadioCommand::AnswerPositive) {
				SendToFirstLink(RadioCommand::NotifyUnlink);
			}
		}
	} else {
		PathDirections[0] = -1; // +0x5E0
	}

	// A digging unit on the move with a Drive locomotor: the destination
	// goes to the head of the navigation queue and the unit heads for the
	// cell it is going to (slot 113) instead, or a cell near it when that
	// is a bridge head the unit will not be on.
	// FIX UnitDestinationNoLocomotor: the executable raises a COM error
	// (0x7DC720, E_POINTER) wherever this reaches a missing locomotor or
	// one without IPersist, or a Drive locomotor that cannot be made; this
	// skips those steps (Have, LocomotorClassId, RideOnDrive).
	if (destination != nullptr && Type->IsSubterranean // +0xD2C
		&& Have(Locomotor) && Locomotor->Is_Moving()) { // +0x674; ILocomotion slot 4
		ClassID id{};
		if (LocomotorClassId(&Locomotor, &id) && Platform_SameId(id, ClassIds::DriveLocomotion)) {
			// The executable inserts at the front in line: the steps of
			// InsertAfter(-1) (a full vector grows by its increment, else
			// nothing is put).
			NavQueue.InsertAfter(destination, -1); // +0x5AC
			unknown_abstract_array_588.Clear(); // +0x588, slot 3
			CellClass * const cell = GetCellAgain(); // slot 113
			destination = cell;
			unknown = false;
			if (cell != nullptr && (cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0 // +0x140
				&& !IsOnBridge(nullptr)) { // slot 47
				CellStruct const anywhere{0, 0};
				int const zone = MapClass::Instance.GetMovementZoneType(cell->MapCoords,
					static_cast<MovementZone>(Type->MovementZone), false); // 0x56D230; +0x24; +0x5B4
				CellStruct found;
				MapClass::Instance.NearByLocation(found, cell->MapCoords, 1, zone,
					static_cast<MovementZone>(Type->MovementZone), false, 1, 1, false, true, false, false, anywhere, false,
					false); // 0x56DC20
				if (!IsZeroCell(found)) {
					destination = MapClass::Instance.GetCellAt(found);
				}
			}
		}
	}

	// The stops of a digging unit (its type IsSubterranean), asked only
	// with `unknown`.
	bool sameBridge = false; // the stack byte at +0x13
	bool surfacing = false;
	if (destination == nullptr) {
		unknown_abstract_array_588.Clear();
	} else if (!Type->IsSubterranean) {
		if (unknown) {
			unknown_abstract_array_588.Clear();
			surfacing = true;
		}
	} else if (unknown) {
		bool const onBridge = IsOnBridge(nullptr); // slot 47
		CoordStruct going;
		GetDestination(&going, nullptr); // slot 19
		CellStruct const from = CellOf(going);
		bool const fromBurrow = MapClass::Instance.GetCellAt(from)->CanBurrowHere(); // 0x486FF0
		CoordStruct there;
		destination->GetCoords(&there); // slot 18
		CellStruct const to = CellOf(there);
		CellClass * const toCell = MapClass::Instance.GetCellAt(to);
		bool const toBridgeHead = (toCell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0;
		bool const toBurrow = toCell->CanBurrowHere();
		int const height = GetHeight(); // slot 114
		// Whether the route needs planned stops (0x15 is the stack byte the
		// executable reads here; it is always 0).
		bool plan;
		if (onBridge) {
			if (toBridgeHead) {
				int const zone = MapClass::Instance.FindZoneConnection(from, 3, 0); // 0x56DA10
				if (zone == MapClass::Instance.FindZoneConnection(to, 3, 0) && zone != -1) {
					if (!MapClass::Instance.ZoneConnections.Items[zone].unknown_bool_08) { // 0x87F83C + zone * 16 + 8
						// The same bridge when the two ends are at most two
						// cells apart (16-bit differences; _ftol's low word
						// compared as a short).
						CellStruct mine;
						MapClass::Instance.BridgeEndToward(&mine, &from, &from); // 0x5833F0
						CellStruct theirs;
						MapClass::Instance.BridgeEndToward(&theirs, &to, &to);
						int const dx = static_cast<short>(mine.X - theirs.X);
						int const dy = static_cast<short>(mine.Y - theirs.Y);
						double const x = static_cast<double>(dx);
						double const y = static_cast<double>(dy);
						short const apart = static_cast<short>(FPU::Ftol(Math::sqrt(x * x + y * y))); // 0x4CAC40; 0x7C5F00
						if (apart <= 2) {
							sameBridge = true;
						}
					} else {
						sameBridge = true;
					}
				}
			}
			plan = !sameBridge;
		} else {
			plan = toBridgeHead;
		}
		bool const underground = (fromBurrow || height < 0) && toBurrow;
		if ((underground || sameBridge) && !plan) {
			unknown_abstract_array_588.Clear();
		} else {
			destination = AssignDestination_7447B0(destination); // 0x7447B0
		}
		surfacing = true;
	}
	if (surfacing && Have(Locomotor) && Locomotor->Is_Surfacing()) { // ILocomotion slot 38
		// Coming up: the destination waits at the head of the stops and the
		// unit surfaces where it is.
		unknown_abstract_array_588.InsertAfter(destination, -1); // in line, as above
		destination = MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y}); // 0x565730
	}

	// A chrono vehicle (Teleporter) free to move: to a refinery's empty dock
	// cell it teleports (a ride on a Drive locomotor ends, or, when it may
	// not end yet, the unit stops and enters again); anywhere else it
	// drives on a Drive locomotor carrying its own one.
	if (Type->Teleporter && !IsImmobilized && LocomotorSource == nullptr && !IsAttackedByLocomotor) { // +0xCD4; +0x27C; +0x2B0; +0x6AD
		TechnoClass * const link = GetNthLink(0);
		ClassID id{};
		if (LocomotorClassId(&Locomotor, &id)) {
			bool drive = true; // the stack byte at +0x14
			if (link != nullptr && link->WhatAmI() == AbstractType::Building) {
				BuildingClass * const dock = static_cast<BuildingClass *>(link);
				CellClass * const cell = destination != nullptr && destination->WhatAmI() == AbstractType::Cell
					? static_cast<CellClass *>(destination)
					: nullptr;
				if (dock->Type->DockUnload && cell != nullptr && cell->GetUnit(false) == nullptr) { // 0x47EBA0
					drive = false;
					if (!Platform_SameId(id, ClassIds::TeleportLocomotion)) {
						IPiggyback * const piggy = PiggybackOf(Locomotor); // 0x45AF20
						if (!EndRide(&Locomotor, piggy, true)) {
							Locomotor->Stop_Moving(); // slot 18
							ForceMission(Mission::None); // slot 124
							QueueMission(Mission::Enter, false); // slot 122
							unknown_bool_6AC = true; // +0x6AC
							UnlimboingInfantry = true; // +0x1F8
						}
						if (piggy != nullptr) {
							piggy->Release();
						}
					}
				}
			}
			if (drive && !Platform_SameId(id, ClassIds::DriveLocomotion)) {
				IPiggyback * piggy = PiggybackOf(Locomotor); // 0x45AF20
				EndRide(&Locomotor, piggy, true);
				RideOnDrive(*this, piggy, false);
				if (piggy != nullptr) {
					piggy->Release();
				}
			}
		}
	}

	// A tunneling vehicle at rest on the ground drives on a Drive locomotor
	// carrying its own one, unless both ends let it dig on the same level
	// and a path search is worth it (AStarAttempt): then it digs.
	if (destination != nullptr && Have(Locomotor) && !Locomotor->Is_Moving()) {
		ClassID id{};
		if (LocomotorClassId(&Locomotor, &id) && Platform_SameId(id, ClassIds::TunnelLocomotion) && GetHeight() == 0) {
			// The target's coordinates raised to the ground under them are
			// worked out and never used.
			CoordStruct there;
			destination->GetCoords(&there);
			int const ground = MapClass::Instance.GetZPos(there); // 0x578080
			if (there.Z < ground) {
				there.Z = ground;
			}
			bool dig = false;
			if (!sameBridge && !IsOnBridge(nullptr)) {
				CoordStruct target;
				destination->GetCoords(&target);
				if ((MapClass::Instance.GetTargetCell(Point2D{target.X, target.Y})->Flags
						& static_cast<unsigned>(CellFlag::BridgeHead)) == 0) {
					CoordStruct going;
					GetDestination(&going, nullptr); // slot 19
					if (MapClass::Instance.GetTargetCell(Point2D{going.X, going.Y})->CanBurrowHere()) {
						destination->GetCoords(&target);
						if (MapClass::Instance.GetTargetCell(Point2D{target.X, target.Y})->CanBurrowHere()) {
							destination->GetCoords(&target);
							CellStruct const to = CellOf(target);
							CellStruct from;
							GetMapCoordsAgain(&from); // slot 112
							dig = AStarAttempt(from, to); // 0x746000
						}
					}
				}
			}
			if (!dig) {
				// A ride under way ends whether or not it may (no
				// Is_Ok_To_End here); the Drive locomotor takes the slope.
				IPiggyback * piggy = PiggybackOf(Locomotor);
				EndRide(&Locomotor, piggy, false);
				RideOnDrive(*this, piggy, true);
				if (piggy != nullptr) {
					piggy->Release();
				}
			}
		}
	}

	// Sent to a repair depot or a bunker that is free (or linked with it):
	// in contact and asked to load, the unit goes (PathDirections reset);
	// a refusal lets the building go and sends the unit nowhere.
	if (building != nullptr) {
		if (building->Type->UnitRepair) {
			if (building->HasAnyLink() && building->GetNthLink(0) != this) {
				SetArchiveTarget(destination);
			} else if (SendCommand(RadioCommand::RequestLink, building) == RadioCommand::AnswerPositive) {
				if (SendToFirstLink(RadioCommand::RequestLoading) == RadioCommand::AnswerPositive) {
					FootClass::SetDestination(destination, unknown); // 0x4D94B0
					PathDirections[0] = -1;
					return;
				}
				SendToFirstLink(RadioCommand::NotifyUnlink);
				destination = nullptr;
			}
		}
		if (building->Type->Bunker && (!building->HasAnyLink() || building->GetNthLink(0) == this)
			&& SendCommand(RadioCommand::RequestLink, building) == RadioCommand::AnswerPositive) {
			if (SendToFirstLink(RadioCommand::RequestLoading) == RadioCommand::AnswerPositive) {
				FootClass::SetDestination(destination, unknown);
				PathDirections[0] = -1;
				return;
			}
			SendToFirstLink(RadioCommand::NotifyUnlink);
			destination = nullptr;
		}
	}

	// Leaving a weapons factory (linked with it, not entering): only its
	// exit cell (four right, one down of the factory's cell) is taken now;
	// any other destination is queued behind it (both lists emptied first),
	// and nothing more happens. Held by a magnetron, the factory is let go.
	TechnoClass * const first = GetNthLink(0);
	if (first != nullptr && first->WhatAmI() == AbstractType::Building
		&& static_cast<BuildingClass *>(first)->Type->WeaponsFactory && CurrentMission != Mission::Enter) { // +0x16BD; +0xAC
		if (LocomotorSource == nullptr) {
			CellStruct const at = CellOf(first->Location);
			CellStruct const exit{static_cast<short>(at.X + 4), static_cast<short>(at.Y + 1)};
			if (destination != MapClass::Instance.GetCellAt(exit)) {
				NavQueue.Clear(); // slot 3
				unknown_abstract_array_588.Clear();
				if (destination != nullptr) {
					QueueNavigationList(destination); // 0x4DA0E0
				}
				return;
			}
		} else {
			SendToFirstLink(RadioCommand::NotifyUnlink);
		}
	}

	// A harvester (or weeder) sent to a building it docks at: in contact
	// with a free one it enters; otherwise, sent to another building than
	// its link, it heads for a cell near the dock (tracked speed 2, within
	// a level, its own zone kind), or nowhere when none is found. The dock
	// list is looked through for the first entry of the building's type.
	if (building != nullptr && Type->Dock.Count > 0) { // +0x3E8
		for (int i = 0; i < Type->Dock.Count; ++i) {
			if (Type->Dock.Items[i] != building->Type) {
				continue;
			}
			if (WhatAmI() != AbstractType::Unit || (!Type->Harvester && !Type->Weeder) // +0xE0E, +0xE0F
				|| GetCurrentMission() == Mission::Unload) {
				break;
			}
			if (GetNthLink(0) != building && !building->HasAnyLink()
				&& SendCommand(RadioCommand::RequestLink, building) == RadioCommand::AnswerPositive
				&& GetCurrentMission() != Mission::Enter && GetCurrentMission() != Mission::Harvest) {
				QueueMission(Mission::Enter, false);
				destination = nullptr;
				break;
			}
			// The destination is checked, the dock's own cell searched
			// around (the two are the same building whenever both are set).
			if (destination == nullptr || destination->WhatAmI() != AbstractType::Building || GetNthLink(0) == destination) {
				break;
			}
			CellStruct const anywhere{0, 0};
			CellStruct const at = CellOf(building->Location);
			int const zone = MapClass::Instance.GetMovementZoneType(at, static_cast<MovementZone>(Type->MovementZone), false);
			CellStruct found;
			MapClass::Instance.NearByLocation(found, at, 2, zone, static_cast<MovementZone>(Type->MovementZone), false,
				1, 1, false, true, false, false, anywhere, false, false); // 0x56DC20
			destination = IsZeroCell(found) ? nullptr : MapClass::Instance.GetCellAt(found);
			break;
		}
	}

	// A locomotor turned off comes on again when the unit stands in a cell
	// (not a bridge head) with a repair depot or a bunker, outside an ion
	// storm that keeps it off (no locomotor: E_POINTER, see FIX
	// UnitDestinationNoLocomotor).
	if (Have(Locomotor) && !Locomotor->Is_Powered() // slot 24
		&& !Owner->IonSensitivesShouldBeOffline()) { // +0x21C; 0x53A130
		CellClass * const cell = GetCell(); // slot 111
		if ((cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) == 0) {
			for (ObjectClass * object = cell->FirstObject; object != nullptr; object = object->NextObject) { // +0xE4; +0x30
				if (object != this && object->WhatAmI() == AbstractType::Building
					&& RepairOrBunker(static_cast<BuildingClass *>(object))) {
					Locomotor->Power_On(); // slot 22
					break;
				}
			}
		}
	}

	FootClass::SetDestination(destination, unknown); // 0x4D94B0
}
