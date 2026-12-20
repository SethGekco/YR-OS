// BuildingClass: the garrison leaving or dying. Converted from the
// disassembly (the pseudocode of 0x457DE0 loses the cell arithmetic).
#include "building/buildingclass.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "library/beta4.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/gamma10.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "runtime/fixes.h"
#include "runtime/gamenew.h"
#include "tactical/tacticalclass.h"
#include "team/teamclass.h"
#include "types/weapontypeclass.h"

// gamemd 0x4585C0 BuildingClass::KillOccupants(TechnoClass*)
void BuildingClass::KillOccupants(TechnoClass * killer)
{
	FiringOccupantIndex = 0; // +0x69C
	if (killer == nullptr) {
		for (int i = Occupants.Count - 1; i >= 0; --i) { // +0x694
			Occupants.Items[i]->UnInit(); // slot 62
		}
	} else {
		for (int i = Occupants.Count - 1; i >= 0; --i) {
			// The occupant's muzzle position on the map. The index is not
			// checked against the ten entries (kept; a building never
			// holds more).
			Point2D pixel;
			// LIBRARY Delta3 (Phobos 0.3): past the tenth too.
			TacticalClass::Instance->ApplyMatrix_Pixel(&pixel, Library::Points
					? Library::Delta3::Muzzle_Flash(Type, i)
					: &Type->MuzzleFlash[i]); // +0x1588
			CoordStruct at{pixel.X, pixel.Y, 0};
			CoordStruct render;
			GetRenderCoords(&render); // slot 43
			at.X += render.X;
			at.Y += render.Y;
			at.Z += render.Z;
			AnimTypeClass * const type = killer->GetWeapon(0)->WeaponType->AssaultAnim; // slot 254; +0x114
			AnimClass * const anim = GameNew<AnimClass>(type, at, 0, 1, 0x600u, 0, false);
			// Written unchecked: a failed allocation stores into address
			// 0x100.
			bool made = true;
			if constexpr (Fixes::Enabled) {
				// FIX AssaultAnimAllocFailed: the executable writes ZAdjust
				// through a failed allocation of the AssaultAnim (address
				// 0x100, a fault); this writes nothing then.
				made = anim != nullptr;
			}
			if (made) {
				anim->ZAdjust = -200; // +0x100
			}
			// LIBRARY Gamma10 (Ares 0.E): the occupant is the one destroyed,
			// by the assaulter.
			if (Library::Points ? Library::Gamma10::In_Series() : false) {
				Occupants.Items[i]->RegisterDestruction(killer);
			} else {
				killer->RegisterDestruction(Occupants.Items[i]); // slot 56
			}
			Occupants.Items[i]->UnInit();
		}
	}
	int const capacity = Occupants.Capacity; // +0x68C
	Occupants.Clear();                       // vector slot 3
	Occupants.SetCapacity(capacity, nullptr); // vector slot 2
	UpdateThreatInCell(GetCell()); // slot 111
}

