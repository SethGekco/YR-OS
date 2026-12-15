// Library Delta 4 (Phobos 0.4): charge turret delays per burst shot
// (docs/LIBRARIES.md "Delta 4", "Allow customizing charge turret delays per
// burst on a weapon"); delta4.h.
//
// rulesmd.ini [Weapon] ChargeTurret.Delays= (a list of frames): an
// IsChargeTurret=yes techno's turret frames run down over that shot's
// delay (entry i for burst shot i, the last past the end) in place of the
// rearm timer (ROF, its modifiers, Burst.Delays). A delay of 0 or less
// leaves the running one as it is. Charge_Fired (TechnoClass::Fire, before
// the burst count goes on) starts it; Charge_Turret (TechnoClass::Update,
// after gamemd's own turret choice) picks the turret from it, as gamemd
// does from the rearm timer: TurretCount times the frames left over the
// delay, held to the turrets. A weapon without the key gives the turret
// back to the rearm timer.
// Modelled: a first shot of 0 or less, with no delay running, leaves the
// rearm timer in charge.

#include "library/delta4.h"

#include "game/globals.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdlib>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta4 {

namespace {

std::unordered_map<WeaponTypeClass const *, std::vector<int>> chargeDelays; // ChargeTurret.Delays=

struct Charge
{
	int Start = 0;  // the frame it began
	int Delay = 0;  // its frames
};

std::unordered_map<TechnoClass const *, Charge> charges;

} // namespace

void Read_Charge_Delays(WeaponTypeClass const * weapon, INIClass * ini)
{
	if (!In_Series() || weapon == nullptr || ini == nullptr || !ini->Exists(weapon->ID, "ChargeTurret.Delays")) {
		return;
	}
	char value[0x200];
	ini->ReadString(weapon->ID, "ChargeTurret.Delays", "", value, sizeof(value));
	std::vector<int> delays;
	for (char * word = std::strtok(value, ","); word != nullptr; word = std::strtok(nullptr, ",")) {
		delays.push_back(std::atoi(word));
	}
	if (delays.empty()) {
		chargeDelays.erase(weapon);
	} else {
		chargeDelays[weapon] = delays;
	}
}

void Charge_Fired(TechnoClass const * techno, WeaponTypeClass const * weapon)
{
	if (!In_Series() || techno == nullptr || weapon == nullptr) {
		return;
	}
	auto const found = chargeDelays.empty() ? chargeDelays.end() : chargeDelays.find(weapon);
	if (found == chargeDelays.end()) {
		if (!charges.empty()) {
			charges.erase(techno);
		}
		return;
	}
	std::vector<int> const & delays = found->second;
	int const shot = techno->CurrentBurstIndex > 0 ? techno->CurrentBurstIndex : 0; // +0x3B8
	int const delay = delays[static_cast<std::size_t>(shot) < delays.size() ? static_cast<std::size_t>(shot)
		: delays.size() - 1];
	if (delay > 0) {
		charges[techno] = Charge{Unsorted::CurrentFrame, delay};
	}
}

int Charge_Turret(TechnoClass const * techno, int stock)
{
	if (!In_Series() || techno == nullptr || charges.empty()) {
		return stock;
	}
	auto const found = charges.find(techno);
	if (found == charges.end()) {
		return stock;
	}
	Charge const & charge = found->second;
	int const passed = Unsorted::CurrentFrame - charge.Start;
	int const left = passed < charge.Delay ? charge.Delay - passed : 0;
	int const count = techno->GetTechnoType()->TurretCount; // +0x808
	int turret = count * left / charge.Delay;
	if (turret >= count) {
		turret = count - 1;
	}
	if (turret < 0) {
		turret = 0;
	}
	return turret;
}

void Forget_Charge(TechnoClass const * techno)
{
	if (!charges.empty()) {
		charges.erase(techno);
	}
}

void Reset_Charge()
{
	chargeDelays.clear();
	charges.clear();
}

} // namespace Delta4
} // namespace Library
