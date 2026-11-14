// HouseClass: the power count (wave 14b, middle range).

#include "house/houseclass.h"

#include "building/buildingclass.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "runtime/fpu.h"
#include "session/sessionclass.h"
#include "techno/technoclass.h"

namespace {

// Low power as the executable tests it in line (0x7E1718 the 1.0): output
// below drain, drain not 0, and output 0 or output / drain below 1.0 (for
// negative numbers the ratio can reach 1.0).
bool IsLowPower(int output, int drain)
{
	if (drain <= output || drain == 0) {
		return false;
	}
	return output == 0 || FPU::Chop_Divide(static_cast<double>(output), static_cast<double>(drain)) < 1.0;
}

} // namespace

// gamemd 0x508C30 HouseClass::UpdatePower()
void HouseClass::UpdatePower()
{
	bool const wasLow = IsLowPower(PowerOutput, PowerDrain); // +0x53A4, +0x53A8
	RecheckPower = false; // +0x5778
	PowerOutput = 0;
	PowerDrain = 0;
	bool drained = false;
	int const count = Buildings.Count; // +0x78
	for (int i = 0; i < count; ++i) {
		BuildingClass * const building = Buildings.Items[i]; // +0x6C
		if (building == nullptr || building->InLimbo || !building->IsOnMap) { // +0x81, +0x74
			continue;
		}
		// The executable's shape: in a campaign a house a human controls
		// (IsHumanPlayer or IsInPlayerControl), in another game the
		// player's own house, then skips an undiscovered building while
		// the game is a campaign - in effect only the first case.
		bool const campaign = SessionClass::Instance.GameMode == 0; // 0xA8B238
		bool const asPlayer = campaign ? (IsHumanPlayer || IsInPlayerControl) : this == HouseClass::CurrentPlayer; // +0x1EC, +0x1ED; 0xA83D4C
		if (asPlayer && !building->DiscoveredByCurrentPlayer && campaign) { // +0x41B
			continue;
		}
		PowerOutput += building->GetPowerOutput(); // 0x44E7B0
		PowerDrain += building->GetPowerDrain();   // 0x44E880
		if (building->IsBeingDrained() && building->GetPowerOutput() > 0) { // 0x70FEC0
			drained = true;
		}
	}
	IsBeingDrained = drained; // +0x577B
	if (PowerBlackoutTimer.GetTimeLeft() != 0 || drained) { // +0x2A4, in line
		PowerOutput = 0;
	}
	// 0x454CE0 (on the house) is an empty function: dropped.
	UpdateFactoryRates(); // 0x4CA6E0
	if (wasLow != IsLowPower(PowerOutput, PowerDrain)) {
		UpdateSuperWeaponsUnavailable(); // 0x50AF10
	}
	RecheckRadar = true; // +0x5779
}

// gamemd 0x4CA6E0 HouseClass::UpdateFactoryRates() (?)
void HouseClass::UpdateFactoryRates()
{
	for (int i = 0; i < FactoryClass::Array.Count; ++i) { // 0xA83E40, 0xA83E34
		FactoryClass * const factory = FactoryClass::Array.Items[i];
		if (factory->Owner != this) { // +0x6C
			continue;
		}
		int rate = 0;
		if (factory->Object != nullptr) { // +0x58
			rate = factory->Object->TimeToBuild(); // 0x6F47A0
		}
		rate /= 54;
		if (rate < 1) {
			rate = 1;
		} else if (rate > 255) {
			rate = 255;
		}
		if (rate != factory->Production.Rate) { // +0x38
			factory->Production.Rate = rate;
		}
	}
}