// gamemd 0x457DE0 BuildingClass::EjectOccupants(bool, bool) (?)
// (YRpp has no name for it; map action 0x6E (the "eject occupants" one)
// calls it with (false, false). Named by behavior; from the disassembly.)
void BuildingClass::EjectOccupants(bool hunt, bool force)
{
	FiringOccupantIndex = 0; // +0x69C
	if (GetOccupantCount() == 0) { // slot 258
		return;
	}
	int const width = Type->GetFoundationWidth();
	int const height = Type->GetFoundationHeight(false);
	InfantryClass * const first = Occupants.Items[0]; // +0x688
	FacingType const noFacing = static_cast<FacingType>(-1);
	CellStruct own;
	CellStruct chosen{0, 0}; // 0x89C818
	bool found = false;

	// Whether the first occupant could stand on `probe` (slot 107 answers
	// 0, Move_OK).
	auto const blocked = [&](CellStruct const & probe) {
		return first->IsCellOccupied(MapClass::Instance.GetCellAt(probe), noFacing, -1, nullptr, true) != 0;
	};

	// Down the column past the footprint's far side, from the corner
	// below it to the row above the footprint.
	GetMapCoords(&own); // slot 110
	CellStruct probe{static_cast<short>(own.X + width), static_cast<short>(own.Y + height)};
	if (!blocked(probe)) {
		chosen = probe;
		found = true;
	} else {
		for (;;) {
			GetMapCoords(&own);
			if (probe.Y <= own.Y - 1) {
				break;
			}
			--probe.Y;
			if (!blocked(probe)) {
				chosen = probe;
				found = true;
				break;
			}
		}
	}
	// Back along the row below the footprint, to the column before it.
	GetMapCoords(&own);
	probe = CellStruct{static_cast<short>(own.X + width), static_cast<short>(own.Y + height)};
	if (!found) {
		for (;;) {
			GetMapCoords(&own);
			if (probe.X <= own.X - 1) {
				break;
			}
			--probe.X;
			if (!blocked(probe)) {
				chosen = probe;
				found = true;
				break;
			}
		}
	}
	// Along the row above the footprint. Quirk kept: the corner cell
	// (one column and one row before the footprint) is never asked about.
	GetMapCoords(&own);
	probe = CellStruct{static_cast<short>(own.X - 1), static_cast<short>(own.Y - 1)};
	if (!found) {
		for (;;) {
			GetMapCoords(&own);
			if (probe.X >= own.X + width) {
				break;
			}
			++probe.X;
			if (!blocked(probe)) {
				chosen = probe;
				found = true;
				break;
			}
		}
	}
	// Down the column before the footprint.
	GetMapCoords(&own);
	probe = CellStruct{static_cast<short>(own.X - 1), static_cast<short>(own.Y - 1)};
	if (!found) {
		for (;;) {
			GetMapCoords(&own);
			if (probe.Y >= own.Y + height) {
				// Nowhere to go.
				if (!force) {
					if constexpr (Library::Points) {
						// LIBRARY Delta4 (Phobos 0.4): a standing building
						// keeps them.
						// LIBRARY Beta4 fix 52 (NPatch Extended): the same.
						if (Library::Delta4::Keeps_Occupants(this) || Library::Beta4::Keeps_Occupants(this)) {
							return;
						}
					}
					KillOccupants(nullptr);
					return;
				}
				GetMapCoords(&own);
				chosen = CellStruct{static_cast<short>(width - 1 + own.X), static_cast<short>(own.Y + (height - 1))};
				break;
			}
			++probe.Y;
			if (!blocked(probe)) {
				chosen = probe;
				break;
			}
		}
	}

	CoordStruct where;
	MapClass::Instance.GetCellAt(chosen)->GetCoords(&where); // slot 18
	++Unsorted::ScenarioInit; // 0xA8E7AC
	for (int i = Occupants.Count - 1; i >= 0; --i) { // +0x694
		InfantryClass * const occupant = Occupants.Items[i];
		if (!occupant->Unlimbo(where, DirType::North)) { // slot 54
			occupant->UnInit(); // slot 62
			continue;
		}
		if (occupant->Owner->IsHumanPlayer) { // +0x21C, unchecked; +0x1EC
			occupant->ShouldGarrisonStructure = false; // +0x691
			occupant->ShouldEnterOccupiable = false;   // +0x690
		}
		occupant->SetTarget(nullptr); // slot 242
		CoordStruct centre;
		occupant->Scatter(*GetCoords(&centre), true, true); // slot 93 with slot 18
		if (hunt) {
			if (occupant->Team != nullptr) { // +0x5D4
				occupant->Team->LiberateMember(occupant, -1, false);
			}
			occupant->QueueMission(Mission::Hunt, false); // slot 122
		}
	}
	--Unsorted::ScenarioInit;
	int const capacity = Occupants.Capacity; // +0x68C
	Occupants.Clear();
	Occupants.SetCapacity(capacity, nullptr);
	UpdateThreatInCell(GetCell()); // slot 111
	if constexpr (Library::Points) {
		Library::Delta4::Occupants_Out(this); // LIBRARY Delta4 (Phobos 0.4): redrawn
	}
}
