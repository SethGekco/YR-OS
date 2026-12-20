// What an aircraft carries is put down: a Carryall's cargo set on the
// ground and a paratrooper dropped (wave 13a).
#include "aircraft/aircraftclass.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "audio/vocclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma11.h"
#include "library/gamma12.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "team/teamclass.h"
#include "types/technotypeclass.h"

// gamemd 0x416AF0 AircraftClass::Drop_Off_Cargo() (?)
void AircraftClass::Drop_Off_Cargo()
{
	// (The executable passes "Do_MISSION_MOVE_Carryall - LAND - Dropping
	// off cargo" to the compiled-out log, 0x4068E0.)
	FootClass * const cargo = Passengers.RemoveFirstPassenger(); // +0x114; 0x473430, unchecked
	if constexpr (Fixes::Enabled) {
		// FIX AircraftCargoNone: the executable writes OnBridge (+0x8C)
		// through the null passenger when nobody is aboard (a fault); this
		// does nothing then.
		if (cargo == nullptr) {
			return;
		}
	}
	CoordStruct where = Location; // +0x9C
	where.Z = MapClass::Instance.GetZPos(where); // 0x578080
	if ((MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y})->Flags & 0x100u) != 0) { // 0x565730; +0x140
		where.Z += InitialValues::g_889ebc; // this file's copy of the bridge's height (0x889EBC)
		cargo->OnBridge = true; // +0x8C
	} else {
		cargo->OnBridge = false;
	}
	// The cargo's locomotor (+0x674) is replaced by a new one of its type's
	// class (0x41C250 into a holder, then the holder's assignment). A COM
	// error is raised (0x7DC720) for a cargo without one (E_POINTER), for
	// a creation failure other than E_NOINTERFACE (its HRESULT), and for a
	// holder left empty before the link (E_POINTER).
	if (cargo->Locomotor == nullptr) {
		if constexpr (Fixes::Enabled) {
			// FIX AircraftCargoNoLocomotor: the executable raises a COM
			// error (0x7DC720, the game ends) for a cargo without a
			// locomotor, for a failed creation of the new one other than
			// E_NOINTERFACE and for a holder still empty at the link; this
			// skips those steps (the cargo may be left without one).
		} else {
			ComSupport::Issue_Error(ComSupport::PointerError);
		}
	} else {
		cargo->Locomotor->Release(); // slot 2
	}
	cargo->Locomotor = nullptr;
	ILocomotion * made = nullptr;
	long const created = LocomotionClass::CreateInstance(&made, &cargo->GetTechnoType()->Locomotor, nullptr, 7); // slot 33; +0x34C
	if constexpr (!Fixes::Enabled) {
		if (static_cast<int>(created) < 0 && created != static_cast<long>(0x80004002u)) { // E_NOINTERFACE
			ComSupport::Issue_Error(created);
		}
	}
	ILocomotion * const old = cargo->Locomotor;
	if (old != made) {
		cargo->Locomotor = made;
		if (made != nullptr) {
			made->AddRef();
		}
		if (old != nullptr) {
			old->Release();
		}
	}
	if (made != nullptr) {
		made->Release();
	}
	if constexpr (Fixes::Enabled) {
		// FIX AircraftCargoNoLocomotor (as above): no link without one.
		if (cargo->Locomotor != nullptr) {
			cargo->Locomotor->Link_To_Object(cargo);
		}
	} else {
		if (cargo->Locomotor == nullptr) {
			ComSupport::Issue_Error(ComSupport::PointerError);
		}
		cargo->Locomotor->Link_To_Object(cargo); // ILocomotion slot 3
	}
	// LIBRARY Gamma9 carryall cargo (Ares 0.D): facing the carryall's way.
	if (!cargo->Unlimbo(where, static_cast<DirType>(Library::Points ? Library::Gamma9::Drop_Facing(this, 0) : 0))) { // slot 54
		// Back on board, with its new locomotor.
		Passengers.AddPassenger(cargo); // 0x4733A0
		return;
	}
	cargo->IsOnCarryall = false; // +0x424
	if constexpr (Library::Points) {
		// LIBRARY Gamma9 carryall cargo (Ares 0.D): its own rates of turn.
		Library::Gamma9::Restore_Cargo(cargo);
		// LIBRARY Gamma11 Carryall cargo (Ares 2.0): Guard, its team.
		Library::Gamma11::Cargo_Released(cargo);
	}
	cargo->vt_entry_48C(false, false, false, nullptr); // slot 291
	cargo->UpdateSight(false, false, false, nullptr, 0); // slot 290
	CoordStruct const here = Location; // the aircraft's
	int const range = cargo->LastSightRange; // +0x260, the cargo's
	MapClass::Instance.RevealArea3(&here, range - 3, range + 3, false); // 0x567DA0
	CellStruct cell;
	cell = *NearbyLocation(&cell, nullptr); // 0x703590
	if (GetNthLink(0) == cargo) { // 0x65AD30
		SendToFirstLink(RadioCommand::RequestUntether); // slot 157
		SendToFirstLink(RadioCommand::NotifyUnlink);
	}
	if (cell.X == InitialValues::g_889e68 && cell.Y == InitialValues::g_889e6a) { // nothing found
		SetDestination(nullptr, true); // slot 288
		return;
	}
	SetDestination(MapClass::Instance.GetCellAt(cell), true); // 0x5657A0
}

