// HouseClass: the power count (wave 14b, middle range).

#include "house/houseclass.h"

#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/gamma12.h"
#include "library/gamma2.h"
#include "library/gamma6.h"
#include "library/delta6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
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
			// LIBRARY Delta3 LimboDelivery (Phobos 0.3): a delivered building
			// gives its power.
			if (!(Library::Points && Library::Delta3::Limbo_Delivered(building))) {
				continue;
			}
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
		bool unpowered = false;
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 EMP (Ares 0.2): a power plant under EMP gives
			// no power.
			unpowered = Library::Gamma2::Emp_Unpowered(building);
		}
		if (!unpowered) {
			PowerOutput += building->GetPowerOutput(); // 0x44E7B0
		}
		PowerDrain += building->GetPowerDrain();   // 0x44E880
		if constexpr (Library::Points) {
			// LIBRARY Gamma6 Drain.Local= (Ares 0.6): a local drain takes
			// its amount from the output and leaves the house undrained.
			if (building->IsBeingDrained() && building->GetPowerOutput() > 0) {
				int const local = Library::Gamma6::Local_Drain(building);
				if (local >= 0) {
					PowerOutput -= local;
				} else {
					drained = true;
				}
			}
		} else {
			if (building->IsBeingDrained() && building->GetPowerOutput() > 0) { // 0x70FEC0
				drained = true;
			}
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma12 (Ares 3.0): Battery.Power= while a battery runs,
		// trigger action 146 and team script 65.
		Library::Gamma12::Add_Auxiliary_Power(this, PowerOutput, PowerDrain);
		if (PowerOutput < 0) {
			PowerOutput = 0;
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

// gamemd 0x508DF0 HouseClass::UpdateRadar() (?)
void HouseClass::UpdateRadar()
{
	RecheckRadar = false; // +0x5779
	if (this != HouseClass::CurrentPlayer) { // 0xA83D4C
		return;
	}
	bool available = false;
	if (RadarBlackoutTimer.GetTimeLeft() == 0) { // +0x2B0, in line
		if (ScenarioClass::Instance->FreeRadar) { // 0xA8B230, +0x34A4
			available = true;
		} else if (!IsLowPower(PowerOutput, PowerDrain)) { // +0x53A4, +0x53A8
			// Quirk kept: only the first building that counts decides.
			for (int i = 0; i < Buildings.Count; ++i) { // +0x78
				BuildingClass const * const building = Buildings.Items[i]; // +0x6C
				if (building == nullptr || !building->HasPower || !building->Type->Radar // +0x660; +0x520, +0x16A4
					|| building->InLimbo || !building->IsOnMap) { // +0x81, +0x74
					continue;
				}
				if constexpr (Library::Points) {
					// LIBRARY Gamma2 RadarJamRadius= (Ares 0.2): a jammed
					// radar does not count.
					if (Library::Gamma2::Jammed(building)) {
						continue;
					}
				}
				// UpdatePower's test (see there): in a campaign, a house a
				// human controls skips an undiscovered building.
				bool const campaign = SessionClass::Instance.GameMode == 0; // 0xA8B238
				if (campaign && (IsHumanPlayer || IsInPlayerControl) && !building->DiscoveredByCurrentPlayer) { // +0x1EC, +0x1ED; +0x41B
					continue;
				}
				if (building->CurrentMission == Mission::Selling || building->QueuedMission == Mission::Selling) { // +0xAC, +0xB4
					continue;
				}
				available = building->EMPLockRemaining == 0 && !building->IsBeingWarpedOut(); // +0x504; slot 117
				break;
			}
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 trigger action 609's radar mode (Phobos 0.5).
		available = Library::Delta6::Radar_Mode(this, available, RadarBlackoutTimer.GetTimeLeft() != 0);
	}
	RadarClass & radar = RadarClass::Instance; // 0x87F7E8
	if (radar.IsAvailable() != available) { // 0x656DE0
		radar.SetAvailable(available); // 0x656DF0
	}
}

// gamemd 0x508F60 HouseClass::UpdateSpySat() (?)
void HouseClass::UpdateSpySat()
{
	RecheckRadar = false; // +0x5779
	// Quirk kept: only the first building that counts decides; one being
	// warped out counts as none.
	bool satellite = false;
	for (int i = 0; i < Buildings.Count; ++i) { // +0x78
		BuildingClass const * const building = Buildings.Items[i]; // +0x6C
		// LIBRARY Delta4 (Phobos 0.4): SpySat=yes on an upgrade.
		if (building == nullptr
			|| !(building->Type->SpySat || (Library::Points && Library::Delta4::Upgrade_SpySat(building)))) { // +0x520, +0x16A5
			continue;
		}
		if (building->InLimbo || !building->IsOnMap) { // +0x81, +0x74
			// LIBRARY Delta3 LimboDelivery (Phobos 0.3): a delivered spy
			// satellite counts.
			if (!(Library::Points && Library::Delta3::Limbo_Delivered(building))) {
				continue;
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 RadarJamRadius= (Ares 0.2): a jammed spy
			// satellite does not count.
			if (Library::Gamma2::Jammed(building)) {
				continue;
			}
		}
		// UpdatePower's test (see there).
		bool const campaign = SessionClass::Instance.GameMode == 0; // 0xA8B238
		bool const asPlayer = campaign ? (IsHumanPlayer || IsInPlayerControl) : this == HouseClass::CurrentPlayer; // +0x1EC, +0x1ED; 0xA83D4C
		if (asPlayer && !building->DiscoveredByCurrentPlayer && campaign) { // +0x41B
			continue;
		}
		if (building->CurrentMission == Mission::Selling || building->QueuedMission == Mission::Selling) { // +0xAC, +0xB4
			continue;
		}
		satellite = !building->IsBeingWarpedOut(); // slot 117
		break;
	}
	MapClass & map = MapClass::Instance; // 0x87F7E8
	if (satellite) {
		if (!SpySatActive) { // +0x577A
			map.Reveal(this); // 0x577D90
			SpySatActive = true;
			if (this == HouseClass::CurrentPlayer) {
				VocClass::PlayGlobal(RulesClass::Instance->SpySatActivationSound, 0x2000, 1.0f, nullptr); // +0x220; 0x750920
			}
		}
	} else if (SpySatActive) {
		map.Reshroud(this); // 0x577AB0
		SpySatActive = false;
		if (this == HouseClass::CurrentPlayer) {
			VocClass::PlayGlobal(RulesClass::Instance->SpySatDeactivationSound, 0x2000, 1.0f, nullptr); // +0x224
		}
	}
}
