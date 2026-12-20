// Library Beta 4 to Beta 6: NPatch Extended's mind control and slave
// fixes (61 a controlling clone enters transports, 62/63 links from a
// carried controller, 64 no ring on a cloaked unit, 68 an engineer's
// capture frees a building, 70 MindClearedSound for the two houses, 94
// slaves freed by a superweapon join its house); beta4.h.

#include "library/beta4.h"

#include "anim/animclass.h"
#include "capture/capturemanagerclass.h"
#include "house/houseclass.h"
#include "techno/technoclass.h"

#include <unordered_set>

namespace Library {
namespace Beta4 {

namespace {

// The units whose ring fix 64 hid (shown again when they uncloak).
std::unordered_set<TechnoClass const *> RingsHidden;

} // namespace

bool Controller_Enters()
{
	return Fix(61);
}

bool Carrier_Selected(TechnoClass const * controller)
{
	if (!Fix(62) || controller == nullptr) {
		return false;
	}
	for (TechnoClass const * carrier = controller->Transporter; carrier != nullptr; carrier = carrier->Transporter) {
		if (carrier->IsSelected) {
			return true;
		}
	}
	return false;
}

void Link_From(TechnoClass const * controller, CoordStruct * from)
{
	if (!Fix(62) || controller == nullptr || from == nullptr || controller->Transporter == nullptr
		|| controller->Transporter->Transporter == nullptr) {
		return; // gamemd's FLH: the controller's own, or its one transport's place
	}
	// In a transport in a transport: from the outermost, where it is seen.
	TechnoClass const * top = controller->Transporter;
	while (top->Transporter != nullptr) {
		top = top->Transporter;
	}
	*from = top->Location;
}

void Ring_Cloak(TechnoClass * techno)
{
	if (techno == nullptr) {
		return;
	}
	AnimClass * const ring = techno->MindControlRingAnim;
	if (!Fix(64) || ring == nullptr) {
		if (!RingsHidden.empty()) {
			RingsHidden.erase(techno);
		}
		return;
	}
	if (techno->CloakState != 0) {
		if (!ring->Invisible) {
			ring->Invisible = true;
			RingsHidden.insert(techno);
		}
	} else if (!RingsHidden.empty() && RingsHidden.erase(techno) != 0) {
		ring->Invisible = false;
	}
}

void Free_Captured(TechnoClass * building)
{
	if (!Fix(68) || building == nullptr) {
		return;
	}
	TechnoClass * const controller = building->MindControlledBy;
	if (controller != nullptr && controller->CaptureManager != nullptr) {
		controller->CaptureManager->FreeUnit(building);
	}
}

bool Hears_Mind_Cleared(TechnoClass const * controller, TechnoClass const * unit, HouseClass const * original)
{
	if (!Fix(70)) {
		return true;
	}
	HouseClass const * const player = HouseClass::CurrentPlayer;
	return player == nullptr || (controller != nullptr && controller->Owner == player)
		|| (unit != nullptr && unit->Owner == player) || original == player;
}

HouseClass * Liberating_House(HouseClass * stock, HouseClass * attacker)
{
	// Fix 94: no killing unit (a Lightning Storm, a Psychic Dominator):
	// the house of the attack.
	return Fix(94) ? attacker : stock;
}

void Reset_Mind()
{
	RingsHidden.clear();
}

} // namespace Beta4
} // namespace Library