// gamemd 0x415C60 AircraftClass::Drop_Paratrooper() (?)
void AircraftClass::Drop_Paratrooper()
{
	FootClass * const trooper = Passengers.RemoveFirstPassenger(); // +0x114; 0x473430
	if (trooper == nullptr) {
		return;
	}
	--Ammo; // +0x2FC: one drop fewer
	CoordStruct from;
	GetCoords(&from); // slot 18
	// A quarter turn to the left or right of the body's facing, the side
	// by the parity of the ammunition left (16-bit arithmetic).
	DirStruct facing = PrimaryFacing.Current(); // +0x388; 0x4C93D0
	if ((Ammo & 1) != 0) {
		facing.Raw = static_cast<unsigned short>(facing.Raw - 0x3FFF);
	} else {
		facing.Raw = static_cast<unsigned short>(facing.Raw + 0x3FFF);
	}
	int const units = static_cast<int>(static_cast<short>(facing.Raw)) - 0x3FFF;
	double const angle = FPU::Chop_Multiply(static_cast<double>(units), -0x1.9222d989f5e57p-14); // 0x7E2810
	// Half a cell (128.0 at 0x7E2808) that way.
	int const y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(from.Y), FPU::Chop_Multiply(Math::sin(angle), 128.0)));
	int const x = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), 128.0), static_cast<double>(from.X)));
	CoordStruct spot{x, y, from.Z};
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{spot.X, spot.Y}); // 0x565730
	bool dropped = false;
	if (trooper->IsCellOccupied(cell, static_cast<FacingType>(-1), -1, nullptr, true) == 0) { // slot 107
		CoordStruct place;
		cell->FindInfantrySubposition(&place, spot, false, false, false); // 0x481180
		if (place.X != InitialValues::g_889e88 || place.Y != InitialValues::g_889e8c || place.Z != InitialValues::g_889e90) {
			// Only X and Y are taken: the drop keeps the aircraft's height.
			spot.X = place.X;
			spot.Y = place.Y;
			if constexpr (Library::Points) {
				// LIBRARY Gamma1 (Ares 0.1): a vehicle on the cell's centre.
				if (Library::Gamma1::Centred_Drop(trooper)) {
					CoordStruct centre;
					cell->GetCoords(&centre); // slot 18
					spot.X = centre.X;
					spot.Y = centre.Y;
				}
			}
			if (trooper->SpawnParachuted(spot)) { // slot 58
				if constexpr (Library::Points) {
					// LIBRARY Gamma12 "Paradropping from Player-Loaded
					// Aircraft" (Ares 3.0): out of the aircraft.
					Library::Gamma12::Dropped(this, trooper);
					// LIBRARY Delta6 ParadropMission=, AIParadropMission=
					// (Phobos 0.5).
					int const mission = Library::Delta6::Paradrop_Mission(trooper);
					if (mission >= 0) {
						trooper->QueueMission(static_cast<Mission>(mission), false); // slot 122
					}
				}
				CoordStruct const here = Location; // +0x9C
				VocClass::PlayAt(RulesClass::Instance->ChuteSound, here, nullptr); // +0x71C; 0x7509E0
				CoordStruct center;
				MapClass::Instance.GetTargetCell(Point2D{spot.X, spot.Y})->GetCoords(&center); // slot 18
				trooper->LastMapCoords = CellStruct{static_cast<short>(center.X / 256), static_cast<short>(center.Y / 256)}; // +0x55C
				if (Team != nullptr) { // +0x5D4
					Team->LiberateMember(trooper, -1, false); // 0x6EA870
				}
				NumParadropsLeft = 5; // +0x6D3
				// The rearm timer (+0x2EC) starts now with no time; its middle
				// word takes a stack word in the original (left alone here).
				RearmTimer.StartTime = Unsorted::CurrentFrame;
				RearmTimer.TimeLeft = 0;
				dropped = true;
			}
		}
	}
	if (!dropped) {
		Passengers.AddPassenger(trooper); // 0x4733A0
		trooper->Undiscover(); // slot 71
		++Ammo;
	}
}
