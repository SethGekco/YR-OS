// TechnoClass slots 99 and 102 (wave 15b, upper range): a techno found by
// a house, and a techno that has arrived in a cell.

#include "techno/technoclass.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "temporal/temporalclass.h"
#include "trigger/tagclass.h"

// gamemd 0x6F4960 TechnoClass::DiscoveredBy(HouseClass *)
bool TechnoClass::DiscoveredBy(HouseClass * house)
{
	bool const player = house == HouseClass::CurrentPlayer; // 0xA83D4C
	if (player) {
		if (DiscoveredByCurrentPlayer) { // +0x41B
			return false;
		}
	} else {
		if (DiscoveredByComputer) { // +0x41C
			return false;
		}
		// Set before ObjectClass's answer is asked: it stays set when that
		// answer is no.
		DiscoveredByComputer = true;
	}
	if (!ObjectClass::DiscoveredBy(house)) { // 0x5F5930
		return false;
	}
	// A computer's object lying in ambush goes hunting once found.
	if (!house->IsControlledByHuman() && GetCurrentMission() == Mission::Ambush) { // 0x50B730; slot 97
		QueueMission(Mission::Hunt, false); // slot 122
	}
	if (house != HouseClass::CurrentPlayer) { // read again
		DiscoveredByComputer = true;
		return true;
	}
	DiscoveredByCurrentPlayer = true;
	Owner->RecheckPower = true; // +0x21C, +0x5778
	Owner->RecheckRadar = true; // +0x5779
	if (!IsOwnedByCurrentPlayer) { // +0x41A
		if (Unsorted::ScenarioInit == 0 && AttachedTag != nullptr) { // 0xA8E7AC; +0x34
			// Event 4, the cell the dword at 0xB0EA50.
			AttachedTag->RaiseEvent(4, this, CellStruct{InitialValues::g_b0ea50, InitialValues::g_b0ea52}, false,
				nullptr); // 0x6E53A0
		}
		Owner->DiscoveredByPlayer = true; // +0x1F4
	}
	return true;
}

// gamemd 0x6F5090 TechnoClass::UpdatePosition(int)
void TechnoClass::UpdatePosition(int how)
{
	if (how != 2) { // only the arrival in a cell
		return;
	}
	if (TemporalImUsing != nullptr && TemporalImUsing->Target != nullptr) { // +0x274, +0x28
		TemporalImUsing->LetGo(); // 0x71ABC0
	}
	CoordStruct where{};
	CoordStruct const & coords = *GetCoords(&where); // slot 18
	// Divided toward zero (cdq, and 0xFF, add, sar 8).
	CellStruct const cell{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
	Sensed(); // slot 264
	if (AttachedTag != nullptr) { // +0x34
		AttachedTag->RaiseEvent(0x22, this, CellStruct{InitialValues::g_b0ea50, InitialValues::g_b0ea52}, false,
			nullptr); // 0x6E53A0
	}
	if (!IsInPlayfield && MapClass::Instance.IsWithinUsableArea(cell, true)) { // +0x3D5; 0x87F7E8; 0x578460
		IsInPlayfield = true;
	}
	if (!DiscoveredByCurrentPlayer // +0x41B
		&& (MapClass::Instance.GetCellAt(cell)->AltFlags & static_cast<unsigned>(AltCellFlag::NoFog)) != 0) { // 0x5657A0; +0x12C
		DiscoveredBy(HouseClass::CurrentPlayer); // slot 102; 0xA83D4C
	}
	MapClass::Instance.GetCellAt(cell)->ActivateVeins(); // 0x486920
}
